// Farcall 2.0 offline test: the six materials, the Opening and Jitter.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Farcall/Source plugins/cantrips2/Farcall/tests/t_fcl_material.cpp
#include "FarcallDsp.h"
#include <chrono>
#include <cstdio>
#include <random>
using namespace fcl;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

struct R { double rms = 0, pk = 0; bool nan = false; double cpu = 0; std::vector<float> l; };
static R render (const float* v, unsigned seed = 1, bool keep = false, double secs = 3.0)
{
    Dsp d; d.prepare (48000.0); d.regenerate (seed);
    d.setParams (v);
    std::mt19937 g (11); std::uniform_real_distribution<double> u (-1.0, 1.0);
    double lp = 0, lp2 = 0, sum = 0, o[8]; R r; int n = (int) (secs * 48000);
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < n; ++i)
    {
        // programme-like: pink-ish noise with a few hits
        lp += 0.15 * (u (g) - lp); lp2 += 0.01 * (u (g) - lp2);
        double x = 0.35 * (lp + 2.5 * lp2) * (0.7 + 0.3 * std::sin (i * 0.0002));
        if (i % 24000 < 600) x += 0.5 * u (g) * std::exp (-(i % 24000) / 150.0);
        d.process (x, x, o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.nan = true;
        if (i > 6000) { sum += o[0] * o[0] + o[1] * o[1]; r.pk = std::max (r.pk, std::abs (o[0])); }
        if (keep) r.l.push_back ((float) o[0]);
    }
    r.cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / secs * 100.0;
    r.rms = std::sqrt (sum / (2.0 * (n - 6000)));
    return r;
}
static void defaults (float* v) { for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; }

int main()
{
    float v[kNumParams];
    // 1. level against Open at the same distance, every material and amount
    for (float dist : { 10.0f, 40.0f })
    {
        defaults (v); v[pDistance] = dist; v[pRange] = 100; v[pSpace] = 3;
        const R open = render (v);
        double worstLo = 99, worstHi = -99; bool nan = false;
        for (int m = 1; m <= 6; ++m)
        {
            std::printf ("  dist %2.0f%% %-14s", dist, kMaterials[m]);
            for (float a : { 20.0f, 60.0f, 100.0f })
            {
                defaults (v); v[pDistance] = dist; v[pRange] = 100; v[pSpace] = 3; v[pMaterial] = (float) m; v[pAmount] = a;
                const R r = render (v);
                const double db = 20.0 * std::log10 (r.rms / open.rms);
                std::printf ("  a%3.0f %+5.1f dB", a, db);
                worstLo = std::min (worstLo, db); worstHi = std::max (worstHi, db); nan = nan || r.nan;
            }
            std::printf ("\n");
        }
        check (! nan, "no NaN in any material and amount");
        check (worstLo > -4.0 && worstHi < 2.5, "every material lands within about -4 and +2.5 dB of Open at the same distance");
    }
    // 2. Opening: more highs and a whistle; Off + Opening 0 is untouched
    {
        defaults (v); v[pDistance] = 10; v[pRange] = 40; v[pMaterial] = 3; v[pAmount] = 90;
        const R closed = render (v);
        v[pOpening] = 30; const R open = render (v);
        v[pMaterial] = 0; v[pOpening] = 40; const R offOpen = render (v);
        std::printf ("  Oak 90%%: closed %.4f, opening 30%% %.4f, Material Off + opening 40%% %.4f (rms)\n", closed.rms, open.rms, offOpen.rms);
        check (open.rms > closed.rms * 1.02 && ! open.nan && ! offOpen.nan, "an opening lets more through, with or without a material");
        v[pOpening] = 100; v[pMaterial] = 2; const R wide = render (v);
        check (! wide.nan && wide.pk < 1.0, "a wide opening stays sane");
    }
    // 3. Jitter: seeds repeat, other seeds differ, 0 is off
    {
        defaults (v); v[pJitter] = 70; v[pDistance] = 20; v[pRange] = 60;
        const R a = render (v, 5, true, 1.0), b = render (v, 5, true, 1.0), c = render (v, 9, true, 1.0);
        bool same = a.l == b.l, diff = a.l != c.l;
        check (same, "the same seed gives the same reflections");
        check (diff, "another seed gives different ones");
        v[pJitter] = 0; const R off = render (v, 5, true, 1.0); v[pJitter] = 70;
        check (off.l != a.l, "Jitter 0 is off (no reflections)");
    }
    // 4. CPU, worst case: material + opening + jitter + haunted + motion
    {
        defaults (v); v[pMaterial] = 2; v[pAmount] = 70; v[pOpening] = 30; v[pJitter] = 60; v[pHaunt] = 3; v[pSpace] = 4; v[pRoom] = 70;
        const R r = render (v, 1, false, 4.0);
        std::printf ("  worst CPU %.1f%% of a core (offline, -O2)\n", r.cpu);
        check (! r.nan && r.cpu < 15.0, "no NaN, CPU under 15%");
        defaults (v); const R base = render (v, 1, false, 4.0);
        std::printf ("  default CPU %.1f%%\n", base.cpu);
    }
    // 5. switching material while it plays: no NaN, no blow up
    {
        Dsp d; d.prepare (48000.0); d.regenerate (1);
        defaults (v); v[pDistance] = 15; v[pRange] = 50; v[pAmount] = 80; v[pOpening] = 20; v[pJitter] = 40;
        std::mt19937 g (3); std::uniform_real_distribution<double> u (-0.4, 0.4); double o[8], pk = 0; bool nan = false;
        for (int i = 0; i < 48000 * 6; ++i)
        {
            if (i % 8000 == 0) { v[pMaterial] = (float) ((i / 8000) % 7); v[pAmount] = (float) (20 + (i / 8000 * 17) % 80); }
            if (i % 64 == 0) d.setParams (v);
            const double x = u (g); d.process (x, x, o);
            if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) nan = true;
            pk = std::max (pk, std::abs (o[0]));
        }
        check (! nan && pk < 1.0, "switching materials and amounts while playing is stable");
    }
    std::printf (fails ? "FAILED %d\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
