#pragma once

// Stone and bronze: an opt-in material for the editors (carved dark stone, aged bronze, engraved lines, restrained amber light).
// Plain JUCE graphics, header-only, nothing is loaded from disk. Nothing in the kit uses it until a plugin asks.
//
// PROCEDURAL PLACEHOLDER: the stone grain below is generated from noise, not painted or photographed. It reads as clean, plausible
// carving. Real textures (albedo and normal map) can replace `grainTile()` later without changing any caller.
//
// Phase 1: tokens (Grimoire.h, `grimoire::col::stone...`), the stone grain, a panel, an engraved groove, slider, toggle and chip.
// The carved sigil (relief, runic ring, ember bead) is Phase 3.

#include "../Grimoire.h"

namespace sk::stone
{
    inline constexpr bool kProceduralPlaceholder = true;

    namespace detail
    {
        inline float hash2 (int x, int y, int seed)
        {
            uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u + (uint32_t) seed * 2246822519u;
            h = (h ^ (h >> 13)) * 1274126177u;
            return (float) ((h ^ (h >> 16)) & 0xffffffu) / 16777215.0f;
        }

        // value noise that wraps every `period` cells, so the tile repeats without a seam
        inline float vnoise (float x, float y, int period, int seed)
        {
            const int x0 = (int) std::floor (x), y0 = (int) std::floor (y);
            const float fx = x - (float) x0, fy = y - (float) y0;
            const auto w = [period] (int v) { return ((v % period) + period) % period; };
            const float sx = fx * fx * (3.0f - 2.0f * fx), sy = fy * fy * (3.0f - 2.0f * fy);
            const float a = hash2 (w (x0), w (y0), seed), b = hash2 (w (x0 + 1), w (y0), seed);
            const float c = hash2 (w (x0), w (y0 + 1), seed), d = hash2 (w (x0 + 1), w (y0 + 1), seed);
            return (a + (b - a) * sx) + ((c + (d - c) * sx) - (a + (b - a) * sx)) * sy;
        }

        inline float fbm (float u, float v, int seed)   // u, v in 0..1, tileable
        {
            float sum = 0.0f, amp = 0.5f;
            int per = 6;
            for (int o = 0; o < 5; ++o)
            {
                sum += amp * vnoise (u * (float) per, v * (float) per, per, seed + o * 17);
                per *= 2;
                amp *= 0.5f;
            }
            return sum;
        }
    }

    // A 256 x 256 tile of dark stone: grain, pits and a faint warm tint, lit from the top left.
    inline const juce::Image& grainTile()
    {
        static const juce::Image tile = []
        {
            constexpr int N = 256;
            std::vector<float> h ((size_t) N * N);
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x)
                {
                    const float u = (float) x / N, v = (float) y / N;
                    float height = detail::fbm (u, v, 7);
                    const float pit = detail::vnoise (u * 64.0f, v * 64.0f, 64, 31);   // fine pits
                    height = height * 0.85f + (pit > 0.86f ? -0.18f : 0.0f) + (pit * 0.06f);
                    h[(size_t) (y * N + x)] = height;
                }
            const auto at = [&] (int x, int y) { return h[(size_t) (((y + N) % N) * N + ((x + N) % N))]; };
            juce::Image img (juce::Image::ARGB, N, N, false);
            juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
            const auto lo = grimoire::col::stoneLo, hi = grimoire::col::stoneHi;
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x)
                {
                    const float dx = at (x - 1, y) - at (x + 1, y), dy = at (x, y - 1) - at (x, y + 1);
                    const float shade = juce::jlimit (0.0f, 1.0f, 0.5f + 11.0f * (dx * 0.6f + dy * 0.8f));   // light from the top left
                    const float tone = juce::jlimit (0.0f, 1.0f, (at (x, y) - 0.25f) * 1.8f);
                    auto c = lo.interpolatedWith (hi, tone);
                    c = c.withMultipliedBrightness (0.55f + 0.95f * shade);
                    bd.setPixelColour (x, y, c);
                }
            return img;
        }();
        return tile;
    }

    // Fill a rounded rectangle with the stone.
    inline void fill (juce::Graphics& g, juce::Rectangle<float> r, float radius, float alpha = 1.0f)
    {
        juce::Path p;
        p.addRoundedRectangle (r, radius);
        g.setTiledImageFill (grainTile(), (int) r.getX(), (int) r.getY(), alpha);
        g.fillPath (p);
    }

    // A raised stone panel (or an inset one) with a bevel, a bronze edge and an engraved rule just inside it.
    inline void panel (juce::Graphics& g, juce::Rectangle<float> r, float radius = 4.0f, bool inset = false, bool rule = true)
    {
        namespace gc = grimoire::col;
        fill (g, r, radius);
        // the light and the dark of the bevel
        g.setColour ((inset ? juce::Colours::black : gc::bronzeHi).withAlpha (inset ? 0.55f : 0.20f));
        g.drawLine (r.getX() + radius, r.getY() + 1.0f, r.getRight() - radius, r.getY() + 1.0f, 1.0f);
        g.drawLine (r.getX() + 1.0f, r.getY() + radius, r.getX() + 1.0f, r.getBottom() - radius, 1.0f);
        g.setColour ((inset ? gc::bronzeHi : juce::Colours::black).withAlpha (inset ? 0.14f : 0.55f));
        g.drawLine (r.getX() + radius, r.getBottom() - 1.0f, r.getRight() - radius, r.getBottom() - 1.0f, 1.0f);
        g.drawLine (r.getRight() - 1.0f, r.getY() + radius, r.getRight() - 1.0f, r.getBottom() - radius, 1.0f);
        g.setColour (gc::bronze.withAlpha (0.45f));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
        if (rule)   // the engraved inner line: a dark groove with a bronze edge beside it
        {
            const auto ir = r.reduced (5.0f);
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.drawRoundedRectangle (ir, juce::jmax (1.0f, radius - 2.0f), 1.0f);
            g.setColour (gc::bronze.withAlpha (0.28f));
            g.drawRoundedRectangle (ir.translated (0.0f, 1.0f), juce::jmax (1.0f, radius - 2.0f), 1.0f);
        }
    }

    // A groove cut into the stone (a slider's track, a meter's well).
    inline void groove (juce::Graphics& g, juce::Rectangle<float> r)
    {
        namespace gc = grimoire::col;
        const float rad = r.getHeight() * 0.5f;
        g.setColour (gc::stoneLo.darker (0.4f));
        g.fillRoundedRectangle (r, rad);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.75f), r.getX(), r.getY(), juce::Colours::transparentBlack, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (gc::bronzeHi.withAlpha (0.16f));   // the lit lower lip
        g.drawLine (r.getX() + rad, r.getBottom() + 0.5f, r.getRight() - rad, r.getBottom() + 0.5f, 1.0f);
        g.setColour (gc::bronze.withAlpha (0.35f));
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
    }

    // A bronze bead: the thumb of a slider, the knob of a toggle.
    inline void bead (juce::Graphics& g, juce::Point<float> c, float radius, bool hot, bool lit = false)
    {
        namespace gc = grimoire::col;
        if (hot || lit)
        {
            g.setGradientFill (juce::ColourGradient (gc::amber.withAlpha (lit ? 0.45f : 0.30f), c.x, c.y, gc::amber.withAlpha (0.0f), c.x + radius * 2.6f, c.y, true));
            g.fillEllipse (c.x - radius * 2.6f, c.y - radius * 2.6f, radius * 5.2f, radius * 5.2f);
        }
        g.setColour (juce::Colours::black.withAlpha (0.6f));   // its shadow on the stone
        g.fillEllipse (c.x - radius + 0.8f, c.y - radius + 1.8f, radius * 2.0f, radius * 2.0f);
        g.setGradientFill (juce::ColourGradient (gc::bronzeHi, c.x - radius * 0.5f, c.y - radius * 0.6f, gc::bronzeDeep, c.x + radius * 0.7f, c.y + radius * 0.8f, false));
        g.fillEllipse (c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawEllipse (c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f, 1.0f);
        g.setColour (gc::stoneLo.withAlpha (0.8f));   // a small engraved dot in the middle
        g.fillEllipse (c.x - radius * 0.22f, c.y - radius * 0.22f, radius * 0.44f, radius * 0.44f);
    }

    // A horizontal slider cut into the stone: the groove, amber light up to the value, a bronze bead.
    inline void slider (juce::Graphics& g, juce::Rectangle<float> r, float proportion, bool hot)
    {
        namespace gc = grimoire::col;
        proportion = juce::jlimit (0.0f, 1.0f, proportion);
        const float cy = r.getCentreY(), h = 6.0f;
        const juce::Rectangle<float> track (r.getX() + 8.0f, cy - h * 0.5f, r.getWidth() - 16.0f, h);
        groove (g, track);
        const float x = track.getX() + track.getWidth() * proportion;
        if (proportion > 0.003f)
        {
            const auto lit = track.withRight (x).reduced (1.0f, 1.0f);
            g.setColour (gc::amber.withAlpha (hot ? 0.30f : 0.20f));   // the glow
            g.fillRoundedRectangle (lit.expanded (0.0f, 3.0f), 4.5f);
            g.setGradientFill (juce::ColourGradient (gc::emberHi, lit.getX(), cy, gc::ember, x, cy, false));
            g.fillRoundedRectangle (lit, 2.0f);
        }
        bead (g, { x, cy }, 8.0f, hot);
    }

    // An engraved switch: a short groove with a bronze bead at one end; amber when on.
    inline void toggle (juce::Graphics& g, juce::Rectangle<float> r, bool on, bool hot)
    {
        namespace gc = grimoire::col;
        const juce::Rectangle<float> track = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), 40.0f), 16.0f);
        groove (g, track);
        if (on)
        {
            g.setColour (gc::amber.withAlpha (0.20f));
            g.fillRoundedRectangle (track.expanded (0.0f, 3.0f), 9.0f);
            g.setGradientFill (juce::ColourGradient (gc::ember, track.getX(), track.getCentreY(), gc::emberHi, track.getRight(), track.getCentreY(), false));
            g.fillRoundedRectangle (track.reduced (2.0f), 6.0f);
        }
        bead (g, { on ? track.getRight() - 9.0f : track.getX() + 9.0f, track.getCentreY() }, 7.0f, hot, on);
    }

    // A chip: a small stone tablet, sunk when it is the chosen one and lit amber along its text.
    inline void chip (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, bool on, bool hot, float fontPx = 14.0f)
    {
        namespace gc = grimoire::col;
        panel (g, r, 3.0f, on, false);
        if (on)
        {
            g.setColour (gc::amber.withAlpha (0.12f));
            g.fillRoundedRectangle (r.reduced (2.0f), 2.0f);
            g.setColour (gc::amber.withAlpha (0.55f));
            g.drawRoundedRectangle (r.reduced (1.5f), 2.5f, 1.0f);
        }
        g.setColour (on ? gc::emberHi : (hot ? gc::fg : gc::muted));
        g.setFont (grimoire::display (fontPx).withExtraKerningFactor (0.06f));
        g.drawFittedText (text, r.toNearestInt().reduced (4, 0), juce::Justification::centred, 1, 0.75f);
    }
}
