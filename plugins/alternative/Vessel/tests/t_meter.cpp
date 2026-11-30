// The output meter's data (Dsp::View peakL, peakR, limGr): peak after the limiter, falling 20 dB a second, and the limiter's gain reduction.
//   g++ -std=c++17 -O2 -Wall -Wextra -I Common/Source/SummonerKit -I plugins/alternative/Vessel/Source plugins/alternative/Vessel/tests/t_meter.cpp -o t_meter
#include "VesselDsp.h"
#include <cstdio>
#include <vector>
using namespace vsl;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)
static std::vector<float> params (std::initializer_list<std::pair<int, float>> kv = {})
{
    std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    p[(size_t) pAmount] = 0;
    for (auto& k : kv) p[(size_t) k.first] = k.second;
    return p;
}
int main()
{
    const double sr = 48000; double o[sk::MaxOut];
    // 1. a -6 dBFS sine reads 0.5 on both sides, no gain reduction
    { Dsp d; d.prepare (sr); const auto p = params(); d.setParams (p.data());
      for (int i = 0; i < (int) sr; ++i) { const double x = 0.5 * std::sin (2 * M_PI * 1000.0 * i / sr); d.process (x, x, o); }
      Dsp::View v; d.fillView (v);
      printf ("1. -6 dBFS sine: peakL %.4f peakR %.4f limGr %.3f dB\n", v.peakL, v.peakR, v.limGr);
      CHECK (v.peakL > 0.495f && v.peakL < 0.505f && v.peakR > 0.495f && v.peakR < 0.505f, "sine peak %.4f / %.4f, expected 0.5", v.peakL, v.peakR);
      CHECK (v.limGr < 0.01f, "gain reduction %.3f dB with a signal under the ceiling", v.limGr); }
    // 2. a sine at 2.0 against a -6 dB ceiling: the limiter works (> 3 dB), the peak stays under the ceiling
    { Dsp d; d.prepare (sr); const auto p = params ({ { pCeiling, -6 } }); d.setParams (p.data());
      double worstGr = 0;
      for (int i = 0; i < (int) sr; ++i) { const double x = 2.0 * std::sin (2 * M_PI * 1000.0 * i / sr); d.process (x, x, o); if (i % 480 == 0) { Dsp::View v; d.fillView (v); worstGr = std::max (worstGr, (double) v.limGr); } }
      Dsp::View v; d.fillView (v); const double ceil = std::pow (10.0, -6.0 / 20.0);
      printf ("2. 2.0 sine at -6 dB ceiling: peakL %.4f (ceiling %.4f), gain reduction up to %.2f dB\n", v.peakL, ceil, worstGr);
      CHECK (v.peakL <= ceil + 1e-6, "peak %.4f above the ceiling %.4f", v.peakL, ceil);
      CHECK (worstGr > 3.0, "gain reduction only %.2f dB", worstGr); }
    // 3. after the signal stops the peak falls about 20 dB a second
    { Dsp d; d.prepare (sr); const auto p = params(); d.setParams (p.data());
      for (int i = 0; i < (int) (0.5 * sr); ++i) { const double x = 0.5 * std::sin (2 * M_PI * 1000.0 * i / sr); d.process (x, x, o); }
      for (int i = 0; i < (int) sr; ++i) d.process (0.0, 0.0, o);
      Dsp::View v; d.fillView (v);
      const double db = 20 * std::log10 (v.peakL / 0.5);
      printf ("3. one second of silence after -6 dBFS: peak fell %.1f dB (expected about -20)\n", db);
      CHECK (db < -17.0 && db > -23.0, "fall %.1f dB in 1 s", db); }
    // 4. silence is zero after a few seconds, and a reset clears the meter
    { Dsp d; d.prepare (sr); const auto p = params(); d.setParams (p.data());
      for (int i = 0; i < (int) (0.2 * sr); ++i) { const double x = 0.5 * std::sin (2 * M_PI * 1000.0 * i / sr); d.process (x, x, o); }
      d.reset(); Dsp::View v; d.fillView (v);
      CHECK (v.peakL == 0.0f && v.peakR == 0.0f && v.limGr == 0.0f, "meter not cleared by reset (%.4f %.4f %.3f)", v.peakL, v.peakR, v.limGr); }
    printf (fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
