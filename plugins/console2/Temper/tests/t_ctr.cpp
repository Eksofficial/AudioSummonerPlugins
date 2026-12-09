// Temper: stream 1 sits in the middle by default (stereo Pan 0, surround angle 0), and a stored angle is kept.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console2/Temper/Source plugins/console2/Temper/tests/t_ctr.cpp
#include "TemperDsp.h"
#include <cstdio>
#include <random>
using namespace tpr;
static int fails = 0;
static void check (bool ok, const char* w, double a = 0) { std::printf ("%s %s (%.3g)\n", ok ? "ok  " : "FAIL", w, a); if (! ok) ++fails; }
static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
// energy of the output channels for a centred mono noise, the stream (or all) soloed
static void run (std::vector<float> p, int slots, double* e)
{
    Dsp d; d.prepare (48000.0); d.setParams (p.data()); std::mt19937 g (3); std::normal_distribution<double> nd (0, 0.2); double in[8] = {}, o[8];
    for (int c = 0; c < 8; ++c) e[c] = 0;
    for (int i = 0; i < 48000 * 3; ++i) { in[0] = in[1] = nd (g); d.processMulti (in, slots, o); if (i > 48000) for (int c = 0; c < 8; ++c) e[c] += o[c] * o[c]; }
}
int main()
{
    check (kParams[pAngle0].def == 0.0f, "the default angle of stream 1 is 0");
    for (int m = 0; m < kNumModes; ++m)
    {
        auto p = defaults(); p[pMode] = (float) m; p[streamParam (0, fSolo)] = 1; double e[8];
        run (p, 2, e); const double s = 10.0 * std::log10 ((e[1] + 1e-20) / (e[0] + 1e-20)); char w[96]; std::snprintf (w, sizeof w, "mode %d, stereo, stream 1 alone: left and right within 0.5 dB", m); check (std::abs (s) < 0.5, w, s);
        run (p, 8, e); const double L = e[0] + e[4] + e[6], R = e[1] + e[5] + e[7], t = 10.0 * std::log10 ((R + 1e-20) / (L + 1e-20));
        std::snprintf (w, sizeof w, "mode %d, 7.1, stream 1 alone: left and right within 0.5 dB", m); check (std::abs (t) < 0.5, w, t);
    }
    { auto p = defaults(); p[pMode] = mTransient; p[streamParam (0, fSolo)] = 1; p[pAngle0] = -70.0f; double e[8]; run (p, 8, e);
      check (10.0 * std::log10 ((e[0] + e[4] + e[6] + 1e-20) / (e[1] + e[5] + e[7] + 1e-20)) > 3.0, "a stored angle of -70 is kept: the stream is on the left"); }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all passed", fails); return fails ? 1 : 0;
}
