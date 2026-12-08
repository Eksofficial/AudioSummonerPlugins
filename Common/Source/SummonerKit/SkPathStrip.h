#pragma once

// The path strip: a row of blocks across a screen, one for each stage of a plugin's signal path. Each block shows what it is doing now, is dim when it is off,
// carries a letter for each page its controls are on (M main, E extras, G game), is outlined when you are on one of those pages, and takes a click to open
// that page. A plugin supplies only the list of blocks (name, two short value lines, on / off, a bit mask of pages). Drawn by any window (the kit's Console,
// Prism's and Temper's own copies), so it takes the colours it should use.

#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace sk::path
{
    enum Page { pageMain = 1, pageExtras = 2, pageGame = 4 };

    struct Block
    {
        juce::String name, v1, v2;
        bool on = true;
        int pages = 0;           // a mask of Page values (0: no page, e.g. the input)
        bool level = false;      // draw the input level bar instead of the values
    };

    struct Colours { juce::Colour text, dim, accent, here; juce::Colour page[3]; const char* legend[3] = { "M MAIN", "E EXTRAS", "G GAME" }; const char* letters = "MEG"; };

    inline juce::Rectangle<float> blockArea (juce::Rectangle<float> r) { return r.reduced (14.0f, 0.0f).withTrimmedTop (20.0f).withTrimmedBottom (4.0f); }

    inline juce::Rectangle<float> blockRect (int i, int n, juce::Rectangle<float> area)
    {
        const float gap = 8.0f, bw = (area.getWidth() - gap * (float) (n - 1)) / (float) n;
        return { area.getX() + (bw + gap) * (float) i, area.getY(), bw, area.getHeight() };
    }

    // which block is at this point of the screen (-1: none)
    inline int hit (juce::Rectangle<float> r, int n, juce::Point<float> p)
    {
        const auto a = blockArea (r);
        for (int i = 0; i < n; ++i) if (blockRect (i, n, a).contains (p)) return i;
        return -1;
    }

    // the page a click on a block opens: the first of its pages after the one you are on (0 main, 1 extras, 2 game), or -1
    inline int targetPage (const Block& b, int current)
    {
        for (int k = 1; k <= 3; ++k) { const int p = (current + k) % 3; if (b.pages & (1 << p)) return p; }
        return -1;
    }

    inline void draw (juce::Graphics& g, juce::Rectangle<float> r, const std::vector<Block>& bl, int page, float inLevel, const Colours& c,
                      const juce::Font& titleFont, const juce::Font& nameFont, const juce::Font& valueFont, const juce::Font& tagFont)
    {
        const int n = (int) bl.size();
        g.setColour (c.dim); g.setFont (titleFont);
        g.drawText (">> THE PATH . CLICK A BLOCK TO OPEN ITS CONTROLS", r.reduced (12.0f, 0.0f).withHeight (20.0f), juce::Justification::centredLeft, false);
        for (int k = 0; k < 3; ++k) { g.setColour (c.page[k]); g.drawText (c.legend[k], r.withTrimmedRight (12.0f + (float) (2 - k) * 70.0f).withHeight (20.0f), juce::Justification::centredRight, false); }
        const auto area = blockArea (r);
        for (int i = 0; i < n; ++i)
        {
            const auto& b = bl[(size_t) i];
            const auto br = blockRect (i, n, area);
            const bool here = (b.pages & (1 << page)) != 0;
            g.setColour (b.on ? c.accent.withAlpha (0.16f) : juce::Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (br, 4.0f);
            g.setColour (here ? c.here : (b.on ? c.accent.withAlpha (0.9f) : c.dim.withAlpha (0.45f))); g.drawRoundedRectangle (br.reduced (0.5f), 4.0f, here ? 2.0f : 1.0f);
            g.setColour (b.on ? c.text : c.dim); g.setFont (nameFont);
            g.drawText (b.name, br.reduced (5.0f, 0.0f).withHeight (16.0f).translated (0.0f, 3.0f), juce::Justification::centredLeft, true);
            if (b.level)
            {
                g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (br.getX() + 5.0f, br.getY() + 24.0f, br.getWidth() - 10.0f, 6.0f);
                g.setColour (c.accent); g.fillRect (br.getX() + 5.0f, br.getY() + 24.0f, (br.getWidth() - 10.0f) * juce::jlimit (0.0f, 1.0f, inLevel), 6.0f);
            }
            else
            {
                g.setColour (b.on ? c.dim.brighter (0.4f) : c.dim.withAlpha (0.6f)); g.setFont (valueFont);
                g.drawText (b.v1, br.reduced (5.0f, 0.0f).withTrimmedTop (19.0f).withHeight (13.0f), juce::Justification::centredLeft, true);
                g.drawText (b.v2, br.reduced (5.0f, 0.0f).withTrimmedTop (31.0f).withHeight (13.0f), juce::Justification::centredLeft, true);
            }
            // a letter for every page the block's controls are on
            g.setFont (tagFont); float x = br.getRight() - 5.0f;
            for (int k = 2; k >= 0; --k)
                if (b.pages & (1 << k)) { g.setColour (c.page[k]); g.drawText (juce::String::charToString (c.letters[k]), juce::Rectangle<float> (x - 9.0f, br.getY() + 3.0f, 9.0f, 14.0f), juce::Justification::centredRight, false); x -= 9.0f; }
            if (i < n - 1)
            {
                const float ax = br.getRight() + 0.5f, ay = br.getCentreY();
                g.setColour (b.on ? c.accent : c.dim.withAlpha (0.5f)); g.drawLine (ax, ay, ax + 6.0f, ay, 1.4f);
                juce::Path tri; tri.addTriangle (ax + 6.0f, ay, ax + 3.0f, ay - 2.5f, ax + 3.0f, ay + 2.5f); g.fillPath (tri);
            }
        }
    }
}
