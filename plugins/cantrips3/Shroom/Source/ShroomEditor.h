#pragma once

#include "ShroomProcessor.h"
#include "ShroomArt.h"
#include "SkRite.h"
#include "SkCard.h"
#include <array>

//==============================================================================
// An old black card with a worn gold border and a mushroom in verdigris stipple. Its gills are the control: eight gills
// (the bands) crossed by three rows (the phases of a hit: Attack, Body, Tail). Each gill-square is one cell. Drag one up or
// down for its gain (raised: bright verdigris, cut: rust); shift-drag or right-drag for its squeeze (compress: the gills draw
// close together, expand: they loosen and wave). Drag a row or band label to move the whole line. Double-click resets. Above,
// the cap carries a ribbon that follows the gain being applied; spores fall from the gills with each band's level; and the
// three bars at the foot show which phase of a hit the sound is in.
class ShroomStage : public sk::rite::Stage
{
public:
    explicit ShroomStage (ShroomProcessor& p);

    shr::Dsp::View view {};
    bool haveView = false;
    juce::String hoverText;

    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageUp (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageMove (juce::Point<float> p) override;
    void stageWheel (juce::Point<float> p, const juce::MouseWheelDetails& w) override;
    void stageDouble (juce::Point<float> p) override;

    struct Hit { int phase = -1, band = -1; bool rowLabel = false, colLabel = false; };
    Hit hitTest (juce::Point<float> p) const;
    juce::Rectangle<float> cellRect (int phase, int band) const;
    void endLine();

    ShroomProcessor& typed;
    juce::Image card, shroom;
    struct Spore { float x = 0, y = 0, vy = 0, life = 0, max = 1; };
    std::array<Spore, 64> spores {};
    int nextSpore = 0;
    uint32_t rng = 777u;
    float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng >> 8) * (1.0f / 16777216.0f); }
    bool built = false;
    Hit hover;
    // a drag: one cell's parameter, or a whole row or column of gains
    std::vector<int> lineIdx; std::vector<float> lineStart; float dragY0 = 0.0f, dragRate = 0.2f; bool dragging = false, dragLine = false;
    std::array<float, shr::kPhases> weightSm {};
    std::array<float, shr::kBands> gainSm {}, levelSm {};
};

//==============================================================================
class ShroomEditor : public sk::rite::Editor
{
public:
    explicit ShroomEditor (ShroomProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void resetAll();

    ShroomProcessor& typed;
    ShroomStage stage;
};
