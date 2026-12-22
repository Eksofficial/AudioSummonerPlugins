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

        void ensure (juce::uint32 key, bool light, int w, int h, juce::Colour edge)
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

    };
}
