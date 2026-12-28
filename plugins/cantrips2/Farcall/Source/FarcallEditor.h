#pragma once

#include "FarcallProcessor.h"
#include "SkRiteWide.h"
#include <functional>
#include <utility>
#include <vector>

//==============================================================================
// The field seen from above: you stand in the middle and face up, rings mark the distance in metres, and the source is a puck you drag to where
// you hear it (4.0: the side counts too). Shift turns it only, Ctrl or Cmd moves it nearer or farther only, a double-click puts it straight ahead. What
// stands between you is drawn on the line between you and it (a wall, a corner, water, glass, a pipe), and rings travel from the puck to you
// as it plays. With a Motion chosen, the path and the point GO starts it from are drawn.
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
    void stageUp (juce::Point<float>, const juce::MouseEvent&) override;
    void stageDouble (juce::Point<float> p) override;
    void follow (juce::Point<float> p, const juce::ModifierKeys& m);
    struct Spot { float metres, angle; };   // angle: radians, 0 = ahead, + = right
    Spot dialled() const;                   // where the puck's settings are
    Spot shown() const;                     // where it is now (a move in progress, or where one ended)
    static float radius (float metres, float range) { return 16.0f + juce::jlimit (0.0f, 1.0f, range > 0.0f ? metres / range : 0.0f) * 100.0f; }
    static juce::Point<float> at (Spot s, float range) { const float r = radius (s.metres, range); return { mid().x + std::sin (s.angle) * r, mid().y - std::cos (s.angle) * r }; }
    void drawPath (juce::Graphics& g) const;

    FarcallProcessor& typed;
    fcl::Dsp::View view {};
    bool travelled = false;          // the engine is on a move, or stands where one ended
    std::pair<float, float> noted;   // the distance and angle settings then
    juce::Point<float> grab;         // from the mouse to the puck, when you took hold of the puck itself
    float before = 0.0f;             // the distance before the click (a double-click gives it back)
    bool dragging = false;
    std::vector<float> waves;
    float waveT = 0.0f, levelSm = 0.0f;
};

//==============================================================================
// The angle in numbers, in the corner of the disc: click to type it, the wheel turns it.
class FarcallAngle : public juce::Component, public juce::SettableTooltipClient
{
public:
    FarcallAngle (FarcallProcessor& p, std::function<void()> onTouch);
    void paint (juce::Graphics& g) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override;
    void follow() { const int v = value(); if (v != seen) { seen = v; repaint(); } }
    static void turn (FarcallProcessor& p, float degrees);   // past the back it comes round
    static juce::String text (int degrees);

private:
    int value() const { return juce::roundToInt (typed.getParam (fcl::pAngle)); }
    FarcallProcessor& typed;
    std::function<void()> touch;
    int seen = -999;
    float rolled = 0.0f;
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
    bool keyPressed (const juce::KeyPress& k) override;

private:
    void follow() override;
    void status (juce::String& s) override;

    FarcallProcessor& typed;
    FarcallPlaces places;
    FarcallStage stage;
    FarcallAngle angle;
    sk::rite::wide::Label materialName { "Material" };
    std::vector<juce::Component*> haunting, moving;
    juce::Component *amount = nullptr, *body = nullptr, *makeup = nullptr;
};
