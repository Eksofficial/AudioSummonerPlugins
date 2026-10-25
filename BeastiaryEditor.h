#pragma once

#include "BeastiaryProcessor.h"
#include "SkUI.h"

//==============================================================================
// The hunting ground: you at the centre, the pack moving around you exactly
// where the engine has them, eyes lighting up as each creature answers.
class BeastMap : public sk::ui::MapBase
{
public:
    explicit BeastMap (BeastiaryProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    static constexpr int NB = bst::Dsp::NB;
    static constexpr int trailLen = 10;

    void tick() override;
    juce::Point<float> centre() const;
    juce::Point<float> toScreen (float xm, float ym) const;
    void drawBeast (juce::Graphics& g, int i, juce::Point<float> p, float heading, float scale, float act, float alpha, bool flying);

    BeastiaryProcessor& typed;
    bst::Dsp::View view {};
    bool haveView = false;
    std::array<juce::Point<float>, NB> shown {}, prev {};
    std::array<float, NB> heading {}, act {};
    std::array<bool, NB> placed {};
    std::array<std::array<juce::Point<float>, trailLen>, NB> trail {};
    std::array<int, NB> trailPos {};
    float trailTimer = 0.0f, pulse = 0.0f;
};

//==============================================================================
class BeastiaryEditor : public sk::ui::Editor
{
public:
    explicit BeastiaryEditor (BeastiaryProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    BeastMap map;
    sk::ui::Row* wingsRow = nullptr;
    sk::ui::Row* feetRow = nullptr;
};
