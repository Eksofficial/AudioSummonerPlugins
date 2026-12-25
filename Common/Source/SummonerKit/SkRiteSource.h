#pragma once

// The sources of a machine as pictures (opt-in; Caltrop first): a panel over the stage with a tile for every source, in groups. A click on a tile
// chooses it and plays it, and the panel stays open, so the sources can be tried one after another. A click beside the box or on the X closes it.
//
//   sources.open (window, area, "What is struck", items, picture, now, choose);     items: value, name, one line about it, and a title when a group begins
//   pick->opener = [this] { sources.toggle (...); };  pick->picture = ...;           the list button opens the panel and shows the picture (SkRitePick.h)
// The picture is drawn by the plugin with lines only: draw (g, value, square, ink, accent).

#include "SkRitePick.h"

namespace sk::rite
{
    struct Source { int value; const char* name; const char* line; const char* group; };
    using Picture = std::function<void (juce::Graphics&, int, juce::Rectangle<float>, juce::Colour, juce::Colour)>;

    class Sources : public juce::Component
    {
    public:
        static constexpr int kColumns = 7;
        Sources (juce::String title_, std::vector<Source> items_, Picture draw_, std::function<int()> now_, std::function<void (int)> choose_)
            : title (std::move (title_)), items (std::move (items_)), draw (std::move (draw_)), now (std::move (now_)), choose (std::move (choose_)) { setVisible (false); }
        // over: the area of the window it stands in front of; it opens and closes with the same call
        void toggle (juce::Component& window, juce::Rectangle<int> over)
        {
            if (isVisible()) { setVisible (false); return; }
            if (getParentComponent() != &window) window.addAndMakeVisible (*this);
            setBounds (over); lay(); hover = -1; setVisible (true); toFront (false);
        }
        void paint (juce::Graphics& g) override
        {
            const auto& P = pal(); g.fillAll (P.bg.withAlpha (0.55f)); const auto b = box.toFloat();
            g.setColour (P.panel.interpolatedWith (P.bg, 0.55f).withAlpha (0.985f)); g.fillRoundedRectangle (b, 6.0f); g.setColour (P.line); g.drawRoundedRectangle (b.reduced (0.6f), 6.0f, 1.2f);
            g.setColour (P.accent); g.setFont (cinzel (12.0f).withExtraKerningFactor (0.16f)); g.drawText (title.toUpperCase(), box.withHeight (34).withTrimmedLeft (16), juce::Justification::centredLeft, false);
            { const auto c = shut.toFloat().getCentre(); g.setColour (overShut ? P.accent : P.ink); for (float s : { -1.0f, 1.0f }) g.drawLine ({ c.x - 5.0f, c.y - 5.0f * s, c.x + 5.0f, c.y + 5.0f * s }, 1.8f); }
            const int at = now();
            for (size_t i = 0; i < items.size(); ++i)
            {
                const auto r = tiles[i].toFloat(); const bool on = items[i].value == at, over = (int) i == hover;
                if (items[i].group[0] != 0) { g.setColour (P.dim); g.setFont (cinzel (9.5f).withExtraKerningFactor (0.14f)); g.drawText (juce::String (items[i].group).toUpperCase(), juce::Rectangle<float> (r.getX() + 3.0f, r.getY() - 18.0f, 200.0f, 14.0f), juce::Justification::centredLeft, false); }
                g.setColour (on ? P.accent.withAlpha (0.2f) : P.bg.withAlpha (0.75f)); g.fillRoundedRectangle (r, 4.0f); g.setColour (on || over ? P.accent : P.line); g.drawRoundedRectangle (r, 4.0f, on ? 1.8f : 1.1f);
                const auto pic = r.withTrimmedBottom (20.0f).withSizeKeepingCentre (42.0f, 42.0f).translated (0.0f, 2.0f); if (on || over) glow (g, pic.getCentre(), 34.0f, P.glow, on ? 0.3f : 0.16f);
                draw (g, items[i].value, pic, on || over ? P.ink : P.accent2.withAlpha (0.85f), P.accent);
                g.setColour (on || over ? P.ink : P.dim); g.setFont (cinzel (10.5f).withExtraKerningFactor (0.04f)); g.drawFittedText (items[i].name, r.withTop (r.getBottom() - 20.0f).toNearestInt(), juce::Justification::centred, 1, 0.75f);
            }
            int tell = hover; if (tell < 0) for (size_t i = 0; i < items.size(); ++i) if (items[i].value == at) tell = (int) i;
            if (tell >= 0) { g.setColour (P.ink.withAlpha (0.85f)); g.setFont (mono (11.5f, 0.0f)); g.drawFittedText (items[(size_t) tell].line, box.withTop (box.getBottom() - 38).reduced (16, 4), juce::Justification::centredLeft, 2, 0.9f); }
        }
        void mouseMove (const juce::MouseEvent& e) override { const int was = hover; const bool w = overShut; hover = tileAt (e.getPosition()); overShut = shut.contains (e.getPosition()); if (was != hover || w != overShut) repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; overShut = false; repaint(); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            const auto p = e.getPosition(); if (const int i = tileAt (p); i >= 0) { choose (items[(size_t) i].value); repaint(); } else if (shut.contains (p) || ! box.contains (p)) setVisible (false);
        }

    private:
        int tileAt (juce::Point<int> p) const { for (size_t i = 0; i < tiles.size(); ++i) if (tiles[i].contains (p)) return (int) i; return -1; }
        void lay()
        {   // a group goes on in the same line when all of it fits there after a gap, or else begins a new one
            const int w = (getWidth() - 24) / kColumns, h = 78; int col = 0, line = 0; tiles.assign (items.size(), {});
            for (size_t i = 0; i < items.size();)
            {
                size_t end = i + 1; while (end < items.size() && items[end].group[0] == 0) ++end; const int n = (int) (end - i);
                if (col > 0) { if (col + 1 + n <= kColumns) ++col; else { col = 0; ++line; } }
                for (; i < end; ++i) { if (col == kColumns) { col = 0; ++line; } tiles[i] = { 12 + col * w + 2, 54 + line * (h + 24), w - 4, h }; ++col; }
            }
            const int tall = 54 + line * (h + 24) + h + 44, y = juce::jmax (0, getHeight() - tall); box = { 0, y, getWidth(), juce::jmin (tall, getHeight()) }; for (auto& t : tiles) t.translate (0, y); shut = { getWidth() - 38, y + 4, 30, 28 };
        }
        juce::String title; std::vector<Source> items; Picture draw; std::function<int()> now; std::function<void (int)> choose; std::vector<juce::Rectangle<int>> tiles; juce::Rectangle<int> box, shut; int hover = -1; bool overShut = false;
    };
}
