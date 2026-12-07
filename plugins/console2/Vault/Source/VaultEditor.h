#pragma once

#include "VaultProcessor.h"
#include "SkConsole.h"

// Vault's window: the decay map (how long each part of the spectrum rings) and the sixteen lines of the room (top), the room dials (Size, Decay, Pre-delay,
// Diffusion, Damping, Bass Decay, Modulation, Early, Place, Width), the tail panel (Shimmer, Bloom, Duck, Freeze), Mix and Output, and the state of the
// Bloom, Cut, Duck and Freeze. Page 2: Mod Rate, Low Cut, High Cut, Cut Length, Shimmer Pitch, Wet Only, the Room Seed, the LFE.
class VaultConsole : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 672;
    explicit VaultConsole (VaultProcessor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    void drawTop (juce::Graphics& g, juce::Rectangle<float> r);
    void drawState (juce::Graphics& g, juce::Rectangle<float> r);
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);

    VaultProcessor& typed;
    vlt::Dsp::View view {};
    bool haveView = false;
    std::vector<std::pair<sk::con::Key*, int>> cycles;
};
