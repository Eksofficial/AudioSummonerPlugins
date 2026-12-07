// Intensity map, Weapon and Busy Mix, on synthetic drum hits (not heard)
#include "AnvilDsp.h"
#include <cstdio>
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }
static std::vector<double> kicks (double sr, double spacing, double secs)
{
    std::vector<double> x ((size_t) (secs * sr), 0.0);
    for (double t0 = 0.0; t0 < secs - 0.4; t0 += spacing)
        for (size_t i = 0; i < (size_t) (0.4 * sr); ++i) { const double t = i / sr; x[(size_t) (t0 * sr) + i] += 0.7 * std::sin (6.2831853 * 55.0 * t) * std::exp (-t * 7.0); }
    return x;
}
static std::vector<double> run (const std::vector<double>& x, const std::vector<std::pair<int, float>>& set, anv::Dsp::View* vw = nullptr)
{
    float v[anv::kNumParams]; for (int i = 0; i < anv::kNumParams; ++i) v[i] = anv::kParams[i].def;
    for (auto& kv : set) v[kv.first] = kv.second;
    anv::Dsp d; d.prepare (48000.0); d.setParams (v);
    std::vector<double> y (x.size()); double o[8], in[2];
    for (size_t i = 0; i < x.size(); ++i) { in[0] = in[1] = x[i]; d.processMulti (in, 2, o); y[i] = o[0]; }
    if (vw) d.fillView (*vw);
    return y;
}
static double rms (const std::vector<double>& y, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < y.size(); ++i) s += y[i] * y[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }
static bool finite (const std::vector<double>& y) { for (double v : y) if (! std::isfinite (v)) return false; return true; }
int main()
{
    const double sr = 48000.0;
    const auto x = kicks (sr, 1.0, 3.5);
    using namespace anv;
    const auto base = run (x, {});
    check (finite (base), "default finite");
    // Intensity 0 with any weapon is the plain sound
    check (run (x, { { pWeapon, 5 } }) == base, "Intensity 0: every weapon leaves the sound as it is");
    // Intensity raises the hit
    const auto hi = run (x, { { pIntens, 100 } });
    check (finite (hi), "Intensity 100 finite");
    const size_t a = (size_t) (0.001 * sr), b = (size_t) (0.06 * sr);
    check (rms (hi, a, b) > 1.15 * rms (base, a, b), "Custom map: Intensity 100 makes the hit at least 1.2 dB louder");
    const auto mid = run (x, { { pIntens, 50 } });
    check (rms (mid, a, b) > rms (base, a, b) && rms (mid, a, b) < rms (hi, a, b), "Intensity 50 is between 0 and 100");
    // weapons differ
    const auto ex = run (x, { { pWeapon, 5 }, { pIntens, 100 } }), sw = run (x, { { pWeapon, 4 }, { pIntens, 100 } });
    double dd = 0; for (size_t i = 0; i < ex.size(); ++i) dd += std::abs (ex[i] - sw[i]);
    check (dd > 1.0, "Explosion and Sword maps sound different");
    check (rms (ex, (size_t) (0.2 * sr), (size_t) (0.4 * sr)) > rms (sw, (size_t) (0.2 * sr), (size_t) (0.4 * sr)), "Explosion keeps more of the tail than Sword");
    // a map's cells
    const auto lo = run (x, { { pIntens, 100 }, { pIgA0, -100 }, { pIgA1, -100 }, { pIgA2, -100 }, { pIgA3, -100 } });
    check (rms (lo, a, b) < rms (hi, a, b), "A negative Attack cell softens the hit");
    // Busy Mix: hits every 0.2 s, the tail of the low band gets shorter
    const auto fast = kicks (sr, 0.2, 4.0);
    const auto plain = run (fast, { { pSus0, 40 }, { pSus1, 40 } }), tight = run (fast, { { pSus0, 40 }, { pSus1, 40 }, { pBusy, 100 } });
    const size_t t0 = (size_t) (3.0 * sr);
    check (rms (tight, t0 + (size_t) (0.1 * sr), t0 + (size_t) (0.19 * sr)) < 0.85 * rms (plain, t0 + (size_t) (0.1 * sr), t0 + (size_t) (0.19 * sr)), "Busy Mix 100 shortens the tails of fast hits");
    // slow hits are left alone
    const auto slowP = run (x, { { pSus0, 40 }, { pSus1, 40 } }), slowT = run (x, { { pSus0, 40 }, { pSus1, 40 }, { pBusy, 100 } });
    check (rms (slowT, (size_t) (2.0 * sr + 0.1 * sr), (size_t) (2.0 * sr + 0.3 * sr)) > 0.8 * rms (slowP, (size_t) (2.0 * sr + 0.1 * sr), (size_t) (2.0 * sr + 0.3 * sr)), "Busy Mix leaves slow hits alone");
    Dsp::View vw; run (fast, { { pBusy, 100 }, { pIntens, 80 } }, &vw);
    check (vw.rate > 3.0f && vw.busyNorm > 0.3f && vw.intens > 0.7f, "the view reports the hit rate, the tightening and the Intensity");
    // 5.1 and presets do not blow up
    int bad = 0;
    for (const auto& p : presets()) { const auto y = run (x, p.values); if (! finite (y)) ++bad; }
    check (bad == 0, "every preset renders finite");
    std::printf (fails ? "%d FAILED\n" : "all passed (0 failed)\n", fails); return fails ? 1 : 0;
}
