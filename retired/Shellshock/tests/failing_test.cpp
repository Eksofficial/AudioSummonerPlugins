// Shellshock 2.0 failing sources (Dwindling folded in): g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Shellshock/Source plugins/cantrips3/Shellshock/tests/failing_test.cpp
#include "ShellshockDsp.h"
#include <cstdio>
using namespace shk;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000;
struct R { std::vector<double> y; int lat; bool fin = true; double hf = 0; };
static R run (int effect, float stun)
{
    Dsp d; d.prepare (SR);
    std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    p[pEffect] = (float) effect; p[pStun] = stun; p[pMix] = 100; p[pCeiling] = 0;
    d.setParams (p.data());
    R r; r.lat = d.getLatencySamples(); double o[8];
    for (long i = 0; i < (long) (6 * SR); ++i)
    {
        const double x = 0.3 * std::sin (6.2831853 * 300.0 * i / SR) + 0.2 * std::sin (6.2831853 * 1700.0 * i / SR);
        d.process (x, x, o); r.y.push_back (o[0]); if (! std::isfinite (o[0])) r.fin = false;
    }
    return r;
}
static double rms (const std::vector<double>& y, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += y[i] * y[i]; return std::sqrt (s / (double) (b - a)); }
int main()
{
    const int lat0 = run (0, 0).lat;
    for (int e : { 5, 6 })
    {
        const R healthy = run (e, 0), dying = run (e, 55);
        CHECK (healthy.lat == lat0 && dying.lat == lat0, "latency differs: effect %d %d vs %d", e, healthy.lat, lat0);
        CHECK (healthy.fin && dying.fin, "NaN");
        // healthy: nearly the input (delayed); dying: very different (noise, dropouts, a dull tone)
        const double a = rms (healthy.y, (size_t) (3 * SR), (size_t) (5 * SR)), b = rms (dying.y, (size_t) (3 * SR), (size_t) (5 * SR));
        std::printf ("effect %d: healthy rms %.3f, failing rms %.3f, latency %d (world %d)\n", e, a, b, healthy.lat, lat0);
        CHECK (a > 0.15 && a < 0.5, "healthy level %.3f", a);
        double diff = 0; for (size_t i = (size_t) (3 * SR); i < (size_t) (5 * SR); ++i) diff += std::abs (dying.y[i] - healthy.y[i]);
        CHECK (diff / (2 * SR) > 0.03, "failing is not different from healthy (%.4f)", diff / (2 * SR));
    }
    std::printf (fails ? "%d FAILED\n" : "failing ok\n", fails);
    return fails ? 1 : 0;
}
