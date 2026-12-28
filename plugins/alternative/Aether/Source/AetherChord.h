#pragma once

// Aether, Chord mode: moves single notes inside a chord, also after distortion (plain C++, no JUCE).
//
// A chord through anything nonlinear is one function of a few rotating phases, one per note:
//     x(t) = sum over whole-number vectors n of c_n(t) exp (i n . theta(t))
// so besides each note's harmonics there are lines at every sum and difference of them, which belong to no
// single note. All c_n are fitted together, then played on new phases: every line lands where the new chord
// would have put it. No clean signal and no amp model is needed; the notes that sound have to be given.
//
//  * Work runs at about 24 kHz on a decimated copy. The output is the delayed input plus (new lines - old
//    lines), so whatever the fit misses (pick noise, air, everything above about 9 kHz) passes untouched, and
//    with nothing to move the output is the input, bit for bit.
//  * Every 50 ms a frame: 200 ms cos^4 window. Tracking: each line must turn at n . w, so the notes' speeds w are
//    a robust weighted regression of the lines' phase advance on n. Fit: regularised least squares; the
//    normal matrix is the window's own spectrum at the differences of the line frequencies, hence banded.
//    Lines too close to tell apart are shared by a prior (the repeated self-convolution of a plain
//    harmonic source, which is what a smooth distortion makes).
//  * A hit, or a change of the notes, cuts the windows: nothing is smeared across it, and the new phases
//    start from the old ones there, so attacks stay whole.
//  * A frame's work is cut into small steps spread over the next 30 ms. No allocation after prepare().
// Latency: 180 ms + the two resampling filters.

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <vector>
#include "AetherEngine.h"

namespace aether
{
    struct ChordParams
    {
        static constexpr int kNotes = 3;
        float from[kNotes] = { 0, 0, 0 };      // MIDI note of each sounding note, 0 = off
        float move[kNotes] = { 0, 0, 0 };      // semitones
        float shift = 0.0f;                    // semitones, all notes together
        float mix = 1.0f;
        bool keep = false;                     // 1.24.0: the chord's own tone stays while its notes move
        float formant = 0.0f;                  // semitones: moves that tone by itself
    };

    class Chord
    {
        using Cx = detail::Cx;
        using cf = std::complex<float>;
        static constexpr double kTwoPi = 6.283185307179586;
        static constexpr int D = ChordParams::kNotes;
        static constexpr int kFft = 16384, kTrkFft = 8192, kMaxP = 2200, kMaxT = 420, kBand = 100, kStride = 104;
        static constexpr double kLim = 80.0;          // Hz: how far apart two lines may be and still be solved together
        static constexpr int kOrd3 = 12, kPer3 = 5;
        static constexpr int kStep = 8;              // internal samples between steps of a frame's work

    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate > 8000.0 ? sampleRate : 48000.0;
            M = std::max (1, (int) std::lround (sr / 24000.0));
            fs = sr / M;
            H = (int) std::lround (0.05 * fs); Wh = (int) std::lround (0.1 * fs); slack = (int) std::lround (0.03 * fs);
            fmax = std::min (9000.0, 0.385 * fs);
            // one low-pass for both ways: windowed sinc, 16 M each side
            taps = 32 * M + 1; fir.assign ((size_t) taps, 0.0f);
            double s = 0;
            for (int i = 0; i < taps; ++i)
            {
                const double x = i - 16 * M, a = x / M * 0.96, w = 0.42 + 0.5 * std::cos (kTwoPi * 0.5 * x / (16.0 * M + 1)) + 0.08 * std::cos (kTwoPi * x / (16.0 * M + 1));
                const double v = (x == 0 ? 1.0 : std::sin (kTwoPi * 0.5 * a) / (kTwoPi * 0.5 * a)) * w; fir[(size_t) i] = (float) v; s += v;
            }
            for (auto& v : fir) v = (float) (v / s);
            if (M == 1) { taps = 1; fir.assign (1, 1.0f); }
            half = (taps - 1) / 2;
            L = 2 * half + M * (Wh + H + slack + 2);
            int n = 1; while (n < L + taps + 8 * M) n <<= 1;
            for (auto& r : ring) r.assign ((size_t) n, 0.0f);
            int k = 1; while (k < 2 * (2 * Wh + 2 * H + slack + 4096)) k <<= 1;
            for (auto& r : low) r.assign ((size_t) k, 0.0f);
            for (auto& r : dif) r.assign ((size_t) k, 0.0f);
            fft.allocate (kFft); fft.init (kFft); tfft.allocate (kTrkFft); tfft.init (kTrkFft);
            specX.assign (kFft, Cx()); specW.assign (kFft, Cx()); specW0.assign (kFft, Cx()); specT.assign (kTrkFft, Cx());
            win.assign ((size_t) (2 * Wh + 1), 0.0f);
            for (auto& b : lat) b.allocate (kMaxP);
            for (auto& b : frames) for (auto& v : b.c) v.assign (kMaxP, cf());
            tl.allocate (kMaxT);
            bandR.assign ((size_t) kMaxP * kStride, 0.0f); bandI = bandR; rhs[0].assign (kMaxP, cf()); rhs[1].assign (kMaxP, cf());
            lam.assign (kMaxP, 0.0f);
            cand.reserve (32768);
            sy.allocate (kMaxP);
            for (int d = -9; d <= 9; ++d) toneW[(size_t) (d + 9)] = std::exp (-0.5f * (float) (d * d) / 16.0f);
            for (int b = 0; b < kTone; ++b) toneHz[(size_t) b] = std::pow (2.0f, (float) b / 12.0f);
            buildPriors(); buildTrackWindow();
            fillWindow (-Wh, Wh); windowSpectrum (specW0);
            reset();
        }

        void reset()
        {
            for (auto& r : ring) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& r : low) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& r : dif) std::fill (r.begin(), r.end(), 0.0f);
            wp = 0; q = 0; frame = 0; stage = -1; rest = 0; mixSm = cur.mix;
            for (auto& o : cuts) o = kNever;
            nCut = 0; dead = 0; fB = sB = fH = sH = hp = 0;
            for (auto& b : frames) { b.lat = 0; b.live = false; for (int j = 0; j < D; ++j) b.th[j] = b.tn[j] = b.w[j] = b.wn[j] = 0; }
            lat[0].P = lat[1].P = 0; curLat = 0; needLat = true;
            for (auto& p : hist) p = Hist { 0, cur };
            nHist = 1; synOn = false; until = 0;
        }

        void set (const ChordParams& p)
        {
            bool notes = false, any = false;
            for (int j = 0; j < D; ++j) { notes = notes || p.from[j] != cur.from[j]; any = any || p.from[j] != cur.from[j] || p.move[j] != cur.move[j]; }
            any = any || p.shift != cur.shift || p.keep != cur.keep || p.formant != cur.formant;
            cur = p;
            if (! any) return;
            Hist h { q, cur };
            if (nHist > 0 && hist[(size_t) ((nHist - 1) % kHist)].t == q) hist[(size_t) ((nHist - 1) % kHist)].p = cur;
            else hist[(size_t) (nHist++ % kHist)] = h;
            if (notes && q > 0) addCut (q);
        }

        int latency() const { return L; }
        double noteHz (int j) const { return frames[(size_t) (frame & 1)].w[j] * fs / kTwoPi; }
        int lines() const { return lat[(size_t) curLat].P; }

        inline void process (float inL, float inR, float& outL, float& outR)
        {
            if (! std::isfinite (inL)) inL = 0.0f;
            if (! std::isfinite (inR)) inR = 0.0f;
            const size_t m = ring[0].size() - 1;
            ring[0][(size_t) wp & m] = inL; ring[1][(size_t) wp & m] = inR;
            if (wp % M == 0 && wp >= half) tickLow (wp - half);
            const int64_t u = wp - L;                       // the host sample that leaves now
            const float dl = u >= 0 ? ring[0][(size_t) u & m] : 0.0f, dr = u >= 0 ? ring[1][(size_t) u & m] : 0.0f;
            float al = 0.0f, ar = 0.0f;
            if (u >= 0 && u / M - 17 < until)
            {
                const size_t k = dif[0].size() - 1;
                // the internal samples v with |u - v M| <= half
                const int64_t a = u - half, b = u + half;
                for (int64_t v = (a + M - 1) / M; v * M <= b; ++v)
                {
                    if (v < 0) continue;
                    const float h = fir[(size_t) (v * M - a)] * (float) M;
                    al += h * dif[0][(size_t) v & k]; ar += h * dif[1][(size_t) v & k];
                }
            }
            mixSm += (cur.mix - mixSm) * 0.002f;
            outL = dl + mixSm * al; outR = dr + mixSm * ar;
            ++wp;
        }

    private:
        static constexpr int64_t kNever = -(int64_t (1) << 60);
        static constexpr int kHist = 64, kCuts = 16;
        struct Hist { int64_t t = 0; ChordParams p; };

        // the lines of one chord, sorted by frequency
        struct Lattice
        {
            int P = 0; std::vector<int8_t> n[D]; std::vector<float> prior; std::vector<int> order;
            void allocate (int m) { for (auto& v : n) v.assign ((size_t) m, 0); prior.assign ((size_t) m, 0.0f); order.assign ((size_t) m, 0); }
        };
        struct Frame
        {
            std::vector<cf> c[2];                   // line amplitudes, phases referred to th
            double th[D], tn[D], w[D], wn[D];       // old and new phases and speeds at the frame's centre
            int lat = 0; bool live = false;
            bool keep = false; float formant = 0.0f;      // as set at this frame's time
        };
        struct Cand { float f; int16_t o; int8_t n[D]; };

        //---------------------------------------------------------------- the low-rate clock
        void tickLow (int64_t centre)
        {
            // decimate: internal sample q sits at host sample `centre`
            const size_t m = ring[0].size() - 1, k = low[0].size() - 1;
            float s[2] = { 0, 0 };
            for (int i = 0; i < taps; ++i)
            {
                const int64_t t = centre - half + i;
                if (t < 0) continue;
                s[0] += fir[(size_t) i] * ring[0][(size_t) t & m]; s[1] += fir[(size_t) i] * ring[1][(size_t) t & m];
            }
            low[0][(size_t) q & k] = s[0]; low[1][(size_t) q & k] = s[1];
            detect (s[0], s[1]);
            ++q;
            const int64_t ct = frame * H;                                       // the frame being made or waited for
            if (stage < 0 && q > ct + Wh) stage = 0;
            if (stage >= 0 && q % kStep == 0) { if (rest > 0) --rest; else { rest = stage < 9 || stage >= 20 ? 3 : 0; step (ct); } }    // a big step is followed by a rest
            // play: internal sample p leaves once its frame is done
            const int64_t p = q - 1 - (Wh + H + slack);
            if (p >= 0)
            {
                if (p % H == 0) { while (stage >= 0 && frame <= p / H + 1) step (frame * H); startInterval (p / H + 1); }   // (the steps are always done by now; the loop is a safety net)
                playSample (p);
            }
        }

        void addCut (int64_t t) { cuts[(size_t) (nCut++ % kCuts)] = t; }

        void detect (float a, float b)
        {
            const float x = 0.5f * (std::fabs (a) + std::fabs (b)), mid = 0.5f * (a + b);
            hp += 0.4f * (mid - hp); const float y = std::fabs (mid - hp);
            const float dn = 1.0f - 1.0f / (0.004f * (float) fs), up = 1.0f / (0.05f * (float) fs);
            fB = std::max (x, fB * dn); fH = std::max (y, fH * dn);
            const bool hit = fB > 2.4f * sB + 0.004f || fH > 2.8f * sH + 0.002f;
            sB += up * (fB - sB); sH += up * (fH - sH);
            if (dead > 0) { --dead; return; }
            if (hit) { dead = (int) (0.12 * fs); addCut (q - (int) (0.001 * fs)); }
        }

        const ChordParams& at (int64_t t) const
        {
            for (int64_t i = nHist - 1; i >= std::max<int64_t> (0, nHist - kHist); --i) if (hist[(size_t) (i % kHist)].t <= t) return hist[(size_t) (i % kHist)].p;
            return hist[(size_t) (std::max<int64_t> (0, nHist - kHist) % kHist)].p;
        }

        //---------------------------------------------------------------- one frame, in steps
        void step (int64_t ct)
        {
            Frame& F = frames[(size_t) (frame & 1)]; Frame& B = frames[(size_t) ((frame & 1) ^ 1)];
            switch (stage)
            {
                case 0: begin (ct, F, B); ++stage; break;
                case 1: mainSpectrum (ct); ++stage; break;
                case 2: if (lo > -Wh || hi < Wh) { fillWindow (lo, hi); windowSpectrum (specW); wspec = &specW; } else wspec = &specW0; ++stage; break;
                case 3: trackSpectrum (ct); ++stage; break;
                case 4: case 5: case 6: case 7:
                    if (stage == 4 && needTrk) { trackLattice(); needTrk = false; }
                    trackIterate (stage - 4); if (stage == 5 && ! fresh) stage = 7; ++stage; break;
                case 8: finishTrack (F, B); if (needLat) { gather (w, nn == 1 ? 1 : nn == 2 ? 40 : kOrd3, 80, fmax); stage = 20; } else stage = 22; break;
                case 20: sortByOrder (199); stage = 21; break;
                case 21: choose (lat[(size_t) (curLat ^= 1)], nn == 3 ? kPer3 : 4, kMaxP); needLat = false; stage = 22; break;
                case 22: F.lat = curLat; row = 0; sortLines (lat[(size_t) curLat], lat[(size_t) curLat].P, w, mw, perm); stage = 9; break;
                case 9: { const int P = lat[(size_t) curLat].P; const int e = std::min (P, row + 160); assemble (row, e); row = e; if (row >= P) { row = 0; ++stage; } break; }
                case 10: { const int P = lat[(size_t) curLat].P; work = 0; while (row < P && work < 70000) cholRow (row++); if (row >= P) ++stage; break; }
                default: back (F); done (F); break;
            }
        }

        void done (Frame& F) { (void) F; stage = -1; ++frame; }

        void begin (int64_t ct, Frame& F, Frame& B)
        {
            const ChordParams& p = at (ct);
            // the cut-free stretch round the centre
            lo = -Wh; hi = Wh; cutIn = kNever; (void) B;
            for (const auto t : cuts)
            {
                if (t == kNever) continue;
                if (t <= ct && t - ct > lo) lo = (int) (t - ct);
                if (t > ct && t - ct < hi) hi = (int) (t - ct);
                if (t <= ct && t > ct - H) cutIn = std::max (cutIn, t);
            }
            cutAt[(size_t) (frame & 1)] = cutIn;
            bool same = true; int k = 0; double want[D];
            for (int j = 0; j < D; ++j)
            {
                if (p.from[j] < 1.0f) continue;
                bool dup = false; for (int i = 0; i < k; ++i) dup = dup || p.from[j] == p.from[newSlot[i]];
                if (dup) continue;
                newSlot[k] = j; want[k] = kTwoPi * 440.0 * std::pow (2.0, (p.from[j] - 69.0) / 12.0) / fs; ++k;
            }
            same = k == nn; for (int i = 0; i < k && same; ++i) same = std::fabs (want[i] - nom[i]) < 1.0e-9;
            fresh = cutIn != kNever || ! same || ! B.live;
            if (! same) { needLat = needTrk = true; nn = k; for (int i = 0; i < k; ++i) nom[i] = want[i]; }
            if (fresh) for (int i = 0; i < nn; ++i) w[i] = nom[i];
            for (int i = 0; i < nn; ++i) { slot[i] = newSlot[i]; F.wn[i] = std::pow (2.0, (p.move[slot[i]] + p.shift) / 12.0); }     // (holds the ratio until the speeds are known)
            double e = 0; const size_t m = low[0].size() - 1;
            for (int t = lo; t < hi; t += 3) { const float a = lowAt (0, ct + t, m), b = lowAt (1, ct + t, m); e += a * a + b * b; }
            F.live = nn > 0 && e / std::max (1, (hi - lo) / 3) > 1.0e-9;
            F.keep = p.keep; F.formant = p.formant;
            bool moves = p.formant != 0.0f; for (int i = 0; i < nn; ++i) moves = moves || std::fabs (F.wn[i] - 1.0) > 1.0e-7;
            F.live = F.live && moves;                                         // nothing to do: no work, and the input passes as it is
            if (! F.live) { stage = 98; for (int i = 0; i < nn; ++i) { F.w[i] = w[i]; F.wn[i] = w[i]; } F.lat = curLat; }
        }

        float lowAt (int c, int64_t t, size_t m) const { return t < 0 ? 0.0f : low[(size_t) c][(size_t) t & m]; }

        void fillWindow (int a, int b)
        {
            const int fade = (int) (0.02 * fs);
            for (int t = -Wh; t <= Wh; ++t)
            {
                double v = 0;
                if (t >= a && t <= b)
                {
                    const double c = std::cos (kTwoPi * 0.25 * t / Wh); v = c * c * c * c;
                    if (a > -Wh && t - a < fade) { const double s = std::sin (kTwoPi * 0.25 * (t - a + 0.5) / fade); v *= s * s; }
                    if (b < Wh && b - t < fade) { const double s = std::sin (kTwoPi * 0.25 * (b - t + 0.5) / fade); v *= s * s; }
                }
                win[(size_t) (t + Wh)] = (float) v;
            }
        }
        void windowSpectrum (std::vector<Cx>& S)
        {
            std::fill (S.begin(), S.end(), Cx());
            for (int t = -Wh; t <= Wh; ++t) { S[(size_t) (t & (kFft - 1))].re = win[(size_t) (t + Wh)]; }
            fft.run (S.data(), false);
        }
        void mainSpectrum (int64_t ct)
        {
            // (the window is filled again only when a cut changes it)
            fillWindow (lo, hi);
            std::fill (specX.begin(), specX.end(), Cx()); const size_t m = low[0].size() - 1; sumW = 0;
            for (int t = -Wh; t <= Wh; ++t)
            {
                const float v = win[(size_t) (t + Wh)]; sumW += v;
                Cx& z = specX[(size_t) (t & (kFft - 1))]; z.re = v * lowAt (0, ct + t, m); z.im = v * lowAt (1, ct + t, m);
            }
            fft.run (specX.data(), false);
        }

        // 6-point Lagrange read of a zero-phase spectrum at a fractional bin
        template <int N> static inline cf readBin (const Cx* S, double bin)
        {
            const double fl = std::floor (bin); const int k = (int) fl; const float x = (float) (bin - fl);
            const float a = x + 2, b = x + 1, c = x, d = x - 1, e = x - 2, g = x - 3;
            const float h[6] = { -b * c * d * e * g / 120.0f, a * c * d * e * g / 24.0f, -a * b * d * e * g / 12.0f, a * b * c * e * g / 12.0f, -a * b * c * d * g / 24.0f, a * b * c * d * e / 120.0f };
            float re = 0, im = 0;
            for (int i = 0; i < 6; ++i) { const Cx& z = S[(size_t) ((k - 2 + i) & (N - 1))]; re += h[i] * z.re; im += h[i] * z.im; }
            return { re, im };
        }
        // two real signals in one transform: A = (S(f) + conj S(-f)) / 2, B = (S(f) - conj S(-f)) / 2i
        template <int N> static inline void readPair (const Cx* S, double bin, cf& a, cf& b)
        {
            const cf p = readBin<N> (S, bin), n = std::conj (readBin<N> (S, -bin));
            a = 0.5f * (p + n); const cf d = 0.5f * (p - n); b = { d.imag(), -d.real() };
        }

        //---------------------------------------------------------------- the lattice of lines
        static float priorOf (const Chord& c, const int8_t* n, int d, int o)
        {
            const int R = d <= 2 ? 48 : 14; int id = 0; bool in = true;
            for (int j = 0; j < d; ++j) { const int a = std::abs ((int) n[j]); in = in && a <= R; id = id * (R + 1) + a; }
            if (d == 1) return in ? c.pr1[(size_t) id] : 0.3f / ((float) o * o);
            return in ? (d == 2 ? c.pr2 : c.pr3)[(size_t) id] : 0.3f / ((float) o * o);
        }

        void buildPriors()
        {
            for (int d = 1; d <= 3; ++d)
            {
                const int R = d <= 2 ? 48 : 14, W = 2 * R + 1; int tot = 1; for (int j = 0; j < d; ++j) tot *= W;
                double sum = 0; for (int k = 1; k <= R; ++k) sum += 2.0 * d / k;
                std::vector<float> T ((size_t) tot, 0.0f), V ((size_t) tot, 0.0f), N ((size_t) tot, 0.0f);
                int stride[3]; { int s = 1; for (int j = d - 1; j >= 0; --j) { stride[j] = s; s *= W; } }
                int mid = 0; for (int j = 0; j < d; ++j) mid += R * stride[j];
                for (int j = 0; j < d; ++j) for (int k = 1; k <= R; ++k) for (int s : { 1, -1 }) T[(size_t) (mid + s * k * stride[j])] = (float) (1.0 / k / sum);
                double g = 1.0;
                for (int p = 1; p <= 7; ++p)
                {
                    for (int i = 0; i < tot; ++i) V[(size_t) i] += (float) (g * T[(size_t) i]);
                    g *= 0.4; std::fill (N.begin(), N.end(), 0.0f);
                    for (int j = 0; j < d; ++j)                                  // a convolution with one axis at a time
                        for (int i = 0; i < tot; ++i)
                        {
                            const int x = (i / stride[j]) % W; double s = 0;
                            for (int k = 1; k <= R; ++k) { if (x + k < W) s += T[(size_t) (i + k * stride[j])] / k; if (x - k >= 0) s += T[(size_t) (i - k * stride[j])] / k; }
                            N[(size_t) i] += (float) (s / sum);
                        }
                    T.swap (N);
                }
                float mx = 0; V[(size_t) mid] = 0; for (const float v : V) mx = std::max (mx, v);
                auto& out = d == 1 ? pr1 : d == 2 ? pr2 : pr3; int q3 = 1; for (int j = 0; j < d; ++j) q3 *= R + 1; out.assign ((size_t) q3, 0.0f);
                for (int i = 0; i < q3; ++i) { int r = i, at = mid; for (int j = d - 1; j >= 0; --j) { at += (r % (R + 1)) * stride[j]; r /= R + 1; } out[(size_t) i] = V[(size_t) at] / mx; }
            }
        }

        // three steps: gather the candidates (in bins by order), sort each bin, choose
        void gather (const double* wj, int order, int axis, double top)
        {
            const int d = nn; double f[D] = { 0, 0, 0 }; for (int j = 0; j < d; ++j) f[j] = wj[j] * fs / kTwoPi;
            cand.clear(); if (d == 0) return;
            const int r2 = d > 1 ? order : 0, r3 = d > 2 ? order : 0;
            for (int o = 1; o <= order; ++o)
                for (int a = -o; a <= o; ++a) for (int b = -std::min (r2, o - std::abs (a)); b <= std::min (r2, o - std::abs (a)); ++b)
                {
                    const int c = o - std::abs (a) - std::abs (b); if (c > r3) continue;
                    for (int s = c == 0 ? 1 : -1; s <= 1; s += 2)
                    {
                        const double g = a * f[0] + b * f[1] + s * c * f[2]; if (g <= 25.0 || g >= top || cand.size() >= cand.capacity()) continue;
                        cand.push_back ({ (float) g, (int16_t) o, { (int8_t) a, (int8_t) b, (int8_t) (s * c) } });
                    }
                }
            for (int k = order + 1; k <= axis; ++k) for (int j = 0; j < d; ++j)
                if (k * f[j] < top && cand.size() < cand.capacity()) { Cand c { (float) (k * f[j]), (int16_t) k, { 0, 0, 0 } }; c.n[j] = (int8_t) k; cand.push_back (c); }
        }
        void sortByOrder (int maxOrder)      // the candidates come in order of o already: sort each o by frequency
        {
            size_t i = 0;
            while (i < cand.size() && cand[i].o <= maxOrder)
            {
                size_t e = i; while (e < cand.size() && cand[e].o == cand[i].o) ++e;
                std::sort (cand.begin() + (long) i, cand.begin() + (long) e, [] (const Cand& x, const Cand& y) { return x.f < y.f; });
                i = e;
            }
        }
        void choose (Lattice& Z, int per, int cap)
        {
            // where several crowd within 4 Hz, keep the simplest few
            const float res = 4.0f; constexpr int NB = 2600; std::fill (std::begin (occN), std::end (occN), (uint8_t) 0);
            int kept = 0; Z.P = 0; if (nn == 0) return;
            for (size_t i = 0; i < cand.size() && kept < cap; ++i)
            {
                const int b = (int) (cand[i].f / res); int near = 0; if (b >= NB) continue;
                for (int q2 = std::max (0, b - 1); q2 <= std::min (NB - 1, b + 1); ++q2) for (int u = 0; u < occN[q2]; ++u) if (std::fabs (occ[q2][u] - cand[i].f) < res) ++near;
                if (near >= per || occN[b] >= 8) continue;
                occ[b][occN[b]++] = cand[i].f; cand[(size_t) kept++] = cand[i];
            }
            std::sort (cand.begin(), cand.begin() + kept, [] (const Cand& x, const Cand& y) { return x.f < y.f; });
            Z.P = kept;
            for (int i = 0; i < kept; ++i) { for (int j = 0; j < D; ++j) Z.n[j][(size_t) i] = cand[(size_t) i].n[j]; Z.order[(size_t) i] = cand[(size_t) i].o; Z.prior[(size_t) i] = std::max (1.0e-9f, priorOf (*this, cand[(size_t) i].n, nn, cand[(size_t) i].o)); }
        }

        static inline double lineW (const Lattice& Z, int i, const double* wj) { return Z.n[0][(size_t) i] * wj[0] + Z.n[1][(size_t) i] * wj[1] + Z.n[2][(size_t) i] * wj[2]; }

        //---------------------------------------------------------------- tracking the notes' speeds
        static constexpr int kTw = 4096;
        void buildTrackWindow()      // the spectrum of a cos^4 window of length 1, against frequency times length (0..32 cycles)
        {
            trackW.assign (kTw + 2, 0.0f);
            for (int i = 0; i < kTw + 2; ++i) { const double v = 32.0 * i / kTw; double s = 0; const int n = 256; for (int k = -n; k < n; ++k) { const double t = (k + 0.5) / (2.0 * n), c = std::cos (kTwoPi * 0.5 * t); s += c * c * c * c * std::cos (kTwoPi * v * t); } trackW[(size_t) i] = (float) (s / (2.0 * n)); }
        }
        void trackLattice() { gather (nom, 11, 16, 3500.0); sortByOrder (99); choose (tl, 2, kMaxT); }
        void trackSpectrum (int64_t ct)
        {
            const int span = hi - lo; delta = (int) (0.03 * fs); lenT = std::min ((int) (0.13 * fs), span - delta);
            lenT = std::max (lenT, (int) (0.03 * fs));
            // the two windows as near the centre as the cuts allow
            const int need = lenT + delta; int a = -need / 2; a = std::clamp (a, lo, std::max (lo, hi - need));
            const int c1 = a + lenT / 2, c2 = c1 + delta; const size_t m = low[0].size() - 1;
            std::fill (specT.begin(), specT.end(), Cx());
            for (int t = -lenT / 2; t <= lenT / 2; ++t)
            {
                const double c = std::cos (kTwoPi * 0.5 * t / lenT); const float v = (float) (c * c * c * c);
                Cx& z = specT[(size_t) (t & (kTrkFft - 1))];
                z.re = v * 0.5f * (lowAt (0, ct + c1 + t, m) + lowAt (1, ct + c1 + t, m)); z.im = v * 0.5f * (lowAt (0, ct + c2 + t, m) + lowAt (1, ct + c2 + t, m));
            }
            tfft.run (specT.data(), false);
        }
        void trackIterate (int it)
        {
            const int P = tl.P; if (P == 0) return;
            const double toBin = kTrkFft / kTwoPi, lenC = lenT / kTwoPi; const float s0 = lenT * trackW[0];
            const double lim = 14.0 / lenT * kTwoPi;
            sortLines (tl, P, w, tw, tperm);
            for (int i = 0; i < P; ++i)
            {
                const double wi = tw[i]; readPair<kTrkFft> (specT.data(), wi * toBin, rhs[0][(size_t) i], rhs[1][(size_t) i]); rhs[0][(size_t) i] *= 2.0f; rhs[1][(size_t) i] *= 2.0f;
                float* Ar = &bandR[(size_t) i * kStride]; float* Ai = &bandI[(size_t) i * kStride]; std::fill (Ar, Ar + kStride, 0.0f); std::fill (Ai, Ai + kStride, 0.0f);
                for (int k = 0; k <= std::min (i, kBand); ++k)
                {
                    const double dw = std::fabs (wi - tw[i - k]); if (dw > lim) break;
                    const double x = dw * lenC * (kTw / 32.0); if (x < kTw) { const int u = (int) x; const float g = (float) (x - u); Ar[k] = parzen ((float) (dw / lim)) * (float) lenT * (trackW[(size_t) u] + g * (trackW[(size_t) u + 1] - trackW[(size_t) u])); }
                }
                lam[(size_t) i] = 1.0e-3f * s0 / tl.prior[(size_t) tperm[i]] + 1.0e-6f * s0; Ar[0] += lam[(size_t) i];
            }
            for (int i = 0; i < P; ++i) cholRow (i);
            backSub (P);
            // every line must turn by n . w over delta: what is left is the error of w
            const double top = (it == 0 && fresh ? 900.0 : it == 1 && fresh ? 1800.0 : 3500.0) * kTwoPi / fs;
            double u[D] = { 0, 0, 0 };
            double wsum = 0; for (int i = 0; i < P; ++i) wsum += std::abs (rhs[0][(size_t) i] * rhs[1][(size_t) i]); if (wsum <= 0) return;
            for (int pass = 0; pass < 3; ++pass)
            {
                double A[D][D] = {}, y[D] = {};
                for (int i = 0; i < P; ++i)
                {
                    const int m = tperm[i]; if (tl.order[(size_t) m] > 8 || tw[i] > top) continue;
                    const cf z = rhs[1][(size_t) i] * std::conj (rhs[0][(size_t) i]); double ph = std::arg (z) - tw[i] * delta; ph -= kTwoPi * std::floor (ph / kTwoPi + 0.5);
                    double g = std::abs (z) / wsum; if (g < 1.0e-9) continue;
                    if (pass > 0) { double r = ph; for (int j = 0; j < nn; ++j) r -= tl.n[j][(size_t) m] * u[j]; g /= 1.0 + r * r / 0.09; }
                    for (int j = 0; j < nn; ++j) { y[j] += g * tl.n[j][(size_t) m] * ph; for (int k = 0; k < nn; ++k) A[j][k] += g * tl.n[j][(size_t) m] * tl.n[k][(size_t) m]; }
                }
                for (int j = 0; j < nn; ++j) { const double mu = fresh ? 0.05 : 0.002; A[j][j] += 1.0e-3 + mu; y[j] += mu * (nom[j] - w[j]) * delta; }      // an attack says little about pitch: lean on the notes as set
                for (int j = 0; j < nn; ++j) { for (int k = j + 1; k < nn; ++k) { const double f = A[k][j] / A[j][j]; for (int l = j; l < nn; ++l) A[k][l] -= f * A[j][l]; y[k] -= f * y[j]; } }
                for (int j = nn - 1; j >= 0; --j) { double s = y[j]; for (int k = j + 1; k < nn; ++k) s -= A[j][k] * u[k]; u[j] = s / A[j][j]; }
            }
            for (int j = 0; j < nn; ++j) w[j] = std::clamp (w[j] + std::clamp (u[j] / delta, -0.03 * w[j], 0.03 * w[j]), nom[j] * 0.944, nom[j] * 1.059);
        }
        void finishTrack (Frame& F, Frame& B)
        {
            if (! fresh) for (int j = 0; j < nn; ++j) w[j] = 0.65 * w[j] + 0.35 * B.w[j];
            const int64_t ct = frame * H; const bool cut = cutIn != kNever || ! B.live || needLat;
            for (int j = 0; j < nn; ++j)
            {
                const double r = F.wn[j]; F.w[j] = w[j]; F.wn[j] = w[j] * r;
                if (cut)
                {
                    // the new phases start from the old ones at the cut
                    const int64_t t = cutIn != kNever ? cutIn : ct - H; cutAt[(size_t) (frame & 1)] = t;
                    F.th[j] = w[j] * (double) (ct - t); F.tn[j] = F.wn[j] * (double) (ct - t);
                }
                else { F.th[j] = B.th[j] + 0.5 * H * (B.w[j] + F.w[j]); F.tn[j] = B.tn[j] + 0.5 * H * (B.wn[j] + F.wn[j]); }
                F.th[j] = std::fmod (F.th[j], kTwoPi); F.tn[j] = std::fmod (F.tn[j], kTwoPi);
            }
        }

        //---------------------------------------------------------------- the fit
        // cuts the matrix to a band without spoiling it: a product with a function that is itself a spectrum of a positive window stays positive definite
        static inline float parzen (float x) { if (x >= 1.0f) return 0.0f; const float y = 1.0f - x; return x < 0.5f ? 1.0f - 6.0f * x * x * y : 2.0f * y * y * y; }
        // the solver takes the lines in order of their frequency now (it drifts a little from the order they were made in)
        static void sortLines (const Lattice& Z, int P, const double* wj, double* ww, int* pm)
        {
            for (int i = 0; i < P; ++i)
            {
                const double v = lineW (Z, i, wj); int j = i;
                while (j > 0 && ww[j - 1] > v) { ww[j] = ww[j - 1]; pm[j] = pm[j - 1]; --j; }
                ww[j] = v; pm[j] = i;
            }
        }
        void assemble (int a, int b)
        {
            const Lattice& Z = lat[(size_t) curLat]; const double toBin = kFft / kTwoPi, lim = kLim * kTwoPi / fs;
            for (int i = a; i < b; ++i)
            {
                const double wi = mw[i];
                readPair<kFft> (specX.data(), wi * toBin, rhs[0][(size_t) i], rhs[1][(size_t) i]); rhs[0][(size_t) i] *= 2.0f; rhs[1][(size_t) i] *= 2.0f;
                float* Ar = &bandR[(size_t) i * kStride]; float* Ai = &bandI[(size_t) i * kStride]; std::fill (Ar, Ar + kStride, 0.0f); std::fill (Ai, Ai + kStride, 0.0f);
                for (int k = 0; k <= std::min (i, kBand); ++k)
                {
                    const double dw = wi - mw[i - k]; if (std::fabs (dw) > lim) break;
                    const cf z = readBin<kFft> (wspec->data(), dw * toBin) * parzen ((float) (std::fabs (dw) / lim)); Ar[k] = z.real(); Ai[k] = z.imag();
                }
                lam[(size_t) i] = (float) (3.0e-4 * sumW) / Z.prior[(size_t) perm[i]] + (float) (1.0e-6 * sumW); Ar[0] += lam[(size_t) i]; Ai[0] = 0.0f;
            }
        }
        // banded Cholesky, row by row (A = G G^H; row i holds G[i][i-k]); the right-hand sides are solved on the way
        inline void cholRow (int i)
        {
            const size_t at = (size_t) i * kStride; float* __restrict Ar = &bandR[at]; float* __restrict Ai = &bandI[at]; const int kmax = std::min (i, kBand);
            int first = kmax; while (first > 0 && Ar[first] == 0.0f && Ai[first] == 0.0f) --first;
            for (int k = first; k >= 1; --k)
            {
                const float* __restrict Br = &bandR[at - (size_t) k * kStride] + 1; const float* __restrict Bi = &bandI[at - (size_t) k * kStride] + 1;
                const float* __restrict xr = Ar + k + 1; const float* __restrict xi = Ai + k + 1; const int n = first - k;
                float sr2[8] = {}, si2[8] = {}; int l = 0;
                for (; l + 8 <= n; l += 8) for (int u = 0; u < 8; ++u) { sr2[u] += xr[l + u] * Br[l + u] + xi[l + u] * Bi[l + u]; si2[u] += xi[l + u] * Br[l + u] - xr[l + u] * Bi[l + u]; }
                float re = Ar[k], im = Ai[k];
                for (; l < n; ++l) { re -= xr[l] * Br[l] + xi[l] * Bi[l]; im -= xi[l] * Br[l] - xr[l] * Bi[l]; }
                for (int u = 0; u < 8; ++u) { re -= sr2[u]; im -= si2[u]; }
                const float g = 1.0f / Br[-1]; Ar[k] = re * g; Ai[k] = im * g;
            }
            const float d0 = Ar[0], ridge = lam[(size_t) i]; float row2 = 0; for (int k = 1; k <= first; ++k) row2 += Ar[k] * Ar[k] + Ai[k] * Ai[k];
            float d = d0 - row2;
            if (! (d >= ridge))          // no pivot of the whole matrix can be smaller than its ridge: where the cut-off band says otherwise, the row is scaled back
            {
                const float g = std::isfinite (row2) && row2 > 0 ? std::sqrt (std::max (0.0f, d0 - ridge) / row2) : 0.0f;
                for (int k = 1; k <= first; ++k) { Ar[k] = g > 0 ? Ar[k] * g : 0.0f; Ai[k] = g > 0 ? Ai[k] * g : 0.0f; }
                d = ridge;
            }
            d = std::sqrt (d); Ar[0] = d; Ai[0] = 0.0f; work += first * first / 2 + 8 * first + 40;
            for (auto& r : rhs) { float re = r[(size_t) i].real(), im = r[(size_t) i].imag(); for (int k = 1; k <= first; ++k) { const cf v = r[(size_t) (i - k)]; re -= Ar[k] * v.real() - Ai[k] * v.imag(); im -= Ar[k] * v.imag() + Ai[k] * v.real(); } r[(size_t) i] = { re / d, im / d }; }
        }
        void backSub (int P)
        {
            for (auto& r : rhs) for (int i = P - 1; i >= 0; --i)
            {
                const float* Ar = &bandR[(size_t) i * kStride]; const float* Ai = &bandI[(size_t) i * kStride]; const cf v = r[(size_t) i] / Ar[0]; r[(size_t) i] = v;
                int e = std::min (i, kBand); while (e > 0 && Ar[e] == 0.0f && Ai[e] == 0.0f) --e;
                for (int k = 1; k <= e; ++k) r[(size_t) (i - k)] -= cf (Ar[k] * v.real() + Ai[k] * v.imag(), Ar[k] * v.imag() - Ai[k] * v.real());
            }
        }
        void back (Frame& F)
        {
            if (stage >= 98) return;                                          // a frame with nothing to do
            const Lattice& Z = lat[(size_t) curLat]; backSub (Z.P);
            for (int i = 0; i < Z.P; ++i)
            {
                const int u = perm[i]; const double p = -lineW (Z, u, F.th); const cf e ((float) std::cos (p), (float) std::sin (p));
                F.c[0][(size_t) u] = rhs[0][(size_t) i] * e; F.c[1][(size_t) u] = rhs[1][(size_t) i] * e;
            }
        }

        //---------------------------------------------------------------- playing the difference
        struct Synth
        {
            int P = 0;
            std::vector<float> v[16];     // old z, old dz, new z, new dz (re, im), left and right amplitude (re, im) and their slopes
            std::vector<float> g[4];      // the glide of old dz and new dz over 32 samples
            std::vector<float> h[2];      // the new lines' level against the old ones', and its slope (Keep Formants, Formant)
            void allocate (int m) { for (auto& x : v) x.assign ((size_t) m + 16, 0.0f); for (auto& x : g) x.assign ((size_t) m + 16, 0.0f); for (auto& x : h) x.assign ((size_t) m + 16, 1.0f); }
        };

        // the chord's tone at one frame: its energy per hertz in bands a twelfth of an octave wide from 40 Hz, smoothed over about a third of an octave
        static constexpr int kTone = 106;
        double toneBand (double om) const { return std::clamp (12.0 * std::log2 (std::max (std::fabs (om) * fs / kTwoPi, 40.0) / 40.0), 0.0, (double) (kTone - 1)); }
        bool shape (const Lattice& Z, const Frame& F, const double* wj, float* out)
        {
            if (! F.keep && F.formant == 0.0f) return false;
            float raw[kTone] = {};
            for (int i = 0; i < Z.P; ++i) raw[(int) (toneBand (lineW (Z, i, wj)) + 0.5)] += std::norm (F.c[0][(size_t) i]) + std::norm (F.c[1][(size_t) i]);
            float sum = 0.0f; for (const float v : raw) sum += v;
            for (int b = 0; b < kTone; ++b)
            {
                float s = 0.0f, ws = 0.0f;
                for (int d = -9; d <= 9; ++d) { const int j = b + d; if (j >= 0 && j < kTone) { s += toneW[(size_t) (d + 9)] * raw[j]; ws += toneW[(size_t) (d + 9)] * toneHz[(size_t) j]; } }
                out[b] = 0.5f * std::log ((s + 1.0e-6f * sum + 1.0e-14f) / ws);
            }
            return true;
        }
        // how loud a line that moves from speed a to speed b is against the old one (within 20 dB)
        float level (const float* t, const Frame& F, double a, double b) const
        {
            if (! F.keep && F.formant == 0.0f) return 1.0f;
            const auto at = [t] (double x) { x = std::clamp (x, 0.0, (double) kTone - 1.001); const int i = (int) x; return t[i] + (float) (x - i) * (t[i + 1] - t[i]); };
            const double from = toneBand (a), to = F.keep ? toneBand (b) : from;
            return std::exp (std::clamp (at (to - F.formant) - at (from), -2.3f, 2.3f));
        }

        // set up the oscillators from t = 0 (phases p, new pn; speeds w to w1, wn to wn1 over `len`), amplitudes from A to B
        void setup (const Lattice& Z, const double* p, const double* pn, const double* wa, const double* wb, const double* na, const double* nb, const Frame& A, const Frame& B, int len)
        {
            float e = 0; for (int i = 0; i < Z.P; ++i) e = std::max (e, std::norm (A.c[0][(size_t) i]) + std::norm (A.c[1][(size_t) i]) + std::norm (B.c[0][(size_t) i]) + std::norm (B.c[1][(size_t) i]));
            bool still[D]; for (int j = 0; j < D; ++j) still[j] = std::fabs (pn[j] - p[j]) < 1.0e-9 && std::fabs (na[j] - wa[j]) < 1.0e-12 && std::fabs (nb[j] - wb[j]) < 1.0e-12;
            glide = false; for (int j = 0; j < D; ++j) glide = glide || wa[j] != wb[j] || na[j] != nb[j];
            const bool shaped = shape (Z, A, wa, tone[0]) | shape (Z, B, wb, tone[1]);
            const bool all = A.formant != 0.0f || B.formant != 0.0f;                 // (the tone moves by itself: the lines that stay change level too)
            flat = ! shaped;
            int k = 0; const double nyq = kTwoPi * 0.46, il = 1.0 / std::max (1, len), quiet = e * 1.0e-8;
            for (int i = 0; i < Z.P; ++i)
            {
                const cf al = A.c[0][(size_t) i], ar = A.c[1][(size_t) i], bl = B.c[0][(size_t) i], br = B.c[1][(size_t) i];
                if (std::norm (al) + std::norm (ar) + std::norm (bl) + std::norm (br) < quiet) continue;
                if (! all && (still[0] || Z.n[0][(size_t) i] == 0) && (still[1] || Z.n[1][(size_t) i] == 0) && (still[2] || Z.n[2][(size_t) i] == 0)) continue;   // a line that does not move
                const double w0 = lineW (Z, i, wa), w1 = lineW (Z, i, wb), v0 = lineW (Z, i, na), v1 = lineW (Z, i, nb), q0 = lineW (Z, i, p), r0 = lineW (Z, i, pn);
                const double ga = (w1 - w0) * il, gb = (v1 - v0) * il, wa0 = w0 + 16.0 * ga, va0 = v0 + 16.0 * gb;
                sy.v[2][(size_t) k] = (float) std::cos (wa0); sy.v[3][(size_t) k] = (float) std::sin (wa0); sy.v[6][(size_t) k] = (float) std::cos (va0); sy.v[7][(size_t) k] = (float) std::sin (va0);
                { const float x = (float) (32.0 * ga), y = (float) (32.0 * gb); const float nx = 1.0f / std::sqrt (1.0f + x * x), ny = 1.0f / std::sqrt (1.0f + y * y); sy.g[0][(size_t) k] = nx; sy.g[1][(size_t) k] = x * nx; sy.g[2][(size_t) k] = ny; sy.g[3][(size_t) k] = y * ny; }
                const bool audible = std::fabs (v0) < nyq && std::fabs (v1) < nyq && std::fabs (v0) > 1.0e-3;      // past the top, or below hearing: only taken away
                sy.v[0][(size_t) k] = (float) std::cos (q0); sy.v[1][(size_t) k] = (float) std::sin (q0); sy.v[4][(size_t) k] = audible ? (float) std::cos (r0) : 0.0f; sy.v[5][(size_t) k] = audible ? (float) std::sin (r0) : 0.0f;
                if (shaped) { const float x = level (tone[0], A, w0, v0), y = level (tone[1], B, w1, v1); sy.h[0][(size_t) k] = x; sy.h[1][(size_t) k] = (y - x) * (float) il; }
                const float g = (float) il; const cf sl = (bl - al) * g, sr2 = (br - ar) * g;
                sy.v[8][(size_t) k] = al.real(); sy.v[9][(size_t) k] = al.imag(); sy.v[10][(size_t) k] = ar.real(); sy.v[11][(size_t) k] = ar.imag();
                sy.v[12][(size_t) k] = sl.real(); sy.v[13][(size_t) k] = sl.imag(); sy.v[14][(size_t) k] = sr2.real(); sy.v[15][(size_t) k] = sr2.imag();
                ++k;
            }
            for (int u = k; u < k + 8; ++u) { for (auto& x : sy.v) x[(size_t) u] = 0.0f; sy.h[0][(size_t) u] = sy.h[1][(size_t) u] = 0.0f; }      // silent padding for the last group of eight
            sy.P = k; synPos = 0;
        }

        // the stretch from frame k - 1 to frame k (centres (k-1) H and k H); frame k has just been made
        void startInterval (int64_t k)
        {
            const Frame& B = frames[(size_t) (k & 1)]; const Frame& A = frames[(size_t) ((k & 1) ^ 1)];
            ivA = &A; ivB = &B; const int64_t t0 = (k - 1) * H, c = cutAt[(size_t) (k & 1)];
            split = -1; synOn = false; fadeAt = -1;
            if (B.live && A.live && c == kNever && A.lat == B.lat) { setup (lat[(size_t) B.lat], A.th, A.tn, A.w, B.w, A.wn, B.wn, A, B, H); synOn = true; return; }
            split = B.live ? (int) std::clamp<int64_t> (c == kNever ? 0 : c - t0, 0, H) : H;
            if (A.live && split > 0) { setup (lat[(size_t) A.lat], A.th, A.tn, A.w, A.w, A.wn, A.wn, A, A, split); synOn = true; fadeAt = split; }
        }

        void playSample (int64_t p)
        {
            const int i = (int) (p % H); const size_t k = dif[0].size() - 1; float l = 0.0f, r = 0.0f;
            if (i == split)
            {
                synOn = false; fadeAt = -1;
                if (ivB->live && split < H)
                {
                    double z[D]; for (int j = 0; j < D; ++j) z[j] = ivB->th[j] - ivB->w[j] * (double) (H - split);
                    double z2[D]; for (int j = 0; j < D; ++j) z2[j] = ivB->tn[j] - ivB->wn[j] * (double) (H - split);
                    setup (lat[(size_t) ivB->lat], z, z2, ivB->w, ivB->w, ivB->wn, ivB->wn, *ivB, *ivB, H - split); synOn = true;
                }
            }
            if (synOn && sy.P > 0)
            {
                if (synPos % 32 == 0) retune();
                run (l, r); ++synPos; until = p + 40;
                if (fadeAt >= 0) { const float g = std::min (1.0f, (float) (fadeAt - i) / (float) (0.004 * fs)); l *= g; r *= g; }
            }
            dif[0][(size_t) p & k] = l; dif[1][(size_t) p & k] = r;
        }

        // the lines' speeds glide from frame to frame: every 32 samples each step is turned a little
        void retune()
        {
            if (synPos == 0 || ! glide) return;
            float* __restrict a = sy.v[2].data(); float* __restrict b = sy.v[3].data(); float* __restrict c = sy.v[6].data(); float* __restrict d = sy.v[7].data();
            const float* __restrict ea = sy.g[0].data(); const float* __restrict eb = sy.g[1].data(); const float* __restrict ec = sy.g[2].data(); const float* __restrict ed = sy.g[3].data();
            for (int i = 0; i < sy.P; ++i)
            {
                const float x = a[i] * ea[i] - b[i] * eb[i], y = c[i] * ec[i] - d[i] * ed[i];
                b[i] = a[i] * eb[i] + b[i] * ea[i]; a[i] = x; d[i] = c[i] * ed[i] + d[i] * ec[i]; c[i] = y;
            }
        }

        inline void run (float& outL, float& outR)
        {
            const int P = sy.P; float* __restrict zr = sy.v[0].data(); float* __restrict zi = sy.v[1].data(); const float* __restrict dr = sy.v[2].data(); const float* __restrict di = sy.v[3].data();
            float* __restrict yr = sy.v[4].data(); float* __restrict yi = sy.v[5].data(); const float* __restrict er = sy.v[6].data(); const float* __restrict ei = sy.v[7].data();
            float* __restrict a = sy.v[8].data(); float* __restrict b = sy.v[9].data(); float* __restrict c = sy.v[10].data(); float* __restrict d = sy.v[11].data();
            const float* __restrict sa = sy.v[12].data(); const float* __restrict sb = sy.v[13].data(); const float* __restrict sc = sy.v[14].data(); const float* __restrict sd = sy.v[15].data();
            constexpr int W = 8; float l[W] = {}, r[W] = {};
            if (! flat)      // the new lines have a level of their own
            {
                const float* __restrict yy = sy.v[4].data(); const float* __restrict yi2 = sy.v[5].data(); const float* __restrict aa = sy.v[8].data(); const float* __restrict bb = sy.v[9].data();
                const float* __restrict cc = sy.v[10].data(); const float* __restrict dd = sy.v[11].data(); float* __restrict hh = sy.h[0].data(); const float* __restrict hs = sy.h[1].data();
                for (int i = 0; i < P; i += W)
                {
                    float q[W];
                    for (int k = 0; k < W; ++k) q[k] = hh[i + k] - 1.0f;
                    for (int k = 0; k < W; ++k) l[k] += q[k] * (aa[i + k] * yy[i + k] - bb[i + k] * yi2[i + k]);
                    for (int k = 0; k < W; ++k) r[k] += q[k] * (cc[i + k] * yy[i + k] - dd[i + k] * yi2[i + k]);
                    for (int k = 0; k < W; ++k) hh[i + k] += hs[i + k];
                }
            }
            for (int i = 0; i < P; i += W)            // (the arrays are padded, and the padding holds silent lines)
            {
                // one short loop per job, so every compiler makes four or eight lines at a time of it
                float x[W], y[W], t[W];
                for (int k = 0; k < W; ++k) x[k] = yr[i + k] - zr[i + k];
                for (int k = 0; k < W; ++k) y[k] = yi[i + k] - zi[i + k];
                for (int k = 0; k < W; ++k) l[k] += a[i + k] * x[k] - b[i + k] * y[k];
                for (int k = 0; k < W; ++k) r[k] += c[i + k] * x[k] - d[i + k] * y[k];
                for (int k = 0; k < W; ++k) a[i + k] += sa[i + k];
                for (int k = 0; k < W; ++k) b[i + k] += sb[i + k];
                for (int k = 0; k < W; ++k) c[i + k] += sc[i + k];
                for (int k = 0; k < W; ++k) d[i + k] += sd[i + k];
                for (int k = 0; k < W; ++k) t[k] = zr[i + k] * dr[i + k] - zi[i + k] * di[i + k];
                for (int k = 0; k < W; ++k) zi[i + k] = zr[i + k] * di[i + k] + zi[i + k] * dr[i + k];
                for (int k = 0; k < W; ++k) zr[i + k] = t[k];
                for (int k = 0; k < W; ++k) t[k] = yr[i + k] * er[i + k] - yi[i + k] * ei[i + k];
                for (int k = 0; k < W; ++k) yi[i + k] = yr[i + k] * ei[i + k] + yi[i + k] * er[i + k];
                for (int k = 0; k < W; ++k) yr[i + k] = t[k];
            }
            for (int k = 0; k < W; ++k) { outL += l[k]; outR += r[k]; }
        }

        float tone[2][kTone] = {}; std::array<float, 19> toneW {}; std::array<float, kTone> toneHz {}; bool flat = true;
        double sr = 48000, fs = 24000, fmax = 9000;
        int M = 2, H = 1200, Wh = 2400, slack = 720, taps = 65, half = 32, L = 0;
        ChordParams cur;
        std::vector<float> fir, ring[2], low[2], dif[2], win, trackW, lam, pr1, pr2, pr3;
        detail::Fft fft, tfft;
        std::vector<Cx> specX, specW, specW0, specT; std::vector<Cx>* wspec = &specW0;
        Lattice lat[2], tl; Frame frames[2]; Synth sy;
        std::vector<float> bandR, bandI; std::vector<cf> rhs[2]; int work = 0; std::vector<Cand> cand;
        float occ[2600][8]; uint8_t occN[2600];
        double tw[kMaxT], mw[kMaxP]; int perm[kMaxP], tperm[kMaxT];
        Hist hist[kHist]; int64_t nHist = 0, cuts[kCuts], cutAt[2] = { kNever, kNever }; int nCut = 0;
        int64_t wp = 0, q = 0, frame = 0, cutIn = kNever, until = 0;
        int stage = -1, rest = 0, row = 0, lo = 0, hi = 0, nn = 0, curLat = 0, dead = 0, delta = 720, lenT = 3000, split = -1, synPos = 0, fadeAt = -1;
        int slot[D] = { -1, -1, -1 }, newSlot[D] = { 0, 0, 0 };
        double w[D] = { 0, 0, 0 }, nom[D] = { 0, 0, 0 }, sumW = 1;
        bool fresh = true, needLat = true, needTrk = true, synOn = false, glide = false;
        const Frame *ivA = nullptr, *ivB = nullptr;
        float mixSm = 1, fB = 0, sB = 0, fH = 0, sH = 0, hp = 0;
    };
}
