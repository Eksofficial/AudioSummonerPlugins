#pragma once

// Skins (opt-in): a different drawing for the kit's knobs, sliders, toggles and buttons.
//   skc::skin = 1  the rune ring: a dark glass lens inside a ring of twelve runes that light up as the value rises (for abstract plugins)
//   skc::skin = 2  the flask: a glass flask that fills with a glowing liquid (for organic plugins)
// Either skin also gives every slider the rune slider, every toggle a lantern and every button an iron frame.
// Nothing here has a colour of its own: the light is the plugin's skc::brass, the bright is skc::text, the glass skc::panel and
// the iron skc::line, so a plugin keeps its own palette. skc::skin is 0 (no skin) unless the plugin's editor sets it.

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <vector>

namespace sk::skin
{
    constexpr float kPi = juce::MathConstants<float>::pi;

    // the colours a skin draws with: a plugin's own (skc by default; a Rite passes its sk::rite::pal() ones)
    struct Cols { juce::Colour acc, bright, panel, bg, line, border, dim; };
    inline Cols skcCols() { return { skc::brass, skc::text, skc::panel, skc::bg, skc::line, skc::border, skc::dim }; }

    inline void glow (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col, float a)
    {
        g.setGradientFill (juce::ColourGradient (col.withAlpha (a), c.x, c.y, col.withAlpha (0.0f), c.x + r, c.y, true));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    }

    // twelve little runes, each a few strokes in a box about 8 wide and 10 high, centred on 0
    inline juce::Path runePath (int i, float s)
    {
        using P = juce::Point<float>;
        static const std::vector<std::vector<std::vector<P>>> R =
        {
            { { { 0, -5 }, { 0, 5 } }, { { 0, -5 }, { 4, -2 } }, { { 0, 0 }, { 4, -3 } } },
            { { { -3, -5 }, { -3, 5 } }, { { -3, -5 }, { 3, 0 }, { -3, 5 } } },
            { { { -3, -5 }, { 3, 5 } }, { { 3, -5 }, { -3, 5 } } },
            { { { 0, -5 }, { 0, 5 } }, { { -3, -2 }, { 3, 2 } } },
            { { { -3, 5 }, { 0, -5 }, { 3, 5 } }, { { -2, 1 }, { 2, 1 } } },
            { { { -3, -5 }, { -3, 5 } }, { { 3, -5 }, { 3, 5 } }, { { -3, 0 }, { 3, 0 } } },
            { { { 0, -5 }, { 4, 0 }, { 0, 5 }, { -4, 0 }, { 0, -5 } } },
            { { { -3, -5 }, { 3, -1 }, { -3, 3 } }, { { 0, 3 }, { 0, 6 } } },
            { { { -4, 5 }, { 0, -5 }, { 4, 5 } } },
            { { { 0, -5 }, { 0, 5 } }, { { -3, 2 }, { 0, -1 }, { 3, 2 } } },
            { { { -3, -5 }, { 3, 5 } }, { { -3, 5 }, { -3, -5 } } },
            { { { -4, -3 }, { 0, 5 }, { 4, -3 } }, { { 0, -5 }, { 0, 1 } } }
        };
        juce::Path p;
        for (const auto& line : R[(size_t) (i % 12)])
        {
            bool first = true;
            for (const auto& pt : line)
            {
                if (first) p.startNewSubPath (pt.x * s, pt.y * s); else p.lineTo (pt.x * s, pt.y * s);
                first = false;
            }
        }
        return p;
    }

    constexpr float kA0 = kPi * 1.2f, kA1 = kPi * 2.8f;   // the kit's 288 degree sweep

    // ---- skin 1: the rune ring
    inline void runeKnob (juce::Graphics& g, juce::Point<float> c, float r, float pos, bool hot, const Cols& k = skcCols())
    {
        const auto acc = k.acc, bright = k.bright;
        pos = juce::jlimit (0.0f, 1.0f, pos);
        const float a = kA0 + pos * (kA1 - kA0), rr = r + 8.5f;
        for (int i = 0; i < 12; ++i)
        {
            const float t = (float) i / 11.0f, an = kA0 + t * (kA1 - kA0);
            const bool lit = t <= pos + 0.001f && pos > 0.001f;
            auto gp = runePath (i, 0.8f);
            gp.applyTransform (juce::AffineTransform::rotation (an).translated (c.x + rr * std::sin (an), c.y - rr * std::cos (an)));
            if (lit)
            {
                g.setColour (acc.withAlpha (0.35f));
                g.strokePath (gp, juce::PathStrokeType (3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (hot ? bright : acc.brighter (0.4f));
                g.strokePath (gp, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            else
            {
                g.setColour (k.dim.withAlpha (0.4f));
                g.strokePath (gp, juce::PathStrokeType (1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        }
        const float br = r - 1.0f;
        g.setGradientFill (juce::ColourGradient (k.panel.brighter (0.55f), c.x - br * 0.4f, c.y - br * 0.55f, k.bg.darker (0.4f), c.x + br * 0.6f, c.y + br * 0.7f, false));
        g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
        g.setColour (acc.withAlpha (hot ? 0.9f : 0.6f));
        g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.2f);
        g.setColour (acc.withAlpha (0.22f));
        g.drawEllipse (c.x - br * 0.66f, c.y - br * 0.66f, br * 1.32f, br * 1.32f, 1.0f);
        {   // the glass's shine
            juce::Path sh;
            sh.addEllipse (c.x - br * 0.5f, c.y - br * 0.82f, br * 0.9f, br * 0.36f);
            sh.applyTransform (juce::AffineTransform::rotation (-0.45f, c.x, c.y));
            g.setColour (juce::Colours::white.withAlpha (0.16f));
            g.fillPath (sh);
        }
        const juce::Line<float> pl (c.x + br * 0.28f * std::sin (a), c.y - br * 0.28f * std::cos (a), c.x + br * 0.84f * std::sin (a), c.y - br * 0.84f * std::cos (a));
        g.setColour (acc.withAlpha (0.45f));
        g.drawLine (pl, 4.5f);
        g.setColour (juce::Colours::white);
        g.drawLine (pl, 2.0f);
        g.setColour (bright);
        g.fillEllipse (c.x - 2.2f, c.y - 2.2f, 4.4f, 4.4f);
    }

    // ---- skin 2: the flask
    inline void flaskKnob (juce::Graphics& g, juce::Point<float> c, float r, float pos, bool hot, const Cols& k = skcCols())
    {
        const auto acc = k.acc, bright = k.bright;
        pos = juce::jlimit (0.0f, 1.0f, pos);
        for (int i = 0; i < 11; ++i)
        {
            const float t = (float) i / 10.0f, an = kA0 + t * (kA1 - kA0);
            const bool lit = t <= pos + 0.001f && pos > 0.001f;
            g.setColour (lit ? acc : k.border.brighter (0.15f));
            g.drawLine (c.x + (r + 4.0f) * std::sin (an), c.y - (r + 4.0f) * std::cos (an), c.x + (r + 8.0f) * std::sin (an), c.y - (r + 8.0f) * std::cos (an), 1.8f);
        }
        g.setGradientFill (juce::ColourGradient (k.panel.brighter (0.6f), c.x - r * 0.5f, c.y - r * 0.6f, k.bg.darker (0.3f), c.x + r * 0.5f, c.y + r * 0.8f, false));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip;
            clip.addEllipse (c.x - r + 1.5f, c.y - r + 1.5f, r * 2.0f - 3.0f, r * 2.0f - 3.0f);
            g.reduceClipRegion (clip);
            const float level = c.y + r - 1.5f - (r * 2.0f - 3.0f) * juce::jmax (pos, 0.03f);
            juce::Path liq, surf;
            for (float x = c.x - r; x <= c.x + r + 0.5f; x += 1.5f)
            {
                const float y = level + 1.6f * std::sin ((x - c.x) * 0.38f);
                if (x == c.x - r) { liq.startNewSubPath (x, y); surf.startNewSubPath (x, y); } else { liq.lineTo (x, y); surf.lineTo (x, y); }
            }
            liq.lineTo (c.x + r + 1.0f, c.y + r); liq.lineTo (c.x - r, c.y + r); liq.closeSubPath();
            g.setGradientFill (juce::ColourGradient (acc.darker (0.65f), c.x, c.y + r, acc, c.x, level, false));
            g.fillPath (liq);
            g.setColour (acc.withAlpha (0.35f));
            g.strokePath (surf, juce::PathStrokeType (4.0f));
            g.setColour (bright.withAlpha (0.8f));
            g.strokePath (surf, juce::PathStrokeType (1.0f));
            g.setColour (bright.withAlpha (0.55f));   // two bubbles
            if (level < c.y + r * 0.5f) g.fillEllipse (c.x - r * 0.3f, c.y + r * 0.45f, 2.8f, 2.8f);
            if (level < c.y + r * 0.2f) g.fillEllipse (c.x + r * 0.28f, c.y + r * 0.2f, 2.0f, 2.0f);
        }
        g.setColour ((hot ? acc : k.line).brighter (0.15f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 3.2f);
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, r * 0.76f, r * 0.76f, 0.0f, -kPi * 0.62f, -kPi * 0.28f, true);
            g.strokePath (arc, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (k.line.brighter (0.4f));
        for (int k = 0; k < 4; ++k)
            g.fillEllipse (c.x + r * std::sin (k * kPi * 0.5f) - 1.2f, c.y - r * std::cos (k * kPi * 0.5f) - 1.2f, 2.4f, 2.4f);
    }

    // ---- the rune slider (both skins): the core draws a track from x0 to x1 at cy, lit from `from` to `pos` (pixels)
    inline void runeTrack (juce::Graphics& g, float x0, float x1, float cy, float pos, float from, bool hot, const Cols& k = skcCols())
    {
        const auto acc = k.acc, bright = k.bright;
        const float w = x1 - x0, lo = juce::jmin (from, pos), hi = juce::jmax (from, pos);
        g.setColour (k.border);
        g.drawLine (x0, cy, x1, cy, 3.0f);
        for (int t = 0; t <= 10; ++t)
        {
            const float tx = x0 + w * (float) t / 10.0f;
            g.setColour (tx >= lo - 0.5f && tx <= hi + 0.5f ? acc : k.border.brighter (0.1f));
            g.drawLine (tx, cy - 6.5f, tx, cy - 2.5f, 1.0f);
        }
        g.setColour (acc.withAlpha (0.4f));
        g.drawLine (lo, cy, hi, cy, 6.0f);
        g.setColour (hot ? acc.brighter (0.25f) : acc);
        g.drawLine (lo, cy, hi, cy, 3.0f);
        if (hot) glow (g, { pos, cy }, 11.0f, acc, 0.5f);
        const float kk = hot ? 8.0f : 7.0f;
        juce::Path d;
        d.addQuadrilateral (pos, cy - kk, pos + kk * 0.7f, cy, pos, cy + kk, pos - kk * 0.7f, cy);
        g.setGradientFill (juce::ColourGradient (k.panel.brighter (0.6f), pos - kk, cy - kk, k.bg, pos + kk, cy + kk, false));
        g.fillPath (d);
        g.setColour (hot ? bright : acc.brighter (0.3f));
        g.strokePath (d, juce::PathStrokeType (1.2f));
        g.setColour (bright);
        g.fillEllipse (pos - 1.6f, cy - 1.6f, 3.2f, 3.2f);
    }

    inline void runeSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float minPos, juce::Slider& s, bool hot)
    {
        float from = minPos;
        const auto range = s.getRange();
        if (range.getStart() < 0.0 && range.getEnd() > 0.0) from = (float) s.getPositionOfValue (0.0);
        runeTrack (g, (float) x, (float) (x + w), (float) y + (float) h * 0.5f, pos, from, hot);
    }

    // ---- the lantern (a toggle): dark glass when off, a flame when on. `phase` 0 to 1 makes the flame breathe.
    inline void lantern (juce::Graphics& g, juce::Rectangle<float> b, bool on, bool over, float phase, const Cols& k = skcCols())
    {
        const auto acc = k.acc, bright = k.bright;
        juce::Graphics::ScopedSaveState ss (g);
        const float sc = juce::jmin (b.getWidth(), b.getHeight()) / 28.0f;
        g.addTransform (juce::AffineTransform::scale (sc).translated (b.getCentreX() - 14.0f * sc, b.getCentreY() - 14.0f * sc));
        if (on) glow (g, { 14.0f, 13.0f }, 17.0f, acc, 0.4f);
        g.setColour (k.line.brighter (0.2f));
        g.drawLine (8.0f, 0.5f, 20.0f, 0.5f, 1.2f);
        g.drawLine (10.0f, 0.5f, 10.0f, 3.0f, 1.2f);
        g.drawLine (18.0f, 0.5f, 18.0f, 3.0f, 1.2f);
        juce::Path body;
        body.startNewSubPath (5, 3); body.lineTo (23, 3); body.lineTo (22, 5); body.lineTo (22, 22); body.lineTo (24, 25); body.lineTo (4, 25); body.lineTo (6, 22); body.lineTo (6, 5); body.closeSubPath();
        g.setGradientFill (juce::ColourGradient (k.panel.brighter (0.5f), 5, 3, k.bg.darker (0.3f), 23, 25, false));
        g.fillPath (body);
        g.setColour (on || over ? k.line.brighter (0.5f) : k.line);
        g.strokePath (body, juce::PathStrokeType (1.5f));
        if (on)
        {
            const float f = 1.0f + 0.07f * std::sin (phase * kPi * 2.0f);
            juce::Path fl;
            fl.startNewSubPath (14, 25 - 19 * f);
            fl.cubicTo (18, 25 - 13 * f, 20, 25 - 9 * f, 20, 20);
            fl.cubicTo (20, 23, 17, 24, 14, 24);
            fl.cubicTo (11, 24, 8, 23, 8, 20);
            fl.cubicTo (8, 25 - 9 * f, 10, 25 - 13 * f, 14, 25 - 19 * f);
            g.setGradientFill (juce::ColourGradient (bright, 14, 23, acc.withAlpha (0.1f), 14, 6, false));
            g.fillPath (fl);
            g.setColour (acc.withAlpha (0.85f));
            g.strokePath (fl, juce::PathStrokeType (1.0f));
        }
        else
        {
            g.setColour (k.line);
            g.drawLine (14, 17, 14, 21, 1.5f);
        }
        g.setColour (k.line.brighter (0.1f));
        g.fillRect (3.0f, 25.0f, 22.0f, 3.0f);
    }

    // ---- the iron button
    inline void ironButton (juce::Graphics& g, juce::Rectangle<float> b, const juce::String& text, bool over, bool down, bool on, const Cols& k = skcCols(), juce::Font font = skc::title (10.5f))
    {
        const auto acc = k.acc, bright = k.bright;
        if (over && ! down)
        {
            g.setColour (acc.withAlpha (0.16f));
            g.fillRoundedRectangle (b.expanded (2.0f), 5.0f);
        }
        g.setColour (down || on ? acc.darker (0.55f) : k.panel);
        g.fillRoundedRectangle (b, 3.0f);
        g.setColour (k.line.brighter (down ? 0.0f : 0.25f));
        g.drawRoundedRectangle (b.reduced (1.2f), 3.0f, 2.4f);
        g.setColour (acc.withAlpha (down || on || over ? 0.6f : 0.25f));
        g.drawRoundedRectangle (b.reduced (4.0f), 2.0f, 1.0f);
        g.setColour (k.line.brighter (0.4f));
        for (auto p : { b.getTopLeft() + juce::Point<float> (4, 4), b.getTopRight() + juce::Point<float> (-4, 4), b.getBottomLeft() + juce::Point<float> (4, -4), b.getBottomRight() + juce::Point<float> (-4, -4) })
            g.fillEllipse (p.x - 1.1f, p.y - 1.1f, 2.2f, 2.2f);
        g.setColour (down || on ? bright : (over ? bright : acc.brighter (0.25f)));
        g.setFont (font);
        g.drawFittedText (text, b.reduced (8.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
}
