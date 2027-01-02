#pragma once

// Conflagration's own look: a scratched black faceplate in an oxblood surround, thin engraved grey lines, element sigils, a ringed pentagram and
// a ram's head. All drawn here (no pictures to ship). Only Conflagration uses it.

#include "SkRite.h"

namespace cfl::skin
{
    inline bool day() { return sk::lightmode::on(); }
    inline juce::Colour bone (float a = 1.0f)  { return (day() ? juce::Colour (0xff2b2018) : juce::Colour (0xffded8cd)).withMultipliedAlpha (a); }
    inline juce::Colour etch (float a = 1.0f)  { return (day() ? juce::Colour (0xff66553f) : juce::Colour (0xff8f887e)).withMultipliedAlpha (a); }
    inline juce::Colour blood (float a = 1.0f) { return juce::Colour (0xffb5271a).withMultipliedAlpha (a); }
    inline juce::Colour plate() { return day() ? juce::Colour (0xfff3ecda) : juce::Colour (0xff121111); }

    inline void setTheme()
    {
       #ifdef SK_GRIMOIRE_KEEP
        sk::gm::ownDark() = { 0xff0c0b0b, 0xff131212, 0xff181716, 0xff070606, 0xff3a3734, 0xffded8cd, 0xff8b857d, 0xff8f887e, 0xff9e1b12, 0xffd8432a, 0xffd6d0c4, 0xff0c0b0b };
       #endif
    }

    // five elements: 0 fire, 1 water, 2 air, 3 earth, 4 spirit
    inline void sigil (juce::Graphics& g, juce::Point<float> c, float s, int kind, juce::Colour col, float w = 1.2f)
    {
        juce::Path p;
        if (kind == 4) { p.addEllipse (c.x - s * 0.7f, c.y - s * 0.7f, s * 1.4f, s * 1.4f); p.startNewSubPath (c.x - s, c.y); p.lineTo (c.x + s, c.y); p.startNewSubPath (c.x, c.y - s); p.lineTo (c.x, c.y + s); }
        else
        {
            const float up = kind == 0 || kind == 2 ? 1.0f : -1.0f;
            p.addTriangle (c.x, c.y - up * s * 0.82f, c.x + s * 0.9f, c.y + up * s * 0.66f, c.x - s * 0.9f, c.y + up * s * 0.66f);
            if (kind >= 2) { p.startNewSubPath (c.x - s, c.y + up * s * 0.1f); p.lineTo (c.x + s, c.y + up * s * 0.1f); }
        }
        g.setColour (col); g.strokePath (p, juce::PathStrokeType (w));
    }

    // the grain and the scratches of a used panel, always the same ones
    inline void wear (juce::Graphics& g, juce::Rectangle<float> r, int seed, float amount = 1.0f)
    {
        juce::Random rnd (seed);
        for (int i = 0; i < (int) (r.getWidth() * r.getHeight() / 260.0f); ++i)
        {
            const float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
            g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha ((day() ? 0.03f : 0.035f + rnd.nextFloat() * 0.04f) * amount));
            g.fillRect (x, y, 1.0f, 1.0f);
        }
        for (int i = 0; i < (int) (r.getWidth() / 60.0f); ++i)
        {
            const float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight(), len = 14.0f + rnd.nextFloat() * rnd.nextFloat() * 150.0f, a = -0.28f + rnd.nextFloat() * 0.2f;
            g.setColour (bone ((0.025f + 0.06f * rnd.nextFloat()) * amount));
            g.drawLine (x, y, juce::jmin (r.getRight(), x + std::cos (a) * len), juce::jlimit (r.getY(), r.getBottom(), y + std::sin (a) * len), 0.6f);
        }
    }

    // a rack screw's slot
    inline void slot (juce::Graphics& g, juce::Point<float> c)
    {
        const auto r = juce::Rectangle<float> (22.0f, 11.0f).withCentre (c);
        g.setColour (day() ? juce::Colour (0xffbfae8c) : juce::Colour (0xff4d0d09)); g.fillRoundedRectangle (r, 5.5f);
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawRoundedRectangle (r, 5.5f, 1.2f);
    }

    // a plate with a thin double rule
    inline void faceplate (juce::Graphics& g, juce::Rectangle<float> r, int seed, float strength = 1.0f)
    {
        g.setColour (juce::Colours::black.withAlpha (day() ? 0.08f : 0.45f)); g.fillRoundedRectangle (r.translated (0.0f, 2.0f).expanded (1.0f), 3.0f);
        g.setColour (plate()); g.fillRoundedRectangle (r, 3.0f);
        wear (g, r, seed, strength);
        g.setColour (etch (0.55f * strength)); g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (etch (0.22f * strength)); g.drawRect (r.reduced (4.5f), 0.8f);
    }

    // the window's ground: the oxblood cloth, and the black panel on it
    inline void ground (juce::Graphics& g, float w, float h)
    {
        if (! day())
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6c110b), w * 0.5f, h * 0.3f, juce::Colour (0xff3a0906), 0.0f, h, true)); g.fillRect (0.0f, 0.0f, w, h);
            const auto panel = juce::Rectangle<float> (8.0f, 4.0f, w - 16.0f, h - 8.0f);
            g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRect (panel.expanded (3.0f).translated (0.0f, 2.0f));
            g.setColour (juce::Colour (0xff0d0c0c)); g.fillRect (panel);
            wear (g, panel, 7, 1.0f);
        }
    }

    // the ringed pentagram, one point down; `lit` (0 to 1) draws that much of the star in ember
    inline juce::Point<float> starPoint (juce::Point<float> c, float r, int i)
    {
        const float a = juce::MathConstants<float>::pi * (0.5f + 0.4f * (float) i);
        return { c.x + std::cos (a) * r, c.y + std::sin (a) * r };
    }
    inline void pentagram (juce::Graphics& g, juce::Point<float> c, float r, float lit, float alpha = 1.0f)
    {
        g.setColour (etch (0.7f * alpha)); g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.3f);
        g.setColour (etch (0.4f * alpha)); g.drawEllipse (c.x - r - 5.0f, c.y - r - 5.0f, r * 2.0f + 10.0f, r * 2.0f + 10.0f, 1.0f);
        for (int e = 0; e < 5; ++e)
        {
            const auto a = starPoint (c, r, (e * 2) % 5), b = starPoint (c, r, (e * 2 + 2) % 5);
            g.setColour (etch (0.45f * alpha)); g.drawLine ({ a, b }, 1.2f);
            const float t = juce::jlimit (0.0f, 1.0f, lit * 5.0f - (float) e);
            if (t > 0.0f) { const auto to = a + (b - a) * t; g.setColour (blood (0.35f)); g.drawLine ({ a, to }, 5.0f); g.setColour (juce::Colour (0xffff7a3a)); g.drawLine ({ a, to }, 1.6f); }
        }
    }

    // a ram's head seen from the front, engraved: curled horns with their ridges, the long face, slit eyes, fur in short strokes. s: half the width
    inline void ram (juce::Graphics& g, juce::Point<float> c, float s, float alpha)
    {
        using P = juce::Point<float>;
        auto at = [&] (float x, float y) { return P (c.x + x * s, c.y + y * s); };
        juce::Random rnd (31);
        const float pi = juce::MathConstants<float>::pi;
        for (float side : { -1.0f, 1.0f })
        {
            // the horn: from the brow up and out, round and down, curling in to its tip
            const P hub = at (side * 0.62f, -0.12f);
            juce::Path outer, inner; std::vector<P> o, in;
            for (int i = 0; i <= 60; ++i)
            {
                const float t = (float) i / 60.0f, a = -2.62f + t * 1.72f * pi, rad = s * (0.50f - 0.33f * t), wid = s * (0.23f * (1.0f - t) + 0.012f);
                const P dir (side * std::cos (a), std::sin (a));
                o.push_back (hub + dir * (rad + wid * 0.5f)); in.push_back (hub + dir * juce::jmax (s * 0.02f, rad - wid * 0.5f));
            }
            outer.startNewSubPath (o[0]); inner.startNewSubPath (in[0]);
            for (size_t i = 1; i < o.size(); ++i) { outer.lineTo (o[i]); inner.lineTo (in[i]); }
            juce::Path body (outer); for (size_t i = in.size(); i-- > 0;) body.lineTo (in[i]); body.closeSubPath();
            g.setColour (etch (0.14f * alpha)); g.fillPath (body);
            g.setColour (etch (alpha)); g.strokePath (outer, juce::PathStrokeType (1.3f)); g.strokePath (inner, juce::PathStrokeType (1.0f));
            for (size_t i = 2; i + 3 < o.size(); i += 3)
            {
                juce::Path ridge; ridge.startNewSubPath (o[i]); ridge.quadraticTo ((o[i + 2] + in[i + 2]) * 0.5f + (o[i + 2] - o[i]) * 0.6f, in[i]);
                g.setColour (etch ((0.75f - 0.4f * (float) i / (float) o.size()) * alpha)); g.strokePath (ridge, juce::PathStrokeType (0.9f));
            }
            // the ear, out and down under the horn
            juce::Path ear; ear.startNewSubPath (at (side * 0.25f, -0.12f)); ear.quadraticTo (at (side * 0.50f, -0.08f), at (side * 0.60f, 0.12f)); ear.quadraticTo (at (side * 0.40f, 0.12f), at (side * 0.25f, 0.02f));
            g.setColour (etch (0.8f * alpha)); g.strokePath (ear, juce::PathStrokeType (1.0f));
            // the eye with its level pupil
            const P eye = at (side * 0.165f, -0.07f);
            juce::Path lid; lid.startNewSubPath (eye.x - s * 0.065f, eye.y); lid.quadraticTo (eye.x, eye.y - s * 0.052f, eye.x + s * 0.065f, eye.y); lid.quadraticTo (eye.x, eye.y + s * 0.040f, eye.x - s * 0.065f, eye.y); lid.closeSubPath();
            g.setColour (bone (alpha)); g.strokePath (lid, juce::PathStrokeType (1.0f)); g.fillRect (eye.x - s * 0.032f, eye.y - s * 0.008f, s * 0.064f, s * 0.018f);
            // the nostril
            juce::Path nose; nose.startNewSubPath (at (side * 0.022f, 0.50f)); nose.quadraticTo (at (side * 0.09f, 0.44f), at (side * 0.085f, 0.53f));
            g.setColour (bone (0.8f * alpha)); g.strokePath (nose, juce::PathStrokeType (1.2f));
        }
        juce::Path face; face.startNewSubPath (at (0.0f, -0.38f));
        face.quadraticTo (at (0.27f, -0.36f), at (0.28f, -0.10f)); face.cubicTo (at (0.28f, 0.10f), at (0.13f, 0.24f), at (0.14f, 0.48f)); face.quadraticTo (at (0.13f, 0.64f), at (0.0f, 0.65f));
        face.quadraticTo (at (-0.13f, 0.64f), at (-0.14f, 0.48f)); face.cubicTo (at (-0.13f, 0.24f), at (-0.28f, 0.10f), at (-0.28f, -0.10f)); face.quadraticTo (at (-0.27f, -0.36f), at (0.0f, -0.38f));
        g.setColour (etch (0.9f * alpha)); g.strokePath (face, juce::PathStrokeType (1.1f));
        g.strokePath ([&] { juce::Path m; m.startNewSubPath (at (0.0f, 0.52f)); m.lineTo (at (0.0f, 0.58f)); m.quadraticTo (at (0.05f, 0.62f), at (0.09f, 0.59f)); m.startNewSubPath (at (0.0f, 0.58f)); m.quadraticTo (at (-0.05f, 0.62f), at (-0.09f, 0.59f)); return m; }(), juce::PathStrokeType (1.0f));
        // fur: strokes falling away from the middle, and the beard
        for (int i = 0; i < 260; ++i)
        {
            const float x = rnd.nextFloat() * 0.5f - 0.25f, y = rnd.nextFloat() * 0.95f - 0.34f;
            if (! face.contains (at (x, y)) || (std::abs (std::abs (x) - 0.165f) < 0.09f && std::abs (y + 0.07f) < 0.08f)) continue;
            g.setColour (etch ((0.22f + 0.38f * rnd.nextFloat()) * alpha));
            g.drawLine ({ at (x, y), at (x * 1.16f, y + 0.035f + 0.03f * rnd.nextFloat()) }, 0.8f);
        }
        for (int i = 0; i < 34; ++i)
        {
            const float x = rnd.nextFloat() * 0.22f - 0.11f, len = 0.14f + rnd.nextFloat() * 0.24f * (1.0f - std::abs (x) * 5.0f);
            juce::Path hair; hair.startNewSubPath (at (x, 0.62f)); hair.quadraticTo (at (x * 1.2f + 0.03f * (rnd.nextFloat() - 0.5f), 0.62f + len * 0.6f), at (x * 0.5f, 0.62f + len));
            g.setColour (etch ((0.25f + 0.35f * rnd.nextFloat()) * alpha)); g.strokePath (hair, juce::PathStrokeType (0.8f));
        }
    }

    // a black cap with its white line, as on a hardware panel
    inline void cap (juce::Graphics& g, juce::Point<float> c, float r, float angle, float alpha = 1.0f)
    {
        g.setColour (juce::Colours::black.withAlpha ((day() ? 0.25f : 0.6f) * alpha)); g.fillEllipse (c.x - r, c.y - r + 2.5f, r * 2.0f, r * 2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff262423), c.x, c.y - r, juce::Colour (0xff060505), c.x, c.y + r, false)); g.setOpacity (alpha); g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (juce::Colour (0xff4a4642).withAlpha (alpha)); g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);
        g.setColour (juce::Colour (0xfff4efe6).withAlpha (alpha));
        g.drawLine ({ sk::rite::onCircle (c, r - 8.0f, angle), sk::rite::onCircle (c, r - 1.0f, angle) }, 2.4f);
    }

    // a jack: a nut and its hole (the stops of the fire's road)
    inline void jack (juce::Graphics& g, juce::Point<float> c, float r, bool lit)
    {
        juce::Path nut; nut.addPolygon (c, 6, r, 0.5f);
        g.setColour (juce::Colour (0xff4b4844)); g.fillPath (nut);
        g.setColour (etch (0.9f)); g.strokePath (nut, juce::PathStrokeType (0.8f));
        g.setColour (juce::Colour (0xff050404)); g.fillEllipse (c.x - r * 0.52f, c.y - r * 0.52f, r * 1.04f, r * 1.04f);
        g.setColour (lit ? juce::Colour (0xffff7a3a) : bone (0.45f)); g.drawEllipse (c.x - r * 0.52f, c.y - r * 0.52f, r * 1.04f, r * 1.04f, lit ? 1.8f : 1.0f);
    }

    // which element a card is
    inline int elementOf (const std::string& t)
    {
        if (t == "drive" || t == "scorch") return 0;
        if (t == "echo" || t == "canticle" || t == "mimic" || t == "reverb" || t == "crypt" || t == "labyrinth") return 1;
        if (t == "pitch" || t == "noise" || t == "tone" || t == "siren" || t == "static" || t == "nave") return 2;
        if (t == "filter" || t == "altar" || t == "scythe" || t == "vigil" || t == "sunder") return 3;
        return 4;
    }
}
