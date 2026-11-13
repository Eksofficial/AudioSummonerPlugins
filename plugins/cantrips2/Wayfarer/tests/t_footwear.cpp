// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Wayfarer/Source plugins/cantrips2/Wayfarer/tests/t_footwear.cpp
// Wayfarer 1.4: the six footwear must sound clearly different from each other.
// Same surface, gait and seed; each footwear's average level in 8 octave bands (125 Hz to 16 kHz) and its "hit shape"
// (how much of the step's energy comes in the first 8 ms, and how much after 60 ms) are compared in pairs.
#include "WayfarerDsp.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <memory>
#include <complex>
using namespace wyf;
static const double SR = 48000.0;
static int bad = 0;
struct Feat { double band[8] {}; double early = 0, late = 0; bool nan = false; };
static Feat measure (int surface, int footwear, int gait)
{
    std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    p[pSurface] = (float) surface; p[pFootwear] = (float) footwear; p[pGait] = (float) gait; p[pWalk] = 1; p[pDistance] = 0; p[pStagger] = 0; p[pWeight] = 55; p[pPace] = 100;
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->regenerate (1u); d->setOutput (sk::OutMode::stereo, 0); d->setParams (p.data());
    const int n = (int) (10 * SR); std::vector<double> x ((size_t) n); double o[8]; Feat f;
    for (int i = 0; i < n; ++i) { d->process (0, 0, o); if (! std::isfinite (o[0])) f.nan = true; x[(size_t) i] = 0.5 * (o[0] + o[1]); }
    // octave band levels from a power spectrum averaged over 4096-sample frames
    const int F = 2048; std::vector<double> ps (F / 2, 0.0); int frames = 0;
    for (int s = 0; s + F <= n; s += F * 4)
    {
        for (int k = 1; k < F / 2; ++k)
        {
            double re = 0, im = 0;
            for (int i = 0; i < F; ++i) { const double w = 0.5 - 0.5 * std::cos (6.2831853 * i / F), v = x[(size_t) (s + i)] * w; re += v * std::cos (6.2831853 * k * i / F); im -= v * std::sin (6.2831853 * k * i / F); }
            ps[(size_t) k] += re * re + im * im;
        }
        ++frames;
    }
    const double edges[9] = { 125, 250, 500, 1000, 2000, 4000, 8000, 16000, 24000 };
    double tot = 0;
    for (int b = 0; b < 8; ++b)
    {
        double e = 0; for (int k = 1; k < F / 2; ++k) { const double fr = k * SR / F; if (fr >= edges[b] && fr < edges[b + 1]) e += ps[(size_t) k]; }
        f.band[b] = e; tot += e;
    }
    for (int b = 0; b < 8; ++b) f.band[b] = 10.0 * std::log10 (f.band[b] / std::max (1e-30, tot) + 1e-9);   // shape (relative), in dB
    // hit shape: onsets = samples where the 2 ms envelope jumps; energy in 0-8 ms vs 60-200 ms after
    double e8 = 0, e60 = 0; int hits = 0; double env = 0;
    for (int i = 0; i < n - (int) (0.3 * SR); ++i)
    {
        env += (std::abs (x[(size_t) i]) - env) * 0.02;
        if (env > 0.004 && std::abs (x[(size_t) i]) > 6.0 * env && i > hits * 0 + 1)
        {
            ++hits;
            for (int k = 0; k < (int) (0.008 * SR); ++k) e8 += x[(size_t) (i + k)] * x[(size_t) (i + k)];
            for (int k = (int) (0.06 * SR); k < (int) (0.2 * SR); ++k) e60 += x[(size_t) (i + k)] * x[(size_t) (i + k)];
            i += (int) (0.25 * SR);
        }
        if (i < 0) break;
    }
    f.early = e8 / std::max (1e-12, e8 + e60); f.late = e60 / std::max (1e-12, e8 + e60);
    return f;
}
int main()
{
    // surfaces: a hard one (wood), a loose one (dirt), both at a normal walk
    for (int surface : { (int) sWood, (int) sDirt })
    {
        Feat f[kNumFootwear];
        for (int w = 0; w < kNumFootwear; ++w) { f[w] = measure (surface, w, gWalk); if (f[w].nan) { printf ("NAN\n"); ++bad; } }
        double minD = 1e9; int ma = 0, mb = 0;
        for (int a = 0; a < kNumFootwear; ++a)
            for (int b = a + 1; b < kNumFootwear; ++b)
            {
                double s = 0; for (int k = 0; k < 8; ++k) s += (f[a].band[k] - f[b].band[k]) * (f[a].band[k] - f[b].band[k]);
                double dd = std::sqrt (s / 8.0) + 12.0 * std::abs (f[a].early - f[b].early);   // dB rms of the band shape + the hit shape
                if (dd < minD) { minD = dd; ma = a; mb = b; }
            }
        printf ("%s: closest pair %s / %s distance %.2f (want > 3.0; was 3.3 on wood and 1.6 on dirt before 1.4)\n", surface == sWood ? "wood" : "dirt", kFootwears[ma], kFootwears[mb], minD);
        if (minD < 3.0) ++bad;
    }
    printf (bad ? "%d FAILED\n" : "all ok\n", bad);
    return bad != 0;
}
