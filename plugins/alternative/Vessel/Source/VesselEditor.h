#pragma once

#include "VesselProcessor.h"
#include "SkUI.h"
#include <array>
#include <vector>

//==============================================================================
// The plate of the wide Hand (860 x 212), on an old card with a worn gold border. Left: the Liquid list. Middle: the
// vessel, a tank of liquid across the spectrum (low left, high right) with its walls, and under it the EQ it makes
// (bars: how far each band sits above or below what it is compared with; line: the gain applied). Drag in the water
// to pour; shift scoops; alt or right-drag stirs; double-click levels it. Right: the Heat style, HEAR CHANGE, LEVEL IT
// and the gear. Under the plate four cards: TONE, ZONES, DYNAMICS, FINISH.
class VesselMap : public sk::ui::MapBase
{
public:
    explicit VesselMap (VesselProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    void mouseDoubleClick (const juce::MouseEvent&) override { typed.postEvent (vsl::evFlatten); }

    const vsl::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;
    juce::Rectangle<float> tank() const { return { 188.0f, 30.0f, 480.0f, 94.0f }; }
    juce::Rectangle<float> strip() const { return { 188.0f, 136.0f, 480.0f, 38.0f }; }
    float xToUnit (float x) const { return juce::jlimit (0.0f, 1.0f, (x - tank().getX()) / tank().getWidth()); }

    VesselProcessor& typed;
    vsl::Dsp::View view {};
    bool haveView = false, dragging = false;
    int tool = 0;                              // 0 pour, 1 scoop, 2 stir
    juce::Point<float> pos {}, lastPos {};
    float dragX = 0.0f, levelSm = 0.0f, t = 0.0f;
    juce::Image card;
};

//==============================================================================
class VesselEditor : public sk::ui::Editor
{
public:
    explicit VesselEditor (VesselProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras();
    void selectStage (int s);

    VesselProcessor& typed;
    juce::Component* chain = nullptr;      // the stage list on the plate
    juce::Component* stageCard = nullptr;  // the big card
    int stage = 0;
    VesselMap map;
    juce::Component* gearButton = nullptr;
    sk::ui::TextButton* hearButton = nullptr;
};
