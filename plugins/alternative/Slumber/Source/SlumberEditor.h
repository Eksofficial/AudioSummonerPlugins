#pragma once

#include "SlumberProcessor.h"
#include "SlumberArt.h"
#include "SkRite.h"
#include "SkCard.h"
#include <array>
#include <vector>

//==============================================================================
// An old black card with a worn red border (red on black, from a picture you sent). A sleeper lies
// curled in stipple under a crowd of eyes. The eyes open from the head backward as the bed grows
// (Drone, Loop, Echo, Fog), their pupils widen with the level, and Freeze opens them all. Double-click
// the card for Freeze.
class SlumberStage : public sk::rite::Stage
{
public:
    explicit SlumberStage (SlumberProcessor& p);

    slm::Dsp::View view {};
    bool haveView = false;

    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDouble (juce::Point<float>) override;
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void build();

    static constexpr int kEyes = 16;
    SlumberProcessor& typed;
    juce::Image card, body;
    std::vector<slm::art::Eye> eyes;
    std::array<float, kEyes> open {};
    std::array<float, kEyes> blink {};
    bool built = false;
    float bedSm = 0.0f, levelSm = 0.0f, freezeSm = 0.0f, nextBlink = 3.0f;
    int blinkEye = 0;
};

//==============================================================================
class SlumberEditor : public sk::rite::Editor
{
public:
    explicit SlumberEditor (SlumberProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void flip (int param);

    SlumberProcessor& typed;
    SlumberStage stage;
    sk::rite::RiteButton *freezeButton = nullptr, *recButton = nullptr;
};
