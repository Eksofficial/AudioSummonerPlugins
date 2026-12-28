#pragma once

// The built-in ices: short synthetic sounds to ring inside. Plain C++, the same every time.
#include "SkDsp.h"
#include "GlacierParams.h"
#include <vector>

namespace glacier
{
    inline void makeIce (int kind, double sr, std::vector<float>& out)
    {
        static const double seconds[kIceKinds] = { 0, 1.2, 1.6, 2.8, 4.0, 2.2 };
        const int n = (int) (seconds[kind] * sr);
        out.assign ((size_t) n, 0.0f);
        sk::Rng r; r.seed (0x6c1ace00u + (uint32_t) kind);
        // a decaying sine: hz, from t0, amplitude, time to fall 60 dB, glide in octaves over that time
        auto ping = [&] (double hz, double t0, double amp, double t60, double glide)
        {
            double ph = r.uni();
            const int a = (int) (t0 * sr), len = std::min (n - a, (int) (t60 * sr));
            for (int i = 0; i < len; ++i)
            {
                const double t = i / sr, f = hz * std::pow (2.0, glide * t / t60);
                if (f > sr * 0.45) break;
                ph += f / sr; ph -= std::floor (ph);
                out[(size_t) (a + i)] += (float) (amp * std::exp (-6.9 * t / t60) * std::min (1.0, t / 0.0006) * sk::sin01 (ph));
            }
        };
        auto grain = [&] (double t0, double amp, double t60, double hp, double lp)
        {
            sk::Biquad h, l; h.highpass (sr, hp); l.lowpass (sr, lp);
            const int a = (int) (t0 * sr), len = std::min (n - a, (int) (t60 * sr));
            for (int i = 0; i < len; ++i)
                out[(size_t) (a + i)] += (float) (amp * std::exp (-6.9 * i / (t60 * sr)) * l.process (h.process (r.bip())));
        };

        if (kind == iceCrack)
        {
            grain (0.0, 1.0, 0.03, 1500, 12000);
            double t = 0.004;
            for (int i = 0; i < 46; ++i) { t += 0.002 + 0.03 * r.uni() * r.uni(); if (t > 1.0) break; grain (t, 0.7 * std::exp (-2.6 * t) * r.range (0.3, 1.0), r.range (0.006, 0.05), r.range (700, 4000), r.range (5000, 14000)); }
            ping (190, 0.0, 0.5, 0.5, -0.5); ping (437, 0.01, 0.25, 0.4, -0.3);
        }
        else if (kind == iceDrip)
        {
            const double at[5] = { 0.0, 0.13, 0.31, 0.56, 0.9 };
            for (int i = 0; i < 5; ++i) { const double f = r.range (700, 1500); ping (f, at[i], 0.7 * std::pow (0.72, i), 0.22, 0.9); ping (f * 2.71, at[i], 0.15 * std::pow (0.72, i), 0.08, 0.6); }
            grain (0.0, 0.08, 1.5, 300, 2500);
        }
        else if (kind == iceGlass)
        {
            const double f[9] = { 523.3, 784.9, 1046.0, 1319.5, 1760.7, 2349.1, 2960.3, 3951.0, 5274.0 };
            for (int i = 0; i < 9; ++i) { ping (f[i], 0.0, 0.3 / (1.0 + 0.25 * i), 2.7 - 0.2 * i, 0); ping (f[i] * 1.0031, 0.0, 0.2 / (1.0 + 0.25 * i), 2.5 - 0.2 * i, 0); }
            grain (0.0, 0.25, 0.02, 3000, 15000);
        }
        else if (kind == iceSlab)
        {
            const double f[8] = { 61.7, 92.9, 138.1, 207.4, 244.0, 331.0, 466.0, 701.0 };
            for (int i = 0; i < 8; ++i) ping (f[i], 0.0, 0.45 / (1.0 + 0.35 * i), 3.9 - 0.3 * i, -0.06 * (i % 3));
            grain (0.0, 0.4, 0.25, 40, 600); grain (0.0, 0.05, 3.8, 80, 900);
        }
        else   // frost: a hiss of tiny crystals that swells and settles
        {
            grain (0.0, 0.12, 2.1, 4000, 14000);
            for (int i = 0; i < 420; ++i) { const double t = 2.0 * r.uni() * r.uni(); ping (r.range (2500, 11000), t, 0.09 * r.uni(), r.range (0.01, 0.12), 0); }
        }
    }
}
