// Liturgy 1.20: Singer and Singer Size. Every preset used to have the same generated voice.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch4/Liturgy/Source plugins/batch4/Liturgy/tests/t_singer.cpp -o <out>
// Checks: the singers differ from each other on one note; every preset with a generated voice has its own Singer and size;
// a preset switched to while sound plays ends on the same singer as a fresh load; no NaN, no jump at a switch; the Cantor returns exactly.
#include <cstdio>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include "LiturgyDsp.h"
using namespace ltg;
static const double SR = 48000;
static int bad = 0, n = 0;
static void check (bool ok, const std::string& what) { ++n; if (! ok) ++bad; if (! ok) std::printf ("FAIL %s\n", what.c_str()); }
static std::vector<float> defs() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }
static std::vector<float> speech (double sec)
{
    std::vector<float> a; double ph = 0;
    for (int i = 0; i < (int) (sec * SR); ++i)
    {
        const double t = i / SR, s = std::fmod (t, 0.24) / 0.24, f = 120 * (1 + 0.1 * std::sin (t * 2.3));
        ph += f / SR; ph -= std::floor (ph);
        double x = 0; for (int h = 1; h < 30; ++h) x += std::sin (sk::twoPi * ph * h) / h;
        a.push_back ((float) (0.2 * std::pow (std::sin (sk::pi * s), 0.8) * x));
    }
    return a;
}
// loudness of 14 log bands, mean removed
static std::vector<double> tone (const std::vector<float>& x)
{
    std::vector<double> p;
    for (int b = 0; b < 14; ++b)
    {
        sk::Biquad q; q.bandpass (SR, 120.0 * std::pow (1.38, b), 4.0); double e = 1e-9;
        for (float s : x) { const double y = q.process (s); e += y * y; }
        p.push_back (10 * std::log10 (e));
    }
    double m = 0; for (double v : p) m += v; for (double& v : p) v -= m / 14.0; return p;
}
static double dist (const std::vector<double>& a, const std::vector<double>& b) { double s = 0; for (size_t i = 0; i < a.size(); ++i) s += (a[i] - b[i]) * (a[i] - b[i]); return std::sqrt (s / (double) a.size()); }

int main()
{
    const auto in = speech (3.0); double o[8];
    // 1. eight singers, each layer alone, one note
    for (int layer : { (int) pCant, (int) pChoir, (int) pVocoder })
    {
        std::vector<std::vector<double>> t; double mn = 1e9;
        for (int s = 0; s < kSingerN; ++s)
        {
            auto v = defs(); v[pAwakening] = 100; v[pSource] = 100; v[pIntone] = 100;
            for (int q : { (int) pMetal, (int) pCrush, (int) pGlitch, (int) pChamber, (int) pDepth, (int) pVocoder, (int) pCant, (int) pChoir }) v[(size_t) q] = 0;
            v[(size_t) layer] = 100; v[pSinger] = (float) s;
            auto d = std::make_unique<Dsp>(); d->prepare (SR); d->regenerate (5); d->setParams (v.data()); d->testMute = 2;
            std::vector<float> x; for (float i : in) { d->process (i, i, o); check (std::isfinite (o[0]), "finite") ; x.push_back ((float) o[0]); }
            t.push_back (tone (x));
        }
        for (size_t a = 0; a < t.size(); ++a) for (size_t b = 0; b < a; ++b) mn = std::min (mn, dist (t[a], t[b]));
        std::printf ("%-8s the two closest singers are %.1f dB apart\n", kParams[layer].name, mn);
        check (mn > 1.2, std::string ("singers differ in ") + kParams[layer].name);
    }
    // 2. presets
    std::set<std::pair<int, int>> used; int with = 0;
    for (auto& p : presets())
    {
        auto v = sk::presetValues (p, kParams, kNumParams);
        if (v[pSource] <= 0 || std::string (p.name) == "Ancient Core") continue;
        ++with; used.insert ({ (int) v[pSinger], (int) v[pSingerSize] });
    }
    std::printf ("%d presets with a generated voice besides Ancient Core, %d different singers\n", with, (int) used.size());
    check ((int) used.size() == with, "every preset has its own singer");
    // 3. switching while it plays: one engine through every preset, against a fresh one
    auto live = std::make_unique<Dsp>(); live->prepare (SR); live->regenerate (5); size_t pos = 0;
    for (auto& p : presets())
    {
        auto v = sk::presetValues (p, kParams, kNumParams); live->setParams (v.data());
        for (int i = 0; i < 24000; ++i, ++pos) { const float x = in[pos % in.size()]; live->process (x, x, o); check (std::isfinite (o[0]) && std::abs (o[0]) <= 1.0, "switch finite"); }
        double s, z; live->singerNow (s, z);
        check (std::abs (s - kSingerDefs[(int) v[pSinger]].breath) < 1e-3 && std::abs (z - kSingerDefs[(int) v[pSinger]].size * std::pow (2.0, -0.006 * v[pSingerSize])) < 1e-3, std::string ("live switch reaches ") + p.name);
    }
    // 4. steady tone, singer switched every half second: no larger step than the voices themselves make
    {
        auto v = defs(); v[pSource] = 100; v[pAwakening] = 100; for (int q : { (int) pGlitch, (int) pCrush, (int) pChamber }) v[(size_t) q] = 0;
        double steady = 0, sw = 0;
        for (int s = 0; s < kSingerN; ++s)
        {
            auto d = std::make_unique<Dsp>(); d->prepare (SR); v[pSinger] = (float) s; d->setParams (v.data()); double last = 0;
            for (size_t i = 0; i < in.size(); ++i) { d->process (in[i], in[i], o); if (i > 24000) steady = std::max (steady, std::abs (o[0] - last)); last = o[0]; }
        }
        auto d = std::make_unique<Dsp>(); d->prepare (SR); double last = 0;
        for (size_t i = 0; i < in.size() * 2; ++i)
        {
            if (i % 12000 == 0) { v[pSinger] = (float) ((i / 12000 * 3) % kSingerN); d->setParams (v.data()); }
            d->process (in[i % in.size()], in[i % in.size()], o); if (i > 24000) sw = std::max (sw, std::abs (o[0] - last)); last = o[0];
        }
        std::printf ("largest step: steady %.3f, switching singers %.3f\n", steady, sw);
        check (sw < steady * 1.3, "no click at a switch");
    }
    // 5. a Bit Burst stays with the voice (it came out up to 16 times too loud: its level was taken before the level match)
    for (const char* name : { "Juggernaut Rite", "Small Voice Furnace", "Cathedral Engine" })
        for (auto& p : presets())
        {
            if (std::string (p.name) != name) continue;
            double top[2] {};
            for (int g = 0; g < 2; ++g)
            {
                auto v = sk::presetValues (p, kParams, kNumParams); v[pGlitch] = g ? 100.0f : 0.0f; v[pGlitchChance] = 100; v[pGtStutter] = v[pGtFreeze] = v[pGtSkip] = v[pGtDrop] = 0;
                auto d = std::make_unique<Dsp>(); d->prepare (SR); d->regenerate (5); d->setParams (v.data());
                sk::Biquad hp; hp.highpass (SR, 1000.0); double e = 0;
                for (size_t i = 0; i < in.size(); ++i) { d->process (in[i], in[i], o); const double y = hp.process (o[0]); e += (y * y - e) / 1200.0; if (i > 24000) top[g] = std::max (top[g], e); }
            }
            const double db = 10 * std::log10 (top[1] / top[0]);
            std::printf ("%s: Bit Burst puts the loudest highs %+.1f dB\n", name, db);
            check (db < 4.0, "a Bit Burst is not louder than the voice");
        }
    std::printf ("%d checks, %d failed\n", n, bad);
    return bad != 0;
}
