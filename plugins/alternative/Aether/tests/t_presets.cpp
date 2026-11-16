// Renders every Aether preset through the kit wrapper: no NaN, sane level, latency reported.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Aether/Source plugins/alternative/Aether/tests/t_presets.cpp
#include "AetherDsp.h"
#include <cstdio>
#include <random>
using namespace aet;
int main()
{
    int fails = 0;
    for (const auto& pr : presets())
    {
        Dsp d; d.prepare (48000.0);
        float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        for (const auto& c : pr.values) v[c.first] = c.second;
        d.setParams (v);
        std::mt19937 g (1); std::uniform_real_distribution<double> u (-0.3, 0.3);
        double pk = 0, o[8]; bool bad = false;
        for (int i = 0; i < 48000 * 2; ++i)
        {
            const double x = 0.3 * std::sin (i * 0.0293) + u (g) * 0.2;
            d.process (x, x * 0.8, o);
            if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) bad = true;
            pk = std::max (pk, std::max (std::abs (o[0]), std::abs (o[1])));
        }
        const bool ok = ! bad && pk < 1.6 && d.getLatencySamples() > 0;
        std::printf ("%s %-22s peak %.2f latency %d\n", ok ? "ok  " : "FAIL", pr.name, pk, d.getLatencySamples());
        if (! ok) ++fails;
    }
    std::printf (fails ? "FAILED\n" : "ALL OK\n");
    return fails;
}
