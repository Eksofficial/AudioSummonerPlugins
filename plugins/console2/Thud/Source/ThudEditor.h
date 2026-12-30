#pragma once

#include "ThudProcessor.h"
#include "ThudGraph.h"
#include "SkGameKit.h"
#include <array>
#include <deque>
#include <functional>
#include <memory>
#include <set>

// Thud's window (1.8.0: the path pad, Prism's layout). MAIN: the glass (Listen, Auto Sens, Velocity | Shape, Key, Note; the detector and the next thump with the mode
// and fire keys over them), the cards TRIGGER, TONE AND MOVEMENT and BLEND, and Mix / Wet Only / Output at the foot. SOUND: Route, Phase Align, LFE Send |
// Shape, Humanize, Seed; the Weight graphs and the next thump; the cards SHAPE, COLOUR and TRY IT. GAME: the game band, the combo and the hits on the glass,
// WEIGHT and EVERY SPEAKER. Before 1.8.0 (no popovers). MAIN: a mode bar (IMPACT / WHOOSH / WHOOSH + IMPACT, FIRE, FIRE HARD, WHOOSH TEST), then the flow in four columns:
// 1 TRIGGER (the detector scope with draggable threshold, Gate and Whoosh Floor / Top lines; AUTO SENS, Listen, Sensitivity, Gate, Retrigger, the detector band,
// Look-ahead, Whoosh Floor / Top, Pre-roll), 2 + 3 under one wide preview of the next thump: TONE (Shape, Pitch with its note, Snap, Fine, Root, Scale) and
// MOVEMENT (Punch, Drop, Attack, Length, Weight, Hard Hits), 4 BLEND (levels, Level, Make Room, Mix, Output, Ceiling, Velocity, Wet Only), and a status line.
// SOUND (page 2): the Weight graphs and the preview, the shapes' dials, Colour, Route and a hit pad. GAME (page 3): the game band, Weight, pad, combo, 7.1 meters.
// a transparent layer over a graph: the mouse (a Touch) plus what the pointer is over, and the screen to repaint
struct Grab : sk::game::Touch
{
    int kind = 0, handle = -1, hover = -1;       // handle: held; hover: under the pointer
    bool inside = false, dragging = false;
    float y0 = 0.0f, v0 = 0.0f, span0 = 1.0f;    // where a Shift-drag on the Weight graphs started (v0 also: the scope line's value at the press)
    juce::Point<float> last, travel;             // the next thump and the scope: the pointer's travel since the press (Shift: an eighth of it)
    thd::graph::Set at; thd::big::Set atBig;     // the settings at the press
    std::function<void (juce::Point<float>)> onMove;
    juce::Component* under = nullptr;
    void repaintUnder() { if (under != nullptr) under->repaint(); }
    void mouseEnter (const juce::MouseEvent& e) override { inside = true; if (onMove) onMove (e.position); }
    void mouseMove (const juce::MouseEvent& e) override { inside = true; if (onMove) onMove (e.position); }
    void mouseExit (const juce::MouseEvent&) override { inside = false; hover = -1; repaintUnder(); }
    void mouseDrag (const juce::MouseEvent& e) override { Touch::mouseDrag (e); }
    juce::String getTooltip() override { return dragging || (kind == 1 && hover >= 0) ? juce::String() : Touch::getTooltip(); }   // no help card over a dot: the graph says what it is
};

class ThudConsole : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 624;
    explicit ThudConsole (ThudProcessor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    void drawScope (juce::Graphics& g, juce::Rectangle<float> r, bool big);
    void drawPreview (juce::Graphics& g, juce::Rectangle<float> r, const Grab* gr);
    void drawBlend (juce::Graphics& g, juce::Rectangle<float> r);
    void drawPad (juce::Graphics& g, juce::Rectangle<float> r);
    void drawWeight (juce::Graphics& g, juce::Rectangle<float> r);
    void drawCombo (juce::Graphics& g, juce::Rectangle<float> r);
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);

    // dragging the graphs
    enum { kScope, kPreview, kWeight, kPad, kCombo, kPicture };
    struct PGeom                                    // the next thump: the wave above, its pitch below, one fixed time axis (ThudGraph.h)
    {
        juce::Rectangle<float> a, wave, lane; thd::graph::Thump q; thd::graph::Axis ax;
        float xOf (double t) const { return a.getX() + a.getWidth() * (float) thd::graph::xOf (t, ax); }
        float yOfF (double f) const { return lane.getBottom() - lane.getHeight() * (float) thd::graph::yOf (f); }
        juce::Point<float> handle (int h) const;
    };
    PGeom pgeom (juce::Rectangle<float> r) const;
    void thumpPaths (const PGeom& pg, juce::Path& wave, juce::Path& env, juce::Path& sweep) const;
    thd::graph::Set liveSet() const;                // the settings now, with what Puppeteer adds
    float live (int idx) const;
    void gsetLive (int idx, float v);
    // the picture of the layers and their card (1.18.0, ThudPicture.cpp)
    struct Dot { int h; juce::Point<float> at; };
    enum { hWindup = 4, hTail, hFall, hLow, hHigh, hLayer = 10, hName = 20 };   // after the thump's own four dots: hLayer + a layer: its body; hName + a layer: its name
    thd::big::Set liveBig() const;
    PGeom picGeom (juce::Rectangle<float> r) const;
    bool whooshPicture() const;
    bool sizeOff() const { return typed.getParam (thd::pSize) <= 0.0f; }
    bool impactOff_() const { return juce::roundToInt (typed.getParam (thd::pMode)) == 1; }
    bool layerUsed (int layer) const;
    juce::Rectangle<float> nameBox (const PGeom& p, int layer) const;
    std::vector<Dot> pictureDots (juce::Rectangle<float> r) const;
    float layerHeight (int layer, double t, const thd::big::Eff& e, const thd::big::Set& s) const;
    void drawPicture (juce::Graphics& g, juce::Rectangle<float> r, const Grab& gr);
    int pictureHit (juce::Point<float> p, juce::Rectangle<float> r, juce::MouseCursor::StandardCursorType& cur) const;
    int picturePrm (int h, juce::Rectangle<float> r) const;
    void pictureDown (Grab& gr, juce::Point<float> p);
    void pictureDrag (Grab& gr, juce::Rectangle<float> r);
    void layerCard (juce::Rectangle<int> r);
    void pickLayer (int layer);
    void layerTick();
    struct Pane : juce::Component { std::function<void (juce::Graphics&)> draw; Pane() { setInterceptsMouseClicks (false, true); } void paint (juce::Graphics& g) override { if (draw) draw (g); } };
    Pane layerPane; std::array<Pane, thd::graph::kLayers> layerTabs; std::array<sk::con::Key*, thd::graph::kLayers> layerKeys {};
    int layerSel = thd::graph::lThump, layerMode = -1, layerBeat = 0; juce::String layerSaid;
    juce::Rectangle<float> weightCol (juce::Rectangle<float> r, int k) const;
    juce::Rectangle<float> scopeArea (juce::Rectangle<float> r) const;
    bool scopeLine (juce::Rectangle<float> a, int h, float& y) const;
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
    unsigned int lastAuto = 0; int autoShow = 0; bool autoSeen = false;
    juce::String autoText;         // what the AUTO SENS cell shows after an answer

    // the path pad: graphs drawn on the glass (a Grab over each area takes the mouse), and keys drawn on the glass
    Grab* attachArea (juce::Rectangle<int> area, sk::con::Screen* under, int kind, const juce::String& tip);
    void drawOn (juce::Graphics& g, const Grab* gr, juce::Rectangle<int> glassAt, std::function<void (juce::Graphics&, juce::Rectangle<float>)> fn);
    struct GKey { juce::Rectangle<int> r; juce::String text; std::function<bool()> on; int page = 0; };
    std::vector<GKey> gkeys;
    void glassKey (int page, juce::Rectangle<int> r, const juce::String& text, std::function<bool()> on, std::function<void()> click, const juce::String& tip);
    void drawGlassKeys (juce::Graphics& g, int page, juce::Point<int> glassPos);
    juce::String noteName (float hz, int* cents = nullptr) const;
    Grab* mScope = nullptr; Grab* mPrev = nullptr; Grab* sWeight = nullptr; Grab* sPrev = nullptr; Grab* gCombo = nullptr; Grab* gHits = nullptr;
};
