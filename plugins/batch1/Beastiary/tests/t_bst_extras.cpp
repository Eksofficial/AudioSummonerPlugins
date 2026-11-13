// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch1/Beastiary/Source plugins/batch1/Beastiary/tests/t_bst_extras.cpp
// Beastiary 1.10: Answer Each Other, Charge / Flee (and the Charge cue) and Fly-by.
// Checks: all finite and bounded, each does something when on, nothing when off, seeds repeat.
#include <cstdio>
#include <cmath>
#include <vector>
#include <functional>
#include <chrono>
#include "BeastiaryDsp.h"
using namespace bst;
static const double sr = 48000;
static int fails = 0;
static void check (bool ok, const char* what, double a = 0, double b = 0)
{
    printf ("%s %-58s %.4g %.4g\n", ok ? "ok  " : "FAIL", what, a, b);
    if (! ok) ++fails;
}
struct Result { bool bad = false; double peak = 0, gapRms = 0, meanR = 0, maxR = 0, maxAbsX = 0; };
// the test voice: a call of `call` seconds every `period` seconds; the gap window is where answers would sound
static double gPeriod = 1.5, gCall = 0.8, gGapLo = 1.0, gGapHi = 1.45;

// a 1.5 s cycle: 0.8 s call, 0.7 s silence. cb is called once per sample (for cues).
static Result render (std::vector<float> p, double seconds, std::function<void (Dsp&, int)> cb = {}, double gain = 0.3)
{
    Dsp d; d.prepare (sr); d.regenerate (1u); d.setOutput (sk::OutMode::stereo, 0); d.setParams (p.data());
    Result r; double o[8], gs = 0; long gn = 0, rn = 0; Dsp::View vw;
    const int n = (int) (seconds * sr);
    for (int i = 0; i < n; ++i)
    {
        if (cb) cb (d, i);
        const double t = i / sr, ph = std::fmod (t, gPeriod), env = ph < gCall ? 1.0 : 0.0;
        const double x = gain * env * (std::sin (6.2831853 * 180 * t) + 0.5 * std::sin (6.2831853 * 360 * t));
        d.process (x, x, o);
        for (int c = 0; c < 2; ++c)
        {
            if (! std::isfinite (o[c])) r.bad = true;
            r.peak = std::max (r.peak, std::abs (o[c]));
            if (ph > gGapLo && ph < gGapHi && t > gPeriod) { gs += o[c] * o[c]; ++gn; }   // the silent gap, after the first call
        }
        if (i % 480 == 0)
        {
            d.fillView (vw);
            int na = (int) std::lround (p[pPack]);
            for (int b = 0; b < na; ++b) { const double R = std::hypot (vw.b[(size_t) b].x, vw.b[(size_t) b].y); r.meanR += R; ++rn; r.maxR = std::max (r.maxR, R); r.maxAbsX = std::max (r.maxAbsX, (double) std::abs (vw.b[(size_t) b].x)); }
        }
    }
    r.gapRms = std::sqrt (gs / std::max (1L, gn)); r.meanR /= std::max (1L, rn);
    return r;
}
static std::vector<float> defaults()
{
    std::vector<float> p ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    return p;
}
int main()
{
    // defaults are all off
    check (kParams[pAnswer].def == 0 && kParams[pCharge].def == 0 && kParams[pRush].def == 0 && kParams[pFly].def == 0, "new controls default to off");

    // ---- Answer Each Other: more sound in the silence after a call
    {
        gPeriod = 3.5; gCall = 0.8; gGapLo = 1.4; gGapHi = 3.3;
        auto p = defaults(); p[pPack] = 8; p[pFollow] = 0;
        auto off = render (p, 14.0);
        p[pAnswer] = 100; auto on = render (p, 14.0), on2 = render (p, 14.0);
        p[pAnswer] = 40;  auto mid = render (p, 14.0);
        gPeriod = 1.5; gCall = 0.8; gGapLo = 1.0; gGapHi = 1.45;
        check (! on.bad && ! mid.bad && on.peak < 1.2, "answer: finite and bounded", on.peak);
        check (on.gapRms > 3.0 * off.gapRms && on.gapRms > 1e-4, "answer 100: sound in the gap well above off", on.gapRms, off.gapRms);
        check (mid.gapRms > off.gapRms && mid.gapRms < on.gapRms, "answer 40: between off and 100", mid.gapRms);
        check (on.gapRms == on2.gapRms, "answer: repeatable");
    }
    // ---- Charge / Flee: loud sound moves the pack in or out
    {
        auto p = defaults(); p[pPack] = 8; p[pDistance] = 14; p[pDepth] = 6; p[pFollow] = 0;
        auto off = render (p, 6.0);
        p[pCharge] = 100;  auto in = render (p, 6.0);
        p[pCharge] = -100; auto out = render (p, 6.0);
        check (! in.bad && ! out.bad && in.peak < 1.2 && out.peak < 1.2, "charge/flee: finite and bounded", in.peak, out.peak);
        check (in.meanR < 0.8 * off.meanR, "charge 100: pack closer than off", in.meanR, off.meanR);
        check (out.meanR > 1.2 * off.meanR, "flee 100: pack farther than off", out.meanR, off.meanR);
        // the Charge cue alone (Charge / Flee = 0) rushes in once
        p[pCharge] = 0;
        auto cue = render (p, 6.0, [] (Dsp& d, int i) { if (i == (int) (2.0 * sr)) d.command (cmdRush); });
        check (! cue.bad && cue.meanR < 0.97 * off.meanR, "charge cue: one rush, pack closes in", cue.meanR, off.meanR);
        // the same through the automatable switch
        auto p2 = p; Dsp d; d.prepare (sr); d.regenerate (1u); d.setOutput (sk::OutMode::stereo, 0); d.setParams (p2.data());
        double o[8]; Dsp::View vw; double minR = 1e9;
        for (int i = 0; i < 4 * (int) sr; ++i)
        {
            if (i == (int) sr) { p2[pRush] = 1; d.setParams (p2.data()); }
            const double t = i / sr, x = 0.3 * (std::sin (6.2831853 * 180 * t));
            d.process (x, x, o);
            if (i % 480 == 0) { d.fillView (vw); for (int b = 0; b < 8; ++b) minR = std::min (minR, std::hypot ((double) vw.b[(size_t) b].x, (double) vw.b[(size_t) b].y)); }
        }
        check (minR < 8.0, "charge switch: pack comes within 8 m", minR);
    }
    // ---- Fly-by: the pack runs past (L to R, R to L, over), finite and bounded
    for (int path = 0; path < 3; ++path)
    {
        auto p = defaults(); p[pPack] = 6; p[pFlyPath] = (float) path; p[pFlyTime] = 2.5f;
        auto off = render (p, 6.0);
        auto fly = render (p, 6.0, [] (Dsp& d, int i) { if (i == (int) (1.0 * sr)) d.command (cmdFly); });
        char name[80]; snprintf (name, sizeof name, "fly-by path %d: finite, bounded, pack travels far", path);
        check (! fly.bad && fly.peak < 1.5 && fly.maxR > 35.0, name, fly.peak, fly.maxR);
        if (path < 2) check (fly.maxAbsX > 25.0, "fly-by: crosses left and right", fly.maxAbsX);
    }
    // the switch fires once on turning on, and not at load
    {
        auto p = defaults(); p[pPack] = 5; p[pFly] = 1;   // already on at load: must not fire
        auto r1 = render (p, 4.0);
        auto q = defaults(); q[pPack] = 5;
        auto r0 = render (q, 4.0);
        check (r1.maxR < 1.5 * r0.maxR + 1.0, "fly-by switch on at load does not fire", r1.maxR, r0.maxR);
        Dsp d; d.prepare (sr); d.regenerate (1u); d.setOutput (sk::OutMode::stereo, 0); d.setParams (q.data());
        double o[8]; Dsp::View vw; double maxR = 0;
        for (int i = 0; i < 6 * (int) sr; ++i)
        {
            if (i == (int) sr) { q[pFly] = 1; d.setParams (q.data()); }
            const double t = i / sr, x = 0.3 * std::sin (6.2831853 * 180 * t);
            d.process (x, x, o);
            if (i % 480 == 0) { d.fillView (vw); for (int b = 0; b < 5; ++b) maxR = std::max (maxR, std::hypot ((double) vw.b[(size_t) b].x, (double) vw.b[(size_t) b].y)); }
        }
        check (maxR > 30.0, "fly-by switch turning on fires", maxR);
    }
    // everything on at once, a big pack, on a surround output, stays finite; CPU
    {
        auto p = defaults(); p[pPack] = 32; p[pAnswer] = 100; p[pCharge] = -80; p[pFlyTime] = 1.0f;
        auto t0 = std::chrono::steady_clock::now();
        auto r = render (p, 8.0, [] (Dsp& d, int i) { if (i % (int) (2.0 * sr) == 1000) { d.command (cmdFly); d.command (cmdRush); } });
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        check (! r.bad && r.peak < 1.5, "everything on, 32 creatures: finite, bounded", r.peak);
        printf ("     cpu %.1f%% of real time (32 creatures, everything on)\n", 100.0 * ms / 8000.0);
    }
    // every output format with everything on and the cues fired
    for (auto m : { sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 })
    {
        auto p = defaults(); p[pPack] = 12; p[pAnswer] = 80; p[pCharge] = 60; p[pFlyPath] = 2;
        Dsp d; d.prepare (sr); d.regenerate (1u); d.setOutput (m, 0.3); d.setParams (p.data());
        double o[12]; bool bad = false; double pk = 0;
        for (int i = 0; i < 8 * (int) sr; ++i)
        {
            if (i == (int) sr) d.command (cmdFly);
            if (i == (int) (4.0 * sr)) d.command (cmdRush);
            const double t = i / sr, ph = std::fmod (t, 3.5), x = ph < 0.8 ? 0.3 * std::sin (6.2831853 * 180 * t) : 0.0;
            d.process (x, x, o);
            for (int c = 0; c < 8; ++c) { if (! std::isfinite (o[c])) bad = true; pk = std::max (pk, std::abs (o[c])); }
        }
        check (! bad && pk < 1.5, m == sk::OutMode::binaural ? "binaural, everything on: finite, bounded" : m == sk::OutMode::surround51 ? "5.1, everything on: finite, bounded" : "7.1, everything on: finite, bounded", pk);
    }
    printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
