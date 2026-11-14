// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Gauntlet/Source plugins/batch2/Gauntlet/tests/t_gnt.cpp
// Gauntlet 1.11: every preset renders finite and bounded; the time and colour controls (Ease In, Relax, Tilt, Duck, Drift) do what they say.
#include <cstdio>
#include <cmath>
#include <vector>
#include "GauntletDsp.h"
using namespace gnt;
static const double sr = 48000;
static int fails = 0;
static void check (bool ok, const char* what, double a = 0, double b = 0) { printf ("%s %-66s %.4g %.4g\n", ok ? "ok  " : "FAIL", what, a, b); if (! ok) ++fails; }
static double drum (int i)
{
    const double t = i / sr, bt = std::fmod (t, 0.5); double x = 0;
    if (bt < 0.12) x += 0.7 * std::exp (-bt * 30.0) * std::sin (6.2831853 * (60.0 + 90.0 * std::exp (-bt * 40.0)) * t);
    const double st = std::fmod (t + 0.5, 1.0); if (st < 0.08) x += 0.4 * std::exp (-st * 50.0) * (((i * 2654435761u) >> 8 & 255) / 128.0 - 1.0);
    const double ht = std::fmod (t, 0.25); if (ht < 0.02) x += 0.15 * (((i * 40503u) >> 6 & 255) / 128.0 - 1.0);
    return x + 0.06 * std::sin (6.2831853 * 220 * t);
}
struct R { std::vector<double> L, R; double peak = 0; bool bad = false; };
static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static R run (std::vector<float> p, double secs)
{
    Dsp d; d.prepare (sr); d.regenerate (1u); d.setOutput (sk::OutMode::stereo, 0); d.setParams (p.data()); d.setTransport (120.0, 0.0, true);
    R r; double o[8];
    for (int i = 0; i < (int) (secs * sr); ++i)
    {
        if ((i & 1023) == 0) { d.setParams (p.data()); d.setTransport (120.0, i / sr * 2.0, true); }
        const double x = drum (i); d.process (x, x, o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.bad = true;
        r.L.push_back (o[0]); r.R.push_back (o[1]); r.peak = std::max (r.peak, std::abs (o[0]));
    }
    return r;
}
// the wet part: output minus the same run with Dry/Wet at 0 (the delayed dry)
static double wetRms (const R& wet, const R& dry, double a, double b)
{
    double s = 0; long n = 0; for (size_t i = (size_t) (a * sr); i < (size_t) (b * sr) && i < wet.L.size(); ++i) { const double w = wet.L[i] - dry.L[i]; s += w * w; ++n; }
    return std::sqrt (s / std::max (1L, n));
}
int main()
{
    // every preset, finite and bounded (the old 38 are bit-identical to 1.10.3, compared separately)
    int bad = 0;
    for (auto& pr : presets())
    {
        auto p = defaults(); for (auto& v : pr.values) p[(size_t) v.first] = v.second;
        auto r = run (p, 6.0); if (r.bad || r.peak > 1.2) { printf ("FAIL preset %s peak %.2f\n", pr.name, r.peak); ++bad; }
    }
    check (bad == 0, "every preset finite and bounded");
    auto base = defaults(); base[pLevelMatch] = 0; base[pRcMix] = 80; base[pRcFeedback] = 60; base[pCdHeat] = 25; base[pCdBoil] = 60; base[pSkill] = 100;
    auto dryP = base; dryP[pMix] = 0;
    auto dry = run (dryP, 30.0), plain = run (base, 30.0);
    const double w0 = wetRms (plain, dry, 3, 6), w1 = wetRms (plain, dry, 24, 29);
    check (w0 > 1e-3, "the wet is audible with the plain settings", w0);
    // Ease In: the first seconds are much quieter than with no ease, the later ones match
    { auto q = base; q[pEaseIn] = 6.0f; auto r = run (q, 30.0);
      check (wetRms (r, dry, 0.5, 2.5) < 0.6 * wetRms (plain, dry, 0.5, 2.5), "Ease In 6 s: the first seconds come in slower", wetRms (r, dry, 0.5, 2.5), wetRms (plain, dry, 0.5, 2.5));
      check (wetRms (r, dry, 24, 29) > 0.8 * w1, "Ease In: later on it is the same level", wetRms (r, dry, 24, 29), w1); }
    // Relax: the layers sink over time
    { auto q = base; q[pRelax] = 100; q[pRelaxTime] = 8.0f; auto r = run (q, 30.0);
      check (wetRms (r, dry, 24, 29) < 0.35 * w1, "Relax 100 over 8 s: far quieter after 24 s than plain", wetRms (r, dry, 24, 29), w1);
      check (wetRms (r, dry, 1, 2) > 0.7 * wetRms (plain, dry, 1, 2), "Relax: the first seconds are hardly touched", wetRms (r, dry, 1, 2), wetRms (plain, dry, 1, 2)); }
    // Tilt: bright has more high-frequency share than dark
    { auto hf = [&] (float t) { auto q = base; q[pTilt] = t; auto r = run (q, 12.0); double h = 0, e = 0; for (size_t i = 3 * 48000 + 1; i < r.L.size(); ++i) { const double w = r.L[i] - dry.L[i], w1v = r.L[i - 1] - dry.L[i - 1]; h += (w - w1v) * (w - w1v); e += w * w; } return h / std::max (1e-30, e); };
      const double dark = hf (-100.f), bright = hf (100.f); check (bright > 1.5 * dark, "Tilt: bright has more high-frequency share than dark", bright, dark); }
    // Duck: the wet dips under the hits
    { auto q = base; q[pDuck] = 100; auto r = run (q, 12.0); check (wetRms (r, dry, 3, 11) < 0.85 * wetRms (plain, dry, 3, 11), "Duck 100: the wet is lower overall", wetRms (r, dry, 3, 11), wetRms (plain, dry, 3, 11)); }
    // Drift: the left and right levels of the wet differ over time
    { auto q = base; q[pDrift] = 100; auto r = run (q, 12.0); double lo = 1e9, hi = 0; for (int k = 0; k < 8; ++k) { double l = 0, rr = 0; for (size_t i = (size_t) ((3 + k) * sr); i < (size_t) ((4 + k) * sr); ++i) { const double a = r.L[i] - dry.L[i], b = r.R[i] - dry.R[i]; l += a * a; rr += b * b; } const double ratio = std::sqrt (l / std::max (1e-30, rr)); lo = std::min (lo, ratio); hi = std::max (hi, ratio); }
      check (hi > 1.15 * lo, "Drift: the left-right balance of the wet moves", hi, lo); }
    // every new control at an extreme: finite and bounded
    { auto q = base; q[pEaseIn] = 8; q[pRelax] = 100; q[pTilt] = 100; q[pDuck] = 100; q[pDrift] = 100; auto r = run (q, 10.0); check (! r.bad && r.peak < 1.2, "all new controls at the extremes: finite and bounded", r.peak); }
    printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
