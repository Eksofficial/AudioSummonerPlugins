#pragma once

#include "CanopyProcessor.h"
#include "SkUI.h"
#include <memory>

//==============================================================================
// Canopy's window (1.10, from the "rings" mockup, in the Grimoire look): one soot panel with a hairline border and gold corners.
// Left, INPUT: the four bands of the input as a curve with a node at each of the engine's crossovers (180, 900 and 4500 Hz), and the
// front dials under it. Right, OUTPUT: where the surrounds and the LFE sit (the Hi-Pass of the surrounds, their Lo-Pass, the bass
// crossover: drag the nodes), and the output dials. In the middle three rings (Surround, Room, Centre) round a small circle of eight
// lights, one for each speaker. Along the foot the dials of the surrounds, the room and the motion. 900 x 624 design units, scaled by
// sk::ui::ScaledEditor like the other big windows.
class CanopyWindow : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 900, kH = 624;

    explicit CanopyWindow (CanopyProcessor& p);
    ~CanopyWindow() override;

    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;

    struct Impl;
    std::unique_ptr<Impl> d;
};
