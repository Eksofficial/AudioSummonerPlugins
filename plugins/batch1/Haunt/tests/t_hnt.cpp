// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch1/Haunt/Source plugins/batch1/Haunt/tests/t_hnt.cpp
// Every preset renders a voice-like input: finite, bounded, audible, repeatable.
#include <cstdio>
#include <cmath>
#include <vector>
#include <chrono>
#include "HauntDsp.h"
static const double sr = 48000;
static double run (const std::vector<float>& p, bool& bad, double& rms, double& ms)
{
    hnt::Dsp d; d.prepare (sr); d.regenerate (1u); d.setOutput (sk::OutMode::stereo, 0); d.setParams (p.data());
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
    for (auto& pr : hnt::presets())
    {
        std::vector<float> p ((size_t) hnt::kNumParams);
        for (int i = 0; i < hnt::kNumParams; ++i) p[(size_t) i] = hnt::kParams[i].def;
        for (auto& v : pr.values) p[(size_t) v.first] = v.second;
        bool bad = false, bad2 = false; double r1, r2, ms, ms2;
        const double a = run (p, bad, r1, ms), b = run (p, bad2, r2, ms2);
        const bool ok = ! bad && a < 1.2 && r1 > 1e-4 && r1 == r2;
        if (! ok) ++fails;
        printf ("%s %-20s peak %.2f rms %.3f cpu %.1f%% repeat %s\n", ok ? "ok  " : "FAIL", pr.name, a, r1, 100.0 * ms / 6000.0, r1 == r2 ? "yes" : "NO");
    }
    {   // the weather bed: with no input it makes sound; with Weather at 0 it is exactly as before
        std::vector<float> p ((size_t) hnt::kNumParams);
        for (int i = 0; i < hnt::kNumParams; ++i) p[(size_t) i] = hnt::kParams[i].def;
        p[hnt::pWeather] = 0; p[hnt::pPresence] = 0; p[hnt::pWhispers] = 0; p[hnt::pEchoes] = 0;
        hnt::Dsp a; a.prepare (sr); a.regenerate (1u); a.setOutput (sk::OutMode::stereo, 0); a.setParams (p.data());
        auto q = p; q[hnt::pWeather] = 100; q[hnt::pWeatherRain] = 70;
        hnt::Dsp b; b.prepare (sr); b.regenerate (1u); b.setOutput (sk::OutMode::stereo, 0); b.setParams (q.data());
        double ea = 0, eb = 0, o[8]; bool bad = false;
        for (int i = 0; i < 4 * (int) sr; ++i)
        {
            a.process (0, 0, o); ea += o[0] * o[0] + o[1] * o[1];
            b.process (0, 0, o); eb += o[0] * o[0] + o[1] * o[1]; if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) bad = true;
        }
        printf ("weather: silent input energy off %.3g, on %.3g\n", ea, eb);
        if (bad || ea > 1e-9 || eb < 1e-4) { printf ("FAIL weather bed\n"); ++fails; }
    }
    printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
