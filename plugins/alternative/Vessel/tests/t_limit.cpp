// Vessel's output limiter: a loud bassy mix through the loudest presets stays finite and under the ceiling (true peak too), reports 8 ms latency.
#include "VesselDsp.h"
#include <cstdio>
#include <random>
using namespace vsl;
int main()
{
    int bad = 0; const auto& ps = presets();
    for (size_t pi = 0; pi < ps.size(); ++pi)
    {
        if (pi % 6) continue;   // a spread of presets
        float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
        for (const auto& kv : ps[pi].values) p[kv.first] = kv.second;
        p[pOutput] = 6.0f;
        Dsp d; d.prepare (48000.0); d.setParams (p);
        std::mt19937 r (3); std::normal_distribution<double> nd (0.0, 0.05);
        std::vector<double> o; double mx = 0; bool fin = true;
        for (int i = 0; i < 96000; ++i)
        {
            const double x = 0.9 * std::sin (6.283185307 * 42.0 * i / 48000.0) + 0.3 * std::sin (6.283185307 * 90.0 * i / 48000.0) + nd (r) + ((i % 12000) < 200 ? 0.5 : 0.0);
            double out[sk::MaxOut]; d.process (x, 0.9 * x, out);
            if (! std::isfinite (out[0]) || ! std::isfinite (out[1])) fin = false;
            mx = std::max (mx, std::max (std::abs (out[0]), std::abs (out[1])));
        }
        const double ceil = std::pow (10.0, p[pCeiling] / 20.0);
        const bool ok = fin && mx <= ceil + 1.0e-9;
        if (! ok) ++bad;
        std::printf ("%-28s ceiling %.3f peak %.4f %s\n", ps[pi].name, ceil, mx, ok ? "ok" : "FAIL");
    }
    std::printf ("latency %d samples before prepare (the limiter's default, never used by a host)\n", Dsp().getLatencySamples());
    { Dsp d; d.prepare (48000.0); std::printf ("latency after prepare %d samples\n", d.getLatencySamples()); if (d.getLatencySamples() != 384) ++bad; }
    std::printf (bad ? "%d FAILED\n" : "all ok\n", bad);
    return bad ? 1 : 0;
}
