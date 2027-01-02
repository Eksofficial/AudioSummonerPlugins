#pragma once

// Conflagration's own look: matte charcoal panels, quiet knobs, thin grey lettering, and one black screen with a red glow where a horned skull
// stands in drifting sparks. The skull is an engraving from Art/; everything else is drawn here. Only Conflagration uses it.

#include "SkRite.h"
#include "ConflagrationAssets.h"
#include <map>

namespace cfl::skin
{
    inline bool day() { return sk::lightmode::on(); }
    inline juce::Colour bone (float a = 1.0f)  { return (day() ? juce::Colour (0xff232327) : juce::Colour (0xffd8d8db)).withMultipliedAlpha (a); }
    inline juce::Colour etch (float a = 1.0f)  { return (day() ? juce::Colour (0xff74747c) : juce::Colour (0xff7e7e84)).withMultipliedAlpha (a); }
    inline juce::Colour blood (float a = 1.0f) { return juce::Colour (0xffb01f38).withMultipliedAlpha (a); }
    inline juce::Colour spark (float a = 1.0f) { return juce::Colour (0xffe8304a).withMultipliedAlpha (a); }
    inline juce::Colour plate() { return day() ? juce::Colour (0xffe9e9ec) : juce::Colour (0xff202022); }

    inline void setTheme()
    {
       #ifdef SK_GRIMOIRE_KEEP
        sk::gm::ownDark() = { 0xff0e0e10, 0xff1c1c1e, 0xff262628, 0xff09090a, 0xff3c3c40, 0xffd8d8db, 0xff8a8a90, 0xff6a6a70, 0xffb01f38, 0xffe8304a, 0xff38383c, 0xfff4f4f6 };
       #endif
    }
    // the window's lettering: a thin sans (the kit keeps its faces in one place, so they are set there)
    inline void setFaces()
    {
        sk::gm::Kept::get().book   = juce::Typeface::createSystemTypefaceFor (cflart::IBMPlexSansCondensedMedium_ttf, (size_t) cflart::IBMPlexSansCondensedMedium_ttfSize);
        sk::gm::Kept::get().italic = juce::Typeface::createSystemTypefaceFor (cflart::IBMPlexSansCondensedRegular_ttf, (size_t) cflart::IBMPlexSansCondensedRegular_ttfSize);
    }

    // a soft matte panel
    inline void faceplate (juce::Graphics& g, juce::Rectangle<float> r, float strength = 1.0f)
    {
        sk::gm::panel (g, r, 7.0f, plate().withMultipliedAlpha (0.35f + 0.65f * strength), 0.5f * strength, 0.0f, {}, strength > 0.8f);
    }

    // the window's ground, flat and nearly black
    inline void ground (juce::Graphics& g, float w, float h)
    {
        g.setColour (day() ? juce::Colour (0xffd6d6da) : juce::Colour (0xff121214)); g.fillRect (0.0f, 0.0f, w, h);
    }

    // the five points of the ringed star, one point down
    inline juce::Point<float> starPoint (juce::Point<float> c, float r, int i)
    {
        const float a = juce::MathConstants<float>::pi * (0.5f + 0.4f * (float) i);
        return { c.x + std::cos (a) * r, c.y + std::sin (a) * r };
    }
    // hairlines over the skull; `lit` (0 to 1) draws that much of the star in red
    inline void pentagram (juce::Graphics& g, juce::Point<float> c, float r, float lit)
    {
        const auto ink = juce::Colour (0xff8a8a90).withAlpha (0.38f);
        g.setColour (ink); g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);
        for (int e = 0; e < 5; ++e)
        {
            const auto a = starPoint (c, r, (e * 2) % 5), b = starPoint (c, r, (e * 2 + 2) % 5);
            g.setColour (ink); g.drawLine ({ a, b }, 1.0f);
            const float t = juce::jlimit (0.0f, 1.0f, lit * 5.0f - (float) e);
            if (t > 0.0f) { const auto to = a + (b - a) * t; g.setColour (spark (0.18f)); g.drawLine ({ a, to }, 5.0f); g.setColour (spark (0.9f)); g.drawLine ({ a, to }, 1.2f); }
        }
    }

    // sparks drifting round the screen's middle, more and brighter as the fire rises. `near` is the share drawn this pass (behind, then before)
    inline void sparks (juce::Graphics& g, juce::Point<float> c, float r, float fire, double t, bool front)
    {
        juce::Random rnd (front ? 41 : 17);
        const int n = front ? 110 : 620;
        for (int i = 0; i < n; ++i)
        {
            const float u = rnd.nextFloat(), d = r * (0.35f + 1.05f * std::sqrt (rnd.nextFloat())), a0 = rnd.nextFloat() * juce::MathConstants<float>::twoPi,
                        speed = (0.02f + 0.07f * rnd.nextFloat()) * (1.0f + 2.5f * fire), phase = rnd.nextFloat() * 6.28f, size = 0.8f + 1.5f * rnd.nextFloat() * rnd.nextFloat();
            if (u > 0.45f + 0.55f * fire) continue;
            const float a = a0 + (float) (t * speed), wob = std::sin ((float) t * 0.7f + phase) * r * 0.04f;
            const float x = c.x + std::cos (a) * (d + wob), y = c.y + std::sin (a) * (d + wob) * 0.94f;
            const float glow = (0.35f + 0.35f * std::sin ((float) t * 1.9f + phase * 3.0f)) * (0.55f + 0.75f * fire);
            g.setColour ((i % 5 == 0 ? juce::Colour (0xffb03a9c) : i % 7 == 0 ? juce::Colour (0xffff8a4a) : juce::Colour (0xffe8304a)).withAlpha (juce::jlimit (0.05f, 1.0f, glow + 0.2f)));
            g.fillEllipse (x - size * 0.5f, y - size * 0.5f, size, size);
        }
    }

    // the skull: its slate print, and over it what the fire lights from below. s: half its width. Scaled once and kept: the screen repaints often.
    inline void ram (juce::Graphics& g, juce::Point<float> c, float s, float fire)
    {
        const float z = juce::jlimit (1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const int px = juce::jmax (8, juce::roundToInt (s * 2.0f * z));
        static std::map<std::pair<int, bool>, juce::Image> made;
        auto scaled = [px] (bool ember)
        {
            auto& im = made[{ px, ember }];
            if (im.isNull()) { if (made.size() > 8) { made.clear(); } const auto src = juce::ImageCache::getFromMemory (ember ? cflart::ram_ember_png : cflart::ram_png, ember ? cflart::ram_ember_pngSize : cflart::ram_pngSize);
                               const auto out = src.rescaled (px, px, juce::Graphics::highResamplingQuality); made[{ px, ember }] = out; return out; }
            return im;
        };
        const auto place = juce::AffineTransform::scale (s * 2.0f / (float) px).translated (c.x - s, c.y - s);
        g.setColour (juce::Colour (0xff8d939c).interpolatedWith (juce::Colour (0xff8a7478), fire).withAlpha (0.88f));
        g.drawImageTransformed (scaled (false), place, true);
        g.setColour (juce::Colour (0xff9a2038).interpolatedWith (juce::Colour (0xffff5a38), fire).withAlpha (0.20f + 0.80f * fire));
        g.drawImageTransformed (scaled (true), place, true);
    }

    // a knob, its line at `angle` (clockwise from the top)
    inline void cap (juce::Graphics& g, juce::Point<float> c, float r, float angle, float alpha = 1.0f)
    {
        const float a = juce::MathConstants<float>::pi * 0.75f;
        sk::gm::softKnob (g, c, r, -a, a, angle, alpha);
    }

    // a small round point of the signal's road, or a stop on the fire's
    inline void jack (juce::Graphics& g, juce::Point<float> c, float r, bool lit)
    {
        g.setColour (day() ? juce::Colour (0xffc4c4ca) : juce::Colour (0xff2c2c30)); g.fillEllipse (c.x - r * 0.75f, c.y - r * 0.75f, r * 1.5f, r * 1.5f);
        if (lit) { g.setColour (spark (0.25f)); g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f); }
        g.setColour (lit ? spark() : etch (0.8f)); g.fillEllipse (c.x - r * 0.32f, c.y - r * 0.32f, r * 0.64f, r * 0.64f);
    }
}
