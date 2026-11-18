#pragma once

// Shroom art: a mushroom, as a seeded stipple (plain C++, no JUCE), in the stage's own coordinates (520 x 420).
// The cap spreads over the top, its gills are the grid (drawn over the middle, so no dots go there), the stem
// stands below with its skirt, and two small ones grow beside it. Preview: tests/art_preview.cpp.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace shr::art
{
    constexpr float W = 520.0f, H = 420.0f;
    // the gills, where the grid lives (stage coordinates)
    constexpr float gillX0 = 96.0f, gillY0 = 112.0f, gillX1 = 472.0f, gillY1 = 310.0f;
    constexpr float cx = 284.0f;   // the mushroom's axis (the middle of the grid)

    inline float ellSd (float x, float y, float ex, float ey, float rx, float ry)
    {
        const float dx = (x - ex) / rx, dy = (y - ey) / ry;
        return (std::sqrt (dx * dx + dy * dy) - 1.0f) * std::min (rx, ry);
    }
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

    struct Spot { float x, y, r; };
    inline const Spot kSpots[] = { { 230, 74, 11 }, { 314, 62, 9 }, { 356, 86, 12 }, { 190, 92, 8 }, { 272, 94, 7 }, { 404, 100, 8 }, { 152, 102, 6 }, { 336, 50, 6 }, { 232, 50, 5 } };

    // which part a point is in (0 none): 1 the cap, 2 the stem, 3 the skirt, 4 a small cap, 5 a small stem, 6 the ground
    inline int part (float x, float y, float& sd)
    {
        float best = 1.0e9f; int id = 0;
        auto test = [&] (int i, float d) { if (d < best) { best = d; id = i; } };
        test (1, y <= 114.0f ? ellSd (x, y, cx, 112.0f, 198.0f, 70.0f) : 1.0e9f);
        {   // the stem: a little wider at the foot
            const float u = std::min (1.0f, std::max (0.0f, (y - 310.0f) / 80.0f)), hw = 40.0f + 16.0f * u * u;
            test (2, std::max (std::abs (x - cx) - hw, std::max (308.0f - y, y - 392.0f)));
        }
        test (3, ellSd (x, y, cx, 326.0f, 62.0f, 8.0f));
        test (2, ellSd (x, y, cx, 392.0f, 74.0f, 11.0f));
        test (4, y <= 386.0f ? ellSd (x, y, 404.0f, 386.0f, 24.0f, 17.0f) : 1.0e9f);
        test (5, boxSd (x, y, 399.0f, 386.0f, 409.0f, 404.0f));
        test (4, y <= 392.0f ? ellSd (x, y, 448.0f, 392.0f, 15.0f, 11.0f) : 1.0e9f);
        test (5, boxSd (x, y, 444.0f, 392.0f, 452.0f, 406.0f));
        sd = best; return best <= 0.0f ? id : 0;
    }

    inline std::vector<Dot> makeDots (uint32_t seed = 9)
    {
        std::vector<Dot> dots;
        R rng; rng.s = seed * 2654435761u + 8128u;
        const int N = 170000;
        for (int i = 0; i < N; ++i)
        {
            const float x = rng.uni() * W, y = rng.uni() * H;
            const float wb = 0.35f * (0.9f * std::sin (y * 0.19f + 0.5f) + 0.7f * std::sin (x * 0.15f - y * 0.08f + 1.1f));
            float sd; const int id = part (x, y, sd);
            if (id == 0 || sd + wb > 0.0f) continue;
            if (x > gillX0 && x < gillX1 && y > gillY0 && y < gillY1) continue;
            float tone = 0.5f; bool spot = false;
            switch (id)
            {
                case 1: case 4:
                {
                    const float hx = id == 1 ? cx - 70.0f : 398.0f, hy = id == 1 ? 70.0f : 378.0f, sc = id == 1 ? 190.0f : 30.0f;   // the highlight: upper left
                    tone = 0.85f - 0.75f * std::min (1.0f, std::sqrt ((x - hx) * (x - hx) + (y - hy) * (y - hy)) / sc);
                    for (const auto& sp : kSpots) if (id == 1 && std::hypot (x - sp.x, y - sp.y) < sp.r) spot = true;
                    if (id == 1 && y > 100.0f) tone += 0.12f;   // the lip of the cap is paler
                    break;
                }
                case 2: case 5: tone = 0.6f - 0.6f * std::min (1.0f, std::max (0.0f, (x - (id == 2 ? cx : 404.0f) + 40.0f) / 80.0f)) + 0.05f * std::sin (y * 0.4f); break;   // lit from the left
                case 3: tone = 0.8f; break;
                default: tone = 0.5f; break;
            }
            if (spot) tone = 0.98f;
            tone = std::min (1.0f, std::max (0.0f, tone));
            const float edge = std::max (0.0f, 1.0f + sd / 1.5f);
            const float p = std::min (1.0f, 0.08f + 0.95f * std::pow (tone, 2.0f) + 0.6f * edge + (spot ? 0.3f : 0.0f));
            if (rng.uni() > p) continue;
            dots.push_back ({ x, y, 0.45f + 0.5f * rng.uni() * (0.5f + tone), std::min (1.0f, tone + 0.2f * edge) });
        }
        // a few specks of ground
        for (int i = 0; i < 700; ++i)
        {
            const float x = 56.0f + rng.uni() * 410.0f, y = 396.0f + rng.uni() * 4.0f;
            if (std::abs (x - cx) < 78.0f) continue;
            dots.push_back ({ x, y, 0.4f + 0.3f * rng.uni(), 0.2f + 0.3f * rng.uni() });
        }
        return dots;
    }
}
