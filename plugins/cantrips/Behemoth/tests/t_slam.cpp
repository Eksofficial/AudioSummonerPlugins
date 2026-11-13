// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips/Behemoth/Source plugins/cantrips/Behemoth/tests/t_slam.cpp
// Behemoth 1.9: Squash, Punch, Crunch and Slam. Everything at 0 is the old Behemoth; Slam makes a boom much denser and louder
// (RMS up, crest factor down) without passing the ceiling, in every mode, finite.
#include <cstdio>
#include <cmath>
#include <vector>
#include <string>
#include "BehemothDsp.h"
using namespace bhm;
static const double sr = 48000;
static int fails = 0;
static void check (bool ok, const char* what, double a = 0, double b = 0) { printf ("%s %-64s %.4g %.4g\n", ok ? "ok  " : "FAIL", what, a, b); if (! ok) ++fails; }
static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
struct R { double rms = 0, peak = 0, crest = 0; bool bad = false; };
static R run (std::vector<float> p, int kind)
{
    Dsp d; d.prepare (sr); d.setParams (p.data()); double o[8]; R r; double ss = 0; const int n = (int) (4 * sr);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr, ph = std::fmod (t, 1.0);
        double x;
        if (kind == 0) x = 0.6 * std::exp (-ph * 4.0) * std::sin (6.2831853 * (70.0 - 28.0 * ph) * t);                  // a falling boom
        else x = (ph < 0.02 ? 0.8 * (((i * 2654435761u) >> 8 & 255) / 128.0 - 1.0) : 0.0) + 0.3 * std::exp (-ph * 6.0) * std::sin (6.2831853 * 90.0 * t);   // a hit
        d.process (x, x, o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.bad = true;
        r.peak = std::max (r.peak, std::abs (o[0])); ss += o[0] * o[0];
    }
    r.rms = std::sqrt (ss / n); r.crest = r.peak / std::max (1e-9, r.rms);
    return r;
}
int main()
{
    for (int kind = 0; kind < 2; ++kind)
    {
        auto p = defaults(); p[pWeight] = 80; p[pSub] = 100; p[pDeep] = 50;
        auto base = run (p, kind);
        auto q = p; q[pSlam] = 100; auto s = run (q, kind);
        auto q2 = p; q2[pSquash] = 100; auto sq = run (q2, kind);
        auto q3 = p; q3[pPunch] = 100; q3[pCrunch] = 100; auto pc = run (q3, kind);
        printf ("input %d: base rms %.3f peak %.3f crest %.2f | slam rms %.3f peak %.3f crest %.2f\n", kind, base.rms, base.peak, base.crest, s.rms, s.peak, s.crest);
        check (! s.bad && ! sq.bad && ! pc.bad, "finite");
        check (s.rms > base.rms * 1.5, "Slam 100: much louder (rms)", s.rms, base.rms);
        check (s.crest < base.crest * 0.85, "Slam 100: denser (lower crest factor)", s.crest, base.crest);
        check (s.peak < 1.0, "Slam 100: under the ceiling", s.peak);
        check (sq.rms > base.rms * 1.05 && sq.crest < base.crest, "Squash 100 alone makes it denser", sq.rms, base.rms);
        check (std::abs (pc.rms - base.rms) > 0.02 * base.rms, "Punch and Crunch change the sound", pc.rms, base.rms);
    }
    // all four at zero is exactly the old output (hash compared in the main test); silence stays silent at 100
    { auto p = defaults(); p[pSlam] = 100; p[pSquash] = 100; p[pPunch] = 100; p[pCrunch] = 100; Dsp d; d.prepare (sr); d.setParams (p.data()); double o[8], m = 0; for (int i = 0; i < 48000; ++i) { d.process (0, 0, o); m = std::max (m, std::abs (o[0])); } check (m < 1e-9, "silence stays silent with everything at 100", m); }
    // switching on and off while playing does not click: compared with a steady run at the same setting (so the clip's own harmonics do not count)
    for (int which : { (int) pSquash, (int) pPunch, (int) pCrunch, (int) pSlam })
    {
        auto run2 = [&] (bool toggle)
        {
            auto p = defaults(); p[pWeight] = 80; Dsp d; d.prepare (sr); d.setParams (p.data()); double o[8], a1 = 0, a2 = 0, w = 0;
            for (int i = 0; i < (int) (6 * sr); ++i)
            {
                const double t = i / sr;
                if (i % 4800 == 0) { auto q = p; q[(size_t) which] = toggle ? ((std::fmod (t, 2.0) < 1.0) ? 0.f : 100.f) : 100.f; d.setParams (q.data()); }
                const double x = 0.4 * std::sin (6.2831853 * 60.0 * t) + 0.1 * std::sin (6.2831853 * 700.0 * t);
                d.process (x, x, o); const double d2 = std::abs (o[0] - 2 * a1 + a2); a2 = a1; a1 = o[0]; if (t > 1) w = std::max (w, d2);
            }
            return w;
        };
        const double steady = run2 (false), sw = run2 (true);
        char what[96]; snprintf (what, sizeof what, "param %d on and off: no click (worst vs steady at 100)", which);
        check (sw < 8.0 * steady + 1e-4, what, sw, steady);   // (the compressor's own gain moving while it ramps counts here; a real click would be far more)
    }
    printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
