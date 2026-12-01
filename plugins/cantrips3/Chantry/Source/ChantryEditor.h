#pragma once

#include "ChantryProcessor.h"
#include "SkConsole.h"

// Chantry's window: the Density axis across the top of the main screen (drag the bead), the lines below it (a bar for each, as long as its delay,
// coloured by the note it is tuned to), the tuning on the right with the twelve notes lit.
class ChantryConsole : public sk::con::Console
{
public:
    explicit ChantryConsole (ChantryProcessor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    class Hit;
    void drawMain (juce::Graphics& g, juce::Rectangle<float> r);
    void drawStatus (juce::Graphics& g, juce::Rectangle<float> r);
    void drawHex (juce::Graphics& g, juce::Rectangle<float> r);
    void drawNotes (juce::Graphics& g, juce::Rectangle<float> r);
    static juce::Rectangle<float> stripOf (juce::Rectangle<float> r) { return { r.getX() + 22.0f, r.getY() + 44.0f, r.getWidth() - 44.0f, 22.0f }; }
    int region() const;

    ChantryProcessor& typed;
    chn::Dsp::View view {};
    bool haveView = false;
    sk::con::Screen* mainScreen = nullptr;
    sk::con::Screen* statusScreen = nullptr;
    sk::con::Screen* hexScreen = nullptr;
    sk::con::Screen* noteScreen = nullptr;
    std::unique_ptr<juce::Component> hit;
    friend class Hit;
};
