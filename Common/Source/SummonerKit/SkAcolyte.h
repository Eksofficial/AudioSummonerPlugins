#pragma once

// Opt-in "Acolyte" look (from the Figma Make design for Liturgy): the dark engraved knob, near-black square cards with a
// gold hairline, Cinzel. Nothing here runs unless a plugin sets skc::acolyte = true (Liturgy does; every other plugin
// is untouched). Plain JUCE drawing, no state.

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace sk::acolyte
{
    constexpr float kPi = juce::MathConstants<float>::pi;

    // near-black warm ground and the gold hairlines of the export
    inline juce::Colour cardTop()    { return juce::Colour (0xff181610); }
    inline juce::Colour cardBottom() { return juce::Colour (0xff0d0d0a); }
    inline juce::Colour edge()       { return juce::Colour (0xff3a3020); }
    inline juce::Colour goldDim()    { return juce::Colour (0xff806b40); }

    inline juce::Font cinzel (float h, float kern = 0.0f)
    {
       #if SK_HAS_CINZEL
        static const juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (SkFonts::CinzelBold_ttf, (size_t) SkFonts::CinzelBold_ttfSize);
        if (face != nullptr)
            return juce::Font (juce::FontOptions (face).withHeight (h)).withExtraKerningFactor (kern);
       #endif
        return juce::Font (juce::FontOptions ("Georgia", h, juce::Font::bold)).withExtraKerningFactor (kern);
    }

    // The export's knob. R is the radius of the whole dial including the tick ring; the sweep is -138 to +138 degrees.
    // The value bar is the accent colour (the plugin's own: Liturgy's teal).
    inline void knob (juce::Graphics& g, juce::Point<float> c, float R, float pos, bool hot, juce::Colour accent)
    {
        const float k = R / 40.0f;                                   // the export draws its small knob in an 80 px box
        auto at = [&c] (float r, float a) { return juce::Point<float> (c.x + r * std::sin (a), c.y - r * std::cos (a)); };

        for (int i = 0; i < 17; ++i)                                 // 17 ticks, every third longer and brighter
        {
            const float a = juce::degreesToRadians (-138.0f + (float) i * 17.25f);
            const bool major = i % 3 == 0;
            g.setColour (major ? goldDim() : juce::Colour (0xff4a4233));
            const auto p0 = at (R - 1.0f * k, a), p1 = at (R - (major ? 8.0f : 6.0f) * k, a);
            g.drawLine (p0.x, p0.y, p1.x, p1.y, 1.0f);
        }

        const float br = R * 0.7375f;                                // body 59 of 80
        juce::Path body; body.addEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
        juce::DropShadow (juce::Colour (0xff050504), (int) (9 * k), { 0, (int) (6 * k) }).drawForPath (g, body);
        g.setColour (juce::Colour (0xff090a08)); g.fillEllipse (c.x - br - 4 * k, c.y - br - 4 * k, (br + 4 * k) * 2.0f, (br + 4 * k) * 2.0f);
        g.setColour (juce::Colour (0xff3e3729)); g.drawEllipse (c.x - br - 4.5f * k, c.y - br - 4.5f * k, (br + 4.5f * k) * 2.0f, (br + 4.5f * k) * 2.0f, 1.0f);
        const float d = br * 2.0f;
        juce::ColourGradient face (juce::Colour (0xff3c3b35), c.x - d * 0.15f, c.y - d * 0.21f,
                                   juce::Colour (0xff0b0c0a), c.x - d * 0.15f + d * 0.665f, c.y - d * 0.21f, true);
        face.addColour (0.52, juce::Colour (0xff181915));
        g.setGradientFill (face); g.fillPath (body);
        g.setColour (hot ? juce::Colour (0xff6a6354) : juce::Colour (0xff514b3f)); g.drawEllipse (c.x - br, c.y - br, d, d, 1.0f);
        g.setColour (juce::Colour (0xffac8e49).withAlpha (0.16f)); g.drawEllipse (c.x - br + 7 * k, c.y - br + 7 * k, d - 14 * k, d - 14 * k, 1.0f);

        const float a = juce::degreesToRadians (-138.0f + juce::jlimit (0.0f, 1.0f, pos) * 276.0f);
        const auto b0 = at (R - 5.0f * k, a), b1 = at (R - 18.0f * k, a);
        g.setColour (accent.withAlpha (hot ? 0.38f : 0.25f)); g.drawLine (b0.x, b0.y, b1.x, b1.y, 6.0f * juce::jmax (0.6f, k));
        g.setColour (accent);                                  g.drawLine (b0.x, b0.y, b1.x, b1.y, 2.0f * juce::jmax (0.7f, k));
    }
}
