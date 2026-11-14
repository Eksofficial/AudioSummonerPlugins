// g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/batch2/Gauntlet/Source plugins/batch2/Gauntlet/tests/t_gnt_presets.cpp -o /tmp/tgp && /tmp/tgp [-v]
// Gauntlet 1.12: every preset on the same drum loop and the same sustained pad.
//  - level: each preset renders within +-2 dB (K-weighted, ungated) of a -18 LUFS reference, peaks stay under -3 dBFS at default Output,
//    and the output limiter pulls the level down by more than 1 dB for less than 2% of the time;
//  - difference: every pair of presets differs (loudness-normalised log-band spectrogram, dB RMS) by at least kMinDiff on the drums and on the pad.
// -v prints (-q renders 14 s instead of 24 s, for tuning) the whole table and the closest pairs.
#include <cstdio>
#include <cstring>
#include <cmath>
#include <vector>
#include <complex>
#include <array>
#include <thread>
#include <atomic>
#include <tuple>
#include <algorithm>
#include "GauntletDsp.h"
using namespace gnt;
static const double sr = 48000;
static double kSecs = 24.0, kFrom = 4.0;            // measured from 4 s (after the effects have come in) to the end
static const double kRef = -18.0, kTol = 2.0, kPeakMax = -3.0, kMinDiff = 2.5, kGrMax = 0.02;
static int fails = 0;
static void check (bool ok, const char* what, double a = 0, double b = 0) { printf ("%s %-70s %.4g %.4g\n", ok ? "ok  " : "FAIL", what, a, b); if (! ok) ++fails; }

static const double kDrumGain = 0.617, kPadGain = 0.64;   // the two inputs sit near -18 LUFS, like a mix stem
static double drum (int i)
{
    const double t = i / sr, bt = std::fmod (t, 0.5); double x = 0;
    if (bt < 0.12) x += 0.7 * std::exp (-bt * 30.0) * std::sin (6.2831853 * (60.0 + 90.0 * std::exp (-bt * 40.0)) * t);
    const double st = std::fmod (t + 0.5, 1.0); if (st < 0.08) x += 0.4 * std::exp (-st * 50.0) * (((i * 2654435761u) >> 8 & 255) / 128.0 - 1.0);
    const double ht = std::fmod (t, 0.25); if (ht < 0.02) x += 0.15 * (((i * 40503u) >> 6 & 255) / 128.0 - 1.0);
    return (x + 0.06 * std::sin (6.2831853 * 220 * t)) * kDrumGain;
}
// a sung phrase over a held chord: detuned saws, a drifting filter, vibrato, syllables every 0.6 s (the amplitude pulses), an "s" every 1.2 s
// and a "t" every 1.8 s, so there is something for every lane to hear and it still behaves like a sustained sound
static double padState[8][2];
static double noise (int i) { return (((unsigned) i * 2654435761u) >> 9 & 1023) / 512.0 - 1.0; }
static double pad (int i)
{
    const double t = i / sr; double x = 0;
    static const double f[6] = { 110.0, 164.8, 220.0, 277.2, 329.6, 440.0 };
    for (int k = 0; k < 6; ++k)
    {
        const double fr = f[k] * (1.0 + 0.003 * std::sin (6.2831853 * 5.2 * t + k)) * (k & 1 ? 1.004 : 0.996);
        double ph = std::fmod (fr * t, 1.0); x += (2.0 * ph - 1.0) * 0.07;
    }
    const double u = std::fmod (t, 0.6) / 0.6, env = 0.3 + 0.7 * std::exp (-2.5 * u) * (1.0 - std::exp (-60.0 * u));
    const double a = std::exp (-6.2831853 * (1200.0 + 3500.0 * (0.5 + 0.5 * std::sin (6.2831853 * t / 9.0))) / sr);
    padState[0][0] = a * padState[0][0] + (1 - a) * x; padState[0][1] = a * padState[0][1] + (1 - a) * padState[0][0];
    double y = (padState[0][1] * 3.0 + 0.008 * noise (i)) * env;
    const double s = std::fmod (t, 1.2); if (s < 0.09) y += 0.12 * std::sin (3.14159265 * s / 0.09) * (noise (i) - noise (i - 1) + 0.5 * (noise (i - 1) - noise (i - 2)));
    const double tt = std::fmod (t + 0.3, 1.8); if (tt < 0.025) y += 0.2 * std::exp (-tt * 150.0) * noise (i * 3);
    return y * kPadGain;
}
using Gen = const std::vector<double>*;   // a pre-rendered input

struct Biq { double b0, b1, b2, a1, a2, z1 = 0, z2 = 0; double p (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } };
// ITU-R BS.1770 K-weighting at 48 kHz
static double kWeightedMs (const std::vector<double>& L, const std::vector<double>& R, size_t a, size_t b)
{
    Biq s1[2] = { { 1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585 }, { 1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585 } };
    Biq s2[2] = { { 1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621 }, { 1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621 } };
    double sum = 0; long n = 0;
    for (size_t i = 0; i < b; ++i)
    {
        const double l = s2[0].p (s1[0].p (L[i])), r = s2[1].p (s1[1].p (R[i]));
        if (i >= a) { sum += l * l + r * r; ++n; }
    }
    return sum / std::max (1L, n);
}
static double lufs (const std::vector<double>& L, const std::vector<double>& R, size_t a, size_t b) { return -0.691 + 10.0 * std::log10 (std::max (1e-20, kWeightedMs (L, R, a, b))); }

struct R { std::vector<double> L, R; bool bad = false; double peak = 0, grFrac = 0; };
static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static R run (const std::vector<float>& p, Gen g)
{
    std::fill (&padState[0][0], &padState[0][0] + 16, 0.0);
    Dsp d; d.prepare (sr); d.regenerate (1u); d.setOutput (sk::OutMode::stereo, 0); d.setParams (p.data()); d.setTransport (120.0, 0.0, true);
    R r; double o[8]; long gr = 0, n = 0; const int N = (int) (kSecs * sr);
    r.L.reserve ((size_t) N); r.R.reserve ((size_t) N);
    for (int i = 0; i < N; ++i)
    {
        if ((i & 1023) == 0) { d.setParams (p.data()); d.setTransport (120.0, i / sr * 2.0, true); }
        const double x = (*g)[(size_t) i]; d.process (x, x, o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.bad = true;
        r.L.push_back (o[0]); r.R.push_back (o[1]); r.peak = std::max (r.peak, std::max (std::abs (o[0]), std::abs (o[1])));
        if (i >= kFrom * sr) { ++n; if (d.limiterGain() < 0.89) ++gr; }
    }
    r.grFrac = (double) gr / std::max (1L, n);
    return r;
}

// loudness-normalised log-band spectrogram of the mono sum: 4096 FFT, hop 4096, 24 bands 80 Hz..16 kHz
static void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -6.283185307179586 / (double) len; std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len) { std::complex<double> w (1); for (size_t k = 0; k < len / 2; ++k) { auto u = a[i + k], v = a[i + k + len / 2] * w; a[i + k] = u + v; a[i + k + len / 2] = u - v; w *= wl; } }
    }
}
static const int kBands = 24;
struct Spec { std::vector<std::array<double, kBands>> fr; std::array<double, kBands> avg; double centroid = 0; };
static Spec spectro (const R& r, double gainDb)
{
    Spec s; const size_t N = 4096; const double g = std::pow (10.0, gainDb / 20.0);
    s.avg.fill (0); double cs = 0, ce = 0; long nf = 0;
    for (size_t a = (size_t) (kFrom * sr); a + N <= r.L.size(); a += N)
    {
        std::vector<std::complex<double>> x (N);
        for (size_t i = 0; i < N; ++i) x[i] = 0.5 * (r.L[a + i] + r.R[a + i]) * g * (0.5 - 0.5 * std::cos (6.283185307179586 * (double) i / (double) N));
        fft (x);
        std::array<double, kBands> e; e.fill (0);
        for (size_t k = 1; k < N / 2; ++k)
        {
            const double f = (double) k * sr / (double) N, p = std::norm (x[k]);
            cs += f * p; ce += p;
            if (f < 80 || f >= 16000) continue;
            const int b = std::min (kBands - 1, (int) (std::log (f / 80.0) / std::log (200.0) * kBands));
            e[(size_t) b] += p;
        }
        for (int b = 0; b < kBands; ++b) { e[(size_t) b] = 10.0 * std::log10 (e[(size_t) b] + 1e-9); s.avg[(size_t) b] += e[(size_t) b]; }
        s.fr.push_back (e); ++nf;
    }
    for (auto& v : s.avg) v /= std::max (1L, nf);
    s.centroid = cs / std::max (1e-30, ce);
    return s;
}
// RMS over time and bands of the dB difference, floored at -70 dB so silence does not count as difference
static double dist (const Spec& a, const Spec& b)
{
    double s = 0; long n = 0; const size_t m = std::min (a.fr.size(), b.fr.size());
    for (size_t f = 0; f < m; ++f) for (int k = 0; k < kBands; ++k) { const double x = std::max (a.fr[f][(size_t) k], 0.0), y = std::max (b.fr[f][(size_t) k], 0.0); s += (x - y) * (x - y); ++n; }
    return std::sqrt (s / std::max (1L, n));
}

int main (int argc, char** argv)
{
    bool verbose = false;
    for (int a = 1; a < argc; ++a) { if (! std::strcmp (argv[a], "-v")) verbose = true; if (! std::strcmp (argv[a], "-q")) { kSecs = 14.0; kFrom = 4.0; } }   // quick: for tuning
    std::vector<double> drumIn, padIn;
    for (int i = 0; i < (int) (kSecs * sr); ++i) drumIn.push_back (drum (i));
    std::fill (&padState[0][0], &padState[0][0] + 16, 0.0);
    for (int i = 0; i < (int) (kSecs * sr); ++i) padIn.push_back (pad (i));
    struct Src { const char* name; Gen g; } srcs[2] = { { "drums", &drumIn }, { "pad", &padIn } };
    const auto& pr = presets(); const int NP = (int) pr.size();
    printf ("%d presets\n", NP);
    for (auto& src : srcs)
    {
        // the input itself, for reference
        R in; in.L = *src.g; in.R = in.L;
        const double inL = lufs (in.L, in.R, (size_t) (kFrom * sr), in.L.size());
        printf ("\n== %s: input %.1f LUFS ==\n%-20s %7s %7s %7s %6s %6s\n", src.name, inL, "preset", "LUFS", "dLUFSin", "peakdB", "GR%", "cent");
        auto dp = defaults(); dp[pMix] = 0; R dryR = run (dp, src.g); const Spec dspec = spectro (dryR, kRef - lufs (dryR.L, dryR.R, (size_t) (kFrom * sr), dryR.L.size()));
        std::vector<Spec> specs; double worstLevel = 0, worstPeak = -99, worstGr = 0, lo = 99, hi = -99; int badN = 0;
        std::vector<R> rs ((size_t) NP); std::atomic<int> next { 0 };
        { std::vector<std::thread> th; for (int t = 0; t < 4; ++t) th.emplace_back ([&] { for (int i; (i = next++) < NP;) rs[(size_t) i] = run (sk::presetValues (pr[(size_t) i], kParams, kNumParams), src.g); }); for (auto& t : th) t.join(); }
        for (int i = 0; i < NP; ++i)
        {
            R& r = rs[(size_t) i]; if (r.bad) ++badN;
            const double l = lufs (r.L, r.R, (size_t) (kFrom * sr), r.L.size()), pk = 20.0 * std::log10 (std::max (1e-9, r.peak));
            worstLevel = std::max (worstLevel, std::abs (l - kRef)); worstPeak = std::max (worstPeak, pk); worstGr = std::max (worstGr, r.grFrac); lo = std::min (lo, l); hi = std::max (hi, l);
            specs.push_back (spectro (r, kRef - l));
            printf ("%-20s %7.1f %7.1f %7.1f %6.1f %6.0f %6.1f%s\n", pr[(size_t) i].name, l, l - inL, pk, r.grFrac * 100.0, specs.back().centroid, dist (specs.back(), dspec), std::abs (l - kRef) > kTol ? "  <level" : (r.grFrac > kGrMax ? "  <limiter" : ""));
        }
        double mn = 1e9, mean = 0; int cnt = 0, bi = 0, bj = 0; std::vector<std::tuple<double, int, int>> pairs;
        for (int i = 0; i < NP; ++i) for (int j = i + 1; j < NP; ++j) { const double d = dist (specs[(size_t) i], specs[(size_t) j]); pairs.emplace_back (d, i, j); mean += d; ++cnt; if (d < mn) { mn = d; bi = i; bj = j; } }
        std::sort (pairs.begin(), pairs.end());
        printf ("%s: loudness %.1f..%.1f LUFS, worst |dev from %.0f| %.1f dB, worst peak %.1f dBFS, worst limiter share %.1f%%\n", src.name, lo, hi, kRef, worstLevel, worstPeak, worstGr * 100.0);
        printf ("%s: pairwise spectrogram distance min %.2f dB (%s / %s), mean %.2f dB; pairs under %.1f dB: ", src.name, mn, pr[(size_t) bi].name, pr[(size_t) bj].name, mean / cnt, kMinDiff);
        int under = 0; for (auto& t : pairs) if (std::get<0> (t) < kMinDiff) ++under; printf ("%d of %d\n", under, cnt);
        if (verbose) for (int k = 0; k < 24 && k < (int) pairs.size(); ++k) printf ("   %5.2f  %s / %s\n", std::get<0> (pairs[(size_t) k]), pr[(size_t) std::get<1> (pairs[(size_t) k])].name, pr[(size_t) std::get<2> (pairs[(size_t) k])].name);
        char b[120];
        snprintf (b, sizeof b, "%s: every preset finite", src.name); check (badN == 0, b, badN);
        snprintf (b, sizeof b, "%s: every preset within +-%.0f dB of %.0f LUFS", src.name, kTol, kRef); check (worstLevel <= kTol, b, worstLevel);
        snprintf (b, sizeof b, "%s: peaks <= %.0f dBFS at default Output", src.name, kPeakMax); check (worstPeak <= kPeakMax, b, worstPeak);
        snprintf (b, sizeof b, "%s: the limiter engages < %.0f%% of the time in any preset", src.name, kGrMax * 100); check (worstGr <= kGrMax, b, worstGr * 100);
        snprintf (b, sizeof b, "%s: every pair of presets differs by >= %.1f dB", src.name, kMinDiff); check (mn >= kMinDiff, b, mn);
    }
    printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
