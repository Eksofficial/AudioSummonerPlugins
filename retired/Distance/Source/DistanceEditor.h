#pragma once

#include "DistanceProcessor.h"
#include "SkRite.h"
#include <array>

//==============================================================================
// You stand in the middle. The source is a lamp out on a log scale (rings at
// 3, 10, 30, 100 and 300 m) at its bearing; drag it to move it. A barrier is a
// curved wall between you and it, thicker as it closes. The lamp leaves a
// trail while it moves.
class DistanceStage : public sk::rite::Stage
{
public:
    explicit DistanceStage (DistanceProcessor& p);

    dst::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent&) override { moveTo (p); }
    void stageDrag (juce::Point<float> p, const juce::MouseEvent&) override { moveTo (p); }
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void stageDouble (juce::Point<float>) override { resetParam (dst::pDistance); resetParam (dst::pPan); }
    void moveTo (juce::Point<float> p);
    juce::Point<float> where (float dist, float az) const;

    DistanceProcessor& typed;
    float levelSm = 0.0f, occSm = 0.0f;
    static constexpr int kTrail = 24;
    std::array<juce::Point<float>, kTrail> trail {};
    int trailAt = 0;
};

//==============================================================================
class DistanceEditor : public sk::rite::Editor
{
public:
    explicit DistanceEditor (DistanceProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void toggleBarrier();

    DistanceProcessor& typed;
    DistanceStage stage;
    sk::rite::RiteButton* barrierButton = nullptr;
    std::array<sk::rite::Node*, 9> nodes9 {};
};
