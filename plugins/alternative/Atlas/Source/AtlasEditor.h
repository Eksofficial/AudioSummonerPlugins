#pragma once

// Atlas's window, in the look of Masonry and Hollow: the Grimoire style (soot, bone, engraved caps) with a golden main colour, a title bar with the
// preset bar, the scene as a big plan on top and labelled panels under it. Built from FabUI.h (the look shared with the standalones) and a few
// small golden widgets of its own; no Hand frame.

#include "AtlasProcessor.h"
#include "SkExtras.h"
#include "SkHelp.h"
#include "../../../standalones/Upmix71/Source/FabUI.h"
#include "Brand.h"
#include <functional>
#include <memory>
#include <vector>

namespace atui
{
    // Atlas's golden main colour (a worn gold) and its lighter and quieter siblings
    inline juce::Colour gold()   { return juce::Colour (0xffd9b45a); }
    inline juce::Colour goldHi() { return juce::Colour (0xffefd58c); }
    inline juce::Colour bone()   { return juce::Colour (0xffcbbf9c); }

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
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const auto acc = atui::gold();
        g.setColour (down ? acc.withAlpha (0.3f) : (over ? acc.withAlpha (0.14f) : juce::Colours::transparentBlack));
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (acc);
        g.drawRoundedRectangle (b, 4.0f, 1.0f);
        g.setColour (over ? fab::text : acc.interpolatedWith (fab::text, 0.3f));
        g.setFont (fab::sans (10.0f, true));
        g.drawFittedText (getButtonText(), b.reduced (3.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
};

// A horizontal mini slider bound to a parameter: caption and value above a thin golden track.
class AtMini : public juce::Slider
{
public:
    AtMini (sk::SkProcessorBase& p, int paramIndex, const juce::String& labelText);
    void paint (juce::Graphics& g) override;
    void sync();      // follow the parameter (host automation, presets) unless it is being dragged
    int param;
private:
    sk::SkProcessorBase& proc;
    juce::String label;
};

// An on/off switch bound to a parameter (a golden pill).
class AtToggle : public juce::Button
{
public:
    AtToggle (sk::SkProcessorBase& p, int paramIndex, const juce::String& labelText);
    void paintButton (juce::Graphics& g, bool over, bool down) override;
    void sync();
    int param;
private:
    sk::SkProcessorBase& proc;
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
    int param;
private:
    sk::SkProcessorBase& proc;
    juce::String caption;
    int index = 0;
};

// Factory and user presets: arrows and a list (like the preset bar of the other plugins).
class AtPresets : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit AtPresets (sk::SkProcessorBase& p) : proc (p) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
private:
    void step (int d);
    sk::SkProcessorBase& proc;
};

//==============================================================================
// The scene from above (north up, x east, y south): rooms as boxes, doors on their walls, objects, a dot for each source, you with a heading, and the
// path you walk. Drag anything: a room by its body (or an edge to resize it), a door along the walls (click it to open or close it), an object, a source,
// you, a waypoint. Double-click anything for its numbers. + ROOM, + DOOR and + OBJECT add one.
class AtlasMap : public juce::Component, private juce::Timer
{
public:
    explicit AtlasMap (AtlasProcessor& p);
    ~AtlasMap() override { stopTimer(); }
    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;
    juce::String status() const;

private:
    enum Kind { kNone = 0, kListener, kSource, kWaypoint, kPortal, kPortalJamb, kPortalExit, kObstacle, kRoomBody, kRoomW, kRoomE, kRoomN, kRoomS };
    struct Hit { Kind kind = kNone; int idx = -1; };

    void timerCallback() override;
    void fit();
    juce::Point<float> toScreen (double x, double y) const { return { viewR.getCentreX() + (float) ((x - cx) * sc), viewR.getCentreY() + (float) ((y - cy) * sc) }; }
    juce::Point<double> toWorld (juce::Point<float> p) const { return { cx + (p.x - viewR.getCentreX()) / sc, cy + (p.y - viewR.getCentreY()) / sc }; }
    Hit hitTest (juce::Point<float> p) const;
    void popupFor (const Hit& h, juce::Point<int> where);
    void addRoom();
    void addDoor();
    void addObject();
    double snap (double v) const { return snapStep > 0.0 ? std::round (v / snapStep) * snapStep : v; }
    double magnet (double v, bool isX, int exclude) const;     // pulls a room edge onto another room's edge when it is within 40 cm
    void cycleSnap(); void cycleDoorW(); void cycleDoorH();
    void materialsPopup();     // the walls, floor and ceiling of every room and the material of every object, in one list

    // the look: a dark plate with a faint grid and a gold frame
    void beginClip (juce::Graphics& g);
    void endClip (juce::Graphics& g);
    void grid (juce::Graphics& g);
    static void glow (juce::Graphics& g, juce::Point<float> p, float radius, juce::Colour c, float alpha);

    // a gesture over up to two parameters (vertical, horizontal)
    void dragBegin (int a, int b);
    void dragSet (int index, float plain);
    void dragEnd();

    AtlasProcessor& typed;
    atl::Dsp::View view {};
    bool haveView = false;
    atl::geo::World world;
    AtButton roomButton { "+ ROOM" }, doorButton { "+ DOOR" }, objectButton { "+ OBJECT" }, restartButton { "PATH FROM 0" }, linkButton { "LINKED" },
             snapButton { "SNAP 1 m" }, materialsButton { "MATERIALS" }, doorWButton { "DOOR W 1.0" }, doorHButton { "H 2.1" };
    double snapStep = 1.0, newDoorW = 1.0, newDoorH = 2.1;     // the grid the plan snaps to (Alt held: free), and the size + DOOR gives a new door
    juce::Rectangle<float> viewR;
    double cx = 0, cy = 0, sc = 10.0;
    Hit hover, active;
    bool moved = false;
    float twistPhase = 0.0f;      // 0..1, the pulse of the impossible doors' markers
    int dragA = -1, dragB = -1;
    juce::Point<double> grab;     // where in the room the mouse took hold
    double grabRoom[4] = {};      // the room as it was (x, y, right, bottom) when an edge was taken
};

//==============================================================================
class AtlasEditor : public juce::Component, private juce::Timer
{
public:
    static constexpr int designW = 900, designH = 712;
    explicit AtlasEditor (AtlasProcessor& p);
    ~AtlasEditor() override { stopTimer(); }
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    // a panel: its caption, and its controls placed in two columns
    struct Panel { juce::String name; juce::Rectangle<int> r; };
    AtMini& mini (int param, const juce::String& label);
    AtToggle& toggle (int param, const juce::String& label);
    AtChoice& choice (int param, const juce::String& label);
    void place (const Panel& p, std::initializer_list<juce::Component*> items);

    brand::Hook brandHook { *this };
    AtlasProcessor& typed;
    AtlasMap map;
    AtPresets presets;
    sk::help::Button helpButton;
    sk::help::TooltipWindow tooltips { this, 650 };
    std::vector<std::unique_ptr<AtMini>> minis;
    std::vector<std::unique_ptr<AtToggle>> toggles;
    std::vector<std::unique_ptr<AtChoice>> choices;
    std::vector<Panel> panels;
    std::vector<std::vector<juce::Component*>> layout;
    juce::String footerText;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AtlasEditor)
};
