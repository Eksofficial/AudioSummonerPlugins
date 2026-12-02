// Masquerade 1.6.0 mood: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Masquerade/Source plugins/alternative/Masquerade/tests/t_emotion.cpp
// (synthetic voice only: it shows the mood moves the numbers the right way and that mood 0 is the old sound, not that a real voice sounds frightened)
#include "MasqueradeDsp.h"
#include <cstdio>
#include <random>
using namespace mum;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static const double SR = 48000.0;

// a voiced line: 110 Hz with a gentle melody, formant-ish, with gaps
static std::vector<float> voice (double secs)
{
    const int n = (int) (secs * SR); std::vector<float> x ((size_t) n); double ph = 0; std::mt19937 g (3); std::normal_distribution<double> nd (0, 1);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / SR, f0 = 110.0 * (1.0 + 0.06 * std::sin (2 * 3.14159265358979 * 0.7 * t));
        ph += 2 * 3.14159265358979 * f0 / SR;
        double s = 0; for (int h = 1; h < 30; ++h) s += std::sin (h * ph) / h * (0.3 + std::exp (-std::pow ((h * f0 - 700) / 250, 2)) + 0.5 * std::exp (-std::pow ((h * f0 - 1700) / 400, 2)));
        const double env = (std::fmod (t, 1.6) < 1.3) ? 1.0 : 0.0;
        x[(size_t) i] = (float) (0.15 * s * env + 0.002 * nd (g));
    }
    return x;
}
// the pitch contour of a signal: autocorrelation per 20 ms; returns the median Hz and the standard deviation in cents
static void contour (const std::vector<float>& x, double& med, double& sd)
{
    std::vector<double> f;
    for (size_t a = (size_t) (0.3 * SR); a + (size_t) (0.05 * SR) < x.size(); a += (size_t) (0.02 * SR))
    {
        double e = 0; for (int i = 0; i < 2400; ++i) e += (double) x[a + (size_t) i] * x[a + (size_t) i];
        if (e / 2400.0 < 1e-4) continue;
        int bl = 0; double bv = 0;
        for (int lag = (int) (SR / 400); lag < (int) (SR / 70); ++lag) { double c = 0; for (int i = 0; i < 1800; ++i) c += (double) x[a + (size_t) i] * x[a + (size_t) i + (size_t) lag]; if (c > bv) { bv = c; bl = lag; } }
        if (bl > 0) f.push_back (SR / bl);
    }
    if (f.empty()) { med = 0; sd = 0; return; }
    auto g = f; std::sort (g.begin(), g.end()); med = g[g.size() / 2];
    double m = 0, v = 0; for (double q : f) m += std::log2 (q / med); m /= (double) f.size(); for (double q : f) { const double d = 1200.0 * (std::log2 (q / med) - m); v += d * d; } sd = std::sqrt (v / (double) f.size());
}
static std::vector<float> take (const std::vector<float>& p, const std::vector<float>& in)
{ std::vector<std::vector<float>> i { in }, o; if (! renderTake (p.data(), 0, i, SR, o)) return {}; return o[0]; }

int main()
{
    const auto line = voice (7.0);
    auto P = defaults(); P[pEmotion] = 0;   // (the default mood intensity is above 0 now)
    // 1. Intensity 0: the old sound, whatever the axes say
    {
        auto q = P; q[pEmPanic] = 100; q[pEmInjured] = 100; q[pEmTired] = 100; q[pEmHostile] = 100;
        const float* a = P.data(); const float* b = q.data();
        const auto sa = takeSettings (a, 0), sb = takeSettings (b, 0);
        check (sa.pitchSt == sb.pitchSt && sa.rate == sb.rate && sa.breath == sb.breath && sb.tremorCents == 0.0f && sb.rough == 0.0f && isNeutral (sb) == isNeutral (sa), "Intensity 0: the settings are the old ones");
        const auto ra = take (P, line), rb = take (q, line);
        check (! ra.empty() && ra == rb, "Intensity 0: the render is bit for bit the old one");
    }
    // 2. the settings move the right way
    {
        auto mood = [&] (int axis, float v) { auto q = P; q[pEmotion] = 100; q[(size_t) axis] = v; return takeSettings (q.data(), 0); };
        const auto pan = mood (pEmPanic, 100), inj = mood (pEmInjured, 100), tir = mood (pEmTired, 100), hos = mood (pEmHostile, 100), calm = mood (pEmPanic, -100);
        std::printf ("Panicked: %+.1f st, rate %.2f, breath %.0f, tremor %.0f ct | Injured: %+.1f st, rate %.2f, breath %.0f, tremor %.0f, rough %.0f | Exhausted: rate %.2f, intonation %.0f | Hostile: %+.1f st, formant %.1f %% | Calm: rate %.2f\n",
                     pan.pitchSt, pan.rate, pan.breath, pan.tremorCents, inj.pitchSt, inj.rate, inj.breath, inj.tremorCents, inj.rough, tir.rate, tir.intonation, hos.pitchSt, hos.formantPct, calm.rate);
        check (pan.pitchSt > 1.5f && pan.rate > 1.1f && pan.breath > 15 && pan.tremorCents > 10, "Panicked: higher, faster, breathier, shaking");
        check (inj.rate < 0.95f && inj.breath > 25 && inj.tremorCents > 20 && inj.rough > 20, "Injured: slower, breathy, trembling, uneven");
        check (tir.rate < 0.85f && tir.intonation < 80.0f && tir.breath > 30, "Exhausted: slower, flatter, breathy");
        check (hos.pitchSt < -0.5f && hos.formantPct < -2.0f, "Hostile: lower, a bigger throat");
        check (calm.rate < 1.0f && calm.rate > 0.9f && calm.tremorCents == 0.0f, "Calm: a little slower, no tremor");
        auto h = P; h[pEmotion] = 100; h[pEmPanic] = 100; h[pEmInjured] = 100; h[pEmTired] = 100; h[pEmHostile] = 100; h[pPitch] = 10; h[pBreath] = 90; h[pRate] = 1.3f;
        const auto ex = takeSettings (h.data(), 0);
        check (ex.pitchSt <= 12.0f && ex.rate <= 1.4f && ex.rate >= 0.7f && ex.breath <= 100.0f && ex.tone >= -100.0f, "everything stays in its range at the extremes");
    }
    // 3. the sound follows: pitch up and a shake when panicked; slower when tired; a trembling pitch when injured
    {
        double m0, s0, m1, s1, m2, s2, m3, s3;
        const auto base = take (P, line);
        auto pn = P; pn[pEmotion] = 100; pn[pEmPanic] = 100; const auto panic = take (pn, line);
        auto ti = P; ti[pEmotion] = 100; ti[pEmTired] = 100; const auto tired = take (ti, line);
        auto ij = P; ij[pEmotion] = 100; ij[pEmInjured] = 100; const auto hurt = take (ij, line);
        contour (base, m0, s0); contour (panic, m1, s1); contour (tired, m2, s2); contour (hurt, m3, s3);
        std::printf ("voice: median pitch %.1f Hz (spread %.0f ct); panicked %.1f Hz (%.0f ct); exhausted %.1f Hz (%.0f ct), length %zu -> %zu; injured %.1f Hz (%.0f ct)\n", m0, s0, m1, s1, m2, s2, base.size(), tired.size(), m3, s3);
        check (! base.empty() && ! panic.empty() && ! tired.empty() && ! hurt.empty(), "all four render");
        check (m1 > m0 * 1.08, "Panicked raises the pitch of the voice");
        check (tired.size() > (size_t) ((double) base.size() * 1.12), "Exhausted slows it (a longer take)");
        check (s3 > s0 + 8.0, "Injured makes the pitch tremble and drift (a wider spread of the pitch)");
        bool fin = true; for (auto* v : { &panic, &tired, &hurt }) for (float f : *v) if (! std::isfinite (f)) fin = false;
        check (fin, "no NaN");
    }
    std::printf (fails ? "FAILED %d\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
