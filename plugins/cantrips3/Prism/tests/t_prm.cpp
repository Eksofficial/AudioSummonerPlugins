// Prism engine tests (plain C++, synthetic only): g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Prism/Source plugins/cantrips3/Prism/tests/t_prm.cpp
#include "PrismDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <algorithm>

using namespace prm;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000.0;
using P = std::vector<float>;
static P defaults() { P p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static P presetParams (int k) { return sk::presetValues (presets()[(size_t) k], kParams, kNumParams); }
static double db (double x) { return 20.0 * std::log10 (std::max (1e-12, x)); }

struct Out { std::vector<float> L, R; bool finite = true; double peak = 0; };
using Src = std::function<void (int, double&, double&)>;


// every line has its own controls now: these set a control on all four lines, or the times with line k at Time x (1 + k x Spacing)
static void all (P& p, int line1Param, float v) { const int k = line1Param - pLine0; for (int L = 0; L < kLines; ++L) p[(size_t) pL (L, k)] = v; }
static void spc (P& p, float pct) { for (int L = 0; L < kLines; ++L) p[(size_t) pL (L, lTime)] = p[(size_t) pTime] * (1.0f + (float) L * pct * 0.01f); }
static void settime (P& p, float ms) { for (int L = 0; L < kLines; ++L) p[(size_t) pL (L, lTime)] = ms * (1.0f + (float) L * 0.5f); }
static Out run (const P& p, double seconds, Src src, double bpm = 120.0)
{
    Dsp d; d.prepare (SR); d.setTransport (bpm, 0, true); d.setParams (p.data());
    Out o; double out[8];
    const int n = (int) (seconds * SR);
    for (int i = 0; i < n; ++i)
    {
        double l = 0, r = 0; if (src) src (i, l, r);
        d.process (l, r, out);
        for (int c = 0; c < 2; ++c) if (! std::isfinite (out[c])) o.finite = false;
        o.L.push_back ((float) out[0]); o.R.push_back ((float) out[1]); o.peak = std::max (o.peak, std::max (std::abs (out[0]), std::abs (out[1])));
    }
    return o;
}
static double rms (const std::vector<float>& v, size_t a, size_t b) { b = std::min (b, v.size()); double s = 0; for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i]; return b > a ? std::sqrt (s / (double) (b - a)) : 0; }
static double peakIn (const std::vector<float>& v, size_t a, size_t b) { double m = 0; for (size_t i = a; i < std::min (b, v.size()); ++i) m = std::max (m, (double) std::abs (v[i])); return m; }
// a frequency estimate from zero crossings

static double freqOf (const std::vector<float>& v, size_t a, size_t b)
{
    int z = 0; for (size_t i = a + 1; i < std::min (b, v.size()); ++i) if (v[i - 1] <= 0 && v[i] > 0) ++z;
    return (double) z / ((double) (std::min (b, v.size()) - a) / SR);
}

int main()
{
    const Src click = [] (int i, double& l, double& r) { if (i == 100) l = r = 0.5; };
    const Src sine = [] (int i, double& l, double& r) { if (i < (int) (0.6 * SR)) l = r = 0.3 * std::sin (6.2831853 * 440.0 * (double) i / SR); };

    // ---- 1. a plain echo: the repeats arrive at Time and fall by Feedback
    {
        P p = defaults(); settime (p, 300); all (p, pFeedback, 50); all (p, pLowPass, 20000); p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100;
        Out o = run (p, 2.0, click);
        const size_t D = (size_t) (0.3 * SR);
        double a[4];
        for (int k = 1; k <= 3; ++k)
        {
            const size_t c = 100 + (size_t) k * D;
            a[k] = peakIn (o.L, c - 200, c + 200);
            const size_t pk = [&] { size_t b = c - 200; double m = 0; for (size_t i = c - 200; i < c + 200; ++i) if (std::abs (o.L[i]) > m) { m = std::abs (o.L[i]); b = i; } return b; }();
            CHECK (std::abs ((double) pk - (double) (c + 72)) < 60, "echo %d at %zu, wanted %zu (the limiter's 72 samples included)", k, pk, c + 72);
        }
        std::printf ("clean echo: repeats %.3f %.3f %.3f (feedback 50 %%)\n", a[1], a[2], a[3]);
        CHECK (a[1] > 0.2 && a[2] / a[1] > 0.3 && a[2] / a[1] < 0.6 && a[3] / a[2] > 0.3 && a[3] / a[2] < 0.6, "decay %f %f %f", a[1], a[2], a[3]);
        CHECK (rms (o.L, (size_t) (0.05 * SR), D - 400) < 1e-4, "something between the click and the first echo");
    }

    // ---- 2. the repeat arrives at Time whatever the pitch (the shifter's own delay is taken off)
    for (float pitch : { 0.0f, 7.0f, -12.0f, 12.0f })
    {
        P p = defaults(); settime (p, 400); all (p, pFeedback, 0); all (p, pLowPass, 20000); p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100; all (p, pPitch, pitch);
        Out o = run (p, 1.2, [] (int i, double& l, double& r) { if (i < 480) l = r = 0.5 * std::sin (6.2831853 * 300.0 * (double) i / SR) * std::sin (3.14159 * (double) i / 480.0); });
        size_t pk = 0; double m = 0; for (size_t i = (size_t) (0.2 * SR); i < o.L.size(); ++i) if (std::abs (o.L[i]) > m) { m = std::abs (o.L[i]); pk = i; }
        const double ms = (double) pk / SR * 1000.0;
        std::printf ("pitch %+.0f: first repeat peaks at %.1f ms (Time 400, burst centred at 5 ms)\n", pitch, ms);
        CHECK (std::abs (ms - 405.0) < 45.0 && m > 0.05, "pitch %f: repeat at %.1f ms, peak %f", pitch, ms, m);
    }

    // ---- 3. pitch: a 440 Hz tone comes back an octave up, and a fifth up on the second repeat
    {
        P p = defaults(); settime (p, 700); all (p, pFeedback, 70); all (p, pLowPass, 20000); p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100; all (p, pPitch, 12);
        Out o = run (p, 3.4, [] (int i, double& l, double& r) { if (i < (int) (0.6 * SR)) l = r = 0.3 * std::sin (6.2831853 * 440.0 * (double) i / SR); });
        const double f1 = freqOf (o.L, (size_t) (0.85 * SR), (size_t) (1.2 * SR)), f2 = freqOf (o.L, (size_t) (1.55 * SR), (size_t) (1.9 * SR));
        std::printf ("pitch +12: repeat 1 at %.0f Hz (880), repeat 2 at %.0f Hz (1760)\n", f1, f2);
        CHECK (std::abs (f1 - 880.0) < 40.0, "repeat 1 at %f", f1);
        CHECK (std::abs (f2 - 1760.0) < 120.0, "repeat 2 at %f", f2);
        P q = p; all (q, pPitch, -12);
        Out o2 = run (q, 2.0, sine);
        const double fd = freqOf (o2.L, (size_t) (0.85 * SR), (size_t) (1.25 * SR));
        std::printf ("pitch -12: repeat 1 at %.0f Hz (220)\n", fd);
        CHECK (std::abs (fd - 220.0) < 25.0, "down repeat at %f", fd);
    }

    // ---- 4. crystal: a rising chirp comes back as reversed (falling) chunks; with Crystal 0 it keeps rising
    {
        P p = defaults(); settime (p, 1000); all (p, pFeedback, 0); all (p, pLowPass, 20000); p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100; all (p, pReverse, 100); p[pGrain] = 400;
        const Src chirp = [] (int i, double& l, double& r)
        {
            const double t = (double) i / SR;
            if (t < 0.3) l = r = 0.4 * std::sin (6.2831853 * (300.0 * t + 1000.0 * t * t));   // 300 to 900 Hz in 0.3 s
        };
        Out o = run (p, 2.0, chirp);
        auto fr = [&] (const Out& oo, double a, double b) { return freqOf (oo.L, (size_t) (a * SR), (size_t) (b * SR)); };
        const double f1 = fr (o, 0.85, 0.89), f2 = fr (o, 0.95, 0.99);
        std::printf ("crystal 100: the chirp's pitch %.0f Hz then %.0f Hz (falling: reversed)\n", f1, f2);
        CHECK (f1 > f2 * 1.2 && f2 > 150.0, "not reversed: %f then %f", f1, f2);
        P q = p; all (q, pReverse, 0);
        Out o2 = run (q, 2.0, chirp);
        const double g1 = fr (o2, 1.05, 1.09), g2 = fr (o2, 1.15, 1.19);
        std::printf ("crystal 0: the chirp's pitch %.0f Hz then %.0f Hz (rising)\n", g1, g2);
        CHECK (g2 > g1 * 1.2, "crystal 0 should keep the rise: %f then %f", g1, g2);
    }

    // ---- 5. spread: a ping-pong alternates sides
    {
        P p = defaults(); settime (p, 250); all (p, pFeedback, 60); all (p, pLowPass, 20000); p[pTopology] = tPingPong; p[pSpread] = 100; p[pWobble] = 0; p[pMix] = 100;
        Out o = run (p, 1.6, [] (int i, double& l, double& r) { if (i == 100) l = r = 0.5; });
        double l[4], r[4];
        for (int k = 1; k <= 4; ++k) { const size_t c = 100 + (size_t) k * (size_t) (0.25 * SR); l[k - 1] = peakIn (o.L, c - 150, c + 150); r[k - 1] = peakIn (o.R, c - 150, c + 150); }
        std::printf ("ping-pong: L/R peaks %.2f/%.2f %.2f/%.2f %.2f/%.2f %.2f/%.2f\n", l[0], r[0], l[1], r[1], l[2], r[2], l[3], r[3]);
        CHECK (l[0] > 5 * r[0] && r[1] > 5 * l[1] && l[2] > 5 * r[2] && r[3] > 5 * l[3], "no ping-pong");
    }

    // ---- 6. freeze holds the loop; without it the same tail dies
    {
        P p = defaults(); settime (p, 400); all (p, pFeedback, 60); all (p, pLowPass, 20000); p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100;
        Dsp d; d.prepare (SR); d.setParams (p.data()); double out[8];
        std::vector<float> a, b;
        auto go = [&] (Dsp& dd, std::vector<float>& v, float freeze)
        {
            P q = p;
            for (int i = 0; i < (int) (8.0 * SR); ++i)
            {
                if (i == (int) (1.0 * SR)) { q[pFreeze] = freeze; dd.setParams (q.data()); }
                double l = 0, r = 0; if (i < (int) (0.5 * SR)) l = r = 0.3 * std::sin (6.2831853 * 330.0 * (double) i / SR) + 0.2 * std::sin (6.2831853 * 495.0 * (double) i / SR);
                dd.process (l, r, out); v.push_back ((float) out[0]);
            }
        };
        Dsp d2; d2.prepare (SR); d2.setParams (p.data()); go (d, a, 1.0f); go (d2, b, 0.0f);
        const double fa = rms (a, (size_t) (7 * SR), (size_t) (8 * SR)), fb = rms (b, (size_t) (7 * SR), (size_t) (8 * SR));
        std::printf ("freeze: level at 7 s %.1f dB held, %.1f dB not held\n", db (fa), db (fb));
        CHECK (fa > 0.03 && db (fa) > db (fb) + 25.0, "freeze does not hold");
    }

    // ---- 7. duck: the repeats are lower while the input plays than in the gap after it
    {
        P p = defaults(); settime (p, 400); all (p, pFeedback, 70); all (p, pLowPass, 20000); p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100;
        const Src loud = [] (int i, double& l, double& r) { if (i < (int) (2.0 * SR)) l = r = 0.4 * std::sin (6.2831853 * 220.0 * (double) i / SR) * ((i / 24000) % 2 ? 1.0 : 0.6); };
        Out plain = run (p, 4.0, loud);
        P q = p; q[pDuck] = 100;
        Out ducked = run (q, 4.0, loud);
        const double dIn = rms (ducked.L, (size_t) (1.2 * SR), (size_t) (1.9 * SR)), pIn = rms (plain.L, (size_t) (1.2 * SR), (size_t) (1.9 * SR));
        std::printf ("duck 100: level while playing %.1f dB (%.1f dB without duck)\n", db (dIn), db (pIn));
        CHECK (dIn < pIn * 0.35, "duck does not lower the repeats while playing: %f vs %f", dIn, pIn);
        const double gapD = rms (ducked.L, (size_t) (2.6 * SR), (size_t) (3.0 * SR)), gapP = rms (plain.L, (size_t) (2.6 * SR), (size_t) (3.0 * SR));
        CHECK (gapD > gapP * 0.5, "the repeats do not return in the gap: %f vs %f", gapD, gapP);
    }

    // ---- 8. tempo sync: a quarter at 90 bpm is 667 ms
    {
        P p = defaults(); p[pSync] = 1; all (p, pDiv, 5); all (p, pFeedback, 0); all (p, pLowPass, 20000); p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100;
        Out o = run (p, 1.0, click, 90.0);
        size_t pk = 0; double m = 0; for (size_t i = (size_t) (0.3 * SR); i < o.L.size(); ++i) if (std::abs (o.L[i]) > m) { m = std::abs (o.L[i]); pk = i; }
        std::printf ("sync 1/4 at 90 bpm: repeat at %.1f ms\n", (double) pk / SR * 1000.0);
        CHECK (std::abs ((double) pk / SR * 1000.0 - 666.7) < 8.0, "sync time %f", (double) pk / SR * 1000.0);
    }

    // ---- 9. every preset and extreme: finite, below the ceiling, and a 100 % feedback does not run away
    {
        const Src noise = [] (int i, double& l, double& r) { static uint32_t s = 1; s = s * 1664525u + 1013904223u; const double x = ((double) (s >> 8) / 8388608.0 - 1.0) * 0.5 * (((i / 12000) % 3) == 0 ? 1.0 : 0.0); l = x; r = -x; };
        for (size_t k = 0; k < presets().size(); ++k)
        {
            Out o = run (presetParams ((int) k), 8.0, noise);
            CHECK (o.finite && o.peak < 1.0, "preset %zu finite %d peak %f", k, o.finite, o.peak);
        }
        sk::Rng rng; rng.seed (5);
        for (int t = 0; t < 40; ++t)
        {
            P p = defaults();
            for (int i = 0; i < kNumParams; ++i)
            {
                const auto& pi = kParams[i];
                if (pi.kind == 0) p[(size_t) i] = (float) rng.range (pi.lo, pi.hi); else if (pi.kind == 1) p[(size_t) i] = rng.chance (0.5) ? 1.0f : 0.0f; else p[(size_t) i] = (float) rng.below ((int) pi.hi + 1);
            }
            all (p, pFeedback, 100.0f); p[pMix] = 100.0f;
            Out o = run (p, 6.0, noise);
            CHECK (o.finite && o.peak < 1.0, "fuzz %d finite %d peak %f", t, o.finite, o.peak);
        }
        P p = defaults(); all (p, pFeedback, 100); all (p, pPitch, 12); all (p, pReverse, 100); all (p, pLowPass, 20000);
        Out o = run (p, 20.0, [] (int i, double& l, double& r) { if (i < 2400) l = r = 0.6 * std::sin (6.2831853 * 200.0 * (double) i / SR); });
        const double late = rms (o.L, (size_t) (14 * SR), o.L.size());
        std::printf ("feedback 100, +12, crystal 100: level at 14 to 20 s %.1f dB\n", db (late));
        CHECK (o.finite && o.peak < 1.0 && late < 0.4, "runaway %f", late);
    }

    // ---- 9b. lines and spacing: two lines at 50 % spacing echo at T and 1.5 T
    {
        P p = defaults(); settime (p, 300); p[pLines] = 2; spc (p, 50); all (p, pFeedback, 0); all (p, pLowPass, 20000); p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100;
        Out o = run (p, 1.2, click);
        auto at = [&] (double ms) { const size_t c = (size_t) (ms * 0.001 * SR) + 100 + 72; return peakIn (o.L, c - 100, c + 100); };
        std::printf ("2 lines, spacing 50: echo at 300 ms %.2f, at 450 ms %.2f, at 375 ms %.3f (nothing)\n", at (300), at (450), at (375));
        CHECK (at (300) > 0.1 && at (450) > 0.1 && at (375) < 0.01, "lines are not where they should be");
        P q = p; q[pLines] = 4; spc (q, 100);
        Out o4 = run (q, 1.6, click);
        double a4[4]; for (int k = 0; k < 4; ++k) { const size_t c = (size_t) ((double) (k + 1) * 0.3 * SR) + 100 + 72; a4[k] = peakIn (o4.L, c - 100, c + 100) + peakIn (o4.R, c - 100, c + 100); }
        std::printf ("4 lines, spacing 100: echoes at 1, 2, 3, 4 x 300 ms: %.2f %.2f %.2f %.2f\n", a4[0], a4[1], a4[2], a4[3]);
        CHECK (a4[0] > 0.05 && a4[1] > 0.05 && a4[2] > 0.05 && a4[3] > 0.05, "four lines missing");
    }

    // ---- 9c. cascade: each line feeds the next, so one click walks through the lines (T, 2T, 3T), single does not
    {
        P p = defaults(); settime (p, 250); p[pLines] = 3; spc (p, 0); all (p, pFeedback, 0); all (p, pLowPass, 20000); p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100; p[pTopology] = tCascade;
        Out o = run (p, 1.2, click);
        auto at = [&] (const Out& oo, double ms) { const size_t c = (size_t) (ms * 0.001 * SR) + 100 + 72; return peakIn (oo.L, c - 100, c + 100); };
        const double a1 = at (o, 250), a2 = at (o, 500), a3 = at (o, 750);
        P q = p; q[pTopology] = tSingle;
        Out os = run (q, 1.2, click);
        std::printf ("cascade: echoes at 250 / 500 / 750 ms %.2f %.2f %.2f; single: %.2f %.2f %.2f\n", a1, a2, a3, at (os, 250), at (os, 500), at (os, 750));
        CHECK (a1 > 0.05 && a2 > 0.05 && a3 > 0.05, "cascade does not walk through the lines");
        CHECK (at (os, 500) < 0.01 && at (os, 750) < 0.01, "single has later echoes without feedback");
    }

    // ---- 9d. adrift: the lines' times wander; single stays put
    {
        P p = defaults(); settime (p, 300); p[pLines] = 2; spc (p, 40); all (p, pFeedback, 0); all (p, pLowPass, 20000); p[pWobble] = 0; p[pMix] = 100; p[pTopology] = tAdrift;
        Dsp d; d.prepare (SR); d.setParams (p.data()); double out[8]; double lo = 1e9, hi = -1e9;
        for (int i = 0; i < (int) (40.0 * SR); ++i) { d.process (0, 0, out); if (i > (int) (2 * SR)) { lo = std::min (lo, d.currentDelay (1)); hi = std::max (hi, d.currentDelay (1)); } }
        std::printf ("adrift: line 2's time wanders over %.1f ms in 40 s\n", (hi - lo) / SR * 1000.0);
        CHECK ((hi - lo) / SR * 1000.0 > 3.0, "adrift does not drift: %f ms", (hi - lo) / SR * 1000.0);
        P q = p; q[pTopology] = tSingle;
        Dsp d2; d2.prepare (SR); d2.setParams (q.data()); lo = 1e9; hi = -1e9;
        for (int i = 0; i < (int) (10.0 * SR); ++i) { d2.process (0, 0, out); if (i > (int) (2 * SR)) { lo = std::min (lo, d2.currentDelay (1)); hi = std::max (hi, d2.currentDelay (1)); } }
        CHECK (hi - lo < 1.0, "single drifts: %f", hi - lo);
    }

    // ---- 9e. delay modes: turning Time bends the pitch in Doppler and not in Fade
    {
        for (int m = 0; m < 2; ++m)
        {
            P p = defaults(); p[pMode] = (float) (m == 0 ? mFade : mDoppler); settime (p, 400); all (p, pFeedback, 0); all (p, pLowPass, 20000); p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100;
            Dsp d; d.prepare (SR); d.setParams (p.data()); double out[8]; std::vector<float> y;
            for (int i = 0; i < (int) (3.0 * SR); ++i)
            {
                if (i == (int) (1.5 * SR)) { settime (p, 700); d.setParams (p.data()); }
                const double x = 0.3 * std::sin (6.2831853 * 440.0 * (double) i / SR);
                d.process (x, x, out); y.push_back ((float) out[0]);
            }
            // during the move the echo of a steady tone: its frequency over 100 ms windows after the change
            double worst = 0;
            for (double a = 1.55; a < 1.95; a += 0.1) worst = std::max (worst, std::abs (freqOf (y, (size_t) (a * SR), (size_t) ((a + 0.1) * SR)) - 440.0));
            std::printf ("%s: largest pitch error while Time goes 400 -> 700 ms: %.0f Hz\n", m == 0 ? "fade" : "doppler", worst);
            if (m == 0) CHECK (worst < 25.0, "fade bends the pitch: %f Hz", worst); else CHECK (worst > 25.0, "doppler does not bend the pitch: %f Hz", worst);
        }
    }

    // ---- 9f. shimmer: the echo carries an octave above the note; plain does not (the kit's grain shifter puts it within about 1.5 % of the octave)
    {
        auto goertzel = [] (const std::vector<float>& v, size_t a, size_t b, double f)
        {
            double re = 0, im = 0; for (size_t i = a; i < b; ++i) { const double ph = 6.2831853 * f * (double) i / SR; re += v[i] * std::cos (ph); im += v[i] * std::sin (ph); }
            return std::sqrt (re * re + im * im) / (double) (b - a);
        };
        P p = defaults(); settime (p, 700); all (p, pFeedback, 0); all (p, pLowPass, 20000); p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100;
        const Src tone = [] (int i, double& l, double& r) { if (i < (int) (0.6 * SR)) l = r = 0.3 * std::sin (6.2831853 * 440.0 * (double) i / SR); };
        Out plain = run (p, 1.6, tone);
        P q = p; q[pMode] = mShimmer;
        Out shim = run (q, 1.6, tone);
        P r = p; r[pMode] = mDeShimmer;
        Out deshim = run (r, 1.6, tone);
        auto strongest = [&] (const std::vector<float>& v, double lo, double hi) { double m = 0; for (double f = lo; f <= hi; f += 3.0) m = std::max (m, goertzel (v, (size_t) (0.85 * SR), (size_t) (1.25 * SR), f)); return m; };
        const double up0 = strongest (plain.L, 840, 940), up1 = strongest (shim.L, 840, 940);
        const double dn1 = strongest (deshim.L, 205, 235), dn0 = strongest (plain.L, 205, 235);
        const double base = goertzel (shim.L, (size_t) (0.85 * SR), (size_t) (1.25 * SR), 440.0);
        std::printf ("shimmer: 880 Hz in the echo %.4f (%.4f plain), the 440 Hz note is still there %.3f; de-shimmer 220 Hz %.4f (%.4f plain)\n", up1, up0, base, dn1, dn0);
        CHECK (up1 > 10.0 * up0 + 0.005 && base > 0.03, "shimmer has no octave");
        CHECK (dn1 > 10.0 * dn0 + 0.005, "de-shimmer has no octave down");
    }

    // ---- 9g. the effects touch only the echoes, and do what they say
    {
        auto goertzel = [] (const std::vector<float>& v, size_t a, size_t b, double f)
        {
            double re = 0, im = 0; for (size_t i = a; i < b; ++i) { const double ph = 6.2831853 * f * (double) i / SR; re += v[i] * std::cos (ph); im += v[i] * std::sin (ph); }
            return std::sqrt (re * re + im * im) / (double) (b - a);
        };
        auto toneAt = [] (double hz) { return Src ([hz] (int i, double& l, double& r) { if (i < (int) (0.6 * SR)) l = r = 0.3 * std::sin (6.2831853 * hz * (double) i / SR); }); };
        P base = defaults(); settime (base, 700); all (base, pFeedback, 0); all (base, pLowPass, 20000); all (base, pHighPass, 20); base[pSpread] = 0; base[pWobble] = 0; base[pMix] = 50;   // dry full, echoes full
        const size_t a = (size_t) (0.85 * SR), b = (size_t) (1.25 * SR);
        // low pass
        P lp = base; all (lp, pLowPass, 500);
        Out c0 = run (base, 1.6, toneAt (4000)), c1 = run (lp, 1.6, toneAt (4000));
        std::printf ("low pass 500 Hz: a 4 kHz echo %.1f dB lower\n", db (rms (c0.L, a, b)) - db (rms (c1.L, a, b)));
        CHECK (db (rms (c0.L, a, b)) - db (rms (c1.L, a, b)) > 20.0, "low pass does not cut");
        // high pass
        P hp = base; all (hp, pHighPass, 2000);
        Out d0 = run (base, 1.6, toneAt (200)), d1 = run (hp, 1.6, toneAt (200));
        std::printf ("high pass 2 kHz: a 200 Hz echo %.1f dB lower\n", db (rms (d0.L, a, b)) - db (rms (d1.L, a, b)));
        CHECK (db (rms (d0.L, a, b)) - db (rms (d1.L, a, b)) > 20.0, "high pass does not cut");
        // saturation and distortion add harmonics (a third harmonic against the note)
        P st = base; all (st, pSat, 100);
        Out e0 = run (base, 1.6, toneAt (300)), e1 = run (st, 1.6, toneAt (300));
        const double h0 = goertzel (e0.L, a, b, 900.0) / std::max (1e-9, goertzel (e0.L, a, b, 300.0)), h1 = goertzel (e1.L, a, b, 900.0) / std::max (1e-9, goertzel (e1.L, a, b, 300.0));
        P ds = base; all (ds, pDist, 100);
        Out e2 = run (ds, 1.6, toneAt (300));
        const double h2 = goertzel (e2.L, a, b, 900.0) / std::max (1e-9, goertzel (e2.L, a, b, 300.0));
        std::printf ("third harmonic against the note: clean %.3f, saturation %.3f, distortion %.3f\n", h0, h1, h2);
        CHECK (h1 > h0 * 3.0 + 0.01 && h2 > h1, "saturation / distortion add no harmonics");
        // bit crush: a quiet slow sine becomes steps (few distinct values)
        P bc = base; all (bc, pBits, 3);
        Out f1 = run (bc, 1.6, toneAt (200));
        std::vector<float> vals; for (size_t i = a; i < b; ++i) vals.push_back (std::round (f1.L[i] * 1000.0f) / 1000.0f);
        std::sort (vals.begin(), vals.end()); vals.erase (std::unique (vals.begin(), vals.end()), vals.end());
        std::printf ("3-bit crush: %zu distinct output values in the echo (about 7 steps)\n", vals.size());
        CHECK (vals.size() < 40, "bit crush leaves %zu values", vals.size());
        // sample-rate crush: aliasing lifts the highs of a low note
        P rc = base; all (rc, pRate, 20);
        Out g0 = run (base, 1.6, toneAt (700)), g1 = run (rc, 1.6, toneAt (700));
        // the held samples leave images of the note at 2400 - 700 and 2400 + 700 Hz
        const double hi0 = goertzel (g0.L, a, b, 1700.0) + goertzel (g0.L, a, b, 3100.0), hi1 = goertzel (g1.L, a, b, 1700.0) + goertzel (g1.L, a, b, 3100.0);
        std::printf ("rate crush 20 x: images of a 700 Hz echo %.4f -> %.4f\n", hi0, hi1);
        CHECK (hi1 > hi0 * 8.0 + 0.003, "rate crush adds no aliasing");
        // and none of it reaches the dry sound: the part before the first echo is the same bit for bit
        P allfx = base; all (allfx, pHighPass, 600); all (allfx, pLowPass, 900); all (allfx, pSat, 80); all (allfx, pDist, 80); all (allfx, pBits, 4); all (allfx, pRate, 8);
        Out h0o = run (base, 0.6, toneAt (300)), h1o = run (allfx, 0.6, toneAt (300));
        double diff = 0; for (size_t i = 0; i < (size_t) (0.6 * SR); ++i) diff = std::max (diff, (double) std::abs (h0o.L[i] - h1o.L[i]));
        std::printf ("effects on, before the first echo: the dry sound differs by %.2e\n", diff);
        CHECK (diff < 1e-9, "the effects reach the dry sound: %e", diff);
    }

    // ---- 10. cost
    {
        P p = presetParams (4); p[pSpread] = 100;
        const auto t0 = std::chrono::steady_clock::now();
        Out o = run (p, 20.0, click);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("cost: %.0f x real time (the Crystallizer preset)\n", 20.0 / sec);
        CHECK (20.0 / sec > 15.0, "too slow: %.1f x", 20.0 / sec);
    }

    // ---- per line: line 2's own low pass darkens only its echo; Smear spreads an echo out and keeps its energy
    {
        auto hf = [] (const std::vector<float>& v, size_t a, size_t b) { double e = 0; for (size_t i = a + 1; i < std::min (b, v.size()); ++i) e += (double) (v[i] - v[i - 1]) * (v[i] - v[i - 1]); return e; };
        P p = defaults(); p[pLines] = 2; p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100; all (p, pFeedback, 0); all (p, pLowPass, 20000);
        p[(size_t) pL (0, lTime)] = 300; p[(size_t) pL (1, lTime)] = 600; p[(size_t) pL (1, lLowPass)] = 400;
        const Src noiseHit = [] (int i, double& l, double& r) { static unsigned x = 1; x = x * 1664525u + 1013904223u; if (i < 200) l = r = ((double) (x >> 8) / 8388608.0 - 1.0) * 0.4; };
        Out o = run (p, 1.2, noiseHit);
        const double e1 = hf (o.L, (size_t) (0.28 * SR), (size_t) (0.34 * SR)), e2 = hf (o.L, (size_t) (0.58 * SR), (size_t) (0.64 * SR));
        CHECK (e1 > 20.0 * e2, "line 1 echo hf %g vs the dark line 2 echo %g", e1, e2);
        P q = defaults(); q[pSpread] = 0; q[pWobble] = 0; q[pMix] = 100; all (q, pFeedback, 0); all (q, pLowPass, 20000); settime (q, 300);
        P r = q; all (r, pSmear, 100);
        Out a = run (q, 0.7, click), b = run (r, 0.7, click);
        const size_t c = (size_t) (0.3 * SR);
        const double pa = peakIn (a.L, c, c + 4000), pb = peakIn (b.L, c, c + 4000);
        const double ea = rms (a.L, c, c + 8000), eb = rms (b.L, c, c + 8000);
        CHECK (pb < 0.7 * pa, "smear peak %f vs %f", pb, pa);
        CHECK (eb > 0.7 * ea && eb < 1.6 * ea, "smear energy %f vs %f", eb, ea);
    }

    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
