#pragma once

#include "LoomProcessor.h"
#include "LoomArt.h"
#include "SkRite.h"
#include "SkCard.h"
#include <array>

//==============================================================================
// An old black card with a worn gold border and a loom in verdigris stipple. The cloth on the loom is the control: eight
// warp threads (the bands) crossed by three rows of weft (the phases of a hit: Attack, Body, Tail). Each woven square is
// one cell. Drag a square up or down for its gain (raised: bright verdigris, cut: rust); shift-drag or right-drag for its
// squeeze (compress: the weave draws tight, expand: it loosens and waves). Drag a row or column label to move the whole
// line. Double-click resets. Above the cloth the threads tremble with each band's level and a ribbon follows the gain
// being applied; below it the three weights show which phase of a hit the sound is in.
class LoomStage : public sk::rite::Stage
{
public:
    explicit LoomStage (LoomProcessor& p);

    lom::Dsp::View view {};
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

    LoomProcessor& typed;
    juce::Image card, frame;
    bool built = false;
    Hit hover;
    // a drag: one cell's parameter, or a whole row or column of gains
    std::vector<int> lineIdx; std::vector<float> lineStart; float dragY0 = 0.0f, dragRate = 0.2f; bool dragging = false, dragLine = false;
    std::array<float, lom::kPhases> weightSm {};
    std::array<float, lom::kBands> gainSm {}, levelSm {};
};

//==============================================================================
class LoomEditor : public sk::rite::Editor
{
public:
    explicit LoomEditor (LoomProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void resetAll();

    LoomProcessor& typed;
    LoomStage stage;
};
