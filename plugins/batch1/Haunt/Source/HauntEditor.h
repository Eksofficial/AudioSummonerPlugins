#pragma once

#include "HauntProcessor.h"
#include "SkUI.h"

//==============================================================================
// A floor plan of the haunted place: you in the middle, the sound where you
// put it (drag it), answers rippling back from the walls, whispers trailing
// behind you, water dripping in the dark, and the presence moving around.
class HauntMap : public sk::ui::MapBase
{
public:
    explicit HauntMap (HauntProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    void tick() override;
    juce::Point<float> centre() const;
    float pxPerMetre() const;
    juce::Point<float> toScreen (float xm, float ym) const;
    void drawPlan (juce::Graphics& g, int space);
    void moveSource (juce::Point<float> p);

    HauntProcessor& typed;
    hnt::Dsp::View view {};
    bool haveView = false;
    juce::Point<float> presShown;
    std::array<float, hnt::Dsp::NE> echoPhase {};
};

//==============================================================================
class HauntEditor : public sk::ui::Editor
{
public:
    explicit HauntEditor (HauntProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    HauntMap map;
};
