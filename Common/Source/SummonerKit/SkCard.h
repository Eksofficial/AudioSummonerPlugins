#pragma once

// Opt-in: the "old black card" look (Bell of Silence, Ring-song and Forge-fire draw it themselves;
// new rites can use this). `makeCard` draws, once, a near-black ground with grain and smudges and a
// hand-inked border in worn gold (two wobbling lines, beads between them, a curl in each corner,
// a diamond at the middle of each side), at 2x for a crisp scale-down. `stipple` turns a plain-C++
// list of dots (x, y, r, tone 0..1, in art units) into a 2x image, dark moss to pale verdigris.
// Draw either with `g.drawImageTransformed (img, AffineTransform::scale (0.5f).translated (x, y))`.

#include "SkUI.h"
#include <cmath>
#include <cstdint>

namespace sk::card
{
    inline juce::Image makeCard (int w, int h, juce::Colour bg, juce::Colour gold, uint32_t seed = 99991u)
    {
        juce::Image img (juce::Image::ARGB, w * 2, h * 2, true);
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        g.fillAll (bg);
        uint32_t s = seed ? seed : 1u;
        auto uni = [&s] { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); };
        const float W = (float) w, H = (float) h, pi = juce::MathConstants<float>::pi;

        for (int i = 0; i < 40; ++i)   // soft smudges
        {
            g.setColour (juce::Colour (0xffe8dcc0).withAlpha (0.010f + 0.012f * uni()));
            const float rr = 30.0f + 70.0f * uni();
            g.fillEllipse (uni() * W - rr, uni() * H - rr, rr * 2.0f, rr * 1.4f);
        }
        for (int i = 0; i < 9000; ++i)   // grain
        {
            const bool moss = uni() < 0.3f;
            g.setColour ((moss ? juce::Colour (0xff6c8d76) : juce::Colour (0xffe8dcc0)).withAlpha (0.03f + 0.10f * uni()));
            const float sz = 0.5f + 0.7f * uni();
            g.fillRect (uni() * W, uni() * H, sz, sz);
        }

        auto wobbly = [&] (float inset, float amp)
        {
            juce::Path p;
            const float x0 = inset, y0 = inset, x1 = W - inset, y1 = H - inset;
            bool first = true;
            auto add = [&] (float x, float y)
            {
                const juce::Point<float> q (x + amp * (uni() - 0.5f) * 2.0f, y + amp * (uni() - 0.5f) * 2.0f);
                if (first) { p.startNewSubPath (q); first = false; } else p.lineTo (q);
            };
            for (float x = x0; x < x1; x += 5.0f) add (x, y0);
            for (float y = y0; y < y1; y += 5.0f) add (x1, y);
            for (float x = x1; x > x0; x -= 5.0f) add (x, y1);
            for (float y = y1; y > y0; y -= 5.0f) add (x0, y);
            p.closeSubPath();
            return p;
        };
        g.setColour (gold.withAlpha (0.85f));
        g.strokePath (wobbly (5.0f, 0.7f), juce::PathStrokeType (1.7f, juce::PathStrokeType::curved));
        g.setColour (gold.withAlpha (0.55f));
        g.strokePath (wobbly (11.0f, 0.5f), juce::PathStrokeType (0.9f, juce::PathStrokeType::curved));
        g.setColour (gold.withAlpha (0.4f));   // beads between the two lines
        for (float x = 20.0f; x < W - 18.0f; x += 11.0f) { g.fillEllipse (x - 0.8f, 7.2f, 1.6f, 1.6f); g.fillEllipse (x - 0.8f, H - 8.8f, 1.6f, 1.6f); }
        for (float y = 20.0f; y < H - 18.0f; y += 11.0f) { g.fillEllipse (7.2f, y - 0.8f, 1.6f, 1.6f); g.fillEllipse (W - 8.8f, y - 0.8f, 1.6f, 1.6f); }
        for (int c = 0; c < 4; ++c)   // corner curls
        {
            const float sx = (c & 1) ? -1.0f : 1.0f, sy = (c & 2) ? -1.0f : 1.0f;
            const float ox = (c & 1) ? W - 12.0f : 12.0f, oy = (c & 2) ? H - 12.0f : 12.0f;
            juce::Path sp;
            for (float a = 0.0f; a < 3.4f * pi; a += 0.2f)
            {
                const float r = 1.5f + 1.9f * a;
                const juce::Point<float> q (ox + sx * (14.0f + std::cos (a) * r * 0.9f), oy + sy * (14.0f + std::sin (a) * r * 0.9f));
                if (a == 0.0f) sp.startNewSubPath (q); else sp.lineTo (q);
            }
            g.setColour (gold.withAlpha (0.7f));
            g.strokePath (sp, juce::PathStrokeType (1.1f));
            g.fillEllipse (ox + sx * 2.0f - 1.5f, oy + sy * 2.0f - 1.5f, 3.0f, 3.0f);
            g.fillEllipse (ox + sx * 34.0f - 1.1f, oy - 1.1f, 2.2f, 2.2f);
            g.fillEllipse (ox - 1.1f, oy + sy * 34.0f - 1.1f, 2.2f, 2.2f);
        }
        auto diamond = [&] (float x, float y)
        {
            juce::Path d; d.addQuadrilateral (x, y - 4.0f, x + 3.0f, y, x, y + 4.0f, x - 3.0f, y);
            g.setColour (gold.withAlpha (0.75f)); g.fillPath (d);
        };
        diamond (W * 0.5f, 8.0f); diamond (W * 0.5f, H - 8.0f); diamond (8.0f, H * 0.5f); diamond (W - 8.0f, H * 0.5f);
        return img;
    }

    // dots: anything with x, y, r, tone
    template <class Dots>
    inline juce::Image stipple (int wUnits, int hUnits, const Dots& dots,
                                juce::Colour dark = juce::Colour (0xff2e5140), juce::Colour light = juce::Colour (0xffb4d6bd))
    {
        juce::Image img (juce::Image::ARGB, wUnits * 2, hUnits * 2, true);
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        for (const auto& d : dots)
        {
            g.setColour (dark.interpolatedWith (light, d.tone).withAlpha (0.5f + 0.45f * d.tone));
            g.fillEllipse (d.x - d.r, d.y - d.r, d.r * 2.0f, d.r * 2.0f);
        }
        return img;
    }
}
