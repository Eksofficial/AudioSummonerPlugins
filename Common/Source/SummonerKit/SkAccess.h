#pragma once

// The accessibility kit (opt-in, started 2026-12-15 with Beastiary and Ouroboros).
//
// One setting for the person, not the session: "Accessible look" is kept in AudioSummoner/accessibility.txt and every plugin that has
// opted in opens in it once it is on (the same idea as SkSkinPref.h). It is a LIGHT, high-contrast look with these promises:
//   - text is at least 7:1 against what it stands on (WCAG AAA); labels that were dim are never below 7:1;
//   - lines, rings, dial tracks and the edges of controls are at least 3:1 (WCAG 1.4.11), and drawn at least 2 px wide;
//   - an on / off or lit / unlit state is never shown by colour alone: it also changes the shape, weight or a word;
//   - the plugin keeps its identity: the body is light, but its graph screens and pictures stay DARK in the plugin's own colours (the way a
//     light plugin skin keeps a dark display), with the same text and line promises measured on the screen; the accent on the light body is
//     the same hue, deepened only as far as 7:1 needs;
//   - no glow, ember, fog, texture, rune or breathing animation on the body (they lower contrast and move);
//   - small text is raised to a floor (kMinText).
// Nothing changes for a plugin that does not call it, or while the setting is off.
//
// How a plugin opts in:
//   Rite window:  call sk::rite::applyAccess() at the end of its palette function (SkRite.h), and put `sk::access::on()` branches in any
//                 custom drawing that uses thin or dim strokes.
//   Hand window:  call skc::applyAccess() (SkUI.h) the same way.
//   Both add an "Accessible look" switch to the settings; `sk::access::set (bool)` saves the choice and the window repaints.
// `sk::access::contrast`, `ensure` and `audit` are plain functions: the offline test (tests/t_access.cpp) runs them over every palette.

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

namespace sk::access
{
    inline constexpr float kText = 7.0f;       // text on its ground (AAA)
    inline constexpr float kGraphic = 3.0f;    // lines, rings, tracks, the edge of a control
    inline constexpr float kMinText = 12.0f;   // the smallest text height (design size, before sk::kTextScale)
    inline constexpr float kLine = 2.0f;       // the thinnest stroke

    //==========================================================================
    // the person's choice, kept on this computer
    inline juce::File file()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("AudioSummoner").getChildFile ("accessibility.txt");
    }
    inline bool& flag() { static bool f = false; return f; }
    inline bool& loaded() { static bool l = false; return l; }
    inline void load()
    {
        loaded() = true;
        const auto f = file();
        if (! f.existsAsFile()) return;
        const auto t = f.loadFileAsString();
        flag() = t.contains ("light=1");
    }
    // the look to draw in; reads the file on first use
    // (suspended() > 0: a palette is being computed in its original, non-accessible form, for the dark screens; see skc::ScreenScope)
    inline int& suspended() { static int n = 0; return n; }
    inline bool on() { if (! loaded()) load(); return flag() && suspended() == 0; }
    inline void set (bool v)
    {
        loaded() = true;
        flag() = v;
        const auto f = file();
        f.getParentDirectory().createDirectory();
        f.replaceWithText (juce::String ("light=") + (v ? "1" : "0"));
    }

    //==========================================================================
    // WCAG contrast
    inline float linear (float c) { return c <= 0.03928f ? c / 12.92f : std::pow ((c + 0.055f) / 1.055f, 2.4f); }
    inline float luminance (juce::Colour c)
    {
        return 0.2126f * linear (c.getFloatRed()) + 0.7152f * linear (c.getFloatGreen()) + 0.0722f * linear (c.getFloatBlue());
    }
    // the colour as it looks when laid over `ground` (its alpha is respected)
    inline juce::Colour over (juce::Colour c, juce::Colour ground)
    {
        const float a = c.getFloatAlpha();
        return juce::Colour::fromFloatRGBA (c.getFloatRed() * a + ground.getFloatRed() * (1.0f - a),
                                           c.getFloatGreen() * a + ground.getFloatGreen() * (1.0f - a),
                                           c.getFloatBlue() * a + ground.getFloatBlue() * (1.0f - a), 1.0f);
    }
    inline float contrast (juce::Colour fg, juce::Colour bg)
    {
        bg = bg.withAlpha (1.0f);
        const float a = luminance (over (fg, bg)), b = luminance (bg);
        return (std::max (a, b) + 0.05f) / (std::min (a, b) + 0.05f);
    }
    // `fg` moved toward black (on a light ground) or white (on a dark one) until it reaches `minRatio`; it keeps its hue as far as it can
    inline juce::Colour ensure (juce::Colour fg, juce::Colour bg, float minRatio)
    {
        fg = fg.withAlpha (1.0f);
        if (contrast (fg, bg) >= minRatio) return fg;
        const bool lightGround = luminance (bg) > 0.4f;
        const juce::Colour end = lightGround ? juce::Colours::black : juce::Colours::white;
        float lo = 0.0f, hi = 1.0f;       // how far toward the end colour
        for (int i = 0; i < 24; ++i)
        {
            const float m = 0.5f * (lo + hi);
            if (contrast (fg.interpolatedWith (end, m), bg) >= minRatio) hi = m; else lo = m;
        }
        return fg.interpolatedWith (end, hi);
    }

    //==========================================================================
    // The light look: a warm light grey, like the consoles' light skin (not white), with near-black ink. `accent` is the plugin's own colour,
    // darkened only as far as the ratio needs. Every colour is checked against the darkest ground (`paper`), so it also passes on `panel`.
    struct Look
    {
        juce::Colour paper, panel, line, ink, dim, accent, accent2, glow, danger;
    };
    inline Look light (juce::Colour pluginAccent)
    {
        Look L;
        L.paper  = juce::Colour (0xffd8d3c6);                      // the window, and the sunken screens and picture boxes
        L.panel  = juce::Colour (0xffe6e1d5);                      // the cards, a little lighter
        L.ink    = juce::Colour (0xff1c1a15);                      // about 11:1 on paper
        L.dim    = ensure (juce::Colour (0xff4a463b), L.paper, kText);
        L.line   = ensure (juce::Colour (0xff6f6a5d), L.paper, kGraphic + 0.3f);
        L.accent = ensure (pluginAccent, L.paper, kText);
        L.accent2 = ensure (juce::Colour (0xff3b3629), L.paper, kText);
        L.glow   = L.accent;
        L.danger = ensure (juce::Colour (0xffa3261a), L.paper, kText);
        return L;
    }

    // One pair a window checks: what is drawn, on what, and how much contrast it needs.
    struct Pair { const char* what; juce::Colour fg, bg; float need; };
    // fills `fails` with a line for every pair under its ratio; returns how many were checked
    inline int audit (const std::vector<Pair>& pairs, std::vector<juce::String>& fails)
    {
        for (auto& p : pairs)
        {
            const float r = contrast (p.fg, p.bg);
            if (r + 0.005f < p.need) fails.push_back (juce::String (p.what) + ": " + juce::String (r, 2) + ":1, needs " + juce::String (p.need, 1));
        }
        return (int) pairs.size();
    }

    // text height with the floor applied
    inline float text (float designHeight) { return on() ? std::max (designHeight, kMinText) : designHeight; }
    // stroke width with the floor applied
    inline float line (float w) { return on() ? std::max (w, kLine) : w; }
}
