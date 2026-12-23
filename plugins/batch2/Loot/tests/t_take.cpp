// What Loot's ARM keeps: silence gone at both ends, no clicks, the attack untouched, nothing of the next hit.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Loot/Source plugins/batch2/Loot/tests/t_take.cpp
#include "LootDsp.h"
#include <cstdio>
#include <functional>
#include <memory>
using namespace lot;
static int fails = 0;
static void check (bool ok, const char* w, double v) { printf ("  %s %s (%.4g)\n", ok ? "ok  " : "FAIL", w, v); if (! ok) ++fails; }
static std::vector<float> record (double sr, double secs, const std::function<double (double)>& x, double armAt, double* peak = nullptr)
{
    auto d = std::make_unique<Dsp>(); d->prepare (sr);
    std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    d->setParams (p.data()); double o[8];
    for (int i = 0; i < (int) (secs * sr); ++i) { if (i == (int) (armAt * sr)) d->command (cmdArm); const double y = x (i / sr); d->process (y, y, o); }
    if (peak) *peak = d->memMeta()[1];
    return { d->memAudio().begin(), d->memAudio().begin() + (int) d->memMeta()[0] };
}
// the loudest thing above 4 kHz in the last 15 ms (silence after the file), in dB under the sound's peak
static double endClick (const std::vector<float>& a, double sr, bool start = false)
{
    if (a.empty()) return 99;
    const int w = (int) (0.015 * sr), n = (int) a.size(), pad = (int) (0.005 * sr); const double k = 1.0 - std::exp (-6.283185307179586 * 4000.0 / sr);
    double pk = 1e-12, e = 0, z[4] = {}; for (float x : a) pk = std::max (pk, (double) std::abs (x));
    for (int i = -pad; i < n + pad; ++i) { double x = i >= 0 && i < n ? a[(size_t) i] : 0.0; for (double& q : z) { q += (x - q) * k; x -= q; } if (start ? i < w : i > n - w) e = std::max (e, std::abs (x)); }
    return 20 * std::log10 (e / pk + 1e-12);
}
int main()
{
    const double pi2 = 6.283185307179586;
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        printf ("%.0f Hz\n", sr);
        auto hit = [&] (double u, double f, double d) { return u < 0 ? 0.0 : 0.6 * std::cos (pi2 * f * u) * std::exp (-u * d); };
        { const auto t = record (sr, 3, [&] (double x) { return hit (x - 1, 200, 12); }, 0.5);
          check (t.size() / sr > 0.4 && t.size() / sr < 0.60, "a ringing hit: length", t.size() / sr);
          check (endClick (t, sr) < -60, "  end click, dB", endClick (t, sr));
          double err = 1e9; for (size_t off = 0; off < (size_t) (0.02 * sr) && off < t.size(); ++off) { double e = 0; for (int i = 0; i < (int) (0.05 * sr); ++i) e = std::max (e, std::abs (t[off + (size_t) i] - hit (i / sr, 200, 12))); err = std::min (err, e); }
          check (err < 1e-3, "  its attack is untouched: largest error", err); }
        for (double g : { 1.0, 1.5 })
        { double pk = 0; const auto t = record (sr, 3, [&] (double x) { return hit (x - 1, 200, 4) * 0.6 + g * hit (x - 1.35, 900, 4); }, 0.5, &pk);
          check (t.size() / sr > 0.33 && t.size() / sr < 0.357, "stops before the next hit (0.35 s later): length", t.size() / sr);
          check (endClick (t, sr) < -60, "  end click, dB", endClick (t, sr));
          check (std::abs (pk - 0.36) < 0.01, "  peak is this hit's own", pk); }
        { const auto t = record (sr, 4, [&] (double x) { return x < 1 ? 0.0 : 0.4 * std::sin (pi2 * 110 * x); }, 0.5);
          check (endClick (t, sr) < -60, "a tone cut at 1.5 s: end click, dB", endClick (t, sr)); }
        { const auto t = record (sr, 4, [&] (double x) { return x < 1 ? 0.0 : 0.4 * std::sin (pi2 * 110 * x); }, 1.05);
          if (! t.empty()) check (endClick (t, sr, true) < -60, "armed in the middle of a tone: start click, dB", endClick (t, sr, true)); else printf ("       armed in a steady tone: waits for the next hit\n"); }
    }
    printf ("\n%d failed\n", fails); return fails ? 1 : 0;
}
