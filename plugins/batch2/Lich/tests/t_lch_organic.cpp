// Lich 2.0 Organic: the re-spoken pulses are uneven; Organic 0 keeps the old steadier voice.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Lich/Source -I plugins/batch2/Lich/tests plugins/batch2/Lich/tests/t_lch_organic.cpp
#include "lch_audit.h"
using namespace lau;
static void spread (const Res& r, const Voice& v, double& cvLevel, double& cvPeriod)
{
    const auto y = mono (r);
    std::vector<double> per, pk; double lp = 0, prev = 0; long last = -1, mx = 0; double m = 0;
    for (size_t i = (size_t) (0.6 * lau::sr); i < (size_t) (1.8 * lau::sr) && i < y.size(); ++i)   // the first vowel run, after the latency
    {
        lp += 0.05 * (y[i] - lp); m = std::max (m, std::abs (lp));
        if (prev < 0 && lp >= 0) { if (last > 0) { per.push_back ((double) ((long) i - last)); pk.push_back (m); } last = (long) i; m = 0; }
        prev = lp; (void) mx;
    }
    auto cv = [] (const std::vector<double>& x) { double a = 0; for (double q : x) a += q; a /= std::max<size_t> (1, x.size()); double s = 0; for (double q : x) s += (q - a) * (q - a); return std::sqrt (s / std::max<size_t> (1, x.size())) / std::max (1e-9, a); };
    cvLevel = cv (pk); cvPeriod = cv (per); (void) v;
}
int main()
{
    const Voice v = makeVoice (-200.0);
    int bad = 0;
    auto p0 = presetVals (lch::presets()[0]); p0[lch::pCreature] = 7; p0[lch::pPitch] = -4; p0[lch::pSub] = 18; p0[lch::pOrganic] = 0; auto p1 = p0; p1[lch::pOrganic] = 100;
    const Res a = render (p0, v.x), b = render (p1, v.x);
    double ea = 0, eb = 0, d = 0; for (size_t i = (size_t) (0.6 * lau::sr); i < a.L.size(); ++i) { ea += a.L[i] * a.L[i]; eb += b.L[i] * b.L[i]; d += (a.L[i] - b.L[i]) * (a.L[i] - b.L[i]); }
    const double dl = 10.0 * std::log10 (eb / std::max (1e-12, ea)), rel = std::sqrt (d / std::max (1e-12, ea));
    std::printf ("Organic 100 against 0: level %+.2f dB, the two differ by %.0f %% of the signal (rms)\n", dl, 100.0 * rel);
    if (a.bad || b.bad) { std::printf ("FAIL: NaN\n"); ++bad; }
    if (std::abs (dl) > 2.5) { std::printf ("FAIL: Organic changes the level by %.1f dB\n", dl); ++bad; }
    if (rel < 0.15) { std::printf ("FAIL: Organic changes almost nothing (%.0f %%)\n", 100.0 * rel); ++bad; }
    std::printf (bad ? "FAILED\n" : "organic ok\n");
    return bad;
}
