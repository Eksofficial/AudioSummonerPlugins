// Warband: how clean is one voice with every control at zero? (offline, no JUCE)
#include "WarbandDsp.h"
#include <cstdio>
#include <cstring>
using namespace wb;

static std::vector<double> render (WarbandDsp& d, const std::vector<double>& in)
{
    std::vector<double> out (in.size());
    double o[sk::MaxOut];
    for (size_t i = 0; i < in.size(); ++i) { d.process (in[i], in[i], o); out[i] = o[0]; }
    return out;
}
static void zeroParams (float* v)
{
    for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].lo;
    v[pSize] = 1; v[pVoiceSize] = 0; v[pMakeup] = 0; v[pLevel] = 0; v[pDry] = 0; v[pCeiling] = 0; v[pDecay] = 1.0f; v[pBands] = 1; v[pChantGroups] = 1; v[pSwarmDepth] = 6; v[pEchoTime] = 280;
}
// level of one frequency in a signal
static double bin (const std::vector<double>& x, size_t a, size_t b, double f, double sr)
{
    double re = 0, im = 0;
    for (size_t i = a; i < b; ++i) { double w = 0.5 - 0.5 * std::cos (2 * M_PI * (i - a) / (b - a)); re += w * x[i] * std::cos (2 * M_PI * f * i / sr); im += w * x[i] * std::sin (2 * M_PI * f * i / sr); }
    return 2 * std::sqrt (re * re + im * im) / ((b - a) * 0.5);
}
int main (int argc, char** argv)
{
    const double sr = 48000;
    float v[kNumParams]; zeroParams (v);
    float pre[3] = {0,0,0}, post[3] = {0,0,0};
    for (double amp : { 0.1, 0.5, 0.9 })
    {
        WarbandDsp d; d.prepare (sr); d.regenerate (1);
        d.setOutput (sk::OutMode::stereo, 0.0, 0.0); d.setTone (pre, post, 0.0, 0.0); d.setParams (v);
        const double f0 = 1000;
        std::vector<double> in ((size_t) (sr * 2));
        for (size_t i = 0; i < in.size(); ++i) in[i] = amp * std::sin (2 * M_PI * f0 * i / sr);
        auto out = render (d, in);
        const size_t a = (size_t) (sr * 1.0), b = (size_t) (sr * 1.5);
        const double fund = bin (out, a, b, f0, sr);
        double harm = 0; for (int k = 2; k <= 9; ++k) harm += std::pow (bin (out, a, b, f0 * k, sr), 2);
        std::printf ("sine 1k amp %.2f: out %.3f (%.2f dB), harmonics 2..9 at %.1f dB re fundamental\n", amp, fund, 20 * std::log10 (fund / amp), 10 * std::log10 (harm + 1e-30) - 20 * std::log10 (fund));
    }
    // frequency response with noise-like sweep: tones
    {
        WarbandDsp d; d.prepare (sr); d.regenerate (1);
        d.setOutput (sk::OutMode::stereo, 0.0, 0.0); d.setTone (pre, post, 0.0, 0.0); d.setParams (v);
        std::printf ("response at 0.1 amp (dB):");
        for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 3000.0, 6000.0, 10000.0, 15000.0 })
        {
            WarbandDsp e; e.prepare (sr); e.regenerate (1);
            e.setOutput (sk::OutMode::stereo, 0.0, 0.0); e.setTone (pre, post, 0.0, 0.0); e.setParams (v);
            std::vector<double> in ((size_t) (sr * 1.5));
            for (size_t i = 0; i < in.size(); ++i) in[i] = 0.1 * std::sin (2 * M_PI * f * i / sr);
            auto o = render (e, in);
            std::printf (" %g:%.1f", f, 20 * std::log10 (bin (o, (size_t) sr, (size_t) (sr * 1.4), f, sr) / 0.1));
        }
        std::printf ("\n");
    }
    // impulse: where does the click come out, and how much is left of it
    {
        WarbandDsp d; d.prepare (sr); d.regenerate (1);
        d.setOutput (sk::OutMode::stereo, 0.0, 0.0); d.setTone (pre, post, 0.0, 0.0); d.setParams (v);
        std::vector<double> in ((size_t) (sr * 1.0), 0.0); in[(size_t) (sr * 0.3)] = 0.5;
        auto o = render (d, in);
        double pk = 0; size_t pi_ = 0; for (size_t i = 0; i < o.size(); ++i) if (std::abs (o[i]) > pk) { pk = std::abs (o[i]); pi_ = i; }
        double e = 0, e2 = 0; for (size_t i = 0; i < o.size(); ++i) { e += o[i]*o[i]; if (i < pi_ - 5 || i > pi_ + 5) e2 += o[i]*o[i]; }
        std::printf ("impulse 0.5 at %.1f ms: peak %.3f at %.2f ms later; energy outside +-5 samples of the peak: %.1f%% of total\n", 300.0, pk, (pi_ - sr*0.3) / sr * 1000, 100 * e2 / e);
        int n = 0; for (size_t i = 0; i < o.size() && n < 8; ++i) if (std::abs (o[i]) > 0.1 * pk && (i + 1 >= o.size() || true)) { if (i > 0 && std::abs (o[i-1]) > 0.1*pk) continue; std::printf ("  echo at %.2f ms level %.3f\n", (i - sr*0.3)/sr*1000, o[i]); ++n; }
    }
}
