#pragma once

#include "WardenProcessor.h"
#include "SkConsole.h"

// Warden's window: a scope of what the gate, the de-esser and the limiter take off over time, three panels (gate / expander, de-esser, limiter) with their
// dials, and a report of the highest peak, the most the limiter took off and the loudness. Page 2: a loudness history (in, out, momentary
// LUFS, gate open), the gate and de-esser curves with the live level, the gate and limiter gain reduction of every channel, and the side settings.
class WardenConsole : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 672;
    explicit WardenConsole (WardenProcessor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    void drawScope (juce::Graphics& g, juce::Rectangle<float> r);
    void drawReport (juce::Graphics& g, juce::Rectangle<float> r);
    void drawHistory (juce::Graphics& g, juce::Rectangle<float> r);
    void drawGateCurve (juce::Graphics& g, juce::Rectangle<float> r);
    void drawDeCurve (juce::Graphics& g, juce::Rectangle<float> r);
    void drawChannels (juce::Graphics& g, juce::Rectangle<float> r);
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);

    WardenProcessor& typed;
    wdn::Dsp::View view {};
    bool haveView = false;
    static constexpr int kHist = 360;
    float hist[3][kHist] {};
    int histPos = 0;
    float hIn[kHist] {}, hOut[kHist] {}, hLufs[kHist] {}; int hOpen[kHist] {}, hPos = 0;
    float hold[2][8] {};
    std::vector<std::pair<sk::con::Key*, int>> cycles;
    void autoPress (int k); void autoTick (int k); void autoFinish (int k);
    sk::con::Key* autoKeys[2] = {}; int autoTicks[2] = {}, autoShow[2] = {}; std::vector<float> autoHeard[2];
};
