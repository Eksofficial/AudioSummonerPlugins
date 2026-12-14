// Forged kit levels: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Forged/Source tools/forged_kits_cal.cpp -o /tmp/fkc && /tmp/fkc > trims.json
// prints, per kit, the dB each pad needs to reach its target (the details on stderr); see tools/forged_kits.py
#include "ForgedDsp.h"
#include "ForgedKits.h"
#include "ForgedRender.h"
#include <cstdio>
#include <algorithm>
#include <xmmintrin.h>
using namespace fgd;
static double loud (Engine& e, int pad)
{
    double acc = 0;
    for (unsigned sd : { 11u, 222u, 3333u })
    {
        e.reset();
        auto a = renderPad (e, pad, 0.9, sd + (unsigned) pad, 5.0);
        const size_t N = a.size() / kMaxCh, w = 19200; double best = 0;
        for (size_t s0 = 0; s0 + w < N; s0 += 2400) { double s = 0; for (size_t i = s0; i < s0 + w; ++i) s += a[i * kMaxCh] * a[i * kMaxCh] + a[i * kMaxCh + 1] * a[i * kMaxCh + 1]; best = std::max (best, s / w); }
        acc += best;
    }
    return 10 * std::log10 (acc / 3 + 1e-15);
}
// the class of a pad: 0 swings only (quieter), 2 big (braam, trailer drum), 1 the rest
static int cls (const Pad& p)
{
    bool allSwing = true, big = false;
    for (int l = 0; l < p.n; ++l) { const auto& L = p.L[l]; allSwing &= L.type == tSwing || L.type == tRise; if (L.type == tBrass || (L.type == tStrike && L.mode == 6 && L.p[1] > 0.85f)) big = true; }
    return big ? 2 : allSwing ? 0 : 1;
}
int main (int argc, char** argv)
{
    _mm_setcsr (_mm_getcsr() | 0x8040);
    const double target[3] = { -36.5, -34.0, -32.5 };   // at Volume 5 (offline), as the factory pads sit
    const int only = argc > 1 ? std::atoi (argv[1]) : -1;
    std::printf ("{\n");
    for (int k = 0; k < kNumKits; ++k)
    {
        if (only >= 0 && k != only) continue;
        std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
        for (const auto& pv : presets()[(size_t) k].values) v[(size_t) pv.first] = pv.second;
        Engine e; e.prepare (48000.0); e.bank = kitBank (k);
        masterFromParams (v.data(), e.p); e.p.vol = 0.05; e.setFormat (0); e.update();
        std::fprintf (stderr, "== %s\n", kitName (k));
        std::printf ("  \"%s\": [", kitName (k));
        for (int pad = 0; pad < kPads; ++pad)
        {
            const double L = loud (e, pad); const int c = cls (e.bank.pads[pad]);
            const double t = std::clamp (target[c] - L, -12.0, 12.0);
            std::fprintf (stderr, "%-20s cls %d  %6.1f  trim %+5.1f\n", e.bank.pads[pad].name, c, L, t);
            std::printf ("%s%.1f", pad ? ", " : "", t);
        }
        std::printf ("]%s\n", k + 1 < kNumKits ? "," : "");
    }
    std::printf ("}\n");
}
