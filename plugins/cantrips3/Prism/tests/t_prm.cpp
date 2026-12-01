// Prism engine tests (plain C++, synthetic only): g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Prism/Source plugins/cantrips3/Prism/tests/t_prm.cpp
#include "PrismDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>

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
        P p = defaults(); p[pTime] = 300; p[pFeedback] = 50; p[pTone] = 0; p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100;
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
        P p = defaults(); p[pTime] = 400; p[pFeedback] = 0; p[pTone] = 0; p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100; p[pPitch] = pitch;
        Out o = run (p, 1.2, [] (int i, double& l, double& r) { if (i < 480) l = r = 0.5 * std::sin (6.2831853 * 300.0 * (double) i / SR) * std::sin (3.14159 * (double) i / 480.0); });
        size_t pk = 0; double m = 0; for (size_t i = (size_t) (0.2 * SR); i < o.L.size(); ++i) if (std::abs (o.L[i]) > m) { m = std::abs (o.L[i]); pk = i; }
        const double ms = (double) pk / SR * 1000.0;
        std::printf ("pitch %+.0f: first repeat peaks at %.1f ms (Time 400, burst centred at 5 ms)\n", pitch, ms);
        CHECK (std::abs (ms - 405.0) < 45.0 && m > 0.05, "pitch %f: repeat at %.1f ms, peak %f", pitch, ms, m);
    }

    // ---- 3. pitch: a 440 Hz tone comes back an octave up, and a fifth up on the second repeat
    {
        P p = defaults(); p[pTime] = 700; p[pFeedback] = 70; p[pTone] = 0; p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100; p[pPitch] = 12;
        Out o = run (p, 3.4, [] (int i, double& l, double& r) { if (i < (int) (0.6 * SR)) l = r = 0.3 * std::sin (6.2831853 * 440.0 * (double) i / SR); });
        const double f1 = freqOf (o.L, (size_t) (0.85 * SR), (size_t) (1.2 * SR)), f2 = freqOf (o.L, (size_t) (1.55 * SR), (size_t) (1.9 * SR));
        std::printf ("pitch +12: repeat 1 at %.0f Hz (880), repeat 2 at %.0f Hz (1760)\n", f1, f2);
        CHECK (std::abs (f1 - 880.0) < 40.0, "repeat 1 at %f", f1);
        CHECK (std::abs (f2 - 1760.0) < 120.0, "repeat 2 at %f", f2);
        P q = p; q[pPitch] = -12;
        Out o2 = run (q, 2.0, sine);
        const double fd = freqOf (o2.L, (size_t) (0.85 * SR), (size_t) (1.25 * SR));
        std::printf ("pitch -12: repeat 1 at %.0f Hz (220)\n", fd);
        CHECK (std::abs (fd - 220.0) < 25.0, "down repeat at %f", fd);
    }

    // ---- 4. crystal: a rising chirp comes back as reversed (falling) chunks; with Crystal 0 it keeps rising
    {
        P p = defaults(); p[pTime] = 1000; p[pFeedback] = 0; p[pTone] = 0; p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100; p[pCrystal] = 100; p[pGrain] = 400;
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
        P q = p; q[pCrystal] = 0;
        Out o2 = run (q, 2.0, chirp);
        const double g1 = fr (o2, 1.05, 1.09), g2 = fr (o2, 1.15, 1.19);
        std::printf ("crystal 0: the chirp's pitch %.0f Hz then %.0f Hz (rising)\n", g1, g2);
        CHECK (g2 > g1 * 1.2, "crystal 0 should keep the rise: %f then %f", g1, g2);
    }

    // ---- 5. spread: a ping-pong alternates sides
    {
        P p = defaults(); p[pTime] = 250; p[pFeedback] = 60; p[pTone] = 0; p[pSpread] = 100; p[pWobble] = 0; p[pMix] = 100;
        Out o = run (p, 1.6, [] (int i, double& l, double& r) { if (i == 100) l = r = 0.5; });
        double l[4], r[4];
        for (int k = 1; k <= 4; ++k) { const size_t c = 100 + (size_t) k * (size_t) (0.25 * SR); l[k - 1] = peakIn (o.L, c - 150, c + 150); r[k - 1] = peakIn (o.R, c - 150, c + 150); }
        std::printf ("ping-pong: L/R peaks %.2f/%.2f %.2f/%.2f %.2f/%.2f %.2f/%.2f\n", l[0], r[0], l[1], r[1], l[2], r[2], l[3], r[3]);
        CHECK (l[0] > 5 * r[0] && r[1] > 5 * l[1] && l[2] > 5 * r[2] && r[3] > 5 * l[3], "no ping-pong");
    }

    // ---- 6. freeze holds the loop; without it the same tail dies
    {
        P p = defaults(); p[pTime] = 400; p[pFeedback] = 60; p[pTone] = 0; p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100;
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
        P p = defaults(); p[pTime] = 400; p[pFeedback] = 70; p[pTone] = 0; p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100;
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
        P p = defaults(); p[pSync] = 1; p[pDiv] = 5; p[pFeedback] = 0; p[pTone] = 0; p[pSpread] = 0; p[pWobble] = 0; p[pMix] = 100;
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
            p[pFeedback] = 100.0f; p[pMix] = 100.0f;
            Out o = run (p, 6.0, noise);
            CHECK (o.finite && o.peak < 1.0, "fuzz %d finite %d peak %f", t, o.finite, o.peak);
        }
        P p = defaults(); p[pFeedback] = 100; p[pPitch] = 12; p[pCrystal] = 100; p[pTone] = 0;
        Out o = run (p, 20.0, [] (int i, double& l, double& r) { if (i < 2400) l = r = 0.6 * std::sin (6.2831853 * 200.0 * (double) i / SR); });
        const double late = rms (o.L, (size_t) (14 * SR), o.L.size());
        std::printf ("feedback 100, +12, crystal 100: level at 14 to 20 s %.1f dB\n", db (late));
        CHECK (o.finite && o.peak < 1.0 && late < 0.4, "runaway %f", late);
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

    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
