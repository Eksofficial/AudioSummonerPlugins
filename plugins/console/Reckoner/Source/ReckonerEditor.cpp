#include "ReckonerEditor.h"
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
        if (n >= 0 && wasSel && ! moved && e.mods.isLeftButtonDown() == false) owner.typeMenu (n);         // a click on the node that is already chosen: what is it?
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
        if (n >= kNodes) return;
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
    for (int n = 0; n < kNodes; ++n) for (auto* d : nodeDials[n]) d->setVisible (getPage() == 0 && n == sel);
    for (auto* d : allDials) d->setVisible (getPage() == 0 && sel == kNodes);
    repaint();
}

void ReckonerConsole::drawSpectrum (juce::Graphics& g, juce::Rectangle<float> scr)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    const auto r = scr.withTrimmedTop (24.0f).withTrimmedBottom (34.0f).reduced (14.0f, 0.0f);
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
    if (haveView) for (int k = 0; k < kNodes; ++k) v[pG (k)] += view.nodeOffset[(size_t) k];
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
             + juce::String (typed.getParam (pG (sel)), 1) + " DB  Q " + juce::String (typed.getParam (pQ (sel)), 2) + (std::abs (dyn) > 0.5f ? "  DYNAMIC " + juce::String (juce::roundToInt (dyn)) + "%" : "  STATIC");
    }
    const auto line = scr.withTrimmedTop (scr.getHeight() - 16.0f).reduced (12.0f, 0.0f);
    const float cx = promptLine (g, line, mono (9.0f));
    if (cx == line.getX()) g.drawText (info, line, juce::Justification::centredLeft, false);
    if (dark) sk::slate::cracks (g, scr);
}

// the bands on a frequency axis: where the crossovers are, what each band takes off (the shared graph of the BANDS page)
void ReckonerConsole::drawBands (juce::Graphics& g, juce::Rectangle<float> r)
{
        const auto lit = dark ? sk::slate::emberHi : kLit;
        const int nb = juce::jmax (1, haveView ? view.mbBands : (juce::roundToInt (typed.getParam (pMbMode)) == 1 ? 3 : juce::roundToInt (typed.getParam (pMbMode)) == 2 ? 4 : 1));
        const double xf[3] = { (double) typed.getParam (pMbX0), (double) juce::jmax (typed.getParam (pMbX0) * 1.25f, typed.getParam (pMbX1)), 0.0 };
        const double x3 = juce::jmax (xf[1] * 1.25, (double) typed.getParam (pMbX2));
        const auto in = r.reduced (14.0f, 26.0f);
        auto fx = [&] (double f) { return in.getX() + in.getWidth() * (float) (std::log (juce::jlimit (20.0, 20000.0, f) / 20.0) / std::log (1000.0)); };
        g.setColour (kText); g.setFont (mono (11.0f)); g.drawText (">> BANDS . CROSSOVERS AND WHAT EACH TAKES OFF" + juce::String (typed.getParam (pMbMode) > 0.5f ? "" : "  (1 BAND: THE SINGLE COMPRESSOR IS ON)"), r.withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
        for (double f : { 100.0, 1000.0, 10000.0 }) { g.setColour (kTextDim.withAlpha (0.25f)); g.drawVerticalLine ((int) fx (f), in.getY(), in.getBottom()); g.setFont (mono (8.5f)); g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f), juce::Rectangle<float> (fx (f) + 2.0f, in.getBottom() - 12.0f, 40.0f, 12.0f), juce::Justification::centredLeft, false); }
        if (nb < 2) return;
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
    const bool autoOn = typed.getParam (pAuto) > 0.5f;
    const double mk = typed.getParam (pMakeup) + (autoOn ? std::min (18.0, -thr * (1.0 - 1.0 / std::max (1.0, ratio)) * 0.5) : 0.0);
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
    const auto fit = matchMode ? learner.fitMatch (reference, typed.getParam (pLearnAmt)) : learner.fit (copy, typed.getParam (pLearnAmt));
    matching = false;
    if (! fit.ok) { learnNote = "Could not learn that."; return; }
    for (int i = 0; i < kNumParams; ++i) undoSnap[(size_t) i] = typed.getParam (i);
    haveUndo = true;
    for (int k = 0; k < kNodes; ++k)
    {
        const auto& nf = fit.node[k];
        typed.setParamFromUi (pType (k), (float) tBell); typed.setParamFromUi (pD (k), 0.0f);
        typed.setParamFromUi (pF (k), nf.f); typed.setParamFromUi (pG (k), nf.used ? nf.g : 0.0f); typed.setParamFromUi (pQ (k), nf.q);
    }
    if (! copy) typed.setParamFromUi (pHP, fit.hp);
    for (int h = 0; h < kHelpers; ++h)
    {
        const auto& hf = fit.helper[h]; const bool put = ! copy && ! matchMode && hf.used;
        typed.setParamFromUi (pHelper0 + 3 * h, put ? hf.f : 1000.0f); typed.setParamFromUi (pHelper0 + 3 * h + 1, put ? hf.q : 2.0f); typed.setParamFromUi (pHelper0 + 3 * h + 2, put ? hf.cut : 0.0f);
    }
    if (! copy && ! matchMode) typed.setParamFromUi (pFixOn, 1.0f);
    typed.setParamFromUi (pCompThresh, fit.threshold); typed.setParamFromUi (pRatio, fit.ratio); typed.setParamFromUi (pCompOn, 1.0f);
    learnNote = juce::String (fit.used) + " nodes" + ((! copy && ! matchMode && fit.helpers > 0) ? " + " + juce::String (fit.helpers) + " fix-layer cuts" : juce::String()) + " placed, threshold " + juce::String (juce::roundToInt (fit.threshold)) + " dB, ratio " + juce::String (fit.ratio, 1);
    repaint();
}

void ReckonerConsole::learnUndo()
{
    if (! haveUndo) { learnNote = "Nothing to undo."; return; }
    for (int k = 0; k < kNodes; ++k)
        for (int p : { pType (k), pD (k), pF (k), pG (k), pQ (k) }) typed.setParamFromUi (p, undoSnap[(size_t) p]);
    for (int p : { pHP, pCompThresh, pRatio, pCompOn, pFixOn }) typed.setParamFromUi (p, undoSnap[(size_t) p]);
    for (int h = 0; h < kHelpers * 3; ++h) typed.setParamFromUi (pHelper0 + h, undoSnap[(size_t) (pHelper0 + h)]);
    haveUndo = false; learnNote = "Back to what it was.";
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

// the note in the free corner of the node panel: what Dynamic is doing (or what ALL NODES does)
void ReckonerConsole::drawNodeNote (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    juce::String head, body;
    if (sel >= kNodes)
    {
        head = ">> ALL NODES";
        body = typed.getParam (pAllMode) > 0.5f ? "ABSOLUTE: EVERY NODE GETS THE SAME Q, DYNAMIC AND THRESHOLD. GAIN AND FREQ STILL ADD TO EACH NODE."
                                                : "ADD: THESE DIALS MOVE THE SIX NODES AS ONE, ON TOP OF EACH NODE'S OWN SETTING. A NODE LEFT AT 0 DB STAYS OUT.";
    }
    else
    {
        const float dyn = typed.getParam (pD (sel)), thr = typed.getParam (pDT (sel));
        head = ">> DYNAMIC";
        if (std::abs (dyn) < 0.5f) body = "THIS NODE IS STATIC. RAISE DYNAMIC TO MAKE ITS GAIN MOVE WITH HOW LOUD ITS BAND IS.";
        else
        {
            const float off = haveView ? view.nodeOffset[(size_t) sel] : 0.0f;
            body = juce::String (dyn < 0 ? "CUTS UP TO " : "LIFTS UP TO ") + juce::String (std::abs (dyn) * 0.12f, 1) + " DB AS ITS BAND GETS LOUDER THAN " + juce::String (juce::roundToInt (thr)) + " DB.  NOW " + (off >= 0 ? "+" : "") + juce::String (off, 1) + " DB.";
        }
    }
    g.setFont (mono (8.5f)); g.setColour (kText); g.drawText (head, r.withHeight (14.0f).reduced (8.0f, 2.0f), juce::Justification::centredLeft, false);
    g.setFont (mono (8.5f, false)); g.setColour (sel < kNodes && std::abs (typed.getParam (pD (sel))) > 0.5f ? lit : kTextDim);
    g.drawFittedText (body, r.reduced (8.0f, 16.0f).toNearestInt(), juce::Justification::topLeft, 6, 1.0f);
}

sk::con::Key* ReckonerConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); return k;
}

void ReckonerConsole::tick()
{
    if (typed.copyView (view)) haveView = true;
    if (learning && haveView) learner.feed (view.specIn, view.inLevel, 1.0 / 30.0);
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
    learnScreen->repaint();
    nodeNote->repaint();
    {
        const int mode = juce::roundToInt (typed.getParam (pLearnMode));
        if (learnKey != nullptr)
        {
            const juce::String t = mode == 2 ? (learning && ! matching ? "STORE" : "SET REFERENCE") : (learning ? "APPLY" : "LISTEN");
            if (learnKey->text != t) { learnKey->text = t; learnKey->repaint(); }
            const auto want = juce::Rectangle<int> (596, 306, mode == 2 ? 96 : 196, 28);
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
        const bool hasGain = ty <= tHighShelf;                                                     // a notch and the cuts have no gain
        nodeDials[n][1]->setAlpha (hasGain ? 1.0f : 0.3f); nodeDials[n][3]->setAlpha (hasGain ? 1.0f : 0.3f); nodeDials[n][5]->setAlpha (hasGain ? 1.0f : 0.3f);
    }
}

ReckonerConsole::~ReckonerConsole() {}

//==============================================================================
ReckonerConsole::ReckonerConsole (ReckonerProcessor& p) : Console (p, "Reckoner", "EQ . compressor . learn", kW, kH), typed (p)
{
    // the plates
    panel ({ 20, 64, 560, 288 });
    panel ({ 588, 64, 292, 140 });
    panel ({ 588, 212, 292, 140 });
    panel ({ 20, 362, 424, 230 });
    panel ({ 452, 362, 428, 230 });
    panel ({ 20, 602, 860, 88 });
    label ("THE NODE  /  ALL NODES", { 34, 367, 300, 14 });
    label ("THE COMPRESSOR", { 466, 367, 200, 14 });
    label ("CARVE", { 504, 606, 100, 12 });

    specScreen = screen ({ 28, 72, 544, 240 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSpectrum (g, r); });
    compScreen = screen ({ 596, 72, 276, 124 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawComp (g, r); });
    learnScreen = screen ({ 596, 246, 196, 56 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawLearn (g, r); });
    specHit = std::make_unique<SpecHit> (*this, p); specHit->setBounds (specScreen->getBounds()); addAndMakeVisible (*specHit); reg (*specHit);

    // the node keys under the spectrum (they say what each node is)
    for (int n = 0; n < kNodes; ++n)
        nodeKeys[n] = key (juce::String (n + 1), { 28 + n * 80, 318, 77, 26 }, 9.0f, [this, n] { return sel == n; }, [this, n] { selectNode (n); }, "Choose this node: its dials are below. Or click its dot on the spectrum; click it again to choose what kind of node it is.");

    allKey = key ("ALL", { 508, 318, 64, 26 }, 9.5f, [this] { return sel == kNodes; }, [this] { selectNode (kNodes); }, "ALL NODES: dials that move the six nodes as one (on top of each node, or the same Q, Dynamic and threshold on every node).");
    nodeNote = screen ({ 232, 486, 202, 98 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawNodeNote (g, r); });
    {
        const int ps[6] = { pAllF, pAllG, pAllQ, pAllD, pAllMode, pAllDT }; const char* nm[6] = { "Freq", "Gain", "Q", "Dynamic", "Mode", "Dyn Thresh" };
        for (int i = 0; i < 6; ++i) allDials.push_back (dial (ps[i], nm[i], { 28 + (i % 4) * 102, 388 + (i / 4) * 100, 100, 94 }));
    }
    // each node has its own dials: frequency, gain, Q, how dynamic it is and how loud the band has to be for that, and what kind of node it is
    for (int n = 0; n < kNodes; ++n)
    {
        const int ps[6] = { pF (n), pG (n), pQ (n), pD (n), pType (n), pDT (n) }; const char* nm[6] = { "Freq", "Gain", "Q", "Dynamic", "Type", "Dyn Thresh" };
        for (int i = 0; i < 6; ++i) nodeDials[n].push_back (dial (ps[i], nm[i], { 28 + (i % 4) * 102, 388 + (i / 4) * 100, 100, 94 }));
    }
    // the compressor
    {
        const int ps[8] = { pCompThresh, pRatio, pAttack, pRelease, pKnee, pCharacter, pScHP, pCompMix };
        const char* nm[8] = { "Threshold", "Ratio", "Attack", "Release", "Knee", "Character", "Side HP", "Comp Mix" };
        for (int i = 0; i < 8; ++i) dial (ps[i], nm[i], { 460 + (i % 4) * 104, 388 + (i / 4) * 100, 100, 94 });
    }
    // the bottom strip
    dial (pMakeup, "Makeup", { 28, 608, 64, 80 }); dial (pOutput, "Output", { 92, 608, 64, 80 });
    toggleKey (pAuto, "AUTO", { 160, 616, 56, 26 }, 10.0f); toggleKey (pCompOn, "COMP ON", { 160, 648, 56, 26 }, 9.0f);
    choiceKeys (pOrder, { "EQ>COMP", "COMP>EQ" }, { 220, 616, 80, 26 }, 0, 32, 9.0f);
    dial (pHP, "High Pass", { 304, 608, 64, 80 }); dial (pLP, "Low Pass", { 368, 608, 64, 80 }); dial (pEqMode, "EQ On", { 432, 608, 64, 80 });
    choiceKeys (pCarveMode, { "OFF", "SEND", "RECV" }, { 504, 616, 56, 20 }, 0, 24, 9.0f);
    dial (pCarveSlot, "Channel", { 562, 608, 64, 80 }); dial (pCarveDepth, "Depth", { 626, 608, 64, 80 });
    // learn: one panel (the mode tabs, what it does, the key that follows the steps, Amount and Undo)
    // the Fix layer: Dynamic (how much it follows the sound), on / off, Live or Timeline, and the Timeline's record key
    dial (pFixFollow, "Fix dynamic", { 704, 608, 64, 80 });
    toggleKey (pFixOn, "FIX LAYER", { 772, 612, 100, 22 }, 9.0f);
    choiceKeys (pFixMode, { "LIVE", "TIMELINE" }, { 772, 638, 46, 22 }, 48, 0, 8.0f);
    toggleKey (pFixRec, "REC TIMELINE", { 772, 664, 100, 20 }, 8.5f);
    choiceKeys (pLearnMode, { "FIX THIS", "GIVE TO OTHERS", "MATCH A REF" }, { 596, 220, 90, 22 }, 94, 0, 8.5f);
    dial (pLearnAmt, "Amount", { 806, 244, 64, 80 });
    learnKey = key ("LISTEN", { 596, 306, 196, 28 }, 10.0f, [this] { return learning && ! matching; }, [this] { learnPress(); }, "Fix and Copy: press LISTEN, play a sound, press APPLY. Match: press SET REFERENCE, play the sound to copy, press STORE, then use MATCH TO IT.");
    matchKey = key ("MATCH TO IT", { 700, 306, 92, 28 }, 9.0f, [this] { return learning && matching; }, [this] { matchPress(); }, "After a reference is stored: press MATCH TO IT, play the sound to change, press APPLY. Reckoner sets the nodes and the compressor to make it sound like the reference.");
    key ("UNDO", { 806, 326, 64, 18 }, 9.0f, [] { return false; }, [this] { learnUndo(); }, "Put the nodes and the compressor back as they were before the last Learn.");
    selectNode (sel);

    //==========================================================================
    // PAGE 2: the channels of a surround track, the detector, Carve in detail, the analyzer, the dynamic nodes
    thirdPageKey ("BANDS", "The multiband compressor: 3 or 4 bands, each with its own threshold, ratio, attack, release and gain.");
    beginPage (1);
    panel ({ 20, 64, 500, 200 }); panel ({ 528, 64, 352, 200 }); panel ({ 20, 274, 500, 200 }); panel ({ 528, 274, 352, 200 }); panel ({ 20, 484, 860, 202 });
    label ("THE CHANNELS", { 34, 69, 260, 14 }); label ("THE DETECTOR", { 542, 69, 260, 14 }); label ("CARVE", { 34, 279, 200, 14 }); label ("THE ANALYZER", { 542, 279, 200, 14 }); label ("THE DYNAMIC NODES", { 34, 489, 300, 14 });
    {
        static const char* nm[kPairs] = { "L R", "C", "LFE", "Ls Rs", "Lsr Rsr" };
        for (int i = 0; i < kPairs; ++i)
        {
            const int x = 30 + i * 98;
            label (nm[i], { (float) x, 88.0f, 90.0f, 12.0f }, true, juce::Justification::centred);
            toggleKey (pChOn0 + i, "ON", { x, 102, 90, 24 }, 10.0f); toggleKey (pChLink0 + i, "LINK", { x, 128, 90, 24 }, 10.0f);
            dial (pChTrim0 + i, "Trim", { x + 6, 156, 78, 58 });
            cycleKey (pChMode0 + i, { x, 218, 90, 24 });
        }
    }
    cycleKey (pDetMode, { 536, 92, 140, 26 }); toggleKey (pListen, "LISTEN TO IT", { 684, 92, 188, 26 }, 10.0f);
    dial (pTilt, "Tilt", { 536, 130, 100, 94 }); dial (pScHP, "High-pass", { 640, 130, 100, 94 });
    {
        auto* n = screen ({ 744, 130, 128, 128 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("What the compressor listens to: Peak or RMS, a high-pass and a tilt (positive hears the highs louder). LISTEN plays it.", r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 9); }); (void) n;
    }
    // carve
    cycleKey (pCarveMode, { 28, 298, 92, 24 }); cycleKey (pCarveSlot, { 124, 298, 56, 24 }); dial (pCarveDepth, "Depth", { 184, 292, 76, 56 });
    label ("ALSO MAKE ROOM FOR", { 28.0f, 366.0f, 90.0f, 24.0f }, true);
    cycleKey (pCv2Slot, { 124, 364, 56, 24 }); dial (pCv2Depth, "Depth", { 184, 350, 76, 56 });
    cycleKey (pCv3Slot, { 124, 424, 56, 24 }); dial (pCv3Depth, "Depth", { 184, 410, 76, 56 });
    dial (pCvAtk, "Attack", { 270, 292, 76, 62 }); dial (pCvRel, "Release", { 350, 292, 76, 62 }); dial (pCvWidth, "Q", { 430, 292, 76, 62 });
    cycleKey (pCvRange, { 270, 362, 236, 26 });
    {
        auto* n = screen ({ 270, 394, 242, 72 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Receive ducks the bands other instances use. Range keeps it to the lows, mids or highs; a second or third channel can be added.", r.reduced (8.0f, 5.0f).toNearestInt(), juce::Justification::topLeft, 5); }); (void) n;
    }
    // analyzer
    {
        const char* nm[3] = { "SPEED", "RANGE", "SLOPE" }; const int ps[3] = { pAnSpeed, pAnRange, pAnSlope };
        for (int i = 0; i < 3; ++i) { label (nm[i], { 540.0f, 304.0f + (float) i * 46.0f, 60.0f, 12.0f }, true); cycleKey (ps[i], { 610, 298 + i * 46, 262, 28 }); }
        auto* n = screen ({ 536, 440, 336, 28 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Range and Slope change the spectrum picture only; Speed also sets how fast Carve measures.", r.reduced (8.0f, 3.0f).toNearestInt(), juce::Justification::topLeft, 2); }); (void) n;
    }
    // dynamic, and Gale (from Aeolus)
    dial (pDynAtk, "Attack", { 28, 502, 100, 84 }); dial (pDynRel, "Release", { 132, 502, 100, 84 });
    dial (pHPRes, "HP resonance", { 676, 502, 100, 84 }); dial (pLPRes, "LP resonance", { 776, 502, 100, 84 });
    dial (pGale, "Gale", { 250, 502, 100, 84 }); dial (pCalmAt, "Calm level", { 354, 502, 100, 84 });
    dial (pGaleAt, "Gale level", { 458, 502, 100, 84 }); dial (pGust, "Gust", { 562, 502, 100, 84 });
    for (int k = 0; k < kNodes; ++k) dial (pGaleG0 + k, juce::String ("Gale ") + juce::String (k + 1), { 28 + 104 * k, 592, 100, 84 });
    {
        auto* n = screen ({ 676, 592, 196, 84 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("A Dynamic node moves when its band gets loud. Gale moves the whole EQ from its Calm curve (the main-page gains) to the six Gale gains as the sound gets loud; Gust is how slowly.\n\n5.1 / 7.1: every pair has its own EQ and compressor (THE CHANNELS).", r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 16); }); (void) n;
    }

    //==========================================================================
    // PAGE 3 (opened from the extras page): the multiband compressor
    beginPage (2);
    panel ({ 20, 64, 860, 128 });
    label ("MULTIBAND COMPRESSOR", { 34, 69, 300, 14 });
    cycleKey (pMbMode, { 34, 92, 150, 40 }); cycleKey (pMbSolo, { 34, 140, 150, 40 });
    dial (pMbX0, "Cross 1", { 200, 90, 100, 90 }); dial (pMbX1, "Cross 2", { 304, 90, 100, 90 }); dial (pMbX2, "Cross 3", { 408, 90, 100, 90 });
    screen ({ 520, 86, 352, 96 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (kTextDim); g.setFont (mono (8.5f));
        g.drawFittedText ("3 or 4 bands, each with its own compressor. The Threshold dial on the main page moves every band's threshold together (up or down from where it is set here); Knee, Character, Mix, Makeup and Auto work on the whole. In 1 Band mode none of this is used. Solo plays one band to set it by ear. The compressor must be ON (COMP ON, main page).",
                          r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 7);
    });
    for (int b = 0; b < 4; ++b)
    {
        const int x = 20 + b * 217;
        panel ({ (float) x, 200.0f, 208.0f, 504.0f });
        label ((juce::String ("BAND ") + juce::String (b + 1) + (b == 3 ? "  (4 BANDS ONLY)" : "")), { (float) x + 14.0f, 205.0f, 190.0f, 14.0f });
        dial (pMbB (b, 0), "Threshold", { x + 2, 224, 100, 98 }); dial (pMbB (b, 1), "Ratio", { x + 106, 224, 100, 98 });
        dial (pMbB (b, 2), "Attack", { x + 2, 326, 100, 98 }); dial (pMbB (b, 3), "Release", { x + 106, 326, 100, 98 });
        dial (pMbB (b, 4), "Gain", { x + 54, 428, 100, 98 });
        screen ({ x + 6, 534, 196, 164 }, [this, b] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            const bool live = haveView && view.mbBands > b;
            const float gr = live ? view.mbGr[(size_t) b] : 0.0f, lv = live ? view.mbLevel[(size_t) b] : -120.0f;
            const auto lit = dark ? sk::slate::emberHi : kLit;
            g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("BAND LEVEL", r.withHeight (14.0f).reduced (6.0f, 0.0f), juce::Justification::centredLeft, false);
            g.setColour (kText); g.setFont (mono (12.0f)); g.drawText (live ? juce::String (lv, 1) + " dB" : juce::String ("--"), r.withTrimmedTop (14.0f).withHeight (20.0f).reduced (6.0f, 0.0f), juce::Justification::centredLeft, false);
            const auto lb = juce::Rectangle<float> (r.getX() + 6.0f, r.getY() + 38.0f, r.getWidth() - 12.0f, 8.0f);
            g.setColour (kTextDim.withAlpha (0.25f)); g.fillRoundedRectangle (lb, 3.0f);
            g.setColour (lit.withAlpha (0.55f)); g.fillRoundedRectangle (lb.withWidth (lb.getWidth() * juce::jlimit (0.0f, 1.0f, (lv + 60.0f) / 60.0f)), 3.0f);
            g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("TAKES OFF", r.withTrimmedTop (62.0f).withHeight (14.0f).reduced (6.0f, 0.0f), juce::Justification::centredLeft, false);
            g.setColour (kText); g.setFont (mono (16.0f)); g.drawText (live ? juce::String (gr, 1) + " dB" : juce::String ("--"), r.withTrimmedTop (78.0f).withHeight (26.0f).reduced (6.0f, 0.0f), juce::Justification::centredLeft, false);
            const auto gb = juce::Rectangle<float> (r.getX() + 6.0f, r.getY() + 110.0f, r.getWidth() - 12.0f, 10.0f);
            g.setColour (kTextDim.withAlpha (0.25f)); g.fillRoundedRectangle (gb, 3.0f);
            g.setColour (lit.withAlpha (0.95f)); g.fillRoundedRectangle (gb.withWidth (gb.getWidth() * juce::jlimit (0.0f, 1.0f, gr / 18.0f)), 3.0f);
            g.setColour (kTextDim); g.setFont (mono (7.5f)); g.drawText ("0", r.withTrimmedTop (124.0f).withHeight (12.0f).reduced (6.0f, 0.0f), juce::Justification::centredLeft, false); g.drawText ("18 dB", r.withTrimmedTop (124.0f).withHeight (12.0f).reduced (6.0f, 0.0f), juce::Justification::centredRight, false);
        });
    }
    beginPage (0);

    // ---- the path strip above every page; the spectrum with the EQ curve is the shared graph (the bands picture on BANDS) (the compressor's curve stays on the main page)
    PathSetup ps;
    ps.splitY = 205; ps.stretch = { specScreen, compScreen, specHit.get() };
    ps.topDraw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSpectrum (g, r); };
    ps.thirdLegend = "B BANDS"; ps.thirdLetters = "MEB";
    ps.pageDraw = [this] (int pg, juce::Graphics& g, juce::Rectangle<float> r) { if (pg != 2) return false; drawBands (g, r); return true; };
    ps.inLevel = [this] { return haveView ? view.inLevel : 0.0f; };
    ps.blocks = [this] { return pathBlocks(); };
    pathStrip (std::move (ps));
}

// one line a block: name, two short values, on / off, the pages its controls are on (the third page, BANDS, takes the game bit)
std::vector<sk::path::Block> ReckonerConsole::pathBlocks() const
{
    using namespace sk::path;
    auto P = [this] (int i) { return typed.getParam (i); };
    auto pct = [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; };
    auto hz = [] (float v) { return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + "K" : juce::String (juce::roundToInt (v)); };
    const int od = juce::jlimit (0, 1, juce::roundToInt (P (pOrder))), em = juce::jlimit (0, 2, juce::roundToInt (P (pEqMode))), cm = juce::jlimit (0, 2, juce::roundToInt (P (pCarveMode)));
    const int mb = juce::jlimit (0, 2, juce::roundToInt (P (pMbMode))), fm = juce::jlimit (0, 1, juce::roundToInt (P (pFixMode))), dm = juce::jlimit (0, 1, juce::roundToInt (P (pDetMode)));
    int pairs = 0; for (int i = 0; i < kPairs; ++i) if (P (pChOn0 + i) > 0.5f) ++pairs;
    return {
        { "IN", "", "", true, 0, true },
        { "FILTER", "HP " + hz (P (pHP)), "LP " + hz (P (pLP)), P (pHP) > 20.5f || P (pLP) < 19999.0f, pageMain | pageExtras },       // HP / LP (main); their resonance (extras)
        { "EQ", juce::String (rkn::kOrderNames[od]).toUpperCase().removeCharacters (" "), juce::String (rkn::kModeNames[em]).toUpperCase(), true, pageMain | pageExtras },
        { "COMP", "THR " + juce::String (P (pCompThresh), 0), juce::String (P (pRatio), 1) + ":1", P (pCompOn) > 0.5f, pageMain | pageExtras },
        { "BANDS", juce::String (rkn::kMbModeNames[mb]).toUpperCase(), juce::String (rkn::kMbSoloNames[juce::jlimit (0, 4, juce::roundToInt (P (pMbSolo)))]).toUpperCase(), mb > 0, pageGame },
        { "CARVE", juce::String (rkn::kCarveNames[cm]).toUpperCase(), "DEPTH " + pct (P (pCarveDepth)), cm != 0, pageMain | pageExtras },
        { "CHANNELS", juce::String (pairs) + " ON", "DET " + juce::String (rkn::kDetNames[dm]).toUpperCase(), true, pageExtras },
        { "GALE", pct (P (pGale)), "GUST " + juce::String (P (pGust), 1) + " S", P (pGale) > 0.5f, pageExtras },
        { "FIX", juce::String (rkn::kFixModeNames[fm]).toUpperCase(), "DYN " + pct (P (pFixFollow)), P (pFixOn) > 0.5f, pageMain },
        { "OUT", P (pAuto) > 0.5f ? juce::String ("AUTO") : (P (pMakeup) > 0.0f ? "+" : "") + juce::String (P (pMakeup), 1) + " DB", juce::String (P (pOutput), 1) + " DB", true, pageMain },
    };
}
