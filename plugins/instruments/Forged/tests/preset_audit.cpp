// Forged preset audit (offline, synthetic): renders every pad of every factory kit with its preset's master section.
// Reports per pad: loudest 400 ms (dB), sample peak, silence, NaN; per kit: mean and spread; near-duplicate pad pairs.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Forged/Source plugins/instruments/Forged/tests/preset_audit.cpp -o /tmp/forged_presets
#include "ForgedDsp.h"
#include "ForgedKits.h"
#include "ForgedRender.h"
#include <algorithm>
#include <cstdio>
#include <xmmintrin.h>
using namespace fgd;

int main (int argc, char** argv)
{
    _mm_setcsr (_mm_getcsr() | 0x8040);
    const int only = argc > 1 ? std::atoi (argv[1]) : -1;
    struct Rec { std::string name; double loud, pk; std::vector<double> f; };
    std::vector<std::vector<Rec>> all;
    for (int k = 0; k < kNumKits; ++k)
    {
        if (only >= 0 && k != only) continue;
        std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
        for (const auto& pv : presets()[(size_t) k].values) v[(size_t) pv.first] = pv.second;
        Engine e; e.prepare (48000.0); e.bank = kitBank (k);
        masterFromParams (v.data(), e.p); e.setFormat (0); e.update();
        std::printf ("== %d %s (vol %.3f)\n", k, kitName (k), (double) e.p.vol);
        std::vector<Rec> recs; double mn = 1e9, mx = -1e9, sum = 0;
        for (int pad = 0; pad < kPads; ++pad)
        {
            e.reset();
            auto a = renderPad (e, pad, 0.9, 11u + (unsigned) pad, 5.0);
            const size_t N = a.size() / kMaxCh, w = 19200; double best = 0, pk = 0; bool fin = true;
            for (size_t i = 0; i < N * kMaxCh; ++i) { if (! std::isfinite (a[i])) fin = false; pk = std::max (pk, (double) std::abs (a[i])); }
            for (size_t s0 = 0; s0 + w < N; s0 += 2400) { double s = 0; for (size_t i = s0; i < s0 + w; ++i) s += a[i * kMaxCh] * a[i * kMaxCh] + a[i * kMaxCh + 1] * a[i * kMaxCh + 1]; best = std::max (best, s / w); }
            const double L = 10 * std::log10 (best + 1e-15);
            Rec r; r.name = e.bank.pads[pad].name; r.loud = L; r.pk = pk;
            // features: loudness in 10 time slices of 0.5 s (dB) and a crude brightness (zero crossings)
            for (int c = 0; c < 10; ++c) { double s = 0; for (size_t i = (size_t) c * 24000; i < (size_t) (c + 1) * 24000 && i < N; ++i) s += a[i * kMaxCh] * a[i * kMaxCh]; r.f.push_back (10 * std::log10 (s / 24000 + 1e-12)); }
            size_t zc = 0; for (size_t i = 1; i < std::min<size_t> (N, 48000); ++i) zc += (a[i * kMaxCh] > 0) != (a[(i - 1) * kMaxCh] > 0); r.f.push_back (10 * std::log10 (zc + 1.0));
            std::printf ("  %-22s loud %6.1f dB peak %.3f %s%s\n", r.name.c_str(), L, pk, fin ? "" : "NONFINITE ", L < -70 ? "SILENT" : "");
            mn = std::min (mn, L); mx = std::max (mx, L); sum += L; recs.push_back (r);
        }
        std::printf ("  kit mean %.1f dB, spread %.1f dB (%.1f to %.1f)\n", sum / kPads, mx - mn, mn, mx);
        all.push_back (recs);
    }
    // near duplicates (within a kit and across kits)
    for (size_t a = 0; a < all.size(); ++a) for (size_t pa = 0; pa < all[a].size(); ++pa)
        for (size_t b = a; b < all.size(); ++b) for (size_t pb = (b == a ? pa + 1 : 0); pb < all[b].size(); ++pb)
        {
            const auto& x = all[a][pa]; const auto& y = all[b][pb]; double d = 0;
            for (size_t i = 0; i < x.f.size(); ++i) { const double t = x.f[i] - y.f[i]; d += t * t; }
            d = std::sqrt (d / (double) x.f.size());
            if (d < 1.0) std::printf ("near-duplicate: kit %zu '%s' / kit %zu '%s' (distance %.2f)\n", a, x.name.c_str(), b, y.name.c_str(), d);
        }
}
