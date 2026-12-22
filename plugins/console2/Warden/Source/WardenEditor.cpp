#include "WardenEditor.h"
#include "WardenAssets.h"
#include <algorithm>
#include <cmath>

using namespace wdn;
using namespace sk::con;

juce::AudioProcessorEditor* WardenTraits::createEditor (sk::SkProcessorBase& p)
{
    sk::con::crt = true;
    setColours (juce::Colour (0xff9fe8d0), juce::Colour (0xff3fd0a8), juce::Colour (0xff0e1816), juce::Colour (0xffe4faf2), juce::Colour (0xff8ab0a4));
    skc::grimoireAccent() = { juce::Colour (0xff9fe8d0), juce::Colour (0xffd0f8ec), juce::Colour (0xffd8d2c4), juce::Colour (0xff4fe0b8) };
    auto content = std::make_unique<WardenConsole> (static_cast<WardenProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), WardenConsole::kW, WardenConsole::kH, 0.7f);
}

static juce::Colour laneColour (int i)
{
    static const juce::uint32 c[3] = { 0xff6fd0ff, 0xffffc46b, 0xffff6a5a };       // gate, de-esser, limiter
    return juce::Colour (c[juce::jlimit (0, 2, i)]);
}

//==============================================================================
void WardenConsole::drawScope (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto a = r.reduced (12.0f, 26.0f).withTrimmedRight (170.0f).withTrimmedBottom (6.0f);
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> WHAT IS TAKEN OFF . OVER TIME", r.withHeight (24.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const float range = 24.0f;
    g.setColour (kTextDim.withAlpha (0.25f));
    for (int k = 0; k <= 4; ++k) { const float y = a.getY() + a.getHeight() * (float) k / 4.0f; g.drawHorizontalLine ((int) y, a.getX(), a.getRight()); }
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("0 dB", juce::Rectangle<float> (a.getX() + 2, a.getY() + 1, 60, 10), juce::Justification::left, false);
    g.drawText ("-" + juce::String (range, 0), juce::Rectangle<float> (a.getX() + 2, a.getBottom() - 10, 60, 10), juce::Justification::left, false);
    const float dx = a.getWidth() / (float) (kHist - 1);
    for (int l = 0; l < 3; ++l)
    {
        juce::Path line, fill;
        for (int i = 0; i < kHist; ++i)
        {
            const int h = (histPos + i) % kHist;
            const float y = a.getY() + a.getHeight() * juce::jlimit (0.0f, 1.0f, hist[l][h] / range), x = a.getX() + i * dx;
            if (i == 0) { line.startNewSubPath (x, y); fill.startNewSubPath (x, a.getY()); fill.lineTo (x, y); } else { line.lineTo (x, y); fill.lineTo (x, y); }
        }
        fill.lineTo (a.getRight(), a.getY()); fill.closeSubPath();
        g.setColour (laneColour (l).withAlpha (0.13f)); g.fillPath (fill);
        g.setColour (laneColour (l).withAlpha (0.95f)); g.strokePath (line, juce::PathStrokeType (1.6f));
    }
    // the bars on the right: gate, de-esser, limiter, now
    const auto bars = r.withTrimmedLeft (r.getWidth() - 160.0f).reduced (8.0f, 26.0f).withTrimmedBottom (6.0f);
    const char* nm[3] = { "GATE", "DE-ESS", "LIMIT" };
    for (int b = 0; b < 3; ++b)
    {
        const float w = bars.getWidth() / 3.0f, x = bars.getX() + b * w + 4.0f, h = bars.getHeight() - 28.0f;
        const float gr = haveView ? (b == 0 ? view.gateGr : b == 1 ? view.deGr : view.limGr) : 0.0f;
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (x, bars.getY(), w - 8.0f, h);
        g.setColour (laneColour (b)); g.fillRect (x, bars.getY(), w - 8.0f, h * juce::jlimit (0.0f, 1.0f, gr / range));
        g.setColour (kText); g.setFont (mono (8.5f));
        g.drawText (juce::String (gr, 1), juce::Rectangle<float> (x - 4.0f, bars.getBottom() - 26.0f, w, 12.0f), juce::Justification::centred, false);
        g.setColour (kTextDim); g.setFont (mono (8.0f));
        g.drawText (nm[b], juce::Rectangle<float> (x - 6.0f, bars.getBottom() - 13.0f, w + 4.0f, 12.0f), juce::Justification::centred, false);
    }
}

void WardenConsole::drawReport (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> REPORT . SINCE THE LAST RESET", r.withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const bool v = haveView;
    const juce::String lines[4] = { "PEAK       " + (v && view.peakDb > -100.0f ? juce::String (view.peakDb, 1) + " dB" : juce::String ("--")),
                                    "MOST OFF   " + (v ? juce::String (view.maxGr, 1) + " dB (LIMITER)" : juce::String ("--")),
                                    "LOUDNESS   " + (v && view.lufs > -69.0f ? juce::String (view.lufs, 1) + " LUFS (MOMENTARY)" : juce::String ("--")),
                                    "DE-ESSER   " + (v ? juce::String (juce::roundToInt (view.deFreq)) + " HZ" : juce::String ("--")) };
    g.setFont (mono (11.0f));
    for (int i = 0; i < 4; ++i) { g.setColour (i == 0 && v && view.peakDb > typed.getParam (pCeiling) + 0.05f ? juce::Colour (0xffff6a5a) : kText); g.drawText (lines[i], juce::Rectangle<float> (r.getX() + 14.0f, r.getY() + 28.0f + 17.0f * (float) i, r.getWidth() - 20.0f, 16.0f), juce::Justification::centredLeft, false); }
    g.setColour (lit.withAlpha (0.8f)); g.setFont (mono (9.0f));
    g.drawText ("LATENCY 5 MS", r.withHeight (22.0f).reduced (14.0f, 0.0f), juce::Justification::centredRight, false);
}

//==============================================================================
// EXTRAS graphs. All of them draw the engine's own measurements (Dsp::View) or the curve its parameters make.
static void plotFrame (juce::Graphics& g, juce::Rectangle<float> a, const juce::String& xl, const juce::String& yl)
{
    g.setColour (kTextDim.withAlpha (0.25f));
    for (int k = 0; k <= 4; ++k) { g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * (float) k / 4.0f), a.getX(), a.getRight()); g.drawVerticalLine ((int) (a.getX() + a.getWidth() * (float) k / 4.0f), a.getY(), a.getBottom()); }
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText (xl, juce::Rectangle<float> (a.getX(), a.getBottom() + 1.0f, a.getWidth(), 10.0f), juce::Justification::centred, false);
    g.drawText (yl, juce::Rectangle<float> (a.getX() + 2.0f, a.getY() + 1.0f, 120.0f, 10.0f), juce::Justification::left, false);
}

void WardenConsole::drawHistory (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> LOUDNESS . IN AND OUT . LAST 12 S", r.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const auto a = r.reduced (12.0f, 24.0f).withTrimmedRight (150.0f).withTrimmedBottom (4.0f);
    const float lo = -60.0f, hi = 0.0f;
    g.setColour (kTextDim.withAlpha (0.25f));
    for (int k = 0; k <= 4; ++k) g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * (float) k / 4.0f), a.getX(), a.getRight());
    auto yOf = [&] (float db) { return a.getY() + a.getHeight() * (1.0f - juce::jlimit (0.0f, 1.0f, (db - lo) / (hi - lo))); };
    const float dx = a.getWidth() / (float) (kHist - 1);
    // the gate open: a strip along the bottom (dialogue or whatever the gate lets through, over the bed it keeps shut)
    g.setColour (laneColour (0).withAlpha (0.35f));
    for (int i = 0; i < kHist; ++i) if (hOpen[(hPos + i) % kHist] != 0) g.fillRect (a.getX() + i * dx, a.getBottom() - 5.0f, juce::jmax (1.0f, dx), 5.0f);
    if (typed.getParam (pGMode) > 0.5f) { g.setColour (laneColour (0).withAlpha (0.5f)); const float y = yOf (typed.getParam (pGThr)); for (float x = a.getX(); x < a.getRight(); x += 8.0f) g.drawHorizontalLine ((int) y, x, x + 4.0f); }
    auto line = [&] (const float* h, juce::Colour c, float w)
    {
        juce::Path p;
        for (int i = 0; i < kHist; ++i) { const float y = yOf (h[(hPos + i) % kHist]), x = a.getX() + i * dx; if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); }
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (w));
    };
    line (hIn, juce::Colour (0xff6fd0ff).withAlpha (0.9f), 1.4f);
    line (hOut, kText.withAlpha (0.95f), 1.4f);
    line (hLufs, juce::Colour (0xffffc46b).withAlpha (0.8f), 1.0f);
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("0 dB", juce::Rectangle<float> (a.getX() + 2, a.getY() + 1, 60, 10), juce::Justification::left, false);
    g.drawText ("-60", juce::Rectangle<float> (a.getX() + 2, a.getBottom() - 18, 60, 10), juce::Justification::left, false);
    // legend and numbers
    const float lx = a.getRight() + 14.0f; float ly = a.getY();
    const bool v = haveView;
    auto entry = [&] (juce::Colour c, const juce::String& nm, const juce::String& val)
    {
        g.setColour (c); g.fillRect (lx, ly + 3.0f, 8.0f, 3.0f);
        g.setFont (mono (9.0f)); g.drawText (nm, juce::Rectangle<float> (lx + 12.0f, ly, 60.0f, 10.0f), juce::Justification::left, false);
        g.setColour (kText); g.drawText (val, juce::Rectangle<float> (lx + 62.0f, ly, 66.0f, 10.0f), juce::Justification::right, false); ly += 15.0f;
    };
    entry (juce::Colour (0xff6fd0ff), "IN", v ? juce::String (view.inDb, 1) : juce::String ("--"));
    entry (kText, "OUT", v ? juce::String (view.outDb, 1) : juce::String ("--"));
    entry (juce::Colour (0xffffc46b), "LUFS M", v && view.lufs > -69.0f ? juce::String (view.lufs, 1) : juce::String ("--"));
    entry (laneColour (0).withAlpha (0.6f), "GATE OPEN", v ? juce::String (view.gateOpen) + " CH" : juce::String ("--"));
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawFittedText ("IN and OUT are power averages over 0.3 s. With a gate set, the strip shows when a voice is above the bed.", juce::Rectangle<float> (lx, ly + 2.0f, 138.0f, 40.0f).toNearestInt(), juce::Justification::topLeft, 4);
}

void WardenConsole::drawGateCurve (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto a = r.reduced (34.0f, 10.0f).withTrimmedBottom (8.0f);
    const float lo = -80.0f, hi = 0.0f, rg = 80.0f;
    plotFrame (g, a, "SIDECHAIN LEVEL (DB)", "GATE: OUT VS IN");
    auto xOf = [&] (float db) { return a.getX() + a.getWidth() * juce::jlimit (0.0f, 1.0f, (db - lo) / (hi - lo)); };
    auto yOf = [&] (float db) { return a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (db - lo) / rg); };
    const int mode = juce::roundToInt (typed.getParam (pGMode));
    const float thr = typed.getParam (pGThr), range = typed.getParam (pGRange), ratio = typed.getParam (pGRatio), hy = typed.getParam (pGHyst);
    g.setColour (kTextDim.withAlpha (0.45f)); g.drawLine (xOf (lo), yOf (lo), xOf (hi), yOf (hi), 1.0f);
    juce::Path p;
    for (int i = 0; i <= 120; ++i)
    {
        const float in = lo + (hi - lo) * (float) i / 120.0f;
        float out = in;
        if (mode == 1 && in < thr) out = in - range;
        else if (mode == 2 && in < thr) out = in - juce::jmin (range, (thr - in) * (ratio - 1.0f));
        const float x = xOf (in), y = yOf (out);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (laneColour (0)); g.strokePath (p, juce::PathStrokeType (1.8f));
    if (mode != 0)
    {
        g.setColour (laneColour (0).withAlpha (0.5f)); g.drawVerticalLine ((int) xOf (thr), a.getY(), a.getBottom());
        g.setColour (laneColour (0).withAlpha (0.25f)); g.drawVerticalLine ((int) xOf (thr - hy), a.getY(), a.getBottom());
    }
    if (haveView && mode != 0 && view.gateLevelDb > lo)
    {
        const float in = view.gateLevelDb; float out = in;
        const bool open = view.gateOpen > 0;
        if (! open) out = mode == 1 ? in - range : in - juce::jmin (range, juce::jmax (0.0f, thr - in) * (ratio - 1.0f));
        g.setColour (juce::Colours::white); g.fillEllipse (xOf (in) - 3.0f, yOf (juce::jmax (lo, out)) - 3.0f, 6.0f, 6.0f);
    }
    if (mode == 0) { g.setColour (kTextDim); g.setFont (mono (9.0f)); g.drawText ("GATE IS OFF", a, juce::Justification::centred, false); }
}

void WardenConsole::drawDeCurve (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int mode = juce::roundToInt (typed.getParam (pDMode));
    const auto a = r.reduced (34.0f, 10.0f).withTrimmedBottom (8.0f);
    plotFrame (g, a, "BAND LEVEL (DB)", "DE-ESSER: DB TAKEN OFF");
    if (mode == 0 || mode == 3)
    {
        g.setColour (kTextDim); g.setFont (mono (9.0f));
        g.drawText (mode == 0 ? "DE-ESSER IS OFF" : "CLICKS MODE: A BURST MUST BE LOUDER THAN THE SOUND'S OWN AVERAGE (CLICK SENS.)", a.reduced (10.0f), juce::Justification::centred, true);
        return;
    }
    const float lo = -60.0f, hi = 0.0f, thr = typed.getParam (pDThr), ratio = typed.getParam (pDRatio), range = typed.getParam (pDRange), top = juce::jmax (12.0f, range + 2.0f);
    auto xOf = [&] (float db) { return a.getX() + a.getWidth() * juce::jlimit (0.0f, 1.0f, (db - lo) / (hi - lo)); };
    auto yOf = [&] (float gr) { return a.getY() + a.getHeight() * juce::jlimit (0.0f, 1.0f, gr / top); };
    auto grAt = [&] (float lv) { const float o = lv - thr; return o > 0.0f ? juce::jmin (range, o * (1.0f - 1.0f / ratio)) : 0.0f; };
    juce::Path p;
    for (int i = 0; i <= 120; ++i) { const float lv = lo + (hi - lo) * (float) i / 120.0f; if (i == 0) p.startNewSubPath (xOf (lv), yOf (grAt (lv))); else p.lineTo (xOf (lv), yOf (grAt (lv))); }
    g.setColour (laneColour (1)); g.strokePath (p, juce::PathStrokeType (1.8f));
    g.setColour (laneColour (1).withAlpha (0.5f)); g.drawVerticalLine ((int) xOf (thr), a.getY(), a.getBottom());
    if (haveView && view.deLevelDb > lo) { g.setColour (juce::Colours::white); g.fillEllipse (xOf (view.deLevelDb) - 3.0f, yOf (grAt (view.deLevelDb)) - 3.0f, 6.0f, 6.0f); }
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText (haveView ? juce::String (juce::roundToInt (view.deFreq)) + " HZ" : juce::String ("-- HZ"), juce::Rectangle<float> (a.getRight() - 70.0f, a.getY() + 1.0f, 68.0f, 10.0f), juce::Justification::right, false);
}

void WardenConsole::drawChannels (juce::Graphics& g, juce::Rectangle<float> r)
{
    const bool narrow = r.getWidth() < 420.0f;                                      // a card: the title shorter, the key and the note on their own rows
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (narrow ? ">> TAKEN OFF EACH CHANNEL" : ">> TAKEN OFF EACH CHANNEL . GATE AND LIMITER", r.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    // only the channels the host track has (a stereo track: L and R; mono: one; 5.1: six; 7.1: eight); one with no signal in or out lately is dimmed
    int mask = haveView ? view.chMask : 3, idx[8], n = 0;
    for (int c = 0; c < 8; ++c) if (mask & (1 << c)) idx[n++] = c;
    if (n == 0) { idx[n++] = 0; mask = 1; }
    static const char* nm8[8] = { "L", "R", "C", "LFE", "LS", "RS", "BL", "BR" };
    const auto a = narrow ? r.reduced (14.0f, 0.0f).withTrimmedTop (40.0f).withTrimmedBottom (44.0f) : r.reduced (14.0f, 26.0f).withTrimmedBottom (18.0f);
    const float range = 24.0f, cw = a.getWidth() / (float) std::max (2, n);
    g.setColour (kTextDim.withAlpha (0.25f));
    for (int k = 0; k <= 4; ++k) g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * (float) k / 4.0f), a.getX(), a.getRight());
    for (int i = 0; i < n; ++i)
    {
        const int c = idx[i];
        const bool live = haveView && (view.chActive & (1 << c)) != 0;
        const float x = a.getX() + (float) i * cw, bw = juce::jmin (26.0f, cw * 0.32f), dim = live ? 1.0f : 0.3f;
        for (int b = 0; b < 2; ++b)
        {
            const float val = haveView && live ? (b == 0 ? view.chGate[c] : view.chLim[c]) : 0.0f, ph = live ? hold[b][c] : 0.0f;
            const float bx = x + cw * 0.5f + (b == 0 ? -bw - 2.0f : 2.0f);
            g.setColour (juce::Colours::black.withAlpha (0.45f * dim + 0.1f)); g.fillRect (bx, a.getY(), bw, a.getHeight());
            if (! live) continue;
            g.setColour (laneColour (b == 0 ? 0 : 2)); g.fillRect (bx, a.getY(), bw, a.getHeight() * juce::jlimit (0.0f, 1.0f, val / range));
            g.setColour (juce::Colours::white.withAlpha (0.8f)); g.fillRect (bx, a.getY() + a.getHeight() * juce::jlimit (0.0f, 1.0f, ph / range), bw, 2.0f);
        }
        g.setColour ((live ? kText : kTextDim).withAlpha (live ? 1.0f : 0.55f)); g.setFont (mono (8.5f));
        g.drawText (nm8[c], juce::Rectangle<float> (x, a.getBottom() + 2.0f, cw, 12.0f), juce::Justification::centred, false);
        if (! live) { g.setColour (kTextDim.withAlpha (0.7f)); g.setFont (mono (7.5f)); g.drawText ("NO SIGNAL", juce::Rectangle<float> (x, a.getCentreY() - 6.0f, cw, 12.0f), juce::Justification::centred, false); }
    }
    g.setFont (mono (8.5f));
    if (narrow)
    {
        const auto kr = r.withTrimmedTop (21.0f).withHeight (14.0f).reduced (14.0f, 0.0f);
        g.setColour (laneColour (0)); g.drawText ("GATE (LEFT)", kr, juce::Justification::centredLeft, false);
        g.setColour (laneColour (2)); g.drawText ("LIMITER (RIGHT)", kr, juce::Justification::centredRight, false);
        g.setColour (kTextDim); g.setFont (mono (8.0f));
        g.drawFittedText ("0 DB (TOP) TO -24 DB OFF . WHITE TICK = PEAK HOLD . DIM = NO SIGNAL", r.reduced (14.0f, 4.0f).withTop (r.getBottom() - 28.0f).toNearestInt(), juce::Justification::centredLeft, 2);
        return;
    }
    g.setColour (laneColour (0)); g.drawText ("GATE", r.withTrimmedRight (92.0f).withHeight (20.0f), juce::Justification::centredRight, false);
    g.setColour (laneColour (2)); g.drawText ("LIMITER", r.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredRight, false);
    g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawText ("0 DB (TOP) TO -24 DB OFF . WHITE TICK = PEAK HOLD . DIM = NO SIGNAL", r.withTrimmedLeft (230.0f).withTrimmedBottom (2.0f).withTop (r.getBottom() - 14.0f), juce::Justification::centredLeft, false);
}

//==============================================================================
sk::con::Key* WardenConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); markChoice (k, param); return k;
}

void WardenConsole::tick()
{
    if (typed.copyView (view))
    {
        haveView = true;
        hist[0][histPos] = view.gateGr; hist[1][histPos] = view.deGr; hist[2][histPos] = view.limGr;
        histPos = (histPos + 1) % kHist;
        for (int c = 0; c < 8; ++c)
        {
            const bool on = (view.chMask & (1 << c)) != 0 && (view.chActive & (1 << c)) != 0;
            hold[0][c] = on ? juce::jmax (view.chGate[c], hold[0][c] - 0.25f) : 0.0f;
            hold[1][c] = on ? juce::jmax (view.chLim[c], hold[1][c] - 0.25f) : 0.0f;
        }
        hIn[hPos] = view.inDb; hOut[hPos] = view.outDb; hLufs[hPos] = view.lufs; hOpen[hPos] = view.gateOpen > 0 ? 1 : 0;
        hPos = (hPos + 1) % kHist;
        for (int k = 0; k < 2; ++k) autoTick (k);
    }
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}

// Auto Threshold (1.5.0), one for the gate (k 0) and one for the de-esser (k 1): the level its detector measures, 30 times a second for up to 8 s
void WardenConsole::autoPress (int k)
{
    if (autoTicks[k] > 0) { autoFinish (k); return; }
    const int modeP = k == 0 ? pGMode : pDMode;
    if (k == 1 && typed.getParam (pDMode) > 2.5f)      // Clicks has no Threshold: it used to write one nothing reads
    {
        autoShow[k] = 90; if (auto* b = autoKeys[k]) { b->text = "NOT IN CLICKS"; b->repaint(); }
        return;
    }
    if (typed.getParam (modeP) < 0.5f) typed.setParamFromUi (modeP, 1.0f);
    autoHeard[k].clear(); autoTicks[k] = 1; autoShow[k] = 0;
}
void WardenConsole::autoTick (int k)
{
    auto* key = autoKeys[k]; if (key == nullptr) return;
    if (autoTicks[k] > 0)
    {
        const float lv = k == 0 ? view.gateLevelDb : view.deLevelDb;
        if (lv > -100.0f) autoHeard[k].push_back (lv);
        if (++autoTicks[k] > 240) { autoFinish (k); return; }
        const juce::String t = "LISTEN " + juce::String ((240 - autoTicks[k]) / 30 + 1);
        if (key->text != t) { key->text = t; key->repaint(); }
    }
    else if (autoShow[k] > 0 && --autoShow[k] == 0) { key->text = "AUTO"; key->repaint(); }
}
void WardenConsole::autoFinish (int k)
{
    autoTicks[k] = 0; autoShow[k] = 90;
    auto& h = autoHeard[k]; auto* key = autoKeys[k];
    juce::String t = "NOTHING";
    if (h.size() >= 30)
    {
        std::sort (h.begin(), h.end());
        auto pct = [&h] (float q) { return h[(size_t) juce::jlimit (0, (int) h.size() - 1, (int) std::lround (q * (float) (h.size() - 1)))]; };
        if (k == 0)
        {   // the gate: the noise floor (10th percentile) and the sound (90th); the threshold a third of the way up, at least 6 dB over the floor
            const float lo = pct (0.10f), hi = pct (0.90f);
            if (hi - lo >= 10.0f) { const float thr = juce::jlimit (-90.0f, 0.0f, juce::jmax (lo + 6.0f, lo + 0.35f * (hi - lo))); typed.setParamFromUi (pGThr, std::round (thr * 10.0f) / 10.0f); t = juce::String (thr, 1) + " DB"; }
            else t = "NO GAPS";
        }
        else
        {   // the de-esser: the s sounds are the loudest moments of the band; the threshold 6 dB under them (the 95th percentile), at least 3 dB over the median
            const float med = pct (0.5f), top = pct (0.95f);
            const float thr = juce::jlimit (-60.0f, 0.0f, juce::jmax (med + 3.0f, top - 6.0f));
            typed.setParamFromUi (pDThr, std::round (thr * 10.0f) / 10.0f); t = juce::String (thr, 1) + " DB";
        }
    }
    if (key != nullptr) { key->text = t; key->repaint(); }
}

WardenConsole::WardenConsole (WardenProcessor& p) : Console (p, "Warden", "Gate . de-esser . limiter", kW, kH), typed (p)
{
    // the foot of both pages: the limiter's Input and Ceiling as long faders (Warden has no Mix or Output)
    footFaders (-1, -1);
    {
        auto f = std::make_unique<Fader> (p, pInput, "INPUT"); f->foot = true; f->labelW = 52.0f; f->setBounds (32, 552, 380, 32);
        addAndMakeVisible (*f); faders.push_back (std::move (f));
        auto c = std::make_unique<Fader> (p, pCeiling, "CEILING"); c->foot = true; c->labelW = 62.0f; c->setBounds (488, 552, 380, 32);
        addAndMakeVisible (*c); faders.push_back (std::move (c));
    }

    //==========================================================================
    // MAIN. The glass: what each part takes off over time and now, with the gate's, the de-esser's and the limiter's switches down the left
    // and the report (the highest peak, the most the limiter took off, the loudness) down the right. Under it a card for each part.
    {
        const juce::Rectangle<int> G (30, 72, 840, 198);
        panel ({ 20, 64, 860, 214 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawScope (g, pad); });
        choiceCell (cellRect (G, false, 0), "GATE", pGMode);
        choiceCell (cellRect (G, false, 1), "DE-ESSER", pDMode);
        toggleCell (cellRect (G, false, 2), "LIMITER", pLOn);
        actionCell (cellRect (G, true, 0), "PEAK",
                    [this] { return haveView && view.peakDb > -100.0f ? juce::String (view.peakDb, 1) + " DB" : juce::String ("--"); },
                    [] { return juce::String ("CLICK TO RESET"); },
                    [this] { return haveView && view.peakDb > typed.getParam (pCeiling) + 0.05f; },
                    [this] { typed.sendCommand (1); },
                    "The highest peak since the last reset (lit when it went over the Ceiling). Click to reset it and MOST OFF, to measure a take from the start.");
        infoCell (cellRect (G, true, 1), "MOST OFF", [this] { return haveView ? juce::String (view.maxGr, 1) + " DB" : juce::String ("--"); },
                  [] { return juce::String ("BY THE LIMITER"); });
        infoCell (cellRect (G, true, 2), "LOUDNESS", [this] { return haveView && view.lufs > -69.0f ? juce::String (view.lufs, 1) : juce::String ("--"); },
                  [] { return juce::String ("LUFS MOMENTARY"); });
    }
    // the gate / expander
    card ({ 20, 286, 280, 254 }, "GATE / EXPANDER");
    autoKeys[0] = key ("AUTO", { 214, 289, 78, 20 }, 9.0f, [this] { return autoTicks[0] > 0; }, [this] { autoPress (0); },
                       "Auto Threshold for the gate: play the sound (with its quiet parts) and click. Warden listens for up to 8 s (click again to stop sooner) and puts the Threshold between the noise floor and the sound. Turns the gate on if it is off.");
    dial (pGThr, "Threshold", { 26, 314, 90, 108 }); dial (pGRange, "Range", { 116, 314, 90, 108 }); dial (pGRatio, "Ratio", { 206, 314, 90, 108 });
    dial (pGAtk, "Attack", { 26, 426, 90, 108 }); dial (pGHold, "Hold", { 116, 426, 90, 108 }); dial (pGRel, "Release", { 206, 426, 90, 108 });
    // the de-esser
    card ({ 308, 286, 284, 254 }, "DE-ESSER");
    autoKeys[1] = key ("AUTO", { 506, 289, 78, 20 }, 9.0f, [this] { return autoTicks[1] > 0; }, [this] { autoPress (1); },
                       "Auto Threshold for the de-esser: play the voice and click. Warden listens for up to 8 s (click again to stop sooner) and sets the Threshold so the loudest s sounds are turned down and the rest of the voice is not. Turns the de-esser on (Split Band) if it is off. Not for Clicks, which has no Threshold.");
    dial (pDFreq, "Frequency", { 314, 312, 90, 100 }); dial (pDWidth, "Width", { 404, 312, 90, 100 }); dial (pDThr, "Threshold", { 494, 312, 90, 100 });
    dial (pDRatio, "Ratio", { 314, 412, 90, 98 }); dial (pDRange, "Range", { 404, 412, 90, 98 }); dial (pDRel, "Release", { 494, 412, 90, 98 });
    toggleKey (pDListen, "LISTEN", { 316, 510, 132, 24 }, 10.0f); toggleKey (pDFind, "FIND THE S", { 452, 510, 132, 24 }, 10.0f);
    // the limiter (Input and Ceiling are the long faders at the foot)
    card ({ 600, 286, 280, 254 }, "LIMITER", "INPUT, CEILING BELOW");
    dial (pLRel, "Release", { 606, 314, 90, 104 }); dial (pLink, "Link", { 696, 314, 90, 104 });
    screen ({ 790, 318, 82, 96 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("LATENCY", r.withHeight (22.0f), juce::Justification::centred, false);
        g.setColour (kText); g.setFont (mono (16.0f)); g.drawText ("5 MS", r.withTrimmedTop (22.0f).withHeight (30.0f), juce::Justification::centred, false);
        g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawFittedText ("2 GATE\n3 LIMITER", r.withTrimmedTop (54.0f).reduced (4.0f, 2.0f).toNearestInt(), juce::Justification::centredTop, 2);
    });
    cycleKey (pLChar, { 608, 424, 264, 24 }); toggleKey (pLAuto, "AUTO RELEASE", { 608, 452, 264, 24 }, 10.0f);
    toggleKey (pSafe, "SAFE EXPORT -1 DB", { 608, 480, 264, 24 }, 9.5f);
    screen ({ 608, 508, 264, 26 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
    { g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawFittedText ("THE CHAIN: GATE, DE-ESSER, THEN LIMITER", r.reduced (6.0f, 2.0f).toNearestInt(), juce::Justification::centredLeft, 1); });

    //==========================================================================
    // PAGE 2 (EXTRAS). The glass: the loudness in and out over the last 12 s, with what the gate listens to (High-pass, Low-pass, Hysteresis) down the left
    // and the de-esser's Attack, the Click Sens. and the LFE down the right. Cards: how the gate answers a level, how the de-esser does, each channel.
    beginPage (1);
    {
        const juce::Rectangle<int> G (30, 72, 840, 198);
        panel ({ 20, 64, 860, 214 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawHistory (g, pad); });
        valueCell (cellRect (G, false, 0), "GATE HEARS ABOVE", pGScHP);
        valueCell (cellRect (G, false, 1), "GATE HEARS BELOW", pGScLP);
        valueCell (cellRect (G, false, 2), "HYSTERESIS", pGHyst);
        valueCell (cellRect (G, true, 0), "DE-ESS ATTACK", pDAtk);
        valueCell (cellRect (G, true, 1), "CLICK SENS.", pClick);
        toggleCell (cellRect (G, true, 2), "GATE THE LFE", pDynLfe);
    }
    card ({ 20, 286, 280, 254 }, "HOW THE GATE ANSWERS");
    screen ({ 28, 306, 264, 226 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawGateCurve (g, r); });
    card ({ 308, 286, 284, 254 }, "HOW THE DE-ESSER ANSWERS");
    screen ({ 316, 306, 268, 226 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawDeCurve (g, r); });
    screen ({ 600, 286, 280, 254 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawChannels (g, r); });
    beginPage (0);
    enable3D (WardenAssets::getNamedResource, "Warden");                       // the 3D look (a test, off by default): plates for every page in Assets/
}
