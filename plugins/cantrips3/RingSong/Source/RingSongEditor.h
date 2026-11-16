#pragma once

#include "RingSongProcessor.h"
#include "RingSongArt.h"
#include "SkRite.h"
#include <array>

//==============================================================================
// An old black card with a worn gold border. A hooded figure in verdigris stipple
// stands in the middle with nothing where its face should be, two pinpoints of
// light in the dark. Each voice of the choir is a curl of dots drifting out of the
// hood: brighter and longer while it whispers, on the side it stands on.
class RingSongStage : public sk::rite::Stage
{
public:
    explicit RingSongStage (RingSongProcessor& p);

    rsg::Dsp::View view {};
    bool haveView = false;

    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void build();

    RingSongProcessor& typed;
    juce::Image card, figure;
    bool built = false;
    std::array<float, rsg::kMaxVoices> lvl {};
    float choirSm = 0.0f, drySm = 0.0f;
};

//==============================================================================
class RingSongEditor : public sk::rite::Editor
{
public:
    explicit RingSongEditor (RingSongProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    RingSongProcessor& typed;
    RingSongStage stage;
    std::array<sk::rite::Node*, 8> nodes8 {};
};
