#pragma once

// What a shield of Testudo can be and what can strike it, for the window: a picture and a line about each.

#include "SkRiteSource.h"

namespace tst
{
    inline std::vector<sk::rite::Source> wallSources()
    {
        return { { 0, "Palms", "Bare hands on a board: claps.", "Wall" }, { 1, "Hide", "Stretched hide: toms.", "" }, { 2, "Bronze", "Cymbals.", "" },
                 { 3, "Oak", "A wooden shield.", "" }, { 4, "Iron", "An iron shield.", "" }, { 5, "Shell", "A great shell.", "" } };
    }
    inline std::vector<sk::rite::Source> withSources()
    {
        return { { 0, "Palm", "An open hand.", "With" }, { 1, "Fist", "A closed fist.", "" }, { 2, "Stick", "A wooden stick.", "" }, { 3, "Felt", "A soft felt beater.", "" }, { 4, "Blade", "A blade.", "" } };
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
        void hand (float dx, juce::Colour col) const { poly ({ { dx - 7, 15 }, { dx - 8, 3 }, { dx - 13, -3 }, { dx - 10, -6 }, { dx - 6, -2 }, { dx - 6, -14 }, { dx - 2.5f, -14 }, { dx - 2, -4 }, { dx - 1, -17 }, { dx + 2.5f, -17 }, { dx + 3, -4 }, { dx + 4.5f, -15 }, { dx + 8, -14 }, { dx + 7.5f, -2 }, { dx + 7, 9 }, { dx + 5, 15 } }, true, col); }
    };

    inline void drawWall (juce::Graphics& g, int i, juce::Rectangle<float> r, juce::Colour ink, juce::Colour accent)
    {
        const Lines l (g, r);
        switch (i)
        {
            case 0:  l.hand (1, ink); l.poly ({ { 13, -10 }, { 18, -14 } }, false, accent); l.poly ({ { 14, -2 }, { 19, -2 } }, false, accent); l.poly ({ { 13, 6 }, { 18, 10 } }, false, accent); break;
            case 1:  l.ring (0, 0, 17, 17, ink); l.ring (0, 0, 12, 12, accent); for (const auto& q : { std::array<float, 2> { -12, -12 }, { 12, -12 }, { -12, 12 }, { 12, 12 } }) l.ring (q[0], q[1], 1.4f, 1.4f, ink); break;
            case 2:  l.ring (0, 0, 18, 18, ink); l.ring (0, 0, 11, 11, ink.withMultipliedAlpha (0.6f)); l.ring (0, 0, 4, 4, accent); break;
            case 3:  l.poly ({ { -14, -16 }, { 14, -16 }, { 14, 3 }, { 0, 18 }, { -14, 3 } }, true, ink); l.poly ({ { -5, -16 }, { -5, 12 } }, false, accent); l.poly ({ { 5, -16 }, { 5, 12 } }, false, accent); break;
            case 4:  l.poly ({ { -14, -16 }, { 14, -16 }, { 14, 3 }, { 0, 18 }, { -14, 3 } }, true, ink); for (const auto& q : { std::array<float, 2> { -9, -11 }, { 9, -11 }, { -9, 1 }, { 9, 1 }, { 0, 11 } }) l.ring (q[0], q[1], 1.4f, 1.4f, accent); l.poly ({ { -14, -5 }, { 14, -5 } }, false, ink); break;
            default: l.poly ({ { -4, 16 }, { -17, -2 }, { -12, -12 }, { -5, -16 }, { 0, -17 }, { 5, -16 }, { 12, -12 }, { 17, -2 }, { 4, 16 } }, true, ink); for (const auto& q : { std::array<float, 2> { -12, -8 }, { -5, -13 }, { 5, -13 }, { 12, -8 } }) l.poly ({ { 0, 13 }, q }, false, accent); break;
        }
    }

    inline void drawWith (juce::Graphics& g, int i, juce::Rectangle<float> r, juce::Colour ink, juce::Colour accent)
    {
        const Lines l (g, r);
        switch (i)
        {
            case 0:  l.hand (1, ink); break;
            case 1:  l.poly ({ { -12, -6 }, { -8, -11 }, { -3, -7 }, { 1, -11 }, { 6, -7 }, { 10, -10 }, { 13, -5 }, { 12, 6 }, { 7, 10 }, { 7, 17 }, { -6, 17 }, { -6, 10 }, { -12, 5 } }, true, ink); l.poly ({ { -12, 1 }, { -2, 2 }, { 2, -1 } }, false, accent); break;
            case 2:  l.poly ({ { -15, 15 }, { 11, -11 } }, false, ink); l.ring (13, -13, 3, 3, accent); break;
            case 3:  l.poly ({ { -15, 16 }, { 4, -3 } }, false, ink); l.ring (9, -8, 8, 8, accent); l.ring (9, -8, 4, 4, ink.withMultipliedAlpha (0.6f)); break;
            default: l.poly ({ { -5, 5 }, { 13, -17 }, { 17, -17 }, { 17, -12 }, { -1, 9 } }, true, ink); l.poly ({ { -10, 2 }, { 2, 13 } }, false, accent); l.poly ({ { -7, 9 }, { -15, 17 } }, false, accent); break;
        }
    }
}
