// Surround test for Leyline (plain C++, no JUCE): lyl::Multi.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips/Leyline/Source plugins/cantrips/Leyline/tests/t_multi.cpp -o t_multi && ./t_multi
// Stereo and mono are the bare engine bit for bit; in 6 and 8 channels one gain goes to every pair (the same signal at different
// levels on every channel comes out in the same proportions), a silent surround leaves the front pair exactly as the bare engine made it,
// the LFE is levelled with the rest, unused slots are 0, everything finite, and the CPU.
#include "LeylineDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>

using namespace lyl;
static int fails = 0, checks = 0;
static void check (bool ok, const char* what, int set) { ++checks; if (! ok) { ++fails; std::printf ("FAIL set %d: %s\n", set, what); } }

static unsigned rs = 99u;
static double rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (double) (rs & 0xFFFFFF) / 8388608.0 - 1.0; }

static_assert (Multi::kMonoAsStereo, "SkProcessor.h reads this flag on the Traits' Dsp (Multi): without it a mono track is silent on the right");

int main()
{
    const double sr = 48000.0; const int n = (int) (sr * 6.0);
    // a speech-like signal: noise bursts (syllables) with pauses, quiet
    std::vector<double> s ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double t = (double) i / sr, syl = std::fmax (0.0, std::sin (6.2831853 * 3.1 * t)), word = std::sin (6.2831853 * 0.35 * t) > -0.2 ? 1.0 : 0.02;
        s[(size_t) i] = 0.02 * syl * word * (0.6 * rnd() + 0.4 * std::sin (6.2831853 * 190.0 * t));
    }
    std::vector<std::vector<float>> sets;
    std::vector<float> d ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) d[(size_t) i] = kParams[i].def;
    sets.push_back (d);
    const auto& pr = presets();
    for (size_t i = 0; i < pr.size(); i += std::max<size_t> (1, pr.size() / 4)) sets.push_back (sk::presetValues (pr[i], kParams, kNumParams));

    for (size_t si = 0; si < sets.size(); ++si)
    {
        const float* v = sets[si].data(); const int set = (int) si;
        // stereo and mono against the bare engine
        for (int layout : { 1, 2 })
        {
            auto m = std::make_unique<Multi>(); auto e = std::make_unique<Dsp>();
            m->prepare (sr); m->setParams (v); m->reset(); e->prepare (sr); e->setParams (v); e->reset();
            bool same = true, zeros = true; double o[8], ev[8];
            for (int i = 0; i < n; ++i)
            {
                const double x[2] = { s[(size_t) i], 0.7 * s[(size_t) (n - 1 - i)] };
                m->processMulti (x, layout, o);
                e->process (x[0], layout >= 2 ? x[1] : x[0], ev);
                if (o[0] != ev[0]) same = false;
                if (layout >= 2 && o[1] != ev[1]) same = false;
                for (int k = layout >= 2 ? 2 : 1; k < 8; ++k) if (o[k] != 0.0) zeros = false;
            }
            check (same, layout == 1 ? "mono differs from the bare engine" : "stereo differs from the bare engine", set);
            check (zeros, "an unused slot is not 0", set);
        }
        for (int layout : { 6, 8 })
        {
            // (1) the same shape at a different level on every channel: the output keeps the proportions, so one gain went to every pair
            static const double lvl[8] = { 1.0, 0.8, 1.4, 0.6, 0.5, 0.45, 0.3, 0.35 };
            auto m = std::make_unique<Multi>(); m->prepare (sr); m->setParams (v); m->reset();
            double worst = 0.0, o[8], x[8]; bool fin = true, zeros = true; double peak = 0.0;
            for (int i = 0; i < n; ++i)
            {
                for (int k = 0; k < 8; ++k) x[k] = lvl[k] * s[(size_t) i];
                m->processMulti (x, layout, o);
                for (int k = 0; k < 8; ++k) { if (! std::isfinite (o[k])) fin = false; peak = std::max (peak, std::abs (o[k])); }
                for (int k = layout; k < 8; ++k) if (o[k] != 0.0) zeros = false;
                if (std::abs (o[0]) > 1.0e-4)
                    for (int k = 1; k < layout; ++k) worst = std::max (worst, std::abs (o[k] / o[0] - lvl[k] / lvl[0]));
            }
            check (fin, "a sample is not finite", set);
            check (zeros, "an unused slot is not 0", set);
            check (peak < 0.4, "test level too hot: the limiter may have acted", set);
            check (worst < 1.0e-9, "the pairs do not get one gain", set);
            // (2) silent C, surrounds: the front pair is the bare engine (nothing else is heard)
            auto m2 = std::make_unique<Multi>(); auto e = std::make_unique<Dsp>();
            m2->prepare (sr); m2->setParams (v); m2->reset(); e->prepare (sr); e->setParams (v); e->reset();
            bool same = true; double ev[8];
            for (int i = 0; i < n; ++i)
            {
                for (int k = 0; k < 8; ++k) x[k] = k < 2 || k == 3 ? s[(size_t) i] * (k == 1 ? 0.7 : 1.0) : 0.0;
                m2->processMulti (x, layout, o);
                e->process (x[0], x[1], ev);
                if (o[0] != ev[0] || o[1] != ev[1]) same = false;
            }
            check (same, "with C and the surrounds silent the front pair differs from the bare engine", set);
        }
        if (si == 0)
        {
            auto m = std::make_unique<Multi>(); m->prepare (sr); m->setParams (v); m->reset();
            double x[8], o[8]; const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; ++i) { for (int k = 0; k < 8; ++k) x[k] = (0.3 + 0.1 * k) * s[(size_t) i]; m->processMulti (x, 8, o); }
            std::printf ("Leyline: 7.1 uses %.1f %% of one core\n", 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 6.0);
        }
    }
    // the sides count 1.41 as on a BS.1770 meter: the same voice in the sides alone gets 1.5 dB less gain than in the front pair alone
    {
        double g[2] = {}; auto w24 = sets[0]; w24[pRange] = 24.0f; w24[pLevel] = -36.0f;
        for (int w = 0; w < 2; ++w)
        {
            auto m = std::make_unique<Multi>(); m->prepare (sr); m->setParams (w24.data()); m->reset(); double o[8], x[8];
            for (int i = 0; i < n; ++i) { for (double& q : x) q = 0.0; x[w ? 4 : 0] = x[w ? 5 : 1] = 4.0 * s[(size_t) i]; m->processMulti (x, 6, o); if (i == n / 4) g[w] = m->engine (0).lastGain; }
        }
        const double d = 20.0 * std::log10 (g[0] / g[1]);
        check (std::abs (d - 1.492) < 0.05, "the side speakers are not weighted 1.41", 0);
    }
    std::printf ("Leyline: %d checks, %s\n", checks, fails == 0 ? "all passed" : "FAILED");
    return fails == 0 ? 0 : 1;
}
