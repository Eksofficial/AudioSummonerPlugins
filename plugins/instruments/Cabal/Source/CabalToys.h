#pragma once
// Cabal: the engine toys, drawn live in the ink-line style of docs/cabal/onescreen/toys.py. Plain C++, no JUCE: a small software renderer
// draws into premultiplied 0xAARRGGBB pixels with a transparent background. Cheap enough for eight tiles at 30 frames a second.
//
// How it draws: every frame, at twice the asked size, triangles go straight into a colour, depth and "surface id" buffer with flat cel
// bands; ink lines are put wherever the id or the depth jumps (silhouettes, contacts, sharp creases); thin things (strings, sound waves,
// page lines, wires) are then stroked on top with a depth test; a 2x2 average gives the picture. Scratch memory is thread_local and only
// grows. World as in the Blender script: x right, y away from the viewer, z up; an orthographic camera looks down 26 degrees.
#include "CabalParams.h"      // enum Fx, and the engines
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace cnc::toys
{
    struct Live
    {
        double time = 0;             // seconds of the window's clock: idle movement loops on it
        float level = 0;             // 0..1, how loud the layer is now
        float hitAge = 1.0e9f;       // seconds since the layer was last struck
        float dial[6] {};            // the layer's first six dials, 0..1
        int option = 0;              // the layer's option 1 (Strings: bowed; Breath: kind; Legion: model)
    };
    // what dragging the large toy moves: the dial (0..5, -1 none) for sideways and for up and down, and the words under it
    struct Grab { const char* hint; int dialX, dialY; };

    void draw (int engine, const Live&, std::uint32_t accent, std::uint32_t* pixels, int w, int h);      // engine eRelic..eLegion; anything else: the empty dais
    Grab grab (int engine);
    // the ten effect toys (docs/cabal/onescreen/fx.py), fx = xDrive..xReverb in CabalParams.h; Live's dials are the effect's first six, its option the effect's type
    void drawFx (int fx, const Live&, std::uint32_t accent, std::uint32_t* pixels, int w, int h);
    Grab grabFx (int fx);

    namespace detail
    {
        constexpr float kPi = 3.14159265358979f, kTau = 2 * kPi, kDeg = kPi / 180;
        constexpr float kSinEl = 0.43837115f, kCosEl = 0.89879405f;           // the camera looks down 26 degrees

        struct V3 { float x, y, z; };
        inline V3 operator+ (V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
        inline V3 operator- (V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
        inline V3 operator* (V3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
        inline float dot (V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
        inline V3 cross (V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
        inline V3 unit (V3 a) { const float l = std::sqrt (dot (a, a)); return l > 1.0e-12f ? a * (1 / l) : V3 { 0, 0, 1 }; }
        inline V3 lerp (V3 a, V3 b, float t) { return a + (b - a) * t; }

        struct M3 { V3 a { 1, 0, 0 }, b { 0, 1, 0 }, c { 0, 0, 1 }; };       // rows
        inline V3 operator* (const M3& m, V3 v) { return { dot (m.a, v), dot (m.b, v), dot (m.c, v) }; }
        inline M3 operator* (const M3& m, const M3& n)
        {
            const V3 x { n.a.x, n.b.x, n.c.x }, y { n.a.y, n.b.y, n.c.y }, z { n.a.z, n.b.z, n.c.z };
            return { { dot (m.a, x), dot (m.a, y), dot (m.a, z) }, { dot (m.b, x), dot (m.b, y), dot (m.b, z) }, { dot (m.c, x), dot (m.c, y), dot (m.c, z) } };
        }
        inline M3 RX (float t) { const float c = std::cos (t), s = std::sin (t); return { { 1, 0, 0 }, { 0, c, -s }, { 0, s, c } }; }
        inline M3 RY (float t) { const float c = std::cos (t), s = std::sin (t); return { { c, 0, s }, { 0, 1, 0 }, { -s, 0, c } }; }
        inline M3 RZ (float t) { const float c = std::cos (t), s = std::sin (t); return { { c, -s, 0 }, { s, c, 0 }, { 0, 0, 1 } }; }

        inline float clampf (float x, float a = 0, float b = 1) { return x > a ? x < b ? x : b : a; }      // (a NaN gives a)
        inline float sm (float x) { x = clampf (x); return x * x * (3 - 2 * x); }
        inline float seg (float u, float a, float b) { return sm ((u - a) / (b - a)); }
        inline float mix (float a, float b, float t) { return a + (b - a) * t; }

        inline int upInt (float x) { const int i = (int) x; return i + (x > (float) i); }        // ceil and floor, without the library call
        inline int downInt (float x) { const int i = (int) x; return i - (x < (float) i); }

        struct Mat { std::uint32_t band[5]; };

        inline float toLin (int q) { const float c = q / 255.0f; return c <= 0.04045f ? c / 12.92f : std::pow ((c + 0.055f) / 1.055f, 2.4f); }
        inline int toSrgb (float l) { l = clampf (l); const float s = l <= 0.0031308f ? l * 12.92f : 1.055f * std::pow (l, 1 / 2.4f) - 0.055f; return (int) (s * 255 + 0.5f); }
        inline Mat cel (std::uint32_t c)                     // the five cel bands of the Blender ramp, multiplied in linear light
        {
            static const float ramp[5][3] = { { 0.30f, 0.28f, 0.36f }, { 0.50f, 0.47f, 0.56f }, { 0.74f, 0.72f, 0.78f }, { 1, 1, 1 }, { 1.16f, 1.15f, 1.12f } };
            const float r = toLin ((c >> 16) & 255), g = toLin ((c >> 8) & 255), b = toLin (c & 255);
            Mat m;
            for (int i = 0; i < 5; ++i) m.band[i] = 0xff000000u | (std::uint32_t) (toSrgb (r * ramp[i][0]) << 16 | toSrgb (g * ramp[i][1]) << 8 | toSrgb (b * ramp[i][2]));
            return m;
        }
        inline Mat flatMat (std::uint32_t c) { const std::uint32_t v = 0xff000000u | (c & 0xffffff); return { { v, v, v, v, v } }; }

        struct Body
        {
            // the drum machines' palette (Deadfall, Caltrop, art/machine.py): violet stone, warm wood, gold, and the paint colours
            Mat base = cel (0x4a4363), base2 = cel (0x6a6286), iron = cel (0x545a70), dark = cel (0x383b4e), wood = cel (0x9c623e), wood2 = cel (0x845033),
                brass = cel (0xe2b862), bone = cel (0xf0e4c8), leather = cel (0x8a3446), steel = cel (0xcfd4e6), wax = cel (0x6c3e34), white = flatMat (0xfff6e8),
                woad = cel (0x4f8fd0), madder = cel (0xb83f52), verd = cel (0x4fb8a0), ember = cel (0xff7a3c);
        };
        inline const Body& body() { static const Body b; return b; }

        constexpr std::uint32_t kInk = 0xff0e0b16u, kNoInk = 0x80000000u;
        constexpr float kFar = 1.0e9f;
        struct P2 { float x, y, z; };
        struct Ring { float rx, ry, h; };                    // one circle (or ellipse) of a lathed profile
        inline Ring rn (float r, float h) { return { r, r, h }; }

        struct Canvas
        {
            int W = 0, H = 0;                                // the supersampled size
            float S = 1, ox = 0, oy = 0;                     // supersampled pixels per unit; where (x 0, up 0) falls
            std::uint32_t obj = 1, stamp = 0x40000000u;
            int x0 = 0, x1 = 0, y0 = 0, y1 = 0;              // the box of what has been drawn
            std::uint32_t* col = nullptr; std::uint32_t* id = nullptr; float* z = nullptr;
            std::vector<std::uint32_t> colV, idV; std::vector<float> zV;
            struct Inked { int i; float z; };
            std::vector<Inked> inked;
            std::vector<std::uint8_t> flag;
            std::vector<V3> pts, fn; std::vector<P2> scr;    // scratch for one primitive

            void begin (int w, int h)
            {
                for (int y = y0; y < y1; ++y)                // the buffers are clean but for the box the last picture drew in
                {
                    const size_t a = (size_t) y * (size_t) W + (size_t) x0, n = (size_t) (x1 - x0);
                    std::fill (col + a, col + a + n, 0u); std::fill (id + a, id + a + n, 0u); std::fill (z + a, z + a + n, kFar);
                }
                W = w * 2; H = h * 2;
                S = std::min (W / 4.3f, H / 4.05f); ox = W * 0.5f; oy = H * 0.5f + 0.83f * S;
                const size_t n = (size_t) W * (size_t) H;
                if (colV.size() < n) { colV.resize (n, 0u); idV.resize (n, 0u); zV.resize (n, kFar); }
                col = colV.data(); id = idV.data(); z = zV.data();
                x0 = W; y0 = H; x1 = 0; y1 = 0; obj = 1; stamp = 0x40000000u;
            }
            P2 proj (V3 p) const { return { ox + p.x * S, oy - (p.y * kSinEl + p.z * kCosEl) * S, p.y * kCosEl - p.z * kSinEl }; }
            static float facing (V3 n) { return n.y * kCosEl - n.z * kSinEl > 0 ? -1.0f : 1.0f; }      // turn a normal towards the camera
            static float lit (V3 n) { return -0.4774f * n.x - 0.3856f * n.y + 0.7896f * n.z; }
            static int band (float l) { return (l > 0.18f) + (l > 0.42f) + (l > 0.70f) + (l > 0.93f); }
            void grow (float ax, float ay, float bx, float by)
            {
                x0 = std::min (x0, std::max (0, downInt (ax))); y0 = std::min (y0, std::max (0, downInt (ay)));
                x1 = std::max (x1, std::min (W, upInt (bx) + 1)); y1 = std::max (y1, std::min (H, upInt (by) + 1));
            }

            // one triangle; smooth: the light of each corner is interpolated and banded per pixel
            void tri (const P2& a, const P2& b, const P2& c, float la, float lb, float lc, const Mat& m, std::uint32_t sid, bool smooth)
            {
                const float area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
                if (! (std::fabs (area) > 1.0e-6f)) return;
                const float top = std::min (a.y, std::min (b.y, c.y)), bottom = std::max (a.y, std::max (b.y, c.y));
                const float left = std::min (a.x, std::min (b.x, c.x)), right = std::max (a.x, std::max (b.x, c.x));
                if (upInt (top - 0.5f) >= upInt (bottom - 0.5f) || upInt (left - 0.5f) >= upInt (right - 0.5f)) return;
                const float inv = 1 / area;
                const float zx = ((b.z - a.z) * (c.y - a.y) - (c.z - a.z) * (b.y - a.y)) * inv, zy = ((c.z - a.z) * (b.x - a.x) - (b.z - a.z) * (c.x - a.x)) * inv;
                float lx = 0, ly = 0;
                if (smooth) { lx = ((lb - la) * (c.y - a.y) - (lc - la) * (b.y - a.y)) * inv; ly = ((lc - la) * (b.x - a.x) - (lb - la) * (c.x - a.x)) * inv; }
                const P2* t = &a; const P2* mid = &b; const P2* bot = &c;
                if (mid->y < t->y) std::swap (t, mid);
                if (bot->y < t->y) std::swap (t, bot);
                if (bot->y < mid->y) std::swap (mid, bot);
                const int ya = std::max (0, upInt (t->y - 0.5f)), yb = std::min (H, upInt (bot->y - 0.5f));
                if (yb <= ya) return;
                const float longSlope = (bot->x - t->x) / (bot->y - t->y);
                const float topSlope = (mid->x - t->x) / std::max (1.0e-6f, mid->y - t->y), botSlope = (bot->x - mid->x) / std::max (1.0e-6f, bot->y - mid->y);
                const std::uint32_t flat = m.band[band (la)];
                for (int y = ya; y < yb; ++y)
                {
                    const float yc = y + 0.5f;
                    const float xl = t->x + (yc - t->y) * longSlope;
                    const float xs = yc < mid->y ? t->x + (yc - t->y) * topSlope : mid->x + (yc - mid->y) * botSlope;
                    const int xa = std::max (0, upInt (std::min (xl, xs) - 0.5f)), xb = std::min (W, upInt (std::max (xl, xs) - 0.5f));
                    if (xb <= xa) continue;
                    const int row = y * W;
                    float zz = a.z + zx * (xa + 0.5f - a.x) + zy * (yc - a.y);
                    if (! smooth)
                        for (int x = xa; x < xb; ++x, zz += zx) { if (zz < z[row + x]) { z[row + x] = zz; col[row + x] = flat; id[row + x] = sid; } }
                    else
                    {
                        float l = la + lx * (xa + 0.5f - a.x) + ly * (yc - a.y);
                        for (int x = xa; x < xb; ++x, zz += zx, l += lx) { if (zz < z[row + x]) { z[row + x] = zz; col[row + x] = m.band[band (l)]; id[row + x] = sid; } }
                    }
                }
            }
            // a flat convex face with its own outline group
            void face (const V3* v, int n, const Mat& m, std::uint32_t sid, float outward = 0)      // outward (+-1): of a closed solid
            {
                V3 nn { 0, 0, 0 };
                for (int i = 0; i < n; ++i) { const V3 p = v[i], q = v[(i + 1) % n]; nn = nn + V3 { (p.y - q.y) * (p.z + q.z), (p.z - q.z) * (p.x + q.x), (p.x - q.x) * (p.y + q.y) }; }
                if (outward != 0 && facing (nn) * outward < 0) return;
                nn = unit (nn);
                const float l = lit (nn) * facing (nn);
                const P2 a = proj (v[0]);
                P2 b = proj (v[1]);
                grow (std::min (a.x, b.x), std::min (a.y, b.y), std::max (a.x, b.x), std::max (a.y, b.y));
                for (int i = 2; i < n; ++i) { const P2 c = proj (v[i]); tri (a, b, c, l, l, l, m, sid, false); grow (c.x, c.y, c.x, c.y); b = c; }
            }

            // a grid of rows x cols points (pts), the columns going round. crease: cos of the angle above which normals are averaged
            void grid (int rows, int cols, bool closedRows, bool smooth, bool facetInk, bool capEnds, const Mat& m, bool noInk, float outward = 0)
            {
                const int bands = closedRows ? rows : rows - 1;
                if (bands < 1 || cols < 3) return;
                const std::uint32_t o = (obj++ << 12) | (noInk ? kNoInk : 0u);
                fn.resize ((size_t) (bands * cols)); scr.resize ((size_t) (rows * cols));
                float ax = kFar, ay = kFar, bx = -kFar, by = -kFar;
                for (int i = 0; i < rows * cols; ++i) { const P2 p = scr[(size_t) i] = proj (pts[(size_t) i]); ax = std::min (ax, p.x); ay = std::min (ay, p.y); bx = std::max (bx, p.x); by = std::max (by, p.y); }
                grow (ax, ay, bx, by);
                for (int j = 0; j < bands; ++j)
                    for (int i = 0; i < cols; ++i)
                    {
                        const int j1 = (j + 1) % rows, i1 = (i + 1) % cols;
                        fn[(size_t) (j * cols + i)] = unit (cross (pts[(size_t) (j1 * cols + i1)] - pts[(size_t) (j * cols + i)], pts[(size_t) (j1 * cols + i)] - pts[(size_t) (j * cols + i1)]));
                    }
                const float crease = smooth ? (facetInk ? 0.848f : 0.25f) : 2.0f;
                std::uint32_t group = 0;
                for (int j = 0; j < bands; ++j)
                {
                    if (j > 0 && facetInk && dot (fn[(size_t) (j * cols)], fn[(size_t) ((j - 1) * cols)]) < 0.85f) group += 64;
                    bool facets = false;
                    if (facetInk && dot (fn[(size_t) (j * cols)], fn[(size_t) (j * cols + 1)]) < 0.89f)
                    {
                        const P2 p = scr[(size_t) (j * cols)], q = scr[(size_t) (j * cols + cols / 2)];       // wide enough on screen to take lines
                        facets = std::fabs (p.x - q.x) + std::fabs (p.y - q.y) > cols * 3.2f;
                    }
                    for (int i = 0; i < cols; ++i)
                    {
                        const int j1 = (j + 1) % rows, i1 = (i + 1) % cols;
                        const int vi[4] = { j * cols + i, j * cols + i1, j1 * cols + i1, j1 * cols + i };
                        const V3 f = fn[(size_t) (j * cols + i)];
                        const float side = facing (f);
                        if (outward != 0 && side * outward < 0) continue;
                        const std::uint32_t sid = o | (group + (facets ? (std::uint32_t) (i % 32) : 0u));
                        float l[4];
                        if (smooth)
                        {
                            const int cj[4] = { j, j, j + 1, j + 1 }, ci[4] = { i, i + 1, i + 1, i };
                            for (int k = 0; k < 4; ++k)
                            {
                                V3 sum { 0, 0, 0 };
                                for (int dj = -1; dj <= 0; ++dj)
                                {
                                    int qj = cj[k] + dj;
                                    if (closedRows) qj = (qj + bands) % bands; else if (qj < 0 || qj >= bands) continue;
                                    for (int di = -1; di <= 0; ++di)
                                    {
                                        const V3 g = fn[(size_t) (qj * cols + (ci[k] + di + cols) % cols)];
                                        if (dot (g, f) > crease) sum = sum + g;
                                    }
                                }
                                l[k] = lit (unit (sum)) * side;
                            }
                        }
                        else l[0] = l[1] = l[2] = l[3] = lit (f) * side;
                        tri (scr[(size_t) vi[0]], scr[(size_t) vi[1]], scr[(size_t) vi[2]], l[0], l[1], l[2], m, sid, smooth);
                        tri (scr[(size_t) vi[0]], scr[(size_t) vi[2]], scr[(size_t) vi[3]], l[0], l[2], l[3], m, sid, smooth);
                    }
                }
                if (capEnds && ! closedRows)
                    for (int e = 0; e < 2; ++e)
                    {
                        const int j = e ? rows - 1 : 0;
                        {
                            V3 rim[64];
                            const int n = std::min (cols, 64);
                            for (int i = 0; i < n; ++i) rim[i] = pts[(size_t) (j * cols + (e ? i : n - 1 - i))];     // both caps wound the same way out
                            face (rim, n, m, o | (std::uint32_t) (4000 + e), outward);
                        }
                    }
            }

            int lod (int n) const { return n <= 12 || S > 90 ? n : std::max (12, n * 3 / 5); }

            // prof turned about the upright axis of `at`, then tilted
            void lathe (const Ring* prof, int count, const Mat& m, int n, V3 at, const M3& tilt = {}, bool smooth = true, bool cap = true)
            {
                n = lod (n);
                pts.resize ((size_t) (count * n));
                for (int j = 0; j < count; ++j)
                    for (int i = 0; i < n; ++i)
                    {
                        const float a = kTau * (i + 0.5f) / n;
                        pts[(size_t) (j * n + i)] = at + tilt * V3 { prof[j].rx * std::cos (a), prof[j].ry * std::sin (a), prof[j].h };
                    }
                grid (count, n, false, smooth, true, cap, m, false, cap ? (prof[count - 1].h >= prof[0].h ? 1.0f : -1.0f) : 0.0f);
            }
            void lathe (std::initializer_list<Ring> prof, const Mat& m, int n, V3 at, const M3& tilt = {}, bool smooth = true, bool cap = true)
            {
                lathe (prof.begin(), (int) prof.size(), m, n, at, tilt, smooth, cap);
            }
            void tube (const V3* p, int K, float r, const Mat& m, int n = 10, bool closed = false)
            {
                if (S < 90) n = std::min (n, r * S < 3 ? 5 : 7);
                if (K < 2) return;
                pts.resize ((size_t) (K * n));
                for (int i = 0; i < K; ++i)
                {
                    const V3 d = unit (p[closed ? (i + 1) % K : std::min (K - 1, i + 1)] - p[closed ? (i + K - 1) % K : std::max (0, i - 1)]);
                    const V3 s = unit (cross (d, std::fabs (d.z) < 0.9f ? V3 { 0, 0, 1 } : V3 { 0, 1, 0 })), u = cross (s, d);
                    for (int q = 0; q < n; ++q) { const float a = kTau * q / n; pts[(size_t) (i * n + q)] = p[i] + s * (r * std::cos (a)) + u * (r * std::sin (a)); }
                }
                grid (K, n, closed, true, false, ! closed, m, false, -1.0f);
            }
            void tube (std::initializer_list<V3> p, float r, const Mat& m, int n = 10) { tube (p.begin(), (int) p.size(), r, m, n, false); }
            // a full circle of tube: radius about `c`, in the plane of R's first two axes
            void hoop (V3 c, const M3& R, float radius, float thick, const Mat& m, int n = 10)
            {
                const int K = S > 90 ? 64 : 36;
                V3 p[64];
                for (int i = 0; i < K; ++i) p[i] = c + R * V3 { radius * std::cos (kTau * i / K), radius * std::sin (kTau * i / K), 0 };
                tube (p, K, thick, m, n, true);
            }
            void box (V3 at, V3 size, const Mat& m, const M3& R = {}, bool noInk = false)
            {
                V3 v[8];
                int k = 0;
                for (int x = -1; x <= 1; x += 2) for (int y = -1; y <= 1; y += 2) for (int zz = -1; zz <= 1; zz += 2) v[k++] = at + R * V3 { x * size.x * 0.5f, y * size.y * 0.5f, zz * size.z * 0.5f };
                static const int f[6][4] = { { 0, 1, 3, 2 }, { 4, 6, 7, 5 }, { 0, 4, 5, 1 }, { 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 5, 7, 3 } };
                const std::uint32_t o = (obj++ << 12) | (noInk ? kNoInk : 0u);
                for (int i = 0; i < 6; ++i) { const V3 q[4] = { v[f[i][0]], v[f[i][1]], v[f[i][2]], v[f[i][3]] }; face (q, 4, m, o | (std::uint32_t) i, 1.0f); }
            }

            // an ellipsoid, smooth all over; as many sides as its size on screen needs, and never thinner than the finest pen
            void ball (V3 at, float rx, float ry, float rz, const Mat& m)
            {
                const float least = 1.1f / S;
                rx = std::max (rx, least); rz = std::max (rz, least);
                const float across = std::max (rx, rz) * S;
                const int n = across < 6 ? 6 : across < 16 ? 10 : across < 48 ? 16 : 24, K = n / 2;
                pts.resize ((size_t) ((K + 1) * n));
                for (int j = 0; j <= K; ++j)
                {
                    const float a = -kPi / 2 + kPi * j / K, wide = std::max (0.02f, std::cos (a));
                    for (int i = 0; i < n; ++i)
                    {
                        const float q = kTau * i / n;
                        pts[(size_t) (j * n + i)] = at + V3 { rx * wide * std::cos (q), ry * wide * std::sin (q), rz * std::sin (a) };
                    }
                }
                grid (K + 1, n, false, true, false, true, m, false, 1.0f);
            }

            // ink where the surface id or the depth jumps: on the farther side, so thin things keep their colour
            void ink()
            {
                const int width = std::max (1, std::min (3, (int) (0.0205f * S + 0.45f)));
                const float jump = std::max (0.11f, 5.0f / S);
                const int ax = std::max (0, x0 - 2), bx = std::min (W, x1 + 2), ay = std::max (0, y0 - 2), by = std::min (H, y1 + 2);
                inked.clear();
                if (bx - ax < 2 || by - ay < 2) return;
                flag.resize ((size_t) (bx - ax));
                auto put = [&] (int i, float front) { if (col[i] != kInk && z[i] >= front - 0.02f) { col[i] = kInk; inked.push_back ({ i, front }); } };
                for (int y = ay; y < by - 1; ++y)
                {
                    const std::uint32_t* a = id + (size_t) y * W + ax;
                    const float* za = z + (size_t) y * W + ax;
                    const int n = bx - ax - 1;
                    std::uint8_t* f = flag.data();
                    for (int k = 0; k < n; ++k)
                        f[k] = (std::uint8_t) ((int) (a[k] != a[k + 1]) | (int) (a[k] != a[k + W]) | (int) (std::fabs (za[k + 1] - za[k]) >= jump) | (int) (std::fabs (za[k + W] - za[k]) >= jump));
                    for (int k = 0; k < n; ++k)
                    {
                        if (k + 8 <= n) { std::uint64_t eight; std::memcpy (&eight, f + k, 8); if (eight == 0) { k += 7; continue; } }
                        if (! f[k]) continue;
                        const int x = ax + k, p = y * W + x;
                        for (int dir = 0; dir < 2; ++dir)
                        {
                            const int step = dir ? W : 1, q = p + step;
                            const float d = z[q] - z[p];
                            const bool deep = d >= jump || d <= -jump;
                            if (id[p] == id[q] && ! deep) continue;
                            const bool touching = d < 0.025f && d > -0.025f;              // a crease: always the same side, or the line comes out dashed
                            const bool pFar = touching ? id[p] > id[q] : d < 0;
                            const int farI = pFar ? p : q, nearI = pFar ? q : p;
                            if (id[nearI] & kNoInk) continue;
                            const float front = z[nearI];
                            put (farI, front);
                            const bool outline = deep || z[farI] >= kFar || (id[p] >> 12) != (id[q] >> 12);
                            if (width >= 2 && (z[farI] >= kFar || width >= 3))
                            {
                                const int beyond = pFar ? farI - step : farI + step;
                                if (outline && (dir ? beyond >= 0 && beyond < W * H : (pFar ? x > 0 : x + 2 < W))) put (beyond, front);
                            }
                            if (width >= 2 && (! outline || width >= 3)) col[nearI] = kInk;
                        }
                    }
                }
                for (const auto& k : inked) z[k.i] = k.z;                    // so that no stroke behind paints over a line
                x0 = std::max (0, x0 - 3); y0 = std::max (0, y0 - 3); x1 = std::min (W, x1 + 3); y1 = std::min (H, y1 + 3);
            }

            // ---- strokes (after ink): a round pen along projected points, depth tested, never blending with itself
            void capsule (P2 a, P2 b, float r, std::uint32_t c, int alpha, float bias)
            {
                const int xa = std::max (0, (int) std::floor (std::min (a.x, b.x) - r)), xb = std::min (W, (int) std::ceil (std::max (a.x, b.x) + r));
                const int ya = std::max (0, (int) std::floor (std::min (a.y, b.y) - r)), yb = std::min (H, (int) std::ceil (std::max (a.y, b.y) + r));
                const float dx = b.x - a.x, dy = b.y - a.y, len2 = dx * dx + dy * dy, il = len2 > 1.0e-8f ? 1 / len2 : 0;
                const float reach = std::fabs (dy) > 1.0e-3f ? r * std::sqrt (len2) / std::fabs (dy) : 0.0f, slope = std::fabs (dy) > 1.0e-3f ? dx / dy : 0.0f;
                for (int y = ya; y < yb; ++y)
                {
                    int from = xa, to = xb;
                    if (std::fabs (dy) > 1.0e-3f)
                    {
                        const float mid = a.x + (y + 0.5f - a.y) * slope;
                        from = std::max (xa, (int) std::floor (mid - reach - 0.5f)); to = std::min (xb, (int) std::ceil (mid + reach + 0.5f));
                    }
                    for (int x = from; x < to; ++x)
                    {
                        const float px = x + 0.5f - a.x, py = y + 0.5f - a.y;
                        const float t = clampf ((px * dx + py * dy) * il), ex = px - dx * t, ey = py - dy * t;
                        if (ex * ex + ey * ey > r * r) continue;
                        const int i = y * W + x;
                        if (id[i] == stamp || a.z + (b.z - a.z) * t - bias > z[i]) continue;
                        id[i] = stamp;
                        if (alpha >= 256) col[i] = c;
                        else
                        {
                            const std::uint32_t d = col[i], k = (std::uint32_t) alpha, j = 256 - k;
                            col[i] = ((((c & 0x00ff00ffu) * k + (d & 0x00ff00ffu) * j) >> 8) & 0x00ff00ffu) | ((((c >> 8) & 0x00ff00ffu) * k + ((d >> 8) & 0x00ff00ffu) * j) & 0xff00ff00u);
                        }
                    }
                }
            }
            void pen (const V3* p, int n, float r, std::uint32_t c, int alpha, float bias, bool closed)
            {
                ++stamp;
                const int segs = closed ? n : n - 1;
                P2 a = proj (p[0]);
                float ax = a.x, ay = a.y, bx = a.x, by = a.y;
                for (int i = 0; i < segs; ++i)
                {
                    const P2 b = proj (p[(i + 1) % n]);
                    capsule (a, b, r, c, alpha, bias);
                    ax = std::min (ax, b.x); ay = std::min (ay, b.y); bx = std::max (bx, b.x); by = std::max (by, b.y);
                    a = b;
                }
                grow (ax - r, ay - r, bx + r, by + r);
            }
            // width: the thickness in world units. outline: with an ink edge. A line thinner than the finest pen fades instead
            void stroke (const V3* p, int n, float width, std::uint32_t c, bool outline = false, float opacity = 1, bool closed = false, float bias = 0.03f)
            {
                if (n < 2 || width <= 0 || opacity <= 0) return;
                float r = width * 0.5f * S;
                const float fine = 1.05f;
                if (r < fine) { opacity *= r / fine; r = fine; }
                const int alpha = (int) (clampf (opacity) * 256);
                if (alpha < 8) return;
                if (outline) pen (p, n, r + std::max (1.0f, 0.017f * S), kInk, 256, bias, closed);
                pen (p, n, r, 0xff000000u | (c & 0xffffff), alpha, bias + 0.005f, closed);
            }
            // a sound wave: a thin arc (or ring) without ink
            void wave (V3 c, float radius, std::uint32_t colour, float thick, const M3& R = {}, float a0 = 0, float a1 = kTau, float opacity = 1)
            {
                if (thick < 0.004f) return;
                const bool closed = a1 - a0 >= kTau - 1.0e-3f;
                const int n = closed ? 32 : 16;
                V3 p[33];
                for (int i = 0; i <= n; ++i) { const float a = a0 + (a1 - a0) * i / n; p[i] = c + R * V3 { radius * std::cos (a), radius * std::sin (a), 0 }; }
                stroke (p, closed ? n : n + 1, thick * 2, colour, false, opacity, closed);
            }

            // the 2x2 average into the caller's pixels
            void resolve (std::uint32_t* out, int w, int h) const
            {
                std::memset (out, 0, (size_t) w * (size_t) h * sizeof (std::uint32_t));
                const int xa = std::max (0, x0 / 2), xb = std::min (w, (x1 + 1) / 2), ya = std::max (0, y0 / 2), yb = std::min (h, (y1 + 1) / 2);
                for (int y = ya; y < yb; ++y)
                {
                    const std::uint32_t* a = col + (size_t) (2 * y) * W;
                    const std::uint32_t* b = a + W;
                    std::uint32_t* d = out + (size_t) y * w;
                    for (int x = xa; x < xb; ++x)
                    {
                        const std::uint32_t p = a[2 * x], q = a[2 * x + 1], r = b[2 * x], s = b[2 * x + 1];
                        const std::uint32_t lo = (p & 0x00ff00ffu) + (q & 0x00ff00ffu) + (r & 0x00ff00ffu) + (s & 0x00ff00ffu) + 0x00020002u;
                        const std::uint32_t hi = ((p >> 8) & 0x00ff00ffu) + ((q >> 8) & 0x00ff00ffu) + ((r >> 8) & 0x00ff00ffu) + ((s >> 8) & 0x00ff00ffu) + 0x00020002u;
                        d[x] = ((lo >> 2) & 0x00ff00ffu) | ((hi << 6) & 0xff00ff00u);
                    }
                }
            }
        };

        // ------------------------------------------------------------------------------------------------------------ the toys
        // what every toy reads: the live values cleaned up, and the stroke work it leaves for after the ink pass
        struct Toy
        {
            Canvas& c;
            const Body& B;
            Mat accent, glow;
            std::uint32_t acc;
            double time;
            float lv, hit, d[6];
            int option;
            bool after;                                      // false: solid parts; true: strokes (the toy is run twice)

            float ph (double hz, double offset = 0) const { const double v = time * hz + offset; return (float) (v - std::floor (v)); }    // 0..1, loops
            float osc (double hz, double offset = 0) const { return std::sin (kTau * ph (hz, offset)); }
            float env (float decay) const { return hit < 12 ? std::exp (-hit * decay) : 0.0f; }
            float pop (float attack, float decay) const { return hit < 12 ? (hit < attack ? sm (hit / attack) : std::exp (-(hit - attack) * decay)) : 0.0f; }
            std::uint32_t mainBand (const Mat& m) const { return m.band[3]; }
        };

        inline void dais (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            const float r = 1.88f;
            if (! t.after)
            {
                c.lathe ({ rn (r, -0.34f), rn (r, -0.14f), rn (r - 0.08f, -0.08f) }, B.base2, 12, { 0, 0, 0 }, {}, false);
                c.lathe ({ rn (r - 0.16f, -0.14f), rn (r - 0.16f, 0), rn (r - 0.24f, 0.02f) }, B.base, 12, { 0, 0, 0 }, {}, false);
                for (int i = 0; i < 6; ++i)
                {
                    const float a = kTau * (i + 0.25f) / 6;
                    c.lathe ({ rn (0.10f, -0.08f), rn (0.10f, 0.05f), rn (0.001f, 0.11f) }, B.brass, 8, { (r - 0.14f) * std::cos (a), (r - 0.14f) * std::sin (a), 0 }, {}, false);
                }
            }
            else
            {
                V3 p[48];
                for (int i = 0; i < 48; ++i) p[i] = { (r - 0.42f) * std::cos (kTau * i / 48), (r - 0.42f) * std::sin (kTau * i / 48), 0.05f };
                c.stroke (p, 48, 0.042f, t.accent.band[2], true, 1, true, 0.05f);
            }
        }

        // Relic: a row of crystal partials. Position bends the spectrum from falling to shaped, Formant slides it, Tone lops the top
        inline void relic (Toy& t)
        {
            if (t.after) return;
            auto& c = t.c; const auto& B = t.B;
            static const float A[9] = { 1.75f, 1.45f, 1.22f, 1.02f, 0.86f, 0.72f, 0.60f, 0.50f, 0.42f };
            static const float Bs[9] = { 0.55f, 1.35f, 0.60f, 1.80f, 0.80f, 1.55f, 0.50f, 1.05f, 0.40f };
            c.lathe ({ rn (1.50f, 0), rn (1.50f, 0.14f), rn (1.38f, 0.24f) }, B.wood2, 12, { 0, 0, 0 }, {}, false);
            c.lathe ({ rn (1.53f, 0.04f), rn (1.53f, 0.11f) }, B.madder, 12, { 0, 0, 0 }, {}, false);
            const float hx = -1.5f + 3.0f * t.d[0], slide = (t.d[4] - 0.5f) * 5.0f, glint = t.ph (1.0 / 4.2) * 22.0f - 1;
            const float speed = 0.4f + 0.45f * std::fabs (t.d[1] * 8 - 4);
            for (int i = 0; i < 9; ++i)
            {
                const float x = -1.28f + 0.32f * i, w = sm ((hx - x + 0.12f) / 0.3f);
                const float k = clampf (i - slide, 0, 8); const int j = (int) k, j1 = std::min (8, j + 1); const float f = k - j;
                float h = mix (mix (A[j], A[j1], f), mix (Bs[j], Bs[j1], f), w);
                h *= clampf ((t.d[5] * 1.4f - i / 9.0f) * 3.0f, 0.24f, 1.0f);
                h *= 1 + 0.055f * t.osc (0.23, -i * 0.1) + t.lv * (0.17f * t.osc (1.3 * speed + i * 0.29, i * 0.27) + 0.07f * t.d[2] * t.osc (5.0 + i * 0.7, i * 0.61));
                const float age = t.hit - i * 0.055f;
                if (age > 0 && t.hit < 8) h *= 1 + 0.34f * std::exp (-age * 5) * std::sin (std::min (age * 14.0f, kPi));
                const float y = 0.34f * (x / 1.3f) * (x / 1.3f) - 0.18f;
                const bool white = (t.hit < 1.2f && std::fabs (t.hit * 11.0f - i) < 0.9f) || (t.lv < 0.05f && std::fabs (glint - i) < 0.5f);
                const Mat& m = white ? B.white : (i % 2 == 0 ? t.accent : B.bone);
                c.lathe ({ rn (0.155f, 0), rn (0.172f, h * 0.80f), rn (0.001f, h + 0.18f) }, m, 6, { x, y, 0.22f }, RY (x * 0.07f), false);
            }
        }

        // Codex: an open book whose written waves turn from sine to saw and square with Morph; a strike turns a page
        inline void codex (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            const float morph = clampf (t.d[1] + 0.03f * t.osc (0.2) + t.lv * 0.05f * t.osc (0.9)), frame = t.d[0];
            const float lift = 24 * kDeg;
            const V3 end { 0.30f + 0.28f * morph + 0.05f * t.osc (0.17) + 0.07f * t.lv * t.osc (1.1), -1.10f - 0.55f * morph, 0.12f - 0.06f * morph };
            const V3 gem = end + V3 { 0.03f, -0.10f, 0.02f };
            if (! t.after)
            {
                for (int s = -1; s <= 1; s += 2)
                {
                    const float a = s * 14 * kDeg;
                    const M3 R = RY (-a) * RX (lift);
                    c.box ({ s * 0.86f, 0, 0.42f }, { 1.74f, 1.66f, 0.10f }, B.leather, R);
                    for (int k = 0; k < 3; ++k) c.box ({ s * 0.84f, -0.02f - 0.01f * k, 0.50f + 0.045f * k }, { 1.60f, 1.52f, 0.045f }, B.bone, R);
                }
                if (t.hit < 0.55f)
                {
                    const float p = sm (t.hit / 0.55f), a = -(15 + 150 * p) * kDeg;
                    const M3 R = RY (a) * RX (lift * (1 - 0.0f * p));
                    c.box (V3 { 0, -0.04f, 0.63f } + R * V3 { 0.80f, 0, 0 }, { 1.56f, 1.50f, 0.03f }, B.bone, R);
                }
                c.tube ({ { 0, 0.72f, 0.74f }, { 0.04f, 0.1f, 0.54f }, { 0.08f, -0.55f, 0.30f }, lerp ({ 0.08f, -0.55f, 0.30f }, end, 0.6f), end }, 0.07f, t.glow, 8);
                const float g = 1 + 0.25f * t.lv + 0.35f * t.env (4);
                c.lathe ({ rn (0.001f, -0.14f * g), rn (0.15f * g, 0), rn (0.09f * g, 0.12f * g), rn (0.001f, 0.16f * g) }, t.glow, 10, gem, RX (70 * kDeg), false);
                return;
            }
            const float phase = t.ph (0.22);
            for (int s = -1; s <= 1; s += 2)
            {
                const M3 R = RY (-s * 14 * kDeg) * RX (lift);
                const V3 o { s * 0.84f, -0.04f, 0.665f };
                for (int row = 0; row < 4; ++row)
                {
                    const float y = -0.50f + 0.33f * row;
                    V3 p[61];
                    for (int i = 0; i <= 60; ++i)
                    {
                        float q = i / 60.0f * (2 + (row % 3) * 0.5f + frame * 2.0f) + phase + (s > 0 ? 0.31f : 0);
                        q -= std::floor (q);
                        const float sine = std::sin (kTau * q), saw = 1.7f * (2 * q - 1), other = row % 2 == 0 ? saw : (q < 0.5f ? 1.0f : -1.0f);
                        const float v = mix (sine, clampf (other, -1.2f, 1.2f), morph) * (0.085f + 0.008f * row) * (1 + t.lv * 0.35f * t.osc (1.7, row * 0.23));
                        p[i] = o + R * V3 { -0.62f + 1.24f * i / 60.0f, y + v, 0 };
                    }
                    c.stroke (p, 61, 0.032f, row == 1 ? t.mainBand (t.accent) : 0x17161cu, false, 1, false, 0.05f);
                }
            }
        }

        // Dust: an hourglass; Position is how much sand has run through, a strike lets it rush
        inline void dust (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            const float rush = t.hit < 3 ? seg (t.hit, 0, 0.18f) * (1 - seg (t.hit, 0.5f, 1.7f)) : 0.0f;
            const float p = clampf (0.12f + 0.76f * t.d[0] + 0.12f * rush + 0.012f * t.lv * t.osc (2.3), 0.06f, 0.94f);
            static const float prof[7][2] = { { 0.66f, 0.17f }, { 0.62f, 0.55f }, { 0.34f, 0.98f }, { 0.09f, 1.30f }, { 0.34f, 1.63f }, { 0.62f, 2.06f }, { 0.66f, 2.44f } };
            auto R = [] (float z)
            {
                for (int i = 0; i < 6; ++i) if (z >= prof[i][1] && z <= prof[i + 1][1]) return mix (prof[i][0], prof[i + 1][0], (z - prof[i][1]) / (prof[i + 1][1] - prof[i][1]));
                return prof[6][0];
            };
            const float hb = 0.10f + 0.80f * p;
            if (! t.after)
            {
                c.lathe ({ rn (1.0f, 0), rn (1.0f, 0.16f) }, B.wood, 32, { 0, 0, 0 });
                c.hoop ({ 0, 0, 0.08f }, {}, 1.01f, 0.045f, B.madder, 8);
                c.hoop ({ 0, 0, 2.53f }, {}, 1.01f, 0.045f, B.woad, 8);
                c.lathe ({ rn (0.70f, 2.45f), rn (1.0f, 2.45f), rn (1.0f, 2.61f), rn (0.70f, 2.61f), rn (0.70f, 2.45f) }, B.wood, 32, { 0, 0, 0 }, {}, false, false);
                for (float q : { 90.0f, 200.0f, 340.0f })
                    c.tube ({ { 0.90f * std::cos (q * kDeg), 0.90f * std::sin (q * kDeg), 0.14f }, { 0.90f * std::cos (q * kDeg), 0.90f * std::sin (q * kDeg), 2.47f } }, 0.06f, B.brass);
                const float top = 1.40f + 0.72f * (1 - p);
                Ring up[8];
                for (int i = 0; i < 7; ++i) { const float z = 1.33f + (top - 1.33f) * i / 6; up[i] = rn (std::max (0.06f, R (z) - 0.06f), z); }
                up[7] = rn (0.001f, top - 0.10f * (1 - p) - 0.02f - 0.05f * rush);
                c.lathe (up, 8, t.accent, 32, { 0, 0, 0 });
                Ring low[7];
                for (int i = 0; i < 5; ++i) { const float z = 0.18f + hb * 0.45f * i / 4; low[i] = rn (R (z) - 0.07f, z); }
                low[5] = rn ((R (0.18f + hb * 0.45f) - 0.07f) * 0.5f, 0.18f + hb * 0.80f);
                low[6] = rn (0.001f, 0.18f + hb + 0.015f * t.lv * t.osc (6));
                c.lathe (low, 7, t.accent, 32, { 0, 0, 0 });
                // the falling grains
                const float floorZ = 0.18f + hb;
                const int n = 5 + (int) (t.d[3] * 6 + 0.5f) + (rush > 0.05f ? 10 : 0);
                const float spread = 0.035f * (1 + 2.5f * t.d[1] + rush), fall = t.ph (1.15), size = 0.062f * (1 + 0.35f * t.lv + 0.3f * rush);
                for (int i = 0; i < n; ++i)
                {
                    float f = (float) i / n + fall * (rush > 0.05f ? 1.0f : 1.0f);
                    f -= std::floor (f);
                    const float z = 1.33f - (1.33f - floorZ) * f * f;
                    c.box ({ spread * std::sin (i * 2.3f), -0.05f, z }, { size, size, size }, t.glow, RZ (i * 0.3f) * RY (i * 0.7f) * RX (i + fall * kTau * 2));
                }
                return;
            }
            const std::uint32_t glass = t.mainBand (B.steel);
            for (float q : { 0.04f, kPi - 0.04f })
            {
                V3 pts[7];
                for (int i = 0; i < 7; ++i) pts[i] = { prof[i][0] * std::cos (q), prof[i][0] * std::sin (q), prof[i][1] };
                c.stroke (pts, 7, 0.040f, glass);
            }
            for (float z : { 0.42f, 2.22f }) c.wave ({ 0, 0, z }, R (z) - 0.02f, glass, 0.014f);
        }

        // Iron: a bell in a frame and its mallet. Hardness sizes the mallet's head, Decay how long the bell swings
        inline void iron (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            const float age = t.hit - 0.07f, decay = 2.6f - 2.0f * t.d[3];
            const float ringAmp = age > 0 && age < 9 ? std::exp (-age * decay) : 0.0f;
            const float calm = clampf (1 - t.lv * 10) * sm (t.hit - 1.5f);                 // left alone, a soft tap every six seconds
            const float beat = t.ph (1.0 / 6.0) * 6.0f, since = beat - 0.62f;
            const float tapRing = since > 0 ? std::exp (-since * 1.4f) * calm : 0.0f;
            const float swing = 0.17f * ringAmp * std::sin (kTau * 1.3f * std::max (0.0f, age)) + 0.015f * t.osc (0.22) + 0.035f * t.lv * t.osc (1.3)
                              + 0.075f * tapRing * std::sin (kTau * 1.1f * since);
            const M3 R = RY (swing);
            const V3 P { 0, 0, 2.3f }, at = P - R * P;
            if (! t.after)
            {
                for (float x : { -1.2f, 1.2f })
                {
                    c.box ({ x, 0, 1.2f }, { 0.22f, 0.34f, 2.4f }, B.wood, RY (x * -0.05f));
                    c.box ({ x, 0, 0.09f }, { 0.5f, 0.75f, 0.18f }, B.wood2);
                }
                c.box ({ 0, 0, 2.42f }, { 2.75f, 0.36f, 0.26f }, B.wood2);
                for (float x : { -0.34f, 0.34f }) c.box ({ x, 0, 2.42f }, { 0.20f, 0.40f, 0.30f }, B.madder);
                for (float x : { -1.3f, 1.3f }) c.box ({ x, 0, 2.42f }, { 0.20f, 0.42f, 0.32f }, B.brass);
                c.lathe ({ rn (0.92f, 0.42f), rn (0.80f, 0.52f), rn (0.62f, 0.84f), rn (0.50f, 1.30f), rn (0.45f, 1.72f), rn (0.30f, 1.95f), rn (0.001f, 2.02f) }, t.accent, 48, at, R);
                c.lathe ({ rn (0.86f, 0.405f), rn (0.50f, 0.50f), rn (0.001f, 0.52f) }, B.dark, 40, at, R);
                c.hoop (at + R * V3 { 0, 0, 0.52f }, R, 0.80f, 0.045f, B.brass, 8);
                c.hoop (at + R * V3 { 0, 0, 1.55f }, R, 0.48f, 0.035f, B.brass, 8);
                c.tube ({ P + R * V3 { 0, 0, -0.3f }, P }, 0.09f, B.iron);
                c.lathe ({ rn (0.001f, -0.12f), rn (0.13f, 0), rn (0.001f, 0.12f) }, B.dark, 10, P + RY (-swing * 2.2f) * V3 { 0, -0.1f, -1.95f });
                // the mallet: at rest it hovers; a strike draws it back, lets it go and it bounces off
                float pull = 0.13f + 0.03f * t.osc (0.22, 0.3) + 0.05f * t.lv * t.osc (2.6);
                const float tap = beat < 0.5f ? 0.45f * sm (beat / 0.5f) : beat < 0.62f ? 0.58f * (1 - (beat - 0.5f) * (beat - 0.5f) / 0.0144f) - 0.13f
                                : beat < 1.3f ? -0.13f * (1 - sm ((beat - 0.62f) / 0.68f)) : 0.0f;
                pull += tap * calm;
                if (t.hit < 0.09f) pull = 1 - (t.hit / 0.09f) * (t.hit / 0.09f);
                else if (t.hit < 0.34f) pull = 0.5f * std::sin (kPi * (t.hit - 0.09f) / 0.25f);
                else if (t.hit < 0.8f) pull *= sm ((t.hit - 0.34f) / 0.46f);
                const V3 C { 0.66f, -0.55f, 0.98f }, G { 1.95f, -1.05f, 0.34f }, d = C - G, k = unit (cross (d, { 0, 0, 1 }));
                const float a = 0.75f * pull, ca = std::cos (a), sa = std::sin (a);
                const M3 Q { { ca + k.x * k.x * (1 - ca), k.x * k.y * (1 - ca) - k.z * sa, k.x * k.z * (1 - ca) + k.y * sa },
                             { k.y * k.x * (1 - ca) + k.z * sa, ca + k.y * k.y * (1 - ca), k.y * k.z * (1 - ca) - k.x * sa },
                             { k.z * k.x * (1 - ca) - k.y * sa, k.z * k.y * (1 - ca) + k.x * sa, ca + k.z * k.z * (1 - ca) } };
                const V3 head = G + Q * d;
                c.tube ({ G, head }, 0.065f, B.wood);
                const float s = 1.22f - 0.4f * t.d[0];
                c.lathe ({ rn (0.001f, -0.24f * s), rn (0.17f * s, -0.19f * s), rn (0.19f * s, 0), rn (0.17f * s, 0.19f * s), rn (0.001f, 0.24f * s) }, B.ember, 16, head, Q * RY (-0.6f), false);
                return;
            }
            const M3 up = RX (kPi / 2);
            const float life = 0.55f + 0.8f * t.d[3];
            auto ringsAt = [&] (float k, float strength)
            {
                for (int j = 0; j < 2; ++j)
                    for (float a : { 0.0f, kPi })
                        c.wave ({ 0, -0.2f, 1.05f }, (1.02f + 0.75f * k) * ((j ? 0.72f : 1.0f) + 0.2f * j), t.mainBand (t.glow), 0.034f * (1 - k) * strength, up, a - 0.5f, a + 0.5f);
            };
            if (age > 0 && age < life) ringsAt (age / life, 1);
            else if (t.lv > 0.04f) ringsAt (t.ph (1.1), 0.35f + 0.65f * t.lv);
            else if (since > 0 && since < 1.2f) ringsAt (since / 1.2f, 0.7f * calm);
        }

        // Strings: a lyre. Plucked: a strike draws the middle string and lets it go. Bowed: the bow saws while the layer sounds
        inline void strings (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            const bool bowed = t.option == 1;
            const float pz = 1.02f + 0.9f * t.d[0] * 0.95f, force = 0.55f + 0.9f * t.d[1];
            const float pull = ! bowed && t.hit < 0.11f ? sm (t.hit / 0.09f) : 0.0f;
            const float ringing = ! bowed && t.hit >= 0.11f && t.hit < 6 ? std::exp (-(t.hit - 0.11f) * 2.2f) : 0.0f;
            const float bowing = bowed ? clampf (std::max (sm (t.lv * 3), t.hit < 5 ? seg (t.hit, 0, 0.15f) * std::exp (-std::max (0.0f, t.hit - 0.8f) * 2.5f) : 0.0f)) : 0.0f;
            const float sounding = bowed ? bowing : t.lv;
            if (! t.after)
            {
                c.box ({ 0, 0, 0.34f }, { 1.9f, 0.66f, 0.62f }, B.wood);
                c.box ({ 0, -0.335f, 0.34f }, { 1.62f, 0.02f, 0.44f }, B.madder);
                c.box ({ 0, -0.34f, 0.34f }, { 1.1f, 0.04f, 0.16f }, B.dark);
                for (float s : { -1.0f, 1.0f }) c.tube ({ { s * 0.85f, 0, 0.6f }, { s * 1.12f, 0, 1.25f }, { s * 0.98f, 0, 1.95f }, { s * 1.18f, 0, 2.55f } }, 0.12f, B.wood2, 14);
                c.tube ({ { -1.3f, 0, 2.30f }, { 1.3f, 0, 2.30f } }, 0.10f, B.brass, 14);
                for (float x : { -1.0f, 1.0f }) c.lathe ({ rn (0.14f, 0), rn (0.14f, 0.14f) }, t.accent, 16, { x, -0.36f, 0.3f }, RX (90 * kDeg));
                for (int i = 0; i < 6; ++i) c.box ({ -0.62f + 0.248f * i, -0.34f, 0.69f }, { 0.11f, 0.06f, 0.16f }, B.wood);
                if (bowed)
                {
                    const V3 park { 1.60f, -0.9f, 0.80f };
                    const float bx = -0.35f + 0.75f * t.osc (1.25) * (0.35f + 0.65f * std::max (t.lv, t.env (1.5f)));
                    const V3 centre = lerp (park, { bx, -0.55f, 0.96f + 0.3f * t.d[0] }, bowing);
                    const float ang = mix (52, 4, bowing) * kDeg;
                    const M3 R = RY (ang);
                    const V3 a = centre + R * V3 { -0.95f, 0, 0 }, b = centre + R * V3 { 0.95f, 0, 0 };
                    V3 stick[13];
                    for (int i = 0; i <= 12; ++i) stick[i] = a + R * V3 { 1.9f * i / 12, 0, 0.08f + 0.12f * std::sin (kPi * i / 12) };
                    c.tube (stick, 13, 0.060f, B.brass);
                    for (V3 e : { a, b }) c.tube ({ e, e + R * V3 { 0, 0, 0.08f } }, 0.050f, B.brass);
                    c.tube ({ a, b }, 0.032f, B.bone, 6);
                    c.box (lerp (a, b, 0.93f), { 0.14f, 0.10f, 0.16f }, B.dark, R);
                }
                return;
            }
            const std::uint32_t glowC = t.mainBand (t.glow), whiteC = t.mainBand (B.white);
            const int flick = (int) (t.ph (15.0 / 4) * 8);
            const int idler = (int) (t.ph (1.0 / 8.4) * 6);
            for (int i = 0; i < 6; ++i)
            {
                const float x = -0.62f + 0.248f * i;
                const float dx = i == 3 ? 0.30f * pull * force : 0, dy = i == 3 ? -0.34f * pull * force : 0;
                float amp = (i == 3 ? 0.20f * ringing * force : ringing * 0.045f * (1 - 0.2f * std::abs (i - 3))) + (bowed && (i == 2 || i == 3) ? 0.11f * bowing * force : 0);
                amp += 0.035f * sounding * (0.6f + 0.4f * t.osc (0.7, i * 0.31));
                if (i == idler && ringing < 0.02f && sounding < 0.02f) amp += 0.035f * std::sin (kPi * t.ph (6.0 / 8.4));
                const float sgn = ((flick + i) & 1) ? 1.0f : -1.0f;
                auto string = [&] (float off, std::uint32_t colour, float width, bool inked)
                {
                    V3 p[9];
                    const float zs[9] = { 0.6f, 0.85f, 1.1f, pz, 1.6f, 1.85f, 2.1f, 2.3f, 2.3f };
                    float z[8]; std::memcpy (z, zs, sizeof z); std::sort (z, z + 8);
                    for (int k = 0; k < 8; ++k)
                    {
                        const float tri = clampf (1 - std::fabs (z[k] - pz) / (z[k] < pz ? pz - 0.6f : 2.3f - pz));
                        const float bend = std::sin (kPi * clampf ((z[k] - 0.60f) / 1.70f)) * off;
                        p[k] = { x + dx * tri + bend, -0.38f + (z[k] - 0.6f) * 0.153f + dy * tri, z[k] };
                    }
                    c.stroke (p, 8, width, colour, inked, 1, false, 0.05f);
                };
                const bool litUp = (i == 3 && (pull > 0.05f || ringing > 0.08f)) || (bowed && (i == 2 || i == 3) && bowing > 0.5f);
                if (amp > 0.008f)
                {
                    string (amp * sgn, glowC, 0.050f, true);
                    string (-amp * sgn * 0.8f, glowC, 0.022f, false);
                    string (amp * sgn * 0.35f, glowC, 0.020f, false);
                }
                else string (0, litUp ? glowC : whiteC, 0.048f, true);
            }
        }

        // Breath: a wedge bellows and four pipes. Pressure sets how far it is pressed, Length the pipes; a strike squeezes it
        inline void breath (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            const float squeeze = t.pop (0.11f, 2.6f);
            const float rest = 0.08f + 0.34f * t.d[0] + 0.10f * t.osc (0.24);
            const float sq = clampf (mix (rest + t.lv * (0.22f + 0.24f * t.osc (0.85)), 1.0f, squeeze));
            const float air = clampf (std::max (t.lv * 1.3f, t.env (1.8f)));
            const float len = 0.80f + 0.32f * t.d[2], flare = 1 + (t.d[3] - 0.5f) * 0.45f + (t.option == 1 ? 0.3f : 0), slim = t.option == 2 ? 0.82f : 1.0f;
            static const float pipes[4][2] = { { 1.70f, 0.22f }, { 1.38f, 0.19f }, { 1.10f, 0.17f }, { 0.86f, 0.15f } };
            const float ang = mix (30, 7, sq) * kDeg, L = 1.25f;
            const V3 hinge { -0.72f, 0, 0.22f };
            if (! t.after)
            {
                c.box ({ 0.35f, 0.1f, 0.42f }, { 2.1f, 0.9f, 0.34f }, B.wood);
                c.box ({ 0.35f, -0.36f, 0.42f }, { 1.9f, 0.04f, 0.20f }, B.woad);
                for (int i = 0; i < 4; ++i)
                {
                    const float h = pipes[i][0], r = pipes[i][1] * slim, x = -0.4f + 0.5f * i, top = 0.92f + h * 0.85f * len + 0.02f * air * t.osc (7.0, i * 0.3);
                    c.lathe ({ rn (0.06f, 0.58f), rn (r, 0.92f), rn (r * flare, top) }, B.brass, 24, { x, 0.1f, 0 });
                    c.lathe ({ rn (r * flare + 0.04f, top), rn (r * flare + 0.04f, top + 0.07f) }, t.accent, 24, { x, 0.1f, 0 });
                    c.box ({ x, 0.1f - r * mix (1, flare, 0.2f) - 0.012f, 1.08f }, { r * 1.1f, 0.05f, 0.11f }, air > 0.3f ? t.glow : B.dark);
                }
                constexpr int n = 6;
                for (int k = 0; k < n; ++k)
                {
                    const float a0 = ang * k / n, a1 = ang * (k + 1) / n, mid = (a0 + a1) / 2, bulge = 1.09f;
                    auto pt = [&] (float a, float l, float y) { return hinge + V3 { -l * std::cos (a), y, l * std::sin (a) }; };
                    const V3 v[12] = { pt (a0, 0, -0.40f), pt (a0, L, -0.40f), pt (a0, L, 0.40f), pt (a0, 0, 0.40f),
                                       pt (mid, 0, -0.47f), pt (mid, L * bulge, -0.47f), pt (mid, L * bulge, 0.47f), pt (mid, 0, 0.47f),
                                       pt (a1, 0, -0.40f), pt (a1, L, -0.40f), pt (a1, L, 0.40f), pt (a1, 0, 0.40f) };
                    const std::uint32_t o = c.obj++ << 12;
                    std::uint32_t g = 0;
                    for (int b0 = 0; b0 <= 4; b0 += 4)
                        for (int s = 0; s < 3; ++s) { const V3 q[4] = { v[b0 + s], v[b0 + s + 1], v[b0 + s + 5], v[b0 + s + 4] }; c.face (q, 4, k % 2 ? t.accent : B.leather, o | g++); }
                }
                const V3 d { -std::cos (ang), 0, std::sin (ang) }, up { std::sin (ang), 0, std::cos (ang) };
                c.box (hinge + d * (L * 0.54f) + up * 0.055f, { L * 1.12f, 1.0f, 0.11f }, B.wood2, RY (ang));
                c.box (hinge + V3 { -L * 0.56f, 0, -0.06f }, { L * 1.12f, 1.0f, 0.11f }, B.wood2);
                const V3 knob = hinge + d * (L * 0.92f) + up * 0.36f;
                c.tube ({ hinge + d * (L * 0.92f) + up * 0.08f, knob }, 0.06f, B.iron);
                c.lathe ({ rn (0.001f, -0.02f), rn (0.15f, 0.03f), rn (0.12f, 0.14f), rn (0.001f, 0.17f) }, B.bone, 16, knob);
                c.tube ({ { -0.85f, 0, 0.3f }, { -0.62f, 0.1f, 0.42f } }, 0.1f, B.wood2);
                return;
            }
            // sound rings over the pipes; at rest one lazy puff goes up now and then
            const float strength = std::max (air, 0.0f);
            for (int i = 0; i < 4; ++i)
            {
                const float h = pipes[i][0], r = pipes[i][1] * slim * flare, x = -0.4f + 0.5f * i, top = 0.92f + h * 0.85f * len;
                if (strength > 0.03f)
                    for (int j = 0; j < 3; ++j)
                    {
                        const float f = t.ph (1.45, j / 3.0 + i * 0.13);
                        c.wave ({ x, 0.1f, std::min (2.84f, top + 0.10f + 0.34f * f) }, r * (0.8f + 0.9f * f), t.mainBand (B.white), 0.024f * strength * (1 - f));
                    }
                else
                {
                    const float f = t.ph (0.28, -i * 0.11) * 2.2f;
                    if (f < 1) c.wave ({ x, 0.1f, std::min (2.84f, top + 0.10f + 0.30f * f) }, r * (0.6f + 0.7f * f), t.mainBand (B.white), 0.016f * std::sin (kPi * f));
                }
            }
        }

        // Choir: three singing throats. Throat stretches them, Open widens the mouths; a strike makes them shout
        inline void choir (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            static const float who[3][5] = { { -1.05f, 0.15f, 1.30f, 0.46f, -0.22f }, { 0, 0.35f, 1.75f, 0.56f, 0 }, { 1.08f, 0.1f, 1.05f, 0.40f, 0.24f } };
            for (int idx = 0; idx < 3; ++idx)
            {
                const float x = who[idx][0], y = who[idx][1], h = who[idx][2], r = who[idx][3];
                const float lean = who[idx][4] + 0.035f * t.osc (0.19, idx * 0.37) + 0.03f * t.lv * t.osc (1.1, idx * 0.33);
                const float late = 0.05f * std::abs (idx - 1);
                const float shout = t.hit < 12 ? (t.hit < late ? 0 : t.hit - late < 0.12f ? sm ((t.hit - late) / 0.12f) : std::exp (-(t.hit - late - 0.12f) * 2.4f)) : 0.0f;
                const float breathe = 0.5f + 0.5f * t.osc (0.23, idx * 0.31);
                const float turnOf = t.ph (1.0 / 7.5) * 3 - idx;                                  // left alone, they take turns humming
                const float hum = turnOf >= 0 && turnOf < 1 ? std::sin (kPi * turnOf) * std::sin (kPi * turnOf) * clampf (1 - t.lv * 10) * sm (t.hit - 1.5f) : 0.0f;
                const float op = clampf (t.d[2] * 0.55f - 0.12f + 0.10f * breathe + t.lv * (0.50f + 0.18f * t.osc (1.9, idx * 0.4)) + 0.75f * shout + 0.30f * hum);
                const float th = (t.d[1] - 0.5f) * 1.1f + 0.05f * breathe + 0.22f * shout + 0.08f * t.lv + 0.14f * hum;
                const float sing = (0.008f + 0.028f * t.lv) * t.osc (2.4, idx / 3.0);
                const float hh = h * (1 + 0.34f * th + sing), rx = r * (0.74f + 0.48f * op + 0.06f * th), ry = r * (0.50f + 0.78f * op), waist = 1 - 0.22f * clampf (th);
                const float vowel = (t.d[0] - 0.5f) * 0.3f, mx = rx * (1 + vowel), my = ry * (1 - vowel);
                const M3 M = RY (lean) * RX (12 * kDeg);
                const V3 base { x, y, 0 };
                if (! t.after)
                {
                    c.lathe ({ rn (0.34f, 0), rn (0.30f, 0.18f) }, B.wood2, 24, { x, y, 0 });
                    c.lathe ({ rn (0.35f, 0.05f), rn (0.35f, 0.11f) }, B.verd, 24, { x, y, 0 });
                    c.lathe ({ { 0.09f, 0.09f, 0.12f }, { 0.10f * waist, 0.10f * waist, hh * 0.40f }, { 0.13f * waist, 0.13f * waist, hh * 0.58f }, { 0.19f * waist, 0.19f * waist, hh * 0.72f },
                               { mix (0.19f, mx, 0.25f), mix (0.19f, my, 0.25f), hh * 0.84f }, { mx * 0.74f, my * 0.74f, hh * 0.93f }, { mx, my, hh } }, t.accent, 40, base, M, true, false);
                    c.lathe ({ { std::max (0.01f, mx - 0.05f), std::max (0.01f, my - 0.05f), hh - 0.004f }, { mx * 0.62f, my * 0.62f, hh - 0.09f }, { mx * 0.25f, my * 0.25f, hh - 0.12f } }, B.leather, 40, base, M, true, false);
                    c.lathe ({ { mx * 0.25f, my * 0.25f, hh - 0.12f }, { 0.001f, 0.001f, hh - 0.13f } }, B.dark, 40, base, M, true, true);
                    auto rim = [&] (float a, float b, float zz, float thick)
                    {
                        const int K = c.S > 90 ? 48 : a > 0.25f ? 24 : 14;
                        V3 p[48];
                        for (int i = 0; i < K; ++i) p[i] = base + M * V3 { a * std::cos (kTau * i / K), b * std::sin (kTau * i / K), zz };
                        c.tube (p, K, thick, B.brass, 8, true);
                    };
                    rim (mx, my, hh, 0.05f);
                    rim (0.13f * waist, 0.13f * waist, hh * 0.30f, 0.035f);
                    rim (0.15f * waist, 0.15f * waist, hh * 0.52f, 0.035f);
                }
                else
                {
                    const float loud = clampf (std::max (std::max (t.lv * 1.2f, shout), 0.7f * hum));
                    if (loud > 0.08f)
                        for (int j = 0; j < 2; ++j)
                        {
                            const float f = t.ph (1.65, j / 2.0 + idx / 3.0);
                            c.wave (base + M * V3 { 0, 0, hh + 0.12f + 0.38f * f }, rx * (0.7f + 0.5f * f), t.mainBand (B.white), 0.022f * loud * (1 - f), M);
                        }
                }
            }
        }

        // Flame: four candle operators, each flame as tall as its Level; Depth makes them sway, a strike flares them
        inline void flame (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            static const float pos[4][2] = { { -1.15f, 0.15f }, { -0.38f, -0.62f }, { 0.52f, 0.50f }, { 1.2f, -0.35f } };
            const float flare = t.pop (0.07f, 3.5f), depth = t.d[4];
            auto wire = [&] (int a, int b, float s)
            {
                const V3 p { pos[a][0], pos[a][1], 0.72f }, q { pos[b][0], pos[b][1], 0.72f };
                return lerp (p, q, s) + V3 { 0, 0, -0.30f * std::sin (kPi * s) };
            };
            if (! t.after)
            {
                for (int k = 0; k < 4; ++k)
                {
                    const float x = pos[k][0], y = pos[k][1];
                    c.lathe ({ rn (0.30f, 0), rn (0.10f, 0.12f), rn (0.09f, 0.55f), rn (0.16f, 0.66f) }, B.iron, 16, { x, y, 0 }, {}, false);
                    c.lathe ({ rn (0.14f, 0.66f), rn (0.34f, 0.78f), rn (0.34f, 0.86f) }, B.brass, 16, { x, y, 0 }, {}, false);
                    const float level = clampf (t.d[k]);
                    const float h = (0.38f + 0.78f * level) * (1 + 0.55f * flare + 0.16f * t.lv);
                    const float quick = 0.6f + 1.6f * t.lv;
                    const float fl = 1 + 0.045f * quick * t.osc (2.6, k * 0.27) + 0.030f * quick * t.osc (4.1, k * 0.61);
                    const float sway = (0.05f + 0.07f * depth + 0.07f * t.lv) * t.osc (1.45, k * 0.4) + 0.05f * t.d[5] * t.osc (5.3, k * 0.7);
                    for (int inner = 0; inner < 2; ++inner)
                    {
                        const float sc = inner ? 0.55f : 1.0f, hh = h * fl * (inner ? 0.62f : 1.0f), w = 1 + 0.18f * flare + 0.10f * level;
                        c.lathe ({ rn (0.001f, 0), rn (0.14f * sc * w, 0.10f * h), rn (0.18f * sc * w, 0.24f * hh), rn (0.095f * sc * w, 0.56f * hh), rn (0.001f, hh) },
                                 inner ? B.white : t.glow, 20, { x, y - (inner ? 0.14f : 0.0f), 0.84f }, RY (sway * (inner ? 0.4f : 0.6f)));
                    }
                }
                for (int a = 0; a < 3; ++a)
                {
                    const float s = t.ph (0.45, a * 0.29), size = 0.075f + 0.055f * depth + 0.03f * t.lv;
                    c.lathe ({ rn (0.001f, -size), rn (size, 0), rn (0.001f, size) }, B.white, 8, wire (a, a + 1, s) + V3 { 0, -0.03f, 0 }, {}, false);
                }
                return;
            }
            for (int a = 0; a < 3; ++a)
            {
                V3 p[21];
                for (int i = 0; i <= 20; ++i) p[i] = wire (a, a + 1, i / 20.0f);
                c.stroke (p, 21, 0.064f, t.mainBand (B.brass), false, 1, false, 0.02f);
            }
        }

        // Idol: two rings about a crystal. Shape 1 leans the outer ring, Level 2 tilts the inner; a strike whirls them once round
        inline void idol (Toy& t)
        {
            if (t.after) return;
            auto& c = t.c; const auto& B = t.B;
            c.lathe ({ rn (0.62f, 0), rn (0.40f, 0.22f) }, B.madder, 8, { 0, 0, 0 }, {}, false);
            c.lathe ({ rn (0.40f, 0.22f), rn (0.16f, 0.42f), rn (0.14f, 0.62f) }, B.brass, 8, { 0, 0, 0 }, {}, false);
            const V3 o { 0, 0, 1.61f };
            const float whirl = t.hit < 1.3f ? kTau * (1 - (1 - t.hit / 1.3f) * (1 - t.hit / 1.3f) * (1 - t.hit / 1.3f)) : 0.0f;
            const float fm = clampf (0.55f * t.d[3] + 0.22f * t.lv * (0.5f + 0.5f * t.osc (0.8)));
            const float a = kTau * t.ph (0.085), beads = kTau * t.ph (0.17);
            const M3 Ro = RZ (std::sin (a) * 0.5f + whirl) * RY ((14 + 30 * (t.d[0] - 0.67f)) * kDeg - 0.9f * fm) * RX (72 * kDeg);
            const M3 Ri = RZ (-std::sin (a) * 0.7f - whirl) * RY (-24 * kDeg + 0.9f * fm) * RX (mix (28, 62, fm) * kDeg);
            auto ringWith = [&] (const M3& R, float rad, float th, const Mat& m, float phase, const Mat& bead)
            {
                c.hoop (o, R, rad, th, m);
                const float s = 1 + 0.12f * t.lv + 0.18f * t.env (3);
                for (int i = 0; i < 3; ++i)
                {
                    const float q = i * kTau / 3 + phase;
                    c.lathe ({ rn (0.001f, -0.15f * s), rn (0.13f * s, 0), rn (0.001f, 0.15f * s) }, bead, 8, o + R * V3 { rad * std::cos (q), rad * std::sin (q), 0 }, {}, false);
                }
            };
            ringWith (Ro, 1.10f, 0.082f, t.accent, beads + whirl, t.glow);
            ringWith (Ri, 0.80f, 0.070f, B.brass, -beads - whirl, B.white);
            const float g = 1 + 0.25f * t.d[4] + 0.10f * t.lv + 0.22f * t.env (3.5f);
            const V3 at = o + V3 { 0, 0, 0.05f * t.osc (0.21) };
            c.lathe ({ rn (0.001f, -0.40f * g), rn (0.30f * g, -0.08f), rn (0.001f, 0.46f * g) }, t.hit < 0.45f || fm > 0.75f ? B.white : B.bone, 6, at, RZ (kTau * t.ph (0.11) + whirl), false);
        }

        // Witness: a wax-cylinder recorder. The two collars are Start and End; the needle plays between them
        inline void witness (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            const float start = -0.80f + 1.60f * t.d[0], end = -0.80f + 1.60f * t.d[1];
            const float speed = t.d[2] * 8 - 4;                        // -4 .. 4; 1 is as recorded
            const float turnRate = 0.16f * clampf (std::fabs (speed), 0.15f, 3.0f), turn = kTau * t.ph (turnRate) * (speed < 0 ? -1.0f : 1.0f);
            const float playRate = 0.28f * clampf (std::fabs (speed), 0.25f, 3.0f);
            float along = t.hit * playRate < 1 ? t.hit * playRate : t.ph (playRate * 0.8);
            if (speed < 0) along = 1 - along;
            const float head = mix (start, end, along);
            const float lo = std::min (start, end), hi = std::max (start, end);
            const float bob = (0.012f + 0.03f * t.lv) * t.osc (5.5);
            const V3 tip { head, -0.02f, 1.33f + bob };
            const M3 axis = RX (38 * kDeg) * RY (34 * kDeg);
            const V3 h0 { 0.55f, 0.62f, 1.55f };
            const V3 crank { 1.5f, -0.3f * std::cos (turn), 0.9f + 0.3f * std::sin (turn) };
            const float puff = clampf (std::max (t.lv, t.env (2.5f)));
            if (! t.after)
            {
                c.box ({ 0, 0, 0.22f }, { 2.7f, 1.1f, 0.4f }, B.wood);
                c.box ({ 0, -0.555f, 0.22f }, { 2.3f, 0.02f, 0.22f }, B.verd);
                for (float x : { -1.12f, 1.12f }) c.box ({ x, 0, 0.68f }, { 0.16f, 0.5f, 0.58f }, B.brass);
                c.lathe ({ rn (0.42f, 0), rn (0.42f, 2.0f) }, B.wax, 48, { -1.0f, 0, 0.9f }, RY (90 * kDeg));
                for (float x : { start, end })
                {
                    c.hoop ({ x, 0, 0.9f }, RY (90 * kDeg), 0.47f, 0.055f, t.accent, 8);
                    c.box ({ x, 0, 1.43f }, { 0.11f, 0.11f, 0.20f }, t.accent);
                }
                c.tube ({ { 0.2f, 0.62f, 0.42f }, { 0.2f, 0.55f, 1.70f }, { head, 0.25f, 1.72f }, tip + V3 { 0, 0, 0.12f } }, 0.045f, B.iron);
                c.lathe ({ rn (0.001f, 0), rn (0.12f, 0.16f), rn (0.12f, 0.22f) }, t.glow, 16, tip);
                const float s = 1 + 0.10f * t.env (5) + 0.05f * t.lv * t.osc (3.1);
                c.lathe ({ rn (0.07f, 0), rn (0.11f, 0.35f), rn (0.28f * s, 0.70f), rn (0.62f * s, 0.95f) }, B.brass, 32, h0, axis, true, false);
                c.tube ({ { 0.2f, 0.55f, 1.55f }, h0 }, 0.06f, B.brass);
                c.tube ({ { 1.2f, 0, 0.9f }, { 1.5f, 0, 0.9f }, crank }, 0.05f, B.iron);
                c.lathe ({ rn (0.09f, 0), rn (0.09f, 0.22f) }, B.bone, 16, crank, RY (90 * kDeg));
                return;
            }
            const M3 side = RY (90 * kDeg);
            for (int i = 0; i < 16; ++i) c.wave ({ -0.9f + 0.12f * i, 0, 0.9f }, 0.428f, i % 5 == 0 ? t.mainBand (B.bone) : t.mainBand (B.dark), 0.010f, side);
            const float tu = turn * 2.0f;
            for (int i = 0; i < 22; ++i)                                                   // marks on the wax, so that you can see it turn
            {
                const float f = i * 0.618f - std::floor (i * 0.618f), x = -0.86f + f * 1.72f, a = i * 2.4f + tu;
                V3 p[3];
                for (int k = 0; k < 3; ++k) { const float d = k * 0.16f; p[k] = { x + 0.05f * std::sin ((float) i), 0.436f * std::cos (a + d), 0.9f + 0.436f * std::sin (a + d) }; }
                c.stroke (p, 3, 0.036f, x > lo && x < hi ? t.mainBand (t.glow) : t.mainBand (B.brass), false, 1, false, 0.02f);
            }
            for (int j = 0; j < 2; ++j)
            {
                const float f = t.ph (puff > 0.05f ? 1.4 : 0.35, j / 2.0);
                c.wave (h0 + axis * V3 { 0, 0, 1.0f + 0.3f * f }, 0.4f + 0.22f * f, t.mainBand (B.white), (0.010f + 0.016f * puff) * (1 - f), axis);
            }
        }

        // Legion: a turntable of 32 tokens in four families and the chosen one's piece in the middle; a strike spins it a step
        inline void legion (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            const int model = std::max (0, t.option);
            const int pick = model % 4;
            const float spun = t.hit < 0.7f ? (1 - t.hit / 0.7f) * (1 - t.hit / 0.7f) * (1 - t.hit / 0.7f) : 0.0f;
            // at rest a token of the chosen family stands at the front; Colour turns the table from there
            const float rest = -kTau * (8 * pick + 3 - 3.5f) / 32 + (t.d[0] - 0.5f) * kTau * 0.6f + 0.07f * t.osc (0.13);
            const float turn = rest + 0.03f * t.lv * t.osc (2.2) - spun * kTau / 4;
            const Mat* fam[4] = { &t.accent, &B.woad, &B.brass, &B.verd };
            constexpr int N = 32;
            // the token of the picked family nearest the front
            int chosen = -1; float best = 1.0e9f;
            float ang[N];
            for (int i = 0; i < N; ++i)
            {
                ang[i] = kTau * (i + 0.5f - 4) / N - kPi / 2 + turn;
                const float off = std::fabs (std::remainder (ang[i] - turn + rest + kPi / 2, kTau));
                if ((i / 8) % 4 == pick && off < best) { best = off; chosen = i; }
            }
            const float lift = clampf (0.55f + 0.1f * t.osc (0.3) + 0.45f * t.lv + 0.6f * t.pop (0.1f, 2.0f) - spun);
            if (! t.after)
            {
                c.lathe ({ rn (1.66f, 0), rn (1.66f, 0.24f), rn (1.56f, 0.30f) }, B.wood, 48, { 0, 0, 0 });
                c.lathe ({ rn (0.62f, 0.30f), rn (0.62f, 0.44f) }, B.dark, 32, { 0, 0, 0 });
                for (int i = 0; i < N; ++i)
                {
                    const bool is = i == chosen;
                    const float x = 1.34f * std::cos (ang[i]), y = 1.34f * std::sin (ang[i]);
                    const float z = 0.44f + (is ? 0.42f * lift : 0.0f) + 0.035f * t.lv * std::max (0.0f, t.osc (2.0, i * 0.19)), big = 1 + (is ? 0.75f * lift : 0.0f);
                    const Mat& m = *fam[(i / 8) % 4];
                    c.lathe ({ rn (0.095f * big, -0.14f * big), rn (0.085f * big, 0.08f * big), rn (0.04f * big, 0.14f * big) }, m, 8, { x, y, z }, {}, false);
                    c.lathe ({ rn (0.001f, -0.085f * big), rn (0.085f * big, 0), rn (0.001f, 0.085f * big) }, m, 8, { x, y, z + 0.22f * big }, {}, false);
                }
                const Mat& m = *fam[pick];
                const float g = 0.55f + 0.45f * clampf (0.55f * t.d[2] + 0.35f + 0.3f * t.lv + 0.4f * t.env (3) - spun);
                const M3 spin = RZ (kTau * t.ph (0.09) + t.d[1] * kPi - spun * kPi);
                auto L = [&] (std::initializer_list<Ring> prof, int n)
                {
                    Ring q[8]; int k = 0;
                    for (const Ring& r : prof) q[k++] = rn (std::max (0.001f, r.rx * (0.4f + 0.6f * g)), 0.44f + (r.h - 0.44f) * g);
                    c.lathe (q, k, m, n, { 0, 0, 0 }, spin, false);
                };
                if (pick == 0) { L ({ rn (0.30f, 0.44f), rn (0.20f, 0.75f), rn (0.13f, 1.35f) }, 6); L ({ rn (0.001f, 1.30f), rn (0.36f, 1.72f), rn (0.001f, 2.30f) }, 6); }
                else if (pick == 1) { L ({ rn (0.46f, 0.44f), rn (0.38f, 0.62f), rn (0.30f, 1.20f), rn (0.20f, 1.55f), rn (0.001f, 1.66f) }, 16); L ({ rn (0.001f, 1.66f), rn (0.12f, 1.80f), rn (0.001f, 1.95f) }, 8); }
                else if (pick == 2) { for (int k = 0; k < 4; ++k) L ({ rn (0.40f - 0.07f * k, 0.44f + 0.36f * k), rn (0.40f - 0.07f * k, 0.70f + 0.36f * k) }, 4); }
                else { L ({ rn (0.20f, 0.44f), rn (0.10f, 0.70f), rn (0.10f, 1.10f) }, 6); L ({ rn (0.001f, 1.02f), rn (0.34f, 1.20f), rn (0.46f, 1.55f), rn (0.34f, 1.90f), rn (0.001f, 2.08f) }, 12); }
                return;
            }
            const float q = chosen < 0 ? -kPi / 2 : ang[chosen];
            c.wave ({ 1.34f * std::cos (q), 1.34f * std::sin (q), 0.34f }, 0.24f, t.mainBand (B.white), 0.034f * lift);
        }

        // ------------------------------------------------------------------------------------------------------ the effect toys
        inline M3 about (V3 k, float a)                      // a turn of `a` about the unit axis k
        {
            const float ca = std::cos (a), sa = std::sin (a), o = 1 - ca;
            return { { ca + k.x * k.x * o, k.x * k.y * o - k.z * sa, k.x * k.z * o + k.y * sa },
                     { k.y * k.x * o + k.z * sa, ca + k.y * k.y * o, k.y * k.z * o - k.x * sa },
                     { k.z * k.x * o - k.y * sa, k.z * k.y * o + k.x * sa, ca + k.z * k.z * o } };
        }

        // the drive's curve as a picture: a sine of -1..1 pushed by g through the chosen type (Tape .. Crush)
        inline float driveShape (int type, float s, float d)
        {
            const float g = 1 + 4 * d, x = s * g, top = 1 - std::exp (-g);
            switch (type)
            {
                case 1: return x > 0 ? (1 - std::exp (-x)) / top : -0.6f * (1 - std::exp (x / 0.6f)) / top;                  // Tube
                case 2: return x / std::sqrt (1 + x * x) * std::sqrt (1 + g * g) / g;                                         // Transformer
                case 3: { const float c = clampf (x, -1.5f, 1.5f); return c - 0.1481f * c * c * c; }                         // Soft clip
                case 4: return clampf (x, -1, 1);                                                                             // Hard clip
                case 5: return x > 0 ? (1 - std::exp (-x)) / top : -0.3f * (1 - std::exp (4 * x));                            // Diode
                case 6: return std::sin (x * 1.3f);                                                                           // Fold
                case 7: return 2 * std::fabs (std::tanh (x)) / std::tanh (g) - 1;                                             // Rectify
                case 8: return clampf (4 * x + 0.35f, -1, 1);                                                                 // Fuzz
                case 9: { const float q = 1 + (1 - d) * 5; return std::floor (s * q + 0.5f) / q; }                           // Crush
                default: return std::tanh (x) / std::tanh (g);                                                                // Tape
            }
        }

        // Drive: a furnace with a valve wheel; the wave over it is bent by the chosen curve as the drive goes up
        inline void drive (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            const float d = clampf (t.d[0] * 1.25f + 0.12f * t.lv + 0.3f * t.env (3));
            const V3 wheel { 1.18f, -0.55f, 0.80f };
            const float turn = t.d[0] * kTau + 0.10f * t.osc (0.17) + 0.06f * t.lv * t.osc (2.7);
            if (! t.after)
            {
                c.lathe ({ rn (0.86f, 0.02f), rn (0.80f, 0.25f), rn (0.74f, 1.05f), rn (0.58f, 1.45f), rn (0.30f, 1.70f), rn (0.001f, 1.76f) }, B.iron, 16, { 0, 0, 0 }, {}, false);
                c.hoop ({ 0, 0, 0.26f }, {}, 0.81f, 0.05f, B.brass, 8);
                c.hoop ({ 0, 0, 1.02f }, {}, 0.75f, 0.06f, B.madder, 8);
                c.tube ({ { 0.3f, 0.35f, 1.5f }, { 0.45f, 0.45f, 2.0f } }, 0.13f, B.dark, 12);
                c.box ({ 0, -0.78f, 0.62f }, { 0.82f, 0.12f, 0.66f }, B.dark);
                c.lathe ({ rn (0.41f, 0), rn (0.41f, 0.12f) }, B.dark, 24, { 0, -0.72f, 0.95f }, RX (90 * kDeg));
                for (int k = 0; k < 3; ++k)
                {
                    const float dx = (k - 1) * 0.22f;
                    const float h = (0.20f + 0.55f * d) * (k == 1 ? 1.15f : 0.9f) * (1 + (0.07f + 0.10f * t.lv) * t.osc (2.6, k * 0.3) + 0.05f * t.osc (4.3, k * 0.7) + 0.35f * t.env (4));
                    for (int inner = 0; inner < 2; ++inner)
                    {
                        const float s = inner ? 0.55f : 1.0f;
                        c.lathe ({ rn (0.001f, 0), rn (0.13f * s, 0.10f * h), rn (0.16f * s, 0.26f * h * s), rn (0.09f * s, 0.55f * h * s), rn (0.001f, h * s) },
                                 inner ? B.white : t.glow, 20, { dx, -0.86f - (inner ? 0.14f : 0.0f), 0.34f });
                    }
                }
                c.box ({ 0, -0.90f, 0.28f }, { 0.96f, 0.18f, 0.10f }, B.brass);
                c.tube ({ { 0.70f, -0.35f, 0.80f }, wheel }, 0.08f, B.brass);
                c.hoop (wheel, RX (90 * kDeg), 0.36f, 0.065f, t.accent, 10);
                for (int k = 0; k < 3; ++k)
                {
                    const float a = turn + kTau * k / 3;
                    c.tube ({ wheel, wheel + V3 { 0.34f * std::cos (a), 0, 0.34f * std::sin (a) } }, 0.04f, t.accent, 8);
                }
                c.ball (wheel + V3 { 0, -0.08f, 0 }, 0.09f, 0.09f, 0.09f, B.bone);
                return;
            }
            V3 p[91];
            const float phase = t.ph (0.55);
            for (int i = 0; i <= 90; ++i)
            {
                const float s = std::sin (kTau * (i / 30.0f - phase));
                p[i] = { -1.5f + 3.0f * i / 90, 0.2f, 2.38f + 0.22f * (0.82f + 0.24f * t.lv) * clampf (driveShape (t.option, s, d), -1, 1) };
            }
            c.stroke (p, 91, 0.084f, t.mainBand (t.glow));
        }

        // Chorus: three robed singers who step apart as Depth goes up and sway at Rate
        inline void chorus (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            const float depth = t.d[2], rate = 0.22f + 0.85f * t.d[1], loud = clampf (std::max (t.lv, t.env (2.2f)));
            for (int k = 0; k < 3; ++k)
            {
                const float ph = kTau * t.ph (rate, k / 3.0);
                const float sway = k == 1 ? 0.05f * std::sin (ph) : (0.05f + 0.15f * depth + 0.06f * t.lv) * std::sin (ph);
                const float age = t.hit - 0.04f * k;
                const float hop = age > 0 && age < 0.36f ? 0.20f * std::sin (age / 0.36f * kPi) : 0.0f;
                const float x = (k - 1) * (0.66f + 0.48f * depth) + sway, y = k == 1 ? 0.25f : -0.12f;
                const float z = 0.05f * std::max (0.0f, std::sin (ph * 2)) * (0.5f + t.lv) + (k == 1 ? 0.20f : 0.0f) + hop;
                if (! t.after)
                {
                    const Mat& robe = k == 1 ? t.accent : k == 0 ? B.madder : B.woad;
                    if (k == 1) c.lathe ({ rn (0.46f, 0), rn (0.40f, 0.22f) }, B.wood2, 24, { x, y, 0 });
                    c.lathe ({ rn (0.46f, 0.02f), rn (0.34f, 0.45f), rn (0.22f, 0.92f), rn (0.10f, 1.02f) }, robe, 10, { x, y, z }, {}, false);
                    c.ball ({ x, y, z + 1.20f }, 0.25f, 0.25f, 0.27f, B.bone);
                    c.lathe ({ rn (0.30f, 0.98f), rn (0.34f, 1.22f), rn (0.24f, 1.50f), rn (0.001f, 1.74f) }, robe, 13, { x, y + 0.15f, z }, {}, false);
                    const bool blink = t.ph (1.0 / 4.7, k * 0.37) < 0.035f;
                    for (float s : { -1.0f, 1.0f }) c.ball ({ x + s * 0.09f, y - 0.245f, z + 1.24f }, 0.038f, 0.03f, blink ? 0.012f : 0.047f, B.dark);
                    const float open = 0.045f + 0.012f * t.osc (0.4, k / 3.0) + 0.075f * t.lv * std::max (0.0f, t.osc (2.0, k / 3.0)) + 0.08f * t.pop (0.05f, 3.0f);
                    c.ball ({ x, y - 0.245f, z + 1.07f }, 0.06f, 0.03f, open, B.dark);
                }
                // notes: a lazy one each, and quicker ones over them while the effect sounds
                for (int fast = 0; fast < 2; ++fast)
                {
                    if (fast && loud < 0.06f) break;
                    const float f = fast ? t.ph (0.95, k / 3.0 + 0.5) : t.ph (0.24, k / 3.0);
                    if (f >= 0.9f) continue;
                    const float s = std::min (1.0f, 0.35f + f * 5) * std::min (1.0f, (0.9f - f) * 6) * (fast ? 0.7f + 0.3f * loud : 1.0f);
                    const float nx = x + (fast ? -0.30f : 0.22f) + 0.12f * std::sin (f * 6), nz = z + 1.70f + 0.62f * f, ny = y - 0.2f;
                    if (! t.after) c.ball ({ nx, ny, nz }, 0.085f * s, 0.05f * s, 0.062f * s, t.glow);
                    else
                    {
                        const V3 stem[3] = { { nx + 0.07f * s, ny, nz }, { nx + 0.07f * s, ny, nz + 0.28f * s }, { nx + 0.17f * s, ny, nz + 0.20f * s } };
                        c.stroke (stem, 3, 0.044f * s, t.mainBand (t.glow), true);
                    }
                }
            }
        }

        // Transient: a hammer on an anvil. Attack is how hard it falls (and the burst), Sustain how long the sparks live
        inline void transient (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            const float power = 0.3f + 0.7f * t.d[0];
            const float calm = clampf (1 - t.lv * 10) * sm (t.hit - 1.5f);
            const float beat = t.ph (1.0 / 4.5) * 4.5f;                          // left alone, a light tap now and then
            const float since = t.hit - 0.09f, life = 0.35f + 0.65f * t.d[1];
            const V3 G { 1.75f, -0.45f, 0.85f }, C { 0.22f, -0.28f, 1.50f }, dv = C - G;
            if (! t.after)
            {
                c.lathe ({ rn (0.60f, 0.02f), rn (0.52f, 0.55f), rn (0.56f, 0.62f) }, B.wood, 14, { 0, 0, 0 }, {}, false);
                c.hoop ({ 0, 0, 0.30f }, {}, 0.57f, 0.055f, B.madder, 8);
                c.box ({ -0.05f, 0, 0.74f }, { 0.80f, 0.52f, 0.24f }, B.iron);
                c.box ({ -0.05f, 0, 0.96f }, { 0.46f, 0.40f, 0.22f }, B.iron);
                c.box ({ 0, 0, 1.19f }, { 1.20f, 0.56f, 0.26f }, B.steel);
                c.lathe ({ rn (0.14f, 0), rn (0.09f, 0.25f), rn (0.001f, 0.60f) }, B.steel, 14, { -0.60f, 0, 1.19f }, RY (-90 * kDeg));
                float pull = 0.13f + 0.025f * t.osc (0.25) + 0.16f * t.lv * std::max (0.0f, t.osc (2.2));
                const float tap = beat < 0.45f ? 0.30f * sm (beat / 0.45f) : beat < 0.55f ? 0.43f * (1 - (beat - 0.45f) * (beat - 0.45f) * 100) - 0.13f
                                : beat < 1.1f ? -0.13f * (1 - sm ((beat - 0.55f) / 0.55f)) : 0.0f;
                pull += tap * calm;
                if (t.hit < 0.09f) pull = power * (1 - (t.hit / 0.09f) * (t.hit / 0.09f));
                else if (t.hit < 0.26f) pull = 0.20f * power * std::sin (kPi * (t.hit - 0.09f) / 0.17f);
                else if (t.hit < 0.7f) pull *= sm ((t.hit - 0.26f) / 0.44f);
                const M3 Q = about (unit (cross (dv, { 0, 0, 1 })), 0.95f * pull);
                const V3 head = G + Q * dv;
                c.tube ({ G, head }, 0.065f, B.wood);
                c.box (head, { 0.30f, 0.34f, 0.46f }, B.dark, RY (0.95f * pull + 0.25f));
                c.ball (head + Q * V3 { 0, 0, 0.25f }, 0.10f, 0.10f, 0.06f, t.accent);
                return;
            }
            auto sparks = [&] (float k, float strength, int count)
            {
                for (int i = 0; i < count; ++i)
                {
                    const float a = kTau * (i + 0.5f) / count, r = (0.25f + (0.55f + 1.05f * strength) * k) * (i % 2 ? 1.0f : 0.7f);
                    const V3 p { r * std::cos (a), -0.35f, 1.40f + r * std::sin (a) * 0.85f };
                    if (p.z < 0.25f) continue;
                    const float size = (0.05f + 0.09f * strength) * (1 - k);
                    const V3 along { std::cos (a) * size * 1.8f, 0, std::sin (a) * size * 1.5f };
                    const V3 line[2] = { p - along, p + along };
                    c.stroke (line, 2, size * 1.1f, t.mainBand (i % 3 ? t.glow : B.white), false, 1, false, 0.05f);
                }
            };
            if (since > 0 && since < life) sparks (since / life, power, (int) (6 + 12 * power));
            else if (calm > 0 && beat > 0.55f && beat < 1.0f) sparks ((beat - 0.55f) / 0.45f, 0.22f * calm, 8);
        }

        // EQ: eight mushrooms under a response curve. The first two bands (freq, gain) raise and lower their part of the row
        inline void eq (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            static const float base[8] = { 0.82f, 0.92f, 0.80f, 0.86f, 0.90f, 0.98f, 0.84f, 0.72f };
            const float p1 = t.d[0] * 7, g1 = (t.d[1] - 0.5f) * 1.8f, p2 = t.d[3] * 7, g2 = (t.d[4] - 0.5f) * 1.8f;
            V3 top[8];
            for (int i = 0; i < 8; ++i)
            {
                const float x = -1.33f + 0.38f * i, y = i % 2 ? -0.18f : 0.14f;
                float h = base[i] + g1 * std::exp (-(i - p1) * (i - p1) / 0.9f) + g2 * std::exp (-(i - p2) * (i - p2) / 0.9f);
                h += 0.035f * t.osc (0.27, -i * 0.13) + t.lv * 0.17f * t.osc (1.3 + 0.23 * i, i * 0.37);
                const float age = t.hit - i * 0.045f;
                if (age > 0 && t.hit < 2) h += 0.26f * std::exp (-age * 6) * std::sin (std::min (age * 14.0f, kPi));
                h = clampf (h, 0.18f, 1.95f);
                top[i] = { x, y, h + 0.42f };
                if (t.after) continue;
                c.lathe ({ rn (0.11f, 0.02f), rn (0.075f, h * 0.5f), rn (0.085f, h) }, B.bone, 12, { x, y, 0 });
                c.lathe ({ rn (0.001f, h - 0.02f), rn (0.21f, h - 0.02f), rn (0.20f, h + 0.10f), rn (0.12f, h + 0.21f), rn (0.001f, h + 0.25f) }, i % 2 ? B.leather : t.accent, 16, { x, y, 0 });
                static const float spot[3][2] = { { -2.0f, 0.11f }, { -0.9f, 0.08f }, { -1.45f, 0.19f } };
                for (const auto& s : spot)
                {
                    const float rr = s[1] < 0.15f ? 0.20f : 0.135f;
                    c.ball ({ x + rr * std::cos (s[0]), y + rr * std::sin (s[0]), h + s[1] }, 0.033f, 0.033f, 0.033f, B.white);
                }
                c.ball (top[i], 0.055f, 0.055f, 0.055f, B.white);
            }
            if (! t.after) return;
            V3 p[72];
            int n = 0;
            for (int i = 0; i < 7; ++i)
            {
                const V3 p0 = top[std::max (0, i - 1)], a = top[i], b = top[i + 1], p3 = top[std::min (7, i + 2)];
                for (int j = 0; j < 10; ++j)
                {
                    const float s = j / 10.0f;
                    p[n++] = (a * 2 + (b - p0) * s + (p0 * 2 - a * 5 + b * 4 - p3) * (s * s) + (a * 3 - p0 - b * 3 + p3) * (s * s * s)) * 0.5f;
                }
            }
            p[n++] = top[7];
            c.stroke (p, n, 0.060f, t.mainBand (t.glow), false, 1, false, 0.02f);
        }

        // Compressor: a blob in a screw press. Threshold and Ratio bring the plate down on it
        inline void compressor (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            const float slam = t.pop (0.07f, 3.0f);
            const float press = clampf ((1 - t.d[0]) * 0.75f + 0.16f * t.d[1] + t.lv * (0.16f + 0.34f * t.d[1]) * (0.75f + 0.25f * t.osc (1.3)) + 0.6f * slam + 0.025f * t.osc (0.19));
            const float plate = 1.86f - 0.98f * press;
            const float natural = 0.84f + 0.09f * std::fabs (t.osc (0.36)) + 0.50f * t.lv * std::fabs (t.osc (1.05)) + 0.45f * t.pop (0.03f, 8.0f);
            const float hgt = std::max (0.2f, std::min (natural, plate - 0.2f)), R = 0.52f * std::sqrt (1.05f / hgt);
            const float ez = 0.18f + hgt * 0.60f, fy = -R * 0.85f * 0.97f;
            const bool squint = hgt < 0.80f, blink = ! squint && t.ph (1.0 / 4.3) < 0.035f;
            const float turn = press * kTau * 1.25f;
            if (! t.after)
            {
                c.lathe ({ rn (1.05f, 0.02f), rn (1.05f, 0.18f) }, B.wood2, 24, { 0, 0, 0 });
                for (float x : { -1.05f, 1.05f }) c.box ({ x, 0.1f, 1.2f }, { 0.22f, 0.32f, 2.3f }, B.wood);
                c.box ({ 0, 0.1f, 2.32f }, { 2.45f, 0.40f, 0.24f }, B.wood2);
                c.ball ({ 0, 0, 0.18f + hgt / 2 }, R, R * 0.85f, hgt / 2, t.accent);
                if (! squint && ! blink) for (float s : { -1.0f, 1.0f }) c.ball ({ s * 0.19f, fy + 0.02f, ez }, 0.065f, 0.05f, 0.085f, B.dark);
                c.ball ({ 0, -R * 0.85f * 0.98f, ez - 0.17f }, squint ? 0.12f : 0.08f, 0.03f, squint ? 0.025f : 0.05f, B.dark);
                c.lathe ({ rn (0.80f, plate), rn (0.80f, plate + 0.16f) }, B.iron, 24, { 0, 0, 0 });
                c.hoop ({ 0, 0, plate + 0.08f }, {}, 0.81f, 0.045f, B.brass, 8);
                c.tube ({ { 0, 0, plate + 0.16f }, { 0, 0, 2.54f } }, 0.09f, B.steel, 14);
                const float a = turn - 2.2f;
                const V3 e { 0.62f * std::cos (a), 0.62f * std::sin (a), 2.54f }, f { -e.x, -e.y, e.z };
                c.tube ({ f, e }, 0.055f, B.brass);
                c.ball (e, 0.11f, 0.11f, 0.11f, B.bone);
                c.ball (f, 0.11f, 0.11f, 0.11f, B.bone);
                return;
            }
            for (float s : { -1.0f, 1.0f })
            {
                if (squint) { const V3 p[3] = { { s * 0.30f, fy, ez + 0.06f }, { s * 0.12f, fy - 0.02f, ez }, { s * 0.30f, fy, ez - 0.06f } }; c.stroke (p, 3, 0.052f, t.mainBand (B.dark)); }
                else if (blink) { const V3 p[2] = { { s * 0.13f, fy - 0.03f, ez }, { s * 0.25f, fy - 0.03f, ez } }; c.stroke (p, 2, 0.04f, t.mainBand (B.dark)); }
            }
            for (float z = plate + 0.26f; z < 2.18f; z += 0.13f)                        // the screw's thread
            {
                V3 p[21];
                for (int i = 0; i <= 20; ++i) p[i] = { 0.11f * std::cos (kTau * i / 20 + turn), 0.11f * std::sin (kTau * i / 20 + turn), z + 0.10f * i / 20 };
                c.stroke (p, 21, 0.044f, t.mainBand (B.dark), false, 1, false, 0.01f);
            }
        }

        // Tape stop: two reels and a loop of tape. A strike stops it (Stop time, Curve), holds it and lets it run up again
        inline void tapestop (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            const float stop = 0.25f + 1.3f * t.d[0], hold = 0.15f + 0.9f * t.d[1], start = 0.2f + 0.7f * t.d[2], bend = std::pow (2.0f, (t.d[3] - 0.5f) * 2);
            // the speed now, and how much running time the stop has cost
            float speed = 1, lost = 0;
            {
                const float h = t.hit;
                const float u = clampf (h / stop);
                auto slow = [&] (float x) { return 1 - sm (std::pow (x, bend)); };
                float cost = 0;
                for (int i = 0; i < 12; ++i) cost += 1 - slow (u * (i + 0.5f) / 12);
                lost = cost / 12 * u * stop;
                if (h < stop) speed = slow (u);
                else if (h < stop + hold) { speed = 0; lost += h - stop; }
                else
                {
                    const float v = clampf ((h - stop - hold) / start);
                    speed = sm (v); lost += hold + start * (v - v * v * v + 0.5f * v * v * v * v);
                }
            }
            const double run = t.time - lost;
            auto frac = [] (double v) { return (float) (v - std::floor (v)); };
            const float angle = -kTau * frac (run * 0.28), phase = kTau * frac (run * 1.1);
            const float sag = 0.26f * (1 - speed);
            if (! t.after)
            {
                c.box ({ 0, 0.25f, 0.98f }, { 2.85f, 0.40f, 1.86f }, B.wood);
                c.box ({ 0, 0.04f, 1.00f }, { 2.60f, 0.06f, 1.64f }, B.woad);
                for (float x : { -0.70f, 0.70f })
                {
                    const V3 o { x, -0.10f, 1.28f };
                    c.lathe ({ rn (0.56f, 0), rn (0.56f, 0.08f) }, B.steel, 32, o, RX (90 * kDeg), false);
                    const float wound = x < 0 ? 0.42f : 0.34f;
                    c.lathe ({ rn (wound, 0), rn (wound, 0.02f) }, B.wax, 32, o + V3 { 0, -0.085f, 0 }, RX (90 * kDeg), false);
                    for (int k = 0; k < 3; ++k)
                    {
                        const float a = angle + kTau * k / 3;
                        c.ball (o + V3 { 0.26f * std::cos (a), -0.12f, 0.26f * std::sin (a) }, 0.13f, 0.02f, 0.13f, B.dark);
                    }
                    c.ball (o + V3 { 0, -0.13f, 0 }, 0.11f, 0.06f, 0.11f, t.accent);
                }
                c.box ({ 0, -0.14f, 0.34f }, { 0.34f, 0.16f, 0.22f }, t.accent);
                for (float x : { -0.95f, 0.95f }) c.ball ({ x, -0.16f, 0.50f }, 0.09f, 0.07f, 0.09f, B.iron);
                return;
            }
            const V3 tape[7] = { { -1.12f, -0.16f, 1.12f }, { -0.95f, -0.19f, 0.50f }, { -0.40f, -0.21f, 0.38f - sag * 0.5f }, { 0, -0.24f, 0.36f - sag * 0.2f },
                                 { 0.40f, -0.21f, 0.38f - sag * 0.5f }, { 0.95f, -0.19f, 0.55f }, { 1.01f, -0.16f, 1.10f } };
            c.stroke (tape, 7, 0.088f, t.mainBand (B.brass), false, 1, false, 0.06f);
            V3 p[121];
            const float amp = std::min (1.12f, 0.86f + 0.3f * t.lv);
            for (int k = 0; k <= 120; ++k)
                p[k] = { -1.45f + 2.9f * k / 120, 0.15f, 2.38f + 0.22f * speed * amp * std::sin (k / 120.0f * kTau * (0.6f + 3.4f * speed) - phase) };
            c.stroke (p, 121, 0.080f, t.mainBand (t.glow));
        }

        // Delay: a source bell and three smaller echoes. Time 1 spaces them (and delays each), Level 1 is how loud the echoes are
        inline void delay (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            const float time1 = t.d[0], level = 0.4f + 0.6f * t.d[1];
            const float gap = 0.62f + 0.36f * time1, step = 0.09f + 0.30f * time1;
            const float calm = clampf (1 - t.lv * 10) * sm (t.hit - 2.0f);
            if (! t.after)
            {
                c.box ({ 0, 0.2f, 2.30f }, { 3.5f, 0.24f, 0.18f }, B.wood2);
                for (float x : { -1.72f, 1.72f }) c.box ({ x, 0.2f, 1.15f }, { 0.18f, 0.26f, 2.3f }, B.wood, RY (-x * 0.03f));
            }
            float amp = 1;
            for (int k = 0; k < 4; ++k, amp *= level)
            {
                const float s = (0.98f - 0.17f * k) * (k ? 0.86f + 0.16f * t.d[1] : 1.0f), x = -1.14f + gap * k * (1 - 0.05f * k);
                const float loud = amp * (1 - 0.1f * k);
                float swing = 0.03f * t.osc (0.24, -k * 0.12) + 0.09f * t.lv * amp * t.osc (1.07, -k * step * 1.07), ringing = -1, strength = 0;
                const float since = t.hit - k * step;
                if (since > 0 && since < 4)
                {
                    swing += 0.50f * loud * std::exp (-since * 1.7f) * std::sin (kTau * 1.07f * since);
                    if (since < 0.67f) { ringing = since / 0.67f; strength = loud; }
                }
                const float soft = t.ph (1.0 / 6.0) * 6.0f - 0.2f - k * step;                  // left alone, a soft ping runs along them
                if (soft > 0 && calm > 0)
                {
                    swing += 0.16f * loud * calm * std::exp (-soft * 1.7f) * std::sin (kTau * 1.07f * soft);
                    if (soft < 0.67f && ringing < 0) { ringing = soft / 0.67f; strength = 0.6f * calm * loud; }
                }
                if (ringing < 0 && t.lv > 0.05f) { ringing = t.ph (0.9, -k * step * 0.9); strength = t.lv * loud; }
                const M3 R = RY (swing);
                const V3 P { x, 0.1f, 2.2f };
                const float drop = 0.50f + 0.07f * k;
                auto at = [&] (float z) { return P + R * V3 { 0, 0, z * s - drop }; };
                if (! t.after)
                {
                    const Mat& m = k == 0 ? t.accent : k % 2 ? B.steel : B.brass;
                    c.lathe ({ rn (0.62f * s, -1.0f * s - drop), rn (0.53f * s, -0.91f * s - drop), rn (0.41f * s, -0.62f * s - drop), rn (0.34f * s, -0.20f * s - drop),
                               rn (0.30f * s, 0.10f * s - drop), rn (0.19f * s, 0.28f * s - drop), rn (0.001f, 0.33f * s - drop) }, m, 28, P, R);
                    c.tube ({ P, at (0.30f) }, 0.035f, B.iron);
                    c.hoop (at (-0.90f), R, 0.53f * s, 0.030f, B.dark, 6);
                    c.ball (at (-1.08f), 0.10f * s, 0.10f * s, 0.10f * s, ringing >= 0 && strength > 0.1f ? t.glow : B.dark);
                }
                else if (ringing >= 0 && strength > 0)
                {
                    const V3 mid { x, -0.25f, 2.2f - drop - 0.5f * s };
                    for (float a : { 0.0f, kPi })
                        c.wave (mid, (0.55f + 0.35f * ringing) * s + 0.05f, t.mainBand (t.glow), 0.034f * (1 - ringing) * std::min (1.0f, 0.35f + strength), RX (kPi / 2), a - 0.55f, a + 0.55f);
                }
            }
        }

        // Grain: a mill that throws grains. Size and Density set them, Scatter how far they fly, Reverse sends some back
        inline void grain (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            const float busy = clampf (0.45f + 0.9f * std::max (t.lv, t.env (2.0f)));
            const float amount = std::max (0.08f, (0.2f + 0.8f * t.d[1]) * busy);
            const float whirl = t.hit < 1.3f ? kTau * (1 - (1 - t.hit / 1.3f) * (1 - t.hit / 1.3f) * (1 - t.hit / 1.3f)) : 0.0f;
            const float ang = kTau * t.ph (0.13) + whirl;
            if (! t.after)
            {
                c.lathe ({ rn (1.05f, 0.02f), rn (1.05f, 0.30f), rn (0.98f, 0.36f) }, B.base2, 14, { 0, 0, 0 }, {}, false);
                c.lathe ({ rn (0.92f, 0.40f), rn (0.92f, 0.68f), rn (0.84f, 0.74f) }, B.iron, 14, { 0, 0, 0 }, {}, false);
                for (int k = 0; k < 5; ++k)
                {
                    const float a = ang + kTau * k / 5;
                    c.box ({ 0.62f * std::cos (a), 0.62f * std::sin (a), 0.745f }, { 0.40f, 0.055f, 0.03f }, B.dark, RZ (a));
                }
                c.lathe ({ rn (0.14f, 0.74f), rn (0.20f, 0.98f), rn (0.52f, 1.42f), rn (0.56f, 1.50f) }, B.wood, 14, { 0, 0, 0 }, {}, false, false);
                c.lathe ({ rn (0.001f, 1.30f), rn (0.40f, 1.38f), rn (0.001f, 1.58f) }, t.accent, 14, { 0, 0, 0 }, {}, false);
                for (int i = 0; i < 9; ++i)
                {
                    const float a = i * 2.4f, r = 0.08f + 0.30f * (i * 0.618f - std::floor (i * 0.618f));
                    c.ball ({ r * std::cos (a), r * std::sin (a), 1.56f - 0.12f * r + 0.03f * t.lv * std::max (0.0f, t.osc (2.4, i * 0.31)) }, 0.075f, 0.075f, 0.06f, i % 3 ? t.accent : t.glow);
                }
                const V3 h { 0.76f * std::cos (ang - 1.6f), 0.76f * std::sin (ang - 1.6f), 0.74f };
                c.tube ({ h, h + V3 { 0, 0, 0.62f } }, 0.065f, B.wood2);
                c.ball (h + V3 { 0, 0, 0.70f }, 0.12f, 0.12f, 0.12f, B.bone);
                const float size = 0.062f + 0.055f * t.d[0], far = 0.55f + 0.55f * t.d[2] + 0.15f * t.lv;
                const float tumble = kTau * t.ph (0.9);
                for (int i = 0; i < 48; ++i)
                {
                    if (i * 0.569840f - std::floor (i * 0.569840f) > amount) continue;
                    float f = t.ph (1.1, i * 0.754878);
                    if (t.d[4] > i * 0.4302f - std::floor (i * 0.4302f)) f = 1 - f;                          // reversed grains fly home
                    const float a = i * 2.39996f, r = 0.90f + far * f, z = 0.60f + 0.85f * f - 1.38f * f * f;
                    const float big = t.d[3] > i * 0.3247f - std::floor (i * 0.3247f) ? 1.45f : 1.0f;       // octaves: some larger
                    const float s = size * big;
                    c.box ({ r * std::cos (a), r * std::sin (a), std::max (0.08f, z) }, { s, s, s }, i % 4 ? t.glow : B.white, RZ ((float) i) * RY (i * 0.7f) * RX (i + tumble), true);
                }
            }
        }

        // Afterimage: a ghost and its fading copies before a mirror. Fade spaces the copies, Smear ripples them; a strike presses Hold
        inline void afterimage (Toy& t)
        {
            if (t.after) return;
            auto& c = t.c; const auto& B = t.B;
            const V3 o { 0, 0.75f, 1.35f };
            V3 rim[64];
            const int K = c.S > 90 ? 64 : 36;
            for (int i = 0; i < K; ++i) rim[i] = o + V3 { 1.22f * std::cos (kTau * i / K), 0, 1.13f * std::sin (kTau * i / K) };
            c.tube (rim, K, 0.09f, B.brass, 10, true);
            for (int k = 0; k < 12; ++k)
            {
                const float a = kTau * k / 12, s = 1 + (t.ph (0.3) * 12 > k && t.ph (0.3) * 12 < k + 1 ? 0.5f : 0.0f) + 0.3f * t.lv;
                c.ball (o + V3 { 1.33f * std::cos (a), 0, 1.24f * std::sin (a) }, 0.06f * s, 0.06f * s, 0.06f * s, t.accent);
            }
            c.box ({ 0, 0.75f, 0.14f }, { 0.9f, 0.4f, 0.16f }, B.wood2);
            const bool held = t.hit < 1.1f;
            const float lag = held ? t.hit : t.hit < 1.6f ? 1.1f * (1 - sm ((t.hit - 1.1f) / 0.5f)) : 0.0f;      // the copies wait, then catch up
            const float reach = 1.02f + 0.10f * t.lv, now = t.ph (0.11), then = t.ph (0.11, -lag * 0.11);
            auto where = [&] (float v)
            {
                return V3 { reach * std::sin (kTau * v), -0.25f + 0.15f * std::cos (kTau * v), 1.05f + 0.26f * std::sin (kTau * v * 2) + 0.05f * t.osc (0.45) };
            };
            const float ripple = 0.07f + 0.09f * t.d[1], flutter = kTau * t.ph (1.1);
            auto ghost = [&] (V3 at, float s, const Mat& body, float wob)
            {
                static const float prof[6][2] = { { 0.40f, -0.45f }, { 0.36f, -0.20f }, { 0.34f, 0.12f }, { 0.29f, 0.33f }, { 0.17f, 0.47f }, { 0.001f, 0.52f } };
                const int n = c.lod (24);
                c.pts.resize ((size_t) (6 * n));
                for (int j = 0; j < 6; ++j)
                    for (int i = 0; i < n; ++i)
                    {
                        const float a = kTau * i / n, wav = j == 0 ? wob * std::sin (a * 6 + flutter) : 0.0f;
                        const float side = j < 3 ? (t.d[1] * 0.10f + 0.06f * t.lv) * std::sin (flutter + j * 1.3f) * (1 - j / 3.0f) * (s < 1 ? 1.0f : 0.35f) : 0.0f;
                        c.pts[(size_t) (j * n + i)] = at + V3 { prof[j][0] * s * std::cos (a) + side, prof[j][0] * s * std::sin (a) * 0.8f, (prof[j][1] + wav) * s };
                    }
                c.grid (6, n, false, true, false, false, body, false);
                for (float q : { -1.0f, 1.0f }) c.ball (at + V3 { q * 0.12f * s, -0.29f * s, 0.14f * s }, 0.05f * s, 0.03f * s, 0.07f * s, B.dark);
                c.ball (at + V3 { 0, -0.31f * s, -0.04f * s }, 0.05f * s, 0.03f * s, (0.05f + 0.03f * t.lv + (held ? 0.02f : 0.0f)) * s, B.dark);
            };
            auto shade = [&] (float f) { return cel ((std::uint32_t) (((int) (((t.acc >> 16) & 255) * f) << 16) | ((int) (((t.acc >> 8) & 255) * f) << 8) | (int) ((t.acc & 255) * f))); };
            const float shades[3] = { 0.83f, 0.66f, 0.49f };
            const float space = 0.045f + 0.06f * t.d[0];
            for (int k = 3; k >= 1; --k)
            {
                V3 p = where (then - space * k);
                p.y += 0.12f * k;
                ghost (p, 1 - 0.13f * k, shade (shades[k - 1]), ripple);
            }
            ghost (where (now), 1.0f, B.bone, ripple);
            const V3 button { 1.45f, -0.85f, 0.12f };
            c.lathe ({ rn (0.22f, 0), rn (0.22f, 0.10f) }, B.dark, 16, button);
            c.lathe ({ rn (0.15f, 0.10f), rn (0.15f, held ? 0.16f : 0.24f), rn (0.001f, held ? 0.18f : 0.28f) }, held ? t.glow : t.accent, 16, button);
        }

        // Reverb: a bell in a room whose walls are Size apart; its rings bounce between them for as long as Decay
        inline void reverb (Toy& t)
        {
            auto& c = t.c; const auto& B = t.B;
            enum { hall, room, plate, cave, spring };
            const float w = 0.92f + 0.58f * t.d[0] + 0.035f * t.pop (0.08f, 4.0f);
            const float life = 0.7f + 3.0f * t.d[1], calm = clampf (1 - t.lv * 10) * sm (t.hit - 2.0f);
            float swing = 0.035f * t.osc (0.21) + 0.07f * t.lv * t.osc (1.07);
            if (t.hit < 4) swing += 0.50f * std::exp (-t.hit * 1.7f) * std::sin (kTau * 1.07f * t.hit);
            const M3 R = RY (swing);
            const V3 P { 0, 0.25f, 2.05f };
            if (! t.after)
            {
                const bool rock = t.option == cave;
                const Mat& back = rock ? B.base : t.option == plate ? B.steel : t.option == room ? B.wood : B.iron;
                const Mat& side = rock ? B.iron : B.steel;
                c.box ({ 0, 0.05f, 0.04f }, { 2 * w + 0.2f, 1.5f, 0.10f }, B.base2);
                c.box ({ 0, 0.78f, 0.88f }, { 2 * w, 0.16f, 1.60f }, back);
                c.box ({ 0, 0.68f, 0.78f }, { 0.46f, 0.04f, 0.80f }, B.dark);
                c.lathe ({ rn (0.23f, 0), rn (0.23f, 0.04f) }, B.dark, 24, { 0, 0.70f, 1.18f }, RX (90 * kDeg));
                for (float x : { -w, w })
                {
                    c.box ({ x, 0.25f, 0.92f }, { 0.20f, 1.20f, 1.70f }, side);
                    c.box ({ x, -0.36f, 0.92f }, { 0.30f, 0.10f, 1.78f }, rock ? B.steel : B.bone);
                    c.lathe ({ rn (0.20f, 0), rn (0.001f, 0.38f) }, t.accent, 4, { x, 0.25f, 1.77f }, {}, false);
                }
                const V3 apex { 0, 0.70f, 2.55f };
                for (float x : { -w, w }) c.tube ({ { x, 0.70f, 1.74f }, apex }, 0.085f, B.wood);
                c.ball (apex, 0.12f, 0.12f, 0.12f, t.accent);
                c.tube ({ apex, { 0, 0.25f, 2.15f } }, 0.04f, B.wood2);
                if (t.option != spring) c.tube ({ P + V3 { 0, 0, 0.1f }, P }, 0.03f, B.iron);
                c.lathe ({ rn (0.30f, -0.62f), rn (0.25f, -0.55f), rn (0.19f, -0.36f), rn (0.16f, -0.14f), rn (0.10f, -0.03f), rn (0.001f, 0) }, B.brass, 24, P, R);
                c.ball (P + R * V3 { 0, 0, -0.68f }, 0.07f, 0.07f, 0.07f, B.dark);
                return;
            }
            if (t.option == spring)
            {
                V3 coil[25];
                for (int i = 0; i <= 24; ++i) coil[i] = P + V3 { i == 0 || i == 24 ? 0 : (i % 2 ? 0.08f : -0.08f), 0, 0.12f - 0.12f * i / 24.0f };
                c.stroke (coil, 25, 0.03f, t.mainBand (B.steel), true);
            }
            const float lim = w - 0.14f;
            const V3 centre { 0, -0.05f, 1.20f };
            auto echo = [&] (float age, float strength)
            {
                if (age <= 0 || age >= life) return;
                const float r = 0.25f + age * 1.19f, m = std::fmod (r, 2 * lim), rr = m < lim ? m : 2 * lim - m;
                for (float a : { 0.0f, kPi })
                    c.wave (centre, std::max (0.12f, rr), t.mainBand (r < lim ? t.glow : B.white), 0.034f * (1 - age / life) * strength, RX (kPi / 2), a - 0.62f, a + 0.62f);
            };
            if (t.hit < life + 0.5f) for (int j = 0; j < 3; ++j) echo (t.hit - 0.23f * j, 1);
            else if (t.lv > 0.04f) for (int j = 0; j < 3; ++j) echo (t.ph (1.0 / 1.35, j / 3.0) * 1.35f, 0.35f + 0.65f * t.lv);
            else if (calm > 0) echo (t.ph (1.0 / 5.0) * 5.0f, 0.6f * calm);
        }

        // Geiger: the counter and its probe, over a stone that glows. Closeness brings the probe to the stone; Rate swings the needle; a lamp flashes with the clicks
        // a strike: a ring runs out across the plate
        inline void shock (Toy& t)
        {
            if (t.hit < 0 || t.hit > 0.55f) return; const float r = 0.45f + 2.6f * t.hit; std::vector<V3> ring; for (int i = 0; i <= 28; ++i) { const float a = 6.2831853f * (float) i / 28; ring.push_back ({ r * std::cos (a), r * std::sin (a), 0.22f }); }
            for (int i = 0; i < 28; ++i) { const V3 q[2] = { ring[(size_t) i], ring[(size_t) i + 1] }; t.c.tube ({ q[0], q[1] }, 0.045f * (1.0f - t.hit / 0.6f), t.B.bone); }
        }
        inline void geiger (Toy& t)
        {
            shock (t);
            auto& c = t.c; const auto& B = t.B;
            const float close = t.d[1], rate = clampf (t.d[0] * 0.6f + close * 0.55f);
            const V3 rock { 0.95f, -0.25f, 0.34f };
            const V3 tip { mix (-0.05f, 0.80f, close), -0.35f, mix (1.75f, 0.92f, close) };
            const float jitter = 0.05f * t.osc (7.3) * t.osc (3.1) + 0.04f * t.lv * t.osc (17.0);
            const float a = mix (0.95f, -0.95f, clampf (rate + jitter));
            const bool flash = t.lv > 0.05f && std::sin (t.time * (9 + 60 * rate)) > 0.55f;
            if (! t.after)
            {
                c.box ({ -0.62f, 0.15f, 0.55f }, { 1.45f, 0.85f, 1.0f }, B.brass);
                c.box ({ -0.62f, -0.29f, 0.72f }, { 1.12f, 0.03f, 0.52f }, B.bone);
                for (float x : { -1.05f, -0.19f }) c.lathe ({ rn (0.11f, 0), rn (0.09f, 0.11f) }, B.dark, 12, { x, -0.33f, 0.24f }, RX (90 * kDeg));
                c.tube ({ { -1.15f, 0.15f, 1.04f }, { -1.0f, 0.15f, 1.36f }, { -0.25f, 0.15f, 1.36f }, { -0.1f, 0.15f, 1.04f } }, 0.06f, B.leather);
                c.ball ({ -0.02f, -0.32f, 0.96f }, 0.09f, 0.09f, 0.09f, flash ? B.white : t.glow);
                c.tube ({ { 0.08f, 0.15f, 0.55f }, { 0.55f, 0.55f, 0.40f }, { tip.x - 0.25f, 0.05f, tip.z + 0.55f }, tip + V3 { -0.18f, 0, 0.26f } }, 0.04f, B.dark);
                c.tube ({ tip + V3 { -0.22f, 0, 0.30f }, tip }, 0.12f, B.steel, 12);
                c.ball (tip, 0.13f, 0.13f, 0.13f, B.iron);
                const float pulse = 1 + 0.05f * t.osc (1.3) + 0.12f * close;
                c.lathe ({ rn (0.48f * pulse, 0), rn (0.40f * pulse, 0.30f), rn (0.001f, 0.55f * pulse) }, t.accent, 7, rock + V3 { 0, 0, -0.30f }, {}, false);
                c.lathe ({ rn (0.20f, 0), rn (0.001f, 0.42f * pulse) }, t.glow, 5, rock + V3 { 0.30f, -0.18f, -0.26f }, RY (25 * kDeg), false);
            }
            else
            {
                const V3 hub { -0.62f, -0.34f, 0.55f };
                const V3 needle[2] { hub, hub + V3 { -0.42f * std::sin (a), 0, 0.42f * std::cos (a) } }; c.stroke (needle, 2, 0.035f, t.mainBand (B.madder));
                for (int i = 0; i <= 6; ++i) { const float q = -0.95f + 1.9f * i / 6.0f; const V3 d { -std::sin (q), 0, std::cos (q) }; const V3 tick[2] { hub + d * 0.40f, hub + d * 0.47f }; c.stroke (tick, 2, 0.02f, t.mainBand (B.dark)); }
                for (int i = 0; i < 3; ++i)
                {
                    const float age = t.ph (0.5 + 1.8 * rate, i / 3.0);
                    c.wave (rock, 0.25f + 0.55f * age, t.mainBand (t.glow), 0.03f * (1 - age) * (0.4f + close), RX (0), 0, kTau);
                }
            }
        }

        // Noise: one thing for each family. Colours a jar of swirling motes, Tape two reels, Vinyl a turning record, Space a ringed world
        inline void noise (Toy& t)
        {
            shock (t);
            auto& c = t.c; const auto& B = t.B;
            const float colour = t.d[0], grain = t.d[1], move = t.d[2];
            const float spin = 0.25f + 1.4f * move + 0.8f * t.lv;
            auto mote = [] (int i) { const float x = std::sin (i * 12.9898f) * 43758.5453f; return x - std::floor (x); };
            if (t.option == 1)                  // tape
            {
                if (! t.after)
                {
                    c.box ({ 0, 0.1f, 0.30f }, { 2.5f, 0.9f, 0.45f }, B.wood);
                    for (float x : { -0.68f, 0.68f }) { c.lathe ({ rn (0.62f, 0), rn (0.62f, 0.10f) }, B.steel, 24, { x, -0.02f, 1.20f }, RX (90 * kDeg)); c.lathe ({ rn (0.34f, 0), rn (0.34f, 0.05f) }, t.accent, 20, { x, -0.14f, 1.20f }, RX (90 * kDeg)); c.lathe ({ rn (0.09f, 0), rn (0.05f, 0.08f) }, B.dark, 10, { x, -0.19f, 1.20f }, RX (90 * kDeg)); }
                    c.box ({ 0, -0.32f, 0.55f }, { 0.42f, 0.16f, 0.22f }, B.brass);
                }
                else
                {
                    for (float x : { -0.68f, 0.68f }) for (int k = 0; k < 3; ++k) { const float a = kTau * (t.ph (spin * 0.35) + k / 3.0f); const V3 q[2] { { x + 0.12f * std::cos (a), -0.24f, 1.20f + 0.12f * std::sin (a) }, { x + 0.30f * std::cos (a), -0.24f, 1.20f + 0.30f * std::sin (a) } }; c.stroke (q, 2, 0.04f, t.mainBand (B.dark)); }
                    const V3 tape[4] { { -0.68f, -0.2f, 0.60f }, { -0.2f, -0.42f, 0.56f }, { 0.2f, -0.42f, 0.56f }, { 0.68f, -0.2f, 0.60f } }; c.stroke (tape, 4, 0.025f, t.mainBand (B.dark));
                }
                return;
            }
            if (t.option == 2)                  // vinyl
            {
                if (! t.after)
                {
                    c.box ({ 0, 0, 0.20f }, { 2.6f, 1.9f, 0.30f }, B.wood2);
                    c.lathe ({ rn (1.02f, 0), rn (1.02f, 0.07f) }, B.dark, 40, { -0.22f, 0, 0.36f });
                    c.lathe ({ rn (0.34f, 0), rn (0.34f, 0.03f) }, t.accent, 24, { -0.22f, 0, 0.43f });
                    c.lathe ({ rn (0.05f, 0), rn (0.02f, 0.12f) }, B.steel, 8, { -0.22f, 0, 0.45f });
                    c.tube ({ { 1.05f, 0.62f, 0.40f }, { 1.05f, 0.58f, 0.78f }, { 0.80f, -0.05f, 0.74f }, { 0.34f + 0.2f * colour, -0.34f, 0.50f } }, 0.045f, B.steel);
                    c.ball ({ 0.34f + 0.2f * colour, -0.34f, 0.50f }, 0.09f, 0.09f, 0.07f, B.brass);
                }
                else
                {
                    for (int k = 0; k < 3; ++k) c.wave ({ -0.22f, 0, 0.45f }, 0.52f + 0.17f * k, t.mainBand (B.iron), 0.012f, RX (0), 0, kTau);
                    for (int i = 0; i < 4 + (int) (26 * grain); ++i) { const float a = kTau * (mote (i) + t.ph (0.55)), r = 0.42f + 0.55f * mote (i + 50); c.ball ({ -0.22f + r * std::cos (a), r * std::sin (a), 0.47f }, 0.022f, 0.022f, 0.022f, B.white); }
                }
                return;
            }
            if (t.option == 3)                  // space
            {
                const V3 at { 0, 0, 1.05f };
                if (! t.after)
                {
                    c.lathe ({ rn (0.45f, 0), rn (0.12f, 0.20f), rn (0.08f, 0.40f) }, B.brass, 16, { 0, 0, 0 }, {}, false);
                    const float r = 0.52f + 0.06f * t.lv; c.ball (at, r, r, r, t.accent);
                    for (int i = 0; i < 2 + (int) (14 * grain); ++i)
                    {
                        const float a = kTau * (mote (i) + t.ph (0.04 + 0.1 * spin)), rr = 1.15f + 0.55f * mote (i + 9), z = at.z + (mote (i + 31) - 0.5f) * 1.5f;
                        const float tw = 0.5f + 0.5f * t.osc (0.7 + mote (i + 3), mote (i)); c.ball ({ rr * std::cos (a), rr * std::sin (a) * 0.6f, z }, 0.025f + 0.03f * tw, 0.025f + 0.03f * tw, 0.025f + 0.03f * tw, B.white);
                    }
                }
                else for (int k = 0; k < 2; ++k) c.wave (at, 0.86f + 0.22f * k + 0.08f * move * t.osc (0.3, k * 0.5f), t.mainBand (k == 0 ? t.glow : B.bone), 0.045f - 0.015f * k, RX (16 * kDeg) * RY (12 * kDeg), 0, kTau);
                return;
            }
            // colours: a jar of motes, their tint from the colour dial
            const Mat* tint[4] = { &B.leather, &B.madder, &B.white, &B.woad };
            if (! t.after)
            {
                c.lathe ({ rn (0.92f, 0), rn (0.92f, 0.12f), rn (0.80f, 0.20f) }, B.brass, 24, { 0, 0, 0 }, {}, false);
                const int n = 24 + (int) (60 * grain);
                for (int i = 0; i < n; ++i)
                {
                    const float h = mote (i), a = kTau * (mote (i + 17) + t.ph (spin * 0.12 * (0.5 + h))), r = 0.66f * std::sqrt (mote (i + 71)), z = 0.34f + 1.45f * h + 0.08f * t.lv * t.osc (3.0, h);
                    const float s = (0.035f + 0.04f * mote (i + 5)) * (1.25f - 0.5f * grain);
                    c.ball ({ r * std::cos (a), r * std::sin (a), z }, s, s, s, mote (i + 23) < 0.35f ? t.accent : *tint[(int) clampf (colour * 3.99f, 0, 3)]);
                }
                c.lathe ({ rn (0.50f, 0), rn (0.42f, 0.14f), rn (0.10f, 0.20f), rn (0.16f, 0.34f), rn (0.001f, 0.40f) }, B.brass, 20, { 0, 0, 1.98f }, {}, false);
            }
            else
            {
                for (float z : { 0.24f, 1.98f }) c.wave ({ 0, 0, z }, 0.80f, t.mainBand (B.bone), 0.028f, RX (0), 0, kTau);
                for (float a : { 0.6f, 2.5f, 3.9f, 5.6f }) { const V3 q[2] { { 0.80f * std::cos (a), 0.80f * std::sin (a), 0.24f }, { 0.80f * std::cos (a), 0.80f * std::sin (a), 1.98f } }; c.stroke (q, 2, 0.016f, t.mainBand (B.bone)); }
            }
        }

        // one picture: the dais, the toy's solid parts, the ink, then its strokes
        using ToyFn = void (*) (Toy&);
        inline void paint (ToyFn toy, const Live& live, std::uint32_t accent, std::uint32_t* pixels, int w, int h)
        {
            if (pixels == nullptr || w <= 0 || h <= 0) return;
            static thread_local Canvas canvas;
            canvas.begin (w, h);
            Toy t { canvas, body(), cel (accent), flatMat (accent), accent, 0, 0, 1.0e9f, {}, live.option, false };
            t.time = std::isfinite (live.time) ? live.time : 0;
            t.lv = clampf (live.level);
            t.hit = live.hitAge >= 0 ? live.hitAge : live.hitAge < 0 ? 0 : 1.0e9f;
            for (int i = 0; i < 6; ++i) t.d[i] = clampf (live.dial[i]);
            dais (t);
            if (toy != nullptr) toy (t);
            canvas.ink();
            t.after = true;
            dais (t);
            if (toy != nullptr) toy (t);
            canvas.resolve (pixels, w, h);
        }
    }

    inline void draw (int engine, const Live& live, std::uint32_t accent, std::uint32_t* pixels, int w, int h)
    {
        using namespace detail;
        static const ToyFn toys[kEngines] = { relic, codex, dust, iron, strings, breath, choir, flame, idol, witness, legion, geiger, noise };
        paint (engine >= 0 && engine < kEngines ? toys[engine] : nullptr, live, accent, pixels, w, h);
    }

    inline void drawFx (int effect, const Live& live, std::uint32_t accent, std::uint32_t* pixels, int w, int h)
    {
        using namespace detail;
        static const ToyFn toys[kFx] = { detail::drive, detail::chorus, detail::transient, detail::eq, detail::compressor, detail::tapestop,
                                         detail::delay, detail::grain, detail::afterimage, detail::reverb };
        paint (effect >= 0 && effect < kFx ? toys[effect] : nullptr, live, accent, pixels, w, h);
    }

    inline Grab grab (int engine)          // the words name the sideways dial first, then the up and down one
    {
        static const Grab table[kEngines] = {
            { "Drag the shards: Position, Tone",    0, 5 },     // Relic
            { "Pull the ribbon: Frame, Morph",      0, 1 },     // Codex
            { "Drag the sand: Density, Position",   3, 0 },     // Dust
            { "Pull the mallet: Hardness, Decay",   0, 3 },     // Iron
            { "Pluck a string: Place, Force",       0, 1 },     // Strings
            { "Work the bellows: Length, Pressure", 2, 0 },     // Breath
            { "Widen: Open. Stretch: Throat",       2, 1 },     // Choir
            { "Raise a flame: Depth, Level 2",      4, 1 },     // Flame
            { "Tilt the rings: Shape 1, Level 2",   0, 3 },     // Idol
            { "Move the collars: Start, End",       0, 1 },     // Witness
            { "Turn the table: the first two dials", 0, 1 },    // Legion
            { "Move the probe: Closeness, Rate", 1, 0 },        // Geiger
            { "Stir it: Colour, Grain", 0, 1 },                 // Noise
        };
        return engine >= 0 && engine < kEngines ? table[engine] : Grab { "", -1, -1 };
    }

    inline Grab grabFx (int effect)        // the dials are the effect's own first six, named sideways first
    {
        static const Grab table[kFx] = {
            { "Turn the wheel: Tone, Drive",       3, 0 },     // Drive
            { "Pull them apart: Depth, Rate",      2, 1 },     // Chorus
            { "Raise the hammer: Sustain, Attack", 1, 0 },     // Transient
            { "Drag a cap: Freq 1, Gain 1",        0, 1 },     // EQ
            { "Turn the screw: Ratio, Threshold",  1, 0 },     // Compressor
            { "Press the reel: Curve, Stop time",  3, 0 },     // Tape stop
            { "Pull the bells: Time 1, Level 1",   0, 1 },     // Delay
            { "Crank the mill: Size, Density",     0, 1 },     // Grain
            { "Move the ghost: Smear, Fade",       1, 0 },     // Afterimage
            { "Pull the walls: Size, Decay",       0, 1 },     // Reverb
        };
        return effect >= 0 && effect < kFx ? table[effect] : Grab { "", -1, -1 };
    }
}
