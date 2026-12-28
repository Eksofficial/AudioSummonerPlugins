#pragma once
// Five kinds of synthetic stereo sound for the tests (voice-like, hits, whooshes, a pad, steady noise), 4 s each, and a K-weighted level meter.
#include "SkDsp.h"
#include <vector>
namespace tst
{
    struct Loud
    {
        sk::Biquad hs[2], hp[2]; double e = 0.0; long n = 0;
        void prepare (double sr) { for (int c = 0; c < 2; ++c) { hs[c].highShelf (sr, 1681.97, 4.0); hp[c].highpass (sr, 38.1, 0.5); } }
        void add (double l, double r) { const double a = hp[0].process (hs[0].process (l)), b = hp[1].process (hs[1].process (r)); e += a * a + b * b; ++n; }
        double db() const { return 10.0 * std::log10 (e / (double) std::max (1L, n) + 1.0e-14); }
    };
    inline std::vector<std::vector<float>> sounds (double sr, double seconds = 4.0)
    {
        const int N = (int) (seconds * sr); std::vector<std::vector<float>> s (5, std::vector<float> ((size_t) N * 2)); sk::Rng g; g.seed (5);
        {   // voice: pulses through moving formants, syllables, a fricative on every other one
            sk::Biquad f[3], hp; hp.highpass (sr, 4500.0, 0.7); double ph = 0.0, lp = 0.0;
            for (int i = 0; i < N; ++i)
            {
                const double t = i / sr, syl = t / 0.24, p = sk::frac (syl); const int k = (int) syl;
                if (i % 64 == 0) { static const double F[5][3] = { { 700, 1200, 2500 }, { 300, 2200, 2900 }, { 450, 900, 2400 }, { 550, 1800, 2500 }, { 350, 800, 2300 } }; for (int j = 0; j < 3; ++j) f[j].bandpass (sr, F[(k * 3) % 5][j], 6.0); }
                ph += 115.0 * (1.0 + 0.12 * std::sin (t * 3.7)) / sr; double pu = 0.0; if (ph >= 1.0) { ph -= 1.0; pu = 1.0; } lp = 0.9 * lp + pu + 0.004 * g.bip();
                double x = f[0].process (lp) + 0.6 * f[1].process (lp) + 0.35 * f[2].process (lp); x *= k % 7 == 6 ? 0.0 : std::sqrt (std::sin (sk::pi * p));
                const double n = hp.process (g.bip()); if (k % 2 && p < 0.25) x += 0.05 * n * std::sin (sk::pi * p * 4.0);
                s[0][(size_t) i * 2] = s[0][(size_t) i * 2 + 1] = (float) x;
            }
        }
        for (int i = 0; i < N; ++i)   // hits every 0.6 s
        { const double t = i / sr, u = std::fmod (t + 0.55, 0.6), e = std::exp (-u * 20.0); const float x = (float) (e * std::sin (sk::twoPi * 100.0 * u * (1.0 + 0.6 * e)) + 0.5 * std::exp (-u * 60.0) * g.bip()); s[1][(size_t) i * 2] = x; s[1][(size_t) i * 2 + 1] = 0.9f * x; }
        { sk::Biquad b[2]; for (int i = 0; i < N; ++i) { const double u = std::fmod (i / sr, 1.2) / 1.1; if (i % 32 == 0) for (auto& q : b) { const auto z = q; q.bandpass (sr, 300.0 * std::pow (10.0, 1.1 * std::pow (std::sin (sk::pi * std::min (1.0, u)), 2.0)), 1.6); q.z1 = z.z1; q.z2 = z.z2; } const double e = u < 1.0 ? std::pow (std::sin (sk::pi * u), 2.0) : 0.0, a = g.bip(), c = g.bip(); s[2][(size_t) i * 2] = (float) (e * b[0].process (a)); s[2][(size_t) i * 2 + 1] = (float) (e * b[1].process (0.7 * a + 0.7 * c)); } }
        for (int i = 0; i < N; ++i)   // pad: A minor
        { static const double F[5] = { 110, 164.8, 220, 261.6, 329.6 }; const double t = i / sr; double a = 0.0, b = 0.0; for (int j = 0; j < 5; ++j) for (int k = 1; k < 10; ++k) { a += sk::sin01 (sk::frac (F[j] * 1.002 * k * t + 0.1 * j * k)) / (k * 1.4); b += sk::sin01 (sk::frac (F[j] * 0.998 * k * t + 0.17 * j * k)) / (k * 1.4); } const double e = std::min (1.0, t / 0.4); s[3][(size_t) i * 2] = (float) (a * e); s[3][(size_t) i * 2 + 1] = (float) (b * e); }
        { sk::Biquad lp[2], hp[2]; for (int c = 0; c < 2; ++c) { lp[c].lowpass (sr, 5000.0, 0.6); hp[c].highpass (sr, 120.0, 0.6); } for (int i = 0; i < N; ++i) for (int c = 0; c < 2; ++c) s[4][(size_t) (i * 2 + c)] = (float) lp[c].process (hp[c].process (g.bip())); }
        for (auto& v : s) { double e = 0.0, m = 0.0; for (float x : v) { e += x * x; m = std::max (m, (double) std::abs (x)); } const double k = std::min (0.1 / std::sqrt (e / v.size()), 0.7 / m); for (auto& x : v) x = (float) (x * k); }
        return s;
    }
}
