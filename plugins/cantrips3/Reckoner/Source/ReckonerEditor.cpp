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
    setColours (juce::Colour (0xffffd9a8), juce::Colour (0xffee8f2e), juce::Colour (0xff181410), juce::Colour (0xfff2e8d8), juce::Colour (0xff9a8a78));
    skc::grimoireAccent() = { juce::Colour (0xffffd9a8), juce::Colour (0xffffeed4), juce::Colour (0xffd8d2c4), juce::Colour (0xffffb870) };
    auto& P = sk::rite::pal();
    P.bg = juce::Colour (0xff181410); P.panel = juce::Colour (0xff232019); P.line = juce::Colour (0xff6f6a5d); P.ink = juce::Colour (0xfff2e8d8);
    P.dim = juce::Colour (0xff9a8a78); P.accent = juce::Colour (0xffffd9a8); P.accent2 = juce::Colour (0xfff2e8d8); P.glow = juce::Colour (0xffffb870);
    auto content = std::make_unique<ReckonerConsole> (static_cast<ReckonerProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), ReckonerConsole::kW, ReckonerConsole::kH, 0.7f);
}

//==============================================================================
// the batch, on a thread: every file through the settings, the house curve, written to the render folder
class ReckonerConsole::Runner : public juce::Thread
{
public:
    Runner (const juce::StringArray& f, const float* params) : juce::Thread ("Reckoner batch"), files (f)
    {
        std::copy (params, params + kNumParams, snap);
        folder = sk::render::renderFolder ("Reckoner").getChildFile (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H%M%S"));
        notes.resize ((size_t) files.size());
        startThread();
    }
    ~Runner() override { stopThread (20000); }
    std::atomic<int> done { 0 };
    std::atomic<bool> failed { false };
    std::vector<juce::File> outputs() const { const juce::ScopedLock sl (lock); return results; }
    juce::String noteOf (int i) const { const juce::ScopedLock sl (lock); return i < (int) notes.size() ? notes[(size_t) i] : juce::String(); }
    int total() const { return files.size(); }

    void run() override
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        conform::Batch batch (snap);
        for (int i = 0; i < files.size() && ! threadShouldExit(); ++i)
        {
            const juce::File f (files[i]);
            std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
            if (rd == nullptr || rd->lengthInSamples <= 0) { setNote (i, "could not read"); ++done; continue; }
            const int n = (int) juce::jmin<juce::int64> (rd->lengthInSamples, (juce::int64) (rd->sampleRate * 600.0));
            juce::AudioBuffer<float> buf ((int) juce::jmax (2u, rd->numChannels), n);
            rd->read (&buf, 0, n, 0, true, true);
            conform::Item it; it.sr = rd->sampleRate;
            it.L.assign (buf.getReadPointer (0), buf.getReadPointer (0) + n);
            it.R.assign (buf.getReadPointer (rd->numChannels > 1 ? 1 : 0), buf.getReadPointer (rd->numChannels > 1 ? 1 : 0) + n);
            const auto rep = batch.add (it);
            const auto out = folder.getChildFile (f.getFileNameWithoutExtension() + " - Reckoner.wav");
            if (! sk::render::writeWav (out, it.L, it.R, it.sr)) { setNote (i, "could not write"); failed = true; ++done; continue; }
            juce::String nt = juce::String (rep.note);
            if (rep.maxCurveDb > 0.0) nt << "  curve " << juce::String (rep.maxCurveDb, 1) << " dB";
            if (std::abs (rep.gainDb) > 0.05) nt << "  " << (rep.gainDb > 0 ? "+" : "") << juce::String (rep.gainDb, 1) << " dB";
            setNote (i, nt);
            { const juce::ScopedLock sl (lock); results.push_back (out); }
            ++done;
        }
    }
private:
    void setNote (int i, const juce::String& s) { const juce::ScopedLock sl (lock); notes[(size_t) i] = s; }
    juce::StringArray files; float snap[kNumParams] {}; juce::File folder;
    mutable juce::CriticalSection lock; std::vector<juce::File> results; std::vector<juce::String> notes;
};

//==============================================================================
// the mouse over the spectrum: pick a node, drag it (frequency and gain), wheel for Q, double-click to flatten
class ReckonerConsole::SpecHit : public juce::Component
{
public:
    SpecHit (ReckonerConsole& o, sk::SkProcessorBase& p) : owner (o), proc (p) {}
    void mouseDown (const juce::MouseEvent& e) override
    {
        k = pick (e.position);
        if (k < 0) return;
        owner.selectNode (k);
        pf = proc.state->getParameter (proc.info (pF (k)).id); pg = proc.state->getParameter (proc.info (pG (k)).id);
        if (pf) pf->beginChangeGesture(); if (pg) pg->beginChangeGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (k < 0) return;
        const auto r = area();
        const double u = juce::jlimit (0.0, 1.0, (double) ((e.position.x - r.getX()) / r.getWidth()));
        const double f = kFLo * std::pow (kFHi / kFLo, u);
        const double db = juce::jlimit (-kRange, kRange, kRange - (double) (e.position.y - r.getY()) / r.getHeight() * 2.0 * kRange);
        if (pf) pf->setValueNotifyingHost (pf->convertTo0to1 ((float) juce::jlimit (20.0, 20000.0, f)));
        if (pg) pg->setValueNotifyingHost (pg->convertTo0to1 ((float) std::round (db * 10.0) / 10.0f));
    }
    void mouseUp (const juce::MouseEvent&) override { if (pf) pf->endChangeGesture(); if (pg) pg->endChangeGesture(); pf = pg = nullptr; k = -1; }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int n = pick (e.position);
        if (n < 0) return;
        if (auto* q = proc.state->getParameter (proc.info (pG (n)).id)) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (0.0f)); q->endChangeGesture(); }
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        int n = pick (e.position); if (n < 0) n = owner.sel;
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
    juce::RangedAudioParameter *pf = nullptr, *pg = nullptr; int k = -1;
};

// a click on a row of the batch list makes that sound the reference
class ReckonerConsole::ListHit : public juce::Component
{
public:
    explicit ListHit (ReckonerConsole& o) : owner (o) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (owner.runner != nullptr && owner.runner->isThreadRunning()) return;
        const int row = (int) ((e.position.y - 22.0f) / 14.0f);
        if (row > 0 && row < owner.queue.size())
        {
            const auto f = owner.queue[row]; owner.queue.remove (row); owner.queue.insert (0, f);
            owner.runner.reset(); owner.msg = "Reference: " + juce::File (f).getFileName(); owner.msgTicks = 120; owner.repaint();
        }
    }
private:
    ReckonerConsole& owner;
};

//==============================================================================
float ReckonerConsole::xOf (juce::Rectangle<float> r, double f) const { return r.getX() + r.getWidth() * (float) (std::log (std::max (kFLo, f) / kFLo) / std::log (kFHi / kFLo)); }
float ReckonerConsole::yOf (juce::Rectangle<float> r, double db) const { return r.getY() + r.getHeight() * (float) (0.5 - db / (2.0 * kRange)); }

void ReckonerConsole::selectNode (int k)
{
    sel = juce::jlimit (0, kNodes - 1, k);
    for (int n = 0; n < kNodes; ++n) for (auto* d : nodeDials[n]) d->setVisible (n == sel);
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
        auto colY = [&] (float db) { return r.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 100.0f) / 92.0f) * r.getHeight(); };
        auto build = [&] (const std::array<float, sk::SpecAnalyser::kCols>& cols, juce::Path& p)
        {
            for (int c = 0; c < sk::SpecAnalyser::kCols; ++c)
            {
                const float x = xOf (r, sk::SpecAnalyser::colHz (c)), y = colY (cols[(size_t) c]);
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
        if (view.carveLive)                                                   // Carve: what the other track plays (blue ticks) and what is taken off (red)
            for (int i = 0; i < 8; ++i)
            {
                const float cx0 = xOf (r, Dsp::bandHz (i * 4)), cx1 = xOf (r, Dsp::bandHz (i * 4 + 3));
                const float h = r.getHeight() * 0.62f * juce::jlimit (0.0f, 1.0f, (view.partner[(size_t) i] + 84.0f) / 84.0f);
                g.setColour (juce::Colour (0xff6fb5ff).withAlpha (0.45f)); g.fillRect (juce::Rectangle<float> (cx0, r.getBottom() - h, cx1 - cx0, 2.0f));
                if (view.carveCut[(size_t) i] > 0.3f) { g.setColour (kRed.withAlpha (0.85f)); g.fillRect (cx0, r.getBottom() - 3.0f, cx1 - cx0, 3.0f); }
            }
    }
    // each node as a soft hill of its own colour (a boost rises above the middle line, a cut sinks below it), glowing
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = typed.getParam (i);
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
    const juce::String info = juce::String (">> NODE ") + juce::String (sel + 1) + "  " + juce::String (juce::roundToInt (typed.getParam (pF (sel)))) + " HZ  "
                            + juce::String (typed.getParam (pG (sel)), 1) + " DB  Q " + juce::String (typed.getParam (pQ (sel)), 2) + "     DRAG THE NODES, WHEEL FOR Q";
    const auto line = scr.withTrimmedTop (scr.getHeight() - 16.0f).reduced (12.0f, 0.0f);
    const float cx = promptLine (g, line, mono (9.0f));
    if (cx == line.getX()) g.drawText (info, line, juce::Justification::centredLeft, false);
    if (dropping) { g.setColour (lit.withAlpha (0.15f)); g.fillRect (scr); g.setColour (lit); g.setFont (mono (14.0f)); g.drawText ("DROP SOUNDS FOR THE BATCH", scr, juce::Justification::centred, false); }
    if (dark) sk::slate::cracks (g, scr);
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

void ReckonerConsole::drawBatch (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (kText); g.setFont (mono (10.0f));
    g.drawText (">> BATCH . HOUSE CURVE " + juce::String (typed.getParam (pConform) > 0.5f ? "ON" : "OFF"), r.withHeight (20.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft, false);
    g.setFont (mono (9.0f, false));
    if (queue.isEmpty())
    {
        g.setColour (kTextDim); g.drawFittedText ("DROP SOUNDS ON THE WINDOW. THE FIRST IS THE REFERENCE: THE OTHERS ARE MATCHED TO IT.", r.reduced (10.0f, 24.0f).toNearestInt(), juce::Justification::topLeft, 3, 1.0f);
    }
    for (int i = 0; i < juce::jmin (4, queue.size()); ++i)
    {
        const auto y = r.getY() + 22.0f + 14.0f * (float) i;
        const juce::String nm = juce::File (queue[i]).getFileName();
        g.setColour (i == 0 ? kText : kTextDim);
        g.drawText ((i == 0 ? "REF " : juce::String (i + 1) + "   ") + nm, juce::Rectangle<float> (r.getX() + 10.0f, y, r.getWidth() - 110.0f, 14.0f), juce::Justification::centredLeft, true);
        if (runner != nullptr) { g.setColour (kTextDim); g.drawText (runner->noteOf (i), juce::Rectangle<float> (r.getRight() - 110.0f, y, 104.0f, 14.0f), juce::Justification::centredRight, true); }
    }
    if (queue.size() > 4) { g.setColour (kTextDim); g.drawText ("+ " + juce::String (queue.size() - 4) + " MORE", r.withTrimmedTop (r.getHeight() - 14.0f).reduced (10.0f, 0.0f), juce::Justification::centredRight, false); }
    if (msgTicks > 0 && msg.isNotEmpty()) { g.setColour (dark ? sk::slate::emberHi : kLit); g.drawText (msg.toUpperCase(), r.withTrimmedTop (r.getHeight() - 14.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft, true); }
    else if (runner != nullptr && runner->isThreadRunning()) { g.setColour (dark ? sk::slate::emberHi : kLit); g.drawText ("RENDERING " + juce::String (runner->done.load()) + " OF " + juce::String (runner->total()), r.withTrimmedTop (r.getHeight() - 14.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft, false); }
}

void ReckonerConsole::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    if (runner != nullptr && ! runner->isThreadRunning() && runner->done.load() > 0) { runner.reset(); queue.clear(); }          // a new drop after a render starts a new batch
    if (runner != nullptr && runner->isThreadRunning()) { msg = "Wait for the render to finish."; msgTicks = 90; return; }
    for (auto& f : files) if (sk::render::isAudioFile (f) && ! queue.contains (f) && queue.size() < 64) queue.add (f);
    msg = juce::String (queue.size()) + " sounds. Reference: " + juce::File (queue[0]).getFileName(); msgTicks = 120;
    repaint();
}

void ReckonerConsole::startBatch()
{
    if (queue.isEmpty()) { msg = "Drop sounds on the window first."; msgTicks = 90; return; }
    if (runner != nullptr && runner->isThreadRunning()) return;
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = typed.getParam (i);
    runner = std::make_unique<Runner> (queue, v);
    msg = ""; repaint();
}

void ReckonerConsole::saveResults()
{
    if (runner == nullptr || runner->outputs().empty()) { msg = "Nothing rendered yet."; msgTicks = 90; return; }
    chooser = std::make_unique<juce::FileChooser> ("Save the sounds to...", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "", true);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc)
    {
        const auto dir = fc.getResult();
        if (dir == juce::File() || runner == nullptr) return;
        int n = 0; for (auto& f : runner->outputs()) if (f.copyFileTo (dir.getChildFile (f.getFileName()))) ++n;
        msg = "Saved " + juce::String (n) + " to " + dir.getFileName(); msgTicks = 150;
    });
}

void ReckonerConsole::tick()
{
    if (typed.copyView (view)) haveView = true;
    if (msgTicks > 0) --msgTicks;
    batchScreen->repaint();
}

ReckonerConsole::~ReckonerConsole() { runner.reset(); }

//==============================================================================
ReckonerConsole::ReckonerConsole (ReckonerProcessor& p) : Console (p, "Reckoner", "EQ . compressor . house curve", kW, kH), typed (p)
{
    // the plates
    panel ({ 20, 64, 560, 288 });
    panel ({ 588, 64, 292, 140 });
    panel ({ 588, 212, 292, 140 });
    panel ({ 20, 362, 424, 230 });
    panel ({ 452, 362, 428, 230 });
    panel ({ 20, 602, 860, 88 });
    label ("THE NODE", { 34, 367, 200, 14 });
    label ("THE COMPRESSOR", { 466, 367, 200, 14 });
    label ("CARVE", { 350, 606, 100, 12 });
    label ("BATCH", { 660, 606, 60, 12 });

    specScreen = screen ({ 28, 72, 544, 240 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSpectrum (g, r); });
    compScreen = screen ({ 596, 72, 276, 124 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawComp (g, r); });
    batchScreen = screen ({ 596, 220, 276, 76 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawBatch (g, r); });
    specHit = std::make_unique<SpecHit> (*this, p); specHit->setBounds (specScreen->getBounds()); addAndMakeVisible (*specHit);
    listHit = std::make_unique<ListHit> (*this); listHit->setBounds (batchScreen->getBounds()); addAndMakeVisible (*listHit);

    // the node keys under the spectrum
    for (int n = 0; n < kNodes; ++n)
        key (juce::String (n + 1) + "  " + (n == 0 ? "LOW" : n == kNodes - 1 ? "HIGH" : "BELL"), { 28 + n * 91, 318, 88, 26 }, 10.0f, [this, n] { return sel == n; }, [this, n] { selectNode (n); }, "Choose this node: its dials are below. Or click its dot on the spectrum.");

    // the selected node's dials, and the filters
    for (int n = 0; n < kNodes; ++n)
    {
        const int ps[4] = { pF (n), pG (n), pQ (n), pD (n) }; const char* nm[4] = { "Freq", "Gain", "Q", "Dynamic" };
        for (int i = 0; i < 4; ++i) nodeDials[n].push_back (dial (ps[i], nm[i], { 28 + i * 102, 388, 100, 94 }));
    }
    dial (pHP, "High Pass", { 28, 488, 100, 94 }); dial (pLP, "Low Pass", { 130, 488, 100, 94 }); dial (pEqMode, "EQ On", { 232, 488, 100, 94 }); dial (pDynThresh, "Dyn Thresh", { 334, 488, 100, 94 });
    // the compressor
    {
        const int ps[8] = { pCompThresh, pRatio, pAttack, pRelease, pKnee, pCharacter, pScHP, pCompMix };
        const char* nm[8] = { "Threshold", "Ratio", "Attack", "Release", "Knee", "Character", "Side HP", "Comp Mix" };
        for (int i = 0; i < 8; ++i) dial (ps[i], nm[i], { 460 + (i % 4) * 104, 388 + (i / 4) * 100, 100, 94 });
    }
    // the bottom strip
    dial (pMakeup, "Makeup", { 28, 608, 70, 80 }); dial (pOutput, "Output", { 100, 608, 70, 80 });
    toggleKey (pAuto, "AUTO", { 180, 616, 60, 26 }, 10.5f); toggleKey (pCompOn, "COMP ON", { 180, 648, 60, 26 }, 9.5f);
    choiceKeys (pOrder, { "EQ>COMP", "COMP>EQ" }, { 248, 616, 90, 26 }, 0, 32, 9.5f);
    choiceKeys (pCarveMode, { "OFF", "SEND", "RECV" }, { 350, 622, 50, 26 }, 52, 0, 9.5f);
    dial (pCarveSlot, "Channel", { 510, 608, 70, 80 }); dial (pCarveDepth, "Depth", { 580, 608, 70, 80 });
    toggleKey (pConform, "CURVE", { 660, 622, 56, 26 }, 10.0f); dial (pConformAmt, "Amount", { 720, 608, 66, 80 }); toggleKey (pMatch, "MATCH LOUD", { 788, 622, 84, 26 }, 9.0f);
    // the batch
    key ("RENDER", { 596, 300, 88, 24 }, 10.0f, [this] { return runner != nullptr && runner->isThreadRunning(); }, [this] { startBatch(); }, "Run every dropped sound through these settings (and the House Curve, if it is on). The first sound is the reference.");
    key ("SAVE...", { 688, 300, 88, 24 }, 10.0f, [] { return false; }, [this] { saveResults(); }, "Copy the rendered sounds to a folder.");
    key ("CLEAR", { 780, 300, 92, 24 }, 10.0f, [] { return false; }, [this] { if (runner == nullptr || ! runner->isThreadRunning()) { runner.reset(); queue.clear(); msg = ""; repaint(); } }, "Forget the dropped sounds.");
    chip.files = [this] { return runner != nullptr ? runner->outputs() : std::vector<juce::File>(); };
    chip.busy = [this] { return runner != nullptr && runner->isThreadRunning(); };
    chip.monoFace = true; chip.readyText = "DRAG THE SOUNDS TO THE DAW"; chip.busyText = "RENDERING...";
    chip.setBounds (596, 326, 276, 22); addAndMakeVisible (chip);
    selectNode (sel);
}
