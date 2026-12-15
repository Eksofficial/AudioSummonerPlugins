#pragma once

// Light mode (opt-in, 2026-12-15): the same window with its blacks and dark greys turned into light greys. Nothing else changes: the layout,
// the pictures, the accents and every other colour stay the plugin's own. Dark backgrounds and lines become light greys, and the light text
// (white, bone, pale) becomes dark grey so it stays readable. The person's choice is kept in AudioSummoner/light-mode.txt and shared by every
// plugin that has the key. A plugin opts in with Editor::enableLightMode() (Hand windows, an "L" key in the header) or
// Editor::enableLightMode (paletteFn) (Rite windows, a row in the settings).

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>

namespace sk::lightmode
{
    inline juce::File file()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AudioSummoner").getChildFile ("light-mode.txt");
    }
    inline bool& flag() { static bool f = false; return f; }
    inline bool& loaded() { static bool l = false; return l; }
    inline bool on()
    {
        if (! loaded()) { loaded() = true; const auto f = file(); flag() = f.existsAsFile() && f.loadFileAsString().contains ("light=1"); }
        return flag();
    }
    inline void set (bool v)
    {
        loaded() = true; flag() = v;
        const auto f = file();
        f.getParentDirectory().createDirectory();
        f.replaceWithText (juce::String ("light=") + (v ? "1" : "0"));
    }

    // A dark colour becomes a light grey (the darker it was, the lighter it is now); a light colour (text) becomes a dark grey. Alpha is kept.
    inline juce::Colour toLight (juce::Colour c)
    {
        const float b = c.getPerceivedBrightness();
        const float v = b <= 0.45f ? 0.50f - 0.35f * b : 0.35f * (1.0f - b) + 0.03f;
        // cool slate tint, like brushed grey metal
        return juce::Colour::fromFloatRGBA (juce::jmin (1.0f, v * 0.94f), juce::jmin (1.0f, v * 0.99f),
                                            juce::jmin (1.0f, v * 1.09f), c.getFloatAlpha());
    }

    // a flat cool slate grey of a given lightness (Beastiary's body, cards and text in the light look; the screens stay dark)
    inline juce::Colour tone (float v, float alpha = 1.0f)
    {
        return juce::Colour::fromFloatRGBA (juce::jmin (1.0f, v * 0.94f), juce::jmin (1.0f, v * 0.99f), juce::jmin (1.0f, v * 1.09f), alpha);
    }
    // the same in warm cream (Rite windows)
    inline juce::Colour toneCream (float v, float alpha = 1.0f)
    {
        return juce::Colour::fromFloatRGBA (juce::jmin (1.0f, v * 1.10f), juce::jmin (1.0f, v * 1.06f), juce::jmin (1.0f, v * 0.93f), alpha);
    }
}
