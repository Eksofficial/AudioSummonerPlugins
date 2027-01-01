// The simple main page (NimbusSimple.h): no dead dial. For every factory preset, and for each mode live and frozen, turning each of the five dials
// changes what comes out. Synthetic sounds only.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Nimbus/Source plugins/console/Nimbus/tests/t_simple.cpp
#include "../Source/NimbusDsp.h"
#include "../Source/NimbusSimple.h"
#include <cstdio>
#include <memory>
using namespace nmb;
static const double SR = 48000.0;

// 6 s of plucks and noise hits through the plugin; with freeze, Freeze goes on at 3 s and the dial is turned after that (param turn to value, or -1)
static std::vector<float> render (std::vector<float> p, bool freeze, int turn = -1, float value = 0.0f)
{
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (p.data());
    const int n = (int) (6.0 * SR), freezeAt = (int) (3.0 * SR);
    std::vector<float> out ((size_t) n); unsigned s = 12345u;
    for (int i = 0; i < n; ++i)
    {
        if (i % 256 == 0) { if (freeze && i >= freezeAt) p[pFreeze] = 1.0f; if (turn >= 0 && (! freeze || i >= freezeAt + (int) (0.25 * SR))) p[(size_t) turn] = value; d->setParams (p.data()); }
        const double t = i / SR, env = std::exp (-6.0 * std::fmod (t, 0.5));
        s = s * 1664525u + 1013904223u; const double noise = (double) (s >> 8) / 8388608.0 - 1.0;
        const double x = env * (0.3 * std::sin (6.283185307 * (220.0 + 55.0 * (int) (t * 2.0)) * t) + 0.08 * noise) + 0.03 * std::sin (6.283185307 * 147.0 * t);
        double o[8] = {}; d->process (x, x, o); out[(size_t) i] = (float) (o[0] + o[1]);
    }
    return out;
}

// how big the change is beside the sound itself, in dB
static double change (const std::vector<float>& a, const std::vector<float>& b, size_t from)
{
    double da = 0.0, aa = 1.0e-20;
    for (size_t i = from; i < a.size(); ++i) { da += (double) (a[i] - b[i]) * (a[i] - b[i]); aa += (double) a[i] * a[i]; }
    return 10.0 * std::log10 (da / aa + 1.0e-20);
}

static int check (const char* what, const std::vector<float>& v, bool freeze, double& weakest)
{
    int dead = 0;
    const int mode = (int) (v[pMode] + 0.5f); const bool sync = v[pSync] > 0.5f;
    const auto base = render (v, freeze);
    for (int i = 0; i < kSimpleDials; ++i)
    {
        const auto d = simpleDial (i, mode, sync, freeze);
        if (d.held) continue;                                   // greyed in the window
        const float was = v[(size_t) d.param];
        const float to = d.param == pNote ? (was < 3.5f ? was + 2.0f : was - 2.0f) : d.param == pPitch ? (was < 6.0f ? was + 7.0f : was - 7.0f) : (was < 50.0f ? 85.0f : 15.0f);
        const double db = change (base, render (v, freeze, d.param, to), freeze ? (size_t) (3.5 * SR) : 0);
        weakest = std::max (weakest, -db);
        if (db < -30.0) { ++dead; std::printf ("FAIL %s%s: %s does nothing (%.0f dB)\n", what, freeze ? " (frozen)" : "", d.name, db); }
    }
    return dead;
}

int main()
{
    int fails = 0; double weakest = -200.0;
    std::vector<float> def (kNumParams); for (int i = 0; i < kNumParams; ++i) def[(size_t) i] = kParams[i].def;
    const auto& all = presets();
    for (const auto& pr : all)
    {
        auto v = def; for (const auto& kv : pr.values) v[(size_t) kv.first] = kv.second;
        fails += check (pr.name, v, false, weakest);
    }
    std::printf ("%d presets, every dial: %d dead\n", (int) all.size(), fails);
    static const char* const m[4] = { "Granular", "Stretch", "Looping Delay", "Spectral" };
    for (int md = 0; md < 4; ++md)
        for (bool fz : { false, true })
        {
            auto v = def; v[pMode] = (float) md; v[pMix] = 100.0f;
            fails += check (m[md], v, fz, weakest);
        }
    std::printf ("smallest change a dial made: %.0f dB below the sound\n", weakest);
    std::printf ("%d failed\n", fails);
    return fails == 0 ? 0 : 1;
}
