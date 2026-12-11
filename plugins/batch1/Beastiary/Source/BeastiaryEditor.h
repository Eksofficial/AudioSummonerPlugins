#pragma once

#include "BeastiaryProcessor.h"
#include "SkUI.h"
#include "BeastiaryFx.h"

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
    void drawBeast (juce::Graphics& g, int i, juce::Point<float> p, float scale, float act, float alpha);

    BeastiaryProcessor& typed;
    bst::Dsp::View view {};
    bool haveView = false;
    std::array<juce::Point<float>, NB> shown {}, prev {};
    std::array<float, NB> heading {}, act {};
    std::array<bool, NB> placed {};
    std::array<std::array<juce::Point<float>, trailLen>, NB> trail {};
    std::array<int, NB> trailPos {};
    float trailTimer = 0.0f, pulse = 0.0f;
    bstfx::PlateFx plateFx;   // stone, fog and the ominous rim (BeastiaryFx.h)
};

//==============================================================================
// A small gold caption on the plate (FORMATION, HARMONY); it does not take clicks.
class BeastCaption : public juce::Component
{
public:
    explicit BeastCaption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override;
private:
    juce::String text;
};

// The gear in the plate's corner.
class BeastGear : public juce::Button
{
public:
    BeastGear() : juce::Button ("Output settings") { setTooltip ("Headphones (binaural), LFE send, Lock Randomness, Reroll Creatures, and the pack's extras: Answer Each Other, Charge / Flee and Fly-by."); }
    void paintButton (juce::Graphics& g, bool over, bool down) override;
};

//==============================================================================
class BeastiaryEditor : public sk::ui::Editor
{
public:
    explicit BeastiaryEditor (BeastiaryProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openSettings();

    BeastMap map;
    BeastGear* gear = nullptr;
    std::array<float, 5> lastArt {};
    std::unique_ptr<bstfx::CardFx> fx;   // the cards' finishes, stone and glow (BeastiaryFx.h)
};
