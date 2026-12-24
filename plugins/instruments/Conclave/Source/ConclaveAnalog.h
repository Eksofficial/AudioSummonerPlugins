#pragma once

// Conclave, "Analog": what makes one voice of a real polysynth differ from the next, and from itself a moment later. Plain C++.
// Every voice card has small fixed tolerances (by seed and card number) and its own slow wander. All amounts are at 100 %
// ("needs service"); 30 % is a well-kept vintage polysynth. At 0 nothing here is used.

#include "SpiritIdol.h"
#include <algorithm>
#include <cmath>

namespace cnc
{
    struct Analog
    {
        float amt = 0;                                          // 0..1
        float pitch[kLayers] {}, gain[kLayers] {}, cut[2] {}, reso[2] {}, timeA = 1, timeD = 1, timeR = 1, drive = 0, lean = 0;      // pitch in semitones; cut in octaves; reso, gain: factors

        static float tol (std::uint32_t seed, int card, int what)       // -1 .. 1, fixed
        {
            osc::Rng r; r.seed (seed * 0x9e3779b1u + (std::uint32_t) card * 7919u + (std::uint32_t) what * 104729u); r.next(); return r.bi();
        }
        static float wander (std::uint32_t seed, int card, int what, double t, float hz)     // -1 .. 1, smooth, hz new targets a second
        {
            const double x = t * hz + 0.5 * (1 + tol (seed, card, what)); const long long k = (long long) x; const float f = osc::smooth01 ((float) (x - (double) k));
            const float a = tol (seed, card, what + 1000 + (int) (k % 100000) * 37), b = tol (seed, card, what + 1000 + (int) ((k + 1) % 100000) * 37);
            return a + (b - a) * f;
        }
        void work (std::uint32_t seed, int card, double t, std::uint32_t noteSeed)
        {
            const float a = amt;
            for (int l = 0; l < kLayers; ++l)
            {
                pitch[l] = a * (0.11f * tol (seed, card, 10 + l) + 0.07f * wander (seed, card, 20 + l, t, 0.3f) + 0.016f * wander (seed, card, 30 + l, t, 6.0f));
                gain[l] = std::pow (10.0f, a * (0.9f * tol (seed, card, 40 + l) + 0.25f * wander (seed, card, 50 + l, t, 0.45f) + 0.1f * wander (seed, card, 60 + l, t, 7.0f)) / 20);
            }
            for (int i = 0; i < 2; ++i)
            {
                cut[i] = a * (0.2f * tol (seed, card, 70 + i) + 0.06f * wander (seed, card, 72 + i, t, 0.2f) + 0.012f * wander (seed, card, 74 + i, t, 8.0f));
                reso[i] = 1 + a * 0.12f * tol (seed, card, 76 + i);
            }
            const float own = a * 0.025f * tol (noteSeed, card, 80);
            timeA = 1 + a * 0.22f * tol (seed, card, 81) + own; timeD = 1 + a * 0.22f * tol (seed, card, 82) + own; timeR = 1 + a * 0.22f * tol (seed, card, 83) + own;
            drive = a > 0 ? 2.0f * std::pow (a, 0.6f) : 0.0f; lean = 0.12f * (tol (seed, card, 84) < 0 ? -1.0f : 1.0f);
        }
        static float detune (std::uint32_t seed, int card, int layer, int copy, float a) { return a * 6.0f * tol (seed, card, 200 + layer * 8 + copy); }   // cents, a unison copy
    };

    // Gentle, level dependent saturation, a little lopsided (even harmonics), then the DC it makes taken out again
    struct AnalogSat
    {
        float k = 0, x1[2] {}, y1[2] {};
        void reset() { k = 0; x1[0] = x1[1] = y1[0] = y1[1] = 0; }
        static float bend (float x) { x = osc::clampf (x, -3.0f, 3.0f); const float q = x * x; return x * (27 + q) / (27 + 9 * q); }
        void process (float* l, float* r, int n, float drive, float lean)
        {
            const float to = drive, from = k > 0 ? k : drive; k = to; if (to < 1.0e-4f) return;
            const float at = bend (lean), slope = (bend (lean + 0.01f) - bend (lean - 0.01f)) / 0.02f;
            float* io[2] = { l, r };
            for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i)
            {
                const float g = std::max (1.0e-3f, from + (to - from) * (float) (i + 1) / (float) n), y = (bend (g * io[c][i] + lean) - at) / (g * slope);
                y1[c] = osc::flush (y - x1[c] + 0.9995f * y1[c]); x1[c] = y; io[c][i] = y + (y1[c] - y) * std::min (1.0f, g * 4);
            }
        }
    };
}
