#pragma once

// What a stake of Palisade can be and what can strike it, for the window: a picture and a line about each.

#include "SkRiteSource.h"

namespace pal
{
    inline std::vector<sk::rite::Source> matSources()
    {
        return { { 0, "Hide", "Skin stretched over a stake: a drum.", "Stake" }, { 1, "Wood", "A wooden block.", "" }, { 2, "Iron", "An iron bar or bell.", "" },
                 { 3, "Bamboo", "A hollow bamboo.", "" }, { 4, "Tongue", "A tongue drum of metal.", "" }, { 5, "Circuit", "An electronic drum.", "" } };
    }
    inline std::vector<sk::rite::Source> withSources() { return { { 0, "Hand", "A bare hand.", "Struck by" }, { 1, "Stick", "A wooden stick.", "" }, { 2, "Mallet", "A soft mallet.", "" } }; }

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
    };

    inline void drawMat (juce::Graphics& g, int i, juce::Rectangle<float> r, juce::Colour ink, juce::Colour accent)
    {
        const Lines l (g, r);
        switch (i)
        {
            case 0:  l.ring (0, -10, 13, 5, accent); l.poly ({ { -13, -10 }, { -10, 17 }, { 10, 17 }, { 13, -10 } }, false, ink); l.poly ({ { -12, -5 }, { -6, 12 }, { 0, -4 }, { 6, 12 }, { 12, -5 } }, false, ink); break;
            case 1:  l.poly ({ { -16, -8 }, { 16, -8 }, { 16, 9 }, { -16, 9 } }, true, ink); l.poly ({ { -11, -1 }, { 11, -1 } }, false, accent); break;
            case 2:  l.poly ({ { -5, -17 }, { 5, -17 }, { 9, 8 }, { 15, 15 }, { -15, 15 }, { -9, 8 } }, true, ink); l.poly ({ { -9, 8 }, { 9, 8 } }, false, accent); break;
            case 3:  l.poly ({ { -7, -16 }, { -7, 18 }, { 7, 18 }, { 7, -16 } }, false, ink); l.ring (0, -16, 7, 3, accent); l.poly ({ { -7, -2 }, { 7, -2 } }, false, ink); l.poly ({ { -7, 9 }, { 7, 9 } }, false, ink); break;
            case 4:  l.ring (0, 0, 18, 13, ink); l.poly ({ { -9, -6 }, { -3, 2 }, { -9, 6 } }, false, accent); l.poly ({ { 9, -6 }, { 3, 2 }, { 9, 6 } }, false, accent); l.poly ({ { -4, -11 }, { 0, -2 }, { 4, -11 } }, false, accent); break;
            default: l.poly ({ { -12, -12 }, { 12, -12 }, { 12, 12 }, { -12, 12 } }, true, ink); for (float q : { -6.0f, 0.0f, 6.0f }) { l.poly ({ { q, -12 }, { q, -18 } }, false, ink); l.poly ({ { q, 12 }, { q, 18 } }, false, ink); } l.poly ({ { -8, 2 }, { -4, -6 }, { 0, 2 }, { 4, -6 }, { 8, 2 } }, false, accent); break;
        }
    }

    inline void drawWith (juce::Graphics& g, int i, juce::Rectangle<float> r, juce::Colour ink, juce::Colour accent)
    {
        const Lines l (g, r);
        switch (i)
        {
            case 0:  l.poly ({ { -7, 15 }, { -8, 3 }, { -13, -3 }, { -10, -6 }, { -6, -2 }, { -6, -14 }, { -2.5f, -14 }, { -2, -4 }, { -1, -17 }, { 2.5f, -17 }, { 3, -4 }, { 4.5f, -15 }, { 8, -14 }, { 7.5f, -2 }, { 7, 9 }, { 5, 15 } }, true, ink); break;
            case 1:  l.poly ({ { -15, 15 }, { 11, -11 } }, false, ink); l.ring (13, -13, 3, 3, accent); break;
            default: l.poly ({ { -15, 16 }, { 4, -3 } }, false, ink); l.ring (9, -8, 8, 8, accent); l.ring (9, -8, 4, 4, ink.withMultipliedAlpha (0.6f)); break;
        }
    }
}
