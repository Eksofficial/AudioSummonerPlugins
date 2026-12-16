#pragma once

#include "PenroseProcessor.h"
#include "SkRite.h"
#include <array>

//==============================================================================
// The stair. Lights climb a spiral inside the ring: the loudest are in the
// middle of the climb, the ones at the ends are dark, so as one fades out at
// the top another is lit at the bottom and the climb never ends. Echo rings
// spread outward when feedback sends the sound round again.
class PenroseStage : public sk::rite::Stage
{
public:
    explicit PenroseStage (PenroseProcessor& p);

    pen::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDouble (juce::Point<float>) override { typed.sendCommand (pen::cmdReset); }
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;

    PenroseProcessor& typed;
    float levelSm = 0.0f, inSm = 0.0f;
    std::array<float, pen::Dsp::kV> ampSm {};
};

//==============================================================================
class PenroseEditor : public sk::rite::Editor
{
public:
    explicit PenroseEditor (PenroseProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void setFreeze (bool on);

    PenroseProcessor& typed;
    PenroseStage stage;
    sk::rite::RiteButton* freezeButton = nullptr;
    std::array<sk::rite::Node*, 9> nodes9 {};
};
