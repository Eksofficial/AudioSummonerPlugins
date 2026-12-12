#pragma once

#include "WardenProcessor.h"
#include "SkConsole.h"

// Warden's window (1.6.0, the path pad): the glass holds what the gate, the de-esser and the limiter take off over time, with their switches down the left
// and the report (highest peak, most off, loudness) down the right; a card for each part under it; Input and Ceiling at the foot. Page 2: the loudness
// history on the glass with the side settings as cells, the gate and de-esser curves with the live level, and what every channel gives up.
class WardenConsole : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 624;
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
