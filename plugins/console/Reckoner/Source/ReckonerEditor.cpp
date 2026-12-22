#include "ReckonerEditor.h"
#include "ReckonerAssets.h"
#include <algorithm>
#include <cmath>

using namespace rkn;
using namespace sk::con;

namespace
{
    const juce::Colour kNodeCol[kNodes] = { juce::Colour (0xffff8f6a), juce::Colour (0xffe8e070), juce::Colour (0xff9be88a), juce::Colour (0xff4fd8ff), juce::Colour (0xff9a8cff), juce::Colour (0xffff6fb5) };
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

// the mouse over the spectrum: pick a node, drag it (frequency and gain), wheel for Q, double-click to flatten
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
        pf = proc.state->getParameter (proc.info (pF (k)).id); pg = proc.state->getParameter (proc.info (pG (k)).id);
        if (pf) pf->beginChangeGesture(); if (pg) pg->beginChangeGesture();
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
        if (pg) pg->setValueNotifyingHost (pg->convertTo0to1 ((float) std::round (db * 10.0) / 10.0f));
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (pf) pf->endChangeGesture(); if (pg) pg->endChangeGesture(); pf = pg = nullptr;
        const int n = k; k = -1;
        if (n >= 0 && wasSel && ! moved && e.getNumberOfClicks() < 2) owner.typeMenu (n);         // a click on the node that is already chosen: what is it? (1.22.0: a left click too; mouseUp still holds the button released, so only a right click opened it)
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int n = pick (e.position);
        if (n < 0) return;
        if (auto* q = proc.state->getParameter (proc.info (pG (n)).id)) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (0.0f)); q->endChangeGesture(); }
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
            const juce::Point<float> c (owner.xOf (r, proc.getParam (pF (n))), owner.yOf (r, juce::jlimit (-kRange, kRange, (double) proc.getParam (pG (n)))));
            const float d = p.getDistanceFrom (c); if (d < bd) { bd = d; best = n; }
        }
        return best;
    }
    ReckonerConsole& owner; sk::SkProcessorBase& proc;
    juce::RangedAudioParameter *pf = nullptr, *pg = nullptr; int k = -1; bool wasSel = false, moved = false;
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
        if (typed.getParam (pCarveMode) > 0.5f) { g.setFont (mono (9.0f)); g.setColour (on ? lit : kTextDim); g.drawText (">> CARVE  " + a, scr.withHeight (22.0f).reduced (12.0f, 0.0f).withTrimmedRight (140.0f), juce::Justification::centredLeft, false); }
    }
    // the whole curve, thin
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
        const juce::Point<float> c (xOf (r, typed.getParam (pF (n))), yOf (r, juce::jlimit (-kRange, kRange, (double) typed.getParam (pG (n)))));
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
        const float dyn = typed.getParam (pD (sel));
        info = juce::String (">> NODE ") + juce::String (sel + 1) + " " + juce::String (kTypeNames[juce::jlimit (0, 5, juce::roundToInt (typed.getParam (pType (sel))))]).toUpperCase() + "  " + juce::String (juce::roundToInt (typed.getParam (pF (sel)))) + " HZ  "
             + juce::String (typed.getParam (pG (sel)), 1) + " DB  Q " + juce::String (typed.getParam (pQ (sel)), 2) + (std::abs (dyn) > 0.5f ? "  LOUDNESS " + juce::String (juce::roundToInt (dyn)) + "%" : (typed.getParam (pTrk (sel)) > 0.5f ? "  FOLLOWS THE SOUND" : "  STATIC"));
    }
    const auto line = scr.withTrimmedTop (scr.getHeight() - 16.0f).reduced (12.0f, 0.0f);
    const float cx = promptLine (g, line, mono (9.0f));
    if (cx == line.getX()) g.drawText (info, line, juce::Justification::centredLeft, false);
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
        typed.setParamFromUi (pF (k), nf.f); typed.setParamFromUi (pG (k), 0.0f); typed.setParamFromUi (pQ (k), nf.q);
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
        for (int p : { pType (k), pD (k), pF (k), pG (k), pQ (k), pTrk (k) }) typed.setParamFromUi (p, undoSnap[(size_t) p]);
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

// the note in the free corner of the node panel: what the node does (static, follows the sound, loudness) or what ALL NODES does
void ReckonerConsole::drawNodeNote (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    juce::String head, body; bool hot = false;
    if (sel >= kNodes)
    {
        head = ">> ALL NODES";
        body = typed.getParam (pAllMode) > 0.5f ? "ABSOLUTE: EVERY NODE GETS THE SAME Q, LOUDNESS AND THRESHOLD. GAIN AND FREQ STILL ADD."
                                                : "ADD: THESE DIALS MOVE THE SIX NODES AS ONE, ON TOP OF EACH NODE'S OWN SETTING.";
    }
    else if (typed.getParam (pTrk (sel)) > 0.5f)
    {
        head = ">> DYNAMIC: FOLLOWS THE SOUND"; hot = true;
        const int ty = juce::roundToInt (typed.getParam (pType (sel)));
        if (ty != tBell && ty != tNotch) body = "ONLY BELL AND NOTCH NODES CAN FOLLOW. THIS ONE STAYS WHERE IT IS SET.";
        else if (haveView) body = "NOW " + juce::String (juce::roundToInt (view.nodeF[(size_t) sel])) + " HZ  " + juce::String (view.nodeG[(size_t) sel], 1) + " DB  Q " + juce::String (view.nodeQ[(size_t) sel], 1) + ". THE SET GAIN IS THE MOST IT DOES. RANGE AND SPEED: EXTRAS.";
    }
    else
    {
        const float dyn = typed.getParam (pD (sel)), thr = typed.getParam (pDT (sel));
        head = ">> STATIC";
        if (std::abs (dyn) < 0.5f) body = "STAYS WHERE YOU SET IT. DYNAMIC (KEY ABOVE) MAKES IT FOLLOW THE SOUND; LOUDNESS MAKES ITS GAIN MOVE WITH ITS BAND.";
        else
        {
            const float off = haveView ? view.nodeOffset[(size_t) sel] : 0.0f;
            body = juce::String (dyn < 0 ? "LOUDNESS: CUTS UP TO " : "LOUDNESS: LIFTS UP TO ") + juce::String (std::abs (dyn) * 0.12f, 1) + " DB OVER " + juce::String (juce::roundToInt (thr)) + " DB.  NOW " + (off >= 0 ? "+" : "") + juce::String (off, 1) + " DB.";
            hot = true;
        }
    }
    g.setFont (mono (8.5f)); g.setColour (kText); g.drawText (head, r.withHeight (14.0f).reduced (8.0f, 2.0f), juce::Justification::centredLeft, false);
    g.setFont (mono (7.5f, false)); g.setColour (hot ? lit : kTextDim);
    g.drawFittedText (body, r.reduced (8.0f, 15.0f).toNearestInt(), juce::Justification::topLeft, 4, 1.0f);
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
        typed.setParamFromUi (pG (k), wroteG[k]); wroteG[k] = typed.getParam (pG (k));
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

void ReckonerConsole::toggleFollow()
{
    if (sel < kNodes) { typed.setParamFromUi (pTrk (sel), typed.getParam (pTrk (sel)) > 0.5f ? 0.0f : 1.0f); return; }
    bool anyStatic = false; for (int k = 0; k < kNodes; ++k) if (typed.getParam (pTrk (k)) < 0.5f) anyStatic = true;
    for (int k = 0; k < kNodes; ++k) typed.setParamFromUi (pTrk (k), anyStatic ? 1.0f : 0.0f);
}

// the EQ fills the window: only the graph (and the BACK key) stay; the nodes are dragged on it as before
void ReckonerConsole::setExpanded (bool on)
{
    if (on == expanded) return;
    expanded = on;
    if (on)
    {
        for (auto* c : mainComps) c->setVisible (c == specScreen || c == specHit.get() || c == expandKey);
        const juce::Rectangle<int> whole (20, 64, 860, 476);
        specScreen->setBounds (whole); specHit->setBounds (whole); specScreen->setVisible (true);
        expandKey->text = "BACK"; expandKey->setBounds (806, 70, 66, 22);
        specScreen->toFront (false); specHit->toFront (false); expandKey->toFront (false);
    }
    else
    {
        specScreen->setBounds (specNormal); specHit->setBounds (specNormal);
        expandKey->text = "EXPAND"; expandKey->setBounds (specNormal.getRight() - 76, specNormal.getY() + 4, 70, 20);
        setPage (0); selectNode (sel);
    }
    expandKey->repaint(); repaint();
}

// EXTRAS: the dynamic nodes. The grey dashed curve is the EQ as it is set (static); the bright curve is what it is doing now. Each dynamic node shows the stretch it searches,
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
        g.drawText ("AS SET (STATIC)", juce::Rectangle<float> (x + 22.0f, y - 6.0f, 120.0f, 12.0f), juce::Justification::centredLeft, false);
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
    }
    const float W = (float) (0.25 + 1.25 * typed.getParam (pTrkRange) * 0.01);
    if (haveView)
        for (int k = 0; k < kNodes; ++k)                                  // the stretch a dynamic node searches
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
    bool any = false; for (int k = 0; k < kNodes; ++k) if (typed.getParam (pTrk (k)) > 0.5f) any = true;
    if (! any)
    {
        g.setColour (kTextDim); g.setFont (mono (9.5f));
        g.drawFittedText ("NO NODE IS DYNAMIC YET. SET A NODE TO DYNAMIC BELOW (OR TURN ON NODES FOLLOW ON THE MAIN PAGE AND LEARN A SOUND), PLAY, AND WATCH IT FOLLOW THE SOUND.", r.withTrimmedTop (r.getHeight() * 0.58f).reduced (40.0f, 0.0f).toNearestInt(), juce::Justification::centred, 3, 1.0f);
    }
    if (dark) sk::slate::cracks (g, scr);
}


// the Gale knobs in words: the short line shown under the Gale graph when a knob is pointed at (index 0..11 as in the row of knobs on EXTRAS)
static const char* galeCaption (int i)
{
    static const char* t[12] = {
        "GALE: HOW FAR THE EQ MOVES FROM THE CALM CURVE TO THE GALE CURVE WHEN THE SOUND IS LOUD. 0 = OFF (A PLAIN EQ), 100 = ALL THE WAY.",
        "CALM LEVEL: AT THIS LEVEL OR QUIETER THE EQ SITS ON THE CALM CURVE (THE NODE GAINS ON THE MAIN PAGE). DRAG IT TO MOVE THE LOW MARK ON THE METER.",
        "GALE LEVEL: AT THIS LEVEL OR LOUDER THE EQ SITS ON THE GALE CURVE. BETWEEN THE TWO LEVELS IT MORPHS SMOOTHLY.",
        "GUST: HOW SLOWLY THE MORPH FOLLOWS THE LEVEL. SHORT FOLLOWS EVERY HIT; LONG FOLLOWS THE SWELL OF A WHOLE SCENE.",
        "HP RES: RESONANCE OF THE HIGH-PASS FILTER. NOT PART OF GALE: UP, IT RINGS AT ITS CORNER.",
        "LP RES: RESONANCE OF THE LOW-PASS FILTER. NOT PART OF GALE: UP, IT RINGS AT ITS CORNER.",
        "LOUD GAIN, NODE 1: WHERE NODE 1'S GAIN GOES WHEN THE SOUND IS LOUD (ITS GAIN ON THE MAIN PAGE IS WHERE IT SITS WHEN QUIET).",
        "LOUD GAIN, NODE 2: WHERE NODE 2'S GAIN GOES WHEN THE SOUND IS LOUD (ITS GAIN ON THE MAIN PAGE IS WHERE IT SITS WHEN QUIET).",
        "LOUD GAIN, NODE 3: WHERE NODE 3'S GAIN GOES WHEN THE SOUND IS LOUD (ITS GAIN ON THE MAIN PAGE IS WHERE IT SITS WHEN QUIET).",
        "LOUD GAIN, NODE 4: WHERE NODE 4'S GAIN GOES WHEN THE SOUND IS LOUD (ITS GAIN ON THE MAIN PAGE IS WHERE IT SITS WHEN QUIET).",
        "LOUD GAIN, NODE 5: WHERE NODE 5'S GAIN GOES WHEN THE SOUND IS LOUD (ITS GAIN ON THE MAIN PAGE IS WHERE IT SITS WHEN QUIET).",
        "LOUD GAIN, NODE 6: WHERE NODE 6'S GAIN GOES WHEN THE SOUND IS LOUD (ITS GAIN ON THE MAIN PAGE IS WHERE IT SITS WHEN QUIET)." };
    return t[juce::jlimit (0, 11, i)];
}

// EXTRAS, GALE view: two curves (Calm = the node gains on the main page, Gale = the Gale gains, scaled by the Gale amount), the curve the EQ has now between them,
// and the level that drives the morph with the Calm and Gale marks.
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
        vg[pG (k)] = vs[pG (k)] + amt * d; spread = std::max (spread, std::abs (amt * d));
        if (haveView) { vn[pF (k)] = view.nodeF[(size_t) k]; vn[pQ (k)] = view.nodeQ[(size_t) k]; vn[pG (k)] = view.nodeG[(size_t) k] + amt * morph * d; }
        else vn[pG (k)] = vs[pG (k)] + amt * morph * d;
    }
    // the title row has the two keys at the left; the key to the curves is at the right
    {
        const float y = scr.getY() + 12.0f; float x = scr.getRight() - 12.0f; g.setFont (mono (8.5f));
        const char* nm[3] = { "NOW", "GALE", "CALM" }; const juce::Colour cc[3] = { lit, galeCol, calmCol }; const float w[3] = { 52.0f, 62.0f, 62.0f };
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
    for (int k = 0; k < kNodes; ++k)                                  // each node's place on the three curves; the one whose Loud gain knob is pointed at is larger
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
        g.setColour (galeCol.withAlpha (0.18f)); g.fillRect (bar.getX(), LY (galeAt), bar.getWidth(), LY (60.0 * -1.0 + 60.0) - LY (galeAt) + 0.0f);   // the Gale zone (top)
        g.setColour (calmCol.withAlpha (0.18f)); g.fillRect (bar.getX(), LY (calmAt), bar.getWidth(), bar.getBottom() - LY (calmAt));                      // the Calm zone (bottom)
        if (haveView && lvl > -60.0f) { g.setColour (lit.withAlpha (0.95f)); g.fillRoundedRectangle (juce::Rectangle<float> (bar.getX() + 3.0f, LY (lvl), bar.getWidth() - 6.0f, bar.getBottom() - LY (lvl)), 2.0f); }
        for (int m = 0; m < 2; ++m)
        {
            const double db = m == 0 ? galeAt : calmAt; const auto c = m == 0 ? galeCol : calmCol;
            const bool hot = galeHover == (m == 0 ? 2 : 1);
            const float y = LY (db);
            g.setColour (c); g.drawLine (bar.getX() - 4.0f, y, bar.getRight() + 4.0f, y, hot ? 2.5f : 1.4f);
            g.setFont (mono (7.5f)); g.drawText (juce::String (m == 0 ? "GALE " : "CALM ") + juce::String (juce::roundToInt (db)), juce::Rectangle<float> (bar.getRight() + 6.0f, y - 6.0f, 62.0f, 12.0f), juce::Justification::centredLeft, false);
        }
    }
    // the plain words
    {
        const auto cap = juce::Rectangle<float> (scr.getX() + 12.0f, scr.getBottom() - 46.0f, scr.getWidth() - 24.0f, 44.0f);
        juce::String l1;
        if (amt <= 0.0f) l1 = "GALE IS OFF (AMOUNT 0): THE EQ STAYS ON THE CALM CURVE. TURN GALE UP TO MORPH.";
        else if (spread < 0.05f) l1 = "THE CALM AND GALE CURVES ARE THE SAME: SET THE LOUD GAINS (N1 TO N6) AND THE EQ HAS SOMEWHERE TO GO.";
        else l1 = "QUIET = CALM CURVE, LOUD = GALE CURVE.  NOW " + juce::String (juce::roundToInt (morph * 100.0f)) + "% OF THE WAY TO GALE.";
        g.setColour (lit); g.setFont (mono (8.5f)); g.drawFittedText (l1, cap.withHeight (12.0f).toNearestInt(), juce::Justification::centredLeft, 1, 1.0f);
        g.setColour (kTextDim); g.setFont (mono (7.5f, false));
        g.drawFittedText (galeHover >= 0 ? galeCaption (galeHover) : "POINT AT A KNOB BELOW TO SEE WHAT IT DOES. THE BLUE AND ORANGE DOTS ARE THE NODES ON THE CALM AND GALE CURVES.", cap.withTrimmedTop (13.0f).toNearestInt(), juce::Justification::topLeft, 3, 1.0f);
    }
    if (dark) sk::slate::cracks (g, scr);
}

void ReckonerConsole::drawGaleNote (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    g.setColour (kText); g.setFont (mono (9.5f)); g.drawText (">> HOW GALE WORKS", r.withHeight (20.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (7.5f, false));
    g.drawFittedText ("THE EQ HAS TWO SETS OF GAINS: CALM (THE NODE GAINS ON THE MAIN PAGE) AND GALE (THE LOUD GAINS BELOW). AS THE SOUND GETS LOUDER, THE EQ SLIDES FROM ONE TO THE OTHER.",
                      juce::Rectangle<int> ((int) r.getX() + 10, (int) r.getY() + 22, (int) r.getWidth() - 20, 50), juce::Justification::topLeft, 5, 1.0f);
    struct Row { const char* head; const char* body; int a, b; };
    static const Row rows[5] = {
        { "GALE", "HOW FAR IT MOVES. 0 = OFF.", 0, 0 }, { "CALM LEVEL", "QUIETER THAN THIS = CALM CURVE.", 1, 1 }, { "GALE LEVEL", "LOUDER THAN THIS = GALE CURVE.", 2, 2 },
        { "GUST", "HOW SLOWLY IT FOLLOWS THE LEVEL.", 3, 3 }, { "N1 TO N6 LOUD", "EACH NODE'S GAIN WHEN LOUD.", 6, 11 } };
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
    g.setColour (kText); g.setFont (mono (9.5f)); g.drawText (">> DYNAMIC OR STATIC?", r.withHeight (20.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (7.5f, false));
    g.drawFittedText ("THE MAIN PAGE IS A STATIC EQ: EVERY NODE STAYS WHERE YOU SET IT. A DYNAMIC NODE FOLLOWS THE SOUND INSTEAD: IT MOVES TO THE PEAK IT CUTS (OR THE DIP IT FILLS), AND ITS GAIN AND Q MOVE WITH IT. THE GAIN YOU SET IS THE MOST IT DOES.",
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
        g.drawText (juce::String (k + 1) + " " + juce::String (kTypeNames[ty]).toUpperCase() + (dyn ? "  DYNAMIC" : "  STATIC"), row.withTrimmedLeft (9.0f).withHeight (rowH * 0.5f), juce::Justification::centredLeft, false);
        juce::String l2;
        if (dyn && haveView) l2 = juce::String (juce::roundToInt (typed.getParam (pF (k)))) + ">" + juce::String (juce::roundToInt (view.nodeF[(size_t) k])) + " HZ  " + juce::String (view.nodeG[(size_t) k], 1) + " DB  Q " + juce::String (view.nodeQ[(size_t) k], 1);
        else l2 = juce::String (juce::roundToInt (typed.getParam (pF (k)))) + " HZ  " + juce::String (typed.getParam (pG (k)), 1) + " DB  Q " + juce::String (typed.getParam (pQ (k)), 1);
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
    galeAutoKey->text = "CALM " + juce::String (calm, 1) + " . GALE " + juce::String (gale, 1) + " dB"; galeShow = 150; galeAutoKey->repaint();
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
    {   // the Gale knob under the mouse (kept after the mouse leaves, so the caption stays while you read it); touching one shows the Gale view
        for (int i = 0; i < 12; ++i)
            if (galeDial[i] != nullptr && galeDial[i]->isMouseOver (true) && galeHover != i) { galeHover = i; if (i != 4 && i != 5) graphMode = 1; repaint(); }
    }
    if (followKey != nullptr)
    {
        juce::String t;
        if (sel < kNodes) t = "NODE " + juce::String (sel + 1) + ": " + (typed.getParam (pTrk (sel)) > 0.5f ? "DYNAMIC" : "STATIC");
        else { int n = 0; for (int k = 0; k < kNodes; ++k) if (typed.getParam (pTrk (k)) > 0.5f) ++n; t = "ALL: " + juce::String (n) + " OF 6 DYNAMIC"; }
        if (followKey->text != t) { followKey->text = t; followKey->repaint(); }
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
    if (nodeNote != nullptr) nodeNote->repaint();
    {
        const int mode = juce::roundToInt (typed.getParam (pLearnMode));
        if (learnKey != nullptr)
        {
            const juce::String t = mode == 2 ? (learning && ! matching ? "STORE" : "SET REFERENCE") : (learning ? "APPLY" : "LISTEN");
            if (learnKey->text != t) { learnKey->text = t; learnKey->repaint(); }
            const auto want = juce::Rectangle<int> (456, 438, mode == 2 ? 130 : 216, 28);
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
        valueCell (cellRect (G, false, 1), "FREQ", [this] { return sel < kNodes ? pF (sel) : (int) pAllF; });
        valueCell (cellRect (G, false, 2), "GAIN", [this] { return sel < kNodes ? pG (sel) : (int) pAllG; }, [hasGain] { return ! hasGain(); });
        valueCell (cellRect (G, true, 0), "Q", [this] { return sel < kNodes ? pQ (sel) : (int) pAllQ; });
        valueCell (cellRect (G, true, 1), "LOUDNESS", [this] { return sel < kNodes ? pD (sel) : (int) pAllD; }, [hasGain] { return ! hasGain(); });
        valueCell (cellRect (G, true, 2), "LOUD ABOVE", [this] { return sel < kNodes ? pDT (sel) : (int) pAllDT; }, [hasGain] { return ! hasGain(); });
        specHit = std::make_unique<SpecHit> (*this, p); specHit->setBounds (P); addAndMakeVisible (*specHit); reg (*specHit);
        specNormal = P;
        expandKey = key ("EXPAND", { P.getRight() - 76, P.getY() + 4, 70, 20 }, 8.5f, [this] { return expanded; }, [this] { setExpanded (! expanded); }, "Make the EQ fill the whole window so the nodes are easier to drag. Click again (BACK) to return.");
    }
    // the big EQ screen, shown only while the EQ is expanded (on a page of its own, so the page keys never show it)
    beginPage (9);
    specScreen = screen ({ 20, 64, 860, 476 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSpectrum (g, r); });
    beginPage (0);
    // the node keys under the glass (they say what each node is), ALL, and static or dynamic
    for (int n = 0; n < kNodes; ++n)
        nodeKeys[n] = key (juce::String (n + 1), { 30 + n * 104, 274, 100, 24 }, 8.5f, [this, n] { return sel == n; }, [this, n] { selectNode (n); }, "Choose this node: it shows in the cells on the glass. Or click its dot on the spectrum; click it again to choose what kind of node it is.");
    allKey = key ("ALL", { 654, 274, 60, 24 }, 9.0f, [this] { return sel == kNodes; }, [this] { selectNode (kNodes); }, "ALL NODES: the cells move the six nodes as one (on top of each node, or the same Q, Loudness and threshold on every node).");
    followKey = key ("", { 718, 274, 152, 24 }, 8.5f, [this] { if (sel < kNodes) return typed.getParam (pTrk (sel)) > 0.5f; for (int k = 0; k < kNodes; ++k) if (typed.getParam (pTrk (k)) > 0.5f) return true; return false; }, [this] { toggleFollow(); },
        "Static: the node stays where it is set. Dynamic: the node follows the sound (its frequency, gain and Q move to the peak it cuts or the dip it fills). Range and Speed are on the EXTRAS page, which also shows what the dynamic nodes do.");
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
    learnKey = key ("LISTEN", { 456, 438, 216, 28 }, 10.0f, [this] { return learning && ! matching; }, [this] { learnPress(); }, "Fix and Copy: press LISTEN, play a sound, press APPLY. Match: press SET REFERENCE, play the sound to copy, press STORE, then use MATCH TO IT.");
    matchKey = key ("MATCH TO IT", { 590, 438, 82, 28 }, 8.5f, [this] { return learning && matching; }, [this] { matchPress(); }, "After a reference is stored: press MATCH TO IT, play the sound to change, press APPLY. Reckoner sets the nodes and the compressor to make it sound like the reference.");
    fader (pLearnAmt, "AMOUNT", { 456, 472, 150, 26 }, 54.0f)->pillW = 46.0f;
    key ("UNDO", { 610, 472, 62, 26 }, 9.0f, [] { return false; }, [this] { learnUndo(); }, "Put the nodes and the compressor back as they were before the last Learn.");
    toggleKey (pFixOn, "FIX LAYER", { 456, 504, 106, 28 }, 9.0f);
    toggleKey (pLearnFollow, "NODES FOLLOW", { 566, 504, 106, 28 }, 8.5f);
    // the EQ's filters, what it works on, the Fix layer's follow, and Carve
    card ({ 688, 310, 192, 230 }, "FILTERS AND CARVE");
    fader (pHP, "HP", { 696, 332, 176, 24 }, 28.0f)->pillW = 62.0f;
    fader (pLP, "LP", { 696, 360, 176, 24 }, 28.0f)->pillW = 62.0f;
    cycleKey (pEqMode, { 696, 388, 176, 24 });
    fader (pFixFollow, "FIX DYN", { 696, 418, 176, 24 }, 52.0f)->pillW = 50.0f;
    choiceKeys (pCarveMode, { "OFF", "SEND", "RECV" }, { 696, 450, 56, 22 }, 60, 0, 9.0f);
    cycleKey (pCarveSlot, { 696, 476, 176, 24 });
    fader (pCarveDepth, "DEPTH", { 696, 506, 176, 26 }, 44.0f)->pillW = 50.0f;
    selectNode (sel);

    //==========================================================================
    // PAGE 2 (EXTRAS: the dynamic nodes and Gale) and PAGE 3 (COMP: the multiband compressor)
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
        // the Gale cells (pointing at one shows the Gale view and says what it does, as the Gale knobs below do)
        galeDial[0] = valueCell (cellRect (G, false, 0), "GALE", pGale);
        galeDial[1] = valueCell (cellRect (G, false, 1), "CALM LEVEL", pCalmAt);
        galeDial[2] = valueCell (cellRect (G, false, 2), "GALE LEVEL", pGaleAt);
        galeDial[3] = valueCell (cellRect (G, true, 0), "GUST", pGust);
        galeDial[4] = valueCell (cellRect (G, true, 1), "HP RES", pHPRes);
        galeDial[5] = valueCell (cellRect (G, true, 2), "LP RES", pLPRes);
        modeKey[0] = key ("DYNAMIC NODES", { P.getX() + 8, P.getY() + 4, 116, 18 }, 8.5f, [this] { return graphMode == 0; }, [this] { graphMode = 0; repaint(); }, "Show what the dynamic nodes do: the EQ as it is set against the EQ now.");
        modeKey[1] = key ("GALE", { P.getX() + 128, P.getY() + 4, 56, 18 }, 8.5f, [this] { return graphMode == 1; }, [this] { graphMode = 1; repaint(); }, "Show what Gale does: the Calm curve, the Gale curve, the curve the EQ has now between them, and the level that drives the morph. Point at a Gale cell or knob to see what it does.");
        galeAutoKey = key ("AUTO LEVELS", { P.getX() + (int) split - 120, P.getY() + 4, 112, 18 }, 8.5f, [this] { return galeListening; }, [this] { galeAutoPress(); },
                           "Sets Calm level and Gale level for you: press it, play the sound for a few seconds (its quiet and its loud parts), then press it again (or wait 15 s). Calm level goes where the sound is quiet most of the time (its 25th percentile), Gale level near its loudest (the 92nd).");
    }
    // the dynamic nodes: static or dynamic, each node's Gale gain, how far, how fast
    card ({ 20, 308, 860, 120 }, "THE DYNAMIC NODES: STATIC OR DYNAMIC, GALE, HOW FAR, HOW FAST");
    for (int k = 0; k < kNodes; ++k)
    {
        const int x = 28 + k * 80;
        label (juce::String ("NODE ") + juce::String (k + 1), { (float) x, 330.0f, 76.0f, 11.0f }, true, juce::Justification::centred);
        cycleKey (pTrk (k), { x, 344, 76, 24 });
        galeDial[6 + k] = dial (pGaleG0 + k, "Gale", { x, 370, 76, 56 });
    }
    dial (pTrkRange, "Range", { 512, 328, 90, 98 }); dial (pTrkSpeed, "Speed", { 604, 328, 90, 98 }); dial (pDynAtk, "Loud atk", { 696, 328, 90, 98 }); dial (pDynRel, "Loud rel", { 788, 328, 88, 98 });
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
