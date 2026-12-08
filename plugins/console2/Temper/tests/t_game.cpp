// Material and Intensity layers on synthetic sound (not heard)
#include "TemperDsp.h"
#include <cstdio>
#include <numeric>
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }
static std::vector<double> hits (double sr, double secs)
{
    std::vector<double> x ((size_t) (secs * sr), 0.0); unsigned s = 9;
    for (double t0 = 0.1; t0 < secs - 0.4; t0 += 0.5)
        for (size_t i = 0; i < (size_t) (0.3 * sr); ++i) { s = s * 1664525u + 1013904223u; const double t = i / sr; x[(size_t) (t0 * sr) + i] += (0.6 * ((s >> 9) / 4194304.0 - 1.0) * std::exp (-t * 60.0) + 0.3 * std::sin (6.2831853 * 300.0 * t) * std::exp (-t * 9.0)); }
    return x;
}
static std::vector<double> run (const std::vector<double>& x, std::vector<std::pair<int, float>> set)
{
    float v[tpr::kNumParams]; for (int i = 0; i < tpr::kNumParams; ++i) v[i] = tpr::kParams[i].def;
    for (auto& kv : set) v[kv.first] = kv.second;
    tpr::Dsp d; d.prepare (48000.0); d.setParams (v);
    std::vector<double> y (x.size()); double o[8], in[2];
    for (size_t i = 0; i < x.size(); ++i) { in[0] = in[1] = x[i]; d.processMulti (in, 2, o); y[i] = o[0]; }
    return y;
}
static double bandRms (const std::vector<double>& y, double f, double bw)   // energy near f (a crude one-pole pair, enough to compare)
{
    sk::Biquad hp, lp; hp.highpass (48000.0, f / bw, 0.7071); lp.lowpass (48000.0, f * bw, 0.7071); double e = 0; for (double v : y) { const double z = lp.process (hp.process (v)); e += z * z; } return std::sqrt (e / y.size());
}
static bool finite (const std::vector<double>& y) { for (double v : y) if (! std::isfinite (v)) return false; return true; }
int main()
{
    using namespace tpr; const double sr = 48000.0; const auto x = hits (sr, 3.0);
    const auto base = run (x, { { pMode, mTransient } });
    check (run (x, { { pMode, mTransient }, { pMaterial, 2 }, { pMatAmount, 0 } }) == base, "Material at amount 0 is the plain sound");
    check (run (x, { { pMode, mTransient }, { pIntens, 100 }, { pLayStart1, 0 } }) == base, "Intensity 100 plays every stream");
    for (int m = 1; m <= 6; ++m)
    {
        const auto y = run (x, { { pMode, mTransient }, { pMaterial, (float) m }, { pMatAmount, 100 }, { pMatSize, 40 } });
        char buf[80]; std::snprintf (buf, sizeof buf, "material %d: finite, differs, level within 12 dB", m);
        double d = 0; for (size_t i = 0; i < y.size(); ++i) d += std::abs (y[i] - base[i]);
        const double rb = std::sqrt (std::inner_product (base.begin(), base.end(), base.begin(), 0.0) / base.size()), ry = std::sqrt (std::inner_product (y.begin(), y.end(), y.begin(), 0.0) / y.size());
        check (finite (y) && d > 1.0 && std::abs (20.0 * std::log10 (ry / rb)) < 12.0, buf);
    }
    // size moves the peaks: a small glass is brighter than a large one
    const auto big = run (x, { { pMode, mTransient }, { pMaterial, 5 }, { pMatAmount, 100 }, { pMatSize, 0 } }), small = run (x, { { pMode, mTransient }, { pMaterial, 5 }, { pMatAmount, 100 }, { pMatSize, 100 } });
    check (bandRms (small, 4000.0, 2.0) / bandRms (small, 300.0, 2.0) > bandRms (big, 4000.0, 2.0) / bandRms (big, 300.0, 2.0), "Size: small is brighter than large");
    const auto cloth = run (x, { { pMode, mTransient }, { pMaterial, 6 }, { pMatAmount, 100 } });
    check (bandRms (cloth, 6000.0, 1.5) < 0.5 * bandRms (base, 6000.0, 1.5), "Cloth takes the highs off");
    // the layers: at Intensity 20 stream 2 (tones) that comes in at 60 is silent
    const auto only = run (x, { { pMode, mTransient }, { pIntens, 20 }, { pLayStart1, 60 }, { pLayWidth, 20 } });
    const auto tonesGone = run (x, { { pMode, mTransient }, { streamParam (1, fMute), 1 } });
    double dd = 0, sc = 0; for (size_t i = 0; i < only.size(); ++i) { dd += std::abs (only[i] - tonesGone[i]); sc += std::abs (tonesGone[i]); }
    check (dd < 0.02 * sc, "Intensity 20: a stream that comes in at 60 is out");
    const auto mid = run (x, { { pMode, mTransient }, { pIntens, 50 }, { pLayStart1, 60 }, { pLayWidth, 20 } });
    double rm = 0, ro = 0, rf = 0; for (size_t i = 0; i < mid.size(); ++i) { rm += mid[i] * mid[i]; ro += only[i] * only[i]; rf += base[i] * base[i]; }
    check (rm > ro && rm < rf, "Intensity 50: the stream is part way in");
    // surround and presets
    int bad = 0; for (const auto& p : presets()) if (! finite (run (x, p.values))) ++bad;
    check (bad == 0, "every preset renders finite");
    std::printf (fails ? "%d FAILED\n" : "all passed (0 failed)\n", fails); return fails ? 1 : 0;
}
