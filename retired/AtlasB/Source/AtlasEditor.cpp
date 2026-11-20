#include "AtlasEditor.h"
#include <cmath>

using namespace atl;

namespace
{
    void atlasPalette()
    {
        // night slate, compass brass, a water-green for what is live
        skc::classic() = { juce::Colour (0xff0c1113), juce::Colour (0xff141b1e), juce::Colour (0xff10171a), juce::Colour (0xff273337),
                           juce::Colour (0xff35484d), juce::Colour (0xffe6efee), juce::Colour (0xff8fa3a3), juce::Colour (0xff4fb8a8),
                           juce::Colour (0xffd8c69a), juce::Colour (0xffe06a5a), juce::Colour (0xff1a2b2c), juce::Colour (0xfff2fbf9),
                           juce::Colour (0xff9fe0d3), juce::Colour (0xff141b1e), juce::Colour (0xff1f4a45) };
        skc::grimoireAccent() = { juce::Colour (0xff4fb8a8), juce::Colour (0xff9fe0d3), juce::Colour (0xffd8c69a), juce::Colour (0xff0f2a28) };
    }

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
                row->label.setColour (juce::Label::textColourId, skc::text);
                row->label.setFont (skc::sans (11.0f, false));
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
            g.fillAll (skc::panel);
            g.setColour (skc::brass); g.setFont (skc::sans (12.0f, true)); g.drawText (heading, 8, 6, getWidth() - 16, 20, juce::Justification::centredLeft, false);
        }
    private:
        struct Row { int param = 0; juce::Label label; juce::Slider slider; juce::ToggleButton toggle; juce::ComboBox combo; };
        AtlasProcessor& proc;
        juce::String heading;
        std::vector<std::unique_ptr<Row>> rows;
        juce::TextButton remove;
    };
}

//==============================================================================
AtlasMap::AtlasMap (AtlasProcessor& p) : MapBase (p), typed (p)
{
    enableExpand();
    roomButton.setTooltip ("Adds a room (the first free one of four) in the middle of the scene.");
    doorButton.setTooltip ("Adds a door on the first room's east wall. Drag it along any wall; click it to open or close it; double-click it for its width and openness.");
    restartButton.setTooltip ("Starts the path again from its first waypoint.");
    roomButton.onClick = [this] { addRoom(); };
    doorButton.onClick = [this] { addDoor(); };
    restartButton.onClick = [this] { typed.sendCommand (0); };
    linkButton.setTooltip ("Linked: Room 1, Source 1 and you follow the room in Masonry and Hollow (change one, the others follow), and they follow you. Click to unlink this Atlas.");
    linkButton.onClick = [this]
    {
        if (auto* l = typed.roomLink()) { l->setLinked (! l->linked()); linkButton.setButtonText (l->linked() ? "LINKED" : "UNLINKED"); }
    };
    objectButton.setTooltip ("Adds an object (a pillar, a car, a block) in the middle of the scene: sound that has to pass it is stopped by its material and bends round its corners. Drag it; double-click for its size and material.");
    objectButton.onClick = [this] { addObject(); };
    addAndMakeVisible (roomButton); addAndMakeVisible (doorButton); addAndMakeVisible (objectButton); addAndMakeVisible (restartButton); addAndMakeVisible (linkButton);
}

void AtlasMap::resized()
{
    MapBase::resized();
    roomButton.setBounds (8, 6, 64, 22); doorButton.setBounds (76, 6, 64, 22); objectButton.setBounds (144, 6, 76, 22); restartButton.setBounds (224, 6, 96, 22); linkButton.setBounds (324, 6, 80, 22);
}

void AtlasMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    if (auto* l = typed.roomLink()) { const juce::String t = l->linked() ? "LINKED" : "UNLINKED"; if (linkButton.getButtonText() != t) linkButton.setButtonText (t); }
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = typed.getParam (i);
    world.read (v);
}

void AtlasMap::fit()
{
    viewR = getLocalBounds().toFloat().reduced (10.0f).withTrimmedTop (22.0f);
    double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
    auto add = [&] (double x, double y) { x0 = std::min (x0, x); x1 = std::max (x1, x); y0 = std::min (y0, y); y1 = std::max (y1, y); };
    for (int r = 0; r < kRooms; ++r) if (world.room[r].on) { add (world.room[r].x, world.room[r].y); add (world.room[r].x1(), world.room[r].y1()); }
    for (int o = 0; o < kObstacles; ++o) if (world.obstacle[o].on) { add (world.obstacle[o].x, world.obstacle[o].y); add (world.obstacle[o].x1(), world.obstacle[o].y1()); }
    for (int s = 0; s < kSources; ++s) if (typed.getParam (pSource (s, sfOn)) > 0.5f) add (typed.getParam (pSource (s, sfX)), typed.getParam (pSource (s, sfY)));
    add (typed.getParam (pLisX), typed.getParam (pLisY));
    if (typed.getParam (pPathOn) > 0.5f) for (int w = 0; w < juce::jlimit (2, kWay, (int) std::lround (typed.getParam (pPathCount))); ++w) add (typed.getParam (pWay (w, 0)), typed.getParam (pWay (w, 1)));
    if (x1 < x0) { x0 = -10; x1 = 10; y0 = -6; y1 = 6; }
    x0 -= 3; x1 += 3; y0 -= 3; y1 += 3;
    if (x1 - x0 < 20) { const double m = 0.5 * (x0 + x1); x0 = m - 10; x1 = m + 10; }
    if (y1 - y0 < 10) { const double m = 0.5 * (y0 + y1); y0 = m - 5; y1 = m + 5; }
    sc = std::min ((double) viewR.getWidth() / (x1 - x0), (double) viewR.getHeight() / (y1 - y0));
    cx = 0.5 * (x0 + x1); cy = 0.5 * (y0 + y1);
}

AtlasMap::Hit AtlasMap::hitTest (juce::Point<float> p) const
{
    auto nearTo = [&] (double x, double y, float r) { return toScreen (x, y).getDistanceFrom (p) <= r; };
    if (typed.getParam (pPathOn) > 0.5f)
    {
        const int n = juce::jlimit (2, kWay, (int) std::lround (typed.getParam (pPathCount)));
        for (int w = 0; w < n; ++w) if (nearTo (typed.getParam (pWay (w, 0)), typed.getParam (pWay (w, 1)), 8.0f)) return { kWaypoint, w };
    }
    if (nearTo (view.lisX, view.lisY, 11.0f) || nearTo (typed.getParam (pLisX), typed.getParam (pLisY), 11.0f)) return { kListener, 0 };
    for (int s = 0; s < kSources; ++s)
        if (typed.getParam (pSource (s, sfOn)) > 0.5f && nearTo (typed.getParam (pSource (s, sfX)), typed.getParam (pSource (s, sfY)), 10.0f)) return { kSource, s };
    for (int q = 0; q < kPortals; ++q) if (world.portal[q].on && nearTo (world.portal[q].x, world.portal[q].y, 9.0f)) return { kPortal, q };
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
        case kListener: return "You: drag to move (when the path is off), double-click for height and facing";
        case kSource: return juce::String ("Source ") + juce::String (hover.idx + 1) + " (" + kSourceNames[hover.idx] + "): drag to place it, double-click for its numbers";
        case kWaypoint: return juce::String ("Waypoint ") + juce::String (hover.idx + 1) + ": drag to move, double-click for its time";
        case kObstacle: return juce::String ("Object ") + juce::String (hover.idx + 1) + ": drag to move it, double-click for its size and material";
        case kPortal: return juce::String ("Door ") + juce::String (hover.idx + 1) + ": click to open or close it, drag it along a wall, wheel for how open, double-click for its numbers";
        case kRoomBody: return juce::String ("Room ") + juce::String (hover.idx + 1) + ": drag to move it, drag an edge to resize it, double-click for walls and materials";
        case kRoomW: case kRoomE: case kRoomN: case kRoomS: return "Drag the edge to resize the room";
        default: return {};
    }
}

//------------------------------------------------------------------------------
void AtlasMap::paint (juce::Graphics& g)
{
    beginClip (g);
    fit();
    grid (g, 30.0f, 0.03f);

    // scale bar and compass
    {
        const double barM = sc * 10.0 > 70.0 ? 10.0 : (sc * 50.0 < 400.0 ? 50.0 : 100.0);
        const float x = viewR.getX() + 6.0f, y = viewR.getBottom() - 8.0f;
        g.setColour (skc::dim); g.drawLine (x, y, x + (float) (barM * sc), y, 1.5f); g.setFont (skc::sans (9.0f, true));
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
        if (act > 0.02f) glow (g, box.getCentre(), (float) (0.5 * std::hypot ((double) box.getWidth(), (double) box.getHeight())), skc::brass, 0.18f * act);
        g.setColour (materialColour (R.wall).withAlpha (0.95f)); g.drawRect (box, 3.0f);
        g.setColour (skc::text.withAlpha (0.85f)); g.setFont (skc::sans (10.0f, true));
        g.drawText (juce::String ("ROOM ") + juce::String (r + 1), box.withHeight (14.0f).translated (6.0f, 3.0f), juce::Justification::centredLeft, false);
        g.setColour (skc::dim); g.setFont (skc::sans (9.0f, false));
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
        const auto col = skc::brass.interpolatedWith (juce::Colour (0xffe06a5a), (float) (1.0 - P.open));
        g.setColour (skc::bg); g.drawLine (horizontal ? c.x - half : c.x, horizontal ? c.y : c.y - half, horizontal ? c.x + half : c.x, horizontal ? c.y : c.y + half, 6.0f);
        g.setColour (col); g.drawLine (horizontal ? c.x - half : c.x, horizontal ? c.y : c.y - half, horizontal ? c.x + half : c.x, horizontal ? c.y : c.y + half, 3.0f);
        g.setFont (skc::sans (9.0f, true)); g.setColour (skc::text);
        g.drawText (juce::String (q + 1), juce::Rectangle<float> (c.x - 8.0f, c.y - 18.0f, 16.0f, 12.0f), juce::Justification::centred, false);
    }
    // objects
    for (int o = 0; o < kObstacles; ++o)
    {
        const auto& O = world.obstacle[o]; if (! O.on) continue;
        const juce::Rectangle<float> box (toScreen (O.x, O.y), toScreen (O.x1(), O.y1()));
        g.setColour (materialColour (O.mat).withAlpha (0.55f)); g.fillRect (box);
        g.setColour (materialColour (O.mat)); g.drawRect (box, 1.5f);
        g.setColour (skc::text.withAlpha (0.8f)); g.setFont (skc::sans (8.0f, true));
        g.drawText (juce::String (o + 1), box, juce::Justification::centred, false);
    }
    // the path
    if (typed.getParam (pPathOn) > 0.5f)
    {
        const int n = juce::jlimit (2, kWay, (int) std::lround (typed.getParam (pPathCount)));
        juce::Path pth;
        for (int w = 0; w < n; ++w) { const auto p = toScreen (typed.getParam (pWay (w, 0)), typed.getParam (pWay (w, 1))); if (w == 0) pth.startNewSubPath (p); else pth.lineTo (p); }
        const float dash[2] = { 5.0f, 4.0f }; juce::Path d; juce::PathStrokeType (1.4f).createDashedStroke (d, pth, dash, 2);
        g.setColour (skc::steel.withAlpha (0.8f)); g.fillPath (d);
        for (int w = 0; w < n; ++w)
        {
            const auto p = toScreen (typed.getParam (pWay (w, 0)), typed.getParam (pWay (w, 1)));
            g.setColour (skc::bg); g.fillEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f); g.setColour (skc::steel); g.drawEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f, 1.5f);
            g.setFont (skc::sans (9.0f, true)); g.drawText (juce::String (typed.getParam (pWay (w, 2)), 1) + " s", juce::Rectangle<float> (p.x + 6.0f, p.y - 6.0f, 46.0f, 12.0f), juce::Justification::centredLeft, false);
        }
    }
    // the sources
    for (int s = 0; s < kSources; ++s)
    {
        if (typed.getParam (pSource (s, sfOn)) < 0.5f) continue;
        const auto p = toScreen (typed.getParam (pSource (s, sfX)), typed.getParam (pSource (s, sfY)));
        const float lvl = haveView ? juce::jlimit (0.0f, 1.0f, (view.src[s].meterDb + 60.0f) / 60.0f) : 0.0f;
        const bool live = haveView && view.src[s].active;
        if (live) glow (g, p, 10.0f + 22.0f * lvl, skc::brass, 0.15f + 0.5f * lvl);
        g.setColour (live ? skc::brass : skc::dim); g.fillEllipse (p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f);
        g.setColour (skc::bg); g.setFont (skc::sans (8.0f, true)); g.drawText (kSourceNames[s], juce::Rectangle<float> (p.x - 8.0f, p.y - 6.0f, 16.0f, 12.0f), juce::Justification::centred, false);
        if (haveView && live && view.src[s].through) { g.setColour (juce::Colour (0xffe06a5a)); g.drawEllipse (p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f, 1.2f); }
    }
    // you
    {
        const double lx = haveView ? view.lisX : typed.getParam (pLisX), ly = haveView ? view.lisY : typed.getParam (pLisY);
        const float hd = haveView ? view.heading : 0.0f;
        const auto p = toScreen (lx, ly);
        juce::Path tri; tri.addTriangle (0.0f, -11.0f, 7.0f, 7.0f, -7.0f, 7.0f);
        tri.applyTransform (juce::AffineTransform::rotation (hd).translated (p.x, p.y));
        g.setColour (skc::text); g.fillPath (tri);
        g.setColour (skc::bg); g.strokePath (tri, juce::PathStrokeType (1.2f));
        if (haveView && view.walking) { g.setColour (skc::dim); g.setFont (skc::sans (9.0f, false)); g.drawText (juce::String (view.speed, 1) + " m/s", juce::Rectangle<float> (p.x + 10.0f, p.y + 4.0f, 60.0f, 12.0f), juce::Justification::centredLeft, false); }
    }
    g.setColour (skc::dim); g.setFont (skc::sans (10.0f, false));
    g.drawText (status(), juce::Rectangle<float> (412.0f, 8.0f, std::max (60.0f, viewR.getWidth() - 452.0f), 14.0f), juce::Justification::centredLeft, true);
    endClip (g);
}

//------------------------------------------------------------------------------
void AtlasMap::mouseMove (const juce::MouseEvent& e)
{
    fit(); hover = hitTest (e.position);
    setMouseCursor (hover.kind == kNone ? juce::MouseCursor::NormalCursor : (hover.kind == kRoomW || hover.kind == kRoomE ? juce::MouseCursor::LeftRightResizeCursor
                    : (hover.kind == kRoomN || hover.kind == kRoomS ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::DraggingHandCursor)));
}

void AtlasMap::mouseDown (const juce::MouseEvent& e)
{
    fit(); active = hitTest (e.position); moved = false;
    if (active.kind == kNone) return;
    const auto w = toWorld (e.position);
    switch (active.kind)
    {
        case kListener: dragBegin (pLisY, pLisX); break;
        case kSource: dragBegin (pSource (active.idx, sfY), pSource (active.idx, sfX)); break;
        case kWaypoint: dragBegin (pWay (active.idx, 1), pWay (active.idx, 0)); break;
        case kPortal: dragBegin (pPortal (active.idx, qfY), pPortal (active.idx, qfX)); break;
        case kObstacle: dragBegin (pObstacle (active.idx, ofY), pObstacle (active.idx, ofX)); grab = { w.x - world.obstacle[active.idx].x, w.y - world.obstacle[active.idx].y }; break;
        case kRoomBody: dragBegin (pRoom (active.idx, rfY), pRoom (active.idx, rfX)); grab = { w.x - world.room[active.idx].x, w.y - world.room[active.idx].y }; break;
        case kRoomW: dragBegin (pRoom (active.idx, rfX), pRoom (active.idx, rfW)); break;
        case kRoomE: dragBegin (pRoom (active.idx, rfW), -1); break;
        case kRoomN: dragBegin (pRoom (active.idx, rfY), pRoom (active.idx, rfD)); break;
        case kRoomS: dragBegin (pRoom (active.idx, rfD), -1); break;
        default: break;
    }
    if (active.kind >= kRoomW && active.kind != kObstacle) { const auto& R = world.room[active.idx]; grabRoom[0] = R.x; grabRoom[1] = R.y; grabRoom[2] = R.x1(); grabRoom[3] = R.y1(); }
}

void AtlasMap::mouseDrag (const juce::MouseEvent& e)
{
    if (active.kind == kNone) return;
    if (e.getDistanceFromDragStart() > 3) moved = true;
    if (! moved) return;
    const auto w = toWorld (e.position);
    const bool fine = e.mods.isAltDown();
    const double x = fine ? w.x : snap (w.x), y = fine ? w.y : snap (w.y);
    switch (active.kind)
    {
        case kListener: if (typed.getParam (pPathOn) < 0.5f) { dragSet (pLisX, (float) x); dragSet (pLisY, (float) y); } break;
        case kSource: dragSet (pSource (active.idx, sfX), (float) x); dragSet (pSource (active.idx, sfY), (float) y); break;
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
        case kObstacle: dragSet (pObstacle (active.idx, ofX), (float) snap (w.x - grab.x)); dragSet (pObstacle (active.idx, ofY), (float) snap (w.y - grab.y)); break;
        case kRoomBody: dragSet (pRoom (active.idx, rfX), (float) snap (w.x - grab.x)); dragSet (pRoom (active.idx, rfY), (float) snap (w.y - grab.y)); break;
        case kRoomW: dragSet (pRoom (active.idx, rfX), (float) x); dragSet (pRoom (active.idx, rfW), (float) (grabRoom[2] - x)); break;
        case kRoomE: dragSet (pRoom (active.idx, rfW), (float) (x - grabRoom[0])); break;
        case kRoomN: dragSet (pRoom (active.idx, rfY), (float) y); dragSet (pRoom (active.idx, rfD), (float) (grabRoom[3] - y)); break;
        case kRoomS: dragSet (pRoom (active.idx, rfD), (float) (y - grabRoom[1])); break;
        default: break;
    }
}

void AtlasMap::mouseUp (const juce::MouseEvent&)
{
    if (active.kind != kNone) dragEnd();
    if (active.kind == kPortal && ! moved)
        typed.setParamFromUi (pPortal (active.idx, qfOpen), typed.getParam (pPortal (active.idx, qfOpen)) > 50.0f ? 0.0f : 100.0f);
    active = {};
}

void AtlasMap::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    fit(); const auto h = hitTest (e.position);
    if (h.kind == kPortal)
        typed.setParamFromUi (pPortal (h.idx, qfOpen), juce::jlimit (0.0f, 100.0f, typed.getParam (pPortal (h.idx, qfOpen)) + w.deltaY * 100.0f));
}

void AtlasMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    fit(); const auto h = hitTest (e.position);
    if (h.kind != kNone) popupFor (h, e.getPosition());
}

void AtlasMap::popupFor (const Hit& h, juce::Point<int> where)
{
    std::vector<std::pair<int, juce::String>> items; juce::String title; std::function<void()> removeFn;
    auto off = [this] (int p) { return [this, p] { typed.setParamFromUi (p, 0.0f); }; };
    switch (h.kind)
    {
        case kRoomBody: case kRoomW: case kRoomE: case kRoomN: case kRoomS:
        {
            const int r = h.idx; title = "ROOM " + juce::String (r + 1);
            items = { { pRoom (r, rfX), "West wall x" }, { pRoom (r, rfY), "North wall y" }, { pRoom (r, rfW), "Width" }, { pRoom (r, rfD), "Depth" }, { pRoom (r, rfH), "Height" },
                      { pRoom (r, rfWall), "Walls" }, { pRoom (r, rfFloor), "Floor" }, { pRoom (r, rfCeil), "Ceiling" } };
            removeFn = off (pRoom (r, rfOn)); break;
        }
        case kPortal:
        {
            const int q = h.idx; title = "DOOR " + juce::String (q + 1);
            items = { { pPortal (q, qfX), "x" }, { pPortal (q, qfY), "y" }, { pPortal (q, qfWidth), "Width" }, { pPortal (q, qfHeight), "Height" }, { pPortal (q, qfOpen), "Open" } };
            removeFn = off (pPortal (q, qfOn)); break;
        }
        case kSource:
        {
            const int s = h.idx; title = juce::String ("SOURCE ") + juce::String (s + 1) + " (" + kSourceNames[s] + ")";
            items = { { pSource (s, sfX), "x" }, { pSource (s, sfY), "y" }, { pSource (s, sfZ), "Height" }, { pSource (s, sfLevel), "Level" } };
            removeFn = off (pSource (s, sfOn)); break;
        }
        case kObstacle:
        {
            const int o = h.idx; title = "OBJECT " + juce::String (o + 1);
            items = { { pObstacle (o, ofX), "West side x" }, { pObstacle (o, ofY), "North side y" }, { pObstacle (o, ofW), "Width" }, { pObstacle (o, ofD), "Depth" }, { pObstacle (o, ofMat), "Material" } };
            removeFn = off (pObstacle (o, ofOn)); break;
        }
        case kWaypoint:
        {
            const int w = h.idx; title = "WAYPOINT " + juce::String (w + 1);
            items = { { pWay (w, 0), "x" }, { pWay (w, 1), "y" }, { pWay (w, 2), "Time" } }; break;
        }
        case kListener:
            title = "YOU";
            items = { { pLisX, "x" }, { pLisY, "y" }, { pLisZ, "Ear height" }, { pFace, "Facing" }, { pFaceMode, "Face" }, { pPathOn, "Walk the path" }, { pPathLoop, "At the end" }, { pPathCount, "Waypoints" }, { pPathSync, "Follow the host" }, { pPathSpeed, "Speed" } };
            break;
        default: return;
    }
    auto content = std::make_unique<ParamPopup> (typed, title, std::move (items), removeFn);
    juce::CallOutBox::launchAsynchronously (std::move (content), localAreaToGlobal (juce::Rectangle<int> (where.x, where.y, 1, 1)), nullptr);
}

void AtlasMap::addRoom()
{
    for (int r = 0; r < kRooms; ++r)
        if (typed.getParam (pRoom (r, rfOn)) < 0.5f)
        {
            fit();
            typed.setParamFromUi (pRoom (r, rfX), (float) snap (cx - 0.5 * typed.info (pRoom (r, rfW)).def));
            typed.setParamFromUi (pRoom (r, rfY), (float) snap (cy - 0.5 * typed.info (pRoom (r, rfD)).def));
            typed.setParamFromUi (pRoom (r, rfW), typed.info (pRoom (r, rfW)).def); typed.setParamFromUi (pRoom (r, rfD), typed.info (pRoom (r, rfD)).def);
            typed.setParamFromUi (pRoom (r, rfOn), 1.0f);
            return;
        }
}

void AtlasMap::addObject()
{
    for (int o = 0; o < kObstacles; ++o)
        if (typed.getParam (pObstacle (o, ofOn)) < 0.5f)
        {
            fit();
            typed.setParamFromUi (pObstacle (o, ofX), (float) snap (cx)); typed.setParamFromUi (pObstacle (o, ofY), (float) snap (cy));
            typed.setParamFromUi (pObstacle (o, ofW), typed.info (pObstacle (o, ofW)).def); typed.setParamFromUi (pObstacle (o, ofD), typed.info (pObstacle (o, ofD)).def);
            typed.setParamFromUi (pObstacle (o, ofOn), 1.0f);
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
            typed.setParamFromUi (pPortal (q, qfOpen), 100.0f); typed.setParamFromUi (pPortal (q, qfOn), 1.0f);
            return;
        }
}

//==============================================================================
juce::AudioProcessorEditor* AtlasTraits::createEditor (sk::SkProcessorBase& p)
{
    atlasPalette();
    return sk::ui::makeEditor<AtlasEditor> (static_cast<AtlasProcessor&> (p));
}

AtlasEditor::AtlasEditor (AtlasProcessor& p)
    : Editor (p, { "At", "las", "every room, every door, every step",
                   "ATLAS", "SPATIAL SCENE", { "ATLAS" }, sk::ui::Emblem::gate, 3, "BOOK IV", 4, 6 }),
      typed (p), map (p)
{
    setMap (map);
    setTightRows();

    wideCard (0, "THE WORLD", "how sound travels");
    dial (0, pRolloff, "Rolloff");
    row (0, pRefDist, "Reference"); row (0, pSmooth, "Smoothing"); toggle (0, pDoppler, "Doppler"); toggle (0, pAir, "Air");

    wideCard (0, "THE ROOMS", "walls and tails");
    dial (0, pReverb, "Reverb");
    row (0, pEarly, "Early Echoes"); row (0, pWallLoss, "Wall Loss"); row (0, pEarlyOrder, "Early Order"); row (0, pScatter, "Scattering");

    wideCard (0, "THE DOORS", "open and shut");
    row (0, pPortal (0, qfOpen), "Door 1"); row (0, pPortal (1, qfOpen), "Door 2"); row (0, pPortal (2, qfOpen), "Door 3");
    row (0, pPortal (3, qfOpen), "Door 4"); row (0, pPortal (4, qfOpen), "Door 5"); row (0, pPortal (5, qfOpen), "Door 6");

    wideCard (0, "THE WALK", "a timed path");
    dial (0, pPathSpeed, "Speed");
    toggle (0, pPathOn, "Walk the Path"); choices (0, pPathLoop, 3); toggle (0, pPathSync, "Follow Host"); row (0, pPathCount, "Waypoints");

    wideCard (0, "THE ECHOES", "outdoors");
    dial (0, pEchoRefl, "Level");
    toggle (0, pEchoOn, "Outdoor Echoes"); row (0, pEchoDist, "Surface 1"); row (0, pEchoDist + 1, "Surface 2"); choices (0, pOutdoor, 1);

    wideCard (0, "THE SEAL", "what leaves");
    dial (0, pOutput, "Output");
    row (0, pCeiling, "Ceiling");
    toggle (0, pAutoTime, "Auto Timing"); row (0, pTimeScale, "Timing Scale");

    finish();
}

void AtlasEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    atl::Dsp::View v;
    if (! typed.copyView (v)) return;
    labels.add ("ROOM"); values.add (v.lisRoom >= 0 && v.lisRoom < kRooms ? juce::String (v.lisRoom + 1) : juce::String ("Outside"));
    labels.add ("SPEED"); values.add (juce::String (v.speed, 1) + " m/s");
    labels.add ("VOICES"); values.add (juce::String ((int) v.voices));
    rightLabel = "PATH"; rightValue = v.walking ? juce::String (v.pathTime, 1) + " / " + juce::String (v.pathLength, 1) + " s" : juce::String ("off");
}
