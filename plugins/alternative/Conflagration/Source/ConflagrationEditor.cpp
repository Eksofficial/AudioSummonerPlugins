#include "ConflagrationEditor.h"
#include <algorithm>
#include <cmath>

using namespace cfl;

namespace
{
    constexpr float kCardW = 190.0f, kHead = 46.0f, kRow = 24.0f, kKnobRow = 66.0f, kJackR = 7.0f;

    const juce::Colour kBg (0xff120d0f), kRaised (0xff1a1316), kGlow (0xff2b1915), kLine (0xff4a3832), kFg (0xffe8dfcd), kMuted (0xffa8977c),
                       kAccent (0xffd9622e), kGold (0xffc9a46a), kSpark (0xfff7e3c0), kAmber (0xffe3a15a);

    juce::Font font (float size, bool bold = false) { return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)); }

    const char* tagline (const std::string& t)
    {
        static const std::map<std::string, const char*> m =
        {
            { "input", "the track" }, { "out", "the world" }, { "return", "one sample late" }, { "filter", "closes the throat" }, { "drive", "heat" },
            { "tide", "slow movement" }, { "hound", "follows the sound" }, { "bones", "dice and chaos" }, { "relics", "your hands" },
            { "candle", "the pulse that burns down" }, { "morse", "sends a word" }, { "beads", "a rosary rhythm" }, { "vigil", "ducks on a key" },
            { "offering", "a mix and a tithe" }, { "static", "noise and crackle" }, { "stair", "climbs forever" }, { "echo", "repeats, a tape if you wish" },
            { "reverb", "a dark room" }, { "pitch", "moves the pitch" }
        };
        auto it = m.find (t); return it == m.end() ? "" : it->second;
    }
}

//==============================================================================
ConflagrationEditor::ConflagrationEditor (ConflagrationProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), graph (p.engineForUi().graph())
{
    setWantsKeyboardFocus (true);
    setTitle ("Conflagration patch");
    setDescription ("A canvas of modules joined by fuses. The buttons at the top add modules, load patches and list or remove fuses, for use without a mouse.");
    setResizable (true, true);
    setResizeLimits (640, 420, 2400, 1500);
    setSize (1100, 700);

    for (auto* b : { &addButton, &patchButton, &fuseButton, &slotButton, &fitButton })
    {
        addAndMakeVisible (*b);
        b->setColour (juce::TextButton::buttonColourId, kRaised);
        b->setColour (juce::TextButton::textColourOffId, kFg);
    }
    addButton.setTooltip ("Add a module to the middle of the canvas");
    patchButton.setTooltip ("Starter patches, clear, copy and paste the patch as text");
    fuseButton.setTooltip ("List the fuses (choose one to remove it) or connect two jacks from menus");
    slotButton.setTooltip ("Give the dial you touched last to one of the 16 host automation Slots");
    fitButton.setTooltip ("Fit the whole patch in the window");
    addButton.onClick = [this] { addMenu(); };
    patchButton.onClick = [this] { patchMenu(); };
    fuseButton.onClick = [this] { fuseMenu(); };
    slotButton.onClick = [this] { slotMenu(); };
    fitButton.onClick = [this] { fit(); };

    refreshInfo();
    fit();
    startTimerHz (30);
}

ConflagrationEditor::~ConflagrationEditor() { stopTimer(); }

void ConflagrationEditor::resized()
{
    auto r = getLocalBounds().removeFromTop (40).reduced (8, 6);
    for (auto* b : { &addButton, &patchButton, &fuseButton, &slotButton, &fitButton })
        b->setBounds (r.removeFromLeft (b == &patchButton ? 96 : 76));
}

void ConflagrationEditor::timerCallback()
{
    graph.collect();
    refreshInfo();
    repaint();
}

void ConflagrationEditor::refreshInfo()
{
    const int v = graph.patchVersion();
    if (v == infoVersion && ! infos.empty()) return;
    infoVersion = v;
    infos.clear();
    for (int id : graph.ids())
    {
        if (auto* m = graph.get (id)) infos[id] = { m->type(), m->title(), m->params() };
    }
    z.erase (std::remove_if (z.begin(), z.end(), [this] (int id) { return infos.find (id) == infos.end(); }), z.end());
    for (auto& kv : infos) if (std::find (z.begin(), z.end(), kv.first) == z.end()) z.push_back (kv.first);
    if (selected >= 0 && infos.find (selected) == infos.end()) selected = -1;
    if (lastM >= 0 && infos.find (lastM) == infos.end()) lastM = lastK = -1;
}

//==============================================================================
// geometry
float ConflagrationEditor::cardHeight (int id) const
{
    auto* in = info (id); if (in == nullptr) return 100.0f;
    const int rows = std::max ((int) graph.insOf (id).size(), (int) graph.outsOf (id).size());
    const int np = (int) in->params.size(), knobRows = (np + 3) / 4;
    return kHead + (float) rows * kRow + 6.0f + (float) knobRows * kKnobRow + (in->type == "morse" ? 24.0f : 0.0f) + 4.0f;
}

juce::Rectangle<float> ConflagrationEditor::cardRect (int id) const
{
    float x, y; graph.getPos (id, x, y);
    return { x, y, kCardW, cardHeight (id) };
}

juce::Point<float> ConflagrationEditor::jackPos (int id, int port, bool isOut) const
{
    const auto r = cardRect (id);
    return { isOut ? r.getRight() : r.getX(), r.getY() + kHead + (float) port * kRow + kRow * 0.5f };
}

juce::Point<float> ConflagrationEditor::knobPos (int id, int k) const
{
    const auto r = cardRect (id);
    const int rows = std::max ((int) graph.insOf (id).size(), (int) graph.outsOf (id).size());
    const float top = r.getY() + kHead + (float) rows * kRow + 6.0f;
    return { r.getX() + kCardW / 8.0f + (float) (k % 4) * kCardW / 4.0f, top + (float) (k / 4) * kKnobRow + 24.0f };
}

juce::Path ConflagrationEditor::fusePath (juce::Point<float> a, juce::Point<float> b) const
{
    const float dx = std::abs (b.x - a.x), sag = 36.0f + std::min (dx, 400.0f) * 0.12f, k = std::max (50.0f, dx * 0.35f);
    juce::Path p; p.startNewSubPath (a); p.cubicTo (a.x + k, a.y + sag, b.x - k, b.y + sag, b.x, b.y);
    return p;
}

ConflagrationEditor::JackHit ConflagrationEditor::hitJack (juce::Point<float> w) const
{
    for (auto it = z.rbegin(); it != z.rend(); ++it)
    {
        const int id = *it;
        for (int i = 0; i < (int) graph.insOf (id).size(); ++i)  if (jackPos (id, i, false).getDistanceFrom (w) < kJackR + 4.0f) return { id, i, false };
        for (int o = 0; o < (int) graph.outsOf (id).size(); ++o) if (jackPos (id, o, true).getDistanceFrom (w) < kJackR + 4.0f) return { id, o, true };
    }
    return {};
}

bool ConflagrationEditor::hitKnob (juce::Point<float> w, int& m, int& k) const
{
    for (auto it = z.rbegin(); it != z.rend(); ++it)
    {
        auto* in = info (*it); if (in == nullptr) continue;
        for (int i = 0; i < (int) in->params.size(); ++i)
            if (knobPos (*it, i).getDistanceFrom (w) < 17.0f) { m = *it; k = i; return true; }
    }
    return false;
}

int ConflagrationEditor::hitCard (juce::Point<float> w, bool& inHeader) const
{
    for (auto it = z.rbegin(); it != z.rend(); ++it)
    {
        const auto r = cardRect (*it);
        if (r.contains (w)) { inHeader = w.y < r.getY() + kHead; return *it; }
    }
    return -1;
}

int ConflagrationEditor::hitFuse (juce::Point<float> w) const
{
    int best = -1; float bd = 8.0f / view.s;
    const auto& fs = graph.allFuses();
    for (int i = 0; i < (int) fs.size(); ++i)
    {
        const auto& f = fs[(size_t) i];
        const auto a = jackPos (f.fm, f.fp, true), b = jackPos (f.tm, f.tp, false);
        const float dx = std::abs (b.x - a.x), sag = 36.0f + std::min (dx, 400.0f) * 0.12f, k = std::max (50.0f, dx * 0.35f);
        for (int s = 0; s <= 32; ++s)
        {
            const float t = (float) s / 32.0f, u = 1.0f - t;
            const juce::Point<float> p { u * u * u * a.x + 3 * u * u * t * (a.x + k) + 3 * u * t * t * (b.x - k) + t * t * t * b.x,
                                         u * u * u * a.y + 3 * u * u * t * (a.y + sag) + 3 * u * t * t * (b.y + sag) + t * t * t * b.y };
            const float d = p.getDistanceFrom (w);
            if (d < bd) { bd = d; best = i; }
        }
    }
    return best;
}

//==============================================================================
// drawing
juce::Colour ConflagrationEditor::sigColour (Sig t)
{
    switch (t) { case Sig::Audio: return juce::Colour (0xffc0503f); case Sig::Control: return kGold; case Sig::Gate: return kAmber; default: return kSpark; }
}

void ConflagrationEditor::drawJack (juce::Graphics& g, juce::Point<float> c, Sig t, bool used, int state) const
{
    const auto col = sigColour (t);
    const float a = state == 2 ? 0.3f : 1.0f;
    if (state == 1) { g.setColour (juce::Colour (0xfff08a52).withAlpha (0.35f)); g.fillEllipse (c.x - kJackR - 4.0f, c.y - kJackR - 4.0f, (kJackR + 4.0f) * 2.0f, (kJackR + 4.0f) * 2.0f); }
    g.setColour (kBg); 
    juce::Path shape;
    switch (t)
    {
        case Sig::Control: shape.addRectangle (-kJackR * 0.8f, -kJackR * 0.8f, kJackR * 1.6f, kJackR * 1.6f); shape.applyTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::pi / 4.0f)); break;
        case Sig::Gate:    shape.addRectangle (-kJackR * 0.85f, -kJackR * 0.85f, kJackR * 1.7f, kJackR * 1.7f); break;
        default:           shape.addEllipse (-kJackR, -kJackR, kJackR * 2.0f, kJackR * 2.0f); break;
    }
    shape.applyTransform (juce::AffineTransform::translation (c.x, c.y));
    g.setColour (used ? col.withAlpha (a) : kBg);
    g.fillPath (shape);
    g.setColour (col.withAlpha (a));
    g.strokePath (shape, juce::PathStrokeType (2.0f));
    if (t == Sig::Clock) { g.setColour (used ? kBg : col.withAlpha (a)); g.fillEllipse (c.x - 2.5f, c.y - 2.5f, 5.0f, 5.0f); }
}

void ConflagrationEditor::drawCard (juce::Graphics& g, int id)
{
    auto* in = info (id); auto* m = graph.get (id);
    if (in == nullptr || m == nullptr) return;
    const auto r = cardRect (id);
    g.setColour (juce::Colour (0x88000000)); g.fillRoundedRectangle (r.translated (0.0f, 5.0f), 6.0f);
    g.setGradientFill (juce::ColourGradient (kRaised, r.getX(), r.getY(), juce::Colour (0xff150e10), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (id == selected ? kGold : kLine); g.drawRoundedRectangle (r, 6.0f, id == selected ? 2.0f : 1.0f);
    g.setColour (kGold); g.fillRect (r.getX() + 6.0f, r.getY(), r.getWidth() - 12.0f, 2.0f);

    g.setColour (kSpark); g.setFont (font (13.0f, true));
    g.drawText (juce::String (in->title).toUpperCase(), (int) r.getX() + 12, (int) r.getY() + 7, (int) r.getWidth() - 36, 18, juce::Justification::left);
    g.setColour (kMuted); g.setFont (font (11.0f));
    g.drawText (tagline (in->type), (int) r.getX() + 12, (int) r.getY() + 25, (int) r.getWidth() - 24, 14, juce::Justification::left);
    if (graph.isLive (id)) { g.setColour (kAccent); g.fillEllipse (r.getRight() - 20.0f, r.getY() + 11.0f, 7.0f, 7.0f); }   // an ember: this module is doing work

    const auto& ins = graph.insOf (id); const auto& outs = graph.outsOf (id);
    const auto& fs = graph.allFuses();
    for (int i = 0; i < (int) ins.size(); ++i)
    {
        const auto c = jackPos (id, i, false);
        bool used = false; for (const auto& f : fs) if (f.tm == id && f.tp == i) used = true;
        int state = 0;
        if (drag == Drag::fuse && fuseFrom.isOut) state = compatible (fuseType, ins[(size_t) i].type) && fuseFrom.m != id ? 1 : 2;
        else if (drag == Drag::fuse) state = 2;
        drawJack (g, c, ins[(size_t) i].type, used, state);
        g.setColour (kMuted); g.setFont (font (11.0f));
        g.drawText (ins[(size_t) i].name, (int) c.x + 12, (int) c.y - 8, 80, 16, juce::Justification::left);
    }
    for (int o = 0; o < (int) outs.size(); ++o)
    {
        const auto c = jackPos (id, o, true);
        bool used = false; for (const auto& f : fs) if (f.fm == id && f.fp == o) used = true;
        int state = 0;
        if (drag == Drag::fuse && ! fuseFrom.isOut) state = compatible (outs[(size_t) o].type, fuseType) && fuseFrom.m != id ? 1 : 2;
        else if (drag == Drag::fuse) state = 2;
        drawJack (g, c, outs[(size_t) o].type, used, state);
        g.setColour (kMuted); g.setFont (font (11.0f));
        g.drawText (outs[(size_t) o].name, (int) c.x - 92, (int) c.y - 8, 80, 16, juce::Justification::right);
    }
    for (int k = 0; k < (int) in->params.size(); ++k)
    {
        const auto c = knobPos (id, k);
        const float v = m->param (k);
        g.setColour (juce::Colour (0xff2a1f1d)); g.fillEllipse (c.x - 15.0f, c.y - 15.0f, 30.0f, 30.0f);
        juce::Path track, val; const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
        track.addCentredArc (c.x, c.y, 15.0f, 15.0f, 0.0f, a0, a1, true);
        val.addCentredArc (c.x, c.y, 15.0f, 15.0f, 0.0f, a0, a0 + (a1 - a0) * v, true);
        g.setColour (kLine); g.strokePath (track, juce::PathStrokeType (2.5f));
        g.setColour (id == lastM && k == lastK ? kAmber : kAccent); g.strokePath (val, juce::PathStrokeType (2.5f));
        const float ang = a0 + (a1 - a0) * v - juce::MathConstants<float>::halfPi;
        g.setColour (kSpark); g.drawLine (c.x, c.y, c.x + std::cos (ang) * 11.0f, c.y + std::sin (ang) * 11.0f, 2.0f);
        g.setColour (kMuted); g.setFont (font (10.0f));
        g.drawText (in->params[(size_t) k].name, (int) (c.x - 24.0f), (int) (c.y + 17.0f), 48, 12, juce::Justification::centred);
        g.setColour (kFg);
        g.drawText (juce::String (juce::roundToInt (v * 100.0f)) + "%", (int) (c.x - 24.0f), (int) (c.y + 28.0f), 48, 12, juce::Justification::centred);
    }
    if (in->type == "morse")
    {
        g.setColour (kGold); g.setFont (font (11.0f));
        g.drawText ("\"" + juce::String (m->getText()) + "\"  (double-click to edit)", (int) r.getX() + 10, (int) (r.getBottom() - 26.0f), (int) r.getWidth() - 20, 16, juce::Justification::left, true);
    }
}

void ConflagrationEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);
    g.setGradientFill (juce::ColourGradient (kGlow, (float) getWidth() * 0.5f, 0.0f, kBg, (float) getWidth() * 0.5f, (float) getHeight() * 0.8f, true));
    g.fillRect (getLocalBounds());
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;

    g.saveState();
    g.addTransform (juce::AffineTransform::scale (view.s).translated (view.x, view.y));

    // fuses
    const auto& fs = graph.allFuses();
    for (const auto& f : fs)
    {
        const auto a = jackPos (f.fm, f.fp, true), b = jackPos (f.tm, f.tp, false);
        const auto path = fusePath (a, b);
        const Sig t = graph.outsOf (f.fm)[(size_t) f.fp].type;
        const bool on = graph.isLive (f.fm);
        g.setColour (sigColour (t).withAlpha (on ? 1.0f : 0.35f));
        if (t == Sig::Audio) g.strokePath (path, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        else
        {
            const float control[2] = { 8.0f, 5.0f }, gate[2] = { 1.0f, 6.0f }, clock[4] = { 10.0f, 4.0f, 2.0f, 4.0f };
            juce::Path dashed;
            juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createDashedStroke (dashed, path, t == Sig::Control ? control : t == Sig::Gate ? gate : clock, t == Sig::Clock ? 4 : 2);
            g.fillPath (dashed);
        }
        if (on)                                                               // sparks run along the fuse that carries a signal
        {
            const float dx = std::abs (b.x - a.x), sag = 36.0f + std::min (dx, 400.0f) * 0.12f, k = std::max (50.0f, dx * 0.35f);
            for (int s = 0; s < 3; ++s)
            {
                const float tt = (float) std::fmod (now * 0.3 + s / 3.0, 1.0), u = 1.0f - tt;
                const juce::Point<float> p { u * u * u * a.x + 3 * u * u * tt * (a.x + k) + 3 * u * tt * tt * (b.x - k) + tt * tt * tt * b.x,
                                             u * u * u * a.y + 3 * u * u * tt * (a.y + sag) + 3 * u * tt * tt * (b.y + sag) + tt * tt * tt * b.y };
                g.setColour (kSpark.withAlpha (0.35f + 0.65f * std::sin (tt * juce::MathConstants<float>::pi)));
                g.fillEllipse (p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f);
            }
        }
    }

    for (int id : z) drawCard (g, id);

    if (drag == Drag::fuse)
    {
        const auto w = toWorld (mouseNow);
        const auto from = jackPos (fuseFrom.m, fuseFrom.port, fuseFrom.isOut);
        g.setColour (sigColour (fuseType).withAlpha (0.9f));
        g.strokePath (fuseFrom.isOut ? fusePath (from, w) : fusePath (w, from), juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.restoreState();

    if (juce::Time::getMillisecondCounterHiRes() < toastUntil)
    {
        g.setColour (kAmber); g.setFont (font (13.0f));
        g.drawText (toast, 12, getHeight() - 28, getWidth() - 24, 20, juce::Justification::left);
    }
    else if (graph.moduleCount() == 0)
    {
        g.setColour (kMuted); g.setFont (font (14.0f));
        g.drawText ("An empty patch. Choose ADD for a module, or PATCHES for a starter.", getLocalBounds(), juce::Justification::centred);
    }
    g.setColour (kMuted); g.setFont (font (11.0f));
    g.drawText ("Drag from a jack to a jack to burn a fuse. Right-click a fuse to remove it. Scroll to zoom.", 440, 10, getWidth() - 450, 20, juce::Justification::right);
}

//==============================================================================
// the mouse
void ConflagrationEditor::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    if (e.y < 40) return;
    mouseNow = e.position; dragScreen0 = e.position; didDrag = false;
    const auto w = toWorld (e.position);
    const auto jh = hitJack (w);
    if (jh.m >= 0 && ! e.mods.isPopupMenu())
    {
        // picking up the end of an input fuse moves it
        fuseFrom = jh; auto& list = jh.isOut ? graph.outsOf (jh.m) : graph.insOf (jh.m);
        fuseType = list[(size_t) jh.port].type;
        if (! jh.isOut)
        {
            for (const auto& f : graph.allFuses())
                if (f.tm == jh.m && f.tp == jh.port) { fuseFrom = { f.fm, f.fp, true }; fuseType = graph.outsOf (f.fm)[(size_t) f.fp].type; graph.disconnect (jh.m, jh.port); break; }
        }
        drag = Drag::fuse; return;
    }
    int km, kk;
    if (hitKnob (w, km, kk) && ! e.mods.isPopupMenu())
    {
        drag = Drag::knob; dragM = km; dragK = kk; dragVal0 = graph.get (km)->param (kk); lastM = km; lastK = kk; return;
    }
    bool header = false;
    const int cid = hitCard (w, header);
    if (cid >= 0)
    {
        selected = cid;
        z.erase (std::remove (z.begin(), z.end(), cid), z.end()); z.push_back (cid);
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu m; m.addItem (1, "Remove this module"); if (info (cid)->type == "morse") m.addItem (2, "Edit the text...");
            juce::Component::SafePointer<ConflagrationEditor> self (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (juce::Rectangle<int> (e.getScreenX(), e.getScreenY(), 1, 1)),
                             [self, cid] (int r) { if (self == nullptr) return; if (r == 1) { self->graph.remove (cid); self->say ("Module removed."); } else if (r == 2) self->editText (cid); });
            return;
        }
        if (header) { drag = Drag::card; dragM = cid; float x, y; graph.getPos (cid, x, y); cardAt0 = { x, y }; dragWorld0 = w; }
        return;
    }
    const int fi = hitFuse (w);
    if (fi >= 0 && e.mods.isPopupMenu()) { const auto f = graph.allFuses()[(size_t) fi]; graph.disconnect (f.tm, f.tp); say ("Fuse removed."); return; }
    selected = -1;
    drag = Drag::pan; viewAt0 = { view.x, view.y };
}

void ConflagrationEditor::mouseDrag (const juce::MouseEvent& e)
{
    mouseNow = e.position;
    if (e.getDistanceFromDragStart() > 2) didDrag = true;
    switch (drag)
    {
        case Drag::pan:  view.x = viewAt0.x + (e.position.x - dragScreen0.x); view.y = viewAt0.y + (e.position.y - dragScreen0.y); break;
        case Drag::card: { const auto w = toWorld (e.position); graph.setPos (dragM, cardAt0.x + w.x - dragWorld0.x, cardAt0.y + w.y - dragWorld0.y); break; }
        case Drag::knob: if (auto* m = graph.get (dragM)) m->setParam (dragK, dragVal0 + (dragScreen0.y - e.position.y) / 150.0f); break;
        default: break;
    }
    repaint();
}

void ConflagrationEditor::mouseUp (const juce::MouseEvent& e)
{
    if (drag == Drag::fuse)
    {
        const auto w = toWorld (e.position);
        const auto jh = hitJack (w);
        const auto from = fuseFrom;
        drag = Drag::none;
        if (jh.m >= 0 && jh.isOut != from.isOut) tryConnect (from, jh);
        else if (jh.m >= 0) say ("Drop on a jack of the opposite kind: outputs go to inputs.");
        else if (didDrag && e.y > 40) dropMenu (e.position, from);
    }
    drag = Drag::none;
    repaint();
}

void ConflagrationEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto w = toWorld (e.position);
    int km, kk;
    if (hitKnob (w, km, kk))
    {
        // back to the module's default
        auto* in = info (km); if (in != nullptr) graph.get (km)->setParam (kk, in->params[(size_t) kk].def);
        return;
    }
    bool header = false;
    const int cid = hitCard (w, header);
    if (cid >= 0) { if (info (cid)->type == "morse") editText (cid); return; }
    const int fi = hitFuse (w);
    if (fi >= 0) { const auto f = graph.allFuses()[(size_t) fi]; graph.disconnect (f.tm, f.tp); say ("Fuse removed."); }
}

void ConflagrationEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& d)
{
    const float s2 = juce::jlimit (0.4f, 2.0f, view.s * std::exp (d.deltaY * 1.2f));
    view.x = e.position.x - (e.position.x - view.x) * (s2 / view.s);
    view.y = e.position.y - (e.position.y - view.y) * (s2 / view.s);
    view.s = s2;
    repaint();
}

bool ConflagrationEditor::keyPressed (const juce::KeyPress& k)
{
    if ((k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) && selected >= 0) { graph.remove (selected); selected = -1; say ("Module removed."); return true; }
    return false;
}

//==============================================================================
// actions
juce::String ConflagrationEditor::portName (int id, int port, bool isOut) const
{
    auto* in = info (id); if (in == nullptr) return {};
    const auto& list = isOut ? graph.outsOf (id) : graph.insOf (id);
    if (port < 0 || port >= (int) list.size()) return {};
    return juce::String (in->title) + " . " + list[(size_t) port].name;
}

void ConflagrationEditor::tryConnect (const JackHit& a, const JackHit& b)
{
    const JackHit& out = a.isOut ? a : b; const JackHit& inp = a.isOut ? b : a;
    const auto r = graph.connect (out.m, out.port, inp.m, inp.port);
    if (! r.ok) { say (juce::String (r.why).substring (0, 1).toUpperCase() + juce::String (r.why).substring (1) + ". Try the highlighted jacks."); return; }
    const auto ft = graph.outsOf (out.m)[(size_t) out.port].type, tt = graph.insOf (inp.m)[(size_t) inp.port].type;
    if (ft == Sig::Audio && tt == Sig::Control) say ("Audio into a control jack goes through a follower.");
}

int ConflagrationEditor::addModuleAt (const std::string& type, juce::Point<float> world)
{
    auto m = makeModule (type);
    if (! m) return -1;
    const int id = graph.add (std::move (m));
    if (id < 0) { say ("The patch is full: 32 modules at most."); return -1; }
    graph.setPos (id, world.x, world.y);
    selected = id;
    return id;
}

void ConflagrationEditor::dropMenu (juce::Point<float> screen, const JackHit& from)
{
    // modules that have a jack that fits what was dragged
    struct Item { std::string type; int port; };
    std::vector<Item> items; juce::PopupMenu m; m.addSectionHeader ("Add and connect");
    const Sig t = fuseType;
    for (const auto& type : moduleTypes())
    {
        auto tmp = makeModule (type); if (! tmp) continue;
        const auto list = from.isOut ? tmp->ins() : tmp->outs();
        for (int p = 0; p < (int) list.size(); ++p)
            if (from.isOut ? compatible (t, list[(size_t) p].type) : compatible (list[(size_t) p].type, t))
            { items.push_back ({ type, p }); m.addItem ((int) items.size(), juce::String (tmp->title()) + " . " + list[(size_t) p].name); break; }
    }
    if (items.empty()) { say ("Nothing fits there."); return; }
    const auto world = toWorld (screen);
    juce::Component::SafePointer<ConflagrationEditor> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (juce::Rectangle<int> ((int) (getScreenX() + screen.x), (int) (getScreenY() + screen.y), 1, 1)),
                     [self, items, from, world] (int r)
                     {
                         if (self == nullptr || r <= 0 || r > (int) items.size()) return;
                         const auto& it = items[(size_t) r - 1];
                         const int id = self->addModuleAt (it.type, world);
                         if (id < 0) return;
                         self->tryConnect (from, { id, it.port, ! from.isOut });
                     });
}

void ConflagrationEditor::addMenu()
{
    juce::PopupMenu m; const auto types = moduleTypes();
    for (size_t i = 0; i < types.size(); ++i) { auto t = makeModule (types[i]); if (t) m.addItem ((int) i + 1, juce::String (t->title()) + "   " + tagline (types[i])); }
    const auto centre = toWorld ({ (float) getWidth() * 0.5f - kCardW * 0.5f * view.s, (float) getHeight() * 0.45f });
    juce::Component::SafePointer<ConflagrationEditor> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addButton), [self, types, centre] (int r)
    {
        if (self == nullptr || r <= 0) return;
        self->addModuleAt (types[(size_t) r - 1], { centre.x + (float) (self->graph.moduleCount() % 5) * 14.0f, centre.y + (float) (self->graph.moduleCount() % 5) * 14.0f });
    });
}

void ConflagrationEditor::patchMenu()
{
    juce::PopupMenu m; m.addSectionHeader ("Starter patches");
    for (size_t i = 0; i < starters().size(); ++i) m.addItem ((int) i + 1, juce::String (starters()[i].name) + "   " + starters()[i].about);
    m.addSeparator();
    m.addItem (100, "Clear the patch");
    m.addItem (101, "Copy the patch as text");
    m.addItem (102, "Paste a patch from text");
    juce::Component::SafePointer<ConflagrationEditor> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&patchButton), [self] (int r)
    {
        if (self == nullptr || r <= 0) return;
        auto& g = self->graph;
        if (r <= (int) starters().size()) { loadStarter (g, r - 1); self->refreshInfo(); self->fit(); self->say (juce::String ("Loaded: ") + starters()[(size_t) r - 1].name); }
        else if (r == 100) { g.removeAll(); self->say ("Patch cleared."); }
        else if (r == 101) { juce::SystemClipboard::copyTextToClipboard (g.saveText()); self->say ("The patch is on the clipboard."); }
        else if (r == 102)
        {
            const auto text = juce::SystemClipboard::getTextFromClipboard().toStdString();
            if (g.loadText (text, makeModule)) { self->refreshInfo(); self->fit(); self->say ("Patch pasted."); }
            else self->say ("The clipboard does not hold a Conflagration patch.");
        }
    });
}

void ConflagrationEditor::fuseMenu()
{
    juce::PopupMenu m;
    const auto fs = graph.allFuses();
    m.addSectionHeader (fs.empty() ? "No fuses yet" : "Choose a fuse to remove it");
    for (size_t i = 0; i < fs.size(); ++i)
        m.addItem ((int) i + 1, portName (fs[i].fm, fs[i].fp, true) + "  ->  " + portName (fs[i].tm, fs[i].tp, false));
    m.addSeparator(); m.addItem (1000, "Connect two jacks...");
    juce::Component::SafePointer<ConflagrationEditor> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&fuseButton), [self, fs] (int r)
    {
        if (self == nullptr || r <= 0) return;
        if (r <= (int) fs.size()) { self->graph.disconnect (fs[(size_t) r - 1].tm, fs[(size_t) r - 1].tp); self->say ("Fuse removed."); return; }
        // step one: an output
        std::vector<JackHit> outs; juce::PopupMenu a; a.addSectionHeader ("From which output?");
        for (int id : self->graph.ids()) for (int o = 0; o < (int) self->graph.outsOf (id).size(); ++o) { outs.push_back ({ id, o, true }); a.addItem ((int) outs.size(), self->portName (id, o, true)); }
        a.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&self->fuseButton), [self, outs] (int ro)
        {
            if (self == nullptr || ro <= 0 || ro > (int) outs.size()) return;
            const auto from = outs[(size_t) ro - 1]; const Sig t = self->graph.outsOf (from.m)[(size_t) from.port].type;
            std::vector<JackHit> ins; juce::PopupMenu b; b.addSectionHeader ("To which input?");
            for (int id : self->graph.ids()) for (int i = 0; i < (int) self->graph.insOf (id).size(); ++i)
                if (id != from.m && compatible (t, self->graph.insOf (id)[(size_t) i].type)) { ins.push_back ({ id, i, false }); b.addItem ((int) ins.size(), self->portName (id, i, false)); }
            b.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&self->fuseButton), [self, from, ins] (int ri)
            {
                if (self == nullptr || ri <= 0 || ri > (int) ins.size()) return;
                self->tryConnect (from, ins[(size_t) ri - 1]);
            });
        });
    });
}

void ConflagrationEditor::slotMenu()
{
    juce::PopupMenu m;
    if (lastM < 0) m.addSectionHeader ("Turn a dial first, then choose a Slot");
    else m.addSectionHeader ("Give " + juce::String (info (lastM)->title) + " . " + info (lastM)->params[(size_t) lastK].name + " to:");
    for (int s = 0; s < kSlots; ++s)
    {
        juce::String label = "Slot " + juce::String (s + 1);
        if (graph.slotModule (s) >= 0 && info (graph.slotModule (s)) != nullptr)
            label += "   (now " + juce::String (info (graph.slotModule (s))->title) + " . " + info (graph.slotModule (s))->params[(size_t) graph.slotParam (s)].name + ")";
        m.addItem (s + 1, label, lastM >= 0);
    }
    m.addSeparator(); m.addItem (100, "Clear every Slot");
    juce::Component::SafePointer<ConflagrationEditor> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&slotButton), [self] (int r)
    {
        if (self == nullptr || r <= 0) return;
        if (r == 100) { for (int s = 0; s < kSlots; ++s) self->graph.assignSlot (s, -1, -1); self->say ("Slots cleared."); return; }
        self->graph.assignSlot (r - 1, self->lastM, self->lastK);
        self->say ("Slot " + juce::String (r) + " now moves that dial. Automate it in your host.");
    });
}

void ConflagrationEditor::editText (int id)
{
    auto* m = graph.get (id); if (m == nullptr) return;
    auto* w = new juce::AlertWindow ("Morse", "Type the word or words to send. Letters and numbers are sent; a space is a word gap.", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("text", juce::String (m->getText()));
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    struct Done : juce::ModalComponentManager::Callback
    {
        std::function<void (int)> f;
        void modalStateFinished (int r) override { if (f) f (r); }
    };
    juce::Component::SafePointer<ConflagrationEditor> self (this);
    auto* cb = new Done();
    cb->f = [self, w, id] (int r)
    {
        if (self == nullptr || r != 1) return;
        if (auto* mod = self->graph.get (id)) mod->setText (w->getTextEditorContents ("text").toStdString());
    };
    w->enterModalState (true, cb, true);
}

void ConflagrationEditor::fit()
{
    refreshInfo();
    if (infos.empty()) { view = ViewT(); return; }
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (auto& kv : infos) { const auto r = cardRect (kv.first); x0 = std::min (x0, r.getX()); y0 = std::min (y0, r.getY()); x1 = std::max (x1, r.getRight()); y1 = std::max (y1, r.getBottom()); }
    const float availW = (float) getWidth() - 60.0f, availH = (float) getHeight() - 110.0f;
    const float s = juce::jlimit (0.4f, 1.2f, std::min (availW / std::max (1.0f, x1 - x0), availH / std::max (1.0f, y1 - y0)));
    view.s = s;
    view.x = ((float) getWidth() - (x1 - x0) * s) * 0.5f - x0 * s;
    view.y = 48.0f + (availH - (y1 - y0) * s) * 0.5f - y0 * s + 20.0f;
    repaint();
}

//==============================================================================
juce::AudioProcessorEditor* ConflagrationTraits::createEditor (sk::SkProcessorBase& p)
{
    return new ConflagrationEditor (static_cast<ConflagrationProcessor&> (p));
}
