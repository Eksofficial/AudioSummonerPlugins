#pragma once

#include "VaneProcessor.h"
#include "SkConsole.h"

// Vane's window: Temper's console, with the room as the main screen (a top-down 7.1 room: drag a speaker's dot up and down to set its own cutoff).
class VaneConsole : public sk::con::Console
{
public:
    explicit VaneConsole (VaneProcessor& p);

    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    class Hit;                                                  // the mouse over the room screen
    void drawRoom (juce::Graphics& g, juce::Rectangle<float> r);
    void drawStatus (juce::Graphics& g, juce::Rectangle<float> r);
    void drawHex (juce::Graphics& g, juce::Rectangle<float> r);
    void drawCutoffs (juce::Graphics& g, juce::Rectangle<float> r);
    void drawPath (juce::Graphics& g, juce::Rectangle<float> r);
    void drawFollow (juce::Graphics& g, juce::Rectangle<float> r);
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);
    std::vector<std::pair<sk::con::Key*, int>> cycles;
    juce::Point<float> speakerAt (juce::Rectangle<float> r, int slot) const;
    bool active (int slot) const;

    VaneProcessor& typed;
    vne::Dsp::View view {};
    bool haveView = false;
    sk::con::Screen* roomScreen = nullptr;
    sk::con::Screen* statusScreen = nullptr;
    sk::con::Screen* hexScreen = nullptr;
    std::unique_ptr<juce::Component> hit;
    friend class Hit;
};
