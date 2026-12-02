#pragma once

#include "FarcallProcessor.h"
#include "SkRite.h"
#include <vector>

//==============================================================================
// Farcall 3.0, rebuilt as a Rite. The disc is the field seen from above: you stand in the middle, rings mark the distance in metres, and the
// source is a puck you drag out (or in). What stands between you is drawn on the line between you and it (a wall, a corner, water, glass, a pipe),
// and rings travel from the puck to you as it plays. Under the disc a row of PLACES (Open air, Forest, Canyon, Wall, Corner, Underwater, Crypt, Cave)
// sets the space, the barrier and the haunting in one click; the dials round the ring are the few things you then tune.
class FarcallStage : public sk::rite::Stage
{
public:
    explicit FarcallStage (FarcallProcessor& p);
    fcl::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent&) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent&) override;
    void stageUp (juce::Point<float>, const juce::MouseEvent&) override { dragging = false; }
    void stageMove (juce::Point<float> p) override;

    juce::Rectangle<float> placeRect (int i) const;
    int placeAt (juce::Point<float> p) const;
    void setDistanceFrom (juce::Point<float> p);

    FarcallProcessor& typed;
    float angle = -0.6f;             // where the puck sits round you (only a picture: Farcall has one source in front)
    bool dragging = false;
    int hover = -1;
    std::vector<float> waves;
    float waveT = 0.0f, levelSm = 0.0f;
};

//==============================================================================
class FarcallEditor : public sk::rite::Editor
{
public:
    explicit FarcallEditor (FarcallProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    FarcallProcessor& typed;
    FarcallStage stage;
    sk::rite::RiteButton* goButton = nullptr;
};
