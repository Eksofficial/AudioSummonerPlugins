#pragma once

#include "AetherProcessor.h"
#include "SkRite.h"

//==============================================================================
// The dial. A ring marked in semitones (-24 left round to +24); a bright needle
// is the pitch now (it glides when you move it), a second small mark on the
// inner ring is where the formants are. Drag up and down on the dial to set the
// pitch (hold Shift for fine steps); double-click for 0.
class AetherStage : public sk::rite::Stage
{
public:
    explicit AetherStage (AetherProcessor& p);

    aet::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageUp (juce::Point<float>, const juce::MouseEvent&) override { dragEnd(); dragging = false; }
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void stageDouble (juce::Point<float>) override { resetParam (aet::pPitch); }

    AetherProcessor& typed;
    float inSm = 0.0f, outSm = 0.0f, transSm = 0.0f, startY = 0.0f, needle = 0.0f;
    bool dragging = false;
};

//==============================================================================
class AetherEditor : public sk::rite::Editor
{
public:
    explicit AetherEditor (AetherProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    AetherProcessor& typed;
    AetherStage stage;
    sk::rite::RiteButton* lockButton = nullptr;
    sk::rite::RiteButton* linkButton = nullptr;
    sk::rite::RiteButton* modeButton = nullptr;
    sk::rite::Node* nodeTrans = nullptr;
    int lastLock = -1, lastLink = -1, lastMode = -1;
};
