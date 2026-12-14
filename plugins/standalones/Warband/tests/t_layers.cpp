// Warband: layer solo / mute / level / tone and Duck (offline, no JUCE)
#include "WarbandDsp.h"
#include <cstdio>
using namespace wb;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct Run { std::vector<double> l; };
static std::vector<double> run (const float* preset, const float* lay, double duckAmt, double duckRel, const std::vector<double>& in, bool stereoCheck = false)
{
    const double sr = 48000;
    WarbandDsp d; d.prepare (sr); d.regenerate (5);
    float pre[3] = {0,0,0}, post[3] = {0,0,0};
    d.setOutput (sk::OutMode::stereo, 0.3, 0.3); d.setTone (pre, post, 0.0, 0.0);
    d.setParams (preset);
    float neutral[20] = {}; if (! lay) lay = neutral;
    d.setLayers (lay); d.setDuck (duckAmt, duckRel);
    std::vector<double> out (in.size()); double o[sk::MaxOut];
    for (size_t i = 0; i < in.size(); ++i) { d.process (in[i], in[i], o); out[i] = o[0]; if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) { ++fails; std::printf ("NaN\n"); return out; } }
    (void) stereoCheck;
    return out;
}
static double rms (const std::vector<double>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += x[i] * x[i]; return std::sqrt (s / (b - a)); }
static double db (double x) { return 20 * std::log10 (x + 1e-12); }

int main()
{
    const double sr = 48000;
    std::mt19937 r (9); std::uniform_real_distribution<double> u (-1, 1);
    std::vector<double> noise ((size_t) (sr * 3));
    for (auto& x : noise) x = 0.3 * u (r);

    // a preset with every layer present
    float P[kNumParams]; for (int i = 0; i < kNumParams; ++i) P[i] = kParams[i].def;
    P[pSize] = 40; P[pDeep] = 50; P[pGiants] = 60; P[pOctUp] = 60; P[pReverb] = 0; P[pEcho] = 0; P[pDry] = 0; P[pCeiling] = 0; P[pGrit] = 0;
    const size_t a = (size_t) (sr * 1.0), b = (size_t) (sr * 3.0);

    auto base = run (P, nullptr, 0, 250, noise);
    const double rAll = rms (base, a, b);

    float L[20] = {};
    double solo[4];
    for (int l = 0; l < 4; ++l)
    {
        for (auto& x : L) x = 0; L[l * 5 + lySolo] = 1;
        auto o = run (P, L, 0, 250, noise); solo[l] = rms (o, a, b);
        std::printf ("solo %-9s %.1f dB re all\n", kLayerNames[l], db (solo[l] / rAll));
        CHECK (solo[l] < rAll, "solo of %s not quieter than everything", kLayerNames[l]);
        CHECK (solo[l] > 0.0005, "solo of %s is silent", kLayerNames[l]);
    }
    // the layers add up to about the whole (power)
    { double p = 0; for (double x : solo) p += x * x; std::printf ("sum of solos %.1f dB re all\n", 10 * std::log10 (p / (rAll * rAll))); }

    // mute all but one = solo of that one
    { for (auto& x : L) x = 0; L[0 * 5 + lyMute] = 1; L[1 * 5 + lyMute] = 1; L[2 * 5 + lyMute] = 1;
      auto o = run (P, L, 0, 250, noise); CHECK (std::abs (db (rms (o, a, b) / solo[3])) < 0.05, "mute of three layers differs from solo of the fourth: %.2f dB", db (rms (o, a, b) / solo[3])); }
    // mute everything: silence
    { for (int l = 0; l < 4; ++l) L[l * 5 + lyMute] = 1; auto o = run (P, L, 0, 250, noise); CHECK (rms (o, a, b) < 1e-9, "all muted is not silent: %g", rms (o, a, b)); }

    // level: +6 dB on the army layer solo
    { for (auto& x : L) x = 0; L[lySolo] = 1; L[lyLevel] = 6; auto o = run (P, L, 0, 250, noise); std::printf ("army solo +6 dB: %+.2f dB vs army solo\n", db (rms (o, a, b) / solo[0])); CHECK (std::abs (db (rms (o, a, b) / solo[0]) - 6.0) < 0.1, "level"); }
    // tone: low -12 on giants (solo), high -12 on octave up (solo): spectral change
    auto band = [&] (const std::vector<double>& x, double f0, double f1)
    {
        double s = 0; for (double f = f0; f < f1; f *= 1.12) { double re = 0, im = 0; for (size_t i = a; i < a + 48000; ++i) { re += x[i] * std::cos (2 * M_PI * f * i / sr); im += x[i] * std::sin (2 * M_PI * f * i / sr); } s += re * re + im * im; } return s; };
    for (int l : { 0, 2 })
    {
        for (auto& x : L) x = 0; L[l * 5 + lySolo] = 1; auto flat = run (P, L, 0, 250, noise);
        L[l * 5 + lyLow] = -12; auto cut = run (P, L, 0, 250, noise);
        std::printf ("%s solo, Low -12: 60-200 Hz %+.1f dB, 1-3 kHz %+.1f dB\n", kLayerNames[l], 10 * std::log10 (band (cut, 60, 200) / band (flat, 60, 200)), 10 * std::log10 (band (cut, 1000, 3000) / band (flat, 1000, 3000)));
        CHECK (10 * std::log10 (band (cut, 60, 200) / band (flat, 60, 200)) < -4, "low cut of %s too weak", kLayerNames[l]);
        L[l * 5 + lyLow] = 0; L[l * 5 + lyHigh] = -12; auto hc = run (P, L, 0, 250, noise);
        std::printf ("%s solo, High -12: 5-10 kHz %+.1f dB, 200-800 Hz %+.1f dB\n", kLayerNames[l], 10 * std::log10 (band (hc, 5000, 10000) / band (flat, 5000, 10000)), 10 * std::log10 (band (hc, 200, 800) / band (flat, 200, 800)));
    }

    // switching solo on and off mid-stream: no click (largest sample step vs the same without the switch)
    {
        const double sr_ = sr; WarbandDsp d; d.prepare (sr_); d.regenerate (5);
        float pre[3] = {0,0,0}, post[3] = {0,0,0}; d.setOutput (sk::OutMode::stereo, 0.3, 0.3); d.setTone (pre, post, 0.0, 0.0); d.setParams (P);
        float Z[20] = {}, S[20] = {}; S[lySolo] = 1; d.setLayers (Z); d.setDuck (0, 250);
        double o[sk::MaxOut], prev = 0, worst = 0, worstBase = 0;
        for (size_t i = 0; i < noise.size(); ++i)
        {
            if (i == (size_t) sr) d.setLayers (S);
            if (i == (size_t) (sr * 2)) d.setLayers (Z);
            d.process (noise[i], noise[i], o);
            if (i > 2000) { const double st = std::abs (o[0] - prev); if (i > (size_t) sr - 200 && i < (size_t) sr + 2000) worst = std::max (worst, st); else if (i > (size_t) sr + 5000 && i < (size_t) sr + 7000) worstBase = std::max (worstBase, st); }
            prev = o[0];
        }
        std::printf ("largest step at the solo switch %.4f, in steady sound %.4f\n", worst, worstBase);
        CHECK (worst < 3.0 * worstBase + 0.01, "click at the solo switch");
    }

    // Duck: a burst of "dry" input (the input itself) ducks a steady army tail. Input: speech-like bursts, then silence.
    {
        std::vector<double> in ((size_t) (sr * 4), 0.0);
        for (size_t i = 0; i < (size_t) (sr * 1.0); ++i) in[i] = 0.4 * u (r);          // sound for 1 s
        float R[kNumParams]; for (int i = 0; i < kNumParams; ++i) R[i] = P[i]; R[pReverb] = 40; R[pDecay] = 3.0f; R[pEcho] = 30;
        auto off = run (R, nullptr, 0.0, 250, in), on = run (R, nullptr, 1.0, 250, in);
        const size_t t0 = (size_t) (sr * 0.4), t1 = (size_t) (sr * 0.9), t2 = (size_t) (sr * 1.5), t3 = (size_t) (sr * 2.0);
        std::printf ("Duck 100: army while input plays %.1f dB, 0.5-1 s after it stops %.1f dB, 1-1.5 s %.1f dB\n", db (rms (on, t0, t1) / rms (off, t0, t1)), db (rms (on, (size_t) (sr * 1.1), t2) / rms (off, (size_t) (sr * 1.1), t2)), db (rms (on, t2, t3) / rms (off, t2, t3)));
        CHECK (db (rms (on, t0, t1) / rms (off, t0, t1)) < -12, "duck too weak while playing");
        CHECK (db (rms (on, (size_t) (sr * 2.5), (size_t) (sr * 3.5)) / rms (off, (size_t) (sr * 2.5), (size_t) (sr * 3.5))) > -0.5, "duck stays on after the input stops");
        auto half = run (R, nullptr, 0.5, 250, in);
        std::printf ("Duck 50: %.1f dB while playing\n", db (rms (half, t0, t1) / rms (off, t0, t1)));
        // quiet input after loud: the ducking follows level; a constant quiet room tone ducks nothing much
        std::vector<double> quiet ((size_t) (sr * 3), 0.0); for (auto& x : quiet) x = 0.001 * u (r);
        auto qo = run (R, nullptr, 0, 250, quiet), qd = run (R, nullptr, 1.0, 250, quiet);
        std::printf ("Duck 100 on a -60 dB noise floor: %.2f dB\n", db (rms (qd, (size_t) (sr * 1.5), (size_t) (sr * 3)) / rms (qo, (size_t) (sr * 1.5), (size_t) (sr * 3))));
        CHECK (std::abs (db (rms (qd, (size_t) (sr * 1.5), (size_t) (sr * 3)) / rms (qo, (size_t) (sr * 1.5), (size_t) (sr * 3)))) < 1.0, "duck reacts to a noise floor");
    }
    std::printf (fails ? "%d FAILS\n" : "all checks pass\n", fails);
    return fails != 0;
}
