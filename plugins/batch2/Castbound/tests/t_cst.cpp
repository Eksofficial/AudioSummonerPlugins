// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Castbound/Source plugins/batch2/Castbound/tests/t_cst.cpp
// Every preset renders a voice-like input: finite, bounded, audible, repeatable.
#include <cstdio>
#include <cmath>
#include <vector>
#include <chrono>
#include "CastboundDsp.h"
static const double sr = 48000;
static double run (const std::vector<float>& p, bool& bad, double& rms, double& ms)
{
    cbd::Dsp d; d.prepare (sr); d.regenerate (1u); d.setOutput (sk::OutMode::stereo, 0); d.setParams (p.data()); d.command (cbd::cmdCast);
    double pk = 0, ss = 0, o[8]; const int n = 6 * (int) sr;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr, env = std::fmod (t, 1.5) < 0.8 ? 1.0 : 0.0;
        const double x = 0.3 * env * (std::sin (6.2831853 * 180 * t) + 0.5 * std::sin (6.2831853 * 360 * t));
        d.process (x, x, o);
        for (int c = 0; c < 2; ++c) { if (! std::isfinite (o[c])) bad = true; pk = std::max (pk, std::abs (o[c])); ss += o[c] * o[c]; }
    }
    ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    rms = std::sqrt (ss / n); return pk;
}
int main()
{
    int fails = 0;
    for (auto& pr : cbd::presets())
    {
        std::vector<float> p ((size_t) cbd::kNumParams);
        for (int i = 0; i < cbd::kNumParams; ++i) p[(size_t) i] = cbd::kParams[i].def;
        for (auto& v : pr.values) p[(size_t) v.first] = v.second;
        bool bad = false, bad2 = false; double r1, r2, ms, ms2;
        const double a = run (p, bad, r1, ms), b = run (p, bad2, r2, ms2);
        const bool ok = ! bad && a < 1.2 && r1 > 1e-4 && r1 == r2;
        if (! ok) ++fails;
        printf ("%s %-20s peak %.2f rms %.3f cpu %.1f%% repeat %s\n", ok ? "ok  " : "FAIL", pr.name, a, r1, 100.0 * ms / 6000.0, r1 == r2 ? "yes" : "NO");
    }
    printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
