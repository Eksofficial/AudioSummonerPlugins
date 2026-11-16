#pragma once

#include "ForgeFireProcessor.h"
#include "ForgeFireArt.h"
#include "SkRite.h"
#include "SkCard.h"
#include <array>

//==============================================================================
// An old black card with a worn gold border and an anvil in verdigris stipple. A hit throws
// sparks off the face. Six tabs along the bottom are the six parts of the sound: the three
// layers of a hit (Attack, Pump, Sustain: they light with how much of the sound is in each
// right now) and the three bands (Low, Mid, High). Click a tab and the dials on the ring are
// that part's: its effect, how much of it, its level and the metal. Where metal is ringing the
// anvil glows like hot iron.
class ForgeFireStage : public sk::rite::Stage
{
public:
    explicit ForgeFireStage (ForgeFireProcessor& p);

    ffr::Dsp::View view {};
    bool haveView = false;
    int sel = 0;   // the part whose dials are showing

    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent&) override;
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    juce::Rectangle<float> tabRect (int i) const;

    struct Spark { float x = 0, y = 0, vx = 0, vy = 0, life = 0, max = 1; };

    ForgeFireProcessor& typed;
    juce::Image card, anvil;
    bool built = false;
    std::array<Spark, 96> sparks {};
    int nextSpark = 0, lastHits = -1;
    uint32_t rng = 12345u;
    std::array<float, ffr::kSlots> slotSm {};
    std::array<float, 3> layerSm {};
    float heat = 0.0f;
    float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng >> 8) * (1.0f / 16777216.0f); }
};

//==============================================================================
class ForgeFireEditor : public sk::rite::Editor
{
public:
    explicit ForgeFireEditor (ForgeFireProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void showSlot (int s);

    ForgeFireProcessor& typed;
    ForgeFireStage stage;
    std::array<std::array<sk::rite::Node*, 7>, ffr::kSlots> dials {};
    int shown = -1;
};
