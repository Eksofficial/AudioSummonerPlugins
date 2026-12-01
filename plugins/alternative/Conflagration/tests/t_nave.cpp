// Nave (7.1 sink) test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflagration/Source plugins/alternative/Conflagration/tests/t_nave.cpp
#include "ConflagrationDsp.h"
#include <cstdio>
using namespace cfl;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

static void run (Dsp& d, sk::OutMode mode, double* rms, double& peak)
{
    d.setOutput (mode, 0); d.reset();
    double en[8] = {}, out[8]; peak = 0; bool finite = true;
    for (int i = 0; i < 96000; ++i)
    {
        d.process (0, 0, out);
        for (int k = 0; k < 8; ++k) { if (! std::isfinite (out[k])) finite = false; if (i > 48000) { en[k] += out[k] * out[k]; peak = std::max (peak, std::abs (out[k])); } }
    }
    for (int k = 0; k < 8; ++k) rms[k] = std::sqrt (en[k] / 47999.0);
    if (! finite) rms[0] = -1;
}

int main()
{
    auto dp = std::make_unique<Dsp>(); Dsp& d = *dp; d.prepare (48000.0);
    Graph& g = d.graph(); g.removeAll();
    const int st = g.add (makeModule ("static")), si = g.add (makeModule ("siren")), mx = g.add (makeModule ("offering")), nv = g.add (makeModule ("nave"));
    g.connect (st, 0, mx, 0); g.connect (si, 0, mx, 1); g.connect (mx, 0, nv, 0);
    double r[8], pk;
    run (d, sk::OutMode::surround71, r, pk);
    check (r[0] >= 0 && pk < 1.0, "a Nave makes finite 7.1 sound under the ceiling");
    check (r[2] > 0.05, "a mono sound goes to the centre");
    g.get (nv)->setParam (8, 1.0f); g.get (nv)->setParam (1, 0.9f); g.get (nv)->setParam (3, 0.7f);
    run (d, sk::OutMode::surround71, r, pk);
    check (r[4] > 0.05 && r[5] > 0.05 && r[6] > 0.04 && r[7] > 0.04, "with Spread, Surround and Room it reaches all four surrounds");
    check (r[3] > 0.0, "and the LFE");
    run (d, sk::OutMode::surround51, r, pk);
    check (r[6] == 0.0 && r[7] == 0.0 && r[4] > 0.05, "on 5.1 the rears are folded into the surrounds");
    run (d, sk::OutMode::stereo, r, pk);
    check (r[0] > 0.1 && r[1] > 0.1 && r[2] == 0.0 && r[4] == 0.0, "on stereo everything is folded into left and right");
    // an Out and a Nave together: both are heard
    const int out = g.add (makeModule ("out")); g.connect (mx, 0, out, 0);
    run (d, sk::OutMode::surround71, r, pk);
    check (r[0] >= 0 && pk < 1.0, "an Out and a Nave together stay under the ceiling");
    std::printf ("%d failed\n", fails);
    return fails ? 1 : 0;
}
