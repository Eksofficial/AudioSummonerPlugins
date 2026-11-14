// Portal crossing sounds and the wormhole exit: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Portal/Source plugins/batch2/Portal/tests/t_cross.cpp
#include "PortalDsp.h"
#include <cstdio>
#include <cmath>
#include <vector>
using namespace prt;
static const double SR = 48000.0;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
struct R { double rmsPull = 0, rmsHit = 0, rmsArr = 0, peak = 0; bool bad = false; double azArrive = 0, distArrive = 0; };
static R run (std::vector<float> p, bool input)
{
    Dsp d; d.prepare (SR); d.regenerate (3); d.setOutput (sk::OutMode::stereo, 0); d.setParams (p.data());
    R r; double o[8];
    double sp = 0, sh = 0, sa = 0; long np = 0, nh = 0, na = 0;
    const double pull = p[pPull], hold = p[pHold];
    const int total = (int) ((pull + hold + 3.5) * SR);
    bool got = false;
    for (int i = 0; i < total; ++i)
    {
        const double t = i / SR;
        if (i == (int) (0.2 * SR)) d.command (cmdTeleport);
        const double x = input ? 0.3 * std::sin (6.2831853 * 330.0 * t) : 0.0;
        d.process (x, x, o);
        const double e = o[0] * o[0] + o[1] * o[1];
        if (! std::isfinite (e)) r.bad = true;
        r.peak = std::max (r.peak, std::max (std::abs (o[0]), std::abs (o[1])));
        const double tt = t - 0.2;
        if (tt > 0.0 && tt < pull) { sp += e; ++np; }
        else if (tt >= pull && tt < pull + 0.5) { sh += e; ++nh; }
        else if (tt >= pull + hold && tt < pull + hold + 0.8) { sa += e; ++na; }
        if (! got && tt >= pull + hold + 0.3) { Dsp::View v; d.fillView (v); r.azArrive = v.az; r.distArrive = v.dist; got = true; }
    }
    r.rmsPull = std::sqrt (sp / std::max (1L, np)); r.rmsHit = std::sqrt (sh / std::max (1L, nh)); r.rmsArr = std::sqrt (sa / std::max (1L, na));
    return r;
}
int main()
{
    for (int realm = 0; realm < 5; ++realm)
    {
        auto p = defaults(); p[pRealm] = (float) realm; p[pMode] = 0; p[pHold] = 1.0f; p[pPull] = 1.0f;   // Generated Layer defaults to 0
        auto gen = p; gen[pRise] = 60;
        const R off = run (p, false), on = run (gen, false);
        std::printf ("realm %d, no input: default %.5f %.5f %.5f; Generated Layer 60 (opt-in): rise %.4f hit %.4f arrival %.4f\n", realm, off.rmsPull, off.rmsHit, off.rmsArr, on.rmsPull, on.rmsHit, on.rmsArr);
        CHECK (off.rmsPull < 1e-4 && off.rmsHit < 1e-4 && off.rmsArr < 1e-4, "realm %d: self-generated sound in the crossing with no input", realm);
        CHECK (! on.bad && on.peak < 1.2 && on.rmsPull > 0.003 && on.rmsHit > 0.01 && on.rmsArr > 0.003, "realm %d: the opt-in layer is silent or loud", realm);
        const R c = run (p, true), c2 = run (gen, true);
        std::printf ("          with input: peak %.2f rms pull %.3f hit %.3f arrival %.3f\n", c.peak, c.rmsPull, c.rmsHit, c.rmsArr);
        CHECK (! c.bad && c.peak < 1.3 && ! c2.bad && c2.peak < 1.3, "realm %d with input: bad or loud (%.2f)", realm, c.peak);
        CHECK (c.rmsPull > 0.003 && c.rmsArr > 0.003, "realm %d: the input is lost in the crossing", realm);
    }
    {
        auto p = defaults(); p[pHold] = 0.5f; p[pPull] = 0.6f; p[pWorm] = 100; p[pExitDir] = 150; p[pExitDist] = 3; p[pDir] = -45; p[pDist] = 6; p[pRise] = 0; p[pDoppler] = 0;
        const R w = run (p, true);
        auto q = p; q[pWorm] = 0;
        const R n = run (q, true);
        std::printf ("exit with Wormhole 100: az %.2f dist %.2f; with 0: az %.2f dist %.2f\n", w.azArrive, w.distArrive, n.azArrive, n.distArrive);
        CHECK (std::abs (w.azArrive) > 1.8, "did not come out behind (az %.2f)", w.azArrive);
        CHECK (std::abs (n.azArrive - (-0.785)) < 0.5, "without the wormhole it should stay near home (az %.2f)", n.azArrive);
    }
    {
        auto p = defaults(); p[pMode] = 3; p[pPull] = 0.5f; p[pHold] = 0.3f;
        Dsp d; d.prepare (SR); d.setOutput (sk::OutMode::stereo, 0); d.setParams (p.data());
        double o[8], pk = 0;
        for (int i = 0; i < (int) (6 * SR); ++i) { const double t = i / SR; const double x = std::fmod (t, 1.0) < 0.05 ? 0.6 * std::sin (6.2831853 * 200 * t) : 0.0; d.process (x, x, o); pk = std::max (pk, std::abs (o[0])); }
        Dsp::View v; d.fillView (v);
        std::printf ("teleport on hits: %d teleports, peak %.2f\n", v.teleports, pk);
        CHECK (v.teleports >= 2 && pk < 1.3, "hits did not trigger crossings");
    }
    std::printf (fails ? "%d FAILURES\n" : "all ok\n", fails);
    return fails != 0;
}
