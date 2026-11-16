#pragma once

#include "ReaverProcessor.h"
#include "SkRite.h"
#include <array>

//==============================================================================
// The arena, seen from above. You are the small mark in the middle and up is ahead. The path is a curve
// through four nodes: drag them (start, two bends, end). The bright dot is where your sound is right now; it
// leaves a fading trail, and a swing that has just started flashes the start node.
class ReaverStage : public sk::rite::Stage
{
public:
    explicit ReaverStage (ReaverProcessor& p);

    rvr::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageUp (juce::Point<float>, const juce::MouseEvent&) override;
    void stageDouble (juce::Point<float> p) override;

    static constexpr float kMetre = 30.0f;          // pixels per metre (4 m = 120 px)
    juce::Point<float> toPx (float mx, float my) const { return { centre().x + mx * kMetre, centre().y - my * kMetre }; }
    void setNode (int n, juce::Point<float> px);
    void gesture (int n, bool begin);

    ReaverProcessor& typed;
    std::array<juce::Point<float>, 24> trail {};
    int trailN = 0;
    float levelSm = 0.0f, hitSm = 0.0f;
    int dragNode = -1, hoverNode = -1;
    int lastSeq = 0;
};

//==============================================================================
class ReaverEditor : public sk::rite::Editor
{
public:
    explicit ReaverEditor (ReaverProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void cycle (int index, int count);

    ReaverProcessor& typed;
    ReaverStage stage;
    sk::rite::RiteButton* swingButton = nullptr;
    sk::rite::RiteButton* trigButton = nullptr;
    sk::rite::Node* nodeKin = nullptr;
    int lastSwing = -1, lastTrig = -1;
};
