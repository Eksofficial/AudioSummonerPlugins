#pragma once

// Preset sigils for the JUCE side: the small drawing beside a preset's name (Matterize's idea, now everywhere).
// The pattern comes from SkSigil.h: a pure function of the name, so a preset always draws the same sigil.
// draw() paints it into a square; menuItem() adds a preset to a menu with the sigil as its icon.

#include "SkSigil.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace sk::sigilui
{
    inline void draw (juce::Graphics& g, const juce::String& name, juce::Rectangle<float> r, juce::Colour c, float lineW = 1.0f)
    {
        const auto s = sk::sigil::fromName (name.toRawUTF8());
        const float size = juce::jmin (r.getWidth(), r.getHeight());
        const float R = size * 0.40f, cx = r.getCentreX(), cy = r.getCentreY() + size * 0.04f;
        auto P = [&] (int i) { float x, y; sk::sigil::nodeAt (i, x, y); return juce::Point<float> (cx + x * R, cy + y * R); };
        const juce::Point<float> start (cx, cy - R);

        g.setColour (c.withAlpha (0.9f));
        g.drawLine (juce::Line<float> (start, P (s.hub)), lineW);
        for (int i = 0; i < s.spokeCount; ++i) g.drawLine (juce::Line<float> (P (s.hub), P (s.spokes[(size_t) i])), lineW);
        for (int i = 0; i < s.chordCount; ++i) g.drawLine (juce::Line<float> (P (s.chords[(size_t) i][0]), P (s.chords[(size_t) i][1])), lineW);
        for (int i = 0; i < sk::sigil::kNodes; ++i)
        {
            const bool used = (s.used & (1u << i)) != 0;
            const float nr = size * (used ? 0.065f : 0.04f);
            g.setColour (c.withAlpha (used ? 1.0f : 0.35f));
            g.fillEllipse (P (i).x - nr, P (i).y - nr, 2.0f * nr, 2.0f * nr);
        }
        g.setColour (c);
        const float sr = size * 0.08f;
        g.drawEllipse (start.x - sr, start.y - sr, 2.0f * sr, 2.0f * sr, lineW);
    }

    inline std::unique_ptr<juce::Drawable> icon (const juce::String& name, juce::Colour c)
    {
        const int px = 48;   // drawn large, the menu shows it at the row's height
        juce::Image img (juce::Image::ARGB, px, px, true);
        {
            juce::Graphics ig (img);
            draw (ig, name, { 0.0f, 0.0f, (float) px, (float) px }, c, 1.8f);
        }
        auto d = std::make_unique<juce::DrawableImage>();
        d->setImage (img);
        return d;
    }

    inline void menuItem (juce::PopupMenu& m, int id, const juce::String& text, bool ticked, juce::Colour c, const juce::String& sigilName = {})
    {
        juce::PopupMenu::Item item (text);
        item.setID (id).setTicked (ticked).setImage (icon (sigilName.isEmpty() ? text : sigilName, c));
        m.addItem (std::move (item));
    }
}
