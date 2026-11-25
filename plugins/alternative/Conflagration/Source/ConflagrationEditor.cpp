#include "ConflagrationEditor.h"
#include <algorithm>
#include <cmath>

using namespace cfl;
using sk::rite::pal;
using sk::rite::cinzel;
using sk::rite::mono;
using sk::rite::kPi;

namespace
{
    constexpr float kCardW = 190.0f, kHead = 44.0f, kRow = 24.0f, kKnobRow = 70.0f, kJackR = 6.5f, kDialR = 15.0f;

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

    // the family palette, with Conflagration's fire
    void conflagrationPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;
        P.panel = juce::Colour (0xff1c1214);
        P.line = juce::Colour (0xff3d2a28);
        P.ink = juce::Colour (0xffeee3d4);
        P.dim = juce::Colour (0xffa8977c);
        P.accent = juce::Colour (0xffe0642b);
        P.accent2 = juce::Colour (0xffffe2b8);
        P.glow = juce::Colour (0xffff9a55);
    }

    // the mark beside the title: a fuse with a spark
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path p; p.startNewSubPath (r.getX(), r.getBottom()); p.cubicTo (r.getX() + r.getWidth() * 0.2f, r.getY() + r.getHeight() * 0.4f, r.getRight() - r.getWidth() * 0.5f, r.getBottom(), r.getRight() - 2.0f, r.getY() + 5.0f);
        g.strokePath (p, juce::PathStrokeType (1.6f));
        const auto s = juce::Point<float> (r.getRight() - 2.0f, r.getY() + 5.0f);
        for (int i = 0; i < 4; ++i) { const float a = kPi * 0.5f * (float) i; g.drawLine (s.x + std::cos (a) * 2.0f, s.y + std::sin (a) * 2.0f, s.x + std::cos (a) * 5.0f, s.y + std::sin (a) * 5.0f, 1.2f); }
    }

    const char* const kAbout =
        "Conflagration is a patch rack. Modules are cards; fuses join them. Burn a fuse by dragging from a jack to a jack. The sound goes along the fuses that glow; a module with no road to an Out does nothing and its fuses are dark.\n\n"
        "Four kinds of fuse: audio (flame red, a solid line, a round jack), control (gold, dashed, a diamond), gate (violet, dotted, a square) and clock (pale, dot and dash, a ringed jack). Audio can feed a control jack (it is followed), a gate can feed a control jack and a clock can feed a gate jack. A loop needs a Return in it.\n\n"
        "Drop a fuse on empty space to add a module that fits. Right-click or double-click a fuse to remove it; right-click a card to remove it. Drag a card by its head; drag a dial to turn it (double-click resets it); double-click a Morse card to type its word. Drag empty space to pan and scroll to zoom.\n\n"
        "PATCHES holds six starters, and copies and pastes a patch as text. FUSES lists the fuses (choose one to remove it) and connects two jacks from menus, for use without a mouse. SLOTS gives the dial you touched last to one of the 16 host Slots, which your host can automate (also from Puppeteer).";
}

//==============================================================================
PatchCanvas::PatchCanvas (cfl::Graph& g) : graph (g)
{
    setWantsKeyboardFocus (true);
    setTitle ("Conflagration patch");
    setDescription ("A canvas of modules joined by fuses. The buttons under it add modules, load patches and list or remove fuses, for use without a mouse.");
    refreshInfo();
    startTimerHz (30);
}

PatchCanvas::~PatchCanvas() { stopTimer(); }

void PatchCanvas::timerCallback()
{
    graph.collect();
    refreshInfo();
    repaint();
}

void PatchCanvas::refreshInfo()
{
    const int v = graph.patchVersion();
    if (v == infoVersion && ! infos.empty()) return;
    infoVersion = v;
    infos.clear();
    for (int id : graph.ids())
        if (auto* m = graph.get (id)) infos[id] = { m->type(), m->title(), m->params() };
    z.erase (std::remove_if (z.begin(), z.end(), [this] (int id) { return infos.find (id) == infos.end(); }), z.end());
    for (auto& kv : infos) if (std::find (z.begin(), z.end(), kv.first) == z.end()) z.push_back (kv.first);
    if (selected >= 0 && infos.find (selected) == infos.end()) selected = -1;
    if (lastM >= 0 && infos.find (lastM) == infos.end()) lastM = lastK = -1;
}

juce::String PatchCanvas::statusText() const
{
    if (juce::Time::getMillisecondCounterHiRes() < toastUntil) return toast;
    if (graph.moduleCount() == 0) return "An empty patch: choose ADD for a module, or PATCHES for a starter";
    return "Drag from a jack to a jack to burn a fuse   .   right-click a fuse to remove it   .   scroll to zoom";
}

//==============================================================================
// geometry
float PatchCanvas::cardHeight (int id) const
{
    auto* in = info (id); if (in == nullptr) return 100.0f;
    const int rows = std::max ((int) graph.insOf (id).size(), (int) graph.outsOf (id).size());
    const int np = (int) in->params.size(), knobRows = (np + 3) / 4;
    return kHead + (float) rows * kRow + 6.0f + (float) knobRows * kKnobRow + (in->type == "morse" ? 24.0f : 0.0f) + 4.0f;
}

juce::Rectangle<float> PatchCanvas::cardRect (int id) const
{
    float x, y; graph.getPos (id, x, y);
    return { x, y, kCardW, cardHeight (id) };
}

juce::Point<float> PatchCanvas::jackPos (int id, int port, bool isOut) const
{
    const auto r = cardRect (id);
    return { isOut ? r.getRight() : r.getX(), r.getY() + kHead + (float) port * kRow + kRow * 0.5f };
}

juce::Point<float> PatchCanvas::knobPos (int id, int k) const
{
    const auto r = cardRect (id);
    const int rows = std::max ((int) graph.insOf (id).size(), (int) graph.outsOf (id).size());
    const float top = r.getY() + kHead + (float) rows * kRow + 6.0f;
    return { r.getX() + kCardW / 8.0f + (float) (k % 4) * kCardW / 4.0f, top + (float) (k / 4) * kKnobRow + 27.0f };
}

// a fuse leaves an output to the right and enters an input from the left; one that has to turn back loops wide so it stays in sight
void PatchCanvas::bezier (juce::Point<float> a, juce::Point<float> b, juce::Point<float>& c1, juce::Point<float>& c2)
{
    const float dx = b.x - a.x;
    if (dx < 30.0f)
    {
        const float k = 90.0f + std::abs (dx) * 0.3f, sag = 60.0f + std::abs (dx) * 0.08f;
        c1 = { a.x + k, a.y + sag }; c2 = { b.x - k, b.y + sag };
    }
    else
    {
        // short spans bow gently (the handles never cross, so no kink); long ones sag more
        const float k = dx * 0.42f, sag = dx < 140.0f ? dx * 0.16f : 22.0f + std::min (dx, 400.0f) * 0.1f;
        c1 = { a.x + k, a.y + sag }; c2 = { b.x - k, b.y + sag };
    }
}

juce::Point<float> PatchCanvas::bezierAt (juce::Point<float> a, juce::Point<float> c1, juce::Point<float> c2, juce::Point<float> b, float t)
{
    const float u = 1.0f - t;
    return { u * u * u * a.x + 3 * u * u * t * c1.x + 3 * u * t * t * c2.x + t * t * t * b.x,
             u * u * u * a.y + 3 * u * u * t * c1.y + 3 * u * t * t * c2.y + t * t * t * b.y };
}

juce::Path PatchCanvas::fusePath (juce::Point<float> a, juce::Point<float> b) const
{
    juce::Point<float> c1, c2; bezier (a, b, c1, c2);
    juce::Path p; p.startNewSubPath (a); p.cubicTo (c1, c2, b);
    return p;
}

PatchCanvas::JackHit PatchCanvas::hitJack (juce::Point<float> w) const
{
    for (auto it = z.rbegin(); it != z.rend(); ++it)
    {
        const int id = *it;
        for (int i = 0; i < (int) graph.insOf (id).size(); ++i)  if (jackPos (id, i, false).getDistanceFrom (w) < kJackR + 5.0f) return { id, i, false };
        for (int o = 0; o < (int) graph.outsOf (id).size(); ++o) if (jackPos (id, o, true).getDistanceFrom (w) < kJackR + 5.0f) return { id, o, true };
    }
    return {};
}

bool PatchCanvas::hitKnob (juce::Point<float> w, int& m, int& k) const
{
    for (auto it = z.rbegin(); it != z.rend(); ++it)
    {
        auto* in = info (*it); if (in == nullptr) continue;
        for (int i = 0; i < (int) in->params.size(); ++i)
            if (knobPos (*it, i).getDistanceFrom (w) < kDialR + 4.0f) { m = *it; k = i; return true; }
    }
    return false;
}

int PatchCanvas::hitCard (juce::Point<float> w, bool& inHeader) const
{
    for (auto it = z.rbegin(); it != z.rend(); ++it)
    {
        const auto r = cardRect (*it);
        if (r.contains (w)) { inHeader = w.y < r.getY() + kHead; return *it; }
    }
    return -1;
}

int PatchCanvas::hitFuse (juce::Point<float> w) const
{
    int best = -1; float bd = 9.0f / view.s;
    const auto& fs = graph.allFuses();
    for (int i = 0; i < (int) fs.size(); ++i)
    {
        const auto& f = fs[(size_t) i];
        const auto a = jackPos (f.fm, f.fp, true), b = jackPos (f.tm, f.tp, false);
        juce::Point<float> c1, c2; bezier (a, b, c1, c2);
        for (int s = 0; s <= 40; ++s)
        {
            const float d = bezierAt (a, c1, c2, b, (float) s / 40.0f).getDistanceFrom (w);
            if (d < bd) { bd = d; best = i; }
        }
    }
    return best;
}

//==============================================================================
// drawing
juce::Colour PatchCanvas::sigColour (Sig t)
{
    switch (t)
    {
        case Sig::Audio:   return juce::Colour (0xffff5a3c);   // flame
        case Sig::Control: return juce::Colour (0xffe8b84e);   // gold
        case Sig::Gate:    return juce::Colour (0xffa98bff);   // arcane violet
        default:           return juce::Colour (0xffbfeaff);   // starlight
    }
}

void PatchCanvas::drawJack (juce::Graphics& g, juce::Point<float> c, Sig t, bool used, int state, bool hot) const
{
    const auto& P = pal();
    const auto col = sigColour (t);
    const float a = state == 2 ? 0.3f : 1.0f;
    if (used || state == 1 || hot) sk::rite::glow (g, c, kJackR * (state == 1 ? 3.2f : 2.6f), state == 1 ? P.glow : col, state == 1 ? 0.8f : (hot ? 0.7f : 0.45f));
    juce::Path shape;
    switch (t)
    {
        case Sig::Control: shape.addRectangle (-kJackR * 0.78f, -kJackR * 0.78f, kJackR * 1.56f, kJackR * 1.56f); shape.applyTransform (juce::AffineTransform::rotation (kPi / 4.0f)); break;
        case Sig::Gate:    shape.addRectangle (-kJackR * 0.85f, -kJackR * 0.85f, kJackR * 1.7f, kJackR * 1.7f); break;
        default:           shape.addEllipse (-kJackR, -kJackR, kJackR * 2.0f, kJackR * 2.0f); break;
    }
    shape.applyTransform (juce::AffineTransform::translation (c.x, c.y));
    g.setColour (used ? col.withAlpha (a) : P.bg);
    g.fillPath (shape);
    g.setColour (col.withAlpha (a));
    g.strokePath (shape, juce::PathStrokeType (1.8f));
    if (t == Sig::Clock) { g.setColour (used ? P.bg : col.withAlpha (a)); g.fillEllipse (c.x - 2.2f, c.y - 2.2f, 4.4f, 4.4f); }
}

// A fuse is a thread of light: a soft glow, a bright core, comets of light running along it and embers lifting off it.
void PatchCanvas::drawCord (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b, Sig t, bool live, bool hot, double now, int seed) const
{
    const auto& P = pal();
    juce::Point<float> c1, c2; bezier (a, b, c1, c2);
    juce::Path path; path.startNewSubPath (a); path.cubicTo (c1, c2, b);
    const auto col = sigColour (t);
    const float boost = hot ? 1.6f : 1.0f, on = live ? 1.0f : 0.32f;

    // the glow (two soft widths), then the core
    g.setColour (col.withAlpha (0.07f * on * boost)); g.strokePath (path, juce::PathStrokeType (13.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col.withAlpha (0.14f * on * boost)); g.strokePath (path, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const auto core = col.interpolatedWith (P.accent2, live ? 0.4f : 0.0f).withAlpha (live ? 0.95f : 0.5f);
    g.setColour (core);
    if (t == Sig::Audio) g.strokePath (path, juce::PathStrokeType (2.3f * (hot ? 1.3f : 1.0f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    else
    {
        const float control[2] = { 7.0f, 4.5f }, gate[2] = { 1.0f, 5.5f }, clock[4] = { 9.0f, 4.0f, 1.5f, 4.0f };
        juce::Path dashed;
        juce::PathStrokeType stroke (2.1f * (hot ? 1.3f : 1.0f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        stroke.createDashedStroke (dashed, path, t == Sig::Control ? control : t == Sig::Gate ? gate : clock, t == Sig::Clock ? 4 : 2);
        g.fillPath (dashed);
    }
    if (! live) return;

    // comets: a head with a fading tail, running from the output to the input
    const float len = a.getDistanceFrom (b) + 80.0f;
    const int comets = len > 260.0f ? 4 : 3;
    for (int i = 0; i < comets; ++i)
    {
        const float speed = 0.22f + 0.04f * (float) (seed % 3);
        const float head = (float) std::fmod (now * speed + (double) i / (double) comets + 0.17 * (double) seed, 1.0);
        for (int k = 0; k < 9; ++k)
        {
            const float tt = head - 0.012f * (float) k;
            if (tt < 0.0f) break;
            const auto p = bezierAt (a, c1, c2, b, tt);
            const float f = 1.0f - (float) k / 9.0f;
            g.setColour (P.accent2.interpolatedWith (col, 1.0f - f).withAlpha (0.85f * f * f));
            const float r = 1.0f + 2.6f * f;
            g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
        }
        const auto h = bezierAt (a, c1, c2, b, head);
        sk::rite::glow (g, h, 9.0f, col, 0.55f);
    }

    // embers: tiny sparks that lift off the thread, drift up and fade
    for (int k = 0; k < 6; ++k)
    {
        const float life = (float) std::fmod (now * 0.42 + 0.19 * (double) k + 0.31 * (double) seed, 1.0);
        const float u = (float) std::fmod (0.137 * (double) (k + 1) * (double) (seed + 3) + 0.21 * (double) k, 1.0);
        auto p = bezierAt (a, c1, c2, b, u);
        p.y -= life * 24.0f; p.x += std::sin (life * 7.0f + (float) k * 2.1f) * 4.0f;
        const float fade = std::sin (life * kPi);
        g.setColour ((k & 1 ? P.accent2 : col).withAlpha (0.8f * fade));
        const float r = 0.8f + 1.3f * fade;
        g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
    }
}

// a dial, as the Rite dials are drawn (docs/design-system): ticks, a track, a lit arc with a glowing tip, the value inside, the name under
void PatchCanvas::drawDial (juce::Graphics& g, juce::Point<float> c, float norm, const juce::String& value, const juce::String& label, bool hot, bool lit) const
{
    const auto& P = pal();
    const float R = kDialR, from = -kPi * 0.75f, to = kPi * 0.75f;
    g.setColour (P.bg.withAlpha (0.88f)); g.fillEllipse (c.x - R - 4.0f, c.y - R - 4.0f, (R + 4.0f) * 2.0f, (R + 4.0f) * 2.0f);
    sk::rite::glow (g, c, R * 1.7f, P.glow, 0.10f + (lit ? 0.3f : 0.0f) + (hot ? 0.12f : 0.0f));
    auto arc = [&] (float a0, float a1, juce::Colour col, float w)
    {
        juce::Path p; p.addCentredArc (c.x, c.y, R, R, 0.0f, a0 + kPi * 0.0f, a1, true);
        g.setColour (col); g.strokePath (p, juce::PathStrokeType (w));
    };
    // (addCentredArc measures from straight up, clockwise: the same as the dial's own angles)
    arc (from, to, P.line, 1.6f);
    for (int t = 0; t <= 6; ++t)
    {
        const float a = from + (to - from) * (float) t / 6.0f;
        g.setColour (P.line.withAlpha (0.9f));
        g.drawLine (juce::Line<float> (sk::rite::onCircle (c, R + 3.0f, a), sk::rite::onCircle (c, R + 5.5f, a)), 1.0f);
    }
    const float va = from + (to - from) * norm;
    if (norm > 0.003f) { arc (from, va, P.accent.withAlpha (0.55f), 4.2f); arc (from, va, P.accent, 2.0f); }
    const auto tip = sk::rite::onCircle (c, R, va);
    sk::rite::glow (g, tip, 7.5f, P.glow, 0.7f);
    g.setColour (P.accent2); g.fillEllipse (tip.x - 2.2f, tip.y - 2.2f, 4.4f, 4.4f);
    g.setColour (hot ? P.ink : P.accent2.withAlpha (0.9f));
    g.setFont (mono (value.length() > 3 ? 8.0f : 9.0f, 0.0f));
    g.drawText (value, juce::Rectangle<float> (c.x - 16.0f, c.y - 6.0f, 32.0f, 12.0f), juce::Justification::centred, false);
    g.setColour (hot ? P.ink : P.dim);
    g.setFont (cinzel (8.5f).withExtraKerningFactor (0.08f));
    g.drawFittedText (label.toUpperCase(), juce::Rectangle<float> (c.x - 25.0f, c.y + R + 5.0f, 50.0f, 11.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

void PatchCanvas::drawCard (juce::Graphics& g, int id)
{
    auto* in = info (id); auto* m = graph.get (id);
    if (in == nullptr || m == nullptr) return;
    const auto& P = pal();
    const auto r = cardRect (id);
    g.setColour (juce::Colour (0x99000000)); g.fillRoundedRectangle (r.translated (0.0f, 4.0f).expanded (1.0f), 3.0f);
    g.setGradientFill (juce::ColourGradient (P.panel.brighter (0.05f), r.getX(), r.getY(), P.panel.darker (0.35f), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (id == selected ? P.accent2 : P.line); g.drawRoundedRectangle (r, 3.0f, id == selected ? 1.8f : 1.0f);
    // the family's gilt corners, small
    g.setColour (P.accent.withAlpha (0.7f));
    for (int i = 0; i < 4; ++i)
    {
        const float x = (i & 1) ? r.getRight() - 4.0f : r.getX() + 4.0f, y = (i >> 1) ? r.getBottom() - 4.0f : r.getY() + 4.0f, dx = (i & 1) ? -1.0f : 1.0f, dy = (i >> 1) ? -1.0f : 1.0f;
        g.drawLine (x, y, x + dx * 8.0f, y, 1.2f); g.drawLine (x, y, x, y + dy * 8.0f, 1.2f);
    }
    g.setColour (P.ink); g.setFont (cinzel (12.0f).withExtraKerningFactor (0.12f));
    g.drawText (juce::String (in->title).toUpperCase(), (int) r.getX() + 14, (int) r.getY() + 8, (int) r.getWidth() - 40, 16, juce::Justification::centredLeft, false);
    g.setColour (P.dim); g.setFont (grimoire::italic (10.0f));
    g.drawText (tagline (in->type), (int) r.getX() + 14, (int) r.getY() + 25, (int) r.getWidth() - 28, 13, juce::Justification::centredLeft, false);
    if (graph.isLive (id)) sk::rite::glow (g, { r.getRight() - 16.0f, r.getY() + 15.0f }, 9.0f, P.glow, 0.8f);     // an ember: this module is doing work
    if (graph.isLive (id)) { g.setColour (P.accent2); g.fillEllipse (r.getRight() - 18.5f, r.getY() + 12.5f, 5.0f, 5.0f); }
    else { g.setColour (P.line); g.fillEllipse (r.getRight() - 18.5f, r.getY() + 12.5f, 5.0f, 5.0f); }

    const auto& ins = graph.insOf (id); const auto& outs = graph.outsOf (id);
    g.setFont (cinzel (9.0f).withExtraKerningFactor (0.08f));
    for (int i = 0; i < (int) ins.size(); ++i)
    {
        const auto c = jackPos (id, i, false);
        g.setColour (P.dim); g.drawText (juce::String (ins[(size_t) i].name).toUpperCase(), (int) c.x + 12, (int) c.y - 8, 90, 16, juce::Justification::centredLeft, false);
    }
    for (int o = 0; o < (int) outs.size(); ++o)
    {
        const auto c = jackPos (id, o, true);
        g.setColour (P.dim); g.drawText (juce::String (outs[(size_t) o].name).toUpperCase(), (int) c.x - 102, (int) c.y - 8, 90, 16, juce::Justification::centredRight, false);
    }
    for (int k = 0; k < (int) in->params.size(); ++k)
        drawDial (g, knobPos (id, k), m->param (k), juce::String (juce::roundToInt (m->param (k) * 100.0f)) + "%", in->params[(size_t) k].name,
                  drag == Drag::knob && dragM == id && dragK == k, id == lastM && k == lastK);
    if (in->type == "morse")
    {
        g.setColour (P.accent2); g.setFont (grimoire::italic (10.5f));
        g.drawText ("\"" + juce::String (m->getText()) + "\"", (int) r.getX() + 12, (int) (r.getBottom() - 26.0f), (int) r.getWidth() - 24, 16, juce::Justification::centredLeft, true);
    }
}

void PatchCanvas::paint (juce::Graphics& g)
{
    const auto& P = pal();
    const auto bounds = getLocalBounds().toFloat();
    // the canvas card: the family's panel with a hairline and an inner glow
    g.setColour (P.bg.darker (0.2f)); g.fillRoundedRectangle (bounds, 3.0f);
    g.setGradientFill (juce::ColourGradient (P.glow.withAlpha (0.07f), bounds.getCentreX(), 0.0f, P.bg.withAlpha (0.0f), bounds.getCentreX(), bounds.getHeight() * 0.9f, true));
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (P.line); g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);

    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (getLocalBounds().reduced (2));
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;

    g.saveState();
    g.addTransform (juce::AffineTransform::scale (view.s).translated (view.x, view.y));

    for (int id : z) drawCard (g, id);

    // the fuses run over the cards, so none is ever hidden; the jacks go over the fuses
    const auto& fs = graph.allFuses();
    for (int i = 0; i < (int) fs.size(); ++i)
    {
        const auto& f = fs[(size_t) i];
        drawCord (g, jackPos (f.fm, f.fp, true), jackPos (f.tm, f.tp, false), graph.outsOf (f.fm)[(size_t) f.fp].type, graph.isLive (f.fm), i == hoverFuse, now, f.fm * 7 + f.tm * 3 + f.fp);
    }
    for (int id : z)
    {
        const auto& ins = graph.insOf (id); const auto& outs = graph.outsOf (id);
        for (int i = 0; i < (int) ins.size(); ++i)
        {
            bool used = false; for (const auto& f : fs) if (f.tm == id && f.tp == i) used = true;
            int state = 0;
            if (drag == Drag::fuse) state = (fuseFrom.isOut && compatible (fuseType, ins[(size_t) i].type) && fuseFrom.m != id) ? 1 : 2;
            drawJack (g, jackPos (id, i, false), ins[(size_t) i].type, used, state, hoverJack.m == id && hoverJack.port == i && ! hoverJack.isOut);
        }
        for (int o = 0; o < (int) outs.size(); ++o)
        {
            bool used = false; for (const auto& f : fs) if (f.fm == id && f.fp == o) used = true;
            int state = 0;
            if (drag == Drag::fuse) state = (! fuseFrom.isOut && compatible (outs[(size_t) o].type, fuseType) && fuseFrom.m != id) ? 1 : 2;
            drawJack (g, jackPos (id, o, true), outs[(size_t) o].type, used, state, hoverJack.m == id && hoverJack.port == o && hoverJack.isOut);
        }
    }
    if (drag == Drag::fuse)
    {
        const auto w = toWorld (mouseNow);
        const auto from = jackPos (fuseFrom.m, fuseFrom.port, fuseFrom.isOut);
        if (fuseFrom.isOut) drawCord (g, from, w, fuseType, true, true, now, 5); else drawCord (g, w, from, fuseType, true, true, now, 5);
    }
    g.restoreState();

    if (graph.moduleCount() == 0)
    {
        g.setColour (P.dim); g.setFont (grimoire::italic (14.0f));
        g.drawText ("An empty patch. Choose ADD for a module, or PATCHES for a starter.", getLocalBounds(), juce::Justification::centred);
    }
}

//==============================================================================
// the mouse
void PatchCanvas::mouseMove (const juce::MouseEvent& e)
{
    const auto w = toWorld (e.position);
    const auto jh = hitJack (w);
    const int hf = jh.m < 0 ? hitFuse (w) : -1;
    if (jh.m != hoverJack.m || jh.port != hoverJack.port || jh.isOut != hoverJack.isOut || hf != hoverFuse) { hoverJack = jh; hoverFuse = hf; repaint(); }
}

void PatchCanvas::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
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
            juce::Component::SafePointer<PatchCanvas> self (this);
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

void PatchCanvas::mouseDrag (const juce::MouseEvent& e)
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

void PatchCanvas::mouseUp (const juce::MouseEvent& e)
{
    if (drag == Drag::fuse)
    {
        const auto w = toWorld (e.position);
        const auto jh = hitJack (w);
        const auto from = fuseFrom;
        drag = Drag::none;
        if (jh.m >= 0 && jh.isOut != from.isOut) tryConnect (from, jh);
        else if (jh.m >= 0) say ("Drop on a jack of the opposite kind: outputs go to inputs.");
        else if (didDrag) dropMenu (e.position, from);
    }
    drag = Drag::none;
    repaint();
}

void PatchCanvas::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto w = toWorld (e.position);
    int km, kk;
    if (hitKnob (w, km, kk))
    {
        auto* in = info (km); if (in != nullptr) graph.get (km)->setParam (kk, in->params[(size_t) kk].def);   // back to the module's default
        return;
    }
    bool header = false;
    const int cid = hitCard (w, header);
    if (cid >= 0) { if (info (cid)->type == "morse") editText (cid); return; }
    const int fi = hitFuse (w);
    if (fi >= 0) { const auto f = graph.allFuses()[(size_t) fi]; graph.disconnect (f.tm, f.tp); say ("Fuse removed."); }
}

void PatchCanvas::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& d)
{
    const float s2 = juce::jlimit (0.4f, 2.0f, view.s * std::exp (d.deltaY * 1.2f));
    view.x = e.position.x - (e.position.x - view.x) * (s2 / view.s);
    view.y = e.position.y - (e.position.y - view.y) * (s2 / view.s);
    view.s = s2;
    repaint();
}

bool PatchCanvas::keyPressed (const juce::KeyPress& k)
{
    if ((k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) && selected >= 0) { graph.remove (selected); selected = -1; say ("Module removed."); return true; }
    return false;
}

//==============================================================================
// actions
juce::String PatchCanvas::portName (int id, int port, bool isOut) const
{
    auto* in = info (id); if (in == nullptr) return {};
    const auto& list = isOut ? graph.outsOf (id) : graph.insOf (id);
    if (port < 0 || port >= (int) list.size()) return {};
    return juce::String (in->title) + " . " + list[(size_t) port].name;
}

void PatchCanvas::tryConnect (const JackHit& a, const JackHit& b)
{
    const JackHit& out = a.isOut ? a : b; const JackHit& inp = a.isOut ? b : a;
    const auto r = graph.connect (out.m, out.port, inp.m, inp.port);
    if (! r.ok) { say (juce::String (r.why).substring (0, 1).toUpperCase() + juce::String (r.why).substring (1) + ". Try the lit jacks."); return; }
    const auto ft = graph.outsOf (out.m)[(size_t) out.port].type, tt = graph.insOf (inp.m)[(size_t) inp.port].type;
    if (ft == Sig::Audio && tt == Sig::Control) say ("Audio into a control jack goes through a follower.");
}

int PatchCanvas::addModuleAt (const std::string& type, juce::Point<float> world)
{
    auto m = makeModule (type);
    if (! m) return -1;
    const int id = graph.add (std::move (m));
    if (id < 0) { say ("The patch is full: 32 modules at most."); return -1; }
    graph.setPos (id, world.x, world.y);
    selected = id;
    return id;
}

void PatchCanvas::dropMenu (juce::Point<float> screen, const JackHit& from)
{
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
    juce::Component::SafePointer<PatchCanvas> self (this);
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

void PatchCanvas::addMenu (juce::Component* anchor)
{
    juce::PopupMenu m; const auto types = moduleTypes();
    for (size_t i = 0; i < types.size(); ++i) { auto t = makeModule (types[i]); if (t) m.addItem ((int) i + 1, juce::String (t->title()) + "   " + tagline (types[i])); }
    const auto centre = toWorld ({ (float) getWidth() * 0.5f - kCardW * 0.5f * view.s, (float) getHeight() * 0.4f });
    juce::Component::SafePointer<PatchCanvas> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (anchor), [self, types, centre] (int r)
    {
        if (self == nullptr || r <= 0) return;
        const float off = (float) (self->graph.moduleCount() % 5) * 14.0f;
        self->addModuleAt (types[(size_t) r - 1], { centre.x + off, centre.y + off });
    });
}

void PatchCanvas::copyPatch() { juce::SystemClipboard::copyTextToClipboard (graph.saveText()); say ("The patch is on the clipboard."); }

void PatchCanvas::pastePatch()
{
    const auto text = juce::SystemClipboard::getTextFromClipboard().toStdString();
    if (graph.loadText (text, makeModule)) { refreshInfo(); fit(); say ("Patch pasted."); }
    else say ("The clipboard does not hold a Conflagration patch.");
}

void PatchCanvas::clearPatch() { graph.removeAll(); say ("Patch cleared."); }

void PatchCanvas::patchMenu (juce::Component* anchor)
{
    juce::PopupMenu m; m.addSectionHeader ("Starter patches");
    for (size_t i = 0; i < starters().size(); ++i) m.addItem ((int) i + 1, juce::String (starters()[i].name) + "   " + starters()[i].about);
    m.addSeparator();
    m.addItem (100, "Clear the patch");
    m.addItem (101, "Copy the patch as text");
    m.addItem (102, "Paste a patch from text");
    juce::Component::SafePointer<PatchCanvas> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (anchor), [self] (int r)
    {
        if (self == nullptr || r <= 0) return;
        if (r <= (int) starters().size()) { loadStarter (self->graph, r - 1); self->refreshInfo(); self->fit(); self->say (juce::String ("Loaded: ") + starters()[(size_t) r - 1].name); }
        else if (r == 100) self->clearPatch();
        else if (r == 101) self->copyPatch();
        else if (r == 102) self->pastePatch();
    });
}

void PatchCanvas::fuseMenu (juce::Component* anchor)
{
    juce::PopupMenu m;
    const auto fs = graph.allFuses();
    m.addSectionHeader (fs.empty() ? "No fuses yet" : "Choose a fuse to remove it");
    for (size_t i = 0; i < fs.size(); ++i)
        m.addItem ((int) i + 1, portName (fs[i].fm, fs[i].fp, true) + "  ->  " + portName (fs[i].tm, fs[i].tp, false));
    m.addSeparator(); m.addItem (1000, "Connect two jacks...");
    juce::Component::SafePointer<PatchCanvas> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (anchor), [self, fs, anchor] (int r)
    {
        if (self == nullptr || r <= 0) return;
        if (r <= (int) fs.size()) { self->graph.disconnect (fs[(size_t) r - 1].tm, fs[(size_t) r - 1].tp); self->say ("Fuse removed."); return; }
        // step one: an output
        std::vector<JackHit> outs; juce::PopupMenu a; a.addSectionHeader ("From which output?");
        for (int id : self->graph.ids()) for (int o = 0; o < (int) self->graph.outsOf (id).size(); ++o) { outs.push_back ({ id, o, true }); a.addItem ((int) outs.size(), self->portName (id, o, true)); }
        a.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (anchor), [self, outs, anchor] (int ro)
        {
            if (self == nullptr || ro <= 0 || ro > (int) outs.size()) return;
            const auto from = outs[(size_t) ro - 1]; const Sig t = self->graph.outsOf (from.m)[(size_t) from.port].type;
            std::vector<JackHit> ins; juce::PopupMenu b; b.addSectionHeader ("To which input?");
            for (int id : self->graph.ids()) for (int i = 0; i < (int) self->graph.insOf (id).size(); ++i)
                if (id != from.m && compatible (t, self->graph.insOf (id)[(size_t) i].type)) { ins.push_back ({ id, i, false }); b.addItem ((int) ins.size(), self->portName (id, i, false)); }
            b.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (anchor), [self, from, ins] (int ri)
            {
                if (self == nullptr || ri <= 0 || ri > (int) ins.size()) return;
                self->tryConnect (from, ins[(size_t) ri - 1]);
            });
        });
    });
}

void PatchCanvas::slotMenu (juce::Component* anchor)
{
    juce::PopupMenu m;
    if (lastM < 0 || info (lastM) == nullptr) m.addSectionHeader ("Turn a dial first, then choose a Slot");
    else m.addSectionHeader ("Give " + juce::String (info (lastM)->title) + " . " + info (lastM)->params[(size_t) lastK].name + " to:");
    for (int s = 0; s < kSlots; ++s)
    {
        juce::String label = "Slot " + juce::String (s + 1);
        if (graph.slotModule (s) >= 0 && info (graph.slotModule (s)) != nullptr)
            label += "   (now " + juce::String (info (graph.slotModule (s))->title) + " . " + info (graph.slotModule (s))->params[(size_t) graph.slotParam (s)].name + ")";
        m.addItem (s + 1, label, lastM >= 0);
    }
    m.addSeparator(); m.addItem (100, "Clear every Slot");
    juce::Component::SafePointer<PatchCanvas> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (anchor), [self] (int r)
    {
        if (self == nullptr || r <= 0) return;
        if (r == 100) { for (int s = 0; s < kSlots; ++s) self->graph.assignSlot (s, -1, -1); self->say ("Slots cleared."); return; }
        self->graph.assignSlot (r - 1, self->lastM, self->lastK);
        self->say ("Slot " + juce::String (r) + " now moves that dial. Automate it in your host.");
    });
}

void PatchCanvas::editText (int id)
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
    juce::Component::SafePointer<PatchCanvas> self (this);
    auto* cb = new Done();
    cb->f = [self, w, id] (int r)
    {
        if (self == nullptr || r != 1) return;
        if (auto* mod = self->graph.get (id)) mod->setText (w->getTextEditorContents ("text").toStdString());
    };
    w->enterModalState (true, cb, true);
}

void PatchCanvas::fit()
{
    refreshInfo();
    if (infos.empty()) { view = ViewT(); return; }
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (auto& kv : infos) { const auto r = cardRect (kv.first); x0 = std::min (x0, r.getX()); y0 = std::min (y0, r.getY()); x1 = std::max (x1, r.getRight()); y1 = std::max (y1, r.getBottom()); }
    const float top = 44.0f;                                                // room for the 'Enter key' button while the copy is unlicensed
    const float availW = (float) getWidth() - 50.0f, availH = (float) getHeight() - 50.0f - top;
    const float s = juce::jlimit (0.4f, 1.2f, std::min (availW / std::max (1.0f, x1 - x0), availH / std::max (1.0f, y1 - y0)));
    view.s = s;
    view.x = ((float) getWidth() - (x1 - x0) * s) * 0.5f - x0 * s;
    view.y = top + (((float) getHeight() - top) - (y1 - y0) * s) * 0.5f - y0 * s;
    repaint();
}

//==============================================================================
ConflagrationEditor::ConflagrationEditor (ConflagrationProcessor& p)
    : sk::rite::Editor (p, { "Conflagration", kAbout, drawMark, 900, 610 }), typed (p), canvas (p.engineForUi().graph())
{
    addAndMakeVisible (canvas);
    canvas.toBack();

    // the bottom row: the same big buttons as the other rites
    auto* add = button ("ADD", [this] { canvas.addMenu (buttons[0].get()); });
    add->setTooltip ("Add a module to the canvas");
    auto* patches = button ("PATCHES", [this] { canvas.patchMenu (buttons[1].get()); });
    patches->setTooltip ("Six starter patches; copy or paste the patch as text");
    auto* fuses = button ("FUSES", [this] { canvas.fuseMenu (buttons[2].get()); });
    fuses->setTooltip ("List the fuses (choose one to remove it) or connect two jacks from menus: the way without a mouse");
    auto* slots = button ("SLOTS", [this] { canvas.slotMenu (buttons[3].get()); });
    slots->setTooltip ("Give the dial you touched last to one of the 16 host automation Slots");
    auto* fitB = button ("FIT", [this] { canvas.fit(); });
    fitB->setTooltip ("Fit the whole patch in the window");

    setting (cfl::pLevel, "Output");
    settingButton ("COPY PATCH", [this] { canvas.copyPatch(); });
    settingButton ("PASTE PATCH", [this] { canvas.pastePatch(); });
    settingButton ("CLEAR PATCH", [this] { canvas.clearPatch(); });
    resized();
    canvas.fit();
}

void ConflagrationEditor::resized()
{
    sk::rite::Editor::resized();
    canvas.setBounds (stageR);
}

void ConflagrationEditor::status (juce::String& s) { s = canvas.statusText(); }

void ConflagrationEditor::footer (juce::String& left, juce::String& right)
{
    left = juce::String (canvas.moduleCount()) + " modules   .   " + juce::String (canvas.fuseCount()) + " fuses";
    right = canvas.latency() > 0 ? "Latency " + juce::String (canvas.latency()) + " samples" : juce::String ("Stereo");
}

//==============================================================================
juce::AudioProcessorEditor* ConflagrationTraits::createEditor (sk::SkProcessorBase& p)
{
    conflagrationPalette();
    return sk::rite::makeEditor<ConflagrationEditor> (static_cast<ConflagrationProcessor&> (p));
}
