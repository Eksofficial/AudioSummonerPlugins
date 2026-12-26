#pragma once
// Cabal's Plant: four slow, related signals that move like the biofeedback of a living plant, made by the synth (no hardware).
// A pure function of time and a seed, so a render repeats and the window can draw what has not happened yet. A touch is the one thing kept outside it.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace cnc
{
    namespace plant
    {
        struct Set { float sense = 0.5f, smooth = 0.5f; std::uint32_t seed = 1; };   // 0..1
        inline float rnd (std::uint32_t a, std::uint32_t b, std::uint32_t c)
        {
            std::uint32_t x = a * 0x9e3779b9u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu ^ (c + 0x632be59bu) * 0xc2b2ae35u;
            x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return (float) (x >> 8) * (1.0f / 16777216.0f);
        }
        inline float ease (float f) { return f * f * (3 - 2 * f); }
        inline float noise (std::uint32_t seed, double t, std::uint32_t lane)      // 0..1, a soft wander
        {
            const double k = std::floor (t); const float f = ease ((float) (t - k)); const auto i = (std::uint32_t) (std::int64_t) k; const float a = rnd (seed, i, lane), b = rnd (seed, i + 1, lane); return a + (b - a) * f;
        }
        // signal 0..3 at time t (seconds at rate 1); 0..1
        inline float at (const Set& s, int n, double t, float touchAge = 1.0e9f)
        {
            t = t < 0 ? 0 : t; const auto k = (std::uint32_t) n;
            const float drift = noise (s.seed, t * 0.31, 11), own = noise (s.seed, t * (0.55 + 0.19 * n), 20 + k);
            const double st = t * (1.3 + 0.35 * n); const double sk = std::floor (st); const auto i = (std::uint32_t) (std::int64_t) sk;      // stepped changes, glided by Smooth
            const float a = rnd (s.seed, i - 1, 40 + k), b = rnd (s.seed, i, 40 + k), g = std::max (0.02f, s.smooth), step = a + (b - a) * ease (std::min (1.0f, (float) (st - sk) / g));
            float y = 0.5f + (drift - 0.5f) * 0.55f + (own - 0.5f) * 0.5f + (step - 0.5f) * 0.42f * (1 - 0.6f * s.smooth);
            const double slot = std::floor (t * 0.8);                                  // sudden reactions: at most one a slot, more the more sensitive
            for (int back = 0; back < 4; ++back)
            {
                const double j = slot - back; if (j < 0) break; const auto q = (std::uint32_t) (std::int64_t) j;
                if (rnd (s.seed, q, 61) > 0.06f + 0.5f * s.sense) continue;
                const float age = (float) ((t * 0.8 - j - rnd (s.seed, q, 62)) / 0.8); if (age <= 0) continue;
                const float up = 1 - std::exp (-age * (40 - 34 * s.smooth)), size = (rnd (s.seed, q, 70 + k) - 0.35f) * 1.2f;
                y += size * s.sense * up * std::exp (-age * 1.7f);
            }
            if (touchAge < 8) y += (0.45f + 0.45f * s.sense) * (1 - std::exp (-touchAge * (30 - 24 * s.smooth))) * std::exp (-touchAge * (1.1f + 0.2f * n)) * (1 + 0.35f * std::sin (touchAge * (9.0f + 3.1f * n)));
            return std::min (1.0f, std::max (0.0f, y));
        }
    }
}
