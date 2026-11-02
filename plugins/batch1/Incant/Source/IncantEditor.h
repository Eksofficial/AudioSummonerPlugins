#pragma once

#include "IncantProcessor.h"
#include "SkUI.h"

//==============================================================================
// The circle: your pitch traced around it as you speak, a rune for every
// layer glowing with its level, the outer ring filling as Power charges,
// the two ghosts drifting around your head and the shimmer rising.
class IncantCircle : public sk::ui::MapBase
{
public:
    explicit IncantCircle (IncantProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    struct Mote { float x = 0, y = 0, vy = 0, life = 0; };

    void tick() override;
    void rune (juce::Graphics& g, int kind, juce::Point<float> p, float size, float level, const juce::String& name);

    IncantProcessor& typed;
    inc::Dsp::View view {};
    bool haveView = false;
    float chargeShown = 0.0f, spin = 0.0f;
    std::array<Mote, 90> motes {};
    juce::Random rng { 99 };
};

//==============================================================================
class IncantEditor : public sk::ui::Editor
{
public:
    explicit IncantEditor (IncantProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    IncantProcessor& typed;
    IncantCircle circle;
};
