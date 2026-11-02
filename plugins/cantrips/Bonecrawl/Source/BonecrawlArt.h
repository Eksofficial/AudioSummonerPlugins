#pragma once

// Bonecrawl's painter: the room seen at an angle, lit only by torches, candles
// and fire, with drifting smoke and painted (shaded, not pixel) figures. Plain
// C++ (no JUCE): it paints a Game into 448 x 252 ARGB pixels plus a list of
// labels (numbers, names, banners) the editor writes on top with real fonts.
//
// Every pixel keeps its height above the floor, so its place in the room is
// known and the lights can light it. Static stone (floor, walls, props, stains)
// is painted once per floor; figures, fire and light are painted each frame.

#include "BonecrawlGame.h"
#include <array>
#include <memory>

#ifdef BCR_PROFILE
 #include <chrono>
 #define BCR_T(k, x) { const auto t0_ = std::chrono::steady_clock::now(); x; prof[k] += std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0_).count(); }
#else
 #define BCR_T(k, x) x
#endif

namespace bcr
{
namespace art
{
    constexpr int CW = 448, CH = 252;
    constexpr float HX = 40.0f, HY = 20.0f, ZH = 40.0f;   // half a tile across, half a tile down, one unit of height (px)
    constexpr float WALLH = 2.7f, FLOOREXT = 13.5f;

    //==========================================================================
    struct C3 { float r = 0, g = 0, b = 0; };
    inline C3 c3 (float r, float g, float b) { return { r, g, b }; }
    inline C3 operator+ (C3 a, C3 b) { return { a.r + b.r, a.g + b.g, a.b + b.b }; }
    inline C3 operator* (C3 a, float k) { return { a.r * k, a.g * k, a.b * k }; }
    inline C3 operator* (C3 a, C3 b) { return { a.r * b.r, a.g * b.g, a.b * b.b }; }
    inline C3 mix (C3 a, C3 b, float t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }
    inline C3 hex (uint32_t c) { return { (float) ((c >> 16) & 255) / 255.0f, (float) ((c >> 8) & 255) / 255.0f, (float) (c & 255) / 255.0f }; }
    inline float clamp01 (float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
    inline float smooth (float a, float b, float x) { const float t = clamp01 ((x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }
    inline float fracf (float x) { return x - std::floor (x); }
    inline uint32_t ihash (int x, int y, uint32_t s)
    {
        uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u + s * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    }
    inline float hash01 (int x, int y, uint32_t s) { return (float) (ihash (x, y, s) & 0xffffffu) / 16777216.0f; }
    inline float vnoise (float x, float y, uint32_t s)
    {
        const float fx = std::floor (x), fy = std::floor (y);
        const int ix = (int) fx, iy = (int) fy;
        float tx = x - fx, ty = y - fy;
        tx = tx * tx * (3.0f - 2.0f * tx); ty = ty * ty * (3.0f - 2.0f * ty);
        const float a = hash01 (ix, iy, s), b = hash01 (ix + 1, iy, s), c = hash01 (ix, iy + 1, s), d = hash01 (ix + 1, iy + 1, s);
        return a + (b - a) * tx + (c - a) * ty + (a - b - c + d) * tx * ty;
    }
    inline float fbm (float x, float y, uint32_t s, int oct = 3)
    {
        float v = 0, amp = 0.5f, norm = 0;
        for (int i = 0; i < oct; ++i) { v += vnoise (x, y, s + (uint32_t) i * 101u) * amp; norm += amp; x *= 2.03f; y *= 2.03f; amp *= 0.5f; }
        return v / norm;
    }
    inline void floorSolve (float X, float Y, float& wx, float& wy) { wx = (Y / HY + X / HX) * 0.5f; wy = (Y / HY - X / HX) * 0.5f; }
    inline void isoOf (float x, float y, float z, float& X, float& Y) { X = (x - y) * HX; Y = (x + y) * HY - z * ZH; }
    // soft self-shading for a rounded surface (light from the upper left, toward the viewer)
    inline float lambert (float nx, float ny)
    {
        const float nz = std::sqrt (std::max (0.0f, 1.0f - nx * nx - ny * ny));
        const float d = -0.45f * nx - 0.5f * ny + 0.74f * nz;
        return (0.36f + 0.92f * std::max (0.0f, d)) * (0.7f + 0.3f * nz);
    }

    enum : uint8_t { nFloor = 0, nWallX = 1, nWallY = 2, nBody = 3, nVoid = 254 };

    //==========================================================================
    // Something to paint on: colour, height and surface kind per pixel.
    struct Surface
    {
        int w = 0, h = 0;
        float ox = 0, oy = 0;   // the iso position of pixel (0, 0)
        virtual ~Surface() = default;
        virtual void put (int x, int y, C3 c, float a, float z, uint8_t n) = 0;
        virtual C3 get (int x, int y) const = 0;
        virtual uint8_t kind (int x, int y) const = 0;
        void at (float wx, float wy, float wz, float& sx, float& sy) const { float X, Y; isoOf (wx, wy, wz, X, Y); sx = X - ox; sy = Y - oy; }
    };

    // the room as painted once per floor (compact: bytes for colour)
    struct StaticLayer : Surface
    {
        std::vector<uint8_t> rgb, nrm, self;
        std::vector<uint16_t> zq;
        void resize (int W, int H)
        {
            w = W; h = H;
            rgb.assign ((size_t) (w * h * 3), 0); nrm.assign ((size_t) (w * h), nVoid); self.assign ((size_t) (w * h), 0); zq.assign ((size_t) (w * h), 0);
        }
        static uint8_t q8 (float v) { return (uint8_t) std::lround (clamp01 (v) * 255.0f); }
        void set (int i, C3 c, float z, uint8_t n, float s)
        {
            rgb[(size_t) i * 3] = q8 (c.r); rgb[(size_t) i * 3 + 1] = q8 (c.g); rgb[(size_t) i * 3 + 2] = q8 (c.b);
            zq[(size_t) i] = (uint16_t) std::lround (std::max (0.0f, std::min (30.0f, z)) * 2000.0f);
            nrm[(size_t) i] = n; self[(size_t) i] = q8 (s);
        }
        void put (int x, int y, C3 c, float a, float z, uint8_t n) override
        {
            if ((unsigned) x >= (unsigned) w || (unsigned) y >= (unsigned) h || a <= 0.003f) return;
            const int i = y * w + x;
            const C3 o = get (x, y);
            const C3 m = mix (o, c, clamp01 (a));
            rgb[(size_t) i * 3] = q8 (m.r); rgb[(size_t) i * 3 + 1] = q8 (m.g); rgb[(size_t) i * 3 + 2] = q8 (m.b);
            if (a > 0.5f) { zq[(size_t) i] = (uint16_t) std::lround (std::max (0.0f, std::min (30.0f, z)) * 2000.0f); nrm[(size_t) i] = n; self[(size_t) i] = 0; }
        }
        C3 get (int x, int y) const override
        {
            const size_t i = (size_t) (y * w + x) * 3;
            return { rgb[i] / 255.0f, rgb[i + 1] / 255.0f, rgb[i + 2] / 255.0f };
        }
        uint8_t kind (int x, int y) const override { return nrm[(size_t) (y * w + x)]; }
        float zAt (int i) const { return zq[(size_t) i] / 2000.0f; }
    };

    // the frame being painted (floats)
    struct Frame : Surface
    {
        std::vector<float> col, z, self, emi, lit;
        std::vector<uint8_t> nrm;
        Frame()
        {
            w = CW; h = CH;
            const size_t n = (size_t) (w * h);
            col.assign (n * 3, 0); emi.assign (n * 3, 0); lit.assign (n * 3, 0); z.assign (n, 0); self.assign (n, 0); nrm.assign (n, nVoid);
        }
        void put (int x, int y, C3 c, float a, float zz, uint8_t n) override
        {
            if ((unsigned) x >= (unsigned) w || (unsigned) y >= (unsigned) h || a <= 0.003f) return;
            const size_t i = (size_t) (y * w + x);
            a = clamp01 (a);
            col[i * 3] += (c.r - col[i * 3]) * a; col[i * 3 + 1] += (c.g - col[i * 3 + 1]) * a; col[i * 3 + 2] += (c.b - col[i * 3 + 2]) * a;
            if (a > 0.5f) { z[i] = zz; nrm[i] = n; self[i] = 0; }
        }
        C3 get (int x, int y) const override { const size_t i = (size_t) (y * w + x) * 3; return { col[i], col[i + 1], col[i + 2] }; }
        uint8_t kind (int x, int y) const override { return nrm[(size_t) (y * w + x)]; }
        // how far into the room a pixel is (x + y): fire behind a figure is hidden by it
        float depthAt (int x, int y) const { const size_t i = (size_t) (y * w + x); return ((float) y + oy + z[i] * ZH) / HY; }
        void addEmi (int x, int y, C3 c, float depth)
        {
            if ((unsigned) x >= (unsigned) w || (unsigned) y >= (unsigned) h) return;
            const size_t i = (size_t) (y * w + x);
            if (nrm[i] == nBody && depthAt (x, y) > depth + 0.3f) return;
            emi[i * 3] += c.r; emi[i * 3 + 1] += c.g; emi[i * 3 + 2] += c.b;
        }
        void darken (int x, int y, float k)
        {
            if ((unsigned) x >= (unsigned) w || (unsigned) y >= (unsigned) h) return;
            const size_t i = (size_t) (y * w + x);
            const float m = 1.0f - clamp01 (k);
            col[i * 3] *= m; col[i * 3 + 1] *= m; col[i * 3 + 2] *= m;
        }
    };

    //==========================================================================
    // A pen: where on the surface, and how high above the floor each pixel is
    // (from the figure's feet, footY), with an optional tint (hit flashes).
    struct Pen
    {
        Surface* s = nullptr;
        float footY = 0;
        uint8_t n = nBody;
        bool flat = false;
        C3 tint {};
        float tintK = 0;
        float zOf (float y) const { return flat ? 0.0f : std::max (0.0f, (footY - y) / ZH); }
        void put (int x, int y, C3 c, float a) const
        {
            if (tintK > 0.0f) c = mix (c, tint, tintK);
            s->put (x, y, c, a, zOf ((float) y + 0.5f), n);
        }
    };

    struct P2 { float x = 0, y = 0; };

    // an ellipse; f (nx, ny, colour&, alpha&) shades each pixel (nx, ny: -1..1)
    template <class F> void blobF (const Pen& p, float cx, float cy, float rx, float ry, F&& f)
    {
        if (rx < 0.25f || ry < 0.25f) return;
        const int x0 = std::max (0, (int) std::floor (cx - rx - 1.0f)), x1 = std::min (p.s->w - 1, (int) std::ceil (cx + rx + 1.0f));
        const int y0 = std::max (0, (int) std::floor (cy - ry - 1.0f)), y1 = std::min (p.s->h - 1, (int) std::ceil (cy + ry + 1.0f));
        const float m = std::min (rx, ry);
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
            {
                float nx = ((float) x + 0.5f - cx) / rx, ny = ((float) y + 0.5f - cy) / ry;
                const float d = std::sqrt (nx * nx + ny * ny);
                const float a = clamp01 ((1.0f - d) * m + 0.5f);
                if (a <= 0.0f) continue;
                if (d > 1.0f) { nx /= d; ny /= d; }
                C3 c; float al = 1.0f;
                if (! f (nx, ny, c, al)) continue;
                p.put (x, y, c, a * al);
            }
    }
    inline void blob (const Pen& p, float cx, float cy, float rx, float ry, C3 col, float shade = 1.0f, float alpha = 1.0f)
    {
        blobF (p, cx, cy, rx, ry, [&] (float nx, float ny, C3& c, float& a) { c = col * (1.0f - shade + shade * lambert (nx, ny)); a = alpha; return true; });
    }

    // a tapered capsule (a limb); f (nx, ny, t along it, colour&, alpha&)
    template <class F> void capsuleF (const Pen& p, float x0, float y0, float r0, float x1, float y1, float r1, F&& f)
    {
        const float rm = std::max (r0, r1);
        const int bx0 = std::max (0, (int) std::floor (std::min (x0, x1) - rm - 1.0f)), bx1 = std::min (p.s->w - 1, (int) std::ceil (std::max (x0, x1) + rm + 1.0f));
        const int by0 = std::max (0, (int) std::floor (std::min (y0, y1) - rm - 1.0f)), by1 = std::min (p.s->h - 1, (int) std::ceil (std::max (y0, y1) + rm + 1.0f));
        const float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
        for (int y = by0; y <= by1; ++y)
            for (int x = bx0; x <= bx1; ++x)
            {
                const float px = (float) x + 0.5f, py = (float) y + 0.5f;
                const float t = l2 > 1.0e-6f ? clamp01 (((px - x0) * dx + (py - y0) * dy) / l2) : 0.0f;
                const float ex = px - (x0 + dx * t), ey = py - (y0 + dy * t);
                const float r = std::max (0.45f, r0 + (r1 - r0) * t);
                const float d = std::sqrt (ex * ex + ey * ey);
                const float a = clamp01 (r + 0.5f - d);
                if (a <= 0.0f) continue;
                float nx = ex / r, ny = ey / r;
                const float nl = std::sqrt (nx * nx + ny * ny);
                if (nl > 1.0f) { nx /= nl; ny /= nl; }
                C3 c; float al = 1.0f;
                if (! f (nx, ny, t, c, al)) continue;
                p.put (x, y, c, a * al);
            }
    }
    inline void capsule (const Pen& p, P2 a, float r0, P2 b, float r1, C3 col, float shade = 1.0f, float alpha = 1.0f)
    {
        capsuleF (p, a.x, a.y, r0, b.x, b.y, r1, [&] (float nx, float ny, float, C3& c, float& al) { c = col * (1.0f - shade + shade * lambert (nx, ny)); al = alpha; return true; });
    }

    inline bool insidePoly (const P2* v, int n, float x, float y)
    {
        bool in = false;
        for (int i = 0, j = n - 1; i < n; j = i++)
            if (((v[i].y > y) != (v[j].y > y)) && (x < (v[j].x - v[i].x) * (y - v[i].y) / (v[j].y - v[i].y) + v[i].x)) in = ! in;
        return in;
    }
    // a filled polygon (2 x 2 samples per pixel); f (x, y, colour&, alpha&)
    template <class F> void polyF (const Pen& p, const P2* v, int n, F&& f)
    {
        if (n < 3) return;
        float minX = v[0].x, maxX = v[0].x, minY = v[0].y, maxY = v[0].y;
        for (int i = 1; i < n; ++i) { minX = std::min (minX, v[i].x); maxX = std::max (maxX, v[i].x); minY = std::min (minY, v[i].y); maxY = std::max (maxY, v[i].y); }
        const int x0 = std::max (0, (int) std::floor (minX)), x1 = std::min (p.s->w - 1, (int) std::ceil (maxX));
        const int y0 = std::max (0, (int) std::floor (minY)), y1 = std::min (p.s->h - 1, (int) std::ceil (maxY));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
            {
                int cov = 0;
                cov += insidePoly (v, n, (float) x + 0.25f, (float) y + 0.25f) ? 1 : 0;
                cov += insidePoly (v, n, (float) x + 0.75f, (float) y + 0.25f) ? 1 : 0;
                cov += insidePoly (v, n, (float) x + 0.25f, (float) y + 0.75f) ? 1 : 0;
                cov += insidePoly (v, n, (float) x + 0.75f, (float) y + 0.75f) ? 1 : 0;
                if (cov == 0) continue;
                C3 c; float al = 1.0f;
                if (! f ((float) x + 0.5f, (float) y + 0.5f, c, al)) continue;
                p.put (x, y, c, al * (float) cov * 0.25f);
            }
    }

    // light-emitting things (added on top, and blurred into a glow)
    inline void glow (Frame& f, float cx, float cy, float rx, float ry, C3 c, float depth)
    {
        if (rx < 0.3f || ry < 0.3f) return;
        const int x0 = std::max (0, (int) std::floor (cx - rx)), x1 = std::min (f.w - 1, (int) std::ceil (cx + rx));
        const int y0 = std::max (0, (int) std::floor (cy - ry)), y1 = std::min (f.h - 1, (int) std::ceil (cy + ry));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
            {
                const float nx = ((float) x + 0.5f - cx) / rx, ny = ((float) y + 0.5f - cy) / ry;
                const float q = 1.0f - (nx * nx + ny * ny);
                if (q <= 0.0f) continue;
                f.addEmi (x, y, c * (q * q), depth);
            }
    }
    inline void glowLine (Frame& f, float x0, float y0, float x1, float y1, float r0, float r1, C3 c, float depth)
    {
        const float rm = std::max (r0, r1);
        const int bx0 = std::max (0, (int) std::floor (std::min (x0, x1) - rm)), bx1 = std::min (f.w - 1, (int) std::ceil (std::max (x0, x1) + rm));
        const int by0 = std::max (0, (int) std::floor (std::min (y0, y1) - rm)), by1 = std::min (f.h - 1, (int) std::ceil (std::max (y0, y1) + rm));
        const float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
        for (int y = by0; y <= by1; ++y)
            for (int x = bx0; x <= bx1; ++x)
            {
                const float px = (float) x + 0.5f, py = (float) y + 0.5f;
                const float t = l2 > 1.0e-6f ? clamp01 (((px - x0) * dx + (py - y0) * dy) / l2) : 0.0f;
                const float ex = px - (x0 + dx * t), ey = py - (y0 + dy * t);
                const float r = std::max (0.4f, r0 + (r1 - r0) * t);
                const float q = 1.0f - std::sqrt (ex * ex + ey * ey) / r;
                if (q <= 0.0f) continue;
                f.addEmi (x, y, c * (q * q), depth);
            }
    }
    // a flame: a few licking tongues with a hot core
    inline void flame (Frame& f, float sx, float sy, float size, float t, uint32_t seed, float depth, float k = 1.0f)
    {
        if (k <= 0.01f) return;
        glow (f, sx, sy - size * 0.9f, size * 2.6f, size * 2.3f, c3 (1.0f, 0.32f, 0.06f) * (0.22f * k), depth);
        for (int i = 0; i < 4; ++i)
        {
            const float ph = hash01 (i, 0, seed) * 6.2832f;
            const float bx = (hash01 (i, 1, seed) - 0.5f) * size * 0.9f;
            const float hgt = size * (1.35f + 0.45f * std::sin (t * 8.3f + ph) + 0.25f * std::sin (t * 13.7f + ph * 2.0f));
            const float sway = std::sin (t * 6.1f + ph) * size * 0.3f;
            glowLine (f, sx + bx, sy, sx + bx + sway, sy - hgt, size * 0.45f, size * 0.08f, c3 (1.0f, 0.36f, 0.06f) * (0.9f * k), depth);
            glowLine (f, sx + bx * 0.6f, sy, sx + bx * 0.6f + sway * 0.6f, sy - hgt * 0.62f, size * 0.26f, size * 0.05f, c3 (1.0f, 0.72f, 0.28f) * (0.9f * k), depth);
        }
        glow (f, sx, sy - size * 0.25f, size * 0.55f, size * 0.4f, c3 (1.0f, 0.92f, 0.7f) * (1.1f * k), depth);
    }

    //==========================================================================
    // A figure's frame of reference: lx to its right, ly ahead, lz up (world units).
    struct Rig
    {
        const Surface* s = nullptr;
        float x = 0, y = 0, fx = 1, fy = 0, rx = 0, ry = 1, k = 1;
        float squash = 1.0f, fall = 0.0f;   // dying: flattened, and toppling backward (or forward)
        Rig (const Surface& sf, float wx, float wy, float face, float scale) : s (&sf), x (wx), y (wy), k (scale)
        {
            fx = std::cos (face); fy = std::sin (face); rx = -fy; ry = fx;
        }
        P2 P (float lx, float ly, float lz) const
        {
            ly -= fall * lz;
            lz *= squash;
            const float wx = x + (rx * lx + fx * ly) * k, wy = y + (ry * lx + fy * ly) * k;
            P2 o; s->at (wx, wy, lz * k, o.x, o.y);
            return o;
        }
        float depth (float lx, float ly) const { return x + y + ((rx + ry) * lx + (fx + fy) * ly) * k; }
        float px (float units) const { return units * ZH * k; }
        // how much it faces the viewer (0..1), and where its front is across its body (-1 left .. 1 right)
        float facing() const { return clamp01 ((fx + fy) * 0.7071f); }
        float frontAcross() const { return (fx - fy) * 0.7071f; }
    };

    struct Part { float depth; std::function<void()> draw; };
    inline void drawParts (std::vector<Part>& parts)
    {
        std::stable_sort (parts.begin(), parts.end(), [] (const Part& a, const Part& b) { return a.depth < b.depth; });
        for (auto& p : parts) p.draw();
        parts.clear();
    }

    struct Light { float x, y, z; C3 c; float R; };

    //==========================================================================
    class Renderer
    {
    public:
        struct Label { int kind; float x, y, alpha; std::string s; uint32_t c; float frac; Gear gear; };
        enum LabelKind { lbText, lbBanner, lbPlate, lbItem, lbStall, lbHint, lbDeath };
        std::vector<uint32_t> out = std::vector<uint32_t> ((size_t) (CW * CH), 0xff000000u);
        std::vector<Label> labels;
        float campRect[3][4] {};   // the camp's stalls on screen (x, y, w, h)

        void snapCamera() { snap = true; }
       #ifdef BCR_PROFILE
        double prof[8] {};
       #endif

        void render (Game& g, float dt)
        {
            time = g.time;
            if (g.roomVersion != builtVersion || g.floor != builtFloor) { buildStatic (g); builtVersion = g.roomVersion; builtFloor = g.floor; snap = true; }
            for (auto& s : g.stains) bakeStain (s);
            g.stains.clear();
            camera (g, dt);
            BCR_T (0, copyStatic());
            lights.clear();
            BCR_T (1, drawRoomLife (g));
            BCR_T (2, drawFigures (g));
            BCR_T (3, drawParticles (g));
            BCR_T (4, drawFire (g));
            BCR_T (5, lighting());
            BCR_T (6, compose (g));
            makeLabels (g);
        }

    private:
        StaticLayer st;
        Frame fr;
        std::vector<Light> lights;
        std::vector<Part> parts;
        std::vector<float> rgbBuf = std::vector<float> ((size_t) (CW * CH * 3), 0.0f);
        int builtVersion = -1, builtFloor = -1, band = 0;
        uint32_t seed = 1;
        float camX = 0, camY = 0;
        bool snap = true;
        double time = 0;
        C3 stone, wallC, mortar;

        //======================================================================
        // the room, once per floor
        void buildStatic (const Game& g)
        {
            seed = (uint32_t) g.floor * 977u + 13u;
            band = ((g.floor - 1) / 5) % 3;
            static const C3 stones[3] = { { 0.40f, 0.34f, 0.27f }, { 0.31f, 0.33f, 0.30f }, { 0.27f, 0.15f, 0.12f } };
            static const C3 walls[3] = { { 0.44f, 0.38f, 0.30f }, { 0.34f, 0.36f, 0.32f }, { 0.30f, 0.17f, 0.14f } };
            stone = stones[band]; wallC = walls[band]; mortar = stone * 0.22f;
            st.resize ((int) (2.0f * FLOOREXT * HX) + 40, (int) (2.0f * FLOOREXT * HY + WALLH * ZH) + 60);
            st.ox = -FLOOREXT * HX - 20.0f; st.oy = -WALLH * ZH - 40.0f;
            for (int y = 0; y < st.h; ++y)
                for (int x = 0; x < st.w; ++x)
                {
                    const float X = (float) x + st.ox + 0.5f, Y = (float) y + st.oy + 0.5f;
                    const int i = y * st.w + x;
                    float wx, wy;
                    floorSolve (X, Y, wx, wy);
                    if (wx >= 0.0f && wy >= 0.0f && wx <= FLOOREXT && wy <= FLOOREXT)
                    {
                        float self = 0.0f;
                        const C3 c = floorTex (wx, wy, self);
                        st.set (i, c, 0.0f, nFloor, self);
                        continue;
                    }
                    // the back walls
                    if (X <= 0.0f)
                    {
                        const float u = -X / HX, z = (u * HY - Y) / ZH;
                        if (u >= 0.0f && u <= FLOOREXT && z >= 0.0f && z <= WALLH) { float self = 0; const C3 c = wallTex (0, u, z, self); st.set (i, c, z, nWallX, self); continue; }
                    }
                    if (X >= 0.0f)
                    {
                        const float u = X / HX, z = (u * HY - Y) / ZH;
                        if (u >= 0.0f && u <= FLOOREXT && z >= 0.0f && z <= WALLH) { float self = 0; const C3 c = wallTex (1, u, z, self); st.set (i, c, z, nWallY, self); continue; }
                    }
                    // the wall tops
                    float cx, cy;
                    floorSolve (X, Y + WALLH * ZH, cx, cy);
                    const bool capL = cx >= -0.42f && cx <= 0.0f && cy >= -0.42f && cy <= FLOOREXT;
                    const bool capR = cy >= -0.42f && cy <= 0.0f && cx >= -0.42f && cx <= FLOOREXT;
                    if (capL || capR)
                    {
                        const float u = capL ? cy : cx, across = capL ? -cx : -cy;
                        C3 c = wallC * (0.62f + 0.3f * fbm (u * 4.0f, across * 4.0f, seed + 41));
                        if (across > 0.36f || across < 0.04f) c = c * 0.7f;
                        if (fracf (u / 0.8f) < 0.04f) c = c * 0.5f;
                        c = c * (1.0f - smooth (12.2f, FLOOREXT, u));
                        st.set (i, c, WALLH, nFloor, 0.0f);
                        continue;
                    }
                }
            buildProps (g);
        }

        static float doorDist (int wall, float u, const Door*& hit)
        {
            float best = 99.0f;
            for (auto& d : kDoors) if (d.wall == wall && std::abs (u - d.u) < best) { best = std::abs (u - d.u); hit = &d; }
            return best;
        }

        C3 floorTex (float wx, float wy, float& self) const
        {
            const float S = 0.48f;
            const float wxw = wx + 0.2f * (vnoise (wx * 2.1f, wy * 2.1f, seed) - 0.5f);
            const float wyw = wy + 0.2f * (vnoise (wx * 2.1f + 9.3f, wy * 2.1f, seed) - 0.5f);
            const int row = (int) std::floor (wyw / S);
            const float sx = wxw / S + ((row & 1) ? 0.5f : 0.0f);
            const int colI = (int) std::floor (sx);
            const float fx = sx - (float) colI, fy = wyw / S - (float) row;
            const float edge = std::min (std::min (fx, 1.0f - fx), std::min (fy, 1.0f - fy));
            const float h = hash01 (colI, row, seed);
            C3 c = mix (stone, c3 (stone.g, stone.g, stone.g * 1.02f), hash01 (colI, row, seed + 1)) * (0.62f + 0.55f * h);
            c = c * (0.74f + 0.5f * fbm (wx * 5.0f, wy * 5.0f, seed + 3));
            const float dirt = fbm (wx * 0.55f, wy * 0.55f, seed + 5, 2);
            c = mix (c, c * c3 (0.62f, 0.55f, 0.46f), smooth (0.45f, 0.75f, dirt));
            if (edge < 0.04f) c = mortar * (0.8f + 0.4f * h);
            else if (edge < 0.085f) c = (fy < 0.085f || fx < 0.085f) ? c * 1.16f : c * 0.74f;
            const float cr = std::abs (vnoise (wx * 2.4f, wy * 2.4f, seed + 11) - 0.5f);
            if (cr < 0.006f && h > 0.75f) c = c * 0.5f;
            c = c * (0.42f + 0.58f * smooth (0.0f, 1.4f, std::min (wx, wy)));
            c = c * (1.0f - 0.85f * smooth (12.2f, FLOOREXT, std::max (wx, wy)));
            self = 0.0f;
            if (band == 2)
            {
                const float lv = std::abs (vnoise (wx * 0.9f, wy * 0.9f, seed + 7) - 0.5f) + 0.25f * std::abs (vnoise (wx * 3.0f, wy * 3.0f, seed + 8) - 0.5f);
                if (lv < 0.03f && fbm (wx * 0.4f, wy * 0.4f, seed + 9, 2) > 0.45f)
                {
                    c = c3 (0.9f, 0.32f, 0.08f);
                    self = 0.6f * (1.0f - lv / 0.03f);
                }
            }
            return c;
        }

        C3 wallTex (int wall, float u, float v, float& self) const
        {
            self = 0.0f;
            const uint32_t ws = seed + (uint32_t) wall * 7777u;
            const Door* d = nullptr;
            const float dd = doorDist (wall, u, d);
            // doorways: an arch, dark inside (the stairs go down)
            if (d != nullptr && dd < 0.68f)
            {
                const float hw = d->big ? 0.62f : 0.5f, sp = d->big ? 1.55f : 1.3f;
                const float du = u - d->u;
                auto inside = [&] (float m) { const float w = hw + m; return std::abs (du) < w && (v < sp || (du * du) / (w * w) + ((v - sp) * (v - sp)) / ((0.38f + m) * (0.38f + m)) < 1.0f); };
                if (inside (0.0f))
                {
                    if (d->stairs)
                    {
                        const float stepT = fracf (v * 6.0f);
                        float k = 0.05f + 0.06f * (1.0f - v / (sp + 0.4f));
                        if (stepT < 0.18f && v < 1.0f) k *= 2.4f;
                        return c3 (k * 1.2f, k * 0.9f, k * 0.7f);
                    }
                    return c3 (0.012f, 0.011f, 0.012f) * (1.0f + 2.0f * (1.0f - std::abs (du) / hw) * (1.0f - v / 2.0f));
                }
                if (inside (0.13f))
                {
                    const float ang = std::atan2 (v - sp, du);
                    C3 c = wallC * (1.08f + 0.25f * hash01 ((int) std::floor (v < sp ? v / 0.25f : ang * 4.0f), wall, ws));
                    if (v >= sp && fracf (ang * 4.0f / 6.2832f * 6.0f) < 0.08f) c = c * 0.45f;
                    if (v < sp && fracf (v / 0.25f) < 0.1f) c = c * 0.5f;
                    return c;
                }
            }
            C3 c;
            if (v < 0.28f)
            {
                const int col = (int) std::floor (u / 0.9f);
                const float fu = fracf (u / 0.9f);
                c = wallC * 0.68f * (0.8f + 0.3f * hash01 (col, 0, ws));
                if (fu < 0.03f || v > 0.255f) c = mortar;
            }
            else
            {
                const int row = (int) std::floor ((v - 0.28f) / 0.27f);
                const float off = (row & 1) ? 0.4f : 0.0f;
                const int col = (int) std::floor ((u + off) / 0.8f);
                const float fu = fracf ((u + off) / 0.8f), fv = fracf ((v - 0.28f) / 0.27f);
                const float h = hash01 (col, row, ws);
                c = wallC * (0.74f + 0.4f * h) * (0.78f + 0.44f * fbm (u * 6.0f, v * 6.0f, ws + 3));
                if (fu < 0.035f || fv < 0.08f) c = mortar;
                else if (fv > 0.85f) c = c * 1.16f;
                else if (fv < 0.2f) c = c * 0.78f;
                else if (fu < 0.1f) c = c * 0.86f;
            }
            // the frieze along the top: carved roundels
            if (v > WALLH - 0.34f)
            {
                const float fx = fracf (u / 0.4f) - 0.5f, fy = (v - (WALLH - 0.17f)) / 0.4f;
                const float r = std::sqrt (fx * fx + fy * fy * 4.0f);
                c = wallC * 0.95f * (0.85f + 0.3f * fbm (u * 5.0f, v * 5.0f, ws + 9));
                if (r < 0.32f && r > 0.2f) c = c * 0.45f;
                else if (r <= 0.2f) c = c * 1.15f;
                if (v < WALLH - 0.32f || v > WALLH - 0.03f) c = c * 0.5f;
            }
            // carved pilasters with glyph columns
            for (int k = 0; k < 4; ++k)
            {
                const float pc = 1.6f + 3.0f * (float) k + (wall == 1 ? 0.6f : 0.0f);
                const Door* dk = nullptr;
                if (doorDist (wall, pc, dk) < 1.0f) continue;
                const float du = u - pc;
                if (std::abs (du) < 0.25f && v < WALLH - 0.34f)
                {
                    c = wallC * 1.1f * (0.85f + 0.3f * fbm (u * 7.0f, v * 7.0f, ws + 17));
                    const int gx = (int) std::floor ((du + 0.25f) / 0.1f), gy = (int) std::floor (v / 0.13f);
                    if (v > 0.45f && v < WALLH - 0.5f && gx >= 1 && gx <= 3 && hash01 (gx + k * 10, gy, ws + 5) > 0.5f)
                    {
                        const float gu = fracf ((du + 0.25f) / 0.1f), gv = fracf (v / 0.13f);
                        if (gu > 0.15f && gu < 0.85f && gv > 0.15f && gv < 0.85f) c = c * (gv > 0.7f ? 0.8f : 0.42f);
                    }
                    if (v < 0.4f || std::abs (v - 0.42f) < 0.03f) c = c * 0.85f;
                    if (du < -0.21f) c = c * 1.25f;
                    if (du > 0.21f) c = c * 0.45f;
                }
            }
            // grime: streaks, darker toward the floor
            c = c * (0.7f + 0.4f * fbm (u * 2.2f, v * 0.45f, ws + 21));
            c = c * (0.55f + 0.45f * smooth (0.0f, 0.9f, v));
            if (band == 1)
            {
                const float m = fbm (u * 2.5f, v * 2.5f, ws + 31);
                if (m > 0.58f && v < 1.4f) c = mix (c, c3 (0.12f, 0.2f, 0.08f), smooth (0.58f, 0.7f, m) * 0.8f);
            }
            if (band == 2)
            {
                const float cr = std::abs (vnoise (u * 2.0f, v * 1.2f, ws + 33) - 0.5f);
                if (cr < 0.018f) { c = c3 (0.95f, 0.35f, 0.08f); self = 0.5f * (1.0f - cr / 0.018f); }
            }
            c = c * (1.0f - smooth (12.2f, FLOOREXT, u));
            return c;
        }

        Pen penAt (Surface& s, float wx, float wy, bool flat = false, uint8_t n = nBody)
        {
            Pen p; p.s = &s;
            float sx, sy; s.at (wx, wy, 0.0f, sx, sy);
            p.footY = sy; p.flat = flat; p.n = flat ? (uint8_t) nFloor : n;
            return p;
        }

        // barrels, urns, bones and rubble along the walls; torch brackets; the ritual circle and its candles
        void buildProps (const Game&)
        {
            Rng r; r.seed (seed + 77u);
            struct Prop { float x, y; int type; uint32_t s; };
            std::vector<Prop> props;
            for (int wall = 0; wall < 2; ++wall)
                for (int k = 0; k < 6; ++k)
                {
                    const float u = r.range (0.9f, 12.4f);
                    const Door* d = nullptr;
                    if (doorDist (wall, u, d) < 0.95f) continue;
                    bool close = false;
                    for (auto& p : props) if (std::hypot ((wall == 0 ? p.y : p.x) - u, 0.0f) < 0.6f && ((wall == 0) == (p.x < p.y))) close = true;
                    if (close) continue;
                    const float off = r.range (0.32f, 0.5f);
                    props.push_back ({ wall == 0 ? off : u, wall == 0 ? u : off, r.i (5), r.u() });
                }
            props.push_back ({ 0.45f, 0.45f, 2, r.u() });
            std::sort (props.begin(), props.end(), [] (const Prop& a, const Prop& b) { return a.x + a.y < b.x + b.y; });

            // the ritual circle (dried blood and chalk)
            {
                Pen p = penAt (st, kCircleX, kCircleY, true);
                float cx, cy; st.at (kCircleX, kCircleY, 0.0f, cx, cy);
                const float R = kCircleR;
                const int x0 = (int) (cx - R * HX * 1.5f), x1 = (int) (cx + R * HX * 1.5f), y0 = (int) (cy - R * HY * 1.5f), y1 = (int) (cy + R * HY * 1.5f);
                const C3 ink = c3 (0.3f, 0.04f, 0.03f);
                for (int y = std::max (0, y0); y <= std::min (st.h - 1, y1); ++y)
                    for (int x = std::max (0, x0); x <= std::min (st.w - 1, x1); ++x)
                    {
                        float wx, wy; floorSolve ((float) x + st.ox + 0.5f, (float) y + st.oy + 0.5f, wx, wy);
                        const float dx = wx - kCircleX, dy = wy - kCircleY, d = std::sqrt (dx * dx + dy * dy);
                        const float ang = std::atan2 (dy, dx);
                        float a = 0.0f;
                        if (std::abs (d - R) < 0.035f || std::abs (d - R * 0.8f) < 0.025f) a = 0.85f;
                        else if (d > R * 0.82f && d < R * 0.98f)
                        {
                            const int seg = (int) std::floor ((ang + 3.1416f) / 6.2832f * 28.0f);
                            const float sf = fracf ((ang + 3.1416f) / 6.2832f * 28.0f);
                            if (hash01 (seg, 3, seed) > 0.35f && sf > 0.3f && sf < 0.7f && std::abs (d - R * (0.85f + 0.08f * hash01 (seg, 4, seed))) < 0.03f) a = 0.75f;
                            if (sf > 0.45f && sf < 0.55f && hash01 (seg, 5, seed) > 0.5f) a = 0.7f;
                        }
                        // a three-pointed sigil inside
                        for (int k = 0; k < 3 && a == 0.0f; ++k)
                        {
                            const float a0 = (float) k * 2.0944f - 1.5708f, a1 = a0 + 2.0944f;
                            const float px0 = std::cos (a0) * R * 0.78f, py0 = std::sin (a0) * R * 0.78f, px1 = std::cos (a1) * R * 0.78f, py1 = std::sin (a1) * R * 0.78f;
                            const float ex = px1 - px0, ey = py1 - py0, l2 = ex * ex + ey * ey;
                            const float t = clamp01 (((dx - px0) * ex + (dy - py0) * ey) / l2);
                            if (std::hypot (dx - (px0 + ex * t), dy - (py0 + ey * t)) < 0.025f) a = 0.7f;
                        }
                        if (a > 0.0f && st.kind (x, y) == nFloor) p.put (x, y, ink, a * (0.6f + 0.4f * vnoise (wx * 9.0f, wy * 9.0f, seed + 2)));
                    }
                for (int k = 0; k < 5; ++k)
                {
                    float wx, wy; candlePos (k, wx, wy);
                    Pen cp = penAt (st, wx, wy);
                    float sx, sy; st.at (wx, wy, 0.0f, sx, sy);
                    blob (cp, sx, sy, 3.0f, 1.5f, c3 (0.5f, 0.45f, 0.35f) * 0.6f, 0.5f);
                    capsule (cp, { sx, sy - 1.0f }, 1.6f, { sx, sy - 7.0f }, 1.4f, c3 (0.82f, 0.76f, 0.6f), 0.9f);
                }
            }
            for (auto& pr : props) drawProp (pr.x, pr.y, pr.type, pr.s);
            // torch brackets
            for (auto& t : kTorches)
            {
                const float wx = t.wall == 0 ? 0.0f : t.u, wy = t.wall == 0 ? t.u : 0.0f;
                const float ox = t.wall == 0 ? 0.16f : 0.0f, oy = t.wall == 0 ? 0.0f : 0.16f;
                Pen p = penAt (st, wx + ox, wy + oy);
                float ax, ay, bx, by, cx, cy;
                st.at (wx, wy, kTorchZ - 0.35f, ax, ay);
                st.at (wx + ox, wy + oy, kTorchZ - 0.12f, bx, by);
                st.at (wx + ox, wy + oy, kTorchZ, cx, cy);
                const C3 iron = c3 (0.16f, 0.14f, 0.13f);
                capsule (p, { ax, ay }, 1.2f, { bx, by }, 1.2f, iron);
                capsuleF (p, cx, cy + 1.0f, 3.2f, cx, cy + 4.0f, 1.6f, [&] (float nx, float ny, float, C3& c, float& a) { c = iron * lambert (nx, ny); a = 1; return true; });
                blob (p, cx, cy, 3.4f, 1.4f, c3 (0.08f, 0.05f, 0.04f), 0.3f);
            }
        }
        void candlePos (int k, float& x, float& y) const
        {
            const float a = (float) k * 1.2566f - 1.5708f;
            x = kCircleX + std::cos (a) * (kCircleR + 0.12f); y = kCircleY + std::sin (a) * (kCircleR + 0.12f);
        }

        void drawProp (float wx, float wy, int type, uint32_t s)
        {
            Pen p = penAt (st, wx, wy);
            float sx, sy; st.at (wx, wy, 0.0f, sx, sy);
            Rng r; r.seed (s);
            if (type == 0 || type == 1)   // a barrel (or two)
            {
                const C3 wood = c3 (0.34f, 0.21f, 0.12f) * r.range (0.8f, 1.1f);
                const float w = 9.5f, hgt = 20.0f;
                blob (Pen { p }, sx, sy, w + 2.0f, 4.5f, c3 (0, 0, 0), 0.0f, 0.5f);
                P2 body[4] = { { sx - w, sy - hgt }, { sx + w, sy - hgt }, { sx + w, sy }, { sx - w, sy } };
                polyF (p, body, 4, [&] (float x, float y, C3& c, float& a)
                {
                    const float t = (x - sx) / w, v = (sy - y) / hgt;
                    const float bulge = 1.0f - 0.12f * (1.0f - std::pow (2.0f * v - 1.0f, 2.0f));
                    if (std::abs (t) > bulge + 0.15f) return false;
                    c = wood * lambert (t * 0.9f, 0.0f) * (0.85f + 0.15f * std::sin (t * 14.0f));
                    if (std::abs (v - 0.2f) < 0.05f || std::abs (v - 0.8f) < 0.05f) c = c3 (0.12f, 0.11f, 0.1f) * lambert (t * 0.9f, -0.2f) * 1.4f;
                    a = 1.0f;
                    return true;
                });
                blob (p, sx, sy - hgt, w, 4.2f, wood * 0.75f, 0.4f);
                blob (p, sx, sy - hgt, w - 2.0f, 3.0f, wood * 0.45f, 0.2f);
            }
            else if (type == 2)   // a pile of bones and skulls
            {
                const C3 boneC = c3 (0.72f, 0.66f, 0.54f);
                for (int k = 0; k < 9; ++k)
                {
                    const float a = r.range (0.0f, 6.28f), d = r.range (0.0f, 9.0f);
                    const float bx = sx + std::cos (a) * d, by = sy + std::sin (a) * d * 0.5f - r.range (0.0f, 3.0f);
                    const float ang = r.range (0.0f, 6.28f), len = r.range (4.0f, 8.0f);
                    capsule (p, { bx - std::cos (ang) * len * 0.5f, by - std::sin (ang) * len * 0.25f }, 1.3f, { bx + std::cos (ang) * len * 0.5f, by + std::sin (ang) * len * 0.25f }, 1.3f, boneC * r.range (0.7f, 1.0f));
                }
                for (int k = 0; k < 2; ++k)
                {
                    const float bx = sx + r.range (-6.0f, 6.0f), by = sy - r.range (2.0f, 6.0f);
                    blob (p, bx, by, 3.6f, 3.4f, boneC);
                    blob (p, bx - 1.3f, by + 0.3f, 0.9f, 1.0f, c3 (0.05f, 0.04f, 0.03f), 0.0f);
                    blob (p, bx + 1.3f, by + 0.3f, 0.9f, 1.0f, c3 (0.05f, 0.04f, 0.03f), 0.0f);
                }
            }
            else if (type == 3)   // urns
            {
                for (int k = 0; k < 2; ++k)
                {
                    const float bx = sx + (k == 0 ? -4.0f : 5.0f), by = sy + (k == 0 ? -1.0f : 2.0f), sc = k == 0 ? 1.0f : 0.75f;
                    const C3 clay = c3 (0.42f, 0.25f, 0.15f) * r.range (0.75f, 1.05f);
                    blob (p, bx, by - 8.0f * sc, 6.5f * sc, 7.5f * sc, clay);
                    capsule (p, { bx, by - 14.0f * sc }, 2.8f * sc, { bx, by - 17.0f * sc }, 3.2f * sc, clay * 0.85f);
                    blob (p, bx, by - 17.5f * sc, 3.4f * sc, 1.3f * sc, clay * 0.3f, 0.2f);
                }
            }
            else   // rubble
            {
                for (int k = 0; k < 7; ++k)
                {
                    const float bx = sx + r.range (-10.0f, 10.0f), by = sy + r.range (-4.0f, 4.0f), rr = r.range (1.5f, 4.5f);
                    blob (p, bx, by - rr * 0.5f, rr, rr * 0.75f, wallC * r.range (0.6f, 1.0f));
                }
            }
        }

        // stains: blood, soot, bones and the dark left by the dead
        void bakeStain (const Game::Stain& s)
        {
            float cx, cy; st.at (s.x, s.y, 0.0f, cx, cy);
            const float rr = s.r * 1.4f;
            const int x0 = std::max (0, (int) (cx - rr * HX * 1.5f)), x1 = std::min (st.w - 1, (int) (cx + rr * HX * 1.5f));
            const int y0 = std::max (0, (int) (cy - rr * HY * 1.5f)), y1 = std::min (st.h - 1, (int) (cy + rr * HY * 1.5f));
            Pen p = penAt (st, s.x, s.y, true);
            if (s.kind == Game::stBlood || s.kind == Game::stScorch || s.kind == Game::stCorpse)
            {
                const C3 ink = s.kind == Game::stScorch ? c3 (0.02f, 0.016f, 0.014f) : c3 (0.2f, 0.012f, 0.01f);
                for (int y = y0; y <= y1; ++y)
                    for (int x = x0; x <= x1; ++x)
                    {
                        if (st.kind (x, y) != nFloor || st.zAt (y * st.w + x) > 0.01f) continue;
                        float wx, wy; floorSolve ((float) x + st.ox + 0.5f, (float) y + st.oy + 0.5f, wx, wy);
                        const float dx = wx - s.x, dy = wy - s.y, d = std::sqrt (dx * dx + dy * dy);
                        const float edge = s.r * (0.7f + 0.55f * vnoise (std::atan2 (dy, dx) * 1.6f + 10.0f, d * 3.0f, s.seed));
                        if (d >= edge) continue;
                        float a = s.kind == Game::stScorch ? 0.85f * std::pow (1.0f - d / edge, 0.6f) : 0.78f * smooth (edge, edge * 0.75f, d);
                        p.put (x, y, ink, a);
                    }
            }
            if (s.kind == Game::stBones || s.kind == Game::stCorpse)
            {
                Rng r; r.seed (s.seed);
                Pen bp = penAt (st, s.x, s.y);
                const C3 col = s.kind == Game::stBones ? c3 (0.7f, 0.64f, 0.52f) : c3 (0.16f, 0.08f, 0.07f);
                for (int k = 0; k < (s.kind == Game::stBones ? 7 : 4); ++k)
                {
                    const float bx = cx + r.range (-7.0f, 7.0f), by = cy + r.range (-3.5f, 3.5f), a = r.range (0.0f, 6.28f), len = r.range (3.0f, 7.0f);
                    capsule (bp, { bx - std::cos (a) * len * 0.5f, by - std::sin (a) * len * 0.25f }, s.kind == Game::stBones ? 1.1f : 2.6f,
                             { bx + std::cos (a) * len * 0.5f, by + std::sin (a) * len * 0.25f }, s.kind == Game::stBones ? 1.1f : 2.2f, col * r.range (0.75f, 1.0f));
                }
                if (s.kind == Game::stBones)
                {
                    blob (bp, cx + 2.0f, cy - 2.5f, 3.2f, 3.0f, col);
                    blob (bp, cx + 1.0f, cy - 2.4f, 0.8f, 0.9f, c3 (0.04f, 0.03f, 0.03f), 0.0f);
                    blob (bp, cx + 3.0f, cy - 2.4f, 0.8f, 0.9f, c3 (0.04f, 0.03f, 0.03f), 0.0f);
                }
            }
        }

        //======================================================================
        void camera (const Game& g, float dt)
        {
            const float tx = g.camping ? g.campX : g.hx, ty = g.camping ? g.campY : g.hy;
            float X, Y; isoOf (tx, ty, 0.8f, X, Y);
            if (snap) { camX = X; camY = Y; snap = false; }
            else { const float k = std::min (1.0f, dt * 3.0f); camX += (X - camX) * k; camY += (Y - camY) * k; }
            camX = std::max (-12.6f * HX + CW * 0.5f, std::min (12.6f * HX - CW * 0.5f, camX));
            camY = std::max (-WALLH * ZH - 26.0f + CH * 0.5f, std::min (25.4f * HY - CH * 0.5f, camY));
            fr.ox = std::round (camX) - (float) (CW / 2);
            fr.oy = std::round (camY) - (float) (CH / 2);
        }

        void copyStatic()
        {
            const int dx = (int) (fr.ox - st.ox), dy = (int) (fr.oy - st.oy);
            std::fill (fr.emi.begin(), fr.emi.end(), 0.0f);
            for (int y = 0; y < CH; ++y)
                for (int x = 0; x < CW; ++x)
                {
                    const size_t i = (size_t) (y * CW + x);
                    const int sx = x + dx, sy = y + dy;
                    if ((unsigned) sx >= (unsigned) st.w || (unsigned) sy >= (unsigned) st.h)
                    {
                        fr.col[i * 3] = fr.col[i * 3 + 1] = fr.col[i * 3 + 2] = 0.0f; fr.nrm[i] = nVoid; fr.z[i] = 0; fr.self[i] = 0; continue;
                    }
                    const size_t j = (size_t) (sy * st.w + sx);
                    fr.col[i * 3] = st.rgb[j * 3] / 255.0f; fr.col[i * 3 + 1] = st.rgb[j * 3 + 1] / 255.0f; fr.col[i * 3 + 2] = st.rgb[j * 3 + 2] / 255.0f;
                    fr.nrm[i] = st.nrm[j]; fr.z[i] = st.zAt ((int) j); fr.self[i] = st.self[j] / 255.0f;
                }
        }

        P2 scr (float x, float y, float z) const { P2 p; fr.at (x, y, z, p.x, p.y); return p; }
        float flick (float seedF, float speed = 1.0f) const
        {
            const float t = (float) time * speed;
            return 0.82f + 0.1f * std::sin (t * 9.1f + seedF * 3.7f) + 0.08f * std::sin (t * 23.3f + seedF * 1.3f);
        }
        void addLight (float x, float y, float z, C3 c, float R) { if (lights.size() < 32) lights.push_back ({ x, y, z, c, R }); }

        // things in the room that aren't figures: the gate on the stairs, shadows, scorched ground, loot glows
        void drawRoomLife (const Game& g)
        {
            // torches and candles light the room
            for (int k = 0; k < 6; ++k)
            {
                const auto& t = kTorches[k];
                const float lx = t.wall == 0 ? 0.4f : t.u, ly = t.wall == 0 ? t.u : 0.4f;
                addLight (lx, ly, kTorchZ, c3 (1.0f, 0.52f, 0.22f) * (1.15f * flick ((float) k)), 4.3f);
            }
            addLight (kCircleX, kCircleY, 0.45f, c3 (1.0f, 0.5f, 0.2f) * (0.5f * flick (9.0f, 1.3f)), 2.8f);
            // the stairs: a gate that rises when the floor is cleared, and a red glow from below
            const auto& sd = kDoors[1];
            if (g.stairsT < 1.0f)
            {
                Pen p = penAt (fr, 0.06f, sd.u);
                const float bottom = g.stairsT * 1.5f;
                const C3 iron = c3 (0.13f, 0.12f, 0.11f);
                for (int k = 0; k < 7; ++k)
                {
                    const float u = sd.u - 0.42f + (float) k * 0.14f;
                    const P2 a = scr (0.06f, u, bottom), b = scr (0.06f, u, 1.62f);
                    capsule (p, a, 1.1f, b, 1.1f, iron);
                    capsule (p, { a.x, a.y + 2.5f }, 0.4f, a, 1.1f, iron);
                }
                for (int k = 0; k < 4; ++k)
                {
                    const float z = bottom + 0.15f + (float) k * 0.42f;
                    if (z > 1.62f) break;
                    capsule (p, scr (0.06f, sd.u - 0.45f, z), 0.9f, scr (0.06f, sd.u + 0.45f, z), 0.9f, iron);
                }
            }
            if (g.stairsOpen)
            {
                const float pulse = 0.8f + 0.2f * std::sin ((float) time * 2.3f);
                addLight (0.5f, sd.u, 0.4f, c3 (1.0f, 0.25f, 0.08f) * (1.1f * g.stairsT * pulse), 3.4f);
                const P2 c = scr (0.02f, sd.u, 0.35f);
                glow (fr, c.x, c.y, 13.0f, 11.0f, c3 (1.0f, 0.22f, 0.05f) * (0.35f * g.stairsT * pulse), 0.0f);
            }
            // burning ground
            for (auto& pt : g.patches)
            {
                const P2 c = scr (pt.x, pt.y, 0.0f);
                const float k = clamp01 (std::min (pt.t * 5.0f, (pt.life - pt.t) * 1.5f));
                blobF (penAt (fr, pt.x, pt.y, true), c.x, c.y, pt.size * 15.0f, pt.size * 7.5f, [&] (float nx, float ny, C3& col, float& a)
                {
                    col = c3 (0.02f, 0.015f, 0.01f); a = 0.6f * k * (1.0f - (nx * nx + ny * ny)); return true;
                });
                glow (fr, c.x, c.y, pt.size * 13.0f, pt.size * 6.5f, c3 (1.0f, 0.2f, 0.03f) * (0.5f * k), pt.x + pt.y + 0.5f);
                addLight (pt.x, pt.y, 0.5f, c3 (1.0f, 0.5f, 0.15f) * (1.0f * k * flick ((float) (pt.seed & 255), 1.2f)), 2.8f);
            }
            // shadows at the feet
            auto shadow = [this] (float x, float y, float r, float k)
            {
                const P2 c = scr (x, y, 0.0f);
                const float rx = r * HX * 1.4f, ry = r * HY * 1.4f;
                for (int yy = (int) (c.y - ry); yy <= (int) (c.y + ry); ++yy)
                    for (int xx = (int) (c.x - rx); xx <= (int) (c.x + rx); ++xx)
                    {
                        if ((unsigned) xx >= (unsigned) CW || (unsigned) yy >= (unsigned) CH || fr.nrm[(size_t) (yy * CW + xx)] != nFloor) continue;
                        const float nx = ((float) xx - c.x) / rx, ny = ((float) yy - c.y) / ry, q = 1.0f - (nx * nx + ny * ny);
                        if (q > 0.0f) fr.darken (xx, yy, k * q);
                    }
            };
            shadow (g.hx, g.hy, 0.32f, g.dyingT > 0.0f ? 0.3f : 0.6f);
            for (auto& e : g.enemies) shadow (e.x, e.y, e.kind == Game::boss ? 0.75f : 0.3f, e.dead >= 0.0f ? 0.3f : 0.55f);
            // loot glows on the floor
            for (auto& d : g.drops)
            {
                const P2 c = scr (d.x, d.y, 0.0f);
                const C3 col = d.kind == 2 ? hex (rarityRgb (d.gear.rarity)) : (d.kind == 1 ? c3 (1.0f, 0.2f, 0.15f) : c3 (1.0f, 0.75f, 0.3f));
                const float k = d.kind == 2 ? 0.25f + 0.1f * (float) d.gear.rarity : 0.15f;
                glow (fr, c.x, c.y, 11.0f, 5.5f, col * k, d.x + d.y);
                if (d.kind == 2 && d.gear.rarity >= 3)
                {
                    const float pulse = 0.7f + 0.3f * std::sin ((float) time * 3.0f + d.x);
                    glowLine (fr, c.x, c.y, c.x, c.y - 70.0f, 4.0f, 1.0f, col * (0.25f * pulse), d.x + d.y);
                    addLight (d.x, d.y, 0.5f, col * 0.5f, 1.6f);
                }
            }
        }

        //======================================================================
        void drawFigures (const Game& g)
        {
            struct Item { float depth; int type, idx; };
            std::vector<Item> items;
            items.push_back ({ g.hx + g.hy, 0, 0 });
            for (int i = 0; i < (int) g.enemies.size(); ++i) items.push_back ({ g.enemies[(size_t) i].x + g.enemies[(size_t) i].y, 1, i });
            for (int i = 0; i < (int) g.drops.size(); ++i) items.push_back ({ g.drops[(size_t) i].x + g.drops[(size_t) i].y - 0.2f, 2, i });
            if (g.camping)
                for (int i = 0; i < 4; ++i)
                {
                    float x = g.campX, y = g.campY;
                    if (i < 3) g.stallPos (i, x, y);
                    items.push_back ({ x + y, 3, i });
                }
            std::sort (items.begin(), items.end(), [] (const Item& a, const Item& b) { return a.depth < b.depth; });
            for (auto& it : items)
            {
                if (it.type == 0) drawHero (g);
                else if (it.type == 1)
                {
                    const auto& e = g.enemies[(size_t) it.idx];
                    if (e.kind == Game::skeleton) drawSkeleton (g, e);
                    else drawDemon (g, e);
                }
                else if (it.type == 2) drawDrop (g.drops[(size_t) it.idx]);
                else drawCamp (g, it.idx);
            }
        }

        struct Robe { C3 robe, trim, skin, eyes, hood; };

        void drawHero (const Game& g)
        {
            const float dieK = g.dyingT > 0.0f ? clamp01 ((2.0f - g.dyingT) * 1.4f) : 0.0f;
            const float cast = g.castT > 0.0f ? g.castT / 0.32f : 0.0f;
            const float nova = g.novaT >= 0.0f ? clamp01 (1.0f - g.novaT / 0.6f) : 0.0f;
            Robe r { c3 (0.27f, 0.04f, 0.05f), c3 (0.6f, 0.44f, 0.18f), c3 (0.62f, 0.55f, 0.52f), c3 (1.0f, 0.55f, 0.15f), c3 (0.17f, 0.03f, 0.035f) };
            const float hurt = g.hurtT > 0.0f ? g.hurtT / 0.25f : 0.0f;
            drawCultist (g.hx, g.hy, g.face, g.walk, g.moving, cast, nova, dieK, r, hurt, c3 (1.0f, 0.1f, 0.05f), true, g.lvlT);
            // the hero's own light, and hands that burn when casting
            addLight (g.hx, g.hy, 1.6f, c3 (0.85f, 0.62f, 0.45f) * (0.42f * (1.0f - dieK)), 3.2f);
            if (cast > 0.0f || nova > 0.0f)
            {
                const float fx = std::cos (g.face), fy = std::sin (g.face);
                addLight (g.hx + fx * 0.75f, g.hy + fy * 0.75f, 1.2f, c3 (1.0f, 0.5f, 0.15f) * (0.55f * std::max (cast, nova)), 2.4f);
            }
            if (g.lvlT > 0.0f) addLight (g.hx, g.hy, 1.0f, c3 (1.0f, 0.8f, 0.35f) * (g.lvlT / 1.6f * 1.5f), 2.5f);
        }

        // a hooded cultist; also the camp's merchant
        void drawCultist (float x, float y, float face, float walk, bool moving, float cast, float nova, float dieK, const Robe& rc,
                          float hurt, C3 hurtC, bool handsBurn, float aura)
        {
            Rig R (fr, x, y, face, 1.0f);
            R.squash = 1.0f - 0.82f * dieK; R.fall = 0.7f * dieK;
            Pen p = penAt (fr, x, y);
            p.tint = hurtC; p.tintK = 0.55f * hurt;
            const float t = (float) time;
            const float sw = moving ? std::sin (walk) : 0.0f;
            const float bob = moving ? std::abs (std::sin (walk)) * 0.03f : std::sin (t * 1.8f) * 0.012f;
            const float vis = R.facing(), tf = R.frontAcross();
            const float d0 = R.depth (0, 0);

            // feet, seen under the hem when walking
            for (int s = -1; s <= 1; s += 2)
            {
                const float st_ = moving ? (float) s * sw * 0.2f : 0.0f;
                parts.push_back ({ R.depth ((float) s * 0.08f, st_) - 0.02f, [=] {
                    capsule (p, R.P ((float) s * 0.08f, st_ - 0.02f, 0.16f), R.px (0.05f), R.P ((float) s * 0.08f, st_ + 0.06f, 0.02f), R.px (0.06f), c3 (0.1f, 0.07f, 0.06f));
                } });
            }
            // the robe: a flared cone with folds, a trim down its front and a cord at the waist
            parts.push_back ({ d0, [=] {
                const P2 T = R.P (0, 0, 1.2f + bob), B = R.P (0, 0, 0.03f);
                const float wt = R.px (0.2f) * 1.4f, wb = R.px (0.34f) * 1.4f + std::abs (sw) * 1.5f, eb = wb * 0.45f, et = wt * 0.45f;
                const float swayX = sw * 2.0f;
                P2 poly[40];
                int n = 0;
                for (int k = 0; k <= 12; ++k)   // the hem (front half of its ellipse), ragged
                {
                    const float a = 3.1416f * (float) k / 12.0f;
                    const float rag = (k % 2 == 0 ? 1.6f : -0.4f) + std::sin ((float) k * 2.3f + walk) * 0.6f;
                    poly[n++] = { B.x + swayX - wb * std::cos (a), B.y + eb * std::sin (a) + rag * (1.0f - dieK) };
                }
                for (int k = 0; k <= 10; ++k)   // over the shoulders
                {
                    const float a = 3.1416f * (float) k / 10.0f;
                    poly[n++] = { T.x + wt * std::cos (a), T.y - et * std::sin (a) };
                }
                polyF (p, poly, n, [&] (float px, float py, C3& c, float& a)
                {
                    const float v = clamp01 ((py - T.y) / std::max (1.0f, B.y - T.y));
                    const float ax = T.x + (B.x + swayX - T.x) * v, hw = wt + (wb - wt) * v;
                    const float u = std::max (-1.0f, std::min (1.0f, (px - ax) / std::max (1.0f, hw)));
                    const float nz = std::sqrt (std::max (0.0f, 1.0f - u * u));
                    float s = 0.3f + 0.85f * std::max (0.0f, -0.55f * u + 0.72f * nz);
                    s *= 0.7f + 0.3f * std::sin (u * 7.5f + v * 2.5f + sw * 1.5f);
                    C3 col = rc.robe * s;
                    const float trimW = 0.1f + v * 0.05f;
                    if (vis > 0.05f && std::abs (u - tf * 0.85f) < trimW)
                    {
                        col = std::abs (u - tf * 0.85f) < 0.035f ? c3 (0.02f, 0.01f, 0.01f) : rc.trim * (s * (0.85f + 0.15f * std::sin (v * 40.0f)));
                    }
                    if (std::abs (v - 0.38f) < 0.035f) col = c3 (0.14f, 0.09f, 0.05f) * s * 1.4f;   // the cord
                    if (v > 0.9f) col = col * 0.65f;
                    col = col + rc.robe * (0.9f * smooth (0.8f, 1.0f, std::abs (u)) * (1.0f - v * 0.5f));   // a rim of light at its edges
                    c = col;
                    a = 1.0f;
                    return true;
                });
            } });
            // arms in wide sleeves; hands that hold fire
            for (int s = -1; s <= 1; s += 2)
            {
                const float fs = (float) s;
                float hx_ = fs * 0.1f, hy_ = 0.24f + fs * sw * 0.08f, hz = 0.84f;
                if (cast > 0.0f && s == 1) { hx_ = 0.12f; hy_ = 0.25f + 0.32f * cast; hz = 0.95f + 0.22f * cast; }
                if (cast > 0.0f && s == -1) { hx_ = -0.17f; hy_ = 0.18f; hz = 0.92f; }
                if (nova > 0.0f) { hx_ = fs * (0.2f + 0.24f * nova); hy_ = 0.12f; hz = 1.0f + 0.6f * nova; }
                const float sx_ = fs * 0.19f, sy_ = 0.0f, sz = 1.12f + bob;
                const float ex = (sx_ + hx_) * 0.5f + fs * 0.06f, ey = (sy_ + hy_) * 0.5f - 0.04f, ez = (sz + hz) * 0.5f - 0.07f;
                const float handK = handsBurn ? (0.12f + 1.2f * (s == 1 ? cast : 0.0f) + 1.1f * nova) : 0.0f;
                parts.push_back ({ R.depth (hx_, hy_) + 0.01f, [=] {
                    const P2 S = R.P (sx_, sy_, sz), E = R.P (ex, ey, ez), H = R.P (hx_, hy_, hz);
                    capsule (p, S, R.px (0.075f), E, R.px (0.085f), rc.robe * 0.85f);
                    capsule (p, E, R.px (0.085f), H, R.px (0.11f), rc.robe * 0.9f);
                    blob (p, H.x, H.y + 1.0f, R.px (0.05f), R.px (0.05f), rc.skin);
                    if (handK > 0.0f)
                    {
                        const float fl = 0.8f + 0.2f * std::sin ((float) time * 17.0f + fs);
                        glow (fr, H.x, H.y, 4.0f + 5.0f * handK, 4.0f + 5.0f * handK, c3 (1.0f, 0.45f, 0.1f) * (0.45f * handK * fl), R.depth (hx_, hy_) + 0.1f);
                        glow (fr, H.x, H.y, 2.0f + 1.5f * handK, 2.0f + 1.5f * handK, c3 (1.0f, 0.85f, 0.5f) * (0.6f * handK), R.depth (hx_, hy_) + 0.1f);
                    }
                } });
            }
            // the mantle over the shoulders, the hood and its dark face with burning eyes
            parts.push_back ({ d0 + 0.02f, [=] {
                const P2 M = R.P (0, 0, 1.16f + bob);
                blob (p, M.x, M.y, R.px (0.25f) * 1.3f, R.px (0.13f) * 1.2f, rc.hood);
                if (vis > 0.25f)
                {
                    const P2 tal = R.P (0, 0.21f, 0.98f + bob);
                    capsule (p, R.P (-0.08f, 0.15f, 1.12f + bob), 0.5f, tal, 0.5f, c3 (0.3f, 0.25f, 0.2f), 0.3f);
                    capsule (p, R.P (0.08f, 0.15f, 1.12f + bob), 0.5f, tal, 0.5f, c3 (0.3f, 0.25f, 0.2f), 0.3f);
                    blob (p, tal.x, tal.y, 1.9f, 2.2f, c3 (0.8f, 0.74f, 0.6f));
                }
            } });
            parts.push_back ({ d0 + 0.03f, [=] {
                const P2 H = R.P (0, 0.02f, 1.38f + bob), tip = R.P (0, -0.14f, 1.66f + bob);
                capsule (p, H, R.px (0.13f), tip, R.px (0.03f), rc.hood * 1.1f);
                blob (p, H.x, H.y, R.px (0.16f), R.px (0.17f), rc.hood * 1.15f);
                if (vis > 0.02f)
                {
                    const P2 F = R.P (0, 0.11f, 1.35f + bob);
                    const float fw = R.px (0.1f) * (0.45f + 0.55f * vis);
                    blob (p, F.x, F.y, fw, R.px (0.11f), c3 (0.01f, 0.006f, 0.006f), 0.0f);
                    const float ex = tf * 2.0f;
                    for (int s = -1; s <= 1; s += 2)
                        glow (fr, F.x + ex + (float) s * fw * 0.45f, F.y - 0.5f, 1.4f, 1.1f, rc.eyes * (1.3f * vis), R.depth (0, 0.3f));
                }
            } });
            drawParts (parts);
            if (aura > 0.0f)
            {
                const P2 c = R.P (0, 0, 0.0f);
                glow (fr, c.x, c.y, 26.0f, 13.0f, c3 (1.0f, 0.8f, 0.3f) * (0.4f * aura / 1.6f), d0 + 0.3f);
            }
        }

        static float dieOf (const Game::Enemy& e) { return e.dead >= 0.0f ? clamp01 (e.dead / 0.55f) : 0.0f; }

        void drawSkeleton (const Game& g, const Game::Enemy& e)
        {
            const float dk = dieOf (e);
            const float sc = e.elite ? 1.12f : 1.0f;
            Rig R (fr, e.x, e.y, e.face, sc);
            R.squash = 1.0f - 0.92f * dk;
            Pen p = penAt (fr, e.x, e.y);
            if (e.flash > 0.0f) { p.tint = c3 (1.0f, 0.95f, 0.85f); p.tintK = e.flash / 0.14f * 0.7f; }
            const float charred = e.fireKill ? dk : (e.burn > 0.0f ? 0.25f : 0.0f);
            const C3 boneC = mix (e.elite ? c3 (0.7f, 0.64f, 0.42f) : c3 (0.6f, 0.55f, 0.45f), c3 (0.1f, 0.08f, 0.06f), charred * 0.85f);
            const float sw = e.moving ? std::sin (e.walk) : 0.0f;
            const float vis = R.facing(), tf = R.frontAcross();
            // when it falls apart, its bones spread out
            auto spread = [&] (int k, float& lx, float& ly)
            {
                if (dk <= 0.0f) return;
                lx += (hash01 (k, e.id, 5u) - 0.5f) * 0.7f * dk; ly += (hash01 (k, e.id, 9u) - 0.5f) * 0.7f * dk;
            };
            const float d0 = R.depth (0, 0);
            for (int s = -1; s <= 1; s += 2)
            {
                const float fs = (float) s;
                float hx_ = fs * 0.09f, hy_ = 0.0f, kx = fs * 0.09f, ky = fs * sw * 0.14f + 0.03f, fx_ = fs * 0.1f, fy_ = fs * sw * 0.24f;
                spread (s + 2, kx, ky); spread (s + 4, fx_, fy_);
                parts.push_back ({ R.depth (kx, ky), [=] {
                    capsule (p, R.P (hx_, hy_, 0.78f), R.px (0.04f), R.P (kx, ky, 0.42f), R.px (0.035f), boneC);
                    capsule (p, R.P (kx, ky, 0.42f), R.px (0.035f), R.P (fx_, fy_, 0.05f), R.px (0.03f), boneC);
                    capsule (p, R.P (fx_, fy_, 0.03f), R.px (0.03f), R.P (fx_, fy_ + 0.1f, 0.02f), R.px (0.035f), boneC * 0.8f);
                } });
            }
            parts.push_back ({ d0, [=] {
                const P2 pel = R.P (0, 0, 0.8f);
                blob (p, pel.x, pel.y, R.px (0.12f), R.px (0.07f), boneC);
                capsule (p, pel, R.px (0.035f), R.P (0, 0.02f, 1.24f), R.px (0.04f), boneC * 0.9f);
                const P2 rib = R.P (0, 0.03f, 1.08f);
                blobF (p, rib.x, rib.y, R.px (0.15f), R.px (0.17f), [&] (float nx, float ny, C3& c, float& a)
                {
                    const float band_ = fracf ((ny + 1.0f) * 3.3f);
                    const bool spine = std::abs (nx - tf * 0.5f) < 0.16f;
                    if (band_ < 0.4f && ! spine && ny > -0.7f) return false;
                    c = boneC * lambert (nx, ny); a = 1.0f; return true;
                });
            } });
            // arms; the right one swings a rusted blade
            const float atkP = e.atk > 0.0f ? 1.0f - e.atk / 0.35f : -1.0f;
            for (int s = -1; s <= 1; s += 2)
            {
                const float fs = (float) s;
                float hx_ = fs * 0.17f, hy_ = 0.08f - fs * sw * 0.12f, hz = 0.76f;
                if (s == 1 && atkP >= 0.0f)
                {
                    if (atkP < 0.6f) { const float k = atkP / 0.6f; hx_ = 0.2f; hy_ = 0.08f - 0.15f * k; hz = 0.76f + 0.9f * k; }
                    else { const float k = (atkP - 0.6f) / 0.4f; hx_ = 0.15f; hy_ = -0.07f + 0.65f * k; hz = 1.66f - 0.85f * k; }
                }
                float ex = fs * 0.2f, ey = (hy_) * 0.4f, ez = (1.25f + hz) * 0.5f;
                spread (s + 7, hx_, hy_);
                parts.push_back ({ R.depth (hx_, hy_ + 0.05f), [=] {
                    const P2 S = R.P (fs * 0.15f, 0.0f, 1.25f), E = R.P (ex, ey, ez), H = R.P (hx_, hy_, hz);
                    capsule (p, S, R.px (0.035f), E, R.px (0.03f), boneC);
                    capsule (p, E, R.px (0.03f), H, R.px (0.03f), boneC);
                    if (s == 1)
                    {
                        float dx = H.x - E.x, dy = H.y - E.y;
                        const float l = std::max (0.5f, std::sqrt (dx * dx + dy * dy));
                        dx /= l; dy /= l;
                        const float L = R.px (0.55f);
                        const P2 tip { H.x + dx * L, H.y + dy * L };
                        capsuleF (p, H.x, H.y, R.px (0.04f), tip.x, tip.y, R.px (0.015f), [&] (float nx, float ny, float, C3& c, float& a)
                        {
                            c = c3 (0.42f, 0.34f, 0.27f) * (0.6f + 0.9f * std::max (0.0f, -0.6f * nx - 0.6f * ny)); a = 1.0f; return true;
                        });
                        capsule (p, { H.x - dy * 3.0f, H.y + dx * 3.0f }, 0.8f, { H.x + dy * 3.0f, H.y - dx * 3.0f }, 0.8f, c3 (0.3f, 0.24f, 0.15f));
                    }
                } });
            }
            // the skull: dark sockets and red pinpricks
            float skx = 0.0f, sky = 0.05f;
            spread (11, skx, sky);
            parts.push_back ({ d0 + 0.02f, [=] {
                const P2 H = R.P (skx, sky, 1.38f);
                blob (p, H.x, H.y, R.px (0.13f), R.px (0.14f), boneC);
                const P2 J = R.P (skx, sky + 0.07f, 1.28f);
                blob (p, J.x, J.y + 1.0f, R.px (0.08f), R.px (0.06f), boneC * 0.85f);
                if (vis > 0.05f && dk < 0.9f)
                {
                    const P2 F = R.P (skx, sky + 0.1f, 1.39f);
                    const float sp = R.px (0.055f) * (0.5f + 0.5f * vis);
                    for (int s = -1; s <= 1; s += 2)
                    {
                        const float ex = F.x + tf * 1.5f + (float) s * sp;
                        blob (p, ex, F.y, 1.4f, 1.6f, c3 (0.03f, 0.02f, 0.02f), 0.0f);
                        glow (fr, ex, F.y, 1.6f, 1.6f, c3 (1.0f, 0.12f, 0.05f) * ((e.elite ? 1.6f : 1.1f) * vis * (1.0f - dk)), R.depth (0, 0.4f));
                    }
                }
            } });
            drawParts (parts);
            if (e.elite && e.dead < 0.0f)
            {
                const P2 c = R.P (0, 0, 0);
                glow (fr, c.x, c.y, 16.0f, 8.0f, c3 (1.0f, 0.75f, 0.25f) * 0.18f, d0 + 0.2f);
                addLight (e.x, e.y, 1.0f, c3 (1.0f, 0.75f, 0.3f) * 0.3f, 1.5f);
            }
            (void) g;
        }

        void drawDemon (const Game& g, const Game::Enemy& e)
        {
            const bool isBoss = e.kind == Game::boss;
            const float dk = dieOf (e);
            const float sc = isBoss ? 1.95f : (e.elite ? 1.15f : 1.0f);
            Rig R (fr, e.x, e.y, e.face, sc);
            R.squash = 1.0f - 0.8f * dk; R.fall = -0.5f * dk;
            Pen p = penAt (fr, e.x, e.y);
            if (e.flash > 0.0f) { p.tint = c3 (1.0f, 0.85f, 0.75f); p.tintK = e.flash / 0.14f * 0.6f; }
            static const C3 skins[3] = { { 0.24f, 0.22f, 0.42f }, { 0.25f, 0.31f, 0.2f }, { 0.44f, 0.1f, 0.07f } };
            C3 skin = isBoss ? c3 (0.36f, 0.08f, 0.06f) : skins[band];
            if (e.elite) skin = mix (skin, c3 (0.55f, 0.45f, 0.2f), 0.35f);
            if (e.fireKill) skin = mix (skin, c3 (0.05f, 0.04f, 0.04f), dk * 0.8f);
            const C3 hornC = c3 (0.72f, 0.66f, 0.52f), dark = skin * 0.5f;
            const float sw = e.moving ? std::sin (e.walk) : 0.0f;
            const float vis = R.facing(), tf = R.frontAcross();
            const float t = (float) time;
            const float breathe = std::sin (t * 2.2f + (float) e.id) * 0.015f;
            const float atkP = e.atk > 0.0f ? 1.0f - e.atk / (isBoss ? 0.5f : 0.35f) : -1.0f;
            const float lunge = atkP >= 0.0f ? (atkP < 0.55f ? -0.12f * atkP / 0.55f : 0.35f * (atkP - 0.55f) / 0.45f) : 0.0f;
            const float d0 = R.depth (0, 0);

            // a long tail behind
            parts.push_back ({ R.depth (0, -0.6f), [=] {
                P2 prev = R.P (0, -0.12f, 0.62f);
                float r0 = R.px (0.07f);
                for (int k = 1; k <= 5; ++k)
                {
                    const float f = (float) k / 5.0f;
                    const P2 nx = R.P (std::sin (t * 2.0f + f * 3.0f + (float) e.id) * 0.18f * f, -0.12f - 1.0f * f, 0.62f - 0.5f * f + 0.08f * std::sin (t * 1.6f + f * 4.0f));
                    const float r1 = R.px (0.07f * (1.0f - f) + 0.012f);
                    capsule (p, prev, r0, nx, r1, skin * 0.85f);
                    prev = nx; r0 = r1;
                }
            } });
            // wings (the Pit Lord)
            if (isBoss)
                for (int s = -1; s <= 1; s += 2)
                {
                    const float fs = (float) s, flap = std::sin (t * 1.5f) * 0.1f;
                    parts.push_back ({ R.depth (fs * 0.6f, -0.35f), [=] {
                        const P2 sh = R.P (fs * 0.22f, 0.05f, 1.2f), tip = R.P (fs * (0.85f + flap), -0.45f, 1.95f + flap * 2.0f), mid = R.P (fs * 1.0f, -0.55f, 1.15f), low = R.P (fs * 0.55f, -0.3f, 0.7f);
                        const P2 poly[5] = { sh, tip, { (tip.x + mid.x) * 0.5f + fs * 3.0f, (tip.y + mid.y) * 0.5f }, mid, low };
                        polyF (p, poly, 5, [&] (float x, float y, C3& c, float& a)
                        {
                            c = c3 (0.16f, 0.03f, 0.03f) * (0.7f + 0.3f * std::sin (x * 0.6f + y * 0.2f)); a = 0.92f; return true;
                        });
                        capsule (p, sh, 1.8f, tip, 0.8f, hornC * 0.6f);
                        capsule (p, tip, 0.8f, mid, 0.6f, hornC * 0.5f);
                    } });
                }
            // digitigrade legs
            for (int s = -1; s <= 1; s += 2)
            {
                const float fs = (float) s, st_ = fs * sw * 0.18f;
                parts.push_back ({ R.depth (fs * 0.12f, st_), [=] {
                    const P2 hip = R.P (fs * 0.12f, -0.05f, 0.62f), knee = R.P (fs * 0.14f, 0.12f + st_, 0.4f), ankle = R.P (fs * 0.13f, -0.06f + st_, 0.15f), toe = R.P (fs * 0.13f, 0.08f + st_, 0.0f);
                    capsule (p, hip, R.px (0.075f), knee, R.px (0.06f), skin);
                    capsule (p, knee, R.px (0.055f), ankle, R.px (0.035f), skin * 0.9f);
                    capsule (p, ankle, R.px (0.035f), toe, R.px (0.03f), dark);
                } });
            }
            // the hunched body
            parts.push_back ({ d0, [=] {
                const P2 hip = R.P (0, -0.02f, 0.64f), chest = R.P (0, 0.22f + lunge * 0.5f, 1.0f + breathe);
                capsuleF (p, hip.x, hip.y, R.px (0.13f), chest.x, chest.y, R.px (0.17f), [&] (float nx, float ny, float tt, C3& c, float& a)
                {
                    c = skin * lambert (nx, ny) * (0.9f + 0.1f * std::sin (tt * 18.0f));
                    a = 1.0f; return true;
                });
                // spine ridges
                for (int k = 0; k < 4; ++k)
                {
                    const float f = (float) k / 3.0f;
                    const P2 b = R.P (0, -0.05f + 0.25f * f, 0.78f + 0.3f * f), tp = R.P (0, -0.12f + 0.25f * f, 0.9f + 0.32f * f);
                    if (vis < 0.6f) capsule (p, b, 1.4f * R.k, tp, 0.3f, hornC * 0.7f);
                }
                if (isBoss)
                {
                    // the Pit Lord's chest burns from inside
                    for (int k = 0; k < 4; ++k)
                    {
                        const float f = (float) k / 3.0f - 0.5f;
                        const P2 a0 = R.P (f * 0.18f, 0.32f, 1.1f), a1 = R.P (f * 0.1f + 0.05f, 0.34f, 0.8f);
                        if (vis > 0.1f) glowLine (fr, a0.x, a0.y, a1.x, a1.y, 1.6f, 1.0f, c3 (1.0f, 0.4f, 0.08f) * ((0.9f + 0.3f * std::sin (t * 4.0f + f * 5.0f)) * vis * (1.0f - dk)), d0 + 0.6f);
                    }
                }
            } });
            // long arms with claws (the Pit Lord carries a cleaver)
            for (int s = -1; s <= 1; s += 2)
            {
                const float fs = (float) s;
                const float reach = (s == 1 || ! isBoss) ? lunge : lunge * 0.4f;
                const float hx_ = fs * 0.17f, hy_ = 0.42f - fs * sw * 0.12f + reach * 1.2f, hz = 0.42f + (atkP >= 0.0f && atkP < 0.55f ? 0.6f * atkP : 0.0f) + reach * 0.8f;
                parts.push_back ({ R.depth (hx_, hy_ - 0.1f), [=] {
                    const P2 S = R.P (fs * 0.16f, 0.22f + lunge * 0.5f, 1.0f), E = R.P (fs * 0.22f, 0.3f, 0.72f), H = R.P (hx_, hy_, hz);
                    capsule (p, S, R.px (0.065f), E, R.px (0.05f), skin);
                    capsule (p, E, R.px (0.05f), H, R.px (0.04f), skin * 0.9f);
                    for (int c = -1; c <= 1; ++c)
                    {
                        const P2 cl = R.P (hx_ + (float) c * 0.03f, hy_ + 0.09f, hz - 0.06f);
                        capsule (p, H, 0.8f * R.k, cl, 0.3f, hornC);
                    }
                    if (isBoss && s == 1)
                    {
                        const P2 b0 = R.P (hx_, hy_ + 0.05f, hz + 0.05f), b1 = R.P (hx_ + 0.05f, hy_ + 0.65f, hz + 0.25f), b2 = R.P (hx_ + 0.05f, hy_ + 0.6f, hz - 0.15f), b3 = R.P (hx_, hy_ + 0.05f, hz - 0.1f);
                        const P2 blade[4] = { b0, b1, b2, b3 };
                        polyF (p, blade, 4, [&] (float x, float y, C3& c, float& a) { c = c3 (0.26f, 0.24f, 0.23f) * (0.7f + 0.4f * clamp01 ((x - b0.x) / 30.0f)); (void) y; a = 1.0f; return true; });
                        capsule (p, b1, 0.7f, b2, 0.7f, c3 (0.6f, 0.58f, 0.55f), 0.3f);
                    }
                } });
            }
            // the head: horns, a snout, and yellow eyes
            parts.push_back ({ d0 + 0.03f + lunge * 0.3f, [=] {
                const P2 H = R.P (0, 0.43f + lunge, 1.06f + breathe), sn = R.P (0, 0.6f + lunge, 0.99f + breathe);
                for (int s = -1; s <= 1; s += 2)
                {
                    const float fs = (float) s;
                    const P2 h0 = R.P (fs * 0.07f, 0.4f + lunge, 1.13f), h1 = R.P (fs * 0.16f, 0.32f + lunge, 1.3f), h2 = R.P (fs * 0.14f, 0.22f + lunge, isBoss ? 1.5f : 1.42f);
                    capsule (p, h0, R.px (0.035f), h1, R.px (0.025f), hornC);
                    capsule (p, h1, R.px (0.025f), h2, R.px (0.008f), hornC * 0.9f);
                }
                blob (p, H.x, H.y, R.px (0.11f), R.px (0.1f), skin);
                capsule (p, H, R.px (0.08f), sn, R.px (0.05f), skin * 0.95f);
                if (vis > 0.05f && dk < 0.9f)
                {
                    const P2 F = R.P (0, 0.5f + lunge, 1.09f + breathe);
                    for (int s = -1; s <= 1; s += 2)
                        glow (fr, F.x + tf * 1.2f + (float) s * R.px (0.045f), F.y, 1.5f * R.k, 1.2f * R.k,
                              (isBoss ? c3 (1.0f, 0.25f, 0.05f) : c3 (1.0f, 0.8f, 0.15f)) * (1.2f * vis * (1.0f - dk)), R.depth (0, 0.7f));
                }
            } });
            drawParts (parts);
            if (isBoss && e.dead < 0.0f) addLight (e.x, e.y, 1.6f, c3 (1.0f, 0.3f, 0.1f) * 0.7f, 3.0f);
            if (e.elite && e.dead < 0.0f)
            {
                const P2 c = R.P (0, 0, 0);
                glow (fr, c.x, c.y, 18.0f, 9.0f, c3 (1.0f, 0.75f, 0.25f) * 0.18f, d0 + 0.2f);
                addLight (e.x, e.y, 1.0f, c3 (1.0f, 0.75f, 0.3f) * 0.3f, 1.5f);
            }
            (void) g;
        }

        void drawDrop (const Game::Drop& d)
        {
            Pen p = penAt (fr, d.x, d.y);
            const P2 c = scr (d.x, d.y, 0.0f);
            const float bounce = d.t < 0.4f ? std::sin (d.t / 0.4f * 3.1416f) * 6.0f : 0.0f;
            const float cy = c.y - bounce;
            const float dep = d.x + d.y;
            if (d.kind == 0)
            {
                Rng r; r.seed ((uint32_t) (d.x * 1000.0f) + (uint32_t) (d.y * 7000.0f));
                for (int k = 0; k < 6; ++k)
                {
                    const float x = c.x + r.range (-4.0f, 4.0f), y = cy - r.range (0.0f, 2.5f) - (float) (k / 3) * 1.4f;
                    blob (p, x, y, 2.4f, 1.3f, c3 (0.85f, 0.62f, 0.2f));
                }
                if (std::sin ((float) time * 4.0f + d.x * 13.0f) > 0.85f) glow (fr, c.x + 1.0f, cy - 3.0f, 3.0f, 3.0f, c3 (1.0f, 0.9f, 0.6f) * 0.8f, dep + 0.1f);
            }
            else if (d.kind == 1)
            {
                blob (p, c.x, cy - 4.0f, 3.4f, 3.8f, c3 (0.55f, 0.04f, 0.05f));
                capsule (p, { c.x, cy - 7.0f }, 1.1f, { c.x, cy - 10.0f }, 1.1f, c3 (0.6f, 0.62f, 0.66f), 0.5f);
                blob (p, c.x, cy - 10.5f, 1.2f, 0.9f, c3 (0.4f, 0.26f, 0.14f));
                glow (fr, c.x, cy - 4.0f, 3.0f, 3.0f, c3 (1.0f, 0.15f, 0.1f) * 0.5f, dep + 0.1f);
                glow (fr, c.x - 1.2f, cy - 5.5f, 1.0f, 1.0f, c3 (1.0f, 0.8f, 0.8f) * 0.5f, dep + 0.1f);
            }
            else
            {
                const C3 rar = hex (rarityRgb (d.gear.rarity));
                const C3 steel = c3 (0.62f, 0.62f, 0.64f), goldC = c3 (0.8f, 0.6f, 0.22f), leather = c3 (0.3f, 0.18f, 0.1f);
                switch (d.gear.slot)
                {
                    case 0:
                        capsuleF (p, c.x - 9.0f, cy - 1.0f, 1.6f, c.x + 7.0f, cy - 4.0f, 0.6f, [&] (float nx, float ny, float, C3& col, float& a) { col = steel * lambert (nx, ny) * 1.2f; a = 1.0f; return true; });
                        capsule (p, { c.x - 8.0f, cy - 4.0f }, 1.0f, { c.x - 6.5f, cy + 1.5f }, 1.0f, goldC);
                        capsule (p, { c.x - 9.5f, cy - 0.5f }, 1.0f, { c.x - 12.0f, cy + 0.5f }, 1.0f, leather);
                        break;
                    case 1:
                        blobF (p, c.x, cy - 2.0f, 3.2f, 2.2f, [&] (float nx, float ny, C3& col, float& a) { if (nx * nx + ny * ny < 0.35f) return false; col = goldC * lambert (nx, ny) * 1.3f; a = 1.0f; return true; });
                        glow (fr, c.x, cy - 4.0f, 1.8f, 1.8f, rar * 1.2f, dep + 0.1f);
                        break;
                    case 2:
                        for (int k = 0; k < 6; ++k)
                        {
                            const float a0 = 3.1416f * (float) k / 6.0f, a1 = 3.1416f * (float) (k + 1) / 6.0f;
                            capsule (p, { c.x + std::cos (a0) * 6.0f, cy - 3.0f + std::sin (a0) * 2.5f }, 0.5f, { c.x + std::cos (a1) * 6.0f, cy - 3.0f + std::sin (a1) * 2.5f }, 0.5f, goldC, 0.3f);
                        }
                        blob (p, c.x, cy + 0.5f, 2.2f, 2.0f, rar * 0.6f);
                        glow (fr, c.x, cy + 0.5f, 2.6f, 2.6f, rar * 0.9f, dep + 0.1f);
                        break;
                    case 3:
                        blob (p, c.x - 4.0f, cy - 2.5f, 3.2f, 2.4f, leather);
                        capsule (p, { c.x - 5.0f, cy - 3.0f }, 1.8f, { c.x - 5.0f, cy - 8.0f }, 2.0f, leather * 1.1f);
                        blob (p, c.x + 4.0f, cy - 1.0f, 3.2f, 2.4f, leather * 0.9f);
                        capsule (p, { c.x + 3.0f, cy - 1.5f }, 1.8f, { c.x + 3.0f, cy - 6.5f }, 2.0f, leather);
                        break;
                    default:
                        blobF (p, c.x, cy - 4.0f, 5.5f, 5.0f, [&] (float nx, float ny, C3& col, float& a) { if (ny > 0.55f) return false; col = steel * 0.8f * lambert (nx, ny) * 1.2f; a = 1.0f; return true; });
                        capsule (p, { c.x - 3.0f, cy - 4.0f }, 0.6f, { c.x + 3.0f, cy - 4.0f }, 0.6f, c3 (0.02f, 0.02f, 0.02f), 0.0f);
                        break;
                }
            }
        }

        // the camp: a fire, the merchant, a chest, an anvil
        void drawCamp (const Game& g, int i)
        {
            if (i == 3)
            {
                Pen p = penAt (fr, g.campX, g.campY);
                const P2 c = scr (g.campX, g.campY, 0.0f);
                for (int k = 0; k < 8; ++k)
                {
                    const float a = (float) k * 0.785f;
                    blob (p, c.x + std::cos (a) * 12.0f, c.y + std::sin (a) * 6.0f - 1.5f, 3.2f, 2.4f, c3 (0.3f, 0.28f, 0.26f));
                }
                capsule (p, { c.x - 8.0f, c.y - 1.0f }, 2.2f, { c.x + 8.0f, c.y - 3.0f }, 2.2f, c3 (0.25f, 0.15f, 0.08f));
                capsule (p, { c.x - 6.0f, c.y - 4.0f }, 2.2f, { c.x + 7.0f, c.y + 1.0f }, 2.2f, c3 (0.22f, 0.13f, 0.07f));
                return;
            }
            float x, y; g.stallPos (i, x, y);
            const P2 c = scr (x, y, 0.0f);
            Pen p = penAt (fr, x, y);
            if (i == 0)
            {
                Robe r { c3 (0.16f, 0.18f, 0.14f), c3 (0.4f, 0.38f, 0.3f), c3 (0.6f, 0.55f, 0.5f), c3 (0.6f, 0.9f, 0.6f), c3 (0.11f, 0.12f, 0.1f) };
                const float face = std::atan2 (g.campY - y, g.campX - x) + 0.4f;
                drawCultist (x, y, face, 0, false, 0, 0, 0, r, 0, {}, false, 0);
                // a lantern on a pole beside them
                Pen lp = penAt (fr, x - 0.3f, y + 0.25f);
                const P2 b = scr (x - 0.3f, y + 0.25f, 0.0f), t = scr (x - 0.3f, y + 0.25f, 1.7f);
                capsule (lp, b, 1.0f, t, 1.0f, c3 (0.2f, 0.13f, 0.08f));
                const P2 l = scr (x - 0.3f, y + 0.25f, 1.55f);
                glow (fr, l.x + 3.0f, l.y + 2.0f, 4.0f, 5.0f, c3 (0.6f, 1.0f, 0.5f) * 0.8f, x + y + 0.3f);
                addLight (x - 0.3f, y + 0.25f, 1.5f, c3 (0.55f, 0.9f, 0.5f) * 0.5f, 2.2f);
            }
            else
            {
                const bool chest = i == 1;
                const float hx_ = chest ? 0.32f : 0.3f, hy_ = chest ? 0.22f : 0.14f, z0 = chest ? 0.0f : 0.35f, z1 = chest ? 0.42f : 0.5f;
                const C3 baseC = chest ? c3 (0.35f, 0.2f, 0.1f) : c3 (0.17f, 0.17f, 0.18f);
                if (! chest)
                {
                    // the anvil's foot
                    box (p, x, y, 0.13f, 0.1f, 0.0f, 0.35f, baseC * 0.8f, {});
                }
                box (p, x, y, hx_, hy_, z0, z1, baseC, chest ? c3 (0.75f, 0.58f, 0.22f) : C3 {});
                if (! chest)
                {
                    const P2 h0 = scr (x + hx_, y, (z0 + z1) * 0.5f + 0.05f), h1 = scr (x + hx_ + 0.22f, y, z1 - 0.02f);
                    capsule (p, h0, 3.0f, h1, 0.8f, baseC * 1.2f);
                    if (std::fmod (time, 2.3) < 0.15) glow (fr, c.x, c.y - 15.0f, 6.0f, 4.0f, c3 (1.0f, 0.7f, 0.3f), x + y + 0.5f);
                }
                else glow (fr, c.x, c.y - 14.0f, 4.0f, 2.0f, c3 (1.0f, 0.8f, 0.3f) * (0.3f + 0.2f * std::sin ((float) time * 2.0f)), x + y + 0.5f);
            }
            campRect[i][0] = c.x - 22.0f; campRect[i][1] = c.y - 46.0f; campRect[i][2] = 44.0f; campRect[i][3] = 54.0f;
        }

        // a box seen from the front corner: its top and two near faces
        void box (const Pen& p, float x, float y, float hx_, float hy_, float z0, float z1, C3 col, C3 trim)
        {
            auto S = [&] (float dx, float dy, float z) { return scr (x + dx, y + dy, z); };
            const P2 right[4] = { S (hx_, -hy_, z0), S (hx_, hy_, z0), S (hx_, hy_, z1), S (hx_, -hy_, z1) };
            const P2 left[4] = { S (-hx_, hy_, z0), S (hx_, hy_, z0), S (hx_, hy_, z1), S (-hx_, hy_, z1) };
            const P2 top[4] = { S (-hx_, -hy_, z1), S (hx_, -hy_, z1), S (hx_, hy_, z1), S (-hx_, hy_, z1) };
            auto face = [&] (const P2* q, float k) { polyF (p, q, 4, [&] (float px, float py, C3& c, float& a) { c = col * (k * (0.9f + 0.1f * std::sin (px * 0.9f + py * 0.3f))); a = 1.0f; return true; }); };
            face (left, 0.75f); face (right, 0.5f); face (top, 1.1f);
            if (trim.r > 0.0f)
            {
                capsule (p, left[2], 0.8f, left[3], 0.8f, trim);
                capsule (p, right[2], 0.8f, right[3], 0.8f, trim);
                capsule (p, left[1], 0.8f, left[2], 0.8f, trim);
                const P2 lk = S (0.0f, hy_, (z0 + z1) * 0.55f);
                blob (p, lk.x, lk.y, 1.8f, 2.2f, trim);
            }
        }

        //======================================================================
        void drawParticles (const Game& g)
        {
            for (auto& pt : g.parts)
            {
                const P2 c = scr (pt.x, pt.y, pt.z);
                const float life = clamp01 (1.0f - pt.t / pt.life);
                const float dep = pt.x + pt.y;
                switch (pt.kind)
                {
                    case Game::ember:
                    {
                        const float fl = 0.6f + 0.4f * std::sin ((float) time * 20.0f + pt.x * 50.0f);
                        glow (fr, c.x, c.y, 1.6f * pt.size, 1.6f * pt.size, hex (pt.c) * (1.1f * life * fl), dep);
                        break;
                    }
                    case Game::spark:
                    {
                        const P2 b = scr (pt.x - pt.vx * 0.03f, pt.y - pt.vy * 0.03f, pt.z - pt.vz * 0.03f);
                        glowLine (fr, b.x, b.y, c.x, c.y, 0.9f, 1.1f, hex (pt.c) * (1.4f * life), dep);
                        break;
                    }
                    case Game::smoke:
                    {
                        Pen p = penAt (fr, pt.x, pt.y);
                        p.n = nBody;
                        blobF (p, c.x, c.y, pt.size * 5.0f, pt.size * 4.0f, [&] (float nx, float ny, C3& col, float& a)
                        {
                            col = hex (pt.c); a = 0.28f * life * std::min (1.0f, pt.t * 4.0f) * (1.0f - (nx * nx + ny * ny)); return true;
                        });
                        break;
                    }
                    case Game::blood: case Game::bone:
                    {
                        Pen p = penAt (fr, pt.x, pt.y);
                        blob (p, c.x, c.y, 0.9f * pt.size + 0.4f, 0.9f * pt.size + 0.3f, hex (pt.c) * (pt.kind == Game::blood ? 1.0f : 0.9f), 0.5f, std::min (1.0f, life * 3.0f));
                        break;
                    }
                    default:
                        glow (fr, c.x, c.y, 2.0f * pt.size, 2.0f * pt.size, hex (pt.c) * (1.2f * life), dep + 0.3f);
                        break;
                }
            }
        }

        void drawFire (const Game& g)
        {
            const float t = (float) time;
            for (int k = 0; k < 6; ++k)
            {
                const auto& tc = kTorches[k];
                const float wx = tc.wall == 0 ? 0.16f : tc.u, wy = tc.wall == 0 ? tc.u : 0.16f;
                const P2 c = scr (wx, wy, kTorchZ + 0.02f);
                flame (fr, c.x, c.y, 5.0f, t, (uint32_t) k * 31u + 5u, wx + wy);
            }
            for (int k = 0; k < 5; ++k)
            {
                float x, y; candlePos (k, x, y);
                const P2 c = scr (x, y, 0.23f);
                flame (fr, c.x, c.y, 1.8f, t * 1.3f, (uint32_t) k * 17u + 3u, x + y, 1.0f);
            }
            for (auto& pt : g.patches)
            {
                const P2 c = scr (pt.x, pt.y, 0.0f);
                const float k = clamp01 (std::min (pt.t * 5.0f, (pt.life - pt.t) * 1.5f));
                flame (fr, c.x, c.y, 6.5f * pt.size * (0.6f + 0.4f * k), t, pt.seed, pt.x + pt.y, k);
                flame (fr, c.x + 6.0f * pt.size, c.y + 1.0f, 4.0f * pt.size * k, t * 1.1f, pt.seed + 9u, pt.x + pt.y + 0.1f, k * 0.8f);
            }
            for (auto& b : g.bolts)
            {
                const P2 c = scr (b.x, b.y, b.z), tail = scr (b.x - b.vx * 0.07f, b.y - b.vy * 0.07f, b.z - b.vz * 0.07f);
                const float dep = b.x + b.y;
                glowLine (fr, tail.x, tail.y, c.x, c.y, 2.0f, 5.0f, c3 (1.0f, 0.35f, 0.06f) * 0.9f, dep);
                glow (fr, c.x, c.y, 9.0f, 9.0f, c3 (1.0f, 0.4f, 0.08f) * 0.45f, dep);
                glow (fr, c.x, c.y, 3.6f, 3.6f, c3 (1.0f, 0.9f, 0.6f) * 2.2f, dep);
                addLight (b.x, b.y, b.z, c3 (1.0f, 0.5f, 0.15f) * 1.1f, 2.8f);
            }
            if (g.novaT >= 0.0f)
            {
                const float k = clamp01 (1.0f - g.novaT / 0.7f), r = 0.35f + g.novaT * 3.4f;
                for (int i = 0; i < 30; ++i)
                {
                    const float a = (float) i * 0.2094f;
                    const float x = g.novaX + std::cos (a) * r, y = g.novaY + std::sin (a) * r;
                    const P2 c = scr (x, y, 0.1f);
                    flame (fr, c.x, c.y, 4.0f * k + 1.0f, t * 1.5f, (uint32_t) i * 13u, x + y, k);
                }
                addLight (g.novaX, g.novaY, 0.8f, c3 (1.0f, 0.5f, 0.15f) * (2.4f * k), 4.5f);
            }
            for (auto& f : g.flashes)
            {
                const float k = clamp01 (1.0f - f.t / f.life);
                addLight (f.x, f.y, f.z, hex (f.c) * (f.power * k), 2.0f + f.power * 0.6f);
                const P2 c = scr (f.x, f.y, f.z);
                glow (fr, c.x, c.y, 6.0f + 4.0f * f.power, 6.0f + 4.0f * f.power, hex (f.c) * (0.5f * k), f.x + f.y);
            }
            if (g.camping)
            {
                const P2 c = scr (g.campX, g.campY, 0.05f);
                flame (fr, c.x, c.y, 11.0f, t, 777u, g.campX + g.campY, 1.2f);
                flame (fr, c.x + 5.0f, c.y + 1.0f, 7.0f, t * 1.2f, 778u, g.campX + g.campY, 1.0f);
                addLight (g.campX, g.campY, 0.6f, c3 (1.0f, 0.55f, 0.2f) * (1.8f * flick (3.0f, 1.2f)), 6.0f);
            }
        }

        //======================================================================
        void lighting()
        {
            const C3 amb = c3 (0.018f, 0.02f, 0.028f);
            for (size_t i = 0; i < (size_t) (CW * CH); ++i) { fr.lit[i * 3] = amb.r; fr.lit[i * 3 + 1] = amb.g; fr.lit[i * 3 + 2] = amb.b; }
            for (auto& L : lights)
            {
                const P2 c = scr (L.x, L.y, L.z);
                const int x0 = std::max (0, (int) (c.x - L.R * HX * 1.42f)), x1 = std::min (CW - 1, (int) (c.x + L.R * HX * 1.42f));
                const int y0 = std::max (0, (int) (c.y - L.R * HY * 1.42f - std::max (0.0f, WALLH - L.z) * ZH)), y1 = std::min (CH - 1, (int) (c.y + L.R * HY * 1.42f + L.z * ZH + 4.0f));
                const float R2 = L.R * L.R;
                for (int y = y0; y <= y1; ++y)
                    for (int x = x0; x <= x1; ++x)
                    {
                        const size_t i = (size_t) (y * CW + x);
                        const uint8_t n = fr.nrm[i];
                        if (n == nVoid) continue;
                        const float z = fr.z[i];
                        float wx, wy;
                        floorSolve ((float) x + fr.ox + 0.5f, (float) y + fr.oy + 0.5f + z * ZH, wx, wy);
                        const float dx = L.x - wx, dy = L.y - wy, dz = L.z - z, d2 = dx * dx + dy * dy + dz * dz;
                        if (d2 >= R2) continue;
                        const float q = 1.0f - d2 / R2;
                        float att = q * q;
                        if (n == nWallX || n == nWallY)
                        {
                            const float d = std::sqrt (std::max (1.0e-4f, d2));
                            att *= clamp01 ((n == nWallX ? dx : dy) / d * 0.9f + 0.18f);
                        }
                        fr.lit[i * 3] += L.c.r * att; fr.lit[i * 3 + 1] += L.c.g * att; fr.lit[i * 3 + 2] += L.c.b * att;
                    }
            }
        }

        void compose (const Game& g)
        {
            // light the colours
            for (size_t i = 0; i < (size_t) (CW * CH); ++i)
            {
                const float s = fr.self[i] * 1.8f;
                for (int k = 0; k < 3; ++k)
                    rgbBuf[i * 3 + (size_t) k] = fr.col[i * 3 + (size_t) k] * (fr.lit[i * 3 + (size_t) k] + s) + fr.emi[i * 3 + (size_t) k];
            }
            // smoke hanging in the air, lit by whatever is near it (quarter size)
            constexpr int Q = 4, QW = CW / Q, QH = CH / Q;
            static thread_local std::vector<float> fogC, bloomA, bloomB;
            fogC.assign ((size_t) (QW * QH * 4), 0.0f);
            bloomA.assign ((size_t) (QW * QH * 3), 0.0f);
            const float t = (float) time;
            for (int y = 0; y < QH; ++y)
                for (int x = 0; x < QW; ++x)
                {
                    const int px = x * Q + Q / 2, py = y * Q + Q / 2;
                    const size_t i = (size_t) (py * CW + px), q = (size_t) (y * QW + x);
                    const float X = (float) px + fr.ox, Y = (float) py + fr.oy;
                    const float n = fbm (X * 0.007f + t * 0.045f, Y * 0.014f - t * 0.02f, 4242u, 3) * 0.65f + fbm (X * 0.016f - t * 0.06f, Y * 0.03f, 999u, 2) * 0.35f;
                    float dens = smooth (0.38f, 0.8f, n) * 0.7f + 0.12f;
                    if (fr.nrm[i] == nVoid) dens *= 0.4f;
                    for (int k = 0; k < 3; ++k) fogC[q * 4 + (size_t) k] = std::max (0.0f, fr.lit[i * 3 + (size_t) k] - 0.02f) * 0.34f * dens;
                    fogC[q * 4 + 3] = dens;
                    // and the glow around light (from the bright, emitting pixels)
                    for (int yy = 0; yy < Q; ++yy)
                        for (int xx = 0; xx < Q; ++xx)
                        {
                            const size_t j = (size_t) ((y * Q + yy) * CW + x * Q + xx);
                            for (int k = 0; k < 3; ++k) bloomA[q * 3 + (size_t) k] += fr.emi[j * 3 + (size_t) k] * (1.0f / (float) (Q * Q));
                        }
                }
            // blur the glow (two box passes each way)
            bloomB.assign (bloomA.size(), 0.0f);
            for (int pass = 0; pass < 2; ++pass)
            {
                for (int y = 0; y < QH; ++y)
                    for (int x = 0; x < QW; ++x)
                        for (int k = 0; k < 3; ++k)
                        {
                            float s = 0; int n = 0;
                            for (int d = -2; d <= 2; ++d) { const int xx = x + d; if (xx >= 0 && xx < QW) { s += bloomA[(size_t) ((y * QW + xx) * 3 + k)]; ++n; } }
                            bloomB[(size_t) ((y * QW + x) * 3 + k)] = s / (float) n;
                        }
                for (int y = 0; y < QH; ++y)
                    for (int x = 0; x < QW; ++x)
                        for (int k = 0; k < 3; ++k)
                        {
                            float s = 0; int n = 0;
                            for (int d = -2; d <= 2; ++d) { const int yy = y + d; if (yy >= 0 && yy < QH) { s += bloomB[(size_t) ((yy * QW + x) * 3 + k)]; ++n; } }
                            bloomA[(size_t) ((y * QW + x) * 3 + k)] = s / (float) n;
                        }
            }
            // fog and glow as one quarter-size layer: what to add, and how much to dim what's behind
            static thread_local std::vector<float> qa;
            qa.assign ((size_t) (QW * QH * 4), 0.0f);
            for (size_t q = 0; q < (size_t) (QW * QH); ++q)
            {
                const float dens = fogC[q * 4 + 3];
                for (int k = 0; k < 3; ++k) qa[q * 4 + (size_t) k] = fogC[q * 4 + (size_t) k] + bloomA[q * 3 + (size_t) k] * 1.6f + (k == 2 ? 0.017f : 0.0125f) * dens;
                qa[q * 4 + 3] = 1.0f - dens * 0.22f;
            }
            static const std::vector<float> vig = []
            {
                std::vector<float> v ((size_t) (CW * CH * 2));
                for (int y = 0; y < CH; ++y)
                    for (int x = 0; x < CW; ++x)
                    {
                        const float vx = ((float) x / (float) CW - 0.5f) * 2.0f, vy = ((float) y / (float) CH - 0.5f) * 2.0f;
                        const float vr = vx * vx * 0.8f + vy * vy;
                        v[(size_t) (y * CW + x) * 2] = 1.0f - 0.5f * smooth (0.25f, 1.9f, vr);
                        v[(size_t) (y * CW + x) * 2 + 1] = smooth (0.5f, 1.8f, vr);
                    }
                return v;
            }();
            const float lowHp = g.hp < g.maxHp() * 0.3f && g.dyingT <= 0.0f ? (0.5f + 0.5f * std::sin (t * 5.0f)) * 0.5f : 0.0f;
            const float hurt = g.hurtT / 0.25f * 0.35f;
            const float dead = (g.dyingT > 0.0f ? clamp01 ((2.0f - g.dyingT) / 1.5f) : 0.0f) + (g.diedT > 0.0f ? clamp01 (g.diedT / 1.0f) : 0.0f);
            for (int y = 0; y < CH; ++y)
            {
                const float fy = std::max (0.0f, std::min ((float) QH - 1.001f, ((float) y + 0.5f) / (float) Q - 0.5f));
                const int y0 = (int) fy;
                const float ty = fy - (float) y0;
                for (int x = 0; x < CW; ++x)
                {
                    const size_t i = (size_t) (y * CW + x);
                    const float fx = std::max (0.0f, std::min ((float) QW - 1.001f, ((float) x + 0.5f) / (float) Q - 0.5f));
                    const int x0 = (int) fx;
                    const float tx = fx - (float) x0;
                    const float* a = &qa[(size_t) (y0 * QW + x0) * 4];
                    const float* b = a + 4;
                    const float* cq = a + QW * 4;
                    const float* d = cq + 4;
                    float L[4];
                    for (int k = 0; k < 4; ++k)
                    {
                        const float top = a[k] + (b[k] - a[k]) * tx, bot = cq[k] + (d[k] - cq[k]) * tx;
                        L[k] = top + (bot - top) * ty;
                    }
                    C3 c { rgbBuf[i * 3] * L[3] + L[0], rgbBuf[i * 3 + 1] * L[3] + L[1], rgbBuf[i * 3 + 2] * L[3] + L[2] };
                    // tone: soft shoulder, a touch of contrast; then the dark at the edges
                    c = C3 { tone (c.r), tone (c.g), tone (c.b) } * vig[i * 2];
                    if (lowHp + hurt > 0.0f) c = mix (c, c3 (0.5f, 0.0f, 0.0f), clamp01 ((lowHp + hurt) * vig[i * 2 + 1]));
                    if (dead > 0.0f) { const float l = (c.r + c.g + c.b) / 3.0f; c = mix (c, c3 (l * 1.2f, l * 0.25f, l * 0.2f), clamp01 (dead) * 0.85f); }
                    rgbBuf[i * 3] = c.r; rgbBuf[i * 3 + 1] = c.g; rgbBuf[i * 3 + 2] = c.b;
                }
            }
            hud (g);
            for (size_t i = 0; i < (size_t) (CW * CH); ++i)
            {
                const auto q = [] (float v) { return (uint32_t) (clamp01 (v) * 255.0f + 0.5f); };
                out[i] = 0xff000000u | (q (rgbBuf[i * 3]) << 16) | (q (rgbBuf[i * 3 + 1]) << 8) | q (rgbBuf[i * 3 + 2]);
            }
        }

        static float tone (float v)
        {
            static const std::vector<float> lut = []
            {
                std::vector<float> t (4097);
                for (int i = 0; i <= 4096; ++i) t[(size_t) i] = std::pow (1.0f - std::exp (-((float) i / 512.0f) * 1.55f), 0.88f);
                return t;
            }();
            const int i = (int) (v * 512.0f);
            return lut[(size_t) (i < 0 ? 0 : (i > 4096 ? 4096 : i))];
        }

        // the life and fire orbs in the bottom corners
        void orb (float cx, float cy, float r, float fill, C3 liquid, float shine)
        {
            const float t = (float) time;
            for (int y = (int) (cy - r - 3.0f); y <= (int) (cy + r + 3.0f); ++y)
                for (int x = (int) (cx - r - 3.0f); x <= (int) (cx + r + 3.0f); ++x)
                {
                    if ((unsigned) x >= (unsigned) CW || (unsigned) y >= (unsigned) CH) continue;
                    const size_t i = (size_t) (y * CW + x);
                    const float dx = (float) x + 0.5f - cx, dy = (float) y + 0.5f - cy, d = std::sqrt (dx * dx + dy * dy);
                    C3 c { rgbBuf[i * 3], rgbBuf[i * 3 + 1], rgbBuf[i * 3 + 2] };
                    if (d < r + 2.5f && d >= r)
                    {
                        const float a = clamp01 (r + 2.5f - d) * clamp01 (d - r + 1.0f);
                        const C3 rim = c3 (0.5f, 0.38f, 0.2f) * (0.6f + 0.6f * clamp01 (-dy / r + 0.3f));
                        c = mix (c, rim, a);
                    }
                    else if (d < r)
                    {
                        const float a = clamp01 (r - d);
                        const float nx = dx / r, ny = dy / r;
                        const float level = cy + r - 2.0f * r * fill + std::sin (t * 2.5f + nx * 3.0f) * 1.0f;
                        C3 in = c3 (0.02f, 0.015f, 0.015f);
                        if ((float) y >= level)
                        {
                            const float sh = lambert (nx, ny);
                            in = liquid * (0.5f + 0.7f * sh) * (0.8f + 0.2f * std::sin (nx * 6.0f + t * 1.7f + ny * 4.0f));
                            if ((float) y < level + 1.5f) in = in * 1.4f;
                        }
                        in = in + c3 (1.0f, 1.0f, 1.0f) * (0.35f * clamp01 (1.0f - std::hypot (nx + 0.35f, ny + 0.45f) / 0.3f));
                        in = in + liquid * (shine * 0.3f * (1.0f - d / r));
                        c = mix (c, in, a);
                    }
                    rgbBuf[i * 3] = c.r; rgbBuf[i * 3 + 1] = c.g; rgbBuf[i * 3 + 2] = c.b;
                }
        }
        void hud (const Game& g)
        {
            orb (24.0f, (float) CH - 24.0f, 17.0f, clamp01 (g.hp / (float) g.maxHp()), c3 (0.75f, 0.06f, 0.05f), 0.0f);
            const float ready = clamp01 (1.0f - g.novaCd / 5.0f);
            orb ((float) CW - 24.0f, (float) CH - 24.0f, 17.0f, ready, c3 (1.0f, 0.45f, 0.08f), ready >= 1.0f ? 0.5f + 0.5f * std::sin ((float) time * 4.0f) : 0.0f);
        }

        //======================================================================
        void makeLabels (const Game& g)
        {
            labels.clear();
            for (auto& tx : g.texts)
            {
                const P2 c = scr (tx.x, tx.y, tx.z);
                labels.push_back ({ lbText, c.x, c.y, clamp01 (tx.t * 3.0f), tx.s, tx.c, 0, {} });
            }
            if (! g.camping)
            {
                for (auto& d : g.drops)
                    if (d.kind == 2)
                    {
                        const P2 c = scr (d.x, d.y, 0.0f);
                        labels.push_back ({ lbItem, c.x, c.y - 14.0f, 1.0f, {}, rarityRgb (d.gear.rarity), 0, d.gear });
                    }
                for (auto& e : g.enemies)
                {
                    if (e.dead >= 0.0f) continue;
                    const bool show = e.kind == Game::boss || e.elite || e.id == g.target;
                    if (! show) continue;
                    const P2 c = scr (e.x, e.y, e.kind == Game::boss ? 3.3f : (e.kind == Game::demon ? 1.75f : 1.8f));
                    labels.push_back ({ lbPlate, c.x, c.y, 1.0f, enemyName (e), e.kind == Game::boss ? 0xffff6a4au : (e.elite ? 0xffe8c060u : 0xffd8ccc0u), clamp01 (e.hp / e.maxHp), {} });
                }
            }
            else
            {
                static const char* const names[3] = { "POTION", "GAMBLE", "UPGRADE" };
                const int prices[3] = { g.potionPrice(), g.gamblePrice(), -1 };
                for (int i = 0; i < 3; ++i)
                {
                    std::string s = names[i];
                    s += prices[i] >= 0 ? "  " + std::to_string (prices[i]) + "G" : std::string ("  PICK");
                    labels.push_back ({ lbStall, campRect[i][0] + campRect[i][2] * 0.5f, campRect[i][1] + campRect[i][3] + 6.0f, 1.0f, s,
                                        prices[i] < 0 || g.gold >= prices[i] ? 0xffe8b84au : 0xff8a6a5au, 0, {} });
                }
                labels.push_back ({ lbHint, CW * 0.5f, 12.0f, 1.0f, "CLICK A STALL - THE FIRE HEALS YOU", 0xffd8c8b0u, 0, {} });
            }
            if (g.bannerT > 0.0f) labels.push_back ({ lbBanner, CW * 0.5f, 40.0f, clamp01 (g.bannerT * 2.0f), g.banner, g.bannerC, 0, {} });
            if (g.dyingT > 0.0f || g.diedT > 0.0f)
            {
                const float a = g.dyingT > 0.0f ? clamp01 ((2.0f - g.dyingT) * 1.5f) : clamp01 (g.diedT / 0.6f);
                labels.push_back ({ lbDeath, CW * 0.5f, CH * 0.42f, a, "YOU DIED", 0xffd83a2au, 0, {} });
            }
        }
        static std::string enemyName (const Game::Enemy& e)
        {
            if (e.kind == Game::boss) return "The Pit Lord";
            if (! e.elite) return e.kind == Game::skeleton ? "Risen Dead" : "Hollow Fiend";
            static const char* const first[8] = { "Gravecaller", "Bonegnaw", "Ashmaw", "Rotfang", "Hollowborn", "Cinderclaw", "Gloomhide", "Marrowthief" };
            static const char* const last[4] = { "the Unburied", "the Ravenous", "the Sallow", "the Hungering" };
            return std::string (first[(e.id * 7) % 8]) + " " + last[(e.id * 3) % 4];
        }
    };
}
}
