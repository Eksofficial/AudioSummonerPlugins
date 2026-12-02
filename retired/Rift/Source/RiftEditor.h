#pragma once

#include "RiftProcessor.h"
#include "SkRite.h"
#include "SkCard.h"
#include <array>

//==============================================================================
// An old black card with a worn gold border and a crack through it. In the upper half, a phase scope in a ring: the left and right
// samples drawn as light, a mono sound a straight vertical line, a wide one a cloud; the crack down the middle opens and glows with the
// width. Four dials stand beside it (Span, Anchor, Conjure, Ward). Below, the width curve: eight bars, one per band, drag up to widen a
// band and down to narrow it (drag sideways to paint across bands, double-click a bar to reset it); the line across is 100 %, and a dot
// on each bar shows the width that band has right now (the Anchor holds it back). At the foot, the fold-down loss (what a mono speaker
// would lose) and the correlation.
class RiftStage : public sk::rite::Stage, public juce::TooltipClient
{
public:
    explicit RiftStage (RiftProcessor& p);

    rft::Dsp::View view {};
    bool haveView = false;
    juce::String hoverText;

    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture
    juce::String getTooltip() override;                     // what the thing under the pointer does

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageUp (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageMove (juce::Point<float> p) override;
    void stageWheel (juce::Point<float> p, const juce::MouseWheelDetails& w) override;
    void stageDouble (juce::Point<float> p) override;

    enum Kind { kNone = 0, kBar, kDial, kWardLabel, kScope, kMeterFold, kMeterCorr };
    struct Hit { Kind kind = kNone; int idx = -1; };
    Hit hitTest (juce::Point<float> p) const;
    void dial (juce::Graphics& g, int which, float t);
    float barValue (float y) const;

    RiftProcessor& typed;
    juce::Image card;
    bool built = false;
    Hit hover;
    int dragBar = -1, dragDial = -1;
    float dragY0 = 0.0f;
    std::array<float, rft::kBands> widthSm {};
    std::array<std::array<float, rft::kScope>, 3> trailX {}, trailY {};
    int trailAge = 0;
    float corrSm = 1.0f, foldSm = 0.0f, wardSm = 1.0f, gainSm = 3.0f, conjSm = 0.0f, centreSm = 0.0f, wideSm = 0.0f;
};

//==============================================================================
class RiftEditor : public sk::rite::Editor
{
public:
    explicit RiftEditor (RiftProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void resetAll();

    RiftProcessor& typed;
    RiftStage stage;
};
