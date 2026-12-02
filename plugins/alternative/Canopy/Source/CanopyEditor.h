#pragma once

#include "CanopyProcessor.h"
#include "SkUI.h"
#include <memory>

//==============================================================================
// Canopy's window (2.0 look, from the "band display" mockup): a wide dark housing with a live band display on top (where the centre, the
// surround, the room and the LFE sit across frequency, over a grey silhouette of the input; the three crossovers of the engine at 180, 900 and
// 4500 Hz are drawn in), a row of cards under it (Centre, Surround, Room, Bass), a crossover strip, a bypass pill, an input meter on the left and
// the Level fader on the right. 1000 x 640 design units; the editor scales it (sk::ui::ScaledEditor, like the console plugins).
class CanopyWindow : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 1000, kH = 640;

    explicit CanopyWindow (CanopyProcessor& p);
    ~CanopyWindow() override;

    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;

    struct Impl;
    std::unique_ptr<Impl> d;
};
