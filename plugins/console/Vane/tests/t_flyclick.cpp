// 1.21.1: Fly Position jumps and FIRE again: no clicks. The 4th difference is a crude high-pass: a click puts energy there, a pitch sweep hardly does.
#include "VaneDsp.h"
#include <cstdio>
#include <vector>
#include <cmath>
#include <memory>
using namespace vne;
int main()
{
    int fails = 0;
    for (int mode = 0; mode < 4; ++mode)
    {
        std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
        v[pFly] = 1; v[pFlyAuto] = mode == 3 ? 1 : 0; v[pFlyTime] = 1;  v[pCut] = 18000; v[pFlyPos] = mode == 1 ? 50 : 20;
        auto d = std::make_unique<Dsp>(); d->prepare (48000); d->setTransport (120, 0, true); d->setParams (v.data());
        double out[8], p1 = 0, p2 = 0, p3 = 0, p4 = 0, step = 0, hf = 0; double prev = 0;
        for (long i = 0; i < 48000 * 3; ++i)
        {
            if (mode == 3 && i % 48000 == 100) d->command (1);
            if (mode == 2 && i % 512 == 0) { v[pFlyPos] = (i / 24000) % 2 ? 80 : 20; d->setParams (v.data()); }
            const double x = 0.3 * std::sin (6.283185307179586 * 220.0 * i / 48000.0);
            double in[8] = { x, 0.9 * x, 0.8 * x, 0, 0.6 * x, 0.5 * x }; d->processMulti (in, 6, out);
            const double y = out[0];
            const double d4 = y - 4 * p1 + 6 * p2 - 4 * p3 + p4;   // a crude high-pass: what a click puts above a few kHz
            if (i > 4800) { step = std::max (step, std::abs (y - prev)); hf = std::max (hf, std::abs (d4)); }
            p4 = p3; p3 = p2; p2 = p1; p1 = y; prev = y;
        }
        const bool ok = mode < 2 || hf < 5.0e-3; if (! ok) ++fails;
        std::printf ("%s %-28s largest step %.4f  largest 4th difference %.2e\n", ok ? "ok  " : "FAIL", mode == 0 ? "held at 20" : mode == 1 ? "held at 50 (closest)" : mode == 2 ? "jumps 20 <-> 80 every 0.5 s" : "Auto flights of 1 s", step, hf);
    }
    std::printf ("%d failed\n", fails);
    return fails;
}
