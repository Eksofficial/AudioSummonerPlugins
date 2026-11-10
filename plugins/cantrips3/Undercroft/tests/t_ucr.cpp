// Offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Undercroft/Source plugins/cantrips3/Undercroft/tests/t_ucr.cpp
#include <memory>
#include <cstdio>
#include <chrono>
#include <vector>
#include "UndercroftDsp.h"

static const double sr = 48000;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)

static std::vector<float> defaults()
{
    std::vector<float> p ((size_t) ucr::kNumParams);
    for (int i = 0; i < ucr::kNumParams; ++i) p[(size_t) i] = ucr::kParams[i].def;
    return p;
}
static std::unique_ptr<ucr::Dsp> make (const std::vector<float>& p, sk::OutMode m = sk::OutMode::stereo)
{
    auto d = std::make_unique<ucr::Dsp>(); d->prepare (sr); d->regenerate (1u); d->setOutput (m, 0); d->setParams (p.data()); return d;
}
struct Out { std::vector<double> L, R; double peak = 0; bool bad = false; };
template <class F>
static Out run (ucr::Dsp& d, int n, F in, int ch = 2)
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
static auto silence = [] (int, double& l, double& r) { l = r = 0.0; };
static double rms (const std::vector<double>& v, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += v[(size_t) i] * v[(size_t) i]; return std::sqrt (s / std::max (1, b - a)); }
static double bright (const std::vector<double>& v, int a, int b) { double d = 0, e = 0; for (int i = a + 1; i < b; ++i) { const double x = v[(size_t) i] - v[(size_t) i - 1]; d += x * x; e += v[(size_t) i] * v[(size_t) i]; } return e > 0 ? std::sqrt (d / e) : 0; }
static ucr::Dsp::View view (ucr::Dsp& d) { ucr::Dsp::View v; d.fillView (v); return v; }

int main()
{
    sk::Rng rng; rng.seed (3);
    auto noise = [&] (int, double& l, double& r) { l = rng.bip() * 0.3; r = rng.bip() * 0.3; };

    printf ("presets x modes\n");
    for (auto mode : { sk::OutMode::stereo, sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 })
        for (auto& pr : ucr::presets())
        {
            auto p = sk::presetValues (pr, ucr::kParams, ucr::kNumParams);
            p[ucr::pActivity] = std::max (p[ucr::pActivity], 70.0f);
            auto d = make (p, mode);
            auto o = run (*d, (int) (14 * sr), noise, mode == sk::OutMode::stereo || mode == sk::OutMode::binaural ? 2 : 6);
            CHECK (! o.bad, "NaN in %s", pr.name);
            CHECK (o.peak < 1.0, "peak %.3f in %s", o.peak, pr.name);
            if (mode == sk::OutMode::stereo) printf ("  %-24s peak %.3f  happenings %d\n", pr.name, o.peak, view (*d).happenings);
        }

    // an empty place with nothing playing: Presence 0 and Drone 0 is silent; the drone alone is a quiet hum
    {
        auto p = defaults(); p[ucr::pPresence] = 0; p[ucr::pDrone] = 0; auto d = make (p); auto o = run (*d, 48000, silence);
        CHECK (o.peak < 1.0e-6, "not silent when empty (%.2e)", o.peak);
        p[ucr::pDrone] = 60; auto e = make (p); auto oe = run (*e, 2 * 48000, silence);
        const double r = rms (oe.L, 48000, 96000);
        printf ("drone alone: rms %.4f\n", r);
        CHECK (r > 0.0005 && r < 0.2, "drone level %.5f", r);
    }
    // seeds repeat
    {
        auto p = defaults(); p[ucr::pActivity] = 100; auto a = make (p), b = make (p); auto oa = run (*a, 5 * 48000, silence), ob = run (*b, 5 * 48000, silence);
        CHECK (oa.L == ob.L && oa.R == ob.R, "same seed differs");
        p[ucr::pSeed] = 5; auto c = make (p); auto oc = run (*c, 5 * 48000, silence);
        CHECK (oa.L != oc.L, "other seed identical");
    }
    // each kind of happening on its own
    for (int k = 0; k < ucr::kNumKinds; ++k)
    {
        auto p = defaults(); p[ucr::pActivity] = 100; p[ucr::pSteps] = p[ucr::pDoors] = p[ucr::pDrag] = p[ucr::pMurmur] = 0; p[ucr::pSteps + k] = 100;
        p[ucr::pDrone] = 0; p[ucr::pPresence] = 100; p[ucr::pNear] = 50;
        auto d = make (p); auto o = run (*d, 30 * 48000, silence); const auto v = view (*d);
        printf ("kind %d: %d happenings, peak %.3f\n", k, v.happenings, o.peak);
        CHECK (v.happenings >= 3 && v.lastKind == k, "kind %d happenings %d last %d", k, v.happenings, v.lastKind);
        CHECK (o.peak > 0.002 && o.peak < 0.95 && ! o.bad, "kind %d level %.4f", k, o.peak);
    }
    // nearness: closer is louder and brighter
    {
        auto p = defaults(); p[ucr::pActivity] = 100; p[ucr::pDrone] = 0; p[ucr::pHall] = 0; p[ucr::pSteps] = 100; p[ucr::pDoors] = p[ucr::pDrag] = p[ucr::pMurmur] = 0; p[ucr::pNear] = 5;
        auto a = make (p); auto oa = run (*a, 40 * 48000, silence);
        p[ucr::pNear] = 80; auto b = make (p); auto ob = run (*b, 40 * 48000, silence);
        printf ("near 5%%: peak %.4f  near 80%%: peak %.4f\n", oa.peak, ob.peak);
        CHECK (ob.peak > oa.peak * 3.0, "nearness does not raise level");
    }
    // creep walks the nearness up, then it falls back
    {
        auto p = defaults(); p[ucr::pCreep] = 100; p[ucr::pNear] = 0; p[ucr::pPresence] = 0;
        auto d = make (p); float lo = 9, hi = 0; int ups = 0; float last = 0;
        for (int s = 0; s < 40; ++s) { run (*d, 48000, silence); const auto v = view (*d); lo = std::min (lo, v.nearEff); hi = std::max (hi, v.nearEff); if (v.nearEff > last) ++ups; last = v.nearEff; }
        printf ("creep: nearness %.2f .. %.2f over 40 s\n", lo, hi);
        CHECK (lo < 0.1 && hi > 0.5 && hi <= 0.88 + 1e-6, "creep range");
    }
    // chambers sound different (tail length)
    {
        double rt[ucr::kNumChambers];
        for (int c = 0; c < ucr::kNumChambers; ++c)
        {
            auto p = defaults(); p[ucr::pChamber] = (float) c; p[ucr::pPresence] = 0; p[ucr::pDrone] = 0; p[ucr::pDry] = 0; p[ucr::pHall] = 100; p[ucr::pDim] = 0; p[ucr::pWrong] = 0;
            auto d = make (p); auto o = run (*d, 14 * 48000, [] (int i, double& l, double& r) { l = r = i == 10 ? 1.0 : 0.0; });
            double pk = 0; for (int w = 0; w < 14 * 10; ++w) pk = std::max (pk, rms (o.L, w * 4800, (w + 1) * 4800));
            int n = 0; for (int w = 14 * 10 - 1; w > 0; --w) if (rms (o.L, w * 4800, (w + 1) * 4800) > pk * 0.01) { n = (w + 1) * 4800; break; }
            rt[c] = n / sr; CHECK (! o.bad && o.peak < 1.0, "chamber %d", c);
        }
        printf ("tail to -60 dB (s):"); for (double r : rt) printf (" %.1f", r); printf ("\n");
        CHECK (rt[ucr::cBetween] > rt[ucr::cCrypt] * 1.8 && rt[ucr::cOssuary] < rt[ucr::cNave], "chambers too alike");
    }
    // how much hall: noise through it with no dry, against the noise itself
    {
        auto p = defaults(); p[ucr::pPresence] = 0; p[ucr::pDrone] = 0; p[ucr::pDry] = 0; p[ucr::pHall] = 100;
        auto d = make (p); auto o = run (*d, 6 * 48000, noise);
        printf ("hall 100%% on 0.17 rms noise: wet rms %.3f\n", rms (o.L, 3 * 48000, 6 * 48000));
    }
    // Wrongness wobbles the hall, adds beating, and makes the air go missing
    {
        auto p = defaults(); p[ucr::pPresence] = 0; p[ucr::pDrone] = 70; p[ucr::pWrong] = 0;
        auto a = make (p); auto oa = run (*a, 40 * 48000, silence);
        p[ucr::pWrong] = 100; auto b = make (p); auto ob = run (*b, 40 * 48000, silence);
        auto env = [] (const Out& o) { double mn = 9, mx = 0; for (int s = 0; s < 400; ++s) { const double r = rms (o.L, s * 4800, (s + 1) * 4800); mn = std::min (mn, r); mx = std::max (mx, r); } return mx > 0 ? mn / mx : 1.0; };
        printf ("level dip (min/max in 0.1 s windows): wrong 0 %.2f, wrong 100 %.2f\n", env (oa), env (ob));
        CHECK (env (ob) < env (oa) * 0.5, "air never goes missing");
    }
    // the slip: dives dark and quiet, pops, comes up somewhere else, and back
    {
        auto p = defaults(); p[ucr::pChamber] = ucr::cCrypt; p[ucr::pSlipTo] = ucr::cBetween; p[ucr::pSlipTime] = 4; p[ucr::pPresence] = 0; p[ucr::pDrone] = 0; p[ucr::pHall] = 80;
        auto d = make (p);
        auto o = run (*d, 3 * 48000, noise);
        const double b0 = bright (o.L, 48000, 3 * 48000), l0 = rms (o.L, 48000, 3 * 48000);
        p[ucr::pSlip] = 1; d->setParams (p.data());
        auto o2 = run (*d, 7 * 48000, noise);
        const double bDive = bright (o2.L, (int) (1.5 * sr), (int) (1.8 * sr)), lDive = rms (o2.L, (int) (1.5 * sr), (int) (1.8 * sr));
        const double lPop = rms (o2.L, (int) (1.9 * sr), (int) (2.0 * sr));
        const double bAfter = bright (o2.L, (int) (6 * sr), (int) (7 * sr)), lAfter = rms (o2.L, (int) (6 * sr), (int) (7 * sr));
        auto v = view (*d);
        printf ("slip: brightness %.3f -> dive %.3f -> after %.3f; level %.4f -> dive %.4f -> pop %.5f -> after %.4f; chamber %d there %d\n", b0, bDive, bAfter, l0, lDive, lPop, lAfter, v.chamber, v.there);
        CHECK (bDive < b0 * 0.35, "dive does not darken");
        CHECK (lDive < l0 * 0.8, "dive does not quieten");
        CHECK (bAfter > b0 * 0.7 && lAfter > l0 * 0.5, "does not come back");
        CHECK (v.chamber == ucr::cBetween && v.there == 1, "did not arrive");
        p[ucr::pSlip] = 0; d->setParams (p.data());
        run (*d, 6 * 48000, noise); v = view (*d);
        CHECK (v.chamber == ucr::cCrypt && v.there == 0, "did not slip back");
    }
    // CPU
    {
        auto p = defaults(); p[ucr::pActivity] = 100; p[ucr::pWrong] = 60; p[ucr::pDrone] = 60; p[ucr::pMurmur] = 100;
        auto d = make (p, sk::OutMode::surround71);
        const auto t0 = std::chrono::steady_clock::now();
        auto o = run (*d, 10 * 48000, noise, 6);
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        printf ("CPU 7.1: %.2f %% of real time\n", s / 10.0 * 100.0);
        CHECK (! o.bad && o.peak < 1.0, "overload");
    }
    printf (fails ? "FAILED (%d)\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
