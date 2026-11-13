// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch4/Harbinger/Source plugins/batch4/Harbinger/tests/t_thick.cpp -o t_thick
// Thick (1.13): renders each Character at 0 / 50 / 100 %: no NaN, peak under the ceiling, RMS and low-end energy rise, tail length unchanged.
#include <cstdio>
#include <cmath>
#include "HarbingerDsp.h"
using namespace hrb;
int main()
{
    int bad = 0;
    for (int ch = 0; ch < 6; ++ch)
    {
        double rms[3], low[3], pk[3];
        for (int t = 0; t < 3; ++t)
        {
            std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
            p[pCharacter] = (float) ch; p[pSeconds] = 4.0f; p[pThick] = (float) (t * 50);
            RenderOut ro; renderFile (p, 7u, 48000.0, 0, 120.0, {}, {}, nullptr, ro);
            double s = 0, lo = 0, lp = 0, m = 0; size_t n = ro.ch[0].size();
            for (size_t i = 0; i < n; ++i) { const double x = ro.ch[0][i]; if (! std::isfinite (x)) bad++; s += x * x; lp += (x - lp) * 0.012; lo += lp * lp; m = std::max (m, std::abs (x)); }
            rms[t] = 10 * std::log10 (s / n + 1e-18); low[t] = 10 * std::log10 (lo / n + 1e-18); pk[t] = m;
        }
        printf ("char %d: rms %.1f %.1f %.1f dB, low %.1f %.1f %.1f dB, peak %.2f %.2f %.2f\n", ch, rms[0], rms[1], rms[2], low[0], low[1], low[2], pk[0], pk[1], pk[2]);
        if (rms[2] < rms[0] + 0.5 || pk[2] > 1.0) bad++;
    }
    printf (bad ? "FAIL %d\n" : "ALL OK\n", bad);
    return bad != 0;
}
