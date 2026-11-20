#pragma once

#include "AtlasProcessor.h"
#include "SkUI.h"

//==============================================================================
// The scene from above (north up, x east, y south): rooms as boxes, doors on their walls, a dot for each source, you with a heading, and the
// path you walk. Drag anything: a room by its body (or an edge to resize it), a door along the walls (click it to open or close it), a source,
// you, a waypoint. Double-click anything for its numbers. + ROOM and + DOOR add one. EXPAND (top right) blows the map up to the whole window.
// In the plate it is 860 x 212; the cards under it hold the rest (distance, rooms, doors, the path, echoes, output).
class AtlasMap : public sk::ui::MapBase
{
public:
    explicit AtlasMap (AtlasProcessor& p);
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
    enum Kind { kNone = 0, kListener, kSource, kWaypoint, kPortal, kObstacle, kRoomBody, kRoomW, kRoomE, kRoomN, kRoomS };
    struct Hit { Kind kind = kNone; int idx = -1; };

    void tick() override;
    void fit();
    juce::Point<float> toScreen (double x, double y) const { return { viewR.getCentreX() + (float) ((x - cx) * sc), viewR.getCentreY() + (float) ((y - cy) * sc) }; }
    juce::Point<double> toWorld (juce::Point<float> p) const { return { cx + (p.x - viewR.getCentreX()) / sc, cy + (p.y - viewR.getCentreY()) / sc }; }
    Hit hitTest (juce::Point<float> p) const;
    void popupFor (const Hit& h, juce::Point<int> where);
    void addRoom();
    void addDoor();
    void addObject();
    double snap (double v) const { return std::round (v * 2.0) / 2.0; }

    AtlasProcessor& typed;
    atl::Dsp::View view {};
    bool haveView = false;
    atl::geo::World world;
    sk::ui::TextButton roomButton { "+ ROOM" }, doorButton { "+ DOOR" }, objectButton { "+ OBJECT" }, restartButton { "PATH FROM 0" }, linkButton { "LINKED" };
    juce::Rectangle<float> viewR;
    double cx = 0, cy = 0, sc = 10.0;
    Hit hover, active;
    bool moved = false;
    juce::Point<double> grab;     // where in the room the mouse took hold
    double grabRoom[4] = {};      // the room as it was (x, y, right, bottom) when an edge was taken
};

//==============================================================================
class AtlasEditor : public sk::ui::Editor
{
public:
    explicit AtlasEditor (AtlasProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    AtlasProcessor& typed;
    AtlasMap map;
};
