#pragma once

// Visual helpers for the Conflux window (JUCE side, no image assets): a small random generator, easing,
// a soft-dot sprite (one image tinted for every glow), a fixed particle pool (no allocation per frame),
// the low-resolution living mist (aurora) behind the ring, drifting dust motes, and paths built once
// (rune rings, tick rings, star polygons, cracks, the Invocation glyphs as unit paths).

#include "ConfluxLook.h"
#include <array>
#include <cmath>
#include <cstdint>

namespace cfx::fx
{
    using look::kPi;
    using look::kTwoPi;

    //==========================================================================
    struct Rng
    {
        uint32_t s = 0x9e3779b9u;
        explicit Rng (uint32_t seed = 1u) : s (seed != 0 ? seed : 1u) {}
        float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) / 16777216.0f; }
        float range (float a, float b) { return a + (b - a) * next(); }
        float sym() { return next() * 2.0f - 1.0f; }
    };

    inline float clamp01 (float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
    inline float ease (float x) { x = clamp01 (x); return x * x * (3.0f - 2.0f * x); }
    inline float backOut (float x)
    {
        x = clamp01 (x);
        const float c1 = 1.9f, c3 = c1 + 1.0f, u = x - 1.0f;
        return 1.0f + c3 * u * u * u + c1 * u * u;
    }
    // frame-rate independent approach of cur towards target
    inline float approach (float cur, float target, float rate, float dt) { return cur + (target - cur) * (1.0f - std::exp (-rate * dt)); }
    // 0 is straight up, clockwise
    inline juce::Point<float> polar (juce::Point<float> c, float r, float a) { return { c.x + std::sin (a) * r, c.y - std::cos (a) * r }; }
    inline float deg (float d) { return d * kPi / 180.0f; }
    inline juce::Point<float> quad (juce::Point<float> a, juce::Point<float> c, juce::Point<float> b, float t)
    {
        const float u = 1.0f - t;
        return { u * u * a.x + 2.0f * u * t * c.x + t * t * b.x, u * u * a.y + 2.0f * u * t * c.y + t * t * b.y };
    }

    //==========================================================================
    // A white soft dot with alpha falloff, drawn tinted (alpha channel filled with the current colour).
    inline juce::Image makeSoftDot (int size)
    {
        juce::Image img (juce::Image::ARGB, size, size, true);
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        const float h = (float) size * 0.5f;
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
            {
                const float dx = ((float) x + 0.5f - h) / h, dy = ((float) y + 0.5f - h) / h;
                const float d = std::sqrt (dx * dx + dy * dy);
                const float f = clamp01 (1.0f - d);
                const float a = f * f * (0.55f + 0.45f * f) + (d < 0.18f ? 0.25f * (1.0f - d / 0.18f) : 0.0f);
                bd.setPixelColour (x, y, juce::Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, clamp01 (a)));
            }
        return img;
    }

    inline void soft (juce::Graphics& g, const juce::Image& dot, float x, float y, float r, juce::Colour c)
    {
        if (r <= 0.2f || c.getAlpha() == 0) return;
        g.setColour (c);
        g.drawImage (dot, juce::Rectangle<float> (x - r, y - r, r * 2.0f, r * 2.0f), juce::RectanglePlacement::stretchToFit, true);
    }

    inline juce::Path diamond (float r)
    {
        juce::Path d;
        d.startNewSubPath (0.0f, -r); d.lineTo (r, 0.0f); d.lineTo (0.0f, r); d.lineTo (-r, 0.0f); d.closeSubPath();
        return d;
    }

    //==========================================================================
    // Fixed particle pool. Kinds: spark (streak), mote (drawn to a centre, swirling), ash (falls), glint (still, twinkles).
    enum Kind { kSpark = 0, kMote, kAsh, kGlint };

    struct Particle
    {
        float x = 0, y = 0, vx = 0, vy = 0, life = 0, maxLife = 1, size = 1, drag = 1;
        juce::uint32 argb = 0;
        int kind = 0;
    };

    class Particles
    {
    public:
        static constexpr int kMax = 300;

        void spawn (float x, float y, float vx, float vy, float life, float size, juce::Colour c, int kind = kSpark, float drag = 2.0f)
        {
            Particle* p;
            if (n < kMax) p = &pool[(size_t) n++];
            else { p = &pool[(size_t) cursor]; cursor = (cursor + 1) % kMax; }
            p->x = x; p->y = y; p->vx = vx; p->vy = vy; p->life = 0.0f; p->maxLife = juce::jmax (0.05f, life);
            p->size = size; p->drag = drag; p->argb = c.getARGB(); p->kind = kind;
        }

        void update (float dt, juce::Point<float> centre)
        {
            for (int i = 0; i < n; ++i)
            {
                auto& p = pool[(size_t) i];
                p.life += dt;
                if (p.life >= p.maxLife) { pool[(size_t) i] = pool[(size_t) (n - 1)]; --n; --i; continue; }
                if (p.kind == kMote)
                {
                    const float dx = centre.x - p.x, dy = centre.y - p.y;
                    const float d = std::sqrt (dx * dx + dy * dy) + 1.0f;
                    p.vx += (dx / d * 60.0f + dy / d * 34.0f) * dt;     // pulled in, with a swirl
                    p.vy += (dy / d * 60.0f - dx / d * 34.0f) * dt;
                    if (d < 10.0f) p.life = juce::jmax (p.life, p.maxLife - 0.15f);
                }
                else if (p.kind == kAsh)
                {
                    p.vy += 26.0f * dt;
                    p.vx += std::sin (p.life * 6.0f + p.x * 0.1f) * 14.0f * dt;
                }
                const float k = std::exp (-p.drag * dt);
                p.vx *= k; p.vy *= k;
                p.x += p.vx * dt; p.y += p.vy * dt;
            }
        }

        void draw (juce::Graphics& g, const juce::Image& dot) const
        {
            for (int i = 0; i < n; ++i)
            {
                const auto& p = pool[(size_t) i];
                const float u = p.life / p.maxLife;
                const juce::Colour c (p.argb);
                float a;
                if (p.kind == kGlint) a = std::sin (u * kPi);
                else if (p.kind == kMote) a = juce::jmin (1.0f, u * 6.0f) * (1.0f - u);
                else a = (1.0f - u) * (1.0f - u * 0.4f);
                a *= c.getFloatAlpha();
                if (a <= 0.01f) continue;
                soft (g, dot, p.x, p.y, p.size * 3.2f, c.withAlpha (a * 0.38f));
                if (p.kind == kSpark)
                {
                    g.setColour (c.brighter (0.5f).withAlpha (a));
                    g.drawLine (p.x, p.y, p.x - p.vx * 0.035f, p.y - p.vy * 0.035f, juce::jmax (0.8f, p.size * 0.8f));
                }
                else
                {
                    const float r = p.size * (p.kind == kAsh ? 0.7f : 0.55f);
                    g.setColour ((p.kind == kAsh ? c : c.brighter (0.6f)).withAlpha (a));
                    g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
                }
            }
        }

        int count() const { return n; }
        void clear() { n = 0; cursor = 0; }

    private:
        std::array<Particle, kMax> pool {};
        int n = 0, cursor = 0;
    };

    //==========================================================================
    // The living mist behind the ring: rendered small (one pixel per 'cell' logical pixels) and drawn
    // stretched, so the bilinear upscale makes it liquid. Reacts to the 8 input bands and the output level.
    class Aurora
    {
    public:
        void setSize (float logicalW, float logicalH, float cellSize, juce::Point<float> ringCentre)
        {
            cell = cellSize; lw = logicalW; lh = logicalH; centre = ringCentre;
            w = juce::jmax (8, (int) std::ceil (logicalW / cell));
            h = juce::jmax (8, (int) std::ceil (logicalH / cell));
            img = juce::Image (juce::Image::ARGB, w, h, true);
        }

        void render (float t, const float* bands, float outLevel, float flash)
        {
            if (! img.isValid()) return;
            const float low = (bands[0] + bands[1] + bands[2]) / 3.0f;
            const float mid = (bands[3] + bands[4]) * 0.5f;
            const float hi = (bands[5] + bands[6] + bands[7]) / 3.0f;
            for (int x = 0; x < w && x < (int) colTerm.size(); ++x)
                colTerm[(size_t) x] = 1.4f * std::sin ((float) x * cell * 0.013f + t * 0.09f);

            juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < h; ++y)
            {
                const float ly = ((float) y + 0.5f) * cell;
                const float rowTerm = 1.6f * std::sin (ly * 0.011f - t * 0.13f);
                const float ey = clamp01 (juce::jmin (ly, lh - ly) / 46.0f);
                for (int x = 0; x < w; ++x)
                {
                    const float lx = ((float) x + 0.5f) * cell;
                    const float ex = clamp01 (juce::jmin (lx, lw - lx) / 46.0f);
                    const float dx = (lx - centre.x) / 220.0f, dy = (ly - centre.y) / 220.0f;
                    const float d = std::sqrt (dx * dx + dy * dy);
                    const float f1 = std::sin (lx * 0.018f + t * 0.21f + rowTerm);
                    const float f2 = std::sin (ly * 0.022f - t * 0.17f + colTerm[(size_t) juce::jmin (x, (int) colTerm.size() - 1)]);
                    float cu = 0.5f + 0.5f * std::sin (lx * 0.009f + ly * 0.0045f + f1 * 1.4f + t * 0.11f);
                    cu = cu * cu * cu;
                    const float mist = 0.5f + 0.5f * f1 * f2;
                    const float q = d - 0.61f;
                    const float rb = 1.0f / (1.0f + q * q * 70.0f);
                    const float core = 1.0f / (1.0f + d * d * 9.0f);
                    const float vign = clamp01 (1.2f - d * 0.8f) * ex * ey;

                    const float ct = cu * (0.16f + 0.55f * low) + rb * (0.10f + 0.30f * outLevel) + core * 0.05f;
                    const float cv = mist * mist * (0.13f + 0.45f * mid) + core * (0.04f + 0.10f * outLevel);
                    const float cg = hi * 0.30f * cu * mist + flash * rb * 0.6f;
                    float r = (0.06f * ct + 0.25f * cv + 0.60f * cg) * vign;
                    float gg = (0.40f * ct + 0.13f * cv + 0.45f * cg) * vign;
                    float b = (0.37f * ct + 0.45f * cv + 0.20f * cg) * vign;
                    const float a = clamp01 (juce::jmax (r, juce::jmax (gg, b)) * 1.15f);
                    if (a < 0.004f) { bd.setPixelColour (x, y, juce::Colours::transparentBlack); continue; }
                    r /= a; gg /= a; b /= a;
                    bd.setPixelColour (x, y, juce::Colour::fromFloatRGBA (clamp01 (r), clamp01 (gg), clamp01 (b), a));
                }
            }
        }

        const juce::Image& image() const { return img; }

    private:
        juce::Image img;
        int w = 0, h = 0;
        float cell = 4.0f, lw = 0, lh = 0;
        juce::Point<float> centre;
        std::array<float, 256> colTerm {};
    };

    //==========================================================================
    // Dust motes in three depths; the nearer ones move more with the mouse (parallax).
    class Dust
    {
    public:
        void init (uint32_t seed, float width, float height)
        {
            W = width; H = height;
            Rng r (seed);
            for (auto& m : motes)
            {
                m.x = r.next() * W; m.y = r.next() * H;
                m.z = 0.25f + r.next() * 0.75f; m.ph = r.next() * kTwoPi; m.sp = 0.4f + r.next();
            }
        }

        void draw (juce::Graphics& g, const juce::Image& dot, float t, juce::Point<float> parallax, float energy) const
        {
            for (const auto& m : motes)
            {
                float x = std::fmod (m.x + t * m.sp * m.z * 4.0f + std::sin (t * 0.3f + m.ph) * 6.0f + parallax.x * m.z, W);
                float y = std::fmod (m.y - t * (2.0f + 7.0f * m.z) + parallax.y * m.z, H);
                if (x < 0) x += W;
                if (y < 0) y += H;
                const float tw = 0.5f + 0.5f * std::sin (t * (0.8f + m.sp) + m.ph);
                const float a = (0.06f + 0.22f * m.z) * (0.4f + 0.6f * tw) * (0.8f + 0.6f * energy);
                const juce::Colour c = m.ph < 2.2f ? look::kGoldHi : (m.ph < 4.4f ? juce::Colour (0xffa8f0e4) : look::kVioletHi);
                soft (g, dot, x, y, 1.2f + 2.6f * m.z, c.withAlpha (clamp01 (a)));
            }
        }

    private:
        struct M { float x = 0, y = 0, z = 0, ph = 0, sp = 0; };
        std::array<M, 76> motes {};
        float W = 1, H = 1;
    };

    //==========================================================================
    // Paths built once (centred on the origin), filled each frame with a rotation.
    inline juce::Path stroked (const juce::Path& p, float width)
    {
        juce::Path out;
        juce::PathStrokeType (width, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded).createStrokedPath (out, p, {}, 4.0f);
        return out;
    }

    // a ring of runes: each a stem and one to three strokes on a 3 x 3 grid, plus a dot between runes
    inline juce::Path runeRing (float radius, int count, float height, uint32_t seed, float width)
    {
        juce::Path p;
        Rng rng (seed);
        const float cw = height * 0.62f;
        for (int i = 0; i < count; ++i)
        {
            const float a0 = kTwoPi * (float) i / (float) count;
            auto pt = [&] (float gu, float gv)
            {
                const float rr = radius + gv * height * 0.5f;
                const float a = a0 + gu * cw * 0.5f / radius;
                return juce::Point<float> (std::sin (a) * rr, -std::cos (a) * rr);
            };
            const float stem = (float) ((int) (rng.next() * 3.0f) - 1);
            p.startNewSubPath (pt (stem, -1.0f)); p.lineTo (pt (stem, 1.0f));
            const int strokes = 1 + (int) (rng.next() * 3.0f);
            for (int s = 0; s < strokes; ++s)
            {
                const float u0 = (float) ((int) (rng.next() * 3.0f) - 1), v0 = (float) ((int) (rng.next() * 3.0f) - 1);
                float u1 = (float) ((int) (rng.next() * 3.0f) - 1), v1 = (float) ((int) (rng.next() * 3.0f) - 1);
                if (u1 == u0 && v1 == v0) u1 = -u0 == u0 ? 1.0f : -u0;
                p.startNewSubPath (pt (u0, v0)); p.lineTo (pt (u1, v1));
            }
            // a small diamond between runes
            const float am = a0 + kPi / (float) count;
            const juce::Point<float> m (std::sin (am) * radius, -std::cos (am) * radius);
            p.addEllipse (m.x - 0.7f, m.y - 0.7f, 1.4f, 1.4f);
        }
        return stroked (p, width);
    }

    inline juce::Path tickRing (float radius, int n, float len, int majorEvery, float width)
    {
        juce::Path p;
        for (int i = 0; i < n; ++i)
        {
            const float a = kTwoPi * (float) i / (float) n;
            const float l = (majorEvery > 0 && i % majorEvery == 0) ? len * 2.2f : len;
            p.startNewSubPath (std::sin (a) * radius, -std::cos (a) * radius);
            p.lineTo (std::sin (a) * (radius + l), -std::cos (a) * (radius + l));
        }
        return stroked (p, width);
    }

    // star polygon {n/k}
    inline juce::Path star (float radius, int n, int k, float width)
    {
        juce::Path p;
        for (int i = 0; i < n; ++i)
        {
            const float a0 = kTwoPi * (float) i / (float) n, a1 = kTwoPi * (float) ((i + k) % n) / (float) n;
            p.startNewSubPath (std::sin (a0) * radius, -std::cos (a0) * radius);
            p.lineTo (std::sin (a1) * radius, -std::cos (a1) * radius);
        }
        p.addEllipse (-radius, -radius, radius * 2.0f, radius * 2.0f);
        return stroked (p, width);
    }

    // jagged cracks from near the middle to the rim of a unit circle (drawn scaled, stroked at draw time)
    inline juce::Path cracks (uint32_t seed, int count)
    {
        juce::Path p;
        Rng r (seed);
        for (int i = 0; i < count; ++i)
        {
            float a = kTwoPi * ((float) i + r.next() * 0.6f) / (float) count;
            float rr = 0.12f + r.next() * 0.12f;
            p.startNewSubPath (std::sin (a) * rr, -std::cos (a) * rr);
            for (int s = 0; s < 4; ++s)
            {
                rr += 0.2f + r.next() * 0.06f;
                a += r.sym() * 0.35f;
                p.lineTo (std::sin (a) * juce::jmin (rr, 0.97f), -std::cos (a) * juce::jmin (rr, 0.97f));
            }
        }
        return p;
    }

    //==========================================================================
    // The glyph of each Invocation (the same geometry as look::drawGlyph), as a unit path, so it can be
    // drawn rotated and scaled without building it again.
    struct GlyphShape
    {
        juce::Path poly;
        float px[8] {}, py[8] {};
        int n = 0;
    };

    inline const GlyphShape& glyphShape (int inv)
    {
        static const std::array<GlyphShape, kNumInv> shapes = []
        {
            std::array<GlyphShape, kNumInv> a;
            for (int i = 0; i < kNumInv; ++i)
            {
                uint32_t s = look::hashKey (kInvKeys[i]);
                auto next = [&s]() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) / 16777216.0f; };
                for (int k = 0; k < 4; ++k) next();
                const int n = 3 + (int) (next() * 3.0f);
                bool used[8] = {};
                int count = 0;
                while (count < n)
                {
                    const int k = juce::jmin (7, (int) (next() * 8.0f));
                    if (! used[k]) { used[k] = true; ++count; }
                }
                auto& gs = a[(size_t) i];
                gs.n = 0;
                for (int k = 0; k < 8; ++k)
                    if (used[k])
                    {
                        const float an = (float) k / 8.0f * kTwoPi;
                        gs.px[gs.n] = std::sin (an); gs.py[gs.n] = -std::cos (an);
                        if (gs.n == 0) gs.poly.startNewSubPath (gs.px[0], gs.py[0]); else gs.poly.lineTo (gs.px[gs.n], gs.py[gs.n]);
                        ++gs.n;
                    }
                gs.poly.closeSubPath();
            }
            return a;
        }();
        return shapes[(size_t) juce::jlimit (0, kNumInv - 1, inv)];
    }

    inline void drawGlyph (juce::Graphics& g, int inv, juce::Point<float> c, float r, juce::Colour col, float alpha = 1.0f, float rot = 0.0f, bool withCircle = true)
    {
        const auto& s = glyphShape (inv);
        const float th = juce::jmax (1.0f, r * 0.12f);
        if (withCircle)
        {
            g.setColour (col.withAlpha (alpha * 0.35f));
            g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, th);
        }
        g.setColour (col.withAlpha (alpha));
        g.strokePath (s.poly, juce::PathStrokeType (th, juce::PathStrokeType::mitered), juce::AffineTransform::scale (r).rotated (rot).translated (c.x, c.y));
        const float dr = juce::jmax (1.2f, r * 0.11f), cs = std::cos (rot), sn = std::sin (rot);
        for (int i = 0; i < s.n; ++i)
        {
            const float x = c.x + (s.px[i] * cs - s.py[i] * sn) * r, y = c.y + (s.px[i] * sn + s.py[i] * cs) * r;
            g.fillEllipse (x - dr, y - dr, dr * 2.0f, dr * 2.0f);
        }
        const float cr = juce::jmax (1.2f, r * 0.1f);
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);
    }
}
