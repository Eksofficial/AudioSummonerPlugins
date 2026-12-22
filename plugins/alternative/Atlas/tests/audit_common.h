// Shared helpers for the Atlas engine audit harnesses (plain C++, no JUCE). Synthetic signals only.
#pragma once
#include "AtlasDsp.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <functional>
#include <memory>
#include <random>

using namespace atl;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct Scene
{
    std::vector<float> p;
    Scene() { p.resize ((size_t) numParams()); for (int i = 0; i < numParams(); ++i) p[(size_t) i] = params()[i].def; p[(size_t) pKeepLevel] = 0.f; p[(size_t) pCoupling] = 0.f; p[(size_t) pCharacter] = 0.f; for (int q = 0; q < kPortals; ++q) p[(size_t) pDoorMat (q)] = 0.f; }
    void apply (const Vals& v) { for (auto& kv : v) p[(size_t) kv.first] = kv.second; }
    void noRooms() { for (int r = 0; r < kRooms; ++r) p[(size_t) pRoom (r, rfOn)] = 0; }
    void room (int r, float x, float y, float w, float d, float h, int wall, int fl, int ce) { Vals v; atl::room (v, r, x, y, w, d, h, wall, fl, ce); apply (v); }
    void door (int q, float x, float y, float w, float open, float h = 2.1f) { Vals v; atl::door (v, q, x, y, w, open, h); apply (v); }
    void src (int s, float x, float y, float z = 1.5f) { Vals v; atl::source (v, s, x, y, z); apply (v); }
    void only (int s) { for (int k = 0; k < kSources; ++k) p[(size_t) pSource (k, sfOn)] = (k == s) ? 1.f : 0.f; }
    void lis (float x, float y) { p[(size_t) pLisX] = x; p[(size_t) pLisY] = y; }
    void set (int i, float v) { p[(size_t) i] = v; }
    void dry() { set (pAir, 0); set (pCeiling, 0); set (pRolloff, 1); set (pRefDist, 1); set (pEarly, -36); set (pReverb, -36); set (pOutdoor, 0); set (pEchoOn, 0); }
};

struct Out { std::vector<std::array<double, 8>> y; double sr = 48000.0; };
using Gen = std::function<double (long long, int)>;
using Hook = std::function<void (long long, Scene&)>;
static Out run (Dsp& d, Scene& sc, double sr, long long n, int numIn, const Gen& gen, sk::OutMode mode = sk::OutMode::stereo, const Hook& hook = nullptr, int block = 256)
{
    d.setOutput (mode, 0.0); d.setParams (sc.p.data());
    Out o; o.sr = sr; o.y.resize ((size_t) n); double in[8], out[8];
    for (long long i = 0; i < n; ++i)
    {
        if (i % block == 0) { if (hook) hook (i, sc); d.setParams (sc.p.data()); }
        for (int c = 0; c < 8; ++c) in[c] = c < numIn ? gen (i, c) : 0.0;
        d.processMulti (in, numIn, out);
        for (int c = 0; c < 8; ++c) o.y[(size_t) i][(size_t) c] = out[c];
    }
    return o;
}
static double rmsDb (const Out& o, int ch, double a, double b)
{
    double s = 0; size_t n = 0; for (size_t i = (size_t) (a * o.sr); i < (size_t) (b * o.sr) && i < o.y.size(); ++i, ++n) s += o.y[i][(size_t) ch] * o.y[i][(size_t) ch];
    return 10 * std::log10 (s / std::max<size_t> (1, n) + 1e-20);
}
static double powDb (const Out& o, double a, double b) { double s = 0; for (int c = 0; c < 8; ++c) s += std::pow (10.0, rmsDb (o, c, a, b) / 10.0); return 10 * std::log10 (s + 1e-20); }
static bool finite (const Out& o) { for (auto& f : o.y) for (double v : f) if (! std::isfinite (v)) return false; return true; }
static double peakAbs (const Out& o) { double p = 0; for (auto& f : o.y) for (double v : f) p = std::max (p, std::abs (v)); return p; }
static Gen sineIn (double f, double amp, double sr, int onlyCh = 0) { return [=] (long long i, int c) { return c == onlyCh ? amp * std::sin (2 * M_PI * f * (double) i / sr) : 0.0; }; }
static Gen noiseIn (double amp, double len, double sr, unsigned seed = 1, int onlyCh = 0)
{ auto r = std::make_shared<std::mt19937> (seed); auto u = std::make_shared<std::uniform_real_distribution<double>> (-1, 1);
  return [=] (long long i, int c) { const double x = amp * (*u) (*r); return (c == onlyCh && (double) i < len * sr) ? x : 0.0; }; }
static Gen impulseIn (long long at, int onlyCh = 0) { return [=] (long long i, int c) { return (c == onlyCh && i == at) ? 1.0 : 0.0; }; }
// pink noise (Voss-McCartney-ish via Paul Kellet filter) on every channel
static Gen pinkIn (double amp, double len, double sr, unsigned seed = 3)
{
    struct S { std::mt19937 r; std::uniform_real_distribution<double> u { -1, 1 }; double b[8][7] = {}; long long last = -1; double cur[8] = {}; };
    auto s = std::make_shared<S>(); s->r.seed (seed);
    return [=] (long long i, int c) {
        if (i != s->last) { s->last = i; for (int k = 0; k < 8; ++k) { double* b = s->b[k]; const double w = s->u (s->r);
            b[0] = 0.99886 * b[0] + w * 0.0555179; b[1] = 0.99332 * b[1] + w * 0.0750759; b[2] = 0.96900 * b[2] + w * 0.1538520; b[3] = 0.86650 * b[3] + w * 0.3104856;
            b[4] = 0.55000 * b[4] + w * 0.5329522; b[5] = -0.7616 * b[5] - w * 0.0168980; s->cur[k] = (b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * 0.5362) * 0.11; b[6] = w * 0.115926; } }
        return (double) i < len * sr ? amp * s->cur[c] : 0.0; };
}
// a click train, one click a second
static Gen clickIn (double amp, double sr) { return [=] (long long i, int) { return (i % (long long) sr) == 100 ? amp : 0.0; }; }
// speech-like bursts: noise bursts 120 ms on / 200 ms off with a 150 Hz buzz
static Gen burstIn (double amp, double sr, unsigned seed = 5)
{ auto r = std::make_shared<std::mt19937> (seed); auto u = std::make_shared<std::uniform_real_distribution<double>> (-1, 1);
  return [=] (long long i, int c) { const double t = (double) i / sr; const double ph = std::fmod (t, 0.32); const double env = ph < 0.12 ? std::sin (M_PI * ph / 0.12) : 0.0;
      return c < 8 ? amp * env * (0.6 * std::sin (2 * M_PI * 150 * t) + 0.4 * (*u) (*r)) : 0.0; }; }

static void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) { const double ang = -2 * M_PI / (double) len; std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len) { std::complex<double> w (1); for (size_t j = 0; j < len / 2; ++j) { auto u = a[i + j], v = a[i + j + len / 2] * w; a[i + j] = u + v; a[i + j + len / 2] = u - v; w *= wl; } } }
}
// power spectrum (Hann) of channel c, samples [a, a+n) , n power of two
static std::vector<double> spectrum (const Out& o, int c, size_t a, size_t n)
{
    std::vector<std::complex<double>> x (n); for (size_t i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * M_PI * (double) i / (double) n); x[i] = (a + i < o.y.size() ? o.y[a + i][(size_t) c] : 0.0) * w; }
    fft (x); std::vector<double> p (n / 2); for (size_t i = 0; i < n / 2; ++i) p[i] = std::norm (x[i]); return p;
}

// octave-band RT60 (T20 x 3, Schroeder backward integration) of the L+R impulse response, from sample 'start' on; fc <= 0: broadband
static double bandRT (const Out& o, double fc, size_t start, double* t30 = nullptr)
{
    size_t N = 1; while (N < o.y.size()) N <<= 1;
    std::vector<double> e (o.y.size(), 0.0);
    for (int ch = 0; ch < 2; ++ch)
    {
        std::vector<std::complex<double>> x (N); for (size_t i = 0; i < o.y.size(); ++i) x[i] = o.y[i][(size_t) ch];
        if (fc > 0) { fft (x); for (size_t k = 0; k < N; ++k) { const double f = (double) (k <= N / 2 ? k : N - k) * o.sr / (double) N; if (f < fc / 1.41421356 || f >= fc * 1.41421356) x[k] = 0; }
                      for (auto& v : x) v = std::conj (v); fft (x); for (auto& v : x) v = std::conj (v) / (double) N; }
        for (size_t i = 0; i < o.y.size(); ++i) e[i] += x[i].real() * x[i].real();
    }
    std::vector<double> sch (e.size()); double acc = 0; for (size_t i = e.size(); i-- > 0;) { acc += e[i]; sch[i] = acc; }
    auto t_at = [&] (double db) { for (size_t i = start; i < sch.size(); ++i) if (10 * std::log10 (sch[i] / sch[start] + 1e-30) < db) return (double) (i - start) / o.sr; return -1.0; };
    const double t5 = t_at (-5), t25 = t_at (-25), t35 = t_at (-35);
    if (t30) *t30 = (t5 > 0 && t35 > 0) ? (t35 - t5) * 2.0 : -1.0;
    return (t5 > 0 && t25 > 0) ? (t25 - t5) * 3.0 : -1.0;
}
