#pragma once

#include "AnvilProcessor.h"
#include "SkConsole.h"
#include "SkGameKit.h"

// Anvil's window: a scope of what every band is doing (the gain each band has now as a line, the hit it is in as a glow), four columns of dials (Attack,
// Sustain, Drive, Level) with a small meter each, and the crossovers. Page 2: each band's saturator, solo, mute and depth; the followers; where the
// saturator sits and Hit Sat; the surround amounts and Delta Listen.
class AnvilConsole : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 672 + sk::con::Console::kPathShift;
    explicit AnvilConsole (AnvilProcessor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    std::vector<sk::path::Block> pathBlocks() const;
    void drawScope (juce::Graphics& g, juce::Rectangle<float> r);
    void drawMini (juce::Graphics& g, juce::Rectangle<float> r, int band);
    void drawSurround (juce::Graphics& g, juce::Rectangle<float> r);
    void drawMap (juce::Graphics& g, juce::Rectangle<float> r);
    void drawRate (juce::Graphics& g, juce::Rectangle<float> r);
    float cellValue (int t, int b) const;
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);
    static juce::Colour bandColour (int i);

    AnvilProcessor& typed;
    anv::Dsp::View view {};
    bool haveView = false;
    static constexpr int kHist = 360;
    float histG[4][kHist] {}, histH[4][kHist] {};
    int histPos = 0;
    std::vector<std::pair<sk::con::Key*, int>> cycles;
    // page 3
    static constexpr int kH3 = 360;
    float rateHist[kH3] {}, tightHist[kH3] {}, hitHist[kH3] {};
    int h3 = 0;
    std::vector<float> ripples;
    bool hitWas = false;
    sk::game::MeterState meters;
    sk::game::Touch gridTouch;
    int dragCell = -1; float dragY0 = 0.0f, dragV0 = 0.0f;
    juce::String msg; int msgTicks = 0;
};
