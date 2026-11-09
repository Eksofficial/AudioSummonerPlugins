#pragma once

#include "ChangelingProcessor.h"
#include "SkRite.h"
#include <array>
#include <vector>

//==============================================================================
// The roll disc. Every hit leaves a sigil on it: how far round it stands is the
// pitch it was rolled (left = lower, right = higher), how far out is its level,
// its colour its tone, its size how hard it hit. They fade over a few seconds.
// Drag up and down on the disc to turn Amount.
class ChangelingStage : public sk::rite::Stage
{
public:
    explicit ChangelingStage (ChangelingProcessor& p);

    chn::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageUp (juce::Point<float>, const juce::MouseEvent&) override { dragEnd(); dragging = false; }
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void stageDouble (juce::Point<float>) override { resetParam (chn::pAmount); }

    struct Dot { float x, y, size, warm, age; };

    ChangelingProcessor& typed;
    std::vector<Dot> dots;
    float levelSm = 0.0f, hitSm = 0.0f, amtSm = 0.0f, startY = 0.0f;
    float trailX = 0.0f, trailY = 0.0f;
    unsigned lastSeq = 0;
    bool seqInit = false, dragging = false;
};

//==============================================================================
class ChangelingEditor : public sk::rite::Editor
{
public:
    explicit ChangelingEditor (ChangelingProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    ChangelingProcessor& typed;
    ChangelingStage stage;
    sk::rite::Node* nodeSens = nullptr;
    sk::rite::RiteButton* modeButton = nullptr;
    int lastMode = -1;
};
