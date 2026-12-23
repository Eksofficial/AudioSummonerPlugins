#pragma once

// Forsaken's ending (plain C++, no JUCE): everything after the cut, made from the moment just before it.
//
//   history  the last 1.5 s before the cut, stereo, copied in at the cut
//   Hold     a 1 s loop that goes on where the history stops: pieces of the last moment (Grab), each laid over the end of the
//            one before where the two waveforms agree best, at equal power whatever their likeness. The region is shortened when
//            its level is far from the level at the cut (an attack just before it is not repeated), and a rising or falling level
//            in it is evened out. The join itself is exact: the difference between the held piece and the real end of the sound is
//            carried on by linear prediction (Burg) and fades within 8 ms (sooner when the prediction stops making sense), so sample, slope and tone run through the cut.
//   ending   ten ways to collapse: the Hold is read like a tape at a moving speed, through a moving filter, a drive that works
//            on the sound's own level, and a gain, with grains, shards, a backward read or slams beside it. Every ending starts as
//            the untouched Hold and moves away from it in the first milliseconds.
//   Space    a reverb of the ending only.
//
// An ending depends only on its history, settings, seed and variation number, never on the host's blocks: live, in the window
// and in the exported files it is the same. No allocation after prepare(). About one Hold second is made in the first 125 ms.

#include "SkDsp.h"
#include "ForsakenParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace fsk
{
    using sk::clampd;
    inline double smooth (double x) { x = clampd (x, 0.0, 1.0); return x * x * (3.0 - 2.0 * x); }
    inline double st2r (double st) { return std::exp2 (st / 12.0); }

    // Exit points fall on whole milliseconds, so the time in a file's name is the exact place to stop the source at.
    inline int cutSample (double where, int len, double sr)
    {
        const double ms = std::round (clampd (where, 0.0, 1.0) * len / sr * 1000.0);
        return std::max (std::min (len, (int) std::ceil (0.002 * sr)), std::min (len, (int) std::lround (ms * sr / 1000.0)));
    }

    struct Settings
    {
        int ending = eFizzle;
        double T = 0.7, force = 0.5, space = 0.2, pitch = 0, tone = 0, scatter = 0.25, layer = 0, grab = 0.12, vary = 0.4;

        static Settings from (const float* p)
        {
            Settings s;
            s.ending = (int) clampd (std::lround (p[pEnding]), 0, kNumEndings - 1);
            s.T = clampd (p[pLength], 0.05, 4.0);
            s.force = clampd (p[pForce] * 0.01, 0.0, 1.0);
            s.space = clampd (p[pSpace] * 0.01, 0.0, 1.0);
            s.pitch = clampd (p[pPitch], -24.0, 24.0);
            s.tone = clampd (p[pTone] * 0.01, -1.0, 1.0);
            s.scatter = clampd (p[pScatter] * 0.01, 0.0, 1.0);
            s.layer = clampd (p[pLayer] * 0.01, -1.0, 1.0);
            s.grab = clampd (p[pGrab] * 0.001, 0.02, 0.4);
            s.vary = clampd (p[pVary] * 0.01, 0.0, 1.0);
            return s;
        }
        // variation k: 0 is exactly as set, the others move by Vary
        void varied (unsigned seed, int k)
        {
            if (k <= 0) return;
            sk::Rng r; r.seed (seed * 7919u + (unsigned) k * 104729u + 3u);
            T = clampd (T * std::exp2 (0.6 * vary * r.bip()), 0.05, 5.0);
            pitch += 5.0 * vary * r.bip();
            force = clampd (force + 0.3 * vary * r.bip(), 0.0, 1.0);
            tone = clampd (tone + 0.3 * vary * r.bip(), -1.0, 1.0);
            scatter = clampd (scatter + 0.3 * vary * r.bip(), 0.0, 1.0);
        }
        double effSpace() const { return ending == eSmother ? std::max (space, 0.0) * 0.85 + 0.15 : space; }
        double rt60() const { const double s = effSpace(); return 0.25 + 3.0 * std::pow (s, 1.4); }
        double tail() const { return std::max (effSpace() > 0.004 ? rt60() : 0.0, layer != 0.0 ? 0.35 : 0.0); }
        double total() const { return T + tail(); }
    };

    // Stereo state-variable filter (trapezoidal), safe to move.
    struct Svf
    {
        double g = 1, k = 1, a1 = 0, a2 = 0, a3 = 0;
        double s1[2] = {}, s2[2] = {};
        void reset() { s1[0] = s1[1] = s2[0] = s2[1] = 0.0; }
        void set (double sr, double f, double q)
        {
            g = std::tan (sk::pi * clampd (f, 8.0, sr * 0.45) / sr); k = 1.0 / q;
            a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        inline void tick (int c, double x, double& bp, double& lp)
        {
            const double v3 = x - s2[c], v1 = a1 * s1[c] + a2 * v3, v2 = s2[c] + a2 * s1[c] + a3 * v3;
            s1[c] = 2.0 * v1 - s1[c]; s2[c] = 2.0 * v2 - s2[c];
            bp = v1; lp = v2;
        }
        inline double lowpass (int c, double x) { double b, l; tick (c, x, b, l); return l; }
        inline double highpass (int c, double x) { double b, l; tick (c, x, b, l); return x - k * b - l; }
        inline double bandpass (int c, double x) { double b, l; tick (c, x, b, l); return b * k; }
    };

    class Voice
    {
    public:
        static constexpr double kHistory = 1.5, kHoldSeconds = 1.0;
        static constexpr int kGrains = 24, kShards = 12, kTick = 16, kFill = 8, kOrder = 16, kPad = 8, kLeast = 24;
        static constexpr double kGrow = 1.6;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            H = (int) (kHistory * sr); HL = (int) (kHoldSeconds * sr);
            for (int c = 0; c < 2; ++c) { hist[c].assign ((size_t) H, 0.0f); hold[c].assign ((size_t) (kPad + HL + 16), 0.0f); }
            mono.assign ((size_t) H, 0.0f);
            corrN = (int) (0.008 * sr);
            for (auto& c : corr) c.assign ((size_t) corrN, 0.0);
            lpcN = std::min (H, (int) (std::min (0.022, 1100.0 / sr) * sr));
            bf.assign ((size_t) lpcN, 0.0); bb.assign ((size_t) lpcN, 0.0);
            rev.prepare (sr, 2.0);
            (void) sinc();   // (made here, not on the audio thread)
            active = false;
        }

        // how much of the history an ending looks at (the rest of it need not be filled)
        int historyNeeded (const Settings& set) const { return set.ending == eSnapBack || set.ending == eJam ? H : std::min (H, (int) ((set.grab + 0.03) * sr) + 256); }
        int historyLength() const { return H; }
        float* history (int c) { return hist[c].data(); }   // oldest first; fill the last historyNeeded() of it, silence where there is nothing, then start()
        bool isActive() const { return active; }
        bool inSpace() const { return active && t >= Tn; }  // the ending itself is over
        double progress() const { return active ? std::min (1.0, (double) t / std::max (1, Tn)) : 0.0; }
        double level() const { return rmsT; }
        int elapsed() const { return t; }
        const Settings& settings() const { return s; }
        void stop() { active = false; }
        void fadeOut() { if (active && kill >= 1.0) { kill = 1.0 - 1.0e-9; killStep = 1.0 / (0.004 * sr); } }

        // The cut. gain: how loud the sound was being passed at this instant.
        void start (const Settings& set, unsigned seed, int variation, double gain)
        {
            s = set; s.varied (seed, variation);
            rng.seed (seed * 2654435761u + (unsigned) variation * 40503u + 11u);
            outGain = gain; kill = 1.0; killStep = 0.0;
            t = 0; Tn = std::max (64, (int) (s.T * sr)); total = std::max (Tn + 1, (int) (s.total() * sr));
            measure();
            if (peak < 1.0e-5) { active = false; return; }
            active = true;
            region();
            beginHold();
            while (avail < std::min (HL, 1024)) fill();
            setUpEnding();
        }

        // one sample of the ending
        void process (double& outL, double& outR)
        {
            outL = outR = 0.0;
            if (! active) return;
            if (avail < HL) for (int i = 0; i < kFill && avail < HL; ++i) fill();
            const double u = (double) t / Tn;
            if (tick == 0) control (u);
            ++tick;
            const double fr = (double) tick / kTick;
            if (tick >= kTick) tick = 0;

            double y[2] = { 0.0, 0.0 };
            if (t < Tn)
            {
                const double gm = m0.main + (m1.main - m0.main) * fr;
                double dry[2], x[2];
                for (int c = 0; c < 2; ++c) dry[c] = readTape (c, pos) + (t < corrN ? corr[c][(size_t) t] : 0.0);
                for (int c = 0; c < 2; ++c) x[c] = dry[c] * gm;
                pos = wrap (pos + m0.rate + (m1.rate - m0.rate) * fr);

                // Scatter: two copies that drift away, one to each side
                const double sg = (m0.side + (m1.side - m0.side) * fr);
                if (sg > 1.0e-5)
                {
                    const double a = readTape (0, sidePos[0]) * 0.8 + readTape (1, sidePos[0]) * 0.2, b = readTape (1, sidePos[1]) * 0.8 + readTape (0, sidePos[1]) * 0.2;
                    x[0] = x[0] * (1.0 - 0.35 * m1.sideDuck) + a * sg * gm; x[1] = x[1] * (1.0 - 0.35 * m1.sideDuck) + b * sg * gm;
                }
                for (int k = 0; k < 2; ++k) sidePos[k] = wrap (sidePos[k] + sideRate[k]);

                extras (u, x);

                // the strip: high-pass, low-pass (24 dB), drive on the sound's own level
                for (int c = 0; c < 2; ++c)
                {
                    double v = hp.highpass (c, x[c]);
                    v += (lp2.lowpass (c, lp1.lowpass (c, v)) - v) * (shut0 + (shut1 - shut0) * fr);
                    if (m1.drive > 1.001 || m0.drive > 1.001)
                    {
                        const double k = m0.drive + (m1.drive - m0.drive) * fr;
                        const double mid = 0.5 * (v + driveX[c]);
                        const double w = 0.5 * (shape (v, k) + shape (mid, k));
                        driveX[c] = v; v = w;
                    }
                    else driveX[c] = v;
                    const double a = t < joinN ? smooth ((double) t / joinN) : 1.0;
                    y[c] = dry[c] * (1.0 - a) + v * a;
                }
                const double g = m0.gain + (m1.gain - m0.gain) * fr;
                const int left = Tn - t;
                const double end = left < endN ? smooth ((double) left / endN) : 1.0;
                for (int c = 0; c < 2; ++c) y[c] = shHi[c].process (shLo[c].process (y[c])) * g * end;
            }
            if (s.layer != 0.0) addLayer (y);
            if (s.effSpace() > 0.004)
            {
                double wl, wr; rev.process ((y[0] + y[1]) * 0.5 * smooth ((double) t / (0.004 * sr)), wl, wr);
                y[0] += wl * wet; y[1] += wr * wet;
            }
            // the last quarter of the tail closes to nothing
            const int tl = total - Tn, left = total - t;
            const double close = tl > 0 ? smooth ((double) left / std::max (1.0, 0.3 * tl)) : 1.0;
            double g = outGain * (t >= Tn ? close : 1.0);
            if (kill < 1.0) { kill -= killStep; if (kill <= 0.0) { active = false; return; } g *= kill; }
            outL = y[0] * g; outR = y[1] * g;
            if (++t >= total) active = false;
        }

    private:
        //======================================================================
        // What the sound was at the cut
        void measure()
        {
            peak = 0.0; double e[2] = {};
            const int n60 = std::min (H, (int) (0.06 * sr)), n20 = std::min (H, (int) (0.02 * sr));
            for (int c = 0; c < 2; ++c)
            {
                const float* x = hist[c].data() + H;
                for (int i = 1; i <= n60; ++i) peak = std::max (peak, (double) std::abs (x[-i]));
                for (int i = 1; i <= n20; ++i) e[c] += (double) x[-i] * x[-i];
            }
            rmsT = std::sqrt ((e[0] + e[1]) / (2.0 * n20)) + 1.0e-7;
            const double sum = std::sqrt (0.5 * (e[0] + e[1])) + 1.0e-12;
            bal[0] = std::sqrt (e[0]) / sum; bal[1] = std::sqrt (e[1]) / sum;
        }

        // how far back the last moment reaches: not over a big change of level
        void region()
        {
            const int fr = std::max (8, (int) (0.01 * sr)), want = std::min (H, (int) (s.grab * sr)), least = std::min (want, (int) (0.03 * sr));
            double lvl[64]; int n = 0;
            auto frame = [&] (int k) { double p = 1.0e-9; for (int c = 0; c < 2; ++c) for (int i = 1; i <= fr; i += sr > 60000.0 ? 4 : 2) p = std::max (p, (double) std::abs (hist[c][(size_t) (H - k * fr - i)])); return p; };
            for (int k = 0; k < std::min (64, want / fr); ++k)
            {
                const double p = std::log2 (frame (k));
                if (k > 0 && (k * fr >= least) && std::abs (p - lvl[0]) > 1.5) break;
                lvl[n++] = p;
            }
            G = clampi (n * fr, std::min (want, least), want);
            // the slope of the level, evened out (at most 12 dB over the region)
            slope = 0.0;
            if (n >= 3)
            {
                double sx = 0, sy = 0, sxx = 0, sxy = 0;
                for (int k = 0; k < n; ++k) { const double x = -(k + 0.5) * fr; sx += x; sy += lvl[k]; sxx += x * x; sxy += x * lvl[k]; }
                const double d = n * sxx - sx * sx;
                if (d > 0) slope = clampd ((n * sxy - sx * sy) / d, -2.0 / G, 2.0 / G) * std::log (2.0);
            }
            double em = 0, es = 0;
            for (int i = 1; i <= G; i += 3) { const double a = hist[0][(size_t) (H - i)], b = hist[1][(size_t) (H - i)]; em += (a + b) * (a + b); es += (a - b) * (a - b); }
            const float sg = em >= 0.02 * es ? 1.0f : -1.0f;      // a sound that cancels in mono is matched on its sides
            for (int i = H - std::min (H, G + 64); i < H; ++i) mono[(size_t) i] = hist[0][(size_t) i] + sg * hist[1][(size_t) i];
            R0 = H - G;
            V = std::max (16, std::min ((int) (0.010 * sr), G / 4));
        }
        static int clampi (int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }
        inline double evened (int c, int i) const { return hist[c][(size_t) i] * std::exp (-slope * (double) (i - H)); }

        // the start in [lo, hi] whose waveform is most like the one that ends / goes on at `ref` (both are compared over len samples)
        int bestMatch (int ref, int len, int lo, int hi) const
        {
            lo = std::max (lo, 0); hi = std::min (hi, H - len);
            if (hi <= lo) return clampi (lo, 0, std::max (0, H - len));
            const int sub = std::max (1, (int) (sr / 24000.0)), stride = std::max (sub, (hi - lo) / 1000);
            auto score = [&] (int p, int st)
            {
                const float* a = mono.data() + ref; const float* b = mono.data() + p;
                float x0 = 0, x1 = 0, x2 = 0, x3 = 0, y0 = 0, y1 = 0, y2 = 0, y3 = 0; int i = 0;
                for (; i + 3 * st < len; i += 4 * st)
                {
                    const float b0 = b[i], b1 = b[i + st], b2 = b[i + 2 * st], b3 = b[i + 3 * st];
                    x0 += a[i] * b0; x1 += a[i + st] * b1; x2 += a[i + 2 * st] * b2; x3 += a[i + 3 * st] * b3;
                    y0 += b0 * b0; y1 += b1 * b1; y2 += b2 * b2; y3 += b3 * b3;
                }
                return (double) (x0 + x1 + x2 + x3) / std::sqrt ((double) (y0 + y1 + y2 + y3) + 1.0e-12);
            };
            int best = lo; double bs = -1.0e30;
            for (int p = lo; p <= hi; p += stride) { const double v = score (p, sub * 2); if (v > bs) { bs = v; best = p; } }
            const int a = std::max (lo, best - stride), b = std::min (hi, best + stride);
            for (int p = a; p <= b; ++p) { const double v = score (p, sub); if (v > bs || p == a) { bs = v; best = p; } }
            return best;
        }
        double pieceGain (int p, int len) const
        {
            double e = 1.0e-14; int n = 0;
            for (int i = p; i < std::min (H, p + len); i += 3, ++n) { const double a = evened (0, i), b = evened (1, i); e += a * a + b * b; }
            return clampd (rmsT / std::sqrt (e / (2.0 * std::max (1, n))), 0.35, 2.8);
        }

        //======================================================================
        // The Hold
        void beginHold()
        {
            avail = 0;
            const int tpl = std::min (V, G / 3);
            cur = bestMatch (H - tpl, tpl, R0, H - 2 * V - tpl) + tpl;      // a place that goes on as the end would have
            curG = pieceGain (cur, std::min (H - cur, (int) (0.03 * sr)));
            choosePiece();
            next = -1;
            // the difference to the real end of the sound, carried on by prediction and faded
            for (int c = 0; c < 2; ++c)
            {
                double a[kOrder + 1]; burg (hist[c].data() + H - lpcN, a);
                double d[kOrder];
                for (int k = 0; k < kOrder; ++k) { const int q = cur - kOrder + k; d[k] = hist[c][(size_t) (H - kOrder + k)] - (q >= 0 ? evened (c, q) * curG : 0.0); }
                // how large the difference has been lately: once the prediction outgrows that it is not worth following, and is gone by then
                double lim = 1.0e-9; for (int k = 1; k < (int) (0.005 * sr); k += 2) lim = std::max (lim, std::abs (hist[c][(size_t) (H - k)] - (cur - k >= 0 ? evened (c, cur - k) * curG : 0.0)));
                int reach = corrN;
                for (int i = 0; i < corrN; ++i)
                {
                    double p = 0.0; for (int k = 1; k <= kOrder; ++k) p -= a[k] * d[kOrder - k];
                    if (std::abs (p) > kGrow * lim) reach = std::min (reach, std::max (kLeast, i));
                    p = i >= reach ? 0.0 : clampd (p, -2.0 * kGrow * lim, 2.0 * kGrow * lim);
                    for (int k = 0; k < kOrder - 1; ++k) d[k] = d[k + 1];
                    d[kOrder - 1] = p;
                    corr[c][(size_t) i] = p;
                }
                for (int i = 0; i < corrN; ++i) corr[c][(size_t) i] *= i < reach ? 1.0 - smooth ((double) i / std::max (1, reach)) : 0.0;
                for (int i = 1; i <= kPad; ++i) at (c)[-i] = (float) (evened (c, std::max (0, cur - i)) * curG);
            }
            loopTo = V;
        }
        void choosePiece()
        {
            const int room = H - V - cur, len = (int) (sr * rng.range (0.025, 0.06));
            pieceEnd = cur + std::max (1, std::min (room, len));
        }
        void startNext()
        {
            const int hi = H - 2 * V - 1, lo = R0, w = (int) (0.006 * sr);
            const int target = lo + (int) (rng.uni() * std::max (1, hi - lo));
            next = bestMatch (cur, V, std::max (lo, target - w), std::min (hi, target + w));
            nextG = pieceGain (next, std::min (H - next, (int) (0.03 * sr)));
            double xy = 0, xx = 1.0e-12, yy = 1.0e-12;
            for (int i = 0; i < V; i += 2) { const double a = mono[(size_t) (cur + i)], b = mono[(size_t) (next + i)]; xy += a * b; xx += a * a; yy += b * b; }
            like = clampd (xy / std::sqrt (xx * yy), 0.0, 1.0); ov = 0;
        }
        inline void blend (double x, double& a, double& b) const { a = 1.0 - x; b = x; const double n = 1.0 / std::sqrt (a * a + b * b + 2.0 * like * a * b); a *= n; b *= n; }
        float* at (int c) { return hold[c].data() + kPad; }   // (kPad samples from before the cut lie in front)
        void fill()
        {
            if (next < 0 && cur >= pieceEnd) startNext();
            double v[2];
            if (next < 0) { for (int c = 0; c < 2; ++c) v[c] = evened (c, cur) * curG; ++cur; }
            else
            {
                double a, b; blend (smooth ((ov + 1.0) / (V + 1.0)), a, b);
                for (int c = 0; c < 2; ++c) v[c] = evened (c, cur) * curG * a + evened (c, next) * nextG * b;
                ++cur; ++next;
                if (++ov >= V) { cur = next; curG = nextG; next = -1; choosePiece(); }
            }
            for (int c = 0; c < 2; ++c) at(c)[avail] = (float) v[c];
            if (++avail >= HL)
            {   // close the loop: its end melts into the samples before the point it returns to
                const int L = V;
                double best = -1.0e30; loopTo = L;
                for (int q = L; q < L + (int) (0.02 * sr); q += 3)
                {
                    double xy = 0, yy = 1.0e-12;
                    for (int i = 0; i < L; i += 4) { const double a = at(0)[HL - L + i] + at(1)[HL - L + i], b = at(0)[q - L + i] + at(1)[q - L + i]; xy += a * b; yy += b * b; }
                    xy /= std::sqrt (yy); if (xy > best) { best = xy; loopTo = q; }
                }
                double xy = 0, xx = 1.0e-12, yy = 1.0e-12;
                for (int i = 0; i < L; ++i) { const double a = at(0)[HL - L + i] + at(1)[HL - L + i], b = at(0)[loopTo - L + i] + at(1)[loopTo - L + i]; xy += a * b; xx += a * a; yy += b * b; }
                like = clampd (xy / std::sqrt (xx * yy), 0.0, 1.0);
                for (int i = 0; i < L; ++i)
                {
                    double a, b; blend (smooth ((i + 1.0) / (L + 1.0)), a, b);
                    for (int c = 0; c < 2; ++c) at(c)[HL - L + i] = (float) (at(c)[HL - L + i] * a + at(c)[loopTo - L + i] * b);
                }
                for (int c = 0; c < 2; ++c) for (int i = 0; i < 16; ++i) at(c)[HL + i] = at(c)[loopTo + i];
            }
        }
        inline double wrap (double p) const { return p >= HL ? p - (HL - loopTo) : p; }
        inline double readHold (int c, double p) const
        {
            const int i = (int) p; const double f = p - i;
            const float* h = hold[c].data() + kPad + i;
            if (f == 0.0) return h[0];
            return hermite (h[-1], h[0], h[1], h[2], f);
        }
        // the tape itself reads through 16 points, so the highs stay when its speed moves
        inline double readTape (int c, double p) const
        {
            const int i = (int) p; const double f = p - i;
            const float* h = hold[c].data() + kPad + i;
            if (f == 0.0) return h[0];
            const double x = f * kPhases; const int k = (int) x; const double m = x - k;
            const float* a = sinc()[(size_t) k].data(); const float* b = sinc()[(size_t) (k + 1)].data();
            double y = 0.0; for (int j = 0; j < 16; ++j) y += h[j - 7] * (a[j] + m * (b[j] - a[j]));
            return y;
        }
        static constexpr int kPhases = 256;
        static const std::array<std::array<float, 16>, kPhases + 1>& sinc()
        {
            static const auto t = []
            {
                std::array<std::array<float, 16>, kPhases + 1> w {};
                for (int k = 0; k <= kPhases; ++k)
                {
                    double sum = 0.0; double v[16];
                    for (int j = 0; j < 16; ++j)
                    {
                        const double d = (j - 7) - (double) k / kPhases, u = d / 8.0;
                        const double win = std::abs (u) >= 1.0 ? 0.0 : 0.42 + 0.5 * std::cos (sk::pi * u) + 0.08 * std::cos (sk::twoPi * u);
                        v[j] = (std::abs (d) < 1.0e-9 ? 1.0 : std::sin (sk::pi * d) / (sk::pi * d)) * win; sum += v[j];
                    }
                    for (int j = 0; j < 16; ++j) w[(size_t) k][(size_t) j] = (float) (v[j] / sum);
                }
                return w;
            }();
            return t;
        }
        static inline double hermite (double y0, double y1, double y2, double y3, double f)
        {
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }
        // the history itself, at a (fractional) place in it
        inline double readPast (int c, double p) const
        {
            p = clampd (p, 1.0, (double) (H - 3)); const int i = (int) p; const float* h = hist[c].data() + i;
            return hermite (h[-1], h[0], h[1], h[2], p - i);
        }
        void burg (const float* x, double* a)
        {
            const int n = lpcN;
            // (a trace of noise, 60 dB down: without it a very smooth sound gives huge coefficients that blow up what they predict)
            sk::Rng q; q.seed (12345u);
            for (int i = 0; i < n; ++i) bf[(size_t) i] = bb[(size_t) i] = x[i] + 0.001 * rmsT * q.bip();
            for (int k = 0; k <= kOrder; ++k) a[k] = k == 0 ? 1.0 : 0.0;
            for (int m = 1; m <= kOrder; ++m)
            {
                double num = 0, den = 1.0e-15;
                for (int i = m; i < n; ++i) { num += bf[(size_t) i] * bb[(size_t) (i - 1)]; den += bf[(size_t) i] * bf[(size_t) i] + bb[(size_t) (i - 1)] * bb[(size_t) (i - 1)]; }
                const double k = -2.0 * num / den * 0.9995;
                double t2[kOrder + 1];
                for (int i = 0; i <= m; ++i) t2[i] = a[i] + k * a[m - i];
                for (int i = 0; i <= m; ++i) a[i] = t2[i];
                for (int i = n - 1; i >= m; --i) { const double f = bf[(size_t) i], b = bb[(size_t) (i - 1)]; bf[(size_t) i] = f + k * b; bb[(size_t) i] = b + k * f; }
            }
        }

        //======================================================================
        // The endings
        struct Move { double main = 1, gain = 1, rate = 1, side = 0, sideDuck = 0, drive = 1; };
        struct Grain { bool on = false, soft = false; double pos = 0, rate = 1, gl = 0, gr = 0; int age = 0, len = 1; };
        struct Shard { Svf bp; double fc = 1000, pos = 0, drift = 0, env = 0, dec = 0.999, pl = 1, pr = 1, fol = 0, gap = 0, gapT = 0, amp = 0; int wait = 0, hits = 0, att = 0; };

        void setUpEnding()
        {
            pos = 0.0; sidePos[0] = sidePos[1] = 0.0; sideRate[0] = sideRate[1] = 1.0; tick = 0;
            lp1.reset(); lp2.reset(); hp.reset(); driveX[0] = driveX[1] = 0.0;
            for (int c = 0; c < 2; ++c) { shLo[c].reset(); shHi[c].reset(); shLo[c].bypass(); shHi[c].bypass(); }
            toneSet = -1.0; shut0 = shut1 = 0.0;
            joinN = std::max (16, (int) (std::min (0.006, 0.12 * s.T) * sr));
            endN = std::max (32, (int) (std::min (0.03, 0.12 * s.T) * sr));
            for (auto& g : grains) g.on = false;
            grainWait = 0; back[0] = back[1] = back[2] = 0.0;
            m0 = m1 = Move();
            wob = rng.uni(); burst = 0.0; gate = 1.0; gateTo = 1.0; gateLeft = (int) (std::min (0.03, 0.06 * s.T) * sr); gateN = 0; growl = 0.0; flap = 0.0; knock = 0.0; pastE = 0.0; bendNow = 0.0; sideWalk[0] = sideWalk[1] = 0.0;
            slam = 0; slamLeft = 0; slamAge = 1 << 28; slamStart = H - 1; slamG = 0.0;
            const double f = s.force, sc = s.scatter;
            if (s.ending == eShatter)
                for (int i = 0; i < kShards; ++i)
                {
                    auto& h = shards[(size_t) i]; h = Shard();
                    const double fc = 220.0 * std::pow (46.0, (i + 0.6 * rng.uni()) / (double) kShards);
                    h.fc = fc; h.bp.set (sr, std::min (fc, sr * 0.4), 3.0 + 4.0 * f);
                    h.drift = rng.bip() * (3.0 + 16.0 * sc) + 2.0 + 5.0 * f;
                    h.wait = i % 3 == 0 ? 0 : (int) (rng.uni() * (0.06 + 0.22 * sc) * Tn);
                    h.hits = 1 + rng.below (2 + (int) (4 * f));
                    h.gap = Tn * rng.range (0.10, 0.24);
                    h.amp = 1.0;
                    h.dec = std::exp (-1.0 / (sr * s.T * rng.range (0.05, 0.16)));
                    const double p = rng.bip() * (0.25 + 0.75 * sc), a = (p + 1.0) * sk::pi * 0.25;
                    h.pl = std::cos (a) * 1.414 * bal[0]; h.pr = std::sin (a) * 1.414 * bal[1];
                    h.fol = rmsT * 0.35; h.pos = rng.uni() * 200.0;
                }
            if (s.ending == eJam) findSlam();
            // the layer
            layerT = 0; thumpPh = 0.0; spark1.reset(); spark2.reset(); sparkE = 0.0;
            spark1.set (sr, 3300.0 + 900.0 * rng.uni(), 2.5); spark2.set (sr, 7000.0 + 1800.0 * rng.uni(), 3.0);
            layerAt = s.ending == eBackfire ? (int) (kBlast * Tn) : (s.ending == eSnapBack ? (int) (kStop * Tn) : 0);
            // the space
            const double sp = s.effSpace();
            if (sp > 0.004)
            {
                rev.restart();
                const double damp = (s.ending == eSmother ? 1100.0 : (s.ending == eDispel ? 9500.0 : 5200.0)) * std::exp2 (1.6 * s.tone);
                rev.set (0.45 + 1.1 * sp, s.rt60(), clampd (damp, 500.0, 16000.0), 1.0);
                wet = 0.10 + 1.15 * sp;
            }
        }

        static constexpr double kBlast = 0.52, kStop = 0.86;

        // every 16 samples: where the ending is going
        void control (double u)
        {
            m0 = m1;
            const double f = s.force, sc = s.scatter;
            Move m; double st = 0.0, lo = 20000.0, hiP = 10.0, q = 0.62;
            wob += kTick / sr;
            switch (s.ending)
            {
                case eFizzle:
                    m.main = 1.0 - smooth (u / 0.24);
                    st = 3.0 * f * u;
                    lo = 20000.0 * std::exp2 (-(3.4 + 0.8 * f) * u);
                    hiP = 20.0 + 420.0 * smooth (u / 0.4);
                    m.drive = 1.0 + 1.5 * f * smooth (u / 0.1);
                    m.gain = 1.0;
                    break;
                case eChoke:
                {   // the throat closes, a swallowed bump, shut
                    const double a = smooth (u / (0.42 - 0.18 * f)), b = smooth ((u - 0.50) / 0.10) * (1.0 - smooth ((u - 0.62) / 0.30));
                    st = -(3.0 + 6.0 * f) * a - (4.0 + 7.0 * f) * smooth ((u - 0.5) / 0.45);
                    lo = 20000.0 * std::exp2 (-5.6 * a) * std::exp2 (1.5 * b);
                    q = 0.62 + (1.4 + 2.2 * f) * a;
                    hiP = 15.0 + 190.0 * a;
                    m.gain = (1.0 - 0.9 * a) * (1.0 - smooth ((u - 0.5) / 0.1)) + (0.75 + 0.55 * f) * b;
                    m.drive = 1.0 + (1.0 + 3.0 * f) * a;
                    break;
                }
                case eDrop:
                {   // the power goes: a tape and a motor slowing down
                    const double c = std::pow (u, 1.35 - 0.75 * f);
                    st = -(18.0 + 34.0 * f) * c + (0.25 + 0.9 * f) * std::sin (sk::twoPi * 6.5 * wob * (1.0 - 0.6 * u)) * smooth (u * 3.0);
                    lo = 20000.0 * std::exp2 (-(2.6 + 1.6 * f) * c);
                    m.gain = 1.0 - smooth ((u - 0.45) / 0.55);
                    m.drive = 1.0 + 0.8 * f * u;
                    break;
                }
                case eSnapBack:
                    m.main = 1.0 - smooth (u / 0.10);
                    hiP = u < kStop ? 20.0 + (150.0 + 500.0 * f) * u * u : 25.0;
                    m.gain = u < kStop ? 1.0 - 0.55 * smooth (u / 0.22) + (0.85 + 0.75 * f) * std::pow (u / kStop, 2.4) : 1.0;
                    m.drive = 1.0 + 2.0 * f * u;
                    if (u >= kStop) lo = 900.0;
                    break;
                case eShatter:
                    m.main = 1.0 - smooth (u * s.T / 0.03);
                    lo = 20000.0; m.gain = 1.0;
                    m.drive = 1.0 + 1.5 * f * (1.0 - smooth (u / 0.2));
                    break;
                case eGutter:
                {
                    gateLeft -= kTick;
                    if (gateLeft <= 0)
                    {   // the next flicker: gaps grow, the flame comes back weaker and lower
                        ++gateN;
                        const bool lit = (gateN & 1) == 0;
                        const double span = Tn * (lit ? rng.range (0.045, 0.11) : rng.range (0.03, 0.07) * (1.0 + 2.4 * u));
                        gateLeft = (int) clampd (span, 0.012 * sr, 0.22 * sr);
                        gateTo = lit ? rng.range (0.7, 1.15) : (0.5 - 0.5 * std::min (1.0, f * 1.25)) * rng.range (0.4, 1.0);
                        if (lit) burst = 1.0;
                    }
                    burst *= std::exp (-kTick / (0.03 * sr));
                    const double c = gateTo > gate ? 0.0035 : 0.022;
                    gate += (gateTo - gate) * (1.0 - std::exp (-kTick / (c * sr)));
                    flap += (rng.bip() - flap) * 0.02;
                    st = -(1.0 + 5.0 * f) * (1.0 - gate) - (2.0 + 4.0 * f) * u;
                    lo = clampd (260.0 * std::pow (70.0, clampd (gate, 0.0, 1.1)) * std::exp2 (-1.6 * u), 150.0, 20000.0);
                    q = 0.62 + 1.2 * f * (1.0 - clampd (gate, 0.0, 1.0));
                    m.gain = (0.12 + 0.95 * gate) * (1.0 + 2.5 * flap) * std::pow (1.0 - u, 0.65);
                    m.drive = 1.0 + (0.6 + 5.0 * f) * burst;
                    break;
                }
                case eSmother:
                {   // a hand, a blanket, water
                    const double a = smooth (u * s.T / (0.09 - 0.06 * f));
                    st = -(1.0 + 2.5 * f) * smooth (u * 1.5);
                    lo = 20000.0 * std::exp2 (-(4.6 + 1.4 * f) * a) * std::exp2 (-0.8 * u);
                    q = 0.62 + 0.5 * f * a;
                    m.gain = (1.0 + (0.35 + 0.45 * f) * a) * std::pow (1.0 - u, 1.4);
                    m.drive = 1.0 + 0.8 * a;
                    break;
                }
                case eBackfire:
                {
                    const double e = std::pow (std::min (1.0, u / kBlast), 1.8);
                    if (u < kBlast)
                    {
                        growl += (16.0 + 34.0 * e) * kTick / sr;
                        st = (1.5 + 14.0 * f) * e;
                        m.gain = (1.0 + (0.35 + 0.95 * f) * e) * (1.0 - (0.10 + 0.70 * f) * e * (0.5 + 0.5 * std::sin (sk::twoPi * growl)));
                        m.gain *= 1.0 - smooth ((u - kBlast + 0.012 / s.T) / (0.008 / s.T));   // a held breath before the blast
                        m.drive = 1.0 + (0.8 + 13.0 * f) * e;
                    }
                    else
                    {
                        const double w = (u - kBlast) / (1.0 - kBlast);
                        st = -(3.0 + 13.0 * f) - (8.0 + 22.0 * f) * std::pow (w, 0.6);
                        lo = (9000.0 + 11000.0 * f) * std::exp2 (-5.0 * std::pow (w, 0.7));
                        m.gain = (1.3 + 1.0 * f) * std::exp (-4.2 * w);
                        m.drive = 1.0 + (1.5 + 18.0 * f) * std::exp (-3.0 * w);
                    }
                    break;
                }
                case eDispel:
                    st = (5.0 + 14.0 * f) * std::pow (u, 1.3);
                    m.main = 1.0 - smooth (u / (0.75 - 0.3 * f));
                    hiP = 20.0 * std::exp2 ((5.2 + 1.6 * f) * std::pow (u, 0.7));
                    m.gain = 1.0 - smooth ((u - 0.35) / 0.65) * 0.85;
                    break;
                default: // Jam
                    m.main = 1.0 - smooth (u * s.T / 0.022);
                    m.drive = 1.0 + (1.0 + 6.0 * f) * smooth (u * s.T / 0.01);
                    lo = 20000.0 * std::exp2 (-2.6 * u);
                    m.gain = 1.0 + 0.1 * f;
                    if (slamLeft > 0) slamLeft -= kTick;
                    if (slamLeft <= 0 && slam < slams) nextSlam();
                    break;
            }
            const double bend = s.pitch * std::pow (std::min (1.0, u * 1.15), 0.8);
            bendNow = bend;
            if (s.ending == eShatter && s.pitch != 0.0)
                for (auto& h : shards) h.bp.set (sr, clampd (h.fc * st2r (bend), 60.0, std::min (15000.0, sr * 0.4)), 3.0 + 4.0 * f);
            m.rate = clampd (st2r (st + bend), 0.03, 4.0);
            // Scatter's two copies
            sideWalk[0] += (rng.bip() - sideWalk[0]) * 0.03; sideWalk[1] += (rng.bip() - sideWalk[1]) * 0.03;
            for (int k = 0; k < 2; ++k)
                sideRate[k] = clampd (m.rate * st2r (sc * ((k ? 1.0 : -1.0) * (0.5 + 8.5 * u) + 12.0 * sideWalk[k])), 0.03, 4.0);
            const double in = smooth (u / 0.18);
            m.side = 0.95 * sc * in; m.sideDuck = sc * in;
            m.gain = 1.0 + (m.gain - 1.0) * smooth (t / (0.012 * sr));   // (every ending leaves from the sound's own level)
            m1 = m;
            // filters and the tilt
            lo = std::min (lo, 20000.0) * (s.tone < 0 ? std::exp2 (2.4 * s.tone * smooth (u / 0.1)) : 1.0);
            lo = std::max (lo, 110.0);
            shut0 = shut1; shut1 = smooth ((20000.0 - lo) / 6000.0);      // wide open is no filter at all
            lp1.set (sr, lo, q); lp2.set (sr, std::min (lo * 1.15, 20500.0), 0.62);
            hp.set (sr, hiP, 0.7);
            const double tn = s.tone * smooth (t / (0.05 * sr));
            if (tn != toneSet) { toneSet = tn; for (int c = 0; c < 2; ++c) { shHi[c].highShelf (sr, 2600.0, 13.0 * tn); shLo[c].lowShelf (sr, 260.0, -7.0 * tn); } }
        }

        inline double shape (double x, double k) const
        {   // level-independent: works on the sound's own loudness, and gives it back
            const double A = 3.2 * rmsT;
            return A * std::tanh (k * x / A) * (1.0 + (k - 1.0) / 2.6) / k;
        }

        void throwGrain (double p, double rate, int len, double gain, double pan, bool soft)
        {
            for (auto& g : grains)
                if (! g.on)
                {
                    g.on = true; g.soft = soft; g.pos = p; g.rate = clampd (rate, 0.1, 4.0); g.len = std::max (32, len); g.age = 0;
                    const double a = (clampd (pan, -1.0, 1.0) + 1.0) * sk::pi * 0.25;
                    g.gl = gain * std::cos (a) * 1.414; g.gr = gain * std::sin (a) * 1.414;
                    return;
                }
        }
        void grainsInto (double* x)
        {
            const double at = 0.0012 * sr;
            for (auto& g : grains)
            {
                if (! g.on) continue;
                const double a = (double) g.age / g.len;
                const double w = g.soft ? 0.5 - 0.5 * std::cos (sk::twoPi * a) : (g.age < at ? smooth (g.age / at) : 1.0) * std::exp (-3.2 * a) * (1.0 - a);
                x[0] += readHold (0, g.pos) * w * g.gl; x[1] += readHold (1, g.pos) * w * g.gr;
                g.pos = wrap (g.pos + g.rate);
                if (++g.age >= g.len) g.on = false;
            }
        }

        // what plays beside the tape
        void extras (double u, double* x)
        {
            const double f = s.force, sc = s.scatter;
            switch (s.ending)
            {
                case eFizzle:
                    if (--grainWait <= 0 && u < 0.97)
                    {
                        const double e = 1.0 - u, dens = (18.0 + (170.0 + 90.0 * f) * e * e) / std::pow (std::max (0.3, s.T), 0.35);
                        grainWait = (int) (sr * (0.25 + 1.5 * rng.uni()) / dens);
                        const double len = (0.012 + 0.05 * e * (1.0 - 0.4 * f)) * rng.range (0.6, 1.3);
                        const double st = bendNow + rng.bip() * (1.5 + 14.0 * sc) + (rng.chance (0.12 + 0.2 * f) ? 12.0 : 0.0);
                        const double lvl = std::pow (e, 0.75) * rng.range (0.45, 1.0) * (1.35 + 0.5 * f) * (1.0 + (rng.chance (0.10) ? f : 0.0));
                        throwGrain (rng.uni() * std::max (0.0, avail - 64.0), st2r (st), (int) (len * sr), lvl * smooth (u / 0.05), rng.bip() * (0.15 + 0.85 * sc), false);
                    }
                    grainsInto (x);
                    break;
                case eDispel:
                    if (--grainWait <= 0 && u < 0.88)
                    {
                        static const double steps[4] = { 7.0, 12.0, 19.0, 24.0 };
                        const double dens = 16.0 + 20.0 * f;
                        grainWait = (int) (sr * (0.5 + rng.uni()) / dens);
                        const double st = bendNow + steps[clampi ((int) (u * 3.2 + 1.4 * rng.uni()), 0, 3)] + rng.bip() * (0.1 + 3.0 * sc);
                        throwGrain (rng.uni() * std::max (0.0, avail - 64.0), st2r (st), (int) (sr * rng.range (0.07, 0.15)), 0.75 * smooth (u / 0.25) * (1.0 - 0.6 * u) * rng.range (0.6, 1.0),
                                    rng.bip() * (0.3 + 0.7 * sc), true);
                    }
                    grainsInto (x);
                    break;
                case eSnapBack:
                {   // the last moment, backwards and faster and faster, into a stop
                    if (u < kStop)
                    {
                        const double v = u / kStop, g = smooth (u / 0.10) * smooth ((kStop - u) * s.T / 0.0025);
                        const double speed = (0.85 + (0.9 + 2.2 * f) * v * v) * st2r (bendNow);
                        for (int k = 0; k < 3; ++k)
                        {   // (the middle one and Scatter's two, one to each side)
                            back[k] += k == 0 ? speed : speed * st2r (sc * ((k == 1 ? -1.0 : 1.0) * (1.0 + 7.0 * v)));
                            if (back[k] > H - 8) back[k] -= 0.5 * H;
                        }
                        // a short Grab winds up the held instant instead of the real past
                        const double real = smooth ((s.grab - 0.015) / 0.16), w = follow (H - 1 - back[0]) * std::sqrt (real), hw = std::sqrt (1.0 - real);
                        knock = wrap (knock + std::min (4.0, speed));
                        for (int c = 0; c < 2; ++c)
                        {
                            const double past = readPast (c, H - 1 - back[0]) * (1.0 - 0.4 * sc) + (sc > 0.0 ? readPast (c, H - 1 - back[c + 1]) * 0.9 * sc : 0.0);
                            x[c] += (past * w + (hw > 0.0 ? readHold (c, knock) * hw : 0.0)) * g;
                        }
                    }
                    else
                    {   // the stop: one low knock of the held sound
                        const double d = (u - kStop) * s.T;
                        const double k = std::exp (-d / (0.018 + 0.03 * f)) * smooth (d / 0.0015) * (0.8 + 1.2 * f);
                        knock = wrap (knock + 0.42);
                        x[0] += readHold (0, knock) * k; x[1] += readHold (1, knock) * k;
                    }
                    break;
                }
                case eShatter:
                    for (auto& h : shards)
                    {
                        if (h.wait > 0) { --h.wait; h.pos = wrap (h.pos + 1.0); continue; }
                        if (h.env == 0.0 && h.hits > 0) { h.env = h.amp; h.att = 0; }
                        h.gapT += 1.0;
                        if (h.hits > 1 && h.gapT >= h.gap) { h.gapT = 0; --h.hits; h.gap *= 0.72; h.amp *= 0.78; h.env = h.amp; h.att = 0; h.drift += 1.5; }
                        const double in = 0.5 * (readHold (0, h.pos) + readHold (1, h.pos));
                        const double b = h.bp.bandpass (0, in);
                        h.fol += (std::abs (b) - h.fol) * 0.0007 * (48000.0 / sr);
                        const double want = rmsT * (0.42 + 0.25 * f), k = std::min (want / (h.fol + 0.02 * rmsT), 9.0);
                        const double at = h.att < 48 ? smooth ((double) h.att / 48.0) : 1.0; ++h.att;
                        h.env *= h.dec;
                        const double v = b * k * h.env * at;
                        x[0] += v * h.pl; x[1] += v * h.pr;
                        h.pos = wrap (h.pos + clampd (st2r (bendNow + h.drift * (0.4 + 0.9 * u)), 0.1, 4.0));
                    }
                    break;
                case eJam:
                    if (slamAge < (int) (0.3 * sr))
                    {
                        const double e = std::exp (-slamAge / (slamD * sr)) * smooth (slamAge / (0.0008 * sr)) * slamG;
                        const double p = slamStart + slamAge * slamR;
                        if (p < H - 4) { x[0] += readPast (0, p) * e * slamPl; x[1] += readPast (1, p) * e * slamPr; }
                        else { const double o = wrap (p - (H - 4)); x[0] += readHold (0, std::min (o, (double) HL - 1)) * e * slamPl; x[1] += readHold (1, std::min (o, (double) HL - 1)) * e * slamPr; }
                        ++slamAge;
                    }
                    break;
                default: break;
            }
        }

        // Snap Back reads real past sound, whose level can be anything: bring it near the level at the cut
        double follow (double p)
        {
            const double a = std::abs (readPast (0, p)) + std::abs (readPast (1, p));
            if (t == 0) pastE = 2.0 * rmsT * 0.8;
            pastE += (a - pastE) * (1.0 / (0.02 * sr));
            return clampd (2.0 * rmsT * 0.8 / (pastE + 1.0e-9), 0.25, 5.0);
        }

        // Jam: the sharpest moment of the last 0.6 s is what slams
        void findSlam()
        {
            const int fr = std::max (8, (int) (0.004 * sr)), n = std::min (150, (H - fr * 14) / fr);
            double prev = 1.0e-6, best = -1.0; int at = H - (int) (0.05 * sr);
            for (int k = n; k >= 12; --k)
            {
                double e = 0; const int a = H - k * fr;
                for (int i = 0; i < fr; ++i) e += std::abs (hist[0][(size_t) (a + i)]) + std::abs (hist[1][(size_t) (a + i)]);
                const double rise = e / (prev + 0.1 * rmsT * fr) * std::sqrt (e);
                if (rise > best) { best = rise; at = a; }
                prev = 0.6 * prev + 0.4 * e;
            }
            slamStart = std::max (2, at - (int) (0.0015 * sr));
            double p = 1.0e-9; for (int c = 0; c < 2; ++c) for (int i = 0; i < (int) (0.05 * sr) && slamStart + i < H; ++i) p = std::max (p, (double) std::abs (hist[c][(size_t) (slamStart + i)]));
            slamBase = clampd (std::max (peak, 2.0 * rmsT) / p, 0.2, 6.0);
            slams = 3 + (int) std::lround (3.0 * s.force);
            slamGap = 0.0; double w = 0, g = 1; for (int i = 0; i < slams; ++i) { w += g; g *= 1.38; }
            slamGap = 0.80 * Tn / w; slamLeft = (int) (0.012 * sr);
        }
        void nextSlam()
        {
            const double k = slams > 1 ? (double) slam / (slams - 1) : 1.0;
            slamAge = 0; slamLeft = (int) (slamGap * std::pow (1.38, slam) * (1.0 + 0.3 * s.scatter * rng.bip()));
            const bool last = slam == slams - 1;
            slamR = clampd (st2r (bendNow - (1.0 + 5.0 * s.force) * k + (last ? -5.0 : 0.0) + 2.0 * s.scatter * rng.bip()), 0.2, 4.0);
            slamD = last ? 0.045 + 0.05 * s.force : 0.016 + 0.014 * (1.0 - s.force);
            slamG = slamBase * (last ? 2.6 : 2.2 - 0.5 * k) * rng.range (0.85, 1.05);
            const double p = 0.7 * s.scatter * rng.bip(), a = (p + 1.0) * sk::pi * 0.25;
            slamPl = std::cos (a) * 1.414; slamPr = std::sin (a) * 1.414;
            ++slam;
        }

        // the synthesised part, only when asked for
        void addLayer (double* y)
        {
            if (t < layerAt) return;
            const double lt = layerT / sr; ++layerT;
            const double amp = std::abs (s.layer) * std::min (1.0, peak) * (s.ending == eBackfire ? 1.7 : 1.0);
            if (s.layer < 0.0)
            {
                thumpPh += (36.0 + 95.0 * std::exp (-lt / 0.028)) / sr;
                const double v = std::sin (sk::twoPi * thumpPh) * smooth (lt / 0.002) * std::exp (-lt / 0.085) * amp * 1.5;
                y[0] += v; y[1] += v;
            }
            else
            {
                if (rng.chance ((900.0 * std::exp (-lt / 0.02) + 90.0 * std::exp (-lt / 0.12)) / sr)) sparkE = rng.range (0.4, 1.0);
                sparkE *= std::exp (-1.0 / (0.0016 * sr));
                const double n = rng.bip() * sparkE;
                const double v = (spark1.bandpass (0, n) * 1.4 + spark2.bandpass (0, n) * 1.8) * amp * 2.6 * std::exp (-lt / 0.16);
                y[0] += v; y[1] += v;
            }
        }

        double sr = 48000.0;
        Settings s;
        sk::Rng rng;
        bool active = false;
        int H = 0, HL = 0, G = 0, R0 = 0, V = 16, t = 0, Tn = 1, total = 1, tick = 0, joinN = 16, endN = 32;
        double peak = 0, rmsT = 0, outGain = 1, kill = 1, killStep = 0, slope = 0;
        double bal[2] = { 1, 1 };
        std::vector<float> hist[2], hold[2], mono;
        // hold
        int avail = 0, cur = 0, next = -1, pieceEnd = 0, ov = 0, loopTo = 0, corrN = 1, lpcN = 1;
        double curG = 1, nextG = 1, like = 0;
        std::vector<double> corr[2], bf, bb;
        // ending
        Move m0, m1;
        double pos = 0, sidePos[2] = {}, sideRate[2] = { 1, 1 }, sideWalk[2] = {}, driveX[2] = {}, bendNow = 0, toneSet = -1, shut0 = 0, shut1 = 0;
        Svf lp1, lp2, hp, spark1, spark2;
        sk::Biquad shLo[2], shHi[2];
        std::array<Grain, kGrains> grains {};
        std::array<Shard, kShards> shards {};
        int grainWait = 0;
        double back[3] = {}, knock = 0, pastE = 0, wob = 0, burst = 0, gate = 1, gateTo = 1, flap = 0, growl = 0;
        int gateLeft = 0, gateN = 0;
        int slam = 0, slams = 3, slamLeft = 0, slamAge = 1 << 28, slamStart = 0;
        double slamG = 0, slamR = 1, slamD = 0.02, slamBase = 1, slamGap = 1, slamPl = 1, slamPr = 1;
        int layerT = 0, layerAt = 0;
        double thumpPh = 0, sparkE = 0;
        sk::Fdn8 rev;
        double wet = 0.2;
    };
}
