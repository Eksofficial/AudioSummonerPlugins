#pragma once
// The kit Console's Style for SkGame.h, and the calls the Console-based windows use.
#include "SkConsole.h"
#include "SkGame.h"

namespace sk::game
{
    struct KitStyle
    {
        static juce::Colour lit() { return sk::con::kLit; }
        static juce::Colour text() { return sk::con::kText; }
        static juce::Colour dim() { return sk::con::kTextDim; }
        static juce::Font font (float s) { return sk::con::mono (s); }
    };
    inline void drawMeters (juce::Graphics& g, juce::Rectangle<float> r, const MeterState& m) { drawMetersT<KitStyle> (g, r, m); }
    inline void grid (juce::Graphics& g, juce::Rectangle<float> r, int nx, int ny) { gridT<KitStyle> (g, r, nx, ny); }
    template <typename F> inline void curve (juce::Graphics& g, juce::Rectangle<float> r, F&& f, juce::Colour c, float thick = 1.6f, int steps = 96) { curveT<KitStyle> (g, r, std::forward<F> (f), c, thick, steps); }
    inline void title (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t) { titleT<KitStyle> (g, r, t); }
    inline void note (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, float size = 8.5f) { noteT<KitStyle> (g, r, t, size); }
}
