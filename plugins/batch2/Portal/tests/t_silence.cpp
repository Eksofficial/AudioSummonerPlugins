// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Portal/Source plugins/batch2/Portal/tests/t_silence.cpp -o t_silence
// Portal makes no sound of its own: with a silent input the output stays <= -90 dBFS for every realm (all modes, with the
// crossing triggered, at Crossing 100), every preset (crossing triggered), and with Generated Layer at 0 (the default).
// Also checks that the crossing is audible on a real input (the input-derived sweep) and that Generated Layer > 0 still works (opt-in).
#include "PortalDsp.h"
#include <cstdio>
#include <memory>
using namespace prt;
static const double SR = 48000.0;
static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
// seconds of crossing, peak in dBFS; input: silence or a chord
static double peakDb (std::vector<float> p, bool chord, double secs = 14.0)
{
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->regenerate (7); d->setTransport (120.0, 0.0, false); d->setParams (p.data());
    double pk = 0, o[8];
    for (int i = 0; i < (int) (secs * SR); ++i)
    {
        if (i == 4800) d->command (cmdCross);
        if (i == (int) (6.0 * SR)) d->command (cmdCross);   // a second one (back out / re-teleport)
        if ((i & 1023) == 0) d->setParams (p.data());
        const double t = i / SR, in = chord ? 0.25 * (std::sin (6.2831853 * 220.0 * t) + 0.7 * std::sin (6.2831853 * 330.0 * t)) * (t < 5.0 || (t > 6.0 && t < 8.0)) : 0.0;
        d->process (in, in, o);
        pk = std::max (pk, std::max (std::abs (o[0]), std::abs (o[1])));
    }
    return 20.0 * std::log10 (pk + 1e-12);
}
int main()
{
    int bad = 0, n = 0; double worst = -200;
    auto chk = [&] (const char* name, std::vector<float> p)
    {
        const double db = peakDb (p, false); ++n; worst = std::max (worst, db);
        if (db > -90.0) { ++bad; std::printf ("FAIL silent %-28s %.1f dBFS\n", name, db); }
    };
    for (int r = 0; r < 8; ++r)
        for (int m : { 0, 1, 2, 3, 4 })
            for (float st : { 0.0f, 100.0f })
            {
                auto p = defaults(); p[pRealm] = (float) r; p[pMode] = (float) m; p[pStrange] = st; p[pCrossing] = 100; p[pWarp] = 100; p[pRise] = 0; p[pWorm] = 100;
                chk (kRealms[r], p);
            }
    const auto& pr = presets();
    for (const auto& pre : pr)
    {
        auto p = sk::presetValues (pre, kParams, kNumParams);
        chk (pre.name, p);
    }
    std::printf ("silent input: %d cases, worst %.1f dBFS %s\n", n, worst, bad ? "FAIL" : "ok");
    // the crossing still does something with a real input: Transition into the Void on a chord
    { auto p = defaults(); p[pMode] = 4; p[pRealm] = 0; p[pTLen] = 3; p[pWarp] = 100; const double db = peakDb (p, true); std::printf ("chord through a crossing: peak %.1f dBFS %s\n", db, db > -30 ? "ok" : "FAIL"); if (db <= -30) ++bad; }
    // opt-in: Generated Layer on does make sound from silence (so it is clearly separate)
    { auto p = defaults(); p[pMode] = 2; p[pRise] = 80; const double db = peakDb (p, false); std::printf ("Generated Layer 80 on silence: %.1f dBFS (opt-in) %s\n", db, db > -60 ? "ok" : "unexpected"); }
    std::printf (bad ? "FAIL %d\n" : "ALL OK\n", bad); return bad != 0;
}
