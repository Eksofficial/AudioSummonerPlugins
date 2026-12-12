#pragma once

#include "FrayProcessor.h"
#include "SkConsole.h"
#include "SkGameKit.h"
#include <memory>

// Fray's window (1.10.0, the path pad): the glass holds the transfer curve of each band and the tremolo's level over time, with Bands, Tone, Damage | the
// tremolo's mode, Depth, Rate as cells; under it the drive (a mode and a drive for each of three bands, the splits, Bias, Follow), the rest of the tremolo, and
// how hard each band plays with the tremolo level at each speaker. No EXTRAS page; a mode key opens a picker of curve pictures.
class FrayConsole : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 624;
    explicit FrayConsole (FrayProcessor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    void drawTop (juce::Graphics& g, juce::Rectangle<float> r);
    void drawRoom (juce::Graphics& g, juce::Rectangle<float> r);
    void drawHealth (juce::Graphics& g, juce::Rectangle<float> r);
    void drawHit (juce::Graphics& g, juce::Rectangle<float> r);
    void drawLive (juce::Graphics& g, juce::Rectangle<float> r);
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);

    FrayProcessor& typed;
    fry::Dsp::View view {};
    bool haveView = false;
    static constexpr int kHist = 240;
    float hist[2][kHist], dropHist[kHist];
    int histPos = 0;
    std::vector<std::pair<sk::con::Key*, int>> cycles;
    std::unique_ptr<juce::Component> picker; int pickTarget = 0;
    // page 3
    float sevHist[kHist] {}, hitHist[kHist] {};
    sk::game::MeterState meters;
    sk::game::Touch fader;
    float flash = 0.0f; bool hitWas = false;
};
