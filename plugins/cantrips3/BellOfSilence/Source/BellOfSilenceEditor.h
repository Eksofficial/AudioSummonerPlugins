#pragma once

#include "BellOfSilenceProcessor.h"
#include "BellOfSilenceArt.h"
#include "SkRite.h"
#include <array>

//==============================================================================
// An old black card with a worn gold border. A hand in verdigris stipple holds a
// bell by its loop. The bell swings when it tolls (click it to ring it, or double-
// click the card for Silence). Rings of sound come in from the dark: while the
// Bell is swallowing, they are pulled in toward it and go dark; when Silence
// closes, the dark closes in over the card like a held breath.
class BellOfSilenceStage : public sk::rite::Stage
{
public:
    explicit BellOfSilenceStage (BellOfSilenceProcessor& p);

    bos::Dsp::View view {};
    bool haveView = false;

    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent&) override;
    void stageDouble (juce::Point<float>) override;
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void build();

    struct Ring { float u = 1.0f, amp = 0.0f; bool eaten = false; };

    BellOfSilenceProcessor& typed;
    juce::Image card, handImg, bellImg;
    bool built = false;
    std::array<Ring, 8> rings {};
    int nextRing = 0, lastTolls = -1;
    float swing = 0.0f, swingPhase = 0.0f, swingAmp = 0.0f;
    float silenceSm = 0.0f, sharpSm = 0.0f, bellSm = 0.0f, swallowSm = 0.0f, lvlSlow = 0.0f, cooldown = 0.0f;
};

//==============================================================================
class BellOfSilenceEditor : public sk::rite::Editor
{
public:
    explicit BellOfSilenceEditor (BellOfSilenceProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void toggleSilence();

    BellOfSilenceProcessor& typed;
    BellOfSilenceStage stage;
    sk::rite::RiteButton* silenceButton = nullptr;
    std::array<sk::rite::Node*, 8> nodes8 {};
};
