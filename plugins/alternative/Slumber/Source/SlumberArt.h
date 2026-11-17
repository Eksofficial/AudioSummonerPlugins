#pragma once

// Slumber art: a sleeper curled under a crowd of eyes, as a seeded stipple (plain C++, no JUCE).
// "Art units" are 170 x 170. The shape is a curled body with a bowed head on the left; the dots
// are shaded from the top right. `makeEyes` places the eyes on the body, nearest the head first,
// so they open from the head backward as the sound grows.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace slm::art
{
    constexpr float W = 170.0f, H = 170.0f;

    struct R
    {
        uint32_t s = 1u;
        float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }
    };

    struct Dot { float x, y, r, tone; };
    struct Eye { float x, y, r; };

    // signed distance (negative inside) to the sleeper: a body ellipse and a head circle
    inline float shape (float x, float y)
    {
        const float bx = (x - 92.0f) / 66.0f, by = (y - 104.0f) / 44.0f;
        const float body = (std::sqrt (bx * bx + by * by) - 1.0f) * 44.0f;
        const float head = std::sqrt ((x - 36.0f) * (x - 36.0f) + (y - 96.0f) * (y - 96.0f)) - 25.0f;
        // a shoulder joins them
        const float sh = std::sqrt ((x - 60.0f) * (x - 60.0f) + (y - 100.0f) * (y - 100.0f)) - 30.0f;
        return std::min ({ body, head, sh });
    }

    inline std::vector<Dot> makeDots()
    {
        std::vector<Dot> d; R r; r.s = 40503u;
        for (float y = 0.0f; y < H; y += 1.7f)
            for (float x = 0.0f; x < W; x += 1.7f)
            {
                const float px = x + (r.uni() - 0.5f) * 1.5f, py = y + (r.uni() - 0.5f) * 1.5f;
                const float sd = shape (px, py);
                if (sd > 0.0f)
                {
                    // a few specks of dust around the figure
                    if (sd < 9.0f && r.uni() < 0.025f) d.push_back ({ px, py, 0.4f, 0.1f });
                    continue;
                }
                const float depth = std::min (1.0f, -sd / 26.0f);
                const float light = 0.5f + 0.5f * ((px - 92.0f) * 0.4f - (py - 104.0f) * 0.9f) / 60.0f;   // from the top right
                const float tone = std::max (0.0f, std::min (1.0f, 0.15f + 0.55f * light + 0.3f * (1.0f - depth)));
                if (r.uni() < 0.30f + 0.65f * tone) d.push_back ({ px, py, 0.5f + 0.55f * tone * r.uni() + 0.15f, tone });
            }
        // the ground: a few lines of dots under the figure
        for (int i = 0; i < 420; ++i)
        {
            const float x = 4.0f + r.uni() * 162.0f, y = 150.0f + r.uni() * 14.0f;
            if (r.uni() < 0.6f * (1.0f - std::abs (x - 85.0f) / 90.0f)) d.push_back ({ x, y, 0.45f, 0.12f });
        }
        return d;
    }

    // up to n eyes on the body, none touching, nearest the head first
    inline std::vector<Eye> makeEyes (int n)
    {
        std::vector<Eye> e; R r; r.s = 7919u;
        for (int tries = 0; tries < 6000 && (int) e.size() < n; ++tries)
        {
            const float x = 14.0f + r.uni() * 150.0f, y = 62.0f + r.uni() * 90.0f;
            const float rad = 5.2f + 3.6f * r.uni();
            if (shape (x, y) > -rad - 3.0f) continue;
            bool ok = true;
            for (const auto& o : e) if (std::hypot (o.x - x, o.y - y) < o.r + rad + 2.2f) { ok = false; break; }
            if (ok) e.push_back ({ x, y, rad });
        }
        std::sort (e.begin(), e.end(), [] (const Eye& a, const Eye& b) { return std::hypot (a.x - 36.0f, a.y - 96.0f) < std::hypot (b.x - 36.0f, b.y - 96.0f); });
        return e;
    }
}
