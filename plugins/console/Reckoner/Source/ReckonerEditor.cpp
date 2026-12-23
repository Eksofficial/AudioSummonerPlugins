#include "ReckonerEditor.h"
#include "ReckonerAssets.h"
#include <algorithm>
#include <cmath>

using namespace rkn;
using namespace sk::con;

namespace
{
    const juce::Colour kNodeCol[kNodes] = { juce::Colour (0xffff8f6a), juce::Colour (0xffe8e070), juce::Colour (0xff9be88a), juce::Colour (0xff4fd8ff), juce::Colour (0xff9a8cff), juce::Colour (0xffff6fb5) };
    const char* movesName (int m) { static const char* const t[5] = { "FIXED", "WITH LOUDNESS", "CHASE", "CHASE + LOUD", "MIXED" }; return t[juce::jlimit (0, 4, m)]; }
    constexpr double kFLo = 20.0, kFHi = 20000.0, kRange = 10.0;   // the screen shows +-10 dB (a node can go to +-18: its dot stays on the edge)
}

juce::AudioProcessorEditor* ReckonerTraits::createEditor (sk::SkProcessorBase& p)
{
    sk::con::crt = true;                                                            // the CRT look on the screens in the dark skin
    setColours (juce::Colour (0xffffd9a8), juce::Colour (0xffee8f2e), juce::Colour (0xff181410), juce::Colour (0xfff2e8d8), juce::Colour (0xff9a8a78));
    skc::grimoireAccent() = { juce::Colour (0xffffd9a8), juce::Colour (0xffffeed4), juce::Colour (0xffd8d2c4), juce::Colour (0xffffb870) };
    auto& P = sk::rite::pal();
    P.bg = juce::Colour (0xff181410); P.panel = juce::Colour (0xff232019); P.line = juce::Colour (0xff6f6a5d); P.ink = juce::Colour (0xfff2e8d8);
    P.dim = juce::Colour (0xff9a8a78); P.accent = juce::Colour (0xffffd9a8); P.accent2 = juce::Colour (0xfff2e8d8); P.glow = juce::Colour (0xffffb870);
    auto content = std::make_unique<ReckonerConsole> (static_cast<ReckonerProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), ReckonerConsole::kW, ReckonerConsole::kH, 0.7f);
}

// the mouse over the spectrum: pick a node, drag it (frequency and gain), wheel for Q, double-click to flatten (it draws the QUIET or the LOUD curve, whichever key is lit)
class ReckonerConsole::SpecHit : public juce::Component
{
public:
    SpecHit (ReckonerConsole& o, sk::SkProcessorBase& p) : owner (o), proc (p) {}
    void mouseDown (const juce::MouseEvent& e) override
    {
        k = pick (e.position); moved = false;
        if (k < 0) return;
        wasSel = owner.sel == k;
        owner.selectNode (k);
        pf = proc.state->getParameter (proc.info (pF (k)).id); pg = proc.state->getParameter (proc.info (owner.gainOf (k)).id);
        pp = owner.pairOf (k);                                         // the loud gain moves along while nobody has shaped it
        for (auto* p : { pf, pg, pp }) if (p) p->beginChangeGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (k < 0) return;
        if (e.getDistanceFromDragStart() > 3) moved = true;
        if (! moved) return;                                          // a click that shakes a little is not a drag (it moved the node, and pulled a gain past +-10 dB back to 10)
        const auto r = area();
        const double u = juce::jlimit (0.0, 1.0, (double) ((e.position.x - r.getX()) / r.getWidth()));
        const double f = kFLo * std::pow (kFHi / kFLo, u);
        const double db = juce::jlimit (-kRange, kRange, kRange - (double) (e.position.y - r.getY()) / r.getHeight() * 2.0 * kRange);
        if (pf) pf->setValueNotifyingHost (pf->convertTo0to1 ((float) juce::jlimit (20.0, 20000.0, f)));
        for (auto* p : { pg, pp }) if (p) p->setValueNotifyingHost (p->convertTo0to1 ((float) std::round (db * 10.0) / 10.0f));
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        for (auto* p : { pf, pg, pp }) if (p) p->endChangeGesture();
        pf = pg = pp = nullptr;
        const int n = k; k = -1;
        if (n >= 0 && wasSel && ! moved && e.getNumberOfClicks() < 2) owner.typeMenu (n);         // a click on the node that is already chosen: what is it? (1.22.0: a left click too; mouseUp still holds the button released, so only a right click opened it)
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int n = pick (e.position);
        if (n < 0) return;
        if (owner.gainOf (n) == pG (n)) owner.setGain (n, 0.0f); else proc.setParamFromUi (owner.gainOf (n), proc.getParam (pG (n)));    // on the LOUD curve: back onto the quiet one
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        int n = pick (e.position); if (n < 0) n = owner.sel;
        if (n >= kNodes || w.deltaY == 0.0f) return;
        if (auto* q = proc.state->getParameter (proc.info (pQ (n)).id))
        {
            const float v = juce::jlimit (0.3f, 8.0f, proc.getParam (pQ (n)) * (w.deltaY > 0 ? 1.12f : 1.0f / 1.12f));
            q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (v)); q->endChangeGesture();
        }
    }
private:
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (1.5f).withTrimmedTop (24.0f).withTrimmedBottom (34.0f).reduced (14.0f, 0.0f); }
    int pick (juce::Point<float> p) const
    {
        int best = -1; float bd = 18.0f; const auto r = area();
        for (int n = 0; n < kNodes; ++n)
        {
            const juce::Point<float> c (owner.xOf (r, proc.getParam (pF (n))), owner.yOf (r, juce::jlimit (-kRange, kRange, (double) proc.getParam (owner.gainOf (n)))));
            const float d = p.getDistanceFrom (c); if (d < bd) { bd = d; best = n; }
        }
        return best;
    }
    ReckonerConsole& owner; sk::SkProcessorBase& proc;
    juce::RangedAudioParameter *pf = nullptr, *pg = nullptr, *pp = nullptr; int k = -1; bool wasSel = false, moved = false;
};

//==============================================================================
float ReckonerConsole::xOf (juce::Rectangle<float> r, double f) const { return r.getX() + r.getWidth() * (float) (std::log (std::max (kFLo, f) / kFLo) / std::log (kFHi / kFLo)); }
float ReckonerConsole::yOf (juce::Rectangle<float> r, double db) const { return r.getY() + r.getHeight() * (float) (0.5 - db / (2.0 * kRange)); }

void ReckonerConsole::selectNode (int k)
{
    sel = juce::jlimit (0, kNodes, k);                                                  // kNodes is ALL NODES
    for (int n = 0; n < kNodes; ++n) for (auto* d : nodeDials[n]) d->setVisible (getPage() == 0 && n == sel && ! expanded);
    for (auto* d : allDials) d->setVisible (getPage() == 0 && sel == kNodes && ! expanded);
    repaint();
}

void ReckonerConsole::drawSpectrum (juce::Graphics& g, juce::Rectangle<float> scr)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    const bool small = scr.getHeight() < 140.0f;                                      // the compact graph above the EXTRAS page
    const auto r = scr.withTrimmedTop (small ? 8.0f : 24.0f).withTrimmedBottom (small ? 20.0f : 34.0f).reduced (14.0f, 0.0f);
    // the grid, as Matterize draws it: faint lines at the frequencies and four across, the numbers under the plot
    for (double f : { 30.0, 50.0, 100.0, 200.0, 300.0, 500.0, 1000.0, 2000.0, 3000.0, 5000.0, 10000.0 })
    {
        g.setColour (juce::Colours::white.withAlpha ((f == 100.0 || f == 1000.0 || f == 10000.0) ? 0.09f : 0.04f));
        g.drawLine (xOf (r, f), r.getY(), xOf (r, f), r.getBottom(), 1.0f);
    }
    for (int i = 0; i <= 4; ++i) { g.setColour (juce::Colours::white.withAlpha (0.04f)); g.drawLine (r.getX(), r.getY() + r.getHeight() * (float) i / 4.0f, r.getRight(), r.getY() + r.getHeight() * (float) i / 4.0f, 1.0f); }
    g.setFont (mono (9.0f)); g.setColour (kTextDim.withAlpha (0.8f));
    for (auto m : { std::pair<double, const char*> { 100.0, "100" }, { 1000.0, "1k" }, { 10000.0, "10k" } })
        g.drawText (m.second, juce::Rectangle<float> (xOf (r, m.first) - 20.0f, r.getBottom() + 3.0f, 40.0f, 12.0f), juce::Justification::centred, false);
    const float mid = yOf (r, 0.0);
    // the live spectrum, as Matterize draws it: the input faint, the output a bright line over a gradient (0 dB at the top, -100 at the bottom)
    if (haveView)
    {
        static const float rangeDb[3] = { 60.0f, 90.0f, 120.0f }, slopeDb[3] = { 0.0f, 3.0f, 4.5f };
        const float rg = rangeDb[juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pAnRange)))], sl = slopeDb[juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pAnSlope)))];
        auto colY = [&] (float db) { return r.getBottom() - juce::jlimit (0.0f, 1.0f, (db + rg + 8.0f) / rg) * r.getHeight(); };
        auto build = [&] (const std::array<float, sk::SpecAnalyser::kCols>& cols, juce::Path& p)
        {
            for (int c = 0; c < sk::SpecAnalyser::kCols; ++c)
            {
                const float x = xOf (r, sk::SpecAnalyser::colHz (c)), y = colY (cols[(size_t) c] + sl * std::log2 ((float) sk::SpecAnalyser::colHz (c) / 1000.0f));
                if (c == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
        };
        const float x0 = xOf (r, sk::SpecAnalyser::colHz (0)), x1 = xOf (r, sk::SpecAnalyser::colHz (sk::SpecAnalyser::kCols - 1));
        juce::Path inLine, outLine; build (view.specIn, inLine); build (view.specOut, outLine);
        juce::Path inFill (inLine); inFill.lineTo (x1, r.getBottom()); inFill.lineTo (x0, r.getBottom()); inFill.closeSubPath();
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillPath (inFill);
        g.setColour (juce::Colours::white.withAlpha (0.20f)); g.strokePath (inLine, juce::PathStrokeType (1.0f));
        juce::Path outFill (outLine); outFill.lineTo (x1, r.getBottom()); outFill.lineTo (x0, r.getBottom()); outFill.closeSubPath();
        const auto orange = juce::Colour (0xff9fe0b4), amber = juce::Colour (0xffffc46b);          // Temper's spectrum: amber low, mint on top
        g.setGradientFill (juce::ColourGradient (orange.withAlpha (0.40f), 0.0f, r.getY(), amber.withAlpha (0.10f), 0.0f, r.getBottom(), false));
        g.fillPath (outFill);
        g.setColour (orange); g.strokePath (outLine, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved));
        if (view.carveLive)                                                   // Carve: what the other track plays (blue line), and what is taken off (red, stronger the deeper the cut)
            for (int i = 0; i < 8; ++i)
            {
                const float cx0 = xOf (r, Dsp::bandHz (i * 4)), cx1 = xOf (r, Dsp::bandHz (i * 4 + 3));
                const float h = r.getHeight() * 0.62f * juce::jlimit (0.0f, 1.0f, (view.partner[(size_t) i] + 84.0f) / 84.0f);
                const juce::Colour blue (0xff6fb5ff);
                g.setColour (blue.withAlpha (0.10f)); g.fillRect (juce::Rectangle<float> (cx0, r.getBottom() - h, cx1 - cx0, h));
                g.setColour (blue.withAlpha (0.75f)); g.fillRect (juce::Rectangle<float> (cx0, r.getBottom() - h, cx1 - cx0, 2.0f));
                const float cut = view.carveCut[(size_t) i];
                if (cut > 0.3f)
                {
                    const float k = juce::jlimit (0.0f, 1.0f, cut / 18.0f);
                    g.setColour (kRed.withAlpha (0.10f + 0.30f * k)); g.fillRect (juce::Rectangle<float> (cx0, r.getY(), cx1 - cx0, r.getHeight()));
                    g.setColour (kRed.withAlpha (0.9f)); g.fillRect (cx0, r.getBottom() - 4.0f, cx1 - cx0, 4.0f);
                    g.setFont (mono (8.5f)); g.drawText ("-" + juce::String (cut, 1), juce::Rectangle<float> (cx0, r.getY() + 2.0f, cx1 - cx0, 12.0f), juce::Justification::centred, false);
                }
            }
    }
    // each node as a soft hill of its own colour (a boost rises above the middle line, a cut sinks below it), glowing
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = typed.getParam (i);
    Dsp::applyAll (v);                                                    // what is heard: ALL NODES folded in
    if (haveView) for (int k = 0; k < kNodes; ++k)
    {
        if (view.trkOn[(size_t) k]) { v[pF (k)] = view.nodeF[(size_t) k]; v[pQ (k)] = view.nodeQ[(size_t) k]; v[pG (k)] = view.nodeG[(size_t) k]; }       // a node that follows the sound: where it is now
        else v[pG (k)] += view.nodeOffset[(size_t) k];
        v[pG (k)] += view.nodeLoud[(size_t) k];                            // 1.27.0: the Loud EQ too (the graph left it out, so it looked flat while the sound was changed)
    }
    static const juce::uint32 hillTop[kNodes] = { 0xff5b5bf0, 0xff8b5cf6, 0xfff59e0b, 0xffec4899, 0xff22d3ee, 0xff2dd4bf };
    static const juce::uint32 hillBot[kNodes] = { 0xffa78bfa, 0xffe879f9, 0xfff472b6, 0xfffb7185, 0xff6366f1, 0xff86efac };
    for (int pass = 0; pass < 2; ++pass)
        for (int n = 0; n < kNodes; ++n)
        {
            const double gdb = v[pG (n)];
            if (std::abs (gdb) < 0.05) continue;
            const auto c1 = juce::Colour (hillTop[n]), c2 = juce::Colour (hillBot[n]);
            const Coef cf = Dsp::nodeCoef (v, n, 48000.0, 0.0);
            juce::Path hill; hill.startNewSubPath (r.getX(), mid);
            float peakY = mid;
            for (int i = 0; i <= 120; ++i)
            {
                const double f = kFLo * std::pow (kFHi / kFLo, (double) i / 120.0);
                const float y = yOf (r, juce::jlimit (-kRange * 1.2, kRange * 1.2, magDb (cf, f, 48000.0)));
                if (std::abs (y - mid) > std::abs (peakY - mid)) peakY = y;
                hill.lineTo (xOf (r, f), y);
            }
            hill.lineTo (r.getRight(), mid); hill.closeSubPath();
            const float emph = n == sel ? 1.0f : 0.8f;
            if (pass == 0)                                                    // the glow under it
            {
                for (int w = 3; w >= 1; --w) { g.setColour (c1.withAlpha (0.05f * emph)); g.strokePath (hill, juce::PathStrokeType (6.0f * (float) w)); }
            }
            else
            {
                g.setGradientFill (juce::ColourGradient (c2.withAlpha (0.72f * emph), 0.0f, peakY, c1.withAlpha (0.10f), 0.0f, mid, false));
                g.fillPath (hill);
                g.setColour (c2.withAlpha (0.55f * emph)); g.strokePath (hill, juce::PathStrokeType (1.0f));
            }
        }
    // the Fix layer: its helpers as faint teal dips (fuller while they are working)
    if (typed.getParam (pFixOn) > 0.5f)
        for (int h = 0; h < kHelpers; ++h)
        {
            const float cut = typed.getParam (pHelper0 + 3 * h + 2); if (cut > -0.05f) continue;
            const float now = haveView ? view.helperGain[(size_t) h] : 0.0f, fol = typed.getParam (pFixFollow) * 0.01f;
            const double f0 = typed.getParam (pHelper0 + 3 * h), q0 = typed.getParam (pHelper0 + 3 * h + 1);
            const bool working = now < -0.3f;
            const Coef hc = peaking (48000.0, f0, working ? now : cut * fol, q0);
            juce::Path hill; hill.startNewSubPath (xOf (r, kFLo), mid);
            for (int i = 0; i <= 90; ++i) { const double f = kFLo * std::pow (kFHi / kFLo, (double) i / 90.0); hill.lineTo (xOf (r, f), yOf (r, juce::jlimit (-kRange * 1.2, kRange * 1.2, magDb (hc, f, 48000.0)))); }
            hill.lineTo (xOf (r, kFHi), mid); hill.closeSubPath();
            const auto tc = juce::Colour (0xff5eead4);
            if (working) { g.setColour (tc.withAlpha (0.28f)); g.fillPath (hill); }
            g.setColour (tc.withAlpha (working ? 0.85f : 0.22f)); g.strokePath (hill, juce::PathStrokeType (working ? 1.4f : 1.0f));
        }
    // Carve: what it is doing, in the strip above the plot
    if (! small)
    {
        juce::String a, b; bool on = false; carveStatus (a, b, on);
        if (typed.getParam (pCarveMode) > 0.5f) { g.setFont (mono (9.0f)); g.setColour (on ? lit : kTextDim); g.drawText (">> CARVE  " + a, scr.withHeight (22.0f).withTrimmedLeft (loudOn() ? 372.0f : 92.0f).withTrimmedRight (92.0f), juce::Justification::centredLeft, false); }
    }
    // the Loud EQ: the quiet and the loud curve as they are drawn, and in the strip above how far the sound is from one to the other now
    const auto quietCol = juce::Colour (0xff6ea8ff), loudCol = juce::Colour (0xffffa24c);
    if (loudOn())
    {
        float two[2][kNumParams];
        for (auto& w : two) { for (int i = 0; i < kNumParams; ++i) w[i] = typed.getParam (i); Dsp::applyAll (w); }
        for (int k = 0; k < kNodes; ++k) two[1][pG (k)] = two[1][pGaleG0 + k];
        for (int c = 0; c < 2; ++c)
        {
            juce::Path p;
            for (int i = 0; i <= 160; ++i)
            {
                const double f = kFLo * std::pow (kFHi / kFLo, (double) i / 160.0);
                const float y = juce::jlimit (r.getY(), r.getBottom(), yOf (r, juce::jlimit (-24.0, 24.0, Dsp::responseDb (two[c], f))));
                if (i == 0) p.startNewSubPath (xOf (r, f), y); else p.lineTo (xOf (r, f), y);
            }
            const bool mine = (c == 1) == loudView;
            g.setColour ((c == 0 ? quietCol : loudCol).withAlpha (mine ? 0.95f : 0.5f)); g.strokePath (p, juce::PathStrokeType (mine ? 1.8f : 1.1f));
        }
        const float x0 = scr.getX() + 214.0f, x1 = scr.getX() + 292.0f, y = scr.getY() + 14.0f, at = haveView ? juce::jlimit (0.0f, 1.0f, view.galeMorph) : 0.0f;
        g.setGradientFill (juce::ColourGradient (quietCol, x0, y, loudCol, x1, y, false)); g.fillRect (x0, y - 1.0f, x1 - x0, 2.0f);
        g.setColour (kText); g.fillEllipse (x0 + (x1 - x0) * at - 4.0f, y - 4.0f, 8.0f, 8.0f);
        g.setFont (mono (8.5f)); g.setColour (kTextDim); g.drawText (juce::String (juce::roundToInt (at * 100.0f)) + "% LOUD", juce::Rectangle<float> (x1 + 9.0f, y - 6.0f, 62.0f, 12.0f), juce::Justification::centredLeft, false);
    }
    // the whole curve as it is now, thin
    juce::Path curve; bool first = true;
    for (int i = 0; i <= 160; ++i)
    {
        const double f = kFLo * std::pow (kFHi / kFLo, (double) i / 160.0);
        const float y = juce::jlimit (r.getY(), r.getBottom(), yOf (r, juce::jlimit (-24.0, 24.0, Dsp::responseDb (v, f))));
        if (first) { curve.startNewSubPath (xOf (r, f), y); first = false; } else curve.lineTo (xOf (r, f), y);
    }
    g.setColour (kText.withAlpha (0.55f)); g.strokePath (curve, juce::PathStrokeType (1.2f));
    // the handles: a small bead at each node (a ring when dynamic)
    for (int n = 0; n < kNodes; ++n)
    {
        const juce::Point<float> c (xOf (r, typed.getParam (pF (n))), yOf (r, juce::jlimit (-kRange, kRange, (double) typed.getParam (gainOf (n)))));
        const bool dyn = std::abs (typed.getParam (pD (n))) > 0.5f;
        const auto col = juce::Colour (hillBot[n]);
        if (haveView && view.trkOn[(size_t) n])                                       // a node that follows the sound: a small live bead joined to the place it was set
        {
            const juce::Point<float> lv (xOf (r, view.nodeF[(size_t) n]), yOf (r, juce::jlimit (-kRange, kRange, (double) view.nodeG[(size_t) n])));
            g.setColour (col.withAlpha (0.6f)); g.drawLine (c.x, c.y, lv.x, lv.y, 1.2f);
            g.setColour (col); g.fillEllipse (lv.x - 4.0f, lv.y - 4.0f, 8.0f, 8.0f); g.setColour (juce::Colour (0xff0a0d0c)); g.drawEllipse (lv.x - 4.0f, lv.y - 4.0f, 8.0f, 8.0f, 1.0f);
        }
        if (n == sel) sk::slate::halo (g, c, 18.0f, col, 0.55f);
        g.setColour (juce::Colour (0xff0a0d0c).withAlpha (0.8f)); g.fillEllipse (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f);
        g.setColour (col.withAlpha (n == sel ? 1.0f : 0.85f)); g.fillEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f);
        if (dyn) { g.setColour (juce::Colour (0xff0a0d0c)); g.drawEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f, 1.2f); }
        g.setColour (juce::Colour (0xff0a0d0c)); g.setFont (mono (8.0f)); g.drawText (juce::String (n + 1), juce::Rectangle<float> (c.x - 6.0f, c.y - 5.0f, 12.0f, 10.0f), juce::Justification::centred, false);
    }
    // the high-pass and low-pass
    for (int i = 0; i < 2; ++i)
    {
        const float f = typed.getParam (i == 0 ? pHP : pLP); const bool on = i == 0 ? f > 21.0f : f < 19990.0f;
        if (on) { const float x = xOf (r, f); g.setColour (kTextDim.withAlpha (0.7f)); for (float y = r.getY(); y < r.getBottom(); y += 6.0f) g.fillRect (x, y, 1.0f, 3.0f); }
    }
    // the node's numbers, or the word the prompt is typing
    if (small) { if (dark) sk::slate::cracks (g, scr); return; }
    g.setFont (mono (9.0f)); g.setColour (kTextDim);
    juce::String info;
    if (sel >= kNodes)
    {
        const bool ab = typed.getParam (pAllMode) > 0.5f;
        info = juce::String (">> ALL NODES  ") + (ab ? "ABSOLUTE" : "ADD") + "  " + (typed.getParam (pAllG) >= 0 ? "+" : "") + juce::String (typed.getParam (pAllG), 1) + " DB  FREQ " + (typed.getParam (pAllF) >= 0 ? "+" : "") + juce::String (typed.getParam (pAllF), 2) + " OCT  MOVES EVERY NODE AS ONE";
    }
    else
    {
        info = loudView && loudOn() ? juce::String (">> YOU ARE DRAWING THE LOUD CURVE: DRAG THE NODES TO THE TONE YOU WANT WHEN THE SOUND IS LOUD.")
                                    : ">> NODE " + juce::String (sel + 1) + ": " + movesLine (sel);
    }
    const auto line = scr.withTrimmedTop (scr.getHeight() - 16.0f).reduced (12.0f, 0.0f);
    const float cx = promptLine (g, line, mono (9.0f));
    if (cx == line.getX()) g.drawFittedText (info, line.toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    if (dark) sk::slate::cracks (g, scr);
}

// the bands on a frequency axis: where the crossovers are, what each band takes off (the compact graph above the COMP page)
void ReckonerConsole::drawBands (juce::Graphics& g, juce::Rectangle<float> r)
{
        const auto lit = dark ? sk::slate::emberHi : kLit;
        const int nb = juce::jmax (1, haveView ? view.mbBands : (juce::roundToInt (typed.getParam (pMbMode)) == 1 ? 3 : juce::roundToInt (typed.getParam (pMbMode)) == 2 ? 4 : 1));
        const double xf[3] = { (double) typed.getParam (pMbX0), (double) juce::jmax (typed.getParam (pMbX0) * 1.25f, typed.getParam (pMbX1)), 0.0 };
        const double x3 = juce::jmax (xf[1] * 1.25, (double) typed.getParam (pMbX2));
        const bool small = r.getHeight() < 140.0f;
        const auto in = r.reduced (14.0f, small ? 24.0f : 26.0f).withTrimmedBottom (small ? 2.0f : 0.0f);
        auto fx = [&] (double f) { return in.getX() + in.getWidth() * (float) (std::log (juce::jlimit (20.0, 20000.0, f) / 20.0) / std::log (1000.0)); };
        g.setColour (kText); g.setFont (mono (small ? 9.5f : 11.0f)); g.drawText (juce::String (small ? ">> COMP . WHAT EACH BAND TAKES OFF" : ">> COMP . CROSSOVERS AND WHAT EACH BAND TAKES OFF") + (typed.getParam (pMbMode) > 0.5f ? "" : "  (1 BAND: THE SINGLE COMPRESSOR IS ON)"), r.withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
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

void ReckonerConsole::drawComp (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> COMPRESSOR" + juce::String (typed.getParam (pCompOn) > 0.5f ? "" : "  (OFF)"), r.withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const auto box = juce::Rectangle<float> (r.getX() + 14.0f, r.getY() + 26.0f, r.getHeight() - 38.0f, r.getHeight() - 38.0f);
    auto X = [&] (double db) { return box.getX() + box.getWidth() * (float) ((db + 60.0) / 60.0); };
    auto Y = [&] (double db) { return box.getBottom() - box.getHeight() * (float) ((db + 60.0) / 60.0); };
    g.setColour (kTextDim.withAlpha (0.4f)); g.drawRect (box, 1.0f);
    g.setColour (kTextDim.withAlpha (0.25f)); g.drawLine (X (-60), Y (-60), X (0), Y (0), 1.0f);
    const double thr = typed.getParam (pCompThresh), ratio = typed.getParam (pRatio), knee = typed.getParam (pKnee);
    const double mk = typed.getParam (pMakeup) + (haveView ? view.autoMakeup : 0.0f);              // what Auto Makeup adds now (it follows the reduction)
    juce::Path p; bool first = true;
    for (int i = 0; i <= 60; ++i)
    {
        const double in = -60.0 + (double) i; const double out = std::clamp (in - Dsp::compGr (in, thr, ratio, knee) + mk, -60.0, 0.0);
        if (first) { p.startNewSubPath (X (in), Y (out)); first = false; } else p.lineTo (X (in), Y (out));
    }
    g.setColour (lit); g.strokePath (p, juce::PathStrokeType (1.8f));
    g.setColour (kTextDim.withAlpha (0.6f)); g.drawLine (X (thr), box.getBottom(), X (thr), box.getBottom() - 8.0f, 1.0f);
    if (haveView && view.inLevel > 0.001f)
    {
        const double in = juce::jlimit (-60.0, 0.0, 20.0 * std::log10 (view.inLevel)); const double out = juce::jlimit (-60.0, 0.0, in - view.gr + mk);
        sk::slate::halo (g, { X (in), Y (out) }, 10.0f, lit, 0.7f); g.setColour (kText); g.fillEllipse (X (in) - 3.0f, Y (out) - 3.0f, 6.0f, 6.0f);
    }
    // the gain reduction, as a bar and a number
    const auto bar = juce::Rectangle<float> (box.getRight() + 24.0f, box.getY(), 14.0f, box.getHeight());
    g.setColour (juce::Colour (0xff0a0d0c)); g.fillRoundedRectangle (bar, 3.0f);
    const float gr = haveView ? juce::jlimit (0.0f, 24.0f, view.gr) : 0.0f;
    g.setColour (lit); g.fillRoundedRectangle (bar.withHeight (bar.getHeight() * gr / 24.0f), 3.0f);
    g.setColour (kTextDim); g.setFont (mono (9.0f)); g.drawText ("GR", bar.withY (bar.getBottom () + 0.0f).withHeight (0.1f).expanded (14.0f, 0.0f), juce::Justification::centred, false);
    g.setColour (kText); g.setFont (mono (16.0f)); g.drawText (juce::String (gr, 1) + " dB", juce::Rectangle<float> (bar.getRight() + 10.0f, r.getY() + 56.0f, r.getRight() - bar.getRight() - 14.0f, 22.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    g.drawText (juce::String (thr, 0) + " DB  " + juce::String (ratio, 1) + ":1", juce::Rectangle<float> (bar.getRight() + 10.0f, r.getY() + 82.0f, r.getRight() - bar.getRight() - 14.0f, 14.0f), juce::Justification::centredLeft, false);
    g.drawText (juce::String (haveView ? view.lufs : -70.0f, 1) + " LUFS", juce::Rectangle<float> (bar.getRight() + 10.0f, r.getY() + 98.0f, r.getRight() - bar.getRight() - 14.0f, 14.0f), juce::Justification::centredLeft, false);
    eyeIn (g, *compScreen, { r.getRight() - 20.0f, r.getY() + 14.0f }, 24.0f);
}

void ReckonerConsole::typeMenu (int n)
{
    juce::PopupMenu m; m.addSectionHeader ("Node " + juce::String (n + 1) + " is a...");
    const int cur = juce::roundToInt (typed.getParam (pType (n)));
    for (int i = 0; i < 6; ++i) m.addItem (i + 1, kTypeNames[i], true, i == cur);
    m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (specScreen), [this, n] (int r) { if (r > 0) { typed.setParamFromUi (pType (n), (float) (r - 1)); repaint(); } });
}

// Match mode: LEARN analyses the reference (press, play it, press again to store it); MATCH listens to another sound and sets the nodes and the compressor to make it sound like the reference
void ReckonerConsole::matchPress()
{
    if (typed.getParam (pLearnMode) < 1.5f) { learnNote = "Set the mode to MATCH first."; return; }
    if (! haveRef) { learnNote = "Set a reference first: press SET REFERENCE, play it, press STORE."; return; }
    if (learning && ! matching) return;                                    // still listening to the reference: STORE it with the other key first
    if (! learning) { learner.reset(); learning = true; matching = true; learnNote = ""; return; }
    learnPress();
}

void ReckonerConsole::learnPress()
{
    const bool matchMode = typed.getParam (pLearnMode) > 1.5f;
    if (! learning) { learner.reset(); learning = true; matching = false; learnNote = ""; return; }
    learning = false;
    if (! learner.ready()) { learnNote = "Nothing heard. Play a sound first, then press the key."; return; }
    if (matchMode && ! matching)
    {   // the reference is stored: nothing changes yet
        reference = learner; haveRef = true;
        learnNote = "Reference stored (" + juce::String (learner.heard(), 1) + " s). Now press MATCH TO IT and play the sound to change.";
        return;
    }
    const bool copy = typed.getParam (pLearnMode) > 0.5f && ! matchMode;
    const auto fit = matchMode ? learner.fitMatch (reference, 100.0f) : learner.fit (copy, 100.0f);          // the full result: Amount scales it live (applyAmount)
    matching = false;
    if (! fit.ok) { learnNote = "Could not learn that."; return; }
    for (int i = 0; i < kNumParams; ++i) undoSnap[(size_t) i] = typed.getParam (i);
    haveUndo = true;
    for (int k = 0; k < kNodes; ++k)
    {
        const auto& nf = fit.node[k];
        typed.setParamFromUi (pType (k), (float) tBell); typed.setParamFromUi (pD (k), 0.0f);
        typed.setParamFromUi (pF (k), nf.f); setGain (k, 0.0f); typed.setParamFromUi (pQ (k), nf.q);
        typed.setParamFromUi (pTrk (k), typed.getParam (pLearnFollow) > 0.5f && nf.used ? 1.0f : 0.0f);
    }
    if (! copy) typed.setParamFromUi (pHP, fit.hp);
    for (int h = 0; h < kHelpers; ++h)
    {
        const auto& hf = fit.helper[h]; const bool put = ! copy && ! matchMode && hf.used;
        typed.setParamFromUi (pHelper0 + 3 * h, put ? hf.f : 1000.0f); typed.setParamFromUi (pHelper0 + 3 * h + 1, put ? hf.q : 2.0f); typed.setParamFromUi (pHelper0 + 3 * h + 2, 0.0f); (void) put;
    }
    if (! copy && ! matchMode) typed.setParamFromUi (pFixOn, 1.0f);
    typed.setParamFromUi (pCompThresh, fit.threshold); typed.setParamFromUi (pRatio, fit.ratio); typed.setParamFromUi (pCompOn, 1.0f);
    fullFit = fit; fullCopy = copy; fullMatch = matchMode; haveFull = true; applyAmount (true);
    learnNote = juce::String (fit.used) + " nodes" + ((! copy && ! matchMode && fit.helpers > 0) ? " + " + juce::String (fit.helpers) + " fix-layer cuts" : juce::String()) + " placed, threshold " + juce::String (juce::roundToInt (fit.threshold)) + " dB, ratio " + juce::String (fit.ratio, 1);
    repaint();
}

void ReckonerConsole::learnUndo()
{
    if (! haveUndo) { learnNote = "Nothing to undo."; return; }
    for (int k = 0; k < kNodes; ++k)
        for (int p : { pType (k), pD (k), pF (k), pG (k), pQ (k), pTrk (k), pGaleG0 + k }) typed.setParamFromUi (p, undoSnap[(size_t) p]);
    for (int p : { pHP, pCompThresh, pRatio, pCompOn, pFixOn }) typed.setParamFromUi (p, undoSnap[(size_t) p]);
    for (int h = 0; h < kHelpers * 3; ++h) typed.setParamFromUi (pHelper0 + h, undoSnap[(size_t) (pHelper0 + h)]);
    haveUndo = false; haveFull = false; learnNote = "Back to what it was.";
}

void ReckonerConsole::drawLearn (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    const int mode = juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pLearnMode)));
    static const char* what[3] = { "FIX: EVEN OUT WHAT STANDS OUT IN A SOUND", "COPY: GIVE A SOUND'S LOOK TO OTHERS", "MATCH: MAKE A SOUND LIKE A REFERENCE" };
    g.setColour (kText); g.setFont (mono (8.5f));
    g.drawText (what[mode], r.withHeight (14.0f).reduced (6.0f, 0.0f), juce::Justification::centredLeft, false);
    g.setFont (mono (8.5f, false));
    juce::String t;
    if (learning)
    {
        const auto secs = juce::String (learner.heard(), 1) + " S. ";
        if (mode == 2 && ! matching) t = "LISTENING TO THE REFERENCE " + secs + "PLAY IT, THEN PRESS STORE.";
        else                         t = "LISTENING " + secs + "PLAY THE SOUND, THEN PRESS APPLY.";
    }
    else if (learnNote.isNotEmpty()) t = learnNote.toUpperCase();
    else if (mode == 0) t = "PRESS LISTEN, PLAY THE SOUND, PRESS APPLY. THE NODES EVEN IT OUT; THE FIX LAYER FOLLOWS WHAT COMES AND GOES.";
    else if (mode == 1) t = "PRESS LISTEN, PLAY THE SOUND, PRESS APPLY. THE NODES TAKE ITS LOOK.";
    else if (! haveRef) t = "1 SET REFERENCE, PLAY IT, STORE. 2 MATCH TO IT, PLAY YOURS, APPLY.";
    else t = "REFERENCE STORED (" + juce::String (reference.heard(), 1) + " S). PRESS MATCH TO IT, PLAY YOUR SOUND, PRESS APPLY.";
    g.setColour (learning ? lit : kTextDim);
    g.drawFittedText (t, r.reduced (6.0f, 16.0f).toNearestInt(), juce::Justification::topLeft, 4, 1.0f);
    if (learning && haveView)                                                                       // the level it hears
    {
        const auto bar = juce::Rectangle<float> (r.getX() + 6.0f, r.getBottom() - 6.0f, r.getWidth() - 12.0f, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRect (bar);
        g.setColour (lit); g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, view.inLevel * 2.0f)));
    }
}

void ReckonerConsole::carveStatus (juce::String& a, juce::String& b, bool& on)
{
    const int mode = juce::roundToInt (typed.getParam (pCarveMode));
    const juce::String ch = juce::String::charToString ((juce::juce_wchar) ('A' + juce::jlimit (0, 7, juce::roundToInt (typed.getParam (pCarveSlot)))));
    on = false;
    if (mode == 0)      { a = "CARVE IS OFF"; b = "SEND ON THE TRACK TO DUCK FOR, RECV ON THE ONE THAT MAKES ROOM. SAME LETTER ON BOTH."; }
    else if (mode == 1)
    {
        float mx = -120.0f; if (haveView) for (float v : view.own) mx = juce::jmax (mx, v);
        on = mx > -70.0f; a = "SENDING ON " + ch; b = on ? "THIS TRACK'S BANDS GO OUT." : "NO SOUND HERE YET: PLAY THIS TRACK.";
    }
    else if (! haveView || ! view.carveLive) { a = "NO SIGNAL ON " + ch + ": SET ANOTHER RECKONER TO SEND ON " + ch; b = ""; }
    else
    {
        int bi = 0; for (int i = 1; i < 8; ++i) if (view.carveCut[(size_t) i] > view.carveCut[(size_t) bi]) bi = i;
        const float cut = view.carveCut[(size_t) bi], hz = (float) Dsp::bandHz (bi * 4 + 2);
        on = cut > 0.3f;
        a = on ? "CARVING " + juce::String (cut, 1) + " DB AT " + (hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + " KHZ" : juce::String (juce::roundToInt (hz)) + " HZ") : "LISTENING ON " + ch + ": THE OTHER TRACK IS QUIETER IN EVERY BAND";
        b = "";
    }
}

// Learn's Amount, live: what LEARN found is kept at full strength, and the node gains and the Fix layer's cuts are that times Amount (turn it after APPLY).
// 1.22.0: a gain changed by hand since Learn wrote it is left alone (before, a turn of Amount wrote every node again and wiped the hand edits)
void ReckonerConsole::applyAmount (bool all)
{
    if (! haveFull) return;
    const float amt = typed.getParam (pLearnAmt) * 0.01f;
    const auto mine = [] (float now, float wrote) { return std::abs (now - wrote) < 0.06f; };
    for (int k = 0; k < kNodes; ++k)
    {
        if (! all && ! mine (typed.getParam (pG (k)), wroteG[k])) continue;
        wroteG[k] = fullFit.node[k].used ? fullFit.node[k].g * amt : 0.0f;
        setGain (k, wroteG[k]); wroteG[k] = typed.getParam (pG (k));
    }
    for (int h = 0; h < kHelpers; ++h)
    {
        const int p = pHelper0 + 3 * h + 2;
        if (! all && ! mine (typed.getParam (p), wroteH[h])) continue;
        const auto& hf = fullFit.helper[h]; const bool put = ! fullCopy && ! fullMatch && hf.used;
        typed.setParamFromUi (p, put ? hf.cut * amt : 0.0f); wroteH[h] = typed.getParam (p);
    }
    lastAmt = typed.getParam (pLearnAmt);
}

//==============================================================================
// MOVES
int ReckonerConsole::movesOf (int k)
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
bool ReckonerConsole::canMove (int k, int m)
{
    const int ty = juce::roundToInt (typed.getParam (pType (k)));
    return m == mFixed || (m == mLoudness && ty <= tHighShelf) || (m == mChase && (ty == tBell || ty == tNotch));
}
void ReckonerConsole::setMoves (int k, int m)
{
    if (k >= kNodes) { for (int n = 0; n < kNodes; ++n) if (canMove (n, m)) setMoves (n, m); return; }
    const float loud = typed.getParam (pD (k));
    if (std::abs (loud) > 0.5f) keptLoudness[k] = loud;
    const float want = m != mLoudness ? 0.0f : (std::abs (loud) > 0.5f ? loud : (std::abs (keptLoudness[k]) > 0.5f ? keptLoudness[k] : -50.0f));     // -50: up to 6 dB less when its band is loud
    if (want != loud) typed.setParamFromUi (pD (k), want);
    if ((typed.getParam (pTrk (k)) > 0.5f) != (m == mChase)) typed.setParamFromUi (pTrk (k), m == mChase ? 1.0f : 0.0f);
    repaint();
}
void ReckonerConsole::movesMenu (int k, juce::Component* at)
{
    static const char* t[3] = { "FIXED: stays where you set it. Use it for normal tone shaping.",
                                "WITH LOUDNESS: its gain moves when its band gets loud. Use it for harshness or mud that comes with the loud parts.",
                                "CHASE: hunts the peak it cuts or the dip it fills. Use it for a ring or a whistle that changes pitch." };
    const int cur = movesOf (k);
    juce::PopupMenu m; m.addSectionHeader (k < kNodes ? "What moves node " + juce::String (k + 1) + "?" : juce::String ("What moves the six nodes?"));
    for (int i = 0; i < 3; ++i)
    {
        bool can = k < kNodes ? canMove (k, i) : false;
        if (k >= kNodes) for (int n = 0; n < kNodes; ++n) can = can || canMove (n, i);
        m.addItem (i + 1, t[i], can, i == cur || (cur == mBoth && i > 0));
    }
    m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (at), [this, k] (int r) { if (r > 0) setMoves (k, r - 1); });
}
juce::String ReckonerConsole::movesLine (int k)
{
    const int ty = juce::jlimit (0, 5, juce::roundToInt (typed.getParam (pType (k)))), m = movesOf (k);
    if ((m == mChase || m == mBoth) && ! canMove (k, mChase)) return "SET TO CHASE, BUT ONLY A BELL OR A NOTCH CAN: IT STAYS WHERE IT IS SET.";
    if (m == mChase || m == mBoth)
        return "CHASE. HUNTS THE " + juce::String (ty == tNotch || typed.getParam (pG (k)) <= 0.0f ? "PEAK" : "DIP") + " NEAR " + juce::String (juce::roundToInt (typed.getParam (pF (k)))) + " HZ"
             + (haveView ? ". NOW " + juce::String (juce::roundToInt (view.nodeF[(size_t) k])) + " HZ, " + juce::String (view.nodeG[(size_t) k], 1) + " DB" : juce::String()) + ". FOR A RING THAT CHANGES PITCH.";
    if (m == mLoudness && ty <= tHighShelf)
    {
        const float dyn = typed.getParam (pD (k)), off = haveView ? view.nodeOffset[(size_t) k] : 0.0f;
        return juce::String (dyn < 0 ? "WITH LOUDNESS. CUTS UP TO " : "WITH LOUDNESS. LIFTS UP TO ") + juce::String (std::abs (dyn) * 0.12f, 1) + " DB WHEN ITS BAND IS OVER " + juce::String (juce::roundToInt (typed.getParam (pDT (k))))
             + " DB. NOW " + (off >= 0 ? "+" : "") + juce::String (off, 1) + ".";
    }
    return "FIXED. STAYS WHERE YOU SET IT. FOR NORMAL TONE SHAPING. THE MOVES KEY CAN CHANGE THAT.";
}
//==============================================================================
// THE LOUD EQ. Its parameters start at 0 dB, so turning it up on its own used to flatten the EQ when the sound got loud. Now this window makes the loud curve
// a copy of the quiet one when it is turned on, and moves the two together until a node is shaped on the LOUD curve. (Nothing here changes what a session or a
// preset holds until the person turns something.)
juce::RangedAudioParameter* ReckonerConsole::pairOf (int k)
{
    return loudOn() && ! loudView && juce::isPositiveAndBelow (k, kNodes) && sameLoud (k) ? paramOf (pGaleG0 + k) : nullptr;
}
void ReckonerConsole::setGain (int k, float db)
{
    const bool both = loudOn() && sameLoud (k);
    typed.setParamFromUi (pG (k), db); if (both) typed.setParamFromUi (pGaleG0 + k, db);
}
void ReckonerConsole::fillLoud()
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
void ReckonerConsole::setLoudOn (bool on)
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
        typed.setParamFromUi (pGale, 0.0f); loudView = false;
    }
    repaint();
}
// the two cells that change with MOVES keep the right tip
void ReckonerConsole::refreshTips()
{
    const int m = movesOf (sel), now = sel * 16 + m * 2 + (loudView && loudOn() ? 1 : 0);
    if (now == tipState) return;
    tipState = now;
    for (auto& c : nodeCells)
        if (const int i = c.first->paramIndex(); i >= 0)
        {
            c.first->setTooltip (typed.paramHelp (i) + " Drag up and down; double-click resets; right-click locks it from RND.");
            sk::help::setTipTitle (*c.first, juce::String (typed.info (i).name));
        }
}
// the EQ fills the window: only the graph (and the BACK key) stay; the nodes are dragged on it as before
void ReckonerConsole::setExpanded (bool on)
{
    if (on == expanded) return;
    expanded = on;
    if (on)
    {
        for (auto* c : mainComps) c->setVisible (c == specScreen || c == specHit.get() || c == expandKey || c == loudKey);
        const juce::Rectangle<int> whole (20, 64, 860, 476);
        specScreen->setBounds (whole); specHit->setBounds (whole); specScreen->setVisible (true);
        expandKey->text = "BACK"; expandKey->setBounds (806, 70, 66, 22);
        specScreen->toFront (false); specHit->toFront (false); expandKey->toFront (false);
        for (auto* c : { loudKey, curveKey[0], curveKey[1] }) c->toFront (false);
    }
    else
    {
        specScreen->setBounds (specNormal); specHit->setBounds (specNormal);
        expandKey->text = "EXPAND"; expandKey->setBounds (specNormal.getRight() - 76, specNormal.getY() + 4, 70, 20);
        setPage (0); selectNode (sel);
    }
    const auto o = on ? juce::Point<int> (20, 64) : specNormal.getPosition();
    loudKey->setTopLeftPosition (o.x + 8, o.y + 4); curveKey[0]->setTopLeftPosition (o.x + 84, o.y + 4); curveKey[1]->setTopLeftPosition (o.x + 144, o.y + 4);
    expandKey->repaint(); repaint();
}

// EXTRAS, NODES view. The grey dashed curve is the EQ as it is set; the bright curve is what it is doing now. Each chasing node shows the stretch it searches,
// the place it was set (a ring), where it is now (a bead) and where it has been (a trail).
void ReckonerConsole::drawDynamic (juce::Graphics& g, juce::Rectangle<float> scr)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    static const juce::uint32 nodeCol[kNodes] = { 0xffa78bfa, 0xffe879f9, 0xfff472b6, 0xfffb7185, 0xff6366f1, 0xff86efac };
    {   // the key to the curves
        const float y = scr.getY() + 12.0f; float x = scr.getRight() - 12.0f;
        g.setFont (mono (8.5f));
        x -= 120.0f; g.setColour (lit); g.fillRect (x, y - 1.0f, 18.0f, 2.0f); g.setColour (kTextDim); g.drawText ("NOW", juce::Rectangle<float> (x + 22.0f, y - 6.0f, 100.0f, 12.0f), juce::Justification::centredLeft, false);
        x -= 140.0f; g.setColour (kTextDim); for (float dx = 0.0f; dx < 18.0f; dx += 6.0f) g.fillRect (x + dx, y - 1.0f, 3.0f, 2.0f);
        g.drawText ("AS SET", juce::Rectangle<float> (x + 22.0f, y - 6.0f, 120.0f, 12.0f), juce::Justification::centredLeft, false);
    }
    const auto r = scr.withTrimmedTop (28.0f).withTrimmedBottom (18.0f).reduced (36.0f, 0.0f);
    const double R = 12.0;
    auto Y = [&] (double db) { return r.getY() + r.getHeight() * (float) (0.5 - db / (2.0 * R)); };
    for (double f : { 30.0, 50.0, 100.0, 200.0, 300.0, 500.0, 1000.0, 2000.0, 3000.0, 5000.0, 10000.0 })
    { g.setColour (juce::Colours::white.withAlpha ((f == 100.0 || f == 1000.0 || f == 10000.0) ? 0.09f : 0.04f)); g.drawLine (xOf (r, f), r.getY(), xOf (r, f), r.getBottom(), 1.0f); }
    g.setFont (mono (8.5f));
    for (int db = -12; db <= 12; db += 6)
    {
        g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.14f : 0.05f)); g.drawLine (r.getX(), (float) Y (db), r.getRight(), (float) Y (db), 1.0f);
        g.setColour (kTextDim.withAlpha (0.8f)); g.drawText ((db > 0 ? "+" : "") + juce::String (db), juce::Rectangle<float> (scr.getX() + 4.0f, (float) Y (db) - 6.0f, 28.0f, 12.0f), juce::Justification::centredRight, false);
    }
    for (auto m : { std::pair<double, const char*> { 100.0, "100" }, { 1000.0, "1k" }, { 10000.0, "10k" } })
    { g.setColour (kTextDim.withAlpha (0.8f)); g.drawText (m.second, juce::Rectangle<float> (xOf (r, m.first) - 20.0f, r.getBottom() + 3.0f, 40.0f, 12.0f), juce::Justification::centred, false); }
    if (haveView)                                                       // the sound, faint
    {
        juce::Path p; const float x1 = xOf (r, sk::SpecAnalyser::colHz (sk::SpecAnalyser::kCols - 1)), x0 = xOf (r, sk::SpecAnalyser::colHz (0));
        for (int c2 = 0; c2 < sk::SpecAnalyser::kCols; ++c2)
        {
            const float y = r.getBottom() - juce::jlimit (0.0f, 1.0f, (view.specIn[(size_t) c2] + 90.0f) / 80.0f) * r.getHeight();
            if (c2 == 0) p.startNewSubPath (xOf (r, sk::SpecAnalyser::colHz (c2)), y); else p.lineTo (xOf (r, sk::SpecAnalyser::colHz (c2)), y);
        }
        juce::Path fill (p); fill.lineTo (x1, r.getBottom()); fill.lineTo (x0, r.getBottom()); fill.closeSubPath();
        g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillPath (fill); g.setColour (juce::Colours::white.withAlpha (0.16f)); g.strokePath (p, juce::PathStrokeType (1.0f));
    }
    float vs[kNumParams], vl[kNumParams]; for (int i = 0; i < kNumParams; ++i) vs[i] = typed.getParam (i);
    Dsp::applyAll (vs);
    std::memcpy (vl, vs, sizeof vs);
    if (haveView) for (int k = 0; k < kNodes; ++k)
    {
        if (view.trkOn[(size_t) k]) { vl[pF (k)] = view.nodeF[(size_t) k]; vl[pQ (k)] = view.nodeQ[(size_t) k]; vl[pG (k)] = view.nodeG[(size_t) k]; }
        else vl[pG (k)] += view.nodeOffset[(size_t) k];
        vl[pG (k)] += view.nodeLoud[(size_t) k];
    }
    const float W = (float) (0.25 + 1.25 * typed.getParam (pTrkRange) * 0.01);
    if (haveView)
        for (int k = 0; k < kNodes; ++k)                                  // the stretch a chasing node searches
            if (view.trkOn[(size_t) k])
            {
                const auto c1 = juce::Colour (nodeCol[k]); const double f0 = vs[pF (k)];
                const float x0 = xOf (r, f0 / std::pow (2.0, (double) W)), x1 = xOf (r, f0 * std::pow (2.0, (double) W));
                g.setColour (c1.withAlpha (0.07f)); g.fillRect (x0, r.getY(), x1 - x0, r.getHeight());
                g.setColour (c1.withAlpha (0.6f)); g.drawLine (x0, r.getBottom() - 5.0f, x1, r.getBottom() - 5.0f, 1.0f); g.drawLine (x0, r.getBottom() - 9.0f, x0, r.getBottom() - 1.0f, 1.0f); g.drawLine (x1, r.getBottom() - 9.0f, x1, r.getBottom() - 1.0f, 1.0f);
            }
    auto curve = [&] (const float* v, juce::Colour col, float thick, bool dashed)
    {
        juce::Path p; bool first = true;
        for (int i = 0; i <= 200; ++i)
        {
            const double f = kFLo * std::pow (kFHi / kFLo, (double) i / 200.0);
            const float y = juce::jlimit (r.getY(), r.getBottom(), (float) Y (juce::jlimit (-24.0, 24.0, Dsp::responseDb (v, f))));
            if (first) { p.startNewSubPath (xOf (r, f), y); first = false; } else p.lineTo (xOf (r, f), y);
        }
        g.setColour (col);
        if (dashed) { juce::Path d; const float dl[2] = { 5.0f, 4.0f }; juce::PathStrokeType (thick).createDashedStroke (d, p, dl, 2); g.fillPath (d); }
        else g.strokePath (p, juce::PathStrokeType (thick, juce::PathStrokeType::curved));
    };
    curve (vs, kTextDim.withAlpha (0.9f), 1.3f, true);
    curve (vl, lit, 2.0f, false);
    for (int k = 0; k < kNodes; ++k)
    {
        const auto col = juce::Colour (nodeCol[k]);
        const bool dyn = haveView && view.trkOn[(size_t) k];
        const juce::Point<float> setP (xOf (r, vs[pF (k)]), (float) Y (juce::jlimit (-R, R, (double) vs[pG (k)])));
        if (dyn)
        {
            const auto& tr = trail[(size_t) k];
            if (tr.size() > 1)
                for (size_t i = 1; i < tr.size(); ++i)
                {
                    g.setColour (col.withAlpha (0.55f * (float) i / (float) tr.size()));
                    g.drawLine (xOf (r, tr[i - 1].x), (float) Y (juce::jlimit (-R, R, (double) tr[i - 1].y)), xOf (r, tr[i].x), (float) Y (juce::jlimit (-R, R, (double) tr[i].y)), 1.6f);
                }
            const juce::Point<float> nowP (xOf (r, view.nodeF[(size_t) k]), (float) Y (juce::jlimit (-R, R, (double) view.nodeG[(size_t) k])));
            g.setColour (col.withAlpha (0.5f)); g.drawLine (setP.x, setP.y, nowP.x, nowP.y, 1.0f);
            g.setColour (col.withAlpha (0.8f)); g.drawEllipse (setP.x - 6.0f, setP.y - 6.0f, 12.0f, 12.0f, 1.2f);
            sk::slate::halo (g, nowP, 14.0f, col, 0.45f);
            g.setColour (col); g.fillEllipse (nowP.x - 6.0f, nowP.y - 6.0f, 12.0f, 12.0f);
            g.setColour (juce::Colour (0xff0a0d0c)); g.setFont (mono (8.0f)); g.drawText (juce::String (k + 1), juce::Rectangle<float> (nowP.x - 6.0f, nowP.y - 5.0f, 12.0f, 10.0f), juce::Justification::centred, false);
        }
        else
        {
            g.setColour (col.withAlpha (0.55f)); g.drawEllipse (setP.x - 6.0f, setP.y - 6.0f, 12.0f, 12.0f, 1.2f);
            g.setFont (mono (8.0f)); g.drawText (juce::String (k + 1), juce::Rectangle<float> (setP.x - 6.0f, setP.y - 5.0f, 12.0f, 10.0f), juce::Justification::centred, false);
        }
    }
    bool any = false; for (int k = 0; k < kNodes; ++k) if (movesOf (k) != mFixed) any = true;
    any = any || loudOn();
    if (! any)
    {
        g.setColour (kTextDim); g.setFont (mono (9.5f));
        g.drawFittedText ("EVERY NODE STAYS PUT. SET ONE TO WITH LOUDNESS OR CHASE BELOW, PLAY, AND WATCH IT MOVE.", r.withTrimmedTop (r.getHeight() * 0.58f).reduced (40.0f, 0.0f).toNearestInt(), juce::Justification::centred, 3, 1.0f);
    }
    if (dark) sk::slate::cracks (g, scr);
}


// the Loud EQ's settings in words: the short line shown under its graph when one is pointed at (index 0..11: the cells, then the loud gain of each node)
static const char* galeCaption (int i)
{
    static const char* const t[7] = {
        "LOUD EQ: HOW FAR THE EQ MOVES TO THE LOUD CURVE WHEN THE SOUND IS LOUD. 0 = OFF, 50 = HALF-WAY, 100 = ALL THE WAY.",
        "QUIET LEVEL: AT THIS LEVEL OR QUIETER THE EQ SITS ON THE QUIET CURVE.",
        "LOUD LEVEL: AT THIS LEVEL OR LOUDER THE EQ SITS ON THE LOUD CURVE. BETWEEN THE TWO IT SLIDES.",
        "GLIDE: HOW SLOWLY IT FOLLOWS THE LEVEL. SHORT = EVERY HIT, LONG = THE SWELL OF THE SCENE.", "", "",
        "LOUD GAIN: THIS NODE'S GAIN WHEN THE SOUND IS LOUD. THE SAME AS ITS OWN GAIN = IT DOES NOT MOVE." };
    return t[juce::jlimit (0, 6, i)];
}

// EXTRAS, LOUD EQ view: two curves (quiet = the node gains on the main page, loud = the loud gains), the curve the EQ has now between them,
// and the level that drives it with the Quiet and Loud marks.
void ReckonerConsole::drawGale (juce::Graphics& g, juce::Rectangle<float> scr)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    const auto calmCol = juce::Colour (0xff6ea8ff), galeCol = juce::Colour (0xffffa24c);
    float vs[kNumParams]; for (int i = 0; i < kNumParams; ++i) vs[i] = typed.getParam (i);
    Dsp::applyAll (vs);
    const float amt = vs[pGale] * 0.01f, morph = haveView ? juce::jlimit (0.0f, 1.0f, view.galeMorph) : 0.0f;
    const float lvl = haveView ? view.galeLevelDb : -120.0f;
    float vc[kNumParams], vg[kNumParams], vn[kNumParams];
    std::memcpy (vc, vs, sizeof vs); std::memcpy (vg, vs, sizeof vs); std::memcpy (vn, vs, sizeof vs);
    float spread = 0.0f;
    for (int k = 0; k < kNodes; ++k)
    {
        const float d = vs[pGaleG0 + k] - vs[pG (k)];
        vg[pG (k)] = vs[pGaleG0 + k]; spread = std::max (spread, std::abs (d));
        if (haveView) { vn[pF (k)] = view.nodeF[(size_t) k]; vn[pQ (k)] = view.nodeQ[(size_t) k]; vn[pG (k)] = view.nodeG[(size_t) k] + amt * morph * d; }
        else vn[pG (k)] = vs[pG (k)] + amt * morph * d;
    }
    // the title row has the two keys at the left; the key to the curves is at the right
    {
        const float y = scr.getY() + 12.0f; float x = scr.getRight() - 12.0f; g.setFont (mono (8.5f));
        const char* nm[3] = { "NOW", "LOUD", "QUIET" }; const juce::Colour cc[3] = { lit, galeCol, calmCol }; const float w[3] = { 52.0f, 62.0f, 62.0f };
        for (int i = 0; i < 3; ++i) { x -= w[i] + 24.0f; g.setColour (cc[i]); g.fillRect (x, y - 1.0f, 18.0f, 2.0f); g.setColour (kTextDim); g.drawText (nm[i], juce::Rectangle<float> (x + 22.0f, y - 6.0f, w[i], 12.0f), juce::Justification::centredLeft, false); }
    }
    const auto r = juce::Rectangle<float> (scr.getX() + 36.0f, scr.getY() + 28.0f, scr.getWidth() - 36.0f - 108.0f, scr.getHeight() - 28.0f - 58.0f);
    const double R = 15.0;
    auto Y = [&] (double db) { return r.getY() + r.getHeight() * (float) (0.5 - db / (2.0 * R)); };
    for (double f : { 30.0, 50.0, 100.0, 200.0, 300.0, 500.0, 1000.0, 2000.0, 3000.0, 5000.0, 10000.0 })
    { g.setColour (juce::Colours::white.withAlpha ((f == 100.0 || f == 1000.0 || f == 10000.0) ? 0.09f : 0.04f)); g.drawLine (xOf (r, f), r.getY(), xOf (r, f), r.getBottom(), 1.0f); }
    g.setFont (mono (8.5f));
    for (int db = -12; db <= 12; db += 6)
    {
        g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.14f : 0.05f)); g.drawLine (r.getX(), (float) Y (db), r.getRight(), (float) Y (db), 1.0f);
        g.setColour (kTextDim.withAlpha (0.8f)); g.drawText ((db > 0 ? "+" : "") + juce::String (db), juce::Rectangle<float> (scr.getX() + 4.0f, (float) Y (db) - 6.0f, 28.0f, 12.0f), juce::Justification::centredRight, false);
    }
    for (auto m : { std::pair<double, const char*> { 100.0, "100" }, { 1000.0, "1k" }, { 10000.0, "10k" } })
    { g.setColour (kTextDim.withAlpha (0.8f)); g.drawText (m.second, juce::Rectangle<float> (xOf (r, m.first) - 20.0f, r.getBottom() + 3.0f, 40.0f, 12.0f), juce::Justification::centred, false); }
    auto curve = [&] (const float* v, juce::Colour col, float thick)
    {
        juce::Path p; bool first = true;
        for (int i = 0; i <= 200; ++i)
        {
            const double f = kFLo * std::pow (kFHi / kFLo, (double) i / 200.0);
            const float y = juce::jlimit (r.getY(), r.getBottom(), (float) Y (juce::jlimit (-30.0, 30.0, Dsp::responseDb (v, f))));
            if (first) { p.startNewSubPath (xOf (r, f), y); first = false; } else p.lineTo (xOf (r, f), y);
        }
        g.setColour (col); g.strokePath (p, juce::PathStrokeType (thick, juce::PathStrokeType::curved));
    };
    curve (vc, calmCol, 1.6f); curve (vg, galeCol, 1.6f); curve (vn, lit, 2.4f);
    for (int k = 0; k < kNodes; ++k)                                  // each node's place on the three curves; the one whose loud gain is pointed at is larger
    {
        const bool hot = galeHover == 6 + k;
        const double f = vn[pF (k)];
        const float rad = hot ? 5.5f : 3.0f;
        const juce::Point<float> pc (xOf (r, f), (float) Y (juce::jlimit (-R, R, (double) vc[pG (k)]))), pg (xOf (r, f), (float) Y (juce::jlimit (-R, R, (double) vg[pG (k)])));
        g.setColour (calmCol); g.fillEllipse (pc.x - rad, pc.y - rad, rad * 2.0f, rad * 2.0f);
        g.setColour (galeCol); g.fillEllipse (pg.x - rad, pg.y - rad, rad * 2.0f, rad * 2.0f);
        if (hot) { g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawText (juce::String (k + 1), juce::Rectangle<float> (pg.x - 8.0f, pg.y - 18.0f, 16.0f, 11.0f), juce::Justification::centred, false); g.drawLine (pc.x, pc.y, pg.x, pg.y, 1.0f); }
    }
    // the level that drives the morph
    {
        const float mx = r.getRight() + 14.0f;
        const auto bar = juce::Rectangle<float> (mx + 4.0f, r.getY() + 14.0f, 14.0f, r.getHeight() - 14.0f);
        auto LY = [&] (double db) { return bar.getBottom() - bar.getHeight() * (float) juce::jlimit (0.0, 1.0, (db + 60.0) / 60.0); };
        const double calmAt = vs[pCalmAt], galeAt = std::max ((double) vs[pGaleAt], calmAt + 3.0);
        g.setColour (kTextDim); g.setFont (mono (8.0f));
        g.drawText ("LEVEL", juce::Rectangle<float> (mx, r.getY() - 2.0f, 40.0f, 12.0f), juce::Justification::centredLeft, false);
        g.setColour (haveView ? lit : kTextDim); g.drawText (haveView && lvl > -99.0f ? juce::String (juce::roundToInt (lvl)) + " dB" : juce::String ("--"), juce::Rectangle<float> (mx + 36.0f, r.getY() - 2.0f, 50.0f, 12.0f), juce::Justification::centredLeft, false);
        g.setColour (kTextDim.withAlpha (0.25f)); g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (galeCol.withAlpha (0.18f)); g.fillRect (bar.getX(), LY (galeAt), bar.getWidth(), LY (60.0 * -1.0 + 60.0) - LY (galeAt) + 0.0f);   // the loud zone (top)
        g.setColour (calmCol.withAlpha (0.18f)); g.fillRect (bar.getX(), LY (calmAt), bar.getWidth(), bar.getBottom() - LY (calmAt));                      // the quiet zone (bottom)
        if (haveView && lvl > -60.0f) { g.setColour (lit.withAlpha (0.95f)); g.fillRoundedRectangle (juce::Rectangle<float> (bar.getX() + 3.0f, LY (lvl), bar.getWidth() - 6.0f, bar.getBottom() - LY (lvl)), 2.0f); }
        for (int m = 0; m < 2; ++m)
        {
            const double db = m == 0 ? galeAt : calmAt; const auto c = m == 0 ? galeCol : calmCol;
            const bool hot = galeHover == (m == 0 ? 2 : 1);
            const float y = LY (db);
            g.setColour (c); g.drawLine (bar.getX() - 4.0f, y, bar.getRight() + 4.0f, y, hot ? 2.5f : 1.4f);
            g.setFont (mono (7.5f)); g.drawText (juce::String (m == 0 ? "LOUD " : "QUIET ") + juce::String (juce::roundToInt (db)), juce::Rectangle<float> (bar.getRight() + 6.0f, y - 6.0f, 62.0f, 12.0f), juce::Justification::centredLeft, false);
        }
    }
    // the plain words
    {
        const auto cap = juce::Rectangle<float> (scr.getX() + 12.0f, scr.getBottom() - 46.0f, scr.getWidth() - 24.0f, 44.0f);
        juce::String l1;
        if (amt <= 0.0f) l1 = "THE LOUD EQ IS OFF. TURN IT ON WITH THE LOUD EQ KEY OVER THE MAIN GRAPH, OR TURN LOUD EQ UP HERE.";
        else if (spread < 0.05f) l1 = "BOTH CURVES ARE THE SAME, SO NOTHING MOVES YET. PRESS LOUD ON THE MAIN PAGE AND DRAG THE NODES.";
        else l1 = "THE SOUND IS " + juce::String (juce::roundToInt (morph * 100.0f)) + "% LOUD, SO THE EQ IS " + juce::String (juce::roundToInt (morph * amt * 100.0f)) + "% OF THE WAY TO THE LOUD CURVE.";
        g.setColour (lit); g.setFont (mono (8.5f)); g.drawFittedText (l1, cap.withHeight (12.0f).toNearestInt(), juce::Justification::centredLeft, 1, 1.0f);
        g.setColour (kTextDim); g.setFont (mono (7.5f, false));
        g.drawFittedText (galeHover >= 0 ? galeCaption (galeHover) : "POINT AT A SETTING TO SEE WHAT IT DOES. THE BLUE AND ORANGE DOTS ARE THE NODES ON THE QUIET AND LOUD CURVES.", cap.withTrimmedTop (13.0f).toNearestInt(), juce::Justification::topLeft, 3, 1.0f);
    }
    if (dark) sk::slate::cracks (g, scr);
}

void ReckonerConsole::drawGaleNote (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    g.setColour (kText); g.setFont (mono (9.5f)); g.drawText (">> WHEN TO USE THE LOUD EQ", r.withHeight (20.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (7.5f, false));
    g.drawFittedText ("FOR SOUNDS THAT SWING BETWEEN QUIET AND LOUD: WIND, CROWDS, ENGINES, LONG BOOMS. DRAW ONE EQ FOR EACH; IT SLIDES BETWEEN THEM. ON A STEADY SOUND IT IS JUST A FIXED EQ.",
                      juce::Rectangle<int> ((int) r.getX() + 10, (int) r.getY() + 22, (int) r.getWidth() - 20, 50), juce::Justification::topLeft, 5, 1.0f);
    struct Row { const char* head; const char* body; int a, b; };
    static const Row rows[5] = {
        { "LOUD EQ", "HOW FAR IT MOVES. 0 = OFF.", 0, 0 }, { "QUIET LEVEL", "QUIETER THAN THIS = QUIET CURVE.", 1, 1 }, { "LOUD LEVEL", "LOUDER THAN THIS = LOUD CURVE.", 2, 2 },
        { "GLIDE", "HOW SLOWLY IT FOLLOWS THE LEVEL.", 3, 3 }, { "LOUD GAIN 1 TO 6", "EACH NODE'S GAIN WHEN LOUD.", 6, 11 } };
    const float top = r.getY() + 76.0f, rowH = (r.getBottom() - top - 4.0f) / 5.0f;
    for (int i = 0; i < 5; ++i)
    {
        const auto row = juce::Rectangle<float> (r.getX() + 8.0f, top + rowH * (float) i, r.getWidth() - 16.0f, rowH);
        const bool hot = galeHover >= rows[i].a && galeHover <= rows[i].b;
        g.setColour ((hot ? lit : kTextDim).withAlpha (hot ? 1.0f : 0.5f)); g.fillRect (row.getX(), row.getY() + 3.0f, 3.0f, rowH - 6.0f);
        g.setFont (mono (8.0f)); g.setColour (hot ? kText : kTextDim); g.drawText (rows[i].head, row.withTrimmedLeft (9.0f).withHeight (rowH * 0.5f), juce::Justification::centredLeft, false);
        g.setFont (mono (7.5f, false)); g.setColour (hot ? lit : kTextDim.withAlpha (0.8f)); g.drawText (rows[i].body, row.withTrimmedLeft (9.0f).withTrimmedTop (rowH * 0.5f), juce::Justification::centredLeft, false);
    }
}

void ReckonerConsole::drawDynNote (juce::Graphics& g, juce::Rectangle<float> r)
{
    if (graphMode == 1) { drawGaleNote (g, r); return; }
    const auto lit = dark ? sk::slate::emberHi : kLit;
    static const juce::uint32 nodeCol[kNodes] = { 0xffa78bfa, 0xffe879f9, 0xfff472b6, 0xfffb7185, 0xff6366f1, 0xff86efac };
    g.setColour (kText); g.setFont (mono (9.5f)); g.drawText (">> WHAT MOVES THE NODES?", r.withHeight (20.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (7.5f, false));
    g.drawFittedText ("FIXED: STAYS PUT. FOR NORMAL TONE SHAPING.\nWITH LOUDNESS: ITS GAIN MOVES WHEN ITS BAND GETS LOUD. FOR HARSH OR MUDDY LOUD PARTS.\nCHASE: HUNTS A PEAK OR A DIP. FOR A RING THAT CHANGES PITCH.",
                      juce::Rectangle<int> ((int) r.getX() + 10, (int) r.getY() + 22, (int) r.getWidth() - 20, 62), juce::Justification::topLeft, 6, 1.0f);
    const float top = r.getY() + 88.0f, rowH = (r.getBottom() - top - 4.0f) / (float) kNodes;
    for (int k = 0; k < kNodes; ++k)
    {
        const auto row = juce::Rectangle<float> (r.getX() + 8.0f, top + rowH * (float) k, r.getWidth() - 16.0f, rowH);
        const bool dyn = haveView && view.trkOn[(size_t) k];
        const int ty = juce::jlimit (0, 5, juce::roundToInt (typed.getParam (pType (k))));
        const auto col = juce::Colour (nodeCol[k]);
        g.setColour (col.withAlpha (dyn ? 1.0f : 0.5f)); g.fillRect (row.getX(), row.getY() + 3.0f, 4.0f, rowH - 6.0f);
        g.setFont (mono (8.0f)); g.setColour (dyn ? kText : kTextDim);
        g.drawText (juce::String (k + 1) + " " + juce::String (kTypeNames[ty]).toUpperCase() + "  " + movesName (movesOf (k)), row.withTrimmedLeft (9.0f).withHeight (rowH * 0.5f), juce::Justification::centredLeft, false);
        juce::String l2;
        if (dyn && haveView) l2 = juce::String (juce::roundToInt (typed.getParam (pF (k)))) + ">" + juce::String (juce::roundToInt (view.nodeF[(size_t) k])) + " HZ  " + juce::String (view.nodeG[(size_t) k], 1) + " DB  Q " + juce::String (view.nodeQ[(size_t) k], 1);
        else l2 = juce::String (juce::roundToInt (typed.getParam (pF (k)))) + " HZ  " + juce::String (typed.getParam (pG (k)) + (haveView ? view.nodeOffset[(size_t) k] + view.nodeLoud[(size_t) k] : 0.0f), 1) + " DB  Q " + juce::String (typed.getParam (pQ (k)), 1);
        g.setColour (dyn ? lit : kTextDim.withAlpha (0.8f)); g.drawText (l2, row.withTrimmedLeft (9.0f).withTrimmedTop (rowH * 0.5f), juce::Justification::centredLeft, false);
        if (dyn)                                                       // how much of its gain it is using, and how far its peak sticks out
        {
            const auto bar = juce::Rectangle<float> (row.getRight() - 40.0f, row.getY() + 4.0f, 38.0f, 4.0f);
            g.setColour (kTextDim.withAlpha (0.25f)); g.fillRect (bar); g.setColour (col); g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, view.trkLevel[(size_t) k])));
        }
    }
}

sk::con::Key* ReckonerConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); markChoice (k, param); return k;
}

void ReckonerConsole::galeAutoPress()
{
    if (! galeListening) { galeListening = true; galeHeard.clear(); galeTicks = 0; return; }
    galeFinish();
}
void ReckonerConsole::galeFinish()
{
    galeListening = false;
    if (galeHeard.size() < 30) { galeAutoKey->text = "NOTHING HEARD . PLAY THE SOUND"; galeShow = 90; galeAutoKey->repaint(); return; }
    std::sort (galeHeard.begin(), galeHeard.end());
    auto pct = [this] (double p) { return galeHeard[(size_t) juce::jlimit (0, (int) galeHeard.size() - 1, (int) std::lround (p * (double) (galeHeard.size() - 1)))]; };
    float calm = juce::jlimit (-70.0f, -10.0f, std::round (pct (0.25) * 2.0f) * 0.5f);
    float gale = juce::jlimit (-50.0f, 0.0f, std::round (pct (0.92) * 2.0f) * 0.5f);
    if (gale < calm + 6.0f) { gale = juce::jmin (0.0f, calm + 6.0f); calm = juce::jmin (calm, gale - 6.0f); }
    typed.setParamFromUi (pCalmAt, calm); typed.setParamFromUi (pGaleAt, gale);
    galeAutoKey->text = "QUIET " + juce::String (calm, 1) + " . LOUD " + juce::String (gale, 1) + " dB"; galeShow = 150; galeAutoKey->repaint();
}

void ReckonerConsole::tick()
{
    // a host that stops calling the plugin while the transport is stopped leaves the last picture standing: LEARN and AUTO LEVELS must not learn it over and over
    const auto specWas = view.specLearn; const float levelWas = view.inLevel;
    if (typed.copyView (view)) haveView = true;
    const bool fresh = haveView && (view.inLevel != levelWas || view.specLearn != specWas);
    if (galeListening)
    {
        ++galeTicks;
        if (fresh && view.galeLevelDb > -70.0f) galeHeard.push_back (view.galeLevelDb);
        galeAutoKey->text = "LISTENING " + juce::String ((float) galeTicks / 30.0f, 1) + " S . PRESS WHEN DONE"; galeAutoKey->repaint();
        if (galeTicks >= 15 * 30) galeFinish();
    }
    else if (galeShow > 0 && --galeShow == 0) { galeAutoKey->text = "AUTO LEVELS"; galeAutoKey->repaint(); }
    if (learning && fresh) learner.feed (view.specLearn, view.inLevel, 1.0 / 30.0);
    if (haveFull && typed.getParam (pLearnAmt) != lastAmt) applyAmount();                     // Amount scales what LEARN found, live
    { static bool once = false; if (! once && getPage() == 0) { once = true; if (std::getenv ("SK_EXPAND") != nullptr) setExpanded (true); } }     // for the screenshot tool
    if (expanded && getPage() != 0) setExpanded (false);
    { static bool once = false; if (! once && getPage() == 1) { once = true; if (const char* gv = std::getenv ("SK_GALE_VIEW")) { graphMode = 1; galeHover = std::atoi (gv); } } }     // for the screenshot tool
    if (getPage() == 1)
    {   // the Loud EQ setting under the mouse (kept after the mouse leaves, so the caption stays while you read it); touching one shows its view
        for (int i = 0; i < 12; ++i)
            if (galeDial[i] != nullptr && galeDial[i]->isMouseOver (true) && galeHover != i) { galeHover = i; graphMode = 1; repaint(); }
    }
    if (const int pi = typed.getPresetIndex(); pi != lastPreset)                                // another preset: the note of a Loud EQ turned off belongs to the old one
    {
        if (lastPreset != -99) { typed.state->state.removeProperty ("loudOff", nullptr); typed.state->state.removeProperty ("loudAmount", nullptr); loudView = false; }
        lastPreset = pi;
    }
    if (movesKey != nullptr)
    {
        const juce::String t = juce::String (sel < kNodes ? "MOVES: " : "ALL MOVE: ") + movesName (movesOf (sel));
        if (movesKey->text != t) { movesKey->text = t; movesKey->repaint(); }
        for (int k = 0; k < kNodes; ++k)
        {
            static const char* const s[4] = { "FIXED", "LOUDNESS", "CHASE", "BOTH" };
            if (movesKeys[k] != nullptr && movesKeys[k]->text != s[movesOf (k)]) { movesKeys[k]->text = s[movesOf (k)]; movesKeys[k]->repaint(); }
        }
        const bool on = loudOn(), show = on && getPage() == 0;
        if (! on) loudView = false;
        for (auto* c : curveKey) if (c->isVisible() != show) c->setVisible (show);
        const juce::String lt = on ? "LOUD EQ ON" : "LOUD EQ";
        if (loudKey->text != lt) { loudKey->text = lt; loudKey->repaint(); }
        refreshTips();
    }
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
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
    learnScreen->repaint();
    {
        const int mode = juce::roundToInt (typed.getParam (pLearnMode));
        if (learnKey != nullptr)
        {
            const juce::String t = mode == 2 ? (learning && ! matching ? "STORE" : "SET REFERENCE") : (learning ? "APPLY" : "LISTEN");
            if (learnKey->text != t) { learnKey->text = t; learnKey->repaint(); }
            const auto want = juce::Rectangle<int> (456, 436, mode == 2 ? 130 : 216, 24);
            if (learnKey->getBounds() != want) learnKey->setBounds (want);
        }
        if (matchKey != nullptr)
        {
            if (matchKey->isVisible() != (mode == 2)) matchKey->setVisible (mode == 2);
            const juce::String t = learning && matching ? "APPLY" : "MATCH TO IT";
            if (matchKey->text != t) { matchKey->text = t; matchKey->repaint(); }
        }
    }
    for (int n = 0; n < kNodes; ++n)
    {
        const int ty = juce::roundToInt (typed.getParam (pType (n)));
        if (nodeKeys[n] != nullptr) nodeKeys[n]->text = juce::String (n + 1) + "  " + juce::String (kTypeNames[juce::jlimit (0, 5, ty)]).toUpperCase();
    }
}

ReckonerConsole::~ReckonerConsole() {}

//==============================================================================
ReckonerConsole::ReckonerConsole (ReckonerProcessor& p) : Console (p, "Reckoner", "EQ . compressor . learn", kW, kH), typed (p)
{
    // the foot of every page: Makeup and Output as long faders (made before the main page's parts, so the expanded EQ leaves them alone)
    footFaders (-1, pOutput);
    {
        auto f = std::make_unique<sk::con::Fader> (p, pMakeup, "MAKEUP"); f->foot = true; f->labelW = 58.0f; f->setBounds (32, 552, 380, 32);
        addAndMakeVisible (*f); faders.push_back (std::move (f));
    }
    const int firstChild = getNumChildComponents();
    auto hasGain = [this] { return sel >= kNodes || juce::roundToInt (typed.getParam (pType (sel))) <= tHighShelf; };      // a notch and the cuts have no gain

    //==========================================================================
    // MAIN. The glass: the chosen node (what it is, Freq, Gain | Q, Loudness, Loud Above) round the spectrum with its six nodes (drag them; click
    // the chosen one to say what it is). Under the glass the node keys; under that the compressor, Learn, and the EQ's filters and Carve.
    {
        const juce::Rectangle<int> G (30, 72, 840, 196);
        const auto P = padRect (G);
        panel ({ 20, 64, 860, 238 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawSpectrum (g, pad.reduced (1.5f)); });
        actionCell (cellRect (G, false, 0), "NODE",
                    [this] { return sel < kNodes ? juce::String (sel + 1) + " " + juce::String (kTypeNames[juce::jlimit (0, 5, juce::roundToInt (typed.getParam (pType (sel))))]).toUpperCase() : juce::String ("ALL"); },
                    [this] { return sel < kNodes ? juce::String ("CLICK: WHAT IT IS") : juce::String (typed.getParam (pAllMode) > 0.5f ? "ABSOLUTE" : "ADD"); },
                    [] { return false; },
                    [this] { if (sel < kNodes) typeMenu (sel); else typed.setParamFromUi (pAllMode, typed.getParam (pAllMode) > 0.5f ? 0.0f : 1.0f); },
                    "The chosen node and what kind it is (Bell, Low Shelf, High Shelf, Notch, Low Cut, High Cut): click to choose. With ALL chosen, click to switch between Add (the dials move the six nodes as one, on top of each node) and Absolute (every node gets the same Q, Loudness and threshold).");
        // the cells of the chosen node; the last two are Loudness and Loud Above, or the chase's Range and Speed while it chases
        auto chases = [this] { return sel < kNodes && (movesOf (sel) == mChase || movesOf (sel) == mBoth); };
        auto cell = [this] (juce::Rectangle<int> r, std::function<juce::String()> top, std::function<int()> param, std::function<bool()> grey)
        {
            auto* h = valueCell (r, {}, std::move (param), std::move (grey)); glassCells.back().top = std::move (top);
            nodeCells.push_back ({ h, 0 }); return h;
        };
        cell (cellRect (G, false, 1), [] { return juce::String ("FREQ"); }, [this] { return sel < kNodes ? pF (sel) : (int) pAllF; }, {});
        auto* gain = cell (cellRect (G, false, 2), [this] { return juce::String (loudOn() && sel < kNodes ? (loudView ? "LOUD GAIN" : "QUIET GAIN") : "GAIN"); }, [this] { return sel < kNodes ? gainOf (sel) : (int) pAllG; }, [hasGain] { return ! hasGain(); });
        {   // the loud gain moves along while nobody has shaped it
            auto down = gain->onDown, drag = gain->onDrag, up = gain->onUp, dbl = gain->onDouble; auto wheel = gain->onWheel;
            auto along = [this] { if (gainPair != nullptr) gainPair->setValueNotifyingHost (gainPair->convertTo0to1 (typed.getParam (pG (sel)))); };
            auto once = [this] (std::function<void()> f) { const int k = sel; auto* q = pairOf (k); f(); if (q != nullptr) typed.setParamFromUi (pGaleG0 + k, typed.getParam (pG (k))); };
            gain->onDown = [this, down] (const juce::MouseEvent& ev) { gainPair = pairOf (sel); if (gainPair != nullptr) gainPair->beginChangeGesture(); down (ev); };
            gain->onDrag = [drag, along] (const juce::MouseEvent& ev) { drag (ev); along(); };
            gain->onUp = [this, up] (const juce::MouseEvent& ev) { up (ev); if (gainPair != nullptr) gainPair->endChangeGesture(); gainPair = nullptr; };
            gain->onDouble = [once, dbl] (const juce::MouseEvent& ev) { once ([&] { dbl (ev); }); };
            gain->onWheel = [once, wheel] (const juce::MouseEvent& ev, float dy) { once ([&] { wheel (ev, dy); }); };
        }
        cell (cellRect (G, true, 0), [] { return juce::String ("Q"); }, [this] { return sel < kNodes ? pQ (sel) : (int) pAllQ; }, {});
        cell (cellRect (G, true, 1), [chases] { return juce::String (chases() ? "CHASE RANGE" : "LOUDNESS"); }, [this, chases] { return chases() ? (int) pTrkRange : (sel < kNodes ? pD (sel) : (int) pAllD); }, [hasGain, chases] { return ! chases() && ! hasGain(); });
        cell (cellRect (G, true, 2), [chases] { return juce::String (chases() ? "CHASE SPEED" : "LOUD ABOVE"); }, [this, chases] { return chases() ? (int) pTrkSpeed : (sel < kNodes ? pDT (sel) : (int) pAllDT); },
              [this, hasGain, chases] { return ! chases() && (! hasGain() || (sel < kNodes && movesOf (sel) == mFixed)); });
        specHit = std::make_unique<SpecHit> (*this, p); specHit->setBounds (P); addAndMakeVisible (*specHit); reg (*specHit);
        specNormal = P;
        expandKey = key ("EXPAND", { P.getRight() - 76, P.getY() + 4, 70, 20 }, 8.5f, [this] { return expanded; }, [this] { setExpanded (! expanded); }, "Make the EQ fill the whole window so the nodes are easier to drag. Click again (BACK) to return.");
        loudKey = key ("LOUD EQ", { P.getX() + 8, P.getY() + 4, 72, 20 }, 8.5f, [this] { return loudOn(); }, [this] { setLoudOn (! loudOn()); },
                       "A second EQ curve for when the sound is loud. Use it on sounds that swing between quiet and loud: wind, crowds, engines, long booms. On: the loud curve starts as a copy of your EQ, so nothing changes until you press LOUD and drag the nodes. The levels it moves between are on the EXTRAS page.");
        curveKey[0] = key ("QUIET", { P.getX() + 84, P.getY() + 4, 56, 20 }, 8.5f, [this] { return ! loudView; }, [this] { loudView = false; repaint(); }, "The nodes draw the QUIET curve (blue): your normal EQ. A node you have not shaped on the LOUD curve moves there too.");
        curveKey[1] = key ("LOUD", { P.getX() + 144, P.getY() + 4, 56, 20 }, 8.5f, [this] { return loudView; }, [this] { loudView = true; if (sel >= kNodes) selectNode (0); repaint(); }, "The nodes draw the LOUD curve (orange): the tone you want when the sound is loud. Double-click a node to put it back on the quiet curve.");
    }
    // the big EQ screen, shown only while the EQ is expanded (on a page of its own, so the page keys never show it)
    beginPage (9);
    specScreen = screen ({ 20, 64, 860, 476 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSpectrum (g, r); });
    beginPage (0);
    // the node keys under the glass (they say what each node is), ALL, and what moves the node
    for (int n = 0; n < kNodes; ++n)
        nodeKeys[n] = key (juce::String (n + 1), { 30 + n * 104, 274, 100, 24 }, 8.5f, [this, n] { return sel == n; }, [this, n] { selectNode (n); }, "Choose this node: it shows in the cells on the glass. Or click its dot on the spectrum; click it again to choose what kind of node it is.");
    allKey = key ("ALL", { 654, 274, 60, 24 }, 9.0f, [this] { return sel == kNodes; }, [this] { selectNode (kNodes); }, "ALL NODES: the cells move the six nodes as one (on top of each node, or the same Q, Loudness and threshold on every node).");
    movesKey = key ("", { 718, 274, 152, 24 }, 8.5f, [this] { return movesOf (sel) != mFixed; }, [this] { movesMenu (sel, movesKey); },
        "What moves this node. FIXED: it stays where you set it (normal tone shaping). WITH LOUDNESS: its gain moves when its band gets loud (harshness or mud in the loud parts). CHASE: it hunts the peak it cuts or the dip it fills (a ring that changes pitch). Click to choose.");
    // the compressor
    card ({ 20, 310, 420, 230 }, "THE COMPRESSOR");
    compScreen = screen ({ 28, 332, 156, 136 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawComp (g, r); });
    toggleKey (pAuto, "AUTO", { 28, 474, 76, 26 }, 9.5f); toggleKey (pCompOn, "COMP ON", { 108, 474, 76, 26 }, 9.0f);
    choiceKeys (pOrder, { "EQ>COMP", "COMP>EQ" }, { 28, 504, 76, 28 }, 80, 0, 9.0f);
    {
        const int ps[8] = { pCompThresh, pRatio, pAttack, pRelease, pKnee, pCharacter, pScHP, pCompMix };
        const char* nm[8] = { "Threshold", "Ratio", "Attack", "Release", "Knee", "Character", "Side HP", "Comp Mix" };
        for (int i = 0; i < 8; ++i) dial (ps[i], nm[i], { 188 + (i % 4) * 62, 330 + (i / 4) * 102, 62, 98 });
    }
    // learn: the mode keys, what it does, the key that follows the steps, Amount, Undo, the Fix layer and whether the nodes it places follow the sound
    card ({ 448, 310, 232, 230 }, "LEARN");
    choiceKeys (pLearnMode, { "FIX THIS", "GIVE AWAY", "MATCH REF" }, { 456, 332, 70, 22 }, 73, 0, 8.0f);
    learnScreen = screen ({ 456, 358, 216, 74 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawLearn (g, r); });
    learnKey = key ("LISTEN", { 456, 436, 216, 24 }, 10.0f, [this] { return learning && ! matching; }, [this] { learnPress(); }, "Fix and Copy: press LISTEN, play a sound, press APPLY. Match: press SET REFERENCE, play the sound to copy, press STORE, then use MATCH TO IT.");
    matchKey = key ("MATCH TO IT", { 590, 436, 82, 24 }, 8.5f, [this] { return learning && matching; }, [this] { matchPress(); }, "After a reference is stored: press MATCH TO IT, play the sound to change, press APPLY. Reckoner sets the nodes and the compressor to make it sound like the reference.");
    fader (pLearnAmt, "AMOUNT", { 456, 463, 150, 24 }, 54.0f)->pillW = 46.0f;
    key ("UNDO", { 610, 463, 62, 24 }, 9.0f, [] { return false; }, [this] { learnUndo(); }, "Put the nodes and the compressor back as they were before the last Learn.");
    toggleKey (pFixOn, "FIX LAYER", { 456, 490, 70, 22 }, 8.5f);
    fader (pFixFollow, "", { 530, 489, 142, 24 }, 6.0f)->pillW = 46.0f;
    toggleKey (pLearnFollow, "THE NODES IT PLACES CHASE", { 456, 515, 216, 20 }, 8.5f);
    // the EQ's filters with their resonance, what the EQ works on, and Carve
    card ({ 688, 310, 192, 230 }, "FILTERS AND CARVE");
    {
        auto row = [] (int i) { return juce::Rectangle<int> (696, 330 + 26 * i, 176, 22); };
        auto cap = [this, row] (const char* t, int i) { label (t, row (i).withWidth (56).toFloat().withTrimmedTop (5.0f).withHeight (12.0f)); };
        auto slot = [this, row] (int p, const char* t, int i) { auto* f = fader (p, t, row (i), 52.0f); f->pillW = 58.0f; return f; };
        slot (pHP, "HP", 0); slot (pHPRes, "HP RES", 1); slot (pLP, "LP", 2); slot (pLPRes, "LP RES", 3);
        cap ("EQ ON", 4); cycleKey (pEqMode, row (4).withTrimmedLeft (52));
        cap ("CARVE", 5); choiceKeys (pCarveMode, { "OFF", "SEND", "RECV" }, { 748, 460, 39, 22 }, 42, 0, 8.0f);
        cap ("CHANNEL", 6); cycleKey (pCarveSlot, row (6).withTrimmedLeft (52));
        slot (pCarveDepth, "DEPTH", 7);
    }
    selectNode (sel);

    //==========================================================================
    // PAGE 2 (EXTRAS: what moves the nodes, and the Loud EQ) and PAGE 3 (COMP: the multiband compressor)
    for (int i = firstChild; i < getNumChildComponents(); ++i) mainComps.push_back (getChildComponent (i));
    thirdPageKey ("COMP", "The COMP page, the multiband compressor: 3 or 4 bands, each with its own threshold, ratio, attack, release and gain.");
    beginPage (1);
    {
        const juce::Rectangle<int> G (30, 72, 840, 220);
        const auto P = padRect (G);
        const float split = 420.0f;
        panel ({ 20, 64, 860, 236 });
        glass (G, [this, split] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            const auto gr = pad.withWidth (split).withTrimmedTop (22.0f);                                // the keys sit above the graph's own key
            if (graphMode == 1) drawGale (g, gr); else drawDynamic (g, gr);
            g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect (pad.getX() + split, pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f);
            drawDynNote (g, pad.withTrimmedLeft (split + 1.0f).reduced (2.0f, 2.0f));
        });
        // the Loud EQ's cells (pointing at one shows its view and says what it does, as the loud gains below do)
        auto* amount = valueCell (cellRect (G, false, 0, 2), "LOUD EQ", pGale);
        {   // turned up from 0 here: the loud curve starts as a copy of the quiet one, as with the key on the main page
            auto down = amount->onDown; auto wheel = amount->onWheel;
            amount->onDown = [this, down] (const juce::MouseEvent& ev) { if (! loudOn()) fillLoud(); down (ev); };
            amount->onWheel = [this, wheel] (const juce::MouseEvent& ev, float dy) { if (! loudOn() && dy > 0.0f) fillLoud(); wheel (ev, dy); };
        }
        galeDial[0] = amount;
        galeDial[3] = valueCell (cellRect (G, false, 1, 2), "GLIDE", pGust);
        galeDial[2] = valueCell (cellRect (G, true, 0, 2), "LOUD LEVEL", pGaleAt);
        galeDial[1] = valueCell (cellRect (G, true, 1, 2), "QUIET LEVEL", pCalmAt);
        modeKey[0] = key ("NODES", { P.getX() + 8, P.getY() + 4, 64, 18 }, 8.5f, [this] { return graphMode == 0; }, [this] { graphMode = 0; repaint(); }, "Show what moves the nodes: the EQ as it is set against the EQ now.");
        modeKey[1] = key ("LOUD EQ", { P.getX() + 76, P.getY() + 4, 72, 18 }, 8.5f, [this] { return graphMode == 1; }, [this] { graphMode = 1; repaint(); }, "Show the Loud EQ: the quiet curve, the loud curve, the curve the EQ has now between them, and the level that moves it.");
        galeAutoKey = key ("AUTO LEVELS", { P.getX() + (int) split - 120, P.getY() + 4, 112, 18 }, 8.5f, [this] { return galeListening; }, [this] { galeAutoPress(); },
                           "Sets Quiet Level and Loud Level for you: press it, play the sound for a few seconds (its quiet and its loud parts), then press it again (or wait 15 s).");
    }
    // what moves each node, its loud gain, how far and fast a node chases, how fast Loudness acts
    card ({ 20, 308, 860, 120 }, "WHAT MOVES EACH NODE, AND ITS GAIN ON THE LOUD CURVE");
    for (int k = 0; k < kNodes; ++k)
    {
        const int x = 28 + k * 80;
        label (juce::String ("NODE ") + juce::String (k + 1), { (float) x, 330.0f, 76.0f, 11.0f }, true, juce::Justification::centred);
        movesKeys[k] = key ("", { x, 344, 76, 24 }, 8.5f, [this, k] { return movesOf (k) != mFixed; }, [this, k] { movesMenu (k, movesKeys[k]); }, "What moves node " + juce::String (k + 1) + ": FIXED, WITH LOUDNESS or CHASE. Click to choose; the menu says when to use each.");
        markChoice (movesKeys[k], pTrk (k));
        galeDial[6 + k] = dial (pGaleG0 + k, "Loud Gain", { x, 370, 76, 56 });
    }
    dial (pTrkRange, "Chase Range", { 512, 328, 90, 98 }); dial (pTrkSpeed, "Chase Speed", { 604, 328, 90, 98 }); dial (pDynAtk, "Loudness Atk", { 696, 328, 90, 98 }); dial (pDynRel, "Loudness Rel", { 788, 328, 88, 98 });
    // the channels and the analyzer
    card ({ 20, 436, 560, 104 }, "THE CHANNELS");
    {
        static const char* nm[kPairs] = { "L R", "C", "LFE", "Ls Rs", "Lsr Rsr" };
        for (int i = 0; i < kPairs; ++i)
        {
            const int x = 28 + i * 110;
            label (nm[i], { (float) x, 454.0f, 106.0f, 11.0f }, true, juce::Justification::centred);
            toggleKey (pChOn0 + i, "ON", { x, 468, 46, 20 }, 9.0f); toggleKey (pChLink0 + i, "LINK", { x, 490, 46, 20 }, 8.5f);
            cycleKey (pChMode0 + i, { x, 512, 46, 22 });
            dial (pChTrim0 + i, "Trim", { x + 48, 464, 58, 72 });
        }
    }
    card ({ 588, 436, 292, 104 }, "THE ANALYZER");
    {
        const char* nm[3] = { "SPEED", "RANGE", "SLOPE" }; const int ps[3] = { pAnSpeed, pAnRange, pAnSlope };
        for (int i = 0; i < 3; ++i) { label (nm[i], { 598.0f, 462.0f + (float) i * 25.0f, 56.0f, 12.0f }, true); cycleKey (ps[i], { 656, 456 + i * 25, 216, 22 }); }
    }

    //==========================================================================
    // PAGE 3: the multiband compressor. The glass: Bands, Cross 1 | Cross 2, Cross 3 round the bands; a card for each band.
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

    beginPage (0);
    if (learnKey != nullptr) keepFlat (*learnKey);                             // LISTEN grows and shrinks, MATCH TO IT comes and goes with the mode
    if (matchKey != nullptr) keepFlat (*matchKey);
    enable3D (ReckonerAssets::getNamedResource, "Reckoner");                       // the 3D look (a test, off by default): plates for every page in Assets/
}
