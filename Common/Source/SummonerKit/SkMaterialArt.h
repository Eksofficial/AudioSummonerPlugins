#pragma once

// What each room material looks like, shared by Atlas, Masonry and Hollow (opt-in: nothing else includes it). Each material is a small tile that
// repeats without a seam, painted in code at twice its size so it stays sharp on a dense screen.

#include <juce_graphics/juce_graphics.h>

namespace sk::matart
{
    inline constexpr int kCount = 12, kTile = 48;

    inline juce::Colour colour (int m)
    {
        static const juce::uint32 c[kCount] = { 0xff8d9296, 0xffa8763f, 0xffa89d88, 0xffa04a58, 0xff72b4d4, 0xff7f8a8e, 0xff676e7e, 0xff38506e, 0xff7a4f8a, 0xffaab6c2, 0xff7d6540, 0xff2f78b0 };
        return juce::Colour (c[juce::jlimit (0, kCount - 1, m)]);
    }

    namespace detail
    {
        // whatever crosses an edge of the tile is drawn again on the other side
        template <class Fn> void wrapped (juce::Graphics& g, Fn&& draw)
        {
            for (int dx = -kTile; dx <= kTile; dx += kTile)
                for (int dy = -kTile; dy <= kTile; dy += kTile) { juce::Graphics::ScopedSaveState s (g); g.addTransform (juce::AffineTransform::translation ((float) dx, (float) dy)); draw(); }
        }

        inline void paintTile (juce::Graphics& g, int m)
        {
            const auto base = colour (m);
            juce::Random r (977 + m * 131);
            auto shade = [&] (float amount) { return amount >= 0.0f ? base.brighter (amount) : base.darker (-amount); };
            auto between = [&] (float lo, float hi) { return lo + (hi - lo) * r.nextFloat(); };
            auto speckle = [&] (int n, float size, float strength)
            {
                for (int i = 0; i < n; ++i)
                {
                    g.setColour (shade (between (-strength, strength)).withAlpha (0.8f));
                    g.fillEllipse (between (0.0f, (float) kTile - size), between (0.0f, (float) kTile - size), between (0.6f, size), between (0.6f, size));
                }
            };
            // rows of blocks with mortar between them, each block its own shade and lit from above
            auto blocks = [&] (int rows, int perRow, float stagger, float gap, float round, float vary)
            {
                g.fillAll (shade (-0.9f));
                const float h = (float) kTile / (float) rows, w = (float) kTile / (float) perRow;
                for (int y = 0; y < rows; ++y)
                    for (int x = 0; x < perRow; ++x)
                    {
                        const auto col = shade (between (-vary, vary));
                        const juce::Rectangle<float> b ((float) x * w + (y % 2 != 0 ? stagger * w : 0.0f) + gap * 0.5f, (float) y * h + gap * 0.5f, w - gap, h - gap);
                        wrapped (g, [&]
                        {
                            g.setColour (col); g.fillRoundedRectangle (b, round);
                            g.setColour (col.brighter (0.35f).withAlpha (0.7f)); g.fillRect (b.getX() + round, b.getY(), b.getWidth() - 2.0f * round, 1.0f);
                            g.setColour (col.darker (0.5f).withAlpha (0.7f)); g.fillRect (b.getX() + round, b.getBottom() - 1.0f, b.getWidth() - 2.0f * round, 1.0f);
                        });
                    }
            };

            switch (m)
            {
                case 0:  blocks (3, 2, 0.5f, 2.0f, 2.0f, 0.22f); speckle (60, 1.8f, 0.3f); break;                    // stone
                case 5:  blocks (2, 2, 0.5f, 1.4f, 3.5f, 0.16f); speckle (30, 1.6f, 0.2f); break;                    // flagstone: big worn slabs
                case 6:  blocks (4, 3, 0.5f, 2.2f, 4.5f, 0.28f); speckle (40, 1.5f, 0.3f); break;                    // vaulted stone: small rounded courses
                case 1:                                                                                              // wood: planks, grain and nails
                    for (int y = 0; y < 4; ++y)
                    {
                        const float top = (float) y * 12.0f, joint = between (4.0f, 44.0f);
                        g.setColour (shade (between (-0.2f, 0.15f))); g.fillRect (0.0f, top, (float) kTile, 12.0f);
                        for (int i = 0; i < 3; ++i)
                        {
                            juce::Path p; const float gy = top + 2.5f + (float) i * 3.2f, a = between (-1.2f, 1.2f);
                            p.startNewSubPath (0.0f, gy); p.cubicTo (16.0f, gy + a, 32.0f, gy - a, (float) kTile, gy);
                            g.setColour (shade (-0.4f).withAlpha (0.5f)); g.strokePath (p, juce::PathStrokeType (0.7f));
                        }
                        g.setColour (shade (-1.0f)); g.fillRect (0.0f, top, (float) kTile, 1.2f); g.fillRect (joint, top, 1.2f, 12.0f);
                        g.fillEllipse (joint - 3.5f, top + 5.0f, 1.6f, 1.6f); g.fillEllipse (joint + 3.0f, top + 5.0f, 1.6f, 1.6f);
                    }
                    break;
                case 2:  g.fillAll (base); speckle (260, 1.6f, 0.22f); break;                                          // plaster: fine grain
                case 3:                                                                                              // tapestry: hanging folds with a woven diamond
                    for (int x = 0; x < kTile; ++x) { g.setColour (shade (0.28f * std::sin ((float) x * juce::MathConstants<float>::twoPi / 16.0f) - 0.12f)); g.fillRect (x, 0, 1, kTile); }
                    g.setColour (juce::Colour (0xffd9b25a).withAlpha (0.75f));
                    for (int x = 8; x < kTile; x += 16) for (int y = 8; y < kTile; y += 16) { juce::Path d; d.addQuadrilateral ((float) x, (float) y - 3.0f, (float) x + 2.5f, (float) y, (float) x, (float) y + 3.0f, (float) x - 2.5f, (float) y); g.fillPath (d); }
                    break;
                case 4:                                                                                              // glass: panes and glints
                    g.fillAll (shade (-0.35f));
                    g.setColour (shade (0.25f).withAlpha (0.55f)); { juce::Path p; p.addQuadrilateral (6.0f, 46.0f, 20.0f, 46.0f, 46.0f, 6.0f, 32.0f, 6.0f); g.fillPath (p); }
                    g.setColour (juce::Colours::white.withAlpha (0.55f)); g.drawLine (4.0f, 26.0f, 20.0f, 4.0f, 1.4f); g.drawLine (30.0f, 44.0f, 40.0f, 30.0f, 0.9f);
                    g.setColour (shade (0.8f)); g.fillRect (0, 0, kTile, 2); g.fillRect (0, 0, 2, kTile);
                    break;
                case 7:                                                                                              // open air: night sky
                    g.fillAll (shade (-0.45f));
                    for (int i = 0; i < 16; ++i) { g.setColour (juce::Colours::white.withAlpha (between (0.25f, 0.8f))); const float s = between (0.7f, 1.6f); g.fillEllipse (between (0.0f, 46.0f), between (0.0f, 46.0f), s, s); }
                    break;
                case 8:                                                                                              // carpet: deep pile
                    g.fillAll (shade (-0.25f));
                    for (int y = 0; y < kTile; y += 3) for (int x = (y / 3) % 2 * 2; x < kTile; x += 4) { g.setColour (shade (between (-0.1f, 0.45f))); g.fillRect (x, y, 2, 2); }
                    break;
                case 9:                                                                                              // metal: brushed plate with rivets
                    g.fillAll (shade (-0.15f));
                    for (int y = 0; y < kTile; ++y) { g.setColour (shade (between (-0.25f, 0.35f)).withAlpha (0.6f)); g.fillRect (0, y, kTile, 1); }
                    g.setColour (shade (-1.0f)); g.fillRect (0, 0, kTile, 2); g.fillRect (0, 0, 2, kTile);
                    for (auto p : { juce::Point<float> (7.0f, 7.0f), juce::Point<float> (41.0f, 7.0f), juce::Point<float> (7.0f, 41.0f), juce::Point<float> (41.0f, 41.0f) })
                    { g.setColour (shade (-0.8f)); g.fillEllipse (p.x - 2.5f, p.y - 1.8f, 5.0f, 5.0f); g.setColour (shade (0.7f)); g.fillEllipse (p.x - 2.0f, p.y - 2.3f, 4.0f, 4.0f); }
                    break;
                case 10:                                                                                             // earth: soil and pebbles
                    g.fillAll (shade (-0.3f)); speckle (150, 2.2f, 0.4f);
                    for (int i = 0; i < 9; ++i) { const auto c = shade (between (0.1f, 0.6f)); const float x = between (0.0f, 42.0f), y = between (0.0f, 43.0f), w = between (3.0f, 6.0f); g.setColour (shade (-1.0f)); g.fillEllipse (x, y + 1.0f, w, w * 0.7f); g.setColour (c); g.fillEllipse (x, y, w, w * 0.7f); }
                    break;
                default:                                                                                             // water: rows of ripples
                    g.fillAll (shade (-0.45f));
                    for (int y = 0; y <= kTile; y += 12)
                        wrapped (g, [&]
                        {
                            juce::Path p; const float o = (y / 12) % 2 != 0 ? 12.0f : 0.0f;
                            p.startNewSubPath (o, (float) y);
                            p.quadraticTo (o + 6.0f, (float) y - 4.0f, o + 12.0f, (float) y); p.quadraticTo (o + 18.0f, (float) y + 4.0f, o + 24.0f, (float) y);
                            g.setColour (shade (0.55f).withAlpha (0.85f)); g.strokePath (p, juce::PathStrokeType (1.2f));
                        });
                    break;
            }
        }
    }

    // the tile of one material, at twice its size (painted once, on the message thread)
    inline const juce::Image& tile (int m)
    {
        static juce::Image t[kCount];
        m = juce::jlimit (0, kCount - 1, m);
        if (t[m].isNull())
        {
            t[m] = juce::Image (juce::Image::ARGB, kTile * 2, kTile * 2, true);
            juce::Graphics g (t[m]);
            g.addTransform (juce::AffineTransform::scale (2.0f));
            detail::paintTile (g, m);
        }
        return t[m];
    }

    // fill a rectangle with a material; size 1 draws the tile 48 px wide, smaller for thin bands and swatches
    inline void fill (juce::Graphics& g, juce::Rectangle<float> area, int m, float opacity = 1.0f, float size = 1.0f)
    {
        juce::Graphics::ScopedSaveState s (g);
        g.setFillType (juce::FillType (tile (m), juce::AffineTransform::scale (0.5f * size).translated (area.getX(), area.getY())));
        g.setOpacity (opacity);
        g.fillRect (area);
    }

    // a wall seen from above: a band of its material with a dark edge, between two points (west / east / north / south are all straight)
    inline void wall (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b, float thick, int m, float opacity = 1.0f)
    {
        const juce::Rectangle<float> r = juce::Rectangle<float> (a, b).expanded (thick * 0.5f);
        fill (g, r, m, opacity, juce::jlimit (0.3f, 0.6f, thick / 24.0f));
        g.setColour (juce::Colours::black.withAlpha (0.6f * opacity));
        g.drawRect (r, 1.0f);
    }
}
