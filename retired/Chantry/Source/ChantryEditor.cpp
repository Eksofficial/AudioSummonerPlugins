#include "ChantryEditor.h"
#include "ChantryAssets.h"
#include <algorithm>
#include <cmath>

using namespace chn;
using namespace sk::con;

namespace
{
    const juce::Colour kNote[12] =
    {
        juce::Colour (0xffe8e2ff), juce::Colour (0xff9a8cff), juce::Colour (0xff6f9bff), juce::Colour (0xff4fd8ff), juce::Colour (0xff6fe8c8), juce::Colour (0xff9be88a),
        juce::Colour (0xffe8e070), juce::Colour (0xffffb44f), juce::Colour (0xffff8f6a), juce::Colour (0xffff6fb5), juce::Colour (0xffd078ff), juce::Colour (0xffb8c4ff)
    };
    const double kStops[5] = { 0.0, 25.0, 50.0, 75.0, 100.0 };
}

juce::AudioProcessorEditor* ChantryTraits::createEditor (sk::SkProcessorBase& p)
{
    sk::con::crt = true;                                                            // heavy scanlines and animated CRT artifacts on the screens in the dark look
    setColours (juce::Colour (0xffe0b8ff), juce::Colour (0xffc07bff), juce::Colour (0xff1a1420), juce::Colour (0xffefe4f5), juce::Colour (0xff9a86a8));
    skc::grimoireAccent() = { juce::Colour (0xffe0b8ff), juce::Colour (0xfff4e6ff), juce::Colour (0xffd8d2c4), juce::Colour (0xffc890ff) };
    auto content = std::make_unique<ChantryConsole> (static_cast<ChantryProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), ChantryConsole::kW, ChantryConsole::kH, 0.7f);
}

//==============================================================================
// the mouse over the Density strip: click or drag to set it
class ChantryConsole::Hit : public juce::Component
{
public:
    Hit (ChantryConsole& o, sk::SkProcessorBase& p) : owner (o), proc (p) { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); }
    void mouseDown (const juce::MouseEvent& e) override { prm = proc.state->getParameter (proc.info (pDensity).id); if (prm != nullptr) { prm->beginChangeGesture(); set (e); } }
    void mouseDrag (const juce::MouseEvent& e) override { if (prm != nullptr) set (e); }
    void mouseUp (const juce::MouseEvent&) override { if (prm != nullptr) prm->endChangeGesture(); prm = nullptr; }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (auto* q = proc.state->getParameter (proc.info (pDensity).id)) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (proc.info (pDensity).def)); q->endChangeGesture(); }
    }
private:
    void set (const juce::MouseEvent& e)
    {
        const float u = juce::jlimit (0.0f, 1.0f, (e.position.x - 8.0f) / std::max (1.0f, (float) getWidth() - 16.0f));
        prm->setValueNotifyingHost (prm->convertTo0to1 (u * 100.0f));
    }
    ChantryConsole& owner;
    sk::SkProcessorBase& proc;
    juce::RangedAudioParameter* prm = nullptr;
};

// the mouse over the lines' bars: drag a bar up or down for its own level, sideways for its own pan; double-click resets both
class ChantryConsole::LineHit : public juce::Component
{
public:
    LineHit (ChantryConsole& o, sk::SkProcessorBase& p) : owner (o), proc (p) { setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        k = juce::jlimit (0, kLines - 1, (int) (e.position.x / ((float) getWidth() / (float) kLines)));
        const float lines = owner.haveView ? owner.view.lines : 3.0f;
        if ((float) k >= std::ceil (lines - 1.0e-4f)) { k = -1; return; }
        axis = 0; lvl0 = proc.getParam (pLvl0 + k); pan0 = proc.getParam (pPan0 + k);
        pl = proc.state->getParameter (proc.info (pLvl0 + k).id); pp = proc.state->getParameter (proc.info (pPan0 + k).id);
        if (pl) pl->beginChangeGesture(); if (pp) pp->beginChangeGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (k < 0) return;
        const float dx = (float) e.getDistanceFromDragStartX(), dy = (float) e.getDistanceFromDragStartY();
        if (axis == 0 && std::max (std::abs (dx), std::abs (dy)) > 4.0f) axis = std::abs (dy) > std::abs (dx) ? 1 : 2;
        if (axis == 1 && pl) pl->setValueNotifyingHost (pl->convertTo0to1 (juce::jlimit (-24.0f, 6.0f, std::round ((lvl0 - dy * 0.25f) * 10.0f) / 10.0f)));
        if (axis == 2 && pp) pp->setValueNotifyingHost (pp->convertTo0to1 (juce::jlimit (-100.0f, 100.0f, std::round (pan0 + dx * 0.8f))));
    }
    void mouseUp (const juce::MouseEvent&) override { if (pl) pl->endChangeGesture(); if (pp) pp->endChangeGesture(); pl = pp = nullptr; k = -1; }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int n = juce::jlimit (0, kLines - 1, (int) (e.position.x / ((float) getWidth() / (float) kLines)));
        for (int p : { pLvl0 + n, pPan0 + n })
            if (auto* q = proc.state->getParameter (proc.info (p).id)) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (proc.info (p).def)); q->endChangeGesture(); }
    }
private:
    ChantryConsole& owner; sk::SkProcessorBase& proc;
    juce::RangedAudioParameter *pl = nullptr, *pp = nullptr; int k = -1, axis = 0; float lvl0 = 0, pan0 = 0;
};

int ChantryConsole::region() const
{
    const float d = haveView ? view.density : typed.getParam (pDensity);
    return juce::jlimit (0, 4, juce::roundToInt (d / 25.0f));
}

//==============================================================================
void ChantryConsole::drawMain (juce::Graphics& g, juce::Rectangle<float> r, bool compact)
{
    const float dens = haveView ? view.density : typed.getParam (pDensity);
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> DENSITY . " + juce::String (kRegionNames[region()]).toUpperCase(), r.withHeight (26.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const auto lit = dark ? sk::slate::emberHi : kLit;
    // the axis: five stops, a filled run up to the bead
    const auto st = compact ? stripC (r) : stripOf (r); const float y = st.getCentreY();
    g.setColour (kTextDim.withAlpha (0.4f)); g.fillRoundedRectangle (st.getX(), y - 2.0f, st.getWidth(), 4.0f, 2.0f);
    const float bx = st.getX() + st.getWidth() * dens / 100.0f;
    g.setColour (lit.withAlpha (0.85f)); g.fillRoundedRectangle (st.getX(), y - 2.0f, bx - st.getX(), 4.0f, 2.0f);
    g.setFont (mono (9.0f));
    for (int i = 0; i < 5; ++i)
    {
        const float x = st.getX() + st.getWidth() * (float) kStops[i] / 100.0f;
        const bool near = std::abs (dens - (float) kStops[i]) < 12.5f;
        g.setColour ((near ? kText : kTextDim).withAlpha (0.9f)); g.fillRect (x - 1.0f, y - 7.0f, 2.0f, 14.0f);
        const auto t = juce::String (kRegionNames[i]).toUpperCase();
        g.drawText (t, juce::Rectangle<float> (i == 0 ? x - 6.0f : (i == 4 ? x - 74.0f : x - 40.0f), y + 9.0f, 80.0f, 12.0f), i == 0 ? juce::Justification::centredLeft : (i == 4 ? juce::Justification::centredRight : juce::Justification::centred), false);
    }
    sk::slate::halo (g, { bx, y }, 15.0f, lit, 0.55f);
    g.setColour (juce::Colour (0xff0a0d0c)); g.fillEllipse (bx - 7.0f, y - 7.0f, 14.0f, 14.0f);
    g.setColour (lit); g.fillEllipse (bx - 5.0f, y - 5.0f, 10.0f, 10.0f);

    // the lines: a thin bar for each, as long as its delay (1.5 ms to 220 ms, logarithmic), like an analyser: grey-blue, lit at the top by its level, a cap in
    // the colour of its note when it is tuned; gridlines at 3, 10, 30 and 100 ms, and an orange line at the longest line that is sounding
    const auto area = compact ? barsC (r) : barsOf (r);
    const float labX = compact ? area.getX() - 40.0f : r.getX() + 4.0f;
    const float cw = area.getWidth() / (float) kLines;
    auto Y = [&] (float ms) { return area.getBottom() - area.getHeight() * juce::jlimit (0.0f, 1.0f, std::log (std::max (1.5f, ms) / 1.5f) / std::log (220.0f / 1.5f)); };
    g.setFont (mono (8.5f, false));
    for (float ms : { 3.0f, 10.0f, 30.0f, 100.0f })
    {
        g.setColour (kTextDim.withAlpha (0.22f)); g.fillRect (area.getX() - 6.0f, Y (ms), area.getWidth() + 12.0f, 1.0f);
        g.setColour (kTextDim.withAlpha (0.85f)); g.drawText (juce::String ((int) ms), juce::Rectangle<float> (labX, Y (ms) - 6.0f, 30.0f, 12.0f), juce::Justification::centredRight, false);
    }
    // behind the lines: the live spectrum of the wet sound, as Matterize draws it (25 Hz to 20 kHz across the screen, a bright line over a gradient)
    {
        auto fx = [&] (double f) { return area.getX() + area.getWidth() * (float) (std::log (f / sk::SpecAnalyser::kFLo) / std::log (sk::SpecAnalyser::kFHi / sk::SpecAnalyser::kFLo)); };
        for (double f : { 30.0, 50.0, 100.0, 200.0, 300.0, 500.0, 1000.0, 2000.0, 3000.0, 5000.0, 10000.0 })
        {
            g.setColour (juce::Colours::white.withAlpha ((f == 100.0 || f == 1000.0 || f == 10000.0) ? 0.09f : 0.04f));
            g.drawLine (fx (f), area.getY(), fx (f), area.getBottom(), 1.0f);
        }
        g.setFont (mono (9.0f)); g.setColour (kTextDim.withAlpha (0.8f));
        for (auto m : { std::pair<double, const char*> { 100.0, "100" }, { 1000.0, "1k" }, { 10000.0, "10k" } })
            g.drawText (m.second, juce::Rectangle<float> (fx (m.first) - 20.0f, area.getBottom() + 3.0f, 40.0f, 12.0f), juce::Justification::centred, false);
        if (haveView)
        {
            auto colY = [&] (float db) { return area.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 100.0f) / 92.0f) * area.getHeight(); };
            juce::Path line;
            for (int c = 0; c < sk::SpecAnalyser::kCols; ++c)
            {
                const float x = fx (sk::SpecAnalyser::colHz (c)), y = colY (view.spec[(size_t) c]);
                if (c == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
            }
            const float x0 = fx (sk::SpecAnalyser::colHz (0)), x1 = fx (sk::SpecAnalyser::colHz (sk::SpecAnalyser::kCols - 1));
            juce::Path fill (line); fill.lineTo (x1, area.getBottom()); fill.lineTo (x0, area.getBottom()); fill.closeSubPath();
            const auto orange = juce::Colour (0xff9fe0b4), amber = juce::Colour (0xffffc46b);          // Temper's spectrum: amber low, mint on top
            g.setGradientFill (juce::ColourGradient (orange.withAlpha (0.40f), 0.0f, area.getY(), amber.withAlpha (0.10f), 0.0f, area.getBottom(), false));
            g.fillPath (fill);
            g.setColour (orange); g.strokePath (line, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved));
        }
    }
    float longest = 0.0f;
    for (int k = 0; k < kLines; ++k)
    {
        const float a = haveView ? juce::jlimit (0.0f, 1.0f, view.lines - (float) k) : (k < 3 ? 1.0f : 0.0f);
        const float ms = haveView ? view.lengthMs[(size_t) k] : 20.0f;
        if (a > 0.5f) longest = std::max (longest, ms);
        const float top = Y (ms);
        const int pc = haveView ? juce::roundToInt (view.note[(size_t) k]) : 12;
        const float lv = haveView ? juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (std::max (view.level[(size_t) k], 1.0e-4f)) + 54.0f) / 54.0f) : 0.0f;
        const float bw = std::max (3.0f, cw * 0.22f);
        const juce::Rectangle<float> bar (area.getX() + cw * ((float) k + 0.5f) - bw * 0.5f, top, bw, area.getBottom() - top);
        const float trimDb = typed.getParam (pLvl0 + k), panV = typed.getParam (pPan0 + k) * 0.01f;
        if (a > 0.5f && std::abs (trimDb) > 0.05f) { g.setColour (kText.withAlpha (0.9f)); g.setFont (mono (8.0f)); g.drawText (juce::String (juce::roundToInt (trimDb)), juce::Rectangle<float> (bar.getCentreX() - 14.0f, top - 12.0f, 28.0f, 10.0f), juce::Justification::centred, false); }
        if (a > 0.5f && std::abs (panV) > 0.01f) { g.setColour (kText.withAlpha (0.9f)); g.fillRect (bar.getCentreX() - (panV < 0 ? cw * 0.45f * -panV : 0.0f), area.getBottom() - 7.0f, cw * 0.45f * std::abs (panV) + 1.5f, 2.0f); }
        g.setColour (juce::Colour (0xff7c869b).withAlpha ((0.18f + 0.45f * lv) * a)); g.fillRect (bar);
        g.setColour (juce::Colour (0xffc4cbda).withAlpha ((0.25f + 0.65f * lv) * a)); g.fillRect (bar.withHeight (2.0f));
        if (pc < 12) { g.setColour (kNote[pc].withAlpha (0.95f * a)); g.fillRect (bar.withHeight (5.0f)); }
    }
    if (longest > 0.0f)
    {
        g.setColour (juce::Colour (0xffff8a2a)); g.fillRect (area.getX() - 6.0f, Y (longest), area.getWidth() + 12.0f, 1.5f);
        g.setFont (mono (8.5f)); g.drawText (juce::String (juce::roundToInt (longest)) + " MS", juce::Rectangle<float> (area.getRight() - 60.0f, Y (longest) - 13.0f, 66.0f, 11.0f), juce::Justification::centredRight, false);
    }
    // what rules at this end of the axis
    if (compact) { if (dark) sk::slate::cracks (g, r); return; }
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    const int rg = region();
    const juce::String info = rg == 4 ? "ROOM  DECAY " + juce::String (typed.getParam (pDecay), 1) + " S"
                            : rg == 3 ? "CHOIR  " + juce::String (typed.getParam (pFeedback) > 0.0f ? "FEEDBACK " : "FEEDBACK ") + juce::String (juce::roundToInt (typed.getParam (pFeedback))) + " %"
                            : "FEEDBACK " + juce::String (juce::roundToInt (typed.getParam (pFeedback))) + " %";
    g.drawText (info + "     LINES " + juce::String (haveView ? view.lines : 3.0f, 1), r.withTrimmedTop (r.getHeight() - 22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    g.drawText ("DRAG A BAR: UP/DOWN = LEVEL, SIDEWAYS = PAN   LINE: THE WET SOUND", r.withTrimmedTop (r.getHeight() - 22.0f).reduced (12.0f, 0.0f), juce::Justification::centredRight, false);
    if (dark) sk::slate::cracks (g, r);
}

void ChantryConsole::drawStatus (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setFont (mono (12.0f)); g.setColour (kText);
    g.drawText ("CHANTRY / " + juce::String (kRegionNames[region()]).toUpperCase(), r.withTrimmedLeft (14.0f).withHeight (26.0f).translated (0.0f, 6.0f), juce::Justification::centredLeft, false);
    g.setFont (mono (10.5f, false));
    const int sc = juce::jlimit (0, 9, juce::roundToInt (typed.getParam (pScale))), rt = juce::jlimit (0, 11, juce::roundToInt (typed.getParam (pRoot)));
    const juce::StringArray lines
    {
        ">> LINES  " + juce::String (haveView ? view.lines : 3.0f, 1) + (typed.getParam (pSync) > 0.5f ? "   LONGEST " + juce::String (kNoteNames[juce::jlimit (0, 9, juce::roundToInt (typed.getParam (pSizeNote)))]) : "   SIZE " + juce::String (juce::roundToInt (typed.getParam (pSize))) + " %"),
        ">> TUNE   " + (typed.getParam (pTune) < 1.0f ? juce::String ("FREE") : juce::String (kRootNames[rt]) + " " + juce::String (kScaleNames[sc]).toUpperCase() + " " + juce::String (juce::roundToInt (typed.getParam (pTune))) + " %"),
        juce::String (typed.getParam (pFreeze) > 0.5f ? ">> FROZEN" : ">> DECAY  " + juce::String (typed.getParam (pDecay), 1) + " S")
    };
    for (int i = 0; i < lines.size(); ++i)
        g.drawText (lines[i], r.withTrimmedLeft (14.0f).withTrimmedTop (36.0f + 16.0f * (float) i).withHeight (16.0f), juce::Justification::centredLeft, false);
    const float cx = promptLine (g, r.withTrimmedLeft (14.0f).withTrimmedTop (36.0f + 16.0f * 3.0f).withHeight (16.0f), mono (10.5f, false));
    if (blink < 18) { g.setColour (kTextDim); g.fillRect (cx, r.getY() + 36.0f + 16.0f * 3.0f + 3.0f, 7.0f, 11.0f); }
}

void ChantryConsole::drawHex (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int rg = region();
    const auto c = juce::Point<float> (r.getCentreX(), r.getCentreY() + 4.0f);
    const float R = 36.0f;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> REGION", r.withTrimmedLeft (10.0f).withHeight (20.0f), juce::Justification::centredLeft, false);
    juce::Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const float a = juce::degreesToRadians (30.0f + 60.0f * (float) i);
        const juce::Point<float> p (c.x + std::cos (a) * R * 0.92f, c.y + std::sin (a) * R);
        if (i == 0) hex.startNewSubPath (p); else hex.lineTo (p);
    }
    hex.closeSubPath();
    g.setColour (kText); g.strokePath (hex, juce::PathStrokeType (2.2f, juce::PathStrokeType::mitered));
    g.setFont (mono (22.0f)); g.drawText (juce::String (rg + 1).paddedLeft ('0', 2), juce::Rectangle<float> (c.x - 30.0f, c.y - 15.0f, 60.0f, 30.0f), juce::Justification::centred, false);
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (juce::String (kRegionNames[rg]).toUpperCase(), r.withTrimmedTop (r.getHeight() - 18.0f), juce::Justification::centred, false);
    if (hexScreen != nullptr) eyeIn (g, *hexScreen, { r.getRight() - 20.0f, r.getY() + 15.0f }, 24.0f);
}

void ChantryConsole::drawNotes (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int sc = juce::jlimit (0, 9, juce::roundToInt (typed.getParam (pScale))), rt = juce::jlimit (0, 11, juce::roundToInt (typed.getParam (pRoot)));
    const float tune = typed.getParam (pTune) * 0.01f;
    bool inS[12] = {}, used[12] = {};
    for (int k = 0; k < 16; ++k) { int pc = 0; Dsp::pitchHz (k, 0, sc, &pc); inS[pc % 12] = true; }
    if (haveView) for (int k = 0; k < kLines; ++k) if (view.lines - (float) k > 0.5f) { const int pc = juce::roundToInt (view.note[(size_t) k]); if (pc < 12) used[pc] = true; }
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    g.drawText (">> NOTES", r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const float cw = (r.getWidth() - 20.0f) / 12.0f;
    for (int i = 0; i < 12; ++i)
    {
        const int pc = (rt + i) % 12;                                        // in the key: the root first
        const juce::Rectangle<float> cell (r.getX() + 10.0f + cw * (float) i + 1.0f, r.getY() + 28.0f, cw - 2.0f, r.getHeight() - 40.0f);
        const bool on = inS[i], black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        g.setColour (juce::Colour (0xff0a0d0c)); g.fillRoundedRectangle (cell, 2.0f);
        const auto c = kNote[pc];
        g.setColour (c.withAlpha (on ? (0.25f + 0.55f * tune) : 0.06f)); g.fillRoundedRectangle (cell.reduced (1.0f), 2.0f);
        if (used[pc]) { sk::slate::halo (g, cell.getCentre().translated (0.0f, -cell.getHeight() * 0.25f), 12.0f, c, 0.8f); g.setColour (c); g.fillEllipse (cell.getCentreX() - 3.0f, cell.getY() + 4.0f, 6.0f, 6.0f); }
        g.setColour ((i == 0 ? kText : kTextDim).withAlpha (on ? 1.0f : 0.5f)); g.setFont (mono (8.5f, i == 0));
        g.drawText (kRootNames[pc], cell.withTrimmedTop (cell.getHeight() - 14.0f), juce::Justification::centred, false);
        (void) black;
    }
}

//==============================================================================
// page 2
static juce::Point<float> at (juce::Point<float> c, float R, float angDeg) { const float a = juce::degreesToRadians (angDeg); return { c.x + std::sin (a) * R, c.y - std::cos (a) * R }; }

void ChantryConsole::drawJourney (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    const int mode = juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pJMode)));
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> JOURNEY . " + juce::String (kJourneyNames[mode]).toUpperCase(), r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const auto a = r.reduced (12.0f, 24.0f).withTrimmedBottom (4.0f);
    for (int i = 0; i < 5; ++i)
    {
        const float y = a.getBottom() - a.getHeight() * (float) (i + 0.5f) / 5.0f;
        g.setColour (kTextDim.withAlpha (0.18f)); g.fillRect (a.getX(), y, a.getWidth(), 1.0f);
        g.setColour (kTextDim.withAlpha (0.7f)); g.setFont (mono (7.5f)); g.drawText (juce::String (kRegionNames[i]).toUpperCase(), juce::Rectangle<float> (a.getX() + 2.0f, y - 10.0f, 60.0f, 9.0f), juce::Justification::centredLeft, false);
    }
    const float from = typed.getParam (pJFrom), to = typed.getParam (pJTo), cv = typed.getParam (pJCurve) * 0.01f;
    auto Y = [&] (float d) { return a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, d / 100.0f); };
    juce::Path p;
    for (int i = 0; i <= 60; ++i) { const float u = (float) i / 60.0f, e = std::pow (u, std::exp ((0.5f - cv) * 2.0f)), x = a.getX() + a.getWidth() * u, y = Y (from + (to - from) * e); if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); }
    g.setColour (mode == 0 ? kTextDim : lit); g.strokePath (p, juce::PathStrokeType (1.8f));
    const float u = haveView && view.journeyOn ? view.journey : 0.0f;
    const float dn = haveView ? view.density : typed.getParam (pDensity);
    const float xx = a.getX() + a.getWidth() * u;
    g.setColour (kText.withAlpha (0.5f)); g.fillRect (xx - 0.5f, a.getY(), 1.0f, a.getHeight());
    sk::slate::halo (g, { mode == 0 ? a.getX() + 6.0f : xx, Y (dn) }, 12.0f, lit, 0.5f); g.setColour (lit); g.fillEllipse ((mode == 0 ? a.getX() + 6.0f : xx) - 4.0f, Y (dn) - 4.0f, 8.0f, 8.0f);
}

void ChantryConsole::drawRoom (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    const int slots = haveView ? view.slots : 2;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> " + juce::String (slots >= 8 ? "7.1" : (slots >= 6 ? "5.1" : (slots == 1 ? "MONO" : "STEREO"))) + " ROOM . " + juce::String (kPlaceNames[juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pPlace)))]).toUpperCase(), r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const auto c = juce::Point<float> (r.getCentreX(), r.getCentreY() + 8.0f); const float R = std::min (r.getWidth() * 0.5f - 26.0f, r.getHeight() * 0.5f - 22.0f);
    g.setColour (kTextDim.withAlpha (0.25f));
    for (float f : { 0.4f, 0.7f, 1.0f }) g.drawEllipse (c.x - R * f, c.y - R * f, R * 2 * f, R * 2 * f, 1.0f);
    g.drawLine (c.x, c.y - R - 8, c.x, c.y + R + 8, 1.0f); g.drawLine (c.x - R - 8, c.y, c.x + R + 8, c.y, 1.0f);
    struct Sp { float a; const char* n; };
    std::vector<Sp> sp;
    if (slots >= 8) sp = { { -150, "Lsr" }, { -90, "Ls" }, { -30, "L" }, { 0, "C" }, { 30, "R" }, { 90, "Rs" }, { 150, "Rsr" } };
    else if (slots >= 6) sp = { { -110, "Ls" }, { -30, "L" }, { 0, "C" }, { 30, "R" }, { 110, "Rs" } };
    else sp = { { -30, "L" }, { 30, "R" } };
    for (const auto& s : sp)
    {
        const auto p = at (c, R, s.a);
        g.setColour (juce::Colour (0xff14161a)); g.fillRoundedRectangle (p.x - 11.0f, p.y - 8.0f, 22.0f, 16.0f, 3.0f);
        g.setColour (lit.withAlpha (0.6f)); g.drawRoundedRectangle (p.x - 11.0f, p.y - 8.0f, 22.0f, 16.0f, 3.0f, 1.2f);
        g.setFont (mono (8.5f)); g.setColour (kText); g.drawText (s.n, juce::Rectangle<float> (p.x - 11.0f, p.y - 8.0f, 22.0f, 16.0f), juce::Justification::centred, false);
    }
    const float spread = typed.getParam (pSpread) * 0.01f;
    if (haveView)
        for (int k = 0; k < kLines; ++k)
        {
            const float al = juce::jlimit (0.0f, 1.0f, view.lines - (float) k); if (al < 0.05f) continue;
            const auto p = at (c, R * (0.45f + 0.35f * ((k & 1) ? 1.0f : 0.0f) * spread + 0.15f * spread), view.lineAng[(size_t) k]);
            const float lv = juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (std::max (view.level[(size_t) k], 1.0e-4f)) + 54.0f) / 54.0f);
            g.setColour (juce::Colour (0xffe0b8ff).withAlpha ((0.25f + 0.6f * lv) * al)); g.fillEllipse (p.x - 4.0f, p.y - 4.0f, 8.0f, 8.0f);
        }
    g.setColour (kText); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
}

sk::con::Key* ChantryConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); markChoice (k, param); return k;
}

void ChantryConsole::tick()
{
    if (typed.copyView (view)) haveView = true;
    {
        const bool custom = juce::roundToInt (typed.getParam (pScale)) == 9;
        for (auto& nk : noteKeys) { const bool v = custom && getPage() == nk.second; if (nk.first->isVisible() != v) nk.first->setVisible (v); }
        
        if (noteScreen != nullptr) { const bool v = ! custom && getPage() == 0; if (noteScreen->isVisible() != v) noteScreen->setVisible (v); }
    }
    { float m8[8]; const int mk = typed.copyMeters (m8); float w8[8]; typed.copyWetMeters (w8); meters.update (m8, mk, w8); }
    if (haveView) { for (auto* v : { &trCrowd, &trMenace, &trOut }) if (v->size() >= 240) v->erase (v->begin()); trCrowd.push_back (view.crowdN); trMenace.push_back (view.menace); trOut.push_back (view.crowdOut); }
    if (getPage() == 2) repaint();
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}

//==============================================================================
// page 3 (GAME): the crowd and the menace
namespace
{
    const juce::Colour kFriendly (0xff7fe0c0), kMenace (0xffff6a5a);
}

void ChantryConsole::drawCrowd (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "THE CROWD ROUND YOU");
    const float t = now(), men = haveView ? view.menace : 0.0f;
    const auto col = kFriendly.interpolatedWith (kMenace, men);
    const juce::Point<float> c (r.getCentreX(), r.getCentreY() + 8.0f); const float R = std::min (r.getWidth() * 0.5f - 24.0f, r.getHeight() * 0.5f - 22.0f);
    g.setColour (kTextDim.withAlpha (0.22f));
    for (float f : { 0.4f, 0.7f, 1.0f }) g.drawEllipse (c.x - R * f, c.y - R * f, R * 2 * f, R * 2 * f, 1.0f);
    g.drawLine (c.x, c.y - R - 6, c.x, c.y + R + 6, 1.0f); g.drawLine (c.x - R - 6, c.y, c.x + R + 6, c.y, 1.0f);
    const float cn = haveView ? view.crowdN : 0.0f;
    for (int q = 0; q < 16; ++q)
    {
        const float on = juce::jlimit (0.0f, 1.0f, cn - (float) q), lv = haveView ? view.crowdLvl[(size_t) q] : 0.0f, ang = haveView ? view.crowdAng[(size_t) q] : 0.0f;
        const float rad = R * (0.62f + 0.3f * std::fmod ((float) q * 0.37f, 1.0f));
        const float tr = men * 3.5f;                                                                 // they shake as the menace rises
        const float a = juce::degreesToRadians (ang);
        const juce::Point<float> p (c.x + std::sin (a) * rad + tr * std::sin (t * 23.0f + (float) q * 1.7f), c.y - std::cos (a) * rad + tr * std::cos (t * 19.0f + (float) q * 2.3f));
        if (on < 0.02f) { g.setColour (kTextDim.withAlpha (0.25f)); g.drawEllipse (p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f, 1.0f); continue; }
        g.setColour (col.withAlpha (0.12f * on)); g.drawLine (p.x, p.y, c.x, c.y, 1.0f);
        const float rr = 4.0f + 7.0f * lv, ph = std::fmod (t * (0.5f + 0.5f * men) + (float) q * 0.13f, 1.0f);
        g.setColour (col.withAlpha (0.4f * (1.0f - ph) * on)); g.drawEllipse (p.x - rr - 9.0f * ph, p.y - rr - 9.0f * ph, (rr + 9.0f * ph) * 2.0f, (rr + 9.0f * ph) * 2.0f, 1.0f);
        sk::slate::halo (g, p, rr + 5.0f, col, 0.15f + 0.5f * lv);
        g.setColour (col.withAlpha (0.35f + 0.65f * on)); g.fillEllipse (p.x - rr * 0.6f, p.y - rr * 0.6f, rr * 1.2f, rr * 1.2f);
    }
    g.setColour (kText); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText (juce::String (juce::roundToInt (cn)) + " VOICES", r.withTrimmedTop (r.getHeight() - 14.0f).withTrimmedLeft (10.0f), juce::Justification::centredLeft, false);
    g.setColour (col); g.drawText ("MENACE " + juce::String (juce::roundToInt (men * 100.0f)) + "%", r.withTrimmedTop (r.getHeight() - 14.0f).withTrimmedRight (10.0f), juce::Justification::centredRight, false);
}

void ChantryConsole::drawVoice (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "WHAT ONE VOICE SOUNDS LIKE");
    const auto a = r.reduced (12.0f, 0.0f).withTrimmedTop (30.0f).withTrimmedBottom (18.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    grid (g, a, 6, 4);
    struct Cfg { float hp, lp, drive; };
    static const Cfg cf[4] = { { 900.0f, 7500.0f, 1.0f }, { 150.0f, 5000.0f, 1.0f }, { 90.0f, 2800.0f, 1.5f }, { 1800.0f, 9000.0f, 1.0f } };
    const int ty = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pCrowdType))); const float m = typed.getParam (pMenace) * 0.01f;
    const float hp = cf[ty].hp * (ty == 2 ? 1.0f - 0.3f * m : 1.0f), lp = cf[ty].lp * (ty == 3 ? 1.0f + 0.3f * m : 1.0f - 0.55f * m), drive = cf[ty].drive + 4.0f * m;
    auto fx = [&] (float f) { return a.getX() + a.getWidth() * (std::log (f) - std::log (20.0f)) / (std::log (20000.0f) - std::log (20.0f)); };
    auto yd = [&] (float d) { return a.getBottom() - a.getHeight() * (juce::jlimit (-48.0f, 6.0f, d) + 48.0f) / 54.0f; };
    auto resp = [&] (float f) { const float h = f / hp, l = f / lp; const float mh = h / std::sqrt (1.0f + h * h), ml = 1.0f / (1.0f + l * l); return 20.0f * std::log10 (std::max (1.0e-4f, mh * ml)); };
    const auto col = kFriendly.interpolatedWith (kMenace, m);
    juce::Path p, fill;
    for (int k = 0; k <= 80; ++k) { const float f = 20.0f * std::pow (1000.0f, (float) k / 80.0f), x = fx (f), y = yd (resp (f)); if (k == 0) { p.startNewSubPath (x, y); fill.startNewSubPath (x, a.getBottom()); fill.lineTo (x, y); } else { p.lineTo (x, y); fill.lineTo (x, y); } }
    fill.lineTo (a.getRight(), a.getBottom()); fill.closeSubPath();
    g.setColour (col.withAlpha (0.18f)); g.fillPath (fill); g.setColour (col); g.strokePath (p, juce::PathStrokeType (1.8f));
    // the grit: a squashed sine (the drive), drawn small
    const auto w = juce::Rectangle<float> (a.getRight() - 62.0f, a.getY() + 4.0f, 56.0f, 28.0f);
    juce::Path sp; for (int k = 0; k <= 40; ++k) { const float u = (float) k / 40.0f, y = std::tanh (std::sin (u * 6.2832f * 1.5f) * drive * 0.8f) / std::tanh (drive * 0.8f); const float x = w.getX() + w.getWidth() * u, yy = w.getCentreY() - w.getHeight() * 0.5f * y; if (k == 0) sp.startNewSubPath (x, yy); else sp.lineTo (x, yy); }
    g.setColour (kTextDim.withAlpha (0.4f)); g.drawRect (w, 1.0f); g.setColour (col); g.strokePath (sp, juce::PathStrokeType (1.4f));
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("20", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    g.drawText ("20K", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredRight, false);
    g.drawText ("GRIT x" + juce::String (drive, 1), a.withTrimmedTop (a.getHeight() - 11.0f).withTrimmedLeft (3.0f), juce::Justification::bottomLeft, false);
}

void ChantryConsole::drawTrace (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "THE LAST 8 SECONDS");
    const auto a = r.reduced (14.0f, 30.0f).withTrimmedBottom (16.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    grid (g, a, 8, 4);
    const int n = (int) trCrowd.size(); if (n < 2) return;
    auto xat = [&] (int i) { return a.getRight() - a.getWidth() * (float) (n - 1 - i) / 240.0f; };
    // the crowd's loudness as a filled body, the voices as a stair, the menace as a red line
    juce::Path body; body.startNewSubPath (xat (0), a.getBottom());
    for (int i = 0; i < n; ++i) body.lineTo (xat (i), a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, trOut[(size_t) i]));
    body.lineTo (xat (n - 1), a.getBottom()); body.closeSubPath();
    g.setColour (kFriendly.withAlpha (0.25f)); g.fillPath (body);
    juce::Path st, mn;
    for (int i = 0; i < n; ++i) { const float x = xat (i), ys = a.getBottom() - a.getHeight() * trCrowd[(size_t) i] / 16.0f, ym = a.getBottom() - a.getHeight() * trMenace[(size_t) i]; if (i == 0) { st.startNewSubPath (x, ys); mn.startNewSubPath (x, ym); } else { st.lineTo (x, ys); mn.lineTo (x, ym); } }
    g.setColour (kFriendly); g.strokePath (st, juce::PathStrokeType (1.6f)); g.setColour (kMenace); g.strokePath (mn, juce::PathStrokeType (1.8f));
    g.setFont (mono (8.5f)); g.setColour (kFriendly); g.drawText ("VOICES", a.withHeight (12.0f).translated (4.0f, 2.0f), juce::Justification::topLeft, false);
    g.setColour (kMenace); g.drawText ("MENACE", a.withHeight (12.0f).translated (58.0f, 2.0f), juce::Justification::topLeft, false);
    g.setColour (kTextDim); g.drawText ("-8 S", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredLeft, false); g.drawText ("NOW", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredRight, false);
}

// the loop: what one pass round the loop leaves of each frequency (the loop High-pass and Low-pass), and after four and sixteen passes
void ChantryConsole::drawLoop (juce::Graphics& g, juce::Rectangle<float> r)
{
    sk::game::title (g, r, "THE LOOP . 1, 4 AND 16 PASSES");
    const auto a = r.reduced (12.0f, 0.0f).withTrimmedTop (30.0f).withTrimmedBottom (18.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    g.setColour (kTextDim.withAlpha (0.25f));
    for (float hz : { 100.0f, 1000.0f, 10000.0f }) g.drawVerticalLine ((int) (a.getX() + a.getWidth() * std::log (hz / 20.0f) / std::log (1000.0f)), a.getY(), a.getBottom());
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("100", juce::Rectangle<float> (a.getX() + a.getWidth() * std::log (5.0f) / std::log (1000.0f) - 20.0f, a.getBottom() + 2.0f, 40.0f, 11.0f), juce::Justification::centred, false);
    g.drawText ("1k", juce::Rectangle<float> (a.getX() + a.getWidth() * std::log (50.0f) / std::log (1000.0f) - 20.0f, a.getBottom() + 2.0f, 40.0f, 11.0f), juce::Justification::centred, false);
    g.drawText ("10k", juce::Rectangle<float> (a.getX() + a.getWidth() * std::log (500.0f) / std::log (1000.0f) - 20.0f, a.getBottom() + 2.0f, 40.0f, 11.0f), juce::Justification::centred, false);
    const float hp = typed.getParam (pLoopHp), lp = typed.getParam (pLoopLp);
    auto one = [hp, lp] (float hz) { const float h = hz / std::sqrt (hz * hz + hp * hp), l = lp / std::sqrt (hz * hz + lp * lp); return h * l; };
    const int passes[3] = { 1, 4, 16 }; const float al[3] = { 1.0f, 0.6f, 0.32f };
    for (int k = 0; k < 3; ++k)
        sk::game::curve (g, a, [&] (float x) { const float hz = 20.0f * std::pow (1000.0f, x); const float db = 20.0f * std::log10 (std::max (1.0e-6f, std::pow (one (hz), (float) passes[k]))); return 1.0f + juce::jlimit (-36.0f, 0.0f, db) / 36.0f; },
               kLit.withAlpha (al[k]), k == 0 ? 2.0f : 1.4f);
    g.setColour (kTextDim); g.drawText ("0 dB", a.reduced (4.0f, 2.0f), juce::Justification::topRight, false);
    g.drawText ("-36 dB", a.reduced (4.0f, 2.0f), juce::Justification::bottomRight, false);
}

// the small status under the hex: the lines sounding and (dark) the prompt line with its cursor
void ChantryConsole::drawMini (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setFont (mono (9.0f, false)); g.setColour (kText);
    const auto row = [r] (int i) { return r.withTrimmedLeft (8.0f).withTrimmedTop (4.0f + 15.0f * (float) i).withHeight (15.0f); };
    g.drawText (">> LINES " + juce::String (haveView ? view.lines : 3.0f, 1), row (0), juce::Justification::centredLeft, false);
    const float cx = promptLine (g, row (1), mono (9.0f, false));
    if (blink < 18) { g.setColour (kTextDim); g.fillRect (cx, row (1).getY() + 3.0f, 6.0f, 9.0f); }
}

//==============================================================================
ChantryConsole::ChantryConsole (ChantryProcessor& p) : Console (p, "Chantry", "Chorus . comb . reverb", kW, kH), typed (p)
{
    footFaders (pMix, pOutput);

    //==========================================================================
    // MAIN. The glass: Region, Feedback, Decay | Root, Scale, Tune; the Density axis and the lines in the middle. Under it the lines, the region,
    // the notes and the wet sound.
    {
        const juce::Rectangle<int> G (30, 72, 840, 264);
        const auto P = padRect (G);
        panel ({ 20, 64, 860, 280 });
        mainScreen = glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawMain (g, pad); });
        actionCell (cellRect (G, false, 0), "REGION", [this] { return juce::String (kRegionNames[region()]).toUpperCase(); },
                    [] { return juce::String ("CLICK: NEXT"); }, [] { return false; },
                    [this] { typed.setParamFromUi (pDensity, (float) kStops[(region() + 1) % 5]); },
                    "The region of the Density axis: Flange, Chorus, Comb, Choir or Room. Click to jump the bead to the next one; drag the bead on the axis for anything between.");
        valueCell (cellRect (G, false, 1), "FEEDBACK", pFeedback);
        valueCell (cellRect (G, false, 2), "DECAY", pDecay);
        choiceCell (cellRect (G, true, 0), "ROOT", pRoot);
        choiceCell (cellRect (G, true, 1), "SCALE", pScale);
        valueCell (cellRect (G, true, 2), "TUNE", pTune);
        hit = std::make_unique<Hit> (*this, p);
        hit->setBounds (P.withTrimmedTop (36).withHeight (40).reduced (14, 0));
        addAndMakeVisible (*hit); reg (*hit);
        lineHit = std::make_unique<LineHit> (*this, p);
        lineHit->setBounds (barsOf (P.toFloat()).toNearestInt().withTrimmedTop (-2)); addAndMakeVisible (*lineHit); reg (*lineHit);
    }
    // the lines
    card ({ 20, 352, 300, 188 }, "THE LINES");
    {
        const int ps[4] = { pSize, pDamping, pModRate, pModDepth };
        const char* nm[4] = { "Size", "Damping", "Mod Rate", "Mod Depth" };
        for (int i = 0; i < 4; ++i)
        {
            auto* d = dial (ps[i], nm[i], { 26 + i * 72, 372, 72, 94 });
            if (ps[i] == pSize)    { d->altIndex = pSizeNote; d->altLabel = "Note";     d->altOn = [this] { return typed.getParam (pSync) > 0.5f; }; }
            if (ps[i] == pModRate) { d->altIndex = pModNote;  d->altLabel = "Mod Note"; d->altOn = [this] { return typed.getParam (pSync) > 0.5f; }; }
        }
    }
    fader (pSpread, "SPREAD", { 28, 472, 284, 24 }, 56.0f);
    toggleKey (pFreeze, "FREEZE", { 28, 502, 254, 30 }, 12.0f);
    {
        const int pf = popPanel ("FREEZE", "Freeze fades in and out over these times; the mode sets what the frozen room does. Slow Decay lets it die over time.", 340, 204, { 280, 300 });
        popCycle (pf, pFrzMode, { 12, 32, 316, 24 });
        popDial (pf, pFrzIn, "Freeze in", { 12, 62, 104, 100 }); popDial (pf, pFrzOut, "Freeze out", { 118, 62, 104, 100 });
        popOpener (pf, { 286, 502, 26, 30 }, 11.0f, "Freeze settings: how fast it fades in and out, and the mode.");
    }
    // the region: the hex and the small status
    card ({ 328, 352, 132, 188 }, "REGION");
    hexScreen = screen ({ 336, 374, 116, 120 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawHex (g, r); });
    statusScreen = screen ({ 336, 498, 116, 34 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawMini (g, r); });
    // the notes (Scale is Custom: the twelve note keys take the place of the note screen)
    card ({ 468, 352, 196, 188 }, "THE NOTES");
    noteScreen = screen ({ 476, 374, 180, 158 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawNotes (g, r); });
    {
        static const char* nn[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        for (int i = 0; i < 12; ++i)
            noteKeys.push_back ({ key (nn[i], { 476 + (i % 4) * 45, 376 + (i / 4) * 52, 43, 48 }, 9.5f, [this, i] { return typed.getParam (pNote0 + i) > 0.5f; },
                                       [this, i] { flip (typed.info (pNote0 + i).id); }, typed.paramHelp (pNote0 + i)), 0 });
    }
    // the wet sound
    card ({ 672, 352, 208, 188 }, "THE WET SOUND");
    toggleKey (pSync, "TEMPO SYNC", { 680, 374, 192, 26 }, 10.5f);
    fader (pPreDelay, "PRE-DLY", { 680, 408, 192, 24 }, 52.0f);
    fader (pLowCut, "LOW CUT", { 680, 438, 192, 24 }, 52.0f);
    fader (pHighCut, "HI CUT", { 680, 468, 192, 24 }, 52.0f);
    fader (pDuck, "DUCK", { 680, 498, 192, 24 }, 52.0f);
    {
        const int pd = popPanel ("DUCK", "Duck lowers the room while the sound plays (the Duck fader is how much). Release is how fast the room comes back.", 340, 204, { 520, 300 });
        popDial (pd, pDuckRel, "Duck release", { 12, 62, 104, 100 });
        popOpener (pd, { 834, 356, 26, 16 }, 10.0f, "Duck settings: how fast the room comes back after the sound that ducked it.");
    }

    //==========================================================================
    // PAGE 2: EXTRAS. The glass: Place, Send, Rotate | Rear, Loop HP, Loop LP; where the lines sit and the loop. Under it the freeze, the journey
    // and the room's tone.
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    beginPage (1);
    {
        const juce::Rectangle<int> G (30, 72, 840, 264);
        const float split = 250.0f;
        panel ({ 20, 64, 860, 280 });
        glass (G, [this, split] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            drawRoom (g, pad.withWidth (split).reduced (2.0f, 2.0f));
            g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect (pad.getX() + split, pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f);
            drawLoop (g, pad.withTrimmedLeft (split + 1.0f).reduced (2.0f, 2.0f));
        });
        choiceCell (cellRect (G, false, 0), "PLACE", pPlace);
        choiceCell (cellRect (G, false, 1), "SEND", pSend);
        valueCell (cellRect (G, false, 2), "ROTATE", pRotate);
        valueCell (cellRect (G, true, 0), "REAR", pRearLvl);
        valueCell (cellRect (G, true, 1), "LOOP HP", pLoopHp);
        valueCell (cellRect (G, true, 2), "LOOP LP", pLoopLp);
    }
    // the freeze, the duck and the ceiling
    card ({ 20, 352, 300, 188 }, "FREEZE, DUCK, CEILING");
    cycleKey (pFrzMode, { 28, 374, 284, 24 });
    dial (pFrzIn, "Freeze in", { 26, 402, 72, 98 }); dial (pFrzOut, "Freeze out", { 98, 402, 72, 98 });
    dial (pDuckRel, "Duck rel", { 170, 402, 72, 98 }); dial (pCeiling, "Ceiling", { 242, 402, 72, 98 });
    screen ({ 28, 504, 284, 28 }, [] (juce::Graphics& g, juce::Rectangle<float> r) { g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawFittedText ("Freeze is the key on the main page; it is never on in a preset.", r.reduced (6.0f, 1.0f).toNearestInt(), juce::Justification::centredLeft, 2); });
    // the journey
    card ({ 328, 352, 276, 188 }, "JOURNEY");
    screen ({ 336, 374, 132, 126 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawJourney (g, r); });
    cycleKey (pJMode, { 336, 506, 132, 26 });
    dial (pJFrom, "From", { 472, 372, 64, 80 }); dial (pJTo, "To", { 536, 372, 64, 80 }); dial (pJBars, "Time", { 472, 454, 64, 80 }); dial (pJCurve, "Curve", { 536, 454, 64, 80 });
    // the room's tone
    card ({ 612, 352, 268, 188 }, "THE ROOM'S TONE");
    {
        const int tp[5] = { pRtLow, pRtMid, pRtHigh, pEarly, pDiffuse };
        const char* tn[5] = { "Decay lows", "Decay mids", "Decay highs", "Early", "Diffusion" };
        for (int i = 0; i < 5; ++i) dial (tp[i], tn[i], i < 3 ? juce::Rectangle<int> (620 + i * 84, 372, 84, 80) : juce::Rectangle<int> (662 + (i - 3) * 84, 454, 84, 80));
    }

    //==========================================================================
    // PAGE 3: GAME. The crowd and the menace
    beginPage (2);
    gameBand (pMenace, "Menace");                                              // the game dial, THE GAME SENDS, Distance (SkGameBand.h)
    {
        const juce::Rectangle<int> G (30, 206, 840, 190);
        panel ({ 20, 198, 860, 206 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            const float split = 260.0f;
            drawCrowd (g, pad.withWidth (split).reduced (2.0f, 2.0f));
            g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect (pad.getX() + split, pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f);
            drawTrace (g, pad.withTrimmedLeft (split + 1.0f).reduced (2.0f, 2.0f));
        });
        valueCell (cellRect (G, false, 0), "CROWD", pCrowd);
        valueCell (cellRect (G, false, 1), "LEVEL", pCrowdLvl);
        choiceCell (cellRect (G, false, 2), "VOICES", pCrowdType);
        valueCell (cellRect (G, true, 0), "SCATTER", pCrowdScatter);
        valueCell (cellRect (G, true, 1), "DETUNE", pCrowdDetune);
        valueCell (cellRect (G, true, 2), "MENACE", pMenace);
    }
    card ({ 20, 412, 560, 128 }, {});
    screen ({ 28, 420, 544, 114 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawVoice (g, r); });
    card ({ 588, 412, 292, 128 }, "EVERY SPEAKER");
    screen ({ 596, 430, 276, 104 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::drawMeters (g, r.reduced (6.0f, 4.0f), meters); });
    beginPage (0);
    if (noteScreen != nullptr) keepFlat (*noteScreen);                         // the note keys and the note screen swap places with the scale
    for (auto& nk : noteKeys) keepFlat (*nk.first);
    enable3D (ChantryAssets::getNamedResource, "Chantry");                       // the 3D look (a test, off by default): plates for every page in Assets/
}
