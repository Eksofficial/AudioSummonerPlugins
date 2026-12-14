#pragma once

#include "VaultProcessor.h"
#include "SkGameKit.h"

// Vault's window (1.10.0, the path pad): the glass holds the decay map (how long each part of the spectrum rings) and the sixteen lines of the room, with
// Algorithm, Size, Decay | Pre-delay, Damping, Bass Decay as cells; under it the rest of the room, the tail (Shimmer and its four voices, Bloom, Duck, Freeze)
// and what the tail is doing. Page 2: Mod Rate, Low Cut, High Cut, the ducker, the algorithm, Wet Only, the LFE. Page 3: rooms A and B and the wall.
class VaultConsole : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 624;
    explicit VaultConsole (VaultProcessor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    void drawTop (juce::Graphics& g, juce::Rectangle<float> r);
    void drawState (juce::Graphics& g, juce::Rectangle<float> r);
    void drawScene (juce::Graphics& g, juce::Rectangle<float> r);
    void drawBands (juce::Graphics& g, juce::Rectangle<float> r);
    void drawCurves (juce::Graphics& g, juce::Rectangle<float> r);
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);

    VaultProcessor& typed;
    vlt::Dsp::View view {};
    bool haveView = false;
    sk::game::MeterState meters;
    sk::game::Touch sceneTouch;
    std::vector<std::pair<sk::con::Key*, int>> cycles;
};
