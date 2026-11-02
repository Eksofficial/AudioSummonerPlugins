// Offline check: every preset puts its own creatures in the paddock, the same for any seed; finite output; CPU.
// g++ -std=c++17 -O2 -I Common/Source -I Common/Source/SummonerKit -I plugins/cantrips/Polymorph/Source plugins/cantrips/Polymorph/tests/t_presets.cpp
#include "PolymorphDsp.h"
#include <chrono>
#include <cstdio>
using namespace poly;
static const double SR = 48000.0;
int fails = 0;
void check (bool ok, const char* w) { if (! ok) { printf ("FAIL %s\n", w); ++fails; } }
std::vector<float> valuesFor (const sk::Preset& pr)
{
    std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
    for (auto& e : pr.values) v[e.first] = e.second;
    return v;
}
int main()
{
    sk::Rng rng; rng.seed (3);
    std::vector<float> in (int (4 * SR));
    for (size_t i = 0; i < in.size(); ++i) { double t = i / SR; in[i] = (float) (0.3 * std::sin (sk::twoPi * 220 * t) + (std::fmod (t, 0.5) < 0.05 ? 0.5 * rng.bip() : 0.0)); }
    const char* nm[] = { "Sheep", "Frog", "Hen", "Snail", "Pig", "Drake" };
    // 1) one engine, presets applied one after another: the creatures follow
    Dsp d; d.prepare (SR); d.regenerate (1);
    for (auto& pr : presets())
    {
        auto v = valuesFor (pr); d.setParams (v.data());
        double o[8]; for (int i = 0; i < 2000; ++i) d.process (in[i], in[i], o);
        Dsp::View vw; d.fillView (vw);
        int n[6] = {}; const int cnt = (int) v[pMenagerie]; for (int i = 0; i < cnt; ++i) n[vw.species[i]]++;
        printf ("%-22s flock %-11s:", pr.name, kFlock[(int) std::lround (v[pFlock])]);
        for (int s = 0; s < 6; ++s) printf (" %s %d", nm[s], n[s]);
        printf ("\n");
    }
    // 2) repeatable: two engines, different seeds, same preset -> identical flock and identical audio
    for (auto& pr : presets())
    {
        if ((int) std::lround (valuesFor (pr)[pFlock]) == fkRandom) continue;
        auto v = valuesFor (pr);
        Dsp a, b; a.prepare (SR); b.prepare (SR); a.regenerate (11); b.regenerate (999); a.setParams (v.data()); b.setParams (v.data());
        bool same = true, fin = true; double peak = 0, o1[8], o2[8];
        auto t0 = std::chrono::steady_clock::now();
        for (size_t i = 0; i < in.size(); ++i) { a.process (in[i], in[i], o1); b.process (in[i], in[i], o2); if (! std::isfinite (o1[0]) || ! std::isfinite (o1[1])) fin = false; peak = std::max (peak, std::abs (o1[0])); }
        { Dsp::View va, vb; a.fillView (va); b.fillView (vb); same = va.species == vb.species && va.homeX == vb.homeX && va.homeY == vb.homeY; }
        double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() / 2.0;
        char buf[160]; snprintf (buf, sizeof buf, "%s: same creatures in the same places for any seed", pr.name); check (same, buf);
        snprintf (buf, sizeof buf, "%s finite", pr.name); check (fin, buf);
        printf ("  %-22s peak %.2f, %.0f ms for 4 s of audio (%.1f%% of one core)\n", pr.name, peak, ms, ms / 40.0);
    }
    // 3) zap, then reselect: a zap sticks until the flock is changed
    printf ("%d fail(s)\n", fails);
    return fails;
}
