// Slider sweep: every control moved alone from the default to its low and high end, on steady white noise and on pulsed white noise.
// Reports what each does (level, spectral shape, crest, loudness range, hit front and tail) and flags a control that does under 1 dB.
#include "vsl_audit.h"
using namespace vslaudit;
static std::vector<double> mk (bool pulsed)
{
    Noise n (7); std::vector<double> v ((size_t) (kSec * SR));
    for (size_t i = 0; i < v.size(); ++i)
    {
        double e = 1.0;
        if (pulsed) { const double t = std::fmod ((double) i / SR, 0.5); e = 0.03 + (t < 0.3 ? std::exp (-t / 0.06) : 0.0); }
        v[i] = n.bip() * e;
    }
    normalise (v, -20.0); return v;
}
struct R { double loud, shape, crest, range, tr, tl; };
static R run (const std::vector<float>& p, const std::vector<double>& x, const std::vector<double>& ref)
{
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setOutput (sk::OutMode::stereo, 0); d->setParams (p.data());
    std::vector<double> y (x.size()); double o[8];
    for (size_t i = 0; i < x.size(); ++i) { d->process (x[i], x[i], o); y[i] = o[0]; }
    double pi[kBands], po[kBands]; bandPower (ref, pi); bandPower (y, po);
    double ti = 0, to = 0; for (int b = 0; b < kBands; ++b) { ti += pi[b]; to += po[b]; }
    double s = 0; int n = 0; for (int b = 0; b < kBands; ++b) { if (pi[b] < ti * 1e-5) continue; const double dl = 10 * std::log10 (std::max (po[b], 1e-30) / pi[b]) - 10 * std::log10 (to / ti); s += dl * dl; ++n; }
    R r; r.loud = dB (rmsOf (y) / rmsOf (ref)); r.shape = std::sqrt (s / std::max (n, 1));
    r.crest = dB (peakOf (y) / rmsOf (y)) - dB (peakOf (ref) / rmsOf (ref)); r.range = rangeOf (y) - rangeOf (ref);
    double a, b, a0, b0; envShape (y, a, b); envShape (ref, a0, b0); r.tr = a - a0; r.tl = b - b0; return r;
}
int main()
{
    const std::vector<double> sig[2] = { mk (false), mk (true) };
    std::vector<float> def (kNumParams); for (int i = 0; i < kNumParams; ++i) def[(size_t) i] = kParams[i].def;
    printf ("%-14s %6s | steady: level shape | pulsed: level shape crest range front tail\n", "control", "value");
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& pi = kParams[i]; if (i == pListen || i == pMaterials || i == pMaterial) continue;
        float vals[2] = { pi.lo, pi.hi }; if (pi.kind != 0 && pi.numChoices > 0) vals[1] = (float) (pi.numChoices - 1);
        for (int k = 0; k < 2; ++k)
        {
            auto p = def; p[(size_t) i] = vals[k];
            const R a = run (p, sig[0][0] != 0 ? sig[0] : sig[0], sig[0]), b = run (p, sig[1], sig[1]);
            const double big = std::max ({ std::abs (a.loud), a.shape, std::abs (b.loud), b.shape, std::abs (b.crest), std::abs (b.range), std::abs (b.tr), std::abs (b.tl) });
            printf ("%-14s %6.1f | %6.1f %5.1f | %6.1f %5.1f %5.1f %5.1f %5.1f %5.1f %s\n", pi.name, vals[k], a.loud, a.shape, b.loud, b.shape, b.crest, b.range, b.tr, b.tl, big < 1.0 ? "  <-- under 1 dB" : "");
        }
    }
}
