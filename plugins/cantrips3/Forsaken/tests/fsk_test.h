#pragma once
// Test sounds and measures shared by Forsaken's tests (synthetic: they show that a join is exact, not that an ending sounds good).
#include "ForsakenRender.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <string>
using namespace fsk;
using Buf = std::vector<float>;
struct St { Buf L, R; };
inline int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf ("  FAIL "); printf (__VA_ARGS__); printf ("\n"); } } while (0)

enum { sTone, sNoise, sSpell, sCharge, sReload, sEngine, sBass, sVoice, kSounds };
inline const char* const kSoundNames[] = { "tone", "noise", "spell", "charge", "reload", "engine", "bass50", "voice" };
inline St makeSound (int k, double sr, double secs = 2.0)
{
    const int n = (int) (secs * sr); St s; s.L.resize ((size_t) n); s.R.resize ((size_t) n);
    sk::Rng r; r.seed (77u + (unsigned) k); sk::Biquad b1, b2, f1, f2; double ph = 0, ph2 = 0, br = 0;
    b1.bandpass (sr, 2400, 0.8); b2.bandpass (sr, 2400, 0.8); f1.bandpass (sr, 600, 6); f2.bandpass (sr, 1500, 9);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr; double l = 0, rr = 0;
        switch (k)
        {
            case sTone: l = 0.3 * std::sin (sk::twoPi * 440 * t); rr = 0.2 * std::sin (sk::twoPi * 440 * t + 0.5); break;
            case sNoise: l = 0.15 * r.bip(); rr = 0.15 * r.bip(); break;
            case sSpell: { const double sh = std::sin (sk::twoPi * (900 + 500 * std::sin (5 * t)) * 0.2 * t * 3); l = 0.25 * b1.process (r.bip()) * 2 + 0.1 * sh + 0.08 * std::sin (sk::twoPi * 220 * t); rr = 0.25 * b2.process (r.bip()) * 2 + 0.08 * sh; break; }
            case sCharge: { ph += (80 + 500 * t * t) / sr; double v = 0; for (int h = 1; h < 9; ++h) v += std::sin (sk::twoPi * ph * h) / h; l = v * 0.12 * (0.3 + t); rr = l * 0.9 + 0.01 * r.bip(); break; }
            case sReload: { double v = 0; for (double c : { 0.1, 0.55, 0.9, 1.35, 1.7 }) if (t > c) v += std::exp (-(t - c) / 0.035) * (r.bip() * 0.5 + 0.4 * std::sin (sk::twoPi * 1700 * (t - c))); l = v * 0.7 + 0.003 * r.bip(); rr = l * 0.7; break; }
            case sEngine: { ph += 62 / sr; const double p = ph - std::floor (ph); br = 0.97 * br + 0.03 * r.bip(); l = 0.35 * (std::exp (-p * 6) - 0.17) + 0.5 * br; rr = l * 0.95 + 0.01 * r.bip(); break; }
            case sBass: l = rr = 0.4 * std::sin (sk::twoPi * 50 * t); break;
            default: { ph += (120 + 8 * std::sin (30 * t)) / sr; const double p = ph - std::floor (ph); ph2 = f1.process (p < 0.1 ? 1.0 : -0.11) * 1.0 + f2.process (p < 0.1 ? 1 : -0.11) * 0.6; l = rr = ph2 * 0.5; }
        }
        s.L[(size_t) i] = (float) l; s.R[(size_t) i] = (float) rr;
    }
    return s;
}
inline std::vector<float> defaults() { std::vector<float> p; for (auto& i : kParams) p.push_back (i.def); p[pWay] = wayExact; return p; }   // (Exact: what 0.3.1 was; the look-ahead: t_look)
inline double db (double x) { return 20 * std::log10 (x + 1e-9); }
inline double rms (const Buf& x, int a, int b) { a = std::max (a, 0); b = std::min (b, (int) x.size()); double e = 0; for (int i = a; i < b; ++i) e += (double) x[(size_t) i] * x[(size_t) i]; return std::sqrt (e / std::max (1, b - a)); }
// power spectrum centroid (log-free, Hann), Hz
inline std::vector<double> spectrum (const Buf& x, int a, int n)
{
    int N = 1; while (N < n) N <<= 1; std::vector<std::complex<double>> z ((size_t) N);
    for (int i = 0; i < n; ++i) { const int q = a + i; z[(size_t) i] = (q >= 0 && q < (int) x.size() ? x[(size_t) q] : 0.0) * (0.5 - 0.5 * std::cos (sk::twoPi * i / n)); }
    for (int i = 1, j = 0; i < N; ++i) { int bit = N >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (z[(size_t) i], z[(size_t) j]); }
    for (int len = 2; len <= N; len <<= 1) for (int i = 0; i < N; i += len) for (int k = 0; k < len / 2; ++k)
    { const auto w = std::polar (1.0, -sk::twoPi * k / len); const auto u = z[(size_t) (i + k)], v = z[(size_t) (i + k + len / 2)] * w; z[(size_t) (i + k)] = u + v; z[(size_t) (i + k + len / 2)] = u - v; }
    std::vector<double> p ((size_t) (N / 2)); for (int i = 0; i < N / 2; ++i) p[(size_t) i] = std::norm (z[(size_t) i]); return p;
}
inline double centroid (const Buf& x, int a, int n, double sr) { const auto p = spectrum (x, a, n); double s = 0, m = 1e-20; for (size_t i = 1; i < p.size(); ++i) { s += p[i] * i; m += p[i]; } return s / m * sr / (2.0 * p.size()); }
// how much sharper the wave turns at i0 than anywhere in the 10 ms before it (second difference): about 1 = no step
inline double stepAt (const Buf& x, int i0, double sr)
{
    auto d = [&] (int i) { return std::abs ((double) x[(size_t) (i + 1)] - 2.0 * x[(size_t) i] + x[(size_t) (i - 1)]); };
    double ref = 1e-6, at = 0; for (int i = i0 - (int) (0.010 * sr); i < i0 - 3; ++i) ref = std::max (ref, d (i));
    for (int i = i0 - 2; i <= i0 + 3; ++i) at = std::max (at, d (i));
    return at / ref;
}
