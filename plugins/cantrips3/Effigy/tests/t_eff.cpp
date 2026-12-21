// Effigy offline tests: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Effigy/Source plugins/cantrips3/Effigy/tests/t_eff.cpp
#include "EffigyDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>

static int fails = 0, checks = 0;
#define CHECK(c) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

using namespace efg;
static const double SR = 48000.0;

// a synthetic mouth: "t" (0.1 s), "fwoosh" (0.6 .. 1.1 s), "grr" at 110 Hz (1.5 .. 2.2 s), "b" (2.6 s)
static std::vector<float> mouth()
{
    std::vector<float> v ((size_t) (3.0 * SR), 0.0f);
    sk::Rng r; r.seed (9u);
    double ph = 0.0, lp = 0.0;
    for (size_t i = 0; i < v.size(); ++i)
    {
        const double t = (double) i / SR;
        double s = 0.0;
        if (t >= 0.1 && t < 0.13) s = r.bip() * 0.6 * std::exp (-(t - 0.1) / 0.006);
        if (t >= 0.6 && t < 1.1) { lp += (r.bip() - lp) * 0.35; s = lp * 0.5 * std::sin (3.14159 * (t - 0.6) / 0.5); }
        if (t >= 1.5 && t < 2.2) { ph += 110.0 / SR; if (ph >= 1) ph -= 1; s = (std::sin (6.28318 * ph) + 0.4 * std::sin (12.566 * ph)) * 0.25 * std::min (1.0, (t - 1.5) * 12.0) * std::min (1.0, (2.2 - t) * 12.0); }
        if (t >= 2.6 && t < 2.66) s = std::sin (6.28318 * 140.0 * (t - 2.6)) * 0.7 * std::exp (-(t - 2.6) / 0.015);
        v[i] = (float) s;
    }
    return v;
}
static std::vector<float> defaults()
{
    std::vector<float> p ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    return p;
}
static std::vector<float> tone (double hz, double secs, double amp = 0.5)
{
    std::vector<float> v ((size_t) (secs * SR));
    for (size_t i = 0; i < v.size(); ++i) v[i] = (float) (amp * std::sin (6.283185307 * hz * (double) i / SR));
    return v;
}
static double rms (const std::vector<float>& x, double a, double b)
{
    size_t i0 = (size_t) (a * SR), i1 = std::min (x.size(), (size_t) (b * SR));
    double e = 0; for (size_t i = i0; i < i1; ++i) e += (double) x[i] * x[i];
    return i1 > i0 ? std::sqrt (e / (double) (i1 - i0)) : 0.0;
}
static double peak (const std::vector<float>& x) { double p = 0; for (float v : x) p = std::max (p, (double) std::abs (v)); return p; }
static bool finite (const std::vector<float>& x) { for (float v : x) if (! std::isfinite (v)) return false; return true; }

int main()
{
    const auto m = mouth();
    const std::vector<std::vector<float>> none, mine { tone (220, 0.4), tone (2500, 0.3), tone (330, 2.0) };
    std::vector<float> L, R, L2, R2;

    // the mouth is read: two hits, air in the fwoosh, voice at 110 Hz in the grr
    {
        auto e = std::make_unique<Engine>(); e->prepare (SR); e->set (Settings::from (defaults().data()));
        double airF = 0, voiceF = 0, airG = 0, voiceG = 0, pitch = 0;
        for (size_t i = 0; i < m.size(); ++i)
        {
            double l, r; e->process (m[i], l, r);
            if (i == (size_t) (0.85 * SR)) { airF = e->get().air; voiceF = e->get().voice; }
            if (i == (size_t) (2.0 * SR)) { airG = e->get().air; voiceG = e->get().voice; pitch = e->get().pitch; }
        }
        std::printf ("hits %d  fwoosh air %.2f voice %.2f  grr air %.2f voice %.2f pitch %.0f\n", e->get().hitCount, airF, voiceF, airG, voiceG, pitch);
        CHECK (e->get().hitCount >= 3 && e->get().hitCount <= 5);
        CHECK (airF > 0.3 && airF > voiceF * 2);
        CHECK (voiceG > 0.3 && voiceG > airG * 2);
        CHECK (pitch > 100 && pitch < 122);
    }

    // every material and preset, with and without samples
    double worstPeak = 0, cpu = 0, audio = 0;
    for (size_t pr = 0; pr < presets().size(); ++pr)
        for (int smp = 0; smp < 2; ++smp)
        {
            auto p = defaults();
            for (auto& kv : presets()[pr].values) p[(size_t) kv.first] = kv.second;
            const auto t0 = std::chrono::steady_clock::now();
            CHECK (renderTake (m.data(), (int) m.size(), SR, p.data(), 3, smp ? mine : none, L, R));
            cpu += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); audio += (double) L.size() / SR;
            CHECK (finite (L) && finite (R));
            worstPeak = std::max ({ worstPeak, peak (L), peak (R) });
            const double db = 20.0 * std::log10 (rms (L, 0.05, 2.9) + 1e-9);
            if (smp == 0) std::printf ("%-16s rms %6.1f dB  peak %.2f  len %.2f s   t %.3f  fwoosh %.3f  grr %.3f  b %.3f\n", presets()[pr].name, db, peak (L), (double) L.size() / SR,
                                       rms (L, 0.1, 0.3), rms (L, 0.7, 1.0), rms (L, 1.6, 2.1), rms (L, 2.6, 2.8));
            CHECK (db > -45 && db < -6);
            CHECK (rms (L, 0.7, 1.0) > 0.003);    // the fwoosh is heard
            CHECK (rms (L, 1.6, 2.1) > 0.003);    // and the grr
            CHECK (rms (L, 0.0, 0.09) < 1.0e-4);  // silence before the first sound
        }
    CHECK (worstPeak <= 0.99);
    std::printf ("CPU %.1f %% of real time, worst peak %.3f\n", 100.0 * cpu / audio, worstPeak);

    // seeds repeat, and different seeds differ
    {
        auto p = defaults();
        for (int mat = 0; mat < kNumMaterials; ++mat)
        {
            p[pMaterial] = (float) mat;
            renderTake (m.data(), (int) m.size(), SR, p.data(), 5, mine, L, R);
            renderTake (m.data(), (int) m.size(), SR, p.data(), 5, mine, L2, R2);
            CHECK (L == L2 && R == R2);
            renderTake (m.data(), (int) m.size(), SR, p.data(), 6, mine, L2, R2);
            CHECK (L != L2);
        }
    }
    // the materials are different sounds
    {
        std::vector<float> first;
        auto p = defaults();
        for (int mat = 0; mat < kNumMaterials; ++mat)
        {
            p[pMaterial] = (float) mat;
            renderTake (m.data(), (int) m.size(), SR, p.data(), 5, none, L, R);
            CHECK (first.empty() || L != first);
            if (mat == 0) first = L;
        }
    }
    // Samples: ignored with none loaded, replace the material when loaded
    {
        auto p = defaults();
        p[pSamples] = 0;   renderTake (m.data(), (int) m.size(), SR, p.data(), 5, none, L, R);
        p[pSamples] = 100; renderTake (m.data(), (int) m.size(), SR, p.data(), 5, none, L2, R2);
        CHECK (L == L2);
        renderTake (m.data(), (int) m.size(), SR, p.data(), 5, mine, L2, R2);
        CHECK (L != L2);
        p[pMaterial] = matFire; renderTake (m.data(), (int) m.size(), SR, p.data(), 5, mine, L, R);
        p[pWeight] = 0; p[pMaterial] = matSteel; renderTake (m.data(), (int) m.size(), SR, p.data(), 5, mine, L, R);
        CHECK (rms (L, 1.6, 2.1) > 0.01);   // the voice runs grains of the longest sample
    }
    // the live engine: silence in is silence out; take playback; capture; memory swap
    {
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        auto p = defaults(); d->setParams (p.data());
        double out[8], worst = 0;
        for (int i = 0; i < (int) SR; ++i) { d->process (0, 0, out); worst = std::max (worst, std::abs (out[0]) + std::abs (out[1])); }
        CHECK (worst == 0.0);
        d->command (cmdArm);
        for (float v : m) d->process (v, v, out);
        for (int i = 0; i < (int) SR; ++i) d->process (0, 0, out);
        Dsp::View v; d->fillView (v);
        CHECK (v.hasTake && v.captures == 1);
        d->memMeta()[3] = 4800; d->memMeta()[4] = 0.5f; d->memMeta()[5] = 1;
        for (int i = 0; i < 4800; ++i) d->memAudio()[(size_t) (d->memSlotCap() + i)] = (float) std::sin (i * 0.1) * 0.5f;
        d->memorySwapped(); d->fillView (v);
        CHECK (v.sampleLen[0] == 4800);
        d->command (cmdPlay);
        double e = 0; for (int i = 0; i < (int) (2 * SR); ++i) { d->process (0, 0, out); e += out[0] * out[0]; }
        CHECK (e > 0.1);
    }
    // other rates, extremes and noise in
    for (double sr : { 44100.0, 96000.0 })
        for (int ext = 0; ext < 2; ++ext)
        {
            auto p = defaults();
            for (int i = 1; i < kNumParams; ++i) p[(size_t) i] = ext ? kParams[i].hi : kParams[i].lo;
            for (int mat = 0; mat < kNumMaterials; ++mat)
            {
                p[pMaterial] = (float) mat;
                std::vector<float> noise ((size_t) sr);
                sk::Rng r; r.seed (2u);
                for (size_t i = 0; i < noise.size(); ++i) noise[i] = (float) (r.bip() * ((i / 4000) % 2 ? 1.0 : 0.01));
                CHECK (renderTake (noise.data(), (int) noise.size(), sr, p.data(), 1, mine, L, R));
                CHECK (finite (L) && finite (R) && peak (L) <= 0.99 && peak (R) <= 0.99);
            }
        }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
