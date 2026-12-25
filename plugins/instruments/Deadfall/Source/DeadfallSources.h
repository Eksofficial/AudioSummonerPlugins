#pragma once

// What hangs on Deadfall's spring and what lies under it, for the window: a picture and a line about each.

#include "SkRiteSource.h"

namespace dfl
{
    inline std::vector<sk::rite::Source> hangSources()
    {
        return { { 0, "Iron", "A plain iron weight: the low note and little else.", "Struck" }, { 1, "Bell", "A bell that rings in tune with the note.", "" },
                 { 2, "Bone", "A bone that knocks, dry and short.", "" }, { 3, "Glass", "Glass that sings, and splinters on a hard landing.", "" },
                 { 4, "Two irons", "Two iron weights in a chain, pulling against each other.", "" }, { 5, "Three irons", "Three iron weights in a chain: the busiest swing.", "" } };
    }
    inline std::vector<sk::rite::Source> overSources()
    {
        return { { 0, "Stone", "The weight cracks on stone.", "Below" }, { 1, "Water", "The weight splashes into water.", "" },
                 { 2, "Plate", "An iron plate that clangs.", "" }, { 3, "Drum", "A drum skin that booms in tune.", "" } };
    }

    // in lines, in a square
    struct Lines
    {
        juce::Graphics& g; juce::Point<float> c; float s, w;
        Lines (juce::Graphics& gr, juce::Rectangle<float> r) : g (gr), c (r.getCentre()), s (juce::jmin (r.getWidth(), r.getHeight()) / 40.0f), w (juce::jmax (1.1f, 1.7f * s)) {}
        juce::Point<float> at (float x, float y) const { return { c.x + x * s, c.y + y * s }; }
        void poly (std::initializer_list<std::array<float, 2>> pts, bool close, juce::Colour col) const
        {
            juce::Path p; bool first = true; for (const auto& q : pts) { const auto a = at (q[0], q[1]); if (first) p.startNewSubPath (a); else p.lineTo (a); first = false; }
            if (close) p.closeSubPath(); g.setColour (col); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        void ring (float x, float y, float rx, float ry, juce::Colour col) const { const auto a = at (x, y); g.setColour (col); g.drawEllipse (a.x - rx * s, a.y - ry * s, 2.0f * rx * s, 2.0f * ry * s, w); }
        // a spring from the top down to y
        void spring (float x, float y, juce::Colour col) const { const float d = (y + 19.0f) / 6.0f; poly ({ { x, -19 }, { x - 3, -19 + d }, { x + 3, -19 + 2 * d }, { x - 3, -19 + 3 * d }, { x + 3, -19 + 4 * d }, { x - 3, -19 + 5 * d }, { x, y } }, false, col); }
        void block (float x, float y, float half, float high, juce::Colour col) const { poly ({ { x - half * 0.7f, y }, { x + half * 0.7f, y }, { x + half, y + high }, { x - half, y + high } }, true, col); }
    };

    inline void drawHang (juce::Graphics& g, int i, juce::Rectangle<float> r, juce::Colour ink, juce::Colour accent)
    {
        const Lines l (g, r);
        switch (i)
        {
            case 0:  l.spring (0, -3, accent); l.block (0, -3, 13, 18, ink); break;
            case 1:  l.spring (0, -7, accent); l.poly ({ { -15, 15 }, { -10, 9 }, { -9, -2 }, { -4, -7 }, { 4, -7 }, { 9, -2 }, { 10, 9 }, { 15, 15 } }, true, ink); l.ring (0, 17, 2.5f, 2.5f, accent); break;
            case 2:  l.spring (0, -4, accent); l.poly ({ { -3, 0 }, { -3, 11 } }, false, ink); l.poly ({ { 3, 0 }, { 3, 11 } }, false, ink);
                     for (float x : { -4.0f, 4.0f }) { l.ring (x, -1, 4, 4, ink); l.ring (x, 13, 4, 4, ink); } break;
            case 3:  l.spring (0, -7, accent); l.poly ({ { 0, -7 }, { 11, 4 }, { 3, 19 }, { -10, 8 } }, true, ink); l.poly ({ { 0, -7 }, { -1, 6 }, { 3, 19 } }, false, accent); break;
            case 4:  l.spring (0, -9, accent); l.block (0, -9, 9, 9, ink); l.poly ({ { 0, 0 }, { 0, 7 } }, false, accent); l.block (0, 7, 11, 11, ink); break;
            default: l.spring (0, -11, accent); l.block (0, -11, 7, 7, ink); l.poly ({ { 0, -4 }, { 0, 0 } }, false, accent); l.block (0, 0, 9, 7, ink); l.poly ({ { 0, 7 }, { 0, 11 } }, false, accent); l.block (0, 11, 11, 8, ink); break;
        }
    }

    inline void drawOver (juce::Graphics& g, int i, juce::Rectangle<float> r, juce::Colour ink, juce::Colour accent)
    {
        const Lines l (g, r);
        l.block (0, -17, 7, 11, accent); l.poly ({ { 0, -2 }, { 0, 2 } }, false, accent);   // the weight, coming down
        switch (i)
        {
            case 0:  l.poly ({ { -17, 8 }, { -8, 5 }, { 6, 7 }, { 17, 5 }, { 15, 18 }, { -15, 18 } }, true, ink); l.poly ({ { 0, 7 }, { -3, 12 }, { 2, 14 }, { 0, 18 } }, false, ink); break;
            case 1:  for (float y : { 8.0f, 15.0f }) l.poly ({ { -17, y }, { -11, y - 3 }, { -5, y }, { 1, y - 3 }, { 7, y }, { 13, y - 3 }, { 17, y } }, false, ink); break;
            case 2:  l.poly ({ { -16, 7 }, { 16, 7 }, { 18, 13 }, { -18, 13 } }, true, ink); for (float x : { -13.0f, 13.0f }) l.ring (x, 10, 1.2f, 1.2f, accent); l.poly ({ { -12, 13 }, { -12, 19 } }, false, ink); l.poly ({ { 12, 13 }, { 12, 19 } }, false, ink); break;
            default: l.ring (0, 8, 16, 4, ink); l.poly ({ { -16, 8 }, { -14, 18 }, { 14, 18 }, { 16, 8 } }, false, ink); l.poly ({ { -13, 10 }, { -6, 18 }, { 0, 12 }, { 6, 18 }, { 13, 10 } }, false, accent); break;
        }
    }
}
