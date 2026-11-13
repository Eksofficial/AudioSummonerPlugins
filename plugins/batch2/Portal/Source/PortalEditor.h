#pragma once

#include "PortalProcessor.h"
#include "SkUI.h"

//==============================================================================
// Our world from above: you in the middle, the gate where you put it, the
// sound wherever it is. Drag the sound to move it, drag the gate to move it.
// It is the plate of the wide Hand (860 x 212): the left column holds the Mode list (placed by the
// editor); the arena is in the middle (x 214 to 474); right of it the transition's curve (with a
// playhead while it runs), the Crossing bar and the exact numbers of the sound and the gate; the
// right column holds the Realm list (editor) and CROSS. Portal is a real-time effect: it has no
// recorded or loaded sound and no render to drag out.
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
    void mouseExit (const juce::MouseEvent& e) override;

private:
    void tick() override;
    juce::Rectangle<float> arenaRect() const;
    juce::Rectangle<float> plotRect() const;
    void drawTransition (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col);
    void showError (const juce::String& e) { error = e; errorAge = 0.0f; }
    juce::Point<float> toScreen (double x, double y) const;
    juce::Point<double> toWorld (juce::Point<float> p) const;
    juce::Point<float> gatePos() const;
    juce::Point<float> homePos() const;
    bool onPortal (juce::Point<float> p) const;
    void drawPortal (juce::Graphics& g, juce::Point<float> c, float r, int realm, float warp);

    PortalProcessor& typed;
    prt::Dsp::View view {};
    bool haveView = false;
    sk::ui::TextButton crossButton { "CROSS" };
    juce::String error;
    float errorAge = 9.0f;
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
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras (bool transition);
    PortalProcessor& typed;
    PortalMap map;
    sk::ui::Row* holdRow = nullptr;
    sk::ui::Row* rateRow = nullptr;
    sk::ui::Row* barsRow = nullptr;
    sk::ui::Knob* lenDial = nullptr;
    juce::Component* gearA = nullptr;   // wormhole exit, listening, reseed
    juce::Component* gearB = nullptr;   // the transition's options
};
