#pragma once

// Masquerade engine: NPC variants from one voice actor. Plain C++17, no JUCE.
//
// The voice is a phase vocoder (N = 2048 at 44.1 / 48 kHz, 4096 to 96 kHz; hop N/4; sqrt-Hann;
// zero-phase frames) that shifts the PITCH by moving each spectral peak's region (Laroche-Dolson
// peak shifting with identity phase locking; the peak's frequency is measured from two frames one
// hop apart and its phase advanced at the new frequency) and keeps or moves the FORMANTS with a
// cepstral spectral envelope (lifted onto the harmonic peaks by a max filter, liftered at 0.75 of
// the pitch period): every bin's excitation |X(k)| / E(k) lands at k' and takes the envelope
// E(k' / formant ratio). Speaking RATE (takes only) changes the analysis hop: vowels stretch more
// than consonants (S, T, breaths keep about their length), pitch stays.
// Unvoiced frames (S, T, breaths, plosive onsets) are not pitch-shifted: their regions above
// 1.5 kHz keep the input's phases and magnitudes (only the S Follow share of the formant shift and
// half the tone tilt move them), so bursts are not smeared. Breath adds envelope-shaped noise in
// voiced frames and softens the upper harmonics; Tone tilts the spectrum about 1 kHz; Intonation
// scales the f0 contour about the line's median; Pitch Drift and Timing Jitter are smooth bounded
// seeded wobbles (at most 25 cents and 12 ms). Loudness: the K-weighted speech power of the output
// follows the input's (1.5 s averages over active frames; takes are then matched exactly with an
// integrated BS.1770 measure). Output gain, then a 1.5 ms look-ahead limiter at the Ceiling.
//
// Live insert latency (constant, reported): N + 12 ms (jitter room) + the limiter's 1.5 ms
// (48 kHz: 2048 + 576 + 72 = 2696 samples, 56.2 ms). With nothing to do (Pitch 0, Formant 0,
// Breath 0, Tone 0, Intonation 100, Jitter 0, Drift 0, Output 0 dB, under the ceiling) the live
// output is the input delayed, bit for bit (a 20 ms crossfade to and from the vocoder).
// No allocation in process(). Takes are rendered by renderTake / renderTakes (render thread).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "MasqueradeAnalysis.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace mum
{
    constexpr int MaxCh = 8;

    // bounded smooth wobble in -1..1 (three seeded sines)
    struct Wobble
    {
        double f[3] {}, ph[3] {}, a[3] { 0.55, 0.30, 0.15 };
        void seed (uint32_t s, double lo0, double hi0, double lo1, double hi1, double lo2, double hi2)
        {
            sk::Rng r; r.seed (s);
            const double lo[3] = { lo0, lo1, lo2 }, hi[3] = { hi0, hi1, hi2 };
            for (int i = 0; i < 3; ++i) { f[i] = r.range (lo[i], hi[i]); ph[i] = r.range (0.0, kTwoPi); }
        }
        double at (double t) const
        {
            double v = 0; for (int i = 0; i < 3; ++i) v += a[i] * std::sin (kTwoPi * f[i] * t + ph[i]);
            return v;
        }
    };

    //==========================================================================
    // The frame engine (shared by the live insert and the take renderer).
    class Voicer
    {
    public:
        static constexpr double kSplitHz = 1500.0;   // unvoiced frames: regions above this pass through
        static constexpr double kNoise = 1.0, kSoften = 0.6;   // Breath 100 %: noise at 1.0 x the envelope at 1 kHz (rising 6 dB / oct to 6 kHz), upper harmonics -8 dB

        void prepare (double sampleRate, int frameSize)
        {
            sp.prepare (sampleRate, frameSize);
            const int N = sp.N, half = sp.half;
            zr.assign ((size_t) N, 0.0); zi.assign ((size_t) N, 0.0);
            mid0.assign ((size_t) half + 1, 0.0); mid1.assign ((size_t) half + 1, 0.0);
            pR.assign ((size_t) half + 1, 0.0); pI.assign ((size_t) half + 1, 0.0);
            for (int c = 0; c < MaxCh; ++c)
            {
                Ch& h = ch[c];
                for (auto* v : { &h.mag, &h.ph1, &h.x0r, &h.x0i, &h.x1r, &h.x1i, &h.lg, &h.env, &h.phRef, &h.yr, &h.yi })
                    v->assign ((size_t) half + 1, 0.0);
                h.peaks.assign ((size_t) half + 1, 0);
                h.region.assign ((size_t) half + 1, 0);
            }
            breathShape.assign ((size_t) half + 1, 0.0); noiseShape.assign ((size_t) half + 1, 0.0);
            for (int k = 0; k <= half; ++k)
            {
                const double hz = k * sp.binHz;
                double s = 0.0;
                if (hz > 300.0) { const double t = std::clamp (std::log2 (hz / 300.0) / std::log2 (2000.0 / 300.0), 0.0, 1.0); s = t * t * (3 - 2 * t); }
                if (hz > 7000.0) s *= std::max (0.3, 1.0 - 0.7 * std::log2 (hz / 7000.0) / std::log2 (12000.0 / 7000.0));
                breathShape[(size_t) k] = s;
                // the glottal noise source is flatter than the harmonics (about +6 dB / oct against them)
                noiseShape[(size_t) k] = s * std::clamp (hz / 1000.0, 0.3, 6.0);
            }
            toneV.assign ((size_t) half + 1, 1.0); toneU.assign ((size_t) half + 1, 1.0);
            kSplit = (int) std::ceil (kSplitHz / sp.binHz);
            kHigh = (int) std::ceil (4000.0 / sp.binHz);
            cls.prepare (sp.H / sp.sr);
            reset();
        }

        void reset()
        {
            for (int c = 0; c < MaxCh; ++c) { std::fill (ch[c].phRef.begin(), ch[c].phRef.end(), 0.0); ch[c].lnScale = 0.0; }
            cls.reset();
            f0h[0] = f0h[1] = f0h[2] = 0.0; nf0 = 0;
            refInit = false; wasVoiced = false; refLg = 0.0; corrSt = 0.0;
            avgIn = avgOut = 0.0; matchInit = false; gCur = 1.0;
            lastR = 1.0;
            rng.seed (set.seed ^ 0xb5297a4du);
        }

        // the take's settings (the live insert calls this when they change; the state stays)
        void setTake (const TakeSettings& s)
        {
            const bool newSeed = s.seed != set.seed;
            set = s;
            formantRatio = 1.0 + s.formantPct / 100.0;
            sRatio = std::pow (formantRatio, s.sFollow / 100.0);
            breath = s.breath / 100.0;
            const double tilt = s.tone / 100.0 * 4.0;     // dB / octave about 1 kHz
            for (int k = 0; k <= sp.half; ++k)
            {
                const double hz = std::max (125.0, k * sp.binHz);
                const double db = std::clamp (tilt * std::log2 (hz / 1000.0), -15.0, 12.0);
                toneV[(size_t) k] = std::pow (10.0, db / 20.0);
                toneU[(size_t) k] = std::pow (10.0, 0.5 * db / 20.0);
            }
            drift.seed (mix32 (s.seed ^ 0x68e31da4u), 0.3, 0.9, 1.1, 2.3, 3.0, 5.5);
            if (newSeed) rng.seed (s.seed ^ 0xb5297a4du);
        }
        void setFixedRef (double f0Hz) { fixedRefLg = f0Hz > 0.0 ? std::log2 (f0Hz) : 0.0; }

        // One frame. cur[i] / prev[i]: N raw samples of channel i centred on the analysis position and
        // one hop before it; out[i]: N samples to overlap-add (windowed, scaled). Returns the features.
        FrameFeatures frame (const double* const* cur, const double* const* prev, int nch, PitchResult pr,
                             double tOut, bool exactHop, double* const* out)
        {
            const int N = sp.N, half = sp.half, H = sp.H;
            const double* w = sp.win.data();
            // ---- analysis: cur + i * prev in one FFT per channel ----
            double Er = 0, Ehf = 0, kin = 0;
            const int k3k = (int) std::ceil (3000.0 / sp.binHz);
            double* midR = mid0.data(); double* midI = mid1.data();
            for (int k = 0; k <= half; ++k) { midR[k] = 0.0; midI[k] = 0.0; }
            for (int c = 0; c < nch; ++c)
            {
                Ch& h = ch[c];
                for (int i = 0; i < N; ++i)
                {
                    const int j = (i + half) & (N - 1);
                    zr[(size_t) j] = cur[c][i] * w[i];
                    zi[(size_t) j] = prev[c][i] * w[i];
                }
                sp.fft.run (zr.data(), zi.data(), false);
                for (int k = 0; k <= half; ++k)
                {
                    const int m = (N - k) & (N - 1);
                    const double ar = zr[(size_t) k], ai = zi[(size_t) k], br = zr[(size_t) m], bi = -zi[(size_t) m];   // Z(k), conj Z(N-k)
                    const double x1r = 0.5 * (ar + br), x1i = 0.5 * (ai + bi);
                    const double dr = ar - br, di = ai - bi;                                // X0 = (Z - conj Z(N-k)) / 2i
                    h.x0r[(size_t) k] = 0.5 * di; h.x0i[(size_t) k] = -0.5 * dr;
                    h.x1r[(size_t) k] = x1r; h.x1i[(size_t) k] = x1i;
                    const double p = x1r * x1r + x1i * x1i;
                    h.mag[(size_t) k] = std::sqrt (p);
                    h.lg[(size_t) k] = 0.5 * std::log (p + 1e-24);
                    kin += p * sp.kw[(size_t) k];
                    midR[k] += x1r; midI[k] += x1i;
                }
            }
            const double invC = 1.0 / std::max (1, nch);
            for (int k = 1; k <= half; ++k)
            {
                const double p = (midR[k] * midR[k] + midI[k] * midI[k]) * invC * invC;
                Er += p; if (k >= k3k) Ehf += p;
            }
            if (sumW2 == 0.0) for (int i = 0; i < N; ++i) sumW2 += w[i] * w[i];
            FrameFeatures ff;
            ff.levelDb = dbp (2.0 * Er / (N * sumW2));
            ff.hf = Er > 1e-30 ? Ehf / Er : 0.0;
            ff.f0 = pr.f0; ff.r = pr.r;
            cls.classify (ff);
            const bool voiced = ff.cls == fcVoiced, unvoiced = ff.cls == fcUnvoiced, active = ff.cls != fcQuiet;
            // a voiced frame with a lot of top (an S running into a vowel): its regions above 4 kHz pass through
            const bool mixed = ff.cls != fcUnvoiced && ff.hf > 0.12;

            // ---- pitch ratio for this frame ----
            double corrTarget = 0.0;
            if (voiced)
            {
                f0h[nf0 % 3] = ff.f0; ++nf0;
                const double a = f0h[0], b = f0h[1], c3 = f0h[2];
                const double med = nf0 >= 3 ? std::max (std::min (a, b), std::min (std::max (a, b), c3)) : ff.f0;
                const double lgf = std::log2 (std::max (40.0, med));
                if (fixedRefLg != 0.0) refLg = fixedRefLg;
                else if (! refInit) { refLg = lgf; refInit = true; }
                else refLg += (lgf - refLg) * std::min (1.0, (H / sp.sr) / 2.0);
                if (set.intonation != 100.0f)
                    corrTarget = std::clamp (12.0 * (set.intonation / 100.0 - 1.0) * (lgf - refLg), -7.0, 7.0);
                // smoothed while the voice runs on; the first voiced frame after a gap starts at its target
                corrSt = set.intonation != 100.0f ? (wasVoiced ? 0.5 * corrSt + 0.5 * corrTarget : corrTarget) : 0.0;
            }
            else corrSt *= 0.8;
            wasVoiced = voiced;
            if (set.intonation == 100.0f) corrSt = 0.0;
            const double cents = set.drift > 0.0f ? set.drift / 100.0 * 25.0 * drift.at (tOut) : 0.0;
            const double st = (double) set.pitchSt + corrSt + cents / 100.0;
            const double r = st == 0.0 ? 1.0 : std::pow (2.0, st / 12.0);
            lastR = r;
            const bool passAll = exactHop && r == 1.0;

            // ---- envelopes (two channels per cepstrum) ----
            const int hw = sp.maxHalfWidthFor (ff.f0, voiced), qc = sp.lifterFor (ff.f0, voiced);
            for (int c = 0; c < nch; c += 2)
                sp.envelope2 (ch[c].lg.data(), c + 1 < nch ? ch[c + 1].lg.data() : nullptr,
                              ch[c].env.data(), c + 1 < nch ? ch[c + 1].env.data() : nullptr, hw, qc);

            // ---- synthesis per channel ----
            const double maxLn = 2.763;   // corrections bounded to +-24 dB
            const double dphiBin = kTwoPi * H / N;
            double kout = 0.0;
            for (int c = 0; c < nch; ++c)
            {
                Ch& h = ch[c];
                std::fill (h.yr.begin(), h.yr.end(), 0.0); std::fill (h.yi.begin(), h.yi.end(), 0.0);
                const double* E = h.env.data();
                auto envAt = [&] (double b) -> double
                {
                    if (b <= 0.0) return E[0];
                    if (b >= half) return E[half];
                    const int k0 = (int) b; const double fr = b - k0;
                    return E[k0] + (E[k0 + 1] - E[k0]) * fr;
                };
                auto gainOf = [&] (int kSrc, int kd, double fRatio, bool pass) -> double
                {
                    const double ln = std::clamp ((fRatio == 1.0 && kd == kSrc ? 0.0 : envAt (kd / fRatio) - E[kSrc]), -maxLn, maxLn);
                    double g = std::exp (ln) * (pass ? toneU[(size_t) kd] : toneV[(size_t) kd]);
                    if (voiced && breath > 0.0) g *= 1.0 - kSoften * breath * breathShape[(size_t) kd];
                    return g;
                };
                for (int k = 0; k <= half; ++k) h.ph1[(size_t) k] = std::atan2 (h.x1i[(size_t) k], h.x1r[(size_t) k]);

                if (passAll)
                {
                    for (int k = 0; k <= half; ++k)
                    {
                        const bool pass = (unvoiced && k >= kSplit) || (mixed && k >= kHigh);
                        const double g = gainOf (k, k, pass ? sRatio : formantRatio, pass);
                        h.yr[(size_t) k] = h.x1r[(size_t) k] * g; h.yi[(size_t) k] = h.x1i[(size_t) k] * g;
                        h.phRef[(size_t) k] = h.ph1[(size_t) k];
                    }
                }
                else
                {
                    // peaks and their regions
                    double mx = 0; for (int k = 0; k <= half; ++k) mx = std::max (mx, h.mag[(size_t) k]);
                    const double thr = mx * 1e-4;
                    int np = 0;
                    double eRef = 0.0;
                    const double* M = h.mag.data();
                    for (int k = 2; k <= half - 2; ++k)
                        if (M[k] > thr && M[k] > M[k - 1] && M[k] >= M[k + 1] && M[k] > M[k - 2] && M[k] >= M[k + 2]) h.peaks[(size_t) np++] = k;
                    if (np == 0) { h.peaks[0] = 1; np = 1; }
                    // phRef for the next frame starts as each bin's free advance
                    double* newRef = h.lg.data();   // lg is free now: reuse as scratch
                    for (int k = 0; k <= half; ++k) newRef[k] = princarg (h.phRef[(size_t) k] + dphiBin * k);
                    int lo = 0;
                    for (int p = 0; p < np; ++p)
                    {
                        const int kp = h.peaks[(size_t) p];
                        int hi = half;
                        if (p + 1 < np)
                        {
                            const int kn = h.peaks[(size_t) p + 1];
                            int at = kp + 1; double mn = M[at];
                            for (int k = kp + 1; k < kn; ++k) if (M[k] < mn) { mn = M[k]; at = k; }
                            hi = at - 1 < kp ? kp : at - 1;
                        }
                        const bool pass = (unvoiced && kp >= kSplit) || (mixed && kp >= kHigh);
                        if (pass)
                        {
                            for (int k = lo; k <= hi; ++k)
                            {
                                const double g = gainOf (k, k, sRatio, true);
                                pR[(size_t) k] += h.x1r[(size_t) k] * g; pI[(size_t) k] += h.x1i[(size_t) k] * g;
                                newRef[k] = h.ph1[(size_t) k];
                            }
                        }
                        else
                        {
                            // the peak's true frequency from the two frames one hop apart
                            const double ph0 = std::atan2 (h.x0i[(size_t) kp], h.x0r[(size_t) kp]);
                            const double omegaBin = kTwoPi * kp / N;
                            const double om = omegaBin + princarg (h.ph1[(size_t) kp] - ph0 - omegaBin * H) / H;
                            const double kTrue = om * N / kTwoPi;
                            // the region moves by a fractional number of bins, so the frame's partial sits exactly
                            // at r times its frequency (an integer move leaves it up to half a bin off its phase
                            // advance, and overlapping frames then partly cancel)
                            const double shift = (r - 1.0) * kTrue;
                            const int kd = std::clamp ((int) std::lround (r * kTrue), 0, half);
                            const double phS = h.phRef[(size_t) kd] + r * om * H;
                            const double phP = h.ph1[(size_t) kp];
                            const double cS = std::cos (phS), sS = std::sin (phS);
                            for (int k = lo; k <= hi; ++k) { const double g0 = gainOf (k, k, formantRatio, false) * h.mag[(size_t) k]; eRef += g0 * g0; }
                            const int kkLo = std::max (0, (int) std::ceil (lo + shift - 0.5)), kkHi = std::min (half, (int) std::floor (hi + shift + 0.5));
                            for (int kk = kkLo; kk <= kkHi; ++kk)
                            {
                                const double u = std::clamp (kk - shift, (double) lo, (double) hi);
                                const int k0 = std::min ((int) u, hi), k1 = std::min (k0 + 1, hi);
                                const double fr = u - k0;
                                // the phase-locked source values (relative to the peak), interpolated as complex numbers
                                const double a0 = h.ph1[(size_t) k0] - phP, a1 = h.ph1[(size_t) k1] - phP;
                                const double zr0 = h.mag[(size_t) k0] * std::cos (a0), zi0 = h.mag[(size_t) k0] * std::sin (a0);
                                const double zr1 = h.mag[(size_t) k1] * std::cos (a1), zi1 = h.mag[(size_t) k1] * std::sin (a1);
                                const double zrr = zr0 + (zr1 - zr0) * fr, zii = zi0 + (zi1 - zi0) * fr;
                                const double ln = std::clamp (envAt (kk / formantRatio) - envAt (u), -maxLn, maxLn);
                                double g = std::exp (ln) * toneV[(size_t) kk];
                                if (voiced && breath > 0.0) g *= 1.0 - kSoften * breath * breathShape[(size_t) kk];
                                h.yr[(size_t) kk] += g * (zrr * cS - zii * sS); h.yi[(size_t) kk] += g * (zrr * sS + zii * cS);
                                newRef[kk] = princarg (phS);
                            }
                        }
                        lo = hi + 1;
                    }
                    for (int k = 0; k <= half; ++k) h.phRef[(size_t) k] = newRef[k];
                    // the shifted part keeps the energy it would have had unshifted (a voice does not get
                    // quieter when it is higher: the sparser harmonics would otherwise lose about 1/r of it)
                    double eProd = 0.0;
                    for (int k = 0; k <= half; ++k) eProd += h.yr[(size_t) k] * h.yr[(size_t) k] + h.yi[(size_t) k] * h.yi[(size_t) k];
                    const double lnS = eProd > 1e-30 && eRef > 1e-30 ? std::clamp (0.5 * std::log (eRef / eProd), -0.7, 0.7) : 0.0;
                    h.lnScale = 0.5 * h.lnScale + 0.5 * lnS;
                    const double scl = std::exp (h.lnScale);
                    for (int k = 0; k <= half; ++k)
                    {
                        h.yr[(size_t) k] = h.yr[(size_t) k] * scl + pR[(size_t) k]; h.yi[(size_t) k] = h.yi[(size_t) k] * scl + pI[(size_t) k];
                        pR[(size_t) k] = 0.0; pI[(size_t) k] = 0.0;
                    }
                }
                // breath: envelope-shaped noise in voiced frames
                if (voiced && breath > 0.0)
                {
                    const double amp = kNoise * breath;
                    for (int k = 1; k < half; ++k)
                    {
                        const double s = noiseShape[(size_t) k];
                        const double th = kTwoPi * rng.uni();
                        if (s <= 0.0) continue;
                        const double m = amp * s * std::exp (std::clamp (envAt (k / formantRatio), -60.0, 20.0)) * toneV[(size_t) k];
                        h.yr[(size_t) k] += m * std::cos (th); h.yi[(size_t) k] += m * std::sin (th);
                    }
                }
                h.yi[0] = 0.0; h.yi[(size_t) half] = 0.0;
                for (int k = 0; k <= half; ++k) kout += (h.yr[(size_t) k] * h.yr[(size_t) k] + h.yi[(size_t) k] * h.yi[(size_t) k]) * sp.kw[(size_t) k];
            }

            // ---- loudness: output speech power follows the input's ----
            if (set.match)
            {
                if (active && kin > 1e-14)
                {
                    if (! matchInit) { avgIn = kin; avgOut = std::max (kout, 1e-30); matchInit = true; }
                    const double a = std::min (1.0, (H / sp.sr) / 1.5);
                    avgIn += (kin - avgIn) * a; avgOut += (kout - avgOut) * a;
                }
                const double gt = matchInit ? std::clamp (std::sqrt (avgIn / std::max (avgOut, 1e-30)), 0.25, 4.0) : 1.0;
                gCur += (gt - gCur) * std::min (1.0, (H / sp.sr) / 0.25);
            }
            else gCur = 1.0;
            lastKin = kin; lastKout = kout * gCur * gCur;

            // ---- inverse, two channels per FFT ----
            const double sc = 0.5 / N * gCur;
            for (int c = 0; c < nch; c += 2)
            {
                const Ch& a = ch[c];
                const bool two = c + 1 < nch;
                for (int k = 0; k <= half; ++k)
                {
                    double re = a.yr[(size_t) k], im = a.yi[(size_t) k];
                    if (two) { re -= ch[c + 1].yi[(size_t) k]; im += ch[c + 1].yr[(size_t) k]; }
                    zr[(size_t) k] = re; zi[(size_t) k] = im;
                }
                for (int k = 1; k < half; ++k)
                {
                    // Y(N-k) = conj (A(k)) + i conj (B(k))
                    double re = a.yr[(size_t) k], im = -a.yi[(size_t) k];
                    if (two) { re += ch[c + 1].yi[(size_t) k]; im += ch[c + 1].yr[(size_t) k]; }
                    zr[(size_t) (N - k)] = re; zi[(size_t) (N - k)] = im;
                }
                sp.fft.run (zr.data(), zi.data(), true);
                for (int i = 0; i < N; ++i)
                {
                    const int j = (i + half) & (N - 1);
                    out[c][i] = zr[(size_t) j] * w[i] * sc;
                    if (two) out[c + 1][i] = zi[(size_t) j] * w[i] * sc;
                }
            }
            return ff;
        }

        double matchDb() const { return 20.0 * std::log10 (std::max (gCur, 1e-9)); }
        double inPowerDb() const { return matchInit ? -0.691 + dbp (avgIn) : -100.0; }
        double lastPitchSt() const { return 12.0 * std::log2 (lastR); }
        const Spectral& spectral() const { return sp; }
        const TakeSettings& settings() const { return set; }

    private:
        struct Ch
        {
            std::vector<double> mag, ph1, x0r, x0i, x1r, x1i, lg, env, phRef, yr, yi;
            std::vector<int> peaks, region;
            double lnScale = 0.0;
        };
        Spectral sp;
        Ch ch[MaxCh];
        std::vector<double> zr, zi, mid0, mid1, pR, pI, breathShape, noiseShape, toneV, toneU;
        Classifier cls;
        TakeSettings set;
        Wobble drift;
        sk::Rng rng;
        double formantRatio = 1.0, sRatio = 1.0, breath = 0.0, sumW2 = 0.0;
        int kSplit = 64, kHigh = 171;
        double f0h[3] {}; int nf0 = 0;
        bool refInit = false, wasVoiced = false; double refLg = 0.0, fixedRefLg = 0.0, corrSt = 0.0;
        double avgIn = 0, avgOut = 0, gCur = 1.0, lastKin = 0, lastKout = 0, lastR = 1.0; bool matchInit = false;
    };

    //==========================================================================
    // The plugin engine: take playback, ARM INPUT, and the live insert.
    class Dsp
    {
    public:
        static constexpr int SLOTS = 1 + kMaxTakes;     // slot 0: your line, 1..16: the takes
        static constexpr double kSourceSeconds = 8.0;   // longest line (loads and ARM INPUT)
        static constexpr double kSlotSeconds = 12.0;    // longest take (8 s at 0.7x is 11.4 s)
        static constexpr int kHist = 128;

        struct View
        {
            // the live insert, now
            bool live = false, neutral = true;
            float inF0 = 0, pitchSt = 0, levelDb = -120, matchDb = 0, limitDb = 0, outLevel = 0;
            uint8_t cls = fcQuiet;
            int liveTake = 0;
            // the last kHist frames of the live insert (oldest first): f0 (Hz, 0 none), class, input level dB, applied pitch st
            std::array<float, kHist> histF0 {}, histLevel {}, histPitch {};
            std::array<uint8_t, kHist> histCls {};
            // takes and playback
            bool playing = false, armed = false, recording = false, hasSource = false;
            int playSlot = 0, captures = 0, memVersion = 0, takesInMemory = 0;
            float playPos = 0, sourceSeconds = 0, recProgress = 0;
            std::array<float, kMaxTakes> takeSeconds {};
            // latency
            int latency = 0; float latencyMs = 0;
            uint32_t serial = 0;
        };

        Dsp() { for (int i = 0; i < kNumParams; ++i) { last[i] = -1e30f; cur[i] = kParams[i].def; } }

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            N = frameSizeFor (sr); H = N / 4; half = N / 2;
            Jmax = (int) std::lround (kJitterMaxSeconds * sr);
            coreLatency = N + Jmax;
            voicer.prepare (sr, N);
            limiter.prepare (sr, 1.5);
            latency = coreLatency + limiter.latency();
            ringSize = nextPow2 (2 * N + 2 * Jmax + 2 * H + 64); rMask = ringSize - 1;
            for (int c = 0; c < MaxCh; ++c) { ring[c].assign ((size_t) ringSize, 0.0); ola[c].assign ((size_t) nextPow2 (2 * N), 0.0); fc[c].assign ((size_t) N, 0.0); fp[c].assign ((size_t) N, 0.0); fo[c].assign ((size_t) N, 0.0); }
            oMask = (int) ola[0].size() - 1;
            dec.prepare (sr);
            decSize = nextPow2 ((2 * N + 2 * Jmax) / dec.D + (int) (0.05 * dec.dsr) + 256); dMask = decSize - 1;
            dring.assign ((size_t) decSize, 0.0);
            rbuf.reserve (1024);
            cap = (int) (kSlotSeconds * sr);
            mAudio.assign ((size_t) SLOTS * (size_t) cap, 0.0f);
            mMeta.assign ((size_t) SLOTS * 3, 0.0f);
            capture.prepare (sr, kSourceSeconds);
            xfStep = 1.0 / (0.02 * sr);
            corrStep = 1.0 / (0.2 * sr);
            kdS.setShelf (sr); kdH.setHp (sr); kwS.setShelf (sr); kwH.setHp (sr);
            gStep = std::exp (-1.0 / (0.01 * sr));
            for (int i = 0; i < kNumParams; ++i) last[i] = -1e30f;
            reset();
        }

        void reset()
        {
            limiter.reset(); capture.reset();
            resetLive();
            playing = false; playPos = 0; playSlot = 0;
            outLvl = 0.0;
        }

        int getLatencySamples() const { return latency; }
        void setOutput (sk::OutMode m, double) { outMode = m; }
        void regenerate (unsigned int) {}       // the takes come from the Seed parameter (renders repeat)

        void command (int c)
        {
            if (c == cmdStop) playing = false;
            else if (c == cmdArm) capture.toggle();
            else if (c == cmdPlaySource) startPlay (0);
            else if (c == cmdResetLive) resetLive();
            else if (c >= cmdTake0 && c < cmdTake0 + kMaxTakes) startPlay (1 + (c - cmdTake0));
        }

        // ---- stored sounds (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if (mAudio.size() < (size_t) SLOTS * (size_t) cap || mMeta.size() < (size_t) SLOTS * 3)
            {
                mAudio.assign ((size_t) SLOTS * (size_t) cap, 0.0f);
                mMeta.assign ((size_t) SLOTS * 3, 0.0f);
            }
            playing = false;
            ++memVersion;
        }
        bool finished() const { return ! playing; }

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i) if (v[i] != last[i]) { changed = true; break; }
            if (! changed) return;
            for (int i = 0; i < kNumParams; ++i) { last[i] = v[i]; cur[i] = v[i]; }
            const int m = std::clamp ((int) std::lround (v[pMode]), 0, 1);
            if (m != mode) { mode = m; resetLive(); }
            liveTake = std::clamp ((int) std::lround (v[pLiveTake]), 0, kMaxTakes);
            const TakeSettings s = takeSettings (cur, liveTake);
            voicer.setTake (s);
            jitterAmt = s.jitter / 100.0;
            jit.seed (mix32 (s.seed ^ 0x2c1b3c6du), 0.25, 0.6, 0.7, 1.5, 1.8, 3.0);
            neutral = isNeutral (s);
            matchOn = s.match;
            gT = sk::dbToLin ((double) v[pOutput]);
            if (v[pOutput] == 0.0f) gT = 1.0;
            limiter.setCeiling (sk::dbToLin ((double) v[pCeiling]));
        }

        inline void process (double inL, double inR, double* out)
        {
            const double in[MaxCh] = { inL, inR, 0, 0, 0, 0, 0, 0 };
            processMulti (in, 2, out);
        }

        // every input channel in kit order (L R C LFE Ls Rs Lsr Rsr); numIn = 1, 2, 6 or 8
        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int want = numIn <= 1 ? 1 : (numIn <= 2 ? 2 : (numIn <= 6 ? 6 : 8));
            if (want != nch) { nch = want; setChannels(); resetLive(); }

            // ARM INPUT: the next line you play becomes your line (slot 0)
            double mono = 0.0; for (int c = 0; c < nch; ++c) if (! (nch >= 6 && c == 3)) mono += in[c];
            mono /= (double) nProc;
            if ((capture.armed || capture.recording) && capture.process (mono, captureAllowed, mAudio.data(), mMeta.data(), cap))
                ++memVersion;

            // take playback
            double pb = 0.0;
            if (playing)
            {
                const int len = std::min (cap, (int) mMeta[(size_t) playSlot * 3]);
                if (playPos < len) pb = mAudio[(size_t) playSlot * (size_t) cap + (size_t) playPos++];
                else playing = false;
            }

            double o[MaxCh] {};
            if (mode == kModeLive)
            {
                const int wi = (int) (now & rMask);
                for (int c = 0; c < nch; ++c) ring[c][(size_t) wi] = in[c];
                const double det = nch >= 6 ? in[2] : mono;
                double dv;
                if (dec.push (det, dv)) { dring[(size_t) (dIdx & dMask)] = dv; ++dIdx; }
                if (now % H == 0) runFrame();
                const int ri = (int) ((now - coreLatency) & rMask);
                const int oi = (int) (now & oMask);
                // to and from the vocoder: a 20 ms crossfade; at rest on the dry side it is exactly the delayed input
                const double tgt = neutral ? 0.0 : 1.0;
                if (xf < tgt) xf = std::min (tgt, xf + xfStep); else if (xf > tgt) xf = std::max (tgt, xf - xfStep);
                // loudness, measured where it is heard: the K-weighted speech power of the wet output
                // against the (aligned) dry, a slow correction on top of the vocoder's own matching
                double dd = 0.0, ww = 0.0;
                if (nch >= 6) { dd = now >= coreLatency ? ring[2][(size_t) ri] : 0.0; ww = ola[2][(size_t) oi]; }
                else
                {
                    for (int q = 0; q < nProc; ++q) { const int c = procCh[q]; dd += now >= coreLatency ? ring[c][(size_t) ri] : 0.0; ww += ola[c][(size_t) oi]; }
                    dd /= nProc; ww /= nProc;
                }
                { const double yd = kdH.run (kdS.run (dd)), yw = kwH.run (kwS.run (ww)); aD += yd * yd; aW += yw * yw; }
                if (++aN >= H)
                {
                    const double lv = dbp (aD / aN);
                    pkD = std::max (lv, pkD - 3.0 * H / sr);
                    if (matchOn && lv > -60.0 && lv > pkD - 40.0 && aW > 1e-20)
                    {
                        if (! tdInit) { avD = aD; avW = aW; tdInit = true; }
                        const double a = std::min (1.0, (H / sr) / 2.0);
                        avD += (aD - avD) * a; avW += (aW - avW) * a;
                    }
                    corrT = matchOn && tdInit ? std::clamp (std::sqrt (avD / std::max (avW, 1e-30)), 0.5, 2.0) : 1.0;
                    aD = aW = 0.0; aN = 0;
                }
                corrS += (corrT - corrS) * corrStep;
                for (int c = 0; c < nch; ++c)
                {
                    const double dry = now >= coreLatency ? ring[c][(size_t) ri] : 0.0;
                    const double wet = ola[c][(size_t) oi] * corrS;
                    ola[c][(size_t) oi] = 0.0;
                    if (nch >= 6 && c == 3) { o[c] = dry; continue; }
                    o[c] = xf == 0.0 ? dry : (xf == 1.0 ? wet : dry + (wet - dry) * xf);
                }
                ++now;
            }
            // output gain (10 ms; exactly 1 at 0 dB once settled)
            if (gS != gT) { gS = gT + (gS - gT) * gStep; if (std::abs (gS - gT) < 1e-9) gS = gT; }
            const int nOut = nch;
            if (gS != 1.0) for (int c = 0; c < nOut; ++c) o[c] *= gS;
            if (pb != 0.0)
            {
                if (nch == 1) o[0] += pb;
                else if (nch == 2) { o[0] += pb * 0.70710678; o[1] += pb * 0.70710678; }
                else o[2] += pb;
            }
            limiter.process (o, nOut);
            outLvl = std::max (outLvl * 0.9997, std::abs (o[0]) + (nOut > 1 ? std::abs (o[1]) : 0.0));

            for (int c = 0; c < sk::MaxOut; ++c) out[c] = 0.0;
            if (outMode == sk::OutMode::stereo || outMode == sk::OutMode::binaural)
            {
                if (nch == 1) { out[0] = out[1] = o[0]; }
                else if (nch == 2) { out[0] = o[0]; out[1] = o[1]; }
                else
                {
                    const double k = 0.70710678;
                    out[0] = o[0] + k * o[2] + k * o[4] + (nch > 6 ? k * o[6] : 0.0);
                    out[1] = o[1] + k * o[2] + k * o[5] + (nch > 6 ? k * o[7] : 0.0);
                }
            }
            else if (outMode == sk::OutMode::surround51 && nch == 8)
            {
                for (int c = 0; c < 6; ++c) out[c] = o[c];
                out[4] += 0.70710678 * o[6]; out[5] += 0.70710678 * o[7];
            }
            else if (nch == 1) { out[0] = out[1] = o[0]; }
            else for (int c = 0; c < nch; ++c) out[c] = o[c];
        }

        void fillView (View& v) const
        {
            v.live = mode == kModeLive; v.neutral = neutral; v.liveTake = liveTake;
            v.inF0 = (float) lastF.f0; v.cls = lastF.cls; v.levelDb = (float) lastF.levelDb;
            v.pitchSt = (float) voicer.lastPitchSt(); v.matchDb = (float) voicer.matchDb();
            v.limitDb = (float) (20.0 * std::log10 (std::max (1e-6, limiter.gainReduction())));
            v.outLevel = (float) std::min (1.0, outLvl);
            for (int i = 0; i < kHist; ++i)
            {
                const int j = (histHead + i) % kHist;
                v.histF0[(size_t) i] = histF0[(size_t) j]; v.histLevel[(size_t) i] = histLevel[(size_t) j];
                v.histPitch[(size_t) i] = histPitch[(size_t) j]; v.histCls[(size_t) i] = histCls[(size_t) j];
            }
            v.playing = playing; v.playSlot = playSlot;
            const int len = (int) mMeta[(size_t) std::clamp (playSlot, 0, SLOTS - 1) * 3];
            v.playPos = (playing && len > 0) ? (float) playPos / (float) len : 0.0f;
            v.armed = capture.armed; v.recording = capture.recording; v.recProgress = capture.progress();
            v.hasSource = mMeta.size() >= 3 && mMeta[0] >= 64.0f;
            v.captures = capture.captures; v.memVersion = memVersion;
            v.sourceSeconds = mMeta.size() >= 3 ? (float) (mMeta[0] / sr) : 0.0f;
            int nt = 0;
            for (int t = 0; t < kMaxTakes; ++t)
            {
                const float l = mMeta.size() >= (size_t) (t + 2) * 3 ? mMeta[(size_t) (t + 1) * 3] : 0.0f;
                v.takeSeconds[(size_t) t] = (float) (l / sr);
                if (l >= 64.0f) ++nt;
            }
            v.takesInMemory = nt;
            v.latency = latency; v.latencyMs = (float) (1000.0 * latency / sr);
            v.serial = ++serial;
        }

        // tests
        int coreLatencySamples() const { return coreLatency; }
        int frameSize() const { return N; }

    private:
        void setChannels()
        {
            nProc = 0;
            for (int c = 0; c < nch; ++c) if (! (nch >= 6 && c == 3)) procCh[nProc++] = c;
        }

        void resetLive()
        {
            for (int c = 0; c < MaxCh; ++c) { std::fill (ring[c].begin(), ring[c].end(), 0.0); std::fill (ola[c].begin(), ola[c].end(), 0.0); }
            std::fill (dring.begin(), dring.end(), 0.0);
            dec.reset(); dIdx = 0;
            voicer.reset();
            now = 0; lastC0 = INT64_MIN; xf = neutral ? 0.0 : 1.0;
            lastF = FrameFeatures{};
            kdS.reset(); kdH.reset(); kwS.reset(); kwH.reset();
            aD = aW = 0.0; aN = 0; pkD = -120.0; avD = avW = 0.0; tdInit = false; corrT = corrS = 1.0;
            histHead = 0; histF0.fill (0.0f); histLevel.fill (-120.0f); histPitch.fill (0.0f); histCls.fill (0);
        }

        void runFrame()
        {
            const double t = (double) now / sr;
            const int64_t j = jitterAmt > 0.0 ? (int64_t) std::lround (jitterAmt * Jmax * jit.at (t)) : 0;
            const int64_t c0 = now - half - Jmax + j;
            const double* cp[MaxCh]; const double* pp[MaxCh]; double* op[MaxCh];
            for (int q = 0; q < nProc; ++q)
            {
                const int c = procCh[q];
                double* a = fc[q].data(); double* b = fp[q].data();
                const std::vector<double>& rg = ring[c];
                for (int i = 0; i < N; ++i)
                {
                    const int64_t s = c0 - half + i;
                    a[i] = s >= 0 ? rg[(size_t) (s & rMask)] : 0.0;
                    b[i] = s - H >= 0 ? rg[(size_t) ((s - H) & rMask)] : 0.0;
                }
                cp[q] = a; pp[q] = b; op[q] = fo[q].data();
            }
            auto get = [this] (int64_t k) -> double { return k >= 0 && k < dIdx && k > dIdx - decSize ? dring[(size_t) (k & dMask)] : 0.0; };
            const PitchResult pr = nccfPitch (get, c0 >= 0 ? c0 / dec.D : -1000000, dec.dsr, rbuf);
            const bool exact = lastC0 != INT64_MIN && c0 - lastC0 == H;
            lastC0 = c0;
            lastF = voicer.frame (cp, pp, nProc, pr, t, exact, op);
            for (int q = 0; q < nProc; ++q)
            {
                std::vector<double>& ol = ola[procCh[q]];
                const double* f = fo[q].data();
                for (int i = 0; i < N; ++i) ol[(size_t) ((now + i) & oMask)] += f[i];
            }
            histF0[(size_t) histHead] = lastF.cls == fcVoiced ? (float) lastF.f0 : 0.0f;
            histLevel[(size_t) histHead] = (float) lastF.levelDb;
            histPitch[(size_t) histHead] = (float) voicer.lastPitchSt();
            histCls[(size_t) histHead] = lastF.cls;
            histHead = (histHead + 1) % kHist;
        }

        void startPlay (int slot)
        {
            if (slot < 0 || slot >= SLOTS || mMeta.size() < (size_t) SLOTS * 3 || mMeta[(size_t) slot * 3] < 64.0f) return;
            playSlot = slot; playPos = 0; playing = true;
        }

        double sr = 48000.0;
        int N = 2048, H = 512, half = 1024, Jmax = 576, coreLatency = 2624, latency = 2696;
        int nch = 2, nProc = 2, procCh[MaxCh] { 0, 1, 2, 3, 4, 5, 6, 7 };
        int mode = kModeTakes, liveTake = 0;
        bool neutral = true;
        float last[kNumParams], cur[kNumParams];
        sk::OutMode outMode = sk::OutMode::stereo;

        Voicer voicer;
        Wobble jit; double jitterAmt = 0.0;
        std::vector<double> ring[MaxCh], ola[MaxCh], fc[MaxCh], fp[MaxCh], fo[MaxCh];
        int ringSize = 0, rMask = 0, oMask = 0;
        Decimator dec; std::vector<double> dring, rbuf; int decSize = 0, dMask = 0; int64_t dIdx = 0;
        int64_t now = 0, lastC0 = INT64_MIN;
        double xf = 0.0, xfStep = 0.001, gS = 1.0, gT = 1.0, gStep = 0.99, outLvl = 0.0;
        FrameFeatures lastF;
        Kbq kdS, kdH, kwS, kwH;
        double aD = 0, aW = 0, pkD = -120, avD = 0, avW = 0, corrT = 1.0, corrS = 1.0, corrStep = 1e-4; int aN = 0; bool tdInit = false, matchOn = true;
        std::array<float, kHist> histF0 {}, histLevel {}, histPitch {};
        std::array<uint8_t, kHist> histCls {};
        int histHead = 0;
        mutable uint32_t serial = 0;

        sk::Limiter limiter;
        sk::Capture capture;
        bool captureAllowed = true, playing = false;
        int playPos = 0, playSlot = 0, memVersion = 0, cap = 0;
        std::vector<float> mAudio, mMeta;
    };

    //==========================================================================
    // Offline renders (render thread; they allocate).

    struct Take
    {
        std::vector<float> audio;   // mono
        TakeInfo info;
    };

    // One take (take 0 = the character itself, 1..16 = a take) of a line of any channel count
    // (channels x samples; LFE (index 3 of 6 / 8) is copied, time-scaled). Output: same channel count,
    // length = input length / rate. rep: the line's report (analyseLine of the channel mean); null = made here.
    inline bool renderTake (const float* params, int take, const std::vector<std::vector<float>>& in, double sampleRate,
                            std::vector<std::vector<float>>& out, TakeInfo* info = nullptr, const LineReport* rep = nullptr,
                            const std::atomic<bool>* cancel = nullptr)
    {
        const int nc = (int) in.size();
        if (nc < 1 || nc > MaxCh || in[0].size() < 64 || sampleRate < 8000.0) return false;
        const int n = (int) in[0].size();
        for (auto& c : in) if ((int) c.size() != n) return false;
        const TakeSettings s = takeSettings (params, take);
        const int N = frameSizeFor (sampleRate), H = N / 4, half = N / 2;
        const int Jmax = (int) std::lround (kJitterMaxSeconds * sampleRate);
        const bool surround = nc >= 6;
        int procCh[MaxCh], nProc = 0;
        for (int c = 0; c < nc; ++c) if (! (surround && c == 3)) procCh[nProc++] = c;

        // detector: the centre for 5.1 / 7.1, else the mean
        std::vector<float> det ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            double d = 0;
            if (surround) d = in[2][(size_t) i];
            else { for (int q = 0; q < nProc; ++q) d += in[(size_t) procCh[q]][(size_t) i]; d /= nProc; }
            det[(size_t) i] = (float) d;
        }
        LineReport own;
        if (rep == nullptr || ! rep->ok || std::abs (rep->sr - sampleRate) > 0.5 || rep->nFrames != n / H + 1)
        {
            analyseLine (det.data(), n, sampleRate, own);
            rep = &own;
        }
        if (cancel != nullptr && cancel->load()) return false;

        // the analysis path: vowels (and pauses) stretch, S / T / breaths keep about their length
        const bool timeChange = s.rate != 1.0f;
        const double sTot = 1.0 / s.rate;
        const int L = timeChange ? std::max (64, (int) std::lround (n * sTot)) : n;
        double sv = sTot, su = sTot;
        if (timeChange)
        {
            int nu = 0, nv = 0;
            for (int f = 0; f < rep->nFrames; ++f) (rep->cls[(size_t) f] == fcUnvoiced ? nu : nv)++;
            if (nv > 0)
            {
                su = 1.0 + 0.3 * (sTot - 1.0);
                sv = ((nu + nv) * sTot - nu * su) / nv;
                if (sv < 0.45 || sv > 2.2) { sv = std::clamp (sv, 0.45, 2.2); su = nu > 0 ? ((nu + nv) * sTot - nv * sv) / nu : su; }
            }
        }
        auto clsAt = [&] (double c) -> uint8_t
        {
            const int f = std::clamp ((int) std::lround (c / H), 0, rep->nFrames - 1);
            return rep->cls[(size_t) f];
        };
        const int m0 = -(N / H) + 1;
        const int mEnd = (L - 1 + half) / H + 1;
        std::vector<double> path ((size_t) (mEnd - m0 + 1));
        if (! timeChange) for (int m = m0; m <= mEnd; ++m) path[(size_t) (m - m0)] = (double) m * H;
        else
        {
            // advance per output hop = H / stretch (smoothed); scaled until the line ends exactly at L
            double kappa = 1.0;
            for (int it = 0; it < 8; ++it)
            {
                double c = 0.0, adv = H / sv * kappa;
                for (int m = 0; m <= mEnd; ++m)
                {
                    path[(size_t) (m - m0)] = c;
                    const double want = H / (clsAt (c) == fcUnvoiced ? su : sv) * kappa;
                    adv += (want - adv) * 0.5;
                    c += adv;
                }
                // where the path is at output sample L (interpolated): it should be the end of the line
                const double mL = (double) L / H;
                const int ma = std::min (mEnd - 1, (int) mL);
                const double cl = path[(size_t) (ma - m0)] + (path[(size_t) (ma + 1 - m0)] - path[(size_t) (ma - m0)]) * (mL - ma);
                if (cl <= 1.0) break;
                kappa *= (double) n / cl;
            }
            for (int m = m0; m < 0; ++m) path[(size_t) (m - m0)] = (double) m * H * (path[(size_t) (1 - m0)] / H);
        }

        // decimated detector for pitch
        Decimator dec; dec.prepare (sampleRate);
        std::vector<double> dz; dz.reserve ((size_t) (n / dec.D + 2));
        for (int i = 0; i < n; ++i) { double o; if (dec.push (det[(size_t) i], o)) dz.push_back (o); }
        auto get = [&] (int64_t j) { return j >= 0 && j < (int64_t) dz.size() ? dz[(size_t) j] : 0.0; };
        std::vector<double> rbuf;

        auto vo = std::make_unique<Voicer>();
        vo->prepare (sampleRate, N);
        vo->setTake (s);
        vo->reset();
        vo->setFixedRef (rep->medianF0);
        Wobble jit; jit.seed (mix32 (s.seed ^ 0x2c1b3c6du), 0.25, 0.6, 0.7, 1.5, 1.8, 3.0);

        const int olaLen = L + N + 2 * H;
        std::vector<std::vector<double>> acc ((size_t) nc, std::vector<double> ((size_t) olaLen, 0.0));
        std::vector<std::vector<double>> fcur ((size_t) nProc, std::vector<double> ((size_t) N)), fprev = fcur, fout = fcur;
        const double* cp[MaxCh]; const double* pp[MaxCh]; double* op[MaxCh];
        for (int q = 0; q < nProc; ++q) { cp[q] = fcur[(size_t) q].data(); pp[q] = fprev[(size_t) q].data(); op[q] = fout[(size_t) q].data(); }
        int64_t lastC = INT64_MIN;
        for (int m = m0; m <= mEnd; ++m)
        {
            if (cancel != nullptr && (m & 63) == 0 && cancel->load()) return false;
            const double tOut = (double) m * H / sampleRate;
            const int64_t jj = s.jitter > 0.0f ? (int64_t) std::lround (s.jitter / 100.0 * Jmax * jit.at (tOut)) : 0;
            const int64_t c = (int64_t) std::llround (path[(size_t) (m - m0)]) + jj;
            for (int q = 0; q < nProc; ++q)
            {
                const std::vector<float>& x = in[(size_t) procCh[q]];
                double* a = fcur[(size_t) q].data(); double* b = fprev[(size_t) q].data();
                for (int i = 0; i < N; ++i)
                {
                    const int64_t si = c - half + i, sp2 = si - H;
                    a[i] = si >= 0 && si < n ? (double) x[(size_t) si] : 0.0;
                    b[i] = sp2 >= 0 && sp2 < n ? (double) x[(size_t) sp2] : 0.0;
                }
            }
            const PitchResult pr = nccfPitch (get, c >= 0 ? c / dec.D : -1000000, dec.dsr, rbuf);
            const bool exact = lastC != INT64_MIN && c - lastC == H;
            lastC = c;
            vo->frame (cp, pp, nProc, pr, tOut, exact, op);
            // frame m's centre lands on output sample m * H
            const int64_t base = (int64_t) m * H - half;
            for (int q = 0; q < nProc; ++q)
            {
                std::vector<double>& o = acc[(size_t) procCh[q]];
                const double* f = fout[(size_t) q].data();
                for (int i = 0; i < N; ++i) { const int64_t t = base + i; if (t >= 0 && t < olaLen) o[(size_t) t] += f[i]; }
            }
            if (surround)   // LFE: follows the path, untouched
            {
                const int64_t t = (int64_t) m * H;
                for (int i = 0; i < H; ++i)
                {
                    const int64_t si = c + i;
                    if (t + i >= 0 && t + i < olaLen) acc[3][(size_t) (t + i)] = si >= 0 && si < n ? (double) in[3][(size_t) si] : 0.0;
                }
            }
        }

        // loudness: the take's speech loudness = the line's (integrated, on the detector channel)
        auto detOf = [&] (const std::vector<std::vector<double>>& a, int len) -> std::vector<float>
        {
            std::vector<float> d ((size_t) len);
            for (int i = 0; i < len; ++i)
            {
                double v = 0;
                if (surround) v = a[2][(size_t) i];
                else { for (int q = 0; q < nProc; ++q) v += a[(size_t) procCh[q]][(size_t) i]; v /= nProc; }
                d[(size_t) i] = (float) v;
            }
            return d;
        };
        const double inL = integratedLufs (det.data(), n, sampleRate);
        double gMatch = 1.0, outLraw = -100.0;
        {
            const auto d = detOf (acc, L);
            outLraw = integratedLufs (d.data(), L, sampleRate);
            if (s.match && inL > -90.0 && outLraw > -90.0) gMatch = std::pow (10.0, std::clamp (inL - outLraw, -12.0, 12.0) / 20.0);
        }
        const double g = gMatch * (s.outputDb == 0.0f ? 1.0 : sk::dbToLin ((double) s.outputDb));

        // output gain, then the limiter (its delay removed)
        sk::Limiter lim; lim.prepare (sampleRate, 1.5); lim.setCeiling (sk::dbToLin ((double) s.ceilingDb));
        const int ld = lim.latency();
        out.assign ((size_t) nc, std::vector<float> ((size_t) L, 0.0f));
        double io[MaxCh], minG = 1.0, pk = 0.0;
        for (int i = 0; i < L + ld; ++i)
        {
            for (int c = 0; c < nc; ++c) io[c] = i < L ? acc[(size_t) c][(size_t) i] * g : 0.0;
            lim.process (io, nc);
            minG = std::min (minG, lim.gainReduction());
            if (i >= ld) for (int c = 0; c < nc; ++c) { out[(size_t) c][(size_t) (i - ld)] = (float) io[c]; pk = std::max (pk, std::abs (io[c])); }
        }
        if (info != nullptr)
        {
            TakeInfo& t = *info;
            t.s = s; t.seconds = L / sampleRate;
            t.inLufs = (float) inL;
            std::vector<float> d ((size_t) L);
            for (int i = 0; i < L; ++i)
            {
                double v = 0;
                if (surround) v = out[2][(size_t) i];
                else { for (int q = 0; q < nProc; ++q) v += out[(size_t) procCh[q]][(size_t) i]; v /= nProc; }
                d[(size_t) i] = (float) v;
            }
            t.outLufs = (float) integratedLufs (d.data(), L, sampleRate);
            t.peakDb = (float) (20.0 * std::log10 (pk + 1e-12));
            t.limitDb = (float) (20.0 * std::log10 (std::max (1e-6, minG)));
            t.matchDb = (float) (20.0 * std::log10 (gMatch));
            for (int b = 0; b < 64; ++b)
            {
                const int s0 = (int) ((int64_t) L * b / 64), s1 = std::max (s0 + 1, (int) ((int64_t) L * (b + 1) / 64));
                float m = 0.0f; for (int k = s0; k < s1 && k < L; ++k) m = std::max (m, std::abs (d[(size_t) k]));
                t.peaks[(size_t) b] = std::min (1.0f, m);
            }
            t.ok = true;
        }
        return true;
    }

    // The whole set: takes 1..Takes of a mono line, plus the line's report (rep may be null).
    inline bool renderTakes (const float* params, const float* src, int n, double sampleRate, std::vector<Take>& takes,
                             LineReport* repOut = nullptr, const std::atomic<bool>* cancel = nullptr)
    {
        takes.clear();
        if (src == nullptr || n < 64) return false;
        std::vector<std::vector<float>> in (1, std::vector<float> (src, src + n));
        LineReport rep;
        if (! analyseLine (src, n, sampleRate, rep)) return false;
        const int nT = std::clamp ((int) std::lround (params[pTakes]), 1, kMaxTakes);
        takes.resize ((size_t) nT);
        for (int i = 0; i < nT; ++i)
        {
            std::vector<std::vector<float>> out;
            if (! renderTake (params, i + 1, in, sampleRate, out, &takes[(size_t) i].info, &rep, cancel)) { takes.clear(); return false; }
            takes[(size_t) i].audio = std::move (out[0]);
        }
        if (repOut != nullptr) *repOut = std::move (rep);
        return true;
    }
}
