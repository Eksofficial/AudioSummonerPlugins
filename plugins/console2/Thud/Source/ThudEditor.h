#pragma once

#include "ThudProcessor.h"
#include "SkGameKit.h"
#include <deque>
#include <functional>
#include <memory>
#include <set>

// Thud's window (1.7.0: no popovers). MAIN: a mode bar (IMPACT / WHOOSH / WHOOSH + IMPACT, FIRE, FIRE HARD, WHOOSH TEST), then the flow in four columns:
// 1 TRIGGER (the detector scope with draggable threshold, Gate and Whoosh Floor / Top lines; AUTO SENS, Listen, Sensitivity, Gate, Retrigger, the detector band,
// Look-ahead, Whoosh Floor / Top, Pre-roll), 2 + 3 under one wide preview of the next thump: TONE (Shape, Pitch with its note, Snap, Fine, Root, Scale) and
// MOVEMENT (Punch, Drop, Attack, Length, Weight, Hard Hits), 4 BLEND (levels, Level, Make Room, Mix, Output, Ceiling, Velocity, Wet Only), and a status line.
// SOUND (page 2): the Weight graphs and the preview, the shapes' dials, Colour, Route and a hit pad. GAME (page 3): the game band, Weight, pad, combo, 7.1 meters.
// a transparent layer over a graph: the mouse (a Touch) plus what the pointer is over, and the screen to repaint
struct Grab : sk::game::Touch
{
    int kind = 0, handle = -1, hover = -1;       // handle: held; hover: under the pointer
    bool inside = false, dragging = false;
    float y0 = 0.0f, v0 = 0.0f, span0 = 1.0f;    // where a Shift-drag on the Weight graphs started
    std::function<void (juce::Point<float>)> onMove;
    juce::Component* under = nullptr;
    void repaintUnder() { if (under != nullptr) under->repaint(); }
    void mouseEnter (const juce::MouseEvent& e) override { inside = true; if (onMove) onMove (e.position); }
    void mouseMove (const juce::MouseEvent& e) override { inside = true; if (onMove) onMove (e.position); }
    void mouseExit (const juce::MouseEvent&) override { inside = false; hover = -1; repaintUnder(); }
    void mouseDrag (const juce::MouseEvent& e) override { Touch::mouseDrag (e); }
};

class ThudConsole : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 672;
    explicit ThudConsole (ThudProcessor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    void drawScope (juce::Graphics& g, juce::Rectangle<float> r, bool big);
    void drawPreview (juce::Graphics& g, juce::Rectangle<float> r, bool big);
    void drawState (juce::Graphics& g, juce::Rectangle<float> r);
    void drawBlend (juce::Graphics& g, juce::Rectangle<float> r);
    void drawOut (juce::Graphics& g, juce::Rectangle<float> r);
    void drawPad (juce::Graphics& g, juce::Rectangle<float> r);
    void drawWeight (juce::Graphics& g, juce::Rectangle<float> r);
    void drawCombo (juce::Graphics& g, juce::Rectangle<float> r);
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);

    // dragging the graphs
    enum { kScope, kPreview, kWeight, kPad, kCombo };
    struct PGeom
    {
        juce::Rectangle<float> a; float f0 = 55.0f, len = 0.22f, drop = 7.0f, att = 0.001f, span = 0.3f, mid = 0.0f, amp = 0.0f;
        float xOf (float t) const; float tOf (float x) const; float yOfF (float f) const; float fOfY (float y) const; juce::Point<float> handle (int h) const;
    };
    PGeom pgeom (juce::Rectangle<float> r, bool big) const;
    juce::Rectangle<float> weightCol (juce::Rectangle<float> r, int k) const;
    juce::Rectangle<float> scopeArea (juce::Rectangle<float> r) const;
    bool scopeLine (juce::Rectangle<float> a, int h, float& y) const;
    void drawNote (juce::Graphics& g, juce::Rectangle<float> r);
    juce::Rectangle<float> comboArea (juce::Rectangle<float> r) const;
    float weightVal (int k, float w) const;
    int hitTest (int kind, juce::Point<float> p, juce::Rectangle<float> r, juce::MouseCursor::StandardCursorType& cur) const;
    void gset (int idx, float v);
    void gend();
    void grabDown (Grab& g, juce::Point<float> p);
    void grabDrag (Grab& g, juce::Point<float> p);
    void grabWheel (Grab& g, juce::Point<float> p, float dy);
    void grabDouble (Grab& g, juce::Point<float> p);
    void drawOverlay (juce::Graphics& g, juce::Rectangle<float> r, const Grab& gr);
    void attach (juce::Component& parent, sk::con::Screen* s, int kind, bool onPage, const juce::String& tip);
    std::vector<std::unique_ptr<Grab>> grabs;
    std::set<int> openG;
    float spanLock = 0.0f;

    struct Sample { float fast, slow, thr; bool hit; float thump, swell; };
    struct Ring { float t0, strength; };

    ThudProcessor& typed;
    thd::Dsp::View view {};
    bool haveView = false;
    unsigned int lastHits = 0;
    std::deque<Sample> hist;       // 30 per second, 8 seconds
    std::deque<Ring> rings;        // the last 8 hits
    std::deque<float> hitTimes;    // the last 8 seconds
    float whooshT = 0.0f;
    sk::game::MeterState meters;
    std::vector<std::pair<sk::con::Key*, int>> cycles;
    std::vector<std::unique_ptr<sk::con::Screen>> popScreens;
    sk::con::Screen* weightScreen = nullptr;
    sk::con::Key* swellOff = nullptr;
    sk::con::Key* autoKey = nullptr;
    unsigned int lastAuto = 0; int autoShow = 0; bool autoSeen = false;
};
