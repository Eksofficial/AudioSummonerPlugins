// Offline test: every preset, every creature and encounter mode. NaN, levels, CPU, seeds repeat, answers happen.
#include "LeviathanDsp.h"
#include <cstdio>
#include <chrono>
using namespace lvt;
static const double SR = 48000.0;

static double voice (int i, double t)   // phrases: 1.2 s of a plucked-ish low note, 2 s gap, repeating
{
    const double ph = std::fmod (t, 4.5);
    if (ph > 1.2) return 0.0;
    const double e = std::exp (-ph * 3.0) * std::min (1.0, ph * 200.0);
    return 0.5 * e * (std::sin (6.2831853 * 110.0 * t) + 0.5 * std::sin (6.2831853 * 220.0 * t));
    (void) i;
}

struct Result { double peak = 0, rms = 0, crRms = 0; bool nan = false; double sec = 0; int calls = 0; };

static Result run (const std::vector<float>& pv, double seconds, unsigned seed, bool silentAfter = false)
{
    Dsp d; d.prepare (SR); d.regenerate (seed); d.setParams (pv.data());
    Result r; double o[8]; double sumsq = 0; long long n = 0; bool wasCall = false;
    auto t0 = std::chrono::steady_clock::now();
    const long long N = (long long) (seconds * SR);
    for (long long i = 0; i < N; ++i)
    {
        const double t = i / SR;
        const double x = silentAfter && t > 6.0 ? 0.0 : voice (0, t);
        d.process (x, x * 0.9, o);
        for (int c = 0; c < 2; ++c) { if (! std::isfinite (o[c])) r.nan = true; r.peak = std::max (r.peak, std::abs (o[c])); }
        sumsq += o[0] * o[0] + o[1] * o[1]; ++n;
        if ((i & 255) == 0) { Dsp::View v; d.fillView (v); const bool c = v.creatureCall > 0.05f; if (c && ! wasCall) ++r.calls; wasCall = c; }
    }
    r.sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    r.rms = std::sqrt (sumsq / (2 * n));
    return r;
}

int main()
{
    setvbuf (stdout, nullptr, _IOLBF, 0);
    int fails = 0;
    auto check = [&] (bool ok, const char* w) { printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; };
    const auto& ps = presets();
    for (auto& p : ps)
    {
        auto pv = sk::presetValues (p, kParams, kNumParams);
        auto a = run (pv, 12.0, 7), b = run (pv, 12.0, 7);
        printf ("%-24s peak %.3f rms %.4f calls %d cpu %.1f%%%s\n", p.name, a.peak, a.rms, a.calls, 100.0 * a.sec / 12.0, a.nan ? " NaN!" : "");
        if (a.nan || a.peak > 1.5) { check (false, p.name); }
        if (a.rms != b.rms) check (false, "seed repeat");
    }
    // creature answers: Answer Always, each creature, count calls over 40 s (phrases every 4.5 s)
    for (int cr = 1; cr <= 4; ++cr)
    {
        std::vector<float> pv (kNumParams); for (int i = 0; i < kNumParams; ++i) pv[i] = kParams[i].def;
        pv[pCreature] = (float) cr; pv[pAnswer] = 0; pv[pCreatureLevel] = 60; pv[pWhale] = 0;
        auto a = run (pv, 40.0, 3);
        printf ("creature %d Always: %d calls, rms %.4f\n", cr, a.calls, a.rms);
        check (a.calls >= 7, "answers (nearly) every phrase");
    }
    // call with no input after 6 s of playing: CALL IT and CALL A WHALE must make sound
    {
        std::vector<float> pv (kNumParams); for (int i = 0; i < kNumParams; ++i) pv[i] = kParams[i].def;
        pv[pCreature] = 2; pv[pAnswer] = 4; pv[pCreatureLevel] = 70; pv[pWhale] = 50;
        Dsp d; d.prepare (SR); d.regenerate (5); d.setParams (pv.data());
        double o[8]; double quiet = 0, loud = 0, loud2 = 0;
        for (int i = 0; i < (int) (12 * SR); ++i) { const double x = voice (0, i / SR); d.process (x, x, o); }
        for (int i = 0; i < (int) (3 * SR); ++i) { d.process (0, 0, o); quiet += o[0] * o[0]; }
        d.command (cmdCall);
        for (int i = 0; i < (int) (5 * SR); ++i) { d.process (0, 0, o); loud += o[0] * o[0] + o[1] * o[1]; }
        for (int i = 0; i < (int) (8 * SR); ++i) d.process (0, 0, o);
        d.command (cmdWhale);
        for (int i = 0; i < (int) (9 * SR); ++i) { d.process (0, 0, o); loud2 += o[0] * o[0] + o[1] * o[1]; }
        printf ("silent-input: quiet %.6f, CALL IT %.4f, CALL A WHALE %.4f\n", quiet, loud, loud2);
        check (loud > quiet * 20 + 1e-4, "CALL IT sounds with no input");
        check (loud2 > 1e-3, "CALL A WHALE sounds with no input");
    }
    // encounter: stages visited in order
    {
        std::vector<float> pv (kNumParams); for (int i = 0; i < kNumParams; ++i) pv[i] = kParams[i].def;
        pv[pCreature] = 2; pv[pEncounter] = 2; pv[pEncTime] = 20; pv[pCoil] = 80; pv[pAnswer] = 0;
        Dsp d; d.prepare (SR); d.regenerate (9); d.setParams (pv.data());
        double o[8]; int last = -1; bool order = true; float maxProx = 0, maxSurge = 0;
        for (int i = 0; i < (int) (70 * SR); ++i)
        {
            const double x = voice (0, i / SR); d.process (x, x, o);
            if ((i & 1023) == 0)
            {
                Dsp::View v; d.fillView (v);
                if (v.stage != last) { printf ("  t=%5.1fs stage %s\n", i / SR, kStages[v.stage]); if (last >= 0 && v.stage != (last + 1) % 6) order = false; last = v.stage; }
                maxProx = std::max (maxProx, v.prox); maxSurge = std::max (maxSurge, v.surge);
            }
        }
        check (order, "stages in order"); check (maxProx > 0.95f && maxSurge > 0.5f, "reaches the surface and surges");
    }
    printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
