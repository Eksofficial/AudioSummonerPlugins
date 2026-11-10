// Offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Distance/Source plugins/cantrips3/Distance/tests/t_dst.cpp
#include <memory>
#include <cstdio>
#include <chrono>
#include <vector>
#include "DistanceDsp.h"

static const double sr = 48000;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)

static std::vector<float> defaults()
{
    std::vector<float> p ((size_t) dst::kNumParams);
    for (int i = 0; i < dst::kNumParams; ++i) p[(size_t) i] = dst::kParams[i].def;
    return p;
}
static std::unique_ptr<dst::Dsp> make (const std::vector<float>& p, sk::OutMode m = sk::OutMode::stereo)
{
    auto d = std::make_unique<dst::Dsp>(); d->prepare (sr); d->setOutput (m, 0); d->setParams (p.data()); return d;
}
struct Out { std::vector<double> L, R; double peak = 0; bool bad = false; };
template <class F>
static Out run (dst::Dsp& d, int n, F in, int ch = 2)
{
    Out o; o.L.resize ((size_t) n); o.R.resize ((size_t) n); double b[8];
    for (int i = 0; i < n; ++i)
    {
        double l, r; in (i, l, r);
        d.process (l, r, b);
        o.L[(size_t) i] = b[0]; o.R[(size_t) i] = b[1];
        for (int c = 0; c < ch; ++c) { if (! std::isfinite (b[c])) o.bad = true; o.peak = std::max (o.peak, std::abs (b[c])); }
    }
    return o;
}
static double rms (const std::vector<double>& v, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += v[(size_t) i] * v[(size_t) i]; return std::sqrt (s / std::max (1, b - a)); }
// frequency of a tone by zero crossings
static double freqOf (const std::vector<double>& v, int a, int b)
{
    int zc = 0; for (int i = a + 1; i < b; ++i) if (v[(size_t) i - 1] < 0 && v[(size_t) i] >= 0) ++zc;
    return zc * sr / (double) (b - a);
}
static double hf (const std::vector<double>& v, int a, int b) { double s = 0; for (int i = a + 1; i < b; ++i) { const double d = v[(size_t) i] - v[(size_t) i - 1]; s += d * d; } return std::sqrt (s / (b - a)); }

int main()
{
    sk::Rng rng; rng.seed (5);
    auto noise = [&] (int, double& l, double& r) { l = rng.bip() * 0.3; r = rng.bip() * 0.3; };

    // 1. every preset in every output mode
    printf ("presets x modes\n");
    for (auto mode : { sk::OutMode::stereo, sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 })
        for (auto& pr : dst::presets())
        {
            auto p = sk::presetValues (pr, dst::kParams, dst::kNumParams);
            p[dst::pGo] = 1;
            auto d = make (p, mode);
            auto o = run (*d, (int) (2.5 * sr), noise, mode == sk::OutMode::stereo || mode == sk::OutMode::binaural ? 2 : 6);
            CHECK (! o.bad, "NaN in %s", pr.name);
            CHECK (o.peak < 1.0, "peak %.3f in %s", o.peak, pr.name);
        }

    // 2. level law: 10 m -> 20 m is -6 dB
    {
        auto p = defaults(); p[dst::pRoom] = 0; p[dst::pAir] = 0;
        p[dst::pDistance] = 10; auto a = make (p); auto oa = run (*a, 48000, noise);
        p[dst::pDistance] = 20; auto b = make (p); auto ob = run (*b, 48000, noise);
        const double r = rms (ob.L, 24000, 48000) / rms (oa.L, 24000, 48000);
        printf ("level law 10->20 m: %.3f (0.5)\n", r);
        CHECK (std::abs (r - 0.5) < 0.05, "level law %.3f", r);
    }
    // 3. air: more highs at 5 m than at 150 m, per unit level
    {
        auto p = defaults(); p[dst::pRoom] = 0; p[dst::pAir] = 100; p[dst::pRolloff] = 0;
        p[dst::pDistance] = 5; auto a = make (p); auto oa = run (*a, 48000, noise);
        p[dst::pDistance] = 150; auto b = make (p); auto ob = run (*b, 48000, noise);
        const double ra = hf (oa.L, 24000, 48000) / rms (oa.L, 24000, 48000), rb = hf (ob.L, 24000, 48000) / rms (ob.L, 24000, 48000);
        printf ("air: brightness 5 m %.3f, 150 m %.3f\n", ra, rb);
        CHECK (rb < ra * 0.5, "air does not darken");
    }
    // 4. travel time: an impulse arrives d/343 later
    {
        auto p = defaults(); p[dst::pRoom] = 0; p[dst::pAir] = 0; p[dst::pDistance] = 68.6f; p[dst::pRolloff] = 0;
        auto d = make (p);
        auto o = run (*d, 48000, [] (int i, double& l, double& r) { l = r = i == 100 ? 1.0 : 0.0; });
        int at = 0; double pk = 0; for (int i = 0; i < 48000; ++i) if (std::abs (o.L[(size_t) i]) > pk) { pk = std::abs (o.L[(size_t) i]); at = i; }
        const double ms = (at - 100 - d->getLatencySamples()) / sr * 1000.0;
        printf ("68.6 m delay: %.1f ms (200)\n", ms);
        CHECK (std::abs (ms - 200.0) < 5.0, "delay %.1f", ms);
    }
    // 5. Doppler: approach raises, recede lowers, pass goes high to low
    {
        auto tone = [] (int i, double& l, double& r) { l = r = 0.3 * std::sin (6.2831853 * 440.0 * i / sr); };
        auto p = defaults(); p[dst::pRoom] = 0; p[dst::pAir] = 0; p[dst::pDistance] = 150; p[dst::pClosest] = 5; p[dst::pTravel] = 4; p[dst::pDoppler] = 100;
        p[dst::pMotion] = dst::mApproach; p[dst::pGo] = 1;
        auto a = make (p); auto oa = run (*a, (int) (4.5 * sr), tone);
        const double fa = freqOf (oa.L, (int) (1.0 * sr), (int) (3.0 * sr));
        p[dst::pMotion] = dst::mRecede; auto b = make (p); auto ob = run (*b, (int) (4.5 * sr), tone);
        const double fb = freqOf (ob.L, (int) (1.0 * sr), (int) (3.0 * sr));
        p[dst::pMotion] = dst::mPass; p[dst::pTravel] = 6; auto c = make (p); auto oc = run (*c, (int) (6.5 * sr), tone);
        const double f1 = freqOf (oc.L, (int) (0.3 * sr), (int) (1.3 * sr)), f2 = freqOf (oc.L, (int) (4.7 * sr), (int) (5.7 * sr));
        printf ("doppler: approach %.0f Hz, recede %.0f Hz, pass %.0f -> %.0f Hz\n", fa, fb, f1, f2);
        CHECK (fa > 450 && fb < 430 && f1 > 450 && f2 < 430, "Doppler directions");
        // pass-by pans left to right and is loudest at the middle
        const double l1 = rms (oc.L, (int) (0.3 * sr), (int) (1.3 * sr)), r1 = rms (oc.R, (int) (0.3 * sr), (int) (1.3 * sr));
        const double l2 = rms (oc.L, (int) (4.7 * sr), (int) (5.7 * sr)), r2 = rms (oc.R, (int) (4.7 * sr), (int) (5.7 * sr));
        const double mid = rms (oc.L, (int) (2.8 * sr), (int) (3.3 * sr));
        printf ("pass: start L/R %.4f/%.4f, end L/R %.4f/%.4f, middle %.4f\n", l1, r1, l2, r2, mid);
        CHECK (l1 > r1 * 1.3 && r2 > l2 * 1.3, "pass pan direction");
        CHECK (mid > l1 * 2 && mid > r2 * 2, "pass loudest in the middle");
    }
    // 6. barrier darkens and glides
    {
        auto p = defaults(); p[dst::pRoom] = 0; p[dst::pAir] = 0; p[dst::pDistance] = 3; p[dst::pOccAmt] = 0; p[dst::pOccType] = dst::oWall; p[dst::pOccTime] = 1.0f;
        auto d = make (p);
        auto o = run (*d, (int) (0.5 * sr), noise);
        p[dst::pOccAmt] = 100; d->setParams (p.data());
        auto o2 = run (*d, (int) (4 * sr), noise);
        const double early = hf (o.L, 2000, 20000) / rms (o.L, 2000, 20000);
        const double mid = hf (o2.L, (int) (0.3 * sr), (int) (0.5 * sr)) / rms (o2.L, (int) (0.3 * sr), (int) (0.5 * sr));
        const double late = hf (o2.L, (int) (3 * sr), (int) (3.5 * sr)) / rms (o2.L, (int) (3 * sr), (int) (3.5 * sr));
        printf ("wall: brightness open %.3f, 0.4 s into the close %.3f, settled %.3f\n", early, mid, late);
        CHECK (late < early * 0.3 && mid > late * 1.3 && mid < early, "wall does not glide dark");
        for (int t = 0; t < dst::kNumOcc; ++t)
        {
            p[dst::pOccType] = (float) t; auto e = make (p); auto oe = run (*e, 48000, noise);
            CHECK (! oe.bad && oe.peak < 1.0, "barrier %d", t);
        }
    }
    // 7. Mix 0 is the input
    {
        auto p = defaults(); p[dst::pMix] = 0; p[dst::pDistance] = 80;
        auto d = make (p); auto o = run (*d, 48000, [] (int i, double& l, double& r) { l = 0.2 * std::sin (i * 0.05); r = l; });
        const int lat = d->getLatencySamples(); double err = 0;
        for (int i = 24000; i < 30000; ++i) err = std::max (err, std::abs (o.L[(size_t) i] - 0.2 * std::sin ((i - lat) * 0.05) * 0.8));
        printf ("mix 0 error: %.5f\n", err);
        CHECK (err < 0.01, "mix 0 is not the input");
    }
    // 8. CPU
    {
        auto p = defaults(); p[dst::pMotion] = dst::mPass; p[dst::pGo] = 1; p[dst::pOccAmt] = 60;
        auto d = make (p, sk::OutMode::surround71);
        const auto t0 = std::chrono::steady_clock::now();
        auto o = run (*d, 10 * 48000, noise, 6);
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        printf ("CPU 7.1: %.2f %% of real time\n", s / 10.0 * 100.0);
    }
    printf (fails ? "FAILED (%d)\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
