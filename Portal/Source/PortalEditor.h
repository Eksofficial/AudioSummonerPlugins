#pragma once

#include "PortalProcessor.h"
#include "SkUI.h"

//==============================================================================
// Our world from above: you in the middle, the portal where you put it, the
// sound wherever it is. Drag the sound to move it, drag the portal to move
// the gate. In Path mode the path is drawn; in Teleport mode press TELEPORT.
class PortalMap : public sk::ui::MapBase
{
public:
    explicit PortalMap (PortalProcessor& p);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    void tick() override;
    juce::Point<float> toScreen (double x, double y) const;
    juce::Point<double> toWorld (juce::Point<float> p) const;
    float portalPx() const;
    bool onPortal (juce::Point<float> p) const;
    void drawPortal (juce::Graphics& g, juce::Point<float> c, float r, int realm, float warp);

    PortalProcessor& typed;
    prt::Dsp::View view {};
    bool haveView = false;
    sk::ui::TextButton tpButton { "TELEPORT" };
    enum { dragNone, dragSource, dragGate } dragging = dragNone;
    std::array<juce::Point<float>, 24> trail {};
    int trailN = 0;
};

//==============================================================================
class PortalEditor : public sk::ui::Editor
{
public:
    explicit PortalEditor (PortalProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    PortalProcessor& typed;
    PortalMap map;
};
