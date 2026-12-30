#pragma once

// Sanctum 2, the look of each card in the flat window (docs/SANCTUM2.md): its colours, its emblem and which of its controls stand where.
// The colours are those of the first Sanctum's plates.

#include "Sanctum2Processor.h"
#include "SkUI.h"
#include "SkRite.h"

namespace snc::ui
{
    // the window's own colours
    namespace c
    {
        const juce::Colour ground (0xff161413), side (0xff201c1a), well (0xff141211), key (0xff2c2623), ink (0xffe9dcbd), dim (0xffa6977f), gold (0xffb8945a),
                           ember (0xffe0642b), warm (0xffe0823f), lit (0xffd9c9a4), dark (0xff231c17);
    }
    juce::Font caps (float px);              // Cinzel: names and labels
    juce::Font plain (float px);             // IBM Plex Sans Condensed: values
    juce::Font strong (float px);            // the same, heavier
    inline juce::Font serif (float px) { return sk::gm::book (px); }
    inline juce::Font ital (float px) { return sk::gm::italic (px); }
    const juce::Image& sigil (const char* name);   // white, 240 x 240; draw it with fillAlphaWithColour
    void drawSigil (juce::Graphics& g, const char* name, juce::Rectangle<float> r, juce::Colour col);
    juce::String formatValue (const sk::ParamInfo& info, float v);

    struct Look
    {
        const char* sub; const char* sigil;
        juce::Colour p, d, g, i, k, m, a;    // the panel, its dark, its gold, its ink, a knob's face, the mark on it, what is live
        bool paper = false;
    };
    const Look& look (int module);

    // where a card's controls stand: a hero (its picture) first, then full-height columns (B a big knob, M a smaller one, F a fader), then two rows
    struct Plan { bool hero; std::vector<std::pair<int, char>> tall; std::vector<int> top, bottom; };
    const Plan& plan (int module);
    juce::String label (int param);          // the parameter's name without its card's
}
