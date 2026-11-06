#pragma once

// Sporedom's picture (plain C++, no JUCE): a 448 x 252 cross-section of the village drawn into a memory buffer.
// Three layers of the village stand above ground (far hills, a mid terrace with the farms, the front street with the
// market), and the mycelium that carries the sound runs underneath, one thread per layer. The editor only copies the
// buffer to the screen, and this file can be rendered to a PNG offline (tests/sporedom_art_test.cpp).
//
//   Art::render (view, time, out)   draws one frame: the cached still picture (rebuilt only when something has
//                                   changed: a season, a building going up or being hurt) plus everything that moves.

#include "SporedomSim.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace spda
{
    constexpr int W = 448, H = 252, GF = 100, GM = 148, GB = 196;   // far / mid / front baselines; the ground is at GB
    using spd::kSlots; using spd::kNumSlots;

    typedef uint32_t Col;
    inline Col rgb (int r, int g, int b) { return 0xff000000u | ((uint32_t) std::max (0, std::min (255, r)) << 16) | ((uint32_t) std::max (0, std::min (255, g)) << 8) | (uint32_t) std::max (0, std::min (255, b)); }
    inline Col hx (uint32_t c) { return 0xff000000u | c; }
    inline int cr (Col c) { return (int) ((c >> 16) & 255u); }
    inline int cg (Col c) { return (int) ((c >> 8) & 255u); }
    inline int cb (Col c) { return (int) (c & 255u); }
    inline Col mix (Col a, Col b, float t)
    {
        t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
        return rgb ((int) std::lround (cr (a) * (1 - t) + cr (b) * t), (int) std::lround (cg (a) * (1 - t) + cg (b) * t), (int) std::lround (cb (a) * (1 - t) + cb (b) * t));
    }
    inline Col dark (Col c, float t = 0.3f) { return mix (c, hx (0x000000), t); }
    inline Col light (Col c, float t = 0.25f) { return mix (c, hx (0xffffff), t); }

    struct Pal
    {
        Col sky0, sky1, grass, grass2, dirt, leaf, cloud, sun; bool snow; int id;
    };
    inline Pal palette (int season)
    {
        switch (season & 3)
        {
            case 0:  return { hx (0x8fd0f0), hx (0xe4f4e0), hx (0x6fbf4a), hx (0x5ca83e), hx (0x9a7a4a), hx (0x7fd05a), hx (0xffffff), hx (0xfff0a0), false, 0 };
            case 1:  return { hx (0x4aaaf0), hx (0xbfe6ff), hx (0x4f9f2f), hx (0x3f8a28), hx (0x9a7a4a), hx (0x3f8a28), hx (0xffffff), hx (0xfff0a0), false, 1 };
            case 2:  return { hx (0xd89050), hx (0xf6d8a0), hx (0xa88a3a), hx (0x8a7030), hx (0x8a6a3a), hx (0xd8701c), hx (0xf8e8d0), hx (0xfff0a0), false, 2 };
            default: return { hx (0x9aa8c4), hx (0xe2eaf4), hx (0xeaf0f6), hx (0xd4deea), hx (0xa0a6b0), hx (0xcfd8e2), hx (0xf4f8fc), hx (0xf4f6fc), true, 3 };
        }
    }
    inline Col capCol (int i)
    {
        static const uint32_t c[7] = { 0xd8402c, 0xe89a2a, 0x8a52c8, 0x3f8ac8, 0xd86a9a, 0xc8a02a, 0x3fa88a };
        return hx (c[(i % 7 + 7) % 7]);
    }

    //==========================================================================
    // A buffer and the few things drawn into it.
    struct Fb
    {
        std::vector<Col> px;
        Fb() : px ((size_t) (W * H), 0xff000000u) {}
        inline void set (int x, int y, Col c) { if ((unsigned) x < (unsigned) W && (unsigned) y < (unsigned) H) px[(size_t) (y * W + x)] = c; }
        inline Col get (int x, int y) const { return ((unsigned) x < (unsigned) W && (unsigned) y < (unsigned) H) ? px[(size_t) (y * W + x)] : 0u; }
        inline void blend (int x, int y, Col c, float a) { if ((unsigned) x < (unsigned) W && (unsigned) y < (unsigned) H) { Col& o = px[(size_t) (y * W + x)]; o = mix (o, c, a); } }
        void rect (int x0, int y0, int x1, int y1, Col c)           // inclusive corners
        {
            x0 = std::max (0, x0); y0 = std::max (0, y0); x1 = std::min (W - 1, x1); y1 = std::min (H - 1, y1);
            for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) px[(size_t) (y * W + x)] = c;
        }
        void line (float x0, float y0, float x1, float y1, Col c)
        {
            const int n = (int) std::ceil (std::max (std::fabs (x1 - x0), std::fabs (y1 - y0))) + 1;
            for (int i = 0; i <= n; ++i) { const float t = (float) i / (float) n; set ((int) std::lround (x0 + (x1 - x0) * t), (int) std::lround (y0 + (y1 - y0) * t), c); }
        }
        // an ellipse centred (cx, cy) with radii (rx, ry); top = true draws only the upper half (a cap)
        void ellipse (float cx, float cy, float rx, float ry, Col c, bool top = false)
        {
            if (rx < 0.5f || ry < 0.5f) { set ((int) std::lround (cx), (int) std::lround (cy), c); return; }
            const int y0 = (int) std::floor (cy - ry), y1 = top ? (int) std::floor (cy) : (int) std::ceil (cy + ry);
            for (int y = y0; y <= y1; ++y)
            {
                const float dy = ((float) y + 0.5f - cy) / ry; if (dy * dy > 1.0f) continue;
                const float hw = rx * std::sqrt (1.0f - dy * dy);
                for (int x = (int) std::lround (cx - hw); x <= (int) std::lround (cx + hw); ++x) set (x, y, c);
            }
        }
        void tri (float ax, float ay, float bx, float by, float cx, float cy, Col c)
        {
            const int y0 = (int) std::floor (std::min (ay, std::min (by, cy))), y1 = (int) std::ceil (std::max (ay, std::max (by, cy)));
            for (int y = y0; y <= y1; ++y)
            {
                float xs[3]; int n = 0; const float yy = (float) y + 0.5f;
                const float px_[3] = { ax, bx, cx }, py_[3] = { ay, by, cy };
                for (int i = 0; i < 3; ++i)
                {
                    const int j = (i + 1) % 3; const float ya = py_[i], yb = py_[j];
                    if ((yy >= ya && yy < yb) || (yy >= yb && yy < ya)) xs[n++] = px_[i] + (px_[j] - px_[i]) * (yy - ya) / (yb - ya);
                }
                if (n >= 2) { const float a = std::min (xs[0], xs[1]), b = std::max (xs[0], xs[1]); for (int x = (int) std::lround (a); x <= (int) std::lround (b); ++x) set (x, y, c); }
            }
        }
        void quad (float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy, Col c) { tri (ax, ay, bx, by, cx, cy, c); tri (ax, ay, cx, cy, dx, dy, c); }
    };

    inline uint32_t hash2 (int a, int b) { uint32_t h = ((uint32_t) a * 73856093u) ^ ((uint32_t) b * 19349663u) ^ 0x9e3779b9u; h ^= h >> 13; h *= 0x5bd1e995u; return h ^ (h >> 15); }
    inline float hf (int a, int b) { return (float) (hash2 (a, b) >> 8) * (1.0f / 16777216.0f); }

    //==========================================================================
    // Pieces
    struct Ctx
    {
        Fb& fb; Pal pal; float hz = 0.0f; int key = 0;     // hz: the haze of the layer being drawn; key: a stable number for the thing drawn
        Col c (Col col) const { return mix (col, pal.sky1, hz); }
    };

    inline void spots (Ctx& k, float x, float y, float rw, float rh, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float a = 3.14f * hf (k.key, i * 3 + 1), rr = hf (k.key, i * 3 + 2);
            const float px = x + std::cos (a) * rr * rw * 0.8f, py = y - std::sin (a) * rr * rh * 0.8f;
            k.fb.ellipse (px, py, std::max (1.0f, rw * 0.11f), std::max (1.0f, rw * 0.11f), k.c (hx (0xfff6e8)));
        }
    }
    inline void cap (Ctx& k, float x, float y, float rw, float rh, Col col, int n = 4)
    {
        Fb& f = k.fb;
        f.ellipse (x, y, rw, rh, k.c (col), true);
        f.ellipse (x - rw * 0.2f, y - rh * 0.15f, rw * 0.6f, rh * 0.6f, k.c (light (col, 0.2f)), true);
        f.rect ((int) (x - rw), (int) y - 1, (int) (x + rw), (int) y, k.c (dark (col, 0.35f)));
        spots (k, x, y, rw, rh, n);
        if (k.pal.snow) f.ellipse (x, y - rh * 0.15f, rw - 1, rh * 0.85f, k.c (hx (0xf6fafe)), true);
    }
    inline void stalk (Ctx& k, float x, float base, float w, float h, Col tone = hx (0xf1e3c4))
    {
        Fb& f = k.fb;
        f.quad (x - w / 2, base, x + w / 2, base, x + w / 2 - 1, base - h, x - w / 2 + 1, base - h, k.c (tone));
        f.quad (x + 1, base, x + w / 2, base, x + w / 2 - 1, base - h, x + 1, base - h, k.c (dark (tone, 0.1f)));
        for (float yy = base - h + 5; yy < base - 2; yy += 7) f.line (x - w / 2 + 2, yy, x + w / 2 - 2, yy, k.c (dark (tone, 0.06f)));
    }
    inline void door (Ctx& k, float x, float base, float s, Col col = hx (0x6a4a2a))
    {
        k.fb.rect ((int) (x - 3 * s), (int) (base - 8 * s), (int) (x + 3 * s), (int) base - 1, k.c (col));
        k.fb.ellipse (x, base - 8 * s, 3 * s, 3 * s, k.c (col), true);
        k.fb.set ((int) (x + 2 * s), (int) (base - 4 * s), k.c (hx (0xe8c060)));
    }
    inline void wnd (Ctx& k, float x, float y, float s)
    {
        const int r = std::max (2, (int) (3 * s));
        k.fb.rect ((int) x - r, (int) y - r, (int) x + r, (int) y + r, k.c (hx (0xffe08a)));
        k.fb.line (x - r, y - r, x + r, y - r, k.c (hx (0x6a4a2a))); k.fb.line (x - r, y + r, x + r, y + r, k.c (hx (0x6a4a2a)));
        k.fb.line (x - r, y - r, x - r, y + r, k.c (hx (0x6a4a2a))); k.fb.line (x + r, y - r, x + r, y + r, k.c (hx (0x6a4a2a))); k.fb.line (x, y - r, x, y + r, k.c (hx (0x6a4a2a)));
    }

    // a building as a still picture (the sails, smoke and lit windows are added by the moving pass)
    inline void building (Ctx& k, spd::Kind kind, float x, float base, float s, Col col)
    {
        Fb& f = k.fb;
        switch (kind)
        {
            case spd::kCottage:
            {
                const float w = 22 * s, h = 20 * s; stalk (k, x, base, w, h); cap (k, x, base - h + 3 * s, 19 * s, 15 * s, col, 4);
                door (k, x - 3 * s, base, s); wnd (k, x + 6 * s, base - 13 * s, s);
                f.rect ((int) (x + 9 * s), (int) (base - h - 12 * s), (int) (x + 12 * s), (int) (base - h - 2 * s), k.c (hx (0x8a6a5a)));
                break;
            }
            case spd::kTall:
            {
                const float w = 22 * s, h = 52 * s; stalk (k, x, base, w, h); cap (k, x, base - h + 4 * s, 22 * s, 17 * s, col, 5);
                f.rect ((int) (x - 15 * s), (int) (base - 28 * s), (int) (x + 15 * s), (int) (base - 26 * s), k.c (hx (0x8a6a4a)));
                for (int i = -2; i <= 2; ++i) f.line (x + i * 6 * s, base - 28 * s, x + i * 6 * s, base - 33 * s, k.c (hx (0x8a6a4a)));
                door (k, x, base, s); wnd (k, x - 5 * s, base - 18 * s, s); wnd (k, x + 5 * s, base - 18 * s, s); wnd (k, x, base - 40 * s, s);
                f.line (x + 11 * s, base, x + 13 * s, base - 28 * s, k.c (hx (0xa07a4a)));
                break;
            }
            case spd::kTower:
            {
                const float w = 16 * s, h = 76 * s; stalk (k, x, base, w, h, hx (0xefe2cc));
                f.tri (x - 13 * s, base - h + 3 * s, x + 13 * s, base - h + 3 * s, x, base - h - 24 * s, k.c (col)); f.tri (x, base - h + 3 * s, x + 13 * s, base - h + 3 * s, x, base - h - 24 * s, k.c (dark (col, 0.2f)));
                if (k.pal.snow) f.tri (x - 8 * s, base - h - 8 * s, x + 8 * s, base - h - 8 * s, x, base - h - 24 * s, k.c (hx (0xf6fafe)));
                f.rect ((int) (x - 4 * s), (int) (base - h + 8 * s), (int) (x + 4 * s), (int) (base - h + 18 * s), k.c (hx (0x3a2a20)));
                f.ellipse (x, base - h + 14 * s, 2 * s, 3 * s, k.c (hx (0xe8c040)));
                wnd (k, x, base - 36 * s, s); door (k, x, base, s * 1.2f, hx (0x4a3a2a));
                f.line (x, base - h - 24 * s, x, base - h - 31 * s, k.c (hx (0xe8c040))); f.line (x - 2 * s, base - h - 28 * s, x + 2 * s, base - h - 28 * s, k.c (hx (0xe8c040)));
                break;
            }
            case spd::kMill:
            {
                const float w = 22 * s, h = 46 * s; stalk (k, x, base, w, h, hx (0xecdcc0)); cap (k, x, base - h + 3 * s, 17 * s, 13 * s, col, 3);
                door (k, x, base, s); wnd (k, x, base - 26 * s, s);
                break;
            }
            case spd::kBakery:
            {
                const float w = 34 * s, h = 28 * s; stalk (k, x, base, w, h); cap (k, x, base - h + 3 * s, 30 * s, 18 * s, col, 5);
                f.rect ((int) (x - 13 * s), (int) (base - 16 * s), (int) (x - 3 * s), (int) base - 5 * (int) s, k.c (hx (0x3a2a20))); f.rect ((int) (x - 11 * s), (int) (base - 14 * s), (int) (x - 5 * s), (int) (base - 7 * s), k.c (hx (0xff8a2a)));
                wnd (k, x + 8 * s, base - 16 * s, s); f.rect ((int) (x + 12 * s), (int) (base - h - 14 * s), (int) (x + 17 * s), (int) (base - h - 2 * s), k.c (hx (0x8a6a5a)));
                f.rect ((int) (x - 2 * s), (int) (base - 18 * s), (int) (x + 4 * s), (int) (base - 14 * s), k.c (hx (0xc8903a)));
                break;
            }
            case spd::kForge:
            {
                const float w = 34 * s, h = 24 * s; stalk (k, x, base, w, h, hx (0xd8ccb4)); cap (k, x, base - h + 3 * s, 28 * s, 15 * s, col, 3);
                f.rect ((int) (x - 12 * s), (int) (base - 14 * s), (int) (x - 2 * s), (int) base - 1, k.c (hx (0x2a2018))); f.rect ((int) (x - 10 * s), (int) (base - 11 * s), (int) (x - 4 * s), (int) (base - 4 * s), k.c (hx (0xff6a1a)));
                f.quad (x + 8 * s, base - 1, x + 20 * s, base - 1, x + 18 * s, base - 5 * s, x + 10 * s, base - 5 * s, k.c (hx (0x4a4e58)));
                f.rect ((int) (x + 10 * s), (int) (base - h - 14 * s), (int) (x + 14 * s), (int) (base - h), k.c (hx (0x5a5a62)));
                break;
            }
            case spd::kTavern:
            {
                const float w = 44 * s, h = 34 * s; stalk (k, x, base, w, h, hx (0xf0dcb8)); cap (k, x, base - h + 3 * s, 40 * s, 22 * s, col, 7);
                door (k, x, base, s * 1.3f); wnd (k, x - 14 * s, base - 18 * s, s); wnd (k, x + 14 * s, base - 18 * s, s);
                for (int lx : { -19, 19 }) { f.line (x + lx * s, base - 28 * s, x + lx * s, base - 24 * s, k.c (hx (0x5a3a22))); f.ellipse (x + lx * s, base - 22 * s, 2 * s, 2.5f * s, k.c (hx (0xffd23a))); }
                f.rect ((int) (x + 22 * s), (int) (base - 30 * s), (int) (x + 34 * s), (int) (base - 22 * s), k.c (hx (0x8a5a2a))); f.ellipse (x + 28 * s, base - 26 * s, 2 * s, 2 * s, k.c (hx (0xf6e8c0)));
                break;
            }
            case spd::kStore:
            {
                const float w = 38 * s, h = 26 * s; stalk (k, x, base, w, h, hx (0xefe2cc)); cap (k, x, base - h + 2 * s, 26 * s, 11 * s, col, 3);
                f.rect ((int) (x - 14 * s), (int) (base - 18 * s), (int) (x + 14 * s), (int) (base - 4 * s), k.c (hx (0x3a3a48))); f.rect ((int) (x - 13 * s), (int) (base - 17 * s), (int) (x + 13 * s), (int) (base - 5 * s), k.c (hx (0xffe9a8)));
                for (int i = -13, n = 0; i < 13; i += 6, ++n) f.quad (x + i * s, base - 19 * s, x + (i + 3) * s, base - 19 * s, x + (i + 4) * s, base - 14 * s, x + (i - 1) * s, base - 14 * s, k.c (n % 2 ? hx (0xd8402c) : hx (0xf6f0e0)));
                for (int i = 0; i < 3; ++i) { static const uint32_t gc[3] = { 0xd8402c, 0x8ac040, 0xe8a020 }; f.ellipse (x - 7 * s + i * 8 * s, base - 7 * s, 2 * s, 2 * s, k.c (hx (gc[i]))); }
                f.rect ((int) (x + 16 * s), (int) (base - 22 * s), (int) (x + 28 * s), (int) (base - 14 * s), k.c (hx (0x6a4a2a)));
                break;
            }
            case spd::kBarn:
            {
                const float w = 44 * s, h = 24 * s; stalk (k, x, base, w, h, hx (0xc8905a)); cap (k, x, base - h + 3 * s, 38 * s, 20 * s, col, 2);
                f.rect ((int) (x - 8 * s), (int) (base - 16 * s), (int) (x + 8 * s), (int) base - 1, k.c (hx (0x7a4a2a)));
                f.line (x - 8 * s, base - 16 * s, x + 8 * s, base - 1, k.c (hx (0xe8c898))); f.line (x + 8 * s, base - 16 * s, x - 8 * s, base - 1, k.c (hx (0xe8c898)));
                break;
            }
            case spd::kWell:
            {
                f.rect ((int) (x - 6 * s), (int) (base - 9 * s), (int) (x + 6 * s), (int) base - 1, k.c (hx (0x8a8a96))); f.rect ((int) (x - 6 * s), (int) (base - 9 * s), (int) (x + 6 * s), (int) (base - 7 * s), k.c (hx (0x4a7aa8)));
                f.line (x - 6 * s, base - 9 * s, x - 6 * s, base - 20 * s, k.c (hx (0x6a4a2a))); f.line (x + 6 * s, base - 9 * s, x + 6 * s, base - 20 * s, k.c (hx (0x6a4a2a)));
                f.tri (x - 9 * s, base - 20 * s, x + 9 * s, base - 20 * s, x, base - 27 * s, k.c (hx (0xa8402c)));
                break;
            }
            default: break;
        }
    }

    inline void stall (Ctx& k, float x, float base, float s, Col awn, int goods)
    {
        Fb& f = k.fb;
        f.rect ((int) (x - 15 * s), (int) (base - 22 * s), (int) (x - 13 * s), (int) base - 1, k.c (hx (0x6a4a2a))); f.rect ((int) (x + 13 * s), (int) (base - 22 * s), (int) (x + 15 * s), (int) base - 1, k.c (hx (0x6a4a2a)));
        f.rect ((int) (x - 15 * s), (int) (base - 9 * s), (int) (x + 15 * s), (int) base - 1, k.c (hx (0xa07a4a))); f.rect ((int) (x - 15 * s), (int) (base - 10 * s), (int) (x + 15 * s), (int) (base - 8 * s), k.c (hx (0xc8a06a)));
        int n = 0;
        for (int xx = -16; xx < 16; xx += 4, ++n) f.quad (x + xx * s, base - 25 * s, x + (xx + 4) * s, base - 25 * s, x + (xx + 5) * s, base - 19 * s, x + (xx - 1) * s, base - 19 * s, k.c (n % 2 ? awn : hx (0xf6f0e0)));
        static const uint32_t g[3][4] = { { 0xe8761c, 0xd8302c, 0x9ad060, 0xe8a020 }, { 0xf0d040, 0xd8302c, 0xc07a3a, 0x9ad060 }, { 0xe8a0c0, 0xc8a0e8, 0xf0d0a0, 0xd8302c } };
        for (int i = 0; i < 5; ++i) { const float gx = x - 11 * s + i * 5.5f * s; f.ellipse (gx, base - 11.5f * s, 2.4f * s, 2.4f * s, k.c (hx (g[goods % 3][i % 4]))); }
    }

    inline void tree (Ctx& k, float x, float base, float s, bool pine)
    {
        Fb& f = k.fb; const Col leaf = k.pal.leaf;
        f.rect ((int) (x - 2 * s), (int) (base - 14 * s), (int) (x + 2 * s), (int) base, k.c (hx (0x5a3a22)));
        if (pine)
        {
            for (int i = 0; i < 4; ++i)
            {
                const float yy = base - 10 * s - i * 9 * s, wd = (15 - i * 3) * s;
                f.tri (x - wd, yy, x + wd, yy, x, yy - 14 * s, k.c (k.pal.snow ? hx (0xcfd8e2) : mix (leaf, hx (0x1c4a22), 0.4f)));
                if (k.pal.snow) f.tri (x - wd * 0.7f, yy - 3 * s, x + wd * 0.7f, yy - 3 * s, x, yy - 14 * s, k.c (hx (0xffffff)));
            }
        }
        else
        {
            static const float b[4][3] = { { 0, -22, 13 }, { -8, -16, 9 }, { 8, -17, 10 }, { 0, -30, 8 } };
            for (auto& q : b) f.ellipse (x + q[0] * s, base + q[1] * s, q[2] * s, q[2] * s, k.c (leaf));
            f.ellipse (x - 2 * s, base - 31 * s, 6 * s, 5 * s, k.c (light (leaf, 0.2f)));
            if (k.pal.snow) f.ellipse (x, base - 33 * s, 9 * s, 4 * s, k.c (hx (0xffffff)));
        }
    }

    // crops: stage 0 = sprouts (spring), 1 = grown (summer), 2 = ripe (autumn), 3 = under snow (winter)
    inline void crop (Ctx& k, float x, float y, int kind, float s, int stage)
    {
        Fb& f = k.fb;
        if (stage == 3) { f.ellipse (x, y - 1, 3 * s, 2 * s, k.c (hx (0xf4f8fc)), true); return; }
        const bool sp = stage == 0;
        switch (kind)
        {
            case 0: { const float h = (sp ? 3 : 9) * s; for (int d = -2; d <= 2; d += 2) f.line (x + d * s, y, x + d * s, y - h, k.c (sp ? hx (0x8ac040) : hx (0xe0b838))); if (! sp) for (int d = -2; d <= 2; d += 2) f.ellipse (x + d * s, y - h - 1, 1, 2, k.c (hx (0xf0d060))); break; }
            case 1: { const float h = (sp ? 4 : 15) * s; f.line (x, y, x, y - h, k.c (hx (0x4f9f2f))); f.line (x + 1, y, x + 1, y - h, k.c (hx (0x4f9f2f)));
                      if (! sp) { f.line (x, y - 6 * s, x - 4 * s, y - 10 * s, k.c (hx (0x4f9f2f))); f.line (x, y - 8 * s, x + 4 * s, y - 12 * s, k.c (hx (0x4f9f2f))); f.ellipse (x + 2 * s, y - 7 * s, 1.5f * s, 2 * s, k.c (hx (0xf0d040))); } break; }
            case 2: { const float r = (sp ? 1.5f : 4.5f) * s; f.ellipse (x, y - r * 0.7f, r, r * 0.7f + 0.5f, k.c (sp ? hx (0x4f9f2f) : hx (0xe8761c))); if (! sp) f.line (x, y - r * 1.4f, x, y - r * 1.4f - 2, k.c (hx (0x4f7a2f))); break; }
            case 3: { const float r = (sp ? 1.5f : 4) * s; f.ellipse (x, y - r * 0.6f, r, r * 0.7f, k.c (hx (0x9ad060))); f.ellipse (x - r * 0.3f, y - r * 0.9f, r * 0.5f, r * 0.3f, k.c (hx (0xd0f0a0))); break; }
            case 4: { const float h = (sp ? 4 : 16) * s; f.line (x, y, x, y - h, k.c (hx (0x4f9f2f))); if (! sp) { f.ellipse (x, y - h - 1, 4 * s, 3.5f * s, k.c (hx (0xffd23a))); f.ellipse (x, y - h - 1, 2 * s, 2 * s, k.c (hx (0x5a3a1a))); } break; }
            case 5: f.tri (x - 1, y, x + 1, y, x, y + 3 * s, k.c (hx (0xe8761c))); f.line (x, y, x - 2, y - 4 * s, k.c (hx (0x4f9f2f))); f.line (x, y, x + 2, y - 4 * s, k.c (hx (0x4f9f2f))); break;
            case 6: { const float r = (sp ? 1.5f : 3.5f) * s; static const uint32_t cc[3] = { 0xe8a0c0, 0xc8a0e8, 0xf0d0a0 }; f.rect ((int) x - 1, (int) (y - r), (int) x + 1, (int) y, k.c (hx (0xf1e3c4))); f.ellipse (x, y - r, r + 1, r + 1, k.c (hx (cc[(int) x % 3])), true); break; }
            default: { const float r = (sp ? 2.0f : 5.0f) * s; f.ellipse (x, y - r * 0.7f, r, r * 0.7f, k.c (hx (0x3f8a30))); if (! sp) for (int i = 0; i < 3; ++i) f.set ((int) (x + (i - 1) * 2 * s), (int) (y - 3 * s - i % 2), k.c (hx (0xd8302c))); break; }
        }
    }

    struct FieldGeom { int x0, x1, rowY, rows; float s; };
    inline FieldGeom fieldGeom (int crop)
    {
        const int FB = GM + 34;
        static const FieldGeom g[8] = { { 6, 62, FB, 3, 0.9f }, { 68, 112, FB, 3, 0.9f }, { 118, 160, FB, 3, 0.9f }, { 166, 204, FB, 3, 0.9f }, { 210, 242, FB, 3, 0.9f },
                                        { 6, 80, FB - 26, 2, 0.7f }, { 86, 150, FB - 26, 2, 0.8f }, { 156, 242, FB - 26, 2, 0.75f } };
        return g[crop & 7];
    }
    inline void field (Ctx& k, int cropKind, int stage, float growth)
    {
        Fb& f = k.fb; const FieldGeom g = fieldGeom (cropKind); const float s = g.s, gap = 7.0f;
        const float top = g.rowY - g.rows * gap * s;
        f.rect (g.x0, (int) top - 4, g.x1, g.rowY + 2, k.c (k.pal.snow ? hx (0xc8d0d8) : hx (0x6a4a2a)));
        for (int r = 0; r < g.rows; ++r) f.line (g.x0 + 1, g.rowY - r * gap * s, g.x1 - 1, g.rowY - r * gap * s, k.c (k.pal.snow ? hx (0xb8c0c8) : dark (hx (0x6a4a2a), 0.25f)));
        for (int r = 0; r < g.rows; ++r)
            for (float xx = g.x0 + 4 * s; xx < g.x1 - 2; xx += 6 * s)
                if (hf (cropKind * 31 + r, (int) xx) < growth) crop (k, xx, g.rowY - r * gap * s - 1, cropKind, s * 0.9f, stage);
        for (int fx = g.x0; fx <= g.x1; fx += (int) (7 * s)) f.line (fx, g.rowY + 2, fx, g.rowY - 4 * s, k.c (hx (0x7a5a3a)));
        f.line (g.x0, g.rowY - 3 * s, g.x1, g.rowY - 3 * s, k.c (hx (0x9a7a52)));
    }

    inline spd::Kind drawKind (spd::Kind k) { return k; }
    inline float layerScale (int layer, spd::Kind k)
    {
        if (layer == 2) return 0.5f;
        if (layer == 1) return k == spd::kBarn ? 0.9f : (k == spd::kTall || k == spd::kStore || k == spd::kTavern ? 0.85f : (k == spd::kCottage ? 0.85f : 0.85f));
        return (k == spd::kTall || k == spd::kTower) ? 1.15f : 1.0f;
    }
    inline float baseY (int layer, int x)
    {
        if (layer == 0) return (float) GB;
        if (layer == 1) return (float) (GM + 2);
        return (float) (GF + 12 + (int) (8 * std::sin (x / 41.0)));
    }
    inline float hazeFor (int layer) { return layer == 2 ? 0.45f : (layer == 1 ? 0.2f : 0.0f); }

    //==========================================================================
    // The still picture: sky, three layers of village, soil. Rebuilt only when `sig` changes.
    class Art
    {
    public:
        // Draws one frame of the village into 'out' (W x H, ARGB).
        void render (const spd::View& v, double time, double dayShade, std::vector<Col>& out, bool audioActive)
        {
            // the picture is cached per (season, what has been built and how far, damage); the next season's picture is kept
            // for the blend over the last 12% of a season
            const uint32_t sig = signature (v);
            const int next = (v.season + 1) & 3;
            const float w = v.seasonT > 0.88f ? (v.seasonT - 0.88f) / 0.12f : 0.0f, ww = w * w * (3.0f - 2.0f * w);
            if (sig != sigA || seasonA != v.season) { drawStill (v, v.season, a); sigA = sig; seasonA = v.season; }
            if (ww > 0.0f && (sigB != sig || seasonB != next)) { drawStill (v, next, b); sigB = sig; seasonB = next; }
            out.resize ((size_t) (W * H));
            const float shade = (float) dayShade;   // 1 = day, down to ~0.55 at night
            if (ww <= 0.0f && shade >= 0.999f) std::copy (a.px.begin(), a.px.end(), out.begin());      // the common case: a plain copy
            else for (int i = 0; i < W * H; ++i)
            {
                Col c = a.px[(size_t) i];
                if (ww > 0.0f) c = mix (c, b.px[(size_t) i], ww);
                if (shade < 0.999f) c = rgb ((int) (cr (c) * shade * 0.92f), (int) (cg (c) * shade * 0.96f), (int) (cb (c) * (shade * 0.9f + 0.1f)));
                out[(size_t) i] = c;
            }
            Fb fb; fb.px.swap (out);
            drawMoving (fb, v, time, ww > 0.5f ? next : v.season, dayShade, audioActive);
            fb.px.swap (out);
        }

    private:
        Fb a, b; uint32_t sigA = 0xffffffffu, sigB = 0xffffffffu; int seasonA = -1, seasonB = -1;

        static uint32_t signature (const spd::View& v)
        {
            uint32_t h = 2166136261u;
            auto add = [&] (uint32_t x) { h ^= x; h *= 16777619u; };
            add ((uint32_t) v.season);
            for (int i = 0; i < kNumSlots; ++i)
            {
                add ((uint32_t) (v.progress[i] >= 1.0f ? 100 : (int) (v.progress[i] * 12.0f)));
                add ((uint32_t) (v.damage[i] > 0.05f ? 1 + (int) (v.damage[i] * 3.0f) : 0));
            }
            return h;
        }

        static void drawStill (const spd::View& v, int season, Fb& fb)
        {
            const Pal pal = palette (season); Ctx k { fb, pal };
            // sky, sun, clouds
            for (int y = 0; y < GF + 6; ++y) fb.rect (0, y, W - 1, y, mix (pal.sky0, pal.sky1, (float) y / (float) (GF + 5)));
            fb.ellipse (372, 40, 22, 22, mix (pal.sky1, pal.sun, 0.4f)); fb.ellipse (372, 40, 13, 13, pal.snow ? hx (0xf4f6fc) : hx (0xfff0a0));
            static const float cl[4][3] = { { 60, 30, 1.2f }, { 190, 20, 1.0f }, { 300, 52, 0.8f }, { 420, 80, 0.7f } };
            for (auto& c : cl)
            {
                static const float p[4][3] = { { 0, 0, 16 }, { 18, 3, 13 }, { -18, 5, 11 }, { 36, 6, 9 } };
                for (auto& q : p) fb.ellipse (c[0] + q[0] * c[2], c[1] + q[1] * c[2], q[2] * c[2], q[2] * c[2] * 0.5f, pal.cloud);
            }
            // far hills
            k.hz = hazeFor (2);
            for (int x = 0; x < W; ++x)
            {
                const float h = 22.0f + 12.0f * std::sin (x / 41.0f) + 7.0f * std::sin (x / 15.0f + 1.0f);
                fb.rect (x, (int) (GF - h), x, GM + 2, k.c (pal.grass2));
            }
            layerThings (k, v, 2);
            for (int x : { 20, 74, 188, 240, 330, 404 }) { k.key = x; tree (k, (float) x, GF + 14.0f, 0.5f, x % 3 == 0); }
            // mid terrace
            k.hz = hazeFor (1);
            fb.rect (0, GM, W - 1, GB + 4, k.c (pal.grass));
            for (int x = 0; x < W; ++x) fb.rect (x, GM - 3 - (int) (2 * std::sin (x / 19.0)), x, GM, k.c (pal.grass));
            for (int i = 0; i < 260; ++i) fb.set ((int) (hash2 (i, 5) % (uint32_t) W), GM + (int) (hash2 (i, 6) % (uint32_t) (GB - GM)), k.c (pal.grass2));
            for (int i = 0; i < kNumSlots; ++i)
                if (kSlots[i].kind == spd::kField && v.progress[i] > 0.0f)
                {
                    k.key = i * 17;
                    const int stage = pal.snow ? 3 : (season == 0 ? 0 : (season == 1 ? 1 : 2));
                    field (k, kSlots[i].crop, stage, v.progress[i] >= 1.0f ? 1.0f : v.progress[i]);
                }
            layerThings (k, v, 1);
            for (int x : { 8, 100, 158, 230, 284, 330, 376, 428 }) if (v.progress[0] >= 1.0f && hf (x, 3) < 0.4f + 0.6f * v.P) { k.key = x; tree (k, (float) x, GM + 4.0f, 0.8f, x % 5 == 4); }
            // front street
            k.hz = 0.0f;
            fb.rect (0, GB - 8, W - 1, GB + 5, k.c (pal.grass));
            fb.rect (0, GB - 3, W - 1, GB + 5, k.c (mix (pal.dirt, hx (0xffffff), pal.snow ? 0.5f : 0.15f)));
            for (int x = 0; x < W; x += 9) fb.set (x + (int) (hash2 (x, 2) % 5u), GB + (int) (hash2 (x, 3) % 6u) - 2, k.c (dark (pal.dirt, 0.25f)));
            for (int x = 0; x < W; ++x) fb.set (x, GB - 8 - (int) (1.5 * std::sin (x / 7.0)), k.c (pal.grass2));
            layerThings (k, v, 0);
            for (int x : { 6, 240, 444 }) if (v.progress[1] >= 1.0f) { k.key = x; tree (k, (float) x, (float) GB, 1.0f, x == 444); }
            for (int i = 0; i < 40; ++i)
            {
                const int x = (int) (hash2 (i, 11) % (uint32_t) W), y = GB - 6 + (int) (hash2 (i, 12) % 6u);
                static const uint32_t fc[4] = { 0xffb0c8, 0xffe14a, 0xc8a0ff, 0xff7a5a };
                fb.set (x, y, pal.snow ? hx (0xffffff) : hx (fc[hash2 (i, 13) % 4u]));
            }
            // soil
            for (int y = GB + 6; y < H; ++y) fb.rect (0, y, W - 1, y, mix (hx (0x4a3022), hx (0x150e0b), (float) (y - GB) / (float) (H - GB)));
            fb.rect (0, GB + 5, W - 1, GB + 8, pal.grass2);
            if (pal.snow) { fb.rect (0, GB + 3, W - 1, GB + 4, hx (0xffffff)); }
            for (int i = 0; i < 420; ++i) fb.set ((int) (hash2 (i, 21) % (uint32_t) W), GB + 10 + (int) (hash2 (i, 22) % (uint32_t) (H - GB - 10)), mix (hx (0x4a3022), hx (0x9a7a62), hf (i, 23) * 0.6f));
            for (int i = 0; i < 26; ++i)
            {
                const int x = (int) (hash2 (i, 31) % (uint32_t) W), y = GB + 14 + (int) (hash2 (i, 32) % (uint32_t) (H - GB - 18)), r = 2 + (int) (hash2 (i, 33) % 3u);
                fb.ellipse ((float) x, (float) y, (float) r, r * 0.5f, mix (hx (0x5a4a3c), hx (0x8a7a6a), hf (i, 34)));
            }
            // the mycelium: bright for the front row, medium for the terrace, faint for the hills (the moving pass adds the pulses)
            for (int layer = 2; layer >= 0; --layer)
            {
                std::vector<std::pair<int, int>> pts;
                for (int i = 0; i < kNumSlots; ++i)
                    if (kSlots[i].layer == layer && kSlots[i].kind != spd::kField && kSlots[i].kind != spd::kCampfire && v.progress[i] >= 1.0f)
                        pts.push_back ({ (int) kSlots[i].x, nodeY (layer, i) });
                std::sort (pts.begin(), pts.end());
                const Col tc = layer == 0 ? hx (0xe8f4d8) : (layer == 1 ? hx (0x86a672) : hx (0x58704c)); const int wd = layer == 0 ? 3 : (layer == 1 ? 2 : 1);
                std::vector<std::pair<int, int>> path; path.push_back ({ 0, threadY (layer) });
                for (auto& p : pts) path.push_back (p);
                path.push_back ({ W, threadY (layer) + 2 });
                for (size_t s = 0; s + 1 < path.size(); ++s)
                    for (int t = 0; t <= 60; ++t)
                    {
                        const float u = t / 60.0f, x = path[s].first + (path[s + 1].first - path[s].first) * u, y = path[s].second + (path[s + 1].second - path[s].second) * u + std::sin (u * 12.56f + (float) s) * (layer == 0 ? 3.0f : 2.0f);
                        fb.ellipse (x, y, wd * 0.5f, wd * 0.5f, tc);
                    }
            }
        }
        static int threadY (int layer) { return GB + (layer == 0 ? 21 : (layer == 1 ? 39 : 48)); }
        static int nodeY (int layer, int slot) { return GB + (layer == 0 ? 17 : (layer == 1 ? 36 : 46)) + (int) (hash2 (slot, 9) % 10u); }

        static void layerThings (Ctx& k, const spd::View& v, int layer)
        {
            Fb& fb = k.fb;
            for (int i = 0; i < kNumSlots; ++i)
            {
                const spd::Slot& sl = kSlots[i];
                if (sl.layer != layer || sl.kind == spd::kField || v.progress[i] <= 0.0f) continue;
                k.key = i * 13 + 5;
                const float s = layerScale (layer, sl.kind), x = (float) sl.x, base = baseY (layer, sl.x);
                const Col col = capCol (i * 3 + (int) sl.kind);
                if (sl.kind == spd::kCampfire) { fb.rect ((int) x - 5, (int) base - 3, (int) x + 5, (int) base - 1, k.c (hx (0x5a3a22))); fb.ellipse (x, base - 3, 4, 2, k.c (hx (0x8a8a96))); continue; }
                if (v.progress[i] < 1.0f)
                {
                    // a building site: posts, planks and a stalk growing to its height
                    const float p = v.progress[i];
                    fb.line (x - 14 * s, base, x - 14 * s, base - 30 * s, k.c (hx (0x8a6a4a))); fb.line (x + 14 * s, base, x + 14 * s, base - 30 * s, k.c (hx (0x8a6a4a)));
                    fb.line (x - 14 * s, base - 22 * s, x + 14 * s, base - 22 * s, k.c (hx (0xa07a4a)));
                    fb.rect ((int) (x - 9 * s), (int) (base - 24 * s * p), (int) (x + 9 * s), (int) base - 1, k.c (hx (0xf1e3c4)));
                    fb.rect ((int) (x + 15 * s), (int) base - 4, (int) (x + 22 * s), (int) base - 1, k.c (hx (0xc8a06a)));
                    continue;
                }
                if (sl.kind == spd::kStall) { stall (k, x, base, s, col, i); continue; }
                building (k, sl.kind, x, base, s, col);
                if (v.damage[i] > 0.05f)   // storm damage: boards and a torn cap
                {
                    const float h = 22 * s;
                    fb.line (x - 8 * s, base - h, x + 8 * s, base - 4 * s, k.c (hx (0x8a5a2a))); fb.line (x + 8 * s, base - h, x - 8 * s, base - 4 * s, k.c (hx (0x8a5a2a)));
                    fb.rect ((int) (x - 5 * s), (int) (base - h - 8 * s), (int) (x + 2 * s), (int) (base - h - 3 * s), k.c (hx (0x3a2a20)));
                }
            }
        }

        //======================================================================
        static void drawMoving (Fb& fb, const spd::View& v, double t, int season, double dayShade, bool active)
        {
            const Pal pal = palette (season); Ctx k { fb, pal };
            const bool night = dayShade < 0.85;
            for (int i = 0; i < kNumSlots; ++i)
            {
                const spd::Slot& sl = kSlots[i]; if (v.progress[i] < 1.0f) continue;
                const float s = layerScale (sl.layer, sl.kind), x = (float) sl.x, base = baseY (sl.layer, sl.x); k.hz = hazeFor (sl.layer);
                switch (sl.kind)
                {
                    case spd::kMill:   // the sails turn with the farm activity
                    {
                        const float h = 46 * s, cx = x, cy = base - h - 2 * s, rot = (float) (t * (0.4 + 1.6 * v.out[spd::oMill]));
                        for (int j = 0; j < 4; ++j)
                        {
                            const float a = rot + j * 1.5708f, ex = cx + std::cos (a) * 24 * s, ey = cy + std::sin (a) * 24 * s;
                            fb.line (cx, cy, ex, ey, k.c (hx (0x8a6a4a)));
                            fb.quad (cx + std::cos (a) * 8 * s, cy + std::sin (a) * 8 * s, ex, ey, ex - std::sin (a) * 6 * s, ey + std::cos (a) * 6 * s, cx + std::cos (a) * 8 * s - std::sin (a) * 6 * s, cy + std::sin (a) * 8 * s + std::cos (a) * 6 * s, k.c (hx (0xefe2cc)));
                        }
                        fb.ellipse (cx, cy, 2 * s, 2 * s, k.c (hx (0x5a3a22)));
                        break;
                    }
                    case spd::kBakery: smokePuffs (k, x + 14 * s, base - 28 * s - 15 * s, s, t, hx (0xd8d8e0), 6 + (v.out[spd::oBakery] > 0.1f ? 0 : -4)); break;
                    case spd::kForge: smokePuffs (k, x + 12 * s, base - 24 * s - 15 * s, s, t + 1.0, hx (0x8a8a96), v.out[spd::oForge] > 0.1f ? 6 : 2); break;
                    case spd::kCottage: smokePuffs (k, x + 10 * s, base - 20 * s - 13 * s, s * 0.8f, t + sl.x, hx (0xd8d8e0), 4); break;
                    case spd::kCampfire:
                    {
                        const float fl = 0.5f + 0.5f * (float) std::sin (t * 11.0 + 1.3);
                        fb.tri (x - 4, base - 3, x + 4, base - 3, x, base - 12 - fl * 4, hx (0xff8a2a)); fb.tri (x - 2, base - 3, x + 2, base - 3, x, base - 8 - fl * 3, hx (0xffd23a));
                        fb.blend ((int) x, (int) base - 6, hx (0xffd23a), 0.5f);
                        break;
                    }
                    default: break;
                }
                // lit windows at night glow
                if (night && sl.kind != spd::kField && sl.kind != spd::kCampfire && sl.kind != spd::kStall && sl.kind != spd::kWell)
                    for (int dx = -1; dx <= 1; ++dx) fb.blend ((int) x + dx * (int) (6 * s), (int) (base - 14 * s), hx (0xffd870), 0.8f);
            }
            // the folk
            for (int pass = 2; pass >= 0; --pass)
                for (int i = 0; i < spd::kMaxVill; ++i)
                {
                    const auto& p = v.v[i]; if (! p.alive || p.layer != pass) continue;
                    const float s = pass == 2 ? 0.5f : (pass == 1 ? 0.8f : 1.1f); k.hz = hazeFor (pass);
                    float y = pass == 0 ? (float) GB + 2 : (pass == 1 ? (float) GM + 6 : (float) GF + 12);
                    if (pass == 1 && p.task == spd::tWork && p.job == spd::jFarmer) y = (float) (GM + 34 + 3);
                    drawFolk (k, p.x, y, s, capCol (p.cap), p.task, p.mood, p.scared, (float) t + i, p.dir, p.job);
                }
            // hearts above the best friends when they are together
            for (int j = 0; j < 4; ++j)
            {
                const int a = v.pairA[j], b = v.pairB[j]; if (a < 0 || b < 0) continue;
                const auto& A = v.v[a]; const auto& B = v.v[b];
                if (A.layer == B.layer && std::fabs (A.x - B.x) < 16.0f && A.alive && B.alive)
                {
                    const float hy = (A.layer == 0 ? (float) GB - 22 : (A.layer == 1 ? (float) GM - 12 : (float) GF - 4)) - 3.0f * (float) std::sin (t * 3.0 + j);
                    heart (fb, 0.5f * (A.x + B.x), hy);
                }
            }
            // underground: nodes that glow with their building's activity, pulses of sound along the threads
            for (int layer = 0; layer < 3; ++layer)
            {
                for (int i = 0; i < kNumSlots; ++i)
                {
                    const spd::Slot& sl = kSlots[i];
                    if (sl.layer != layer || sl.kind == spd::kField || sl.kind == spd::kCampfire || v.progress[i] < 1.0f) continue;
                    const int ny = nodeY (layer, i); const float act = activityOf (v, sl.kind);
                    const Col c = capCol (i * 3 + (int) sl.kind); const float r = layer == 0 ? 5.0f : (layer == 1 ? 3.5f : 2.5f);
                    fb.line ((float) sl.x, (float) GB + 8, (float) sl.x, (float) ny, layer == 0 ? hx (0xcfe0b8) : (layer == 1 ? hx (0x7a9a6a) : hx (0x587048)));
                    if (act > 0.05f) fb.ellipse ((float) sl.x, (float) ny, r + 3.0f * act, r + 3.0f * act, mix (hx (0x150e0b), c, 0.25f + 0.3f * act));
                    fb.ellipse ((float) sl.x, (float) ny, r, r, layer == 0 ? c : mix (c, hx (0x889878), 0.4f));
                    fb.ellipse ((float) sl.x, (float) ny, r * 0.45f, r * 0.45f, mix (hx (0x889878), hx (0xfff6e8), act));
                }
                if (active)
                    for (int n = 0; n < 14; ++n)
                    {
                        const float x = std::fmod ((float) (n * 32.0 + t * (layer == 0 ? 40.0 : 24.0)), (float) W);
                        const float y = (float) threadY (layer) + std::sin (x / 70.0f * 12.56f) * (layer == 0 ? 3.0f : 2.0f);
                        fb.ellipse (x, y, layer == 0 ? 2.0f : 1.4f, layer == 0 ? 2.0f : 1.4f, hx (0xfff6a0));
                    }
            }
            // the air: snow, leaves, blossoms, pollen; storms and festivals
            for (int i = 0; i < 40; ++i)
            {
                const float fall = pal.snow ? 14.0f : (season == 2 ? 20.0f : 8.0f);
                const float x = std::fmod (hf (i, 1) * W + (float) t * (pal.snow ? 5.0f : 10.0f) * (hf (i, 4) - 0.3f), (float) W);
                const float y = std::fmod (30.0f + hf (i, 2) * (GB - 40.0f) + (float) t * fall * (0.5f + hf (i, 3)), (float) (GB - 10));
                const float sway = std::sin ((float) t * 1.3f + i) * 3.0f;
                if (pal.snow) fb.ellipse (x + sway, y, 1.0f, 1.0f, hx (0xffffff));
                else if (season == 2) fb.tri (x + sway, y, x + 3 + sway, y + 1, x + 1 + sway, y + 3, hash2 (i, 7) % 3u == 0 ? hx (0xd8a020) : (hash2 (i, 7) % 3u == 1 ? hx (0xe8602a) : hx (0xb8401c)));
                else if (season == 0) fb.set ((int) (x + sway), (int) y, hx (0xffc8d8));
                else if (i % 3 == 0) fb.blend ((int) (x + sway), (int) y, hx (0xffffc0), 0.7f);
            }
            if (v.storm > 0.5f)
            {
                for (int y = 0; y < GB; ++y) for (int x = 0; x < W; x += 1) if ((x + y * 3) % 7 == 0) fb.blend (x, y, hx (0x14182a), 0.25f);
                for (int i = 0; i < 70; ++i)
                {
                    const float x = std::fmod (hf (i, 21) * W + (float) t * 40.0f, (float) W), y = std::fmod (hf (i, 22) * GB + (float) t * 260.0f, (float) GB);
                    fb.line (x, y, x - 3, y + 9, hx (0x9ab0d8));
                }
                if (std::fmod (t, 3.7) < 0.12) for (int y = 0; y < GF; ++y) for (int x = 0; x < W; ++x) fb.blend (x, y, hx (0xffffff), 0.35f);
            }
            if (v.festival > 0.5f)
                for (int i = 0; i < 50; ++i)
                {
                    const float x = std::fmod (hf (i, 31) * W + 8.0f * (float) std::sin (t + i), (float) W), y = std::fmod (hf (i, 32) * 120.0f + (float) t * 24.0f, 140.0f) + 50.0f;
                    fb.rect ((int) x, (int) y, (int) x + 1, (int) y + 1, capCol (i));
                }
            (void) night;
        }

        static float activityOf (const spd::View& v, spd::Kind k)
        {
            switch (k)
            {
                case spd::kWell: return v.out[spd::oWell]; case spd::kBakery: return v.out[spd::oBakery]; case spd::kStall: return v.out[spd::oStall] * 3.0f;
                case spd::kStore: return v.out[spd::oStore]; case spd::kForge: return v.out[spd::oForge]; case spd::kTavern: return v.out[spd::oTavern];
                case spd::kTower: return v.out[spd::oTower]; case spd::kMill: return v.out[spd::oMill]; case spd::kBarn: return v.out[spd::oFarm];
                default: return 0.15f;
            }
        }

        static void smokePuffs (Ctx& k, float x, float y, float s, double t, Col c, int n)
        {
            for (int i = 0; i < n; ++i)
            {
                const float age = std::fmod ((float) (t * 0.8 + i * 0.37), 2.4f), u = age / 2.4f;
                const float xx = x + std::sin ((float) (i * 1.3 + t * 0.7)) * 2.0f * s + u * 5.0f * s, yy = y - u * 26.0f * s;
                const float r = std::max (1.0f, (1.0f + u * 3.0f) * s);
                k.fb.ellipse (xx, yy, r, r, k.c (mix (c, k.pal.sky1, u * 0.8f)));
            }
        }

        static void heart (Fb& fb, float x, float y)
        {
            static const char* rows[5] = { ".##.##.", "#######", "#######", ".#####.", "..###.." };
            // (a 7 x 5 heart; the lower rows are narrower)
            for (int j = 0; j < 5; ++j) for (int i = 0; i < 7; ++i) if (rows[j][i] == '#') fb.set ((int) x - 3 + i, (int) y + j, hx (0xe8405a));
            fb.set ((int) x - 2, (int) y + 1, hx (0xffa0b0));
        }

        static void drawFolk (Ctx& k, float x, float base, float s, Col capc, int task, float mood, float scared, float t, int dir, int job)
        {
            Fb& f = k.fb; const int r = (int) (4 * s) + 1, hgt = (int) (8 * s);
            const bool walking = task == spd::tWork || task == spd::tWander || task == spd::tFlee || task == spd::tSocial;
            const int bob = walking ? (int) (std::fabs (std::sin (t * 8.0f)) * 1.5f * s) : 0;
            const int rest = task == spd::tRest ? 1 : 0;
            f.rect ((int) (x - s) - 1, (int) base - hgt - bob + rest, (int) (x + s) + 1, (int) base - 2 - bob, k.c (hx (0xf1e3c4)));
            f.rect ((int) (x - 2 * s) - 1, (int) base - 2 - bob, (int) x - 1, (int) base - bob, k.c (hx (0xd8c8a4))); f.rect ((int) x + 1, (int) base - 2 - bob, (int) (x + 2 * s) + 1, (int) base - bob, k.c (hx (0xd8c8a4)));
            f.ellipse (x, base - hgt - bob + 1 + rest, (float) r + 1, (float) r, k.c (task == spd::tArgue ? dark (capc, 0.3f) : capc), true);
            f.set ((int) x - r / 2, (int) base - hgt - bob - r / 2, k.c (hx (0xfff6e8)));
            f.set ((int) x - 1, (int) base - hgt - bob + 2 + rest, hx (0x1e140a)); f.set ((int) x + 1, (int) base - hgt - bob + 2 + rest, hx (0x1e140a));
            if (mood > 0.55f) f.set ((int) x, (int) base - hgt - bob + 4 + rest, hx (0x8a3a2a));
            if (job == spd::jFarmer && task == spd::tWork) f.line (x + 3 * s, base - hgt - bob + 2, x + 6 * s * (float) dir, base - 2 - bob, k.c (hx (0x7a5230)));
            if (job == spd::jBuilder && task == spd::tWork) { const float sw = std::sin (t * 9.0f); f.line (x + 2 * s * (float) dir, base - hgt - bob + 3, x + 6 * s * (float) dir, base - hgt - bob - 1 + 3 * sw, k.c (hx (0x7a5230))); }
            if (task == spd::tArgue || scared > 0.0f) { f.rect ((int) x, (int) base - hgt - r - 7 - bob, (int) x, (int) base - hgt - r - 4 - bob, task == spd::tArgue ? hx (0xff3a2a) : hx (0xffd23a)); f.set ((int) x, (int) base - hgt - r - 2 - bob, task == spd::tArgue ? hx (0xff3a2a) : hx (0xffd23a)); }
        }
    };
}
