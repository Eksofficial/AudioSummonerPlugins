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
    setRate (30);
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
    bool shown = true;   // (visible all the way up; not isShowing(): that is also false for a window not yet on the desktop)
    for (auto* c = static_cast<juce::Component*> (this); c != nullptr; c = c->getParentComponent()) if (! c->isVisible()) { shown = false; break; }
    if (! shown) { setRate (4); lastTick = 0.0; return; }   // timers only while visible
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = lastTick > 0.0 ? (float) juce::jlimit (0.0, 0.05, (now - lastTick) * 0.001) : 0.016f;
    lastTick = now;
    haveView = typed.copyView (view) || haveView;
    if (++linkTick >= 20)
    {
        linkTick = 0;
        if (auto* l = typed.roomLink()) { const juce::String t = l->label(); if (linkButton.getButtonText() != t) linkButton.setButtonText (t); }
    }
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = typed.getParam (i);
    world.read (v); worldRead = true;
    if (fitPending) { needFit = true; fitPending = false; }   // (after the world was read: a new scene frames itself once)
    tick (dt);
    repaint();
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

void AtlasMap::spawnRipple (double x, double y, int kind)
{
    if (! sk::motion::on() || ripples.size() >= 24) return;
    atview::Ripple r; r.x = (float) x; r.y = (float) y; r.kind = kind; ripples.push_back (r);
}

// One step of everything that moves: levels, rings of sound, doors, footprints, the glide of the view. Runs in the timer; paint only reads.
void AtlasMap::tick (float dt)
{
    using namespace atview;
    const bool mo = sk::motion::on();
    if (mo) simT += dt;
    const float kUp = 1.0f - std::exp (-dt * 18.0f), kDn = 1.0f - std::exp (-dt * 5.0f), kSlow = 1.0f - std::exp (-dt * 6.0f);
    bool busy = false;

    // ---- things that popped in (a scene loading builds up: rooms, doors, objects, sources, you) ----
    appearClock += dt;
    auto track = [&] (Appear& a, bool on, float delay, double x, double y, int kind)
    {
        if (on && ! a.was) { a.was = true; a.t = mo ? -delay : 1.0f; if (mo && ! firstWorld) spawnRipple (x, y, kind); }
        else if (! on) { a.was = false; a.t = 1.0f; }
        if (a.t < 1.0f) { a.t = std::min (1.0f, a.t + dt / 0.45f); busy = true; }
    };
    for (int r = 0; r < kRooms; ++r) { const auto& R = world.room[r]; track (appRoom[r], R.on, 0.05f * (float) r, R.x + 0.5 * R.w, R.y + 0.5 * R.d, 0); }
    for (int q = 0; q < kPortals; ++q) { const auto& P = world.portal[q]; track (appDoor[q], P.on, 0.3f + 0.05f * (float) q, P.x, P.y, P.warp ? 1 : 0); }
    for (int o = 0; o < kObstacles; ++o) { const auto& O = world.obstacle[o]; track (appObj[o], O.on, 0.3f + 0.05f * (float) o, O.x + 0.5 * O.w, O.y + 0.5 * O.d, 0); }
    for (int s = 0; s < kSources; ++s) track (appSrc[s], typed.getParam (pSource (s, sfOn)) > 0.5f, 0.45f + 0.04f * (float) s, typed.getParam (pSource (s, sfX)), typed.getParam (pSource (s, sfY)), 0);
    track (appLis, true, 0.7f, 0, 0, 0);
    firstWorld = false;

    // ---- levels, the rings of sound each live source sends out ----
    float loud = 0.0f;
    for (int s = 0; s < kSources; ++s)
    {
        const bool on = typed.getParam (pSource (s, sfOn)) > 0.5f;
        const bool live = on && haveView && view.src[s].active;
        const float tgt = live ? juce::jlimit (0.0f, 1.0f, (view.src[s].meterDb + 60.0f) / 60.0f) : 0.0f;
        lvl[s] = mo ? lvl[s] + (tgt - lvl[s]) * (tgt > lvl[s] ? kUp : kDn) : tgt;
        if (lvl[s] >= peak[s]) { peak[s] = lvl[s]; peakAge[s] = 0.0f; }
        else { peakAge[s] += dt; if (peakAge[s] > 0.9f) peak[s] = std::max (lvl[s], peak[s] - dt * 0.6f); }
        loud = std::max (loud, lvl[s]);
        if (lvl[s] > 0.01f) busy = true;
        if (mo && live && lvl[s] > 0.04f && waves.size() < 110)
        {
            emitAcc[s] += dt * (0.7f + 2.6f * lvl[s]);
            if (emitAcc[s] >= 1.0f)
            {
                emitAcc[s] -= 1.0f;
                Wave w; w.x = typed.getParam (pSource (s, sfX)); w.y = typed.getParam (pSource (s, sfY));
                w.amp = 0.25f + 0.75f * lvl[s]; w.maxR = 4.5f + 15.0f * lvl[s]; w.room = juce::jlimit (0, kRooms, view.src[s].room); w.through = view.src[s].through;
                waves.push_back (w);
            }
        }
        else emitAcc[s] = std::min (emitAcc[s], 0.9f);
    }
    outLvl += (loud - outLvl) * (loud > outLvl ? kUp : kSlow);

    // ---- rooms: the live reverb energy, and the dust that stirs with it ----
    for (int r = 0; r < kRooms; ++r)
    {
        const float t = haveView ? juce::jlimit (0.0f, 1.0f, view.roomWeight[r]) : 0.0f;
        roomS[r] = mo ? roomS[r] + (t - roomS[r]) * kSlow : t;
        if (mo) moteT[r] += dt * (0.5f + 1.8f * roomS[r]);
    }

    // ---- doors: the leaf swings to where the parameter is (a throw leaves a ring), light spills with the sound beside it ----
    for (int q = 0; q < kPortals; ++q)
    {
        const auto& P = world.portal[q]; if (! P.on) continue;
        const float t = (float) P.open;
        if (std::abs (t - openT[q]) > 0.4f && appDoor[q].t >= 1.0f) spawnRipple (P.x, P.y, 2);
        openT[q] = t;
        openS[q] = mo ? openS[q] + (t - openS[q]) * (1.0f - std::exp (-dt * 9.0f)) : t;
        if (std::abs (t - openS[q]) > 0.003f) busy = true;
        float a = 0.0f;
        for (int s = 0; s < kSources; ++s) if (view.src[s].active && haveView && (view.src[s].room == P.a || view.src[s].room == P.b)) a = std::max (a, lvl[s]);
        doorAct[q] += (a - doorAct[q]) * kSlow;
    }

    // ---- you: a footprint every few metres, your own velocity (for the Doppler cue) ----
    {
        const float lx = haveView ? view.lisX : typed.getParam (pLisX), ly = haveView ? view.lisY : typed.getParam (pLisY);
        if (! haveLis) { haveLis = true; lisPrev = lastStep = { lx, ly }; lisVel = {}; }
        else
        {
            const juce::Point<float> p { lx, ly };
            const auto vv = (p - lisPrev) * (1.0f / std::max (dt, 0.004f));
            lisVel += (vv - lisVel) * 0.25f; lisPrev = p;
            const float d = p.getDistanceFrom (lastStep);
            if (d > 6.0f) { lastStep = p; stepCount = 0; lisVel = {}; }   // a scene loaded or you were thrown: no trail across the gap
            else if (mo && d > 0.8f)
            {
                const float ang = std::atan2 (p.x - lastStep.x, -(p.y - lastStep.y));
                stepSide ^= 1;
                const float off = stepSide ? 0.22f : -0.22f;
                if (stepCount == (int) steps.size()) { std::move (steps.begin() + 1, steps.end(), steps.begin()); --stepCount; }
                steps[(size_t) stepCount++] = { p.x + off * std::cos (ang), p.y + off * std::sin (ang), ang, 0.0f };
                lastStep = p;
            }
        }
        for (int i = 0; i < stepCount; ++i) steps[(size_t) i].age += dt;
        while (stepCount > 0 && (steps[0].age > 7.0f || ! mo)) { std::move (steps.begin() + 1, steps.begin() + stepCount, steps.begin()); --stepCount; }
        if (stepCount > 0) busy = true;
        if (haveView && view.walking) busy = true;
    }

    // ---- rings of sound: they grow, a wave that reaches an open door of its room sends a weaker one out the other side ----
    constexpr float kSpeed = 9.0f;   // metres a second on the plan (the real 343 m/s would be a flash)
    for (size_t i = 0; i < waves.size(); ++i)
    {
        auto& w = waves[i];
        w.r += kSpeed * dt;
        if (w.depth < 2 && waves.size() < 120)
            for (int q = 0; q < kPortals; ++q)
            {
                const auto& P = world.portal[q];
                if (! P.on || (w.doors >> q & 1u) || openS[q] < 0.06f) continue;
                if (! (P.a == w.room || (P.b == w.room && ! P.warp))) continue;
                const float d = std::hypot (w.x - (float) P.x, w.y - (float) P.y);
                if (w.r < d) continue;
                w.doors |= 1u << q;
                Wave c; c.depth = w.depth + 1; c.through = w.through;
                const bool fromA = P.a == w.room;
                const int other = fromA ? P.b : P.a;
                if (other < 0) continue;
                c.room = other;
                if (P.warp && fromA) { c.x = (float) P.exitPt.x; c.y = (float) P.exitPt.y; } else { c.x = (float) P.x; c.y = (float) P.y; }
                c.amp = w.amp * (0.25f + 0.5f * openS[q]) * (1.0f - w.r / w.maxR); c.maxR = std::max (2.0f, (w.maxR - d)) * 0.9f; c.r = 0.0f;
                if (c.amp > 0.05f) waves.push_back (c);   // (the vector may move: w is not used again below)
                break;
            }
    }
    waves.erase (std::remove_if (waves.begin(), waves.end(), [] (const Wave& w) { return w.r >= w.maxR || ! (w.amp > 0.0f); }), waves.end());
    if (! mo) waves.clear();
    if (! waves.empty()) busy = true;

    for (auto& rp : ripples) rp.age += dt / 0.8f;
    ripples.erase (std::remove_if (ripples.begin(), ripples.end(), [] (const Ripple& r) { return r.age >= 1.0f; }), ripples.end());
    if (! ripples.empty()) busy = true;

    // ---- hover, and the glide of the view ----
    const float hv = hover.kind != kNone ? 1.0f : 0.0f;
    hoverAmt = mo ? hoverAmt + (hv - hoverAmt) * (1.0f - std::exp (-dt * 14.0f)) : hv;
    if (active.kind != kNone || std::abs (hv - hoverAmt) > 0.01f) busy = true;
    if (easeView)
    {
        const float k = 1.0f - std::exp (-dt * 7.5f);
        sc = std::exp (std::log (sc) + (std::log (tsc) - std::log (sc)) * k);
        cx += (tcx - cx) * k; cy += (tcy - cy) * k;
        if (std::abs (std::log (tsc / sc)) < 0.002 && std::hypot (tcx - cx, tcy - cy) * sc < 0.4) { sc = tsc; cx = tcx; cy = tcy; easeView = false; }
        busy = true;
    }
    setRate (! mo ? 10 : (busy ? 60 : 30));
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
    tsc = std::min ((double) viewR.getWidth() / (x1 - x0), (double) viewR.getHeight() / (y1 - y0));
    tcx = 0.5 * (x0 + x1); tcy = 0.5 * (y0 + y1);
    if (! viewPrimed || ! sk::motion::on()) { sc = tsc; cx = tcx; cy = tcy; easeView = false; }
    else easeView = true;   // FIT and a new scene glide to their frame
    viewPrimed = true;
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

void AtlasMap::drawGlow (juce::Graphics& g, juce::Point<float> p, float radius, juce::Colour c, float alpha) const
{
    if (alpha <= 0.004f || sprites.glow.isNull()) return;
    g.setOpacity (juce::jlimit (0.0f, 1.0f, alpha));
    g.drawImage (sprites.glowIn (c), juce::Rectangle<float> (p.x - radius, p.y - radius, radius * 2.0f, radius * 2.0f), juce::RectanglePlacement::stretchToFit, false);
}
void AtlasMap::drawGlowBox (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float alpha) const
{
    if (alpha <= 0.004f || sprites.glow.isNull()) return;
    g.setOpacity (juce::jlimit (0.0f, 1.0f, alpha));
    g.drawImage (sprites.glowIn (c), r.expanded (r.getWidth() * 0.18f, r.getHeight() * 0.18f), juce::RectanglePlacement::stretchToFit, false);
}

// a small label on a dark pill, with a coloured edge, beside a point on the plan
void AtlasMap::chip (juce::Graphics& g, juce::Point<float> at, const juce::String& text, juce::Colour accent, bool above) const
{
    const float w = fSmall.getStringWidthFloat (text) + 14.0f, h = 16.0f;
    juce::Rectangle<float> r (at.x - w * 0.5f, above ? at.y - h - 6.0f : at.y + 6.0f, w, h);
    r = r.withPosition (juce::jlimit (viewR.getX() + 2.0f, std::max (viewR.getX() + 2.0f, viewR.getRight() - w - 2.0f), r.getX()),
                        juce::jlimit (viewR.getY() + 2.0f, std::max (viewR.getY() + 2.0f, viewR.getBottom() - h - 2.0f), r.getY()));
    g.setColour (fab::bg.withAlpha (0.92f)); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (accent.withAlpha (0.9f)); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    g.setColour (fab::text); g.setFont (fSmall); g.drawText (text, r, juce::Justification::centred, false);
}

// the rings of sound, each clipped to the room it travels in (outdoors: everywhere but the rooms), so a wave stops at a wall and goes on only through a door
void AtlasMap::drawWaves (juce::Graphics& g)
{
    if (waves.empty()) return;
    const bool light = ! grimoire::slate();
    for (int room = 0; room <= kRooms; ++room)
    {
        bool any = false; for (const auto& w : waves) if (w.room == room) { any = true; break; }
        if (! any) continue;
        g.saveState();
        if (room < kRooms)
        {
            const auto& R = world.room[room];
            g.reduceClipRegion (juce::Rectangle<float> (toScreen (R.x, R.y), toScreen (R.x1(), R.y1())).reduced (1.5f).toNearestInt());
        }
        else
        {
            g.reduceClipRegion (viewR.toNearestInt());
            for (int r = 0; r < kRooms; ++r) if (world.room[r].on) g.excludeClipRegion (juce::Rectangle<float> (toScreen (world.room[r].x, world.room[r].y), toScreen (world.room[r].x1(), world.room[r].y1())).toNearestInt());
        }
        for (const auto& w : waves)
        {
            if (w.room != room) continue;
            const float u = juce::jlimit (0.0f, 1.0f, w.r / w.maxR);
            const float a = w.amp * std::pow (1.0f - u, 1.6f) * (w.depth ? 0.75f : 1.0f) * std::min (1.0f, w.r * 3.0f);
            const auto c = toScreen (w.x, w.y);
            const float rr = w.r * (float) sc;
            const auto col = w.through ? juce::Colour (0xffe06a5a) : (w.depth ? atui::goldHi() : atui::gold());
            if (a > 0.2f) { g.setColour (col.withAlpha (a * (light ? 0.26f : 0.18f))); g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 4.5f); }
            g.setColour (col.withAlpha (a * (light ? 0.95f : 0.75f))); g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.3f);
        }
        g.restoreState();
    }
}

// a door: the gap, the leaf swinging to where Open is (a thin sector under it), light spilling out both sides when sound is beside it
void AtlasMap::drawDoor (juce::Graphics& g, int q)
{
    using namespace atview;
    const auto& P = world.portal[q];
    const auto c = toScreen (P.x, P.y);
    const float pop = easeOutBack (appDoor[q].t), open = juce::jlimit (0.0f, 1.0f, openS[q]);
    const bool hz = P.horizontal;
    const float half = (float) (0.5 * P.width * sc) * pop, len = half * 2.0f;
    const juce::Point<float> u = hz ? juce::Point<float> (1, 0) : juce::Point<float> (0, 1), perp = hz ? juce::Point<float> (0, 1) : juce::Point<float> (1, 0);
    const auto p0 = c - u * half, p1 = c + u * half;
    // the side the leaf swings into: the room it is "a" of
    float side = 1.0f;
    if (P.a >= 0 && P.a < kRooms) { const auto& R = world.room[P.a]; const auto rc = toScreen (R.x + 0.5 * R.w, R.y + 0.5 * R.d); side = ((rc - c).x * perp.x + (rc - c).y * perp.y) > 0 ? 1.0f : -1.0f; }
    const auto n = perp * side;
    const bool warp = P.warp;
    const auto col = warp ? impossible().interpolatedWith (juce::Colour (0xff3a2d55), 1.0f - open) : atui::gold().interpolatedWith (juce::Colour (0xffe06a5a), 1.0f - open);
    // light and sound leaking through
    const float act = doorAct[q], leak = open * (0.12f + 0.75f * act);
    if (leak > 0.03f)
    {
        const float depth = std::min (90.0f, 18.0f + len * 1.4f);
        for (int sd = -1; sd <= 1; sd += 2)
        {
            const auto o = c + perp * (float) sd * 0.0f;
            juce::Rectangle<float> r = hz ? juce::Rectangle<float> (p0.x, sd > 0 ? o.y : o.y - depth, len, depth) : juce::Rectangle<float> (sd > 0 ? o.x : o.x - depth, p0.y, depth, len);
            const auto tip = c + perp * (float) sd * depth;
            g.setGradientFill (juce::ColourGradient (col.withAlpha (std::min (0.55f, leak * 0.6f)), c.x, c.y, col.withAlpha (0.0f), tip.x, tip.y, false));
            g.fillRect (r);
        }
    }
    g.setColour (fab::bg); g.drawLine (p0.x, p0.y, p1.x, p1.y, 7.0f);
    // the swing: a faint sector from closed to where the leaf is now, and the leaf
    const float th = open * 1.45f;
    const auto tipPt = p0 + u * (len * std::cos (th)) + n * (len * std::sin (th));
    if (open > 0.04f && pop > 0.3f)
    {
        scratch.clear(); scratch.startNewSubPath (p0);
        constexpr int seg = 10;
        for (int i = 0; i <= seg; ++i) { const float a = th * (float) i / (float) seg; scratch.lineTo (p0 + u * (len * std::cos (a)) + n * (len * std::sin (a))); }
        scratch.closeSubPath();
        g.setColour (col.withAlpha (0.10f)); g.fillPath (scratch);
        g.setColour (col.withAlpha (0.25f)); g.strokePath (scratch, juce::PathStrokeType (0.8f));
    }
    g.setColour (col.withAlpha (0.55f)); g.drawLine (p0.x, p0.y, p1.x, p1.y, 3.0f);   // the opening (red when shut)
    g.setColour (fab::text.withAlpha (0.95f)); g.drawLine (p0.x, p0.y, tipPt.x, tipPt.y, 2.4f);
    g.setColour (col); g.fillEllipse (p0.x - 2.5f, p0.y - 2.5f, 5.0f, 5.0f);   // the hinge
    g.setColour (fab::text); g.setFont (fTiny);
    g.drawText (doorName[q], juce::Rectangle<float> (c.x - 8.0f, c.y - 19.0f, 16.0f, 12.0f), juce::Justification::centred, false);
}

// while something is dragged: lines to the plan's edges with its coordinates, and a ghost where the mouse is when the grid has pulled it elsewhere
void AtlasMap::drawGuides (juce::Graphics& g)
{
    if (active.kind == kNone || ! moved || panning) return;
    juce::Point<double> w {};
    juce::String size;
    switch (active.kind)
    {
        case kListener: w = { typed.getParam (pLisX), typed.getParam (pLisY) }; break;
        case kSource: w = { typed.getParam (pSource (active.idx, sfX)), typed.getParam (pSource (active.idx, sfY)) }; break;
        case kWaypoint: w = { typed.getParam (pWay (active.idx, 0)), typed.getParam (pWay (active.idx, 1)) }; break;
        case kPortal: w = { world.portal[active.idx].x, world.portal[active.idx].y }; break;
        case kPortalExit: w = { world.portal[active.idx].exitPt.x, world.portal[active.idx].exitPt.y }; break;
        case kObstacle: { const auto& O = world.obstacle[active.idx]; w = { O.x, O.y }; break; }
        case kRoomBody: case kRoomW: case kRoomE: case kRoomN: case kRoomS: { const auto& R = world.room[active.idx]; w = { R.x, R.y }; size = juce::String (R.w, 1) + " x " + juce::String (R.d, 1) + " m"; break; }
        default: return;
    }
    const auto p = toScreen (w.x, w.y);
    const bool light = ! grimoire::slate();
    g.saveState(); g.reduceClipRegion (viewR.toNearestInt());
    juce::ScopeGuard restore { [&] { g.restoreState(); } };
    g.setColour (atui::gold().withAlpha (light ? 0.55f : 0.40f));
    const float dd[2] = { 3.0f, 4.0f };
    g.drawDashedLine (juce::Line<float> (viewR.getX(), p.y, viewR.getRight(), p.y), dd, 2, 1.0f);
    g.drawDashedLine (juce::Line<float> (p.x, viewR.getY(), p.x, viewR.getBottom()), dd, 2, 1.0f);
    auto edgeLabel = [&] (const juce::String& t, juce::Rectangle<float> r)
    {
        g.setColour (fab::bg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (atui::goldHi()); g.setFont (fTiny); g.drawText (t, r, juce::Justification::centred, false);
    };
    edgeLabel ("x " + juce::String (w.x, 2), juce::Rectangle<float> (juce::jlimit (viewR.getX(), viewR.getRight() - 56.0f, p.x - 28.0f), viewR.getBottom() - 14.0f, 56.0f, 13.0f));
    edgeLabel ("y " + juce::String (w.y, 2), juce::Rectangle<float> (viewR.getX() + 2.0f, juce::jlimit (viewR.getY(), viewR.getBottom() - 14.0f, p.y - 6.5f), 56.0f, 13.0f));
    if (size.isNotEmpty()) { const float wd = fSmall.getStringWidthFloat (size) + 14.0f; chip (g, { p.x + wd * 0.5f + 8.0f, p.y + 22.0f }, size, atui::gold(), false); }
    // the ghost: where the mouse is, when the snap (or a wall's pull) put the thing somewhere else
    if (active.kind != kRoomBody && active.kind < kRoomW && dragMouse.getDistanceFrom (p) > 6.0f)
    {
        g.setColour (atui::goldHi().withAlpha (0.8f)); g.drawEllipse (dragMouse.x - 7.0f, dragMouse.y - 7.0f, 14.0f, 14.0f, 1.2f);
        g.setColour (atui::gold().withAlpha (0.35f)); g.drawLine (dragMouse.x, dragMouse.y, p.x, p.y, 1.0f);
    }
}

//------------------------------------------------------------------------------
void AtlasMap::paint (juce::Graphics& g)
{
    using namespace atview;
    updateView();
    const bool light = ! grimoire::slate(), mo = sk::motion::on();
    const juce::uint32 key = fab::bg.getARGB() * 31u + (light ? 1u : 0u);
    if (key != fontKey) { fontKey = key; fSmall = fab::sans (9.0f, true); fTiny = fab::sans (8.0f, true); fCaps = fab::sans (10.0f, true); }
    {
        juce::Colour mc[12]; for (int m = 0; m < 12; ++m) mc[m] = materialColour (m);
        sprites.ensure (key, light, getWidth(), getHeight(), fab::bg, mc);
    }
    if (srcName[0].isEmpty())
    {
        for (int s = 0; s < 8; ++s) srcName[s] = kSourceNames[s];
        for (int r = 0; r < 4; ++r) roomName[r] = juce::String ("ROOM ") + juce::String (r + 1);
        for (int q = 0; q < 6; ++q) doorName[q] = juce::String (q + 1);
    }
    beginClip (g);
    {   // the plate: gradient, vignette and grid in one image at device resolution
        const float scale = (float) g.getInternalContext().getPhysicalPixelScaleFactor();
        const BgKey k { sc, cx, cy, snapStep, getWidth(), getHeight(), key, scale };
        if (! (k == bgKey) || bgImg.isNull())
        {
            bgKey = k;
            bgImg = juce::Image (juce::Image::ARGB, juce::jmax (1, (int) std::ceil (getWidth() * scale)), juce::jmax (1, (int) std::ceil (getHeight() * scale)), false);
            juce::Graphics gi (bgImg);
            gi.addTransform (juce::AffineTransform::scale (scale));
            gi.setGradientFill (juce::ColourGradient (fab::displayTop, 0.0f, 0.0f, fab::displayBot, 0.0f, (float) getHeight(), false));
            gi.fillAll();
            gi.drawImage (sprites.vignette, getLocalBounds().toFloat());
            grid (gi);
        }
        g.saveState(); scratch.clear(); scratch.addRoundedRectangle (getLocalBounds().toFloat(), 8.0f); g.reduceClipRegion (scratch);
        g.drawImage (bgImg, getLocalBounds().toFloat()); g.restoreState();
    }

    // scale bar and compass
    {
        const double barM = sc * 10.0 > 70.0 ? 10.0 : (sc * 50.0 < 400.0 ? 50.0 : 100.0);
        const float x = viewR.getX() + 6.0f, y = viewR.getBottom() - 8.0f, bw = (float) (barM * sc);
        g.setColour (fab::dim); g.drawLine (x, y, x + bw, y, 1.5f);
        g.drawVerticalLine ((int) x, y - 3.0f, y + 3.0f); g.drawVerticalLine ((int) (x + bw), y - 3.0f, y + 3.0f);
        g.setFont (fSmall);
        g.drawText (juce::String ((int) barM) + " m", juce::Rectangle<float> (x + bw + 4.0f, y - 7.0f, 40.0f, 12.0f), juce::Justification::centredLeft, false);
        const juce::Point<float> cc (viewR.getRight() - 22.0f, viewR.getY() + 26.0f);   // a small rose: N is the ember
        g.setColour (fab::dim.withAlpha (0.5f)); g.drawEllipse (cc.x - 10.0f, cc.y - 10.0f, 20.0f, 20.0f, 1.0f);
        g.drawLine (cc.x - 10.0f, cc.y, cc.x + 10.0f, cc.y, 0.8f); g.drawLine (cc.x, cc.y, cc.x, cc.y + 10.0f, 0.8f);
        g.setColour (atui::gold()); g.drawLine (cc.x, cc.y - 13.0f, cc.x, cc.y, 2.0f);
        g.setFont (fSmall); g.drawText ("N", juce::Rectangle<float> (cc.x - 7.0f, cc.y - 26.0f, 14.0f, 12.0f), juce::Justification::centred, false);
    }

    // rooms: floors with their material, the live reverb as a glow and a pulse at the edges, a little dust that stirs with it
    for (int r = 0; r < kRooms; ++r)
    {
        const auto& R = world.room[r]; if (! R.on) continue;
        const juce::Rectangle<float> box (toScreen (R.x, R.y), toScreen (R.x1(), R.y1()));
        const float ap = smooth (appRoom[r].t), act = roomS[r];
        const float breath = mo ? 0.85f + 0.15f * std::sin (simT * 1.6f + (float) r * 1.7f) : 1.0f;
        {   // the floor: tint and texture in one cached image (rebuilt when the room's size, floor or the skin changes)
            auto& F = sprites.floor[r]; const int bw = juce::jmax (1, (int) box.getWidth()), bh = juce::jmax (1, (int) box.getHeight());
            if (F.w != bw || F.h != bh || F.mat != R.floor || F.key != key)
            {
                F.w = bw; F.h = bh; F.mat = R.floor; F.key = key; F.img = juce::Image (juce::Image::ARGB, bw, bh, true);
                juce::Graphics gi (F.img);
                gi.fillAll (materialColour (R.floor).withAlpha (light ? 0.22f : 0.14f));
                if (const auto& t = sprites.tile[juce::jlimit (0, 11, R.floor)]; ! t.isNull()) { gi.setTiledImageFill (t, 0, 0, 0.55f); gi.fillAll(); }
            }
            g.setOpacity (ap); g.drawImageAt (F.img, (int) box.getX(), (int) box.getY());
            if (act > 0.01f) { g.setColour (materialColour (R.floor).withAlpha (0.10f * act)); g.fillRect (box); }
        }
        if (act > 0.02f)
        {
            g.saveState(); g.reduceClipRegion (box.toNearestInt());
            drawGlowBox (g, box, atui::gold(), (light ? 0.38f : 0.50f) * act * breath);
            g.restoreState();
            for (int i = 0; i < 3; ++i) { g.setColour (atui::gold().withAlpha ((0.16f - 0.04f * (float) i) * act * breath)); g.drawRect (box.reduced (2.0f + 2.5f * (float) i), 2.0f); }
        }
        if (mo)   // dust in the air: six motes a room on slow loops, quicker when the room rings
        {
            for (int i = 0; i < 6; ++i)
            {
                const float f = (float) i, tt = moteT[r] * (0.11f + 0.017f * f);
                const float px = box.getX() + box.getWidth() * (0.5f + 0.44f * std::sin (tt * 1.3f + f * 2.1f + (float) r));
                const float py = box.getY() + box.getHeight() * (0.5f + 0.42f * std::sin (tt * 0.9f + f * 1.3f + 0.7f * (float) r + 1.0f));
                const float a = (0.10f + 0.10f * std::sin (tt * 4.0f + f)) * ap;
                g.setColour (atui::bone().withAlpha (a + 0.1f * act)); g.fillEllipse (px - 1.1f, py - 1.1f, 2.2f, 2.2f);
            }
        }
    }

    drawWaves (g);

    // walls, labels, what is in each room
    for (int r = 0; r < kRooms; ++r)
    {
        const auto& R = world.room[r]; if (! R.on) continue;
        const juce::Rectangle<float> box (toScreen (R.x, R.y), toScreen (R.x1(), R.y1()));
        const float ap = smooth (appRoom[r].t);
        g.setColour (fab::bg.withAlpha (0.75f * ap)); g.drawRect (box.expanded (1.5f), 1.5f);
        g.setColour (materialColour (R.wall).withAlpha (0.95f * ap)); g.drawRect (box, 3.0f);
        g.setColour (juce::Colours::white.withAlpha ((light ? 0.30f : 0.10f) * ap)); g.drawRect (box.reduced (2.0f), 1.0f);
        const bool here = haveView && view.lisRoom == r;
        if (here)   // you stand in this room: corner brackets
        {
            const float p = mo ? 0.65f + 0.35f * std::sin (simT * 2.4f) : 1.0f, L = std::min (14.0f, std::min (box.getWidth(), box.getHeight()) * 0.25f);
            g.setColour (atui::goldHi().withAlpha (0.9f * p));
            const auto b = box.expanded (5.0f);
            for (int cx_ = 0; cx_ < 2; ++cx_) for (int cy_ = 0; cy_ < 2; ++cy_)
            {
                const float x = cx_ ? b.getRight() : b.getX(), y = cy_ ? b.getBottom() : b.getY(), dx = cx_ ? -L : L, dy = cy_ ? -L : L;
                g.drawLine (x, y, x + dx, y, 1.8f); g.drawLine (x, y, x, y + dy, 1.8f);
            }
        }
        g.setColour (fab::text.withAlpha (0.88f)); g.setFont (fCaps);
        g.drawText (roomName[r] + (here ? "  \xc2\xb7  YOU" : ""), box.withHeight (14.0f).translated (7.0f, 4.0f), juce::Justification::centredLeft, false);
        const double dk[3] = { R.w, R.d, R.h };
        if (std::memcmp (dk, dimsKey[r], sizeof dk) != 0) { std::memcpy (dimsKey[r], dk, sizeof dk); dims[r] = juce::String (R.w, 1) + " x " + juce::String (R.d, 1) + " x " + juce::String (R.h, 1) + " m"; }
        g.setColour (fab::dim); g.setFont (fSmall);
        g.drawText (dims[r], box.withTrimmedTop (box.getHeight() - 15.0f).translated (7.0f, 0.0f), juce::Justification::centredLeft, false);
        if (box.getWidth() > 120.0f && box.getHeight() > 60.0f)
        {   // wall, floor and ceiling as three chips; the room's reverb as a bar
            const int mats[3] = { R.wall, R.floor, R.ceil };
            for (int i = 0; i < 3; ++i)
            {
                const juce::Rectangle<float> chipR (box.getRight() - 12.0f - 12.0f * (float) (2 - i), box.getBottom() - 14.0f, 9.0f, 9.0f);
                g.setColour (materialColour (mats[i])); g.fillRoundedRectangle (chipR, 2.0f);
                g.setColour (fab::bg.withAlpha (0.8f)); g.drawRoundedRectangle (chipR, 2.0f, 1.0f);
            }
            const juce::Rectangle<float> bar (box.getRight() - 46.0f, box.getY() + 9.0f, 38.0f, 3.5f);
            g.setColour (fab::faint.withAlpha (0.8f)); g.fillRoundedRectangle (bar, 1.7f);
            g.setColour (atui::gold()); g.fillRoundedRectangle (bar.withWidth (std::max (2.0f, bar.getWidth() * roomS[r])), 1.7f);
        }
    }

    // doors
    for (int q = 0; q < kPortals; ++q) if (world.portal[q].on) drawDoor (g, q);

    // impossible doors: the door is violet and ringed, a dashed violet way runs from it to its exit in the other room, which is
    // outlined in violet and says which door opens into it. A pill at the foot of the plan counts them, so it is never missed.
    {
        const float pulse = mo ? 0.5f + 0.5f * std::sin (simT * 2.2f) : 0.5f;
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
            g.setFont (fSmall); g.setColour (impossible());
            g.drawText (juce::String ("DOOR ") + juce::String (q + 1) + " OPENS HERE", box.withTrimmedTop (18.0f).withHeight (13.0f).translated (7.0f, 0.0f), juce::Justification::centredLeft, false);
            // the way: a curve that bulges to one side, so it cannot be mistaken for a wall or a path; light runs along it
            const juce::Point<float> mid { 0.5f * (a.x + b.x) + 0.18f * (b.y - a.y), 0.5f * (a.y + b.y) - 0.18f * (b.x - a.x) };
            scratch.clear(); scratch.startNewSubPath (a); scratch.quadraticTo (mid, b);
            const float dd[2] = { 7.0f, 5.0f }; juce::Path dashed; juce::PathStrokeType (2.2f).createDashedStroke (dashed, scratch, dd, 2);
            g.setColour (fab::bg); g.strokePath (scratch, juce::PathStrokeType (4.5f)); g.setColour (impossible()); g.fillPath (dashed);
            if (mo)
                for (int i = 0; i < 3; ++i)
                {
                    const float t = std::fmod (simT * 0.45f + (float) i / 3.0f, 1.0f), mt = 1.0f - t;
                    const juce::Point<float> pt = a * (mt * mt) + mid * (2.0f * mt * t) + b * (t * t);
                    drawGlow (g, pt, 9.0f, impossible(), 0.8f * std::sin (t * juce::MathConstants<float>::pi));
                }
            g.setColour (impossible().withAlpha (0.35f + 0.4f * pulse)); g.drawEllipse (a.x - 10.0f - 3.0f * pulse, a.y - 10.0f - 3.0f * pulse, 20.0f + 6.0f * pulse, 20.0f + 6.0f * pulse, 2.0f);
            drawGlow (g, b, 18.0f + 8.0f * pulse, impossible(), 0.55f);
            g.setColour (fab::bg); g.fillEllipse (b.x - 9.0f, b.y - 9.0f, 18.0f, 18.0f);
            g.setColour (impossible()); g.drawEllipse (b.x - 9.0f, b.y - 9.0f, 18.0f, 18.0f, 2.4f);
            g.setFont (fCaps); g.drawText (doorName[q], juce::Rectangle<float> (b.x - 8.0f, b.y - 7.0f, 16.0f, 14.0f), juce::Justification::centred, false);
        }
        if (nWarp > 0)
        {
            const juce::Rectangle<float> pill (viewR.getCentreX() - 105.0f, viewR.getBottom() - 25.0f, 210.0f, 18.0f);
            g.setColour (impossible().withAlpha (0.92f)); g.fillRoundedRectangle (pill, 9.0f);
            g.setColour (juce::Colour (0xff1a1230)); g.setFont (fCaps);
            g.drawText (juce::String ("IMPOSSIBLE DOORS ON: ") + list, pill, juce::Justification::centred, false);
        }
    }
    // objects
    for (int o = 0; o < kObstacles; ++o)
    {
        const auto& O = world.obstacle[o]; if (! O.on) continue;
        const float ap = smooth (appObj[o].t);
        const juce::Rectangle<float> box = juce::Rectangle<float> (toScreen (O.x, O.y), toScreen (O.x1(), O.y1())).withSizeKeepingCentre (std::abs (toScreen (O.x1(), O.y1()).x - toScreen (O.x, O.y).x) * (0.6f + 0.4f * easeOutBack (appObj[o].t)), std::abs (toScreen (O.x1(), O.y1()).y - toScreen (O.x, O.y).y) * (0.6f + 0.4f * easeOutBack (appObj[o].t)));
        g.setColour (fab::bg.withAlpha (0.55f * ap)); g.fillRect (box.translated (2.5f, 2.5f));   // a soft drop so it stands in the room
        g.setColour (materialColour (O.mat).withAlpha (0.55f * ap)); g.fillRect (box);
        if (const auto& t = sprites.tile[juce::jlimit (0, 11, O.mat)]; ! t.isNull()) { g.setTiledImageFill (t, (int) box.getX(), (int) box.getY(), 0.8f * ap); g.fillRect (box); }
        g.setColour (materialColour (O.mat).withAlpha (ap)); g.drawRect (box, 1.5f);
        g.setColour (fab::text.withAlpha (0.8f * ap)); g.setFont (fTiny);
        g.drawText (doorName[o], box, juce::Justification::centred, false);
    }
    // the path: a dashed line that marches towards the next waypoint, and where you are on it
    if (typed.getParam (pPathOn) > 0.5f)
    {
        const int n = juce::jlimit (2, kWay, (int) std::lround (typed.getParam (pPathCount)));
        scratch.clear();
        for (int w = 0; w < n; ++w) { const auto p = toScreen (typed.getParam (pWay (w, 0)), typed.getParam (pWay (w, 1))); if (w == 0) scratch.startNewSubPath (p); else scratch.lineTo (p); }
        const float dash[2] = { 5.0f, 4.0f }; juce::Path d; juce::PathStrokeType (1.4f).createDashedStroke (d, scratch, dash, 2, juce::AffineTransform(), 1.0f);
        g.setColour (atui::bone().withAlpha (0.8f)); g.fillPath (d);
        for (int w = 0; w < n; ++w)
        {
            const auto p = toScreen (typed.getParam (pWay (w, 0)), typed.getParam (pWay (w, 1)));
            const bool h = (hover.kind == kWaypoint && hover.idx == w) || (sel.kind == kWaypoint && sel.idx == w);
            g.setColour (fab::bg); g.fillEllipse (p.x - 5.5f, p.y - 5.5f, 11.0f, 11.0f); g.setColour (h ? atui::goldHi() : atui::bone()); g.drawEllipse (p.x - 5.5f, p.y - 5.5f, 11.0f, 11.0f, h ? 2.0f : 1.5f);
            g.setFont (fTiny); g.drawText (juce::String (w + 1), juce::Rectangle<float> (p.x - 6.0f, p.y - 5.5f, 12.0f, 11.0f), juce::Justification::centred, false);
            g.setFont (fSmall); g.setColour (atui::bone()); g.drawText (juce::String (typed.getParam (pWay (w, 2)), 1) + " s", juce::Rectangle<float> (p.x + 7.0f, p.y - 6.0f, 46.0f, 12.0f), juce::Justification::centredLeft, false);
        }
    }

    // the lines from each live source to you: brighter the louder, dotted when the sound has to go through a wall
    const auto lisP = toScreen (haveView ? view.lisX : typed.getParam (pLisX), haveView ? view.lisY : typed.getParam (pLisY));
    if (haveView)
        for (int s = 0; s < kSources; ++s)
        {
            if (lvl[s] < 0.03f || typed.getParam (pSource (s, sfOn)) < 0.5f) continue;
            const auto p = toScreen (typed.getParam (pSource (s, sfX)), typed.getParam (pSource (s, sfY)));
            g.setColour ((view.src[s].through ? juce::Colour (0xffe06a5a) : atui::gold()).withAlpha (0.05f + 0.22f * lvl[s]));
            if (view.src[s].through || view.src[s].hops > 0) { const float dd[2] = { 2.0f, 4.0f }; g.drawDashedLine (juce::Line<float> (p, lisP), dd, 2, 1.0f); }
            else g.drawLine (p.x, p.y, lisP.x, lisP.y, 1.0f);
        }

    // the sources: a dot, its level as a ring round it (with a peak mark), a glow that follows the level, sparks when it runs hot
    for (int s = 0; s < kSources; ++s)
    {
        if (typed.getParam (pSource (s, sfOn)) < 0.5f) continue;
        const auto p = toScreen (typed.getParam (pSource (s, sfX)), typed.getParam (pSource (s, sfY)));
        const float L = lvl[s], pop = easeOutBack (appSrc[s].t), rad = 6.5f * pop;
        const bool live = haveView && view.src[s].active, hot = (hover.kind == kSource && hover.idx == s) || (sel.kind == kSource && sel.idx == s);
        if (live) drawGlow (g, p, 14.0f + 30.0f * L, atui::gold(), (light ? 0.35f : 0.20f) + 0.55f * L);
        if (appSrc[s].t < 1.0f && appSrc[s].t > 0.0f) { g.setColour (atui::goldHi().withAlpha (0.6f * (1.0f - appSrc[s].t))); const float rr = 6.0f + 22.0f * appSrc[s].t; g.drawEllipse (p.x - rr, p.y - rr, rr * 2.0f, rr * 2.0f, 1.2f); }
        if (aimShown (s))   // the beam (narrower and brighter the more focused) and the arrow to drag
        {
            const float f = typed.getParam (pAim (s, afFocus)) * 0.01f, a = (float) aimOf (s);
            if (f > 0.0f)
            {
                const float half = juce::degreesToRadians (120.0f - 90.0f * f), len = kAimR + 30.0f; const auto c = atui::goldHi();
                scratch.clear(); scratch.addPieSegment (p.x - len, p.y - len, 2.0f * len, 2.0f * len, a - half, a + half, 0.0f);
                g.setGradientFill (juce::ColourGradient (c.withAlpha (0.3f + 0.25f * f), p.x, p.y, c.withAlpha (0.03f), p.x + len, p.y, true)); g.fillPath (scratch);
                g.setColour (c.withAlpha (0.35f + 0.3f * L)); g.strokePath (scratch, juce::PathStrokeType (0.8f));   // an aimed source is a cone, like the one you carry
            }
            const auto h = aimHandle (s); const auto col = f > 0.0f ? atui::goldHi() : fab::dim;
            g.setColour (col.withAlpha (0.85f)); g.drawLine (juce::Line<float> (p, h).withShortenedStart (8.0f).withShortenedEnd (4.0f), 1.6f);
            scratch.clear(); scratch.addTriangle (0.0f, -6.0f, 5.0f, 4.0f, -5.0f, 4.0f); scratch.applyTransform (juce::AffineTransform::rotation (a).translated (h.x, h.y));
            g.setColour (col); g.fillPath (scratch); g.setColour (fab::bg); g.strokePath (scratch, juce::PathStrokeType (1.0f));
        }
        // level ring: 270 degrees, open at the bottom
        const float a0 = -0.75f * juce::MathConstants<float>::pi, sweep = 1.5f * juce::MathConstants<float>::pi, ringR = 11.5f;
        scratch.clear(); scratch.addCentredArc (p.x, p.y, ringR, ringR, 0.0f, a0, a0 + sweep, true);
        g.setColour (fab::dim.withAlpha (light ? 0.35f : 0.28f)); g.strokePath (scratch, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (L > 0.01f)
        {
            scratch.clear(); scratch.addCentredArc (p.x, p.y, ringR, ringR, 0.0f, a0, a0 + sweep * L, true);
            g.setColour ((L > 0.92f ? juce::Colour (0xffe06a5a) : (L > 0.75f ? atui::goldHi() : atui::gold())));
            g.strokePath (scratch, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        if (peak[s] > 0.03f)
        {
            const float ang = a0 + sweep * peak[s];
            g.setColour (fab::text); g.drawLine (p.x + std::sin (ang) * (ringR - 3.2f), p.y - std::cos (ang) * (ringR - 3.2f), p.x + std::sin (ang) * (ringR + 3.2f), p.y - std::cos (ang) * (ringR + 3.2f), 1.6f);
        }
        embers.feed ({ p.x, p.y - ringR }, L, 0.0f, -1.0f, s);
        // the dot
        const auto body = live ? atui::gold().interpolatedWith (atui::goldHi(), L) : fab::dim;
        g.setColour (fab::bg); g.fillEllipse (p.x - rad - 1.5f, p.y - rad - 1.5f, (rad + 1.5f) * 2.0f, (rad + 1.5f) * 2.0f);
        g.setColour (body); g.fillEllipse (p.x - rad, p.y - rad, rad * 2.0f, rad * 2.0f);
        if (hot) { g.setColour (atui::goldHi()); g.drawEllipse (p.x - rad - 1.0f, p.y - rad - 1.0f, rad * 2.0f + 2.0f, rad * 2.0f + 2.0f, 1.4f); }
        g.setColour (light ? juce::Colour (0xfffdf6e6) : fab::bg); g.setFont (fTiny); g.drawText (srcName[s], juce::Rectangle<float> (p.x - 8.0f, p.y - 6.0f, 16.0f, 12.0f), juce::Justification::centred, false);
        if (haveView && live && view.src[s].through) { g.setColour (juce::Colour (0xffe06a5a)); g.drawEllipse (p.x - 16.0f, p.y - 16.0f, 32.0f, 32.0f, 1.0f); }
    }

    // you: a cone of where you face, a halo that swells with what you hear, a trail of footprints that fades
    {
        const float hd = haveView ? view.heading : 0.0f, pop = easeOutBack (appLis.t);
        const bool lh = hover.kind == kListener || sel.kind == kListener;
        for (int i = 0; i < stepCount; ++i)
        {
            const auto& st = steps[(size_t) i];
            const float a = juce::jlimit (0.0f, 1.0f, 1.0f - st.age / 7.0f);
            const auto sp = toScreen (st.x, st.y);
            scratch.clear(); scratch.addEllipse (-1.7f, -2.8f, 3.4f, 5.6f);
            scratch.applyTransform (juce::AffineTransform::rotation (st.ang).translated (sp.x, sp.y));
            g.setColour (fab::text.withAlpha (a * a * 0.55f)); g.fillPath (scratch);
        }
        const float cone = juce::jlimit (28.0f, 90.0f, (float) (3.2 * sc)), half = 0.66f;
        scratch.clear(); scratch.addPieSegment (lisP.x - cone, lisP.y - cone, cone * 2.0f, cone * 2.0f, hd - half, hd + half, 0.0f);
        g.setGradientFill (juce::ColourGradient (fab::text.withAlpha (light ? 0.34f : 0.26f), lisP.x, lisP.y, fab::text.withAlpha (0.0f), lisP.x + std::sin (hd) * cone, lisP.y - std::cos (hd) * cone, false));
        g.fillPath (scratch);
        g.setColour (fab::text.withAlpha (0.28f)); g.strokePath (scratch, juce::PathStrokeType (0.8f));
        drawGlow (g, lisP, (18.0f + 22.0f * outLvl + (mo ? 2.0f * std::sin (simT * 2.0f) : 0.0f)) * pop, atui::bone(), (light ? 0.45f : 0.35f) + 0.4f * outLvl);
        scratch.clear(); scratch.addTriangle (0.0f, -12.0f * pop, 7.5f * pop, 8.0f * pop, -7.5f * pop, 8.0f * pop);
        scratch.applyTransform (juce::AffineTransform::rotation (hd).translated (lisP.x, lisP.y));
        g.setColour (fab::text); g.fillPath (scratch);
        g.setColour (fab::bg); g.strokePath (scratch, juce::PathStrokeType (1.4f));
        if (lh) { g.setColour (atui::goldHi()); g.drawEllipse (lisP.x - 15.0f, lisP.y - 15.0f, 30.0f, 30.0f, 1.2f); }
        if (haveView && view.walking) { g.setColour (fab::dim); g.setFont (fSmall); g.drawText (juce::String (view.speed, 1) + " m/s", juce::Rectangle<float> (lisP.x + 12.0f, lisP.y + 6.0f, 60.0f, 12.0f), juce::Justification::centredLeft, false); }
    }

    // a cue between you and one source (hovered, selected, or the loudest while you walk): the distance, what reaches you, and the Doppler shift
    if (haveView)
    {
        int cue = hover.kind == kSource ? hover.idx : (sel.kind == kSource ? sel.idx : -1);
        if (cue < 0 && view.walking) { float best = 0.08f; for (int s = 0; s < kSources; ++s) if (lvl[s] > best) { best = lvl[s]; cue = s; } }
        if (cue >= 0 && typed.getParam (pSource (cue, sfOn)) > 0.5f)
        {
            const auto& sv = view.src[cue];
            const auto sp = toScreen (typed.getParam (pSource (cue, sfX)), typed.getParam (pSource (cue, sfY)));
            const float dd[2] = { 4.0f, 3.0f };
            g.setColour (atui::goldHi().withAlpha (0.8f)); g.drawDashedLine (juce::Line<float> (lisP, sp), dd, 2, 1.2f);
            juce::String t = juce::String (srcName[cue]) + "  " + juce::String (sv.distance, 1) + " m  " + juce::String (juce::roundToInt (sv.directDb)) + " dB";
            if (sv.hops > 0) t += "  via " + juce::String (sv.hops) + (sv.hops == 1 ? " door" : " doors");
            else if (sv.through) t += "  through a wall";
            if (view.walking && typed.getParam (pDoppler) > 0.5f)
            {
                const float dx = (float) (typed.getParam (pSource (cue, sfX))) - view.lisX, dy = (float) (typed.getParam (pSource (cue, sfY))) - view.lisY, dl = std::max (0.01f, std::hypot (dx, dy));
                const float lv = std::hypot (lisVel.x, lisVel.y), sp_ = view.speed > 0.05f && lv > 0.05f ? view.speed / lv : 0.0f;   // the engine's speed, along the way you are moving
                const float vr = (lisVel.x * dx + lisVel.y * dy) / dl * sp_;   // m/s towards the source
                const float cents = 1200.0f * std::log2 (1.0f + juce::jlimit (-40.0f, 40.0f, vr) / 343.0f);
                if (std::abs (cents) > 1.5f) t += juce::String ("  ") + (cents > 0 ? "+" : "") + juce::String (juce::roundToInt (cents)) + " c";
            }
            chip (g, { 0.5f * (lisP.x + sp.x), 0.5f * (lisP.y + sp.y) }, t, atui::goldHi());
        }
    }

    // rings where something was added or a door was thrown
    for (const auto& rp : ripples)
    {
        const auto c = toScreen (rp.x, rp.y);
        const float u = rp.age, rr = 8.0f + 46.0f * (1.0f - (1.0f - u) * (1.0f - u));
        g.setColour ((rp.kind == 1 ? impossible() : atui::goldHi()).withAlpha (0.8f * (1.0f - u))); g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.8f * (1.0f - u) + 0.4f);
    }

    // what the pointer is over: a soft halo (and how to use it); what is selected: a ring that breathes
    if (hover.kind != kNone && active.kind == kNone && hoverAmt > 0.02f)
    {
        juce::Rectangle<float> r; bool circle = true;
        switch (hover.kind)
        {
            case kRoomBody: case kRoomW: case kRoomE: case kRoomN: case kRoomS: { const auto& R = world.room[hover.idx]; r = juce::Rectangle<float> (toScreen (R.x, R.y), toScreen (R.x1(), R.y1())); circle = false; break; }
            case kObstacle: { const auto& O = world.obstacle[hover.idx]; r = juce::Rectangle<float> (toScreen (O.x, O.y), toScreen (O.x1(), O.y1())).expanded (3.0f); circle = false; break; }
            case kPortal: case kPortalJamb: { const auto c = toScreen (world.portal[hover.idx].x, world.portal[hover.idx].y); r = juce::Rectangle<float> (c.x - 14.0f, c.y - 14.0f, 28.0f, 28.0f); break; }
            case kPortalExit: { const auto c = toScreen (world.portal[hover.idx].exitPt.x, world.portal[hover.idx].exitPt.y); r = juce::Rectangle<float> (c.x - 16.0f, c.y - 16.0f, 32.0f, 32.0f); break; }
            case kSource: { const auto c = toScreen (typed.getParam (pSource (hover.idx, sfX)), typed.getParam (pSource (hover.idx, sfY))); r = juce::Rectangle<float> (c.x - 16.0f, c.y - 16.0f, 32.0f, 32.0f); break; }
            case kWaypoint: { const auto c = toScreen (typed.getParam (pWay (hover.idx, 0)), typed.getParam (pWay (hover.idx, 1))); r = juce::Rectangle<float> (c.x - 12.0f, c.y - 12.0f, 24.0f, 24.0f); break; }
            case kListener: r = juce::Rectangle<float> (lisP.x - 16.0f, lisP.y - 16.0f, 32.0f, 32.0f); break;
            default: break;
        }
        if (! r.isEmpty())
        {
            if (circle) { drawGlow (g, r.getCentre(), r.getWidth() * 0.9f, atui::goldHi(), 0.7f * hoverAmt); g.setColour (atui::goldHi().withAlpha (0.5f * hoverAmt)); g.drawEllipse (r.reduced (3.0f), 1.0f); }
            else { g.setColour (atui::goldHi().withAlpha (0.07f * hoverAmt)); g.fillRect (r); }
            if (hover.kind == kRoomW || hover.kind == kRoomE || hover.kind == kRoomN || hover.kind == kRoomS)   // the edge you would take
            {
                const auto& R = world.room[hover.idx]; const auto a = toScreen (R.x, R.y), b = toScreen (R.x1(), R.y1());
                g.setColour (atui::goldHi().withAlpha (0.95f * hoverAmt));
                if (hover.kind == kRoomW) g.drawLine (a.x, a.y, a.x, b.y, 4.0f); else if (hover.kind == kRoomE) g.drawLine (b.x, a.y, b.x, b.y, 4.0f);
                else if (hover.kind == kRoomN) g.drawLine (a.x, a.y, b.x, a.y, 4.0f); else g.drawLine (a.x, b.y, b.x, b.y, 4.0f);
            }
            if (hover.kind == kPortal) chip (g, { toScreen (world.portal[hover.idx].x, world.portal[hover.idx].y).x, toScreen (world.portal[hover.idx].x, world.portal[hover.idx].y).y - 14.0f }, world.portal[hover.idx].open > 0.5 ? "click: close  \xc2\xb7  wheel: open amount" : "click: open  \xc2\xb7  wheel: open amount", atui::gold());
            else if (hover.kind == kListener && haveView) chip (g, { lisP.x, lisP.y - 12.0f }, juce::String (view.walking ? "walking " + juce::String (view.speed, 1) + " m/s" : "standing") + (view.lisRoom < kRooms ? "  in room " + juce::String (view.lisRoom + 1) : juce::String ("  outdoors")), atui::gold());
        }
    }
    {
        juce::Rectangle<float> r; bool circle = false;
        switch (sel.kind)
        {
            case kRoomBody: case kRoomW: case kRoomE: case kRoomN: case kRoomS: { const auto& R = world.room[sel.idx]; r = juce::Rectangle<float> (toScreen (R.x, R.y), toScreen (R.x1(), R.y1())).expanded (4.0f); break; }
            case kObstacle: { const auto& O = world.obstacle[sel.idx]; r = juce::Rectangle<float> (toScreen (O.x, O.y), toScreen (O.x1(), O.y1())).expanded (4.0f); break; }
            case kPortal: case kPortalJamb: { const auto c = toScreen (world.portal[sel.idx].x, world.portal[sel.idx].y); r = juce::Rectangle<float> (c.x - 13.0f, c.y - 13.0f, 26.0f, 26.0f); circle = true; break; }
            case kPortalExit: { const auto c = toScreen (world.portal[sel.idx].exitPt.x, world.portal[sel.idx].exitPt.y); r = juce::Rectangle<float> (c.x - 15.0f, c.y - 15.0f, 30.0f, 30.0f); circle = true; break; }
            case kSource: { const auto c = toScreen (typed.getParam (pSource (sel.idx, sfX)), typed.getParam (pSource (sel.idx, sfY))); r = juce::Rectangle<float> (c.x - 18.0f, c.y - 18.0f, 36.0f, 36.0f); circle = true; break; }
            case kWaypoint: { const auto c = toScreen (typed.getParam (pWay (sel.idx, 0)), typed.getParam (pWay (sel.idx, 1))); r = juce::Rectangle<float> (c.x - 11.0f, c.y - 11.0f, 22.0f, 22.0f); circle = true; break; }
            case kListener: { r = juce::Rectangle<float> (lisP.x - 17.0f, lisP.y - 17.0f, 34.0f, 34.0f); circle = true; break; }
            default: break;
        }
        if (! r.isEmpty())
        {
            const float br = mo ? 0.5f + 0.5f * std::sin (simT * 3.0f) : 1.0f;
            g.setColour (atui::goldHi().withAlpha (0.55f + 0.4f * br));
            if (circle) g.drawEllipse (r.expanded (br * 1.2f), 1.6f);
            else
            {
                const float dd[2] = { 6.0f, 3.0f }; juce::Path rp; rp.addRectangle (r); juce::Path dp;
                juce::PathStrokeType (1.6f).createDashedStroke (dp, rp, dd, 2, juce::AffineTransform(), 1.0f); g.fillPath (dp);
            }
        }
    }
    drawGuides (g);
    embers.draw (g, atui::goldHi(), atui::gold());
    g.setColour (fab::dim); g.setFont (fab::sans (10.0f, false));
    g.drawText (status(), juce::Rectangle<float> (viewR.getX() + 6.0f, viewR.getY() + 1.0f, viewR.getWidth() - 40.0f, 14.0f), juce::Justification::centredLeft, true);   // (1.18.0: under the toolbar; the buttons covered it)
    endClip (g);
}
//------------------------------------------------------------------------------
void AtlasMap::mouseMove (const juce::MouseEvent& e)
{
    updateView(); mousePos = e.position;
    { const auto nh = hitTest (e.position); if (nh.kind != hover.kind || nh.idx != hover.idx) hoverAmt = 0.0f; hover = nh; }
    setMouseCursor (hover.kind == kNone ? juce::MouseCursor::NormalCursor : (hover.kind == kRoomW || hover.kind == kRoomE || (hover.kind == kPortalJamb && world.portal[hover.idx].horizontal) ? juce::MouseCursor::LeftRightResizeCursor
                    : (hover.kind == kRoomN || hover.kind == kRoomS || hover.kind == kPortalJamb ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::DraggingHandCursor)));
}

void AtlasMap::mouseDown (const juce::MouseEvent& e)
{
    updateView(); active = hitTest (e.position); moved = false; panning = false; dragMouse = e.position;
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
    dragMouse = e.position;
    if (panning) { cx = panC0.x - (e.position.x - panFrom.x) / sc; cy = panC0.y - (e.position.y - panFrom.y) / sc; tcx = cx; tcy = cy; tsc = sc; easeView = false; return; }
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
    tsc = sc; tcx = cx; tcy = cy; easeView = false;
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
    g.saveState(); g.reduceClipRegion (getLocalBounds().reduced (1));   // (a plain rectangle: a rounded clip makes every later draw slower; the plate image carries the round corners)
}
void AtlasMap::endClip (juce::Graphics& g)
{
    g.restoreState();
    g.setColour (atui::gold().withAlpha (0.55f)); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 8.0f, 1.0f);
}
void AtlasMap::grid (juce::Graphics& g)
{
    // a line every ten metres (and fainter every five when zoomed in)
    g.setColour (fab::faint.withAlpha (grimoire::slate() ? 0.5f : 0.30f));
    const auto a = toWorld (viewR.getTopLeft()), b = toWorld (viewR.getBottomRight());
    const double step = (snapStep > 0.0 && sc * snapStep >= 7.0) ? snapStep : (sc * 10.0 > 40.0 ? 5.0 : 10.0);
    for (double x = std::floor (a.x / step) * step; x <= b.x; x += step) { const float px = toScreen (x, 0).x; g.drawVerticalLine ((int) px, viewR.getY(), viewR.getBottom()); }
    for (double y = std::floor (a.y / step) * step; y <= b.y; y += step) { const float py = toScreen (0, y).y; g.drawHorizontalLine ((int) py, viewR.getX(), viewR.getRight()); }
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
        { "Window to the Yard", "Homes" }, { "Dry Studio (no rooms)", "Homes" }, { "Behind the Wall", "Homes" }, { "Impossible Door", "Homes" }, { "Closet off the Cathedral", "Halls" }, { "Two Doors, Two Ways", "Halls" },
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
    const int pw = 284, ph = 188, ph1 = 226, gx = sk::metrics::kInset, y1 = 366, y2 = y1 + ph1 + sk::metrics::kGap;   // (1.21.0: the first row is 38 px taller, for three more ROOMS controls)
       // 16 px inset, 8 px gaps
    auto P = [this] (const char* n, int x, int y, int w, int h) { panels.push_back ({ n, { x, y, w, h } }); return (int) panels.size() - 1; };
    P ("WORLD", gx, y1, pw, ph1); P ("ROOMS", gx + pw + 8, y1, pw, ph1); P ("SELECTED", gx + 2 * (pw + 8), y1, pw, ph1 + ph + 8 - 158);
    P ("THE WALK", gx, y2, pw, ph); P ("OUTDOORS", gx + pw + 8, y2, pw, ph);
    P ("OUTPUT", gx + 2 * (pw + 8), y1 + ph1 + ph + 8 - 150, pw, 150);
    layout.resize (panels.size());
    auto add = [this] (int panel, juce::Component& c) { layout[(size_t) panel].push_back (&c); addAndMakeVisible (c); };
    add (0, mini (pRolloff, "ROLLOFF")); add (0, mini (pRefDist, "REFERENCE")); add (0, mini (pMaxDist, "MAX DISTANCE")); add (0, mini (pSmooth, "SMOOTHING"));
    add (0, toggle (pDoppler, "Doppler")); add (0, toggle (pAir, "Air absorption"));
    add (1, mini (pReverb, "REVERB")); add (1, mini (pEarly, "EARLY ECHOES")); add (1, mini (pEarlyOrder, "EARLY ORDER")); add (1, mini (pScatter, "SCATTERING"));
    add (1, mini (pWallLoss, "WALL LOSS")); add (1, mini (pTimeScale, "TIMING SCALE")); add (1, toggle (pAutoTime, "Auto timing"));
    add (1, mini (pCoupling, "COUPLING")); add (1, mini (pTailPos, "TAIL POSITION")); add (1, mini (pRoutes, "ROUTES"));   // (1.21.0)   // (2026-12-14: Keep level moved here, nine controls overflowed the 160 px WORLD panel onto THE WALK)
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
