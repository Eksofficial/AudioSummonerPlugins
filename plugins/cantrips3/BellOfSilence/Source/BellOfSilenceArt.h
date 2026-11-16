#pragma once

// Bell of Silence art: the hand and the bell, as a seeded stipple (plain C++, no JUCE).
// Drawn in "art units" (170 x 256): a hand reaching down from the top right to pinch the
// loop of a bell, in verdigris dots on black, like an old engraving. The editor turns the
// dots into two images (the hand stays, the bell swings on the loop at (85, 118)).
// Preview: tests/art_preview.cpp.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace bos::art
{
    constexpr float W = 170.0f, H = 256.0f;
    constexpr float pivotX = 85.0f, pivotY = 118.0f;

    struct Cap { float x0, y0, x1, y1, r0, r1; };

    // the hand: forearm, palm, the pinching finger and thumb, three curled fingers behind
    inline const Cap kHand[] = {
        { 124, -16, 110, 34, 17, 15 },    // forearm
        { 102, 46, 118, 58, 22, 21 },     // palm
        { 90, 66, 79, 88, 10, 8.2f },     // index, first joint
        { 79, 88, 85, 106, 8.2f, 6.2f },  // index, tip (pinching the loop)
        { 114, 74, 110, 96, 10, 8.2f },   // thumb
        { 110, 96, 95, 111, 8.2f, 6.0f }, // thumb tip
        { 122, 70, 136, 92, 9, 8 },       // middle, curled
        { 136, 92, 128, 106, 8, 6.4f },
        { 132, 64, 148, 82, 8, 7 },       // ring
        { 148, 82, 142, 96, 7, 5.8f },
        { 140, 56, 156, 70, 6.5f, 5.5f }, // little finger
        { 156, 70, 152, 82, 5.5f, 4.5f },
    };

    // signed distance to a capsule (negative inside)
    inline float capSd (const Cap& c, float x, float y)
    {
        const float dx = c.x1 - c.x0, dy = c.y1 - c.y0, l2 = dx * dx + dy * dy;
        const float t = l2 > 0.0f ? std::min (1.0f, std::max (0.0f, ((x - c.x0) * dx + (y - c.y0) * dy) / l2)) : 0.0f;
        const float px = c.x0 + dx * t, py = c.y0 + dy * t;
        return std::sqrt ((x - px) * (x - px) + (y - py) * (y - py)) - (c.r0 + (c.r1 - c.r0) * t);
    }

    inline float handSd (float x, float y)
    {
        float d = 1.0e9f;
        for (const auto& c : kHand) d = std::min (d, capSd (c, x, y));
        return d;
    }

    // the bell: half width from the crown (y 126) to the lip (y 238)
    constexpr float kCrown = 126.0f, kLip = 238.0f;
    inline float bellHalfWidth (float y)
    {
        const float u = std::min (1.0f, std::max (0.0f, (y - kCrown) / (kLip - kCrown)));
        return 5.0f + 26.0f * std::pow (u, 0.45f) + 31.0f * std::pow (u, 5.0f);
    }

    inline float bellSd (float x, float y)
    {
        float d = 1.0e9f;
        // the body
        if (y >= kCrown - 4.0f && y <= kLip + 3.0f)
        {
            const float hw = bellHalfWidth (y);
            const float ex = std::abs (x - pivotX) - hw;
            const float ey = std::max (kCrown - y, y - kLip);
            d = std::min (d, std::max (ex, ey));
            if (y < kCrown) d = std::min (d, std::sqrt (std::max (0.0f, ex + 6.0f) * std::max (0.0f, ex + 6.0f) + (kCrown - y) * (kCrown - y)) - 6.0f);
        }
        // the loop (a ring, a little taller than wide)
        {
            const float dx = (x - pivotX) / 0.9f, dy = (y - (pivotY + 2.0f)) / 1.1f;
            d = std::min (d, std::abs (std::sqrt (dx * dx + dy * dy) - 7.4f) - 2.6f);
        }
        // the clapper
        {
            const float dx = x - pivotX, dy = (y - (kLip + 7.0f)) * 1.15f;
            d = std::min (d, std::sqrt (dx * dx + dy * dy) - 5.0f);
        }
        return d;
    }

    struct Dot { float x, y, r; float tone; bool bell; };

    // a small seeded generator, so the picture is the same every time
    struct R
    {
        uint32_t s = 0x1234567u;
        float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }
    };

    inline float wob (float x, float y, float ph)   // hand-drawn wobble of the outline
    {
        return 0.9f * std::sin (y * 0.21f + ph) + 0.7f * std::sin (x * 0.17f - y * 0.09f + 2.0f * ph);
    }

    inline std::vector<Dot> makeDots (uint32_t seed = 7)
    {
        std::vector<Dot> dots;
        R rng; rng.s = seed * 2654435761u + 12345u;
        const int N = 120000;
        for (int layer = 0; layer < 2; ++layer)
            for (int i = 0; i < N; ++i)
            {
                const float x = rng.uni() * W, y = rng.uni() * H;
                const float wb = wob (x, y, layer ? 1.3f : 0.4f) * 0.35f;
                const float sd = (layer ? bellSd (x, y) : handSd (x, y)) + wb;
                if (sd > 0.0f) continue;
                // light from the upper left: lit side bright, the far side dark
                float tone;
                if (layer == 1)
                {
                    const float hw = std::max (4.0f, bellHalfWidth (y));
                    const float nx = (x - pivotX) / hw;                 // -1 left .. 1 right
                    tone = 0.58f - 0.6f * nx + 0.08f * std::sin (y * 0.35f);
                    if (y > kLip - 7.0f && y < kLip + 3.0f) tone += 0.25f;   // the lip catches the light
                    if (y < kCrown) tone = 0.55f;
                }
                else
                {
                    tone = 0.62f - 0.0035f * (x - 80.0f) - 0.0014f * (y - 40.0f);
                    tone += 0.35f * std::min (1.0f, -sd / 6.0f) - 0.2f;       // rounder: lighter toward the middle of a finger
                }
                tone = std::min (1.0f, std::max (0.0f, tone));
                const float edge = std::max (0.0f, 1.0f + sd / 1.6f);         // 1 at the outline, 0 at 1.6 in
                const float p = std::min (1.0f, 0.03f + 0.7f * std::pow (tone, 2.2f) + 0.5f * edge);
                if (rng.uni() > p) continue;
                dots.push_back ({ x, y, 0.45f + 0.5f * rng.uni() * (0.5f + tone), std::min (1.0f, tone + 0.25f * edge), layer == 1 });
            }
        return dots;
    }
}
