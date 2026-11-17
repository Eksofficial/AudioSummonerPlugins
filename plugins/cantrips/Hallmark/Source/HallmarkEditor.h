#pragma once

#include "HallmarkProcessor.h"
#include "SkRite.h"
#include "SkCard.h"
#include <array>

//==============================================================================
// An old black card with a worn gold border (the look of Bell of Silence). One seal in the middle:
//   the outer ring   - Momentary Max, -30 to 0: the pale arc is the output now, the bright tick the
//                      highest it has reached; cream = Mix Target, gold = the floor, green = where the
//                      gain is aiming, red dot = -16
//   the inner ring   - the peak against the Peak line (gold)
//   the middle       - the verdict, the numbers and the PSR; the seal glows gold and is stamped when
//                      the sound is on standard
class HallmarkStage : public sk::rite::Stage
{
public:
    explicit HallmarkStage (HallmarkProcessor& p) : Stage (p), typed (p) {}

    hlm::Dsp::View view {};
    bool haveView = false;

    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;

    HallmarkProcessor& typed;
    juce::Image card;
    bool built = false;
    float liveSm = -120.0f, stamp = 0.0f, pulse = 0.0f, sealSm = 0.0f;
    int lastVerdict = -1;
};

//==============================================================================
class HallmarkEditor : public sk::rite::Editor
{
public:
    explicit HallmarkEditor (HallmarkProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    HallmarkProcessor& typed;
    HallmarkStage stage;
    sk::rite::RiteButton* measureButton = nullptr;
    int lastShown = -1;
};
