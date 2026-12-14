// Warband: render every preset on a burst train, check for NaN and print a level/checksum per preset (offline, no JUCE)
#include "WarbandDsp.h"
#include <cstdio>
using namespace wb;
int main()
{
    const double sr = 48000; int bad = 0;
    for (int p = 0; p < kNumPresets; ++p)
    {
        WarbandDsp d; d.prepare (sr); d.regenerate (7);
        float pre[3] = {0,0,0}, post[3] = {0,0,0};
        d.setOutput (sk::OutMode::stereo, 0.3, 0.3); d.setTone (pre, post, 0.6, 6.0); d.setParams (kPresets[p].v);
        std::mt19937 r (3); std::uniform_real_distribution<double> u (-1, 1);
        double o[sk::MaxOut], sum = 0, pk = 0; bool nan = false;
        for (size_t i = 0; i < (size_t) (sr * 3); ++i)
        {
            const double t = i / sr, env = std::exp (-std::fmod (t, 0.5) * 18.0);
            const double x = 0.6 * env * u (r);
            d.process (x, x, o);
            for (int c = 0; c < 2; ++c) { if (! std::isfinite (o[c])) nan = true; sum += o[c] * (1 + 1e-3 * (i % 977)); pk = std::max (pk, std::abs (o[c])); }
        }
        if (nan) ++bad;
        std::printf ("%2d %-24s grit %3.0f pk %.4f sum %.6f%s\n", p, kPresets[p].name, kPresets[p].v[pGrit], pk, sum, nan ? " NAN" : "");
    }
    std::printf ("%d presets, %d with NaN\n", kNumPresets, bad);
    return bad != 0;
}
