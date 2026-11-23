// Dwindling offline test (synthetic signals only: this cannot say a real voice or engine sounds right).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Dwindling/Source plugins/cantrips3/Dwindling/tests/t_bro.cpp
#include "DwindlingDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <random>
using namespace bro;
static const double SR = 48000.0, PI = 3.14159265358979;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

struct Run { std::vector<float> L; Dsp::View v; bool bad = false; double cpu = 0; };
using Hook = std::function<void (Dsp&, int, float*)>;
static Run run (const std::vector<float>& in, const std::vector<std::pair<int, float>>& set, const Hook& hook = nullptr)
{
    float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
    for (auto& kv : set) p[kv.first] = kv.second;
    Dsp d; d.prepare (SR); d.setParams (p);
    Run r; r.L.resize (in.size()); double o[8];
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < in.size(); ++i)
    {
        if (hook && i % 480 == 0) { hook (d, (int) i, p); d.setParams (p); }
        d.process (in[i], in[i], o);
        if (! std::isfinite (o[0]) || std::abs (o[0]) > 4) r.bad = true;
        r.L[i] = (float) o[0];
    }
    r.cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (in.size() / SR) * 100.0;
    d.fillView (r.v);
    return r;
}
static std::vector<float> sine (double f, double a, double secs) { std::vector<float> x ((size_t) (secs * SR)); for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (a * std::sin (2 * PI * f * (double) i / SR)); return x; }
static double rms (const std::vector<float>& x, double a, double b) { double s = 0; int n = 0; for (int i = (int) (a * SR); i < (int) (b * SR) && i < (int) x.size(); ++i, ++n) s += (double) x[(size_t) i] * x[(size_t) i]; return std::sqrt (s / std::max (1, n)); }
static double db (double x) { return 20 * std::log10 (std::max (x, 1e-12)); }
static double tone (const std::vector<float>& x, double a, double n, double f)
{ double re = 0, im = 0, ws = 0; const int N = (int) (n * SR), A = (int) (a * SR); for (int i = 0; i < N; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * PI * i / N), p = 2 * PI * f * (A + i) / SR; re += w * x[(size_t) (A + i)] * std::cos (p); im -= w * x[(size_t) (A + i)] * std::sin (p); ws += w; } return 2 * std::hypot (re, im) / ws; }

int main()
{
    const auto s440 = sine (440, 0.3, 12.0);
    // 1. a healthy machine passes the sound untouched
    {
        const auto r = run (s440, { { pMode, 1 }, { pCeiling, 0 } });
        Dsp probe; probe.prepare (SR); const int lat = probe.getLatencySamples();
        double e = 0, s = 0; for (size_t i = 0; i + (size_t) lat < s440.size(); ++i) { const double d = r.L[i + (size_t) lat] - s440[i]; e += d * d; s += (double) s440[i] * s440[i]; }
        std::printf ("Machine, Health 100: difference to the delayed input %.1f dB (latency %d)\n", 10 * std::log10 (e / s + 1e-20), lat);
        check (10 * std::log10 (e / s + 1e-20) < -60.0, "a healthy machine is transparent");
    }
    // 2. a radio has its band even when healthy
    {
        const auto lo = sine (100, 0.3, 3.0), mid = sine (1000, 0.3, 3.0);
        const auto a = run (lo, { { pMode, 0 }, { pCeiling, 0 } }), b = run (mid, { { pMode, 0 }, { pCeiling, 0 } });
        std::printf ("Radio, Handheld, Health 100: 100 Hz %.1f dB, 1 kHz %.1f dB\n", db (rms (a.L, 1.0, 2.5)), db (rms (b.L, 1.0, 2.5)));
        check (db (rms (a.L, 1.0, 2.5)) < db (rms (b.L, 1.0, 2.5)) - 12.0, "a radio has no low end");
    }
    // 3. noise rises as health falls (silent input)
    {
        const std::vector<float> z ((size_t) (SR * 3), 0.0f);
        const auto a = run (z, { { pMode, 0 }, { pHealth, 100 } }), b = run (z, { { pMode, 0 }, { pHealth, 60 } }), c = run (z, { { pMode, 0 }, { pHealth, 20 } });
        std::printf ("Radio static, silent input: Health 100 %.1f dB, 60 %.1f dB, 20 %.1f dB\n", db (rms (a.L, 1, 2.5)), db (rms (b.L, 1, 2.5)), db (rms (c.L, 1, 2.5)));
        check (rms (a.L, 1, 2.5) < 1e-6 && rms (c.L, 1, 2.5) > rms (b.L, 1, 2.5) * 1.5 && rms (b.L, 1, 2.5) > 1e-4, "static rises as health falls and is absent when healthy");
    }
    // 4. dropouts: none when healthy, many when sick
    {
        auto dips = [&] (const Run& r) { int n = 0, run = 0; for (size_t i = (size_t) (2 * SR); i < r.L.size(); i += 48) { double e = 0; for (int k = 0; k < 48 && i + (size_t) k < r.L.size(); ++k) e = std::max (e, (double) std::abs (r.L[i + (size_t) k])); if (e < 0.08) { if (++run == 8) ++n; } else run = 0; } return n; };
        const auto a = run (s440, { { pMode, 1 }, { pHealth, 100 } }), b = run (s440, { { pMode, 1 }, { pHealth, 35 }, { pDrop, 100 }, { pGrit, 0 }, { pNoise, 0 }, { pSag, 0 } });
        std::printf ("Machine misfires: dips in 10 s: healthy %d, Health 35 %d\n", dips (a), dips (b));
        check (dips (a) == 0 && dips (b) >= 3, "misfires: none when healthy, several when sick");
    }
    // 5. sag: the pitch falls
    {
        const auto r = run (s440, { { pMode, 1 }, { pHealth, 10 }, { pSag, 100 }, { pFlat, 0 }, { pNoise, 0 }, { pDrop, 0 }, { pGrit, 0 }, { pDull, 0 } });
        double bf = 0, bm = 0; for (double f = 250; f <= 460; f += 5) { const double m = tone (r.L, 8.0, 0.5, f); if (m > bm) { bm = m; bf = f; } }
        std::printf ("Machine, Health 10, Sag 100: 440 Hz comes out at %.0f Hz\n", bf);
        check (bf < 400.0, "the machine loses speed (the pitch falls)");
    }
    // 6. a Course: a steady fade, then the flatline
    {
        const auto x = sine (440, 0.3, 14.0);
        const auto r = run (x, { { pMode, 1 }, { pCourse, 1 }, { pLength, 6 }, { pNoise, 0 }, { pDrop, 0 } }, [] (Dsp& d, int i, float*) { if (i == 480) d.command (cmdRun); });
        std::printf ("Steady Fade over 6 s: level 0-1 s %.1f dB, 4-5 s %.1f dB, 10-13 s %.1f dB; severity at the end %.2f\n", db (rms (r.L, 0.5, 1.0)), db (rms (r.L, 4.0, 5.0)), db (rms (r.L, 10.0, 13.0)), r.v.severity);
        check (r.v.ended && r.v.severity > 0.95, "the Course runs to the end and stays there");
        check (rms (r.L, 10.0, 13.0) < 1.0e-3, "the flatline: silence after the spin-down");
        check (rms (r.L, 0.5, 1.0) > 0.15, "and it began healthy");
    }
    // 7. Scar keeps damage; REPAIR lifts what is not scarred
    {
        auto go = [&] (float scar) { return run (s440, { { pMode, 1 }, { pScar, scar }, { pFlat, 0 } }, [] (Dsp& d, int i, float* p) { (void) d; p[pHealth] = (i >= (int) (2 * SR) && i < (int) (5 * SR)) ? 10.0f : 100.0f; }); };
        const auto a = go (100), b = go (0);
        std::printf ("after Health goes back to 100: severity %.2f with Scar 100, %.2f with Scar 0\n", a.v.severity, b.v.severity);
        check (a.v.severity > 0.7 && b.v.severity < 0.05, "Scar keeps the worst it got; without it the machine recovers");
        const auto c = run (s440, { { pMode, 1 }, { pCourse, 1 }, { pLength, 3 }, { pFlat, 0 } }, [] (Dsp& d, int i, float*) { if (i == 480) d.command (cmdRun); if (i == (int) (6 * SR)) d.command (cmdRepair); });
        check (c.v.severity < 0.05 && ! c.v.ended, "REPAIR makes it healthy again");
    }
    // 8. same seed same sound
    {
        const auto a = run (s440, { { pHealth, 30 } }), b = run (s440, { { pHealth, 30 } }), c = run (s440, { { pHealth, 30 }, { pSeed, 44 } });
        double dab = 0, dac = 0; for (size_t i = 0; i < a.L.size(); ++i) { dab += std::abs (a.L[i] - b.L[i]); dac += std::abs (a.L[i] - c.L[i]); }
        check (dab == 0.0 && dac > 1.0, "the same seed gives the same sound, another seed another");
    }
    // 9. every mode, device, course, extreme: finite, CPU
    {
        std::mt19937 g (4); std::normal_distribution<double> nd (0, 1);
        std::vector<float> voice (s440.size()); for (size_t i = 0; i < voice.size(); ++i) voice[i] = (float) (0.2 * nd (g) * (0.6 + 0.4 * std::sin (2 * PI * 3 * i / SR)));
        bool bad = false; double cpu = 0;
        for (int m = 0; m < 2; ++m) for (int d = 0; d < 4; ++d) for (int h = 0; h < 2; ++h)
        { const auto r = run (voice, { { pMode, (float) m }, { pDevice, (float) d }, { pHealth, h ? 5.f : 60.f }, { pNoise, 100 }, { pDrop, 100 }, { pGrit, 100 }, { pSag, 100 }, { pDull, 100 } }); bad = bad || r.bad; cpu = std::max (cpu, r.cpu); }
        for (int c = 1; c < 5; ++c) { const auto r = run (voice, { { pCourse, (float) c }, { pLength, 5 } }, [] (Dsp& d, int i, float*) { if (i == 0) d.command (cmdRun); }); bad = bad || r.bad; }
        std::printf ("all modes, devices, courses at the extremes: finite %d, worst CPU %.1f %%\n", (int) ! bad, cpu);
        check (! bad && cpu < 10.0, "finite and under 10 % of a core");
    }
    { bool bad = false; for (const auto& pr : presets()) { std::vector<std::pair<int, float>> s (pr.values.begin(), pr.values.end()); bad = bad || run (s440, s, [] (Dsp& d, int i, float*) { if (i == 0) d.command (cmdRun); }).bad; } check (! bad, "every preset renders clean"); }
    // 1.1.0: every noise type is finite, makes a noise of its own on silence at low health, and the machine and the radio both have it
    for (int mode = 0; mode < 2; ++mode)
        for (int t = 0; t <= 9; ++t)
        {
            float q[kNumParams]; for (int i = 0; i < kNumParams; ++i) q[i] = kParams[i].def;
            q[pMode] = (float) mode; q[pHealth] = 20.0f; q[pNoise] = 100.0f; q[pNoiseType] = (float) t; q[pDrop] = 0.0f; q[pFlat] = 0.0f;
            Dsp d; d.prepare (48000.0); d.setParams (q); double o[8], s2 = 0; bool fin = true; int n = 48000 * 2;
            for (int i = 0; i < n; ++i) { d.process (0.0, 0.0, o); if (! std::isfinite (o[0])) fin = false; if (i > 24000) s2 += o[0] * o[0]; }
            const double db = 10.0 * std::log10 (s2 / (n - 24000) + 1e-20);
            std::printf ("  noise type %d (%s) %s: %.1f dB\n", t, kNoiseNames[t], mode ? "machine" : "radio", db);
            if (! fin || (t > 0 && db < -90.0)) { std::printf ("FAIL noise type %d\n", t); ++fails; }
        }
    std::printf (fails ? "FAILED %d\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
