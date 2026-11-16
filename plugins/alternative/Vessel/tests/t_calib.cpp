// Prints the Output (dB) each preset needs to land on its loudness target: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Vessel/Source -I plugins/alternative/Vessel/tests plugins/alternative/Vessel/tests/t_calib.cpp
#include "vsl_audit.h"
using namespace vslaudit;
int main()
{
    const auto& P = presets();
    for (size_t i = 1; i < P.size(); ++i)
    {
        auto v = sk::presetValues (P[i], kParams, kNumParams);
        double out = v[pOutput];
        for (int it = 0; it < 4; ++it)
        {
            v[pOutput] = (float) std::max (-24.0, std::min (12.0, out));
            const auto f = render (v);
            const double ml = meanLoud (f, targetMask (P[i].name)) - targetLoud (P[i].name), pk = maxPeak (f, targetMask (P[i].name));
            const double need = std::max (ml, pk + 0.15);     // louder than the target is fixed first, but never above the peak limit
            if (std::abs (need) < 0.1 || (pk <= -0.1 && std::abs (ml) < 0.1)) break;
            out -= (pk > -0.1 ? std::max (ml, pk + 0.15) : ml);
        }
        printf ("%s\t%.1f\n", P[i].name, std::max (-24.0, std::min (12.0, out)));
    }
}
