#pragma once

#include "VesselProcessor.h"
#include "SkRite.h"
#include <array>

//==============================================================================
// The vessel: a tank of liquid across the spectrum (low left, high right) with
// its walls, and under it the EQ it makes (bars: how far each band sits above
// or below what it is compared with; line: the gain applied). Drag in the
// water to pour; shift scoops; alt or right-drag stirs; double-click levels it.
class VesselStage : public sk::rite::Stage
{
public:
    explicit VesselStage (VesselProcessor& p);

    vsl::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent&) override;
    void stageUp (juce::Point<float>, const juce::MouseEvent&) override { dragging = false; }
    void stageDouble (juce::Point<float>) override { typed.postEvent (vsl::evFlatten); }

    juce::Rectangle<float> tank() const;
    juce::Rectangle<float> strip() const;
    float xToUnit (float x) const;

    VesselProcessor& typed;
    bool dragging = false;
    int tool = 0;                              // 0 pour, 1 scoop, 2 stir
    juce::Point<float> pos {}, lastPos {};
    float dragX = 0.0f, levelSm = 0.0f;
};

//==============================================================================
class VesselEditor : public sk::rite::Editor
{
public:
    explicit VesselEditor (VesselProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    VesselProcessor& typed;
    VesselStage stage;
    std::array<sk::rite::Node*, 11> dials {};
    sk::rite::RiteButton* hearButton = nullptr;
};
