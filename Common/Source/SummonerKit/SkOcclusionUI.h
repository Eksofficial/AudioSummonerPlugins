#pragma once

// The wall of SkOcclusion.h drawn from above (JUCE): the listener in the middle, the speakers of the track's layout round
// them, and the wall as an arc outside the speakers, thicker and brighter as Occlusion rises; covered speakers take its colour.
// Vane draws its own (with the fly-by); Vault and Prism use this one.

#include <juce_graphics/juce_graphics.h>
#include "SkOcclusion.h"

namespace sk::occ
{
    inline void drawRoom (juce::Graphics& g, juce::Rectangle<float> r, int slots, float occ01, float sideDeg, float widthDeg,
                          juce::Colour wall, juce::Colour speaker, juce::Colour dim)
    {
        constexpr float kD2R = 0.017453292519943295f;
        const juce::Point<float> c { r.getCentreX(), r.getCentreY() + 4.0f };
        const float R = std::max (8.0f, std::min (r.getWidth() * 0.5f - 26.0f, r.getHeight() * 0.5f - 18.0f));
        auto polar = [&] (float rad, float deg) { return juce::Point<float> (c.x + std::sin (deg * kD2R) * rad, c.y - std::cos (deg * kD2R) * rad); };
        g.setColour (dim.withAlpha (0.25f));
        g.drawEllipse (c.x - R, c.y - R, 2 * R, 2 * R, 1.0f);
        g.drawLine (c.x, c.y - R - 6, c.x, c.y + R + 6, 1.0f); g.drawLine (c.x - R - 6, c.y, c.x + R + 6, c.y, 1.0f);
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, R + 11.0f, R + 11.0f, 0.0f, (sideDeg - widthDeg * 0.5f) * kD2R, (sideDeg + widthDeg * 0.5f) * kD2R, true);
        g.setColour (wall.withAlpha (0.15f + 0.7f * occ01));
        g.strokePath (arc, juce::PathStrokeType (2.5f + 6.0f * occ01, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const auto m = polar (R + 11.0f, sideDeg); g.setColour (wall); g.fillEllipse (m.x - 3.0f, m.y - 3.0f, 6.0f, 6.0f);
        for (int k = 0; k < 8; ++k)
        {
            if (k >= slots || k == 3) continue;
            const auto p = polar (R, (float) slotAngle (k, slots));
            const float cov = (float) coverOf (k, slots, sideDeg, widthDeg) * occ01;
            g.setColour (speaker.interpolatedWith (wall, cov).withAlpha (0.45f + 0.5f * cov));
            g.fillRoundedRectangle (p.x - 7.0f, p.y - 5.0f, 14.0f, 10.0f, 2.5f);
        }
        g.setColour (speaker); g.fillEllipse (c.x - 2.5f, c.y - 2.5f, 5.0f, 5.0f);
    }

    // the layout to draw for a host channel count
    inline int slotsFor (int channels) { return channels >= 8 ? 8 : (channels >= 6 ? 6 : (channels <= 1 ? 1 : 2)); }
}
