// Conflagration starter patches and the kit-facing Dsp. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflagration/Source plugins/alternative/Conflagration/tests/t_starters.cpp
#include "ConflagrationDsp.h"
#include <cstdio>
using namespace cfl;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

// t_starters [part parts]: one share of the presets, to run several at once
int main (int argc, char** argv)
{
    const int part = argc > 2 ? std::atoi (argv[1]) : 0, parts = argc > 2 ? std::atoi (argv[2]) : 1;
    const double SR = 48000.0;
    for (int s = part; s < (int) starters().size(); s += parts)
    {
        Dsp a, b; a.prepare (SR); b.prepare (SR);
        const bool okA = loadStarter (a.graph(), s), okB = loadStarter (b.graph(), s);
        float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        a.setParams (v); b.setParams (v);
        double out[8], outB[8], rms = 0, pk = 0; bool same = true, fin = true;
        const int n = (int) (SR * 12);
        for (int i = 0; i < n; ++i)
        {
            a.setTransport (120.0, i / SR * 2.0, true); b.setTransport (120.0, i / SR * 2.0, true);
            const double x = 0.3 * std::sin (0.04 * i) * (0.5 + 0.5 * std::sin (0.0002 * i)) + 0.05 * std::sin (0.31 * i);
            a.process (x, x, out); b.process (x, x, outB);
            if (out[0] != outB[0] || out[1] != outB[1]) same = false;
            if (! std::isfinite (out[0]) || ! std::isfinite (out[1])) fin = false;
            rms += out[0] * out[0]; pk = std::max (pk, std::abs (out[0]));
        }
        rms = std::sqrt (rms / n);
        std::printf ("     %-16s RMS %.3f peak %.3f, %d modules, latency %d\n", starters()[(size_t) s].name, rms, pk, a.graph().moduleCount(), a.getLatencySamples());
        check (okA && okB && fin && same && rms > 0.005 && pk <= 1.0, starters()[(size_t) s].name);
        // save, load into a fresh graph, and it still sounds the same
        Dsp c; c.prepare (SR); c.loadExtra (a.saveExtra());
        check (c.saveExtra() == a.saveExtra(), "  and its text saves and loads back unchanged");
    }
    // the kit restarts the engine on Lock Randomness: the patch must survive
    Dsp d, pristine; d.prepare (SR); pristine.prepare (SR); loadStarter (d.graph(), 2); const std::string before = d.saveExtra();
    d = pristine;
    check (d.saveExtra() == before, "a restart (dsp = pristine) keeps the patch");
    std::printf ("%d failed\n", fails);
    return fails ? 1 : 0;
}
