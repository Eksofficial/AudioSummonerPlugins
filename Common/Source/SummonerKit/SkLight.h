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
   #ifdef SK_LIGHT_PARCHMENT
    // Opt-in (a plugin defines SK_LIGHT_PARCHMENT, 2026-12-18): the light look is warm parchment with dark brown ink instead of cool grey, the
    // same as Warband's Light skin. The callers keep their lightness numbers (0.06 text, 0.30 dim, 0.50 border, 0.66 body, 0.80 card); this
    // maps each onto the parchment ramp, so no layout or drawing code changes.
    inline juce::Colour parchment (float v, float alpha = 1.0f)
    {
        struct Stop { float v; juce::uint32 c; };
        static const Stop stops[] = { { 0.00f, 0xff1f1610 }, { 0.06f, 0xff2b2018 }, { 0.30f, 0xff66553f }, { 0.50f, 0xffc4b392 },
                                      { 0.55f, 0xffcbbb9b }, { 0.66f, 0xfff2ebda }, { 0.72f, 0xfff7f1e2 }, { 0.80f, 0xfffbf7ec }, { 1.00f, 0xffffffff } };
        constexpr int n = (int) (sizeof (stops) / sizeof (stops[0]));
        v = juce::jlimit (0.0f, 1.0f, v);
        for (int i = 1; i < n; ++i)
            if (v <= stops[i].v)
            {
                const float t = (v - stops[i - 1].v) / (stops[i].v - stops[i - 1].v);
                return juce::Colour (stops[i - 1].c).interpolatedWith (juce::Colour (stops[i].c), t).withAlpha (alpha);
            }
        return juce::Colour (stops[n - 1].c).withAlpha (alpha);
    }
   #endif

    inline juce::File file()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AudioSummoner").getChildFile ("light-mode.txt");
    }
    inline bool& flag() { static bool f = false; return f; }
    inline bool& loaded() { static bool l = false; return l; }
    inline bool on()
    {
       #ifdef SK_NO_LIGHT
        return false;   // a window that has no Light mode of its own (Sanctum's rendered cards): the shared setting does not touch it
       #endif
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
       #ifdef SK_LIGHT_PARCHMENT
        return parchment (v, c.getFloatAlpha());
       #endif
        // cool slate tint, like brushed grey metal
        return juce::Colour::fromFloatRGBA (juce::jmin (1.0f, v * 0.94f), juce::jmin (1.0f, v * 0.99f),
                                            juce::jmin (1.0f, v * 1.09f), c.getFloatAlpha());
    }

    // a flat cool slate grey of a given lightness (Beastiary's body, cards and text in the light look; the screens stay dark)
    inline juce::Colour tone (float v, float alpha = 1.0f)
    {
       #ifdef SK_LIGHT_PARCHMENT
        return parchment (v, alpha);
       #endif
        return juce::Colour::fromFloatRGBA (juce::jmin (1.0f, v * 0.94f), juce::jmin (1.0f, v * 0.99f), juce::jmin (1.0f, v * 1.09f), alpha);
    }
    // the same in warm cream (Rite windows)
    inline juce::Colour toneCream (float v, float alpha = 1.0f)
    {
       #ifdef SK_LIGHT_PARCHMENT
        return parchment (v, alpha);
       #endif
        return juce::Colour::fromFloatRGBA (juce::jmin (1.0f, v * 1.10f), juce::jmin (1.0f, v * 1.06f), juce::jmin (1.0f, v * 0.93f), alpha);
    }
}
