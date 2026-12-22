// Health and Hit Reaction on synthetic sound (not heard)
#include "FrayDsp.h"
#include <cstdio>
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }
static std::vector<double> tone (double sr, double secs) { std::vector<double> x ((size_t) (secs * sr)); for (size_t i = 0; i < x.size(); ++i) x[i] = 0.3 * std::sin (6.2831853 * 220.0 * i / sr) + 0.1 * std::sin (6.2831853 * 1500.0 * i / sr); return x; }
static std::vector<double> run (const std::vector<double>& x, std::vector<std::pair<int, float>> set, int fireAt = -1, fry::Dsp::View* vw = nullptr)
{
    float v[fry::kNumParams]; for (int i = 0; i < fry::kNumParams; ++i) v[i] = fry::kParams[i].def;
    for (auto& kv : set) v[kv.first] = kv.second;
    fry::Dsp d; d.prepare (48000.0); d.setParams (v);
    std::vector<double> y (x.size()); double o[8], in[2];
    for (size_t i = 0; i < x.size(); ++i) { if ((int) i == fireAt) d.command (0); in[0] = in[1] = x[i]; d.processMulti (in, 2, o); y[i] = o[0]; }
    if (vw) d.fillView (*vw);
    return y;
}
static double rms (const std::vector<double>& y, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < y.size(); ++i) s += y[i] * y[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }
static double thd (const std::vector<double>& y, size_t a, size_t b) { // energy not at 220 Hz or 1500 Hz harmonics' fundamentals, crude: compare to a sine fit
    double c = 0, s = 0, e = 0; const double w = 6.2831853 * 220.0 / 48000.0; for (size_t i = a; i < b; ++i) { c += y[i] * std::cos (w * i); s += y[i] * std::sin (w * i); e += y[i] * y[i]; }
    const size_t n = b - a; const double fund = 2.0 * (c * c + s * s) / ((double) n * n) * n * 0.5; return std::max (0.0, 1.0 - fund / std::max (1e-12, e)); }
static bool finite (const std::vector<double>& y) { for (double v : y) if (! std::isfinite (v)) return false; return true; }
int main()
{
    using namespace fry; const double sr = 48000.0; const auto x = tone (sr, 3.0);
    const auto base = run (x, {});
    check (run (x, { { pHealth, 100 } }) == base, "Health 100: the sound is untouched");
    check (run (x, { { pHealth, 100 }, { pHDrive, 100 }, { pHTrem, 100 }, { pHOut, -12 }, { pHTrMode, 8 } }) == base, "Health 100 ignores the other Health dials");
    const auto dead = run (x, { { pMode0, 8 }, { pHealth, 0 }, { pHDrive, 100 }, { pHGlide, 20 } });
    const auto clean = run (x, { { pMode0, 8 } });
    check (finite (dead), "Health 0 finite");
    check (thd (dead, (size_t) (2.0 * sr), (size_t) (2.5 * sr)) > thd (clean, (size_t) (2.0 * sr), (size_t) (2.5 * sr)) + 0.02, "Health 0 distorts more than clean");
    const auto trem = run (x, { { pHealth, 0 }, { pHDrive, 0 }, { pHTrem, 100 }, { pHRate, 0 }, { pTrRate, 6 }, { pHGlide, 20 }, { pHOut, 0 } });
    double mn = 1e9, mx = 0; for (size_t i = (size_t) (1.0 * sr); i + 1200 < trem.size(); i += 1200) { const double r = rms (trem, i, i + 1200); mn = std::min (mn, r); mx = std::max (mx, r); }
    check (mx > 2.0 * mn, "Health 0 brings a tremolo in (the level swings)");
    const auto lo = run (x, { { pHealth, 0 }, { pHDrive, 0 }, { pHTrem, 0 }, { pHOut, -12 }, { pHGlide, 20 } });
    check (rms (lo, (size_t) (2 * sr), (size_t) (2.5 * sr)) < 0.3 * rms (base, (size_t) (2 * sr), (size_t) (2.5 * sr)), "Health 0 with -12 dB lowers the level by 12 dB");
    // glide: a drop while it plays is still near clean right after (the first setting is taken at once)
    auto drop = [&] (float glide)
    {
        float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        v[pMode0] = 8; v[pHDrive] = 100; v[pHGlide] = glide; Dsp d; d.prepare (sr); d.setParams (v); std::vector<double> y (x.size()); double o[8], in[2];
        for (size_t i = 0; i < x.size(); ++i) { if (i == 48000) { v[pHealth] = 0; d.setParams (v); } in[0] = in[1] = x[i]; d.processMulti (in, 2, o); y[i] = o[0]; }
        return y;
    };
    check (thd (drop (3000), (size_t) (1.05 * sr), (size_t) (1.15 * sr)) < thd (drop (20), (size_t) (1.05 * sr), (size_t) (1.15 * sr)), "A long Health Glide moves slowly");
    // Hit reaction: FIRE adds drive that dies away
    const auto hit = run (x, { { pMode0, 8 }, { pHitAmt, 100 }, { pHitTime, 400 }, { pHitThr, 0 } }, (int) (1.0 * sr));
    const double d0 = thd (hit, (size_t) (1.0 * sr + 100), (size_t) (1.0 * sr + 2400)), d1 = thd (hit, (size_t) (1.8 * sr), (size_t) (2.0 * sr)), dBase = thd (clean, (size_t) (1.0 * sr + 100), (size_t) (1.0 * sr + 2400));
    check (d0 > dBase + 0.02, "FIRE: the burst distorts at the start");
    const double d1c = thd (clean, (size_t) (1.8 * sr), (size_t) (2.0 * sr));
    check (d1 < d1c + 0.01, "FIRE: the burst dies away");
    check (run (x, { { pHitAmt, 0 } }, (int) (1.0 * sr)) == base, "Hit Burst 0: FIRE does nothing");
    // transient trigger
    auto xs = tone (sr, 3.0); for (size_t i = 0; i < xs.size(); ++i) xs[i] *= i < (size_t) (1.0 * sr) ? 0.02 : 1.0;
    Dsp::View vw; run (xs, { { pHitAmt, 100 }, { pHitTime, 500 }, { pHitThr, -20 } }, -1, &vw);
    const auto hits = run (xs, { { pMode0, 8 }, { pHitAmt, 100 }, { pHitTime, 400 }, { pHitThr, -20 } });
    check (finite (hits) && thd (hits, (size_t) (1.0 * sr + 100), (size_t) (1.0 * sr + 2400)) > thd (run (xs, { { pMode0, 8 } }), (size_t) (1.0 * sr + 100), (size_t) (1.0 * sr + 2400)) + 0.01, "a sudden loud sound starts a burst by itself");
    check (std::isfinite (vw.sev) && vw.trModeNow >= 0, "the view fills");
    int bad = 0; for (const auto& p : presets()) if (! finite (run (x, p.values))) ++bad;
    check (bad == 0, "every preset renders finite");
    std::printf (fails ? "%d FAILED\n" : "all passed (0 failed)\n", fails); return fails ? 1 : 0;
}
