#include "ChiselEditor.h"
#include "ChiselAssets.h"
#include <algorithm>
#include <cmath>

using namespace rkn;
using namespace sk::con;

namespace
{
    constexpr double kFLo = 20.0, kFHi = 20000.0, kRange = 12.0;   // the screen shows +-12 dB (a node can go to +-18: its dot stays on the edge)
    const juce::Colour kNodeCol[kNodes] = { juce::Colour (0xffa78bfa), juce::Colour (0xffe879f9), juce::Colour (0xfff472b6), juce::Colour (0xfffb7185), juce::Colour (0xff7c7ff5), juce::Colour (0xff86efac) };
    const juce::Colour kAutoCol (0xff5eead4), kRoomCol (0xff6ea8ff), kQuietCol (0xff6ea8ff), kLoudCol (0xffffa24c), kOnCol (0xffee8f2e), kDark (0xff0a0d0c), kDeep (0xff2a2114);
    constexpr int kBoxW = 322, kBoxH = 106;
    juce::String hz (double f) { return f >= 10000.0 ? juce::String (f / 1000.0, 1) + " KHZ" : f >= 1000.0 ? juce::String (f / 1000.0, 2) + " KHZ" : juce::String (juce::roundToInt (f)) + " HZ"; }
    juce::String signedDb (double v, int dp = 1) { return (v > 0.0 ? "+" : "") + juce::String (v, dp) + " DB"; }
    juce::String plainDb (double v) { const double a = std::abs (v); return juce::String (a, std::abs (a - std::round (a)) < 0.05 ? 0 : 1) + " DB"; }
    bool settingKept (int i) { return i != pHear && i != pListen && i != pMbSolo && i != pAnSpeed && i != pAnRange && i != pAnSlope; }   // UNDO leaves these alone
}

juce::AudioProcessorEditor* ChiselTraits::createEditor (sk::SkProcessorBase& p)
{
    sk::con::crt = true;                                                            // the CRT look on the screens in the dark skin
    setColours (juce::Colour (0xffffd9a8), juce::Colour (0xffee8f2e), juce::Colour (0xff181410), juce::Colour (0xfff2e8d8), juce::Colour (0xff9a8a78));
    skc::grimoireAccent() = { juce::Colour (0xffffd9a8), juce::Colour (0xffffeed4), juce::Colour (0xffd8d2c4), juce::Colour (0xffffb870) };
    auto& P = sk::rite::pal();
    P.bg = juce::Colour (0xff181410); P.panel = juce::Colour (0xff232019); P.line = juce::Colour (0xff6f6a5d); P.ink = juce::Colour (0xfff2e8d8);
    P.dim = juce::Colour (0xff9a8a78); P.accent = juce::Colour (0xffffd9a8); P.accent2 = juce::Colour (0xfff2e8d8); P.glow = juce::Colour (0xffffb870);
    auto content = std::make_unique<ChiselConsole> (static_cast<ChiselProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), ChiselConsole::kW, ChiselConsole::kH, 0.7f);
}

//==============================================================================
// any click or wheel in the window: what changes next is the person's own step, for UNDO
struct ChiselConsole::Touch : juce::MouseListener
{
    explicit Touch (ChiselConsole& o) : owner (o) {}
    void mouseDown (const juce::MouseEvent&) override { owner.touched = true; }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override { owner.touched = true; }
    ChiselConsole& owner;
};

// a tab of the strip: its name and what it does now
class ChiselConsole::TabKey : public Key
{
public:
    TabKey (ChiselConsole& o, int t, juce::String n) : owner (o), tab (t), name (std::move (n)) {}
    void paint (juce::Graphics& g) override
    {
        paintKey (g);                                                               // the cap (text is empty)
        const auto& l = owner.lamp[tab];
        const bool open = isOn && isOn();
        const auto ink = open ? (dark ? sk::slate::bg : kDeep) : (dark ? sk::slate::ink : kInk);
        g.setColour (ink); g.setFont (mono (10.0f)); g.drawText (name, juce::Rectangle<float> (4.0f, 3.0f, (float) getWidth() - 8.0f, 13.0f), juce::Justification::centred, false);
        g.setColour (ink.withAlpha (l.working || open ? 0.95f : 0.72f)); g.setFont (mono (8.5f, l.working));
        g.drawText (l.says, juce::Rectangle<float> (4.0f, 16.0f, (float) getWidth() - 8.0f, 11.0f), juce::Justification::centred, true);
    }
    ChiselConsole& owner; const int tab; const juce::String name;
};

// a few words on the panel, drawn in the skin's ink; it follows what is chosen
class ChiselConsole::Note : public juce::Component
{
public:
    Note (float h, std::function<juce::String()> t, bool d, juce::Justification j) : font (h), text (std::move (t)), dim (d), just (j) { setInterceptsMouseClicks (false, false); }
    void refresh() { const auto t = text(); if (t != shown) { shown = t; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        g.setColour (dim ? (dark ? kInkDim : kInk.withAlpha (0.85f)) : kInk); g.setFont (mono (font, font > 9.0f));
        g.drawFittedText (dark ? shown.toUpperCase() : shown, getLocalBounds(), just, 6, 0.9f);
    }
    const float font; std::function<juce::String()> text; const bool dim; const juce::Justification just; juce::String shown;
};
ChiselConsole::Note* ChiselConsole::note (juce::Rectangle<int> b, float font, std::function<juce::String()> text, bool dim, juce::Justification just)
{
    auto n = std::make_unique<Note> (font, std::move (text), dim, just); n->setBounds (b); n->refresh();
    addAndMakeVisible (*n); reg (*n); notes.push_back (std::move (n)); return notes.back().get();
}

//==============================================================================
// a small knob with its name and value beside it, for the box by a node: drag up and down, the wheel steps, a double-click resets, a click on the value types it
class ChiselConsole::Knob : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Knob (ChiselConsole& o) : owner (o) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
    std::function<int()> param;
    std::function<juce::String()> name, value;
    std::function<juce::RangedAudioParameter*()> along;                  // another parameter that moves with it (the loud gain of a node nobody shaped there)
    juce::Colour col { kOnCol };
    juce::Rectangle<int> valueRect() const { return { 32, 13, getWidth() - 34, 16 }; }
    void refresh()
    {
        const auto s = name() + value() + juce::String (owner.normOf (param()), 4) + (sk::rnd::isLocked (owner.proc, param()) ? "L" : "");
        if (s != last) { last = s; repaint(); setTooltip (owner.typed.paramHelp (param()) + " Drag up and down; double-click resets; click the value to type it."); }
    }
    void paint (juce::Graphics& g) override
    {
        const int p = param(); if (p < 0) return;
        const float n = owner.normOf (p);
        const juce::Point<float> c (14.0f, 15.0f);
        g.setColour (kDark.withAlpha (0.85f)); g.fillEllipse (c.x - 13.0f, c.y - 13.0f, 26.0f, 26.0f);
        const float a0 = juce::degreesToRadians (-135.0f), a1 = juce::degreesToRadians (-135.0f + 270.0f * n);
        if (n > 0.002f) { juce::Path arc; arc.addCentredArc (c.x, c.y, 11.0f, 11.0f, 0.0f, a0, a1, true); g.setColour (col); g.strokePath (arc, juce::PathStrokeType (2.4f)); }
        g.setColour (dark ? sk::slate::ink : kCreamHi); g.fillEllipse (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f);
        g.setColour (kDark); g.drawLine (c.x + std::sin (a1) * 2.5f, c.y - std::cos (a1) * 2.5f, c.x + std::sin (a1) * 7.0f, c.y - std::cos (a1) * 7.0f, 2.0f);
        g.setColour (dark ? sk::slate::ink : kInk); g.setFont (mono (8.5f)); g.drawText (name(), juce::Rectangle<float> (34.0f, 0.0f, (float) getWidth() - 34.0f, 12.0f), juce::Justification::centredLeft, false);
        const auto v = valueRect().toFloat();
        g.setColour (kScreen); g.fillRoundedRectangle (v, 3.0f);
        g.setColour (kText); g.setFont (mono (9.5f)); g.drawText (value(), v, juce::Justification::centred, true);
        if (sk::rnd::isLocked (owner.proc, p)) sk::rnd::drawLock (g, v, kLit);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        owner.closeValue (true);
        const int p = param(); if (p < 0) return;
        if (e.mods.isPopupMenu()) { sk::rnd::toggleLock (owner.proc, p); refresh(); return; }
        prm = owner.paramOf (p); pair = along ? along() : nullptr; idx = p;
        if (prm != nullptr) { start = prm->getValue(); prm->beginChangeGesture(); }
        if (pair != nullptr) pair->beginChangeGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (prm == nullptr || e.getDistanceFromDragStart() < 3) return;
        set (juce::jlimit (0.0f, 1.0f, start - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 700.0f : 170.0f)));
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const bool click = prm != nullptr && ! e.mouseWasDraggedSinceMouseDown() && e.getNumberOfClicks() == 1 && valueRect().contains (e.getPosition());
        release();
        if (! click) return;
        const juce::Component::SafePointer<Knob> me (this); const int p = idx;
        owner.later.go = [me, p] { if (me != nullptr) me->owner.typeValue (p, me->owner.getLocalArea (me.getComponent(), me->valueRect().expanded (6, 0))); };
        owner.later.startTimer (juce::MouseEvent::getDoubleClickTimeout());
    }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        owner.later.stopTimer(); owner.closeValue (false);
        const int p = param(); auto* q = owner.paramOf (p); if (q == nullptr) return;
        pair = along ? along() : nullptr; prm = q;
        q->beginChangeGesture(); if (pair) pair->beginChangeGesture();
        set (q->convertTo0to1 (owner.typed.info (p).def)); idx = p; release();
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const int p = param(); auto* q = owner.paramOf (p); if (q == nullptr || w.deltaY == 0.0f) return;
        pair = along ? along() : nullptr; prm = q; idx = p;
        q->beginChangeGesture(); if (pair) pair->beginChangeGesture();
        set (juce::jlimit (0.0f, 1.0f, q->getValue() + (w.deltaY > 0 ? 0.02f : -0.02f))); release();
    }
private:
    void set (float n)
    {
        prm->setValueNotifyingHost (n);
        if (pair != nullptr) pair->setValueNotifyingHost (pair->convertTo0to1 (prm->convertFrom0to1 (prm->getValue())));
        refresh();
    }
    void release() { if (prm) prm->endChangeGesture(); if (pair) pair->endChangeGesture(); prm = pair = nullptr; }
    ChiselConsole& owner; juce::RangedAudioParameter *prm = nullptr, *pair = nullptr; int idx = -1; float start = 0.0f; juce::String last;
};

//==============================================================================
// the box beside a node: what it is, its channel, its switch, freq, gain and Q, and whether it changes with the sound. For an auto cut: its cut and REMOVE.
class ChiselConsole::NodeBox : public juce::Component
{
public:
    explicit NodeBox (ChiselConsole& o) : owner (o), freq (o), gain (o), q (o)
    {
        auto add = [this] (Key& k, juce::Rectangle<int> b, float font) { k.setBounds (b); k.font = font; k.litInk = kDeep; addAndMakeVisible (k); };
        add (type, { 6, 6, 120, 19 }, 9.0f); add (chan, { 130, 6, 144, 19 }, 8.5f); add (on, { 278, 6, 38, 19 }, 9.0f); add (remove, { 230, 6, 86, 19 }, 9.0f);
        add (no, { 6, 78, 44, 23 }, 9.0f); add (loud, { 54, 78, 140, 23 }, 9.0f); add (ring, { 198, 78, 118, 23 }, 9.0f);
        freq.setBounds (6, 31, 100, 30); gain.setBounds (110, 31, 100, 30); q.setBounds (214, 31, 102, 30);
        for (auto* k : { &freq, &gain, &q }) addAndMakeVisible (*k);
        auto& t = owner.typed;
        type.onClick = [this] { auto& t = owner.typed; if (cut()) return; if (owner.sel < kNodes) owner.typeMenu (owner.sel); else t.setParamFromUi (pAllMode, t.getParam (pAllMode) > 0.5f ? 0.0f : 1.0f); };
        type.setTooltip ("What this node is: click to choose. With ALL NODES: Add (the six move together) or Same (all six get the same Q and Dynamic).");
        chan.onClick = [this] { owner.channelMenu (owner.sel); };
        chan.setTooltip ("What this node works on: the same as the whole EQ, both channels, only the middle or only the sides.");
        on.isOn = [this] { return owner.sel < kNodes && owner.nodeOn (owner.sel); }; on.lit = kOnCol;
        on.onClick = [this] { const int k = owner.sel; if (k < kNodes) { const bool was = owner.nodeOn (k); owner.typed.setParamFromUi (pOn (k), was ? 0.0f : 1.0f); if (was && owner.hearing() == k + 1) owner.typed.setParamFromUi (pHear, 0.0f); } };
        on.setTooltip ("This node on or off. Off keeps its settings.");
        remove.text = "REMOVE"; remove.onClick = [this] { owner.removeCut (owner.selCut); owner.cutBox = false; };
        remove.setTooltip ("Takes this auto cut away.");
        no.text = "NO"; loud.text = "WHEN BAND IS LOUD"; ring.text = "FOLLOWS A RING";
        Key* mk[3] = { &no, &loud, &ring };
        for (int i = 0; i < 3; ++i)
        {
            mk[i]->isOn = [this, i] { const int m = owner.movesOf (owner.sel); return m == i || (m == mBoth && i > 0); };
            mk[i]->onClick = [this, i] { owner.setMoves (owner.sel, i); };
            mk[i]->enabledIf = [this, i] { const int s = owner.sel; if (s < kNodes) return owner.canMove (s, i); for (int n = 0; n < kNodes; ++n) if (owner.canMove (n, i)) return true; return false; };
        }
        no.setTooltip ("A plain EQ band: it stays where you put it.");
        loud.setTooltip ("Dynamic EQ: it moves while its own band is louder than usual (or over a level you set). For harshness or mud that comes with the loud parts.");
        ring.setTooltip ("It hunts the ring or whistle near where you put it, and moves with it. Bells and notches only.");
        freq.param = [this] { return cut() ? pCut (owner.selCut, 0) : owner.sel < kNodes ? pF (owner.sel) : (int) pAllF; };
        gain.param = [this] { return cut() ? pCut (owner.selCut, 2) : owner.sel < kNodes ? owner.gainOf (owner.sel) : (int) pAllG; };
        q.param = [this] { return cut() ? pCut (owner.selCut, 1) : owner.sel < kNodes ? pQ (owner.sel) : (int) pAllQ; };
        freq.name = [this] { return juce::String (owner.sel >= kNodes && ! cut() ? "MOVE" : "FREQ"); };
        gain.name = [this] { return juce::String (cut() ? "DEEPEST" : "GAIN"); };
        q.name = [] { return juce::String ("Q"); };
        freq.value = [this, &t] { const int p = freq.param(); return p == pAllF ? juce::String (t.getParam (p), 2) + " OCT" : hz (t.getParam (p)); };
        gain.value = [this, &t] { const int p = gain.param(), k = owner.sel; if (! cut() && k < kNodes && juce::roundToInt (t.getParam (pType (k))) > tHighShelf) return juce::String ("-"); return signedDb (t.getParam (p)); };
        q.value = [this, &t] { const int p = q.param(); return p == pAllQ ? juce::String (juce::roundToInt (t.getParam (p))) + " %" : juce::String (t.getParam (p), 2); };
        gain.along = [this]() -> juce::RangedAudioParameter* { return cut() || owner.sel >= kNodes ? nullptr : owner.pairOf (owner.sel); };
    }
    bool cut() const { return owner.cutBox; }
    void refresh()
    {
        auto& t = owner.typed; const bool c = cut(); const int k = owner.sel; const bool all = ! c && k >= kNodes;
        auto say = [] (Key& key, const juce::String& s) { if (key.text != s) { key.text = s; key.repaint(); } };
        static const char* const chName[4] = { "CHANNEL: AS EQ  v", "BOTH (STEREO)  v", "MIDDLE ONLY  v", "SIDES ONLY  v" };
        say (type, c ? "AUTO CUT A" + juce::String (owner.selCut + 1) : all ? juce::String (t.getParam (pAllMode) > 0.5f ? "ALL: SAME  v" : "ALL: ADD  v")
                   : "NODE " + juce::String (k + 1) + "  " + juce::String (kTypeNames[juce::jlimit (0, 5, juce::roundToInt (t.getParam (pType (k))))]).toUpperCase() + "  v");
        if (! c && ! all) { say (chan, chName[juce::jlimit (0, 3, juce::roundToInt (t.getParam (pCh (k))))]); say (on, owner.nodeOn (k) ? "ON" : "OFF"); }
        chan.setVisible (! c && ! all); on.setVisible (! c && ! all); remove.setVisible (c);
        for (auto* m : { &no, &loud, &ring }) m->setVisible (! c);
        for (auto* m : { &type, &on, &no, &loud, &ring }) m->refresh();
        freq.col = gain.col = q.col = c ? kAutoCol : kOnCol;
        freq.refresh(); gain.refresh(); q.refresh();
        const auto s = juce::String ((int) c) + juce::String (k) + juce::String (owner.selCut) + (c && owner.haveView ? juce::String (owner.view.helperGain[(size_t) owner.selCut], 1) : juce::String());
        if (s != last) { last = s; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const auto edge = cut() ? kAutoCol : kNodeCol[juce::jlimit (0, kNodes - 1, owner.sel)];
        g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (b.translated (0.0f, 2.0f), 8.0f);
        if (dark) { g.setColour (juce::Colour (0xff232019)); g.fillRoundedRectangle (b, 8.0f); } else cream (g, b, 8.0f);
        g.setColour (owner.sel >= kNodes && ! cut() ? kOnCol : edge); g.drawRoundedRectangle (b, 8.0f, 1.6f);
        g.setColour (dark ? sk::slate::ink : kInk); g.setFont (mono (8.5f));
        const float now = cut() && owner.haveView ? owner.view.helperGain[(size_t) owner.selCut] : 0.0f;
        g.drawText (cut() ? "IT CUTS ONLY WHILE ITS SPOT STICKS OUT. NOW " + juce::String (now, 1) + " DB." : juce::String ("DOES IT CHANGE WITH THE SOUND?"),
                    juce::Rectangle<float> (8.0f, cut() ? 70.0f : 63.0f, (float) getWidth() - 16.0f, 14.0f), juce::Justification::centredLeft, true);
    }
    ChiselConsole& owner; Key type, chan, on, remove, no, loud, ring; Knob freq, gain, q; juce::String last;
};

//==============================================================================
// the mouse over the graph: pick a node or an auto cut, drag it (frequency and gain), wheel for Q, double-click to flatten it (an auto cut: remove it),
// double-click an empty place to add a node, right-click for what it is, to hear its band alone or switch it off. A click on a node opens its box.
class ChiselConsole::SpecHit : public juce::Component
{
public:
    SpecHit (ChiselConsole& o, sk::SkProcessorBase& p) : owner (o), proc (p) { setMouseCursor (juce::MouseCursor::NormalCursor); }
    static constexpr int kCut = 100;                                  // what pick() returns: a node, or kCut + an auto cut
    static bool graphOnly (int p) { return p == pgBands || p == pgSpeakers; }
    void mouseMove (const juce::MouseEvent& e) override { const int n = pick (e.position); setHover (n); setMouseCursor (n >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }
    void mouseExit (const juce::MouseEvent&) override { if (k < 0) setHover (-1); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        owner.closeValue (true);
        k = pick (e.position); moved = false;
        if (e.mods.isPopupMenu())
        {
            const int n = k; k = -1;
            if (n >= kCut) { owner.selectCut (n - kCut); owner.cutMenu (n - kCut); }
            else if (n >= 0) { owner.selectNode (n); owner.nodeMenu (n); }
            return;
        }
        setHover (k);
        if (k < 0) { owner.boxOpen = false; owner.cutBox = false; owner.syncPage(); return; }
        if (k >= kCut)
        {
            const int h = k - kCut; owner.selectCut (h);
            pf = param (pCut (h, 0)); pg = param (pCut (h, 2)); pp = nullptr;
        }
        else
        {
            owner.selectNode (k);
            pf = param (pF (k)); pg = param (owner.gainOf (k)); pp = owner.pairOf (k);      // the loud gain moves along while nobody has shaped it
        }
        for (auto* p : { pf, pg, pp }) if (p) p->beginChangeGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (k < 0) return;
        if (e.getDistanceFromDragStart() > 3) moved = true;
        if (! moved) return;                                          // a click that shakes a little is not a drag
        owner.dragHide = true;
        if (k < kCut && ! owner.nodeOn (k)) owner.typed.setParamFromUi (pOn (k), 1.0f);    // dragging a node that is off switches it on
        const auto r = area();
        const double u = juce::jlimit (0.0, 1.0, (double) ((e.position.x - r.getX()) / r.getWidth()));
        const double f = kFLo * std::pow (kFHi / kFLo, u);
        const double db = juce::jlimit (-kRange, k >= kCut ? -0.5 : kRange, kRange - (double) (e.position.y - r.getY()) / r.getHeight() * 2.0 * kRange);
        if (pf) pf->setValueNotifyingHost (pf->convertTo0to1 ((float) juce::jlimit (20.0, 20000.0, f)));
        for (auto* p : { pg, pp }) if (p) p->setValueNotifyingHost (p->convertTo0to1 ((float) std::round (db * 10.0) / 10.0f));
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        for (auto* p : { pf, pg, pp }) if (p) p->endChangeGesture();
        pf = pg = pp = nullptr;
        const int was = k; k = -1; owner.dragHide = false;
        if (was < 0 || e.mods.isPopupMenu()) return;
        const int page = owner.getPage();
        if (was >= kCut) { if (! moved && page != pgBig && page != pgLearn) { owner.openTab (tLearn); owner.cutBox = true; } }
        else if (! moved)
        {
            owner.boxOpen = true;
            if (page != pgBig && ! eqPageOf (page) && page != pgLoud) owner.openTab (tEq);
        }
        owner.syncPage();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int n = pick (e.position);
        if (e.mods.isPopupMenu()) return;
        if (n < 0)
        {
            const auto r = area(); if (! r.expanded (0.0f, 4.0f).contains (e.position)) return;
            const double u = juce::jlimit (0.0, 1.0, (double) ((e.position.x - r.getX()) / r.getWidth()));
            owner.addNodeAt (kFLo * std::pow (kFHi / kFLo, u), std::round (juce::jlimit (-kRange, kRange, kRange - (double) (e.position.y - r.getY()) / r.getHeight() * 2.0 * kRange) * 10.0) / 10.0);
            return;
        }
        if (n < kCut && ! owner.nodeOn (n)) { owner.typed.setParamFromUi (pOn (n), 1.0f); return; }
        if (n >= kCut) { owner.removeCut (n - kCut); return; }
        if (owner.gainOf (n) == pG (n)) owner.setGain (n, 0.0f); else proc.setParamFromUi (owner.gainOf (n), proc.getParam (pG (n)));    // on the LOUD curve: back onto the quiet one
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        int n = pick (e.position); if (n < 0) n = owner.cutBox ? kCut + owner.selCut : owner.sel;
        if (n == kNodes || w.deltaY == 0.0f) return;
        const int q = n >= kCut ? pCut (n - kCut, 1) : pQ (n);
        if (auto* p = param (q))
        {
            const float v = juce::jlimit (0.3f, n >= kCut ? 12.0f : 8.0f, proc.getParam (q) * (w.deltaY > 0 ? 1.12f : 1.0f / 1.12f));
            p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture();
        }
    }
private:
    void setHover (int n) { if (owner.hover != n) { owner.hover = n; owner.repaint(); } }
    juce::RangedAudioParameter* param (int i) { return proc.state->getParameter (proc.info (i).id); }
    juce::Rectangle<float> area() const { return plotOf (getLocalBounds().toFloat().reduced (1.5f)); }
    int pick (juce::Point<float> p) const
    {
        if (graphOnly (owner.getPage())) return -1;
        int best = -1; float bd = 18.0f; const auto r = area();
        auto test = [&] (int id, double f, double db, float handicap)
        {
            const float d = p.getDistanceFrom ({ owner.xOf (r, f), owner.yOf (r, juce::jlimit (-kRange, kRange, db)) }) + handicap; if (d < bd) { bd = d; best = id; }
        };
        const bool cutsFirst = owner.tabNow() == tLearn;
        for (int n = 0; n < kNodes; ++n) test (n, proc.getParam (pF (n)), proc.getParam (owner.gainOf (n)), cutsFirst ? 3.0f : 0.0f);
        for (int h = 0; h < kHelpers; ++h) if (owner.cutUsed (h)) test (kCut + h, proc.getParam (pCut (h, 0)), proc.getParam (pCut (h, 2)), cutsFirst ? 0.0f : 5.0f);
        return best;
    }
    ChiselConsole& owner; sk::SkProcessorBase& proc;
    juce::RangedAudioParameter *pf = nullptr, *pg = nullptr, *pp = nullptr; int k = -1; bool moved = false;
};

//==============================================================================
// the line on a dynamic node's level meter: drag it to set the threshold (Auto goes off)
class ChiselConsole::ThrHit : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ThrHit (ChiselConsole& o) : owner (o) { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); setTooltip ("Drag to set the level this node moves above. AUTO finds it from the sound."); }
    static float xAt (juce::Rectangle<float> r, double db) { return r.getX() + r.getWidth() * (float) juce::jlimit (0.0, 1.0, (db + 60.0) / 60.0); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        prm = owner.sel < kNodes ? owner.paramOf (pDT (owner.sel)) : nullptr;
        if (prm == nullptr) return;
        prm->beginChangeGesture(); mouseDrag (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (prm == nullptr) return;
        if (owner.typed.getParam (pDAuto (owner.sel)) > 0.5f) owner.typed.setParamFromUi (pDAuto (owner.sel), 0.0f);
        const float db = -60.0f + 60.0f * e.position.x / (float) getWidth();
        prm->setValueNotifyingHost (prm->convertTo0to1 (juce::jlimit (-60.0f, 0.0f, db)));
    }
    void mouseUp (const juce::MouseEvent&) override { if (prm != nullptr) prm->endChangeGesture(); prm = nullptr; }
private:
    ChiselConsole& owner; juce::RangedAudioParameter* prm = nullptr;
};

// the compressor's bands on the graph: drag a line to move a crossover, click a band to set it below
class ChiselConsole::CrossHit : public juce::Component
{
public:
    explicit CrossHit (ChiselConsole& o) : owner (o) {}
    void mouseMove (const juce::MouseEvent& e) override { setMouseCursor (lineAt (e.position.x) >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::PointingHandCursor); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int l = lineAt (e.position.x);
        if (l >= 0) { which = l; prm = owner.paramOf (pMbX0 + l); if (prm) prm->beginChangeGesture(); return; }
        const double f = freqAt (e.position.x); const int nb = owner.bandsMode() == 1 ? 3 : 4;
        int b = 0; while (b < nb - 1 && f > owner.typed.getParam (pMbX0 + b)) ++b;
        owner.selBand = b; owner.repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (prm == nullptr) return;
        const int nb = owner.bandsMode() == 1 ? 3 : 4;
        const double lo = which > 0 ? owner.typed.getParam (pMbX0 + which - 1) * 1.3 : 40.0, hi = which < nb - 2 ? owner.typed.getParam (pMbX0 + which + 1) / 1.3 : 18000.0;
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) juce::jlimit (lo, juce::jmax (lo, hi), freqAt (e.position.x))));
    }
    void mouseUp (const juce::MouseEvent&) override { if (prm != nullptr) prm->endChangeGesture(); prm = nullptr; }
private:
    juce::Rectangle<float> area() const { return plotOf (getLocalBounds().toFloat().reduced (1.5f)); }
    double freqAt (float x) const { const auto r = area(); return kFLo * std::pow (kFHi / kFLo, juce::jlimit (0.0, 1.0, (double) ((x - r.getX()) / r.getWidth()))); }
    int lineAt (float x) const
    {
        const int nb = owner.bandsMode() == 1 ? 3 : 4; const auto r = area();
        for (int i = 0; i < nb - 1; ++i) if (std::abs (x - owner.xOf (r, owner.typed.getParam (pMbX0 + i))) < 7.0f) return i;
        return -1;
    }
    ChiselConsole& owner; juce::RangedAudioParameter* prm = nullptr; int which = 0;
};

// the two marks on the Loud EQ's level meter: drag them
class ChiselConsole::MarkHit : public juce::Component
{
public:
    explicit MarkHit (ChiselConsole& o) : owner (o) { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); }
    static float xAt (juce::Rectangle<float> r, double db) { return r.getX() + 12.0f + (r.getWidth() - 24.0f) * (float) juce::jlimit (0.0, 1.0, (db + 60.0) / 60.0); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto r = getLocalBounds().toFloat(); auto& t = owner.typed;
        which = std::abs (e.position.x - xAt (r, t.getParam (pCalmAt))) <= std::abs (e.position.x - xAt (r, t.getParam (pGaleAt))) ? pCalmAt : pGaleAt;
        prm = owner.paramOf (which); if (prm != nullptr) prm->beginChangeGesture(); mouseDrag (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (prm == nullptr) return;
        float db = -60.0f + 60.0f * (e.position.x - 12.0f) / ((float) getWidth() - 24.0f);
        db = which == pCalmAt ? juce::jmin (db, owner.typed.getParam (pGaleAt) - 3.0f) : juce::jmax (db, owner.typed.getParam (pCalmAt) + 3.0f);   // the quiet mark stays under the loud one
        prm->setValueNotifyingHost (prm->convertTo0to1 (juce::jlimit (-60.0f, 0.0f, db)));
    }
    void mouseUp (const juce::MouseEvent&) override { if (prm != nullptr) prm->endChangeGesture(); prm = nullptr; }
private:
    ChiselConsole& owner; int which = pCalmAt; juce::RangedAudioParameter* prm = nullptr;
};


//==============================================================================
float ChiselConsole::xOf (juce::Rectangle<float> r, double f) const { return r.getX() + r.getWidth() * (float) (std::log (std::max (kFLo, f) / kFLo) / std::log (kFHi / kFLo)); }
float ChiselConsole::yOf (juce::Rectangle<float> r, double db) const { return r.getY() + r.getHeight() * (float) (0.5 - db / (2.0 * kRange)); }

int ChiselConsole::eqPage()
{
    if (sel < kNodes && ! nodeOn (sel)) return pgEq;
    const int m = movesOf (sel);
    if ((m == mChase || m == mBoth) && (sel >= kNodes || canMove (sel, mChase))) return pgRing;
    if (m == mLoudness && (sel >= kNodes || canMove (sel, mLoudness))) return pgDyn;
    return pgEq;
}
void ChiselConsole::goPage (int p) { if (getPage() != p) setPage (p); syncPage(); }
void ChiselConsole::openTab (int t)
{
    if (t != lastTab) { lastTab = t; setProp ("tab4", t); }
    goPage (pageOfTab (t));
}
bool ChiselConsole::surround()
{
    if (haveView && view.slots > 2) return true;
    for (int i = pChOn0; i < pChOn0 + kPairs * 4; ++i) if (std::abs (typed.getParam (i) - typed.info (i).def) > 0.01f) return true;   // a session that uses them keeps a way to them
    return false;
}
void ChiselConsole::syncPage()
{
    int p = getPage(), want = p;
    if (p == pgComp && bandsMode() > 0) want = pgBands;
    if (p == pgBands && bandsMode() == 0) want = pgComp;
    if (eqPageOf (p) || (p == pgLoud && ! loudOn())) want = eqPage();
    if (want != p) { setPage (want); p = want; }
    const bool tabs = p != pgBig, row = tabs && p != pgBands && p != pgSpeakers;
    for (auto* k : nodeKeys) if (k != nullptr) k->setVisible (row);
    if (viewKey != nullptr) viewKey->setVisible (tabs && p != pgSpeakers);
    if (expandKey != nullptr) expandKey->setVisible (tabs && p != pgSpeakers);
    if (speakKey != nullptr) speakKey->setVisible (row && p != pgLoud && surround());
    if (liveKey != nullptr) liveKey->setVisible (p == pgLearn && typed.getParam (pFixMode) > 0.5f);
    if (box != nullptr)
    {
        const bool show = boxShows();
        if (show) { box->refresh(); if (! box->isMouseButtonDown (true) && valueBox == nullptr) placeBox(); }
        box->setVisible (show);
    }
}

//==============================================================================
// the box beside a node
bool ChiselConsole::boxShows()
{
    const int p = getPage();
    if (dragHide || box == nullptr) return false;
    if (cutBox) return (p == pgLearn || p == pgBig) && cutUsed (selCut);
    return boxOpen && (eqPageOf (p) || (p == pgBig && ! drawsLoud()));
}
juce::Point<float> ChiselConsole::nodeAt (juce::Rectangle<float> plot, int n)
{
    return { xOf (plot, typed.getParam (pF (n))), yOf (plot, juce::jlimit (-kRange, kRange, (double) typed.getParam (gainOf (n)))) };
}
void ChiselConsole::placeBox()
{
    const auto gr = graphNow(); const auto plot = plotOf (gr.toFloat().reduced (1.5f));
    juce::Point<float> at { plot.getCentreX(), plot.getBottom() };
    if (cutBox) at = { xOf (plot, typed.getParam (pCut (selCut, 0))), yOf (plot, juce::jmax (-kRange, (double) typed.getParam (pCut (selCut, 2)))) };
    else if (sel < kNodes) at = nodeAt (plot, sel);
    const bool under = at.y < plot.getCentreY() - 8.0f;                        // a node in the upper half: the box goes under it
    int y = under ? gr.getBottom() - kBoxH - 26 : gr.getY() + 2;
    if (getPage() == pgBig) y = juce::jlimit (gr.getY() + 34, gr.getBottom() - kBoxH - 26, juce::roundToInt (at.y) + (under ? 34 : -kBoxH - 34));   // (the big graph has room beside the node)
    int x = juce::jlimit (gr.getX() + 2, gr.getRight() - kBoxW - 2, juce::roundToInt (at.x) - kBoxW / 2);
    if (y < gr.getY() + 30) x = juce::jmin (x, gr.getRight() - 158 - kBoxW);              // clear of VIEW and EXPAND
    box->setBounds (x, y, kBoxW, kBoxH);
}
void ChiselConsole::channelMenu (int k)
{
    if (k >= kNodes) return;
    const int cur = juce::roundToInt (typed.getParam (pCh (k)));
    juce::PopupMenu m; m.addSectionHeader ("Node " + juce::String (k + 1) + " works on");
    static const char* const t[4] = { "The same as the whole EQ", "Both channels (stereo)", "Only the middle: what is in both channels", "Only the sides: what is different" };
    for (int i = 0; i < 4; ++i) m.addItem (i + 1, t[i], true, i == cur);
    m.setLookAndFeel (&getLookAndFeel());
    const juce::Component::SafePointer<ChiselConsole> w (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (box.get()), [w, k] (int r) { if (w != nullptr && r > 0) { w->typed.setParamFromUi (pCh (k), (float) (r - 1)); w->repaint(); } });
}
void ChiselConsole::slopeMenu (int param, juce::Component* at)
{
    const int cur = juce::roundToInt (typed.getParam (param));
    juce::PopupMenu m; m.addSectionHeader (param == pHPSlope ? "How steep the low cut is" : "How steep the high cut is");
    static const char* const t[3] = { "12 dB per octave (gentle)", "24 dB per octave", "48 dB per octave (steep)" };
    for (int i = 0; i < 3; ++i) m.addItem (i + 1, t[i], true, i == cur);
    m.setLookAndFeel (&getLookAndFeel());
    const juce::Component::SafePointer<ChiselConsole> w (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (at), [w, param] (int r) { if (w != nullptr && r > 0) { w->typed.setParamFromUi (param, (float) (r - 1)); w->repaint(); } });
}
void ChiselConsole::viewMenu()
{
    juce::PopupMenu m; m.addSectionHeader ("How the sound is drawn behind the curve");
    static const char* const head[3] = { "Speed", "Range", "Tilt" };
    const int ps[3] = { pAnSpeed, pAnRange, pAnSlope };
    for (int i = 0; i < 3; ++i)
    {
        juce::PopupMenu s; const auto& info = typed.info (ps[i]); const int cur = juce::roundToInt (typed.getParam (ps[i]));
        for (int c = 0; c < info.numChoices; ++c) s.addItem (100 * (i + 1) + c, juce::String (info.choices[c]), true, c == cur);
        m.addSubMenu (head[i] + juce::String (": ") + juce::String (info.choices[juce::jlimit (0, info.numChoices - 1, cur)]), s);
    }
    m.setLookAndFeel (&getLookAndFeel());
    const juce::Component::SafePointer<ChiselConsole> w (this);
    const auto at = juce::Desktop::getMousePosition();
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ at.x, at.y, 1, 1 }), [w] (int r)
    {
        if (w == nullptr || r < 100) return;
        const int ps2[3] = { pAnSpeed, pAnRange, pAnSlope };
        w->typed.setParamFromUi (ps2[juce::jlimit (0, 2, r / 100 - 1)], (float) (r % 100)); w->repaint();
    });
}

//==============================================================================
// THE GRAPH: everything that acts on the sound. The dashed curve is the EQ as it is set, the white one the EQ right now; between them is what Chisel adds by itself.
void ChiselConsole::drawGraph (juce::Graphics& g, juce::Rectangle<float> scr)
{
    const auto r = plotOf (scr);
    if (getPage() == pgSpeakers) { drawSpeakers (g, scr); return; }
    if (getPage() == pgBands) { drawBands (g, scr); drawStatus (g, scr); return; }
    const int tab = tabNow(); const bool byp = bypassed();
    float v[kNumParams], live[kNumParams]; valuesInto (v); std::memcpy (live, v, sizeof v);
    Dsp::View w; if (haveView) w = view; else for (int k = 0; k < kNodes; ++k) w.trkOn[(size_t) k] = false;
    const double sr = w.rate > 1000.0f ? w.rate : 48000.0;
    Dsp::applyAll (v); Dsp::liveNodes (live, w);
    const bool eqOn = v[pEqOn] > 0.5f, loudTab = basePage() == pgLoud && loudOn();
    const float nodesA = tab == tLearn || tab == tEq ? 1.0f : 0.35f, autoA = tab == tLearn ? 1.0f : 0.5f, roomA = tab == tRoom ? 1.0f : 0.45f;

    for (double f : { 30.0, 50.0, 100.0, 200.0, 300.0, 500.0, 1000.0, 2000.0, 3000.0, 5000.0, 10000.0 })
    {
        g.setColour (juce::Colours::white.withAlpha ((f == 100.0 || f == 1000.0 || f == 10000.0) ? 0.10f : 0.04f));
        g.drawLine (xOf (r, f), r.getY(), xOf (r, f), r.getBottom(), 1.0f);
    }
    g.setFont (mono (9.0f));
    for (int db = -12; db <= 12; db += 6)
    {
        g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.15f : 0.05f)); g.drawLine (r.getX(), yOf (r, db), r.getRight(), yOf (r, db), 1.0f);
        if (db == 6 || db == -6) { g.setColour (kTextDim.withAlpha (0.9f)); g.drawText ((db > 0 ? "+" : "") + juce::String (db), juce::Rectangle<float> (r.getRight() - 26.0f, yOf (r, db) + 2.0f, 26.0f, 11.0f), juce::Justification::centredRight, false); }
    }
    for (auto m : { std::pair<double, const char*> { 100.0, "100" }, { 1000.0, "1K" }, { 10000.0, "10K" } })
    { g.setColour (kTextDim.withAlpha (0.9f)); g.drawText (m.second, juce::Rectangle<float> (xOf (r, m.first) - 20.0f, r.getBottom() + 2.0f, 40.0f, 12.0f), juce::Justification::centred, false); }

    if (haveView)                                                             // the sound: what comes in faint, what goes out over it
    {
        static const float rangeDb[3] = { 60.0f, 90.0f, 120.0f }, slopeDb[3] = { 0.0f, 3.0f, 4.5f };
        const float rg = rangeDb[juce::jlimit (0, 2, juce::roundToInt (v[pAnRange]))], sl = slopeDb[juce::jlimit (0, 2, juce::roundToInt (v[pAnSlope]))];
        auto line = [&] (const std::array<float, sk::SpecAnalyser::kCols>& cols)
        {
            juce::Path p;
            for (int c = 0; c < sk::SpecAnalyser::kCols; ++c)
            {
                const float f = (float) sk::SpecAnalyser::colHz (c), y = r.getBottom() - juce::jlimit (0.0f, 1.0f, (cols[(size_t) c] + sl * std::log2 (f / 1000.0f) + rg + 8.0f) / rg) * r.getHeight();
                if (c == 0) p.startNewSubPath (xOf (r, f), y); else p.lineTo (xOf (r, f), y);
            }
            return p;
        };
        const auto pin = line (w.specIn), pout = line (w.specOut);
        juce::Path fill (pout); fill.lineTo (xOf (r, sk::SpecAnalyser::colHz (sk::SpecAnalyser::kCols - 1)), r.getBottom()); fill.lineTo (xOf (r, sk::SpecAnalyser::colHz (0)), r.getBottom()); fill.closeSubPath();
        const juce::Colour mint (0xff9fe0b4);
        g.setGradientFill (juce::ColourGradient (mint.withAlpha (0.22f), 0.0f, r.getY(), mint.withAlpha (0.05f), 0.0f, r.getBottom(), false)); g.fillPath (fill);
        g.setColour (juce::Colours::white.withAlpha (0.16f)); g.strokePath (pin, juce::PathStrokeType (1.0f));
        g.setColour (mint.withAlpha (0.55f)); g.strokePath (pout, juce::PathStrokeType (1.1f, juce::PathStrokeType::curved));
    }

    juce::Graphics::ScopedSaveState clipTo (g); g.reduceClipRegion (scr.toNearestInt());
    const float mid = yOf (r, 0.0);
    auto curve = [&] (std::function<double (double)> db, int n = 220)
    {
        juce::Path p;
        for (int i = 0; i <= n; ++i)
        {
            const double f = kFLo * std::pow (kFHi / kFLo, (double) i / n); const float y = yOf (r, juce::jlimit (-kRange, kRange, db (f)));
            if (i == 0) p.startNewSubPath (xOf (r, f), y); else p.lineTo (xOf (r, f), y);
        }
        return p;
    };
    auto shape = [&] (std::function<double (double)> db, juce::Colour c, float fillA, float lineA)
    {
        auto p = curve (std::move (db), 140); juce::Path f (p); f.lineTo (r.getRight(), mid); f.lineTo (r.getX(), mid); f.closeSubPath();
        g.setColour (c.withAlpha (fillA)); g.fillPath (f); if (lineA > 0.0f) { g.setColour (c.withAlpha (lineA)); g.strokePath (p, juce::PathStrokeType (1.0f)); }
    };
    auto dashed = [&] (const juce::Path& p, float thick, float on, float off) { juce::Path d; const float dl[2] = { on, off }; juce::PathStrokeType (thick).createDashedStroke (d, p, dl, 2); g.fillPath (d); };

    // what each part does, as a shape: the nodes, the auto cuts, the room given to other tracks
    if (eqOn && ! byp)
        for (int k = 0; k < kNodes; ++k)
        {
            const Coef c = Dsp::nodeCoef (live, k, sr, 0.0); const int ty = juce::roundToInt (live[pType (k)]);
            if (ty <= tHighShelf && std::abs (live[pG (k)]) < 0.05f) continue;
            shape ([&] (double f) { return magDb (c, f, sr); }, kNodeCol[k], (k == sel && nodesA > 0.9f ? 0.34f : 0.20f) * nodesA, 0.35f * nodesA);
            if (w.trkOn[(size_t) k] && nodesA > 0.9f)                               // a node that chases: the stretch it searches
            {
                const double span = std::pow (2.0, 0.25 + 1.25 * v[pTrkRange] * 0.01); const float x0 = xOf (r, v[pF (k)] / span), x1 = xOf (r, v[pF (k)] * span), y = r.getBottom() - 5.0f;
                g.setColour (kNodeCol[k].withAlpha (0.7f)); g.drawLine (x0, y, x1, y, 1.0f); g.drawLine (x0, y - 4.0f, x0, y + 4.0f, 1.0f); g.drawLine (x1, y - 4.0f, x1, y + 4.0f, 1.0f);
            }
        }
    const bool autoOn = v[pFixOn] > 0.5f;
    for (int h = 0; h < kHelpers; ++h)
    {
        if (! cutUsed (h)) continue;
        const double f0 = v[pCut (h, 0)], q = std::max (0.3f, v[pCut (h, 1)]), now = w.helperGain[(size_t) h];
        if (now < -0.05 && ! byp) { const Coef c = peaking (sr, f0, now, q); shape ([&] (double f) { return magDb (c, f, sr); }, kAutoCol, 0.38f * autoA, 0.6f * autoA); }
        if (cutBox && h == selCut && autoOn) { const Coef c = peaking (sr, f0, v[pCut (h, 2)] * v[pFixFollow] * 0.01, q); g.setColour (kAutoCol.withAlpha (0.75f)); dashed (curve ([&] (double f) { return magDb (c, f, sr); }), 1.0f, 2.0f, 3.0f); }
    }
    float roomDeep = 0.0f; int roomAt = 0; for (int i = 0; i < 8; ++i) if (w.carveCut[(size_t) i] > roomDeep) { roomDeep = w.carveCut[(size_t) i]; roomAt = i; }
    if (roomDeep > 0.1f && ! byp)
    {
        Coef c[8]; for (int i = 0; i < 8; ++i) c[i] = peaking (sr, Dsp::bandHz (i * 4 + 2), -w.carveCut[(size_t) i], w.carveQ);
        shape ([&] (double f) { double d = 0.0; for (int i = 0; i < 8; ++i) if (w.carveCut[(size_t) i] > 0.02f) d += magDb (c[i], f, sr); return d; }, kRoomCol, 0.40f * roomA, 0.7f * roomA);
        const auto who = roomNames();
        g.setColour (juce::Colour (0xff8cc4ff)); g.setFont (mono (8.5f));
        g.drawText (who.isNotEmpty() ? "ROOM FOR " + who : juce::String ("ROOM FOR ANOTHER TRACK"), juce::Rectangle<float> (juce::jlimit (r.getX(), r.getRight() - 150.0f, xOf (r, Dsp::bandHz (roomAt * 4 + 2)) - 75.0f), r.getY() + 3.0f, 150.0f, 11.0f), juce::Justification::centred, true);
    }

    // the low and the high cut
    if (eqOn)
        for (int i = 0; i < 2; ++i)
        {
            const float f = v[i == 0 ? pHP : pLP]; if (i == 0 ? f <= 21.0f : f >= 19990.0f) continue;
            const float x = xOf (r, f); g.setColour (kTextDim.withAlpha (0.7f)); for (float y = r.getY(); y < r.getBottom(); y += 6.0f) g.fillRect (x, y, 1.0f, 3.0f);
            g.setFont (mono (8.5f)); g.drawText (i == 0 ? "LOW CUT" : "HIGH CUT", juce::Rectangle<float> (i == 0 ? x + 4.0f : x - 64.0f, r.getBottom() - 14.0f, 60.0f, 11.0f), i == 0 ? juce::Justification::centredLeft : juce::Justification::centredRight, false);
        }

    // the curves
    auto setDb = [&] (double f) { return eqOn ? Dsp::responseDb (v, f, sr) : 0.0; };
    auto nowDb = [&] (double f) { return byp ? 0.0 : Dsp::liveDb (live, w, f); };
    double apart = 0.0; for (int i = 0; i <= 60; ++i) { const double f = kFLo * std::pow (1000.0, i / 60.0); apart = std::max (apart, std::abs (setDb (f) - nowDb (f))); }
    const bool two = apart > 0.1; const auto pNow = curve (nowDb);
    if (loudTab)
    {
        float hi[kNumParams]; std::memcpy (hi, v, sizeof v); for (int k = 0; k < kNodes; ++k) hi[pG (k)] = v[pGaleG0 + k];
        g.setColour (kQuietCol.withAlpha (drawsLoud() ? 0.6f : 0.95f)); g.strokePath (curve (setDb), juce::PathStrokeType (drawsLoud() ? 1.3f : 2.0f));
        g.setColour (kLoudCol.withAlpha (drawsLoud() ? 0.95f : 0.6f)); g.strokePath (curve ([&] (double f) { return eqOn ? Dsp::responseDb (hi, f, sr) : 0.0; }), juce::PathStrokeType (drawsLoud() ? 2.0f : 1.3f));
    }
    else if (two)
    {
        const auto pSet = curve (setDb);
        juce::Path between (pNow);                                                 // the difference, faintly: what Chisel does by itself now
        for (int i = 220; i >= 0; --i) { const double f = kFLo * std::pow (kFHi / kFLo, i / 220.0); between.lineTo (xOf (r, f), yOf (r, juce::jlimit (-kRange, kRange, setDb (f)))); }
        between.closeSubPath(); g.setColour (juce::Colours::white.withAlpha (0.09f)); g.fillPath (between);
        g.setColour (juce::Colour (0xffd8cfbf).withAlpha (0.9f)); dashed (pSet, 1.3f, 5.0f, 4.0f);
    }
    if (! loudTab) { g.setColour (juce::Colours::white.withAlpha (byp ? 0.4f : 1.0f)); g.strokePath (pNow, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved)); }

    // the line from the box to what it belongs to
    if (box != nullptr && box->isVisible())
    {
        const auto br = (box->getBounds() - graphNow().getPosition()).toFloat();
        juce::Point<float> at;
        if (cutBox) at = { xOf (r, v[pCut (selCut, 0)]), yOf (r, juce::jmax (-kRange, (double) v[pCut (selCut, 2)])) };
        else if (sel < kNodes) at = nodeAt (r, sel);
        if (cutBox || sel < kNodes)
        {
            const juce::Point<float> end (juce::jlimit (br.getX() + 12.0f, br.getRight() - 12.0f, at.x), br.getCentreY() < at.y ? br.getBottom() : br.getY());
            g.setColour ((cutBox ? kAutoCol : kNodeCol[sel]).withAlpha (0.85f)); g.drawLine (at.x, at.y, end.x, end.y, 1.4f);
        }
    }

    // the nodes
    for (int n = 0; n < kNodes; ++n)
    {
        const bool off = ! nodeOn (n);
        const auto col = kNodeCol[n].withMultipliedAlpha (eqOn && ! byp && ! off ? 1.0f : 0.45f); const double g0 = typed.getParam (gainOf (n));
        const juce::Point<float> c (xOf (r, typed.getParam (pF (n))), yOf (r, juce::jlimit (-kRange, kRange, g0)));
        const double dyn = typed.getParam (pD (n));
        if (! off && eqOn && ! byp && ! loudTab && std::abs (dyn) > 0.5 && juce::roundToInt (live[pType (n)]) <= tHighShelf)       // a dynamic node: how far it may move, also while nothing plays
        {
            const float y2 = yOf (r, juce::jlimit (-kRange, kRange, g0 + dyn * 0.12)), dl[2] = { 3.0f, 3.0f };
            if (n == sel) { g.setColour (col.withMultipliedAlpha (0.18f)); g.fillRect (juce::Rectangle<float> (c.x - 11.0f, juce::jmin (c.y, y2), 22.0f, std::abs (y2 - c.y))); }
            juce::Path stem, d2; stem.startNewSubPath (c.x, c.y); stem.lineTo (c.x, y2); juce::PathStrokeType (1.6f).createDashedStroke (d2, stem, dl, 2);
            g.setColour (col.withMultipliedAlpha (0.95f)); g.fillPath (d2); g.drawLine (c.x - 10.0f, y2, c.x + 10.0f, y2, 2.4f);
        }
        if (w.trkOn[(size_t) n] && ! byp)                                         // it chases: where it has been, and where it is now
        {
            const auto& tr = trail[(size_t) n];
            for (size_t i = 1; i < tr.size(); ++i) { g.setColour (col.withMultipliedAlpha (0.5f * (float) i / (float) tr.size())); g.drawLine (xOf (r, tr[i - 1].x), yOf (r, juce::jlimit (-kRange, kRange, (double) tr[i - 1].y)), xOf (r, tr[i].x), yOf (r, juce::jlimit (-kRange, kRange, (double) tr[i].y)), 1.5f); }
        }
        const juce::Point<float> now (xOf (r, live[pF (n)]), yOf (r, juce::jlimit (-kRange, kRange, (double) live[pG (n)])));
        if (eqOn && ! byp && ! loudTab && now.getDistanceFrom (c) > 4.0f)          // it reacts or chases: a white dot where it is now, joined to where it is set
        { g.setColour (col.withMultipliedAlpha (0.8f)); g.drawLine (c.x, c.y, now.x, now.y, 1.3f); g.setColour (juce::Colours::white); g.fillEllipse (now.x - 3.5f, now.y - 3.5f, 7.0f, 7.0f); }
        if (loudTab && ! sameLoud (n))                                             // its other place, on the other curve
        {
            const float y2 = yOf (r, juce::jlimit (-kRange, kRange, (double) typed.getParam (drawsLoud() ? pG (n) : pGaleG0 + n)));
            g.setColour (col.withMultipliedAlpha (0.7f)); g.drawLine (c.x, c.y, c.x, y2, 1.2f); g.setColour (kDark); g.fillEllipse (c.x - 4.5f, y2 - 4.5f, 9.0f, 9.0f); g.setColour (drawsLoud() ? kQuietCol : kLoudCol); g.drawEllipse (c.x - 4.0f, y2 - 4.0f, 8.0f, 8.0f, 1.5f);
        }
        const bool chosen = (n == sel || sel == kNodes) && nodesA > 0.9f;
        if (chosen) sk::slate::halo (g, c, 20.0f, col, 0.6f);
        g.setColour (kDark.withAlpha (0.9f)); g.fillEllipse (c.x - 9.0f, c.y - 9.0f, 18.0f, 18.0f);
        if (off) { g.setColour (col); g.drawEllipse (c.x - 7.2f, c.y - 7.2f, 14.4f, 14.4f, 1.2f); }           // off: a ring
        else { g.setColour (col); g.fillEllipse (c.x - 7.2f, c.y - 7.2f, 14.4f, 14.4f); }
        g.setColour (off ? kText.withAlpha (0.7f) : kDark); g.setFont (mono (9.0f)); g.drawText (juce::String (n + 1), juce::Rectangle<float> (c.x - 7.0f, c.y - 6.0f, 14.0f, 12.0f), juce::Justification::centred, false);
        if (nodeFromLearn (n)) { g.setColour (kAutoCol.withAlpha (0.9f)); g.setFont (mono (8.0f)); g.drawText ("LEARN", juce::Rectangle<float> (c.x - 20.0f, c.y < r.getY() + 14.0f ? c.y + 10.0f : c.y - 21.0f, 40.0f, 10.0f), juce::Justification::centred, false); }
        if (w.trkOn[(size_t) n] && ! byp && n == sel && now.getDistanceFrom (c) > 4.0f && std::abs (live[pG (n)]) > 0.3f)
        { g.setColour (col); g.setFont (mono (8.5f)); g.drawText ("NOW " + hz (live[pF (n)]), juce::Rectangle<float> (now.x - 60.0f, now.y + 9.0f, 120.0f, 11.0f), juce::Justification::centred, false); }
    }
    // the auto cuts: a square at the deepest each may cut, a white dot where it is now
    for (int h = 0; h < kHelpers; ++h)
    {
        if (! cutUsed (h)) continue;
        const float x = xOf (r, v[pCut (h, 0)]), y = yOf (r, juce::jmax (-kRange, (double) v[pCut (h, 2)])), yn = yOf (r, juce::jmax (-kRange, (double) w.helperGain[(size_t) h]));
        const bool chosen = cutBox && h == selCut; const auto col = (autoOn && ! byp ? kAutoCol : kAutoCol.withSaturation (0.2f)).withMultipliedBrightness (autoA > 0.9f ? 1.0f : 0.62f).withMultipliedAlpha (autoOn ? 1.0f : 0.5f);
        if (chosen) sk::slate::halo (g, { x, y }, 20.0f, kAutoCol, 0.55f);
        if (autoOn && ! byp) { g.setColour (col.withMultipliedAlpha (0.8f)); g.drawLine (x, yn, x, y, 1.0f); }
        const juce::Rectangle<float> b (x - 10.0f, y - 8.0f, 20.0f, 16.0f);
        g.setColour (kDark.withAlpha (0.9f)); g.fillRoundedRectangle (b, 3.0f); g.setColour (col); g.fillRoundedRectangle (b.reduced (1.2f), 2.2f);
        g.setColour (juce::Colour (0xff06201c)); g.setFont (mono (9.0f)); g.drawText ("A" + juce::String (h + 1), b, juce::Justification::centred, false);
        if (autoOn && ! byp && y - yn > 11.0f) { g.setColour (juce::Colours::white); g.fillEllipse (x - 3.0f, yn - 3.0f, 6.0f, 6.0f); }
    }

    if (hearing() > 0 && ! byp)
    {
        g.setColour (kOnCol); g.setFont (mono (10.0f));
        g.drawText ("HEARING NODE " + juce::String (hearing()) + "'S BAND ONLY", juce::Rectangle<float> (r.getCentreX() - 130.0f, r.getY() + 15.0f, 260.0f, 13.0f), juce::Justification::centred, false);
    }
    drawReadout (g, r);
    drawStatus (g, scr);
    if (dark) sk::slate::cracks (g, scr);
}

// one line under the graph: what happens now, in plain words
void ChiselConsole::drawStatus (juce::Graphics& g, juce::Rectangle<float> scr)
{
    const auto bar = scr.withTrimmedTop (scr.getHeight() - 22.0f).withTrimmedBottom (4.0f).reduced (8.0f, 0.0f);
    g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (bar, 4.0f);
    const auto line = bar.reduced (8.0f, 0.0f);
    const float cx = promptLine (g, line, mono (9.5f));
    g.setFont (mono (9.5f)); g.setColour (kText.withAlpha (0.92f));
    if (cx == line.getX()) g.drawFittedText (statusLine(), line.toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

juce::String ChiselConsole::statusLine()
{
    if (flashTicks > 0) return flash;
    if (bypassed()) return "BYPASSED: NOTHING HERE CHANGES THE SOUND.";
    if (const int hr = hearing(); hr > 0) return "YOU HEAR NODE " + juce::String (hr) + "'S BAND ONLY. RIGHT-CLICK THE NODE TO STOP, BEFORE YOU BOUNCE.";
    const int tab = tabNow(), page = basePage();
    if (page == pgBands) return "DRAG A LINE TO MOVE A CROSSOVER. CLICK A BAND TO SET IT BELOW.";
    if (tab == tLearn)
    {
        if (learning) return "LISTENING. PLAY THE SOUND.";
        if (! memo.empty())
        {
            int n = 0; for (int k = 0; k < kNodes; ++k) if (nodeFromLearn (k)) ++n;
            int c = 0; for (int h = 0; h < kHelpers; ++h) if (cutUsed (h) && stillLearned (pCut (h, 2))) ++c;
            if (n + c == 0) return "YOU HAVE CHANGED EVERYTHING LEARN PLACED.";
            juce::String t = "LEARN PLACED " + juce::String (n) + (n == 1 ? " NODE" : " NODES");
            if (c > 0) t << " AND " << c << (c == 1 ? " CUT THAT WORKS" : " CUTS THAT WORK") << " ONLY WHILE ITS SPOT STICKS OUT (GREEN)";
            return t + ".";
        }
        return "PRESS LISTEN, PLAY THE SOUND, THEN PRESS APPLY. LEARN SETS THE EQ FOR YOU.";
    }
    if (page == pgLoud)
        return drawsLoud() ? "AS THE WHOLE TRACK GETS LOUDER, THE EQ SLIDES FROM THE BLUE CURVE TO THE ORANGE ONE."
                           : "THE BLUE CURVE IS YOUR NORMAL EQ. PRESS LOUD TO DRAW THE ONE FOR THE LOUD PARTS.";
    if (tab == tRoom) return typed.getParam (pCarveMode) > 1.5f ? "BLUE: WHAT THIS TRACK GIVES UP, SO THAT " + (roomNames().isNotEmpty() ? roomNames() : juce::String ("THE OTHER TRACK")) + " IS HEARD." : juce::String ("PICK A TRACK BELOW: THIS ONE THEN DIPS WHERE THAT ONE IS LOUD.");
    if (tab == tComp)
    {
        if (typed.getParam (pCompOn) < 0.5f) return "THE COMPRESSOR IS OFF. SWITCH IT ON TO HEAR WHAT THESE DIALS DO.";
        const float ratio = typed.getParam (pRatio);
        return "THE COMPRESSOR TURNS DOWN WHAT IS OVER " + juce::String (juce::roundToInt (typed.getParam (pCompThresh))) + " DB: EVERY " + juce::String (ratio, std::abs (ratio - std::round (ratio)) < 0.05f ? 0 : 1) + " DB OVER COMES OUT AS 1 DB.";
    }
    if (typed.getParam (pEqOn) < 0.5f) return "THE EQ IS OFF: THE NODES AND THE LOW AND HIGH CUT DO NOTHING.";
    if (sel >= kNodes) return juce::String ("ALL NODES: THE BOX MOVES THE SIX NODES ") + (typed.getParam (pAllMode) > 0.5f ? "TO THE SAME VALUES." : "TOGETHER.");
    const juce::String who = "NODE " + juce::String (sel + 1);
    if (! nodeOn (sel)) return who + " IS OFF. DRAG IT, OR SWITCH IT ON IN ITS BOX.";
    const int m = movesOf (sel), ty = juce::jlimit (0, 5, juce::roundToInt (typed.getParam (pType (sel))));
    const float f = typed.getParam (pF (sel)), db = typed.getParam (pG (sel)); const bool flat = std::abs (db) < 0.05f;
    if (ty == tNotch && m != mChase) return who + " TAKES OUT A NARROW BAND AT " + hz (f) + ".";
    if (ty == tLowCut) return who + " CUTS EVERYTHING BELOW " + hz (f) + ".";
    if (ty == tHighCut) return who + " CUTS EVERYTHING ABOVE " + hz (f) + ".";
    const juce::String does = db < 0.0f ? "CUTS " : "BOOSTS ";
    if (m == mChase || m == mBoth)
    {
        if (! canMove (sel, mChase)) return who + " IS SET TO FOLLOW A RING, BUT ONLY A BELL OR A NOTCH CAN: IT STAYS PUT.";
        if (flat && ty != tNotch) return who + " IS FLAT. DRAG IT DOWN, SO IT HAS SOMETHING TO DO WITH THE RING.";
        juce::String t = who + (ty == tNotch ? juce::String (" TAKES OUT") : " " + does + plainDb (db) + " AND MOVES WITH") + " THE RING NEAR " + hz (f) + ".";
        if (haveView && view.trkOn[(size_t) sel]) t << " IT IS AT " << hz (view.nodeF[(size_t) sel]) << " NOW.";
        return t;
    }
    if (m == mLoudness && canMove (sel, mLoudness))
    {
        const float d = typed.getParam (pD (sel)) * 0.12f;
        const juce::String when = typed.getParam (pDAuto (sel)) > 0.5f ? " WHEN " + hz (f) + " GETS LOUDER THAN USUAL." : " WHEN " + hz (f) + " IS OVER " + juce::String (juce::roundToInt (typed.getParam (pDT (sel)))) + " DB.";
        if (flat) return who + (d < 0 ? " CUTS UP TO " : " BOOSTS UP TO ") + plainDb (d) + when;
        if ((d < 0) == (db < 0)) return who + " " + does + plainDb (db) + ", AND UP TO " + plainDb (d) + " MORE" + when;
        return who + " " + does + plainDb (db) + ", AND TAKES UP TO " + plainDb (d) + " OF THAT BACK" + when;
    }
    if (flat) return who + " IS FLAT. DRAG IT UP OR DOWN.";
    if (ty == tLowShelf || ty == tHighShelf) return who + " " + does + "EVERYTHING " + (ty == tLowShelf ? "BELOW " : "ABOVE ") + hz (f) + " BY " + plainDb (db) + ".";
    return who + " " + does + plainDb (db) + " AT " + hz (f) + ", ALL THE TIME.";
}

//==============================================================================
// THE STRIP
ChiselConsole::Lamp ChiselConsole::lampOf (int t)
{
    Lamp l; const bool byp = bypassed();
    switch (t)
    {
        case tLearn:
        {
            l.on = true;
            if (learning) { l.says = "heard " + juce::String (learner.heard(), 1) + " s"; l.working = true; break; }
            int n = 0; for (int k = 0; k < kNodes; ++k) if (nodeFromLearn (k)) ++n;
            int c = 0; for (int h = 0; h < kHelpers; ++h) if (cutUsed (h) && stillLearned (pCut (h, 2))) ++c;
            l.says = n + c > 0 ? juce::String (n) + (n == 1 ? " node, " : " nodes, ") + juce::String (c) + (c == 1 ? " cut" : " cuts") : juce::String (memo.empty() ? "fills in an EQ" : "all changed");
            break;
        }
        case tEq:
        {
            float v[kNumParams]; valuesInto (v); Dsp::applyAll (v);
            int n = 0, nd = 0, nm = 0;
            for (int k = 0; k < kNodes; ++k)
            {
                if (v[pOn (k)] < 0.5f) continue;
                const int ty = juce::roundToInt (v[pType (k)]); const bool dyn = ty <= tHighShelf && std::abs (v[pD (k)]) > 0.5f, moves = (ty == tBell || ty == tNotch) && v[pTrk (k)] > 0.5f;
                if (ty > tHighShelf || std::abs (v[pG (k)]) > 0.05f || dyn) ++n;
                if (moves) ++nm; else if (dyn) ++nd;
            }
            const int cuts = (v[pHP] > 21.0f ? 1 : 0) + (v[pLP] < 19990.0f ? 1 : 0);
            bool same = true; for (int k = 0; k < kNodes; ++k) same = same && sameLoud (k);
            const bool byLevel = loudOn() && ! same;
            l.on = v[pEqOn] > 0.5f; l.working = l.on && (n + cuts > 0 || byLevel);
            l.says = ! l.on ? juce::String ("off") : byLevel ? juce::String ("by level: on")
                   : n > 0 ? juce::String (n) + (n == 1 ? " band" : " bands") + (nm > 0 ? ", " + juce::String (nm) + " moving" : nd > 0 ? ", " + juce::String (nd) + " dynamic" : juce::String (" in use"))
                   : cuts > 0 ? juce::String (cuts == 2 ? "low and high cut" : v[pHP] > 21.0f ? "low cut" : "high cut") : juce::String ("flat");
            break;
        }
        case tRoom:
        {
            const int mode = juce::roundToInt (typed.getParam (pCarveMode)); const auto who = roomNames().toLowerCase();
            const juce::String letter = juce::String::charToString ((juce::juce_wchar) ('A' + juce::jlimit (0, 7, juce::roundToInt (typed.getParam (pCarveSlot)))));
            float deep = 0.0f; if (haveView) for (float c : view.carveCut) deep = juce::jmax (deep, c);
            l.on = mode > 0; l.working = mode == 1 || (mode == 2 && deep > 0.2f);
            const auto& room = *typed.engineForUi().roomClient(); bool here = who.isEmpty(); for (int k = 0; k < RoomClient::kPartners; ++k) here = here || room.found (k);
            l.says = mode == 0 ? juce::String ("off") : mode == 1 ? "sends on " + letter : ! here ? who + " is gone"
                   : l.working ? "-" + juce::String (deep, 1) + " db" + (who.isNotEmpty() ? ", " + who : " on " + letter) : who.isNotEmpty() ? who + " is quiet" : "hears " + letter;
            break;
        }
        default:
        {
            const float gr = haveView ? view.gr : 0.0f; l.on = typed.getParam (pCompOn) > 0.5f; l.working = l.on && gr > 0.1f;
            l.says = ! l.on ? juce::String ("off")
                   : bandsMode() > 0 ? juce::String (bandsMode() == 1 ? 3 : 4) + " bands" + (l.working ? ", -" + juce::String (gr, 1) + " db" : juce::String())
                   : l.working ? "taking off " + juce::String (gr, 1) + " db"
                   : stillLearned (pCompThresh) ? juce::String (typed.getParam (pRatio), 1) + ":1, set by learn" : juce::String ("on");
            break;
        }
    }
    if (byp && t != tLearn) { l.working = false; l.says = "bypassed"; }
    return l;
}
void ChiselConsole::flipTab (int t)
{
    switch (t)
    {
        case tEq:   flip (typed.info (pEqOn).id); break;
        case tComp: flip (typed.info (pCompOn).id); break;
        case tRoom:
            if (typed.getParam (pCarveMode) > 0.5f) typed.setParamFromUi (pCarveMode, 0.0f);
            else if (roomNames().isNotEmpty()) typed.setParamFromUi (pCarveMode, 2.0f);
            else { openTab (tRoom); roomMenu(); }                                    // nobody to make room for yet: ask who
            break;
        default: break;
    }
    repaint();
}

//==============================================================================
void ChiselConsole::drawComp (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit; const bool on = typed.getParam (pCompOn) > 0.5f && ! bypassed();
    const auto box = juce::Rectangle<float> (r.getX() + 8.0f, r.getY() + 8.0f, r.getWidth() - 40.0f, r.getHeight() - 26.0f);
    auto X = [&] (double db) { return box.getX() + box.getWidth() * (float) ((db + 60.0) / 60.0); };
    auto Y = [&] (double db) { return box.getBottom() - box.getHeight() * (float) ((db + 60.0) / 60.0); };
    g.setColour (kTextDim.withAlpha (0.4f)); g.drawRect (box, 1.0f); g.setColour (kTextDim.withAlpha (0.25f)); g.drawLine (X (-60), Y (-60), X (0), Y (0), 1.0f);
    const double thr = typed.getParam (pCompThresh), ratio = typed.getParam (pRatio), knee = typed.getParam (pKnee), mk = typed.getParam (pMakeup) + (haveView ? view.autoMakeup : 0.0f);
    juce::Path p;
    for (int i = 0; i <= 60; ++i) { const double in = -60.0 + i, out = std::clamp (in - Dsp::compGr (in, thr, ratio, knee) + mk, -60.0, 0.0); if (i == 0) p.startNewSubPath (X (in), Y (out)); else p.lineTo (X (in), Y (out)); }
    g.setColour (lit.withAlpha (on ? 1.0f : 0.4f)); g.strokePath (p, juce::PathStrokeType (1.8f));
    g.setColour (kTextDim.withAlpha (0.7f)); g.drawLine (X (thr), box.getBottom(), X (thr), box.getBottom() - 7.0f, 1.0f);
    if (haveView && view.inLevel > 0.001f && on)
    {
        const double in = juce::jlimit (-60.0, 0.0, 20.0 * std::log10 (view.inLevel)), out = juce::jlimit (-60.0, 0.0, in - view.gr + mk);
        sk::slate::halo (g, { X (in), Y (out) }, 10.0f, lit, 0.7f); g.setColour (kText); g.fillEllipse (X (in) - 3.0f, Y (out) - 3.0f, 6.0f, 6.0f);
    }
    const auto bar = juce::Rectangle<float> (r.getRight() - 22.0f, box.getY(), 10.0f, box.getHeight());
    const float gr = haveView && on ? juce::jlimit (0.0f, 24.0f, view.gr) : 0.0f;
    g.setColour (juce::Colours::black); g.fillRoundedRectangle (bar, 3.0f); g.setColour (kOnCol); g.fillRoundedRectangle (bar.withHeight (bar.getHeight() * gr / 24.0f), 3.0f);
    g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawText (on ? "TAKES OFF " + juce::String (gr, 1) + " DB" : juce::String ("OFF"), r.withTrimmedTop (r.getHeight() - 16.0f).reduced (8.0f, 0.0f), juce::Justification::centredLeft, false);
}

void ChiselConsole::typeMenu (int n)
{
    juce::PopupMenu m; m.addSectionHeader ("Node " + juce::String (n + 1) + " is a...");
    const int cur = juce::roundToInt (typed.getParam (pType (n)));
    for (int i = 0; i < 6; ++i) m.addItem (i + 1, kTypeNames[i], true, i == cur);
    m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (box != nullptr && box->isShowing() ? (juce::Component*) box.get() : (juce::Component*) nodeKeys[juce::jlimit (0, kNodes - 1, n)]), [this, n] (int r) { if (r > 0) { typed.setParamFromUi (pType (n), (float) (r - 1)); syncPage(); repaint(); } });
}

//==============================================================================
// 1.31.0: NODE MENUS, ADDING A NODE, TYPING A VALUE, THE NUMBERS UNDER THE MOUSE
bool ChiselConsole::nodeFlat (int k)
{
    return juce::roundToInt (typed.getParam (pType (k))) <= tHighShelf && std::abs (typed.getParam (pG (k))) < 0.05f && std::abs (typed.getParam (pD (k))) < 0.5f
        && std::abs (typed.getParam (pGaleG0 + k)) < 0.05f && typed.getParam (pTrk (k)) < 0.5f;
}
void ChiselConsole::nodeMenu (int n)
{
    const bool on = nodeOn (n); const int cur = juce::roundToInt (typed.getParam (pType (n)));
    juce::PopupMenu m; m.addSectionHeader ("Node " + juce::String (n + 1));
    m.addItem (10, "Hear this band alone", true, hearing() == n + 1);
    m.addItem (11, on ? "Switch this node off" : "Switch this node on");
    m.addItem (12, "Reset its gain to 0 dB", cur <= tHighShelf);
    {
        juce::PopupMenu ch; const int c = juce::roundToInt (typed.getParam (pCh (n)));
        static const char* const t[4] = { "As the whole EQ", "Stereo", "Mid", "Side" };
        for (int i = 0; i < 4; ++i) ch.addItem (20 + i, t[i], true, i == c);
        m.addSubMenu ("Channel: " + juce::String (t[juce::jlimit (0, 3, c)]), ch);
    }
    m.addSeparator();
    for (int i = 0; i < 6; ++i) m.addItem (i + 1, kTypeNames[i], true, i == cur);
    m.addSeparator();
    m.addItem (13, "Dynamic nodes and compressor hear the sidechain", true, typed.getParam (pKey) > 0.5f);
    m.setLookAndFeel (&getLookAndFeel());
    const juce::Component::SafePointer<ChiselConsole> w (this);
    const auto at = juce::Desktop::getMousePosition();
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ at.x, at.y, 1, 1 }), [w, n] (int r)
    {
        if (w == nullptr || r <= 0) return;
        auto& t = w->typed;
        if (r == 10) t.setParamFromUi (pHear, w->hearing() == n + 1 ? 0.0f : (float) (n + 1));
        else if (r == 11) { const bool wasOn = w->nodeOn (n); t.setParamFromUi (pOn (n), wasOn ? 0.0f : 1.0f); if (wasOn && w->hearing() == n + 1) t.setParamFromUi (pHear, 0.0f); }
        else if (r == 12) w->setGain (n, 0.0f);
        else if (r == 13) t.setParamFromUi (pKey, t.getParam (pKey) > 0.5f ? 0.0f : 1.0f);
        else if (r >= 20) t.setParamFromUi (pCh (n), (float) (r - 20));
        else t.setParamFromUi (pType (n), (float) (r - 1));
        w->syncPage(); w->repaint();
    });
}
void ChiselConsole::cutMenu (int h)
{
    juce::PopupMenu m; m.addSectionHeader ("Auto cut A" + juce::String (h + 1)); m.addItem (1, "Remove this auto cut");
    m.setLookAndFeel (&getLookAndFeel());
    const juce::Component::SafePointer<ChiselConsole> w (this);
    const auto at = juce::Desktop::getMousePosition();
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ at.x, at.y, 1, 1 }), [w, h] (int r) { if (w != nullptr && r == 1) { w->removeCut (h); w->repaint(); } });
}
// a double-click on an empty place: the nearest node that is off or doing nothing moves there (there are six)
void ChiselConsole::addNodeAt (double f, double db)
{
    int best = -1; bool bestBell = false; double bd = 1.0e9;
    for (int k = 0; k < kNodes; ++k)
    {
        const bool off = ! nodeOn (k);
        if (! off && ! nodeFlat (k)) continue;
        const bool bell = off || juce::roundToInt (typed.getParam (pType (k))) == tBell;      // a bell or a node that is off, before a flat shelf
        const double d = std::abs (std::log2 (f / juce::jmax (20.0f, typed.getParam (pF (k)))));
        if ((bell && ! bestBell) || (bell == bestBell && d < bd)) { best = k; bestBell = bell; bd = d; }
    }
    if (best < 0) { flash = "ALL SIX NODES ARE IN USE. RIGHT-CLICK ONE TO SWITCH IT OFF."; flashTicks = 120; repaint(); return; }
    if (! nodeOn (best)) { typed.setParamFromUi (pD (best), 0.0f); typed.setParamFromUi (pTrk (best), 0.0f); typed.setParamFromUi (pQ (best), 1.0f); }
    if (bestBell) typed.setParamFromUi (pType (best), (float) tBell);
    typed.setParamFromUi (pF (best), (float) juce::jlimit (20.0, 20000.0, f));
    if (drawsLoud()) typed.setParamFromUi (pGaleG0 + best, (float) db); else setGain (best, (float) db);
    typed.setParamFromUi (pOn (best), 1.0f);
    selectNode (best); boxOpen = true;
    if (getPage() != pgBig && ! eqPageOf (getPage()) && getPage() != pgLoud) openTab (tEq); else syncPage();
}
void ChiselConsole::typeValue (int prm, juce::Rectangle<int> cellBounds)
{
    if (paramOf (prm) == nullptr) return;
    bool dyn = prm == pAllD; for (int k = 0; k < kNodes; ++k) dyn = dyn || prm == pD (k);          // shown in dB, kept in per cent
    bool freq = false; for (int k = 0; k < kNodes; ++k) freq = freq || prm == pF (k); for (int h = 0; h < kHelpers; ++h) freq = freq || prm == pCut (h, 0);
    bool cut = false; for (int h = 0; h < kHelpers; ++h) cut = cut || prm == pCut (h, 2);
    const float now = typed.getParam (prm);
    valueBox = std::make_unique<juce::TextEditor>(); auto* b = valueBox.get();
    b->setBounds (cellBounds.withSizeKeepingCentre (cellBounds.getWidth() - 8, 24)); addAndMakeVisible (*b);
    b->setFont (mono (13.0f)); b->setJustification (juce::Justification::centred); b->setInputRestrictions (10, "0123456789.,-+kKhHzZdDbB ");
    b->setColour (juce::TextEditor::backgroundColourId, kScreen); b->setColour (juce::TextEditor::textColourId, kText);
    b->setText (freq ? juce::String (juce::roundToInt (now)) : juce::String (dyn ? now * 0.12f : now, dyn || cut ? 1 : 2), false); b->selectAll();
    const juce::Component::SafePointer<ChiselConsole> w (this);
    const auto closed = std::make_shared<bool> (false);                   // Return, Escape and the lost focus that follows them: only the first counts
    auto done = [w, prm, dyn, freq, cut, closed] (bool keep)
    {
        if (w == nullptr || w->valueBox == nullptr || *closed) return;
        *closed = true;
        auto& o = *w;
        auto t = o.valueBox->getText().trim().toLowerCase().replaceCharacter (',', '.');
        const bool thousands = freq && t.containsChar ('k');
        const auto digits = t.retainCharacters ("0123456789.-+");
        juce::MessageManager::callAsync ([w] { if (w != nullptr) w->valueBox.reset(); });
        if (! keep || ! digits.containsAnyOf ("0123456789")) return;
        float v = digits.getFloatValue();
        if (thousands) v *= 1000.0f;
        if (dyn) v /= 0.12f;
        if (cut) v = -std::abs (v);
        auto* p = o.paramOf (prm); const auto& range = p->getNormalisableRange(); v = juce::jlimit (range.start, range.end, v);
        int node = -1; for (int k = 0; k < kNodes; ++k) if (prm == pG (k)) node = k;
        if (node >= 0) o.setGain (node, v); else o.typed.setParamFromUi (prm, v);
        o.repaint();
    };
    b->onReturnKey = [done] { done (true); }; b->onFocusLost = [done] { done (true); }; b->onEscapeKey = [done] { done (false); };
    valueDone = done;
    b->grabKeyboardFocus();
}
void ChiselConsole::drawReadout (juce::Graphics& g, juce::Rectangle<float> r)
{
    if (hover < 0) return;
    juce::String t; juce::Point<float> at; juce::Colour col;
    if (hover >= 100)
    {
        const int h = hover - 100; if (! cutUsed (h)) return;
        const float f = typed.getParam (pCut (h, 0)), deep = typed.getParam (pCut (h, 2));
        t = "A" + juce::String (h + 1) + "   " + hz (f) + "   UP TO " + signedDb (deep) + "   Q " + juce::String (typed.getParam (pCut (h, 1)), 2);
        at = { xOf (r, f), yOf (r, juce::jmax (-kRange, (double) deep)) }; col = kAutoCol;
    }
    else
    {
        const int n = hover, ty = juce::jlimit (0, 5, juce::roundToInt (typed.getParam (pType (n))));
        const float f = typed.getParam (pF (n)), db = typed.getParam (gainOf (n)), d = typed.getParam (pD (n));
        t = juce::String (n + 1) + " " + juce::String (kTypeNames[ty]).toUpperCase() + "   " + hz (f);
        if (ty <= tHighShelf) t << "   " << signedDb (db);
        t << "   Q " << juce::String (typed.getParam (pQ (n)), 2);
        if (ty <= tHighShelf && std::abs (d) > 0.5f) t << "   DYN " << signedDb (d * 0.12f);
        if (! nodeOn (n)) t << "   OFF";
        at = { xOf (r, f), yOf (r, juce::jlimit (-kRange, kRange, (double) db)) }; col = kNodeCol[n];
    }
    g.setFont (mono (10.0f));
    const float w = g.getCurrentFont().getStringWidthFloat (t) + 16.0f, ht = 19.0f;
    const juce::Rectangle<float> box (juce::jlimit (r.getX(), juce::jmax (r.getX(), r.getRight() - w), at.x - w * 0.5f), at.y - 40.0f >= r.getY() ? at.y - 40.0f : at.y + 16.0f, w, ht);
    g.setColour (kDark.withAlpha (0.94f)); g.fillRoundedRectangle (box, 4.0f); g.setColour (col); g.drawRoundedRectangle (box, 4.0f, 1.0f);
    g.setColour (kText); g.drawText (t, box, juce::Justification::centred, false);
}
void ChiselConsole::detectorMenu()
{
    const bool keyed = typed.getParam (pKey) > 0.5f, odd = typed.getParam (pListen) > 0.5f || typed.getParam (pDetMode) > 0.5f || std::abs (typed.getParam (pTilt)) > 0.05f;
    juce::PopupMenu m; m.addSectionHeader ("Dynamic nodes and compressor listen to");
    m.addItem (1, "This track", true, ! keyed);
    m.addItem (2, "The sidechain input (with 3 or 4 bands the compressor stays on this track)", true, keyed);
    m.addSeparator();
    m.addItem (3, "Reset the compressor's detector: peak, no tilt", odd);
    m.setLookAndFeel (&getLookAndFeel());
    const juce::Component::SafePointer<ChiselConsole> w (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (hearsKey), [w] (int r)
    {
        if (w == nullptr || r <= 0) return;
        auto& t = w->typed;
        if (r <= 2) t.setParamFromUi (pKey, r == 2 ? 1.0f : 0.0f);
        else { t.setParamFromUi (pListen, 0.0f); t.setParamFromUi (pDetMode, 0.0f); t.setParamFromUi (pTilt, 0.0f); }
        w->repaint();
    });
}
void ChiselConsole::ceilMenu()
{
    static const float db[] = { 0.0f, -0.1f, -0.3f, -1.0f, -3.0f, -6.0f };
    const float cur = typed.getParam (pCeiling);
    juce::PopupMenu m; m.addSectionHeader ("Limiter at the output");
    for (int i = 0; i < 6; ++i) m.addItem (i + 1, i == 0 ? juce::String ("Off") : "Nothing over " + juce::String (db[i], 1) + " dB", true, std::abs (cur - db[i]) < 0.05f);
    m.setLookAndFeel (&getLookAndFeel());
    const juce::Component::SafePointer<ChiselConsole> w (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (ceilKey), [w] (int r) { if (w != nullptr && r > 0) { w->typed.setParamFromUi (pCeiling, db[r - 1]); w->repaint(); } });
}

//==============================================================================
// LEARN. Everything it writes goes through writeLearned(), which keeps what was there before, what it wrote and the full-strength value; the list is saved with
// the session, so Undo and Learn strength go on working after the window was closed, and both leave alone what was moved by hand since.
void ChiselConsole::readMemo()
{
    const auto t = prop ("learned").toString(); if (t == memoText) return;
    memoText = t; memo.clear(); memoNote = {}; memoHeard = 0.0f;
    const auto a = juce::StringArray::fromTokens (t, ";", "");
    if (a.size() < 3) return;
    memoHeard = a[0].getFloatValue(); lastAmt = a[1].getFloatValue(); memoNote = a[2];
    for (int i = 3; i < a.size(); ++i)
    {
        const auto e = juce::StringArray::fromTokens (a[i], ":", ""); if (e.size() < 5) continue;
        Wrote w; w.p = -1; for (int p = 0; p < kNumParams; ++p) if (e[0] == typed.info (p).id) { w.p = p; break; }       // by id, so a later version reads it too
        if (w.p < 0) continue;
        w.before = e[1].getFloatValue(); w.wrote = e[2].getFloatValue(); w.full = e[3].getFloatValue(); w.scaled = e[4] == "1"; memo.push_back (w);
    }
}
void ChiselConsole::saveMemo()
{
    if (memo.empty()) { typed.state->state.removeProperty ("learned", nullptr); memoText = {}; memoNote = {}; return; }
    juce::StringArray a { juce::String (memoHeard, 1), juce::String (typed.getParam (pLearnAmt), 1), memoNote };
    for (const auto& w : memo) a.add (juce::String (typed.info (w.p).id) + ":" + juce::String (w.before, 3) + ":" + juce::String (w.wrote, 3) + ":" + juce::String (w.full, 3) + ":" + (w.scaled ? "1" : "0"));
    memoText = a.joinIntoString (";"); setProp ("learned", memoText);
}
void ChiselConsole::writeLearned (int p, float v, bool scaled)
{
    Wrote w; w.p = p; w.before = typed.getParam (p); w.full = v; w.scaled = scaled;
    typed.setParamFromUi (p, scaled ? v * typed.getParam (pLearnAmt) * 0.01f : v); w.wrote = typed.getParam (p); memo.push_back (w);
}
void ChiselConsole::applyStrength()
{
    const float amt = typed.getParam (pLearnAmt); if (memo.empty() || std::abs (amt - lastAmt) < 0.04f) { lastAmt = amt; return; }
    for (auto& w : memo) if (w.scaled && std::abs (typed.getParam (w.p) - w.wrote) < 0.06f) { typed.setParamFromUi (w.p, w.full * amt * 0.01f); w.wrote = typed.getParam (w.p); }
    lastAmt = amt; saveMemo(); repaint();
}
void ChiselConsole::learnPress (int which)
{
    const int mode = juce::roundToInt (typed.getParam (pLearnMode)); const bool ref = mode == 2;
    auto begin = [this] (bool m) { learner.reset(); learning = true; matching = m; heardKept = false; learnNote = {}; repaint(); };
    if (which == 0)
    {
        if (! learning) { begin (false); return; }
        if (matching) return;                                                       // it is hearing the sound to change: the other key ends that
        learning = false;
        if (! ref) { heardKept = learner.ready(); learnNote = heardKept ? "Stopped. Press APPLY to use what it heard, or LISTEN to start again." : "Stopped. Nothing heard yet."; return; }
        if (! learner.ready()) { learnNote = "Nothing heard. Press SET REFERENCE and play the sound you like."; return; }
        reference = learner; haveRef = true; learnNote = "Reference kept (" + juce::String (reference.heard(), 1) + " s). Now press MATCH TO IT and play your own sound.";
        return;
    }
    if (ref && ! learning) { if (haveRef) begin (true); else learnNote = "First press SET REFERENCE and play the sound you like."; return; }
    if ((! learning && ! heardKept) || (ref && ! matching)) return;
    learning = false; matching = false; heardKept = false;
    if (! learner.ready()) { learnNote = "Nothing heard. Press the key again and play the sound."; return; }
    const auto fit = ref ? learner.fitMatch (reference, 100.0f) : learner.fit (mode == 1, 100.0f);          // at full strength: Learn strength scales it
    if (! fit.ok) { learnNote = "Could not learn that. Try a longer piece."; return; }
    learnApply (fit, mode == 1, ref);
}
void ChiselConsole::learnApply (const Fit& fit, bool copy, bool match)
{
    // 1.31.0: Learn takes the nodes that are off, flat or from the last Learn first, so a node shaped by hand stays while there is room
    bool spare[kNodes], learnt[kNodes];
    for (int k = 0; k < kNodes; ++k) { learnt[k] = nodeFromLearn (k); spare[k] = learnt[k] || ! nodeOn (k) || nodeFlat (k); }
    const bool hpLearnt = wroteFor (pHP) != nullptr && stillLearned (pHP);
    std::vector<int> found, slots;
    for (int i = 0; i < kNodes; ++i) if (fit.node[i].used) found.push_back (i);
    for (int k = 0; k < kNodes; ++k) if (spare[k]) slots.push_back (k);
    for (int k = 0; k < kNodes; ++k) if (! spare[k]) slots.push_back (k);
    slots.resize (found.size()); std::sort (slots.begin(), slots.end());
    std::sort (found.begin(), found.end(), [&fit] (int x, int y) { return fit.node[x].f < fit.node[y].f; });
    int take[kNodes]; for (int k = 0; k < kNodes; ++k) take[k] = -1;
    for (size_t j = 0; j < slots.size(); ++j) take[slots[j]] = found[j];

    memo.clear(); memoHeard = (float) learner.heard();
    for (int k = 0; k < kNodes; ++k)
    {
        const bool along = loudOn() && sameLoud (k);
        if (take[k] >= 0)
        {
            const auto& nf = fit.node[take[k]];
            writeLearned (pOn (k), 1.0f, false); writeLearned (pType (k), (float) tBell, false); writeLearned (pD (k), 0.0f, false); writeLearned (pF (k), nf.f, false); writeLearned (pQ (k), nf.q, false);
            writeLearned (pTrk (k), typed.getParam (pLearnFollow) > 0.5f ? 1.0f : 0.0f, false);
            writeLearned (pG (k), nf.g, true); if (along) writeLearned (pGaleG0 + k, nf.g, true);
        }
        else if (learnt[k]) { writeLearned (pG (k), 0.0f, false); writeLearned (pTrk (k), 0.0f, false); if (along) writeLearned (pGaleG0 + k, 0.0f, false); }
    }
    if (! copy && (fit.hp > 21.0f || hpLearnt || typed.getParam (pHP) <= 21.0f)) writeLearned (pHP, fit.hp, false);
    int cuts = 0;
    for (int h = 0; h < kHelpers; ++h)
    {
        const auto& hf = fit.helper[h]; const bool put = ! copy && ! match && hf.used; if (put) ++cuts;
        writeLearned (pCut (h, 0), put ? hf.f : 1000.0f, false); writeLearned (pCut (h, 1), put ? hf.q : 2.0f, false); writeLearned (pCut (h, 2), put ? hf.cut : 0.0f, true);
    }
    if (cuts > 0) { writeLearned (pFixOn, 1.0f, false); writeLearned (pFixMode, 0.0f, false); }
    writeLearned (pEqOn, 1.0f, false);
    const bool comp = (bool) prop ("learnComp", true);
    if (comp) { writeLearned (pCompThresh, fit.threshold, false); writeLearned (pRatio, fit.ratio, false); writeLearned (pCompOn, 1.0f, false); }
    memoNote = juce::String (fit.used) + "," + juce::String (cuts) + "," + juce::String (juce::roundToInt (copy ? 20.0f : fit.hp)) + "," + (comp ? juce::String (juce::roundToInt (fit.threshold)) + " DB  " + juce::String (fit.ratio, 1) : juce::String());
    lastAmt = typed.getParam (pLearnAmt); saveMemo(); learnNote = {}; selCut = 0; repaint();
}
void ChiselConsole::learnUndo()
{
    if (memo.empty()) return;
    int kept = 0;
    for (const auto& w : memo) { if (std::abs (typed.getParam (w.p) - w.wrote) < 0.06f) typed.setParamFromUi (w.p, w.before); else ++kept; }       // what was moved by hand since stays
    memo.clear(); saveMemo();
    learnNote = kept > 0 ? "Undone. What you moved yourself since then stays." : "Undone: back to what it was before Learn."; repaint();
}
void ChiselConsole::drawLearn (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit; const int mode = juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pLearnMode)));
    const auto in = r.reduced (9.0f, 5.0f); const float lh = (in.getHeight() - (learning ? 6.0f : 0.0f)) / 4.0f;
    auto put = [&] (int i, const juce::String& a, const juce::String& b, juce::Colour c, float x = 16.0f)
    {
        const auto l = in.withTrimmedTop (lh * (float) i).withHeight (lh);
        g.setFont (mono (9.0f)); g.setColour (lit); g.drawText (a, l.withWidth (x), juce::Justification::centredLeft, false);
        g.setColour (c); g.drawFittedText (b, l.withTrimmedLeft (x).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    };
    if (learning)
    {
        put (0, {}, "LISTENING  " + juce::String (learner.heard(), 1) + " S", lit, 0.0f);
        put (1, {}, mode == 2 && ! matching ? "PLAY IT, THEN PRESS KEEP IT." : "PLAY THE SOUND, THEN PRESS APPLY.", kText, 0.0f);
        put (2, {}, "FIVE SECONDS OR MORE IS BEST.", kTextDim, 0.0f);
        const auto bar = juce::Rectangle<float> (in.getX(), in.getBottom() - 4.0f, in.getWidth(), 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f)); g.fillRect (bar); g.setColour (lit); g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, (haveView ? view.inLevel : 0.0f) * 2.0f)));
        return;
    }
    if (learnNote.isNotEmpty()) { g.setFont (mono (9.0f)); g.setColour (kText); g.drawFittedText (learnNote.toUpperCase(), in.toNearestInt(), juce::Justification::centredLeft, 4, 1.0f); return; }
    if (! memo.empty())
    {
        const auto n = juce::StringArray::fromTokens (memoNote, ",", "");
        put (0, {}, "IT HEARD " + juce::String (memoHeard, 1) + " S AND SET:", kText, 0.0f);
        put (1, n[0], n[0] == "1" ? "NODE, FOR WHAT STICKS OUT" : "NODES, FOR WHAT STICKS OUT", kText);
        put (2, n[1], n[1] == "1" ? "CUT, FOR WHAT COMES AND GOES" : "CUTS, FOR WHAT COMES AND GOES", kText);
        juce::String t; if (n[2].getIntValue() > 21) t << "LOW CUT " << n[2] << " HZ  "; if (n[3].isNotEmpty()) t << "COMP " << n[3] << ":1"; else t << "COMP LEFT ALONE";
        put (3, "+", t, kTextDim); return;
    }
    static const char* const t[3][3] = { { "PRESS LISTEN, PLAY THE SOUND.", "PRESS APPLY.", "NODES YOU SHAPED ARE KEPT." },
                                         { "PRESS LISTEN, PLAY THE SOUND TO COPY.", "PRESS APPLY.", "USE IT ON OTHER SOUNDS." },
                                         { "SET REFERENCE: PLAY IT, KEEP IT.", "MATCH TO IT: PLAY YOUR SOUND.", "PRESS APPLY." } };
    for (int i = 0; i < 3; ++i) put (i, i < 2 || mode == 2 ? juce::String (i + 1) : juce::String(), t[mode][i], i < 2 || mode == 2 ? kText : kTextDim, i < 2 || mode == 2 ? 16.0f : 0.0f);
}

//==============================================================================
// AUTO CUTS: one small glass for each
void ChiselConsole::drawSlot (juce::Graphics& g, juce::Rectangle<float> r, int h)
{
    const auto in = r.reduced (6.0f, 1.0f);
    if (! cutUsed (h)) { g.setColour (kTextDim.withAlpha (0.55f)); g.setFont (mono (8.5f)); g.drawText ("A" + juce::String (h + 1) + "  -", in, juce::Justification::centred, false); return; }
    const bool on = typed.getParam (pFixOn) > 0.5f && ! bypassed(); const float deep = -typed.getParam (pCut (h, 2)), now = haveView && on ? juce::jmax (0.0f, -view.helperGain[(size_t) h]) : 0.0f;
    if (cutBox && h == selCut) { g.setColour (kAutoCol.withAlpha (0.18f)); g.fillRect (r); g.setColour (kAutoCol); g.drawRoundedRectangle (r.reduced (0.6f), 4.0f, 1.2f); }
    g.setColour (kAutoCol.withAlpha (0.35f)); g.fillRect (r.getX() + 2.0f, r.getBottom() - 3.0f, (r.getWidth() - 4.0f) * juce::jlimit (0.0f, 1.0f, now / juce::jmax (0.5f, deep)), 2.0f);
    g.setFont (mono (8.5f)); g.setColour (kAutoCol.withAlpha (on ? 1.0f : 0.5f)); g.drawText ("A" + juce::String (h + 1), in, juce::Justification::centredLeft, false);
    g.setColour (kText.withAlpha (on ? 1.0f : 0.5f)); g.drawText (hz (typed.getParam (pCut (h, 0))), in, juce::Justification::centredRight, false);
}

//==============================================================================
// the level of a dynamic node's band, and the line it moves above
void ChiselConsole::drawThreshold (juce::Graphics& g, juce::Rectangle<float> r)
{
    if (sel >= kNodes) { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("EVERY NODE HAS ITS OWN LINE", r, juce::Justification::centred, false); return; }
    const auto bar = r.reduced (1.0f);
    const bool autoThr = typed.getParam (pDAuto (sel)) > 0.5f, heard = haveView && view.nodeLevel[(size_t) sel] > -100.0f;
    const float lv = heard ? view.nodeLevel[(size_t) sel] : -120.0f, thr = autoThr ? (haveView ? view.nodeThr[(size_t) sel] : 0.0f) : typed.getParam (pDT (sel));
    const juce::Colour mint (0xff9fe0b4);
    if (lv > -60.0f) { g.setColour (mint.withAlpha (0.85f)); g.fillRoundedRectangle (bar.withRight (ThrHit::xAt (r, lv)), 3.0f); }
    if (! autoThr || thr < -0.05f)
    {
        const float x = ThrHit::xAt (r, thr);
        g.setColour (kDark); g.fillRect (x - 3.0f, r.getY(), 6.0f, r.getHeight()); g.setColour (kOnCol); g.fillRect (x - 2.0f, r.getY(), 4.0f, r.getHeight());
    }
}
// the words beside the dials of the chosen node
void ChiselConsole::drawEqText (juce::Graphics& g, juce::Rectangle<float> r, bool ring)
{
    juce::String head, a, b;
    if (ring)
    {
        head = "IT HUNTS THE WHISTLE NEAR WHERE YOU PUT IT."; a = "For a ring that changes pitch.";
        if (sel < kNodes && movesOf (sel) == mBoth) b = "It also reacts when its band is loud.";
    }
    else if (sel >= kNodes) { head = "ALL NODES"; a = "The six nodes do not all do the same."; b = "A key in the box on the graph sets them all."; }
    else if (! nodeOn (sel)) { head = "NODE " + juce::String (sel + 1) + " IS OFF."; a = "Switch it on in the box on the graph."; b = "Its settings are kept."; }
    else
    {
        head = "NODE " + juce::String (sel + 1) + " STAYS WHERE YOU PUT IT.";
        a = canMove (sel, mLoudness) ? "To make it react, pick one of the other two in the box on the graph." : "A cut or a notch has no gain to move with the level.";
        b = "Right-click a node to hear its band alone or switch it off.";
    }
    const float cy = r.getCentreY();
    g.setColour (kText); g.setFont (mono (12.0f)); g.drawFittedText (head, r.withY (cy - 38.0f).withHeight (32.0f).reduced (10.0f, 0.0f).toNearestInt(), juce::Justification::centred, 2, 0.9f);
    g.setColour (kTextDim); g.setFont (mono (9.5f)); g.drawFittedText (a.toUpperCase(), r.withY (cy).withHeight (16.0f).reduced (10.0f, 0.0f).toNearestInt(), juce::Justification::centred, 2, 0.8f);
    g.drawFittedText (b.toUpperCase(), r.withY (cy + 20.0f).withHeight (16.0f).reduced (10.0f, 0.0f).toNearestInt(), juce::Justification::centred, 2, 0.8f);
    if (dark) sk::slate::cracks (g, r);
}

//==============================================================================
// the compressor's bands, on the graph
void ChiselConsole::drawBands (juce::Graphics& g, juce::Rectangle<float> scr)
{
    const auto r = plotOf (scr); const auto lit = dark ? sk::slate::emberHi : kLit;
    const int nb = bandsMode() == 1 ? 3 : 4;
    g.setFont (mono (9.0f));
    for (auto m : { std::pair<double, const char*> { 100.0, "100" }, { 1000.0, "1K" }, { 10000.0, "10K" } })
    {
        g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawLine (xOf (r, m.first), r.getY(), xOf (r, m.first), r.getBottom(), 1.0f);
        g.setColour (kTextDim.withAlpha (0.9f)); g.drawText (m.second, juce::Rectangle<float> (xOf (r, m.first) - 20.0f, r.getBottom() + 2.0f, 40.0f, 12.0f), juce::Justification::centred, false);
    }
    const double x0 = typed.getParam (pMbX0), x1 = juce::jmax (x0 * 1.25, (double) typed.getParam (pMbX1)), x2 = juce::jmax (x1 * 1.25, (double) typed.getParam (pMbX2));
    const double edge[5] = { kFLo, x0, x1, nb == 3 ? kFHi : x2, kFHi };
    const bool on = typed.getParam (pCompOn) > 0.5f && ! bypassed();
    for (int b = 0; b < nb; ++b)
    {
        const float a = xOf (r, edge[b]), z = xOf (r, edge[b + 1]);
        const float gr = haveView && on ? view.mbGr[(size_t) b] : 0.0f, h = r.getHeight() * juce::jlimit (0.0f, 1.0f, gr / 18.0f);
        g.setColour (lit.withAlpha (b == selBand ? 0.18f : 0.07f)); g.fillRect (a + 2.0f, r.getY(), z - a - 4.0f, r.getHeight());
        g.setColour (lit.withAlpha (0.75f)); g.fillRoundedRectangle (a + 2.0f, r.getY(), z - a - 4.0f, juce::jmax (3.0f, h), 3.0f);
        g.setColour (kText); g.setFont (mono (9.5f));
        g.drawFittedText ("BAND " + juce::String (b + 1) + "   " + juce::String (gr > 0.05f ? -gr : 0.0f, 1) + " DB", juce::Rectangle<float> (a + 4.0f, r.getY() + h + 6.0f, z - a - 8.0f, 14.0f).toNearestInt(), juce::Justification::centred, 1, 0.75f);
        if (typed.getParam (pMbSolo) > 0.5f && juce::roundToInt (typed.getParam (pMbSolo)) == b + 1) { g.setColour (kOnCol); g.drawText ("SOLO", juce::Rectangle<float> (a, r.getY() + h + 22.0f, z - a, 12.0f), juce::Justification::centred, false); }
    }
    for (int i = 0; i < nb - 1; ++i)
    {
        const float x = xOf (r, edge[i + 1]);
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (x - 0.8f, r.getY(), 1.6f, r.getHeight());
        const juce::Rectangle<float> chip (x - 31.0f, r.getBottom() - 26.0f, 62.0f, 16.0f);
        g.setColour (juce::Colour (0xffb7bcbe)); g.fillRoundedRectangle (chip, 4.0f); g.setColour (kDark); g.setFont (mono (9.0f)); g.drawText (hz (edge[i + 1]), chip, juce::Justification::centred, false);
    }
    if (typed.getParam (pCompOn) < 0.5f) { g.setColour (kTextDim); g.setFont (mono (11.0f)); g.drawText ("THE COMPRESSOR IS OFF", r, juce::Justification::centred, false); }
    if (dark) sk::slate::cracks (g, scr);
}

//==============================================================================
// UNDO and REDO. The settings are looked at 30 times a second; when they have stood still for a moment after a click or the wheel in the window, that is a step.
// A change nobody made here (automation, the host) moves the present without making one.
std::vector<float> ChiselConsole::settingsNow()
{
    std::vector<float> s ((size_t) kNumParams, 0.0f);
    for (int i = 0; i < kNumParams; ++i) if (settingKept (i)) s[(size_t) i] = typed.getParam (i);
    return s;
}
bool ChiselConsole::canUndo()
{
    const auto& h = typed.engineForUi().history();
    return h.at > 0 || (touched && h.at >= 0 && h.at < (int) h.states.size() && settingsNow() != h.states[(size_t) h.at]);   // (a change made a moment ago counts too)
}
bool ChiselConsole::canRedo() { const auto& h = typed.engineForUi().history(); return h.at >= 0 && h.at + 1 < (int) h.states.size(); }
void ChiselConsole::historyTick()
{
    auto& h = typed.engineForUi().history(); auto now = settingsNow();
    if (h.at < 0 || h.at >= (int) h.states.size()) { h.states.assign (1, now); h.at = 0; seen = std::move (now); return; }
    if (juce::Desktop::getInstance().getMainMouseSource().isDragging()) { stillTicks = 0; return; }
    if (now != seen) { seen = std::move (now); stillTicks = 0; return; }
    if (now == h.states[(size_t) h.at] || ++stillTicks < 9) return;
    stillTicks = 0;
    if (touched)
    {
        h.states.resize ((size_t) h.at + 1); h.states.push_back (std::move (now));
        if (h.states.size() > 100) h.states.erase (h.states.begin());
        h.at = (int) h.states.size() - 1;
    }
    else { h.states.resize ((size_t) h.at + 1); h.states[(size_t) h.at] = std::move (now); }
    touched = false;
}
void ChiselConsole::abSwitched()   // Undo never crosses from A to B: it starts again from what is heard now
{
    auto& h = typed.engineForUi().history();
    seen = settingsNow(); h.states.assign (1, seen); h.at = 0; touched = false; stillTicks = 0;
}
void ChiselConsole::historyStep (int by)
{
    closeValue (false); later.stopTimer();
    auto& h = typed.engineForUi().history();
    if (h.at < 0 || h.at >= (int) h.states.size()) return;
    if (auto now = settingsNow(); touched && now != h.states[(size_t) h.at]) { h.states.resize ((size_t) h.at + 1); h.states.push_back (std::move (now)); ++h.at; }   // a change not yet noted
    const int to = h.at + by; if (to < 0 || to >= (int) h.states.size()) return;
    h.at = to; const auto s = h.states[(size_t) to];
    for (int i = 0; i < kNumParams; ++i) if (settingKept (i) && std::abs (typed.getParam (i) - s[(size_t) i]) > 1.0e-6f) typed.setParamFromUi (i, s[(size_t) i]);
    seen = settingsNow(); h.states[(size_t) to] = seen;
    lastAmt = typed.getParam (pLearnAmt); touched = false; stillTicks = 0; repaint();
}

//==============================================================================
//==============================================================================
// MOVES: what a node does by itself
int ChiselConsole::movesOf (int k)
{
    if (k >= kNodes)
    {
        const int m = movesOf (0);
        for (int n = 1; n < kNodes; ++n) if (movesOf (n) != m) return mMixed;
        return m;
    }
    const bool chase = typed.getParam (pTrk (k)) > 0.5f, loud = std::abs (typed.getParam (pD (k))) > 0.5f;
    return chase && loud ? mBoth : (chase ? mChase : (loud ? mLoudness : mFixed));
}
bool ChiselConsole::canMove (int k, int m)
{
    const int ty = juce::roundToInt (typed.getParam (pType (k)));
    return m == mFixed || (m == mLoudness && ty <= tHighShelf) || (m == mChase && (ty == tBell || ty == tNotch));
}
void ChiselConsole::setMoves (int k, int m)
{
    if (k >= kNodes) { for (int n = 0; n < kNodes; ++n) if (canMove (n, m)) setMoves (n, m); syncPage(); return; }
    const float loud = typed.getParam (pD (k));
    if (std::abs (loud) > 0.5f) keptLoudness[k] = loud;
    const float want = m != mLoudness ? 0.0f : (std::abs (loud) > 0.5f ? loud : (std::abs (keptLoudness[k]) > 0.5f ? keptLoudness[k] : -50.0f));     // -50: up to 6 dB less when its band is loud
    // a node made dynamic for the first time, its line never moved, finds the line from the sound (Auto)
    if (m == mLoudness && std::abs (loud) <= 0.5f && std::abs (keptLoudness[k]) <= 0.5f && std::abs (typed.getParam (pDT (k)) - typed.info (pDT (k)).def) < 0.05f) typed.setParamFromUi (pDAuto (k), 1.0f);
    if (want != loud) typed.setParamFromUi (pD (k), want);
    if ((typed.getParam (pTrk (k)) > 0.5f) != (m == mChase)) typed.setParamFromUi (pTrk (k), m == mChase ? 1.0f : 0.0f);
    syncPage(); repaint();
}

//==============================================================================
//==============================================================================
// THE OVERALL LEVEL EQ ("Loud EQ" until 1.31.0). Its parameters start at 0 dB, so turning it up on its own used to flatten the EQ when the sound got loud. Now this window makes the loud curve
// a copy of the quiet one when it is turned on, and moves the two together until a node is shaped on the LOUD curve. (Nothing here changes what a session or a
// preset holds until the person turns something.)
juce::RangedAudioParameter* ChiselConsole::pairOf (int k)
{
    return loudOn() && ! drawsLoud() && juce::isPositiveAndBelow (k, kNodes) && sameLoud (k) ? paramOf (pGaleG0 + k) : nullptr;
}
void ChiselConsole::setGain (int k, float db)
{
    const bool both = loudOn() && sameLoud (k);
    typed.setParamFromUi (pG (k), db); if (both) typed.setParamFromUi (pGaleG0 + k, db);
}
void ChiselConsole::fillLoud()
{
    // which nodes had no loud shape of their own when it was last turned off here ("mask;g0;..;g5"); without a note: all of them if every loud gain is 0
    int mask = 0; bool zero = true;
    for (int k = 0; k < kNodes; ++k) zero = zero && std::abs (typed.getParam (pGaleG0 + k)) < 0.05f;
    const auto t = juce::StringArray::fromTokens (typed.state->state.getProperty ("loudOff", "").toString(), ";", "");
    bool good = t.size() == kNodes + 1;
    for (int k = 0; good && k < kNodes; ++k) good = std::abs (t[k + 1].getFloatValue() - typed.getParam (pGaleG0 + k)) < 0.06f;
    if (good) mask = t[0].getIntValue(); else if (zero) mask = (1 << kNodes) - 1;
    for (int k = 0; k < kNodes; ++k) if ((mask & (1 << k)) != 0 && ! sameLoud (k)) typed.setParamFromUi (pGaleG0 + k, typed.getParam (pG (k)));
}
void ChiselConsole::setLoudOn (bool on)
{
    if (on == loudOn()) return;
    auto& st = typed.state->state;
    if (on)
    {
        fillLoud();
        typed.setParamFromUi (pGale, juce::jlimit (1.0f, 100.0f, (float) (double) st.getProperty ("loudAmount", 100.0)));
    }
    else
    {
        int mask = 0; juce::String t;
        for (int k = 0; k < kNodes; ++k) { if (sameLoud (k)) mask |= 1 << k; t << ";" << juce::String (typed.getParam (pGaleG0 + k), 2); }
        st.setProperty ("loudOff", juce::String (mask) + t, nullptr); st.setProperty ("loudAmount", typed.getParam (pGale), nullptr);
        typed.setParamFromUi (pGale, 0.0f);
    }
    repaint();
}
sk::con::Key* ChiselConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); markChoice (k, param); return k;
}

void ChiselConsole::galeAutoPress()
{
    if (! galeListening) { galeListening = true; galeHeard.clear(); galeTicks = 0; return; }
    galeFinish();
}
void ChiselConsole::galeFinish()
{
    galeListening = false;
    if (galeHeard.size() < 30) { galeAutoKey->text = "NOTHING HEARD. PLAY THE SOUND"; galeShow = 90; galeAutoKey->repaint(); return; }
    std::sort (galeHeard.begin(), galeHeard.end());
    auto pct = [this] (double p) { return galeHeard[(size_t) juce::jlimit (0, (int) galeHeard.size() - 1, (int) std::lround (p * (double) (galeHeard.size() - 1)))]; };
    float calm = juce::jlimit (-70.0f, -10.0f, std::round (pct (0.25) * 2.0f) * 0.5f);
    float gale = juce::jlimit (-50.0f, 0.0f, std::round (pct (0.92) * 2.0f) * 0.5f);
    if (gale < calm + 6.0f) { gale = juce::jmin (0.0f, calm + 6.0f); calm = juce::jmin (calm, gale - 6.0f); }
    typed.setParamFromUi (pCalmAt, calm); typed.setParamFromUi (pGaleAt, gale);
    galeAutoKey->text = "QUIET " + juce::String (calm, 1) + ", LOUD " + juce::String (gale, 1) + " dB"; galeShow = 150; galeAutoKey->repaint();
}

// LOUD EQ: the level that moves it, between the two marks
void ChiselConsole::drawLoudMeter (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto b = juce::Rectangle<float> (0.0f, 0.0f, 0.0f, 0.0f).getUnion (r.expanded (1.5f));
    auto X = [&] (double db) { return MarkHit::xAt (b, db); };
    const double qa = typed.getParam (pCalmAt), la = juce::jmax ((double) typed.getParam (pGaleAt), qa + 3.0), lv = haveView ? view.galeLevelDb : -120.0; const bool on = loudOn();
    const float y = r.getCentreY() - 5.0f, a = on ? 1.0f : 0.45f;
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRect (X (-60), y, X (0) - X (-60), 12.0f);
    g.setColour (kQuietCol.withAlpha (0.30f * a)); g.fillRect (X (-60), y, X (qa) - X (-60), 12.0f); g.setColour (kLoudCol.withAlpha (0.30f * a)); g.fillRect (X (la), y, X (0) - X (la), 12.0f);
    if (lv > -60.0) { g.setColour (kText.withAlpha (0.85f * a)); g.fillRect (X (-60), y + 3.0f, X (lv) - X (-60), 6.0f); }
    for (int i = 0; i < 2; ++i)
    {
        const auto c = (i == 0 ? kQuietCol : kLoudCol).withMultipliedAlpha (a); const double at = i == 0 ? qa : la; const float x = X (at);
        g.setColour (c); g.fillRoundedRectangle (x - 2.0f, y - 7.0f, 4.0f, 26.0f, 1.5f);
        g.setFont (mono (8.5f)); const bool left = i == 0 ? x > X (-60) + 110.0f : x > X (0) - 110.0f;
        g.drawText ((i == 0 ? "QUIET " : "LOUD ") + juce::String (juce::roundToInt (at)) + " DB", juce::Rectangle<float> (left ? x - 106.0f : x + 6.0f, y - 14.0f, 100.0f, 12.0f), left ? juce::Justification::centredRight : juce::Justification::centredLeft, false);
    }
    g.setFont (mono (8.5f)); g.setColour (kText.withAlpha (a));
    g.drawText (! on ? juce::String ("OFF") : lv > -99.0 ? "NOW " + juce::String (juce::roundToInt (lv)) + " DB, " + juce::String (juce::roundToInt (view.galeMorph * 100.0f)) + "% LOUD" : juce::String ("NOTHING PLAYING"), r.withTrimmedTop (r.getHeight() - 16.0f), juce::Justification::centred, false);
}

//==============================================================================
// MAKE ROOM
juce::String ChiselConsole::roomNames()
{
    const auto p = ChiselTraits::partnersOf (prop ("roomWith").toString());
    if (p.empty()) return {};
    juce::String n = juce::String (juce::CharPointer_UTF8 (p[0].name.c_str())).toUpperCase(); if (n.isEmpty()) n = "THAT TRACK";
    return p.size() > 1 ? n + " +" + juce::String ((int) p.size() - 1) : n;
}
void ChiselConsole::roomMenu()
{
    auto with = ChiselTraits::partnersOf (prop ("roomWith").toString()); const auto others = typed.engineForUi().roomClient()->others();
    juce::PopupMenu m; m.addSectionHeader ("Make room for (up to three)");
    std::vector<RoomClient::Partner> all;
    auto picked = [&] (uint64_t id) { for (const auto& w : with) if (w.id == id) return true; return false; };
    auto utf = [] (const std::string& s) { return juce::String (juce::CharPointer_UTF8 (s.c_str())); };
    for (const auto& w : with) { bool here = false; for (const auto& o : others) here = here || o.id == w.id; if (! here) { all.push_back (w); m.addItem ((int) all.size(), utf (w.name) + "  (not here now)", true, true); } }
    for (const auto& o : others) { all.push_back ({ o.id, o.name }); const bool on = picked (o.id); m.addItem ((int) all.size(), utf (o.name) + (o.playing ? "  (playing)" : ""), on || with.size() < (size_t) RoomClient::kPartners, on); }
    if (others.empty()) m.addItem (900, "No other track has Chisel on it yet: put one on the track to make room for.", false);
    if (! with.empty()) { m.addSeparator(); m.addItem (901, "Nobody"); }
    m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (roomKey), [this, all, with] (int r) mutable
    {
        if (r <= 0) return;
        if (r == 901) with.clear();
        else if (r <= (int) all.size())
        {
            const auto& a = all[(size_t) r - 1]; const auto it = std::find_if (with.begin(), with.end(), [&] (const auto& w) { return w.id == a.id; });
            if (it != with.end()) with.erase (it); else with.push_back (a);
        }
        setProp ("roomWith", ChiselTraits::partnerText (with)); typed.setParamFromUi (pCarveMode, with.empty() ? 0.0f : 2.0f); repaint();
    });
}
void ChiselConsole::nameEdit()
{
    nameBox = std::make_unique<juce::TextEditor>(); auto* b = nameBox.get(); b->setBounds (nameKey->getBounds()); addAndMakeVisible (*b);
    b->setFont (mono (10.0f)); b->setJustification (juce::Justification::centred); b->setInputRestrictions (40); b->setColour (juce::TextEditor::backgroundColourId, kScreen); b->setColour (juce::TextEditor::textColourId, kText);
    b->setText (prop ("roomName").toString(), false); b->setTextToShowWhenEmpty (typed.engineForUi().roomClient()->myName(), kTextDim); b->selectAll();
    const juce::Component::SafePointer<ChiselConsole> w (this);  // taken here: MSVC reads `this` in an init-capture of a nested lambda as the lambda itself
    auto done = [this, w] (bool keep) { if (keep && nameBox != nullptr) setProp ("roomName", ChiselTraits::clean (nameBox->getText())); juce::MessageManager::callAsync ([w] { if (w != nullptr) w->nameBox.reset(); }); };
    b->onReturnKey = [done] { done (true); }; b->onFocusLost = [done] { done (true); }; b->onEscapeKey = [done] { done (false); };
    b->grabKeyboardFocus();
}
void ChiselConsole::drawRoom (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int mode = juce::roundToInt (typed.getParam (pCarveMode)); const auto who = roomNames(); const auto mine = juce::Colour (0xff9fe0b4);
    const auto in = r.reduced (12.0f, 8.0f); float x = in.getX();
    auto key = [&] (const juce::String& t, juce::Colour c) { g.setColour (c); g.fillRect (x, in.getY() + 2.0f, 7.0f, 7.0f); g.setFont (mono (8.5f)); g.drawText (t, juce::Rectangle<float> (x + 11.0f, in.getY(), 130.0f, 11.0f), juce::Justification::centredLeft, true); x += 17.0f + g.getCurrentFont().getStringWidthFloat (t) + 10.0f; };
    key (who.isNotEmpty() ? who : juce::String ("THE OTHER"), kRoomCol); key ("THIS TRACK", mine); key ("GIVEN UP", juce::Colours::white);
    const auto p = in.withTrimmedTop (16.0f).withTrimmedBottom (11.0f); const float w = p.getWidth() / 8.0f;
    auto hOf = [&] (float db) { return p.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 72.0f) / 66.0f); };
    for (int i = 0; i < 8; ++i)
    {
        const float bx = p.getX() + w * (float) i, bw = w * 0.36f, a = haveView ? hOf (view.partner[(size_t) i]) : 0.0f, b = haveView ? hOf (view.own[(size_t) i]) : 0.0f, c = haveView ? view.carveCut[(size_t) i] : 0.0f;
        const auto f = Dsp::bandHz (i * 4 + 2);
        g.setColour (kTextDim.withAlpha (0.7f)); g.setFont (mono (7.5f)); g.drawText (f >= 1000.0 ? juce::String (f / 1000.0, 1) + "K" : juce::String (juce::roundToInt (f)), juce::Rectangle<float> (bx, p.getBottom() + 1.0f, bw * 2.0f + 4.0f, 10.0f), juce::Justification::centred, false);
        g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRect (bx, p.getY(), bw * 2.0f + 2.0f, p.getHeight());
        if (mode == 2) { g.setColour (kRoomCol.withAlpha (0.8f)); g.fillRect (bx, p.getBottom() - a, bw, a); }
        g.setColour (mine.withAlpha (0.75f)); g.fillRect (bx + bw + 2.0f, p.getBottom() - b, bw, b);
        if (c > 0.05f) { const float d = juce::jmin (b, p.getHeight() * c / 66.0f * 2.0f); g.setColour (juce::Colours::white); g.fillRect (bx + bw + 2.0f, p.getBottom() - b, bw, juce::jmax (2.0f, d)); }
    }
}

// EXTRAS: the speakers as they are now
void ChiselConsole::drawSpeakers (juce::Graphics& g, juce::Rectangle<float> r)
{
    static const char* const nm[kPairs] = { "L R", "C", "LFE", "LS RS", "LSR RSR" }; const int n = haveView && view.slots > 2 ? kPairs : 1;
    g.setFont (mono (9.5f)); g.setColour (kText); g.drawText (n > 1 ? "THE SPEAKERS NOW" : "STEREO: ONLY L R IS IN USE", r.reduced (14.0f, 8.0f).withHeight (13.0f), juce::Justification::centredLeft, false);
    const juce::Colour mint (0xff9fe0b4); g.setFont (mono (8.5f));
    g.setColour (mint); g.fillRect (r.getRight() - 306.0f, r.getY() + 11.0f, 7.0f, 7.0f); g.drawText ("LEVEL", juce::Rectangle<float> (r.getRight() - 295.0f, r.getY() + 8.0f, 60.0f, 13.0f), juce::Justification::centredLeft, false);
    g.setColour (kOnCol); g.fillRect (r.getRight() - 242.0f, r.getY() + 11.0f, 7.0f, 7.0f); g.drawText ("TAKEN OFF BY THE COMPRESSOR", juce::Rectangle<float> (r.getRight() - 231.0f, r.getY() + 8.0f, 220.0f, 13.0f), juce::Justification::centredLeft, false);
    const auto p = r.withTrimmedTop (32.0f).withTrimmedBottom (24.0f); const float w = r.getWidth() / (float) kPairs;
    for (int i = 0; i < kPairs; ++i)
    {
        const float a = i < n ? 1.0f : 0.3f, cx = r.getX() + w * ((float) i + 0.5f); const bool here = haveView && i < n;
        const float lv = here ? juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (view.pairLevel[(size_t) i], -80.0f) + 60.0f) / 60.0f) : 0.0f, gr = here ? view.pairGr[(size_t) i] : 0.0f;
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (cx - 24.0f, p.getY(), 24.0f, p.getHeight(), 3.0f); g.fillRoundedRectangle (cx + 6.0f, p.getY(), 13.0f, p.getHeight(), 3.0f);
        g.setColour (mint.withAlpha (0.8f)); g.fillRoundedRectangle (cx - 24.0f, p.getBottom() - p.getHeight() * lv, 24.0f, p.getHeight() * lv, 3.0f);
        g.setColour (kOnCol); g.fillRoundedRectangle (cx + 6.0f, p.getY(), 13.0f, p.getHeight() * juce::jlimit (0.0f, 1.0f, gr / 24.0f), 3.0f);
        g.setColour (kTextDim.withMultipliedAlpha (a)); g.setFont (mono (8.5f)); if (here) g.drawText (gr > 0.05f ? "-" + juce::String (gr, 1) : juce::String ("0.0"), juce::Rectangle<float> (cx + 23.0f, p.getY(), 40.0f, 12.0f), juce::Justification::centredLeft, false);
        g.setFont (mono (9.5f)); g.drawText (nm[i], juce::Rectangle<float> (cx - 50.0f, p.getBottom() + 5.0f, 100.0f, 14.0f), juce::Justification::centred, false);
    }
    if (dark) sk::slate::cracks (g, r);
}

//==============================================================================
void ChiselConsole::tick()
{
    // a host that stops calling the plugin while the transport is stopped leaves the last picture standing: Learn and the marks must not learn it over and over
    const auto specWas = view.specLearn; const float levelWas = view.inLevel;
    if (typed.copyView (view)) haveView = true;
    const bool fresh = haveView && (view.inLevel != levelWas || view.specLearn != specWas);
    auto say = [] (Key* k, const juce::String& t) { if (k != nullptr && k->text != t) { k->text = t; k->repaint(); } };
    syncPage();
    if (getPage() != lastPage)
    {
        lastPage = getPage(); if (const int t = tabOfPage (lastPage); t >= 0 && t != lastTab) { lastTab = t; setProp ("tab4", t); }
        nameBox.reset(); valueBox.reset(); later.stopTimer(); hover = -1; repaint();
    }
    readMemo(); applyStrength(); historyTick();
    if (flashTicks > 0) --flashTicks;
    if (galeListening)
    {
        ++galeTicks;
        if (fresh && view.galeLevelDb > -70.0f) galeHeard.push_back (view.galeLevelDb);
        say (galeAutoKey, "LISTENING " + juce::String ((float) galeTicks / 30.0f, 1) + " S. PRESS WHEN DONE");
        if (galeTicks >= 15 * 30) galeFinish();
    }
    else if (galeShow > 0 && --galeShow == 0) say (galeAutoKey, "SET THE MARKS FROM THE SOUND");
    if (learning && fresh) learner.feed (view.specLearn, view.inLevel, 1.0 / 30.0);
    if (const int pi = typed.getPresetIndex(); pi != lastPreset)                                // another preset: the note of a level EQ turned off belongs to the old one
    {
        if (lastPreset != -99) { typed.state->state.removeProperty ("loudOff", nullptr); typed.state->state.removeProperty ("loudAmount", nullptr); }
        valueBox.reset(); later.stopTimer();                                   // a box opened on the old preset's value closes
        lastPreset = pi;
    }
    for (int t = 0; t < kTabCount; ++t)
    {
        auto l = lampOf (t); auto& o = lamp[t];
        if (l.on != o.on || l.working != o.working || l.says != o.says) { o = l; if (tabKeys[t] != nullptr) tabKeys[t]->repaint(); }
        if (t != tLearn) say (tabSwitch[t], l.on ? "ON" : "OFF");
    }
    const int mode = juce::roundToInt (typed.getParam (pLearnMode));
    say (learnKeys[0], mode == 2 ? (learning && ! matching ? "KEEP IT" : "SET REFERENCE") : (learning ? "STOP" : "LISTEN"));
    say (learnKeys[1], mode == 2 && ! (learning && matching) ? "MATCH TO IT" : "APPLY");
    say (compSetKey, (bool) prop ("learnComp", true) ? "SET COMP: YES" : "SET COMP: NO");
    say (followKey, typed.getParam (pLearnFollow) > 0.5f ? "FOLLOW: YES" : "FOLLOW: NO");
    say (cutsKey, typed.getParam (pFixOn) > 0.5f ? "ON" : "OFF");
    say (roomKey, roomNames().isNotEmpty() ? roomNames() : juce::String ("PICK A TRACK"));
    if (nameKey != nullptr) { auto n = prop ("roomName").toString(); if (n.isEmpty()) n = typed.engineForUi().roomClient()->myName(); say (nameKey, n.isNotEmpty() ? n.toUpperCase() : juce::String ("TYPE A NAME")); }
    for (int n = 0; n < kNodes; ++n)
    {
        const int ty = juce::jlimit (0, 5, juce::roundToInt (typed.getParam (pType (n))));
        const bool moves = (ty == tBell || ty == tNotch) && typed.getParam (pTrk (n)) > 0.5f, dyn = ty <= tHighShelf && std::abs (typed.getParam (pD (n))) > 0.5f;
        say (nodeKeys[n], juce::String (n + 1) + "  " + juce::String (kTypeNames[ty]).toUpperCase() + (! nodeOn (n) ? " . OFF" : moves ? " . MOVES" : dyn ? " . DYN" : ""));
    }
    for (auto* k : levelKeys) say (k, loudOn() ? "OVERALL LEVEL EQ: ON" : "OVERALL LEVEL EQ: OFF");
    for (auto& row : slopeKeys)
        for (int i = 0; i < 2; ++i) say (row[i], juce::String (kCutNames[juce::jlimit (0, 2, juce::roundToInt (typed.getParam (i == 0 ? pHPSlope : pLPSlope)))]).toUpperCase() + "  v");
    say (hearsKey, typed.getParam (pKey) > 0.5f ? "LISTENS TO: SIDECHAIN" : "LISTENS TO: THIS TRACK");
    for (auto* k : lookKeys) say (k, typed.getParam (pLook) > 0.5f ? "LOOK-AHEAD: ON" : "LOOK-AHEAD: OFF");
    for (auto* k : orderKeys) say (k, typed.getParam (pOrder) > 0.5f ? "ORDER: COMP, THEN EQ" : "ORDER: EQ, THEN COMP");
    say (autoBandKey, typed.getParam (pAuto) > 0.5f ? "AUTO MAKE-UP: ON" : "AUTO MAKE-UP: OFF");
    selBand = juce::jlimit (0, bandsMode() == 2 ? 3 : 2, selBand);
    say (soloKey, "SOLO BAND " + juce::String (selBand + 1) + (juce::roundToInt (typed.getParam (pMbSolo)) == selBand + 1 ? ": ON" : ": OFF"));
    const float ceilDb = typed.getParam (pCeiling);
    say (ceilKey, ceilDb > -0.05f ? juce::String ("LIMITER: OFF") : "LIMITER: " + juce::String (ceilDb, ceilDb > -0.95f ? 1 : 0) + " DB");
    if (haveView)
        for (int k = 0; k < kNodes; ++k)
        {
            auto& tr = trail[(size_t) k];
            if (! view.trkOn[(size_t) k]) { tr.clear(); continue; }
            const juce::Point<float> p (view.nodeF[(size_t) k], view.nodeG[(size_t) k]);
            if (tr.empty() || tr.back() != p) tr.push_back (p);
            if ((int) tr.size() > kTrail) tr.erase (tr.begin());
        }
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        say (c.first, juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String());
    }
    for (auto& n : notes) if (n->isVisible()) n->refresh();
}

ChiselConsole::~ChiselConsole()
{
    later.stopTimer();
    if (touch != nullptr) removeMouseListener (touch.get());
    if (typed.getParam (pHear) > 0.5f) typed.setParamFromUi (pHear, 0.0f);      // closing the window never leaves one band playing alone
}

//==============================================================================
ChiselConsole::ChiselConsole (ChiselProcessor& p) : Console (p, "Chisel", "EQ . compressor . learn", kW, kH), typed (p)
{
    tabPages = { pgLearn, pgEq, pgDyn, pgRing, pgLoud, pgRoom, pgComp, pgBands, pgSpeakers };
    pageKey1.setVisible (false); pageKey2.setVisible (false);                       // one window: no MAIN and EXTRAS
    readMemo();
    // a key that is not part of any page (the header and the foot)
    auto fixed = [this] (const juce::String& text, juce::Rectangle<int> b, float font, std::function<bool()> on, std::function<void()> click, const juce::String& tip)
    {
        auto k = std::make_unique<Key> (text); auto* kp = k.get();
        kp->font = font; kp->isOn = std::move (on); kp->onClick = std::move (click); kp->setTooltip (tip); kp->setBounds (b);
        addAndMakeVisible (*kp); keys.push_back (std::move (k)); return kp;
    };
    fixed ("UNDO", { 512, 20, 44, 28 }, 9.0f, [] { return false; }, [this] { historyStep (-1); }, "Takes back your last change in this window.")->enabledIf = [this] { return canUndo(); };
    fixed ("REDO", { 558, 20, 50, 28 }, 9.0f, [] { return false; }, [this] { historyStep (1); }, "Puts the change back.")->enabledIf = [this] { return canRedo(); };
    buildMain (p); buildEqPages(); buildTabs(); buildComp();
    // the foot of every page: Output and the limiter
    footFaders (-1, -1);
    {
        auto f = std::make_unique<Fader> (p, pOutput, "OUTPUT"); f->foot = true; f->rnd = false; f->labelW = 56.0f; f->setBounds (32, 552, 560, 32);
        addAndMakeVisible (*f); faders.push_back (std::move (f));
    }
    ceilKey = fixed ("LIMITER: OFF", { 664, 554, 204, 28 }, 9.5f, [this] { return haveView && view.limiting; }, [this] { ceilMenu(); },
                     "A limiter at the output: off, or the most the sound may reach. The key lights while it turns something down.");
    ceilKey->lit = kOnCol;
    abKeys ({ 600, 554, 28, 28 }, { 632, 554, 28, 28 });

    box = std::make_unique<NodeBox> (*this); addChildComponent (*box);               // over everything else on the graph
    beginPage (0);
    // a new Chisel opens on Learn, a session on the tab it was left on (1.30 and before had six tabs: Auto cuts is on Learn now, Loud EQ on EQ)
    {
        static const int old[6] = { tLearn, tEq, tLearn, tEq, tRoom, tComp };
        const int t = typed.state->state.hasProperty ("tab4") ? (int) prop ("tab4", 0) : old[juce::jlimit (0, 5, (int) prop ("tab", 0))];
        lastTab = juce::jlimit (0, kTabCount - 1, t); goPage (pageOfTab (lastTab));
    }
    for (int t = 0; t < kTabCount; ++t) lamp[t] = lampOf (t);
    for (auto& k : keys) k->litInk = kDeep;                                          // lit keys in the light skin: dark words on the warm cap
    for (auto* k : { &prevKey, &nextKey, &randKey, &binKey, &skinKey, &bypassKey }) k->litInk = kDeep;
    touch = std::make_unique<Touch> (*this); addMouseListener (touch.get(), true);
    bandPage = pgEq; bandTop = 330.0f;                                         // the other tabs' plates hold only what is under the graph
    enable3D (ChiselAssets::getNamedResource, "Chisel");                       // the 3D look: a plate for every tab and page in Assets/
}

// the graph, the row of node keys under it and the strip of tabs: on every page but the expanded graph
void ChiselConsole::buildMain (ChiselProcessor& p)
{
    beginPage (kTabs);
    const auto G = graphRect();
    panel ({ 20, 64, 860, 300 });
    specScreen = screen (G, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawGraph (g, r); });
    specHit = std::make_unique<SpecHit> (*this, p); specHit->setBounds (G); addAndMakeVisible (*specHit); reg (*specHit);
    beginPage (pgBands);
    crossHit = std::make_unique<CrossHit> (*this); crossHit->setBounds (G.withTrimmedBottom (30)); addAndMakeVisible (*crossHit); reg (*crossHit);
    beginPage (kTabs);
    viewKey = key ("VIEW  v", { 718, 77, 70, 20 }, 8.5f, [] { return false; }, [this] { viewMenu(); }, "How fast, how deep and how tilted the sound is drawn behind the curve.");
    expandKey = key ("EXPAND", { 792, 77, 70, 20 }, 8.5f, [] { return false; }, [this] { backPage = getPage(); goPage (pgBig); }, "Make the graph fill the window, so the nodes are easier to drag.");
    speakKey = key ("SPEAKERS", { 40, 77, 90, 20 }, 8.5f, [] { return false; }, [this] { goPage (pgSpeakers); }, "A surround track: each pair of speakers, on or off, linked, its mode and its level.");
    for (auto* k : { viewKey, expandKey, speakKey }) keepFlat (*k);

    for (int n = 0; n < kNodes; ++n)
    {
        nodeKeys[n] = key (juce::String (n + 1), { 30 + n * 126, 334, 122, 24 }, 8.5f, [this, n] { return sel == n; }, [this, n] { selectNode (n); boxOpen = true; syncPage(); if (! eqPageOf (getPage()) && getPage() != pgLoud) openTab (tEq); },
                           "Choose this node: its box opens on the graph. Right-click it (here or on the graph) to hear its band alone, switch it off or change what it is.");
        nodeKeys[n]->onRightClick = [this, n] { selectNode (n); syncPage(); nodeMenu (n); };
    }
    nodeKeys[kNodes] = key ("ALL NODES", { 786, 334, 84, 24 }, 8.5f, [this] { return sel == kNodes; }, [this] { selectNode (kNodes); boxOpen = true; syncPage(); openTab (tEq); },
                            "The box moves the six nodes as one: on top of each node, or the same value on every node.");

    // the strip: four tabs, each with its switch
    panel ({ 20, 368, 860, 40 }, true);
    static const char* const nm[kTabCount] = { "LEARN", "EQ", "MAKE ROOM", "COMP" };
    static const char* const tip[kTabCount] = {
        "Learn: play a sound and Chisel sets an EQ, auto cuts and a compressor for it. All it adds shows on the graph, and Undo takes it back.",
        "The EQ: the chosen node, the low and the high cut, what the EQ works on and the overall level EQ.",
        "Make room: pick another track, and this one dips where that one is loud.",
        "The compressor, and its bands." };
    static const char* const swTip[kTabCount] = { "", "The EQ on or off: the nodes and the low and high cut.", "Make room on or off.", "The compressor on or off." };
    static const int tx[kTabCount] = { 28, 203, 427, 650 }, tw[kTabCount] = { 170, 178, 178, 178 };
    for (int t = 0; t < kTabCount; ++t)
    {
        auto k = std::make_unique<TabKey> (*this, t, nm[t]); auto* kp = k.get();
        kp->isOn = [this, t] { return tabOfPage (getPage()) == t; }; kp->onClick = [this, t] { openTab (t); }; kp->setTooltip (tip[t]); sk::help::setTipTitle (*kp, nm[t]);
        kp->setBounds (tx[t], 372, tw[t], 33); addAndMakeVisible (*kp); reg (*kp); keys.push_back (std::move (k)); tabKeys[t] = kp;
        if (t == 0) continue;
        tabSwitch[t] = key ("OFF", { tx[t] + tw[t] + 2, 372, 40, 33 }, 8.5f, [this, t] { return lamp[t].on; }, [this, t] { flipTab (t); }, swTip[t]);
        tabSwitch[t]->lit = kOnCol;
    }

    // the overall level EQ: which of its two curves the nodes draw
    beginPage (pgLoud);
    curveKey[0] = key ("QUIET", { 40, 80, 88, 22 }, 9.0f, [this] { return ! loudView; }, [this] { loudView = false; repaint(); }, "The nodes draw the QUIET curve (blue): your normal EQ. A node you have not shaped on the LOUD curve moves there too.");
    curveKey[1] = key ("LOUD", { 132, 80, 88, 22 }, 9.0f, [this] { return loudView; }, [this] { loudView = true; if (sel >= kNodes) selectNode (0); repaint(); }, "The nodes draw the LOUD curve (orange): the tone you want when the sound is loud. Double-click a node to put it back on the quiet curve.");
    curveKey[0]->lit = kQuietCol; curveKey[1]->lit = kLoudCol;
    keepFlat (*curveKey[0]); keepFlat (*curveKey[1]);

    // the compressor's bands: a key for each, and SOLO
    beginPage (pgBands);
    for (int b = 0; b < 4; ++b)
    {
        auto* k = key ("BAND " + juce::String (b + 1), { 30 + b * 160, 334, 156, 24 }, 9.0f, [this, b] { return selBand == b; }, [this, b] { selBand = b; repaint(); }, "Choose this band: its dials are below.");
        k->enabledIf = [this, b] { return b < (bandsMode() == 2 ? 4 : 3); };
    }
    soloKey = key ("SOLO BAND 1: OFF", { 672, 334, 198, 24 }, 9.0f, [this] { return juce::roundToInt (typed.getParam (pMbSolo)) == selBand + 1; },
                   [this] { typed.setParamFromUi (pMbSolo, juce::roundToInt (typed.getParam (pMbSolo)) == selBand + 1 ? 0.0f : (float) (selBand + 1)); },
                   "Plays the chosen band alone, to set it by ear. Press again to hear every band.");
    // the speakers of a surround track
    beginPage (pgSpeakers);
    key ("SPEAKERS", { 30, 334, 124, 24 }, 9.0f, [] { return true; }, [] {}, "Each pair of speakers, below.");
    key ("BACK TO THE EQ", { 158, 334, 124, 24 }, 9.0f, [] { return false; }, [this] { openTab (tEq); }, "Back to the graph.");

    // the graph alone, filling the window
    beginPage (pgBig);
    const auto B = bigRect();
    screen (B, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawGraph (g, r); });
    bigHit = std::make_unique<SpecHit> (*this, p); bigHit->setBounds (B); addAndMakeVisible (*bigHit); reg (*bigHit);
    keepFlat (*key ("VIEW  v", { B.getRight() - 154, B.getY() + 6, 70, 20 }, 8.5f, [] { return false; }, [this] { viewMenu(); }, "How fast, how deep and how tilted the sound is drawn behind the curve."));
    keepFlat (*key ("BACK", { B.getRight() - 78, B.getY() + 6, 70, 20 }, 8.5f, [] { return true; }, [this] { goPage (backPage); }, "Back to the main page."));

    // RND moves the chosen node's frequency, gain and Q, as the box has them
    for (int pg : { pgLearn, pgEq, pgDyn, pgRing, pgLoud })
    {
        beginPage (pg);
        glassHit ({})->param = [this] { return sel < kNodes ? pF (sel) : (int) pAllF; };
        glassHit ({})->param = [this] { return sel < kNodes ? gainOf (sel) : (int) pAllG; };
        glassHit ({})->param = [this] { return sel < kNodes ? pQ (sel) : (int) pAllQ; };
    }
}

// the EQ tab: three panels (a node that stays, one that moves when loud, one that follows a ring), each with the cuts on the right
void ChiselConsole::buildEqPages()
{
    const juce::Rectangle<float> box (20, 412, 860, 130);
    const int pages[3] = { pgEq, pgDyn, pgRing };
    for (int i = 0; i < 3; ++i)
    {
        beginPage (pages[i]); panel (box);
        panel ({ 604, 420, 2, 114 }, true);
        auto cut = [this] (int p, const char* t, int y, std::function<juce::String()> say = {}) { auto* f = fader (p, t, { 616, y, 196, 18 }, 68.0f); f->pillW = 50.0f; f->pillText = std::move (say); };
        cut (pHP, "LOW CUT", 416, [this] { const float f = typed.getParam (pHP); return f > 21.0f ? juce::String (juce::roundToInt (f)) + " Hz" : juce::String ("Off"); });
        cut (pHPRes, "RESONANCE", 435);
        cut (pLP, "HIGH CUT", 454, [this] { const float f = typed.getParam (pLP); return f < 19990.0f ? (f >= 10000.0f ? juce::String (f / 1000.0f, 1) + "k" : juce::String (juce::roundToInt (f))) : juce::String ("Off"); });
        cut (pLPRes, "RESONANCE", 473);
        for (int s = 0; s < 2; ++s)
        {
            const int prm = s == 0 ? pHPSlope : pLPSlope; const int y = s == 0 ? 415 : 453;
            slopeKeys[i][s] = key ("12 DB  v", { 815, y, 55, 20 }, 8.0f, [] { return false; }, {}, typed.paramHelp (prm) + " Click to choose.");
            auto* k = slopeKeys[i][s]; k->onClick = [this, prm, k] { slopeMenu (prm, k); };
        }
        label ("WHOLE EQ", { 616.0f, 494.0f, 64.0f, 18.0f });
        choiceKeys (pEqMode, { "STEREO", "MID", "SIDES" }, { 682, 492, 60, 22 }, 63, 0, 8.5f);
        levelKeys[i] = key ("OVERALL LEVEL EQ: OFF", { 616, 517, 254, 21 }, 8.5f, [this] { return loudOn(); },
                            [this] { if (! loudOn()) setLoudOn (true); loudView = true; if (sel >= kNodes) selectNode (0); goPage (pgLoud); },
                            "A second EQ curve for when the whole track is loud: the EQ slides from one to the other with the level.");
    }

    // a node that stays
    beginPage (pgEq);
    screen ({ 30, 420, 566, 114 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawEqText (g, r, false); });

    // a node that moves when its band is loud
    beginPage (pgDyn);
    label ("ITS BAND NOW", { 32.0f, 418.0f, 150.0f, 14.0f });
    note ({ 180, 418, 130, 14 }, 9.5f, [this] { return sel < kNodes && haveView && view.nodeLevel[(size_t) sel] > -100.0f ? juce::String (juce::roundToInt (view.nodeLevel[(size_t) sel])) + " DB" : juce::String ("--"); }, false, juce::Justification::topRight);
    screen ({ 30, 436, 280, 22 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawThreshold (g, r); });
    thrHit = std::make_unique<ThrHit> (*this); thrHit->setBounds (30, 432, 280, 30); addAndMakeVisible (*thrHit); reg (*thrHit);
    key ("AUTO", { 30, 466, 72, 24 }, 9.0f, [this] { return sel < kNodes && typed.getParam (pDAuto (sel)) > 0.5f; },
         [this] { if (sel < kNodes) flip (typed.info (pDAuto (sel)).id); else for (int k = 0; k < kNodes; ++k) flip (typed.info (pDAuto (k)).id); },
         "Auto threshold: the node finds its own line from the sound, and moves when its band is louder than usual.");
    note ({ 110, 472, 210, 14 }, 9.0f, [this]
    {
        if (sel >= kNodes) return juce::String ("THRESHOLD: EACH ITS OWN");
        if (typed.getParam (pDAuto (sel)) < 0.5f) return "THRESHOLD " + juce::String (juce::roundToInt (typed.getParam (pDT (sel)))) + " DB";
        const float t = haveView ? view.nodeThr[(size_t) sel] : 0.0f;
        return t < -0.05f ? "THRESHOLD, NOW " + juce::String (juce::roundToInt (t)) + " DB" : juce::String ("THRESHOLD: SET AS IT PLAYS");
    });
    note ({ 30, 502, 282, 34 }, 8.5f, [] { return juce::String ("Auto sets the line from the sound.\nDrag the line to set your own."); }, true, juce::Justification::centredTop);
    {
        auto* much = dial (pD (2), "How much", { 328, 418, 74, 98 });
        much->pick = [this] { return sel < kNodes ? pD (sel) : (int) pAllD; }; much->pickLabel = [] { return juce::String ("How much"); };
        much->valueText = [this] { return juce::String (typed.getParam (sel < kNodes ? pD (sel) : (int) pAllD) * 0.12f, 1) + " dB"; };
        auto eff = [this] (int own, int shared) { const float v = sel < kNodes ? typed.getParam (own) : 0.0f; return v > 0.5f ? v : typed.getParam (shared); };
        auto* atk = dial (pNAtk (2), "Attack", { 412, 418, 74, 98 });
        atk->pick = [this] { return sel < kNodes ? pNAtk (sel) : (int) pDynAtk; }; atk->pickLabel = [] { return juce::String ("Attack"); };
        atk->shownValue = [this, eff] { return eff (pNAtk (juce::jmin (sel, kNodes - 1)), pDynAtk); };
        atk->valueText = [this, eff] { return juce::String (juce::roundToInt (eff (pNAtk (juce::jmin (sel, kNodes - 1)), pDynAtk))) + " ms"; };
        auto* rel = dial (pNRel (2), "Release", { 496, 418, 74, 98 });
        rel->pick = [this] { return sel < kNodes ? pNRel (sel) : (int) pDynRel; }; rel->pickLabel = [] { return juce::String ("Release"); };
        rel->shownValue = [this, eff] { return eff (pNRel (juce::jmin (sel, kNodes - 1)), pDynRel); };
        rel->valueText = [this, eff] { return juce::String (juce::roundToInt (eff (pNRel (juce::jmin (sel, kNodes - 1)), pDynRel))) + " ms"; };
    }
    note ({ 318, 522, 262, 14 }, 8.5f, [this] { return sel < kNodes ? juce::String ("ATTACK, RELEASE: THIS NODE ONLY") : juce::String ("ATTACK, RELEASE: EVERY NODE"); }, false, juce::Justification::centredTop);

    // a node that follows a ring
    beginPage (pgRing);
    screen ({ 30, 420, 330, 114 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawEqText (g, r, true); });
    auto* far = dial (pTrkRange, "How far", { 394, 418, 80, 98 });
    far->valueText = [this] { return juce::String (juce::roundToInt (12.0 * (0.25 + 1.25 * typed.getParam (pTrkRange) * 0.01))) + " st"; };
    auto* fast = dial (pTrkSpeed, "How fast", { 492, 418, 80, 98 });
    fast->valueText = [this] { return juce::String (juce::roundToInt (800.0 * std::pow (0.05, typed.getParam (pTrkSpeed) * 0.01))) + " ms"; };
    label ("SAME FOR ALL NODES", { 394.0f, 522.0f, 178.0f, 12.0f }, false, juce::Justification::centred);
}

// Learn, the overall level EQ and Make room
void ChiselConsole::buildTabs()
{
    const juce::Rectangle<float> box (20, 412, 860, 130); const int Y = 420;
    // LEARN, with the auto cuts it places
    beginPage (pgLearn); panel (box);
    choiceKeys (pLearnMode, { "FIX THIS SOUND", "COPY A SOUND", "MATCH A REFERENCE" }, { 30, Y - 1, 150, 35 }, 0, 40, 9.0f);
    screen ({ 188, Y, 270, 72 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawLearn (g, r); });
    learnKeys[0] = key ("LISTEN", { 188, 497, 133, 39 }, 11.0f, [this] { return learning && ! matching; }, [this] { learnPress (0); }, "Press it and play the sound. While it listens, press it again to stop without changing anything. For Match a reference: it hears the sound you like; press again to keep it.");
    learnKeys[1] = key ("APPLY", { 325, 497, 133, 39 }, 11.0f, [this] { return learning && matching; }, [this] { learnPress (1); }, "Ends the listening and sets the EQ, the auto cuts and the compressor from what it heard. For Match a reference: press MATCH TO IT, play your own sound, then APPLY.");
    learnKeys[1]->enabledIf = [this] { const bool ref = typed.getParam (pLearnMode) > 1.5f; return ref ? (learning ? matching : haveRef) : (learning || heardKept); };
    panel ({ 468, 420, 2, 114 }, true);
    label ("WHAT IT ADDED", { 478.0f, 417.0f, 120.0f, 14.0f });
    dial (pLearnAmt, "Strength", { 476, 434, 76, 100 })->greyOn = [this] { return memo.empty(); };
    key ("UNDO LEARN", { 558, 436, 104, 28 }, 8.5f, [] { return false; }, [this] { learnUndo(); }, "Takes back what Learn set. Anything you moved yourself since then stays. It still works after the window or the session was closed.")->enabledIf = [this] { return ! memo.empty(); };
    compSetKey = key ("SET COMP: YES", { 558, 470, 104, 28 }, 8.5f, [this] { return (bool) prop ("learnComp", true); }, [this] { setProp ("learnComp", ! (bool) prop ("learnComp", true)); repaint(); }, "Yes: Learn also sets the compressor's threshold and ratio and turns it on. No: it leaves the compressor alone.");
    followKey = key ("FOLLOW: NO", { 558, 504, 104, 28 }, 8.5f, [this] { return typed.getParam (pLearnFollow) > 0.5f; }, [this] { flip (typed.info (pLearnFollow).id); }, typed.paramHelp (pLearnFollow));
    panel ({ 670, 420, 2, 114 }, true);
    label ("AUTO CUTS", { 682.0f, 417.0f, 70.0f, 18.0f });
    liveKey = key ("LIVE AGAIN", { 742, 416, 72, 20 }, 8.0f, [] { return false; }, [this] { typed.setParamFromUi (pFixMode, 0.0f); typed.setParamFromUi (pFixRec, 0.0f); }, "This session's auto cuts play back a recorded timeline. Press to let them follow the sound as it is now.");
    keepFlat (*liveKey);
    cutsKey = key ("ON", { 818, 416, 52, 20 }, 8.5f, [this] { return typed.getParam (pFixOn) > 0.5f; }, [this] { flip (typed.info (pFixOn).id); }, typed.paramHelp (pFixOn));
    cutsKey->lit = kOnCol;
    for (int h = 0; h < kHelpers; ++h)
    {
        const juce::Rectangle<int> b (682 + (h % 2) * 95, 439 + (h / 2) * 16, 93, 15);
        screen (b, [this, h] (juce::Graphics& g, juce::Rectangle<float> r) { drawSlot (g, r, h); });
        auto* hit = glassHit (b); hit->onDown = [this, h] (const juce::MouseEvent&) { selectCut (h); syncPage(); };
        hit->setTooltip ("Auto cut A" + juce::String (h + 1) + ": a cut Learn added for what comes and goes. Click it: its box opens on the graph, with REMOVE.");
    }
    fader (pFixFollow, "CUT DEPTH", { 682, 504, 188, 16 }, 66.0f)->pillW = 44.0f;
    key ("REMOVE ALL", { 682, 522, 188, 17 }, 8.0f, [] { return false; }, [this] { for (int h = 0; h < kHelpers; ++h) removeCut (h); cutBox = false; repaint(); }, "Takes every auto cut away. Learn can place new ones.")->enabledIf = [this] { return cutsUsed() > 0; };

    // THE OVERALL LEVEL EQ
    beginPage (pgLoud); panel (box);
    label ("HOW LOUD THE WHOLE TRACK IS. DRAG THE TWO MARKS.", { 32.0f, Y - 3.0f, 500.0f, 14.0f });
    const juce::Rectangle<int> M (30, 433, 520, 64);
    screen (M, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawLoudMeter (g, r); });
    markHit = std::make_unique<MarkHit> (*this); markHit->setBounds (M); addAndMakeVisible (*markHit); reg (*markHit);
    galeAutoKey = key ("SET THE MARKS FROM THE SOUND", { 30, 502, 256, 32 }, 8.5f, [this] { return galeListening; }, [this] { galeAutoPress(); }, "Press it, play the quiet and the loud parts for a few seconds, then press it again (or wait 15 s).");
    key ("START LOUD AGAIN FROM QUIET", { 294, 502, 256, 32 }, 8.5f, [] { return false; }, [this] { for (int k = 0; k < kNodes; ++k) typed.setParamFromUi (pGaleG0 + k, typed.getParam (pG (k))); repaint(); }, "Makes the loud curve the same as the quiet one, to start again.");
    dial (pGale, "Amount", { 560, 424, 80, 100 }); dial (pGust, "Glide", { 644, 424, 80, 100 });
    key ("DONE", { 736, 426, 134, 44 }, 10.0f, [] { return false; }, [this] { goPage (eqPage()); }, "Back to the EQ. The overall level EQ stays on.");
    key ("SWITCH IT OFF", { 736, 486, 134, 44 }, 10.0f, [] { return false; }, [this] { setLoudOn (false); goPage (eqPage()); }, "Switches the overall level EQ off. Its loud curve is kept for when you switch it on again.");

    // MAKE ROOM
    beginPage (pgRoom); panel (box);
    label ("MAKE ROOM FOR", { 32, Y - 1, 200, 12 });
    roomKey = key ("PICK A TRACK", { 30, Y + 14, 270, 30 }, 10.0f, [this] { return roomNames().isNotEmpty(); }, [this] { roomMenu(); }, "The track this one makes room for. The list holds every other track with Chisel on it; there is nothing to set on that track. Up to three.");
    note ({ 32, Y + 49, 268, 34 }, 8.5f, [this]
    {
        const int m = juce::roundToInt (typed.getParam (pCarveMode)); const auto ch = juce::String::charToString ((juce::juce_wchar) ('A' + juce::jlimit (0, 7, juce::roundToInt (typed.getParam (pCarveSlot)))));
        if (m == 1) return "This session uses the old Carve letters: it sends on " + ch + ". That still works; a track picked above replaces it.";
        if (m == 2 && roomNames().isEmpty()) return "This session uses the old Carve letters: it listens on " + ch + ". That still works; a track picked above replaces it.";
        return juce::String ("Every other track with Chisel on it is in this list. There is nothing to set there.");
    }, true);
    label ("THIS TRACK", { 32, Y + 95, 80, 12 });
    nameKey = key ("", { 112, Y + 87, 188, 26 }, 9.0f, [] { return false; }, [this] { nameEdit(); }, "What this track is called in the other Chisels' lists. It comes from your DAW when the DAW gives it; click to type another name.");
    screen ({ 310, Y, 430, 114 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRoom (g, r); });
    dial (pCarveDepth, "How much", { 748, Y + 2, 76, 96 });
    note ({ 826, Y + 14, 50, 60 }, 8.5f, [this]
    {
        int b = 0; float d = 0.0f; if (haveView) for (int i = 0; i < 8; ++i) if (view.carveCut[(size_t) i] > d) { d = view.carveCut[(size_t) i]; b = i; }
        const double f = Dsp::bandHz (b * 4 + 2); return d < 0.2f ? juce::String ("Now\n0.0 dB") : "Now\n" + juce::String (d, 1) + " dB\nat " + (f >= 1000.0 ? juce::String (f / 1000.0, 1) + "k" : juce::String (juce::roundToInt (f)));
    });
}

// the compressor (one band, or its bands) and the speakers of a surround track
void ChiselConsole::buildComp()
{
    const juce::Rectangle<float> box (20, 412, 860, 130); const int Y = 420;
    // what both compressor pages have on the right
    auto right = [this] (int i)
    {
        panel ({ 694, 420, 2, 114 }, true);
        label ("BANDS", { 704.0f, 416.0f, 44.0f, 20.0f });
        choiceKeys (pMbMode, { "1", "3", "4" }, { 750, 415, 38, 22 }, 41, 0, 9.0f);
        lookKeys[i] = key ("LOOK-AHEAD: OFF", { 704, 444, 166, 25 }, 8.5f, [this] { return typed.getParam (pLook) > 0.5f; }, [this] { flip (typed.info (pLook).id); }, typed.paramHelp (pLook));
        orderKeys[i] = key ("ORDER: EQ, THEN COMP", { 704, 473, 166, 25 }, 8.5f, [] { return false; }, [this] { flip (typed.info (pOrder).id); }, typed.paramHelp (pOrder) + " Click to change.");
    };
    auto fine = [this] (int p, const char* t, int y) { fader (p, t, { 536, y, 150, 18 }, 68.0f)->pillW = 48.0f; };

    // one band
    beginPage (pgComp); panel (box);
    compScreen = screen ({ 30, Y, 118, 114 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawComp (g, r); });
    {
        const int ps[5] = { pCompThresh, pRatio, pAttack, pRelease, pMakeup }; static const char* const n[5] = { "Threshold", "Ratio", "Attack", "Release", "Make-up" };
        for (int i = 0; i < 5; ++i) dial (ps[i], n[i], { 152 + i * 74, 420, 74, 98 });
    }
    toggleKey (pAuto, "AUTO", { 454, 519, 62, 20 }, 8.5f);
    panel ({ 526, 420, 2, 114 }, true);
    label ("FINE TUNING", { 536.0f, 417.0f, 140.0f, 14.0f });
    fine (pKnee, "KNEE", 436); fine (pCharacter, "CHARACTER", 462); fine (pScHP, "SIDE HP", 488); fine (pCompMix, "MIX", 514);
    right (0);
    hearsKey = key ("LISTENS TO: THIS TRACK", { 704, 502, 166, 25 }, 8.0f, [this] { return typed.getParam (pKey) > 0.5f || typed.getParam (pListen) > 0.5f; }, [this] { detectorMenu(); },
         "What the compressor and the dynamic nodes listen to: this track, or the sidechain input (route another track to it in your DAW).");

    // 3 or 4 bands: the chosen one
    beginPage (pgBands); panel (box);
    note ({ 30, 424, 104, 16 }, 10.0f, [this] { return "BAND " + juce::String (selBand + 1); });
    note ({ 30, 444, 104, 50 }, 9.0f, [this]
    {
        const int nb = bandsMode() == 2 ? 4 : 3;
        const double lo = selBand == 0 ? 20.0 : typed.getParam (pMbX0 + selBand - 1), hi = selBand >= nb - 1 ? 20000.0 : typed.getParam (pMbX0 + selBand);
        return hz (lo) + " TO\n" + hz (hi);
    }, true);
    {
        static const char* const n[5] = { "Threshold", "Ratio", "Attack", "Release", "Gain" };
        for (int i = 0; i < 5; ++i)
        {
            auto* d = dial (pMbB (0, i), n[i], { 134 + i * 76, 420, 74, 98 });
            d->pick = [this, i] { return pMbB (selBand, i); }; const juce::String nm (n[i]); d->pickLabel = [nm] { return nm; };
        }
    }
    panel ({ 526, 420, 2, 114 }, true);
    label ("ALL BANDS", { 536.0f, 417.0f, 140.0f, 14.0f });
    fine (pKnee, "KNEE", 436); fine (pCharacter, "CHARACTER", 462); fine (pCompMix, "MIX", 488); fine (pMakeup, "MAKE-UP", 514);
    right (1);
    autoBandKey = key ("AUTO MAKE-UP: ON", { 704, 502, 166, 25 }, 8.5f, [this] { return typed.getParam (pAuto) > 0.5f; }, [this] { flip (typed.info (pAuto).id); }, typed.paramHelp (pAuto));

    // the speakers of a surround track
    beginPage (pgSpeakers); panel (box);
    static const char* const nm[kPairs] = { "L R", "C", "LFE", "LS RS", "LSR RSR" };
    for (int i = 0; i < kPairs; ++i)
    {
        const int x = 32 + i * 170;
        label (nm[i], { (float) x, 415.0f, 150.0f, 12.0f }, false, juce::Justification::centred);
        toggleKey (pChOn0 + i, "ON", { x, 430, 72, 27 }, 9.0f); toggleKey (pChLink0 + i, "LINK", { x, 464, 72, 27 }, 9.0f); cycleKey (pChMode0 + i, { x, 498, 72, 27 });
        dial (pChTrim0 + i, "Trim", { x + 78, 428, 76, 100 });
    }
}
