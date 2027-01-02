#pragma once

// Conflagration's own look: a scratched black faceplate in an oxblood surround, thin engraved grey lines, element sigils, a ringed pentagram and
// a ram's head. All drawn here but the ram, which is an engraving from Art/. Only Conflagration uses it.

#include "SkRite.h"
#include "ConflagrationAssets.h"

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

    // the ram: an engraving of our own (tools/engravings/ram.py, sculpted and lit in Blender), white in the file's alpha. s: half its width
    inline void ram (juce::Graphics& g, juce::Point<float> c, float s, float alpha)
    {
        const auto im = juce::ImageCache::getFromMemory (cflart::ram_png, cflart::ram_pngSize);
        juce::Graphics::ScopedSaveState keep (g);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setColour (juce::Colour (0xffded8cd).withAlpha (alpha));
        g.drawImage (im, juce::Rectangle<float> (s * 2.0f, s * 2.0f).withCentre (c), juce::RectanglePlacement::centred, true);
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
