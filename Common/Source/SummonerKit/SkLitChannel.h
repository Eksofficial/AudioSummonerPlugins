#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// The lit channel: the slider of the Pillars (SkConsole.h's Fader, the game dial's slider in SkGameBand.h, and the foot strips of Prism and Temper, which have their own windows). A recessed
// dark channel with no knob: it fills with the plugin's light up to a bright edge, and the edge is where the value is. It is drawn in code in every look;
// in the 3D look it covers the narrower slot (and its rim) that the rendered plates carry, so the plates do not need a render of their own for it.
namespace sk::litch
{
    // track: the 4 px line the value runs along (the mouse mapping stays the caller's); n: 0..1. Returns the middle of the bright edge.
    inline juce::Point<float> draw (juce::Graphics& g, juce::Rectangle<float> track, float n, juce::Colour lit, bool dark)
    {
        n = juce::jlimit (0.0f, 1.0f, n);
        const auto ch = track.expanded (3.0f, 3.5f);                                                 // the channel (the plates' slot rim is 2 px round the track)
        g.setColour (dark ? juce::Colours::white.withAlpha (0.10f) : juce::Colours::white.withAlpha (0.45f));
        g.fillRoundedRectangle (ch.translated (0.0f, 1.0f), 3.0f);                                    // the lower lip catches the light
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff050709), ch.getX(), ch.getY(), juce::Colour (0xff171c21), ch.getX(), ch.getBottom(), false));
        g.fillRoundedRectangle (ch, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.8f)); g.drawRoundedRectangle (ch.reduced (0.4f), 2.7f, 0.8f);

        const float x = track.getX() + track.getWidth() * n;
        const auto in = ch.reduced (2.0f, 2.0f);
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (ch.reduced (0.8f), 2.4f); g.reduceClipRegion (clip);  // the light stays in the channel
        if (x - in.getX() > 1.5f)
        {
            const auto bar = in.withRight (x);
            juce::ColourGradient gr (lit.withMultipliedBrightness (0.36f), bar.getX(), 0.0f, lit, bar.getRight(), 0.0f, false);
            g.setGradientFill (gr); g.fillRoundedRectangle (bar, 1.2f);
            g.setColour (juce::Colours::white.withAlpha (0.10f)); g.fillRect (bar.withHeight (1.0f));   // the top of the light, a touch brighter
        }
        juce::ColourGradient glow (lit.withAlpha (0.75f), x, ch.getCentreY(), lit.withAlpha (0.0f), x + 11.0f, ch.getCentreY(), true);
        g.setGradientFill (glow); g.fillRect (juce::Rectangle<float> (x - 11.0f, ch.getY(), 22.0f, ch.getHeight()));
        g.setColour (lit.interpolatedWith (juce::Colours::white, 0.82f)); g.fillRoundedRectangle (x - 1.1f, ch.getY() + 1.4f, 2.2f, ch.getHeight() - 2.8f, 1.0f);
        return { x, ch.getCentreY() };
    }

    // the same channel standing up, 0 at the bottom (Vault's shimmer voices). line: the 4 px line the value runs along
    inline void drawUp (juce::Graphics& g, juce::Rectangle<float> line, float n, juce::Colour lit, bool dark)
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi).translated (line.getX(), line.getBottom()));
        draw (g, { 0.0f, 0.0f, line.getHeight(), line.getWidth() }, n, lit, dark);
    }
}
