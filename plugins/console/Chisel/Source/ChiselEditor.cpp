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
    const juce::Colour kAutoCol (0xff5eead4), kRoomCol (0xff6ea8ff), kQuietCol (0xff6ea8ff), kLoudCol (0xffffa24c), kOnCol (0xffee8f2e), kDark (0xff0a0d0c);
    juce::String hz (double f) { return f >= 10000.0 ? juce::String (f / 1000.0, 1) + " KHZ" : juce::String (juce::roundToInt (f)) + " HZ"; }
    juce::String signedDb (double v, int dp = 1) { return (v > 0.0 ? "+" : "") + juce::String (v, dp) + " DB"; }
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
// a tab of the strip: its lamp (filled while it changes the sound now, a ring while it is on and resting), its name and what it does now
class ChiselConsole::TabKey : public Key
{
public:
    TabKey (ChiselConsole& o, int t, juce::String n) : owner (o), tab (t), name (std::move (n)) {}
    void paint (juce::Graphics& g) override
    {
        paintKey (g);                                                               // the cap (text is empty)
        const auto& l = owner.lamp[tab];
        const bool open = isOn && isOn(), byp = owner.bypassed();
        const auto ink = open ? (dark ? sk::slate::bg : juce::Colour (0xff2a2114)) : (dark ? sk::slate::ink : kInk);
        const juce::Point<float> c (15.0f, (float) getHeight() * 0.5f - 1.0f);
        const bool work = l.working && ! byp;
        if (tab == tLearn) { g.setColour (ink); g.setFont (mono (15.0f)); g.drawText ("?", juce::Rectangle<float> (c.x - 8.0f, c.y - 9.0f, 16.0f, 18.0f), juce::Justification::centred, false); }
        else
        {
            g.setColour (kDark.withAlpha (0.85f)); g.fillEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f);
            if (work) { sk::slate::halo (g, c, 13.0f, kOnCol, 0.7f); g.setColour (kOnCol); g.fillEllipse (c.x - 4.2f, c.y - 4.2f, 8.4f, 8.4f); g.setColour (juce::Colours::white.withAlpha (0.8f)); g.fillEllipse (c.x - 2.2f, c.y - 2.8f, 2.6f, 2.0f); }
            else { g.setColour ((l.on && ! byp ? kOnCol : juce::Colour (0xff6b675f)).withAlpha (l.on && ! byp ? 0.95f : 0.8f)); g.drawEllipse (c.x - 3.8f, c.y - 3.8f, 7.6f, 7.6f, 1.4f); }
        }
        const float x = 28.0f, w = (float) getWidth() - x - 3.0f;
        g.setColour (ink); g.setFont (mono (9.5f)); g.drawText (name, juce::Rectangle<float> (x, 3.0f, w, 13.0f), juce::Justification::centredLeft, false);
        g.setColour (ink.withAlpha (work || open ? 0.95f : 0.68f)); g.setFont (mono (7.8f, work));
        g.drawText (l.says, juce::Rectangle<float> (x, 15.5f, w, 11.0f), juce::Justification::centredLeft, true);
        if (l.bar >= 0.0f)                                                          // Comp: how much it takes off, a small meter that stays in sight on every tab
        {
            const juce::Rectangle<float> b (x + 42.0f, 19.0f, w - 46.0f, 4.0f);
            g.setColour (kDark.withAlpha (0.75f)); g.fillRoundedRectangle (b, 2.0f);
            if (l.bar > 0.01f) { g.setColour (kOnCol); g.fillRoundedRectangle (b.withWidth (juce::jmax (3.0f, b.getWidth() * juce::jmin (1.0f, l.bar))), 2.0f); }
        }
    }
    ChiselConsole& owner; const int tab; const juce::String name;
};

// a few words on the panel, drawn in the skin's ink; it follows what is chosen
class ChiselConsole::Note : public juce::Component
{
public:
    Note (float h, std::function<juce::String()> t, bool d) : font (h), text (std::move (t)), dim (d) { setInterceptsMouseClicks (false, false); }
    void refresh() { const auto t = text(); if (t != shown) { shown = t; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        g.setColour (dim ? (dark ? kInkDim : kInk.withAlpha (0.85f)) : kInk); g.setFont (mono (font, font > 9.0f));
        g.drawFittedText (dark ? shown.toUpperCase() : shown, getLocalBounds(), juce::Justification::topLeft, 6, 0.9f);
    }
    const float font; std::function<juce::String()> text; const bool dim; juce::String shown;
};
ChiselConsole::Note* ChiselConsole::note (juce::Rectangle<int> b, float font, std::function<juce::String()> text, bool dim)
{
    auto n = std::make_unique<Note> (font, std::move (text), dim); n->setBounds (b); n->refresh();
    addAndMakeVisible (*n); reg (*n); notes.push_back (std::move (n)); return notes.back().get();
}

//==============================================================================
// the mouse over the graph: pick a node or an auto cut, drag it (frequency and gain), wheel for Q, double-click to flatten it (an auto cut: remove it)
class ChiselConsole::SpecHit : public juce::Component
{
public:
    SpecHit (ChiselConsole& o, sk::SkProcessorBase& p) : owner (o), proc (p) { setMouseCursor (juce::MouseCursor::NormalCursor); }
    static constexpr int kCut = 100;                                  // what pick() returns: a node, or kCut + an auto cut
    void mouseMove (const juce::MouseEvent& e) override { setMouseCursor (pick (e.position) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        k = pick (e.position); moved = false; wasSel = false;
        if (k < 0) return;
        if (k >= kCut)
        {
            const int h = k - kCut; owner.selectCut (h);
            if (owner.getPage() != pgBig) owner.openTab (tAuto);
            pf = param (pCut (h, 0)); pg = param (pCut (h, 2)); pp = nullptr;
        }
        else
        {
            wasSel = owner.sel == k; owner.selectNode (k);
            if (owner.getPage() == pgAuto) owner.openTab (tEq);        // the cells and the panel turn to the node
            pf = param (pF (k)); pg = param (owner.gainOf (k)); pp = owner.pairOf (k);      // the loud gain moves along while nobody has shaped it
        }
        for (auto* p : { pf, pg, pp }) if (p) p->beginChangeGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (k < 0) return;
        if (e.getDistanceFromDragStart() > 3) moved = true;
        if (! moved) return;                                          // a click that shakes a little is not a drag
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
        const int n = k; k = -1;
        if (n >= 0 && n < kCut && wasSel && ! moved && e.getNumberOfClicks() < 2) owner.typeMenu (n);         // a click on the node that is already chosen: what is it?
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int n = pick (e.position);
        if (n < 0) return;
        if (n >= kCut) { owner.removeCut (n - kCut); return; }
        if (owner.gainOf (n) == pG (n)) owner.setGain (n, 0.0f); else proc.setParamFromUi (owner.gainOf (n), proc.getParam (pG (n)));    // on the LOUD curve: back onto the quiet one
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        int n = pick (e.position); if (n < 0) n = owner.tabNow() == tAuto ? kCut + owner.selCut : owner.sel;
        if (n == kNodes || w.deltaY == 0.0f) return;
        const int q = n >= kCut ? pCut (n - kCut, 1) : pQ (n);
        if (auto* p = param (q))
        {
            const float v = juce::jlimit (0.3f, n >= kCut ? 12.0f : 8.0f, proc.getParam (q) * (w.deltaY > 0 ? 1.12f : 1.0f / 1.12f));
            p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture();
        }
    }
private:
    juce::RangedAudioParameter* param (int i) { return proc.state->getParameter (proc.info (i).id); }
    juce::Rectangle<float> area() const { return plotOf (getLocalBounds().toFloat().reduced (1.5f)); }
    int pick (juce::Point<float> p) const
    {
        int best = -1; float bd = 18.0f; const auto r = area();
        auto test = [&] (int id, double f, double db, float handicap)
        {
            const float d = p.getDistanceFrom ({ owner.xOf (r, f), owner.yOf (r, juce::jlimit (-kRange, kRange, db)) }) + handicap; if (d < bd) { bd = d; best = id; }
        };
        const bool cutsFirst = owner.tabNow() == tAuto;
        for (int n = 0; n < kNodes; ++n) test (n, proc.getParam (pF (n)), proc.getParam (owner.gainOf (n)), cutsFirst ? 5.0f : 0.0f);
        for (int h = 0; h < kHelpers; ++h) if (owner.cutUsed (h)) test (kCut + h, proc.getParam (pCut (h, 0)), proc.getParam (pCut (h, 2)), cutsFirst ? 0.0f : 5.0f);
        return best;
    }
    ChiselConsole& owner; sk::SkProcessorBase& proc;
    juce::RangedAudioParameter *pf = nullptr, *pg = nullptr, *pp = nullptr; int k = -1; bool wasSel = false, moved = false;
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

void ChiselConsole::openTab (int t)
{
    if (t != lastTab) { lastTab = t; setProp ("tab", t); }
    if (getPage() != pageOfTab (t)) setPage (pageOfTab (t));
}

//==============================================================================
// THE GRAPH: everything that acts on the sound. The dashed curve is the EQ as it is set, the white one the EQ right now; between them is what Chisel adds by itself.
void ChiselConsole::drawGraph (juce::Graphics& g, juce::Rectangle<float> scr)
{
    const auto r = plotOf (scr);
    const int tab = tabNow(); const bool byp = bypassed();
    float v[kNumParams], live[kNumParams]; valuesInto (v); std::memcpy (live, v, sizeof v);
    Dsp::View w; if (haveView) w = view; else for (int k = 0; k < kNodes; ++k) w.trkOn[(size_t) k] = false;
    const double sr = w.rate > 1000.0f ? w.rate : 48000.0;
    Dsp::applyAll (v); Dsp::liveNodes (live, w);
    const bool eqOn = v[pEqOn] > 0.5f, loud = loudOn(), loudTab = tab == tLoud && loud;
    const float nodesA = tab == tLearn || tab == tEq || tab == tLoud ? 1.0f : 0.35f, autoA = tab == tAuto || tab == tLearn ? 1.0f : 0.5f, roomA = tab == tRoom ? 1.0f : 0.45f;

    for (double f : { 30.0, 50.0, 100.0, 200.0, 300.0, 500.0, 1000.0, 2000.0, 3000.0, 5000.0, 10000.0 })
    {
        g.setColour (juce::Colours::white.withAlpha ((f == 100.0 || f == 1000.0 || f == 10000.0) ? 0.10f : 0.04f));
        g.drawLine (xOf (r, f), r.getY(), xOf (r, f), r.getBottom(), 1.0f);
    }
    g.setFont (mono (8.5f));
    for (int db = -12; db <= 12; db += 6)
    {
        g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.15f : 0.05f)); g.drawLine (r.getX(), yOf (r, db), r.getRight(), yOf (r, db), 1.0f);
        if (db == 6 || db == -6) { g.setColour (kTextDim.withAlpha (0.8f)); g.drawText ((db > 0 ? "+" : "") + juce::String (db), juce::Rectangle<float> (r.getRight() - 26.0f, yOf (r, db) + 2.0f, 26.0f, 11.0f), juce::Justification::centredRight, false); }
    }
    for (auto m : { std::pair<double, const char*> { 100.0, "100" }, { 1000.0, "1K" }, { 10000.0, "10K" } })
    { g.setColour (kTextDim.withAlpha (0.8f)); g.drawText (m.second, juce::Rectangle<float> (xOf (r, m.first) - 20.0f, r.getBottom() + 2.0f, 40.0f, 12.0f), juce::Justification::centred, false); }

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
        if (tab == tAuto && autoOn) { const Coef c = peaking (sr, f0, v[pCut (h, 2)] * v[pFixFollow] * 0.01, q); g.setColour (kAutoCol.withAlpha (h == selCut ? 0.75f : 0.4f)); dashed (curve ([&] (double f) { return magDb (c, f, sr); }), 1.0f, 2.0f, 3.0f); }
    }
    float roomDeep = 0.0f; int roomAt = 0; for (int i = 0; i < 8; ++i) if (w.carveCut[(size_t) i] > roomDeep) { roomDeep = w.carveCut[(size_t) i]; roomAt = i; }
    if (roomDeep > 0.1f && ! byp)
    {
        Coef c[8]; for (int i = 0; i < 8; ++i) c[i] = peaking (sr, Dsp::bandHz (i * 4 + 2), -w.carveCut[(size_t) i], w.carveQ);
        shape ([&] (double f) { double d = 0.0; for (int i = 0; i < 8; ++i) if (w.carveCut[(size_t) i] > 0.02f) d += magDb (c[i], f, sr); return d; }, kRoomCol, 0.40f * roomA, 0.7f * roomA);
        const auto who = roomNames();
        g.setColour (juce::Colour (0xff8cc4ff)); g.setFont (mono (8.0f));
        g.drawText (who.isNotEmpty() ? "ROOM FOR " + who : juce::String ("ROOM FOR ANOTHER TRACK"), juce::Rectangle<float> (juce::jlimit (r.getX(), r.getRight() - 150.0f, xOf (r, Dsp::bandHz (roomAt * 4 + 2)) - 75.0f), r.getY() + 3.0f, 150.0f, 11.0f), juce::Justification::centred, true);
    }

    // the low and the high cut
    if (eqOn)
        for (int i = 0; i < 2; ++i)
        {
            const float f = v[i == 0 ? pHP : pLP]; if (i == 0 ? f <= 21.0f : f >= 19990.0f) continue;
            const float x = xOf (r, f); g.setColour (kTextDim.withAlpha (0.7f)); for (float y = r.getY(); y < r.getBottom(); y += 6.0f) g.fillRect (x, y, 1.0f, 3.0f);
            g.setFont (mono (8.0f)); g.drawText (i == 0 ? "LOW CUT" : "HIGH CUT", juce::Rectangle<float> (i == 0 ? x + 4.0f : x - 64.0f, r.getY() + 3.0f, 60.0f, 11.0f), i == 0 ? juce::Justification::centredLeft : juce::Justification::centredRight, false);
        }

    // the curves
    auto setDb = [&] (double f) { return eqOn ? Dsp::responseDb (v, f, sr) : 0.0; };
    auto nowDb = [&] (double f) { return byp ? 0.0 : Dsp::liveDb (live, w, f); };
    double apart = 0.0; for (int i = 0; i <= 60; ++i) { const double f = kFLo * std::pow (1000.0, i / 60.0); apart = std::max (apart, std::abs (setDb (f) - nowDb (f))); }
    const bool two = apart > 0.1; const auto pNow = curve (nowDb);
    float legend = scr.getRight() - 92.0f;
    auto key = [&] (const char* t, juce::Colour c, bool dash)
    {
        g.setFont (mono (8.5f)); const float tw = g.getCurrentFont().getStringWidthFloat (t); legend -= tw; const float y = scr.getY() + 14.0f;
        g.setColour (kTextDim); g.drawText (t, juce::Rectangle<float> (legend, y - 6.0f, tw + 4.0f, 12.0f), juce::Justification::centredLeft, false); legend -= 23.0f;
        g.setColour (c); if (dash) for (int i = 0; i < 3; ++i) g.fillRect (legend + 7.0f * (float) i, y - 1.0f, 4.0f, 1.6f); else g.fillRect (legend, y - 1.0f, 18.0f, 2.0f);
        legend -= 14.0f;
    };
    if (loudTab)
    {
        float hi[kNumParams]; std::memcpy (hi, v, sizeof v); for (int k = 0; k < kNodes; ++k) hi[pG (k)] = v[pGaleG0 + k];
        g.setColour (kQuietCol.withAlpha (drawsLoud() ? 0.55f : 0.95f)); g.strokePath (curve (setDb), juce::PathStrokeType (drawsLoud() ? 1.2f : 1.8f));
        g.setColour (kLoudCol.withAlpha (drawsLoud() ? 0.95f : 0.55f)); g.strokePath (curve ([&] (double f) { return eqOn ? Dsp::responseDb (hi, f, sr) : 0.0; }), juce::PathStrokeType (drawsLoud() ? 1.8f : 1.2f));
        key ("EQ RIGHT NOW", juce::Colours::white, false); key ("LOUD", kLoudCol, false); key ("QUIET", kQuietCol, false);
    }
    else if (two)
    {
        const auto pSet = curve (setDb);
        juce::Path between (pNow);                                                 // the difference, faintly: what Chisel does by itself now
        for (int i = 220; i >= 0; --i) { const double f = kFLo * std::pow (kFHi / kFLo, i / 220.0); between.lineTo (xOf (r, f), yOf (r, juce::jlimit (-kRange, kRange, setDb (f)))); }
        between.closeSubPath(); g.setColour (juce::Colours::white.withAlpha (0.09f)); g.fillPath (between);
        g.setColour (juce::Colour (0xffd8cfbf).withAlpha (0.9f)); dashed (pSet, 1.3f, 5.0f, 4.0f);
        key ("EQ RIGHT NOW", juce::Colours::white, false); key ("AS YOU SET IT", juce::Colour (0xffd8cfbf), true);
    }
    g.setColour (juce::Colours::white.withAlpha (byp ? 0.4f : 1.0f)); g.strokePath (pNow, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));

    // the nodes
    for (int n = 0; n < kNodes; ++n)
    {
        const auto col = kNodeCol[n].withMultipliedAlpha (eqOn && ! byp ? 1.0f : 0.45f); const double g0 = typed.getParam (gainOf (n));
        const juce::Point<float> c (xOf (r, typed.getParam (pF (n))), yOf (r, juce::jlimit (-kRange, kRange, g0)));
        if (w.trkOn[(size_t) n] && ! byp)                                         // it chases: where it has been, and where it is now
        {
            const auto& tr = trail[(size_t) n];
            for (size_t i = 1; i < tr.size(); ++i) { g.setColour (col.withMultipliedAlpha (0.5f * (float) i / (float) tr.size())); g.drawLine (xOf (r, tr[i - 1].x), yOf (r, juce::jlimit (-kRange, kRange, (double) tr[i - 1].y)), xOf (r, tr[i].x), yOf (r, juce::jlimit (-kRange, kRange, (double) tr[i].y)), 1.5f); }
        }
        const juce::Point<float> now (xOf (r, live[pF (n)]), yOf (r, juce::jlimit (-kRange, kRange, (double) live[pG (n)])));
        if (eqOn && ! byp && now.getDistanceFrom (c) > 4.0f)                       // it reacts, chases or follows the Loud EQ: a white dot where it is now, joined to where it is set
        { g.setColour (col.withMultipliedAlpha (0.8f)); g.drawLine (c.x, c.y, now.x, now.y, 1.3f); g.setColour (juce::Colours::white); g.fillEllipse (now.x - 3.0f, now.y - 3.0f, 6.0f, 6.0f); }
        if (loudTab && ! sameLoud (n))                                             // its other place, on the other curve
        {
            const float y2 = yOf (r, juce::jlimit (-kRange, kRange, (double) typed.getParam (drawsLoud() ? pG (n) : pGaleG0 + n)));
            g.setColour (col.withMultipliedAlpha (0.7f)); g.drawLine (c.x, c.y, c.x, y2, 1.2f); g.setColour (kDark); g.fillEllipse (c.x - 4.5f, y2 - 4.5f, 9.0f, 9.0f); g.setColour (drawsLoud() ? kQuietCol : kLoudCol); g.drawEllipse (c.x - 4.0f, y2 - 4.0f, 8.0f, 8.0f, 1.5f);
        }
        const bool chosen = (n == sel || sel == kNodes) && nodesA > 0.9f;
        if (chosen) sk::slate::halo (g, c, 19.0f, col, 0.6f);
        g.setColour (kDark.withAlpha (0.9f)); g.fillEllipse (c.x - 8.5f, c.y - 8.5f, 17.0f, 17.0f);
        g.setColour (col); g.fillEllipse (c.x - 6.8f, c.y - 6.8f, 13.6f, 13.6f);
        g.setColour (kDark); g.setFont (mono (8.5f)); g.drawText (juce::String (n + 1), juce::Rectangle<float> (c.x - 7.0f, c.y - 6.0f, 14.0f, 12.0f), juce::Justification::centred, false);
        if (nodeFromLearn (n)) { g.setColour (kAutoCol.withAlpha (0.9f)); g.setFont (mono (7.5f)); g.drawText ("LEARN", juce::Rectangle<float> (c.x - 20.0f, c.y < r.getY() + 14.0f ? c.y + 9.0f : c.y - 19.0f, 40.0f, 10.0f), juce::Justification::centred, false); }
    }
    // the auto cuts: a square at the deepest each may cut, a white dot where it is now
    for (int h = 0; h < kHelpers; ++h)
    {
        if (! cutUsed (h)) continue;
        const float x = xOf (r, v[pCut (h, 0)]), y = yOf (r, juce::jmax (-kRange, (double) v[pCut (h, 2)])), yn = yOf (r, juce::jmax (-kRange, (double) w.helperGain[(size_t) h]));
        const bool chosen = tab == tAuto && h == selCut; const auto col = (autoOn && ! byp ? kAutoCol : kAutoCol.withSaturation (0.2f)).withMultipliedBrightness (autoA > 0.9f ? 1.0f : 0.62f).withMultipliedAlpha (autoOn ? 1.0f : 0.5f);
        if (chosen) sk::slate::halo (g, { x, y }, 20.0f, kAutoCol, 0.55f);
        if (autoOn && ! byp) { g.setColour (col.withMultipliedAlpha (0.8f)); g.drawLine (x, yn, x, y, 1.0f); }
        const juce::Rectangle<float> b (x - 9.5f, y - 7.5f, 19.0f, 15.0f);
        g.setColour (kDark.withAlpha (0.9f)); g.fillRoundedRectangle (b, 3.0f); g.setColour (col); g.fillRoundedRectangle (b.reduced (1.2f), 2.2f);
        g.setColour (juce::Colour (0xff06201c)); g.setFont (mono (8.5f)); g.drawText ("A" + juce::String (h + 1), b, juce::Justification::centred, false);
        if (autoOn && ! byp && y - yn > 11.0f) { g.setColour (juce::Colours::white); g.fillEllipse (x - 3.0f, yn - 3.0f, 6.0f, 6.0f); }
    }

    const auto line = scr.withTrimmedTop (scr.getHeight() - 18.0f).reduced (12.0f, 0.0f);
    const float cx = promptLine (g, line, mono (9.0f));
    g.setFont (mono (9.0f)); g.setColour (kText.withAlpha (0.85f));
    if (cx == line.getX()) g.drawFittedText (statusLine(), line.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    if (dark) sk::slate::cracks (g, scr);
}

// one line under the graph: what is chosen or open, in plain words
juce::String ChiselConsole::statusLine()
{
    if (bypassed()) return "BYPASSED: NOTHING HERE CHANGES THE SOUND.";
    const int tab = tabNow();
    if (tab == tLearn)
    {
        if (learning) return "LISTENING. PLAY THE SOUND.";
        if (! memo.empty()) return "LEARN IS WRITTEN OVER EACH NODE IT PLACED, UNTIL YOU MOVE IT. THE SQUARES ARE ITS AUTO CUTS.";
        return "DRAG A NODE TO SHAPE THE TONE. OR PRESS LISTEN AND LET CHISEL SUGGEST A FIX.";
    }
    if (tab == tAuto)
    {
        if (typed.getParam (pFixOn) < 0.5f && cutsUsed() > 0) return "THE AUTO CUTS ARE OFF: THEY STAY HERE BUT DO NOTHING.";
        if (! cutUsed (selCut)) return cutsUsed() > 0 ? "CLICK A SQUARE TO CHOOSE AN AUTO CUT." : "NO AUTO CUTS YET. LEARN ADDS THEM WHERE SOMETHING STICKS OUT NOW AND THEN.";
        return "A" + juce::String (selCut + 1) + " IS A CUT CHISEL ADDED. IT WORKS ONLY WHILE " + hz (typed.getParam (pCut (selCut, 0))) + " STICKS OUT. DRAG IT, OR REMOVE IT.";
    }
    if (tab == tLoud)
    {
        if (! loudOn()) return "OFF. SWITCH IT ON FOR A SECOND CURVE THAT TAKES OVER WHEN THE SOUND GETS LOUD.";
        return drawsLoud() ? "YOU ARE DRAWING THE LOUD CURVE: DRAG THE NODES TO THE TONE YOU WANT WHEN IT IS LOUD." : "YOU ARE DRAWING THE QUIET CURVE: YOUR NORMAL EQ.";
    }
    if (tab == tRoom) return typed.getParam (pCarveMode) > 1.5f ? "BLUE: WHAT THIS TRACK GIVES UP, SO THAT " + (roomNames().isNotEmpty() ? roomNames() : juce::String ("THE OTHER TRACK")) + " IS HEARD." : juce::String ("PICK A TRACK BELOW: THIS ONE THEN DIPS WHERE THAT ONE IS LOUD.");
    if (tab == tComp) return "THIS CURVE IS THE EQ. WHAT THE COMPRESSOR TAKES OFF IS IN ITS OWN METER BELOW.";
    if (typed.getParam (pEqOn) < 0.5f) return "THE EQ IS OFF: THE NODES AND THE LOW AND HIGH CUT DO NOTHING.";
    if (sel >= kNodes) return juce::String ("ALL NODES: THE CELLS MOVE THE SIX NODES ") + (typed.getParam (pAllMode) > 0.5f ? "TO THE SAME VALUES." : "TOGETHER.");
    const int m = movesOf (sel); const juce::String who = "NODE " + juce::String (sel + 1);
    if (m == mChase || m == mBoth)
        return ! canMove (sel, mChase) ? who + " IS SET TO CHASE, BUT ONLY A BELL OR A NOTCH CAN: IT STAYS PUT."
             : who + " CHASES: SET AT " + hz (typed.getParam (pF (sel))) + (haveView && view.trkOn[(size_t) sel] ? ", NOW AT " + hz (view.nodeF[(size_t) sel]) + ", " + signedDb (view.nodeG[(size_t) sel]) + "." : juce::String ("."));
    if (m == mLoudness && canMove (sel, mLoudness))
    {
        const float d = typed.getParam (pD (sel)) * 0.12f, off = haveView ? view.nodeOffset[(size_t) sel] : 0.0f;
        return who + " REACTS: UP TO " + juce::String (std::abs (d), 1) + (d < 0 ? " DB LESS" : " DB MORE") + " WHILE ITS OWN BAND IS OVER " + juce::String (juce::roundToInt (typed.getParam (pDT (sel)))) + " DB. NOW " + signedDb (off) + ".";
    }
    return who + " STAYS PUT. DRAG IT, OR SCROLL ON IT FOR ITS WIDTH (Q).";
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
            l.on = true; l.working = false;
            if (learning) { l.says = "HEARD " + juce::String (learner.heard(), 1) + " S"; l.working = true; break; }
            int n = 0; for (int k = 0; k < kNodes; ++k) if (nodeFromLearn (k)) ++n;
            int c = 0; for (int h = 0; h < kHelpers; ++h) if (cutUsed (h) && stillLearned (pCut (h, 2))) ++c;
            l.says = n + c > 0 ? juce::String (n) + (n == 1 ? " NODE, " : " NODES, ") + juce::String (c) + (c == 1 ? " CUT" : " CUTS") : juce::String (memo.empty() ? "START HERE" : "ALL MOVED");
            break;
        }
        case tEq:
        {
            float v[kNumParams]; valuesInto (v); Dsp::applyAll (v);
            int n = 0; for (int k = 0; k < kNodes; ++k) { const int ty = juce::roundToInt (v[pType (k)]); if (ty > tHighShelf || std::abs (v[pG (k)]) > 0.05f || std::abs (v[pD (k)]) > 0.5f) ++n; }
            const int cuts = (v[pHP] > 21.0f ? 1 : 0) + (v[pLP] < 19990.0f ? 1 : 0);
            l.on = v[pEqOn] > 0.5f; l.working = l.on && n + cuts > 0;
            l.says = ! l.on ? juce::String ("OFF") : n > 0 ? juce::String (n) + (n == 1 ? " NODE" : " NODES") : cuts > 0 ? (cuts == 2 ? "LOW, HIGH CUT" : v[pHP] > 21.0f ? "LOW CUT" : "HIGH CUT") : juce::String ("FLAT");
            break;
        }
        case tAuto:
        {
            const int n = cutsUsed(); float deep = 0.0f; if (haveView) for (float d : view.helperGain) deep = juce::jmin (deep, d);
            l.on = typed.getParam (pFixOn) > 0.5f; l.working = l.on && deep < -0.2f;
            l.says = n == 0 ? juce::String ("NONE YET") : ! l.on ? juce::String ("OFF") : l.working ? "NOW " + juce::String (deep, 1) + " DB" : juce::String (n) + (n == 1 ? " CUT, RESTS" : " CUTS, REST");
            break;
        }
        case tLoud:
        {
            l.on = loudOn(); const float m = haveView ? view.galeMorph : 0.0f; bool same = true; for (int k = 0; k < kNodes; ++k) same = same && sameLoud (k);
            l.working = l.on && ! same && m > 0.02f; l.says = ! l.on ? juce::String ("OFF") : same ? juce::String ("SAME CURVES") : juce::String (juce::roundToInt (m * 100.0f)) + "% LOUD";
            break;
        }
        case tRoom:
        {
            const int mode = juce::roundToInt (typed.getParam (pCarveMode)); const auto who = roomNames();
            const juce::String letter = juce::String::charToString ((juce::juce_wchar) ('A' + juce::jlimit (0, 7, juce::roundToInt (typed.getParam (pCarveSlot)))));
            float deep = 0.0f; if (haveView) for (float c : view.carveCut) deep = juce::jmax (deep, c);
            l.on = mode > 0; l.working = mode == 1 || (mode == 2 && deep > 0.2f);
            const auto& room = *typed.engineForUi().roomClient(); bool here = who.isEmpty(); for (int k = 0; k < RoomClient::kPartners; ++k) here = here || room.found (k);
            l.says = mode == 0 ? juce::String ("OFF") : mode == 1 ? "SENDS ON " + letter : ! here ? who + " IS GONE"
                   : l.working ? "-" + juce::String (deep, 1) + " DB" + (who.isNotEmpty() ? ", " + who : " ON " + letter) : who.isNotEmpty() ? who + " QUIET" : "HEARS " + letter;
            break;
        }
        default:
        {
            const float gr = haveView ? view.gr : 0.0f; l.on = typed.getParam (pCompOn) > 0.5f; l.working = l.on && gr > 0.1f;
            l.says = ! l.on ? juce::String ("OFF") : l.working ? "-" + juce::String (gr, 1) + " DB" : juce::String ("RESTS"); l.bar = l.on ? gr / 12.0f : 0.0f;
            break;
        }
    }
    if (byp && t != tLearn) { l.working = false; l.says = "BYPASSED"; l.bar = l.bar >= 0.0f ? 0.0f : -1.0f; }
    return l;
}
void ChiselConsole::flipTab (int t)
{
    switch (t)
    {
        case tEq:   flip (typed.info (pEqOn).id); break;
        case tAuto: flip (typed.info (pFixOn).id); break;
        case tLoud: setLoudOn (! loudOn()); openTab (tLoud); break;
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
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (nodeKeys[juce::jlimit (0, kNodes - 1, n)]->isShowing() ? (juce::Component*) nodeKeys[n] : (juce::Component*) this), [this, n] (int r) { if (r > 0) { typed.setParamFromUi (pType (n), (float) (r - 1)); repaint(); } });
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
    auto begin = [this] (bool m) { learner.reset(); learning = true; matching = m; learnNote = {}; repaint(); };
    if (which == 0)
    {
        if (! learning) { begin (false); return; }
        if (matching) return;                                                       // it is hearing the sound to change: the other key ends that
        learning = false;
        if (! ref) { learnNote = "Stopped. Nothing was changed."; return; }
        if (! learner.ready()) { learnNote = "Nothing heard. Press SET REFERENCE and play the sound you like."; return; }
        reference = learner; haveRef = true; learnNote = "Reference kept (" + juce::String (reference.heard(), 1) + " s). Now press MATCH TO IT and play your own sound.";
        return;
    }
    if (ref && ! learning) { if (haveRef) begin (true); else learnNote = "First press SET REFERENCE and play the sound you like."; return; }
    if (! learning || (ref && ! matching)) return;
    learning = false; matching = false;
    if (! learner.ready()) { learnNote = "Nothing heard. Press the key again and play the sound."; return; }
    const auto fit = ref ? learner.fitMatch (reference, 100.0f) : learner.fit (mode == 1, 100.0f);          // at full strength: Learn strength scales it
    if (! fit.ok) { learnNote = "Could not learn that. Try a longer piece."; return; }
    learnApply (fit, mode == 1, ref);
}
void ChiselConsole::learnApply (const Fit& fit, bool copy, bool match)
{
    memo.clear(); memoHeard = (float) learner.heard();
    for (int k = 0; k < kNodes; ++k)
    {
        const auto& nf = fit.node[k]; const bool along = loudOn() && sameLoud (k);
        writeLearned (pType (k), (float) tBell, false); writeLearned (pD (k), 0.0f, false); writeLearned (pF (k), nf.f, false); writeLearned (pQ (k), nf.q, false);
        writeLearned (pTrk (k), typed.getParam (pLearnFollow) > 0.5f && nf.used ? 1.0f : 0.0f, false);
        writeLearned (pG (k), nf.used ? nf.g : 0.0f, true); if (along) writeLearned (pGaleG0 + k, nf.used ? nf.g : 0.0f, true);
    }
    if (! copy) writeLearned (pHP, fit.hp, false);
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
    const auto in = r.reduced (10.0f, 6.0f); const float lh = (in.getHeight() - (learning ? 6.0f : 0.0f)) / 4.0f;
    auto put = [&] (int i, const juce::String& a, const juce::String& b, juce::Colour c, float x = 18.0f)
    {
        const auto l = in.withTrimmedTop (lh * (float) i).withHeight (lh);
        g.setFont (mono (9.0f)); g.setColour (lit); g.drawText (a, l.withWidth (x), juce::Justification::centredLeft, false);
        g.setColour (c); g.drawFittedText (b, l.withTrimmedLeft (x).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    };
    if (learning)
    {
        put (0, {}, "LISTENING  " + juce::String (learner.heard(), 1) + " S", lit, 0.0f);
        put (1, {}, mode == 2 && ! matching ? "PLAY THE SOUND YOU LIKE, THEN PRESS KEEP IT." : "PLAY THE SOUND, THEN PRESS APPLY.", kText, 0.0f);
        put (2, {}, "FIVE SECONDS OR MORE IS BEST. SILENCE DOES NOT COUNT.", kTextDim, 0.0f);
        const auto bar = juce::Rectangle<float> (in.getX(), in.getBottom() - 4.0f, in.getWidth(), 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f)); g.fillRect (bar); g.setColour (lit); g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, (haveView ? view.inLevel : 0.0f) * 2.0f)));
        return;
    }
    if (learnNote.isNotEmpty()) { g.setFont (mono (9.0f)); g.setColour (kText); g.drawFittedText (learnNote.toUpperCase(), in.toNearestInt(), juce::Justification::centredLeft, 3, 1.0f); return; }
    if (! memo.empty())
    {
        const auto n = juce::StringArray::fromTokens (memoNote, ",", "");
        put (0, {}, "IT HEARD " + juce::String (memoHeard, 1) + " S AND SET:", kText, 0.0f);
        put (1, n[0], n[0] == "1" ? "NODE, FOR WHAT ALWAYS STICKS OUT" : "NODES, FOR WHAT ALWAYS STICKS OUT", kText);
        put (2, n[1], n[1] == "1" ? "AUTO CUT, FOR WHAT COMES AND GOES" : "AUTO CUTS, FOR WHAT COMES AND GOES", kText);
        juce::String t; if (n[2].getIntValue() > 21) t << "LOW CUT " << n[2] << " HZ   "; if (n[3].isNotEmpty()) t << "COMP " << n[3] << ":1"; else t << "THE COMPRESSOR IS LEFT ALONE";
        put (3, "+", t, kTextDim); return;
    }
    static const char* const t[3][4] = { { "PRESS LISTEN AND PLAY THE SOUND.", "PRESS APPLY.", "ALL IT ADDS SHOWS ON THE GRAPH:", "NODES 1 TO 6, AND AUTO CUTS A1 TO A8." },
                                         { "PRESS LISTEN AND PLAY THE SOUND TO COPY.", "PRESS APPLY: THE NODES TAKE ITS TONE.", "PUT THE SAME SETTINGS ON OTHER SOUNDS.", "" },
                                         { "PRESS SET REFERENCE, PLAY THE SOUND YOU LIKE, PRESS KEEP IT.", "PRESS MATCH TO IT AND PLAY YOUR OWN SOUND.", "PRESS APPLY.", "" } };
    for (int i = 0; i < 4; ++i) put (i, i < 3 ? juce::String (i + 1) : juce::String(), t[mode][i], i < 3 ? kText : kTextDim);
}

//==============================================================================
// AUTO CUTS: one glass for each
void ChiselConsole::drawSlot (juce::Graphics& g, juce::Rectangle<float> r, int h)
{
    const auto in = r.reduced (7.0f, 4.0f);
    if (! cutUsed (h)) { g.setColour (kTextDim.withAlpha (0.45f)); g.setFont (mono (8.5f)); g.drawText ("A" + juce::String (h + 1) + "  EMPTY", in, juce::Justification::centred, false); return; }
    const bool on = typed.getParam (pFixOn) > 0.5f && ! bypassed(); const float deep = -typed.getParam (pCut (h, 2)), now = haveView && on ? juce::jmax (0.0f, -view.helperGain[(size_t) h]) : 0.0f;
    if (h == selCut) { g.setColour (kAutoCol.withAlpha (0.10f)); g.fillRect (r); g.setColour (kAutoCol); g.drawRoundedRectangle (r.reduced (1.0f), 7.0f, 1.3f); }
    g.setFont (mono (9.0f)); g.setColour (kAutoCol.withAlpha (on ? 1.0f : 0.5f)); g.drawText ("A" + juce::String (h + 1), in.withHeight (12.0f), juce::Justification::centredLeft, false);
    g.setColour (kText); g.drawText (hz (typed.getParam (pCut (h, 0))), in.withHeight (12.0f), juce::Justification::centredRight, false);
    g.setFont (mono (8.0f, false)); g.setColour (kTextDim); g.drawText (on ? "NOW " + juce::String (now, 1) + " OF " + juce::String (deep, 1) + " DB" : "OFF, UP TO " + juce::String (deep, 1) + " DB", in.withTrimmedTop (13.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    const auto bar = in.withTrimmedTop (in.getHeight() - 5.0f).withHeight (3.0f); g.setColour (juce::Colours::white.withAlpha (0.12f)); g.fillRect (bar);
    g.setColour (kAutoCol); g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, now / juce::jmax (0.5f, deep))));
}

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
    if (k >= kNodes) { for (int n = 0; n < kNodes; ++n) if (canMove (n, m)) setMoves (n, m); return; }
    const float loud = typed.getParam (pD (k));
    if (std::abs (loud) > 0.5f) keptLoudness[k] = loud;
    const float want = m != mLoudness ? 0.0f : (std::abs (loud) > 0.5f ? loud : (std::abs (keptLoudness[k]) > 0.5f ? keptLoudness[k] : -50.0f));     // -50: up to 6 dB less when its band is loud
    if (want != loud) typed.setParamFromUi (pD (k), want);
    if ((typed.getParam (pTrk (k)) > 0.5f) != (m == mChase)) typed.setParamFromUi (pTrk (k), m == mChase ? 1.0f : 0.0f);
    repaint();
}
juce::String ChiselConsole::movesNote()
{
    const int m = movesOf (sel);
    if (m == mMixed) return "The six nodes do not all do the same. A key here sets them all.";
    if (m == mChase || m == mBoth) return "It hunts the peak it cuts, or the dip it fills, near where you set it. For a ring or a whistle that changes pitch.";
    if (m == mLoudness) return "Its gain follows how loud its own band is. For harshness or mud that only comes with the loud parts.";
    return "It stays where you set it. For normal tone shaping.";
}
void ChiselConsole::drawBands (juce::Graphics& g, juce::Rectangle<float> r)
{
        const auto lit = dark ? sk::slate::emberHi : kLit;
        const int nb = juce::jmax (1, haveView ? view.mbBands : (juce::roundToInt (typed.getParam (pMbMode)) == 1 ? 3 : juce::roundToInt (typed.getParam (pMbMode)) == 2 ? 4 : 1));
        const double xf[3] = { (double) typed.getParam (pMbX0), (double) juce::jmax (typed.getParam (pMbX0) * 1.25f, typed.getParam (pMbX1)), 0.0 };
        const double x3 = juce::jmax (xf[1] * 1.25, (double) typed.getParam (pMbX2));
        const bool small = r.getHeight() < 140.0f;
        const auto in = r.reduced (14.0f, small ? 24.0f : 26.0f).withTrimmedBottom (small ? 2.0f : 0.0f);
        auto fx = [&] (double f) { return in.getX() + in.getWidth() * (float) (std::log (juce::jlimit (20.0, 20000.0, f) / 20.0) / std::log (1000.0)); };
        g.setColour (kText); g.setFont (mono (small ? 9.5f : 11.0f)); g.drawText (juce::String (small ? ">> BANDS . WHAT EACH BAND TAKES OFF" : ">> BANDS . CROSSOVERS AND WHAT EACH BAND TAKES OFF") + (typed.getParam (pMbMode) > 0.5f ? "" : "  (1 BAND: THE SINGLE COMPRESSOR IS ON)"), r.withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
        for (double f : { 100.0, 1000.0, 10000.0 }) { g.setColour (kTextDim.withAlpha (0.25f)); g.drawVerticalLine ((int) fx (f), in.getY(), in.getBottom()); g.setFont (mono (8.5f)); g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f), juce::Rectangle<float> (fx (f) + 2.0f, in.getBottom() - 12.0f, 40.0f, 12.0f), juce::Justification::centredLeft, false); }
        if (nb < 2)                                                                       // 1 band: the whole axis is one band, showing what the single compressor takes off
        {
            const float gr = haveView ? view.gr : 0.0f, x0 = fx (20.0), x1 = fx (20000.0), h = in.getHeight() * juce::jlimit (0.0f, 1.0f, gr / 18.0f);
            g.setColour (lit.withAlpha (0.10f)); g.fillRect (x0 + 1.0f, in.getY(), x1 - x0 - 2.0f, in.getHeight());
            g.setColour (lit.withAlpha (0.55f)); g.fillRect (x0 + 1.0f, in.getY(), x1 - x0 - 2.0f, h);
            g.setColour (kText); g.setFont (mono (10.0f)); g.drawText ("B1" + (haveView ? "  -" + juce::String (gr, 1) + " dB" : juce::String()), juce::Rectangle<float> (x0 + 6.0f, in.getY() + 4.0f, x1 - x0 - 8.0f, 14.0f), juce::Justification::centred, false);
            return;
        }
        double edge[5] = { 20.0, xf[0], xf[1], x3, 20000.0 };
        if (nb == 3) { edge[3] = 20000.0; }
        for (int b = 0; b < nb; ++b)
        {
            const double lo = edge[b], hi = nb == 3 && b == 2 ? 20000.0 : edge[b + 1];
            const float x0 = fx (lo), x1 = fx (hi), gr = haveView ? view.mbGr[(size_t) b] : 0.0f;
            const float h = in.getHeight() * juce::jlimit (0.0f, 1.0f, gr / 18.0f);
            g.setColour (lit.withAlpha (0.10f)); g.fillRect (x0 + 1.0f, in.getY(), x1 - x0 - 2.0f, in.getHeight());
            g.setColour (lit.withAlpha (0.55f)); g.fillRect (x0 + 1.0f, in.getY(), x1 - x0 - 2.0f, h);
            g.setColour (kText); g.setFont (mono (10.0f)); g.drawText ("B" + juce::String (b + 1) + (haveView ? "  -" + juce::String (gr, 1) + " dB" : ""), juce::Rectangle<float> (x0 + 6.0f, in.getY() + 4.0f, x1 - x0 - 8.0f, 14.0f), juce::Justification::centredLeft, false);
        }
}

//==============================================================================
// THE LOUD EQ. Its parameters start at 0 dB, so turning it up on its own used to flatten the EQ when the sound got loud. Now this window makes the loud curve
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
// the two cells that change with MOVES keep the right tip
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

void ChiselConsole::refreshTips()
{
    const int now = getPage() * 100000 + sel * 1000 + selCut * 100 + movesOf (sel) * 2 + (drawsLoud() ? 1 : 0);
    if (now == tipState) return;
    tipState = now;
    for (auto& c : nodeCells)
        if (const int i = c.first->paramIndex(); i >= 0)
        {
            c.first->setTooltip (typed.paramHelp (i) + " Drag up and down; double-click resets; right-click locks it from RND.");
            sk::help::setTipTitle (*c.first, juce::String (typed.info (i).name));
        }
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
    if (getPage() != lastPage)
    {
        lastPage = getPage(); if (const int t = tabOfPage (lastPage); t >= 0) { if (t != lastTab) { lastTab = t; setProp ("tab", t); } if (t == tLoud) loudView = true; }
        nameBox.reset(); repaint();
    }
    readMemo(); applyStrength();
    if (galeListening)
    {
        ++galeTicks;
        if (fresh && view.galeLevelDb > -70.0f) galeHeard.push_back (view.galeLevelDb);
        say (galeAutoKey, "LISTENING " + juce::String ((float) galeTicks / 30.0f, 1) + " S. PRESS WHEN DONE");
        if (galeTicks >= 15 * 30) galeFinish();
    }
    else if (galeShow > 0 && --galeShow == 0) say (galeAutoKey, "SET THE MARKS FROM THE SOUND");
    if (learning && fresh) learner.feed (view.specLearn, view.inLevel, 1.0 / 30.0);
    if (const int pi = typed.getPresetIndex(); pi != lastPreset)                                // another preset: the note of a Loud EQ turned off belongs to the old one
    {
        if (lastPreset != -99) { typed.state->state.removeProperty ("loudOff", nullptr); typed.state->state.removeProperty ("loudAmount", nullptr); }
        lastPreset = pi;
    }
    for (int t = 0; t < kTabCount; ++t)
    {
        auto l = lampOf (t); auto& o = lamp[t];
        if (l.on != o.on || l.working != o.working || l.says != o.says || l.bar != o.bar) { o = l; if (tabKeys[t] != nullptr) tabKeys[t]->repaint(); }
        if (t != tLearn) say (tabSwitch[t], l.on ? "ON" : "OFF");
    }
    const int mode = juce::roundToInt (typed.getParam (pLearnMode));
    say (learnKeys[0], mode == 2 ? (learning && ! matching ? "KEEP IT" : "SET REFERENCE") : (learning ? "STOP" : "LISTEN"));
    say (learnKeys[1], mode == 2 && ! (learning && matching) ? "MATCH TO IT" : "APPLY");
    const bool curves = loudOn() && tabNow() == tLoud && isTab (getPage());
    for (auto* c : curveKey) if (c != nullptr && c->isVisible() != curves) c->setVisible (curves);
    say (roomKey, roomNames().isNotEmpty() ? roomNames() : juce::String ("PICK A TRACK"));
    if (nameKey != nullptr) { auto n = prop ("roomName").toString(); if (n.isEmpty()) n = typed.engineForUi().roomClient()->myName(); say (nameKey, n.isNotEmpty() ? n.toUpperCase() : juce::String ("TYPE A NAME")); }
    for (int n = 0; n < kNodes; ++n) say (nodeKeys[n], juce::String (n + 1) + "  " + juce::String (kTypeNames[juce::jlimit (0, 5, juce::roundToInt (typed.getParam (pType (n))))]).toUpperCase());
    refreshTips();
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

ChiselConsole::~ChiselConsole() {}

//==============================================================================
ChiselConsole::ChiselConsole (ChiselProcessor& p) : Console (p, "Chisel", "EQ . compressor . learn", kW, kH), typed (p)
{
    tabPages = { pgLearn, pgEq, pgAuto, pgLoud, pgRoom, pgComp };
    footFaders (-1, pOutput);                                                       // the foot of every page: Makeup and Output
    {
        auto f = std::make_unique<Fader> (p, pMakeup, "MAKEUP"); f->foot = true; f->labelW = 58.0f; f->setBounds (32, 552, 380, 32);
        addAndMakeVisible (*f); faders.push_back (std::move (f));
    }
    pageKey1.isOn = [this] { return isTab (getPage()) || getPage() == pgBig; }; pageKey1.onClick = [this] { setPage (pageOfTab (lastTab)); };
    pageKey1.setTooltip ("The main page: the graph, and a tab for each thing that can change the sound.");
    pageKey2.setTooltip ("The EXTRAS page: the speakers of a surround track, and how the analyzer draws.");
    thirdPageKey ("BANDS", "The BANDS page, the multiband compressor: 3 or 4 bands, each with its own threshold, ratio, attack, release and gain.");
    readMemo();
    buildMain (p); buildTabs(); buildExtras(); buildBands();
    beginPage (0);
    // a new Chisel opens on Learn, a session on the tab it was left on
    lastTab = juce::jlimit (0, kTabCount - 1, (int) prop ("tab", 0)); setPage (pageOfTab (lastTab));
    for (int t = 0; t < kTabCount; ++t) lamp[t] = lampOf (t);
    const juce::Colour deep (0xff2a2114);                                      // lit keys in the light skin: dark words on the warm cap
    for (auto& k : keys) k->litInk = deep;
    for (auto* k : { &prevKey, &nextKey, &randKey, &pageKey1, &pageKey2, &binKey, &skinKey, &bypassKey }) k->litInk = deep;
    bandPage = pgEq; bandTop = 410.0f;                                         // the other tabs' plates hold only their panel
    enable3D (ChiselAssets::getNamedResource, "Chisel");                       // the 3D look: a plate for every tab and page in Assets/
}

// the graph with the cells of the chosen node (or auto cut) round it, the node keys and the strip: on all six tabs
void ChiselConsole::buildMain (ChiselProcessor& p)
{
    beginPage (kTabs);
    const juce::Rectangle<int> G (30, 72, 840, 256); const auto P = padRect (G);
    panel ({ 20, 64, 860, 300 });
    specScreen = glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawGraph (g, pad.reduced (1.5f)); });
    auto cutTab = [this] { return getPage() == pgAuto; };
    auto aside = [this] { return getPage() == pgRoom || getPage() == pgComp || getPage() == pgLearn; };            // tabs that are not about one node: its cells step back (they still work)
    auto hasGain = [this] { return sel >= kNodes || juce::roundToInt (typed.getParam (pType (sel))) <= tHighShelf; };      // a notch and the cuts have no gain
    auto* what = actionCell (cellRect (G, false, 0), {},
        [this, cutTab] { return cutTab() ? "A" + juce::String (selCut + 1) : sel < kNodes ? juce::String (sel + 1) + " " + juce::String (kTypeNames[juce::jlimit (0, 5, juce::roundToInt (typed.getParam (pType (sel))))]).toUpperCase() : juce::String ("ALL"); },
        [this, cutTab] { return cutTab() ? juce::String (cutUsed (selCut) ? "CHISEL ADDED IT" : "EMPTY") : sel < kNodes ? juce::String ("CLICK: CHANGE") : juce::String (typed.getParam (pAllMode) > 0.5f ? "ABSOLUTE" : "ADD"); },
        [] { return false; },
        [this, cutTab] { if (cutTab()) return; if (sel < kNodes) typeMenu (sel); else typed.setParamFromUi (pAllMode, typed.getParam (pAllMode) > 0.5f ? 0.0f : 1.0f); },
        "The chosen node and what kind it is (Bell, Low Shelf, High Shelf, Notch, Low Cut, High Cut): click to choose. With ALL NODES chosen, click to switch between Add (the six nodes move together) and Absolute (all six get the same Q and the same Reacts). On the Auto cuts tab: the chosen auto cut.");
    glassCells.back().top = [cutTab] { return juce::String (cutTab() ? "AUTO CUT" : "NODE"); }; glassCells.back().grey = aside; juce::ignoreUnused (what);
    auto cell = [this] (juce::Rectangle<int> r, std::function<juce::String()> top, std::function<int()> param, std::function<bool()> grey)
    {
        auto* h = valueCell (r, {}, std::move (param), std::move (grey)); glassCells.back().top = std::move (top);
        nodeCells.push_back ({ h, 0 }); return h;
    };
    auto noCut = [this, cutTab] { return cutTab() && ! cutUsed (selCut); };
    cell (cellRect (G, false, 1), [] { return juce::String ("FREQ"); }, [this, cutTab] { return cutTab() ? pCut (selCut, 0) : sel < kNodes ? pF (sel) : (int) pAllF; }, [aside, noCut] { return aside() || noCut(); });
    auto* gain = cell (cellRect (G, false, 2), [this, cutTab] { return juce::String (cutTab() ? "DEEPEST CUT" : loudOn() && sel < kNodes && getPage() == pgLoud ? (drawsLoud() ? "LOUD GAIN" : "QUIET GAIN") : "GAIN"); },
                       [this, cutTab] { return cutTab() ? pCut (selCut, 2) : sel < kNodes ? gainOf (sel) : (int) pAllG; }, [aside, hasGain, noCut, cutTab] { return aside() || noCut() || (! cutTab() && ! hasGain()); });
    {   // the loud gain moves along while nobody has shaped it
        auto down = gain->onDown, drag = gain->onDrag, up = gain->onUp, dbl = gain->onDouble; auto wheel = gain->onWheel;
        auto along = [this] { if (gainPair != nullptr) gainPair->setValueNotifyingHost (gainPair->convertTo0to1 (typed.getParam (pG (sel)))); };
        auto once = [this, cutTab] (std::function<void()> f) { const int k = sel; auto* q = cutTab() ? nullptr : pairOf (k); f(); if (q != nullptr) typed.setParamFromUi (pGaleG0 + k, typed.getParam (pG (k))); };
        gain->onDown = [this, down, cutTab] (const juce::MouseEvent& ev) { gainPair = cutTab() ? nullptr : pairOf (sel); if (gainPair != nullptr) gainPair->beginChangeGesture(); down (ev); };
        gain->onDrag = [drag, along] (const juce::MouseEvent& ev) { drag (ev); along(); };
        gain->onUp = [this, up] (const juce::MouseEvent& ev) { up (ev); if (gainPair != nullptr) gainPair->endChangeGesture(); gainPair = nullptr; };
        gain->onDouble = [once, dbl] (const juce::MouseEvent& ev) { once ([&] { dbl (ev); }); };
        gain->onWheel = [once, wheel] (const juce::MouseEvent& ev, float dy) { once ([&] { wheel (ev, dy); }); };
    }
    cell (cellRect (G, true, 0), [] { return juce::String ("Q"); }, [this, cutTab] { return cutTab() ? pCut (selCut, 1) : sel < kNodes ? pQ (sel) : (int) pAllQ; }, [aside, noCut] { return aside() || noCut(); });
    cell (cellRect (G, true, 1), [cutTab] { return juce::String (cutTab() ? "CUTTING NOW" : "REACTS"); }, [this, cutTab] { return cutTab() ? -1 : sel < kNodes ? pD (sel) : (int) pAllD; }, [aside, hasGain, noCut, cutTab] { return aside() || noCut() || (! cutTab() && ! hasGain()); });
    {
        auto& c = glassCells.back();                                               // Reacts in dB: how much its gain may move when its band is loud
        c.big = [this, cutTab] { if (cutTab()) return cutUsed (selCut) ? juce::String (haveView ? view.helperGain[(size_t) selCut] : 0.0f, 1) + " DB" : juce::String ("--"); const float d = typed.getParam (sel < kNodes ? pD (sel) : (int) pAllD); return std::abs (d) < 0.5f ? juce::String ("OFF") : signedDb (d * 0.12f); };
        c.gauge = [this, cutTab] { return cutTab() ? (haveView && cutUsed (selCut) ? view.helperGain[(size_t) selCut] / juce::jmin (-0.5f, typed.getParam (pCut (selCut, 2))) : 0.0f) : normOf (sel < kNodes ? pD (sel) : (int) pAllD); };
    }
    cell (cellRect (G, true, 2), [cutTab] { return juce::String (cutTab() ? "" : "REACTS ABOVE"); }, [this, cutTab] { return cutTab() ? -1 : sel < kNodes ? pDT (sel) : (int) pAllDT; },
          [this, hasGain, aside] { return aside() || ! hasGain() || (sel < kNodes && std::abs (typed.getParam (pD (sel))) < 0.5f); });
    {
        auto& c = glassCells.back(); auto big = c.big; auto gauge = c.gauge; auto grey = c.grey;
        c.big = [this, cutTab, big] { return cutTab() ? juce::String (cutUsed (selCut) ? "REMOVE" : "") : big(); };
        c.gauge = [cutTab, gauge] { return cutTab() ? 0.0f : gauge(); }; c.grey = [this, cutTab, grey] { return cutTab() ? ! cutUsed (selCut) : grey(); };
        auto* h = nodeCells.back().first; auto up = h->onUp;                          // on the Auto cuts tab this cell removes the chosen cut
        h->onUp = [this, h, up, cutTab] (const juce::MouseEvent& e) { if (cutTab()) { if (h->getLocalBounds().contains (e.getPosition())) removeCut (selCut); } else up (e); };
    }
    specHit = std::make_unique<SpecHit> (*this, p); specHit->setBounds (P); addAndMakeVisible (*specHit); reg (*specHit);
    key ("EXPAND", { P.getRight() - 78, P.getY() + 4, 70, 20 }, 8.5f, [] { return false; }, [this] { setPage (pgBig); }, "Make the graph fill the window, so the nodes are easier to drag.");
    curveKey[0] = key ("QUIET", { P.getX() + 8, P.getY() + 4, 58, 20 }, 8.5f, [this] { return ! loudView; }, [this] { loudView = false; repaint(); }, "The nodes draw the QUIET curve (blue): your normal EQ. A node you have not shaped on the LOUD curve moves there too.");
    curveKey[1] = key ("LOUD", { P.getX() + 70, P.getY() + 4, 58, 20 }, 8.5f, [this] { return loudView; }, [this] { loudView = true; if (sel >= kNodes) selectNode (0); repaint(); }, "The nodes draw the LOUD curve (orange): the tone you want when the sound is loud. Double-click a node to put it back on the quiet curve.");
    for (int n = 0; n < kNodes; ++n)
        nodeKeys[n] = key (juce::String (n + 1), { 30 + n * 126, 334, 122, 24 }, 8.5f, [this, n, cutTab] { return sel == n && ! cutTab(); }, [this, n, cutTab] { selectNode (n); if (cutTab()) openTab (tEq); }, "Choose this node: it shows in the cells on the glass. Or click its dot on the graph; click it again to choose what kind of node it is.");
    key ("ALL NODES", { 786, 334, 84, 24 }, 8.5f, [this, cutTab] { return sel == kNodes && ! cutTab(); }, [this, cutTab] { selectNode (kNodes); if (cutTab()) openTab (tEq); }, "The cells move the six nodes as one: on top of each node, or the same value on every node.");

    // the strip: six tabs, each with its switch
    panel ({ 20, 368, 860, 40 }, true);
    static const char* const nm[kTabCount] = { "LEARN", "EQ", "AUTO CUTS", "LOUD EQ", "MAKE ROOM", "COMP" };
    static const char* const tip[kTabCount] = {
        "Learn: play a sound and Chisel suggests an EQ, auto cuts and a compressor for it. All it adds shows on the graph, and Undo takes it back.",
        "The EQ: what the chosen node does by itself, the low and the high cut, and what the EQ works on.",
        "Auto cuts: the cuts Chisel added when you pressed Learn. Each works only while its spot sticks out. They are the squares A1 to A8 on the graph.",
        "Loud EQ: a second curve for when the sound is loud. The EQ slides from one to the other with the level.",
        "Make room: pick another track, and this one dips where that one is loud.",
        "The compressor. The small meter shows what it takes off, on every tab." };
    static const char* const swTip[kTabCount] = { "", "The EQ on or off: the nodes and the low and high cut.", "The auto cuts on or off. Off keeps them where they are.", "The Loud EQ on or off. On: the loud curve starts as a copy of your EQ, so nothing changes until you shape it.",
        "Make room on or off.", "The compressor on or off." };
    for (int t = 0; t < kTabCount; ++t)
    {
        const int x = 26 + t * 142 + (t == 0 ? 0 : 0);
        auto k = std::make_unique<TabKey> (*this, t, nm[t]); auto* kp = k.get();
        kp->isOn = [this, t] { return tabOfPage (getPage()) == t; }; kp->onClick = [this, t] { openTab (t); }; kp->setTooltip (tip[t]); sk::help::setTipTitle (*kp, nm[t]);
        kp->setBounds (x, 372, t == 0 ? 136 : 104, 33); addAndMakeVisible (*kp); reg (*kp); keys.push_back (std::move (k)); tabKeys[t] = kp;
        if (t == 0) continue;
        tabSwitch[t] = key ("OFF", { x + 104, 372, 33, 33 }, 8.0f, [this, t] { return lamp[t].on; }, [this, t] { flipTab (t); }, swTip[t]);
        tabSwitch[t]->lit = kOnCol;
    }

    // the graph alone, filling the window
    beginPage (pgBig);
    const juce::Rectangle<int> B (20, 64, 860, 476);
    screen (B, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawGraph (g, r); });
    bigHit = std::make_unique<SpecHit> (*this, p); bigHit->setBounds (B); addAndMakeVisible (*bigHit); reg (*bigHit);
    key ("BACK", { B.getRight() - 78, B.getY() + 4, 70, 20 }, 8.5f, [] { return true; }, [this] { setPage (pageOfTab (lastTab)); }, "Back to the main page.");
}

void ChiselConsole::buildTabs()
{
    const juce::Rectangle<float> box (20, 412, 860, 130); const int Y = 420;
    // LEARN
    beginPage (pgLearn); panel (box);
    choiceKeys (pLearnMode, { "FIX THIS SOUND", "COPY A SOUND", "MATCH A REFERENCE" }, { 30, Y, 150, 34 }, 0, 40, 9.0f);
    screen ({ 188, Y, 344, 74 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawLearn (g, r); });
    learnKeys[0] = key ("LISTEN", { 188, Y + 80, 170, 34 }, 11.0f, [this] { return learning && ! matching; }, [this] { learnPress (0); }, "Press it and play the sound. While it listens, press it again to stop without changing anything. For Match a reference: it hears the sound you like; press again to keep it.");
    learnKeys[1] = key ("APPLY", { 362, Y + 80, 170, 34 }, 11.0f, [this] { return learning && matching; }, [this] { learnPress (1); }, "Ends the listening and sets the EQ, the auto cuts and the compressor from what it heard. For Match a reference: press MATCH TO IT, play your own sound, then APPLY.");
    learnKeys[1]->enabledIf = [this] { const bool ref = typed.getParam (pLearnMode) > 1.5f; return ref ? (learning ? matching : haveRef) : learning; };
    dial (pLearnAmt, "Strength", { 542, Y + 6, 78, 100 })->greyOn = [this] { return memo.empty(); };
    key ("UNDO WHAT LEARN DID", { 630, Y, 240, 30 }, 9.0f, [] { return false; }, [this] { learnUndo(); }, "Takes back what Learn set. Anything you moved yourself since then stays. It still works after the window or the session was closed.")->enabledIf = [this] { return ! memo.empty(); };
    label ("LEARN MAY ALSO", { 632, Y + 36, 200, 12 });
    key ("SET THE COMPRESSOR", { 630, Y + 51, 240, 28 }, 9.0f, [this] { return (bool) prop ("learnComp", true); }, [this] { setProp ("learnComp", ! (bool) prop ("learnComp", true)); repaint(); }, "On: Learn also sets the compressor's threshold and ratio and turns it on. Off: it leaves the compressor alone.");
    toggleKey (pLearnFollow, "LET ITS NODES CHASE", { 630, Y + 85, 240, 28 }, 9.0f);

    // EQ
    beginPage (pgEq); panel (box);
    note ({ 32, Y - 1, 270, 13 }, 9.5f, [this] { return sel < kNodes ? "WHAT MOVES NODE " + juce::String (sel + 1) + "?" : juce::String ("WHAT MOVES THE SIX NODES?"); });
    static const char* const mv[3] = { "STAYS PUT", "REACTS", "CHASES" };
    static const char* const mvTip[3] = { "The node stays where you set it. For normal tone shaping.", "The node's gain follows how loud its own band is (Reacts and Reacts above, on the glass). For harshness or mud that comes with the loud parts.", "The node hunts the peak it cuts or the dip it fills. For a ring or a whistle that changes pitch. Bells and notches only." };
    for (int i = 0; i < 3; ++i)
    {
        auto* k = key (mv[i], { 30 + i * 92, Y + 17, 88, 28 }, 8.5f, [this, i] { const int m = movesOf (sel); return m == i || (m == mBoth && i > 0); }, [this, i] { setMoves (sel, i); }, mvTip[i]);
        k->enabledIf = [this, i] { if (sel < kNodes) return canMove (sel, i); for (int n = 0; n < kNodes; ++n) if (canMove (n, i)) return true; return false; };
    }
    note ({ 32, Y + 52, 272, 46 }, 8.5f, [this] { return movesNote(); }, true);
    {
        auto any = [this] (int m) { for (int k = 0; k < kNodes; ++k) { const int n = movesOf (k); if (n == m || n == mBoth) return true; } return false; };
        dial (pDynAtk, "React in", { 312, Y + 2, 70, 92 })->greyOn = [any] { return ! any (mLoudness); }; dial (pDynRel, "Let go", { 382, Y + 2, 70, 92 })->greyOn = [any] { return ! any (mLoudness); };
        dial (pTrkRange, "Range", { 452, Y + 2, 70, 92 })->greyOn = [any] { return ! any (mChase); }; dial (pTrkSpeed, "Speed", { 522, Y + 2, 70, 92 })->greyOn = [any] { return ! any (mChase); };
        label ("REACT: ALL NODES", { 312, Y + 99, 140, 12 }, false, juce::Justification::centred); label ("CHASE: ALL NODES", { 452, Y + 99, 140, 12 }, false, juce::Justification::centred);
    }
    {
        auto cut = [this] (int p, const char* t, int i, std::function<juce::String()> say = {}) { auto* f = fader (p, t, { 594, 418 + 22 * i, 276, 20 }, 78.0f); f->pillW = 62.0f; f->pillText = std::move (say); };
        cut (pHP, "LOW CUT", 0, [this] { const float f = typed.getParam (pHP); return f > 21.0f ? juce::String (juce::roundToInt (f)) + " Hz" : juce::String ("Off"); }); cut (pHPRes, "LOW CUT RING", 1);
        cut (pLP, "HIGH CUT", 2, [this] { const float f = typed.getParam (pLP); return f < 19990.0f ? juce::String (juce::roundToInt (f)) + " Hz" : juce::String ("Off"); }); cut (pLPRes, "HIGH CUT RING", 3);
        label ("WORKS ON", { 606, 516, 62, 12 }); choiceKeys (pEqMode, { "STEREO", "MIDDLE", "SIDES" }, { 670, 509, 65, 26 }, 68, 0, 8.5f);
    }

    // AUTO CUTS
    beginPage (pgAuto); panel (box);
    label ("ADDED BY LEARN. EACH WORKS ONLY WHILE ITS SPOT STICKS OUT.", { 32, Y - 1, 540, 12 });
    for (int h = 0; h < kHelpers; ++h)
    {
        const juce::Rectangle<int> b (30 + (h % 4) * 134, Y + 17 + (h / 4) * 50, 130, 46);
        screen (b, [this, h] (juce::Graphics& g, juce::Rectangle<float> r) { drawSlot (g, r, h); });
        auto* hit = glassHit (b); hit->onDown = [this, h] (const juce::MouseEvent&) { selectCut (h); }; hit->setTooltip ("Auto cut A" + juce::String (h + 1) + ": click to choose it. Its frequency, its deepest cut and its Q are in the cells round the graph; REMOVE is there too.");
    }
    dial (pFixFollow, "Strength", { 568, Y + 8, 78, 100 });
    key ("REMOVE ALL", { 656, Y, 214, 28 }, 9.0f, [] { return false; }, [this] { for (int h = 0; h < kHelpers; ++h) removeCut (h); repaint(); }, "Takes every auto cut away. Learn can place new ones.")->enabledIf = [this] { return cutsUsed() > 0; };
    key ("LEARN AGAIN", { 656, Y + 34, 214, 28 }, 9.0f, [] { return false; }, [this] { openTab (tLearn); }, "Opens the Learn tab.");
    note ({ 658, Y + 70, 212, 24 }, 8.5f, [this] { return typed.getParam (pFixMode) > 0.5f ? juce::String ("These follow a recorded timeline, not the sound.") : juce::String ("You choose the spot: use a node that reacts. Chisel finds it: auto cuts."); }, true);
    key ("FOLLOW THE SOUND AGAIN", { 656, Y + 94, 214, 20 }, 8.0f, [] { return false; }, [this] { typed.setParamFromUi (pFixMode, 0.0f); typed.setParamFromUi (pFixRec, 0.0f); }, "This session's auto cuts play back a recorded timeline. Click to let them follow the sound as it is now.")->enabledIf = [this] { return typed.getParam (pFixMode) > 0.5f; };

    // LOUD EQ
    beginPage (pgLoud); panel (box);
    label ("AS THE SOUND GETS LOUDER THE EQ SLIDES FROM QUIET TO LOUD. DRAG THE TWO MARKS.", { 32, Y - 1, 600, 12 });
    const juce::Rectangle<int> M (30, Y + 17, 570, 58);
    screen (M, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawLoudMeter (g, r); });
    markHit = std::make_unique<MarkHit> (*this); markHit->setBounds (M); addAndMakeVisible (*markHit); reg (*markHit);
    galeAutoKey = key ("SET THE MARKS FROM THE SOUND", { 30, Y + 82, 270, 30 }, 8.5f, [this] { return galeListening; }, [this] { galeAutoPress(); }, "Press it, play the quiet and the loud parts for a few seconds, then press it again (or wait 15 s).");
    note ({ 310, Y + 84, 290, 26 }, 8.5f, [] { return juce::String ("For sounds that swing between quiet and loud: wind, crowds, engines, long booms."); }, true);
    dial (pGust, "Glide", { 610, Y + 6, 74, 100 }); dial (pGale, "Amount", { 684, Y + 6, 74, 100 });
    key ("COPY QUIET", { 766, Y + 17, 104, 30 }, 8.5f, [] { return false; }, [this] { for (int k = 0; k < kNodes; ++k) typed.setParamFromUi (pGaleG0 + k, typed.getParam (pG (k))); repaint(); }, "Makes the loud curve the same as the quiet one, to start again.");
    note ({ 768, Y + 54, 104, 40 }, 8.5f, [] { return juce::String ("onto the loud curve, to start again."); }, true);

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

    // COMP
    beginPage (pgComp); panel (box);
    compScreen = screen ({ 30, Y, 122, 114 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawComp (g, r); });
    {
        const int ps[8] = { pCompThresh, pRatio, pAttack, pRelease, pKnee, pCharacter, pScHP, pCompMix }; static const char* const n[8] = { "Threshold", "Ratio", "Attack", "Release", "Knee", "Character", "Side HP", "Mix" };
        for (int i = 0; i < 8; ++i)
        {
            auto* d = dial (ps[i], n[i], { 156 + i * 63, Y + 8, 63, 98 });
            if (i == 1 || i == 2 || i == 3 || i == 6) d->greyOn = [this] { return typed.getParam (pMbMode) > 0.5f; };      // with 3 or 4 bands each band has its own
        }
    }
    toggleKey (pAuto, "AUTO MAKEUP", { 668, Y, 100, 26 }, 8.5f); cycleKey (pOrder, { 668, Y + 30, 100, 26 })->font = 8.5f; toggleKey (pLook, "LOOK-AHEAD", { 668, Y + 60, 100, 26 }, 8.5f);
    choiceKeys (pMbMode, { "1 BAND", "3 BANDS", "4 BANDS" }, { 774, Y, 96, 26 }, 0, 30, 8.5f);
    key ("OPEN THE BANDS", { 774, Y + 92, 96, 22 }, 7.5f, [] { return false; }, [this] { setPage (pgBands); }, "The BANDS page: each band's own threshold, ratio, attack, release and gain.")->enabledIf = [this] { return typed.getParam (pMbMode) > 0.5f; };
    key ("DETECTOR: RESET", { 668, Y + 92, 100, 22 }, 7.5f, [this] { return typed.getParam (pListen) > 0.5f; }, [this] { typed.setParamFromUi (pListen, 0.0f); typed.setParamFromUi (pDetMode, 0.0f); typed.setParamFromUi (pTilt, 0.0f); },
         "Some presets change how the compressor listens (RMS instead of peak, a tilt, or hearing the detector itself). This puts it back. Greyed out while it is as usual.")->enabledIf = [this] { return typed.getParam (pListen) > 0.5f || typed.getParam (pDetMode) > 0.5f || std::abs (typed.getParam (pTilt)) > 0.05f; };
}

void ChiselConsole::buildExtras()
{
    beginPage (pgExtras);
    panel ({ 20, 64, 860, 230 }); screen ({ 30, 72, 840, 214 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSpeakers (g, r); });
    card ({ 20, 302, 860, 134 }, "THE SPEAKERS");
    static const char* const nm[kPairs] = { "L R", "C", "LFE", "LS RS", "LSR RSR" };
    for (int i = 0; i < kPairs; ++i)
    {
        const int x = 32 + i * 170;
        label (nm[i], { (float) x, 325.0f, 74.0f, 11.0f }, false, juce::Justification::centred);
        toggleKey (pChOn0 + i, "ON", { x, 339, 74, 26 }, 9.0f); toggleKey (pChLink0 + i, "LINK", { x, 370, 74, 26 }, 9.0f); cycleKey (pChMode0 + i, { x, 401, 74, 26 });
        dial (pChTrim0 + i, "Trim", { x + 80, 328, 76, 100 });
    }
    card ({ 20, 444, 860, 96 }, "THE ANALYZER");
    const char* an[3] = { "SPEED", "RANGE", "SLOPE" }; const int ps[3] = { pAnSpeed, pAnRange, pAnSlope };
    for (int i = 0; i < 3; ++i) { label (an[i], { 34.0f + (float) i * 284.0f, 488.0f, 50.0f, 12.0f }); cycleKey (ps[i], { 86 + i * 284, 479, 206, 30 }); }
}

void ChiselConsole::buildBands()
{
    beginPage (2);
    auto bandsNow = [this] { const int m = juce::roundToInt (typed.getParam (pMbMode)); return m == 1 ? 3 : (m == 2 ? 4 : 1); };
    {
        const juce::Rectangle<int> G (30, 72, 840, 152);
        panel ({ 20, 64, 860, 168 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawBands (g, pad.reduced (2.0f, 2.0f)); });
        static const char* bn[3] = { "1 BAND", "3 BANDS", "4 BANDS" };
        actionCell (cellRect (G, false, 0, 2), "BANDS", [this] { return juce::String (bn[juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pMbMode)))]); },
                    [] { return juce::String ("CLICK: NEXT"); }, [] { return false; },
                    [this] { typed.setParamFromUi (pMbMode, (float) ((juce::roundToInt (typed.getParam (pMbMode)) + 1) % 3)); typed.setParamFromUi (pMbSolo, 0.0f); },
                    typed.paramHelp (pMbMode) + " Click for the next. SOLO is on each band; bands not in use are greyed out.");
        valueCell (cellRect (G, false, 1, 2), "CROSS 1", pMbX0, [bandsNow] { return bandsNow() < 3; });
        valueCell (cellRect (G, true, 0, 2), "CROSS 2", pMbX1, [bandsNow] { return bandsNow() < 3; });
        valueCell (cellRect (G, true, 1, 2), "CROSS 3", pMbX2, [bandsNow] { return bandsNow() < 4; });
    }
    for (int b = 0; b < 4; ++b)
    {
        const int x = 20 + b * 217;
        card ({ (float) x, 240.0f, 209.0f, 300.0f }, juce::String ("BAND ") + juce::String (b + 1) + (b == 3 ? "  (4 BANDS)" : ""));
        auto used = [bandsNow, b] { return bandsNow() > b && bandsNow() >= 3; };
        auto* solo = key ("SOLO", { x + 147, 244, 54, 18 }, 8.5f, [this, b] { return juce::roundToInt (typed.getParam (pMbSolo)) == b + 1; },
                          [this, b] { typed.setParamFromUi (pMbSolo, juce::roundToInt (typed.getParam (pMbSolo)) == b + 1 ? 0.0f : (float) (b + 1)); },
                          "Plays this band alone, to set it by ear. Click again to hear every band.");
        solo->enabledIf = used;
        dial (pMbB (b, 0), "Threshold", { x + 2, 264, 100, 92 })->enabledIf = used; dial (pMbB (b, 1), "Ratio", { x + 106, 264, 100, 92 })->enabledIf = used;
        dial (pMbB (b, 2), "Attack", { x + 2, 358, 100, 92 })->enabledIf = used; dial (pMbB (b, 3), "Release", { x + 106, 358, 100, 92 })->enabledIf = used;
        dial (pMbB (b, 4), "Gain", { x + 2, 452, 100, 84 })->enabledIf = used;
        screen ({ x + 110, 460, 90, 70 }, [this, b] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            const bool one = haveView && view.mbBands == 0 && b == 0;                                   // 1 band: Band 1 shows the single compressor
            const bool live = haveView && (view.mbBands > b || one);
            const float gr = one ? view.gr : (live ? view.mbGr[(size_t) b] : 0.0f);
            g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("TAKES OFF", r.withHeight (14.0f).reduced (4.0f, 0.0f), juce::Justification::centredLeft, false);
            g.setColour (kText); g.setFont (mono (13.0f)); g.drawText (live ? juce::String (gr, 1) + " dB" : juce::String ("--"), r.withTrimmedTop (14.0f).withHeight (22.0f).reduced (4.0f, 0.0f), juce::Justification::centredLeft, false);
            const auto bar = juce::Rectangle<float> (r.getX() + 5.0f, r.getBottom() - 16.0f, r.getWidth() - 10.0f, 7.0f);
            g.setColour (kTextDim.withAlpha (0.25f)); g.fillRoundedRectangle (bar, 3.0f);
            g.setColour ((dark ? sk::slate::emberHi : kLit).withAlpha (0.95f)); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, gr / 18.0f)), 3.0f);
        });
    }
}
