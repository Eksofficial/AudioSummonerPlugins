// Every Ouroboros preset builds a loop on five test sounds: it must finish, be finite, join without a jump at the wrap
// (the step from the last sample to the first against the typical step: under 12 times, the old presets reach 10), and no two presets may build the same loop.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Ouroboros/Source plugins/cantrips2/Ouroboros/tests/t_presets.cpp && ./a.out
// Synthetic sound only: it cannot say how a seam sounds on a real recording.
#include <memory>
#include <cstdio>
#include <cmath>
#include "OuroborosDsp.h"

static std::vector<float> make (int kind, double sr, double secs)
{
    const int n = (int) (secs * sr); std::vector<float> a ((size_t) n); sk::Rng r; r.seed (7);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr; double v = 0;
        if (kind == 0) v = 0.4 * std::sin (6.2831853 * 220.0 * t * (1.0 + 0.01 * std::sin (t * 3.0))) * (1.0 - 0.6 * t / secs);
        else if (kind == 1) v = r.bip() * 0.3;
        else if (kind == 2) { const double ph = std::fmod (t, 0.5); v = r.bip() * 0.6 * std::exp (-ph * 18.0) + 0.3 * std::sin (6.2831853 * 90.0 * ph) * std::exp (-ph * 10.0); }
        else if (kind == 3) v = 0.3 * std::sin (6.2831853 * 440.0 * t) + 0.2 * std::sin (6.2831853 * 660.0 * t + 1.0) + 0.05 * r.bip();
        else v = 0.5 * std::exp (-t * 3.0) * r.bip();
        a[(size_t) i] = (float) v;
    }
    return a;
}
int main()
{
    const double sr = 48000; int fails = 0;
    const auto& P = our::presets();
    std::vector<std::vector<double>> sig;   // a fingerprint per preset: rms of 20 slices of the noise loop
    for (size_t i = 0; i < P.size(); ++i)
    {
        float v[our::kNumParams]; for (int k = 0; k < our::kNumParams; ++k) v[k] = our::kParams[k].def;
        for (auto& kv : P[i].values) { v[kv.first] = kv.second; if (kv.second < our::kParams[kv.first].lo || kv.second > our::kParams[kv.first].hi) { printf ("FAIL %s: value out of range\n", P[i].name); ++fails; } }
        double worstJump = 0, worstMax = 0; bool bad = false; int Nlen = 0; std::vector<double> fp;
        for (int kind = 0; kind < 5; ++kind)
        {
            const double secs = kind == 2 ? 4.2 : 6.0; auto a = make (kind, sr, secs);
            our::LoopBuilder b; b.prepare ((int) (30 * sr));
            our::LoopBuilder::Spec sp; sp.end = v[our::pEnd] * 0.01; sp.start = v[our::pStart] * 0.01; sp.seam = v[our::pSeam] * 0.01; sp.match = v[our::pMatch] * 0.01; sp.smear = v[our::pSmear] * 0.01; sp.breathe = v[our::pBreathe] * 0.01; sp.ghost = v[our::pGhost] * 0.01;
            b.begin (a.data(), (int) a.size(), sr, sp); b.run();
            if (! b.good()) { printf ("FAIL %s: no loop on sound %d\n", P[i].name, kind); ++fails; bad = true; continue; }
            const int N = b.length(); double mx = 0, typ = 0;
            for (int k = 0; k < N; ++k) { if (! std::isfinite (b.out[(size_t) k])) bad = true; mx = std::max (mx, (double) std::abs (b.out[(size_t) k])); }
            for (int k = 1; k < N; ++k) typ += std::abs (b.out[(size_t) k] - b.out[(size_t) k - 1]); typ /= N - 1;
            worstJump = std::max (worstJump, std::abs (b.out[0] - b.out[(size_t) N - 1]) / std::max (1e-9, typ)); worstMax = std::max (worstMax, mx);
            if (kind == 3 || kind == 0) { Nlen += N; for (int s = 0; s < 20; ++s) { double e = 0; const int w = N / 20; for (int k = 0; k < w; ++k) { const double x = b.out[(size_t) (s * w + k)]; e += x * x; } fp.push_back (10 * std::log10 (e / w + 1e-12)); } fp.push_back (N / sr * 4); }
        }
        if (bad) { printf ("FAIL %s: NaN or no loop\n", P[i].name); ++fails; }
        if (worstJump > 12.0) { printf ("FAIL %s: wrap jump %.1f times the typical step\n", P[i].name, worstJump); ++fails; }
        if (worstMax > 1.5) { printf ("FAIL %s: loop peak %.2f\n", P[i].name, worstMax); ++fails; }
        printf ("%-22s ok  loops %.2f s total, wrap jump %.1fx, peak %.2f\n", P[i].name, Nlen / sr, worstJump, worstMax);
        sig.push_back (fp);
    }
    double minD = 1e9; size_t a = 0, b2 = 0;
    for (size_t i = 0; i < sig.size(); ++i) for (size_t j = i + 1; j < sig.size(); ++j)
    { double d = 0; for (size_t k = 0; k < sig[i].size() && k < sig[j].size(); ++k) d += std::pow (sig[i][k] - sig[j][k], 2.0); d = std::sqrt (d / sig[i].size()); if (d < minD) { minD = d; a = i; b2 = j; } }
    printf ("%zu presets, closest pair %.2f (%s / %s)\n", P.size(), minD, P[a].name, P[b2].name);
    if (minD < 0.05) { printf ("FAIL near-duplicate presets\n"); ++fails; }
    printf (fails ? "%d FAILED\n" : "all preset checks pass\n", fails);
    return fails ? 1 : 0;
}
