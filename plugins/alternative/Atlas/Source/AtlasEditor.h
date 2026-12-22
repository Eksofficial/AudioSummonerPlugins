#pragma once
#include "SummonerKit/SkMetrics.h"

// Atlas's window, in the look of Masonry and Hollow: the Grimoire style (soot, bone, engraved caps) with a golden main colour, a title bar with the
// preset bar, the scene as a big plan on top and labelled panels under it. Built from FabUI.h (the look shared with the standalones) and a few
// small golden widgets of its own; no Hand frame.

#include "AtlasProcessor.h"
#include "SkExtras.h"
#include "SkHelp.h"
#include "SkLicenseUI.h"
#include "../../../standalones/Upmix71/Source/FabUI.h"
#include "Brand.h"
#include "AtlasView.h"
#include "SummonerKit/SkAnim.h"
#include <array>
#include <functional>
#include <memory>
#include <vector>

static constexpr int kRoomsN = 4, kDoorsN = 6, kObjsN = 4, kSrcN = 8;

namespace atui
{
    // Atlas's main colour and its lighter and quieter siblings: the Grimoire's ember, like the standalones (1.17.0; it was a worn gold)
    inline juce::Colour gold()   { return grimoire::col::ember; }
    inline juce::Colour goldHi() { return grimoire::col::emberHi; }
    inline juce::Colour bone()   { return grimoire::col::bone; }

    // A panel: raised ground, hairline border, rounded edges, a small-caps golden caption.
    inline void panel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& name)
    {
        g.setColour (fab::strip);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (fab::border);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (gold().interpolatedWith (fab::dim, 0.2f));
        g.setFont (fab::caps (10.0f));
        fab::fitText (g, name, { r.getX() + 12.0f, r.getY() + 4.0f, r.getWidth() - 24.0f, 20.0f }, juce::Justification::centredLeft, 0.7f);
    }
}

// A plain golden text button (the plan's + ROOM, + DOOR ...).
class AtButton : public juce::Button
{
public:
    explicit AtButton (const juce::String& t) : juce::Button (t) {}
    sk::tactile::CornerFx corners { *this };
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const auto acc = atui::gold();
        if (grimoire::on()) corners.set (over, down);   // four small runes in the corners wake on hover, in Grimoire only (SkTactile.h); drawn last
        juce::ScopeGuard cornersLast { [&] { if (grimoire::on()) corners.paint (g, b, fab::dim, acc, getToggleState()); } };
        g.setColour (down ? acc.withAlpha (0.3f) : (over ? acc.withAlpha (0.14f) : juce::Colours::transparentBlack));
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (acc);
        g.drawRoundedRectangle (b, 4.0f, 1.0f);
        g.setColour (over ? fab::text : acc.interpolatedWith (fab::text, 0.3f));
        g.setFont (fab::sans (11.0f, true));
        g.drawFittedText (getButtonText(), b.reduced (3.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
};

// A horizontal mini slider bound to a parameter: caption and value above a thin golden track.
class AtMini : public juce::Slider
{
public:
    AtMini (sk::SkProcessorBase& p, int paramIndex, const juce::String& labelText);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent&) override;   // right-click: type a value (2026-12-14 audit: every slider was NoTextBox)
    void sync();      // follow the parameter (host automation, presets) unless it is being dragged
    void setReason (const juce::String& r, bool dimmed) { if (reason != r) { reason = r; repaint(); } setAlpha (dimmed ? sk::metrics::kDimAlpha : 1.0f); }   // docs/design-system: dim, and say why in the value slot
    int param;
private:
    sk::SkProcessorBase& proc;
    juce::String label, reason;
};

// An on/off switch bound to a parameter (a golden pill).
class AtToggle : public juce::Button
{
public:
    AtToggle (sk::SkProcessorBase& p, int paramIndex, const juce::String& labelText);
    void paintButton (juce::Graphics& g, bool over, bool down) override;
    void sync();
    void setReason (const juce::String& r, bool dimmed) { if (reason != r) { reason = r; repaint(); } setAlpha (dimmed ? sk::metrics::kDimAlpha : 1.0f); }
    int param;
private:
    sk::SkProcessorBase& proc;
    juce::String reason;
};

// The current choice of a choice parameter; a click opens the list.
class AtChoice : public juce::Component, public juce::SettableTooltipClient
{
public:
    AtChoice (sk::SkProcessorBase& p, int paramIndex, const juce::String& captionText);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void sync() { const int v = juce::roundToInt (proc.getParam (param)); if (v != index) { index = v; repaint(); } }
    void setReason (const juce::String& r, bool dimmed) { if (reason != r) { reason = r; repaint(); } setAlpha (dimmed ? sk::metrics::kDimAlpha : 1.0f); }
    int param;
private:
    sk::SkProcessorBase& proc;
    juce::String caption, reason;
    int index = 0;
};

// Factory and user presets: arrows and a list (like the preset bar of the other plugins).
class AtPresets : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit AtPresets (sk::SkProcessorBase& p) : proc (p) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    std::function<void()> onApplied;     // a scene was loaded: the plan frames it once
private:
    void step (int d);
    sk::SkProcessorBase& proc;
};

//==============================================================================
// Undo and Redo of what you do in the window (1.18.0), kept on the processor like the kit windows', so closing the window loses nothing. A step is taken
// when a gesture in the window ends; automation and Puppeteer fold in and are never undone by themselves.
class AtUndo : private juce::MouseListener
{
public:
    AtUndo (juce::Component& root, sk::SkProcessorBase& p) : rootComp (root), proc (p) { rootComp.addMouseListener (this, true); }
    ~AtUndo() override { rootComp.removeMouseListener (this); }
    void ignore (juce::Component* c) { ignored.push_back (c); }
    void tick();             // from the editor's timer
    void step (bool back);
    bool canUndo() const { return ! proc.undoStack.empty(); }
    bool canRedo() const { return ! proc.redoStack.empty(); }
    bool key (const juce::KeyPress& k);   // Ctrl/Cmd+Z, Ctrl/Cmd+Shift+Z, Ctrl/Cmd+Y
private:
    std::vector<float> snapshot() const;
    void touched (juce::Component* c) { for (auto* i : ignored) if (c == i) return; touchTicks = kTouch; }
    void mouseDown (const juce::MouseEvent& e) override { touched (e.eventComponent); }
    void mouseUp (const juce::MouseEvent& e) override { touched (e.eventComponent); }      // (a drag can last longer than the ticks after its first click)
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails&) override { touched (e.eventComponent); }   // the wheel over a door or a slider
    static constexpr int kTouch = 12;    // ticks (10 a second) a change still counts as yours after the click that made it
    juce::Component& rootComp;
    sk::SkProcessorBase& proc;
    std::vector<juce::Component*> ignored;
    int touchTicks = 0;
};

//==============================================================================
// The scene from above (north up, x east, y south): rooms as boxes, doors on their walls, objects, a dot for each source, you with a heading, and the
// path you walk. Drag anything: a room by its body (or an edge to resize it), a door along the walls (click it to open or close it), an object, a source,
// you, a waypoint. Click anything to select it: its numbers are in the panel beside the plan. Right-click removes it. The wheel zooms (over a door it sets
// how open it is), dragging the empty plan pans it, FIT frames the whole scene. + ROOM, + DOOR and + OBJECT add one.
class AtlasMap : public juce::Component, private juce::Timer
{
public:
    enum Kind { kNone = 0, kListener, kSource, kSourceAim, kWaypoint, kPortal, kPortalJamb, kPortalExit, kObstacle, kRoomBody, kRoomW, kRoomE, kRoomN, kRoomS };
    struct Hit { Kind kind = kNone; int idx = -1; };
    explicit AtlasMap (AtlasProcessor& p);
    ~AtlasMap() override { stopTimer(); }
    void mouseExit (const juce::MouseEvent&) override { hover = {}; repaint(); }
    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;
    juce::String status() const;

    // the thing last clicked (the panel beside the plan shows its numbers), and the list of what to show for any thing
    Hit selected() const { return sel; }
    std::function<void()> onSelect;
    void requestFit() { fitPending = true; }
    static std::vector<std::pair<int, juce::String>> itemsFor (const Hit& h, juce::String& title, bool& removable);
    void removeHit (const Hit& h);
    AtButton undoButton { "UNDO" }, redoButton { "REDO" };   // (the editor wires them)

private:
    static constexpr float kAimR = 27.0f;                    // how far from the source its aim handle sits (pixels)
    double aimOf (int s) const;                              // the way source s points (radians, 0 north, clockwise)
    juce::Point<float> aimHandle (int s) const;
    bool aimShown (int s) const;
    void timerCallback() override;
    void updateView();         // the plan's frame, and (once, when asked) the zoom that fits the whole scene
    void fitToScene();
    void select (Hit h) { if (h.kind == kSourceAim) h.kind = kSource; if (sel.kind != h.kind || sel.idx != h.idx) { sel = h; if (onSelect) onSelect(); } repaint(); }
    juce::Point<float> toScreen (double x, double y) const { return { viewR.getCentreX() + (float) ((x - cx) * sc), viewR.getCentreY() + (float) ((y - cy) * sc) }; }
    juce::Point<double> toWorld (juce::Point<float> p) const { return { cx + (p.x - viewR.getCentreX()) / sc, cy + (p.y - viewR.getCentreY()) / sc }; }
    Hit hitTest (juce::Point<float> p) const;
    void addRoom();
    void addDoor();
    void addObject();
    double snap (double v) const { return snapStep > 0.0 ? std::round (v / snapStep) * snapStep : v; }
    double magnet (double v, bool isX, int exclude) const;     // pulls a room edge onto another room's edge when it is within 40 cm
    void cycleSnap();
    void materialsPopup();     // the walls, floor and ceiling of every room and the material of every object, in one list

    // the look: a dark plate with a faint grid and a gold frame
    void beginClip (juce::Graphics& g);
    void endClip (juce::Graphics& g);
    void grid (juce::Graphics& g);

    // a gesture over up to two parameters (vertical, horizontal)
    void dragBegin (int a, int b);
    void dragSet (int index, float plain);
    void dragEnd();

    AtlasProcessor& typed;
    atl::Dsp::View view {};
    bool haveView = false;
    atl::geo::World world;
    AtButton roomButton { "+ ROOM" }, doorButton { "+ DOOR" }, objectButton { "+ OBJECT" }, linkButton { "LINKED" },
             snapButton { "SNAP 1 m" }, fitButton { "FIT" }, materialsButton { "MATERIALS" };
    double snapStep = 1.0;     // the grid the plan snaps to (Alt held: free)
    juce::Rectangle<float> viewR;
    double cx = 0, cy = 0, sc = 10.0;
    Hit hover, active, sel;
    bool moved = false;
    bool needFit = true, fitPending = true, worldRead = false, panning = false;     // the zoom is the user's: it only fits when asked (FIT, a new scene, the first look)
    juce::Point<float> panFrom;
    juce::Point<double> panC0;
    float twistPhase = 0.0f;      // 0..1, the pulse of the impossible doors' markers
    int dragA = -1, dragB = -1;
    juce::Point<double> grab;     // where in the room the mouse took hold
    std::vector<std::pair<int, float>> carried;   // 2026-12-14 audit: what a room carries along when it is moved (doors on its walls, sources and the listener inside): parameter, start value
    double grabRoom[4] = {};      // the room as it was (x, y, right, bottom) when an edge was taken

    // ---- the live look (1.18.0, AtlasView.h): advanced by the timer, only read by paint ----
    void tick (float dt);
    void setRate (int hz) { if (hz != timerHz) { timerHz = hz; startTimerHz (hz); } }
    void spawnRipple (double x, double y, int kind);
    void drawGlow (juce::Graphics& g, juce::Point<float> p, float radius, juce::Colour c, float alpha) const;
    void drawGlowBox (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float alpha) const;
    void drawWaves (juce::Graphics& g);
    void drawDoor (juce::Graphics& g, int q);
    void drawGuides (juce::Graphics& g);
    void chip (juce::Graphics& g, juce::Point<float> at, const juce::String& text, juce::Colour accent, bool above = true) const;
    float sourceLevel (int s) const { return lvl[s]; }
    int timerHz = 0;
    double lastTick = 0.0;
    float simT = 0.0f;                              // seconds of animation (stands still when motion is off)
    juce::Point<float> mousePos, dragMouse;
    float hoverAmt = 0.0f;
    mutable atview::Sprites sprites;
    std::vector<atview::Wave> waves;
    std::vector<atview::Ripple> ripples;
    std::array<atview::Step, 40> steps {};
    int stepCount = 0, stepHead = 0, stepSide = 0;
    juce::Point<float> lastStep, lisPrev, lisVel;   // (world metres, metres per second)
    bool haveLis = false;
    atview::Appear appRoom[kRoomsN], appDoor[kDoorsN], appObj[kObjsN], appSrc[kSrcN], appLis;
    float emitAcc[kSrcN] = {}, lvl[kSrcN] = {}, peak[kSrcN] = {}, peakAge[kSrcN] = {}, smoothDb[kSrcN] = {};
    float openS[kDoorsN] = {}, roomS[kRoomsN] = {}, moteT[kRoomsN] = {}, doorAct[kDoorsN] = {}, outLvl = 0.0f, appearClock = 0.0f;
    bool firstWorld = true;
    double tsc = 10.0, tcx = 0.0, tcy = 0.0;        // where the view is heading (FIT and a new scene glide there)
    bool easeView = false, viewPrimed = false;
    float openT[kDoorsN] = {};
    int linkTick = 0;
    sk::anim::Embers embers { *this };
    juce::Path scratch;
    juce::Image bgImg;   // the plate (gradient, vignette, grid), redrawn only when the view, the size or the skin changes
    struct BgKey { double sc = -1, cx = 0, cy = 0, snap = -1; int w = 0, h = 0; juce::uint32 skin = 0; float scale = 0; bool operator== (const BgKey& o) const { return sc == o.sc && cx == o.cx && cy == o.cy && snap == o.snap && w == o.w && h == o.h && skin == o.skin && scale == o.scale; } } bgKey;
    juce::Font fSmall, fTiny, fCaps;
    juce::uint32 fontKey = 0;
    juce::String srcName[8], roomName[4], doorName[6], dims[4];
    double dimsKey[4][3] = {};
};

//==============================================================================
class AtlasEditor : public juce::Component, private juce::Timer, private grimoire::Listener
{
public:
    static constexpr int designW = 900, designH = 820;
    explicit AtlasEditor (AtlasProcessor& p);
    ~AtlasEditor() override { stopTimer(); }
    void paint (juce::Graphics& g) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& k) override { return undo.key (k); }

private:
    void timerCallback() override;
    void styleChanged() override;
    // a panel: its caption, and its controls placed in two columns
    struct Panel { juce::String name; juce::Rectangle<int> r; };
    AtMini& mini (int param, const juce::String& label);
    AtToggle& toggle (int param, const juce::String& label);
    AtChoice& choice (int param, const juce::String& label);
    void place (const Panel& p, std::initializer_list<juce::Component*> items);

    brand::Hook brandHook { *this };
    grimoire::StyleSwitch styleSwitch;   // Dark | Light, like the standalones
    grimoire::ScopedListener styleListener { *this };
    AtlasProcessor& typed;
    AtlasMap map;
    AtUndo undo;
    AtPresets presets;
    AtButton pathButton { "PATH FROM 0" }, removeButton { "REMOVE" };
    sk::help::Button helpButton;
    AtButton licenseButton { "UNLICENSED" };   // a paid plugin: it asks for a key like the others (shown only while unlicensed)
    sk::help::TooltipWindow tooltips { this, 650 };
    std::vector<std::unique_ptr<AtMini>> minis;
    std::vector<std::unique_ptr<AtToggle>> toggles;
    std::vector<std::unique_ptr<AtChoice>> choices;
    std::vector<Panel> panels;
    std::vector<std::vector<juce::Component*>> layout;
    // the panel beside the plan: the numbers of whatever was clicked last (rebuilt when the selection changes)
    void rebuildContext();
    int ctxPanel = 2;
    std::vector<std::unique_ptr<AtMini>> ctxMinis;
    std::vector<std::unique_ptr<AtToggle>> ctxToggles;
    std::vector<std::unique_ptr<AtChoice>> ctxChoices;
    bool ctxEmpty = true;
    juce::String footerText;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AtlasEditor)
};
