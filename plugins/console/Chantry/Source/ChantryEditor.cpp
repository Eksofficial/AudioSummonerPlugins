#include "ChantryEditor.h"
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
        const float u = juce::jlimit (0.0f, 1.0f, (e.position.x - 4.0f) / std::max (1.0f, (float) getWidth() - 8.0f));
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
void ChantryConsole::drawMain (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float dens = haveView ? view.density : typed.getParam (pDensity);
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> DENSITY . " + juce::String (kRegionNames[region()]).toUpperCase(), r.withHeight (26.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const auto lit = dark ? sk::slate::emberHi : kLit;
    // the axis: five stops, a filled run up to the bead
    const auto st = stripOf (r); const float y = st.getCentreY();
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
    const auto area = barsOf (r);
    const float cw = area.getWidth() / (float) kLines;
    auto Y = [&] (float ms) { return area.getBottom() - area.getHeight() * juce::jlimit (0.0f, 1.0f, std::log (std::max (1.5f, ms) / 1.5f) / std::log (220.0f / 1.5f)); };
    g.setFont (mono (8.5f, false));
    for (float ms : { 3.0f, 10.0f, 30.0f, 100.0f })
    {
        g.setColour (kTextDim.withAlpha (0.22f)); g.fillRect (area.getX() - 6.0f, Y (ms), area.getWidth() + 12.0f, 1.0f);
        g.setColour (kTextDim.withAlpha (0.85f)); g.drawText (juce::String ((int) ms), juce::Rectangle<float> (r.getX() + 4.0f, Y (ms) - 6.0f, 30.0f, 12.0f), juce::Justification::centredRight, false);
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
    cycles.push_back ({ k, param }); return k;
}

void ChantryConsole::tick()
{
    if (typed.copyView (view)) haveView = true;
    { float m8[8]; const int mk = typed.copyMeters (m8); meters.update (m8, mk); }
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
    const auto a = r.reduced (12.0f, 30.0f).withTrimmedBottom (18.0f);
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

//==============================================================================
ChantryConsole::ChantryConsole (ChantryProcessor& p) : Console (p, "Chantry", "Chorus . comb . reverb", kW, kH), typed (p)
{
    panel ({ 20, 64, 560, 288 });
    panel ({ 588, 64, 292, 140 });
    panel ({ 588, 212, 292, 140 });
    panel ({ 20, 362, 560, 230 });
    panel ({ 588, 362, 292, 230 });
    panel ({ 20, 602, 860, 88 });
    label ("THE LINES", { 34, 367, 200, 14 });
    label ("THE WET SOUND", { 34, 606, 200, 14 });
    label ("THE TUNING", { 602, 367, 200, 14 });
    label ("REGION", { 740, 216, 100, 12 }, true);

    mainScreen = screen ({ 28, 72, 544, 272 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawMain (g, r); });
    hit = std::make_unique<Hit> (*this, p);
    hit->setBounds (juce::Rectangle<float> (28, 72, 544, 272).toNearestInt().withTrimmedTop (36).withHeight (40).reduced (14, 0));
    addAndMakeVisible (*hit); reg (*hit);
    {
        const auto area = barsOf (juce::Rectangle<float> (28, 72, 544, 272).reduced (1.5f));
        lineHit = std::make_unique<LineHit> (*this, p); lineHit->setBounds (area.toNearestInt().withTrimmedTop (-2)); addAndMakeVisible (*lineHit); reg (*lineHit);
    }
    statusScreen = screen ({ 596, 72, 276, 124 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawStatus (g, r); });
    hexScreen = screen ({ 596, 220, 124, 124 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawHex (g, r); });
    noteScreen = screen ({ 596, 494, 276, 90 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawNotes (g, r); });

    // the five regions as keys: jump the axis to a stop
    for (int i = 0; i < 5; ++i)
        key (juce::String (kRegionNames[i]).toUpperCase(), { 730, 232 + i * 22, 142, 20 }, 10.0f, [this, i] { return region() == i; }, [this, i] { typed.setParamFromUi (pDensity, (float) kStops[i]); },
             "Jump to the " + juce::String (kRegionNames[i]) + " end of the Density axis.");

    // the lines
    {
        const int ps[8] = { pDensity, pSize, pFeedback, pDecay, pDamping, pModRate, pModDepth, pSpread };
        const char* nm[8] = { "Density", "Size", "Feedback", "Decay", "Damping", "Mod Rate", "Mod Depth", "Spread" };
        for (int i = 0; i < 8; ++i)
        {
            auto* d = dial (ps[i], nm[i], { 28 + (i % 4) * 104, 388 + (i / 4) * 100, 100, 94 });
            if (ps[i] == pSize)    { d->altIndex = pSizeNote; d->altLabel = "Note";     d->altOn = [this] { return typed.getParam (pSync) > 0.5f; }; }
            if (ps[i] == pModRate) { d->altIndex = pModNote;  d->altLabel = "Mod Note"; d->altOn = [this] { return typed.getParam (pSync) > 0.5f; }; }
        }
    }
    dial (pMix, "Mix", { 446, 388, 62, 94 }); dial (pOutput, "Output", { 512, 388, 62, 94 });
    toggleKey (pFreeze, "FREEZE", { 450, 500, 120, 36 }, 12.0f);
    // the tuning
    // the wet sound
    toggleKey (pSync, "TEMPO SYNC", { 28, 622, 130, 28 }, 11.0f);
    dial (pPreDelay, "Pre-Delay", { 170, 608, 70, 80 }); dial (pLowCut, "Low Cut", { 244, 608, 70, 80 }); dial (pHighCut, "High Cut", { 318, 608, 70, 80 }); dial (pDuck, "Duck", { 392, 608, 70, 80 });
    dial (pRoot, "Root", { 596, 388, 90, 94 }); dial (pScale, "Scale", { 690, 388, 90, 94 }); dial (pTune, "Tune", { 784, 388, 90, 94 });

    //==========================================================================
    // PAGE 2: your own scale, the journey, where the lines sit, the room's tone, the loop
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    beginPage (1);
    panel ({ 20, 64, 430, 200 }); panel ({ 458, 64, 422, 200 });
    panel ({ 20, 274, 500, 200 }); panel ({ 528, 274, 352, 200 });
    panel ({ 20, 484, 860, 202 });
    label ("YOUR OWN SCALE", { 34, 69, 260, 14 });  label ("JOURNEY", { 472, 69, 200, 14 });
    label ("WHERE THE LINES SIT", { 34, 279, 260, 14 }); label ("THE ROOM'S TONE", { 542, 279, 260, 14 });
    label ("THE LOOP", { 34, 489, 200, 14 });
    // the scale: twelve notes (a click ticks it and switches Scale to Custom)
    {
        static const char* nn[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        for (int i = 0; i < 12; ++i)
            key (nn[i], { 28 + i * 34, 90, 32, 44 }, 9.5f, [this, i] { return typed.getParam (pNote0 + i) > 0.5f; },
                 [this, i] { flip (typed.info (pNote0 + i).id); typed.setParamFromUi (pScale, 9.0f); }, typed.paramHelp (pNote0 + i));
    }
    dial (pGlide, "Glide", { 28, 140, 96, 90 }); dial (pFine, "Fine tune", { 126, 140, 96, 90 }); dial (pOctSpread, "Octaves", { 224, 140, 96, 90 });
    cycleKey (pScale, { 330, 142, 112, 26 }); cycleKey (pRoot, { 330, 172, 112, 26 }); toggleKey (pFollowRoot, "FOLLOW PITCH", { 330, 202, 112, 26 }, 9.5f);
    // the journey
    screen ({ 466, 88, 250, 140 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawJourney (g, r); });
    cycleKey (pJMode, { 466, 232, 250, 26 });
    dial (pJFrom, "From", { 722, 88, 74, 86 }); dial (pJTo, "To", { 798, 88, 74, 86 }); dial (pJBars, "Time", { 722, 174, 74, 86 }); dial (pJCurve, "Curve", { 798, 174, 74, 86 });
    // the lines in the room
    screen ({ 28, 298, 300, 168 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRoom (g, r); });
    cycleKey (pPlace, { 338, 302, 176, 26 });
    dial (pRotate, "Rotate", { 338, 336, 84, 94 }); dial (pRearLvl, "Rear", { 430, 336, 84, 94 }); 
    {
        auto* n = screen ({ 338, 434, 176, 32 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Spread (main page) scatters the lines round this layout.", r.reduced (6.0f, 3.0f).toNearestInt(), juce::Justification::topLeft, 2); }); (void) n;
    }
    // the room's tone
    dial (pRtLow, "Decay lows", { 536, 300, 108, 80 }); dial (pRtMid, "Decay mids", { 646, 300, 108, 80 }); dial (pRtHigh, "Decay highs", { 756, 300, 108, 80 });
    dial (pEarly, "Early", { 590, 384, 108, 86 }); dial (pDiffuse, "Diffusion", { 704, 384, 108, 86 });
    // the loop
    dial (pLoopHp, "High-pass", { 28, 510, 100, 94 }); dial (pLoopLp, "Low-pass", { 132, 510, 100, 94 });
    dial (pFrzIn, "Freeze in", { 280, 510, 100, 94 }); dial (pFrzOut, "Freeze out", { 384, 510, 100, 94 }); cycleKey (pFrzMode, { 280, 612, 204, 28 });
    dial (pDuckRel, "Duck release", { 600, 510, 100, 94 });
    {
        auto* n = screen ({ 28, 612, 204, 66 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Filters inside the loop: every pass goes through them, so the lows do not build up and the sound darkens as it rings.", r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 4); }); (void) n;
        auto* m = screen ({ 280, 644, 204, 34 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Freeze fades in and out; Slow Decay lets it die over time.", r.reduced (8.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 2); }); (void) m;
        auto* o = screen ({ 600, 612, 204, 66 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("How fast the lines come back after the sound that ducked them (Duck is on the main page).", r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 4); }); (void) o;
    }
    key ("GAME >", { 20, 692, 860, 26 }, 11.0f, [] { return false; }, [this] { setPage (2); }, "A crowd made from the sound (1 to 16 voices) and one Menace value that turns it from friendly to threatening, for a game to drive.");

    //==========================================================================
    // PAGE 3: GAME. The crowd and the menace
    beginPage (2);
    panel ({ 20, 64, 560, 320 }); panel ({ 588, 64, 292, 320 }); panel ({ 20, 392, 560, 292 }); panel ({ 588, 392, 292, 292 });
    label ("CROWD", { 34, 69, 200, 14 }); label ("MENACE", { 602, 69, 200, 14 }); label ("OVER TIME", { 34, 397, 200, 14 }); label ("OUTPUT", { 602, 397, 200, 14 });
    screen ({ 28, 88, 544, 196 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawCrowd (g, r); });
    dial (pCrowd, "Crowd", { 28, 290, 100, 90 }); dial (pCrowdLvl, "Level", { 132, 290, 100, 90 }); dial (pCrowdScatter, "Scatter", { 236, 290, 100, 90 }); dial (pCrowdDetune, "Detune", { 340, 290, 100, 90 });
    cycleKey (pCrowdType, { 448, 296, 124, 32 });
    screen ({ 448, 332, 124, 48 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::note (g, r, "Whispers, Chant, Horde, Swarm.", 8.0f); });
    screen ({ 596, 88, 276, 172 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawVoice (g, r); });
    dial (pMenace, "Menace", { 596, 264, 130, 116 });
    screen ({ 732, 264, 140, 116 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::note (g, r, "Menace widens the drift, darkens and roughens the voices and makes them tremble. One value for a game.", 8.0f); });
    screen ({ 28, 416, 544, 262 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawTrace (g, r); });
    screen ({ 596, 416, 276, 262 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::title (g, r, "EVERY SPEAKER"); sk::game::drawMeters (g, r.withTrimmedTop (22.0f).reduced (6.0f, 4.0f), meters); });
    key ("< EXTRAS", { 20, 692, 860, 26 }, 11.0f, [] { return false; }, [this] { setPage (1); }, "Back to the extras page.");
    beginPage (0);

    // ---- the path strip above every page; the density axis, the lines and the status are the shared graph
    PathSetup ps;
    ps.splitY = 205; ps.stretch = { mainScreen, statusScreen, lineHit.get() };
    ps.topDraw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawMini (g, r.withTrimmedRight (284.0f)); drawStatus (g, r.withTrimmedLeft (r.getWidth() - 276.0f)); };
    ps.inLevel = [this] { return haveView ? view.inLevel : 0.0f; };
    ps.blocks = [this] { return pathBlocks(); };
    pathStrip (std::move (ps));
}

// the main screen in a low strip: the Density axis on top, a bar for each line under it
void ChantryConsole::drawMini (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float dens = haveView ? view.density : typed.getParam (pDensity);
    const auto lit = dark ? sk::slate::emberHi : kLit;
    g.setColour (kText); g.setFont (mono (9.0f));
    g.drawText (">> DENSITY . " + juce::String (kRegionNames[region()]).toUpperCase(), r.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const auto st = juce::Rectangle<float> (r.getX() + 190.0f, r.getY() + 4.0f, r.getWidth() - 204.0f, 12.0f); const float y = st.getCentreY();
    g.setColour (kTextDim.withAlpha (0.4f)); g.fillRoundedRectangle (st.getX(), y - 2.0f, st.getWidth(), 4.0f, 2.0f);
    const float bx = st.getX() + st.getWidth() * dens / 100.0f;
    g.setColour (lit.withAlpha (0.85f)); g.fillRoundedRectangle (st.getX(), y - 2.0f, bx - st.getX(), 4.0f, 2.0f);
    for (int i = 0; i < 5; ++i) { g.setColour (kTextDim.withAlpha (0.9f)); g.fillRect (st.getX() + st.getWidth() * (float) kStops[i] / 100.0f - 1.0f, y - 5.0f, 2.0f, 10.0f); }
    g.setColour (juce::Colour (0xff0a0d0c)); g.fillEllipse (bx - 6.0f, y - 6.0f, 12.0f, 12.0f);
    g.setColour (lit); g.fillEllipse (bx - 4.0f, y - 4.0f, 8.0f, 8.0f);
    const auto area = r.withTrimmedTop (26.0f).withTrimmedBottom (6.0f).reduced (12.0f, 0.0f);
    const float cw = area.getWidth() / (float) kLines;
    auto Y = [&] (float ms) { return area.getBottom() - area.getHeight() * juce::jlimit (0.0f, 1.0f, std::log (std::max (1.5f, ms) / 1.5f) / std::log (220.0f / 1.5f)); };
    for (float ms : { 10.0f, 100.0f }) { g.setColour (kTextDim.withAlpha (0.22f)); g.fillRect (area.getX(), Y (ms), area.getWidth(), 1.0f); }
    for (int k = 0; k < kLines; ++k)
    {
        const float a = haveView ? juce::jlimit (0.0f, 1.0f, view.lines - (float) k) : (k < 3 ? 1.0f : 0.0f);
        const float ms = haveView ? view.lengthMs[(size_t) k] : 20.0f;
        const float top = Y (ms);
        const int pc = haveView ? juce::roundToInt (view.note[(size_t) k]) : 12;
        const float lv = haveView ? juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (std::max (view.level[(size_t) k], 1.0e-4f)) + 54.0f) / 54.0f) : 0.0f;
        const float bw = std::max (3.0f, cw * 0.22f);
        const juce::Rectangle<float> bar (area.getX() + cw * ((float) k + 0.5f) - bw * 0.5f, top, bw, area.getBottom() - top);
        g.setColour (juce::Colour (0xff7c869b).withAlpha ((0.18f + 0.45f * lv) * a)); g.fillRect (bar);
        g.setColour (juce::Colour (0xffc4cbda).withAlpha ((0.25f + 0.65f * lv) * a)); g.fillRect (bar.withHeight (2.0f));
        if (pc < 12) { g.setColour (kNote[pc].withAlpha (0.95f * a)); g.fillRect (bar.withHeight (4.0f)); }
    }
}

// one line a block: name, two short values, on / off, the pages its controls are on
std::vector<sk::path::Block> ChantryConsole::pathBlocks() const
{
    using namespace sk::path;
    auto P = [this] (int i) { return typed.getParam (i); };
    auto pct = [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; };
    const bool sync = P (pSync) > 0.5f;
    const int sc = juce::jlimit (0, 9, juce::roundToInt (P (pScale))), rt = juce::jlimit (0, 11, juce::roundToInt (P (pRoot)));
    const int pl = juce::jlimit (0, 3, juce::roundToInt (P (pPlace))), ct = juce::jlimit (0, 3, juce::roundToInt (P (pCrowdType)));
    return {
        { "IN", "", "", true, 0, true },
        { "LINES", "DENS " + pct (P (pDensity)), sync ? "SZ " + juce::String (kNoteNames[juce::jlimit (0, 9, juce::roundToInt (P (pSizeNote)))]) : "SIZE " + pct (P (pSize)), true, pageMain | pageExtras },
        { "MOD", juce::String (P (pModRate), 2) + " HZ", "DEPTH " + pct (P (pModDepth)), P (pModDepth) > 0.5f, pageMain },
        { "TUNE", P (pTune) < 1.0f ? juce::String ("FREE") : juce::String (kRootNames[rt]) + " " + juce::String (kScaleNames[sc]).toUpperCase().upToFirstOccurrenceOf (" ", false, false), pct (P (pTune)), P (pTune) >= 1.0f, pageMain | pageExtras },
        { "SPACE", P (pFreeze) > 0.5f ? juce::String ("FROZEN") : "DEC " + juce::String (P (pDecay), 1) + "S", "FB " + pct (P (pFeedback)), true, pageMain | pageExtras },
        { "PLACE", juce::String (kPlaceNames[pl]).toUpperCase(), "SPR " + pct (P (pSpread)), true, pageMain | pageExtras },
        { "CROWD", juce::String (kCrowdNames[ct]).toUpperCase(), juce::String (juce::roundToInt (P (pCrowd))) + " VOICES", P (pCrowd) > 0.5f, pageGame },
        { "MENACE", pct (P (pMenace)), "", P (pMenace) > 0.5f, pageGame },
        { "WET", "PRE " + juce::String (juce::roundToInt (P (pPreDelay))) + "MS", "DUCK " + pct (P (pDuck)), true, pageMain | pageExtras },
        { "MIX", pct (P (pMix)), juce::String (P (pOutput), 1) + " DB", true, pageMain },
    };
}
