#pragma once

// Fire for the window: one small sheet of flames, worked out cell by cell (each cell is the mean of the ones under it, a little cooler) and
// drawn large and soft wherever something burns. One sheet for the whole window, moved on at most 30 times a second and only while it is drawn.

#include <juce_graphics/juce_graphics.h>
#include <algorithm>
#include <cmath>

namespace cfl
{
    class FlameSheet
    {
    public:
        static constexpr int kW = 160, kH = 34;
        static FlameSheet& get() { static FlameSheet s; return s; }

        // draws a strip of the sheet standing on the bottom edge of `r`; `which` picks the place on the sheet, `alpha` how strong
        void draw (juce::Graphics& g, juce::Rectangle<float> r, int which, float alpha)
        {
            step();
            const int span = juce::jlimit (12, kW, (int) (r.getWidth() / 2.2f));
            const int from = (int) ((unsigned) which * 53u % (unsigned) std::max (1, kW - span + 1));
            juce::Graphics::ScopedSaveState keep (g);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.setOpacity (juce::jlimit (0.0f, 1.0f, alpha));
            auto piece = img.getClippedImage ({ from, 0, span, kH }).createCopy();                         // (its two sides fade, so no flame is cut straight down)
            {
                juce::Image::BitmapData bd (piece, juce::Image::BitmapData::readWrite);
                const int side = juce::jmax (3, span / 9);
                for (int k = 0; k < side; ++k) for (int y = 0; y < kH; ++y)
                    for (int x : { k, span - 1 - k }) {
                        const float f = (float) k / (float) side; const auto c = bd.getPixelColour (x, y);                 // (redder as it thins: thin yellow over the dark table looks green)
                        bd.setPixelColour (x, y, juce::Colour (c.getRed(), (juce::uint8) ((float) c.getGreen() * f), (juce::uint8) ((float) c.getBlue() * f), c.getAlpha()).withMultipliedAlpha (f));
                    }
            }
            g.drawImageTransformed (piece, juce::AffineTransform::scale (r.getWidth() / (float) span, r.getHeight() / (float) kH).translated (r.getX(), r.getY()));
        }

    private:
        FlameSheet() : img (juce::Image::ARGB, kW, kH, true, juce::SoftwareImageType()) { for (auto& c : heat) c = 0.0f; for (int i = 0; i < 70; ++i) advance(); paint(); }
        void step()
        {
            const auto now = juce::Time::getMillisecondCounter();
            if (now - last < 33u) return;
            last = now; advance(); advance(); paint();
        }
        // each cell is the mean of the ones under it, a little cooler: the hot spots at the foot wander and flicker, so tongues rise and tear off
        void advance()
        {
            clock += 0.11f;
            for (int x = 0; x < kW; ++x)
            {
                const float u = (float) x, lick = 0.5f + 0.22f * std::sin (u * 0.41f + clock * 1.3f) + 0.20f * std::sin (u * 0.23f - clock * 1.9f) + 0.16f * std::sin (u * 0.93f + clock * 3.1f);
                for (int y = kH - 2; y < kH; ++y) heat[y * kW + x] = juce::jlimit (0.0f, 1.25f, 0.45f + 0.85f * lick + 0.55f * (rnd.nextFloat() - 0.5f));
            }
            for (int y = 0; y < kH - 2; ++y)
                for (int x = 0; x < kW; ++x)
                {
                    const float* a = heat + (y + 1) * kW; const float* b = heat + (y + 2) * kW;
                    const float mean = (a[std::max (0, x - 1)] + a[x] * 2.0f + a[std::min (kW - 1, x + 1)] + b[x] * 2.0f) / 6.0f;
                    heat[y * kW + x] = std::max (0.0f, mean - 0.022f - 0.03f * rnd.nextFloat());
                }
        }
        void paint()
        {
            juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < kH; ++y)
                for (int x = 0; x < kW; ++x)
                {
                    const float h = heat[y * kW + x];
                    const auto ch = [] (float v) { return (juce::uint8) juce::jlimit (0, 255, (int) (255.0f * v)); };
                    bd.setPixelColour (x, y, juce::Colour (ch (0.35f + h * 1.5f), ch (h * h * 1.25f), ch (std::max (0.0f, h - 0.62f) * 1.5f), juce::jlimit (0.0f, 1.0f, h * h * 1.9f)));
                }
        }
        float heat[kW * kH], clock = 0.0f; juce::Image img; juce::Random rnd { 77 }; juce::uint32 last = 0;
    };
}
