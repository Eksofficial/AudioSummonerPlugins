#include "AtlasEditor.h"
#include <cmath>

using namespace atl;

namespace
{
    juce::Colour materialColour (int m)
    {
        static const juce::Colour c[12] = { juce::Colour (0xff8d9296), juce::Colour (0xff9c6f45), juce::Colour (0xffc8bfae), juce::Colour (0xff9a4d5a), juce::Colour (0xff6fa8c4), juce::Colour (0xff7a7f82),
                                            juce::Colour (0xff6b6f78), juce::Colour (0xff5f8a5a), juce::Colour (0xff6d4f7a), juce::Colour (0xffb0b8c0), juce::Colour (0xff7b6a46), juce::Colour (0xff3f78a8) };
        return c[juce::jlimit (0, 11, m)];
    }

    // a small window of the numbers of one thing in the scene: sliders, switches and lists wired straight to the parameters
    class ParamPopup : public juce::Component
    {
    public:
        ParamPopup (AtlasProcessor& p, const juce::String& title, std::vector<std::pair<int, juce::String>> items, std::function<void()> removeFn)
            : proc (p), heading (title)
        {
            int y = 30;
            for (auto& it : items)
            {
                const auto& in = proc.info (it.first);
                auto row = std::make_unique<Row>();
                row->param = it.first;
                row->label.setText (it.second, juce::dontSendNotification);
                row->label.setColour (juce::Label::textColourId, fab::text);
                row->label.setFont (fab::sans (11.0f, false));
                row->label.setBounds (8, y, 118, 22); addAndMakeVisible (row->label);
                if (in.kind == 1)
                {
                    row->toggle.setToggleState (proc.getParam (it.first) > 0.5f, juce::dontSendNotification);
                    row->toggle.onClick = [this, i = it.first, t = &row->toggle] { proc.setParamFromUi (i, t->getToggleState() ? 1.0f : 0.0f); };
                    row->toggle.setBounds (130, y, 30, 22); addAndMakeVisible (row->toggle);
                }
                else if (in.kind == 2)
                {
                    for (int k = 0; k < in.numChoices; ++k) row->combo.addItem (in.choices[k], k + 1);
                    row->combo.setSelectedId ((int) std::lround (proc.getParam (it.first)) + 1, juce::dontSendNotification);
                    row->combo.onChange = [this, i = it.first, c = &row->combo] { proc.setParamFromUi (i, (float) (c->getSelectedId() - 1)); };
                    row->combo.setBounds (130, y, 150, 22); addAndMakeVisible (row->combo);
                }
                else
                {
                    row->slider.setSliderStyle (juce::Slider::LinearHorizontal);
                    row->slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20);
                    row->slider.setRange (in.lo, in.hi, in.step > 0.0f ? in.step : 0.0);
                    if (in.skewCentre > in.lo && in.skewCentre < in.hi) row->slider.setSkewFactorFromMidPoint (in.skewCentre);
                    row->slider.setTextValueSuffix (juce::String (" ") + in.unit);
                    row->slider.setNumDecimalPlacesToDisplay (in.decimals);
                    row->slider.setValue (proc.getParam (it.first), juce::dontSendNotification);
                    row->slider.setDoubleClickReturnValue (true, in.def);
                    row->slider.onValueChange = [this, i = it.first, s = &row->slider] { proc.setParamFromUi (i, (float) s->getValue()); };
                    row->slider.setBounds (130, y, 190, 22); addAndMakeVisible (row->slider);
                }
                rows.push_back (std::move (row)); y += 26;
            }
            if (removeFn)
            {
                remove.setButtonText ("REMOVE");
                remove.onClick = [removeFn] { removeFn(); };
                remove.setBounds (8, y + 4, 90, 24); addAndMakeVisible (remove); y += 34;
            }
            setSize (330, y + 8);
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (fab::strip);
            g.setColour (atui::gold()); g.setFont (fab::sans (12.0f, true)); g.drawText (heading, 8, 6, getWidth() - 16, 20, juce::Justification::centredLeft, false);
        }
    private:
        struct Row { int param = 0; juce::Label label; juce::Slider slider; juce::ToggleButton toggle; juce::ComboBox combo; };
        AtlasProcessor& proc;
        juce::String heading;
        std::vector<std::unique_ptr<Row>> rows;
        juce::TextButton remove;
    };

    // the colour of everything impossible: nothing else on the plan is violet
    juce::Colour impossible() { return juce::Colour (0xffb98cff); }
}

//==============================================================================
std::vector<float> AtUndo::snapshot() const
{
    std::vector<float> v ((size_t) kNumParams + 1);
    for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = proc.getParam (i);
    v.back() = proc.getParam (proc.headphonesParam());
    return v;
}
void AtUndo::tick()
{
    auto cur = snapshot(); auto& snap = proc.undoSnap;
    if (snap.size() != cur.size()) snap = cur;
    if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) return;                                                    // mid-gesture
    if (juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0) { touchTicks = kTouch; return; }               // a list or a box is open
    if (cur != snap)
    {
        if (touchTicks > 0)
        {
            proc.undoStack.push_back (snap);
            if (proc.undoStack.size() > 100) proc.undoStack.erase (proc.undoStack.begin());
            proc.redoStack.clear();
        }
        snap = cur;
    }
    if (touchTicks > 0) --touchTicks;
}
void AtUndo::step (bool back)
{
    auto& from = back ? proc.undoStack : proc.redoStack; auto& to = back ? proc.redoStack : proc.undoStack;
    if (from.empty()) return;
    const auto target = from.back(); from.pop_back();
    if (target.size() != (size_t) kNumParams + 1) return;
    to.push_back (snapshot());
    for (int i = 0; i <= kNumParams; ++i)
    {
        const int p = i < kNumParams ? i : proc.headphonesParam();
        if (target[(size_t) i] != proc.getParam (p)) proc.setParamFromUi (p, target[(size_t) i]);
    }
    proc.undoSnap = snapshot(); touchTicks = 0;
}
bool AtUndo::key (const juce::KeyPress& k)
{
    const auto m = k.getModifiers(); const int c = k.getKeyCode();
    if (! m.isCommandDown()) return false;
    if (c == 'Z' || c == 'z') { step (! m.isShiftDown()); return true; }
    if (c == 'Y' || c == 'y') { step (false); return true; }
    return false;
}

//==============================================================================
AtlasMap::AtlasMap (AtlasProcessor& p) : typed (p)
{
    startTimerHz (15);
    roomButton.setTooltip ("Adds a room (the first free one of four) in the middle of the view.");
    doorButton.setTooltip ("Adds a door on the first room's east wall. Drag it along any wall, click it to open or close it, drag an end to make it wider; its numbers are in the panel on the right.");
    roomButton.onClick = [this] { addRoom(); };
    doorButton.onClick = [this] { addDoor(); };
    linkButton.setTooltip ("Linked: Room 1, Source 1 and you follow the room in Masonry and Hollow (change one, the others follow), and they follow you. Click for the menu: link or unlink this Atlas, pick another of the eight linked rooms, or keep its own positions.");
    linkButton.onClick = [this]
    {
        if (auto* l = typed.roomLink())
        {
            auto m = l->menu();
            m.setLookAndFeel (&fab::lnf());
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&linkButton),
                                     [safe = juce::Component::SafePointer<AtlasMap> (this)] (int r)
                                     {
                                         if (safe == nullptr || r <= 0) return;
                                         if (auto* side = safe->typed.roomLink()) side->pick (r);
                                     });
        }
    };
    objectButton.setTooltip ("Adds an object (a pillar, a car, a block) in the middle of the view. It fills the whole height of the space, like a pillar: sound that has to pass it is stopped by its material and bends round its corners. Drag it; its size and material are in the panel on the right.");
    objectButton.onClick = [this] { addObject(); };
    snapButton.setTooltip ("The grid everything snaps to: off, 0.25, 0.5, 1, 2 or 5 m. Hold Alt while dragging to move freely. Room edges also pull onto other rooms' edges.");
    snapButton.onClick = [this] { cycleSnap(); };
    fitButton.setTooltip ("Zooms the plan to show the whole scene. The plan never zooms by itself: the wheel zooms (over a door it sets how open it is), dragging the empty plan moves it.");
    fitButton.onClick = [this] { needFit = true; repaint(); };
    materialsButton.setTooltip ("The walls, floor and ceiling of every room and the material of every object, in one list. (Click a room or an object for the same plus its numbers, in the panel on the right.)");
    materialsButton.onClick = [this] { materialsPopup(); };
    addAndMakeVisible (materialsButton);
    addAndMakeVisible (snapButton); addAndMakeVisible (fitButton);
    addAndMakeVisible (roomButton); addAndMakeVisible (doorButton); addAndMakeVisible (objectButton); addAndMakeVisible (linkButton);
    undoButton.setTooltip ("Takes back the last thing you did in this window (Ctrl/Cmd + Z), a scene you loaded included.");
    redoButton.setTooltip ("Does it again (Ctrl/Cmd + Shift + Z).");
    addAndMakeVisible (undoButton); addAndMakeVisible (redoButton);
}

// ---- aimed sources (1.18.0) ----
double AtlasMap::aimOf (int s) const
{
    if (typed.getParam (pAim (s, afTrack)) > 0.5f)
    {
        const double lx = haveView ? view.lisX : typed.getParam (pLisX), ly = haveView ? view.lisY : typed.getParam (pLisY);
        const double dx = lx - typed.getParam (pSource (s, sfX)), dy = ly - typed.getParam (pSource (s, sfY));
        return std::hypot (dx, dy) > 0.05 ? std::atan2 (dx, -dy) : 0.0;
    }
    return juce::degreesToRadians ((double) typed.getParam (pAim (s, afAim)));
}
juce::Point<float> AtlasMap::aimHandle (int s) const
{
    const double a = aimOf (s);
    return toScreen (typed.getParam (pSource (s, sfX)), typed.getParam (pSource (s, sfY))) + juce::Point<float> ((float) std::sin (a) * kAimR, (float) -std::cos (a) * kAimR);
}
bool AtlasMap::aimShown (int s) const
{
    if (typed.getParam (pSource (s, sfOn)) < 0.5f) return false;
    return typed.getParam (pAim (s, afFocus)) > 0.0f || (sel.kind == kSource && sel.idx == s);
}

void AtlasMap::resized()
{
    constexpr int c = sk::metrics::kControlH, y = 8;   // 32 px buttons (docs/design-system)
    roomButton.setBounds (16, y, 80, c); doorButton.setBounds (104, y, 80, c); objectButton.setBounds (192, y, 96, c); linkButton.setBounds (296, y, 110, c);
    snapButton.setBounds (414, y, 96, c); fitButton.setBounds (518, y, 56, c); materialsButton.setBounds (582, y, 108, c);
    undoButton.setBounds (706, y, 72, c); redoButton.setBounds (786, y, 72, c);
}

void AtlasMap::timerCallback()
{
    haveView = typed.copyView (view) || haveView;
    twistPhase = std::fmod (twistPhase + 0.07f, 1.0f);
    repaint();
    if (auto* l = typed.roomLink()) { const juce::String t = l->label(); if (linkButton.getButtonText() != t) linkButton.setButtonText (t); }
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = typed.getParam (i);
    world.read (v); worldRead = true;
    if (fitPending) { needFit = true; fitPending = false; }   // (after the world was read: a new scene frames itself once)
    // what was selected may have been removed (or a scene loaded): then nothing is selected
    if (sel.kind != kNone)
    {
        bool ok = true;
        switch (sel.kind)
        {
            case kRoomBody: case kRoomW: case kRoomE: case kRoomN: case kRoomS: ok = world.room[sel.idx].on; break;
            case kPortal: case kPortalJamb: case kPortalExit: ok = world.portal[sel.idx].on; break;
            case kSource: ok = typed.getParam (pSource (sel.idx, sfOn)) > 0.5f; break;
            case kObstacle: ok = world.obstacle[sel.idx].on; break;
            case kWaypoint: ok = sel.idx < juce::jlimit (2, kWay, (int) std::lround (typed.getParam (pPathCount))); break;
            default: break;
        }
        if (! ok) select ({});
    }
}

// The plan's frame. The zoom is the user's: it only changes when they ask (the wheel, FIT), when a scene is loaded, and the first time it is shown.
void AtlasMap::updateView()
{
    viewR = getLocalBounds().toFloat().reduced (10.0f).withTrimmedTop (38.0f);   // (below the 32 px toolbar)
    if (needFit && worldRead) { fitToScene(); needFit = false; }
}

void AtlasMap::fitToScene()
{
    double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
    auto add = [&] (double x, double y) { x0 = std::min (x0, x); x1 = std::max (x1, x); y0 = std::min (y0, y); y1 = std::max (y1, y); };
    for (int r = 0; r < kRooms; ++r) if (world.room[r].on) { add (world.room[r].x, world.room[r].y); add (world.room[r].x1(), world.room[r].y1()); }
    for (int o = 0; o < kObstacles; ++o) if (world.obstacle[o].on) { add (world.obstacle[o].x, world.obstacle[o].y); add (world.obstacle[o].x1(), world.obstacle[o].y1()); }
    for (int s = 0; s < kSources; ++s) if (typed.getParam (pSource (s, sfOn)) > 0.5f) add (typed.getParam (pSource (s, sfX)), typed.getParam (pSource (s, sfY)));
    add (typed.getParam (pLisX), typed.getParam (pLisY));
    if (typed.getParam (pPathOn) > 0.5f) for (int w = 0; w < juce::jlimit (2, kWay, (int) std::lround (typed.getParam (pPathCount))); ++w) add (typed.getParam (pWay (w, 0)), typed.getParam (pWay (w, 1)));
    if (x1 < x0) { x0 = -10; x1 = 10; y0 = -6; y1 = 6; }
    x0 -= 2; x1 += 2; y0 -= 2; y1 += 2;   // (2026-12-14: was 3 and a 20 x 10 minimum; one small room filled 40 % of the plan)
    if (x1 - x0 < 14) { const double m = 0.5 * (x0 + x1); x0 = m - 7; x1 = m + 7; }
    if (y1 - y0 < 8) { const double m = 0.5 * (y0 + y1); y0 = m - 4; y1 = m + 4; }
    sc = std::min ((double) viewR.getWidth() / (x1 - x0), (double) viewR.getHeight() / (y1 - y0));
    cx = 0.5 * (x0 + x1); cy = 0.5 * (y0 + y1);
}

AtlasMap::Hit AtlasMap::hitTest (juce::Point<float> p) const
{
    auto nearTo = [&] (double x, double y, float r) { return toScreen (x, y).getDistanceFrom (p) <= r; };
    if (sel.kind == kSource && aimShown (sel.idx) && aimHandle (sel.idx).getDistanceFrom (p) <= 7.0f) return { kSourceAim, sel.idx };   // the selected source's arrow comes first
    if (typed.getParam (pPathOn) > 0.5f)
    {
        const int n = juce::jlimit (2, kWay, (int) std::lround (typed.getParam (pPathCount)));
        for (int w = 0; w < n; ++w) if (nearTo (typed.getParam (pWay (w, 0)), typed.getParam (pWay (w, 1)), 8.0f)) return { kWaypoint, w };
    }
    if (nearTo (view.lisX, view.lisY, 11.0f) || nearTo (typed.getParam (pLisX), typed.getParam (pLisY), 11.0f)) return { kListener, 0 };
    for (int s = 0; s < kSources; ++s)
        if (typed.getParam (pSource (s, sfOn)) > 0.5f && nearTo (typed.getParam (pSource (s, sfX)), typed.getParam (pSource (s, sfY)), 10.0f)) return { kSource, s };
    for (int s = 0; s < kSources; ++s) if (aimShown (s) && aimHandle (s).getDistanceFrom (p) <= 7.0f) return { kSourceAim, s };
    for (int q = 0; q < kPortals; ++q)
    {
        const auto& P = world.portal[q]; if (! P.on) continue;
        if (P.warp && nearTo (P.exitPt.x, P.exitPt.y, 9.0f)) return { kPortalExit, q };
        if (nearTo (P.x, P.y, 7.0f)) return { kPortal, q };
        if (nearTo (P.e0.x, P.e0.y, 6.0f) || nearTo (P.e1.x, P.e1.y, 6.0f)) return { kPortalJamb, q };
    }
    for (int o = 0; o < kObstacles; ++o)
    {
        const auto& O = world.obstacle[o]; if (! O.on) continue;
        if (juce::Rectangle<float> (toScreen (O.x, O.y), toScreen (O.x1(), O.y1())).expanded (3.0f).contains (p)) return { kObstacle, o };
    }
    for (int r = kRooms - 1; r >= 0; --r)
    {
        const auto& R = world.room[r]; if (! R.on) continue;
        const auto a = toScreen (R.x, R.y), b = toScreen (R.x1(), R.y1());
        const juce::Rectangle<float> box (a, b);
        if (! box.expanded (6.0f).contains (p)) continue;
        if (std::abs (p.x - a.x) < 6.0f) return { kRoomW, r };
        if (std::abs (p.x - b.x) < 6.0f) return { kRoomE, r };
        if (std::abs (p.y - a.y) < 6.0f) return { kRoomN, r };
        if (std::abs (p.y - b.y) < 6.0f) return { kRoomS, r };
        if (box.contains (p)) return { kRoomBody, r };
    }
    return {};
}

juce::String AtlasMap::status() const
{
    switch (hover.kind)
    {
        case kListener: return "You: drag to move (when the path is off); the numbers are in the panel on the right";
        case kSource: return juce::String ("Source ") + juce::String (hover.idx + 1) + " (" + kSourceNames[hover.idx] + "): drag to place it, right-click to remove it";
        case kSourceAim: return juce::String ("Source ") + juce::String (hover.idx + 1) + ": drag the arrow to aim it, double-click to aim it at you, right-click to send its sound everywhere";
        case kWaypoint: return juce::String ("Waypoint ") + juce::String (hover.idx + 1) + ": drag to move, right-click to remove it";
        case kObstacle: return juce::String ("Object ") + juce::String (hover.idx + 1) + ": drag to move it, right-click to remove it";
        case kPortal: return juce::String ("Door ") + juce::String (hover.idx + 1) + ": click to open or close it, drag it along a wall, wheel for how open, right-click to remove it";
        case kPortalJamb: return juce::String ("Door ") + juce::String (hover.idx + 1) + ": drag this end to make the door wider or narrower";
        case kPortalExit: return juce::String ("IMPOSSIBLE DOOR ") + juce::String (hover.idx + 1) + ": this is where its sound comes out, in Room " + juce::String (world.portal[hover.idx].b + 1) + ". Drag to move it";
        case kRoomBody: return juce::String ("Room ") + juce::String (hover.idx + 1) + ": drag to move it, drag an edge to resize it, right-click to remove it";
        case kRoomW: case kRoomE: case kRoomN: case kRoomS: return "Drag the edge to resize the room";
        default: return {};
    }
}

//------------------------------------------------------------------------------
void AtlasMap::paint (juce::Graphics& g)
{
    beginClip (g);
    updateView();
    grid (g);

    // scale bar and compass
    {
        const double barM = sc * 10.0 > 70.0 ? 10.0 : (sc * 50.0 < 400.0 ? 50.0 : 100.0);
        const float x = viewR.getX() + 6.0f, y = viewR.getBottom() - 8.0f;
        g.setColour (fab::dim); g.drawLine (x, y, x + (float) (barM * sc), y, 1.5f); g.setFont (fab::sans (9.0f, true));
        g.drawText (juce::String ((int) barM) + " m", juce::Rectangle<float> (x + (float) (barM * sc) + 4.0f, y - 7.0f, 40.0f, 12.0f), juce::Justification::centredLeft, false);
        g.drawText ("N", juce::Rectangle<float> (viewR.getRight() - 24.0f, viewR.getY() + 2.0f, 14.0f, 12.0f), juce::Justification::centred, false);
    }

    // rooms
    for (int r = 0; r < kRooms; ++r)
    {
        const auto& R = world.room[r]; if (! R.on) continue;
        const juce::Rectangle<float> box (toScreen (R.x, R.y), toScreen (R.x1(), R.y1()));
        const float act = haveView ? juce::jlimit (0.0f, 1.0f, view.roomWeight[r]) : 0.0f;
        g.setColour (materialColour (R.floor).withAlpha (0.14f + 0.12f * act)); g.fillRect (box);
        if (act > 0.02f) glow (g, box.getCentre(), (float) (0.5 * std::hypot ((double) box.getWidth(), (double) box.getHeight())), atui::gold(), 0.18f * act);
        g.setColour (materialColour (R.wall).withAlpha (0.95f)); g.drawRect (box, 3.0f);
        g.setColour (fab::text.withAlpha (0.85f)); g.setFont (fab::sans (10.0f, true));
        g.drawText (juce::String ("ROOM ") + juce::String (r + 1), box.withHeight (14.0f).translated (6.0f, 3.0f), juce::Justification::centredLeft, false);
        g.setColour (fab::dim); g.setFont (fab::sans (9.0f, false));
        g.drawText (juce::String (R.w, 1) + " x " + juce::String (R.d, 1) + " x " + juce::String (R.h, 1) + " m", box.withTrimmedTop (box.getHeight() - 14.0f).translated (6.0f, 0.0f), juce::Justification::centredLeft, false);
    }
    // doors
    for (int q = 0; q < kPortals; ++q)
    {
        const auto& P = world.portal[q]; if (! P.on) continue;
        const auto c = toScreen (P.x, P.y);
        // along the wall it stands on: horizontal walls (north, south) run east-west
        bool horizontal = true;
        for (int r = 0; r < kRooms; ++r) if (world.room[r].on && (std::abs (P.x - world.room[r].x) < 0.45 || std::abs (P.x - world.room[r].x1()) < 0.45) && P.y > world.room[r].y + 0.3 && P.y < world.room[r].y1() - 0.3) horizontal = false;
        const float half = (float) (0.5 * P.width * sc);
        const auto col = P.warp ? impossible().interpolatedWith (juce::Colour (0xff3a2d55), (float) (1.0 - P.open))
                                : atui::gold().interpolatedWith (juce::Colour (0xffe06a5a), (float) (1.0 - P.open));
        g.setColour (fab::bg); g.drawLine (horizontal ? c.x - half : c.x, horizontal ? c.y : c.y - half, horizontal ? c.x + half : c.x, horizontal ? c.y : c.y + half, 6.0f);
        g.setColour (col); g.drawLine (horizontal ? c.x - half : c.x, horizontal ? c.y : c.y - half, horizontal ? c.x + half : c.x, horizontal ? c.y : c.y + half, 3.0f);
        g.setFont (fab::sans (9.0f, true)); g.setColour (fab::text);
        g.drawText (juce::String (q + 1), juce::Rectangle<float> (c.x - 8.0f, c.y - 18.0f, 16.0f, 12.0f), juce::Justification::centred, false);
    }
    // impossible doors: the door is violet and ringed, a dashed violet way runs from it to its exit in the other room, which is
    // outlined in violet and says which door opens into it. A pill at the foot of the plan counts them, so it is never missed.
    {
        const float pulse = 0.5f + 0.5f * std::sin (twistPhase * juce::MathConstants<float>::twoPi);
        juce::String list; int nWarp = 0;
        for (int q = 0; q < kPortals; ++q)
        {
            const auto& P = world.portal[q]; if (! P.on || ! P.warp) continue;
            ++nWarp; list += (list.isEmpty() ? "" : ", ") + juce::String (q + 1);
            const auto a = toScreen (P.x, P.y), b = toScreen (P.exitPt.x, P.exitPt.y);
            const auto& T = world.room[P.b];
            const juce::Rectangle<float> box (toScreen (T.x, T.y), toScreen (T.x1(), T.y1()));
            g.setColour (impossible().withAlpha (0.07f + 0.05f * pulse)); g.fillRect (box);
            { juce::Path rp; rp.addRectangle (box.reduced (2.0f)); const float dd[2] = { 6.0f, 4.0f }; juce::Path dp; juce::PathStrokeType (2.0f).createDashedStroke (dp, rp, dd, 2); g.setColour (impossible().withAlpha (0.9f)); g.fillPath (dp); }
            g.setFont (fab::sans (9.0f, true)); g.setColour (impossible());
            g.drawText (juce::String ("DOOR ") + juce::String (q + 1) + " OPENS HERE", box.withTrimmedTop (16.0f).withHeight (13.0f).translated (6.0f, 0.0f), juce::Justification::centredLeft, false);
            // the way: a curve that bulges to one side, so it cannot be mistaken for a wall or a path
            const juce::Point<float> mid { 0.5f * (a.x + b.x) + 0.18f * (b.y - a.y), 0.5f * (a.y + b.y) - 0.18f * (b.x - a.x) };
            juce::Path way; way.startNewSubPath (a); way.quadraticTo (mid, b);
            const float dd[2] = { 7.0f, 5.0f }; juce::Path dashed; juce::PathStrokeType (2.2f).createDashedStroke (dashed, way, dd, 2);
            g.setColour (fab::bg); g.strokePath (way, juce::PathStrokeType (4.5f)); g.setColour (impossible()); g.fillPath (dashed);
            // the ring on the door
            g.setColour (impossible().withAlpha (0.35f + 0.4f * pulse)); g.drawEllipse (a.x - 10.0f - 3.0f * pulse, a.y - 10.0f - 3.0f * pulse, 20.0f + 6.0f * pulse, 20.0f + 6.0f * pulse, 2.0f);
            // the exit: a filled ring with the door's number, pulsing
            glow (g, b, 14.0f + 6.0f * pulse, impossible(), 0.35f);
            g.setColour (fab::bg); g.fillEllipse (b.x - 9.0f, b.y - 9.0f, 18.0f, 18.0f);
            g.setColour (impossible()); g.drawEllipse (b.x - 9.0f, b.y - 9.0f, 18.0f, 18.0f, 2.4f);
            g.setFont (fab::sans (10.0f, true)); g.drawText (juce::String (q + 1), juce::Rectangle<float> (b.x - 8.0f, b.y - 7.0f, 16.0f, 14.0f), juce::Justification::centred, false);
        }
        if (nWarp > 0)
        {
            const juce::Rectangle<float> pill (viewR.getCentreX() - 105.0f, viewR.getBottom() - 25.0f, 210.0f, 18.0f);
            g.setColour (impossible().withAlpha (0.92f)); g.fillRoundedRectangle (pill, 9.0f);
            g.setColour (juce::Colour (0xff1a1230)); g.setFont (fab::sans (10.0f, true));
            g.drawText (juce::String ("IMPOSSIBLE DOORS ON: ") + list, pill, juce::Justification::centred, false);
        }
    }
    // objects
    for (int o = 0; o < kObstacles; ++o)
    {
        const auto& O = world.obstacle[o]; if (! O.on) continue;
        const juce::Rectangle<float> box (toScreen (O.x, O.y), toScreen (O.x1(), O.y1()));
        g.setColour (materialColour (O.mat).withAlpha (0.55f)); g.fillRect (box);
        g.setColour (materialColour (O.mat)); g.drawRect (box, 1.5f);
        g.setColour (fab::text.withAlpha (0.8f)); g.setFont (fab::sans (8.0f, true));
        g.drawText (juce::String (o + 1), box, juce::Justification::centred, false);
    }
    // the path
    if (typed.getParam (pPathOn) > 0.5f)
    {
        const int n = juce::jlimit (2, kWay, (int) std::lround (typed.getParam (pPathCount)));
        juce::Path pth;
        for (int w = 0; w < n; ++w) { const auto p = toScreen (typed.getParam (pWay (w, 0)), typed.getParam (pWay (w, 1))); if (w == 0) pth.startNewSubPath (p); else pth.lineTo (p); }
        const float dash[2] = { 5.0f, 4.0f }; juce::Path d; juce::PathStrokeType (1.4f).createDashedStroke (d, pth, dash, 2);
        g.setColour (atui::bone().withAlpha (0.8f)); g.fillPath (d);
        for (int w = 0; w < n; ++w)
        {
            const auto p = toScreen (typed.getParam (pWay (w, 0)), typed.getParam (pWay (w, 1)));
            g.setColour (fab::bg); g.fillEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f); g.setColour (atui::bone()); g.drawEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f, 1.5f);
            g.setFont (fab::sans (9.0f, true)); g.drawText (juce::String (typed.getParam (pWay (w, 2)), 1) + " s", juce::Rectangle<float> (p.x + 6.0f, p.y - 6.0f, 46.0f, 12.0f), juce::Justification::centredLeft, false);
        }
    }
    // the sources
    for (int s = 0; s < kSources; ++s)
    {
        if (typed.getParam (pSource (s, sfOn)) < 0.5f) continue;
        const auto p = toScreen (typed.getParam (pSource (s, sfX)), typed.getParam (pSource (s, sfY)));
        const float lvl = haveView ? juce::jlimit (0.0f, 1.0f, (view.src[s].meterDb + 60.0f) / 60.0f) : 0.0f;
        const bool live = haveView && view.src[s].active;
        if (live) glow (g, p, 10.0f + 22.0f * lvl, atui::gold(), 0.15f + 0.5f * lvl);
        if (aimShown (s))   // the beam (narrower and brighter the more focused) and the arrow to drag
        {
            const float f = typed.getParam (pAim (s, afFocus)) * 0.01f, a = (float) aimOf (s);
            if (f > 0.0f)
            {
                const float half = juce::degreesToRadians (120.0f - 90.0f * f), len = kAimR + 30.0f; const auto c = atui::goldHi();
                juce::Path wedge; wedge.addPieSegment (p.x - len, p.y - len, 2.0f * len, 2.0f * len, a - half, a + half, 0.0f);
                g.setGradientFill (juce::ColourGradient (c.withAlpha (0.3f + 0.25f * f), p.x, p.y, c.withAlpha (0.03f), p.x + len, p.y, true)); g.fillPath (wedge);
            }
            const auto h = aimHandle (s); const auto col = f > 0.0f ? atui::goldHi() : fab::dim;
            g.setColour (col.withAlpha (0.85f)); g.drawLine (juce::Line<float> (p, h).withShortenedStart (8.0f).withShortenedEnd (4.0f), 1.6f);
            juce::Path head; head.addTriangle (0.0f, -6.0f, 5.0f, 4.0f, -5.0f, 4.0f); head.applyTransform (juce::AffineTransform::rotation (a).translated (h.x, h.y));
            g.setColour (col); g.fillPath (head); g.setColour (fab::bg); g.strokePath (head, juce::PathStrokeType (1.0f));
        }
        g.setColour (live ? atui::gold() : fab::dim); g.fillEllipse (p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f);
        g.setColour (fab::bg); g.setFont (fab::sans (8.0f, true)); g.drawText (kSourceNames[s], juce::Rectangle<float> (p.x - 8.0f, p.y - 6.0f, 16.0f, 12.0f), juce::Justification::centred, false);
        if (haveView && live && view.src[s].through) { g.setColour (juce::Colour (0xffe06a5a)); g.drawEllipse (p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f, 1.2f); }
    }
    // you
    {
        const double lx = haveView ? view.lisX : typed.getParam (pLisX), ly = haveView ? view.lisY : typed.getParam (pLisY);
        const float hd = haveView ? view.heading : 0.0f;
        const auto p = toScreen (lx, ly);
        juce::Path tri; tri.addTriangle (0.0f, -11.0f, 7.0f, 7.0f, -7.0f, 7.0f);
        tri.applyTransform (juce::AffineTransform::rotation (hd).translated (p.x, p.y));
        g.setColour (fab::text); g.fillPath (tri);
        g.setColour (fab::bg); g.strokePath (tri, juce::PathStrokeType (1.2f));
        if (haveView && view.walking) { g.setColour (fab::dim); g.setFont (fab::sans (9.0f, false)); g.drawText (juce::String (view.speed, 1) + " m/s", juce::Rectangle<float> (p.x + 10.0f, p.y + 4.0f, 60.0f, 12.0f), juce::Justification::centredLeft, false); }
    }
    // what is selected: a gold ring (its numbers are in the panel on the right)
    {
        juce::Rectangle<float> r; bool circle = false;
        switch (sel.kind)
        {
            case kRoomBody: case kRoomW: case kRoomE: case kRoomN: case kRoomS: { const auto& R = world.room[sel.idx]; r = juce::Rectangle<float> (toScreen (R.x, R.y), toScreen (R.x1(), R.y1())).expanded (4.0f); break; }
            case kObstacle: { const auto& O = world.obstacle[sel.idx]; r = juce::Rectangle<float> (toScreen (O.x, O.y), toScreen (O.x1(), O.y1())).expanded (4.0f); break; }
            case kPortal: case kPortalJamb: { const auto c = toScreen (world.portal[sel.idx].x, world.portal[sel.idx].y); r = juce::Rectangle<float> (c.x - 13.0f, c.y - 13.0f, 26.0f, 26.0f); circle = true; break; }
            case kPortalExit: { const auto c = toScreen (world.portal[sel.idx].exitPt.x, world.portal[sel.idx].exitPt.y); r = juce::Rectangle<float> (c.x - 15.0f, c.y - 15.0f, 30.0f, 30.0f); circle = true; break; }
            case kSource: { const auto c = toScreen (typed.getParam (pSource (sel.idx, sfX)), typed.getParam (pSource (sel.idx, sfY))); r = juce::Rectangle<float> (c.x - 12.0f, c.y - 12.0f, 24.0f, 24.0f); circle = true; break; }
            case kWaypoint: { const auto c = toScreen (typed.getParam (pWay (sel.idx, 0)), typed.getParam (pWay (sel.idx, 1))); r = juce::Rectangle<float> (c.x - 11.0f, c.y - 11.0f, 22.0f, 22.0f); circle = true; break; }
            case kListener: { const auto c = toScreen (haveView ? view.lisX : typed.getParam (pLisX), haveView ? view.lisY : typed.getParam (pLisY)); r = juce::Rectangle<float> (c.x - 14.0f, c.y - 14.0f, 28.0f, 28.0f); circle = true; break; }
            default: break;
        }
        if (! r.isEmpty())
        {
            g.setColour (atui::goldHi().withAlpha (0.9f));
            if (circle) g.drawEllipse (r, 1.6f);
            else { const float dd[2] = { 6.0f, 3.0f }; juce::Path rp; rp.addRectangle (r); juce::Path dp; juce::PathStrokeType (1.6f).createDashedStroke (dp, rp, dd, 2); g.fillPath (dp); }
        }
    }
    g.setColour (fab::dim); g.setFont (fab::sans (10.0f, false));
    g.drawText (status(), juce::Rectangle<float> (viewR.getX() + 6.0f, viewR.getY() + 1.0f, viewR.getWidth() - 40.0f, 14.0f), juce::Justification::centredLeft, true);   // (1.18.0: under the toolbar; the buttons covered it)
    endClip (g);
}

//------------------------------------------------------------------------------
void AtlasMap::mouseMove (const juce::MouseEvent& e)
{
    updateView(); hover = hitTest (e.position);
    setMouseCursor (hover.kind == kNone ? juce::MouseCursor::NormalCursor : (hover.kind == kRoomW || hover.kind == kRoomE || (hover.kind == kPortalJamb && world.portal[hover.idx].horizontal) ? juce::MouseCursor::LeftRightResizeCursor
                    : (hover.kind == kRoomN || hover.kind == kRoomS || hover.kind == kPortalJamb ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::DraggingHandCursor)));
}

void AtlasMap::mouseDown (const juce::MouseEvent& e)
{
    updateView(); active = hitTest (e.position); moved = false; panning = false;
    if (e.mods.isPopupMenu()) { removeHit (active); active = {}; return; }   // right-click removes what is under it
    if (active.kind == kNone)
    {   // the empty plan: a click selects nothing, a drag moves the view
        select ({}); panning = true; panFrom = e.position; panC0 = { cx, cy }; return;
    }
    select (active);
    const auto w = toWorld (e.position);
    switch (active.kind)
    {
        case kListener: dragBegin (pLisY, pLisX); break;
        case kSource: dragBegin (pSource (active.idx, sfY), pSource (active.idx, sfX)); break;
        case kSourceAim: dragBegin (pAim (active.idx, afAim), pAim (active.idx, afFocus)); break;
        case kWaypoint: dragBegin (pWay (active.idx, 1), pWay (active.idx, 0)); break;
        case kPortal: dragBegin (pPortal (active.idx, qfY), pPortal (active.idx, qfX)); break;
        case kPortalJamb: dragBegin (pPortal (active.idx, qfWidth), -1); break;
        case kPortalExit: dragBegin (pTwist (active.idx, twY), pTwist (active.idx, twX)); break;
        case kObstacle: dragBegin (pObstacle (active.idx, ofY), pObstacle (active.idx, ofX)); grab = { w.x - world.obstacle[active.idx].x, w.y - world.obstacle[active.idx].y }; break;
        case kRoomBody: dragBegin (pRoom (active.idx, rfY), pRoom (active.idx, rfX)); grab = { w.x - world.room[active.idx].x, w.y - world.room[active.idx].y }; break;
        case kRoomW: dragBegin (pRoom (active.idx, rfX), pRoom (active.idx, rfW)); break;
        case kRoomE: dragBegin (pRoom (active.idx, rfW), -1); break;
        case kRoomN: dragBegin (pRoom (active.idx, rfY), pRoom (active.idx, rfD)); break;
        case kRoomS: dragBegin (pRoom (active.idx, rfD), -1); break;
        default: break;
    }
    if (active.kind >= kRoomW && active.kind != kObstacle) { const auto& R = world.room[active.idx]; grabRoom[0] = R.x; grabRoom[1] = R.y; grabRoom[2] = R.x1(); grabRoom[3] = R.y1(); }
    carried.clear();
    if (active.kind == kRoomBody)
    {
        const auto& R = world.room[active.idx];
        auto inside = [&] (double x, double y, double pad) { return x >= R.x - pad && x <= R.x1() + pad && y >= R.y - pad && y <= R.y1() + pad; };
        auto take = [&] (int px, int py) { carried.push_back ({ px, typed.getParam (px) }); carried.push_back ({ py, typed.getParam (py) }); };
        for (int q = 0; q < kPortals; ++q) if (world.portal[q].on && inside (world.portal[q].x, world.portal[q].y, 0.05)) take (pPortal (q, qfX), pPortal (q, qfY));
        for (int s = 0; s < kSources; ++s)
            if (typed.getParam (pSource (s, sfOn)) > 0.5f && inside (typed.getParam (pSource (s, sfX)), typed.getParam (pSource (s, sfY)), 0.0)) take (pSource (s, sfX), pSource (s, sfY));
        if (typed.getParam (pPathOn) < 0.5f && inside (typed.getParam (pLisX), typed.getParam (pLisY), 0.0)) take (pLisX, pLisY);
        for (auto& cp : carried) if (auto* p = typed.state->getParameter (typed.info (cp.first).id)) p->beginChangeGesture();
    }
}

void AtlasMap::mouseDrag (const juce::MouseEvent& e)
{
    if (panning) { cx = panC0.x - (e.position.x - panFrom.x) / sc; cy = panC0.y - (e.position.y - panFrom.y) / sc; return; }
    if (active.kind == kNone) return;
    if (e.getDistanceFromDragStart() > 3) moved = true;
    if (! moved) return;
    const auto w = toWorld (e.position);
    const bool fine = e.mods.isAltDown();
    double x = fine ? w.x : snap (w.x), y = fine ? w.y : snap (w.y);
    if (! fine && active.kind >= kRoomW) { x = magnet (x, true, active.idx); y = magnet (y, false, active.idx); }
    switch (active.kind)
    {
        case kListener: if (typed.getParam (pPathOn) < 0.5f) { dragSet (pLisX, (float) x); dragSet (pLisY, (float) y); } break;
        case kSource: dragSet (pSource (active.idx, sfX), (float) x); dragSet (pSource (active.idx, sfY), (float) y); break;
        case kSourceAim:
        {   // aiming by hand: it stops following you, and a source that sent its sound everywhere becomes a loudspeaker
            const double sx = typed.getParam (pSource (active.idx, sfX)), sy = typed.getParam (pSource (active.idx, sfY));
            if (std::hypot (w.x - sx, w.y - sy) * sc < 4.0) break;
            double deg = juce::radiansToDegrees (std::atan2 (w.x - sx, -(w.y - sy)));
            if (! fine) deg = std::round (deg / 5.0) * 5.0;
            if (typed.getParam (pAim (active.idx, afTrack)) > 0.5f) typed.setParamFromUi (pAim (active.idx, afTrack), 0.0f);
            if (typed.getParam (pAim (active.idx, afFocus)) < 0.5f) dragSet (pAim (active.idx, afFocus), 60.0f);
            dragSet (pAim (active.idx, afAim), (float) (deg <= -180.0 ? 180.0 : deg)); break;
        }
        case kWaypoint: dragSet (pWay (active.idx, 0), (float) x); dragSet (pWay (active.idx, 1), (float) y); break;
        case kPortal:
        {   // slide along the nearest wall of a room
            double bx = w.x, by = w.y, best = 1.5 / std::max (0.05, sc / 10.0);
            for (int r = 0; r < kRooms; ++r)
            {
                const auto& R = world.room[r]; if (! R.on) continue;
                const double px = std::clamp (w.x, R.x, R.x1()), py = std::clamp (w.y, R.y, R.y1());
                const double dxs[4][2] = { { R.x, py }, { R.x1(), py }, { px, R.y }, { px, R.y1() } };
                for (auto& c : dxs) { const double d = std::hypot (c[0] - w.x, c[1] - w.y); if (d < best) { best = d; bx = c[0]; by = c[1]; } }
            }
            dragSet (pPortal (active.idx, qfX), (float) snap (bx)); dragSet (pPortal (active.idx, qfY), (float) snap (by)); break;
        }
        case kPortalJamb:
        {
            const auto& P = world.portal[active.idx];
            const double half = P.horizontal ? std::abs (w.x - P.x) : std::abs (w.y - P.y);
            const double step = snapStep > 0.0 && ! fine ? snapStep : 0.05;
            dragSet (pPortal (active.idx, qfWidth), (float) std::max (0.3, std::round (2.0 * half / step) * step)); break;
        }
        case kPortalExit:
        {
            const auto& P = world.portal[active.idx]; if (P.b < 0 || P.b >= kRooms) break;
            const auto& T = world.room[P.b];
            dragSet (pTwist (active.idx, twX), (float) snap (w.x - (T.x + 0.5 * T.w))); dragSet (pTwist (active.idx, twY), (float) snap (w.y - (T.y + 0.5 * T.d))); break;
        }
        case kObstacle: dragSet (pObstacle (active.idx, ofX), (float) snap (w.x - grab.x)); dragSet (pObstacle (active.idx, ofY), (float) snap (w.y - grab.y)); break;
        case kRoomBody:
        {
            const auto& R = world.room[active.idx];
            double nx = fine ? w.x - grab.x : snap (w.x - grab.x), ny = fine ? w.y - grab.y : snap (w.y - grab.y);
            if (! fine)
            {
                const double mx0 = magnet (nx, true, active.idx), mx1 = magnet (nx + R.w, true, active.idx) - R.w;
                if (mx0 != nx) nx = mx0; else if (mx1 != nx - 0.0 && std::abs (mx1 - nx) < 0.4) nx = mx1;
                const double my0 = magnet (ny, false, active.idx), my1 = magnet (ny + R.d, false, active.idx) - R.d;
                if (my0 != ny) ny = my0; else if (std::abs (my1 - ny) < 0.4) ny = my1;
            }
            dragSet (pRoom (active.idx, rfX), (float) nx); dragSet (pRoom (active.idx, rfY), (float) ny);
            for (size_t k = 0; k + 1 < carried.size(); k += 2)   // what stands in the room or on its walls moves with it
            {
                dragSet (carried[k].first, carried[k].second + (float) (nx - grabRoom[0]));
                dragSet (carried[k + 1].first, carried[k + 1].second + (float) (ny - grabRoom[1]));
            }
            break;
        }
        case kRoomW: { const double xx = std::min (x, grabRoom[2] - 2.0); dragSet (pRoom (active.idx, rfX), (float) xx); dragSet (pRoom (active.idx, rfW), (float) (grabRoom[2] - xx)); break; }   // (2026-12-14: past the minimum width the room used to slide)
        case kRoomE: dragSet (pRoom (active.idx, rfW), (float) (x - grabRoom[0])); break;
        case kRoomN: { const double yy = std::min (y, grabRoom[3] - 2.0); dragSet (pRoom (active.idx, rfY), (float) yy); dragSet (pRoom (active.idx, rfD), (float) (grabRoom[3] - yy)); break; }
        case kRoomS: dragSet (pRoom (active.idx, rfD), (float) (y - grabRoom[1])); break;
        default: break;
    }
}

void AtlasMap::mouseUp (const juce::MouseEvent&)
{
    panning = false;
    if (active.kind != kNone) dragEnd();
    for (auto& cp : carried) if (auto* p = typed.state->getParameter (typed.info (cp.first).id)) p->endChangeGesture();
    carried.clear();
    if (active.kind == kPortal && ! moved)
        typed.setParamFromUi (pPortal (active.idx, qfOpen), typed.getParam (pPortal (active.idx, qfOpen)) > 50.0f ? 0.0f : 100.0f);
    active = {};
}

void AtlasMap::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    updateView(); const auto h = hitTest (e.position);
    if (h.kind == kPortal)
    {
        typed.setParamFromUi (pPortal (h.idx, qfOpen), juce::jlimit (0.0f, 100.0f, typed.getParam (pPortal (h.idx, qfOpen)) + w.deltaY * 100.0f));
        return;
    }
    // elsewhere the wheel zooms, about the pointer (the point under it stays under it)
    const auto before = toWorld (e.position);
    sc = juce::jlimit (0.4, 300.0, sc * std::exp ((double) w.deltaY * 1.1));
    cx = before.x - (e.position.x - viewR.getCentreX()) / sc; cy = before.y - (e.position.y - viewR.getCentreY()) / sc;
    repaint();
}

void AtlasMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    updateView(); const auto h = hitTest (e.position);
    if (h.kind == kSourceAim) typed.setParamFromUi (pAim (h.idx, afTrack), 1.0f);
    if (h.kind != kNone) select (h);   // (the numbers are in the panel on the right)
}

// what the panel on the right shows for a thing on the plan: the parameters, with the names to give them
std::vector<std::pair<int, juce::String>> AtlasMap::itemsFor (const Hit& h, juce::String& title, bool& removable)
{
    std::vector<std::pair<int, juce::String>> items; removable = true;
    switch (h.kind)
    {
        case kRoomBody: case kRoomW: case kRoomE: case kRoomN: case kRoomS:
        {
            const int r = h.idx; title = "ROOM " + juce::String (r + 1);
            items = { { pRoom (r, rfX), "West wall x" }, { pRoom (r, rfY), "North wall y" }, { pRoom (r, rfW), "Width" }, { pRoom (r, rfD), "Depth" }, { pRoom (r, rfH), "Height" },
                      { pRoom (r, rfWall), "Walls" }, { pRoom (r, rfFloor), "Floor" }, { pRoom (r, rfCeil), "Ceiling" } };
            break;
        }
        case kPortal: case kPortalJamb: case kPortalExit:
        {
            const int q = h.idx; title = "DOOR " + juce::String (q + 1);
            items = { { pPortal (q, qfOpen), "Open" }, { pPortal (q, qfWidth), "Width" }, { pPortal (q, qfHeight), "Height" }, { pPortal (q, qfX), "x" }, { pPortal (q, qfY), "y" },
                      { pTwist (q, twTo), "Leads to" }, { pTwist (q, twX), "Exit east of centre" }, { pTwist (q, twY), "Exit south of centre" } };
            break;
        }
        case kSource:
        {
            const int s = h.idx; title = juce::String ("SOURCE ") + juce::String (s + 1) + " (" + kSourceNames[s] + ")";
            items = { { pSource (s, sfLevel), "Level" }, { pSource (s, sfZ), "Height" }, { pSource (s, sfX), "x" }, { pSource (s, sfY), "y" },
                      { pAim (s, afFocus), "Focus" }, { pAim (s, afAim), "Aim" }, { pAim (s, afTrack), "Aim at you" } };
            break;
        }
        case kObstacle:
        {
            const int o = h.idx; title = "OBJECT " + juce::String (o + 1);
            items = { { pObstacle (o, ofMat), "Material" }, { pDensity (o), "Density" }, { pObstacle (o, ofW), "Width" }, { pObstacle (o, ofD), "Depth" }, { pObstacle (o, ofX), "West side x" }, { pObstacle (o, ofY), "North side y" } };
            break;
        }
        case kWaypoint:
        {
            const int w = h.idx; title = "WAYPOINT " + juce::String (w + 1);
            items = { { pWay (w, 2), "Time" }, { pWay (w, 0), "x" }, { pWay (w, 1), "y" } }; break;
        }
        case kListener:
            title = "YOU"; removable = false;
            items = { { pLisZ, "Ear height" }, { pFace, "Facing" }, { pFaceMode, "Face" }, { pLisX, "x" }, { pLisY, "y" } };
            break;
        default: title = {}; removable = false; break;
    }
    return items;
}

// right-click: take it away (a door's exit ring goes back to the door the wall says; a waypoint closes the gap in the path)
void AtlasMap::removeHit (const Hit& h)
{
    switch (h.kind)
    {
        case kRoomBody: case kRoomW: case kRoomE: case kRoomN: case kRoomS:
        {   // 2026-12-14 audit: a room is the one thing a stray right-click should not take away unasked
            const int idx = h.idx;
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon).withTitle ("Remove room")
                                              .withMessage ("Remove Room " + juce::String (idx + 1) + "? Its doors stay where they are.").withButton ("Remove").withButton ("Keep"),
                                          [safe = juce::Component::SafePointer<AtlasMap> (this), idx] (int r)
                                          { if (r == 1 && safe != nullptr) safe->typed.setParamFromUi (pRoom (idx, rfOn), 0.0f); });
            break;
        }
        case kPortal: case kPortalJamb: typed.setParamFromUi (pPortal (h.idx, qfOn), 0.0f); break;
        case kPortalExit: typed.setParamFromUi (pTwist (h.idx, twTo), 0.0f); break;
        case kSource: typed.setParamFromUi (pSource (h.idx, sfOn), 0.0f); break;
        case kSourceAim: typed.setParamFromUi (pAim (h.idx, afFocus), 0.0f); break;   // the arrow, not the source: it sends its sound everywhere again
        case kObstacle: typed.setParamFromUi (pObstacle (h.idx, ofOn), 0.0f); break;
        case kWaypoint:
        {
            const int n = juce::jlimit (2, kWay, (int) std::lround (typed.getParam (pPathCount)));
            if (n <= 2) break;
            for (int w = h.idx; w < n - 1; ++w) for (int f = 0; f < 3; ++f) typed.setParamFromUi (pWay (w, f), typed.getParam (pWay (w + 1, f)));
            typed.setParamFromUi (pPathCount, (float) (n - 1));
            break;
        }
        default: break;
    }
}

void AtlasMap::materialsPopup()
{
    std::vector<std::pair<int, juce::String>> items;
    for (int r = 0; r < kRooms; ++r)
        if (typed.getParam (pRoom (r, rfOn)) > 0.5f)
        {
            const auto n = "Room " + juce::String (r + 1);
            items.push_back ({ pRoom (r, rfWall), n + " walls" }); items.push_back ({ pRoom (r, rfFloor), n + " floor" }); items.push_back ({ pRoom (r, rfCeil), n + " ceiling" });
        }
    for (int o = 0; o < kObstacles; ++o)
        if (typed.getParam (pObstacle (o, ofOn)) > 0.5f) items.push_back ({ pObstacle (o, ofMat), "Object " + juce::String (o + 1) });
    if (items.empty()) return;   // nothing to set yet
    auto content = std::make_unique<ParamPopup> (typed, "MATERIALS", std::move (items), nullptr);
    juce::CallOutBox::launchAsynchronously (std::move (content), localAreaToGlobal (materialsButton.getBounds()), nullptr);
}

void AtlasMap::cycleSnap()
{
    static const double steps[] = { 0.0, 0.25, 0.5, 1.0, 2.0, 5.0 }; int i = 0;
    for (int k = 0; k < 6; ++k) if (std::abs (steps[k] - snapStep) < 1.0e-9) i = k;
    snapStep = steps[(i + 1) % 6];
    snapButton.setButtonText (snapStep <= 0.0 ? juce::String ("SNAP OFF") : "SNAP " + juce::String (snapStep, snapStep < 1.0 ? 2 : 0) + " m"); repaint();
}
double AtlasMap::magnet (double v, bool isX, int exclude) const
{
    double best = 0.4, out = v;
    for (int r = 0; r < kRooms; ++r)
    {
        if (r == exclude || ! world.room[r].on) continue;
        const double e[2] = { isX ? world.room[r].x : world.room[r].y, isX ? world.room[r].x1() : world.room[r].y1() };
        for (double c : e) if (std::abs (c - v) < best) { best = std::abs (c - v); out = c; }
    }
    return out;
}

void AtlasMap::addRoom()
{
    for (int r = 0; r < kRooms; ++r)
        if (typed.getParam (pRoom (r, rfOn)) < 0.5f)
        {
            updateView();
            typed.setParamFromUi (pRoom (r, rfX), (float) snap (cx - 0.5 * typed.info (pRoom (r, rfW)).def));
            typed.setParamFromUi (pRoom (r, rfY), (float) snap (cy - 0.5 * typed.info (pRoom (r, rfD)).def));
            typed.setParamFromUi (pRoom (r, rfW), typed.info (pRoom (r, rfW)).def); typed.setParamFromUi (pRoom (r, rfD), typed.info (pRoom (r, rfD)).def);
            typed.setParamFromUi (pRoom (r, rfOn), 1.0f);
            select ({ kRoomBody, r });
            return;
        }
}

void AtlasMap::addObject()
{
    for (int o = 0; o < kObstacles; ++o)
        if (typed.getParam (pObstacle (o, ofOn)) < 0.5f)
        {
            updateView();
            typed.setParamFromUi (pObstacle (o, ofX), (float) snap (cx)); typed.setParamFromUi (pObstacle (o, ofY), (float) snap (cy));
            typed.setParamFromUi (pObstacle (o, ofW), typed.info (pObstacle (o, ofW)).def); typed.setParamFromUi (pObstacle (o, ofD), typed.info (pObstacle (o, ofD)).def);
            typed.setParamFromUi (pObstacle (o, ofOn), 1.0f);
            select ({ kObstacle, o });
            return;
        }
}

void AtlasMap::addDoor()
{
    for (int q = 0; q < kPortals; ++q)
        if (typed.getParam (pPortal (q, qfOn)) < 0.5f)
        {
            double x = cx, y = cy;
            for (int r = 0; r < kRooms; ++r) if (world.room[r].on) { x = world.room[r].x1(); y = world.room[r].y + 0.5 * world.room[r].d; break; }
            typed.setParamFromUi (pPortal (q, qfX), (float) snap (x)); typed.setParamFromUi (pPortal (q, qfY), (float) snap (y));
            typed.setParamFromUi (pPortal (q, qfWidth), typed.info (pPortal (q, qfWidth)).def); typed.setParamFromUi (pPortal (q, qfHeight), typed.info (pPortal (q, qfHeight)).def);   // (a new door is the default size: change it in the panel on the right)
            typed.setParamFromUi (pPortal (q, qfOpen), 100.0f); typed.setParamFromUi (pPortal (q, qfOn), 1.0f);
            select ({ kPortal, q });
            return;
        }
}


//==============================================================================
// the plan's look and gestures (what a kit MapBase gave the old window)
void AtlasMap::beginClip (juce::Graphics& g)
{
    juce::Path clip; clip.addRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
    g.saveState(); g.reduceClipRegion (clip);
    g.setGradientFill (juce::ColourGradient (fab::displayTop, 0.0f, 0.0f, fab::displayBot, 0.0f, (float) getHeight(), false));
    g.fillAll();
}
void AtlasMap::endClip (juce::Graphics& g)
{
    g.restoreState();
    g.setColour (atui::gold().withAlpha (0.55f)); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 8.0f, 1.0f);
}
void AtlasMap::grid (juce::Graphics& g)
{
    // a line every ten metres (and fainter every five when zoomed in)
    g.setColour (fab::faint.withAlpha (0.5f));
    const auto a = toWorld (viewR.getTopLeft()), b = toWorld (viewR.getBottomRight());
    const double step = (snapStep > 0.0 && sc * snapStep >= 7.0) ? snapStep : (sc * 10.0 > 40.0 ? 5.0 : 10.0);
    for (double x = std::floor (a.x / step) * step; x <= b.x; x += step) { const float px = toScreen (x, 0).x; g.drawVerticalLine ((int) px, viewR.getY(), viewR.getBottom()); }
    for (double y = std::floor (a.y / step) * step; y <= b.y; y += step) { const float py = toScreen (0, y).y; g.drawHorizontalLine ((int) py, viewR.getX(), viewR.getRight()); }
}
void AtlasMap::glow (juce::Graphics& g, juce::Point<float> p, float radius, juce::Colour c, float alpha)
{
    if (alpha <= 0.005f) return;
    g.setGradientFill (juce::ColourGradient (c.withAlpha (juce::jlimit (0.0f, 1.0f, alpha)), p.x, p.y, c.withAlpha (0.0f), p.x + radius, p.y, true));
    g.fillEllipse (p.x - radius, p.y - radius, radius * 2.0f, radius * 2.0f);
}
void AtlasMap::dragBegin (int a, int b)
{
    dragA = a; dragB = b;
    for (int i : { a, b }) if (i >= 0) if (auto* p = typed.state->getParameter (typed.info (i).id)) p->beginChangeGesture();
}
void AtlasMap::dragSet (int index, float plain)
{
    if (index < 0) return;
    const auto& in = typed.info (index);
    if (auto* p = typed.state->getParameter (in.id)) p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (in.lo, in.hi, plain)));
}
void AtlasMap::dragEnd()
{
    for (int i : { dragA, dragB }) if (i >= 0) if (auto* p = typed.state->getParameter (typed.info (i).id)) p->endChangeGesture();
    dragA = dragB = -1;
}

//==============================================================================
// the small widgets
AtMini::AtMini (sk::SkProcessorBase& p, int paramIndex, const juce::String& labelText) : param (paramIndex), proc (p), label (labelText)
{
    const auto& in = proc.info (paramIndex);
    setSliderStyle (juce::Slider::LinearHorizontal);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setRange (in.lo, in.hi, in.step > 0.0f ? in.step : 0.0);
    if (in.skewCentre > in.lo && in.skewCentre < in.hi) setSkewFactorFromMidPoint (in.skewCentre);
    setDoubleClickReturnValue (true, in.def);
    setValue (proc.getParam (paramIndex), juce::dontSendNotification);
    onValueChange = [this] { if (std::abs ((float) getValue() - proc.getParam (param)) > 1.0e-6f) proc.setParamFromUi (param, (float) getValue()); };
    setTooltip (proc.paramHelp (paramIndex) + "\n\nRight-click to type a value, double-click to reset.");
}

void AtMini::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) { juce::Slider::mouseDown (e); return; }
    const auto& in = proc.info (param);
    auto* w = new juce::AlertWindow (label.isEmpty() ? juce::String (in.id) : label, "Type a value (" + juce::String (in.lo) + " to " + juce::String (in.hi) + ")", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("v", juce::String (proc.getParam (param), 3));
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<AtMini> (this), w] (int r)
    {
        if (r == 1 && safe != nullptr)
        {
            const auto& i2 = safe->proc.info (safe->param);
            const float v = juce::jlimit (i2.lo, i2.hi, w->getTextEditorContents ("v").getFloatValue());
            safe->proc.setParamFromUi (safe->param, v);
        }
    }), true);
}
void AtMini::sync()
{
    if (isMouseButtonDown()) return;
    const float v = proc.getParam (param);
    if (std::abs ((float) getValue() - v) > 1.0e-5f) setValue (v, juce::dontSendNotification);
}
void AtMini::paint (juce::Graphics& g)
{
    const auto& in = proc.info (param);
    const auto b = getLocalBounds().toFloat();
    const float pos = (float) valueToProportionOfLength (getValue());
    juce::String unit (in.unit), vt = juce::String (getValue(), in.decimals);
    if (unit == "Hz" && getValue() >= 1000.0) vt = juce::String (getValue() / 1000.0, 1) + " kHz"; else if (unit.isNotEmpty()) vt += " " + unit;
    const auto top = b.withHeight (16.0f).reduced (2.0f, 0.0f);
    if (reason.isNotEmpty()) vt = reason;   // a control that does not apply says why in the value slot
    g.setFont (fab::sans (10.0f, reason.isEmpty()));
    const float vw = juce::jmin (top.getWidth() * 0.55f, juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), vt) + 2.0f);
    g.setColour (reason.isEmpty() ? fab::text : fab::dim); fab::fitText (g, vt, top.withTrimmedLeft (top.getWidth() - vw), juce::Justification::centredRight, 0.75f);
    g.setColour (fab::dim); g.setFont (fab::caps (9.5f)); fab::fitText (g, label, top.withTrimmedRight (vw + 4.0f), juce::Justification::centredLeft, 0.7f);
    const float y = b.getBottom() - 7.0f, x0 = b.getX() + 5.0f, x1 = b.getRight() - 5.0f, xv = x0 + pos * (x1 - x0);
    // ten detents: the one the thumb crosses flashes and the thumb gives a small bump (SkTactile.h)
    auto& tac = sk::tactile::of (*this);
    tac.detents ((float) valueToProportionOfLength (getValue()), isMouseButtonDown());
    sk::tactile::drawDetents (g, tac, x0, x1, y, fab::dim, fab::text);
    const float lift = tac.bump * 2.2f;
    const auto acc = atui::gold();
    g.setColour (fab::track); g.fillRoundedRectangle (x0, y - 1.5f, x1 - x0, 3.0f, 1.5f);
    g.setColour (isMouseOverOrDragging() ? acc.brighter (0.25f) : acc); g.fillRoundedRectangle (x0, y - 1.5f, xv - x0, 3.0f, 1.5f);
    juce::Path d; d.addQuadrilateral (xv, y - lift - 5.0f, xv + 5.0f, y - lift, xv, y - lift + 5.0f, xv - 5.0f, y - lift); g.fillPath (d);   // a diamond thumb
}

AtToggle::AtToggle (sk::SkProcessorBase& p, int paramIndex, const juce::String& labelText) : juce::Button (labelText), param (paramIndex), proc (p)
{
    setClickingTogglesState (false);
    setToggleState (proc.getParam (paramIndex) > 0.5f, juce::dontSendNotification);
    onClick = [this] { proc.setParamFromUi (param, proc.getParam (param) > 0.5f ? 0.0f : 1.0f); sync(); };
    setTooltip (proc.paramHelp (paramIndex));
}
void AtToggle::sync() { const bool on = proc.getParam (param) > 0.5f; if (on != getToggleState()) { setToggleState (on, juce::dontSendNotification); repaint(); } }
void AtToggle::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState(); const auto acc = atui::gold();
    g.setColour (fab::pillOff); g.fillRoundedRectangle (b, 4.0f);
    if (on) { g.setColour (acc.withAlpha (down ? 0.4f : 0.25f)); g.fillRoundedRectangle (b, 4.0f); }
    else if (over) { g.setColour (acc.withAlpha (0.1f)); g.fillRoundedRectangle (b, 4.0f); }
    g.setColour (on ? acc : fab::border); g.drawRoundedRectangle (b, 4.0f, 1.0f);
    g.setColour (on && reason.isEmpty() ? fab::text : fab::dim); g.setFont (reason.isEmpty() ? fab::caps (10.0f) : fab::sans (10.0f));
    g.drawFittedText (reason.isNotEmpty() ? reason : getButtonText().toUpperCase(), b.reduced (4.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

AtChoice::AtChoice (sk::SkProcessorBase& p, int paramIndex, const juce::String& captionText) : param (paramIndex), proc (p), caption (captionText)
{
    index = juce::roundToInt (proc.getParam (paramIndex));
    setTooltip (proc.paramHelp (paramIndex));
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}
void AtChoice::paint (juce::Graphics& g)
{
    const auto& in = proc.info (param);
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (isMouseOver() ? fab::pillOff.brighter (0.08f) : fab::pillOff); g.fillRoundedRectangle (b, 4.0f);
    g.setColour (isMouseOver() ? atui::gold() : fab::border); g.drawRoundedRectangle (b, 4.0f, 1.0f);
    juce::Path tri; const float cx = b.getRight() - 10.0f, cy = b.getCentreY();
    tri.addTriangle (cx - 3.5f, cy - 2.0f, cx + 3.5f, cy - 2.0f, cx, cy + 2.8f); g.setColour (atui::gold()); g.fillPath (tri);
    g.setColour (fab::dim); g.setFont (fab::caps (9.0f));
    g.drawText (caption.toUpperCase(), b.withHeight (13.0f).translated (6.0f, 2.0f).withTrimmedRight (12.0f), juce::Justification::centredLeft, false);
    g.setColour (reason.isEmpty() ? fab::text : fab::dim); g.setFont (fab::sans (10.5f, reason.isEmpty()));
    fab::fitText (g, reason.isNotEmpty() ? reason : (in.choices != nullptr ? in.choices[juce::jlimit (0, in.numChoices - 1, index)] : ""), b.withTrimmedTop (14.0f).reduced (6.0f, 0.0f).withTrimmedRight (14.0f), juce::Justification::centredLeft, 0.7f);
}
void AtChoice::mouseDown (const juce::MouseEvent&)
{
    const auto& in = proc.info (param);
    juce::PopupMenu m;
    for (int i = 0; i < in.numChoices; ++i) m.addItem (i + 1, in.choices[i], true, i == index);
    m.setLookAndFeel (&fab::lnf());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<AtChoice> (this)] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        safe->proc.setParamFromUi (safe->param, (float) (r - 1)); safe->index = r - 1; safe->repaint();
    });
}

void AtPresets::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f); const float arrowsW = 56.0f; const auto acc = atui::gold();
    g.setColour (grimoire::on() ? fab::strip : fab::pillOff); g.fillRoundedRectangle (b, grimoire::on() ? 2.0f : b.getHeight() * 0.5f);
    g.setColour (acc); g.drawRoundedRectangle (b, grimoire::on() ? 2.0f : b.getHeight() * 0.5f, 1.0f);
    g.setColour (fab::border); g.fillRect (b.getRight() - arrowsW, b.getY() + 4.0f, 1.0f, b.getHeight() - 8.0f);
    juce::Path l, r; const float cy = b.getCentreY(), lx = b.getRight() - arrowsW * 0.72f, rx = b.getRight() - arrowsW * 0.28f;
    l.addTriangle (lx + 4.0f, cy - 5.0f, lx + 4.0f, cy + 5.0f, lx - 4.0f, cy); r.addTriangle (rx - 4.0f, cy - 5.0f, rx - 4.0f, cy + 5.0f, rx + 4.0f, cy);
    g.setColour (acc); g.fillPath (l); g.fillPath (r);
    const int idx = proc.getPresetIndex(); juce::String name = idx >= 0 && idx < proc.numPresets() ? proc.presetName (idx) : juce::String ("Custom");
    if (proc.presetIsEdited()) name << " *";
    g.setColour (fab::text); g.setFont (grimoire::on() ? grimoire::display (15.0f) : fab::sans (11.0f, true));
    g.drawFittedText (name, b.reduced (10.0f, 0.0f).withTrimmedRight (arrowsW + 4.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}
void AtPresets::step (int d)
{
    const int n = proc.numPresets(); if (n <= 0) return;
    proc.applyPreset (((proc.getPresetIndex() + d) % n + n) % n); repaint();
    if (onApplied) onApplied();
}
void AtPresets::mouseDown (const juce::MouseEvent& e)
{
    const float arrowsW = 56.0f;
    if (e.position.x > (float) getWidth() - arrowsW) { step (e.position.x > (float) getWidth() - arrowsW * 0.5f ? 1 : -1); return; }
    proc.refreshUserPresets();
    juce::PopupMenu m;
    // 2026-12-14 audit: 50 scenes in one flat list; now four groups (the scenes keep their order and numbers)
    static const std::pair<const char*, const char*> groupOf[] = {
        { "Cottage and Yard", "Homes" }, { "Two Rooms and a Door", "Homes" }, { "Bathroom", "Homes" }, { "Bedroom, Carpet", "Homes" }, { "Open-Plan Loft", "Homes" },
        { "Tavern and Kitchen", "Homes" }, { "Hallway, Flat Door Shut", "Homes" }, { "Closed Door, Next Room", "Homes" }, { "Open Door, Next Room", "Homes" },
        { "Window to the Yard", "Homes" }, { "Dry Studio (no rooms)", "Homes" }, { "Behind the Wall", "Homes" }, { "Impossible Door", "Homes" },
        { "Atlas (one hall)", "Halls" }, { "Cathedral Nave", "Halls" }, { "Warehouse", "Halls" }, { "Sports Hall", "Halls" }, { "Throne Room", "Halls" }, { "Pillared Hall", "Halls" },
        { "Concert Hall", "Halls" }, { "Antechamber and Throne", "Halls" }, { "Cloister", "Halls" }, { "Car Park", "Halls" }, { "Subway Platform", "Halls" }, { "Elevator Shaft", "Halls" },
        { "Courtyard Echoes", "Outdoors" }, { "Cave Mouth", "Outdoors" }, { "Street Corner", "Outdoors" }, { "Forest Clearing", "Outdoors" }, { "Canyon Shout", "Outdoors" },
        { "Open Field", "Outdoors" }, { "Market Square", "Outdoors" }, { "Cave System", "Outdoors" }, { "Castle Gate", "Outdoors" }, { "Mountain Pass", "Outdoors" },
        { "Rooftop", "Outdoors" }, { "City Alley", "Outdoors" }, { "Cabin in the Woods", "Outdoors" }, { "Lighthouse", "Outdoors" }, { "Greenhouse", "Outdoors" }
    };
    const char* const groups[] = { "Homes", "Halls", "Outdoors", "Buildings and vehicles" };
    juce::PopupMenu sub[4];
    for (int i = 0; i < proc.numFactoryPresets(); ++i)
    {
        int g = 3;
        for (const auto& p : groupOf) if (proc.presetName (i) == p.first) { for (int k = 0; k < 3; ++k) if (juce::String (groups[k]) == p.second) g = k; break; }
        sub[g].addItem (i + 1, proc.presetName (i), true, i == proc.getPresetIndex());
    }
    for (int k = 0; k < 4; ++k) m.addSubMenu (groups[k], sub[k]);
    if (proc.numPresets() > proc.numFactoryPresets()) m.addSeparator();
    for (int i = proc.numFactoryPresets(); i < proc.numPresets(); ++i)
        m.addItem (i + 1, proc.presetName (i), true, i == proc.getPresetIndex());
    m.setLookAndFeel (&fab::lnf());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<AtPresets> (this)] (int r)
    { if (safe != nullptr && r > 0) { safe->proc.applyPreset (r - 1); safe->repaint(); if (safe->onApplied) safe->onApplied(); } });
}

//==============================================================================
juce::AudioProcessorEditor* AtlasTraits::createEditor (sk::SkProcessorBase& p)
{
    fab::applyStyle();
    return new sk::extra::ScaledWindow (p, std::make_unique<AtlasEditor> (static_cast<AtlasProcessor&> (p)), AtlasEditor::designW, AtlasEditor::designH, p.uiScale);
}

AtlasEditor::AtlasEditor (AtlasProcessor& p) : typed (p), map (p), undo (*this, p), presets (p)
{
    fab::applyStyle();
    setSize (designW, designH);
    addAndMakeVisible (styleSwitch);
    addAndMakeVisible (map);
    presets.setTooltip ("Scenes: click for the list, the arrows step through. A scene sets the rooms, doors, sources and the walk.");
    addAndMakeVisible (presets);
    undo.ignore (&map.undoButton); undo.ignore (&map.redoButton);
    map.undoButton.onClick = [this] { undo.step (true); }; map.redoButton.onClick = [this] { undo.step (false); };
    setWantsKeyboardFocus (true);   // for Ctrl/Cmd+Z, like Masonry and Hollow
    helpButton.accent = [] { return atui::gold(); }; helpButton.ink = [] { return fab::text; }; helpButton.edge = [] { return fab::border; }; helpButton.fill = [] { return fab::bar; };
    addAndMakeVisible (helpButton);
    licenseButton.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
    licenseButton.onClick = [this]
    {
        sk::lic::showDialog (*this, "Atlas", [this] (const juce::String& k) { return typed.activateLicense (k); }, [this] { licenseButton.setVisible (false); });
    };
    typed.recheckLicense();
    addChildComponent (licenseButton);
    licenseButton.setVisible (! typed.licensed.load());

    // the panels: a control in each cell of two columns. The tall one on the right shows the numbers of whatever was clicked last on the plan.
    const int pw = 284, ph = 188, gx = sk::metrics::kInset, y1 = 366, y2 = y1 + ph + sk::metrics::kGap;   // 16 px inset, 8 px gaps
    auto P = [this] (const char* n, int x, int y, int w, int h) { panels.push_back ({ n, { x, y, w, h } }); return (int) panels.size() - 1; };
    P ("WORLD", gx, y1, pw, ph); P ("ROOMS", gx + pw + 8, y1, pw, ph); P ("SELECTED", gx + 2 * (pw + 8), y1, pw, 2 * ph + 8 - 158);
    P ("THE WALK", gx, y2, pw, ph); P ("OUTDOORS", gx + pw + 8, y2, pw, ph);
    P ("OUTPUT", gx + 2 * (pw + 8), y1 + 2 * ph + 8 - 150, pw, 150);
    layout.resize (panels.size());
    auto add = [this] (int panel, juce::Component& c) { layout[(size_t) panel].push_back (&c); addAndMakeVisible (c); };
    add (0, mini (pRolloff, "ROLLOFF")); add (0, mini (pRefDist, "REFERENCE")); add (0, mini (pMaxDist, "MAX DISTANCE")); add (0, mini (pSmooth, "SMOOTHING"));
    add (0, toggle (pDoppler, "Doppler")); add (0, toggle (pAir, "Air absorption"));
    add (1, mini (pReverb, "REVERB")); add (1, mini (pEarly, "EARLY ECHOES")); add (1, mini (pEarlyOrder, "EARLY ORDER")); add (1, mini (pScatter, "SCATTERING"));
    add (1, mini (pWallLoss, "WALL LOSS")); add (1, mini (pTimeScale, "TIMING SCALE")); add (1, toggle (pAutoTime, "Auto timing"));   // (2026-12-14: Keep level moved here, nine controls overflowed the 160 px WORLD panel onto THE WALK)
    add (3, toggle (pPathOn, "Walk the path")); add (3, toggle (pPathSync, "Follow the host")); add (3, mini (pPathSpeed, "SPEED")); add (3, mini (pPathCount, "WAYPOINTS"));
    add (3, choice (pPathLoop, "At the end")); add (3, choice (pFaceMode, "Facing")); add (3, pathButton);
    pathButton.setTooltip ("Starts the walk again from its first waypoint.");
    pathButton.onClick = [this] { typed.sendCommand (0); };
    add (4, toggle (pEchoOn, "Outdoor echoes")); add (4, mini (pEchoRefl, "ECHO LEVEL")); add (4, mini (pEchoDist, "SURFACE 1")); add (4, mini (pEchoDist + 1, "SURFACE 2"));
    add (4, choice (pOutdoor, "Outdoor air")); add (4, mini (pOutdoorLevel, "AIR LEVEL"));
    add (5, mini (pMix, "MIX")); add (5, toggle (typed.headphonesParam(), "Headphones")); add (5, mini (pOutput, "OUTPUT")); add (5, mini (pCeiling, "CEILING")); add (5, toggle (pKeepLevel, "Keep level"));   // (1.18.0)
    removeButton.setTooltip ("Takes the selected thing away (right-clicking it on the plan does the same).");
    removeButton.onClick = [this] { map.removeHit (map.selected()); };
    addChildComponent (removeButton);
    map.onSelect = [this] { rebuildContext(); };
    presets.onApplied = [this] { map.requestFit(); };
    resized();   // setSize() above ran before the panels existed, so lay the controls out now (1.3.1: the cards were empty)
    startTimerHz (10);
}

AtMini& AtlasEditor::mini (int param, const juce::String& label) { minis.push_back (std::make_unique<AtMini> (typed, param, label)); return *minis.back(); }
AtToggle& AtlasEditor::toggle (int param, const juce::String& label) { toggles.push_back (std::make_unique<AtToggle> (typed, param, label)); return *toggles.back(); }
AtChoice& AtlasEditor::choice (int param, const juce::String& label) { choices.push_back (std::make_unique<AtChoice> (typed, param, label)); return *choices.back(); }

// the numbers of the selected thing: one control for each of its parameters, in the panel on the right
void AtlasEditor::rebuildContext()
{
    for (auto& m : ctxMinis) removeChildComponent (m.get());
    for (auto& t : ctxToggles) removeChildComponent (t.get());
    for (auto& c : ctxChoices) removeChildComponent (c.get());
    ctxMinis.clear(); ctxToggles.clear(); ctxChoices.clear(); layout[(size_t) ctxPanel].clear();
    juce::String title; bool removable = false;
    const auto items = AtlasMap::itemsFor (map.selected(), title, removable);
    for (const auto& it : items)
    {
        const auto& in = typed.info (it.first);
        const juce::String label = in.kind == 1 || in.kind == 2 ? it.second : it.second.toUpperCase();
        if (in.kind == 1) { ctxToggles.push_back (std::make_unique<AtToggle> (typed, it.first, it.second)); addAndMakeVisible (*ctxToggles.back()); layout[(size_t) ctxPanel].push_back (ctxToggles.back().get()); }
        else if (in.kind == 2) { ctxChoices.push_back (std::make_unique<AtChoice> (typed, it.first, label)); addAndMakeVisible (*ctxChoices.back()); layout[(size_t) ctxPanel].push_back (ctxChoices.back().get()); }
        else { ctxMinis.push_back (std::make_unique<AtMini> (typed, it.first, label)); addAndMakeVisible (*ctxMinis.back()); layout[(size_t) ctxPanel].push_back (ctxMinis.back().get()); }
    }
    ctxEmpty = items.empty();
    panels[(size_t) ctxPanel].name = ctxEmpty ? juce::String ("SELECTED") : title;
    removeButton.setVisible (removable);
    resized(); repaint();
}

void AtlasEditor::styleChanged()
{
    fab::applyStyle();
    repaint();
    for (auto* c : getChildren()) c->repaint();
}

void AtlasEditor::resized()
{
    styleSwitch.setBounds (designW - sk::metrics::kInset - 150, 8, 150, sk::metrics::kControlH);
    presets.setBounds (196, 8, 300, sk::metrics::kControlH);
    helpButton.setBounds (504, 8, sk::metrics::kControlH, sk::metrics::kControlH);
    licenseButton.setBounds (544, 8, 130, sk::metrics::kControlH);
    map.setBounds (sk::metrics::kInset, 58, designW - 2 * sk::metrics::kInset, 300);
    for (size_t i = 0; i < panels.size(); ++i)
    {
        // two columns; a slider takes a 30 px cell, a switch or a list a 24 px one centred in it
        const auto r = panels[i].r.reduced (12, 0); const int colW = (r.getWidth() - 10) / 2; int n = 0;
        for (auto* c : layout[i])
        {
            const int col = n % 2, row = n / 2, x = r.getX() + col * (colW + 10), y = r.getY() + 30 + row * 38;
            const bool slider = dynamic_cast<AtMini*> (c) != nullptr;
            const bool button = dynamic_cast<AtButton*> (c) != nullptr;
            c->setBounds (x, y, colW, sk::metrics::kControlH);
            (void) button;
            ++n;
        }
    }
    if (juce::isPositiveAndBelow ((int) ctxPanel, (int) panels.size()))   // (resized() runs from setSize in the constructor, before the panels exist: the harness crashed here)
        removeButton.setBounds (panels[(size_t) ctxPanel].r.getX() + 12, panels[(size_t) ctxPanel].r.getBottom() - 44, 110, sk::metrics::kControlH);
}

void AtlasEditor::timerCallback()
{
    for (auto& m : minis) m->sync();
    for (auto& t : toggles) t->sync();
    for (auto& c : choices) c->sync();
    for (auto& m : ctxMinis) m->sync();
    for (auto& t : ctxToggles) t->sync();
    for (auto& c : ctxChoices) c->sync();
    undo.tick();
    map.undoButton.setEnabled (undo.canUndo()); map.redoButton.setEnabled (undo.canRedo());
    map.undoButton.setAlpha (undo.canUndo() ? 1.0f : sk::metrics::kDimAlpha); map.redoButton.setAlpha (undo.canRedo() ? 1.0f : sk::metrics::kDimAlpha);
    // controls that do not apply are dimmed to 42 % and say why in the value slot (docs/design-system)
    {
        auto why = [this] (int param, const juce::String& reason, bool dimmed)
        {
            const juce::String r = dimmed ? reason : juce::String();
            for (auto& m : minis) if (m->param == param) m->setReason (r, dimmed);
            for (auto& c : choices) if (c->param == param) c->setReason (r, dimmed);
            for (auto& t : toggles) if (t->param == param) t->setReason (r, dimmed);
            for (auto& m : ctxMinis) if (m->param == param) m->setReason (r, dimmed);
            for (auto& t : ctxToggles) if (t->param == param) t->setReason (r, dimmed);
        };
        const bool walk = typed.getParam (pPathOn) > 0.5f;
        for (int p : { (int) pPathSync, (int) pPathSpeed, (int) pPathCount, (int) pPathLoop, (int) pFaceMode }) why (p, "WALK Off", ! walk);
        const bool echoes = typed.getParam (pEchoOn) > 0.5f;
        for (int p : { (int) pEchoRefl, (int) pEchoDist, (int) pEchoDist + 1 }) why (p, "ECHOES Off", ! echoes);
        why (pOutdoorLevel, "AIR None", juce::roundToInt (typed.getParam (pOutdoor)) == 0);
        why (pDoppler, "MIX is under 100", typed.getParam (pMix) < kMixFull);
        why (typed.headphonesParam(), "STEREO TRACKS ONLY", typed.getOutputMode() >= (int) sk::OutMode::surround51);
        for (int s = 0; s < kSources; ++s)
        {
            const bool none = typed.getParam (pAim (s, afFocus)) <= 0.0f, you = typed.getParam (pAim (s, afTrack)) > 0.5f;
            why (pAim (s, afAim), none ? "FOCUS is 0" : "At you", none || you);
            why (pAim (s, afTrack), "FOCUS is 0", none);
        }
    }
    atl::Dsp::View v;
    if (typed.copyView (v))
        footerText = juce::String ("ROOM  ") + (v.lisRoom >= 0 && v.lisRoom < kRooms ? juce::String (v.lisRoom + 1) : juce::String ("outside")) + "      SPEED  " + juce::String (v.speed, 1) + " m/s      VOICES  " + juce::String ((int) v.voices)
                     + "      PATH  " + (v.walking ? juce::String (v.pathTime, 1) + " / " + juce::String (v.pathLength, 1) + " s" : juce::String ("off"));
    repaint (0, designH - 28, designW, 28);
}

void AtlasEditor::paint (juce::Graphics& g)
{
    g.fillAll (fab::bg);
    if (grimoire::on())
    {
        grimoire::background (g, getLocalBounds().toFloat());
        g.setColour (fab::bar.withAlpha (0.6f)); g.fillRect (0, 0, designW, 48);
        g.setColour (fab::border); g.fillRect (0, 48, designW, 1);
        juce::AttributedString t; t.setJustification (juce::Justification::centredLeft);
        t.append ("At", grimoire::display (22.0f), grimoire::col::fg); t.append ("las", grimoire::display (22.0f), atui::gold());
        t.draw (g, juce::Rectangle<float> (20.0f, 4.0f, 172.0f, 40.0f));
        brand::mark (brand::name, juce::Rectangle<float> (20.0f, 4.0f, 110.0f, 40.0f));
    }
    else
    {
        g.setColour (fab::bar); g.fillRect (0, 0, designW, 48); g.setColour (fab::border); g.fillRect (0, 48, designW, 1);
        juce::AttributedString t; t.setJustification (juce::Justification::centredLeft);
        t.append ("AT", fab::sans (15.0f, true), fab::text); t.append ("LAS", fab::sans (15.0f, true), atui::gold());
        t.draw (g, juce::Rectangle<float> (20.0f, 0.0f, 172.0f, 48.0f));
    }
    for (const auto& p : panels) atui::panel (g, p.r.toFloat(), p.name);
    g.setColour (fab::dim); g.setFont (fab::sans (10.5f));
    if (ctxEmpty)
        g.drawFittedText ("Click a room, a door, an object, a source, a waypoint or yourself on the plan to set its numbers here.\n\nA selected source has an arrow: drag it to aim the sound.\n\nRight-click removes a thing. The wheel zooms the plan (over a door it sets how open it is); drag the empty plan to move it; FIT shows the whole scene.",
                          panels[(size_t) ctxPanel].r.reduced (14, 0).withTrimmedTop (34).withTrimmedBottom (12), juce::Justification::topLeft, 12, 1.0f);
    g.drawFittedText ("Outdoor air and echoes are heard only when you and the sound are outside every room (move a room away, or turn it off).",
                      panels[4].r.reduced (14, 0).withTrimmedTop (30 + 38 * 3).withTrimmedBottom (4), juce::Justification::topLeft, 3, 1.0f);
    g.setColour (fab::dim); g.setFont (fab::caps (9.5f));
    g.drawText (footerText, juce::Rectangle<int> (sk::metrics::kInset, designH - 26, designW - 2 * sk::metrics::kInset, 18), juce::Justification::centredLeft, false);
    {
        const juce::Rectangle<float> cr (designW - 376.0f, designH - 26.0f, 360.0f, 18.0f);
        g.setColour (fab::dim.withAlpha (0.8f)); g.setFont (fab::sans (9.5f));
        g.drawText (brand::creditText(), cr, juce::Justification::centredRight, false);
        brand::mark (brand::credit, cr);
    }
}
