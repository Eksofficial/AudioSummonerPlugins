#pragma once

#include "CanopyProcessor.h"
#include "SkUI.h"
#include <memory>

//==============================================================================
// Canopy's window (1.11, the Grand Hand from the "rings + B" mockup, in the Grimoire look): a header (undo, redo, source, track, bypass, help, the
// preset bar), a plate with the band display (four glows: LFE, Centre, Surround, Room; the engine's crossovers at 180, 900 and 4500 Hz; the
// response curves of the surrounds and the LFE with three nodes you drag sideways), the Source chips and the eight speaker lights at its
// right; three ring cards (Centre, Surround, Room: drag a ring, click to open its detail) and a detail card with four tabs (Centre, Surround,
// Room, Low). 900 x 624 design units, scaled by sk::ui::ScaledEditor like the other big windows.
class CanopyWindow : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 900, kH = 624;

    explicit CanopyWindow (CanopyProcessor& p);
    ~CanopyWindow() override;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    bool keyPressed (const juce::KeyPress& k) override;

private:
    void timerCallback() override;
    void selectTab (int t);

    struct Impl;
    std::unique_ptr<Impl> d;
};
