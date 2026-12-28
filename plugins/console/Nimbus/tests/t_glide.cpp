// Reverb Time, Shimmer Mod and Room Size changed under a tone: no click (plain C++, synthetic sounds only).
#include "../Source/NimbusDsp.h"
#include <cstdio>
#include <memory>
using namespace nmb;
int main()
{
    int fails = 0; const double sr = 48000;
    struct C { int k; float to; const char* what; double most; };
    // (a shrinking room bends the pitch up while it glides, so it is allowed more than the others; a jump measured 0.077)
    const C cases[] = { { pRevTime, 0.2f, "Reverb Time 8 to 0.2 s", 0.004 }, { pRevMod, 0.0f, "Shimmer Mod 40 to 0", 0.004 }, { pRevMod, 100.0f, "Shimmer Mod 40 to 100", 0.004 },
                        { pRevSize, 20.0f, "Room Size 100 to 20 %", 0.025 }, { pRevSize, 200.0f, "Room Size 100 to 200 %", 0.004 } };
    for (auto& c : cases)
    {
        std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
        p[pReverb] = 100; p[pRevTime] = 8; p[pMix] = 100;
        auto d = std::make_unique<Dsp>(); d->prepare (sr); d->setParams (p.data()); size_t n = 0; double y1 = 0, y2 = 0, step = 0;
        auto run = [&] (double s) { for (int i = 0; i < (int) (s * sr); ++i, ++n) { if (i % 256 == 0) d->setParams (p.data()); const double t = n / sr, x = 0.25 * (std::sin (6.283185307 * 220 * t) + 0.4 * std::sin (6.283185307 * 523 * t)); double o[8] = {}; d->process (x, x * 0.8, o); step = std::max (step, std::abs (o[0] - 2 * y1 + y2)); y2 = y1; y1 = o[0]; } };
        run (3); step = 0; run (1); const double steady = step; p[(size_t) c.k] = c.to; step = 0; run (2);
        const bool ok = step < c.most; if (! ok) ++fails;
        printf ("%s %s: largest step %.4f (steady %.4f)\n", ok ? "ok  " : "FAIL", c.what, step, steady);
    }
    printf (fails ? "%d FAILED\n" : "all ok\n", fails); return fails;
}
