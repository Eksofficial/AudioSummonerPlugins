// Farcall compatibility: renders every preset that existed before 2.0 (the first 29) and writes a checksum
// per preset. Run it once on the old engine (save the output) and again on the new one: they must match.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Farcall/Source plugins/cantrips2/Farcall/tests/t_fcl_compat.cpp
#include "FarcallDsp.h"
#include <cstdio>
#include <cstring>
#include <random>
using namespace fcl;
int main (int argc, char** argv)
{
    const size_t n = argc > 1 ? (size_t) std::atoi (argv[1]) : 29;
    const auto& ps = presets();
    for (size_t k = 0; k < std::min (n, ps.size()); ++k)
    {
        Dsp d; d.prepare (48000.0);
        float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        for (const auto& c : ps[k].values) v[c.first] = c.second;
        d.setParams (v);
        if (v[pMotion] > 0.5f) d.command (cmdGo);
        std::mt19937 g (7); std::uniform_real_distribution<double> u (-0.4, 0.4);
        double o[8], sum = 0, ab = 0; unsigned long long h = 1469598103934665603ull;
        for (int i = 0; i < 48000 * 3; ++i)
        {
            const double x = 0.25 * std::sin (i * 0.031) * (0.6 + 0.4 * std::sin (i * 0.0004)) + u (g) * 0.3;
            d.process (x, x * 0.7, o);
            for (int c = 0; c < 2; ++c) { long long q; double r = std::round (o[c] * 1.0e9); q = (long long) r; h = (h ^ (unsigned long long) q) * 1099511628211ull; }
            sum += o[0] * o[0] + o[1] * o[1]; ab = std::max (ab, std::abs (o[0]));
        }
        std::printf ("%-28s %016llx rms %.6f pk %.5f\n", ps[k].name, h, std::sqrt (sum / (48000.0 * 3)), ab);
    }
}
