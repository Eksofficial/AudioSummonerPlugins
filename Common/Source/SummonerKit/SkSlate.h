#pragma once

// The family's dark slate, for windows that draw their own panels (Temper and Prism's DARK key): a cool charcoal ground with a wash of ember
// from the middle down, panels with gilt corners and a small rune, keys and dials in the Rite style. No JUCE beyond graphics.

#include <juce_gui_basics/juce_gui_basics.h>
#include "Grimoire.h"
#include "SkTactile.h"

namespace sk::slate
{
    inline const juce::Colour bg { 0xff131519 }, bg2 { 0xff1f2328 }, bgHi { 0xff2a2f36 }, line { 0xff353c44 }, ink { 0xffe9eaed }, dim { 0xff8f9299 },
                              ember { 0xffd9622e }, emberHi { 0xfff08a52 }, glow { 0xffff7a4a }, screen { 0xff0c0d10 }, well { 0xff16181c };

    inline juce::Font font (float h) { return grimoire::display (h * 1.12f); }

    // four gilt L-brackets with a diamond on each side, like the Rite windows
    inline void corners (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float len, float th)
    {
        g.setColour (c);
        const float x0 = r.getX(), y0 = r.getY(), x1 = r.getRight(), y1 = r.getBottom();
        g.fillRect (x0, y0, len, th);           g.fillRect (x0, y0, th, len);
        g.fillRect (x1 - len, y0, len, th);     g.fillRect (x1 - th, y0, th, len);
        g.fillRect (x0, y1 - th, len, th);      g.fillRect (x0, y1 - len, th, len);
        g.fillRect (x1 - len, y1 - th, len, th); g.fillRect (x1 - th, y1 - len, th, len);
        auto diamond = [&] (float cx, float cy) { juce::Path d; d.addQuadrilateral (cx, cy - 2.5f, cx + 2.5f, cy, cx, cy + 2.5f, cx - 2.5f, cy); g.fillPath (d); };
        diamond (x0 + len + 4.0f, y0 + th * 0.5f); diamond (x1 - len - 4.0f, y0 + th * 0.5f);
        diamond (x0 + len + 4.0f, y1 - th * 0.5f); diamond (x1 - len - 4.0f, y1 - th * 0.5f);
    }

    // a small rune (one of twelve), stroked
    inline void rune (juce::Graphics& g, juce::Point<float> c, int glyph, float scale, juce::Colour col)
    {
        auto p = tactile::runePath (glyph, scale);
        p.applyTransform (juce::AffineTransform::translation (c.x, c.y));
        g.setColour (col); g.strokePath (p, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // the window: slate, a wash of ember from the middle down, gilt corners
    inline void backdrop (juce::Graphics& g, juce::Rectangle<float> b)
    {
        g.setColour (bg); g.fillRect (b);
        const auto t = ember.darker (0.7f);
        juce::ColourGradient wash (t.withAlpha (0.0f), 0.0f, b.getY(), t.withAlpha (0.40f), 0.0f, b.getBottom(), false);
        wash.addColour (0.42, t.withAlpha (0.0f));
        g.setGradientFill (wash); g.fillRect (b);
        corners (g, b.reduced (6.0f), ember.withAlpha (0.8f), 16.0f, 1.5f);
    }

    // a panel: charcoal, a soft shadow, a faint rim, gilt corners and a rune at the top right
    inline void panel (juce::Graphics& g, juce::Rectangle<float> r, float rad = 10.0f)
    {
        for (int i = 3; i >= 1; --i) { g.setColour (juce::Colours::black.withAlpha (0.10f)); g.fillRoundedRectangle (r.expanded ((float) i * 1.2f).translated (0.0f, 1.5f + (float) i), rad + (float) i * 1.2f); }
        g.setGradientFill (juce::ColourGradient (bg2.brighter (0.05f), 0.0f, r.getY(), bg2.darker (0.06f), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        corners (g, r.reduced (5.0f), ember.withAlpha (0.55f), 9.0f, 1.2f);
        if (r.getWidth() > 120.0f && r.getHeight() > 40.0f)
            rune (g, { r.getCentreX(), r.getY() + 7.0f }, ((int) r.getX() * 7 + (int) r.getY() * 3) / 5, 0.6f, ember.withAlpha (0.45f));
    }

    // an inset for readouts and groups
    inline void inset (juce::Graphics& g, juce::Rectangle<float> r, float rad = 9.0f)
    {
        g.setColour (well); g.fillRoundedRectangle (r, rad);
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawRoundedRectangle (r.reduced (1.5f), rad - 1.0f, 1.0f);
    }

    // a key: charcoal, a hairline rim; lit it takes the colour and a glow
    inline void key (juce::Graphics& g, juce::Rectangle<float> b, const juce::String& text, float fontH, bool on, bool over, bool down, juce::Colour lit)
    {
        const auto face = b.withTrimmedTop (down ? 1.0f : 0.0f);
        if (on) { g.setColour (lit.withAlpha (0.20f)); g.fillRoundedRectangle (face.expanded (1.5f), 7.0f); }
        g.setGradientFill (juce::ColourGradient ((on ? lit.darker (0.55f) : (over ? bgHi.brighter (0.08f) : bgHi)), face.getX(), face.getY(),
                                                 (on ? lit.darker (0.8f) : bg2), face.getX(), face.getBottom(), false));
        g.fillRoundedRectangle (face, 5.0f);
        g.setColour (on ? lit.withAlpha (0.9f) : (over ? ember.withAlpha (0.7f) : line)); g.drawRoundedRectangle (face.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (on ? lit.brighter (0.6f) : ink);
        g.setFont (font (fontH * 0.95f).withExtraKerningFactor (0.06f));
        g.drawText (text.toUpperCase(), face.reduced (2.0f, 0.0f), juce::Justification::centred, true);
    }

    // a dial: a thin track, an ember arc, a charcoal cap with a lit pointer
    inline void dial (juce::Graphics& g, juce::Point<float> c, float R, float n)
    {
        auto dir = [] (float t) { const float a = juce::degreesToRadians (-135.0f + 270.0f * t); return juce::Point<float> (std::sin (a), -std::cos (a)); };
        const float ringR = R * 0.82f, ringW = R * 0.14f, capR = R * 0.60f;
        g.setColour (line);
        for (float t : { 0.0f, 0.5f, 1.0f }) { const auto d = dir (t); g.drawLine (c.x + d.x * R * 0.9f, c.y + d.y * R * 0.9f, c.x + d.x * R * 1.06f, c.y + d.y * R * 1.06f, 1.4f); }
        juce::Path track; track.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.strokePath (track, juce::PathStrokeType (ringW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (n > 0.002f)
        {
            juce::Path arc; arc.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (-135.0f + 270.0f * n), true);
            g.setColour (ember.withAlpha (0.35f)); g.strokePath (arc, juce::PathStrokeType (ringW * 1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (emberHi); g.strokePath (arc, juce::PathStrokeType (ringW * 0.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        for (int i = 4; i >= 1; --i) { const float e = (float) i * 1.4f; g.setColour (juce::Colours::black.withAlpha (0.07f)); g.fillEllipse (c.x - capR - e, c.y - capR - e + 2.5f, (capR + e) * 2.0f, (capR + e) * 2.0f); }
        g.setGradientFill (juce::ColourGradient (bgHi.brighter (0.1f), c.x - capR * 0.5f, c.y - capR, bg.darker (0.2f), c.x + capR * 0.5f, c.y + capR, false));
        g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
        g.setColour (line.brighter (0.3f)); g.drawEllipse (c.x - capR + 0.5f, c.y - capR + 0.5f, capR * 2.0f - 1.0f, capR * 2.0f - 1.0f, 1.0f);
        const auto d = dir (n);
        g.setColour (glow.withAlpha (0.35f)); g.drawLine (c.x + d.x * capR * 0.45f, c.y + d.y * capR * 0.45f, c.x + d.x * capR * 0.88f, c.y + d.y * capR * 0.88f, 4.5f);
        g.setColour (juce::Colour (0xffefe3cf)); g.drawLine (c.x + d.x * capR * 0.45f, c.y + d.y * capR * 0.45f, c.x + d.x * capR * 0.88f, c.y + d.y * capR * 0.88f, 2.2f);
    }
}
