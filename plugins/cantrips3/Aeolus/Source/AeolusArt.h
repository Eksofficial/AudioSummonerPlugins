#pragma once

// Aeolus art: a harp, as a seeded stipple (plain C++, no JUCE), in the stage's own coordinates (520 x 420): a pillar on the left,
// a curved neck across the top, a sound box along the bottom. The strings are drawn live (they are the bands), so no dots go on
// them. Preview: tests/art_preview.cpp.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace aeo::art
{
    constexpr float W = 520.0f, H = 420.0f;
    constexpr float stringX0 = 80.0f, stringDx = 40.0f;               // the ten strings: x = stringX0 + b * stringDx
    constexpr float botY = 304.0f;                                    // where the strings end (the top of the sound box)
    inline float topY (float x) { return 50.0f + 40.0f * std::min (1.0f, std::max (0.0f, (x - 60.0f) / 400.0f)) - 18.0f * std::sin (3.14159f * (x - 60.0f) / 400.0f) * 0.4f; }   // the neck's underside (the strings end here)

    inline float boxSd (float x, float y, float x0, float y0, float x1, float y1)
    {
        const float mx = 0.5f * (x0 + x1), my = 0.5f * (y0 + y1), hx = 0.5f * (x1 - x0), hy = 0.5f * (y1 - y0);
        const float dx = std::abs (x - mx) - hx, dy = std::abs (y - my) - hy;
        return std::sqrt (std::max (dx, 0.0f) * std::max (dx, 0.0f) + std::max (dy, 0.0f) * std::max (dy, 0.0f)) + std::min (std::max (dx, dy), 0.0f);
    }

    struct Dot { float x, y, r, tone; };

    struct R
    {
        uint32_t s = 0x1234567u;
        float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }
    };

    // 1 pillar, 2 neck, 3 sound box, 4 the scroll at the neck's tip, 5 the foot
    inline int part (float x, float y, float& sd)
    {
        float best = 1.0e9f; int id = 0;
        auto test = [&] (int i, float d) { if (d < best) { best = d; id = i; } };
        test (1, boxSd (x, y, 36.0f, 40.0f, 54.0f, 360.0f));
        { const float t = topY (x); test (2, x > 30.0f && x < 492.0f ? std::max (std::abs (y - (t - 12.0f)) - 9.0f, std::max (30.0f - x, x - 492.0f)) : 1.0e9f); }
        test (3, boxSd (x, y, 54.0f, botY, 492.0f, botY + 22.0f));
        test (4, std::sqrt ((x - 492.0f) * (x - 492.0f) + (y - 90.0f) * (y - 90.0f)) - 12.0f);
        test (5, boxSd (x, y, 28.0f, 358.0f, 66.0f, 368.0f));
        sd = best; return best <= 0.0f ? id : 0;
    }

    inline std::vector<Dot> makeDots (uint32_t seed = 21)
    {
        std::vector<Dot> dots;
        R rng; rng.s = seed * 2654435761u + 99u;
        const int N = 170000;
        for (int i = 0; i < N; ++i)
        {
            const float x = rng.uni() * W, y = rng.uni() * H;
            const float wb = 0.35f * (0.9f * std::sin (y * 0.19f + 0.5f) + 0.7f * std::sin (x * 0.15f - y * 0.08f + 1.1f));
            float sd; const int id = part (x, y, sd);
            if (id == 0 || sd + wb > 0.0f) continue;
            float tone;
            switch (id)
            {
                case 1: tone = 0.6f - 0.6f * ((x - 36.0f) / 18.0f) * 0.8f + 0.06f * std::sin (y * 0.1f); break;     // the pillar, lit from the left
                case 2: tone = 0.7f - 0.35f * std::min (1.0f, std::abs (y - (topY (x) - 12.0f)) / 9.0f) + 0.05f * std::sin (x * 0.2f); break;
                case 3: tone = 0.35f + 0.5f * (1.0f - (y - botY) / 22.0f) + 0.05f * std::sin (x * 0.17f); break;   // the sound box, lit from above
                case 4: tone = 0.85f; break;
                default: tone = 0.5f; break;
            }
            tone = std::min (1.0f, std::max (0.0f, tone));
            const float edge = std::max (0.0f, 1.0f + sd / 1.5f);
            const float p = std::min (1.0f, 0.08f + 0.95f * std::pow (tone, 2.0f) + 0.6f * edge);
            if (rng.uni() > p) continue;
            dots.push_back ({ x, y, 0.45f + 0.5f * rng.uni() * (0.5f + tone), std::min (1.0f, tone + 0.2f * edge) });
        }
        // sound holes along the box: a row of small rings
        for (int k = 0; k < 6; ++k)
        {
            const float cx = 120.0f + 64.0f * (float) k, cy = botY + 11.0f;
            for (int a = 0; a < 18; ++a) dots.push_back ({ cx + 5.0f * std::cos (a * 0.349f), cy + 4.0f * std::sin (a * 0.349f), 0.5f, 0.9f });
        }
        return dots;
    }
}
