// Prism 2.11: the duck's internal sidechain (Duck Listens To, Duck Sensitivity).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Prism/Source plugins/console/Prism/tests/t_duck.cpp
#include "PrismDsp.h"
#include <cstdio>
using namespace prm;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0, PI2 = 6.283185307179586;
struct Rig { Dsp d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); } void set (int p, float x) { v[p] = x; d.setParams (v); } };
// the lowest duck gain (1 = no ducking, 0 = fully ducked) while a tone plays
static double lowestGain (int key, double freq, double sensDb, double amp)
{
    Rig r; r.set (pDuck, 100); r.set (pDuckKey, (float) key); r.set (pDuckSens, (float) sensDb); r.set (pFeedback, 40); r.set (pMix, 60);
    double out[8], in[8] = {}; double lo = 1.0; Dsp::View v;
    for (int i = 0; i < (int) (SR * 1.0); ++i) { const double x = amp * std::sin (PI2 * freq * i / SR); in[0] = in[1] = x; r.d.processMulti (in, 2, out); if (i % 64 == 0) { r.d.fillView (v); if (i > 4800) lo = std::min (lo, (double) v.duckGain); } }
    return lo;
}
int main()
{
    const double whole = lowestGain (0, 60, 0, 0.3), lows60 = lowestGain (1, 60, 0, 0.3), lows6k = lowestGain (1, 6000, 0, 0.3);
    const double hi6k = lowestGain (3, 6000, 0, 0.3), hi60 = lowestGain (3, 60, 0, 0.3), mid1k = lowestGain (2, 1000, 0, 0.3), mid60 = lowestGain (2, 60, 0, 0.3);
    std::printf ("     duck gain: whole(60 Hz) %.2f; lows: 60 Hz %.2f, 6 kHz %.2f; highs: 6 kHz %.2f, 60 Hz %.2f; middle: 1 kHz %.2f, 60 Hz %.2f\n", whole, lows60, lows6k, hi6k, hi60, mid1k, mid60);
    check (whole < 0.5, "Whole Sound ducks on a tone (as before)");
    check (lows60 < 0.5 && lows6k > 0.9, "Lows Only: a 60 Hz tone ducks, a 6 kHz tone does not");
    check (hi6k < 0.5 && hi60 > 0.9, "Highs Only: a 6 kHz tone ducks, a 60 Hz tone does not");
    check (mid1k < 0.5 && mid60 > 0.8, "Middle Only: 1 kHz ducks, 60 Hz mostly does not");
    const double quiet0 = lowestGain (0, 1000, 0, 0.01), quiet1 = lowestGain (0, 1000, 12, 0.01), loud0 = lowestGain (0, 1000, -12, 0.1), loud1 = lowestGain (0, 1000, 0, 0.1);
    std::printf ("     quiet tone: sens 0 dB %.2f, +12 dB %.2f; a tone 20 dB up: sens -12 dB %.2f, 0 dB %.2f\n", quiet0, quiet1, loud0, loud1);
    check (quiet1 < quiet0 - 0.1, "Sensitivity up: a quiet sound ducks more");
    check (loud0 > loud1 + 0.05, "Sensitivity down: a loud sound ducks less");
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all passed", fails);
    return fails ? 1 : 0;
}
