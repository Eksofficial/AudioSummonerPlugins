#pragma once

#include "ShellshockProcessor.h"
#include "SkUI.h"
#include <functional>

//==============================================================================
// The plate of the wide Hand (860 x 212). Left: the Effect, the Trigger and the Recovery shape as lists. Middle: the listener, live: a bar of
// how hurt they are (green, amber, red), the blow's course as a curve with a dot walking along it, the tone the world has been squeezed to (a low-pass
// curve with its cutoff), and three small lamps: the ring (a bright dot that fades slowly), the heart (it pulses with each beat) and the breath (it
// swells and falls). Right: TRIGGER and CLEAR. Under the plate three cards: THE BLOW, THE WORLD, THE BODY.
class ShellshockMap : public sk::ui::MapBase
{
public:
    explicit ShellshockMap (ShellshockProcessor& p);

    void paint (juce::Graphics& g) override;
    const shk::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;

    ShellshockProcessor& typed;
    shk::Dsp::View view {};
    bool haveView = false;
    float sevShown = 0.0f, ringShown = 0.0f, beatShown = 0.0f, breathShown = 0.0f, flash = 0.0f;
    int lastTriggers = -1;
};

//==============================================================================
class ShellshockEditor : public sk::ui::Editor
{
public:
    explicit ShellshockEditor (ShellshockProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    ShellshockProcessor& typed;
    ShellshockMap map;
};
