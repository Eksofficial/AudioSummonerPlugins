// Heat aliasing: a 9.7 kHz sine through Heat 100 at 48 kHz, against the same engine at 192 kHz (where the harmonics fold much less).
// Reports the level (dB under the fundamental) of the folded harmonics that land below 20 kHz at 48 kHz and not at 192 kHz.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Vessel/Source plugins/alternative/Vessel/tests/t_alias.cpp -o t_alias
#include "VesselDsp.h"
#include <cstdio>
#include <vector>
using namespace vsl;
static double level (const std::vector<double>& v, double f, double sr)
{
    double c = 0, s = 0; const int n = (int) v.size();
    for (int i = 0; i < n; ++i) { const double ph = 2 * M_PI * f * i / sr, w = 0.5 - 0.5 * std::cos (2 * M_PI * i / n); c += w * v[(size_t) i] * std::cos (ph); s += w * v[(size_t) i] * std::sin (ph); }
    return 20 * std::log10 (2 * std::sqrt (c * c + s * s) / n * 2 + 1e-12);
}
static std::vector<double> run (double sr, int style, double f0, double amp)
{
    float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
    p[pAmount] = 0; p[pHeat] = 100; p[pHeatStyle] = (float) style;
    Dsp d; d.prepare (sr); d.setParams (p); std::vector<double> y; double o[sk::MaxOut];
    const int n = (int) (0.5 * sr);
    for (int i = 0; i < n; ++i) { const double x = amp * std::sin (2 * M_PI * f0 * i / sr); d.process (x, x, o); if (i >= n / 2) y.push_back (o[0]); }
    return y;
}
int main()
{
    const double f0 = 9700.0;
    // folded positions at 48 kHz of the 3rd..6th harmonic: 29100 -> 18900, 38800 -> 9200, 48500 -> 500, 58200 -> 10200; the 9th (87300) folds to 8700 at 96 kHz
    const double alias[] = { 18900.0, 9200.0, 500.0, 10200.0, 8700.0 };   // 8700: the 9th, folded at 96 kHz (a 2x oversampler would show it)
    for (int st = 0; st < 3; ++st)
        for (double amp : { 0.3, 0.7 })
        {
            const auto a = run (48000.0, st, f0, amp), b = run (192000.0, st, f0, amp);
            const double fund = level (a, f0, 48000.0);
            double worst48 = -200, worst192 = -200;
            for (double f : alias) { worst48 = std::max (worst48, level (a, f, 48000.0) - fund); worst192 = std::max (worst192, level (b, f, 192000.0) - level (b, f0, 192000.0)); }
            std::printf ("%-8s amp %.1f: folded harmonics at 48 kHz %+6.1f dB, same places at 192 kHz %+6.1f dB (under the fundamental)\n", kHeatNames[st], amp, worst48, worst192);
        }
}
