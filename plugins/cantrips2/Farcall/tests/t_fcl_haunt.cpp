// Farcall with Haunt folded in: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Farcall/Source plugins/cantrips2/Farcall/tests/t_fcl_haunt.cpp
#include <cstdio>
#include <cmath>
#include <vector>
#include "FarcallDsp.h"
static const double sr = 48000;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)
static double tailEnergy (std::vector<float> p, bool& bad, double& peak)
{
    fcl::Dsp d; d.prepare (sr); d.setOutput (sk::OutMode::stereo, 0); d.setParams (p.data());
    double e = 0, b[8]; peak = 0;
    for (int i = 0; i < (int) (6 * sr); ++i)
    {
        const double x = i < 4800 ? 0.4 * std::sin (6.2831853 * 300.0 * i / sr) : 0.0;   // a 0.1 s burst, then silence
        d.process (x, x, b);
        if (! std::isfinite (b[0]) || ! std::isfinite (b[1])) bad = true;
        peak = std::max (peak, std::max (std::abs (b[0]), std::abs (b[1])));
        if (i > (int) (2 * sr)) e += b[0] * b[0] + b[1] * b[1];
    }
    return e;
}
int main()
{
    std::vector<float> p ((size_t) fcl::kNumParams);
    for (int i = 0; i < fcl::kNumParams; ++i) p[(size_t) i] = fcl::kParams[i].def;
    p[fcl::pDistance] = 10; p[fcl::pRoom] = 0; p[fcl::pMotion] = 0;
    bool bad = false; double pk0, pk;
    const double off = tailEnergy (p, bad, pk0);
    for (int h = 1; h <= 6; ++h)
    {
        auto q = p; q[fcl::pHaunt] = (float) h; q[fcl::pHWeather] = h == 6 ? 50.0f : 0.0f;
        const double on = tailEnergy (q, bad, pk);
        printf ("haunt place %d: tail energy %.4g (off %.4g), peak %.2f\n", h, on, off, pk);
        CHECK (on > off * 3.0 + 1e-6, "place %d adds no haunted tail", h);
        CHECK (pk < 1.2, "place %d too loud", h);
    }
    CHECK (! bad, "non-finite output");
    printf (fails ? "%d FAILURES\n" : "all ok\n", fails);
    return fails != 0;
}
