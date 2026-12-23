#pragma once
// Shared by Tank's tests: a small check counter, a runner, a few measurements.
#include "TankDsp.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#if TNK_SSE
 #include <xmmintrin.h>
#endif
using namespace tnk;
inline int nPass = 0, nFail = 0;
#define CHECK(ok, ...) do { if (ok) ++nPass; else ++nFail; std::printf ("%s ", (ok) ? "  ok  " : " FAIL "); std::printf (__VA_ARGS__); std::printf ("\n"); } while (0)
inline void ftz()   // the host's audio thread flushes denormals (ScopedNoDenormals in the kit)
{
   #if TNK_SSE
    _mm_setcsr (_mm_getcsr() | 0x8040);
   #endif
}
using Prm = std::vector<float>;
inline Prm defaults() { Prm p; for (auto& i : kParams) p.push_back (i.def); return p; }
inline Prm with (std::initializer_list<std::pair<int, double>> l, Prm p = defaults()) { for (auto& kv : l) p[(size_t) kv.first] = (float) kv.second; return p; }
struct Out { std::vector<float> c[8]; double peak = 0; double seconds = 0; bool finite = true; size_t n() const { return c[0].size(); } };
struct Rig
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); double sr; Prm p; int nIn = 2;
    explicit Rig (Prm prm, double rate = 48000, unsigned seed = 1, sk::OutMode m = sk::OutMode::stereo) : sr (rate), p (std::move (prm))
    { ftz(); d->prepare (rate); d->regenerate (seed); d->setOutput (m, 0.0); d->setParams (p.data()); if (m == sk::OutMode::surround51) nIn = 6; if (m == sk::OutMode::surround71) nIn = 8; }
    // in (i) = the input; at (i, *this) runs before sample i (change p there; it is sent every 'block')
    Out run (double secs, std::function<double (int)> in, std::function<void (int, Rig&)> at = {}, int block = 256)
    {
        Out o; const int n = (int) (secs * sr); for (auto& c : o.c) c.resize ((size_t) n);
        const auto t0 = std::chrono::steady_clock::now();
        double x[8], y[8];
        for (int i = 0; i < n; ++i)
        {
            if (at) at (i, *this);
            if (i % block == 0) d->setParams (p.data());
            const double v = in ? in (i) : 0.0; for (int c = 0; c < 8; ++c) x[c] = c < nIn && c != 3 ? v : 0.0;
            d->processMulti (x, nIn, y);
            for (int c = 0; c < 8; ++c) { o.c[c][(size_t) i] = (float) y[c]; if (! std::isfinite (y[c])) o.finite = false; o.peak = std::max (o.peak, std::abs (y[c])); }
        }
        o.seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        return o;
    }
};
inline double rms (const std::vector<float>& v, size_t a, size_t b) { b = std::min (b, v.size()); double s = 0; for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }
inline double db (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-12)); }
inline std::function<double (int)> noiseBurst (double sr, double secs, double amp, unsigned seed = 5)
{ auto r = std::make_shared<sk::Rng>(); r->seed (seed); const int n = (int) (secs * sr); return [=] (int i) { return i < n ? amp * r->bip() : 0.0; }; }
inline std::vector<float> band (const std::vector<float>& x, double sr, double f, double q)
{ sk::Biquad a, b; a.bandpass (sr, f, q); b.bandpass (sr, f, q); std::vector<float> y; y.reserve (x.size()); for (float v : x) y.push_back ((float) b.process (a.process (v))); return y; }
inline double magAt (const std::vector<float>& x, size_t a, size_t n, double f, double sr)
{ double re = 0, im = 0; for (size_t i = 0; i < n && a + i < x.size(); ++i) { const double w = 0.5 - 0.5 * std::cos (sk::twoPi * i / n); re += w * x[a + i] * std::cos (sk::twoPi * f * i / sr); im += w * x[a + i] * std::sin (sk::twoPi * f * i / sr); } return std::hypot (re, im) * 4.0 / n; }
inline void writeWav (const char* path, const Out& o, double sr)
{ FILE* f = std::fopen (path, "wb"); const uint32_t n = (uint32_t) o.n(), r = (uint32_t) sr, by = n * 4, tot = 36 + by, br = r * 4, sixteen = 16; const uint16_t one = 1, two = 2, ba = 4, bits = 16;
  std::fwrite ("RIFF", 1, 4, f); std::fwrite (&tot, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f); std::fwrite (&sixteen, 4, 1, f); std::fwrite (&one, 2, 1, f); std::fwrite (&two, 2, 1, f); std::fwrite (&r, 4, 1, f); std::fwrite (&br, 4, 1, f); std::fwrite (&ba, 2, 1, f); std::fwrite (&bits, 2, 1, f); std::fwrite ("data", 1, 4, f); std::fwrite (&by, 4, 1, f);
  for (uint32_t i = 0; i < n; ++i) for (int c = 0; c < 2; ++c) { const int16_t s = (int16_t) std::lround (32767.0 * std::clamp ((double) o.c[c][i], -1.0, 1.0)); std::fwrite (&s, 2, 1, f); }
  std::fclose (f); }
inline int finish() { std::printf ("%d passed, %d failed\n", nPass, nFail); return nFail ? 1 : 0; }
