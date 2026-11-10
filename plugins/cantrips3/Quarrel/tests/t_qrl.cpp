// Offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Quarrel/Source plugins/cantrips3/Quarrel/tests/t_qrl.cpp
#include <memory>
#include <cstdio>
#include <chrono>
#include <vector>
#include "QuarrelRender.h"

static const double sr = 48000;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)

static std::vector<float> defaults()
{
    std::vector<float> p ((size_t) qrl::kNumParams);
    for (int i = 0; i < qrl::kNumParams; ++i) p[(size_t) i] = qrl::kParams[i].def;
    return p;
}
static std::unique_ptr<qrl::Dsp> make (const std::vector<float>& p, sk::OutMode m = sk::OutMode::stereo)
{
    auto d = std::make_unique<qrl::Dsp>(); d->prepare (sr); d->regenerate (1u); d->setOutput (m, 0); d->setParams (p.data()); return d;
}
struct Out { std::vector<double> L, R; double peak = 0; bool bad = false; };
// the shot is fired at sample 'fireAt' with the Fire switch
template <class F>
static Out run (qrl::Dsp& d, std::vector<float> p, int n, int fireAt, F in, int ch = 2)
{
    Out o; o.L.resize ((size_t) n); o.R.resize ((size_t) n); double b[8];
    for (int i = 0; i < n; ++i)
    {
        if (i == fireAt) { p[qrl::pFire] = 1; d.setParams (p.data()); }
        double l, r; in (i, l, r);
        d.process (l, r, b);
        o.L[(size_t) i] = b[0]; o.R[(size_t) i] = b[1];
        for (int c = 0; c < ch; ++c) { if (! std::isfinite (b[c])) o.bad = true; o.peak = std::max (o.peak, std::abs (b[c])); }
    }
    return o;
}
static auto silence = [] (int, double& l, double& r) { l = r = 0.0; };
static double rms (const std::vector<double>& v, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += v[(size_t) i] * v[(size_t) i]; return std::sqrt (s / std::max (1, b - a)); }
static double peakFreq (const std::vector<double>& v, int a, int b, double lo, double hi)
{
    double best = 0, bf = 0;
    for (double f = lo; f < hi; f += 10.0)
    {
        double re = 0, im = 0;
        for (int i = a; i < b; ++i) { const double w = 0.5 - 0.5 * std::cos (6.2831853 * (i - a) / (b - a)); re += v[(size_t) i] * w * std::cos (6.2831853 * f * i / sr); im += v[(size_t) i] * w * std::sin (6.2831853 * f * i / sr); }
        const double m = re * re + im * im; if (m > best) { best = m; bf = f; }
    }
    return bf;
}

int main()
{
    // 1. every preset in every output mode
    printf ("presets x modes\n");
    for (auto mode : { sk::OutMode::stereo, sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 })
        for (auto& pr : qrl::presets())
        {
            auto p = sk::presetValues (pr, qrl::kParams, qrl::kNumParams);
            auto d = make (p, mode);
            auto o = run (*d, p, (int) (6 * sr), 4800, silence, mode == sk::OutMode::stereo || mode == sk::OutMode::binaural ? 2 : 6);
            CHECK (! o.bad, "NaN in %s", pr.name);
            CHECK (o.peak < 1.0, "peak %.3f in %s", o.peak, pr.name);
            if (mode == sk::OutMode::stereo) CHECK (rms (o.L, 0, (int) (6 * sr)) > 1.0e-4, "%s is silent", pr.name);
        }
    // every projectile x path x impact
    for (int t = 0; t < qrl::kNumProjectiles; ++t)
        for (int h = 0; h < qrl::kNumPaths; ++h)
            for (int i = 0; i < qrl::kNumImpacts; ++i)
            {
                auto p = defaults(); p[qrl::pProjectile] = (float) t; p[qrl::pPath] = (float) h; p[qrl::pImpact] = (float) i; p[qrl::pVary] = 100;
                auto d = make (p); auto o = run (*d, p, (int) (3 * sr), 100, silence);
                CHECK (! o.bad && o.peak < 1.0, "combo %d %d %d (peak %.3f)", t, h, i, o.peak);
            }

    // 2. nothing plays until it is fired; seeds repeat; another seed differs
    {
        auto p = defaults();
        auto d = make (p); auto o = run (*d, p, 48000, 1000000, silence);
        CHECK (o.peak == 0.0, "sound without a trigger");
        auto a = make (p), b = make (p); auto oa = run (*a, p, 96000, 500, silence), ob = run (*b, p, 96000, 500, silence);
        CHECK (oa.L == ob.L && oa.R == ob.R, "same seed differs");
        p[qrl::pSeed] = 77; auto c = make (p); auto oc = run (*c, p, 96000, 500, silence);
        CHECK (oa.L != oc.L, "other seed identical");
        printf ("trigger / seed checks done\n");
    }
    // 3. a spell bolt crossing left to right: pitch falls (Doppler), pan moves L -> R, loudest in the middle
    {
        auto p = defaults(); p[qrl::pProjectile] = qrl::jSpell; p[qrl::pPath] = qrl::hLeftRight; p[qrl::pSpeed] = 100; p[qrl::pRange] = 200; p[qrl::pClosest] = 4;
        p[qrl::pVary] = 0; p[qrl::pImpact] = qrl::iNone; p[qrl::pSpin] = 0;
        auto d = make (p); auto o = run (*d, p, (int) (3.0 * sr), 100, silence);   // flight 2 s
        const double f1 = peakFreq (o.L, (int) (0.1 * sr), (int) (0.5 * sr), 600, 1800), f2 = peakFreq (o.L, (int) (1.6 * sr), (int) (2.0 * sr), 400, 1800);
        const double l1 = rms (o.L, 4800, 24000), r1 = rms (o.R, 4800, 24000), l2 = rms (o.L, 80000, 96000), r2 = rms (o.R, 80000, 96000);
        const double mid = rms (o.L, 44000, 52000) + rms (o.R, 44000, 52000), edge = l1 + r1;
        printf ("spell crossing: pitch %.0f -> %.0f Hz, early L/R %.4f/%.4f, late L/R %.4f/%.4f, middle %.4f edge %.4f\n", f1, f2, l1, r1, l2, r2, mid, edge);
        CHECK (f1 > f2 + 30, "no Doppler fall");
        CHECK (l1 > r1 * 1.5 && r2 > l2 * 1.5, "pan does not cross");
        CHECK (mid > edge * 2.0, "not loudest in the middle");
        p[qrl::pDoppler] = 0; auto e = make (p); auto oe = run (*e, p, (int) (3.0 * sr), 100, silence);
        const double g1 = peakFreq (oe.L, (int) (0.1 * sr), (int) (0.5 * sr), 600, 1800), g2 = peakFreq (oe.L, (int) (1.6 * sr), (int) (2.0 * sr), 400, 1800);
        printf ("  Doppler off: %.0f -> %.0f Hz\n", g1, g2);
        CHECK (std::abs (g1 - g2) < 40, "Doppler 0 still bends");
    }
    // 4. the impact arrives at flight time + travel time
    {
        auto p = defaults(); p[qrl::pProjectile] = qrl::jArrow; p[qrl::pPath] = qrl::hToward; p[qrl::pSpeed] = 100; p[qrl::pRange] = 100; p[qrl::pClosest] = 20; p[qrl::pVary] = 0;
        p[qrl::pImpact] = qrl::iMetal; p[qrl::pImpactAmt] = 100;
        auto d = make (p); auto o = run (*d, p, (int) (3.0 * sr), 0, silence);
        // flight 1.0 s; impact heard at 1.0 + 20 m / 343 = 1.058 s; look for the first big transient after the whistle fades
        double pk = 0; int at = 0;
        for (int i = (int) (1.0 * sr); i < (int) (1.4 * sr); ++i) { const double a = std::abs (o.L[(size_t) i]) + std::abs (o.R[(size_t) i]); if (a > pk) { pk = a; at = i; } }
        printf ("impact peak at %.3f s (1.058), level %.3f\n", at / sr, pk);
        CHECK (std::abs (at / sr - 1.058) < 0.05, "impact timing");
        p[qrl::pImpact] = qrl::iNone; auto e = make (p); auto oe = run (*e, p, (int) (3.0 * sr), 0, silence);
        CHECK (rms (oe.L, (int) (1.6 * sr), (int) (3 * sr)) < 1.0e-5, "None leaves a tail");
        CHECK (rms (o.L, (int) (1.1 * sr), (int) (1.6 * sr)) > 1.0e-4, "metal does not ring");
    }
    // 5. the crack: a supersonic bullet has a sharp burst a subsonic one does not
    {
        auto p = defaults(); p[qrl::pProjectile] = qrl::jBullet; p[qrl::pPath] = qrl::hLeftRight; p[qrl::pSpeed] = 780; p[qrl::pRange] = 80; p[qrl::pClosest] = 3; p[qrl::pVary] = 0; p[qrl::pImpact] = qrl::iNone;
        p[qrl::pCrack] = 0; auto a = make (p); auto oa = run (*a, p, 48000, 0, silence);
        p[qrl::pCrack] = 100; auto b = make (p); auto ob = run (*b, p, 48000, 0, silence);
        printf ("crack: peak without %.3f, with %.3f\n", oa.peak, ob.peak);
        CHECK (ob.peak > oa.peak * 1.3, "crack does nothing");
    }
    // 6. Input Hits: each click on the track fires a shot; Repeat fires on the clock
    {
        auto p = defaults(); p[qrl::pTrigger] = qrl::tHits; p[qrl::pSensitivity] = 60; p[qrl::pRange] = 20; p[qrl::pSpeed] = 100;
        auto d = make (p); qrl::Dsp::View v;
        run (*d, p, 6 * 48000, 100000000, [] (int i, double& l, double& r) { l = r = (i % 48000 == 0 && i > 0) ? 0.8 : 0.0; });
        d->fillView (v);
        printf ("input hits: %d shots from 5 clicks\n", v.shots);
        CHECK (v.shots == 5, "hit count");
        p[qrl::pTrigger] = qrl::tRepeat; p[qrl::pRate] = 1.0f; p[qrl::pVary] = 0;
        auto e = make (p); e->setTransport (120, 0, true);
        run (*e, p, 10 * 48000, 100000000, silence);
        e->fillView (v);
        printf ("repeat 1 s over 10 s: %d shots\n", v.shots);
        CHECK (v.shots >= 9 && v.shots <= 11, "repeat count");
    }
    // 7. CPU: six overlapping shots in 7.1
    {
        auto p = defaults(); p[qrl::pTrigger] = qrl::tRepeat; p[qrl::pRate] = 0.3f; p[qrl::pRange] = 200; p[qrl::pSpeed] = 60; p[qrl::pFire] = 1; p[qrl::pProjectile] = qrl::jFireball;
        auto d = make (p, sk::OutMode::surround71);
        const auto t0 = std::chrono::steady_clock::now();
        auto o = run (*d, p, 10 * 48000, 100000000, silence, 6);
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        printf ("CPU 7.1, 6 shots: %.2f %% of real time, peak %.3f\n", s / 10.0 * 100.0, o.peak);
        CHECK (! o.bad && o.peak < 1.0, "overload");
    }
    // export: variations are different, repeat by seed, finite, trimmed and faded
    {
        auto p = defaults(); p[qrl::pVariations] = 3; p[qrl::pLength] = 6;
        std::atomic<bool> cancel { false };
        std::vector<float> L0, R0, L1, R1, L0b, R0b;
        bool ok = qrl::renderVariation (p, sr, 0, cancel, L0, R0) && qrl::renderVariation (p, sr, 1, cancel, L1, R1) && qrl::renderVariation (p, sr, 0, cancel, L0b, R0b);
        CHECK (ok, "export render failed");
        double pk = 0; bool bad = false; for (float v : L0) { if (! std::isfinite (v)) bad = true; pk = std::max (pk, (double) std::abs (v)); }
        printf ("export: %.2f s, peak %.3f, ends at %.5f\n", L0.size() / sr, pk, std::abs (L0.back()));
        CHECK (! bad && pk > 0.01 && pk < 1.0, "export level");
        CHECK (L0 == L0b && R0 == R0b, "same variation differs");
        CHECK (L0 != L1, "variations identical");
        CHECK (L0.size() < (size_t) (14 * sr) && std::abs (L0.back()) < 1.0e-3f, "export not trimmed or faded");
        std::atomic<bool> stop { true }; std::vector<float> a, b;
        CHECK (! qrl::renderVariation (p, sr, 0, stop, a, b), "cancel ignored");
    }
    printf (fails ? "FAILED (%d)\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
