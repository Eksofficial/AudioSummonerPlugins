#pragma once

// Forge-fire art: an anvil on a stump, as a seeded stipple (plain C++, no JUCE).
// Drawn in "art units" (170 x 256). The face of the anvil is the place a hit lands (sparks fly from
// (faceX, faceY)); the editor turns the dots into an image. Preview: tests/art_preview.cpp.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ffr::art
{
    constexpr float W = 170.0f, H = 256.0f;
    constexpr float faceX = 86.0f, faceY = 62.0f;   // where a hit lands

    inline float boxSd (float x, float y, float x0, float y0, float x1, float y1)
    {
        const float cx = 0.5f * (x0 + x1), cy = 0.5f * (y0 + y1), hx = 0.5f * (x1 - x0), hy = 0.5f * (y1 - y0);
        const float dx = std::abs (x - cx) - hx, dy = std::abs (y - cy) - hy;
        return std::sqrt (std::max (dx, 0.0f) * std::max (dx, 0.0f) + std::max (dy, 0.0f) * std::max (dy, 0.0f)) + std::min (std::max (dx, dy), 0.0f);
    }
    inline float capSd (float x0, float y0, float x1, float y1, float r0, float r1, float x, float y)
    {
        const float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
        const float t = l2 > 0.0f ? std::min (1.0f, std::max (0.0f, ((x - x0) * dx + (y - y0) * dy) / l2)) : 0.0f;
        const float px = x0 + dx * t, py = y0 + dy * t;
        return std::sqrt ((x - px) * (x - px) + (y - py) * (y - py)) - (r0 + (r1 - r0) * t);
    }

    // the waist of the anvil: half width from the face down to the foot
    inline float waistHalf (float y)
    {
        static const float ys[] = { 92, 110, 128, 148, 160, 168 }, hw[] = { 34, 26, 22, 23, 32, 44 };
        if (y <= ys[0]) return hw[0];
        for (int i = 1; i < 6; ++i)
            if (y <= ys[i]) { const float t = (y - ys[i - 1]) / (ys[i] - ys[i - 1]); return hw[i - 1] + (hw[i] - hw[i - 1]) * t; }
        return hw[5];
    }
    inline float waistSd (float x, float y)
    {
        if (y < 90.0f || y > 170.0f) return 1.0e9f;
        return std::max (std::abs (x - 88.0f) - waistHalf (y), std::max (90.0f - y, y - 170.0f));
    }

    inline float anvilSd (float x, float y)
    {
        float d = boxSd (x, y, 26.0f, 62.0f, 150.0f, 92.0f);                       // the face
        d = std::min (d, capSd (30.0f, 77.0f, 4.0f, 73.0f, 15.0f, 2.5f, x, y));      // the horn
        d = std::min (d, boxSd (x, y, 148.0f, 66.0f, 164.0f, 90.0f));                // the heel
        d = std::min (d, waistSd (x, y));
        d = std::min (d, boxSd (x, y, 42.0f, 166.0f, 134.0f, 200.0f));               // the foot
        return d;
    }
    inline float stumpSd (float x, float y) { return boxSd (x, y, 56.0f, 202.0f, 120.0f, 254.0f); }

    struct Dot { float x, y, r, tone; };

    struct R
    {
        uint32_t s = 0x1234567u;
        float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }
    };

    inline std::vector<Dot> makeDots (uint32_t seed = 5)
    {
        std::vector<Dot> dots;
        R rng; rng.s = seed * 2654435761u + 4242u;
        const int N = 130000;
        for (int i = 0; i < N; ++i)
        {
            const float x = rng.uni() * W, y = rng.uni() * H;
            const float wb = 0.35f * (0.9f * std::sin (y * 0.21f + 0.3f) + 0.7f * std::sin (x * 0.17f - y * 0.09f + 0.9f));
            const float sa = anvilSd (x, y) + wb, ss = stumpSd (x, y) + wb;
            const bool onStump = ss <= 0.0f && sa > 0.0f;
            if (sa > 0.0f && ss > 0.0f) continue;
            const float sd = onStump ? ss : sa;

            float tone;
            if (! onStump)
            {
                // steel: a bright strip along the top of the face, light from the upper left, a dark belly
                tone = 0.50f - 0.0025f * (x - 86.0f) - 0.0022f * (y - 120.0f);
                if (y < 70.0f) tone += 0.35f * (1.0f - (y - 62.0f) / 8.0f) + 0.1f;
                if (y > 92.0f && y < 168.0f) tone -= 0.12f + 0.0015f * std::abs (x - 88.0f);
                tone += 0.07f * std::sin (y * 0.5f + x * 0.05f);
            }
            else
            {
                // wood: a darker block, rings of grain
                tone = 0.32f - 0.0020f * (x - 86.0f) + 0.07f * std::sin (std::sqrt ((x - 88.0f) * (x - 88.0f) * 0.2f + (y - 230.0f) * (y - 230.0f) * 0.02f) * 1.6f);
                if (y < 208.0f) tone += 0.2f;
            }
            tone = std::min (1.0f, std::max (0.0f, tone));
            const float edge = std::max (0.0f, 1.0f + sd / 1.6f);
            const float p = std::min (1.0f, 0.03f + 0.7f * std::pow (tone, 2.0f) + 0.6f * edge);
            if (rng.uni() > p) continue;
            dots.push_back ({ x, y, 0.45f + 0.5f * rng.uni() * (0.5f + tone), std::min (1.0f, tone + 0.25f * edge) });
        }
        return dots;
    }
}
