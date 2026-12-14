#pragma once

// Canopy art: a great tree seen from below, as a seeded stipple (plain C++, no JUCE).
// "Art units" are 170 x 170. The crown is a cluster of round masses over a trunk that flares into roots;
// the dots are shaded from the top right, and a few specks of dust hang around it.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace cny::art
{
    constexpr float W = 170.0f, H = 170.0f;

    struct R
    {
        uint32_t s = 1u;
        float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }
    };

    struct Dot { float x, y, r, tone; };

    inline float circle (float x, float y, float cx, float cy, float r) { return std::sqrt ((x - cx) * (x - cx) + (y - cy) * (y - cy)) - r; }

    // signed distance (negative inside) to the tree: a crown of six masses, a trunk and roots
    inline float shape (float x, float y)
    {
        float crown = circle (x, y, 85.0f, 56.0f, 36.0f);
        crown = std::min (crown, circle (x, y, 50.0f, 74.0f, 26.0f));
        crown = std::min (crown, circle (x, y, 120.0f, 74.0f, 26.0f));
        crown = std::min (crown, circle (x, y, 66.0f, 38.0f, 22.0f));
        crown = std::min (crown, circle (x, y, 106.0f, 38.0f, 22.0f));
        crown = std::min (crown, circle (x, y, 85.0f, 88.0f, 28.0f));
        // the trunk: narrow at the crown, wider at the ground, with roots that flare out over the last stretch
        const float t = std::max (0.0f, std::min (1.0f, (y - 90.0f) / 70.0f));
        const float half = 5.0f + 5.5f * t + 14.0f * t * t * t;
        const float trunk = std::max (std::abs (x - 85.0f) - half, std::max (90.0f - y, y - 160.0f));
        return std::min (crown, trunk);
    }

    inline std::vector<Dot> makeDots()
    {
        std::vector<Dot> d; R r; r.s = 22111u;
        for (float y = 0.0f; y < H; y += 1.7f)
            for (float x = 0.0f; x < W; x += 1.7f)
            {
                const float px = x + (r.uni() - 0.5f) * 1.5f, py = y + (r.uni() - 0.5f) * 1.5f;
                const float sd = shape (px, py);
                if (sd > 0.0f)
                {
                    if (sd < 9.0f && r.uni() < 0.025f) d.push_back ({ px, py, 0.4f, 0.1f });   // dust around it
                    continue;
                }
                const float depth = std::min (1.0f, -sd / 22.0f);
                const float light = 0.5f + 0.5f * ((px - 85.0f) * 0.7f - (py - 90.0f) * 0.7f) / 70.0f;   // from the top right
                const float leaf = py < 112.0f ? 0.12f * std::sin (px * 0.9f + py * 0.7f) : 0.0f;      // a ripple of leaves in the crown
                const float tone = std::max (0.0f, std::min (1.0f, 0.15f + 0.55f * light + 0.3f * (1.0f - depth) + leaf));
                if (r.uni() < 0.30f + 0.65f * tone) d.push_back ({ px, py, 0.5f + 0.55f * tone * r.uni() + 0.15f, tone });
            }
        // the ground: a few lines of dots under the tree
        for (int i = 0; i < 420; ++i)
        {
            const float x = 4.0f + r.uni() * 162.0f, y = 158.0f + r.uni() * 10.0f;
            if (r.uni() < 0.6f * (1.0f - std::abs (x - 85.0f) / 90.0f)) d.push_back ({ x, y, 0.45f, 0.12f });
        }
        return d;
    }

    // the crown's own points where a leaf can come loose (art units)
    inline std::vector<std::pair<float, float>> makeLeafPoints (int n)
    {
        std::vector<std::pair<float, float>> p; R r; r.s = 9173u;
        for (int tries = 0; tries < 4000 && (int) p.size() < n; ++tries)
        {
            const float x = 20.0f + r.uni() * 130.0f, y = 20.0f + r.uni() * 80.0f;
            if (shape (x, y) < -4.0f) p.push_back ({ x, y });
        }
        return p;
    }
}
