#pragma once

#include "LichProcessor.h"
#include "SkUI.h"

//==============================================================================
// The skull of what you've become: its jaw moves with your voice, its eyes
// burn with the rasp, the dead drift around it and rot cracks it apart.
// Drag up and down for pitch, sideways for rot.
class LichMap : public sk::ui::MapBase
{
public:
    explicit LichMap (LichProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    void tick() override;
    void drawSkull (juce::Graphics& g, juce::Point<float> c, float s, int creature);
    void drawCircle (juce::Graphics& g, juce::Point<float> c, float r);

    LichProcessor& typed;
    lch::Dsp::View view {};
    bool haveView = false;
    float jaw = 0.0f, eyes = 0.0f, circleAngle = 0.0f;
};

//==============================================================================
class LichEditor : public sk::ui::Editor
{
public:
    explicit LichEditor (LichProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    LichProcessor& typed;
    LichMap map;
};
