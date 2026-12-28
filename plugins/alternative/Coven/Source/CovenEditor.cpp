#include "CovenEditor.h"
#include <algorithm>
#include <cmath>

using namespace cov;

namespace
{
    void covenPalette()
    {
        // Grimoire only (kit plugins have no Classic): moon-pale sage on a cold green-black ground, old gold for the second colour
        skc::grimoireAccent() = { juce::Colour (0xffa9c9a4), juce::Colour (0xffd3ecce), juce::Colour (0xffd2a85a), juce::Colour (0xff18261f) };
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.16f); }
    juce::Colour cleanColour() { return juce::Colour (0xff7fc77a); }
    juce::Colour mudColour() { return juce::Colour (0xffe6a24a); }

    // a role's colour for drawing on the dark plate (the dark ones, Sub, are lifted)
    juce::Colour roleCol (int role)
    {
        const auto c = juce::Colour (0xff000000u | kRoles[juce::jlimit (0, (int) kNumRoles - 1, role)].colour);
        return c.getBrightness() < 0.5f ? c.brighter (0.55f) : c;
    }
    juce::Colour greyCol() { return juce::Colour (0xff9a948c); }

    // one colour per problem kind
    juce::Colour kindColour (int k)
    {
        switch (k)
        {
            case kMud:    return mudColour();
            case kLowEnd: return juce::Colour (0xff9a73d2);
            case kTiming: return juce::Colour (0xff5aa8d6);
            default:      return juce::Colour (0xffe0594a);   // phase
        }
    }

    void diamond (juce::Graphics& g, float cx, float cy, float r, juce::Colour c, bool lit)
    {
        juce::Path d;
        d.addQuadrilateral (cx, cy - r, cx + r, cy, cx, cy + r, cx - r, cy);
        if (lit) { g.setColour (c.withAlpha (0.25f)); g.fillEllipse (cx - r * 1.7f, cy - r * 1.7f, r * 3.4f, r * 3.4f); g.setColour (c); g.fillPath (d); }
        else { g.setColour (skc::dim.withAlpha (0.55f)); g.strokePath (d, juce::PathStrokeType (1.0f)); }
    }

    // 24 band points through a smooth curve
    juce::Path smoothPath (const juce::Point<float>* p, int n)
    {
        juce::Path path;
        path.startNewSubPath (p[0]);
        for (int i = 1; i < n - 1; ++i)
            path.quadraticTo (p[i], (p[i] + p[i + 1]) * 0.5f);
        path.lineTo (p[n - 1]);
        return path;
    }

    juce::String signedMs (float ms) { return (ms > 0.0f ? "+" : "") + juce::String (ms, 1) + " ms"; }
}

juce::AudioProcessorEditor* CovenTraits::createEditor (sk::SkProcessorBase& p)
{
    covenPalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    return sk::ui::makeEditor<CovenEditor> (static_cast<CovenProcessor&> (p));
}

//==============================================================================
CovenRoleGrid::CovenRoleGrid (sk::SkProcessorBase& p) : proc (p)
{
    setTooltip (p.paramHelp (pRole));
    proc.state->addParameterListener (proc.info (pRole).id, this);
}

CovenRoleGrid::~CovenRoleGrid() { proc.state->removeParameterListener (proc.info (pRole).id, this); }

juce::Rectangle<int> CovenRoleGrid::cell (int i) const
{
    static_assert (rMaster == kNumRoles - 1, "the Master stands last");
    const int own = 18;                                       // the Master's own line, across the list
    if (i == rMaster) return { 0, getHeight() - own, getWidth(), own };
    const int rows = (kNumRoles - 1 + kCols - 1) / kCols;
    const int w = getWidth() / kCols, h = (getHeight() - own - 1) / rows;
    return { (i % kCols) * w, (i / kCols) * h, w, h };
}

int CovenRoleGrid::indexAt (juce::Point<int> p) const
{
    for (int i = 0; i < kNumRoles; ++i)
        if (cell (i).contains (p)) return i;
    return -1;
}

void CovenRoleGrid::mouseDown (const juce::MouseEvent& e)
{
    const int i = indexAt (e.getPosition());
    if (i >= 0) proc.setParamFromUi (pRole, (float) i);
    repaint();
}

void CovenRoleGrid::paint (juce::Graphics& g)
{
    const int sel = (int) std::round (proc.getParam (pRole));
    for (int i = 0; i < kNumRoles; ++i)
    {
        const auto r = cell (i).toFloat().reduced (2.0f, i == rMaster ? 0.5f : 0.75f);
        const bool on = i == sel;
        const auto c = roleCol (i);
        if (on)
        {
            g.setColour (c.withAlpha (0.20f));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (c.withAlpha (0.9f));
            g.drawRoundedRectangle (r, 3.0f, 1.2f);
        }
        else if (i == hover)
        {
            g.setColour (c.withAlpha (0.10f));
            g.fillRoundedRectangle (r, 3.0f);
        }
        const float cx = r.getX() + 11.0f, cy = r.getCentreY();
        if (on) { g.setColour (c.withAlpha (0.3f)); g.fillEllipse (cx - 8.0f, cy - 8.0f, 16.0f, 16.0f); }
        g.setColour (on || i == hover ? c : c.withAlpha (0.65f));
        g.fillEllipse (cx - 4.5f, cy - 4.5f, 9.0f, 9.0f);
        g.setColour (on ? skc::text : (i == hover ? skc::text.withAlpha (0.85f) : skc::dim));
        g.setFont (grimoire::on() ? grimoire::display (13.5f) : skc::sans (11.0f, on));
        g.drawFittedText (skc::tr (juce::String (i == rMaster ? "Master: goes on the bus" : kRoleNames[i])), r.withTrimmedLeft (24.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }
}

//==============================================================================
CovenMap::CovenMap (CovenProcessor& p) : MapBase (p), typed (p)
{
    for (int i = 0; i < 4; ++i)
    {
        auto b = std::make_unique<sk::ui::TextButton> ("FIX");
        b->onClick = [this, i] { applyFix (i); };
        b->setVisible (false);
        addChildComponent (*b);
        fixButtons.push_back (std::move (b));
    }

    captureBtn.setTooltip ("Arm the capture: the next sound of this instance's output is recorded (from the first sample over -60 dBFS until 1.5 s of quiet, at most 8 s). On the Master on the SFX bus it bounces the whole stack; then drag it to the DAW.");
    captureBtn.onClick = [this] { capture(); };
    clearBtn.setTooltip ("Forget the captured bounce.");
    clearBtn.onClick = [this] { clearCapture(); };
    relearnBtn.setTooltip ("Learn the time alignment afresh: use it after you moved a layer's audio in the project. Resets the alignment memory only; new sound teaches it again.");
    relearnBtn.onClick = [this] { relearnAlign(); };
    resetBtn.setTooltip ("Count from now: the analysis, the picture and the verdict start again, and everything this instance remembers is forgotten.");
    resetBtn.onClick = [this] { resetAnalysis(); };
    for (auto* b : { &captureBtn, &clearBtn, &relearnBtn, &resetBtn }) addAndMakeVisible (*b);

    setUpChip (chip);
    addAndMakeVisible (chip);
}

void CovenMap::setUpChip (sk::render::DragChip& c)
{
    c.readyText = "NO BOUNCE YET";
    c.busyText = "WAITING FOR SOUND";
    c.setTooltip ("The captured bounce: drag it onto a track in your DAW. Right-click to save a copy. Press CAPTURE and play the effect to make one.");
    c.file = [this] { return bounceFile; };
    c.busy = [this] { return haveView && (view.captureState == 1 || view.captureState == 2); };
}

void CovenMap::dressCapture (sk::ui::TextButton& b, sk::render::DragChip& c)
{
    const int cs = haveView ? view.captureState : 0;
    if (cs == 3 && bounceFile.existsAsFile()) c.readyText = (view.master ? "STACK BOUNCE " : "LAYER BOUNCE ") + juce::String (bounceSeconds, 2) + " s";
    else c.readyText = cs == 3 ? "COULD NOT SAVE IT" : "NO BOUNCE YET";
    c.busyText = cs == 1 ? "WAITING FOR SOUND" : "RECORDING " + juce::String (haveView ? view.captureSeconds : 0.0f, 1) + " s";
    b.setButtonText (cs == 1 ? "ARMED: PLAY THE SOUND" : (cs == 2 ? "RECORDING..." : "CAPTURE"));
}

CovenMap::~CovenMap() {}

void CovenMap::resized()
{
    MapBase::resized();
    captureBtn.setBounds (654, 24, 192, 22);
    chip.setBounds (654, 50, 192, 24);
    clearBtn.setBounds (654, 110, 92, 20);
    resetBtn.setBounds (754, 110, 92, 20);
    layoutFor (isMaster());
    // the four fix buttons stand at the right of the verdict lines
    for (int i = 0; i < (int) fixButtons.size(); ++i)
        fixButtons[(size_t) i]->setBounds (508, 139 + i * 17, 128, 15);
}

// the right side has two faces: CAPTURE with its buttons on the Master, what a layer knows of its Master on a layer
void CovenMap::layoutFor (bool master)
{
    shownMaster = master ? 1 : 0;
    captureBtn.setVisible (master);
    chip.setVisible (master);
    clearBtn.setVisible (master);
    relearnBtn.setVisible (! master);
    resetBtn.setBounds (754, master ? 110 : 132, 92, 20);
    relearnBtn.setBounds (654, 132, 92, 20);
    repaint();
}

void CovenMap::clearCapture()
{
    proc.sendCommand (Dsp::cmdClearCapture);
    bounceFile = juce::File();
    repaint();
}

void CovenMap::applyFix (int line)
{
    if (line < 0 || line >= verdict.n) return;
    const auto& l = verdict.line[line];
    for (int i = 0; i < l.nFix; ++i)
        proc.setParamFromUi (l.fix[i].param, l.fix[i].value);
}

// the capture is ready: copy it out of the engine and write the WAV the chip drags
void CovenMap::takeBounce()
{
    std::vector<std::vector<float>> buf;
    double sr = 0.0;
    if (! typed.engineForUi().copyCapture (buf, sr) || buf.size() < 2 || buf[0].empty() || sr <= 0.0) return;
    const auto folder = sk::render::renderFolder ("Coven");
    const auto f = folder.getChildFile ((view.master ? "Stack bounce " : "Layer bounce ") + juce::String (++bounceNo) + ".wav");
    if (sk::render::writeWav (f, buf[0], buf[1], sr))
    {
        bounceFile = f;
        bounceSeconds = (float) ((double) buf[0].size() / sr);
        sk::render::pruneRenders (folder, 12);
    }
}

void CovenMap::tick()
{
    if (typed.copyView (view)) haveView = true;

    float p[kNumParams];
    for (int i = 0; i < kNumParams; ++i) p[i] = param (i);
    if (haveView) verdict = keeper.update (view, p, 1.0 / 30.0);
    else verdict = cov::Verdict();

    // the picture's top follows the loudest band, slowly
    if (haveView)
    {
        float m = -200.0f;
        for (int b = 0; b < kBands; ++b) m = std::max ({ m, view.meDb[b], view.sumDb[b], view.othersDb[b] });
        if (m > -100.0f)
        {
            const float target = juce::jlimit (-50.0f, -6.0f, m + 6.0f);
            topDb += (target - topDb) * 0.08f;
        }
    }

    if (shownMaster != (isMaster() ? 1 : 0)) layoutFor (isMaster());

    // the capture
    const int cs = haveView ? view.captureState : 0;
    if (cs == 3 && prevCapState != 3) takeBounce();
    if (cs == 0 && prevCapState != 0) bounceFile = juce::File();
    prevCapState = cs;
    dressCapture (captureBtn, chip);
    clearBtn.setEnabled (cs != 0);

    for (int i = 0; i < (int) fixButtons.size(); ++i)
    {
        const bool on = i < verdict.n && verdict.line[i].nFix > 0;
        if (fixButtons[(size_t) i]->isVisible() != on) fixButtons[(size_t) i]->setVisible (on);
        if (on) fixButtons[(size_t) i]->setButtonText (verdict.line[i].fixLabel);
    }
}

//==============================================================================
void CovenMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.03f);

    g.setColour (skc::brass);
    g.setFont (captionFont());
    g.drawText ("ROLE", 18, 6, 120, 18, juce::Justification::centredLeft, false);
    g.setFont (skc::sans (8.5f, true).withExtraKerningFactor (0.1f));
    g.setColour (skc::dim);
    g.drawText ("LINK", 18, 131, 100, 12, juce::Justification::centredLeft, false);
    if (! isMaster()) g.drawText ("SIDECHAIN HOLDS", 18, 168, 140, 12, juce::Justification::centredLeft, false);

    // THE STACK and its status line
    g.setColour (skc::brass);
    g.setFont (captionFont());
    g.drawText ("THE STACK", 210, 6, 120, 18, juce::Justification::centredLeft, false);
    {
        juce::String s = "waiting for audio";
        juce::Colour c = skc::dim;
        if (haveView)
        {
            const int tr = view.master && view.seen > 0 && view.transport == tNone ? (int) tSame : view.transport;
            const char* how = tr == tSame ? "in this process" : (tr == tSidechain ? "via sidechain" : "");
            if (view.listening) { s = view.master ? "listen key held: the layers play without Coven" : "plays without Coven: the Master's listen key is held"; c = skc::text; }
            else if (tr == tNone) { s = view.master ? "sees no layers" : (view.holding ? "nobody sounds: it keeps what it learned" : "alone"); }
            else if (view.master) { s = "sees " + juce::String (view.seen) + (view.seen == 1 ? " layer " : " layers ") + how; c = skc::text; }
            else { s = "sees " + juce::String (view.seen) + (view.seen == 1 ? " layer " : " layers ") + how; c = skc::text; }
        }
        g.setColour (c);
        g.setFont (skc::sans (10.0f));
        g.drawText (s, juce::Rectangle<int> (330, 7, 308, 16), juce::Justification::centredRight, false);
    }
    paintStack (g, { 206.0f, 24.0f, 434.0f, 74.0f });
    paintLegend (g, { 206.0f, 100.0f, 434.0f, 12.0f });
    paintVerdict (g);
    paintRight (g);
    endClip (g);
}

// THE STACK: every layer's 24-band spectrum overlaid in its role colour (this layer bright), the sum, the carve
// (a notch at the top and a shaded gap under this layer's line), the mud bands, the low cut.
void CovenMap::paintStack (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (skc::bg.withAlpha (0.55f));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (skc::line.withAlpha (0.6f));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);

    auto hint = [&] (const juce::String& t, juce::Rectangle<float> box)
    {
        g.setColour (skc::bg.withAlpha (0.78f));
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (skc::dim);
        g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (10.0f));
        g.drawFittedText (t, box.toNearestInt().reduced (8, 2), juce::Justification::centred, 2, 0.8f);
    };

    if (! haveView)
    {
        hint ("Play the sound: the picture fills as Coven listens.", r.withSizeKeepingCentre (300.0f, 34.0f));
        return;
    }

    const float bw = r.getWidth() / (float) kBands;
    const float top = r.getY() + 13.0f, bot = r.getBottom() - 2.0f;
    auto xB = [&] (int b) { return r.getX() + ((float) b + 0.5f) * bw; };
    auto xHz = [&] (float hz) { return r.getX() + r.getWidth() * std::log (hz / 20.0f) / std::log (1000.0f); };
    auto yOf = [&] (float db) { return bot - juce::jlimit (0.0f, 1.0f, (db - (topDb - 60.0f)) / 60.0f) * (bot - top); };

    g.saveState();
    g.reduceClipRegion (r.toNearestInt());

    const bool several = view.master || view.seen > 1;

    // the overlap: columns where this layer and the others are equally loud
    if (several)
        for (int b = 0; b < kBands; ++b)
            if (view.overlap[b] > 0.3f)
            {
                g.setColour (mudColour().withAlpha (0.30f * view.overlap[b]));
                g.fillRect (r.getX() + (float) b * bw, r.getY() + 12.0f, bw, r.getHeight() - 12.0f);
            }

    // frequency ticks
    {
        g.setFont (skc::sans (8.0f));
        const struct { float hz; const char* t; } ticks[] = { { 100.0f, "100" }, { 1000.0f, "1k" }, { 10000.0f, "10k" } };
        for (auto& t : ticks)
        {
            const float x = xHz (t.hz);
            g.setColour (skc::line.withAlpha (0.5f));
            g.fillRect (x, top, 1.0f, bot - top);
            g.setColour (skc::dim.withAlpha (0.8f));
            g.drawText (t.t, juce::Rectangle<float> (x + 1.0f, r.getBottom() - 11.0f, 24.0f, 10.0f), juce::Justification::centredLeft, false);
        }
    }

    // the mud bands (150 - 475 Hz)
    if (several)
    {
        const float x0 = r.getX() + (float) kMudLo * bw, x1 = r.getX() + (float) (kMudHi + 1) * bw;
        const float dashes[] = { 3.0f, 3.0f };
        juce::Path box, dashed;
        box.addRectangle (x0, r.getY() + 12.0f, x1 - x0, r.getHeight() - 13.0f);
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, box, dashes, 2);
        g.setColour (mudColour().withAlpha (0.55f));
        g.fillPath (dashed);
        g.setFont (skc::sans (8.0f, true));
        g.drawText ("MUD", juce::Rectangle<float> (x0 + 3.0f, r.getBottom() - 21.0f, 30.0f, 10.0f), juce::Justification::centredLeft, false);
    }

    // the curves
    struct Curve { const float* db; juce::Colour c; bool me; };
    std::vector<Curve> curves;
    if (view.master)
    {
        for (int i = 0; i < view.nLayers; ++i)
            if (view.layer[i].valid) curves.push_back ({ view.layer[i].bandDb, roleCol (view.layer[i].role), false });
    }
    else
    {
        if (view.transport == tSame && view.nLayers > 1)
        {
            for (int i = 0; i < view.nLayers; ++i)
                if (view.layer[i].valid && ! view.layer[i].self) curves.push_back ({ view.layer[i].bandDb, roleCol (view.layer[i].role), false });
        }
        else if (view.transport == tSidechain)
            curves.push_back ({ view.othersDb, greyCol(), false });
        curves.push_back ({ view.meDb, roleCol (view.role), true });
    }
    bool anySignal = false;
    for (const auto& cv : curves)
    {
        juce::Point<float> pts[kBands + 2];
        pts[0] = { r.getX(), yOf (cv.db[0]) };
        for (int b = 0; b < kBands; ++b) { pts[b + 1] = { xB (b), yOf (cv.db[b]) }; if (cv.db[b] > -100.0f) anySignal = true; }
        pts[kBands + 1] = { r.getRight(), yOf (cv.db[kBands - 1]) };
        auto line = smoothPath (pts, kBands + 2);
        auto area = line;
        area.lineTo (r.getRight(), bot + 2.0f);
        area.lineTo (r.getX(), bot + 2.0f);
        area.closeSubPath();
        g.setColour (cv.c.withAlpha (cv.me ? 0.42f : 0.20f));
        g.fillPath (area);
        g.setColour (cv.c.withAlpha (cv.me ? 1.0f : 0.7f));
        g.strokePath (line, juce::PathStrokeType (cv.me ? 1.8f : 1.1f));
    }

    // the sum (the stack as the Master hears it)
    if (several)
    {
        const float* sum = view.master ? view.meDb : view.sumDb;
        juce::Point<float> pts[kBands + 2];
        pts[0] = { r.getX(), yOf (sum[0]) };
        for (int b = 0; b < kBands; ++b) pts[b + 1] = { xB (b), yOf (sum[b]) };
        pts[kBands + 1] = { r.getRight(), yOf (sum[kBands - 1]) };
        juce::Path dashed;
        const float dashes[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.3f).createDashedStroke (dashed, smoothPath (pts, kBands + 2), dashes, 2);
        g.setColour (skc::spark.withAlpha (0.95f));
        g.fillPath (dashed);
    }

    // the carve: a notch from the top, and the dB this layer gives away under its own line
    if (! view.master)
    {
        bool any = false;
        for (int b = 0; b < kBands; ++b)
        {
            const float c = view.carveDb[b];
            if (c > -0.2f) continue;
            any = true;
            const float h = juce::jmin (11.0f, -c / 12.0f * 11.0f + 1.0f);
            g.setColour (juce::Colour (0xffd9604a).withAlpha (0.9f));
            g.fillRect (r.getX() + (float) b * bw + 1.5f, r.getY() + 1.0f, bw - 3.0f, h);
            if (view.meDb[b] > -100.0f)
            {
                const float y0 = yOf (view.meDb[b]), y1 = yOf (view.meDb[b] + c);
                g.setColour (juce::Colour (0xffd9604a).withAlpha (0.75f));
                g.fillRect (r.getX() + (float) b * bw + 2.0f, y0, bw - 4.0f, juce::jmax (1.0f, y1 - y0));
            }
        }
        g.setFont (skc::sans (8.0f, true));
        g.setColour (any ? juce::Colour (0xffd9604a) : skc::dim.withAlpha (0.7f));
        g.drawText ("CARVE", juce::Rectangle<float> (r.getRight() - 40.0f, r.getY() + 1.0f, 38.0f, 10.0f), juce::Justification::centredRight, false);
    }

    // the low cut (what this layer gives up under its corner), and the other layers' corners
    if (! view.master && view.lowCutHz > 1.0f)
    {
        const float xl = xHz (view.lowCutHz);
        g.setColour (skc::bg.withAlpha (0.5f));
        g.fillRect (r.getX(), r.getY() + 12.0f, xl - r.getX(), r.getHeight() - 12.0f);
        const float dashes[] = { 3.0f, 2.0f };
        g.setColour (roleCol (view.role));
        g.drawDashedLine (juce::Line<float> (xl, top, xl, bot), dashes, 2, 1.2f);
        g.setFont (skc::sans (8.5f, true));
        g.drawText ("LOW CUT " + juce::String (juce::roundToInt (view.lowCutHz)) + " Hz", juce::Rectangle<float> (xl + 3.0f, top - 1.0f, 90.0f, 10.0f), juce::Justification::centredLeft, false);
    }
    if (view.transport == tSame || view.master)
        for (int i = 0; i < view.nLayers; ++i)
        {
            const auto& lv = view.layer[i];
            if (! lv.valid || (lv.self && ! view.master) || lv.lowCutHz < 1.0f) continue;
            const float x = xHz (lv.lowCutHz);
            juce::Path t;
            t.addTriangle (x - 3.5f, bot + 1.0f, x + 3.5f, bot + 1.0f, x, bot - 5.0f);
            g.setColour (roleCol (lv.role));
            g.fillPath (t);
        }
    if (! view.master && view.anchor && view.seen > 1)
    {
        g.setColour (skc::dim);
        g.setFont (grimoire::on() ? grimoire::italic (10.5f) : skc::sans (8.5f));
        g.drawText ("owns the lows", juce::Rectangle<float> (r.getX() + 4.0f, top - 1.0f, 100.0f, 11.0f), juce::Justification::centredLeft, false);
    }
    g.restoreState();

    if (view.transport == tNone && ! view.master && ! view.holding)
        hint ("Alone: put Coven on the other layers (same Group), or send them to the sidechain.", { r.getX() + 120.0f, r.getY() + 16.0f, r.getWidth() - 140.0f, 32.0f });
    else if (view.master && view.seen == 0)
        hint ("No layers yet: put a Coven with this Group on each layer track.", { r.getX() + 90.0f, r.getY() + 16.0f, r.getWidth() - 140.0f, 32.0f });
    else if (! anySignal)
        hint ("Play the sound: the picture fills as Coven listens.", r.withSizeKeepingCentre (300.0f, 34.0f));
}

// under the picture: one tag per layer, its role colour, its time shift and its polarity
void CovenMap::paintLegend (juce::Graphics& g, juce::Rectangle<float> r)
{
    if (! haveView) return;
    struct Tag { int role; juce::String shift; bool late, flip, me, grey; };
    std::vector<Tag> tags;
    auto shiftOf = [] (float ms) { return std::abs (ms) >= 0.05f ? signedMs (ms) : juce::String(); };
    if (view.master || (view.transport == tSame && view.nLayers > 1))
    {
        for (int i = 0; i < view.nLayers; ++i)
        {
            const auto& lv = view.layer[i];
            if (! lv.valid) continue;
            juce::String s = shiftOf (lv.shiftMs);
            const bool late = s.isEmpty() && ! kRoles[lv.role].anchor && std::abs (lv.lateMs) >= 1.0f;
            const bool loss = view.master && ! late && lv.lossKnown;   // on the Master the number is what the layer lost in loudness
            if (loss) s = juce::String (-lv.lossDb + 0.0f, 1).replace ("-0.0", "0.0") + " dB";
            if (late) s = "late " + juce::String (std::abs (lv.lateMs), 1) + " ms";
            tags.push_back ({ lv.role, s, late, lv.polarity < 0, lv.self && ! view.master, false });
        }
    }
    else
    {
        juce::String s = shiftOf (view.shiftMs);
        const bool late = s.isEmpty() && ! view.anchor && view.alignConf >= 0.25f && std::abs (view.lateMs) >= 1.0f;
        if (late) s = "late " + juce::String (std::abs (view.lateMs), 1) + " ms";
        tags.push_back ({ view.role, s, late, view.polarity < 0, true, false });
        if (view.transport == tSidechain) tags.push_back ({ -1, "", false, false, false, true });
    }
    if (tags.empty()) return;
    const float slot = juce::jmin (112.0f, r.getWidth() / (float) tags.size());
    const bool shortNames = slot < 82.0f;
    for (size_t i = 0; i < tags.size(); ++i)
    {
        const auto& t = tags[i];
        const float x = r.getX() + (float) i * slot;
        const auto c = t.grey ? greyCol() : roleCol (t.role);
        g.setColour (c);
        g.fillEllipse (x + 2.0f, r.getCentreY() - 3.5f, 7.0f, 7.0f);
        juce::String name = t.grey ? juce::String ("the others") : juce::String (kRoleNames[t.role]);
        if (shortNames && ! t.grey) name = name.substring (0, 3);
        g.setFont (skc::sans (9.0f, t.me));
        g.setColour (t.me ? skc::text : skc::dim);
        const float nameW = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), name) + 4.0f;
        g.drawText (name, juce::Rectangle<float> (x + 12.0f, r.getY(), nameW, r.getHeight()), juce::Justification::centredLeft, false);
        float tx = x + 12.0f + nameW;
        if (t.shift.isNotEmpty())
        {
            g.setColour (t.late ? juce::Colour (0xffd9604a) : skc::text);
            g.setFont (skc::sans (8.5f));
            const float w = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), t.shift) + 3.0f;
            g.drawText (t.shift, juce::Rectangle<float> (tx, r.getY(), w, r.getHeight()), juce::Justification::centredLeft, false);
            tx += w;
        }
        if (t.flip)
        {
            g.setColour (juce::Colour (0xffd9604a));
            g.fillRoundedRectangle (tx + 1.0f, r.getCentreY() - 4.5f, 17.0f, 9.0f, 2.0f);
            g.setColour (skc::bg);
            g.setFont (skc::sans (7.5f, true));
            g.drawText ("INV", juce::Rectangle<float> (tx + 1.0f, r.getCentreY() - 4.5f, 17.0f, 9.0f), juce::Justification::centred, false);
        }
    }
}

// the verdict: a headline and up to four plain lines (the fix buttons are components to the right)
void CovenMap::paintVerdict (juce::Graphics& g)
{
    const int st = verdict.state;
    const juce::Colour hc = st == vClean ? cleanColour() : (st == vMuddled ? skc::rust : (st == vProblems ? mudColour() : skc::dim));
    g.setColour (hc);
    g.setFont (grimoire::on() ? grimoire::display (17.0f) : skc::title (13.5f));
    g.drawText (verdict.headline, 210, 113, 280, 24, juce::Justification::centredLeft, false);
    g.setColour (skc::dim);
    if (st == vListening)
    {
        g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (10.0f));
        g.drawText ("it needs about 1.5 s of sound", 420, 117, 216, 16, juce::Justification::centredRight, false);
    }
    else if (st == vAlone)
    {
        g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (10.0f));
        g.drawText ("nobody to hear but the sidechain", 400, 117, 236, 16, juce::Justification::centredRight, false);
    }
    else
    {
        g.setFont (skc::sans (9.5f));
        juce::String s = juce::String (verdict.found) + " found, " + juce::String (verdict.remaining) + " left";
        if (verdict.remaining > 4) s += " (4 shown)";
        g.drawText (s, 480, 117, 156, 16, juce::Justification::centredRight, false);
    }
    g.setColour (skc::line.withAlpha (0.6f));
    g.fillRect (210.0f, 137.0f, 430.0f, 1.0f);

    if (st == vListening || st == vAlone) return;
    if (st == vClean)
    {
        g.setColour (skc::dim);
        g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (10.0f));
        const bool m = haveView && view.master;
        const float lost = m && view.loudInLufs > -100.0f && view.loudOutLufs > -100.0f ? view.loudInLufs - view.loudOutLufs : 0.0f;
        juce::String line = "Every layer is clean: nothing cancels, nothing piles up.";
        if (std::abs (lost) >= 0.3f)
        {
            line = "The layers leave Coven " + juce::String (std::abs (lost), 1) + (lost > 0 ? " dB quieter" : " dB louder")
                 + (view.matchState == mtHolding ? (lost > 0 ? ". The match gives it back." : ". The match takes it back.") : (view.matchState == mtOff ? ". Match can level it." : "."));
        }
        if (m)
        {
            bool any = false; for (int i = 0; i < view.nLayers; ++i) any = any || (view.layer[i].valid && view.layer[i].lossKnown);
            if (any) g.drawText ("the numbers beside the names: what each layer lost in loudness", 214, 160, 420, 16, juce::Justification::centredLeft, false);
            g.setColour (skc::text);
        }
        g.drawFittedText (m ? line : juce::String ("Nothing cancels, nothing piles up: this layer sits well in the stack."),
                          { 214, 142, 420, 18 }, juce::Justification::centredLeft, 1, 0.8f);
        return;
    }
    for (int i = 0; i < verdict.n && i < 4; ++i)
    {
        const auto& l = verdict.line[i];
        const float y = 139.0f + (float) i * 17.0f;
        diamond (g, 217.0f, y + 8.0f, 3.6f, kindColour (l.kind), true);
        g.setColour (skc::text);
        g.setFont (skc::sans (10.5f));
        const int w = l.nFix > 0 ? 274 : 408;
        g.drawFittedText (l.text, { 228, (int) y, w, 16 }, juce::Justification::centredLeft, 1, 0.62f);
    }
}

// the right column: CAPTURE on the Master, THE MASTER on a layer, and the mud meter under either
void CovenMap::paintCapture (juce::Graphics& g)
{
    g.setColour (skc::brass);
    g.setFont (captionFont());
    g.drawText ("CAPTURE", 658, 6, 120, 18, juce::Justification::centredLeft, false);

    const int cs = haveView ? view.captureState : 0;
    g.setColour (skc::dim);
    g.setFont (grimoire::on() ? grimoire::italic (11.5f) : skc::sans (9.5f));
    const juce::String hint = cs == 1 ? "Play the effect: it starts at the first sound over -60 dBFS."
                            : cs == 2 ? "Recording the stack: it stops after 1.5 s of quiet."
                            : cs == 3 ? "Drag the bounce to a track, or save a copy with a right-click."
                                      : "The whole stack as one file, as it leaves the Master.";
    g.drawFittedText (hint, { 656, 78, 190, 28 }, juce::Justification::topLeft, 2, 0.8f);
}

void CovenMap::paintMasterSeen (juce::Graphics& g)
{
    g.setColour (skc::brass);
    g.setFont (captionFont());
    g.drawText ("THE MASTER", 658, 6, 160, 18, juce::Justification::centredLeft, false);

    const juce::String grp = juce::String (juce::roundToInt (param (pGroup)));
    juce::String head, body, foot;
    bool seen = false;
    if (! haveView) head = "Not running yet.";
    else if (view.masterSeen)
    {
        seen = true;
        const float h = view.masterHoldsDb;
        head = std::abs (h) < 0.05f ? juce::String ("There, and level") : "Gives " + juce::String (h > 0 ? "+" : "") + juce::String (h, 1) + " dB";
        body = view.masterGlueDb >= 0.1f ? "Its glue takes " + juce::String (view.masterGlueDb, 1) + " dB on the hits." : juce::String ("Its glue rests now.");
        foot = "Capture for one layer is in the gear.";
    }
    else if (view.transport == tSidechain)
    {
        head = "Cannot be seen from here";
        body = "This host keeps the plugins apart, so a Master can only make up what its own glue takes.";
    }
    else
    {
        head = "None in group " + grp;
        body = "Put one more Coven on the bus where the layers meet and pick Master: it keeps the stack as loud as your layers were.";
    }
    if (! seen && haveView && view.stackLossKnown && view.stackLossDb >= 0.3f)
        foot = "This stack leaves about " + juce::String (view.stackLossDb, 1) + " dB quieter.";

    if (seen) { g.setColour (roleCol (rMaster)); g.fillEllipse (659.0f, 32.0f, 7.0f, 7.0f); }
    g.setColour (skc::text);
    g.setFont (grimoire::on() ? grimoire::display (15.5f) : skc::sans (12.0f, true));
    g.drawFittedText (head, { seen ? 672 : 658, 26, seen ? 172 : 186, 19 }, juce::Justification::centredLeft, 1, 0.8f);
    g.setColour (skc::dim);
    g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (9.5f));
    g.drawFittedText (body, { 658, 47, 188, seen ? 30 : 58 }, juce::Justification::topLeft, seen ? 2 : 4, 0.85f);
    if (foot.isNotEmpty())
    {
        g.setColour (seen ? skc::dim : skc::brass);
        g.drawFittedText (foot, { 658, 110, 188, 17 }, juce::Justification::centredLeft, 1, 0.75f);
    }
}

void CovenMap::paintRight (juce::Graphics& g)
{
    if (isMaster()) paintCapture (g); else paintMasterSeen (g);

    // the mud meter: how much this layer adds to the others at 150-500 Hz, before and after the carve
    g.setColour (skc::brass);
    g.setFont (captionFont());
    g.drawText (haveView && view.master ? "STACK MUD" : "MUD", 658, 157, 100, 16, juce::Justification::centredLeft, false);
    g.setColour (skc::dim);
    g.setFont (skc::sans (8.5f));
    g.drawText ("150-500 Hz", 740, 159, 104, 12, juce::Justification::centredRight, false);

    const juce::Rectangle<float> bar (658.0f, 176.0f, 184.0f, 9.0f);
    g.setColour (skc::bg.withAlpha (0.7f));
    g.fillRoundedRectangle (bar, 2.0f);
    g.setColour (skc::line.withAlpha (0.7f));
    g.drawRoundedRectangle (bar, 2.0f, 1.0f);
    const float full = 6.0f;
    auto xOfDb = [&] (float db) { return bar.getX() + juce::jlimit (0.0f, 1.0f, db / full) * bar.getWidth(); };
    juce::String txt = "-";
    const bool shown = haveView && (view.master || view.seen > 1) && view.activeSeconds > 0.5f;
    if (shown)
    {
        const float a = juce::jmax (0.0f, view.mudDb), b = juce::jmax (0.0f, view.mudPostDb);
        g.setColour (mudColour().withAlpha (0.35f));
        g.fillRoundedRectangle (bar.withRight (juce::jmax (bar.getX() + 2.0f, xOfDb (a))), 2.0f);
        g.setColour (b < a - 0.05f ? cleanColour() : mudColour());
        g.fillRoundedRectangle (bar.withRight (juce::jmax (bar.getX() + 2.0f, xOfDb (b))).reduced (0.0f, 2.0f), 1.5f);
        if (a - b > 0.1f)
        {
            g.setColour (skc::text);
            g.drawLine (xOfDb (a), bar.getY() - 2.0f, xOfDb (a), bar.getBottom() + 2.0f, 1.2f);
        }
        txt = view.master ? "buildup +" + juce::String (b, 1) + " dB"
                          : "adds +" + juce::String (a, 1) + " dB, left +" + juce::String (b, 1) + " dB";
    }
    g.setColour (skc::dim);
    g.setFont (skc::sans (9.5f));
    g.drawText (txt, juce::Rectangle<int> (656, 188, 190, 14), juce::Justification::centredLeft, false);
}

//==============================================================================
void CovenGear::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    g.setColour (down ? skc::text : (over ? skc::text.withAlpha (0.9f) : skc::brass));
    for (int i = 0; i < 8; ++i)
    {
        const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
        g.drawLine (c.x + 6.0f * std::sin (a), c.y - 6.0f * std::cos (a), c.x + 9.0f * std::sin (a), c.y - 9.0f * std::cos (a), 2.4f);
    }
    g.drawEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f, 1.6f);
    g.drawEllipse (c.x - 2.5f, c.y - 2.5f, 5.0f, 5.0f, 1.2f);
}

//==============================================================================
namespace
{
    using PBase = sk::SkProcessorBase;

    float nrm (PBase& p, int idx)
    {
        const auto& in = p.info (idx);
        return juce::jlimit (0.0f, 1.0f, (p.getParam (idx) - in.lo) / (in.hi - in.lo));
    }

    // The small pictures at the top of the cards (viewBox 150 x 46). Each follows every parameter on its card.
    void drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box, PBase& p, const View* v)
    {
        const float s = box.getHeight() / 46.0f;
        g.addTransform (juce::AffineTransform::scale (s).translated (box.getCentreX() - 75.0f * s, box.getY()));
        const auto gld = skc::brass, dimC = skc::dim;
        const float dashes[] = { 3.0f, 3.0f };
        const float pi = juce::MathConstants<float>::pi;
        auto label = [&] (const juce::String& t, juce::Colour c = skc::dim)
        {
            g.setColour (c);
            g.setFont (skc::sans (8.5f, true));
            g.drawText (t, juce::Rectangle<float> (56.0f, 0.0f, 72.0f, 11.0f), juce::Justification::centredRight, false);
        };

        switch (which)
        {
            case 0:   // the carve: a spectrum with a mud hump; Depth x Max Cut notches the hump, Keep Loudness lifts what it owns
            {
                const float depth = nrm (p, pDepth), maxCut = p.getParam (pMaxCut);
                const bool keep = p.getParam (pKeepLoud) > 0.5f;
                const float cutDb = depth * maxCut, cutPx = juce::jmin (24.0f, cutDb / 12.0f * 24.0f);
                auto base = [] (float x)
                {
                    return 9.0f + 7.0f * std::exp (-std::pow ((x - 26.0f) / 16.0f, 2.0f)) + 17.0f * std::exp (-std::pow ((x - 66.0f) / 12.0f, 2.0f))
                           + 10.0f * std::exp (-std::pow ((x - 112.0f) / 18.0f, 2.0f));
                };
                juce::Path orig, now;
                for (float x = 8.0f; x <= 142.0f; x += 2.0f)
                {
                    const float h0 = base (x);
                    const float notch = cutPx * std::exp (-std::pow ((x - 66.0f) / 11.0f, 2.0f));
                    const float lift = keep ? 0.32f * cutPx * (std::exp (-std::pow ((x - 26.0f) / 16.0f, 2.0f)) + std::exp (-std::pow ((x - 112.0f) / 18.0f, 2.0f))) : 0.0f;
                    const float y0 = 44.0f - h0, y1 = 44.0f - (h0 - notch + lift);
                    if (x == 8.0f) { orig.startNewSubPath (x, y0); now.startNewSubPath (x, y1); } else { orig.lineTo (x, y0); now.lineTo (x, y1); }
                }
                juce::Path d;
                juce::PathStrokeType (1.0f).createDashedStroke (d, orig, dashes, 2);
                g.setColour (dimC.withAlpha (0.8f));
                g.fillPath (d);
                auto fill = now;
                fill.lineTo (142.0f, 44.0f); fill.lineTo (8.0f, 44.0f); fill.closeSubPath();
                g.setColour (gld.withAlpha (0.16f));
                g.fillPath (fill);
                g.setColour (gld);
                g.strokePath (now, juce::PathStrokeType (1.7f));
                g.setColour (skc::line);
                g.drawLine (8.0f, 44.5f, 142.0f, 44.5f, 1.0f);
                label (depth > 0.01f ? "-" + juce::String (cutDb, 1) + " dB" : "OFF", depth > 0.01f ? skc::rust : skc::dim);
                break;
            }
            case 1:   // the low end: a high-pass curve at the corner, the sub rumble it takes away
            {
                const int mode = juce::roundToInt (p.getParam (pLowEnd));
                float fc = 0.0f;
                if (mode == mManual) fc = p.getParam (pLowCut);
                else if (mode == mAuto && v != nullptr && v->lowCutHz > 1.0f) fc = v->lowCutHz;
                auto xOf = [] (float hz) { return 10.0f + 130.0f * std::log (hz / 20.0f) / std::log (50.0f); };
                juce::Path rumble;
                rumble.startNewSubPath (10.0f, 44.0f);
                for (float x = 10.0f; x <= 140.0f; x += 2.0f) rumble.lineTo (x, 44.0f - 17.0f * std::exp (-std::pow ((x - 38.0f) / 16.0f, 2.0f)) - 5.0f);
                rumble.lineTo (140.0f, 44.0f); rumble.closeSubPath();
                g.setColour (dimC.withAlpha (0.28f));
                g.fillPath (rumble);
                juce::Path hp;
                for (float x = 10.0f; x <= 140.0f; x += 1.5f)
                {
                    const float f = 20.0f * std::pow (50.0f, (x - 10.0f) / 130.0f);
                    const float db = fc > 1.0f ? -10.0f * std::log10 (1.0f + std::pow (fc / f, 8.0f)) : 0.0f;
                    const float y = 12.0f + 0.7f * juce::jmin (40.0f, -db);
                    if (x == 10.0f) hp.startNewSubPath (x, y); else hp.lineTo (x, y);
                }
                if (fc > 1.0f)
                {
                    auto fill = hp;
                    fill.lineTo (140.0f, 44.0f); fill.lineTo (10.0f, 44.0f); fill.closeSubPath();
                    g.setColour (gld.withAlpha (0.14f));
                    g.fillPath (fill);
                    const float x = xOf (fc);
                    g.setColour (skc::spark.withAlpha (0.8f));
                    g.drawDashedLine (juce::Line<float> (x, 12.0f, x, 44.0f), dashes, 2, 1.0f);
                    g.setColour (gld);
                }
                else g.setColour (dimC);
                g.strokePath (hp, juce::PathStrokeType (1.7f));
                g.setColour (skc::line);
                g.drawLine (10.0f, 44.5f, 140.0f, 44.5f, 1.0f);
                label (mode == mOff ? "OFF" : (fc > 1.0f ? juce::String (juce::roundToInt (fc)) + " Hz" : "AUTO"), fc > 1.0f ? skc::text : skc::dim);
                break;
            }
            case 2:   // the time: the stack's transient and this layer's, before and after the move; Range brackets how far it may go
            {
                const int mode = juce::roundToInt (p.getParam (pAlign));
                float late = v != nullptr ? (std::abs (v->lateMs) >= 0.3f ? v->lateMs : 0.0f) : 4.0f;
                if (mode == mManual && v == nullptr) late = 4.0f;
                float shift = 0.0f;
                if (mode == mManual) shift = p.getParam (pAlignShift);
                else if (mode == mAuto) shift = v != nullptr ? v->shiftMs : -late;
                const float ref = 75.0f, ppm = 5.0f;
                const float rawX = juce::jlimit (14.0f, 136.0f, ref + late * ppm), endX = juce::jlimit (14.0f, 136.0f, rawX + shift * ppm);
                auto spike = [&] (float x, float yBase, juce::Colour c, float a, bool dashed)
                {
                    g.setColour (c.withAlpha (a));
                    if (dashed) g.drawDashedLine (juce::Line<float> (x, yBase, x, yBase - 12.0f), dashes, 2, 1.6f);
                    else g.drawLine (x, yBase, x, yBase - 12.0f, 2.4f);
                    for (int i = 1; i <= 3; ++i) g.fillRect (x + 3.0f * (float) i, yBase - 12.0f * std::pow (0.55f, (float) i + 1.0f) - 1.0f, 1.6f, 12.0f * std::pow (0.55f, (float) i + 1.0f) + 1.0f);
                };
                g.setColour (skc::line);
                g.drawLine (8.0f, 21.5f, 142.0f, 21.5f, 1.0f);
                g.drawLine (8.0f, 43.5f, 142.0f, 43.5f, 1.0f);
                spike (ref, 21.0f, gld, 1.0f, false);
                if (std::abs (endX - rawX) > 1.0f)
                {
                    spike (rawX, 43.0f, dimC, 0.7f, true);
                    g.setColour (skc::spark.withAlpha (0.7f));
                    g.drawArrow (juce::Line<float> (rawX, 30.0f, endX, 30.0f), 1.0f, 5.0f, 5.0f);
                }
                spike (endX, 43.0f, skc::spark, 1.0f, false);
                g.setColour (skc::line.brighter (0.2f));
                g.drawLine (ref, 8.0f, ref, 44.0f, 0.6f);
                if (mode == mAuto)
                {
                    const float rg = p.getParam (pAlignRange) * ppm;
                    g.setColour (gld.withAlpha (0.55f));
                    g.drawLine (juce::jmax (8.0f, rawX - rg), 30.0f, juce::jmin (142.0f, rawX + rg), 30.0f, 0.8f);
                    g.fillRect (juce::jmax (8.0f, rawX - rg) - 0.5f, 27.5f, 1.2f, 5.0f);
                    g.fillRect (juce::jmin (142.0f, rawX + rg) - 0.5f, 27.5f, 1.2f, 5.0f);
                }
                label (mode == mOff ? "OFF" : (std::abs (shift) >= 0.05f ? signedMs (shift) : (mode == mAuto ? "AUTO" : "0 ms")), std::abs (shift) >= 0.05f ? skc::text : skc::dim);
                break;
            }
            case 3:   // the phase: two waves, in and out of step; Invert (or Auto when it flips) turns this one over
            {
                const int mode = juce::roundToInt (p.getParam (pPolarity));
                const bool rawOut = v != nullptr ? (v->cancelBand >= 0 || v->lowCorr < -0.1f || v->lowCorrFound <= -0.3f) : true;
                const bool flipped = mode == 2 || (mode == mAuto && (v != nullptr ? v->polarity < 0 : rawOut));
                const float rawPh = rawOut ? pi : 0.0f, ph = rawPh + (flipped ? pi : 0.0f);
                const bool inStep = std::cos (ph) > 0.0f;
                auto wave = [&] (float yc, float phase, juce::Colour c, float th, bool dashed)
                {
                    juce::Path w;
                    for (float x = 8.0f; x <= 142.0f; x += 1.5f)
                    {
                        const float y = yc - 8.0f * std::sin (2.0f * pi * 2.0f * (x - 8.0f) / 134.0f + phase);
                        if (x == 8.0f) w.startNewSubPath (x, y); else w.lineTo (x, y);
                    }
                    if (dashed) { juce::Path d; juce::PathStrokeType (1.0f).createDashedStroke (d, w, dashes, 2); g.setColour (c); g.fillPath (d); }
                    else { g.setColour (c); g.strokePath (w, juce::PathStrokeType (th)); }
                };
                wave (15.0f, 0.0f, gld, 1.7f, false);
                if (flipped) wave (36.0f, rawPh, dimC.withAlpha (0.8f), 1.0f, true);
                wave (36.0f, ph, inStep ? skc::spark : skc::rust, 1.7f, false);
                label (inStep ? (mode == mOff ? "IN STEP" : "FLIPPED") : "CANCELS", inStep ? skc::dim : skc::rust);
                break;
            }
            case 4:   // the shape: the role's band (the Role Shape EQ at its amount, filled) and the Weight tilt (dashed)
            {
                const int role = juce::jlimit (0, (int) kNumRoles - 1, juce::roundToInt (p.getParam (pRole)));
                const float a = p.getParam (pRoleShape) / 100.0f;
                const float w = (p.getParam (pWeight) - 50.0f) / 50.0f;   // -1 .. +1
                auto fOf = [] (float x) { return 20.0f * std::pow (1000.0f, (x - 10.0f) / 130.0f); };
                const bool has = roleHasShape (role) && a > 0.005f;
                juce::Path sh, tilt;
                for (float x = 10.0f; x <= 140.0f; x += 1.5f)
                {
                    const float f = fOf (x);
                    const float db = has ? (float) shapeDb (role, a, f) : 0.0f;
                    const float y = juce::jlimit (12.0f, 44.0f, 20.0f - 0.6f * db);
                    const float yt = 20.0f - 1.5f * w * (float) spectralTilt (f);
                    if (x == 10.0f) { sh.startNewSubPath (x, y); tilt.startNewSubPath (x, yt); } else { sh.lineTo (x, y); tilt.lineTo (x, yt); }
                }
                auto fill = sh;
                fill.lineTo (140.0f, 44.0f); fill.lineTo (10.0f, 44.0f); fill.closeSubPath();
                g.setColour (roleCol (role).withAlpha (has ? 0.30f : 0.10f));
                g.fillPath (fill);
                g.setColour (has ? gld : dimC);
                g.strokePath (sh, juce::PathStrokeType (1.7f));
                if (std::abs (w) > 0.02f)
                {
                    juce::Path d;
                    juce::PathStrokeType (1.0f).createDashedStroke (d, tilt, dashes, 2);
                    g.setColour (skc::spark.withAlpha (0.85f));
                    g.fillPath (d);
                }
                g.setColour (skc::line);
                g.drawLine (10.0f, 44.5f, 140.0f, 44.5f, 1.0f);
                g.setColour (dimC);
                g.setFont (skc::sans (8.0f, true));
                g.drawText ("WEIGHT " + juce::String (juce::roundToInt (p.getParam (pWeight))) + " %", juce::Rectangle<float> (22.0f, 0.0f, 90.0f, 10.0f), juce::Justification::centredLeft, false);
                if (has && v != nullptr && v->shapeGrDb >= 0.1f)
                    g.drawText ("COMP -" + juce::String (v->shapeGrDb, 1), juce::Rectangle<float> (10.0f, 34.0f, 60.0f, 10.0f), juce::Justification::centredLeft, false);
                label (! roleHasShape (role) ? "NO SHAPE" : (has ? "SHAPE " + juce::String (juce::roundToInt (a * 100.0f)) + " %" : "OFF"), has ? skc::text : skc::dim);
                break;
            }
            default:  // the out: the Output gain on a -12 .. +12 dB scale, Make-up on it, and the level account: lost, made up
            {
                const float out = p.getParam (pOutput), mk = p.getParam (pMakeup);
                const float x0 = 14.0f, x1 = 136.0f, xc = 75.0f;
                auto xOf = [&] (float db) { return xc + juce::jlimit (-12.0f, 12.0f, db) / 12.0f * (x1 - xc); };
                g.setColour (skc::line);
                g.fillRoundedRectangle (x0, 22.0f, x1 - x0, 6.0f, 3.0f);
                g.setColour (dimC);
                for (int db = -12; db <= 12; db += 6) g.fillRect (xOf ((float) db) - 0.5f, 30.0f, 1.0f, db == 0 ? 6.0f : 3.0f);
                g.setColour (gld);
                g.fillRoundedRectangle (juce::jmin (xc, xOf (out)), 22.0f, std::abs (xOf (out) - xc), 6.0f, 3.0f);
                juce::Path knob;
                knob.addTriangle (xOf (out) - 4.0f, 17.0f, xOf (out) + 4.0f, 17.0f, xOf (out), 22.0f);
                g.setColour (skc::spark);
                g.fillPath (knob);
                if (std::abs (mk) >= 0.05f)   // Make-up: a thin bar under the scale
                {
                    g.setColour (skc::text.withAlpha (0.7f));
                    g.fillRect (juce::jmin (xc, xOf (mk)), 29.0f, std::abs (xOf (mk) - xc), 2.0f);
                }
                if (v != nullptr && ! v->master)
                {
                    const float net = v->madeUpDb - v->lostDb;
                    g.setColour (net < -1.0f ? skc::rust : dimC);
                    g.setFont (skc::sans (8.0f));
                    g.drawText ("lost " + juce::String (v->lostDb, 1) + ", made up " + juce::String (v->madeUpDb, 1) + " dB",
                                juce::Rectangle<float> (10.0f, 36.0f, 130.0f, 10.0f), juce::Justification::centred, false);
                }
                g.setColour (dimC);
                g.setFont (skc::sans (8.0f));
                g.drawText ("-12", juce::Rectangle<float> (14.0f, 8.0f, 24.0f, 10.0f), juce::Justification::centredLeft, false);
                g.drawText ("+12", juce::Rectangle<float> (112.0f, 8.0f, 24.0f, 10.0f), juce::Justification::centredRight, false);
                label (juce::String (out, 1) + " dB", std::abs (out) < 0.05f ? skc::dim : skc::text);
                break;
            }
        }
    }

    // The Master's three pictures (`box` is theirs alone).
    void drawMasterArt (int which, juce::Graphics& g, juce::Rectangle<float> box, PBase& p, const View* v)
    {
        const auto in = box.reduced (10.0f, 6.0f);
        const auto gold = juce::Colour (0xffc9b27a);
        const bool heard = v != nullptr && v->master && v->loudInLufs > -100.0f && v->loudOutLufs > -100.0f;
        auto font = [] (float px) { return grimoire::on() ? grimoire::display (px) : skc::sans (px - 3.0f); };
        auto line = [&] (float y, float h, const juce::String& name, const juce::String& value, float k, juce::Colour c, float nameW, bool lit, float mark)
        {
            g.setFont (font (13.0f));
            g.setColour (lit ? skc::text : skc::dim);
            g.drawText (name, juce::Rectangle<float> (in.getX(), y, nameW, h), juce::Justification::centredLeft, false);
            g.drawText (value, juce::Rectangle<float> (in.getRight() - 58.0f, y, 58.0f, h), juce::Justification::centredRight, false);
            const juce::Rectangle<float> bar (in.getX() + nameW + 4.0f, y + h * 0.5f - 3.5f, in.getWidth() - nameW - 66.0f, 7.0f);
            g.setColour (skc::dim.withAlpha (0.22f));
            g.fillRect (bar);
            g.setColour (c);
            g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, k)));
            if (mark > 0.0f) { g.setColour (skc::text); g.fillRect (bar.getX() + bar.getWidth() * mark - 0.5f, bar.getY() - 2.5f, 1.2f, bar.getHeight() + 5.0f); }
        };
        auto db = [] (float x, const char* unit) { return x > -100.0f ? juce::String (x, 1) + unit : juce::String ("-"); };

        if (which == 0)        // the match: how loud the layers were, how loud they arrive, how loud they leave
        {
            const float a = heard ? v->loudInLufs : -120.0f, b = heard ? v->loudOutLufs : -120.0f;
            const float c = heard ? b + v->matchDb - v->heldBackDb : -120.0f;
            const float top = std::max ({ a, b, c }) + 3.0f;
            auto k = [&] (float x) { return x > -100.0f ? 1.0f - (top - x) / 18.0f : 0.0f; };
            const float h = in.getHeight() / 3.0f;
            line (in.getY(), h, "your layers", db (a, " LUFS"), k (a), gold, 66.0f, true, 0.0f);
            line (in.getY() + h, h, "after Coven", db (b, ""), k (b), skc::dim.withAlpha (0.8f), 66.0f, false, 0.0f);
            line (in.getY() + 2 * h, h, "as it leaves", db (c, ""), k (c), cleanColour(), 66.0f, true, 0.0f);
        }
        else if (which == 1)   // the glue: a hit, and the gain over it: Let Through is where it starts to hold, Glue how deep
        {
            const float amt = p.getParam (pGlue) / 100.0f, through = p.getParam (pThrough);
            const float x0 = in.getX(), w = in.getWidth(), y1 = in.getBottom(), h = in.getHeight();
            const float hit = x0 + w * 0.10f, ms = w * 0.80f / 420.0f;   // the picture is about 420 ms wide
            juce::Path env; env.startNewSubPath (x0, y1); env.lineTo (hit - 2.0f, y1); env.lineTo (hit, y1 - h * 0.86f);
            for (float x = hit; x <= x0 + w; x += 3.0f) env.lineTo (x, y1 - h * 0.86f * (0.75f * std::exp (-(x - hit) / (w * 0.10f)) + 0.25f * std::exp (-(x - hit) / (w * 0.42f))));
            env.lineTo (x0 + w, y1); env.closeSubPath();
            g.setColour (skc::dim.withAlpha (0.35f));
            g.fillPath (env);
            const float deep = amt * h * 0.62f, yTop = in.getY() + 3.0f;
            juce::Path gr; gr.startNewSubPath (x0, yTop); gr.lineTo (hit, yTop);
            for (float x = hit; x <= x0 + w; x += 3.0f)
            {
                const float t = (x - hit) / ms;
                gr.lineTo (x, yTop + deep * (1.0f - std::exp (-t / through)) * std::exp (-t / 170.0f) * 1.25f);
            }
            g.setColour (amt > 0.0f ? skc::brass : skc::dim);
            g.strokePath (gr, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            const bool works = v != nullptr && v->master && amt > 0.0f;
            g.setFont (font (14.0f));
            g.setColour (works && v->glueGrDb >= 0.1f ? skc::brass : skc::dim);
            g.drawText (amt <= 0.0f ? juce::String ("off") : (works && v->glueGrDb >= 0.1f ? "-" + juce::String (v->glueGrDb, 1) + " dB" : juce::String ("at rest")),
                        juce::Rectangle<float> (x0 + w - 90.0f, in.getCentreY() - 10.0f, 90.0f, 18.0f), juce::Justification::centredRight, false);
        }
        else                   // the out: the layers' own peaks and what leaves, against -1 dBFS
        {
            const bool m = v != nullptr && v->master;
            const float a = m ? v->rawPeakDb : -120.0f, b = m ? v->outPeakDb : -120.0f;
            auto k = [] (float x) { return x > -100.0f ? (x + 24.0f) / 30.0f : 0.0f; };
            const float h = in.getHeight() / 3.0f, mark = 23.0f / 30.0f;
            line (in.getY(), h, "peak, your layers", db (a, " dB"), k (a), gold, 98.0f, true, mark);
            line (in.getY() + h, h, "peak, leaving", db (b, " dB"), k (b), b > -1.0f && b > a + 0.1f ? mudColour() : cleanColour(), 98.0f, true, mark);
            g.setFont (grimoire::on() ? grimoire::italic (11.5f) : skc::sans (8.5f));
            g.setColour (skc::dim);
            g.drawText ("the mark stands at -1 dB", juce::Rectangle<float> (in.getX(), in.getY() + 2 * h, in.getWidth(), h), juce::Justification::centredRight, false);
        }
    }

    // The gear's pop-up: the commands.
    class SettingsPanel : public juce::Component, private juce::Timer
    {
    public:
        SettingsPanel (CovenMap& m, bool master) : map (m)
        {
            reset.setTooltip ("Count from now: the analysis, the picture and the verdict start again.");
            reset.onClick = [this] { map.resetAnalysis(); };
            relearn.setTooltip ("Learn the time alignment afresh, for when you moved a layer's audio in the project.");
            relearn.onClick = [this] { map.relearnAlign(); };
            clear.setTooltip ("Forget the captured bounce.");
            clear.onClick = [this] { map.clearCapture(); };
            clear.setEnabled (map.hasView());
            int y = 30;
            if (! master)   // a layer's own bounce lives here: the plate shows what its Master does
            {
                cap.setTooltip ("Arm the capture: the next sound that leaves this layer is recorded, until 1.5 s of quiet or 8 s.");
                cap.onClick = [this] { map.capture(); };
                map.setUpChip (chip);
                cap.setBounds (14, y, 252, 26);
                chip.setBounds (14, y + 30, 252, 26);
                addAndMakeVisible (cap);
                addAndMakeVisible (chip);
                y += 66;
                timerCallback();
                startTimerHz (10);
            }
            for (auto* b : { &reset, &relearn, &clear })
            {
                b->setBounds (14, y, 252, 26);
                addAndMakeVisible (*b);
                y += 32;
            }
            setSize (280, y + 6);
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            g.setColour (skc::brass);
            g.setFont (captionFont());
            g.drawText ("MORE", 14, 8, 252, 16, juce::Justification::centredLeft, false);
        }

    private:
        void timerCallback() override { map.dressCapture (cap, chip); chip.repaint(); }

        CovenMap& map;
        sk::ui::TextButton cap { "CAPTURE" };
        sk::render::DragChip chip;
        sk::ui::TextButton reset { "RESET ANALYSIS" }, relearn { "RELEARN ALIGNMENT" }, clear { "CLEAR CAPTURE" };
    };
}

//==============================================================================
CovenListenKey::CovenListenKey (CovenProcessor& p) : sk::ui::TextButton ("HOLD TO HEAR IT WITHOUT COVEN"), typed (p)
{
    setTooltip ("Hold it down: every layer of the group plays as it came in, all at once, and the Master keeps it as loud as the stack is now, so you compare the sound and not the level. Let go and Coven is back. An export never hears it.");
}

void CovenListenKey::hold (bool on)
{
    if (on == held) return;
    held = on;
    typed.sendCommand (on ? Dsp::cmdListenOn : Dsp::cmdListenOff);
    setButtonText (on ? "WITHOUT COVEN NOW" : "HOLD TO HEAR IT WITHOUT COVEN");
}

void CovenListenKey::mouseDown (const juce::MouseEvent& e) { sk::ui::TextButton::mouseDown (e); if (! e.mods.isPopupMenu()) hold (true); }
void CovenListenKey::mouseUp (const juce::MouseEvent& e) { sk::ui::TextButton::mouseUp (e); hold (false); }

void CovenMatchFigure::paint (juce::Graphics& g)
{
    const bool have = map.hasView() && map.currentView().master;
    const auto& v = map.currentView();
    juce::String big = "-", small = "waiting for audio";
    bool lit = false;
    if (have)
    {
        const float x = v.matchDb - v.heldBackDb;
        const bool figure = v.matchState != mtOff && v.matchState != mtOther && (v.matchState == mtHolding || std::abs (v.matchDb) >= 0.05f);
        if (figure) big = (x >= 0.05f ? "+" : "") + juce::String (x, 1).replace ("-0.0", "0.0") + " dB";
        lit = v.matchState == mtHolding;
        switch (v.matchState)
        {
            case mtOff:       big = "off"; small = "the stack leaves as loud as it arrives"; break;
            case mtOther:     small = "another Master already holds the level"; break;
            case mtNoLayers:  small = v.transport == tSidechain ? "the host keeps the plugins apart: glue only" : "no layers in group " + juce::String (juce::roundToInt (proc.getParam (pGroup))); break;
            case mtLost:      small = figure ? "keeps this: it cannot find the layers in the mix" : "it cannot find the layers in the mix"; break;
            case mtChanged:   small = "a fader or a layer changed: learning it"; break;
            case mtListening: small = figure ? "from memory, listening" : "listening: it needs a whole hit"; break;
            default:          small = v.heldBackDb >= 0.1f ? "held back " + juce::String (v.heldBackDb, 1) + " dB so the peaks stay down" : juce::String ("one steady gain, as loud as your layers"); break;
        }
    }
    g.setColour (lit ? skc::brass : skc::dim);
    g.setFont (grimoire::on() ? grimoire::display (24.0f) : skc::title (19.0f));
    g.drawText (big, getLocalBounds().removeFromTop (26), juce::Justification::centred, false);
    g.setColour (skc::dim);
    g.setFont (grimoire::on() ? grimoire::italic (12.5f) : skc::sans (10.0f));
    g.drawFittedText (small, getLocalBounds().withTrimmedTop (26), juce::Justification::centred, 1, 0.8f);
}

//==============================================================================
CovenEditor::CovenEditor (CovenProcessor& p)
    : Editor (p, { "Co", "ven", "one sound, kept apart and in step",
                   "COVEN", "SFX LAYERS", { "LAYER", "MASTER" }, sk::ui::Emblem::circles, 3, "BOOK IV", 4, 6 }),
      map (p)
{
    setMap (map);
    hideTabStrip();   // the Role turns the page: a layer's six cards, or the Master's three (tick)
    setExtraButton ("FIX ALL", "Press every FIX of every Coven layer in this project at once (the layers that are not the Master, and not alone). Each fix is bounded, so pressing it twice changes nothing more.",
                    [] { CovenEditor::fixAllInstances(); });

    // ---- the plate: the role list, the group, the link and what the sidechain holds, the gear (the rest is the map's own painting)
    plate (std::make_unique<CovenRoleGrid> (proc), { 14, 24, 182, 80 });
    plate (std::make_unique<sk::ui::Row> (proc, pGroup, juce::String()), { 14, 107, 182, 22 });
    plate (std::make_unique<sk::ui::ChoiceGrid> (proc, pLink, 3), { 14, 143, 182, 22 });
    scHolds = plate (std::make_unique<sk::ui::ChoiceGrid> (proc, pScHolds, 2), { 14, 180, 182, 22 });
    {
        auto gb = std::make_unique<CovenGear>();
        gb->onClick = [this] { openSettings(); };
        gear = plate (std::move (gb), { 830, 5, 22, 22 });
    }

    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box)
                                                                               { drawArt (which, g, box, proc, map.hasView() ? &map.currentView() : nullptr); });
    };

    // ---- the row of six cards
    wideCard (0, "I THE CARVE", "gives way where it is loud", art (0));
    dial (0, pDepth, "Depth", 46);
    row (0, pMaxCut);
    choices (0, pSpeed, 3);

    wideCard (0, "II THE LOW END", "who owns the lows", art (1));
    choices (0, pLowEnd, 3);
    lowCutDial = dial (0, pLowCut, "Low cut", 46);
    note (0, "Auto goes just above the others' lows. Sub and Body keep theirs.", 4);

    wideCard (0, "III THE TIME", "lines the hits up", art (2));
    choices (0, pAlign, 3);
    shiftDial = dial (0, pAlignShift, "Manual shift", 46);
    rangeRow = row (0, pAlignRange, "Range");

    wideCard (0, "IV THE PHASE", "lows that fight", art (3));
    choices (0, pPolarity, 3);
    note (0, "Auto flips a layer whose lows cancel the others'. Sub and Body are never flipped by Auto. Invert always flips.", 8);

    wideCard (0, "V THE SHAPE", "the role's sound, the balance", art (4));
    shapeDial = dial (0, pRoleShape, "Role shape", 46);
    dial (0, pWeight, "Weight", 46);

    wideCard (0, "VI THE OUT", "what it lost, what came back", art (5));
    dial (0, pOutput, "Output", 46);
    row (0, pMakeup, "Make-up");
    toggle (0, pKeepLoud, "Keep loud");

    // ---- the Master's three cards
    setPosterArtHeight (70, 1);
    auto masterArt = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box)
                                                                               { drawMasterArt (which, g, box, proc, map.hasView() ? &map.currentView() : nullptr); });
    };
    wideCard (1, "I THE MATCH", "as loud as your layers were", masterArt (0), 2);
    skipRoom (1, 28);
    custom (1, std::make_unique<CovenMatchFigure> (map, proc), 42);
    toggle (1, pMatch, "Match");
    if (auto* again = button (1, "LEARN AGAIN", [this] { map.resetAnalysis(); }))
        again->setTooltip ("Forget the gain and measure it afresh from the next hits. The picture and the verdict start again too.");
    custom (1, std::make_unique<CovenListenKey> (p), 26);

    wideCard (1, "II THE GLUE", "binds them into one hit", masterArt (1), 2);
    skipRoom (1, 28);
    dial (1, pGlue, "Glue", 46);
    throughRow = row (1, pThrough, "Let through");
    note (1, "Lows under 90 Hz never trigger it.", 1);

    wideCard (1, "III THE OUT", "how the stack leaves", masterArt (2), 2);
    skipRoom (1, 28);
    dial (1, pOutput, "Output", 46);
    note (1, "The match keeps peaks under -1 dB. Where your layers already pass that, it adds 2 dB at most. Your Output comes after it.", 3);

    enableLightMode();   // the light mode key (SkLight.h)
    finish();
}

void CovenEditor::tick()
{
    const int want = juce::roundToInt (proc.getParam (pRole)) == rMaster ? 1 : 0;
    if (want != page)
    {
        page = want;
        popup.close();
        selectTab (page);
        if (scHolds != nullptr) scHolds->setVisible (page == 0);
    }
    auto dim = [] (juce::Component* c, bool on) { if (c != nullptr) c->setAlpha (on ? 1.0f : 0.42f); };
    dim (lowCutDial, juce::roundToInt (proc.getParam (pLowEnd)) == mManual);
    dim (shiftDial, juce::roundToInt (proc.getParam (pAlign)) == mManual);
    dim (rangeRow, juce::roundToInt (proc.getParam (pAlign)) == mAuto);
    dim (throughRow, proc.getParam (pGlue) > 0.0f);
    dim (shapeDial, roleHasShape (juce::roundToInt (proc.getParam (pRole))));
}

void CovenEditor::openSettings()
{
    if (gear != nullptr)
        popup.open (std::make_unique<SettingsPanel> (map, juce::roundToInt (proc.getParam (pRole)) == rMaster), getLocalArea (gear, gear->getLocalBounds()), this);
}

void CovenEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const double sr = proc.getSampleRate();
    const double ms = sr > 0.0 ? 1000.0 * proc.getLatencySamples() / sr : 0.0;
    labels.add ("LATENCY");   values.add (juce::String (ms, 1) + " ms");
    const auto& v = map.currentView();
    const int tr = v.master && v.seen > 0 && v.transport == tNone ? (int) tSame : v.transport;
    labels.add ("LAYERS");    values.add (map.hasView() && tr != tNone ? juce::String (v.seen) : juce::String ("-"));
    labels.add ("LINK");      values.add (map.hasView() ? juce::String (kTransportNames[juce::jlimit (0, 2, tr)]) : juce::String ("-"));
    rightLabel = "ROLE";
    rightValue = fmt (pRole) + ", group " + fmt (pGroup);
}

// FIX ALL: every Coven instance in this process gets the fixes its own verdict would offer
void CovenEditor::fixAllInstances()
{
    using namespace cov;
    for (auto* base : sk::SkProcessorBase::liveSnapshot())
    {
        auto* cp = dynamic_cast<CovenProcessor*> (base);
        if (cp == nullptr) continue;
        View v;
        if (! cp->copyView (v) || v.master || v.transport == tNone || v.activeSeconds < VerdictRules::readySeconds) continue;
        float p[kNumParams];
        for (int i = 0; i < kNumParams; ++i) p[i] = cp->getParam (i);
        const uint8_t bits = stillBits (v);
        static const int order[kNumKinds] = { kPhase, kTiming, kLowEnd, kMud };
        for (int k : order)
        {
            if (! (bits & (1u << k))) continue;
            FixTarget f[3]; char label[32] = {};
            const int n = makeFix (k, v, p, f, label, sizeof (label));
            for (int i = 0; i < n; ++i) { cp->setParamFromUi (f[i].param, f[i].value); p[f[i].param] = f[i].value; }
        }
    }
}
