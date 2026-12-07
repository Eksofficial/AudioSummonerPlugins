#include "AnvilEditor.h"
#include <algorithm>
#include <cmath>

using namespace anv;
using namespace sk::con;

juce::AudioProcessorEditor* AnvilTraits::createEditor (sk::SkProcessorBase& p)
{
    sk::con::crt = true;
    setColours (juce::Colour (0xffffc890), juce::Colour (0xffff8a3a), juce::Colour (0xff1c1410), juce::Colour (0xfffbeee0), juce::Colour (0xffb09a88));
    skc::grimoireAccent() = { juce::Colour (0xffffc890), juce::Colour (0xffffe0c0), juce::Colour (0xffd8d2c4), juce::Colour (0xffff9a4a) };
    auto content = std::make_unique<AnvilConsole> (static_cast<AnvilProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), AnvilConsole::kW, AnvilConsole::kH, 0.7f);
}

juce::Colour AnvilConsole::bandColour (int i)
{
    static const juce::uint32 c[4] = { 0xffff5a3a, 0xffffa83a, 0xffd8e060, 0xff6fd0ff };
    return juce::Colour (c[juce::jlimit (0, 3, i)]);
}

//==============================================================================
void AnvilConsole::drawScope (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto a = r.reduced (12.0f, 26.0f).withTrimmedRight (150.0f).withTrimmedBottom (6.0f);
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> BANDS . GAIN OVER TIME", r.withHeight (24.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const float range = juce::jmax (3.0f, typed.getParam (pRange));
    // grid
    g.setColour (kTextDim.withAlpha (0.25f));
    for (int k = -2; k <= 2; ++k) { const float y = a.getCentreY() - k * a.getHeight() * 0.25f; g.drawHorizontalLine ((int) y, a.getX(), a.getRight()); }
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("+" + juce::String (range, 0) + " dB", juce::Rectangle<float> (a.getX() + 2, a.getY(), 60, 10), juce::Justification::left, false);
    g.drawText ("-" + juce::String (range, 0) + " dB", juce::Rectangle<float> (a.getX() + 2, a.getBottom() - 10, 60, 10), juce::Justification::left, false);
    // a band's hit as a glow under its line, then the gain line
    const float dx = a.getWidth() / (float) (kHist - 1);
    for (int b = 0; b < 4; ++b)
    {
        const auto col = bandColour (b);
        juce::Path line;
        for (int i = 0; i < kHist; ++i)
        {
            const int h = (histPos + i) % kHist;
            const float y = a.getCentreY() - juce::jlimit (-1.0f, 1.0f, histG[b][h] / range) * a.getHeight() * 0.5f;
            const float x = a.getX() + i * dx;
            if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
            if (histH[b][h] > 0.15f) { g.setColour (col.withAlpha (0.10f * histH[b][h])); g.fillRect (x, a.getY(), dx + 0.5f, a.getHeight()); }
        }
        g.setColour (col.withAlpha (0.9f)); g.strokePath (line, juce::PathStrokeType (1.6f));
    }
    // the bars on the right: each band's level, its drive, its name
    const auto bars = r.withTrimmedLeft (r.getWidth() - 140.0f).reduced (8.0f, 26.0f).withTrimmedBottom (6.0f);
    for (int b = 0; b < 4; ++b)
    {
        const float w = bars.getWidth() / 4.0f, x = bars.getX() + b * w + 4.0f, h = bars.getHeight() - 16.0f;
        const float lv = haveView ? view.level[(size_t) b] : 0.0f, dr = haveView ? view.drive[(size_t) b] : 0.0f;
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (x, bars.getY(), w - 8.0f, h);
        g.setColour (bandColour (b)); g.fillRect (x, bars.getY() + h * (1.0f - lv), w - 8.0f, h * lv);
        g.setColour (kText.withAlpha (0.9f)); g.fillRect (x - 2.0f, bars.getY() + h * (1.0f - juce::jlimit (0.0f, 1.0f, dr)) - 1.0f, w - 4.0f, 2.0f);
        g.setColour (kTextDim); g.setFont (mono (8.0f));
        g.drawText ((b == 0 ? "L" : b == 1 ? "LM" : b == 2 ? "HM" : "H"), juce::Rectangle<float> (x - 4.0f, bars.getBottom() - 14.0f, w, 12.0f), juce::Justification::centred, false);
    }
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("BAND LEVEL / DRIVE", bars.withHeight (10.0f).translated (0.0f, -12.0f), juce::Justification::centred, false);
}

void AnvilConsole::drawMini (juce::Graphics& g, juce::Rectangle<float> r, int b)
{
    const auto a = r.reduced (8.0f, 6.0f);
    const float gdb = haveView ? view.gainDb[(size_t) b] : 0.0f, hit = haveView ? view.hit[(size_t) b] : 0.0f, range = juce::jmax (3.0f, typed.getParam (pRange));
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRect (a.withHeight (8.0f));
    const float mid = a.getCentreX(), u = juce::jlimit (-1.0f, 1.0f, gdb / range) * a.getWidth() * 0.5f;
    g.setColour (bandColour (b).withAlpha (0.9f)); g.fillRect (u >= 0 ? mid : mid + u, a.getY(), std::abs (u), 8.0f);
    g.setColour (kTextDim); g.fillRect (mid - 0.5f, a.getY() - 1.0f, 1.0f, 10.0f);
    g.setFont (mono (8.5f)); g.setColour (kText);
    g.drawText (juce::String (gdb, 1) + " dB", a.withTrimmedTop (11.0f).withWidth (a.getWidth() * 0.5f), juce::Justification::centredLeft, false);
    g.setColour (hit > 0.3f ? (dark ? sk::slate::emberHi : kLit) : kTextDim);
    g.drawText (hit > 0.3f ? "HIT" : "BODY", a.withTrimmedTop (11.0f).withTrimmedLeft (a.getWidth() * 0.5f), juce::Justification::centredRight, false);
}

void AnvilConsole::drawSurround (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int sl = haveView ? view.slots : 2;
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    g.drawText (sl >= 6 ? "SURROUND TRACK:" : "STEREO TRACK:", r.reduced (10.0f, 6.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
    g.setColour (kText); g.setFont (mono (9.5f));
    g.drawFittedText (sl >= 6
        ? "The shaper runs on every channel. Centre Amount and Rear Amount say how much of the shaping the centre and the surrounds get (0 leaves them alone). The LFE passes untouched unless Shape the LFE is on."
        : "On a 5.1 or 7.1 track, Centre Amount and Rear Amount set how much of the shaping the centre and the surround channels get. On a stereo track they do nothing.\n\nDelta Listen plays what the shaper adds or takes away.",
        r.reduced (10.0f, 6.0f).withTrimmedTop (20.0f).toNearestInt(), juce::Justification::topLeft, 9);
}

//==============================================================================
sk::con::Key* AnvilConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { const int n = typed.info (param).numChoices; if (n > 0) typed.setParamFromUi (param, (float) ((juce::roundToInt (typed.getParam (param)) + 1) % n)); }, typed.paramHelp (param) + " Click to change.");
    cycles.push_back ({ k, param }); return k;
}

void AnvilConsole::tick()
{
    if (typed.copyView (view))
    {
        haveView = true;
        for (int b = 0; b < 4; ++b) { histG[b][histPos] = view.gainDb[(size_t) b]; histH[b][histPos] = view.hit[(size_t) b]; }
        histPos = (histPos + 1) % kHist;
    }
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}

AnvilConsole::AnvilConsole (AnvilProcessor& p) : Console (p, "Anvil", "Transient shaper . saturator", kW, kH), typed (p)
{
    panel ({ 20, 64, 860, 190 });
    for (int i = 0; i < 4; ++i) panel ({ (float) (20 + i * 218), 262, 206, 262 });
    panel ({ 20, 532, 860, 100 });
    screen ({ 28, 72, 844, 174 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawScope (g, r); });
    for (int i = 0; i < 4; ++i)
    {
        const int x = 20 + i * 218;
        label (juce::String (kBandNames[i]), { (float) x + 12.0f, 267.0f, 120.0f, 14.0f });
        dial (pAtk0 + i, "Attack",  { x + 4, 284, 98, 94 });  dial (pSus0 + i, "Sustain", { x + 104, 284, 98, 94 });
        dial (pDrv0 + i, "Drive",   { x + 4, 382, 98, 94 });  dial (pLvl0 + i, "Level",   { x + 104, 382, 98, 94 });
        screen ({ x + 6, 482, 194, 36 }, [this, i] (juce::Graphics& g, juce::Rectangle<float> r) { drawMini (g, r, i); });
    }
    {
        const int ps[7] = { pX1, pX2, pX3, pSpeed, pMix, pOutput, pCeiling };
        const char* nm[7] = { "Low / Low Mid", "Low Mid / High Mid", "High Mid / High", "Speed", "Mix", "Output", "Ceiling" };
        for (int i = 0; i < 7; ++i) dial (ps[i], nm[i], { 28 + i * 122, 536, 112, 94 });
    }

    //==========================================================================
    // PAGE 2: the bands' saturators, solo, mute, depth; the followers; the saturator's place; the surround
    beginPage (1);
    panel ({ 20, 64, 860, 180 }); panel ({ 20, 254, 430, 190 }); panel ({ 458, 254, 422, 190 }); panel ({ 20, 454, 860, 176 });
    label ("THE BANDS", { 34, 69, 200, 14 }); label ("THE FOLLOWERS", { 34, 259, 200, 14 }); label ("THE SATURATOR", { 472, 259, 200, 14 }); label ("SURROUND AND LISTEN", { 34, 459, 260, 14 });
    for (int i = 0; i < 4; ++i)
    {
        const int x = 28 + i * 214;
        label (juce::String (kBandNames[i]), { (float) x + 2.0f, 86.0f, 100.0f, 12.0f }, true);
        cycleKey (pType0 + i, { x, 100, 204, 26 });
        toggleKey (pSolo0 + i, "SOLO", { x, 130, 100, 26 }, 10.0f); toggleKey (pMute0 + i, "MUTE", { x + 104, 130, 100, 26 }, 10.0f);
        dial (pDepth0 + i, "Depth", { x + 52, 158, 100, 84 });
    }
    dial (pRange, "Range", { 28, 280, 100, 94 }); dial (pFloor, "Floor", { 132, 280, 100, 94 }); dial (pFast, "Fast", { 236, 280, 100, 94 }); dial (pSlow, "Slow", { 340, 280, 100, 94 });
    cycleKey (pStMode, { 28, 384, 200, 28 });
    {
        auto* n = screen ({ 236, 384, 206, 52 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Range is the most a dial moves a band. Floor stops Sustain lifting the quiet. Fast and Slow set the two followers the hit is found between.", r.reduced (8.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 5); }); (void) n;
    }
    cycleKey (pSatPos, { 466, 280, 406, 28 });
    dial (pHitSat, "Hit Sat", { 466, 316, 100, 94 }); dial (pSatMix, "Sat Blend", { 570, 316, 100, 94 });
    toggleKey (pOver, "OVERSAMPLE 2X", { 684, 330, 180, 34 }, 11.0f);
    {
        auto* n = screen ({ 684, 370, 188, 66 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Hit Sat: positive drives the hit and eases off in the tail, negative does the reverse. Oversampling keeps the new highs from folding back.", r.reduced (8.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 6); }); (void) n;
    }
    dial (pCentre, "Centre", { 28, 480, 100, 94 }); dial (pRear, "Rear", { 132, 480, 100, 94 });
    toggleKey (pLfe, "SHAPE THE LFE", { 250, 490, 200, 34 }, 11.0f); toggleKey (pDelta, "DELTA LISTEN", { 250, 532, 200, 34 }, 11.0f);
    screen ({ 470, 476, 402, 148 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSurround (g, r); });
    beginPage (0);
}
