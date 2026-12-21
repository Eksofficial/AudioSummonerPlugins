// Pestilence preset audit (plain C++): renders every factory preset through the Dsp (stereo, 48 kHz, Run Always, 8 s by default, 3 seeds; ./preset_audit <seconds> <seeds>)
// and prints loudness (K-weighted momentary max and integrated, LUFS), peak, silence, a band-energy fingerprint and the
// closest pairs. Synthetic measurement only, nothing is heard.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Pestilence/Source plugins/instruments/Pestilence/tests/preset_audit.cpp -o preset_audit && ./preset_audit
#include "PestilenceDsp.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <xmmintrin.h>
using namespace pst;

struct KW { double b0, b1, b2, a1, a2, z1 = 0, z2 = 0; double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } };
static void kweights (double fs, KW& s, KW& h)
{
    { const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196, K = std::tan (kPi * f0 / fs);
      const double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416), a0 = 1 + K / Q + K * K;
      s.b0 = (Vh + Vb * K / Q + K * K) / a0; s.b1 = 2 * (K * K - Vh) / a0; s.b2 = (Vh - Vb * K / Q + K * K) / a0; s.a1 = 2 * (K * K - 1) / a0; s.a2 = (1 - K / Q + K * K) / a0; }
    { const double f0 = 38.13547087602444, Q = 0.5003270373238773, K = std::tan (kPi * f0 / fs), a0 = 1 + K / Q + K * K;
      h.b0 = 1; h.b1 = -2; h.b2 = 1; h.a1 = 2 * (K * K - 1) / a0; h.a2 = (1 - K / Q + K * K) / a0; }
}
struct Res { double lufsMax, lufsInt, peak, bands[8]; bool finite; };

static Res render (const float* params, unsigned seed, double sr, double secs)
{
    static Dsp* d = new Dsp();
    d->prepare (sr); d->setOutput (sk::OutMode::stereo, 0.3); d->reset();
    float p[kNumParams]; std::memcpy (p, params, sizeof p); p[pSeed] = (float) seed; p[pRun] = 2;
    d->setParams (p); d->setTransport (120, 0, true);
    const long n = (long) (secs * sr);
    std::vector<double> e (n); double o[kMaxCh]; Res r {}; r.finite = true;
    KW s[2], h[2]; for (int c = 0; c < 2; ++c) kweights (sr, s[c], h[c]);
    // band filters (one-pole splits) on L+R: 8 bands from 62 Hz upward in octaves
    double lp[8] {}, prev[8] {}; double bE[8] {};
    const double fc[8] = { 125, 250, 500, 1000, 2000, 4000, 8000, 16000 };
    for (long i = 0; i < n; ++i)
    {
        if (i % 512 == 0) d->setParams (p);
        d->process (0, 0, o);
        double ee = 0;
        for (int c = 0; c < 2; ++c)
        {
            if (! std::isfinite (o[c])) { r.finite = false; o[c] = 0; }
            r.peak = std::max (r.peak, std::abs (o[c]));
            const double y = h[c].run (s[c].run (o[c])); ee += y * y;
        }
        for (int c = 2; c < kMaxCh; ++c) if (std::abs (o[c]) > 0 && c >= 2 && false) {}
        e[i] = ee;
        const double m = 0.5 * (o[0] + o[1]);
        for (int b = 0; b < 8; ++b) { const double k = 1.0 - std::exp (-2 * kPi * fc[b] / sr); lp[b] += (m - lp[b]) * k; const double band = lp[b] - prev[b]; prev[b] = lp[b]; (void) band; }
        // octave band energy = lp[b]-lp[b-1] differences
        for (int b = 0; b < 8; ++b) { const double v = (b == 0 ? lp[0] : lp[b] - lp[b - 1]); bE[b] += v * v; }
    }
    std::vector<double> cs (n + 1, 0.0); for (long i = 0; i < n; ++i) cs[i + 1] = cs[i] + e[i];
    const long blk = (long) (0.4 * sr), hop = (long) (0.05 * sr); double best = 0;
    for (long st = (long) sr; st + blk <= n; st += hop) best = std::max (best, (cs[st + blk] - cs[st]) / blk);
    r.lufsMax = -0.691 + 10 * std::log10 (best + 1e-30);
    r.lufsInt = -0.691 + 10 * std::log10 ((cs[n] - cs[(long) sr]) / (n - (long) sr) + 1e-30);
    double tot = 0; for (int b = 0; b < 8; ++b) tot += bE[b];
    for (int b = 0; b < 8; ++b) r.bands[b] = 10 * std::log10 (bE[b] / (tot + 1e-30) + 1e-9);
    return r;
}

int main (int argc, char** argv)
{
    const double secs = argc > 1 ? std::atof (argv[1]) : 8.0;   // a Pass preset needs 40 s or more to sweep by and away
    const int nSeeds = argc > 2 ? std::atoi (argv[2]) : 3;
    _mm_setcsr (_mm_getcsr() | 0x8040);
    const auto& P = presets(); const int N = (int) P.size();
    std::vector<Res> R (N);
    std::printf ("%-26s %8s %8s %8s %6s  octave-band shares (dB)\n", "preset", "LUFSmax", "LUFSint", "peakdB", "fin");
    for (int i = 0; i < N; ++i)
    {
        const auto v = sk::presetValues (P[i], kParams, kNumParams);
        Res a {}; a.finite = true; const unsigned seeds[3] = { 1, 77, 4242 };
        for (int si = 0; si < nSeeds; ++si)
        {
            const Res r = render (v.data(), seeds[si], 48000.0, secs);
            a.lufsMax += r.lufsMax / nSeeds; a.lufsInt += r.lufsInt / nSeeds; a.peak = std::max (a.peak, r.peak); a.finite &= r.finite;
            for (int b = 0; b < 8; ++b) a.bands[b] += r.bands[b] / nSeeds;
        }
        R[i] = a;
        std::printf ("%-26s %8.1f %8.1f %8.1f %6s ", P[i].name, a.lufsMax, a.lufsInt, 20 * std::log10 (a.peak + 1e-12), a.finite ? "ok" : "NaN");
        for (int b = 0; b < 8; ++b) std::printf ("%6.1f", a.bands[b]);
        std::printf ("\n");
    }
    double lo = 1e9, hi = -1e9; for (auto& r : R) { lo = std::min (lo, r.lufsInt); hi = std::max (hi, r.lufsInt); }
    std::printf ("integrated loudness spread %.1f dB (%.1f to %.1f)\n", hi - lo, lo, hi);
    std::printf ("closest pairs (band-share distance in dB rms, loudness difference):\n");
    struct Pr { double d; int a, b; }; std::vector<Pr> prs;
    for (int a = 0; a < N; ++a) for (int b = a + 1; b < N; ++b)
    { double s = 0; for (int k = 0; k < 8; ++k) s += (R[a].bands[k] - R[b].bands[k]) * (R[a].bands[k] - R[b].bands[k]); prs.push_back ({ std::sqrt (s / 8), a, b }); }
    std::sort (prs.begin(), prs.end(), [] (const Pr& x, const Pr& y) { return x.d < y.d; });
    for (int i = 0; i < 8; ++i) std::printf ("  %-24s ~ %-24s  %.2f dB, dLUFS %.1f\n", P[prs[i].a].name, P[prs[i].b].name, prs[i].d, R[prs[i].a].lufsInt - R[prs[i].b].lufsInt);
    return 0;
}
