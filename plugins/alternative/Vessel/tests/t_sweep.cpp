// Slider sweep: every control moved alone from the default to its low and high end, on steady white noise and on pulsed white noise.
// Reports what each does (level, spectral shape, crest, loudness range, hit front and tail) and flags a control that does under 1 dB.
#include "vsl_audit.h"
using namespace vslaudit;
static std::vector<double> mk (int kind)
{
    Noise n (7); std::vector<double> v ((size_t) (kSec * SR));
    for (size_t i = 0; i < v.size(); ++i)
    {
        double e = 1.0;
        if (kind == 1) { const double t = std::fmod ((double) i / SR, 0.5); e = 0.03 + (t < 0.3 ? std::exp (-t / 0.06) : 0.0); }
        v[i] = n.bip() * e;
        if (kind == 2) { const double t = (double) i / SR; v[i] = 0.25 * v[i] + 0.5 * std::sin (6.2832 * 220 * t) + 0.5 * std::sin (6.2832 * 880 * t) + 0.5 * std::sin (6.2832 * 2700 * t); }
    }
    normalise (v, -20.0); return v;
}
struct R { double loud, shape, crest, range, tr, tl; };
static std::vector<double> render (const std::vector<float>& p, const std::vector<double>& x)
{
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setOutput (sk::OutMode::stereo, 0); d->setParams (p.data());
    std::vector<double> y (x.size()); double o[8];
    for (size_t i = 0; i < x.size(); ++i) { d->process (x[i], x[i], o); y[i] = o[0]; }
    return y;
}
// how far y is from the reference render (the same control at its default), not from the input
static R diff (const std::vector<double>& y, const std::vector<double>& ref)
{
    double pi[kBands], po[kBands]; bandPower (ref, pi); bandPower (y, po);
    double ti = 0, to = 0; for (int b = 0; b < kBands; ++b) { ti += pi[b]; to += po[b]; }
    double s = 0; int n = 0; for (int b = 0; b < kBands; ++b) { if (pi[b] < ti * 1e-5) continue; const double dl = 10 * std::log10 (std::max (po[b], 1e-30) / pi[b]) - 10 * std::log10 (to / ti); s += dl * dl; ++n; }
    R r; r.loud = dB (rmsOf (y) / rmsOf (ref)); r.shape = std::sqrt (s / std::max (n, 1));
    r.crest = dB (peakOf (y) / rmsOf (y)) - dB (peakOf (ref) / rmsOf (ref)); r.range = rangeOf (y) - rangeOf (ref);
    double a, b, a0, b0; envShape (y, a, b); envShape (ref, a0, b0); r.tr = a - a0; r.tl = b - b0; return r;
}
int main (int argc, char**)
{
    if (argc > 1)
    {
        // the tank's wall controls, at values that are not their off state, on noise with three tones, Tame and Emphasize
        const auto x = mk (2); std::vector<float> d (kNumParams); for (int i = 0; i < kNumParams; ++i) d[(size_t) i] = kParams[i].def;
        struct T { const char* n; int p; float v; } ts[] = { { "Extra Wall 880", pWall3, 880 }, { "Extra Wall 1000", pWall3, 1000 }, { "Wall Height 10", pWallHeight, 10 }, { "Wall Height 0", pWallHeight, 0 }, { "Wall Leak 0", pWallLeak, 0 }, { "Walls off", pWalls, 0 }, { "Bands 64", pBands, 1 } };
        for (float amt : { -80.0f, 80.0f }) for (auto& t : ts) { auto b = d; b[pAmount] = amt; b[pRange] = 30; b[pThreshold] = 1; const auto ref = render (b, x); auto q = b; q[(size_t) t.p] = t.v; const R r = diff (render (q, x), ref); printf ("Amount %4.0f  %-16s level %5.2f shape %5.2f crest %5.2f\n", amt, t.n, r.loud, r.shape, r.crest); }
        return 0;
    }
    const std::vector<double> sig[3] = { mk (0), mk (1), mk (2) };
    std::vector<float> def (kNumParams); for (int i = 0; i < kNumParams; ++i) def[(size_t) i] = kParams[i].def;
    // context B: every stage engaged a little, so a control that only works behind another one (thresholds, speeds, zones, walls) has something to act on
    std::vector<float> ctx = def; ctx[pSquash] = 60; ctx[pDynThresh] = -30; ctx[pLoudness] = 30; ctx[pHeat] = 30; ctx[pSizzle] = 30; ctx[pHush] = 30; ctx[pAmount] = 60; ctx[pSplash] = 30; ctx[pPool] = 30;
    std::vector<float> tame = def; tame[pAmount] = -80;
    const std::vector<float>* base[3] = { &def, &ctx, &tame }; const char* bn[3] = { "default", "engaged", "tame" };
    printf ("change against the same patch with the control at its default (dB); worst of steady and pulsed noise\ncontrol         value | context  level shape crest range front tail  verdict\n");
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& pi = kParams[i]; if (i == pListen || i == pMaterials || i == pMaterial) continue;
        float vals[2] = { pi.lo, pi.hi }; if (pi.kind != 0 && pi.numChoices > 0) vals[1] = (float) (pi.numChoices - 1);
        double best[2][3] = {};   // [value][context] the biggest change
        for (int k = 0; k < 2; ++k)
            for (int c = 0; c < 3; ++c)
            {
                R w {}; auto mx = [] (double a, double b) { return std::max (std::abs (a), std::abs (b)); };
                for (int sgn = 0; sgn < 3; ++sgn)
                {
                    const auto ref = render (*base[c], sig[sgn]); auto p = *base[c]; p[(size_t) i] = vals[k];
                    if (p[(size_t) i] == (*base[c])[(size_t) i]) continue;
                    const R r = diff (render (p, sig[sgn]), ref);
                    w.loud = mx (w.loud, r.loud); w.shape = mx (w.shape, r.shape); w.crest = mx (w.crest, r.crest); w.range = mx (w.range, r.range); w.tr = mx (w.tr, r.tr); w.tl = mx (w.tl, r.tl);
                }
                const double big = std::max ({ w.loud, w.shape, w.crest, w.range, w.tr, w.tl });
                best[k][c] = big;
                printf ("%-14s %6.1f | %-8s %5.1f %5.1f %5.1f %5.1f %5.1f %5.1f %s\n", pi.name, vals[k], bn[c], w.loud, w.shape, w.crest, w.range, w.tr, w.tl, big < 1.0 ? "  weak" : "");
            }
        const double top = std::max ({ best[0][0], best[0][1], best[0][2], best[1][0], best[1][1], best[1][2] });
        if (top < 1.0) printf ("  >>> %s does under 1 dB at either end in any context\n", pi.name);
    }
}
