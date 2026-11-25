#pragma once

#include "VesselProcessor.h"
#include "SkUI.h"
#include <array>
#include <vector>

//==============================================================================
// The plate of the wide Hand (860 x 212), on an old card with a worn gold border. Above it (outside the map, in the shared plate strip): the Liquid and Heat style as chips. The map is scaled under them: the
// vessel, a tank of liquid across the spectrum (low left, high right) with its walls, and under it the EQ it makes
// (bars: how far each band sits above or below what it is compared with; line: the gain applied). Drag in the water
// to pour; shift scoops; alt or right-drag stirs; double-click levels it. Right: HEAR CHANGE, LEVEL IT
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
    juce::Rectangle<float> tank() const { return { 18.0f, 34.0f, 824.0f, 92.0f }; }
    juce::Rectangle<float> strip() const { return { 18.0f, 138.0f, 824.0f, 36.0f }; }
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

    VesselProcessor& typed;
    VesselMap map;
    juce::Component* gearButton = nullptr;
    sk::ui::TextButton* hearButton = nullptr;
};
