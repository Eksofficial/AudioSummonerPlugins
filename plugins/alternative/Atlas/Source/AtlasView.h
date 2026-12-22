#pragma once

// Atlas's plan, alive (1.18.0): the small pieces the map's drawing uses, all in the editor (nothing here touches the engine):
//   Sprites  - cached images: a soft glow (one channel, tinted when drawn), the floor texture of each material, the plate's vignette
//   Wave     - a ring of sound leaving a source, carried through the open doors of its room into the next
//   Step     - a footprint of the listener, fading
//   Ripple   - a ring where something appeared or a door was thrown open or shut
// Every state advances in the map's timer (dt from the clock, nothing when sk::motion is off); paint only reads it.

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <vector>

namespace atview
{
    struct Wave   { float x = 0, y = 0, r = 0, amp = 0, maxR = 0; int room = 0, depth = 0; unsigned doors = 0; bool through = false; };
    struct Step   { float x = 0, y = 0, ang = 0, age = 0; };
    struct Ripple { float x = 0, y = 0, age = 0; int kind = 0; };   // kind 0: gold (appeared), 1: violet (impossible door), 2: door thrown
    struct Appear { bool was = false; float t = 1.0f; };            // a thing that popped into the plan: t runs -delay .. 1

    inline float easeOutBack (float t)
    {
        t = juce::jlimit (0.0f, 1.0f, t);
        const float c1 = 1.70158f, c3 = c1 + 1.0f, u = t - 1.0f;
        return 1.0f + c3 * u * u * u + c1 * u * u;
    }
    inline float smooth (float t) { t = juce::jlimit (0.0f, 1.0f, t); return t * t * (3.0f - 2.0f * t); }

    struct Sprites
    {
        juce::Image glow;                 // single channel: drawImage with a colour tints it
        juce::Image tile[12];             // the floor of each material (ARGB, tiled from the room's corner)
        juce::Image vignette;             // the plate's edge shading
        struct Tinted { juce::uint32 argb; juce::Image img; };
        std::vector<Tinted> tinted;       // the glow in each colour used (ARGB draws much faster than a tinted one-channel image)
        const juce::Image& glowIn (juce::Colour c)
        {
            c = c.withAlpha (1.0f);
            for (auto& t : tinted) if (t.argb == c.getARGB()) return t.img;
            juce::Image im (juce::Image::ARGB, 64, 64, true);
            juce::Image::BitmapData bd (glow, juce::Image::BitmapData::readOnly), od (im, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < 64; ++y)
                for (int x = 0; x < 64; ++x)
                    od.setPixelColour (x, y, c.withAlpha ((float) *bd.getPixelPointer (x, y) / 255.0f));
            tinted.push_back ({ c.getARGB(), im });
            return tinted.back().img;
        }
        struct Floor { juce::Image img; int w = 0, h = 0, mat = -1; juce::uint32 key = 0; };
        Floor floor[4];                   // each room's floor (tint and texture), drawn as one image
        juce::uint32 skinKey = 0;
        int vw = 0, vh = 0;

        void ensure (juce::uint32 key, bool light, int w, int h, juce::Colour edge, const juce::Colour* matCol)
        {
            if (glow.isNull())
            {
                glow = juce::Image (juce::Image::SingleChannel, 64, 64, true);
                juce::Image::BitmapData bd (glow, juce::Image::BitmapData::writeOnly);
                for (int y = 0; y < 64; ++y)
                    for (int x = 0; x < 64; ++x)
                    {
                        const float d = std::hypot ((float) x - 31.5f, (float) y - 31.5f) / 32.0f;
                        const float a = d >= 1.0f ? 0.0f : std::pow (1.0f - d, 2.2f);   // a soft falloff, no hard rim
                        *(bd.getPixelPointer (x, y)) = (juce::uint8) juce::roundToInt (255.0f * a);
                    }
            }
            if (key != skinKey)
            {
                skinKey = key;
                for (int m = 0; m < 12; ++m) buildTile (m, light, matCol[m]);
                tinted.clear(); for (auto& f : floor) f = {};
                vw = 0;
            }
            if (w != vw || h != vh)
            {
                vw = w; vh = h;
                vignette = juce::Image (juce::Image::ARGB, juce::jmax (8, w), juce::jmax (8, h), true);
                juce::Graphics g (vignette);
                const float cx = vignette.getWidth() * 0.5f, cy = vignette.getHeight() * 0.5f;
                juce::ColourGradient gr (edge.withAlpha (0.0f), cx, cy, edge.withAlpha (light ? 0.30f : 0.62f), 0.0f, 0.0f, true);
                gr.addColour (0.62, edge.withAlpha (0.0f));
                g.setGradientFill (gr);
                g.fillAll();
            }
        }

    private:
        void buildTile (int m, bool light, juce::Colour c)
        {
            tile[m] = juce::Image (juce::Image::ARGB, 24, 24, true);
            juce::Graphics g (tile[m]);
            const auto line = light ? c.darker (0.5f).withAlpha (0.55f) : c.brighter (0.5f).withAlpha (0.50f);
            g.setColour (line);
            switch (m)
            {
                case 0: case 5: case 6:   // stone: courses of blocks
                    g.drawHorizontalLine (0, 0.0f, 24.0f); g.drawHorizontalLine (12, 0.0f, 24.0f);
                    g.drawVerticalLine (0, 0.0f, 12.0f); g.drawVerticalLine (12, 12.0f, 24.0f); break;
                case 1:                    // wood: planks with a joint
                    g.drawHorizontalLine (0, 0.0f, 24.0f); g.drawHorizontalLine (8, 0.0f, 24.0f); g.drawHorizontalLine (16, 0.0f, 24.0f);
                    g.drawVerticalLine (7, 0.0f, 8.0f); g.drawVerticalLine (17, 8.0f, 16.0f); g.drawVerticalLine (4, 16.0f, 24.0f); break;
                case 2:                    // plaster: a few flecks
                    for (auto p : { juce::Point<int> (3, 4), juce::Point<int> (14, 9), juce::Point<int> (8, 18), juce::Point<int> (20, 20) }) g.fillRect (p.x, p.y, 1, 1);
                    break;
                case 3: case 8:            // tapestry, carpet: a weave
                    for (int y = 0; y < 24; y += 4) for (int x = (y / 4) % 2 * 2; x < 24; x += 4) g.fillRect (x, y, 2, 2);
                    break;
                case 4:                    // glass: diagonal glints
                    g.drawLine (0.0f, 24.0f, 24.0f, 0.0f, 1.0f); g.drawLine (-12.0f, 24.0f, 12.0f, 0.0f, 1.0f); g.drawLine (12.0f, 24.0f, 36.0f, 0.0f, 1.0f); break;
                case 9:                    // metal: brushed
                    for (int y = 1; y < 24; y += 3) g.drawHorizontalLine (y, (float) (y * 5 % 9), (float) (14 + y * 5 % 9)); break;
                case 7:                    // open air / grass: ticks
                    for (auto p : { juce::Point<int> (2, 20), juce::Point<int> (11, 10), juce::Point<int> (18, 21), juce::Point<int> (6, 6), juce::Point<int> (20, 4) }) g.drawVerticalLine (p.x, (float) p.y - 3.0f, (float) p.y);
                    break;
                case 11:                   // water: waves
                    for (int y = 4; y < 24; y += 8) { juce::Path p; p.startNewSubPath (0.0f, (float) y); p.quadraticTo (6.0f, (float) y - 3.0f, 12.0f, (float) y); p.quadraticTo (18.0f, (float) y + 3.0f, 24.0f, (float) y); g.strokePath (p, juce::PathStrokeType (1.0f)); }
                    break;
                default:                   // earth: grit
                    for (auto p : { juce::Point<int> (3, 3), juce::Point<int> (10, 14), juce::Point<int> (19, 7), juce::Point<int> (15, 21), juce::Point<int> (5, 19) }) g.fillRect (p.x, p.y, 2, 1);
                    break;
            }
        }
    };
}
