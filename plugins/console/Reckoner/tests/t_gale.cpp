// Reckoner Gale (1.5.0): g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Reckoner/Source plugins/console/Reckoner/tests/t_gale.cpp
#include "ReckonerDsp.h"
#include <cstdio>
using namespace rkn;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000;
static double sineGain (const float* p, double hz, double amp)
{
    Dsp d; d.prepare (SR); d.setParams (p);
    double sumIn = 0, sumOut = 0; double o[2];
    const long n = (long) (3.0 * SR);
    for (long i = 0; i < n; ++i)
    {
        const double x = amp * std::sin (6.283185307179586 * hz * (double) i / SR);
        d.process (x, x, o);
        if (i > (long) (2.0 * SR)) { sumIn += x * x; sumOut += o[0] * o[0]; }
    }
    return 10.0 * std::log10 (sumOut / sumIn);
}
int main()
{
    std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    p[pCompOn] = 0; p[pCeiling] = 0;
    // off: flat
    CHECK (std::abs (sineGain (p.data(), 3500, 0.5)) < 0.3, "off: 3.5 kHz should pass at 0 dB");
    // Gale 100: node 3 (3.5 kHz bell) 0 dB when calm, +6 dB when loud
    p[pGale] = 100; p[pF (3)] = 3500; p[pG (3)] = 0; p[pGaleG0 + 3] = 6; p[pCalmAt] = -42; p[pGaleAt] = -16; p[pGust] = 0.1f;
    const double calm = sineGain (p.data(), 3500, 0.003), loud = sineGain (p.data(), 3500, 0.5), mid = sineGain (p.data(), 3500, 0.04);
    std::printf ("Gale: 3.5 kHz at -50 dB in: %+.2f dB, at -28 dB: %+.2f dB, at -6 dB: %+.2f dB\n", calm, mid, loud);
    CHECK (std::abs (calm) < 0.4, "calm: %.2f", calm);
    CHECK (loud > 4.5 && loud < 7.0, "loud: %.2f", loud);
    CHECK (mid > calm + 1.0 && mid < loud - 0.5, "mid morph: %.2f", mid);
    // other frequencies stay put
    CHECK (std::abs (sineGain (p.data(), 200, 0.5)) < 0.5, "200 Hz moved");
    // 1.16.0 View: the morph and the level that drive the Gale window
    {
        auto run = [&] (double amp, double& lv)
        {
            Dsp d; d.prepare (SR); d.setParams (p.data()); double o[2];
            for (long i = 0; i < (long) (3.0 * SR); ++i) { const double x = amp * std::sin (6.283185307179586 * 1000.0 * (double) i / SR); d.process (x, x, o); }
            Dsp::View v; d.fillView (v); lv = v.galeLevelDb; return (double) v.galeMorph;
        };
        double lq, ll; const double mq = run (0.003, lq), ml = run (0.5, ll);
        std::printf ("view: quiet morph %.2f at %.1f dB, loud morph %.2f at %.1f dB\n", mq, lq, ml, ll);
        CHECK (mq < 0.05 && ml > 0.95, "view morph %.2f / %.2f", mq, ml);
        CHECK (lq < -45.0 && ll > -10.0 && ll < 0.0, "view level %.1f / %.1f", lq, ll);
        p[pGale] = 0; double l0; CHECK (run (0.5, l0) == 0.0, "gale off: morph stays 0");
    }
    std::printf (fails ? "%d FAILED\n" : "gale ok\n", fails);
    return fails ? 1 : 0;
}
