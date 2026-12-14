// Warband: Clean Voices and Clean Echo, old blend against the new (offline, no JUCE)
#include "WarbandDsp.h"
#include <cstdio>
using namespace wb;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double sr = 48000;

static std::vector<double> run (const float* P, bool cleanV, bool cleanE, const std::vector<double>& in, unsigned seed = 5)
{
    WarbandDsp d; d.prepare (sr); d.regenerate (seed);
    float pre[3] = {0,0,0}, post[3] = {0,0,0}, lay[20] = {};
    d.setOutput (sk::OutMode::stereo, 0.3, 0.3); d.setTone (pre, post, 0.0, 0.0);
    d.setLayers (lay); d.setDuck (0, 250); d.setClean (cleanV, cleanE); d.setParams (P);
    std::vector<double> out (in.size()); double o[sk::MaxOut];
    for (size_t i = 0; i < in.size(); ++i) { d.process (in[i], in[i], o); out[i] = o[0]; if (! std::isfinite (o[0])) { ++fails; std::printf ("NaN\n"); break; } }
    return out;
}
static void base (float* P)
{
    for (int i = 0; i < kNumParams; ++i) P[i] = kParams[i].def;
    P[pSize] = 1; P[pDry] = 0; P[pReverb] = 0; P[pEcho] = 0; P[pCeiling] = 0; P[pGrit] = 0; P[pTone] = 0; P[pDistance] = 0; P[pDepth] = 0; P[pTiming] = 0; P[pDeep] = 0; P[pWidth] = 0; P[pMass] = 0;
}
static double amp (const std::vector<double>& x, size_t a, size_t b, double f)
{ double re = 0, im = 0; for (size_t i = a; i < b; ++i) { re += x[i] * std::cos (2 * M_PI * f * i / sr); im += x[i] * std::sin (2 * M_PI * f * i / sr); } return 2 * std::sqrt (re*re + im*im) / (b - a); }
static double db (double x) { return 20 * std::log10 (x + 1e-12); }

int main()
{
    float P[kNumParams]; base (P);
    // A. steadiness of a held tone through one voice (pitch spread 40, wobble 0 / 15): level per 50 ms block over 5 s
    for (float wob : { 0.0f, 15.0f })
    {
        P[pPitch] = 40; P[pWobble] = wob;
        for (double f : { 700.0, 2000.0 })
        {
            std::vector<double> in ((size_t) (sr * 6)); for (size_t i = 0; i < in.size(); ++i) in[i] = 0.3 * std::sin (2 * M_PI * f * i / sr);
            double rng[2];
            for (int m = 0; m < 2; ++m)
            {
                auto o = run (P, m == 1, false, in);
                double lo = 1e9, hi = 0;
                for (size_t a = (size_t) (sr * 1.0); a + 2400 < in.size(); a += 2400) { const double v = db (amp (o, a, a + 2400, f * (1.0 + 0.0))); lo = std::min (lo, v); hi = std::max (hi, v); }
                // a pitch-shifted tone moves off f: measure the whole band f +- 4 Hz instead
                lo = 1e9; hi = -1e9;
                for (size_t a = (size_t) (sr * 1.0); a + 2400 < in.size(); a += 2400) { double best = 0; for (double df = -0.016 * f; df <= 0.016 * f; df += 0.004 * f) best = std::max (best, amp (o, a, a + 2400, f + df)); lo = std::min (lo, db (best)); hi = std::max (hi, db (best)); }
                rng[m] = hi - lo;
            }
            std::printf ("held %4.0f Hz, spread 40, wobble %2.0f: level moves %.1f dB (old blend) -> %.1f dB (clean)\n", f, wob, rng[0], rng[1]);
            CHECK (rng[1] < rng[0] || rng[1] < 1.0, "clean is not steadier at %g Hz wobble %g", f, wob);
            CHECK (rng[1] < 1.5, "clean still moves %.1f dB", rng[1]);
        }
    }
    // B. a click through one voice: energy outside the main peak (average of several clicks)
    {
        P[pPitch] = 40; P[pWobble] = 15;
        std::vector<double> in ((size_t) (sr * 4), 0.0); for (int k = 0; k < 6; ++k) in[(size_t) (sr * (0.4 + 0.6 * k))] = 0.5;
        double frac[2];
        for (int m = 0; m < 2; ++m)
        {
            auto o = run (P, m == 1, false, in); double tot = 0, out = 0;
            for (int k = 0; k < 6; ++k)
            {
                const size_t a = (size_t) (sr * (0.4 + 0.6 * k)), b = a + (size_t) (sr * 0.12);
                size_t pk = a; for (size_t i = a; i < b; ++i) if (std::abs (o[i]) > std::abs (o[pk])) pk = i;
                for (size_t i = a; i < b; ++i) { tot += o[i] * o[i]; if (i + 6 < pk || i > pk + 6) out += o[i] * o[i]; }
            }
            frac[m] = 100 * out / tot;
        }
        std::printf ("click: energy away from the main peak %.1f %% (old blend) -> %.1f %% (clean)\n", frac[0], frac[1]);
        CHECK (frac[1] < 0.5 * frac[0] + 0.5, "clean click smear");
    }
    // C. no clicks at the hops: a big shift (spread 120, wobble 50, 8 voices) on a sine, sample-to-sample jumps
    {
        P[pSize] = 8; P[pPitch] = 120; P[pWobble] = 50; P[pTiming] = 0;
        std::vector<double> in ((size_t) (sr * 8)); for (size_t i = 0; i < in.size(); ++i) in[i] = 0.2 * std::sin (2 * M_PI * 440.0 * i / sr);
        double worst[2];
        for (int m = 0; m < 2; ++m)
        {
            auto o = run (P, m == 1, false, in); double w = 0;
            for (size_t i = (size_t) sr + 2; i < o.size(); ++i) w = std::max (w, std::abs (o[i] - 2 * o[i-1] + o[i-2]));
            worst[m] = w;
        }
        std::printf ("8 voices, big shifts, 440 Hz sine: largest second difference %.4f (old) vs %.4f (clean); a clean sine of this size gives %.4f x number of voices\n", worst[0], worst[1], 0.2 * std::pow (2 * M_PI * 440 / sr, 2));
        CHECK (worst[1] < 3.0 * worst[0] + 0.002, "clicks at the hops");
        P[pSize] = 1;
    }
    // D. pitch is the same: one voice, wobble 0
    {
        P[pPitch] = 120; P[pWobble] = 0;
        std::vector<double> in ((size_t) (sr * 3)); for (size_t i = 0; i < in.size(); ++i) in[i] = 0.3 * std::sin (2 * M_PI * 1000.0 * i / sr);
        double fpk[2];
        for (int m = 0; m < 2; ++m)
        {
            auto o = run (P, m == 1, false, in); double best = 0, bf = 0;
            for (double f = 960; f <= 1080; f += 0.1) { const double a = amp (o, (size_t) (sr * 1.0), (size_t) (sr * 2.5), f); if (a > best) { best = a; bf = f; } }
            fpk[m] = bf;
        }
        std::printf ("1 kHz through a voice of up to 120 cents: peak at %.2f Hz (old) and %.2f Hz (clean)\n", fpk[0], fpk[1]);
        CHECK (std::abs (fpk[0] - fpk[1]) < 1.0, "pitch differs");
    }
    // E. echo: a click, one echo at 200 ms
    {
        base (P); P[pEcho] = 60; P[pEchoTime] = 200; P[pEchoFb] = 40; P[pPitch] = 0; P[pWobble] = 0;
        std::vector<double> in ((size_t) (sr * 1.5), 0.0); in[(size_t) (sr * 0.2)] = 0.5;
        double pkv[2], wid[2];
        for (int m = 0; m < 2; ++m)
        {
            auto o = run (P, true, m == 1, in);
            const size_t a = (size_t) (sr * (0.2 + 0.2 + 0.03)), b = (size_t) (sr * (0.2 + 0.2 + 0.3));   // the first echo, after the voice's own delay
            // find the biggest sample in 0.35..0.75 s and its width
            size_t pk = a; for (size_t i = (size_t) (sr * 0.38); i < (size_t) (sr * 0.7); ++i) if (std::abs (o[i]) > std::abs (o[pk])) pk = i;
            double tot = 0, near = 0; for (size_t i = pk - 2400; i < pk + 2400; ++i) { tot += o[i]*o[i]; if (i + 3 >= pk && i <= pk + 3) near += o[i]*o[i]; }
            pkv[m] = std::abs (o[pk]); wid[m] = 100 * near / tot; (void) b; (void) a;
        }
        std::printf ("echo of a click: peak %.4f (blurred) -> %.4f (clean); share of its energy in 7 samples %.0f %% -> %.0f %%\n", pkv[0], pkv[1], wid[0], wid[1]);
        CHECK (pkv[1] > pkv[0] * 1.5, "clean echo not sharper");
    }
    std::printf (fails ? "%d FAILS\n" : "all checks pass\n", fails);
    return fails != 0;
}
