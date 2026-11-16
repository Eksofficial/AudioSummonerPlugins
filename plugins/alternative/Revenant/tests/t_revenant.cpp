// Revenant offline test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Revenant/Source plugins/alternative/Revenant/tests/t_revenant.cpp
#include "RevenantDsp.h"
#include <chrono>
#include <cstdio>
#include <random>
using namespace rev;
static const double SR = 48000.0;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

// a "voice": a vowel-ish buzz with an envelope, for each phrase
static void phrase (std::vector<float>& x, double at, double secs, double f0)
{
    for (int i = 0; i < (int) (secs * SR); ++i)
    {
        const double t = i / SR, env = std::min (1.0, t * 30.0) * std::min (1.0, (secs - t) * 20.0);
        double s = 0; for (int h = 1; h < 30; ++h) s += std::sin (sk::twoPi * f0 * h * t) * std::exp (-std::pow ((f0 * h - 700.0) / 500.0, 2) * 0.5) / h;
        const size_t k = (size_t) (at * SR) + (size_t) i; if (k < x.size()) x[k] += (float) (0.3 * env * s);
    }
}
static double rms (const std::vector<float>& x, double a, double b)
{
    double s = 0; int n = 0; for (int i = (int) (a * SR); i < (int) (b * SR) && i < (int) x.size(); ++i) { s += (double) x[(size_t) i] * x[(size_t) i]; ++n; }
    return n ? std::sqrt (s / n) : 0.0;
}

int main()
{
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
    v[pMode] = mLive; v[pLook] = 2; v[pSwell] = 1.6f; v[pSource] = 0.6f; v[pGap] = 40;
    Dsp d; d.prepare (SR); d.setParams (v);
    const int lat = d.getLatencySamples();
    const int N = (int) (SR * 14.0);
    std::vector<float> in ((size_t) N, 0.0f); phrase (in, 2.0, 0.9, 140.0); phrase (in, 7.0, 1.2, 110.0);
    std::vector<float> L ((size_t) N), R ((size_t) N);
    double out[8]; const auto t0 = std::chrono::steady_clock::now(); double worst = 0; bool bad = false;
    for (int i = 0; i < N; ++i)
    {
        const auto a = std::chrono::steady_clock::now();
        d.process (in[(size_t) i], in[(size_t) i], out);
        worst = std::max (worst, std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - a).count());
        if (! std::isfinite (out[0]) || std::abs (out[0]) > 8) bad = true;
        L[(size_t) i] = (float) out[0]; R[(size_t) i] = (float) out[1];
    }
    const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 14.0 * 100;
    std::printf ("latency %d samples (%.2f s), swell %d samples, CPU %.2f %%, worst single call %.0f us\n", lat, lat / SR, d.effectiveSwellSamples(), cpu, worst);
    // the voice comes out latency late; the swell fills the second before it (gap 40 ms)
    const double v1 = 2.0 + lat / SR;                                  // where phrase 1 now is
    const double swellRms = rms (L, v1 - 1.4, v1 - 0.1), before = rms (L, v1 - 2.0, v1 - 1.9), voiceRms = rms (L, v1 + 0.1, v1 + 0.6), gap = rms (L, v1 - 0.035, v1 - 0.005);
    std::printf ("before %.4f, swell %.4f, gap %.4f, voice %.4f\n", before, swellRms, gap, voiceRms);
    check (! bad, "no NaN or runaway");
    check (swellRms > 20.0 * std::max (before, 1.0e-5), "a swell appears before the phrase (and nothing before it)");
    check (gap < swellRms * 0.4, "the gap before the voice is quieter than the swell");
    check (voiceRms > 0.01, "the voice itself comes through, delayed by the latency");
    // the swell grows: late third louder than the first third
    const double s1 = rms (L, v1 - 1.5, v1 - 1.0), s3 = rms (L, v1 - 0.6, v1 - 0.1);
    std::printf ("swell first third %.4f, last third %.4f\n", s1, s3);
    check (s3 > s1 * 1.5, "the swell builds toward the phrase");
    check (worst < 1000.0, "no single call takes over a millisecond");
    check (cpu < 8.0, "CPU under 8% of a core");
    // second phrase got one too
    const double v2 = 7.0 + lat / SR;
    check (rms (L, v2 - 1.4, v2 - 0.1) > 20.0 * std::max (before, 1.0e-5), "the second phrase gets a swell");
    // Swell Only removes the voice
    v[pSolo] = 1; v[pMode] = mLive; Dsp e; e.prepare (SR); e.setParams (v); double solo = 0;
    for (int i = 0; i < N; ++i) { e.process (in[(size_t) i], in[(size_t) i], out); if (i > (int) ((2.0) * SR + lat) && i < (int) ((2.6) * SR + lat)) solo += out[0] * out[0]; }
    check (std::sqrt (solo / (0.6 * SR)) < voiceRms * 0.3, "Swell Only: the voice is gone");
    // every preset, every look-ahead: clean
    bool pbad = false;
    for (const auto& pr : presets())
    {
        float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def;
        for (const auto& c : pr.values) w[c.first] = c.second;
        w[pMode] = mLive;
        Dsp f; f.prepare (SR); f.setParams (w);
        for (int i = 0; i < N; ++i) { f.process (in[(size_t) i], in[(size_t) i], out); if (! std::isfinite (out[0]) || std::abs (out[0]) > 8 || std::abs (out[1]) > 8) pbad = true; }
    }
    check (! pbad, "every preset renders clean");
    for (int lk = 0; lk < 4; ++lk) { float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def; w[pMode] = mLive; w[pLook] = (float) lk; w[pSwell] = 3.5f; w[pSource] = 1.5f; Dsp f; f.prepare (SR); f.setParams (w); bool b = false; for (int i = 0; i < N; ++i) { f.process (in[(size_t) i], in[(size_t) i], out); if (! std::isfinite (out[0]) || std::abs (out[0]) > 8) b = true; } if (b) pbad = true; std::printf ("look %d: swell shortened to %.2f s\n", lk, f.effectiveSwellSamples() / SR); }
    check (! pbad, "every look-ahead holds the swell it was asked for, or shortens it, cleanly");
    // Render mode: arm, play a phrase, it is recorded; audition plays it back with its swell
    {
        float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def;     // Mode: Render
        Dsp r; r.prepare (SR); r.setParams (w);
        check (r.getLatencySamples() == 0, "Render mode adds no latency to the track");
        r.command (cmdArm);
        std::vector<float> got; int recorded = 0; double thru = 0;
        for (int i = 0; i < (int) (SR * 6.0); ++i)
        {
            const double x = in[(size_t) (i + (int) (SR * 1.6))];                    // the first phrase (starts 0.4 s in), then silence
            r.process (x, x, out); if (i > (int) (SR * 0.5) && i < (int) (SR * 1.2)) thru += out[0] * out[0];
            Dsp::View vw; r.fillView (vw); if (vw.captures > recorded) recorded = vw.captures;
        }
        Dsp::View vw; r.fillView (vw);
        std::printf ("captured %d, sound %.2f s\n", recorded, r.memMeta()[0] / SR);
        check (recorded == 1 && r.memMeta()[0] > SR * 0.5, "ARM INPUT records the played phrase");
        check (std::sqrt (thru / (0.7 * SR)) > 0.05, "the track passes through while recording");
        r.command (cmdPlay);
        double pre = 0, voice = 0; int n = 0;
        const int total = (int) (SR * 6.0); double mx = 0;
        for (int i = 0; i < total; ++i) { r.process (0.0, 0.0, out); mx = std::max (mx, std::abs (out[0])); }
        // audition output: find where the voice is (loudest region) and check a quieter swell precedes it
        Dsp r2; r2.prepare (SR); r2.setParams (w); r2.memAudio() = r.memAudio(); r2.memMeta() = r.memMeta(); r2.command (cmdPlay);
        std::vector<float> a; for (int i = 0; i < total; ++i) { r2.process (0.0, 0.0, out); a.push_back ((float) out[0]); }
        int firstSwell = -1, firstVoice = -1;
        for (int i = 0; i < total; ++i) { const double e = std::abs (a[(size_t) i]); if (firstSwell < 0 && e > 0.003) firstSwell = i; if (firstVoice < 0 && e > 0.08) firstVoice = i; }
        std::printf ("audition: swell starts %.2f s, voice at %.2f s, peak %.2f\n", firstSwell / SR, firstVoice / SR, mx);
        check (firstSwell >= 0 && firstSwell < (int) (1.5 * SR) && firstVoice > firstSwell + (int) (0.3 * SR), "the audition starts soon, a swell, then the voice");
        (void) pre; (void) voice; (void) n;
    }
    std::printf (fails ? "FAILED %d\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
