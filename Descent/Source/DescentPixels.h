#pragma once

// Descent's stage, drawn like a diorama: pixel sprites standing in pixel
// rooms, with the depth and light of a 3D scene on top (the far wall and the
// far floor out of focus, torches that glow and flicker, light pools, soft
// shadows, embers and dust, a vignette and a colour grade).
//
// Plain C++ (no JUCE), so it can be rendered and checked offline. The editor
// hands it a scene and the figures, and gets back 0xAARRGGBB pixels.
//
// The room is drawn at a third of the size (one room pixel = 3 x 3 screen
// pixels, like the sprites) and cached until the scene or the size changes;
// each frame only adds the figures, the light and the particles.

#include "DescentSprites.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>

namespace dsc::px
{
    struct Rgb { float r = 0.0f, g = 0.0f, b = 0.0f; };
    inline Rgb rgbOf (uint32_t c) { return { (float) ((c >> 16) & 255) / 255.0f, (float) ((c >> 8) & 255) / 255.0f, (float) (c & 255) / 255.0f }; }
    inline Rgb operator* (Rgb a, float k) { return { a.r * k, a.g * k, a.b * k }; }
    inline Rgb operator* (Rgb a, Rgb b) { return { a.r * b.r, a.g * b.g, a.b * b.b }; }
    inline Rgb operator+ (Rgb a, Rgb b) { return { a.r + b.r, a.g + b.g, a.b + b.b }; }
    inline Rgb mix (Rgb a, Rgb b, float t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }

    inline uint32_t hash32 (uint32_t x)
    {
        x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
        return x;
    }
    // A repeatable random number in 0..1 for (a, b, seed).
    inline float h01 (int a, int b, uint32_t seed)
    {
        return (float) (hash32 ((uint32_t) a * 73856093u ^ (uint32_t) b * 19349663u ^ (seed + 1u) * 83492791u) & 0xffffffu) / 16777215.0f;
    }
    inline float clamp01 (float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
    inline float smooth (float e0, float e1, float x) { const float t = clamp01 ((x - e0) / (e1 - e0)); return t * t * (3.0f - 2.0f * t); }

    //==========================================================================
    // Sprites, decoded once (with their outline)
    enum GlowKind : uint8_t { glNone = 0, glFlame, glEye, glHoly, glCold };

    struct Sprite
    {
        int w = 0, h = 0, waist = 0;              // waist: rows above it breathe
        std::vector<uint32_t> px;                 // 0xAARRGGBB, 0 = empty
        std::vector<uint8_t> glow;                // GlowKind per pixel
        struct GlowPx { int x, y; uint8_t kind; Rgb c; };
        std::vector<GlowPx> glows;
    };

    inline Sprite decodeSprite (const char* art)
    {
        std::vector<std::string_view> rows;
        {
            const char* p = art;
            while (*p != 0)
            {
                const char* e = p;
                while (*e != 0 && *e != '\n') ++e;
                rows.emplace_back (p, (size_t) (e - p));
                p = *e == '\n' ? e + 1 : e;
            }
        }
        int w = 0;
        for (auto& r : rows) w = std::max (w, (int) r.size());
        Sprite s;
        s.w = w + 2; s.h = (int) rows.size() + 2;
        s.px.assign ((size_t) (s.w * s.h), 0u);
        s.glow.assign ((size_t) (s.w * s.h), (uint8_t) glNone);
        for (int y = 0; y < (int) rows.size(); ++y)
            for (int x = 0; x < (int) rows[(size_t) y].size(); ++x)
            {
                const char ch = rows[(size_t) y][(size_t) x];
                if (ch == '.') continue;
                uint32_t c = 0;
                for (auto& e : kPal) if (e.c == ch) { c = e.argb; break; }
                const size_t i = (size_t) ((y + 1) * s.w + x + 1);
                s.px[i] = c;
                const uint8_t k = (ch == '*' || ch == 'O' || ch == '#') ? glFlame
                                : (ch == '!' || ch == '?') ? glEye
                                : ch == '+' ? glHoly
                                : ch == '^' ? glCold : glNone;
                s.glow[i] = k;
                if (k != glNone) s.glows.push_back ({ x + 1, y + 1, k, rgbOf (c) });
            }
        // the outline: every empty pixel touching a filled one
        const auto filled = s.px;
        for (int y = 0; y < s.h; ++y)
            for (int x = 0; x < s.w; ++x)
            {
                if (filled[(size_t) (y * s.w + x)] != 0) continue;
                const bool touch = (x > 0 && filled[(size_t) (y * s.w + x - 1)]) || (x + 1 < s.w && filled[(size_t) (y * s.w + x + 1)])
                                || (y > 0 && filled[(size_t) ((y - 1) * s.w + x)]) || (y + 1 < s.h && filled[(size_t) ((y + 1) * s.w + x)]);
                if (touch) s.px[(size_t) (y * s.w + x)] = kOutline;
            }
        s.waist = (int) std::lround (s.h * 0.45);
        return s;
    }

    inline const Sprite& sprite (int id)
    {
        static const std::vector<Sprite> all = []
        {
            std::vector<Sprite> v;
            for (int i = 0; i < kNumSprites; ++i) v.push_back (decodeSprite (kSpriteArt[i]));
            return v;
        }();
        return all[(size_t) std::clamp (id, 0, kNumSprites - 1)];
    }

    //==========================================================================
    struct Frame
    {
        int w = 0, h = 0;
        std::vector<float> c;    // r g b, linear-ish 0..1 (more is brighter than white)
        void resize (int W, int H) { w = W; h = H; c.assign ((size_t) W * (size_t) H * 3, 0.0f); }
        float* at (int x, int y) { return c.data() + ((size_t) y * (size_t) w + (size_t) x) * 3; }
        void set (int x, int y, Rgb v) { auto* p = at (x, y); p[0] = v.r; p[1] = v.g; p[2] = v.b; }
        Rgb get (int x, int y) { auto* p = at (x, y); return { p[0], p[1], p[2] }; }
        void add (int x, int y, Rgb v) { if (x < 0 || y < 0 || x >= w || y >= h) return; auto* p = at (x, y); p[0] += v.r; p[1] += v.g; p[2] += v.b; }
        void mul (int x, int y, float k) { if (x < 0 || y < 0 || x >= w || y >= h) return; auto* p = at (x, y); p[0] *= k; p[1] *= k; p[2] *= k; }
    };

    // Three box blurs (close to a Gaussian), radius r, rows y0..y1 only.
    inline void blur (Frame& f, int r, int y0 = 0, int y1 = -1)
    {
        if (r <= 0) return;
        if (y1 < 0) y1 = f.h;
        std::vector<float> line ((size_t) std::max (f.w, f.h) * 3);
        for (int pass = 0; pass < 3; ++pass)
        {
            for (int y = y0; y < y1; ++y)   // across
            {
                float* row = f.at (0, y);
                std::copy (row, row + f.w * 3, line.begin());
                float s[3] = { 0, 0, 0 };
                for (int k = -r; k <= r; ++k) { const int x = std::clamp (k, 0, f.w - 1); for (int c = 0; c < 3; ++c) s[c] += line[(size_t) x * 3 + (size_t) c]; }
                const float inv = 1.0f / (float) (2 * r + 1);
                for (int x = 0; x < f.w; ++x)
                {
                    for (int c = 0; c < 3; ++c) row[x * 3 + c] = s[c] * inv;
                    const int xa = std::clamp (x + r + 1, 0, f.w - 1), xb = std::clamp (x - r, 0, f.w - 1);
                    for (int c = 0; c < 3; ++c) s[c] += line[(size_t) xa * 3 + (size_t) c] - line[(size_t) xb * 3 + (size_t) c];
                }
            }
            for (int x = 0; x < f.w; ++x)   // down
            {
                for (int y = y0; y < y1; ++y) for (int c = 0; c < 3; ++c) line[(size_t) (y - y0) * 3 + (size_t) c] = f.at (x, y)[c];
                const int n = y1 - y0;
                float s[3] = { 0, 0, 0 };
                for (int k = -r; k <= r; ++k) { const int y = std::clamp (k, 0, n - 1); for (int c = 0; c < 3; ++c) s[c] += line[(size_t) y * 3 + (size_t) c]; }
                const float inv = 1.0f / (float) (2 * r + 1);
                for (int y = 0; y < n; ++y)
                {
                    for (int c = 0; c < 3; ++c) f.at (x, y + y0)[c] = s[c] * inv;
                    const int ya = std::clamp (y + r + 1, 0, n - 1), yb = std::clamp (y - r, 0, n - 1);
                    for (int c = 0; c < 3; ++c) s[c] += line[(size_t) ya * 3 + (size_t) c] - line[(size_t) yb * 3 + (size_t) c];
                }
            }
        }
    }

    // A soft light: adds col * k * (1 - d^2)^2 inside radius.
    inline void glowAt (Frame& f, float cx, float cy, float radius, Rgb col, float k, float squashY = 1.0f)
    {
        if (radius < 0.5f || k <= 0.0f) return;
        const int x0 = std::max (0, (int) (cx - radius)), x1 = std::min (f.w - 1, (int) (cx + radius));
        const int y0 = std::max (0, (int) (cy - radius * squashY)), y1 = std::min (f.h - 1, (int) (cy + radius * squashY));
        const float inv = 1.0f / (radius * radius);
        for (int y = y0; y <= y1; ++y)
        {
            const float dy = ((float) y - cy) / squashY;
            for (int x = x0; x <= x1; ++x)
            {
                const float dx = (float) x - cx;
                const float d2 = (dx * dx + dy * dy) * inv;
                if (d2 >= 1.0f) continue;
                const float a = (1.0f - d2) * (1.0f - d2) * k;
                f.add (x, y, col * a);
            }
        }
    }

    //==========================================================================
    enum SceneKind { scnFight = 0, scnMenu, scnMap, scnAltar, scnStart, scnEnd };

    struct Actor
    {
        int sprite = sprCultist;
        float x = 0.0f, y = 0.0f;   // the feet, in screen pixels
        int scale = 3;
        float flash = 0.0f;         // 0..1: white (struck)
        float red = 0.0f;           // 0..1: red (hurt)
        float phase = 0.0f;         // breathing offset
        float aura = 0.0f;          // a glow behind it (a boss, the frenzy)
        Rgb auraCol { 1.0f, 0.2f, 0.15f };
        float alpha = 1.0f;
    };

    struct Scene
    {
        int act = 0;                // 0 the Catacombs, 1 the Drowned Temple, 2 the Hall of Heroes
        int kind = scnFight;
        float horizon = 196.0f;     // where the wall meets the floor
        float focusY = 252.0f;      // the floor is sharpest here
        float dim = 0.0f;           // 0..1: darker, behind windows
        bool blurAll = false;       // the whole room out of focus
        float beat = -1.0f;         // 0..1 since the beat (a ring on the floor), < 0: none
        float beatX = 270.0f, beatY = 252.0f;
        float redGrade = 0.0f, goldGrade = 0.0f;
        uint32_t seed = 1;
    };

    class Stage
    {
    public:
        // Draws the scene into argb (0xAARRGGBB rows of strideWords).
        void render (const Scene& s, std::vector<Actor> actors, double time, int w, int h, uint32_t* argb, int strideWords)
        {
            if (w < 64 || h < 64) return;   // too small to hold a room (the Pit is 540 wide)
            if (w != bw || h != bh || s.act != built.act || s.kind != built.kind || s.horizon != built.horizon || s.focusY != built.focusY
                || s.dim != built.dim || s.blurAll != built.blurAll || s.seed != built.seed)
                build (s, w, h);
            frame.c = base.c;
            const float t = (float) time;

            // the light sources breathe
            for (size_t i = 0; i < lights.size(); ++i)
            {
                const auto& L = lights[i];
                const float fl = 0.80f + 0.12f * std::sin (t * 7.3f + (float) i * 2.1f) + 0.08f * std::sin (t * 13.1f + (float) i);
                glowAt (frame, L.x, L.y, L.radius * 0.55f, L.col, 0.22f * fl * L.k * (1.0f - s.dim * 0.5f));
                glowAt (frame, L.x, L.y, L.radius * 0.16f, L.col, 0.35f * fl * L.k * (1.0f - s.dim * 0.5f));
            }

            // the beat: a ring of light on the floor
            if (s.beat >= 0.0f)
            {
                const float r = 18.0f + 46.0f * s.beat, a = (1.0f - s.beat) * 0.55f;
                ringAt (frame, s.beatX, s.beatY, r, 0.28f, { 1.0f, 0.78f, 0.40f }, a);
            }

            std::sort (actors.begin(), actors.end(), [] (const Actor& a, const Actor& b) { return a.y < b.y; });
            for (auto& a : actors) drawActor (a, s, t);

            particles (s, t);

            // finish: vignette, colour grade, soft top end
            const size_t n = (size_t) w * (size_t) h;
            for (size_t i = 0; i < n; ++i)
            {
                float* p = frame.c.data() + i * 3;
                const float v = vignette[i];
                float r = p[0] * v, g = p[1] * v, b = p[2] * v;
                const float lum = 0.3f * r + 0.59f * g + 0.11f * b;
                const float sh = 1.0f - clamp01 (lum * 2.2f);           // the shadows lean cool
                r += 0.010f * sh; g += 0.014f * sh; b += 0.034f * sh;
                if (s.redGrade > 0.0f)
                {
                    const float k = s.redGrade * 0.55f;
                    r = r + (lum * 1.25f - r) * k; g = g + (lum * 0.35f - g) * k; b = b + (lum * 0.30f - b) * k;
                }
                if (s.goldGrade > 0.0f) { r += lum * 0.10f * s.goldGrade; g += lum * 0.05f * s.goldGrade; }
                auto tone = [] (float x) { if (x <= 0.0f) return 0.0f; if (x < 0.8f) return x; return 0.8f + 0.2f * std::tanh ((x - 0.8f) / 0.2f); };
                const int ri = (int) (tone (r) * 255.0f + 0.5f), gi = (int) (tone (g) * 255.0f + 0.5f), bi = (int) (tone (b) * 255.0f + 0.5f);
                const size_t y = i / (size_t) w, x = i % (size_t) w;
                argb[y * (size_t) strideWords + x] = 0xff000000u | ((uint32_t) std::min (255, ri) << 16) | ((uint32_t) std::min (255, gi) << 8) | (uint32_t) std::min (255, bi);
            }
        }

    private:
        struct Light { float x, y, radius; Rgb col; float k; };

        Frame base, frame;
        std::vector<Light> lights;
        std::vector<float> vignette;
        Rgb ambient { 0.4f, 0.36f, 0.38f };
        int bw = -1, bh = -1;
        Scene built { -1 };

        static constexpr int kPix = 3;   // one room pixel, in screen pixels

        //----------------------------------------------------------------------
        void build (const Scene& s, int w, int h)
        {
            bw = w; bh = h; built = s;
            const int nw = (w + kPix - 1) / kPix, nh = (h + kPix - 1) / kPix;
            const int hz = std::clamp ((int) std::lround (s.horizon / (float) kPix), 8, nh - 4);
            Frame N; N.resize (nw, nh);
            lights.clear();
            switch (s.act)
            {
                case 1:  drowned (N, hz, s.seed); break;
                case 2:  hall (N, hz, s.seed); break;
                default: catacombs (N, hz, s.seed); break;
            }
            floor (N, hz, s.act, s.seed);
            lightRoom (N, hz);

            // up to screen size, then the depth of field
            base.resize (w, h);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    base.set (x, y, N.get (std::min (x / kPix, nw - 1), std::min (y / kPix, nh - 1)));
            Frame soft = base;
            blur (soft, s.blurAll ? 7 : 4);
            const float hzPx = (float) (hz * kPix);
            for (int y = 0; y < h; ++y)
            {
                float k = 1.0f;
                if (! s.blurAll && (float) y >= hzPx)
                    k = smooth (18.0f, 120.0f, std::abs ((float) y - s.focusY));
                if (k <= 0.0f) continue;
                for (int x = 0; x < w; ++x)
                    base.set (x, y, mix (base.get (x, y), soft.get (x, y), k));
            }
            rays (s, hzPx);

            const float dim = 1.0f - 0.62f * s.dim;
            const bool map = s.kind == scnMap;
            for (int y = 0; y < h; ++y)
            {
                const float k = dim * (map ? (1.0f - 0.45f * (float) y / (float) h) : 1.0f);
                for (int x = 0; x < w; ++x) base.mul (x, y, k);
            }

            vignette.assign ((size_t) w * (size_t) h, 1.0f);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const float dx = ((float) x / (float) w - 0.5f) * 2.0f, dy = ((float) y / (float) h - 0.46f) * 2.0f;
                    const float d = std::sqrt (dx * dx * 0.8f + dy * dy);
                    vignette[(size_t) y * (size_t) w + (size_t) x] = 1.0f - 0.62f * smooth (0.5f, 1.25f, d);
                }
            frame = base;
        }

        // the baked light: ambient plus each source, on the wall and as pools on the floor
        void lightRoom (Frame& N, int hz)
        {
            for (int y = 0; y < N.h; ++y)
                for (int x = 0; x < N.w; ++x)
                {
                    Rgb L = ambient;
                    const float px = ((float) x + 0.5f) * kPix, py = ((float) y + 0.5f) * kPix;
                    for (auto& l : lights)
                    {
                        float dx = px - l.x, dy = py - l.y;
                        if (y >= hz)   // a pool on the floor in front of the source
                        {
                            const float fy = (float) (hz * kPix) + 26.0f;
                            dy = (py - fy) * 2.4f;
                        }
                        const float d2 = (dx * dx + dy * dy) / (l.radius * l.radius);
                        if (d2 < 1.0f) L = L + l.col * ((1.0f - d2) * (1.0f - d2) * 0.95f * l.k);
                    }
                    N.set (x, y, N.get (x, y) * L);
                }
        }

        //----------------------------------------------------------------------
        // The rooms (room pixels; lights in screen pixels)
        static Rgb shade (Rgb c, float k) { return c * k; }

        void bricks (Frame& N, int hz, int bhgt, int bwid, Rgb stone, Rgb mortar, uint32_t seed, float var)
        {
            for (int y = 0; y < hz; ++y)
                for (int x = 0; x < N.w; ++x)
                {
                    const int row = y / bhgt, off = (row % 2) * (bwid / 2);
                    const int col = (x + off) / bwid;
                    const int ly = y % bhgt, lx = (x + off) % bwid;
                    Rgb c;
                    if (ly == 0 || lx == 0) c = mortar;
                    else
                    {
                        float k = 1.0f - var * 0.5f + var * h01 (col, row, seed);
                        if (ly == 1) k *= 1.14f;
                        if (ly == bhgt - 1) k *= 0.84f;
                        if (lx == 1) k *= 1.06f;
                        k *= 0.94f + 0.12f * h01 (x, y, seed + 7);
                        c = stone * k;
                    }
                    N.set (x, y, c);
                }
            // the ceiling is lost in the dark; a baseboard where the wall meets the floor
            for (int y = 0; y < hz; ++y)
            {
                const float k = 0.35f + 0.65f * smooth (0.0f, (float) hz * 0.7f, (float) y);
                for (int x = 0; x < N.w; ++x) N.set (x, y, N.get (x, y) * k);
            }
            for (int x = 0; x < N.w; ++x) { N.set (x, hz - 1, mortar * 0.6f); N.set (x, hz - 2, N.get (x, hz - 2) * 0.75f); }
        }

        void flame (Frame& N, int x, int y, bool cold)
        {
            const Rgb core = cold ? Rgb { 0.85f, 1.0f, 1.0f } : Rgb { 1.0f, 0.97f, 0.85f };
            const Rgb mid  = cold ? Rgb { 0.40f, 0.90f, 0.95f } : Rgb { 1.0f, 0.68f, 0.25f };
            const Rgb out  = cold ? Rgb { 0.15f, 0.55f, 0.70f } : Rgb { 0.88f, 0.34f, 0.12f };
            auto put = [&N] (int a, int b, Rgb c) { if (a >= 0 && b >= 0 && a < N.w && b < N.h) N.set (a, b, c * 2.2f); };
            put (x, y - 3, out);
            put (x - 1, y - 2, out); put (x, y - 2, mid); put (x + 1, y - 2, out);
            put (x - 1, y - 1, mid); put (x, y - 1, core); put (x + 1, y - 1, mid);
            put (x - 1, y, out); put (x, y, mid); put (x + 1, y, out);
        }

        void catacombs (Frame& N, int hz, uint32_t seed)
        {
            ambient = { 0.34f, 0.30f, 0.34f };
            const Rgb stone { 0.33f, 0.29f, 0.31f }, mortar { 0.11f, 0.09f, 0.10f };
            bricks (N, hz, 5, 11, stone, mortar, seed, 0.30f);
            const Rgb bone { 0.80f, 0.75f, 0.62f }, dark { 0.035f, 0.03f, 0.04f };
            // burial niches full of skulls
            const int count = std::max (2, N.w / 42);
            for (int i = 0; i < count; ++i)
            {
                const int cx = (int) ((float) N.w * ((float) i + 0.5f) / (float) count);
                const int top = hz - 30, bot = hz - 7, half = 8;
                for (int y = top; y <= bot; ++y)
                    for (int x = cx - half - 1; x <= cx + half + 1; ++x)
                    {
                        if (x < 0 || x >= N.w || y < 0) continue;
                        const float ay = (float) (y - top), dxn = (float) (x - cx) / ((float) half + 1.0f);
                        const bool inArch = ay >= 8.0f || ay >= 8.0f * (1.0f - std::sqrt (std::max (0.0f, 1.0f - dxn * dxn)));
                        if (! inArch) continue;
                        const bool rim = std::abs (x - cx) == half + 1 || y == bot;
                        N.set (x, y, rim ? stone * 1.25f : dark);
                    }
                // two shelves of skulls
                for (int shelf = 0; shelf < 2; ++shelf)
                {
                    const int sy = bot - 4 - shelf * 7;
                    for (int x = cx - half + 1; x + 2 <= cx + half - 1; x += 4)
                    {
                        const float k = (shelf == 0 ? 0.55f : 0.40f) * (0.8f + 0.4f * h01 (x, shelf, seed + 3));
                        auto put = [&N] (int a, int b, Rgb c) { if (a >= 0 && b >= 0 && a < N.w && b < N.h) N.set (a, b, c); };
                        put (x, sy, bone * k); put (x + 1, sy, bone * k); put (x + 2, sy, bone * k);
                        put (x, sy + 1, dark); put (x + 1, sy + 1, bone * k); put (x + 2, sy + 1, dark);
                        put (x, sy + 2, bone * (k * 0.8f)); put (x + 1, sy + 2, bone * (k * 0.8f)); put (x + 2, sy + 2, bone * (k * 0.8f));
                    }
                    for (int x = cx - half + 1; x <= cx + half - 1; ++x) if (x >= 0 && x < N.w) N.set (x, sy + 3, stone * 0.7f);
                }
            }
            // torches between them
            for (int i = 0; i <= count; ++i)
            {
                const int cx = (int) ((float) N.w * (float) i / (float) count);
                if (cx < 3 || cx > N.w - 4) continue;
                const int y = hz - 24;
                for (int k = 0; k < 5; ++k) N.set (cx, y + k, Rgb { 0.28f, 0.18f, 0.10f } * (k == 0 ? 1.3f : 1.0f));
                N.set (cx - 1, y + 4, Rgb { 0.12f, 0.11f, 0.12f }); N.set (cx + 1, y + 4, Rgb { 0.12f, 0.11f, 0.12f });
                N.set (cx - 1, y + 1, Rgb { 0.20f, 0.18f, 0.18f }); N.set (cx + 1, y + 1, Rgb { 0.20f, 0.18f, 0.18f });
                flame (N, cx, y - 1, false);
                lights.push_back ({ ((float) cx + 0.5f) * kPix, ((float) y - 2.0f) * kPix, 165.0f, { 1.0f, 0.60f, 0.28f }, 1.0f });
            }
        }

        void drowned (Frame& N, int hz, uint32_t seed)
        {
            ambient = { 0.24f, 0.34f, 0.38f };
            const Rgb stone { 0.17f, 0.27f, 0.28f }, mortar { 0.05f, 0.10f, 0.11f };
            bricks (N, hz, 7, 15, stone, mortar, seed, 0.34f);
            // moss and the old waterline
            for (int y = 0; y < hz; ++y)
                for (int x = 0; x < N.w; ++x)
                {
                    const float m = h01 (x / 3, y / 2, seed + 11) * smooth ((float) hz * 0.3f, (float) hz, (float) y);
                    if (m > 0.62f) N.set (x, y, mix (N.get (x, y), Rgb { 0.16f, 0.30f, 0.14f }, 0.7f));
                    if (y > hz - 15 && y < hz - 12) N.set (x, y, N.get (x, y) * 0.7f);
                }
            // pillars
            const int count = std::max (3, N.w / 44 + 1);
            for (int i = 0; i < count; ++i)
            {
                const int cx = (int) ((float) N.w * ((float) i + 0.5f) / (float) count);
                const int half = 6;
                for (int y = 0; y < hz; ++y)
                {
                    const int ext = (y < 4 || y > hz - 6) ? 2 : 0;
                    for (int x = cx - half - ext; x <= cx + half + ext; ++x)
                    {
                        if (x < 0 || x >= N.w) continue;
                        const float u = (float) (x - (cx - half - ext)) / (float) (2 * (half + ext));
                        float k = 1.25f - 0.75f * u;
                        if (ext == 0 && (x - cx + half) % 4 == 0) k *= 0.8f;   // fluting
                        k *= 0.92f + 0.12f * h01 (x, y, seed + 5);
                        k *= 0.35f + 0.65f * smooth (0.0f, (float) hz * 0.6f, (float) y);
                        N.set (x, y, Rgb { 0.30f, 0.42f, 0.42f } * k);
                    }
                }
            }
            // weed hanging from above
            for (int i = 0; i < N.w / 6; ++i)
            {
                const int x0 = (int) (h01 (i, 1, seed + 9) * (float) N.w), len = 5 + (int) (h01 (i, 2, seed + 9) * 16.0f);
                for (int y = 0; y < len; ++y)
                {
                    const int x = x0 + (int) std::lround (std::sin ((float) y * 0.7f + (float) i) * 0.8f);
                    if (x >= 0 && x < N.w) N.set (x, y, Rgb { 0.12f, 0.30f, 0.16f } * (0.6f + 0.6f * (float) y / (float) len));
                }
            }
            // cold braziers
            for (int i = 0; i < 2; ++i)
            {
                const int cx = (int) ((float) N.w * (i == 0 ? 0.22f : 0.78f)), y = hz - 13;
                for (int x = cx - 2; x <= cx + 2; ++x) N.set (x, y + 1, Rgb { 0.14f, 0.14f, 0.16f });
                for (int x = cx - 1; x <= cx + 1; ++x) N.set (x, y + 2, Rgb { 0.10f, 0.10f, 0.12f });
                for (int k = 3; k < 13; ++k) N.set (cx, y + k, Rgb { 0.10f, 0.10f, 0.12f });
                flame (N, cx, y, true);
                lights.push_back ({ ((float) cx + 0.5f) * kPix, ((float) y - 1.0f) * kPix, 175.0f, { 0.35f, 0.85f, 0.95f }, 1.0f });
            }
        }

        void hall (Frame& N, int hz, uint32_t seed)
        {
            ambient = { 0.42f, 0.37f, 0.34f };
            const Rgb stone { 0.48f, 0.40f, 0.32f }, mortar { 0.24f, 0.19f, 0.15f };
            bricks (N, hz, 6, 16, stone, mortar, seed, 0.22f);
            const int count = std::max (2, N.w / 52 + 1);
            for (int i = 0; i < count; ++i)
            {
                // a tall window
                const int cx = (int) ((float) N.w * ((float) i + 0.5f) / (float) count);
                const int top = hz - 52, bot = hz - 14, half = 5;
                for (int y = std::max (0, top); y <= bot; ++y)
                    for (int x = cx - half - 1; x <= cx + half + 1; ++x)
                    {
                        if (x < 0 || x >= N.w) continue;
                        const float ay = (float) (y - top), dxn = (float) (x - cx) / ((float) half + 1.0f);
                        if (ay < 6.0f * (1.0f - std::sqrt (std::max (0.0f, 1.0f - dxn * dxn)))) continue;
                        const bool rim = std::abs (x - cx) == half + 1 || y == bot;
                        const bool lead = x == cx || (y - top) % 9 == 0;
                        Rgb glass = mix (Rgb { 1.0f, 0.92f, 0.70f }, Rgb { 0.85f, 0.90f, 1.0f }, (float) (y - top) / (float) (bot - top));
                        N.set (x, y, rim ? stone * 0.6f : (lead ? Rgb { 0.25f, 0.22f, 0.20f } : glass * 1.12f));
                    }
                lights.push_back ({ ((float) cx + 0.5f) * kPix, ((float) (top + bot) * 0.5f) * kPix, 170.0f, { 1.0f, 0.86f, 0.62f }, 0.50f });
                // a banner of the Sun between the windows
                const int bx = (int) ((float) N.w * (float) (i + 1) / (float) count);
                if (bx > 4 && bx < N.w - 5)
                {
                    const int btop = 3, bbot = hz - 22, bh2 = 4;
                    for (int y = btop; y <= bbot; ++y)
                        for (int x = bx - bh2; x <= bx + bh2; ++x)
                        {
                            const int fromBot = bbot - y;
                            if (fromBot < bh2 && std::abs (x - bx) > fromBot) continue;   // the swallowtail point
                            const bool edge = std::abs (x - bx) == bh2;
                            float k = 1.15f - 0.4f * (float) (x - bx + bh2) / (float) (2 * bh2);
                            Rgb c = edge ? Rgb { 0.85f, 0.65f, 0.25f } : Rgb { 0.50f, 0.09f, 0.10f } * k;
                            const float sdx = (float) (x - bx), sdy = (float) (y - (btop + 12));
                            const float sd = std::sqrt (sdx * sdx + sdy * sdy);
                            if (sd < 2.6f) c = Rgb { 0.95f, 0.78f, 0.30f };
                            else if (sd < 3.6f && ((x + y) % 2 == 0)) c = Rgb { 0.85f, 0.65f, 0.25f };
                            N.set (x, y, c);
                        }
                }
            }
        }

        void floor (Frame& N, int hz, int act, uint32_t seed)
        {
            const float yv = (float) hz - 30.0f, cx = (float) N.w * 0.5f;
            for (int y = hz; y < N.h; ++y)
            {
                const float dy = (float) y - yv;
                const float v = 300.0f / dy;
                for (int x = 0; x < N.w; ++x)
                {
                    const float u = ((float) x - cx) / dy * 2.1f;
                    const float fu = u - std::floor (u), fv = v - std::floor (v);
                    const int iu = (int) std::floor (u), iv = (int) std::floor (v);
                    const bool joint = fu < 0.05f || fv < 0.07f;
                    const float var = h01 (iu, iv, seed + 21);
                    Rgb c;
                    if (act == 2)
                    {
                        const bool carpet = std::abs (u) < 1.25f;
                        if (carpet) c = std::abs (u) > 1.08f ? Rgb { 0.80f, 0.60f, 0.25f } : Rgb { 0.36f, 0.07f, 0.08f } * (0.9f + 0.15f * h01 (x, y, seed));
                        else
                        {
                            const bool light = ((iu + iv) & 1) == 0;
                            c = light ? Rgb { 0.48f, 0.45f, 0.40f } : Rgb { 0.24f, 0.21f, 0.20f };
                            c = c * (0.92f + 0.12f * var);
                            if (joint) c = c * 0.7f;
                        }
                    }
                    else if (act == 1)
                    {
                        c = joint ? Rgb { 0.05f, 0.10f, 0.11f } : Rgb { 0.16f, 0.24f, 0.25f } * (0.85f + 0.3f * var);
                        const float wet = h01 (x / 7, y / 3, seed + 31);
                        if (wet > 0.66f)   // standing water, with a bright line where it catches the light
                        {
                            c = Rgb { 0.08f, 0.17f, 0.21f };
                            if (h01 (x / 4, y, seed + 32) > 0.90f && h01 (x, y, seed + 33) > 0.3f) c = Rgb { 0.30f, 0.50f, 0.55f };
                        }
                    }
                    else
                    {
                        c = joint ? Rgb { 0.08f, 0.07f, 0.07f } : Rgb { 0.26f, 0.23f, 0.23f } * (0.80f + 0.35f * var);
                        if (! joint && h01 (x, y, seed + 41) > 0.985f) c = Rgb { 0.70f, 0.66f, 0.55f };   // bits of bone
                    }
                    // nearer is darker, the far floor fades into the wall's shadow
                    const float t = (float) (y - hz) / (float) std::max (1, N.h - hz);
                    c = c * (0.62f + 0.38f * smooth (0.0f, 0.25f, t)) * (1.0f - 0.35f * smooth (0.55f, 1.0f, t));
                    N.set (x, y, c);
                }
            }
        }

        // light falling from high windows (or the cracks of a drowned roof)
        void rays (const Scene& s, float hzPx)
        {
            if (s.act == 0) return;
            const bool cold = s.act == 1;
            const Rgb col = cold ? Rgb { 0.45f, 0.75f, 0.85f } : Rgb { 1.0f, 0.85f, 0.55f };
            const int count = cold ? 3 : std::max (2, bw / (52 * kPix) + 1);
            for (int i = 0; i < count; ++i)
            {
                const float x0 = cold ? (float) bw * (0.2f + 0.3f * (float) i) : (float) bw * ((float) i + 0.5f) / (float) count;
                const float y0 = cold ? 0.0f : hzPx - 52.0f * kPix + 10.0f;
                const float y1 = std::min ((float) bh, hzPx + 90.0f);
                const float slant = cold ? 0.18f : 0.42f, w0 = cold ? 10.0f : 12.0f, w1 = cold ? 34.0f : 40.0f;
                const float k = cold ? 0.09f : 0.07f;
                for (int y = std::max (0, (int) y0); y < (int) y1; ++y)
                {
                    const float t = ((float) y - y0) / (y1 - y0);
                    const float c = x0 + ((float) y - y0) * slant, hw = w0 + (w1 - w0) * t;
                    const float fade = std::sqrt (1.0f - t) * smooth (0.0f, 0.12f, t);
                    for (int x = std::max (0, (int) (c - hw)); x <= std::min (bw - 1, (int) (c + hw)); ++x)
                    {
                        const float e = 1.0f - std::abs ((float) x - c) / hw;
                        base.add (x, y, col * (e * e * k * fade));
                    }
                }
            }
        }

        //----------------------------------------------------------------------
        static void ringAt (Frame& f, float cx, float cy, float r, float squash, Rgb col, float k)
        {
            const int x0 = std::max (0, (int) (cx - r - 4)), x1 = std::min (f.w - 1, (int) (cx + r + 4));
            const int y0 = std::max (0, (int) (cy - r * squash - 4)), y1 = std::min (f.h - 1, (int) (cy + r * squash + 4));
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x)
                {
                    const float dx = (float) x - cx, dy = ((float) y - cy) / squash;
                    const float d = std::abs (std::sqrt (dx * dx + dy * dy) - r);
                    if (d < 3.0f) f.add (x, y, col * ((1.0f - d / 3.0f) * k));
                }
        }

        Rgb lightAt (float x, float y) const
        {
            Rgb L = ambient;
            for (auto& l : lights)
            {
                const float dx = x - l.x, dy = y - l.y;
                const float d2 = (dx * dx + dy * dy) / (l.radius * l.radius * 2.6f);
                if (d2 < 1.0f) L = L + l.col * ((1.0f - d2) * 0.85f * l.k);
            }
            // figures take the room's light, but less of its colour (they stay readable)
            const float m = (L.r + L.g + L.b) / 3.0f;
            L = mix (L, Rgb { m, m, m }, 0.45f) * 1.15f;
            return { std::clamp (L.r, 0.6f, 1.25f), std::clamp (L.g, 0.6f, 1.25f), std::clamp (L.b, 0.6f, 1.25f) };
        }

        void drawActor (const Actor& a, const Scene& s, float t)
        {
            const auto& sp = sprite (a.sprite);
            const int sc = std::max (1, a.scale);
            const float left = std::round (a.x - (float) (sp.w * sc) * 0.5f), top = std::round (a.y - (float) (sp.h * sc) + (float) sc);
            const float cy = top + (float) (sp.h * sc) * 0.5f;

            if (a.aura > 0.0f)
            {
                glowAt (frame, a.x, cy, (float) (sp.h * sc) * 0.95f, a.auraCol, 0.26f * a.aura);
                glowAt (frame, a.x, cy, (float) (sp.h * sc) * 0.55f, a.auraCol, 0.20f * a.aura * (0.8f + 0.2f * std::sin (t * 3.0f)));
            }
            // a soft shadow under the feet
            {
                const float rx = (float) (sp.w * sc) * 0.42f, ry = 6.0f;
                for (int y = (int) (a.y - ry); y <= (int) (a.y + ry); ++y)
                    for (int x = (int) (a.x - rx); x <= (int) (a.x + rx); ++x)
                    {
                        const float dx = ((float) x - a.x) / rx, dy = ((float) y - a.y) / ry;
                        const float d = dx * dx + dy * dy;
                        if (d < 1.0f) frame.mul (x, y, 1.0f - 0.55f * (1.0f - d) * a.alpha);
                    }
            }
            const Rgb L = lightAt (a.x, cy);
            const int bob = std::fmod (t * 0.85f + a.phase, 1.0f) < 0.5f ? 0 : 1;
            const Rgb white { 1.5f, 1.45f, 1.4f }, hurt { 1.0f, 0.12f, 0.10f };
            for (int sy = 0; sy < sp.h; ++sy)
            {
                const int dyRow = sy < sp.waist ? sy + bob : sy;
                for (int sx = 0; sx < sp.w; ++sx)
                {
                    const uint32_t p = sp.px[(size_t) (sy * sp.w + sx)];
                    if (p == 0) continue;
                    const bool emit = sp.glow[(size_t) (sy * sp.w + sx)] != glNone;
                    Rgb c = rgbOf (p);
                    c = emit ? c * 1.25f : c * L;
                    if (a.red > 0.0f) c = mix (c, hurt, a.red * 0.55f);
                    if (a.flash > 0.0f) c = mix (c, white, a.flash);
                    const int X0 = (int) left + sx * sc, Y0 = (int) top + dyRow * sc;
                    for (int yy = 0; yy < sc; ++yy)
                    {
                        const int Y = Y0 + yy;
                        if (Y < 0 || Y >= frame.h) continue;
                        for (int xx = 0; xx < sc; ++xx)
                        {
                            const int X = X0 + xx;
                            if (X < 0 || X >= frame.w) continue;
                            if (a.alpha >= 1.0f) frame.set (X, Y, c);
                            else frame.set (X, Y, mix (frame.get (X, Y), c, a.alpha));
                        }
                    }
                }
            }
            // the sprite's own lights: flames, eyes, holy light
            for (size_t i = 0; i < sp.glows.size(); ++i)
            {
                const auto& g = sp.glows[i];
                const int dyRow = g.y < sp.waist ? g.y + bob : g.y;
                const float gx = left + ((float) g.x + 0.5f) * (float) sc, gy = top + ((float) dyRow + 0.5f) * (float) sc;
                const float fl = 0.8f + 0.2f * std::sin (t * 9.0f + (float) i * 1.7f);
                switch (g.kind)
                {
                    case glFlame: glowAt (frame, gx, gy, 9.0f * (float) sc, g.c, 0.045f * fl * a.alpha); break;
                    case glEye:   glowAt (frame, gx, gy, 2.6f * (float) sc, g.c, 0.30f * a.alpha); break;
                    case glHoly:  glowAt (frame, gx, gy, 8.0f * (float) sc, g.c, 0.08f * fl * a.alpha); break;
                    case glCold:  glowAt (frame, gx, gy, 6.0f * (float) sc, g.c, 0.08f * fl * a.alpha); break;
                    default: break;
                }
            }
            (void) s;
        }

        void particles (const Scene& s, float t)
        {
            const float W = (float) frame.w, H = (float) frame.h;
            const float shown = 1.0f - 0.5f * s.dim;
            // small motes: embers by the torches, drifting bubbles below the water, gold dust in the hall
            const int n = s.act == 0 ? 34 : 46;
            for (int i = 0; i < n; ++i)
            {
                const float r0 = h01 (i, 1, 77), r1 = h01 (i, 2, 77), r2 = h01 (i, 3, 77);
                float x, y; Rgb c; float k;
                if (s.act == 0 && i < 18 && ! lights.empty())
                {
                    const auto& L = lights[(size_t) i % lights.size()];
                    const float life = std::fmod (t * (0.25f + 0.2f * r1) + r0, 1.0f);
                    x = L.x + (r2 - 0.5f) * 16.0f + std::sin (t * 2.0f + (float) i) * 6.0f * life;
                    y = L.y - life * 90.0f;
                    c = { 1.0f, 0.55f, 0.20f }; k = (1.0f - life) * 0.9f;
                }
                else
                {
                    const float speed = 6.0f + 10.0f * r1;
                    x = std::fmod (r0 * W + std::sin (t * 0.4f + (float) i) * 14.0f + W, W);
                    y = std::fmod (r2 * H - t * speed * (s.act == 2 ? 0.5f : 1.0f) + H * 4.0f, H);
                    c = s.act == 1 ? Rgb { 0.55f, 0.85f, 0.95f } : (s.act == 2 ? Rgb { 1.0f, 0.88f, 0.55f } : Rgb { 0.9f, 0.8f, 0.7f });
                    k = 0.22f + 0.25f * std::sin (t * 1.3f + (float) i * 2.0f) * std::sin (t * 1.3f + (float) i * 2.0f);
                }
                k *= shown;
                const int xi = (int) x, yi = (int) y;
                frame.add (xi, yi, c * k); frame.add (xi + 1, yi, c * (k * 0.5f)); frame.add (xi, yi + 1, c * (k * 0.5f));
                if (r1 > 0.6f) { frame.add (xi - 1, yi, c * (k * 0.35f)); frame.add (xi, yi - 1, c * (k * 0.35f)); }
            }
            // big soft discs very close to the eye: the depth of the scene
            for (int i = 0; i < 5; ++i)
            {
                const float r0 = h01 (i, 4, 91), r1 = h01 (i, 5, 91);
                const float x = std::fmod (r0 * W + t * (3.0f + 4.0f * r1) + W, W);
                const float y = H * (0.25f + 0.65f * r1) + std::sin (t * 0.3f + (float) i) * 10.0f;
                const Rgb c = s.act == 1 ? Rgb { 0.4f, 0.75f, 0.85f } : Rgb { 1.0f, 0.75f, 0.45f };
                glowAt (frame, x, y, 14.0f + 16.0f * r1, c, 0.035f * shown);
            }
        }
    };
}
