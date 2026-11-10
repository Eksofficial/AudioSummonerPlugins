#pragma once

#include "UndercroftProcessor.h"
#include "SkRite.h"
#include <array>

//==============================================================================
// A circle of dim candles round a sigil. The presences are shadows out in the
// dark: far ones sit on the outer ring, near ones come in toward you, each shaped
// like what it is (steps, a door, a smear, a few voices). The dashed ring is how
// near they are now (it creeps in and falls back). A slip closes the circle in
// like an iris and opens it again.
class UndercroftStage : public sk::rite::Stage
{
public:
    explicit UndercroftStage (UndercroftProcessor& p);

    ucr::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDouble (juce::Point<float>) override { toggleSlip(); }
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void toggleSlip();

    UndercroftProcessor& typed;
    float levelSm = 0.0f, nearSm = 0.0f, wrongSm = 0.0f;
};

//==============================================================================
class UndercroftEditor : public sk::rite::Editor
{
public:
    explicit UndercroftEditor (UndercroftProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void toggleSlip();
    void nextChamber();

    UndercroftProcessor& typed;
    UndercroftStage stage;
    sk::rite::RiteButton* slipButton = nullptr;
    std::array<sk::rite::Node*, 9> nodes9 {};
};
