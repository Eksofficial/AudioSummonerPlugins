#pragma once

// The grimoire look for a Hand window (SkUI.h): cut corners, fine lines, hollow diamonds, Cormorant Garamond.
// Opt-in: a plugin calls summoner_grimoire_hand(<Name>) in its plugin.cmake (SK_GRIMOIRE and SK_GRIMOIRE_HAND);
// every other plugin is drawn as before. docs/design-system/grimoire-skin.md.
//
// Dark keeps the plugin's own colours: only the shapes and the lettering change. Light takes the grimoire parchment
// with dark slate screens. Drawing only.
//
// Included by SkUI.h, after the skc palette.

#include "SkGrimoire.h"

namespace sk::gm::hand
{
    // The card windows that joined on 2026-12-28 (summoner_grimoire_cards): words squeeze further before they are cut off, and the small
    // screens have smaller cut corners, so what a plugin writes in their corners stays whole.
   #ifdef SK_GRIMOIRE_R2
    inline constexpr float kSqueeze = 0.62f, kScreenCut = 3.0f;
   #else
    inline constexpr float kSqueeze = 0.8f, kScreenCut = 6.0f;
   #endif

    // the fine lines: gold on parchment, the plugin's own accent in the dark
    inline juce::Colour lineColour (float alpha = 1.0f) { return (day() ? juce::Colour (kLight.gold) : skc::brass.darker (0.2f)).withAlpha (alpha); }
    inline juce::Colour cardLine() { return day() ? juce::Colour (kLight.gold).withAlpha (0.6f) : juce::Colour (0xff44484f); }

    inline juce::Path cutRect (juce::Rectangle<float> r, float c) { return sk::gm::cut (r, c); }

    // a card: cut corners, a soft shadow, one line (on parchment a fainter second one inside)
    inline void card (juce::Graphics& g, juce::Rectangle<float> r, float c, juce::Colour fill, bool shadow = true)
    {
        if (shadow)
        {
            g.setColour (juce::Colours::black.withAlpha (day() ? 0.05f : 0.14f)); g.fillPath (cut (r.expanded (3.0f).translated (0.0f, 4.0f), c + 2.0f));
            g.setColour (juce::Colours::black.withAlpha (day() ? 0.07f : 0.20f)); g.fillPath (cut (r.expanded (1.0f).translated (0.0f, 2.5f), c + 1.0f));
        }
        g.setColour (fill); g.fillPath (cut (r, c));
        if (day()) { g.setColour (juce::Colour (kLight.gold).withAlpha (0.2f)); g.strokePath (cut (r.reduced (3.5f), c - 1.5f), juce::PathStrokeType (0.8f)); }
        g.setColour (cardLine()); g.strokePath (cut (r.reduced (0.5f), c), juce::PathStrokeType (1.0f));
    }

    // a key: cut corners; chosen, filled with the accent
    inline void key (juce::Graphics& g, juce::Rectangle<float> r, bool chosen, bool over, bool down, float alpha = 1.0f)
    {
        const float c = juce::jmin (6.0f, r.getHeight() * 0.28f, r.getWidth() * 0.18f);
        if (down) r = r.translated (0.0f, 0.8f);
        // on parchment only: a dark pop-up in the light look swaps in light text, and takes dark keys
        const bool paper = skc::parch();
        g.setColour (juce::Colours::black.withAlpha ((paper ? 0.10f : 0.24f) * alpha)); g.fillPath (cut (r.translated (0.0f, 1.6f), c));
        auto fill = chosen ? skc::brass : (paper ? juce::Colour (kLight.card) : juce::Colour (day() ? kSlate.card : 0xff1c2025));
        if (over) fill = paper ? fill.brighter (0.05f) : fill.brighter (0.08f);
        g.setColour (fill.withMultipliedAlpha (alpha)); g.fillPath (cut (r, c));
        g.setColour (lineColour ((over ? 1.0f : 0.75f) * alpha)); g.strokePath (cut (r.reduced (0.5f), c), juce::PathStrokeType (1.0f));
    }
    inline juce::Colour keyInk (bool chosen) { return chosen ? (day() ? juce::Colour (kLight.fillInk) : juce::Colour (0xff14180f)) : skc::text; }

    // "THE PACK", "BYPASS" -> "The Pack", "Bypass". Units and short names keep their own letters: "1.9 dB", "LFE"; so does a word that is
    // already in small and capital letters ("dBTP").
    inline juce::String titled (const juce::String& s)
    {
        static const juce::StringArray own { "dB", "dBTP", "dBFS", "Hz", "kHz", "ms", "st", "ct", "LFE", "LFO", "LUFS", "RMS", "MIDI", "BPM", "EQ", "WAV", "FX" };
        juce::String out, word;
        const auto put = [&]
        {
            if (word.isEmpty()) return;
            for (const auto& o : own) if (word.equalsIgnoreCase (o) && word == word.toUpperCase()) { out << o; word.clear(); return; }
            const bool mixed = word != word.toUpperCase() && word.substring (1) != word.substring (1).toLowerCase();
            out << (mixed ? word : word.substring (0, 1).toUpperCase() + word.substring (1).toLowerCase());
            word.clear();
        };
        for (auto p = s.getCharPointer(); ! p.isEmpty(); )
        {
            const auto c = p.getAndAdvance();
            if (c == ' ' || c == '-') { put(); out << juce::String::charToString (c); }
            else word << juce::String::charToString (c);
        }
        put();
        return out;
    }

    inline void fadingRule (juce::Graphics& g, float x0, float x1, float y, juce::Colour c)
    {
        const float mid = (x0 + x1) * 0.5f;
        g.setGradientFill (juce::ColourGradient (c.withAlpha (0.0f), x0, y, c, x0 + (mid - x0) * 0.6f, y, false));
        g.fillRect (juce::Rectangle<float> (x0, y - 0.5f, mid - x0, 1.0f));
        g.setGradientFill (juce::ColourGradient (c.withAlpha (0.0f), x1, y, c, x1 - (x1 - mid) * 0.6f, y, false));
        g.fillRect (juce::Rectangle<float> (mid, y - 0.5f, x1 - mid, 1.0f));
    }

    // a card's foot: a rule with a diamond, the name in spaced small letters, the line under it
    inline void cardFoot (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& name, const juce::String& sub)
    {
        const auto gold = day() ? juce::Colour (kLight.gold) : skc::brass;
        const float y = r.getBottom() - 42.0f, mid = r.getCentreX();
        fadingRule (g, r.getX() + 14.0f, mid - 8.0f, y, gold.withAlpha (0.7f));
        fadingRule (g, mid + 8.0f, r.getRight() - 14.0f, y, gold.withAlpha (0.7f));
        hollowDiamond (g, { mid, y }, 3.8f, gold, juce::Colours::transparentBlack);
        g.setColour (skc::text); g.setFont (grimoire::display (14.4f).withExtraKerningFactor (0.12f));   // (skc::title isn't declared yet here)
        g.drawFittedText (name.toLowerCase(), juce::Rectangle<float> (r.getX() + 6.0f, r.getBottom() - 37.0f, r.getWidth() - 12.0f, 18.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        g.setColour (skc::dim); g.setFont (grimoire::italic (11.0f));
        g.drawFittedText (sub, juce::Rectangle<float> (r.getX() + 6.0f, r.getBottom() - 20.0f, r.getWidth() - 12.0f, 15.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }

    // the dial: a face with a fine ring, the value arc round it, a diamond at its end and a short pointer
    inline void knob (juce::Graphics& g, juce::Point<float> c, float r, float pos, bool hot)
    {
        const float a0 = -juce::MathConstants<float>::pi * 0.75f, a1 = -a0, at = a0 + (a1 - a0) * juce::jlimit (0.0f, 1.0f, pos);
        const float face = r + 5.0f, ring = r + 10.0f;
        const auto f = juce::Rectangle<float> (face * 2.0f, face * 2.0f).withCentre (c);
        g.setColour (juce::Colours::black.withAlpha (day() ? 0.07f : 0.20f)); g.fillEllipse (f.expanded (3.0f).translated (0.0f, 3.0f));
        g.setColour (skc::parch() ? juce::Colour (kLight.card) : (day() ? juce::Colour (kSlate.card) : skc::panel)); g.fillEllipse (f);   // (a dial on a dark screen takes a dark face)
        g.setColour (lineColour (0.75f)); g.drawEllipse (f, 1.0f);
        g.setColour (lineColour (0.25f)); g.drawEllipse (f.reduced (3.0f), 0.8f);
        juce::Path track, val;
        track.addCentredArc (c.x, c.y, ring, ring, 0.0f, a0, a1, true);
        g.setColour (day() ? juce::Colour (kLight.track) : juce::Colour (0xff34373c)); g.strokePath (track, juce::PathStrokeType (1.6f));
        val.addCentredArc (c.x, c.y, ring, ring, 0.0f, a0, at, true);
        if (hot) { g.setColour (skc::brass.withAlpha (0.28f)); g.strokePath (val, juce::PathStrokeType (6.0f)); }
        g.setColour (skc::brass); g.strokePath (val, juce::PathStrokeType (2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        diamond (g, { c.x + ring * std::sin (at), c.y - ring * std::cos (at) }, 4.6f, skc::text);
        g.setColour (skc::text);
        g.drawLine (c.x + face * 0.22f * std::sin (at), c.y - face * 0.22f * std::cos (at), c.x + face * 0.72f * std::sin (at), c.y - face * 0.72f * std::cos (at), 2.0f);
    }

    // the slider: a fine track, the accent up to a diamond thumb
    inline void slider (juce::Graphics& g, float x, float w, float cy, float pos, float from, float thumb)
    {
        g.setColour (day() ? juce::Colour (kLight.track) : juce::Colour (0xff34373c));
        g.fillRoundedRectangle (x, cy - 1.0f, w, 2.0f, 1.0f);
        g.setColour (skc::brass);
        if (std::abs (pos - from) > 0.5f) g.fillRoundedRectangle (juce::jmin (from, pos), cy - 1.1f, std::abs (pos - from), 2.2f, 1.0f);
        diamond (g, { pos, cy }, thumb, skc::text);
        diamond (g, { pos, cy }, thumb * 0.4f, skc::brass);
    }
}
