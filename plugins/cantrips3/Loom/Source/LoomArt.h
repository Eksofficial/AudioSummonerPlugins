#pragma once

// Loom art: the frame of a loom, as a seeded stipple (plain C++, no JUCE), in the stage's own coordinates (520 x 420):
// two posts, a cloth beam at the top and one at the bottom, a heddle bar, finials. The grid (the cloth) is drawn over the
// middle, so no dots go there. Preview: tests/art_preview.cpp.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace lom::art
{
    constexpr float W = 520.0f, H = 420.0f;
    // the cloth, where the grid lives (stage coordinates)
    constexpr float clothX0 = 96.0f, clothY0 = 112.0f, clothX1 = 472.0f, clothY1 = 310.0f;

    inline float boxSd (float x, float y, float x0, float y0, float x1, float y1)
    {
        const float cx = 0.5f * (x0 + x1), cy = 0.5f * (y0 + y1), hx = 0.5f * (x1 - x0), hy = 0.5f * (y1 - y0);
        const float dx = std::abs (x - cx) - hx, dy = std::abs (y - cy) - hy;
        return std::sqrt (std::max (dx, 0.0f) * std::max (dx, 0.0f) + std::max (dy, 0.0f) * std::max (dy, 0.0f)) + std::min (std::max (dx, dy), 0.0f);
    }

    struct Dot { float x, y, r, tone; };

    struct R
    {
        uint32_t s = 0x1234567u;
        float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }
    };

    // which part of the frame a point is in (0 none): 1 left post, 2 right post, 3 top beam, 4 bottom beam, 5 heddle bar, 6 finial
    inline int part (float x, float y, float& sd)
    {
        float best = 1.0e9f; int id = 0;
        auto test = [&] (int i, float d) { if (d < best) { best = d; id = i; } };
        test (1, boxSd (x, y, 28.0f, 52.0f, 46.0f, 396.0f));
        test (2, boxSd (x, y, 474.0f, 52.0f, 492.0f, 396.0f));
        test (3, boxSd (x, y, 28.0f, 44.0f, 492.0f, 68.0f));
        test (4, boxSd (x, y, 28.0f, 372.0f, 492.0f, 396.0f));
        test (5, boxSd (x, y, 46.0f, 326.0f, 474.0f, 334.0f));
        test (6, boxSd (x, y, 24.0f, 36.0f, 50.0f, 48.0f));
        test (6, boxSd (x, y, 470.0f, 36.0f, 496.0f, 48.0f));
        sd = best; return best <= 0.0f ? id : 0;
    }

    inline std::vector<Dot> makeDots (uint32_t seed = 3)
    {
        std::vector<Dot> dots;
        R rng; rng.s = seed * 2654435761u + 31337u;
        const int N = 160000;
        for (int i = 0; i < N; ++i)
        {
            const float x = rng.uni() * W, y = rng.uni() * H;
            const float wb = 0.35f * (0.9f * std::sin (y * 0.19f + 0.5f) + 0.7f * std::sin (x * 0.15f - y * 0.08f + 1.1f));
            float sd; const int id = part (x, y, sd);
            if (id == 0 || sd + wb > 0.0f) continue;
            if (x > clothX0 && x < clothX1 && y > clothY0 && y < clothY1) continue;
            float tone;
            switch (id)
            {
                case 1: case 2: tone = 0.55f - 0.55f * ((x - (id == 1 ? 37.0f : 483.0f)) / 9.0f) * 0.7f + 0.06f * std::sin (y * 0.12f); break;   // a post, lit from the left
                case 3: tone = 0.35f + 0.55f * (1.0f - (y - 44.0f) / 24.0f) + 0.05f * std::sin (x * 0.2f); break;                             // a beam, lit from above
                case 4: tone = 0.35f + 0.55f * (1.0f - (y - 372.0f) / 24.0f) + 0.05f * std::sin (x * 0.2f); break;
                case 5: tone = 0.45f + 0.3f * std::sin (x * 0.5f); break;
                default: tone = 0.7f; break;
            }
            tone = std::min (1.0f, std::max (0.0f, tone));
            const float edge = std::max (0.0f, 1.0f + sd / 1.5f);
            const float p = std::min (1.0f, 0.04f + 0.7f * std::pow (tone, 2.0f) + 0.6f * edge);
            if (rng.uni() > p) continue;
            dots.push_back ({ x, y, 0.45f + 0.5f * rng.uni() * (0.5f + tone), std::min (1.0f, tone + 0.2f * edge) });
        }
        return dots;
    }
}
