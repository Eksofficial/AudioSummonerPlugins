#pragma once

// Lich 4: your voice, undead (plain C++, no JUCE).
//
//   Voice    - the voice is cut into its own pulses and laid down again at the new pitch. What 3.x got wrong is put right here: the
//              pulses are marked on one side of the wave only and matched to the one before (3.x took the strongest peak of either side and
//              jumped between them), and the pitch belongs to the moment it was measured at (3.x used it about 20 ms late). Pitch moves the
//              pulses, Size the throat.
//   Growl    - some pulses are weaker than others, only above the note itself, and more so when you push. Growl, Snarl, Rattle, Wet.
//   Under    - a second, larger throat an octave (or two) below, on the same pulses.
//   Breath   - noise with the shape of your words, up to a whisper.
//   Pack     - one to six other throats, each with its own size, timing and place.
//   Chest    - broad low resonance that follows the size of the throat.
//   Place    - Room, Distance, Echo.
//   Beast    - your own recordings under the voice. Idle - what it does while you are silent.
//   Clean    - a slow leveller, a gentle expander between words, a de-esser. The output is matched to your own loudness.
//
// Signal: input (mono sum) -> Clean -> the ring every voice reads -> Voice + Growl + Breath + Under + Beast + Idle -> the creature's tone and
// Chest -> with the Pack, the Echo and the Room onto the bus -> Distance -> loudness match -> Mix -> limiter.
// The voices look 66 ms ahead (74 ms with the limiter); the dry signal is delayed to match.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "LichParams.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace lch
{
    inline double st2r (double semis) { return std::pow (2.0, semis / 12.0); }
    // a one-pole step that covers 63 % of the way in 'seconds'
    inline double stepFor (double seconds, double sr) { return 1.0 - std::exp (-1.0 / (seconds * sr)); }

    //==========================================================================
    // The sound of the last half second, read by its sample index
    struct History
    {
        std::vector<float> b;
        int m = 0;
        void init (int n) { int k = 1; while (k < n) k <<= 1; b.assign ((size_t) k, 0.0f); m = k - 1; }
        void clear() { std::fill (b.begin(), b.end(), 0.0f); }
        inline void put (int64_t i, double v) { b[(size_t) (i & m)] = (float) v; }
        inline double at (int64_t i) const { return b[(size_t) (i & m)]; }
        inline double read (double p) const   // 4-point (Hermite)
        {
            const int64_t i = (int64_t) std::floor (p);
            const double t = p - (double) i, ym = at (i - 1), y0 = at (i), y1 = at (i + 1), y2 = at (i + 2);
            const double c1 = 0.5 * (y1 - ym), c2 = ym - 2.5 * y0 + 2.0 * y1 - 0.5 * y2, c3 = 0.5 * (y2 - ym) + 1.5 * (y0 - y1);
            return ((c3 * t + c2) * t + c1) * t + y0;
        }
    };

    //==========================================================================
    // The pitch, 55 to 800 Hz: YIN on a copy at about 12 kHz, with the window centred for every lag, so a value belongs to the middle of
    // its window; it is asked for by sample index and never late. It prefers to stay near the pitch it had (no octave slips).
    struct Estimate { double f0 = 120.0; bool voiced = false; };

    struct Tracker
    {
        static constexpr int kMaxLag = 260, kHop = 32, kHist = 1024;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            M = std::max (1, (int) std::lround (sr / 12000.0));
            dsr = sr / M;
            tMax = std::min (kMaxLag, (int) (dsr / 55.0));
            tMin = std::max (4, (int) (dsr / 800.0));
            W = tMax;
            lag = (W + tMax) * 0.5 * M + 0.45 * sr / 1500.0;
            b.init (4096);
            hist.assign (kHist, {});
            reset();
        }
        void reset()
        {
            a1.lowpass (sr, 1500.0); a2.lowpass (sr, 1500.0); a1.reset(); a2.reset();
            b.clear();
            std::fill (hist.begin(), hist.end(), Estimate {});
            cur = {}; lf = std::log (120.0); hold = 0; n = dn = hops = 0;
        }

        inline void push (double x)
        {
            const double y = a2.process (a1.process (x));
            if (n % M == 0)
            {
                b.put (dn, y); ++dn;
                if (dn % kHop == 0) { analyse(); hist[(size_t) (hops & (kHist - 1))] = cur; ++hops; }
            }
            ++n;
        }

        // the pitch at sample index t (known up to about 'lag' samples ago)
        const Estimate& at (double t) const
        {
            const double back = ((double) (n - 1) - lag - t) / ((double) kHop * M);
            const int64_t k = std::max<int64_t> (std::max<int64_t> (0, hops - kHist + 8), hops - 1 - (int64_t) std::lround (std::max (0.0, back)));
            return hist[(size_t) (k & (kHist - 1))];
        }

        double lag = 0.0;

    private:
        void analyse()
        {
            const int L = W + tMax;
            const int64_t s0 = dn - L;
            if (s0 < 0) { cur.voiced = false; return; }
            double e = 0.0;
            for (int j = 0; j < L; ++j) { s[(size_t) j] = b.at (s0 + j); e += s[(size_t) j] * s[(size_t) j]; }
            if (e / L < 4.0e-8) { cur.voiced = false; if (hold > 0) --hold; return; }
            double run = 0.0;
            d[0] = 1.0;
            for (int t = 1; t <= tMax; ++t)
            {
                const double* p = s.data() + (tMax - t) / 2;
                double acc = 0.0;
                for (int j = 0; j < W; ++j) { const double q = p[j] - p[j + t]; acc += q * q; }
                run += acc;
                d[(size_t) t] = run > 0.0 ? acc * t / run : 1.0;
            }
            int best = -1;
            double bs = 1.0e9;
            const double T0 = dsr / std::exp (lf);
            for (int t = tMin + 1; t < tMax; ++t)
                if (d[(size_t) t] <= d[(size_t) (t - 1)] && d[(size_t) t] <= d[(size_t) (t + 1)] && d[(size_t) t] < 0.5)
                {
                    double c = d[(size_t) t] + 0.02 * std::log2 ((double) t / tMin);
                    if (hold > 0) c += std::min (0.25, 0.35 * std::abs (std::log2 (t / T0)));
                    if (c < bs) { bs = c; best = t; }
                }
            if (best > 0 && d[(size_t) best] < (cur.voiced ? 0.36 : 0.22))
            {
                const double a = d[(size_t) (best - 1)], m = d[(size_t) best], c = d[(size_t) (best + 1)], den = a - 2.0 * m + c;
                const double tt = best + (den > 1.0e-12 ? sk::clampd (0.5 * (a - c) / den, -0.5, 0.5) : 0.0);
                lf = std::log (dsr / tt);
                cur.f0 = dsr / tt; cur.voiced = true; hold = 25;
            }
            else { cur.voiced = false; if (hold > 0) --hold; }
        }

        double sr = 48000.0, dsr = 12000.0, lf = 4.8;
        int M = 4, W = 218, tMax = 218, tMin = 15, hold = 0;
        int64_t n = 0, dn = 0, hops = 0;
        sk::Biquad a1, a2;
        History b;
        Estimate cur;
        std::vector<Estimate> hist;
        std::array<double, 2 * kMaxLag + 4> s {};
        std::array<double, kMaxLag + 2> d {};
    };

    //==========================================================================
    // The pulses of your voice, one mark each. A new voiced stretch starts on the sharper side of the wave; every later mark stands where the
    // wave looks most like it did round the last one, on the same side. Between voiced stretches the marks are only a loose grid.
    struct Pulses
    {
        static constexpr int kN = 512;

        void prepare (double sampleRate) { sr = sampleRate; stride = std::max (1, (int) std::lround (sr / 16000.0)); s.init ((int) (0.34 * sr)); reset(); }
        void reset()
        {
            lp.lowpass (sr, 1200.0, 0.6); lp.reset(); s.clear();
            t.fill (0.0); T.fill (0.005 * sr); v.fill (false);
            count = n = 0; next = 0.0; side = 0.0; sgn = 1.0; lastV = false;
        }
        inline void push (double x) { s.put (n, lp.process (x)); ++n; }

        // lays the marks up to sample index 'limit'; pitch (t) gives the Estimate at a sample index
        template <class F> void run (double limit, F pitch)
        {
            for (int g = 0; g < 4 && next + 0.021 * sr < limit; ++g)
            {
                const Estimate e = pitch (next);
                if (! e.voiced)
                {
                    add (next, 0.006 * sr, false);
                    lastV = false;
                    next += 0.006 * sr * (0.75 + 0.5 * rng.uni());
                    continue;
                }
                const double P = sr / e.f0;
                int64_t c = (int64_t) std::llround (next);
                if (! lastV)
                {
                    double mp = 0.0, mn = 0.0;
                    int64_t ip = c, in = c;
                    for (int64_t i = c; i < c + (int64_t) P; ++i)
                    {
                        const double q = s.at (i);
                        if (q > mp) { mp = q; ip = i; }
                        if (-q > mn) { mn = -q; in = i; }
                    }
                    sgn = std::abs (side) > 0.15 ? (side > 0.0 ? 1.0 : -1.0) : (mp >= mn ? 1.0 : -1.0);
                    c = sgn > 0.0 ? ip : in;
                }
                else
                {
                    const int64_t l = (int64_t) std::llround (t[(size_t) ((count - 1) & (kN - 1))]), c0 = c;
                    const int R = (int) (0.22 * P), hw = (int) (0.5 * P);
                    auto score = [&] (int64_t i)
                    {
                        double xy = 0.0, xx = 1.0e-12, yy = 1.0e-12;
                        for (int k = -hw; k <= hw; k += stride) { const double a = s.at (l + k), q = s.at (i + k); xy += a * q; xx += a * a; yy += q * q; }
                        const double peak = sgn * s.at (i) / std::sqrt (yy * stride / (2 * hw + 1) + 1.0e-9);
                        return xy / std::sqrt (xx * yy) + 0.08 * std::min (3.0, peak) - 0.075 * std::abs ((double) (i - c0)) / std::max (1, R);
                    };
                    double bs = -9.0;
                    const int coarse = stride + 1;
                    for (int64_t i = c0 - R; i <= c0 + R; i += coarse) { const double q = score (i); if (q > bs) { bs = q; c = i; } }
                    const int64_t b0 = c;
                    for (int64_t i = b0 - stride; i <= b0 + stride; ++i) { const double q = score (i); if (q > bs) { bs = q; c = i; } }
                }
                add ((double) c, P, true);
                double top = 1.0e-6;
                for (int64_t i = c - (int64_t) (0.5 * P); i < c + (int64_t) (0.5 * P); i += stride) top = std::max (top, std::abs (s.at (i)));
                side += (s.at (c) / top - side) * 0.05;
                lastV = true;
                next = (double) c + P;
            }
        }

        bool nearest (double q, double& mt, double& mT, bool& mv) const
        {
            if (count == 0) return false;
            int64_t k = count - 1;
            const int64_t lo = std::max<int64_t> (0, count - kN + 2);
            while (k > lo && t[(size_t) (k & (kN - 1))] > q) --k;
            if (k < count - 1 && t[(size_t) ((k + 1) & (kN - 1))] - q < q - t[(size_t) (k & (kN - 1))]) ++k;
            const size_t i = (size_t) (k & (kN - 1));
            mt = t[i]; mT = T[i]; mv = v[i];
            return true;
        }

        sk::Rng rng;

    private:
        void add (double tt, double P, bool vv) { const size_t i = (size_t) (count & (kN - 1)); t[i] = tt; T[i] = P; v[i] = vv; ++count; }
        double sr = 48000.0, next = 0.0, side = 0.0, sgn = 1.0;
        int stride = 3;
        int64_t count = 0, n = 0;
        bool lastV = false;
        sk::Biquad lp;
        History s;
        std::array<double, kN> t {}, T {};
        std::array<bool, kN> v {};
    };

    //==========================================================================
    // One throat that re-speaks you. Voiced: a grain round each of your pulses, read at 'beta' (the size of the throat) and laid down at the
    // new pitch, wide enough to meet the next one when the pitch goes down (3.x left gaps there). Unvoiced: short grains at uneven steps, so no
    // flutter. Input = Anything Else (free): 40 ms grains read at the pitch itself, each slid to where it fits the one before.
    struct Throat
    {
        double ratio = 1.0, beta = 1.0, betaUnvoiced = 1.0, uneven = 0.0;
        bool voicedNow = false;

        void reset() { for (auto& g : grains) g.on = false; nx = -1.0; jz = 0.0; uq = 0.5; qw = qr = 0; lastC = -1.0; }
        void sleep() { if (nx >= 0.0) reset(); }
        // is a pulse landing now? (the growl counts them)
        bool pulseDue (int64_t n)
        {
            if (qr < qw - 15) qr = qw - 15;
            if (qr < qw && queue[(size_t) (qr & 15)] <= (double) n) { ++qr; return true; }
            return false;
        }

        inline double process (const Pulses& marks, const History& in, int64_t n, double lat, double sr, sk::Rng& rng, bool free)
        {
            if (nx < 0.0 || nx < (double) n - 8192.0) { reset(); nx = (double) n + 0.02 * sr; }   // (starts with a whole grain, not in the middle of one)
            for (int q = 0; q < 4; ++q)
            {
                const double tin = nx - lat;
                double mt = tin, mT = 0.006 * sr, ho, step, hop, g = 1.0;
                bool mv = false;
                if (free)
                {
                    ho = 0.020 * sr; hop = ho; step = ratio;
                    // (its reads must not run past the newest sample)
                    if (nx - ho > (double) n) break;
                    mt = std::min (tin, (double) n - ho * std::max (0.0, step - 1.0) - ho * 1.05);
                    if (lastC >= 0.0) mt = fit (in, mt, ho, step, sr);
                    lastC = mt; lastT = nx; lastStep = step;
                }
                else
                {
                    if (! marks.nearest (tin, mt, mT, mv)) break;
                    if (mv)
                    {
                        step = beta; hop = mT / ratio; ho = hop;
                        double hs = ho * step;
                        if (hs > 1.25 * mT) { hs = 1.25 * mT; ho = hs / step; }
                        if (ratio > 1.0 && hs > mT) { hs = mT; ho = hs / step; }
                        hop *= 1.0 + uneven * 0.05 * jz;
                        g *= 1.0 + uneven * 0.25 * jz;
                        g *= std::sqrt (std::max (0.25, std::min (1.0, hop / ho))) * std::pow (1.0 / ratio, 0.35);
                    }
                    else { step = betaUnvoiced; ho = 0.006 * sr; hop = ho * (0.8 + 0.4 * uq); mt = tin; }
                    lastC = -1.0;
                    if (nx - ho > (double) n) break;
                }
                const double up = std::max (0.0015 * sr, std::min (ho, nx - (double) n));
                for (auto& gr : grains)
                    if (! gr.on) { gr = { mt, (double) n + up, up, ho, g, step, true }; break; }   // (a wide grain after a narrow one starts now, with a steeper rise: no step)
                uq = rng.uni();
                if (mv) { queue[(size_t) (qw++ & 15)] = nx - 0.3 * hop; jz += (rng.bip() - jz) * 0.3; }
                else jz *= 0.7;
                voicedNow = mv;
                nx += std::max (8.0, hop);
            }
            double y = 0.0;
            for (auto& g : grains)
            {
                if (! g.on) continue;
                const double k = (double) n - g.mid;
                if (k >= g.fall) { g.on = false; continue; }
                if (k <= -g.rise) continue;
                const double p = std::min ((double) n - 2.0, g.c + k * g.step);
                y += in.read (p) * sk::hann01 (0.5 + 0.5 * k / (k < 0.0 ? g.rise : g.fall)) * g.g;
            }
            return y;
        }

    private:
        // where round 'want' does a new grain continue the one before it best? (6 ms either way)
        double fit (const History& in, double want, double ho, double step, double sr) const
        {
            const int st = std::max (1, (int) std::lround (sr / 12000.0)), R = (int) (0.006 * sr);
            const double a0 = lastC + (nx - ho - lastT) * lastStep, b0 = want - ho * step;   // where the old grain is, and the new one starts
            const int L = (int) (ho * step * 0.9);
            double bs = -9.0; int bd = 0;
            for (int d = -R; d <= 0; d += st)
            {
                double xy = 0.0, xx = 1.0e-9, yy = 1.0e-9;
                for (int k = 0; k < L; k += 2 * st) { const double a = in.at ((int64_t) a0 + k), b = in.at ((int64_t) b0 + d + k); xy += a * b; xx += a * a; yy += b * b; }
                const double q = xy / std::sqrt (xx * yy) - 0.05 * std::abs (d + R / 2) / R;
                if (q > bs) { bs = q; bd = d; }
            }
            return want + bd;
        }
        struct Grain { double c = 0.0, mid = 0.0, rise = 1.0, fall = 1.0, g = 0.0, step = 1.0; bool on = false; };   // read round c, loudest at mid
        std::array<Grain, 16> grains {};
        std::array<double, 16> queue {};
        int64_t qw = 0, qr = 0;
        double nx = -1.0, jz = 0.0, uq = 0.5, lastC = -1.0, lastT = 0.0, lastStep = 1.0;
    };

    //==========================================================================
    // Breath: noise in 22 bands, each as loud as the voice is there, moved to the creature's size
    struct Whisper
    {
        static constexpr int NB = 22;
        void prepare (double sr)
        {
            lr = std::log (9500.0 / 200.0) / (NB - 1);
            for (int k = 0; k < NB; ++k)
            {
                const double f = 200.0 * std::exp (lr * k);
                an[(size_t) k].bandpass (sr, f, 3.6); an2[(size_t) k] = an[(size_t) k];
                nz[(size_t) k].bandpass (sr, f, 3.0); nz2[(size_t) k] = nz[(size_t) k];
                env[(size_t) k].set (sr, 0.005, 0.022);
                w[(size_t) k] = (f < 700.0 ? 0.25 : f < 1400.0 ? 0.6 : 1.0) / std::sqrt ((1.0 / 3.0) * (sk::pi * f / 6.0) * 0.5 / (sr * 0.5));
            }
            reset();
        }
        void reset() { for (auto* a : { &an, &an2, &nz, &nz2 }) for (auto& b : *a) b.reset(); for (auto& e : env) e.v = 0.0; }
        void setSize (double semis) { shift = semis / 12.0 * std::log (2.0) / lr; }
        inline double process (double x, double noise)
        {
            for (int k = 0; k < NB; ++k) env[(size_t) k].process (an2[(size_t) k].process (an[(size_t) k].process (x)));
            double y = 0.0;
            for (int k = 0; k < NB; ++k)
            {
                const double p = k - shift;
                double v = 0.0;
                if (p <= 0.0) v = env[0].v * (p < -2.0 ? 0.3 : 1.0);
                else if (p < NB - 1) { const int i = (int) p; const double t = p - i; v = env[(size_t) i].v * (1.0 - t) + env[(size_t) (i + 1)].v * t; }
                y += nz2[(size_t) k].process (nz[(size_t) k].process (noise)) * v * w[(size_t) k];
            }
            return y;
        }
    private:
        double lr = 0.18, shift = 0.0;
        std::array<sk::Biquad, NB> an, an2, nz, nz2;
        std::array<sk::Env, NB> env;
        std::array<double, NB> w {};
    };

    //==========================================================================
    // What a rough throat does: some pulses come out weaker than others. Only above the note itself (the note stays steady), and with a soft
    // fold that is the same at any level. While there are no pulses it flutters loosely.
    struct Roughness
    {
        void prepare (double sampleRate) { sr = sampleRate; nrm.set (sr, 0.004, 0.05); kFlut = stepFor (0.0025, sr); kBub = stepFor (0.0095, sr); reset(); }
        void reset()
        {
            cut = cutT = 150.0; h1.highpass (sr, cut, 0.54); h2.highpass (sr, cut, 1.3); h1.reset(); h2.reset();
            nrm.v = 0.0; now = target = bub = bubT = 1.0; k = 0.01; dn = 0.5; x1 = 0.0; pos = wait = 0; len = 2;
        }
        // a pulse of the creature lands: type, depth, its pitch
        void pulse (int type, double depth, double f, sk::Rng& rng)
        {
            dn += (rng.uni() - dn) * 0.35;
            const double q = depth * (0.75 + 0.5 * dn);
            if (++pos >= len)
            {
                pos = 0;
                const double u = rng.uni();
                len = type == 0 ? (u < 0.86 ? 2 : 3) : type == 1 ? (u < 0.45 ? 2 : u < 0.8 ? 3 : 4)
                    : type == 2 ? std::max (2, (int) std::lround (f / (24.0 + 10.0 * rng.uni()))) : 2;
            }
            double g;
            if (type == 2)      g = pos == 0 ? 1.0 + 0.5 * q : 1.0 - 0.98 * q * (pos == 1 ? 0.6 : 1.0);
            else if (type == 3) g = pos == 0 ? 1.0 : 1.0 - 0.6 * q;
            else                g = pos == 0 ? 1.0 + 0.4 * q : 1.0 - (type == 1 ? 1.05 : 0.98) * q * (pos == 1 ? 1.0 : 0.7);
            target = std::max (0.02, g);
            k = stepFor (0.10 / std::max (40.0, f), sr);
            const double c = sk::clampd (1.35 * f, 90.0, 500.0);
            cutT = c;
        }
        inline double process (double v, int type, double depth, bool voiced, sk::Rng& rng)
        {
            if (depth < 0.001) { h2.process (h1.process (v)); return v; }
            if (! voiced && --wait <= 0) { wait = (int) (sr * (0.011 + 0.012 * rng.uni())); target = rng.chance (0.5) ? 1.1 : std::max (0.1, 1.0 - 0.6 * depth); k = kFlut; }
            now += (target - now) * k;
            if ((++tick & 15) == 0 && std::abs (cutT - cut) > 0.5)   // (glides: a filter that jumps clicks)
            {
                cut += (cutT - cut) * 0.03; h1.highpass (sr, cut, 0.54); h2.highpass (sr, cut, 1.3);
            }
            double hi = h2.process (h1.process (v));
            const double lo = v - hi, e = std::max (nrm.process (hi), 0.4 * std::abs (hi)) + 1.0e-5;   // (never far under the wave: the first peak of a word is not squared off)
            if (type == 3)
            {
                if (voiced && --wait <= 0) { wait = (int) (sr * (0.03 + 0.06 * rng.uni())); bubT = rng.uni() < 0.55 ? 1.0 - 0.75 * std::min (1.0, depth) * rng.uni() : 1.0; }
                bub += (bubT - bub) * kBub;
                hi *= bub;
            }
            hi *= now;
            const double dr = (type == 1 ? 1.5 : 0.9) * depth, x = hi / e * 0.6 * dr + 0.12 * dr;
            const double y = std::abs (x - x1) < 1.0e-5 ? std::tanh (0.5 * (x + x1)) : (lcosh (x) - lcosh (x1)) / (x - x1);   // (averaged over the step: no digital edge)
            x1 = x;
            const double sat = (y - std::tanh (0.12 * dr)) * e / (0.6 * dr) * (1.0 + 0.2 * dr);
            return lo + hi + (sat - hi) * std::min (1.0, 1.1 * depth);
        }
        double now = 1.0;
    private:
        static double lcosh (double a) { a = std::abs (a); return a + std::log1p (std::exp (-2.0 * a)) - 0.69314718055994531; }
        double sr = 48000.0, target = 1.0, k = 0.01, cut = 150.0, cutT = 150.0, dn = 0.5, x1 = 0.0, bub = 1.0, bubT = 1.0, kFlut = 0.01, kBub = 0.002;
        int pos = 0, len = 2, wait = 0, tick = 0;
        sk::Biquad h1, h2;
        sk::Env nrm;
    };

    //==========================================================================
    // Input = Anything Else only: moves the sound's spectral envelope by some semitones (Size): each of
    // 20 bands is scaled by the envelope found 'shift' further down (or up).
    struct FormantBank
    {
        static constexpr int NB = 20;

        void prepare (double sr)
        {
            lr = std::log (8000.0 / 90.0) / (NB - 1);
            for (int k = 0; k < NB; ++k)
            {
                bp[(size_t) k].bandpass (sr, 90.0 * std::exp (lr * k), 2.6);
                env[(size_t) k].set (sr, 0.004, 0.035);
            }
            reset();
        }
        void reset() { for (auto& b : bp) b.reset(); for (auto& e : env) e.v = 0.0; g.fill (1.0); gt.fill (1.0); }

        void control (double semis, double blend)
        {
            const double o = semis / 12.0 * std::log (2.0) / lr;   // in bands
            double mx = 0.0;
            for (auto& e : env) mx = std::max (mx, e.v);
            const double fl = 1.0e-5 + 0.03 * mx;
            for (int k = 0; k < NB; ++k)
            {
                const double src = k - o;
                double e;
                if (src <= 0.0) e = env[0].v;
                else if (src >= NB - 1) e = src > NB ? 0.0 : env[NB - 1].v * (NB - src);
                else
                {
                    const int i0 = (int) src;
                    const double fr = src - i0;
                    e = env[(size_t) i0].v * (1.0 - fr) + env[(size_t) (i0 + 1)].v * fr;
                }
                const double r = sk::clampd ((e + fl) / (env[(size_t) k].v + fl), 0.06, 6.0);
                gt[(size_t) k] = std::pow (r, blend);
            }
        }

        inline double process (double x)
        {
            double y = 0.0;
            for (int k = 0; k < NB; ++k)
            {
                const double b = bp[(size_t) k].process (x);
                env[(size_t) k].process (b);
                g[(size_t) k] += (gt[(size_t) k] - g[(size_t) k]) * 0.01;
                y += b * g[(size_t) k];
            }
            return y * 0.442;   // the 20 bands sum to +7.1 dB, flat within 0.7 dB
        }

        double lr = 0.236;
        std::array<sk::Biquad, NB> bp;
        std::array<sk::Env, NB> env;
        std::array<double, NB> g {}, gt {};
    };

    //==========================================================================
    // K-weighting (BS.1770: a high shelf and a high-pass), so Auto Level measures loudness as heard and a deep creature is not
    // quieter than a thin one at the same power.
    struct KWeight
    {
        sk::Biquad shelf, hpf;
        void prepare (double sr) { shelf.highShelf (sr, 1681.0, 4.0); hpf.highpass (sr, 38.1, 0.5); reset(); }
        void reset() { shelf.reset(); hpf.reset(); }
        inline double process (double x) { return hpf.process (shelf.process (x)); }
    };

    //==========================================================================
    // The Beast (3.2.0): your own animal recordings (memory slots 1 to 4) played as grains under the voice.
    // It sounds only while you do, as loud as you are; its grains are resampled to bend with your pitch, and a
    // 16-band vocoder gives it the shape of your words (Shape).
    struct Beast
    {
        static constexpr int NB = 16;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            const double lr = std::log (7000.0 / 110.0) / (NB - 1);
            for (int k = 0; k < NB; ++k)
            {
                hz[(size_t) k] = 110.0 * std::exp (lr * k);
                bpV[(size_t) k].bandpass (sr, hz[(size_t) k], 3.0);
                bpB[(size_t) k].bandpass (sr, hz[(size_t) k], 3.0);
                bpS[(size_t) k].bandpass (sr, hz[(size_t) k], 3.0);
                envV[(size_t) k].set (sr, 0.006, 0.05);
                envB[(size_t) k].set (sr, 0.006, 0.05);
            }
            vEnv.set (sr, 0.005, 0.07);
            rawEnv.set (sr, 0.008, 0.09);
            mixEnv.set (sr, 0.006, 0.07);
            glen = (int) (0.08 * sr);
            reset();
        }
        void reset()
        {
            for (auto* a : { &bpV, &bpB, &bpS }) for (auto& b : *a) b.reset();
            for (auto& e : envV) e.v = 0.0;
            for (auto& e : envB) e.v = 0.0;
            vEnv.v = rawEnv.v = mixEnv.v = 0.0;
            for (auto& g : gr) g.on = false;
            head = 0.0; nextGrain = 0; quietN = 1 << 30;
        }

        // the voice's bands (call every sample while the Beast is on); x = the voice, aligned with the creature
        inline double listen (double x)
        {
            for (int k = 0; k < NB; ++k) envV[(size_t) k].process (bpV[(size_t) k].process (x));
            return vEnv.process (x);
        }

        // src: the recording (len samples); ratio: the grains' resampling (pitch); shape 0..1. Returns the Beast's sample.
        // onset: a new phrase begins (the recording starts again from its attack).
        inline double process (const float* src, int len, double ratio, double shape, bool onset, sk::Rng& rng)
        {
            if (src == nullptr || len < glen * 3) return 0.0;
            if (onset) { head = 0.0; for (auto& g : gr) g.on = false; nextGrain = 0; }
            // a grain every half grain length, round the play head (a little jitter, so it never sounds looped)
            if (--nextGrain <= 0)
            {
                nextGrain = glen / 2;
                for (auto& g : gr)
                    if (! g.on)
                    {
                        const double span = glen * ratio + 4.0;
                        double st = head + (head > 0.0 ? rng.bip() * 0.012 * sr : 0.0);
                        st = std::max (0.0, std::min ((double) len - span - 2.0, st));
                        g.pos = st; g.k = 0; g.step = ratio; g.on = true;
                        break;
                    }
            }
            head += 1.0;
            const double loopStart = 0.15 * len, loopEnd = (double) len - glen * ratio - 8.0;
            if (head > loopEnd) head = loopStart + rng.uni() * 0.1 * len;

            double y = 0.0;
            for (auto& g : gr)
            {
                if (! g.on) continue;
                if (g.k >= glen) { g.on = false; continue; }
                const double w = sk::hann01 ((double) g.k / glen);
                y += read4 (src, len, g.pos) * w;
                g.pos += g.step; ++g.k;
            }
            // its own loudness taken out, so it follows yours (at most x 12)
            const double re = rawEnv.process (y);
            y *= std::min (12.0, 1.0 / (re + 1.0e-4));
            // the vocoder: each band of the Beast scaled to the voice's band
            double voc = 0.0;
            if (shape > 0.001)
                for (int k = 0; k < NB; ++k)
                {
                    const double b = bpB[(size_t) k].process (y);
                    const double eb = envB[(size_t) k].process (b);
                    const double gk = std::min (8.0, (envV[(size_t) k].v + 1.0e-6) / (eb + 1.0e-4));
                    voc += bpS[(size_t) k].process (b * gk);
                }
            const double z = y * (1.0 - shape) + voc * shape * 2.2;
            const double me = mixEnv.process (z);
            return z * std::min (10.0, vEnv.v / (me + 1.0e-4));
        }

        int quietN = 1 << 30;

    private:
        static inline double read4 (const float* s, int len, double p)
        {
            const int i = (int) p;
            const double t = p - i;
            auto at = [&] (int j) { return (double) s[std::max (0, std::min (len - 1, j))]; };
            const double ym = at (i - 1), y0 = at (i), y1 = at (i + 1), y2 = at (i + 2);
            const double c1 = 0.5 * (y1 - ym), c2 = ym - 2.5 * y0 + 2.0 * y1 - 0.5 * y2, c3 = 0.5 * (y2 - ym) + 1.5 * (y0 - y1);
            return ((c3 * t + c2) * t + c1) * t + y0;
        }
        struct Grain { double pos = 0, step = 1; int k = 0; bool on = false; };
        double sr = 48000.0, head = 0.0;
        int glen = 3840, nextGrain = 0;
        std::array<Grain, 4> gr {};
        std::array<double, NB> hz {};
        std::array<sk::Biquad, NB> bpV, bpB, bpS;
        std::array<sk::Env, NB> envV, envB;
        sk::Env vEnv, rawEnv, mixEnv;
    };

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr int kPack = 6;
        static constexpr double kLatMs = 66.0;      // the voices' look-ahead (the dry is delayed by the same)

        struct View
        {
            float level = 0, jaw = 0, growl = 0, breath = 0, under = 0, pack = 0, beast = 0, idle = 0, distance = 0, room = 0;
            float f0 = 0, voice = 0;                 // your pitch now (0: none); how loud the creature's own voice is
            int packCount = 0, creature = 2, growlType = 0;
            bool voiced = false, quiet = true;       // quiet: Clean is holding a pause down
            // the take (slot 0, for renders) and the Beast's recordings (slots 1 to 4)
            int memVersion = 0, captures = 0, beastMask = 0, beastPlaying = -1;
            bool armed = false, recording = false;
            float recProgress = 0;
        };

        // memory: slot 0 = the take you render, slots 1 to 4 = the Beast's recordings (10 s each, saved with the session)
        static constexpr int SLOTS = 5;
        static constexpr double kMemSeconds = 10.0;

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            latD = (int) std::lround (kLatMs * 0.001 * sr);
            in.init ((int) (0.5 * sr));
            dryL.init (latD + 64); dryR.init (latD + 64);
            tracker.prepare (sr); marks.prepare (sr); whisper.prepare (sr); rough.prepare (sr); beast.prepare (sr);
            for (auto& b : bank) b.prepare (sr);
            for (size_t i = 0; i < drift.size(); ++i) drift[i].set (sr, i < 2 ? 1.3 : 0.8);
            echo.init ((int) (1.3 * sr));
            echoLp.c = sk::lpCoef (3000.0, sr); echoHp.c = sk::lpCoef (140.0, sr);
            reverb.prepare (sr, 2.4, 6661u);
            reverb.setDiffusion (0.6);
            limiter.prepareBassSafe (sr);
            spatial.prepare (sr);
            for (auto* k : { &kwIn, &kwL, &kwR, &kwC }) k->prepare (sr);
            underLp.lowpass (sr, 1500.0, 0.6); underHp.highpass (sr, 32.0, 0.7);
            airHp.highpass (sr, 350.0, 0.7);
            deEssHp.highpass (sr, 4800.0, 0.7);
            dsHi.set (sr, 0.001, 0.03); dsAll.set (sr, 0.004, 0.08);
            idleBp.bandpass (sr, 1100.0, 0.7); idleBp2.bandpass (sr, 800.0, 7.0);
            purrLp.c = sk::lpCoef (260.0, sr); idleLp.c = sk::lpCoef (3600.0, sr);
            jawEnv.set (sr, 0.01, 0.08);
            kFastUp = stepFor (0.0052, sr); kFastDn = stepFor (0.052, sr); kSlow0 = stepFor (0.052, sr); kSlow = stepFor (0.87, sr);
            floorUp = std::exp (0.072 / sr);                       // the noise floor may rise by 0.6 dB a second
            kLev = stepFor (0.104, sr); kGateUp = stepFor (0.0035, sr); kGateDn = stepFor (0.050, sr);
            kDsDn = stepFor (0.0007, sr); kDsUp = stepFor (0.0104, sr); kLvl = stepFor (0.0104, sr); kActive = stepFor (0.026, sr);
            kPow = 1.0 / (0.5 * sr); kMk0 = stepFor (0.026, sr); kMk = stepFor (0.52, sr); kGain = stepFor (0.012, sr);
            echoXStep = 1.0 / (0.02 * sr);
            cap = (int) (kMemSeconds * sr);
            mAudio.assign ((size_t) SLOTS * (size_t) cap, 0.0f);
            mMeta.assign ((size_t) SLOTS * 3, 0.0f);
            capture.prepare (sr, kMemSeconds); capture.setTidy (true);
            reset();
        }

        // ---- memory (the kit's hasMemory contract) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) SLOTS * (size_t) cap, 0.0f);
                mMeta.assign ((size_t) SLOTS * 3, 0.0f);
            }
            ++memVersion;
        }
        // for renders: the processor's packed memory (audio = slots one after another; meta = [rate, slots, (length, peak, flag) each]),
        // at the rate it was packed at (the caller renders at that rate)
        void loadPacked (const std::vector<float>& audio, const std::vector<float>& meta)
        {
            std::fill (mAudio.begin(), mAudio.end(), 0.0f);
            std::fill (mMeta.begin(), mMeta.end(), 0.0f);
            if (meta.size() < 2) return;
            const int inSlots = std::min ((int) meta[1], (int) (meta.size() - 2) / 3);
            size_t off = 0;
            for (int sl = 0; sl < inSlots; ++sl)
            {
                const int len = (int) meta[(size_t) (2 + sl * 3)];
                if (sl < SLOTS && len > 0 && off + (size_t) len <= audio.size())
                {
                    const int n = std::min (cap, len);
                    std::copy (audio.begin() + (long) off, audio.begin() + (long) off + n, mAudio.begin() + (long) sl * cap);
                    mMeta[(size_t) (sl * 3)] = (float) n;
                    mMeta[(size_t) (sl * 3 + 1)] = meta[(size_t) (3 + sl * 3)];
                    mMeta[(size_t) (sl * 3 + 2)] = meta[(size_t) (4 + sl * 3)];
                }
                off += (size_t) std::max (0, len);
            }
            ++memVersion;
        }
        int slotLength (int sl) const { return (int) mMeta.size() >= SLOTS * 3 ? (int) mMeta[(size_t) (sl * 3)] : 0; }
        const float* slotData (int sl) const { return mAudio.empty() ? nullptr : mAudio.data() + (size_t) sl * (size_t) cap; }

        // Renders: a pitch track worked out over the whole take (LichRender.h) replaces the live tracker.
        // f0 and voiced hold one value per 'hop' samples of the input; nullptr goes back to the live tracker.
        void setPitchTrack (const std::vector<float>* f0s, const std::vector<unsigned char>* vs, int hopSamples)
        {
            trackF0 = f0s; trackV = vs; trackHop = std::max (1, hopSamples);
        }

        void reset()
        {
            in.clear(); dryL.clear(); dryR.clear(); echo.clear();
            tracker.reset(); marks.reset(); whisper.reset(); rough.reset(); beast.reset(); capture.reset();
            main.reset(); under.reset();
            for (auto& p : pack) p.reset();
            for (auto& b : bank) b.reset();
            for (auto* f : { &loShelf, &hiShelf, &bell, &chestA, &chestB, &hp, &lp, &underLp, &underHp, &airHp, &deEssHp, &idleBp, &idleBp2 }) f->reset();
            for (auto& l : distLp) l.s = 0.0;
            for (auto* k : { &kwIn, &kwL, &kwR, &kwC }) k->reset();
            echoLp.s = echoHp.s = purrLp.s = idleLp.s = 0.0;
            reverb.reset(); limiter.reset(); spatial.reset();
            dsHi.v = dsAll.v = jawEnv.v = 0.0;
            fast = lvl = 0.0; slow = 0.05; floorE = 2.0e-5; lev = levT = levD = gate = dsG = 1.0; ctl = 0; n = 0;
            pushed = 0.62; f0 = 120.0; active = 0.0; activeN = 0; powIn = powOut = 0.0; mk = 1.0;
            silentT = 10.0; idleG = 0.0; varPitch = varSize = varGrowl = 0.0;
            beastRatio = 1.0; beastLf = 0.0; beastLfSet = false; beastCur = 1; beastOut = 0.0;
            echoTail = 0.0; echoX = 1.0; monoS = 0.0; bankMix = bankT = 0.0;
            snap = true; dirty = true; toneFresh = true;
        }

        int getLatencySamples() const { return limiter.latency() + latD; }
        int maxLatencySamples() const { return getLatencySamples(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); placed = false; dirty = true; }
        }

        void regenerate (unsigned int seed) { rng.seed (seed); rngPack.seed (seed * 7u + 1u); marks.rng.seed (seed + 3u); }
        void command (int c) { if (c == cmdArm) capture.toggle(); }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            auto pick = [v] (int p, int count) { return std::max (0, std::min (count - 1, (int) std::lround (v[p]))); };

            creature = pick (pCreature, kNumCreatures);
            tPitch = v[pPitch]; tSize = v[pSize]; tChest = v[pChest]; alive = v[pAlive] / 100.0;
            g[gGrowl].t = v[pGrowl] / 100.0; growlType = pick (pGrowlType, 4);
            g[gBreath].t = v[pBreath] / 100.0;
            g[gUnder].t = v[pUnder] / 100.0; depth = pick (pUnderDepth, 3);
            packN = std::max (1, std::min (kPack, (int) std::lround (v[pPackCount])));
            packPitch = pick (pPackPitch, 4); loose = v[pLoose] / 100.0; width = v[pWidth] / 100.0;
            const double each = v[pPack] / 100.0 * 0.95 / std::sqrt ((double) packN);
            for (int i = 0; i < kPack; ++i) g[(size_t) (gPack0 + i)].t = i < packN ? each : 0.0;
            packAmt = v[pPack] / 100.0;
            room = pick (pRoom, 5);
            g[gRoom].t = v[pRoomAmount] / 100.0;
            g[gDist].t = v[pDistance] / 100.0;
            g[gEcho].t = v[pEcho] / 100.0;
            echoD = std::min (1.25 * sr, v[pEchoTime] * 0.001 * sr); echoFb = v[pEchoRepeats] / 100.0;
            g[gMix].t = v[pMix] / 100.0;
            g[gOut].t = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            free = v[pInput] > 0.5f;
            clean = v[pClean] / 100.0; vary = v[pVary] / 100.0;
            idleType = pick (pIdle, 5); idleLvl = v[pIdleLevel] / 100.0;
            g[gBeast].t = v[pBeast] / 100.0; beastSel = pick (pBeastSound, 5);
            beastFollow = v[pBeastFollow] / 100.0; beastShape = v[pBeastShape] / 100.0; beastPitch = v[pBeastPitch];
            if (dirty) { setRoom(); roomG = 1.0; }      // (later, another room waits until the old one has faded out: process())
            placed = false;
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double raw = 0.5 * (inL + inR);
            if ((int) mMeta.size() >= 3 && capture.process (raw, captureAllowed, mAudio.data(), mMeta.data(), cap)) ++memVersion;   // ARM INPUT: the take, slot 0

            // ---- Clean: levelled slowly, softened between words, the S eased ----
            const double a = std::abs (raw);
            fast += (a - fast) * (a > fast ? kFastUp : kFastDn);
            if (fast > floorE * 3.0 && fast > 4.0e-4) slow += (fast - slow) * (slow < 2.0e-3 ? kSlow0 : kSlow);
            floorE = std::min (floorE * floorUp, std::max (2.0e-5, fast));
            if (floorE < 2.0e-5) floorE = 2.0e-5;
            levT = 1.0 + (sk::clampd (0.09 / (slow + 1.0e-4), 0.25, 8.0) - 1.0) * clean;
            lev += (levT - lev) * kLev;
            if ((n & 15) == 0) gateT = sk::clampd (fast / (floorE * 2.5), 0.2, 1.0);
            gate += (gateT - gate) * (gateT > gate ? kGateUp : kGateDn);
            double x = raw * lev * (1.0 - (1.0 - gate) * std::min (1.0, clean / 0.6));
            {
                const double h = deEssHp.process (x), q = dsHi.process (h) / (dsAll.process (x) + 1.0e-5), t = q > 0.45 ? 0.45 / q : 1.0;
                dsG += (t - dsG) * (t < dsG ? kDsDn : kDsUp);
                x += (dsG - 1.0) * h * 0.8 * std::min (1.0, clean / 0.6);
            }
            lvl += (std::abs (x) - lvl) * kLvl;

            in.put (n, x);
            dryL.push (inL); dryR.push (inR);
            // (kept running with Input = Anything Else, so that going back to Voice finds them in step)
            if (trackF0 == nullptr) tracker.push (x);
            marks.push (x);
            marks.run ((double) n - tracker.lag + 0.021 * sr, [this] (double t) { return pitchAt (t); });
            for (auto& s : g) s.v += (s.t - s.v) * kGain;
            if (--ctl <= 0) { ctl = kCtl; control(); }
            if ((n & 15) == 0) { updatePlaces(); updateTone(); }

            // how loud you are, at the moment the creature is speaking (for the loudness match)
            const double xd = in.at (n - latD);
            active += (std::abs (xd) - active) * kActive;
            const bool act = active > 0.012 * std::min (1.0, lev);
            const double ki = kwIn.process (0.5 * (dryL.readInt (latD) + dryR.readInt (latD)));
            if (act) { powIn += (ki * ki - powIn) * kPow; ++activeN; }

            // ---- the voice and its growl ----
            const double fNow = f0 * main.ratio;
            double v = main.process (marks, in, n, latD, sr, rng, free);
            bankMix += (bankT - bankMix) * kGain * 0.4;
            if (bankMix > 1.0e-4) v += (bank[0].process (v) - v) * bankMix;
            const bool voiced = main.voicedNow && ! free;
            const double growl = sk::clampd ((g[gGrowl].v + (g[gGrowl].t > 0.001 ? varGrowl : 0.0)) * (0.55 + 0.75 * pushed), 0.0, 1.15);
            if (main.pulseDue (n)) rough.pulse (growlType, growl, fNow, rng);
            v = rough.process (v, growlType, growl, voiced, rng);

            // ---- breath, the throat below, the Beast, idle ----
            const double br = g[gBreath].v;
            if (br > 1.0e-4)
            {
                const double w = airHp.process (whisper.process (xd, rng.bip()));
                v = v * breathDuck + w * br * 1.25 * (voiced ? 0.55 + 0.45 * rough.now : 1.0);
            }
            if (g[gUnder].v > 1.0e-4) v += underHp.process (underLp.process (under.process (marks, in, n, latD, sr, rng, free))) * g[gUnder].v * 1.1;
            else under.sleep();
            beastOut = 0.0;
            if (g[gBeast].v > 1.0e-4)
            {
                const double ve = beast.listen (xd);
                bool onset = false;
                if (ve < 0.004) beast.quietN = std::min (beast.quietN + 1, 1 << 30);
                else { onset = beast.quietN > (int) (0.15 * sr); beast.quietN = 0; }
                if (onset && beastSel == 4)   // Cycle: the next recording that is there
                    for (int t = 0; t < 4; ++t) { beastCur = beastCur % 4 + 1; if (slotLength (beastCur) > 0) break; }
                const int sl = beastSel == 4 ? beastCur : beastSel + 1, len = slotLength (sl);
                if (len > 0) beastOut = beast.process (slotData (sl), len, beastRatio, beastShape, onset, rng) * g[gBeast].v * 1.1;
                v += beastOut;
            }
            if (idleG > 0.0) v += idleSample();

            // ---- the creature's tone and its chest: broad, nothing that rings ----
            v = lp.process (hiShelf.process (chestB.process (chestA.process (bell.process (loShelf.process (hp.process (v)))))));

            // ---- echo ----
            double ec = 0.0;
            if (g[gEcho].v > 1.0e-4 || echoTail > 1.0e-5)
            {
                if (echoD != echoTo && echoX >= 1.0) { echoFrom = echoTo; echoTo = echoD; echoX = 0.0; }   // a new time crossfades over 20 ms
                double e = echo.read (echoTo);
                if (echoX < 1.0) { const double e0 = echo.read (echoFrom); e = e0 + (e - e0) * echoX; echoX = std::min (1.0, echoX + echoXStep); }
                ec = echoLp.process (e);
                ec -= echoHp.process (ec);
                echoTail = std::max (echoTail * 0.99995, std::abs (e));
            }

            // ---- the pack, each in its place; the room; how far away it all is ----
            const double ds = g[gDist].v, near = 1.0 - 0.75 * ds, wet = g[gRoom].v;
            spatial.begin (bus);
            bus.add (v * near, centre);
            double all = v, send = v * wet;
            for (int i = 0; i < kPack; ++i)
            {
                const double gi = g[(size_t) (gPack0 + i)].v;
                if (gi < 1.0e-4) { pack[(size_t) i].sleep(); continue; }
                double q = pack[(size_t) i].process (marks, in, n, latD + packDelay[(size_t) i], sr, rngPack, free) * gi;
                bus.add (q * near, packPan[(size_t) i]);
                all += q; send += q * (wet * 1.4 + 0.08);
            }
            if (g[gEcho].v > 1.0e-4 || echoTail > 1.0e-5)
            {
                echo.push (sk::clampd (all * g[gEcho].v + ec * echoFb, -3.0, 3.0));
                bus.add (ec * 0.6 * near, sideL); bus.add (ec * 0.6 * near, sideR);
                send += ec * 0.25; all += ec * 0.6;
            }
            double o[8], rl, rr;
            reverb.processMulti (send + all * 0.35 * ds, o, rl, rr);
            roomG += ((roomNow == room ? 1.0 : 0.0) - roomG) * kGain * 0.4;
            if (roomNow != room && roomG < 1.0e-3) { reverb.reset(); setRoom(); }
            for (double& q : o) q *= 0.8 * roomG;
            spatial.reverb (bus, o, rl * 0.8 * roomG, rr * 0.8 * roomG);
            spatial.render (bus, out);
            const int no = spatial.outputs();
            {
                const double dm = std::min (1.0, ds * 50.0);      // (the filters always run, so Distance comes in without a step)
                for (int i = 0; i < no; ++i) { const double f = distLp[(size_t) i].process (out[i]); out[i] += (f - out[i]) * dm; }
            }

            // ---- as loud as you are, then the dry voice, then the ceiling ----
            {
                const double kl = kwL.process (out[0]), kr = kwR.process (out[1]);
                double p = kl * kl + kr * kr;
                if (no > 2) { const double kc = kwC.process (out[2]); p += kc * kc; for (int i = 4; i < no; ++i) p += out[i] * out[i]; }
                if (act)
                {
                    powOut += (0.5 * p - powOut) * kPow;
                    levD += (lev - levD) * kMk0;
                    const double t = std::sqrt ((powIn + 1.0e-9) / (powOut + 1.0e-9)) * 1.12;
                    mk += (sk::clampd (t, 0.02, 12.0) - mk) * (activeN < (int64_t) (0.25 * sr) ? kMk0 : kMk);
                }
            }
            const double wetG = mk * g[gOut].v * g[gMix].v * (ds > 1.0e-4 ? std::exp (-1.1513 * ds) : 1.0), dryG = g[gOut].v * (1.0 - g[gMix].v);
            for (int i = 0; i < no; ++i) out[i] *= wetG;
            for (int i = no; i < 8; ++i) out[i] = 0.0;
            if (dryG > 1.0e-6) { out[0] += dryL.readInt (latD) * dryG; out[1] += dryR.readInt (latD) * dryG; }
            limiter.process (out, no);
            outLvl = std::max (outLvl * 0.9997, std::abs (out[0]) + std::abs (out[1]) + (no > 2 ? std::abs (out[2]) : 0.0));
            jawNow = jawEnv.process (v * mk);
            ++n;
        }

        void fillView (View& vw) const
        {
            auto c01 = [] (double x) { return (float) std::max (0.0, std::min (1.0, x)); };
            vw.level = c01 (outLvl * 2.0);
            vw.jaw = c01 (jawNow * 6.0);
            vw.voice = c01 (jawNow * 3.0);
            vw.growl = c01 (g[gGrowl].v * (0.55 + 0.75 * pushed)); vw.growlType = growlType;
            vw.breath = c01 (g[gBreath].v); vw.under = c01 (g[gUnder].v); vw.pack = c01 (packAmt); vw.packCount = packN;
            vw.room = c01 (g[gRoom].v); vw.distance = c01 (g[gDist].v);
            vw.idle = c01 (idleG * std::min (1.0, idleEnv + 0.2));
            vw.creature = creature;
            const Estimate& e = tracker.at ((double) n - tracker.lag);
            vw.voiced = ! free && e.voiced && fast > 4.0e-4;
            vw.f0 = vw.voiced ? (float) e.f0 : 0.0f;
            vw.quiet = active < 0.012 * std::min (1.0, lev);
            vw.memVersion = memVersion; vw.captures = capture.captures; vw.armed = capture.armed; vw.recording = capture.recording;
            vw.recProgress = (float) capture.progress();
            vw.beastMask = 0;
            for (int sl = 1; sl < SLOTS; ++sl) if (slotLength (sl) > 0) vw.beastMask |= 1 << (sl - 1);
            vw.beastPlaying = g[gBeast].v > 0.001 ? (beastSel == 4 ? beastCur : beastSel + 1) : -1;
            vw.beast = c01 (std::abs (beastOut) * 4.0);
        }

    private:
        static constexpr int kCtl = 64;
        static constexpr double kLink = 0.8;        // how far the throat follows the pitch (a lower voice is a bigger creature)

        // the tone of each creature: low shelf, a broad bell (moves with the size), a high shelf (dB), a low-pass, and the Construct's fixed note
        struct Tone { double low, mid, midHz, midQ, top, lp, note; };
        static const Tone& tone (int c)
        {
            static const Tone t[kNumCreatures] =
            {
                { -2.0, 5.0, 1500.0, 0.8,  0.0, 20000.0, 0.0 },   // Ghoul
                { -6.0, 0.0, 1500.0, 0.8,  2.0, 20000.0, 0.0 },   // Wraith
                { -1.0, 3.0, 1500.0, 0.8,  0.0, 20000.0, 0.0 },   // Lich
                { -8.0, 4.0, 2800.0, 0.8,  0.0, 20000.0, 0.0 },   // Banshee
                {  0.0, 8.0,  750.0, 1.4, -4.5,  6500.0, 0.0 },   // Revenant
                {  1.0, 3.0, 1200.0, 0.8,  0.5, 20000.0, 0.0 },   // Demon
                {  3.0, 2.0,  700.0, 0.8, -2.0, 20000.0, 0.0 },   // Dragon
                {  1.5, 3.0,  900.0, 0.8, -1.0, 20000.0, 0.0 },   // Orc
                { -5.0, 6.0, 2300.0, 0.9,  3.0, 20000.0, 0.0 },   // Goblin
                { -8.0, 6.0, 3000.0, 0.8,  2.0, 20000.0, 0.0 },   // Insectoid
                {  0.0, 4.0, 1900.0, 0.8,  0.0, 20000.0, 0.0 },   // Eldritch
                {  0.0, 5.0, 1400.0, 1.3,  2.0, 20000.0, 116.0 }, // Construct
            };
            return t[c];
        }

        // the tone and the chest, eased from one creature to the next in small steps (every 16 samples; the filters are left alone once there)
        void updateTone()
        {
            const Tone& c = tone (creature);
            const double f = toneFresh ? 1.0 : 1.0 - std::exp (-16.0 / (0.045 * sr));
            double moved = 0.0;
            auto ease = [f, &moved] (double& x, double t, double span) { const double d = (t - x) * f; x += d; moved = std::max (moved, std::abs (d) / span); };
            ease (tn.low, c.low, 1.0); ease (tn.mid, c.mid, 1.0); ease (tn.midHz, c.midHz, 100.0); ease (tn.midQ, c.midQ, 1.0); ease (tn.top, c.top, 1.0); ease (tn.lp, c.lp, 1000.0);
            ease (toneChest, tChest, 10.0); ease (toneSize, toneThroat, 1.0);
            if (moved < 1.0e-5 && ! toneFresh) return;
            toneFresh = false;
            loShelf.lowShelf (sr, 220.0, tn.low + 0.02 * toneChest);
            hiShelf.highShelf (sr, 3000.0, tn.top);
            bell.peaking (sr, sk::clampd (tn.midHz * st2r (toneSize * 0.3), 200.0, 8000.0), tn.midQ, tn.mid);
            const double cf0 = sk::clampd (170.0 * st2r (toneSize * 0.5), 75.0, 320.0);
            chestA.peaking (sr, cf0, 1.1, 0.085 * toneChest);
            chestB.peaking (sr, cf0 * 2.3, 1.3, 0.045 * toneChest);
            hp.highpass (sr, sk::clampd (cf0 * 0.3, 28.0, 90.0), 0.7);
            lp.lowpass (sr, tn.lp, 0.6);
        }

        // a new place glides (every 16 samples, until it is there)
        void updatePlaces()
        {
            if (! gliding) return;
            const double f = toneFresh ? 1.0 : 1.0 - std::exp (-16.0 / (0.045 * sr));
            double left = 0.0;
            auto glide = [f, &left] (sk::Pan& p, const sk::Pan& t) { for (int k = 0; k < sk::MaxV; ++k) { const double d = t.g[k] - p.g[k]; p.g[k] += d * f; left = std::max (left, std::abs (d)); } };
            for (int i = 0; i < kPack; ++i) glide (packPan[(size_t) i], packPanT[(size_t) i]);
            glide (sideL, sideLT); glide (sideR, sideRT);
            gliding = left > 1.0e-5;
        }

        void setRoom()
        {
            static constexpr double size[5] = { 1.6, 2.3, 0.7, 1.2, 2.0 }, rt[5] = { 2.2, 3.6, 1.2, 0.8, 0.5 }, damp[5] = { 3800.0, 2600.0, 5200.0, 6500.0, 9000.0 };
            reverb.set (size[room], rt[room], damp[room], 0.6);
            roomNow = room;
        }

        Estimate pitchAt (double t) const
        {
            if (trackF0 == nullptr) return tracker.at (t);
            const size_t i = (size_t) std::max (0LL, std::min ((long long) trackF0->size() - 1, (long long) (t / trackHop)));
            if (trackF0->empty() || t < 0.0 || (long long) (t / trackHop) >= (long long) trackF0->size()) return {};
            return { std::max (55.0, std::min (800.0, (double) (*trackF0)[i])), (*trackV)[i] != 0 };
        }

        void control()
        {
            const double dt = kCtl / sr;
            const double cf = snap ? 1.0 : 1.0 - std::exp (-dt / 0.012), tf = snap ? 1.0 : 1.0 - std::exp (-dt / 0.045);
            if (snap) for (auto& s : g) s.v = s.t;
            if (snap) { echoFrom = echoTo = echoD; echoX = 1.0; }

            // a new take at every phrase
            if (lvl < 0.004) silentT += dt;
            else
            {
                if (silentT > 0.3 && vary > 0.001) { varPitch = vary * 1.5 * rng.bip(); varSize = vary * 1.3 * rng.bip(); varGrowl = vary * 0.25 * rng.bip(); }
                silentT = 0.0;
            }
            if (vary < 0.001) varPitch = varSize = varGrowl = 0.0;
            const bool wantIdle = idleType > 0 && silentT > 0.35;
            idleG += ((wantIdle ? 1.0 : 0.0) - idleG) * (wantIdle ? 0.03 : 0.25);
            if (! wantIdle && idleG < 0.002) idleG = 0.0;
            if (idleType == 2) idleBp2.bandpass (sr, 650.0 + 450.0 * idleEnv, 7.0);

            pitchS += (tPitch + varPitch - pitchS) * cf;
            sizeS += (tSize + varSize - sizeS) * cf;
            snap = false;

            // how hard you push: this moment against your own average
            const double db = 20.0 * std::log10 (std::max (1.0e-5, fast) / std::max (1.0e-5, slow));
            pushed += (sk::clampd (0.62 + db / 22.0, 0.15, 1.15) - pushed) * 0.2;

            const Estimate e = free ? Estimate {} : pitchAt ((double) n - latD);
            if (e.voiced) f0 += (e.f0 - f0) * 0.3;
            const Tone& c = tone (creature);
            const double w = drift[0].process (rng, kCtl) - 0.5, w2 = drift[1].process (rng, kCtl) - 0.5;
            double pit = pitchS + alive * (0.5 * w + 0.25 * w2);
            monoS += ((c.note > 0.0 && ! free ? 1.0 : 0.0) - monoS) * tf;
            if (monoS > 0.001 && e.voiced) pit += (pitchS + 12.0 * std::log2 (c.note > 0.0 ? c.note / e.f0 : 1.0) - pit) * monoS;
            const double throat = kLink * pitchS + sizeS;      // where the throat sits, in semitones
            const double even = 1.0 - monoS;

            main.ratio = sk::clampd (st2r (pit), 0.2, 4.0);
            main.beta = sk::clampd (st2r (throat + alive * 0.5 * w2), 0.36, 2.2);
            main.betaUnvoiced = sk::clampd (st2r (throat * 0.45), 0.6, 1.6);
            main.uneven = alive * 0.55 * even;
            whisper.setSize (throat * 0.7);

            under.ratio = std::max (0.12, main.ratio * (depth == 2 ? 0.25 : 0.5));
            under.beta = sk::clampd (st2r (throat - (depth == 0 ? 3.0 : 6.0)), 0.36, 2.0);
            under.betaUnvoiced = main.betaUnvoiced * 0.9;
            under.uneven = main.uneven * 1.4;

            for (int i = 0; i < kPack; ++i)
            {
                auto& s = pack[(size_t) i];
                const double d = drift[(size_t) (2 + i)].process (rngPack, kCtl) - 0.5, sg = i % 2 ? 1.0 : -1.0;
                static constexpr double scatter[3] = { -12.0, 7.0, -5.0 };
                const double iv = packPitch == 0 ? 0.0 : packPitch == 1 ? -12.0 : packPitch == 2 ? (i % 2 ? -12.0 : -5.0) : scatter[i % 3];
                s.ratio = sk::clampd (main.ratio * st2r (iv + sg * (0.12 + 0.10 * i) * (1.0 + 1.5 * loose) + d * (0.6 + 1.6 * loose)), 0.15, 4.0);
                s.beta = sk::clampd (main.beta * st2r (iv * 0.35 + sg * (0.7 + 0.5 * i) * (0.4 + loose)), 0.36, 2.2);
                s.betaUnvoiced = sk::clampd (main.betaUnvoiced * st2r (sg * (1.0 + 0.5 * i)), 0.5, 1.8);
                s.uneven = alive * 0.9;
                packDelayT[(size_t) i] = (0.007 + 0.004 * i + loose * (0.012 + 0.016 * ((i * 7) % 5))) * sr;
                packDelay[(size_t) i] += (packDelayT[(size_t) i] - packDelay[(size_t) i]) * (g[(size_t) (gPack0 + i)].v < 1.0e-3 ? 1.0 : tf);
            }

            // Anything Else: the grains carry the size with the pitch; the bank puts it where Size asks
            const double off = free ? throat - 12.0 * std::log2 (main.ratio) : 0.0;
            bankT = std::abs (off) > 0.05 ? 1.0 : 0.0;
            if (bankMix > 1.0e-4 || free) bank[0].control (off, std::min (1.0, std::abs (off) / 3.0));

            breathDuck = std::sqrt (std::max (0.0, 1.0 - 0.85 * g[gBreath].v * g[gBreath].v));

            toneThroat = throat;
            // the Beast bends with your pitch round its own long average
            if (e.voiced)
            {
                const double l2 = std::log2 (e.f0);
                if (! beastLfSet) { beastLf = l2; beastLfSet = true; }
                beastLf += (l2 - beastLf) * 0.002;
                beastRatio += (std::pow (2.0, sk::clampd ((l2 - beastLf) * beastFollow, -1.0, 1.0) + beastPitch / 12.0) - beastRatio) * 0.2;
            }
            else beastRatio += (st2r (beastPitch) - beastRatio) * 0.02;

            { const double lc = sk::lpCoef (20000.0 * std::pow (0.12, g[gDist].v), sr); for (auto& l : distLp) l.c = lc; }
            if (! placed)
            {
                placed = gliding = true;
                spatial.placePan (centre, 0.0, 0.0, 0.0);
                spatial.placePan (sideLT, -1.4 * width - 0.2, 0.1, -0.85 * width);
                spatial.placePan (sideRT, 1.4 * width + 0.2, 0.1, 0.85 * width);
                for (int i = 0; i < kPack; ++i)
                {
                    // one left, one right, from the outside in: as many on either side whatever the number
                    const int j = std::min (i, packN - 1), slot = j % 2 ? packN - 1 - j / 2 : j / 2;
                    const double p = (packN > 1 ? 2.0 * slot / (packN - 1) - 1.0 : 0.0) * width;
                    spatial.placePan (packPanT[(size_t) i], p * 2.6, 0.05, p);
                }
            }
        }

        // Idle: breath, wheeze, purr or snore while you are silent (through the same throat and chest).
        inline double idleSample()
        {
            idlePh += idleRate / sr;
            if (idlePh >= 1.0)
            {
                idlePh -= 1.0;
                const double base = idleType == 3 ? 0.40 : idleType == 4 ? 0.22 : idleType == 2 ? 0.30 : 0.28;
                idleRate = base * (0.85 + 0.3 * rng.uni());
                idleAmp = 0.8 + 0.4 * rng.uni();
            }
            const double p = idlePh;
            double e = 0.0;                                            // inhale small, then exhale big
            if (p < 0.38) { const double q = sk::sin01 (0.5 * p / 0.38); e = 0.55 * q * q; }
            else if (p >= 0.46 && p < 0.92) { const double q = sk::sin01 (0.5 * (p - 0.46) / 0.46); e = q * q; }
            idleEnv = e;
            const double n = rng.bip();
            double y = 0.0;
            switch (idleType)
            {
                case 1: y = idleBp.process (n) * e * 1.6; break;
                case 2: y = (idleBp2.process (n) * 2.4 + idleBp.process (n) * 0.35) * e; break;
                case 3:
                {
                    purrPh += 26.0 * (1.0 + 0.04 * 0.5) / sr;
                    if (purrPh >= 1.0) { purrPh -= 1.0; purrAlt = ! purrAlt; }
                    purrOsc += 88.0 / sr;
                    if (purrOsc >= 1.0) purrOsc -= 1.0;
                    const double pulse = std::exp (-purrPh * 9.0) * (purrAlt ? 1.0 : 0.6);
                    y = purrLp.process (pulse * (0.9 * sk::sin01 (purrOsc) + 0.5 * n)) * (0.65 + 0.35 * sk::sin01 (p)) * 2.2;
                    break;
                }
                default:
                {
                    snorePh += 30.0 / sr;
                    if (snorePh >= 1.0) snorePh -= 1.0;
                    const double fl = 0.35 + 0.65 * (0.5 + 0.5 * sk::sin01 (snorePh));
                    y = idleBp.process (n) * (p < 0.46 ? e * fl * 2.8 : e * 0.8);
                    break;
                }
            }
            static constexpr double kIdleGain[5] = { 0.0, 0.9, 1.0, 0.55, 1.0 };   // (1.18: Wheeze and Snore were 1.5 and 1.4)
            y += (idleLp.process (y) - y) * 0.8;
            return y * idleAmp * idleLvl * idleG * 0.11 * kIdleGain[idleType];
        }

        //======================================================================
        double sr = 48000.0;
        sk::Rng rng, rngPack;
        std::array<float, kNumParams> last {};
        bool dirty = true, snap = true, placed = false, free = false;
        int ctl = 0, latD = 3168;
        int64_t n = 0;

        // what the knobs ask for
        int creature = 2, growlType = 0, depth = 0, packN = 3, packPitch = 0, room = 0, idleType = 0;
        double tPitch = -5.0, tSize = 0.0, tChest = 30.0, alive = 0.4, loose = 0.4, width = 0.7, packAmt = 0.0, echoD = 18000.0, echoFb = 0.35, clean = 0.6, vary = 0.0;
        double pitchS = -5.0, sizeS = 0.0;
        // the amounts, smoothed every sample
        enum { gGrowl = 0, gBreath, gUnder, gRoom, gDist, gEcho, gMix, gOut, gBeast, gPack0, gCount = gPack0 + kPack };
        struct Gain { double v = 0.0, t = 0.0; };
        std::array<Gain, gCount> g {};
        double kGain = 0.002;
        double toneChest = 30.0, toneSize = -4.0, toneThroat = -4.0;
        bool toneFresh = true, gliding = true;
        Tone tn { -1.0, 3.0, 1500.0, 0.8, 0.0, 20000.0, 0.0 };

        // Clean and loudness
        double kFastUp = 0, kFastDn = 0, kSlow0 = 0, kSlow = 0, floorUp = 1, kLev = 0, kGateUp = 0, kGateDn = 0, kDsDn = 0, kDsUp = 0, kLvl = 0, kActive = 0, kPow = 0, kMk0 = 0, kMk = 0;
        double fast = 0, slow = 0.05, floorE = 2.0e-5, lev = 1, levT = 1, levD = 1, gate = 1, gateT = 1, dsG = 1, lvl = 0, active = 0, powIn = 0, powOut = 0, mk = 1, pushed = 0.62;
        int64_t activeN = 0;
        sk::Biquad deEssHp;
        sk::Env dsHi, dsAll, jawEnv;
        KWeight kwIn, kwL, kwR, kwC;

        // the voices
        History in;
        sk::Ring dryL, dryR;
        Tracker tracker;
        Pulses marks;
        Throat main, under;
        std::array<Throat, kPack> pack;
        std::array<double, kPack> packDelay {}, packDelayT {};
        std::array<sk::Drift, 2 + kPack> drift;
        std::array<FormantBank, 1> bank;
        Whisper whisper;
        Roughness rough;
        double f0 = 120.0, varPitch = 0, varSize = 0, varGrowl = 0, monoS = 0, bankMix = 0, bankT = 0, breathDuck = 1;
        sk::Biquad loShelf, hiShelf, bell, chestA, chestB, hp, lp, underLp, underHp, airHp;
        const std::vector<float>* trackF0 = nullptr;
        const std::vector<unsigned char>* trackV = nullptr;
        int trackHop = 1;

        // place
        sk::Fdn8 reverb;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Limiter limiter;
        sk::Pan centre, sideL, sideR, sideLT, sideRT;
        std::array<sk::Pan, kPack> packPan {}, packPanT {};
        std::array<sk::Lp1, sk::MaxV> distLp;
        sk::Ring echo;
        sk::Lp1 echoLp, echoHp;
        double echoFrom = 18000.0, echoTo = 18000.0, echoX = 1.0, echoXStep = 0.001, echoTail = 0.0, roomG = 1.0;
        int roomNow = 0;

        // the Beast and the take
        Beast beast;
        sk::Capture capture;
        std::vector<float> mAudio, mMeta;
        int cap = 480000, memVersion = 0, beastSel = 4, beastCur = 1;
        bool captureAllowed = true, beastLfSet = false;
        double beastFollow = 0.7, beastShape = 0.6, beastPitch = 0.0, beastRatio = 1.0, beastLf = 0.0, beastOut = 0.0;

        // idle
        double silentT = 10.0, idleLvl = 0.5, idleG = 0, idlePh = 0, idleRate = 0.3, idleAmp = 1, idleEnv = 0, purrPh = 0, purrOsc = 0, snorePh = 0;
        bool purrAlt = false;
        sk::Biquad idleBp, idleBp2;
        sk::Lp1 purrLp, idleLp;

        double outLvl = 0, jawNow = 0;
    };
}
