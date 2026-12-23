#pragma once

#include "FarcallProcessor.h"
#include "SkRiteWide.h"
#include <vector>

//==============================================================================
// The field seen from above: you stand in the middle, rings mark the distance in metres, and the source is a puck you drag out (or in). What
// stands between you is drawn on the line between you and it (a wall, a corner, water, glass, a pipe), and rings travel from the puck to you
// as it plays.
class FarcallStage : public sk::rite::Stage
{
public:
    static constexpr int kStageW = 288, kStageH = 284;
    explicit FarcallStage (FarcallProcessor& p);
    void paint (juce::Graphics& g) override { sk::rite::wide::plate (g, getLocalBounds().toFloat(), {}); draw (g); }

private:
    static juce::Point<float> mid() { return { 144.0f, 142.0f }; }
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent&) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent&) override;
    void stageUp (juce::Point<float>, const juce::MouseEvent&) override { if (dragging) dragEnd(); dragging = false; }
    void setDistanceFrom (juce::Point<float> p);

    FarcallProcessor& typed;
    fcl::Dsp::View view {};
    bool haveView = false;
    float angle = -0.6f;             // where the puck sits round you (only a picture: Farcall has one source in front)
    bool dragging = false;
    std::vector<float> waves;
    float waveT = 0.0f, levelSm = 0.0f;
};

//==============================================================================
// The PLACES: one click sets the space, the barrier and the haunting.
class FarcallPlaces : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit FarcallPlaces (FarcallProcessor& p);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override { hoverTo (at (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { hoverTo (-1); }
    void follow() { const int c = current(); if (c != shown) { shown = c; repaint(); } }

private:
    juce::Rectangle<float> tile (int i) const;
    int at (juce::Point<float> p) const;
    int current() const;
    void hoverTo (int i) { if (i != hover) { hover = i; repaint(); } }
    FarcallProcessor& typed;
    int hover = -1, shown = -2;
};

//==============================================================================
// Farcall 3.7.0: the wide Rite (SkRiteWide.h). The places across the top, the field and its motion on the left, the place, the barrier and
// the haunting on the right, the dials under them. The gear holds only Light mode, Ceiling and Lock random.
class FarcallEditor : public sk::rite::wide::Window
{
public:
    explicit FarcallEditor (FarcallProcessor& p);

private:
    void follow() override;
    void status (juce::String& s) override;

    FarcallProcessor& typed;
    FarcallPlaces places;
    FarcallStage stage;
    sk::rite::wide::Label materialName { "Material" };
    std::vector<juce::Component*> haunting, moving;
    juce::Component *amount = nullptr, *body = nullptr, *makeup = nullptr;
};
