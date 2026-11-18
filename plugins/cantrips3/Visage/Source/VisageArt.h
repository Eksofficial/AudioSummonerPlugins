#pragma once

// Visage art (the hooded figure of the retired Ring-song, kept for its card): a seeded stipple (plain C++, no JUCE).
// Drawn in "art units" (170 x 256): a deep hood with a hollow where the face should be,
// a long robe, two sleeves folded at the waist. The editor turns the dots into an image;
// the hollow is kept empty (two pinpoints of light are drawn in it live).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace vsg::art
{
    constexpr float W = 170.0f, H = 256.0f;
    constexpr float hollowX = 85.0f, hollowY = 60.0f;   // the face (eyes sit a little above this)

    // signed distance to an ellipse (approximate; negative inside)
    inline float ellSd (float x, float y, float cx, float cy, float rx, float ry)
    {
        const float dx = (x - cx) / rx, dy = (y - cy) / ry;
        return (std::sqrt (dx * dx + dy * dy) - 1.0f) * std::min (rx, ry);
    }

    inline float capSd (float x0, float y0, float x1, float y1, float r0, float r1, float x, float y)
    {
        const float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
        const float t = l2 > 0.0f ? std::min (1.0f, std::max (0.0f, ((x - x0) * dx + (y - y0) * dy) / l2)) : 0.0f;
        const float px = x0 + dx * t, py = y0 + dy * t;
        return std::sqrt ((x - px) * (x - px) + (y - py) * (y - py)) - (r0 + (r1 - r0) * t);
    }

    // the robe's half width from the shoulders to the hem
    inline float robeHalf (float y)
    {
        static const float ys[] = { 76, 90, 120, 170, 215, 248 }, hw[] = { 20, 38, 42, 50, 60, 70 };
        if (y <= ys[0]) return hw[0];
        for (int i = 1; i < 6; ++i)
            if (y <= ys[i]) { const float t = (y - ys[i - 1]) / (ys[i] - ys[i - 1]); return hw[i - 1] + (hw[i] - hw[i - 1]) * t; }
        return hw[5];
    }

    inline float hoodSd (float x, float y) { return ellSd (x, y, 85.0f, 50.0f, 28.0f, 43.0f); }
    inline float robeSd (float x, float y)
    {
        if (y < 74.0f || y > 250.0f) return 1.0e9f;
        return std::max (std::abs (x - 85.0f) - robeHalf (y), std::max (74.0f - y, y - 250.0f));
    }
    inline float bodySd (float x, float y) { return std::min (hoodSd (x, y), robeSd (x, y)); }
    inline float hollowSd (float x, float y) { return ellSd (x, y, hollowX, hollowY, 15.0f, 23.0f); }
    inline float sleeveSd (float x, float y)
    {
        return std::min ({ capSd (48, 112, 80, 150, 12, 9, x, y), capSd (122, 112, 90, 150, 12, 9, x, y), ellSd (x, y, 85.0f, 153.0f, 13.0f, 7.0f) });
    }

    struct Dot { float x, y, r, tone; };

    struct R
    {
        uint32_t s = 0x1234567u;
        float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }
    };

    inline std::vector<Dot> makeDots (uint32_t seed = 11)
    {
        std::vector<Dot> dots;
        R rng; rng.s = seed * 2654435761u + 777u;
        const int N = 150000;
        for (int i = 0; i < N; ++i)
        {
            const float x = rng.uni() * W, y = rng.uni() * H;
            const float wb = 0.35f * (0.9f * std::sin (y * 0.21f + 0.7f) + 0.7f * std::sin (x * 0.17f - y * 0.09f + 1.4f));
            const float sd = bodySd (x, y) + wb;
            if (sd > 0.0f) continue;
            const float hol = hollowSd (x, y);
            if (hol < -1.0f) continue;   // the dark where the face should be

            // light from the upper left; vertical folds; the hood's inner rim catches light
            float tone = 0.50f - 0.0030f * (x - 85.0f) - 0.0006f * (y - 120.0f);
            tone += 0.14f * std::cos ((x - 85.0f) * 0.27f + 2.2f * std::sin (y * 0.028f));
            if (y > 74.0f) tone *= 0.9f - 0.0016f * (y - 74.0f);   // the robe is darker than the hood, darker toward the hem
            tone += 0.30f * std::max (0.0f, 1.0f - std::abs (hol) / 5.0f) - 0.10f;   // a rim round the hollow
            tone = std::min (1.0f, std::max (0.0f, tone));

            const float edge = std::max (0.0f, 1.0f + sd / 1.6f);
            const float slv = std::max (0.0f, 1.0f - std::abs (sleeveSd (x, y)) / 1.1f);   // the sleeves' outline
            const float hlr = std::max (0.0f, 1.0f - std::abs (hol) / 1.6f);               // the hollow's outline
            const float p = std::min (1.0f, 0.03f + 0.62f * std::pow (tone, 2.0f) + 0.6f * edge + 0.5f * slv + 0.7f * hlr);
            if (rng.uni() > p) continue;
            dots.push_back ({ x, y, 0.45f + 0.5f * rng.uni() * (0.5f + tone), std::min (1.0f, tone + 0.25f * std::max (edge, hlr)) });
        }
        return dots;
    }
}
