#pragma once

// Liturgy's plate backdrop, from the Figma Make design "Acolyte": two slow orbits with diamond markers, the breathing
// sigil and a pulsing glow, drawn natively behind the gears. Animation durations are the export's CSS ones:
// orbit outer 42 s, orbit inner 29 s (the other way), sigil breathe 4.8 s ease-in-out, glow 3 s ease-in-out.
// It reads only the clock (UI thread); it draws under the gears and does not change what they show.

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace ltg::art
{
    inline float ease (float t) { t = juce::jlimit (0.0f, 1.0f, t); return t * t * (3.0f - 2.0f * t); }

    // 0 -> 1 -> 0 over `period` seconds, eased on each half (the CSS 0% / 50% / 100% keyframes)
    inline float pingPong (double secs, double period)
    {
        const float p = (float) std::fmod (secs / period, 1.0);
        return ease (p < 0.5f ? p * 2.0f : (1.0f - p) * 2.0f);
    }

    // the sigil's strokes in its 180 x 180 box: [0] circles, rays and claws, [1] the diamond, [2] the eye
    struct Sigil
    {
        juce::Path rays, main, eye;
        Sigil()
        {
            rays = juce::Drawable::parseSVGPath ("M90 15v28M90 137v28M15 90h28M137 90h28M37 37l20 20M123 123l20 20M143 37l-20 20M57 123l-20 20");
            rays.addEllipse (22.0f, 22.0f, 136.0f, 136.0f);
            rays.addEllipse (39.0f, 39.0f, 102.0f, 102.0f);
            rays.addPath (juce::Drawable::parseSVGPath ("m74 48-12-21M106 48l12-21M67 128l-15 20M113 128l15 20"));
            main = juce::Drawable::parseSVGPath ("M90 36 122 94 90 144 58 94 90 36Zm0 26L72 94l18 27 18-27L90 62Z");
            eye  = juce::Drawable::parseSVGPath ("M55 93q35-31 70 0-35 31-70 0Zm35-11a11 11 0 1 0 0 22 11 11 0 0 0 0-22Z");
        }
    };

    inline void diamond (juce::Graphics& g, juce::Point<float> p, juce::Colour edge, juce::Colour fill)
    {
        juce::Path d;
        d.addRectangle (-2.5f, -2.5f, 5.0f, 5.0f);
        d.applyTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::pi * 0.25f).translated (p.x, p.y));
        g.setColour (fill); g.fillPath (d);
        g.setColour (edge); g.strokePath (d, juce::PathStrokeType (1.0f));
    }

    // An elliptical orbit with two diamonds travelling round it (a full turn in `period` seconds, negative = the other way).
    inline void orbit (juce::Graphics& g, juce::Point<float> c, float rx, float ry, double secs, double period, bool dashed,
                       juce::Colour line, juce::Colour marker, juce::Colour ground)
    {
        juce::Path e;
        e.addEllipse (c.x - rx, c.y - ry, rx * 2.0f, ry * 2.0f);
        g.setColour (line);
        if (dashed)
        {
            juce::Path d; const float dash[] = { 3.0f, 3.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (d, e, dash, 2);
            g.fillPath (d);
        }
        else g.strokePath (e, juce::PathStrokeType (1.0f));

        const float turn = (float) (std::fmod (secs / std::abs (period), 1.0) * 2.0 * juce::MathConstants<double>::pi) * (period < 0.0 ? -1.0f : 1.0f);
        for (float a0 : { 5.4f, 2.3f })   // the two markers sit apart on the orbit
        {
            const float a = a0 + turn;
            diamond (g, { c.x + rx * std::sin (a), c.y - ry * std::cos (a) }, marker, ground);
        }
    }

    // the whole backdrop: call it after the plate's grid and before the gears
    inline void backdrop (juce::Graphics& g, juce::Point<float> c, double secs, juce::Colour glowColour, juce::Colour line,
                          juce::Colour gold, juce::Colour ember, juce::Colour ground)
    {
        static const Sigil sigil;

        orbit (g, c, 204.0f, 80.0f, secs, 42.0, false, line.withAlpha (0.30f), gold.withAlpha (0.7f), ground);
        orbit (g, c, 134.0f, 52.0f, secs, -29.0, true, line.withAlpha (0.26f), gold.withAlpha (0.6f), ground);

        // pulse behind the sigil: 3 s, a quiet teal glow that swells and fades
        const float ep = pingPong (secs, 3.0);
        const float es = 0.8f + 0.35f * ep, eo = 0.04f + 0.10f * ep;
        const float R = 82.0f * es;
        juce::ColourGradient gr (glowColour.withAlpha (eo * 2.0f), c.x, c.y, glowColour.withAlpha (0.0f), c.x + R, c.y, true);
        g.setGradientFill (gr);
        g.fillEllipse (c.x - R, c.y - R * 0.8f, R * 2.0f, R * 1.6f);

        // the sigil: 170 px from its 180 box, breathing over 4.8 s (opacity .74 to 1, scale .99 to 1.015), kept faint
        const float bp = pingPong (secs, 4.8);
        const float bo = 0.74f + 0.26f * bp, bs = (170.0f / 180.0f) * (0.99f + 0.025f * bp);
        const auto tf = juce::AffineTransform::translation (-90.0f, -90.0f).scaled (bs).translated (c.x, c.y);
        auto stroke = [&] (const juce::Path& p, juce::Colour col, float w, float a)
        {
            g.setColour (col.withAlpha (0.18f * a * bo)); g.strokePath (p, juce::PathStrokeType (w * 3.5f), tf);   // soft glow
            g.setColour (col.withAlpha (a * bo));         g.strokePath (p, juce::PathStrokeType (w), tf);
        };
        stroke (sigil.rays, glowColour, 0.8f, 0.42f);
        stroke (sigil.main, gold,       1.1f, 0.55f);
        stroke (sigil.eye,  ember,      1.0f, 0.55f);
    }
}
