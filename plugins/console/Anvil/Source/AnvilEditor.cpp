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
    const bool small = r.getHeight() < 140.0f;                       // the compact shared graph on the other pages
    const float top = small ? 16.0f : 26.0f;
    const auto a = r.reduced (12.0f, top).withTrimmedRight (small ? 120.0f : 150.0f).withTrimmedBottom (small ? 4.0f : 6.0f);
    g.setColour (kText); g.setFont (mono (small ? 9.5f : 11.0f));
    g.drawText (">> BANDS . GAIN OVER TIME", r.withHeight (top - 2.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const float range = juce::jmax (3.0f, typed.getParam (pRange));
    // grid
    g.setColour (kTextDim.withAlpha (0.25f));
    for (int k = -2; k <= 2; ++k) { const float y = a.getCentreY() - k * a.getHeight() * 0.25f; g.drawHorizontalLine ((int) y, a.getX(), a.getRight()); }
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("+" + juce::String (range, 0) + " dB", juce::Rectangle<float> (a.getX() + 2, a.getY(), 60, 10), juce::Justification::left, false);
    if (! small) g.drawText ("-" + juce::String (range, 0) + " dB", juce::Rectangle<float> (a.getX() + 2, a.getBottom() - 10, 60, 10), juce::Justification::left, false);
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
    const auto bars = r.withTrimmedLeft (r.getWidth() - (small ? 110.0f : 140.0f)).reduced (8.0f, small ? 24.0f : 26.0f).withTrimmedBottom (small ? 4.0f : 6.0f);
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
    g.drawText (small ? "LEVEL / DRIVE" : "BAND LEVEL / DRIVE", bars.withHeight (10.0f).translated (0.0f, small ? -11.0f : -12.0f), juce::Justification::centred, false);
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
// PAGE 3: the Intensity map, the hit rate, the output meters
float AnvilConsole::cellValue (int t, int b) const
{
    const int w = juce::roundToInt (typed.getParam (pWeapon));
    return w > 0 ? kWeaponGrid[juce::jlimit (0, 5, w)][t * 4 + b] : typed.getParam (pIgA0 + t * 4 + b);
}

void AnvilConsole::drawMap (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "INTENSITY MAP . WHAT A HEAVIER HIT DOES");
    static const char* rows[4] = { "ATTACK", "SUSTAIN", "DRIVE", "LEVEL" };
    const float gx = 64.0f, gy = 44.0f, cw = 66.0f, ch = 46.0f;
    const float in = haveView ? view.intens : 0.0f, t = now();
    g.setFont (mono (8.5f));
    for (int b = 0; b < 4; ++b)
    {
        g.setColour (bandColour (b));
        g.drawText (juce::String (kBandNames[b]).replace (" ", ""), juce::Rectangle<float> (r.getX() + gx + b * cw, r.getY() + 26.0f, cw, 14.0f), juce::Justification::centred, false);
    }
    for (int row = 0; row < 4; ++row)
    {
        g.setColour (kTextDim); g.drawText (rows[row], juce::Rectangle<float> (r.getX() + 6.0f, r.getY() + gy + row * ch, 56.0f, ch), juce::Justification::centredLeft, false);
        for (int b = 0; b < 4; ++b)
        {
            const auto c = juce::Rectangle<float> (r.getX() + gx + b * cw + 2.0f, r.getY() + gy + row * ch + 2.0f, cw - 4.0f, ch - 4.0f);
            const float v = cellValue (row, b) * 0.01f;
            g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (c, 3.0f);
            // the cell's full value as a bar from the middle, and how much of it Intensity has applied as a brighter bar
            const float mid = c.getCentreX(), half = c.getWidth() * 0.5f - 3.0f;
            g.setColour (bandColour (b).withAlpha (0.28f)); g.fillRect (v >= 0 ? mid : mid + v * half, c.getY() + 6.0f, std::abs (v) * half, c.getHeight() - 20.0f);
            g.setColour (bandColour (b).withAlpha (0.95f)); g.fillRect (v >= 0 ? mid : mid + v * half * in, c.getY() + 6.0f, std::abs (v) * half * in, c.getHeight() - 20.0f);
            g.setColour (kTextDim); g.fillRect (mid - 0.5f, c.getY() + 4.0f, 1.0f, c.getHeight() - 16.0f);
            g.setColour (kText); g.setFont (mono (8.5f));
            g.drawText (juce::String ((int) cellValue (row, b)), c.withTrimmedTop (c.getHeight() - 13.0f), juce::Justification::centred, false);
        }
    }
    // the right: the attack of each band against Intensity, with a cursor that breathes
    const auto pl = juce::Rectangle<float> (r.getX() + 348.0f, r.getY() + 44.0f, r.getWidth() - 362.0f, ch * 4 - 4.0f);
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText ("ATTACK BY INTENSITY", juce::Rectangle<float> (pl.getX() - 4.0f, r.getY() + 26.0f, pl.getWidth(), 14.0f), juce::Justification::centredLeft, false);
    g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (pl, 3.0f);
    grid (g, pl, 4, 4);
    for (int b = 0; b < 4; ++b)
    {
        const float base = typed.getParam (pAtk0 + b) * 0.01f, gr = cellValue (0, b) * 0.01f;
        curve (g, pl, [&] (float x) { return 0.5f + 0.5f * juce::jlimit (-1.0f, 1.0f, base + gr * x); }, bandColour (b));
        const float yv = 0.5f + 0.5f * juce::jlimit (-1.0f, 1.0f, base + gr * in);
        g.setColour (bandColour (b)); g.fillEllipse (pl.getX() + pl.getWidth() * in - 3.0f, pl.getBottom() - pl.getHeight() * yv - 3.0f, 6.0f, 6.0f);
    }
    g.setColour (kText.withAlpha (0.55f + 0.25f * std::sin (t * 5.0f))); g.fillRect (pl.getX() + pl.getWidth() * in - 0.5f, pl.getY(), 1.0f, pl.getHeight());
    g.setColour (kTextDim); g.drawText ("0", pl.withTop (pl.getBottom() + 1.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    g.drawText ("INTENSITY 100", pl.withTop (pl.getBottom() + 1.0f).withHeight (11.0f), juce::Justification::centredRight, false);
    if (msgTicks > 0) { g.setColour (kLit); g.drawText (msg, r.withTrimmedTop (r.getHeight() - 14.0f), juce::Justification::centred, false); }
}

void AnvilConsole::drawRate (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "THE HITS AND THE LOW END . LAST 12 S");
    const auto a = r.reduced (14.0f, 30.0f).withTrimmedRight (170.0f).withTrimmedBottom (14.0f);
    g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (a, 3.0f);
    grid (g, a, 6, 4);
    const float dx = a.getWidth() / (float) (kH3 - 1);
    juce::Path rate, tight;
    for (int i = 0; i < kH3; ++i)
    {
        const int h = (h3 + i) % kH3; const float x = a.getX() + i * dx;
        const float yr = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, rateHist[h]), yt = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, tightHist[h]);
        if (i == 0) { rate.startNewSubPath (x, yr); tight.startNewSubPath (x, yt); } else { rate.lineTo (x, yr); tight.lineTo (x, yt); }
        if (hitHist[h] > 0.5f) { g.setColour (bandColour (0).withAlpha (0.5f)); g.fillRect (x, a.getBottom() - 10.0f, 2.0f, 10.0f); }
    }
    juce::Path fill (rate); fill.lineTo (a.getRight(), a.getBottom()); fill.lineTo (a.getX(), a.getBottom()); fill.closeSubPath();
    g.setColour (bandColour (1).withAlpha (0.16f)); g.fillPath (fill);
    g.setColour (bandColour (1)); g.strokePath (rate, juce::PathStrokeType (1.5f));
    g.setColour (juce::Colour (0xffff6b5e)); g.strokePath (tight, juce::PathStrokeType (1.8f));
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText ("HITS PER 2 S (FILL)", a.withHeight (12.0f).translated (4.0f, 2.0f), juce::Justification::topLeft, false);
    g.setColour (juce::Colour (0xffff6b5e)); g.drawText ("LOW END SHORTENED (LINE)", a.withHeight (12.0f).translated (-4.0f, 2.0f), juce::Justification::topRight, false);
    g.setColour (kTextDim); g.drawText ("12 S AGO", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    g.drawText ("NOW", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredRight, false);
    // the impact: rings leave a hit, as wide as the Intensity says
    const auto c = juce::Point<float> (r.getRight() - 84.0f, a.getCentreY());
    const float in = haveView ? view.intens : 0.0f;
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText ("IMPACT", juce::Rectangle<float> (c.x - 70.0f, a.getY() - 2.0f, 140.0f, 12.0f), juce::Justification::centred, false);
    for (const float age : ripples)
    {
        const float rad = 8.0f + age * (34.0f + 40.0f * in), al = juce::jlimit (0.0f, 1.0f, 1.0f - age);
        g.setColour (bandColour (age < 0.4f ? 0 : 1).withAlpha (al * 0.8f)); g.drawEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 1.0f + 2.5f * al * (0.3f + in));
    }
    g.setColour (bandColour (0)); g.fillEllipse (c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f);
    g.setColour (kText); g.setFont (mono (10.0f));
    const int w = haveView ? view.weapon : 0;
    g.drawText (juce::String (kWeaponNames[juce::jlimit (0, 5, w)]).toUpperCase() + "  " + juce::String (juce::roundToInt (in * 100.0f)) + "%", juce::Rectangle<float> (c.x - 80.0f, a.getBottom() - 12.0f, 160.0f, 14.0f), juce::Justification::centred, false);
}

//==============================================================================
sk::con::Key* AnvilConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); return k;
}

void AnvilConsole::tick()
{
    if (typed.copyView (view))
    {
        haveView = true;
        for (int b = 0; b < 4; ++b) { histG[b][histPos] = view.gainDb[(size_t) b]; histH[b][histPos] = view.hit[(size_t) b]; }
        histPos = (histPos + 1) % kHist;
        const float hit = juce::jmax (view.hit[0], view.hit[1]);
        rateHist[h3] = view.rate / 10.0f; tightHist[h3] = view.busyNorm; hitHist[h3] = hit; h3 = (h3 + 1) % kH3;
        if (hit > 0.6f && ! hitWas) ripples.push_back (0.0f);
        hitWas = hit > 0.6f ? true : (hit < 0.3f ? false : hitWas);
    }
    {
        float m8[8]; const int mask = typed.copyMeters (m8); meters.update (m8, mask);
        for (auto& a : ripples) a += 1.0f / 30.0f / 1.1f;
        ripples.erase (std::remove_if (ripples.begin(), ripples.end(), [] (float a) { return a > 1.0f; }), ripples.end());
        if (msgTicks > 0) --msgTicks;
        if (getPage() == 2) repaint();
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
    auto* scopeScreen = screen ({ 28, 72, 844, 174 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawScope (g, r); });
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
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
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
    screen ({ 470, 476, 402, 98 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSurround (g, r); });
    key ("GAME >", { 470, 582, 402, 42 }, 12.0f, [] { return false; }, [this] { setPage (2); }, "Intensity, Weapon and Busy Mix: one hit that goes from light to heavy, with the map and the hit rate drawn.");

    //==========================================================================
    // PAGE 3: GAME. One Intensity for the whole hit, the map behind it, the hit rate and the output meters
    beginPage (2);
    panel ({ 20, 64, 560, 276 }); panel ({ 588, 64, 292, 276 }); panel ({ 20, 348, 560, 284 }); panel ({ 588, 348, 292, 284 });
    label ("THE INTENSITY MAP", { 34, 69, 260, 14 }); label ("WEAPON AND INTENSITY", { 602, 69, 260, 14 }); label ("THE HITS", { 34, 353, 260, 14 }); label ("OUTPUT", { 602, 353, 200, 14 });
    screen ({ 28, 88, 544, 246 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawMap (g, r); });
    {
        gridTouch.setBounds (28 + 64, 88 + 44, 264, 184);
        auto cellAt = [] (juce::Point<float> p) { return juce::jlimit (0, 3, (int) (p.y / 46.0f)) * 4 + juce::jlimit (0, 3, (int) (p.x / 66.0f)); };
        gridTouch.onDown = [this, cellAt] (juce::Point<float> p)
        {
            if (juce::roundToInt (typed.getParam (pWeapon)) != 0) { msg = "CHOOSE CUSTOM TO EDIT THE CELLS"; msgTicks = 60; return; }
            dragCell = cellAt (p); dragY0 = p.y; dragV0 = typed.getParam (pIgA0 + dragCell);
        };
        gridTouch.onDrag = [this] (juce::Point<float> p) { if (dragCell >= 0) typed.setParamFromUi (pIgA0 + dragCell, juce::jlimit (-100.0f, 100.0f, std::round (dragV0 + (dragY0 - p.y) * 1.5f))); };
        gridTouch.onUp = [this] { dragCell = -1; };
        gridTouch.onDouble = [this, cellAt] (juce::Point<float> p) { if (juce::roundToInt (typed.getParam (pWeapon)) == 0) { const int c = cellAt (p); typed.setParamFromUi (pIgA0 + c, typed.info (pIgA0 + c).def); } };
        gridTouch.setTooltip ("Drag a cell up or down: how far that band's Attack, Sustain, Drive or Level moves at Intensity 100. Double-click resets it. Custom map only.");
        addAndMakeVisible (gridTouch); reg (gridTouch);
    }
    cycleKey (pWeapon, { 596, 90, 276, 28 });
    dial (pIntens, "Intensity", { 596, 124, 136, 150 }); dial (pBusy, "Busy Mix", { 740, 124, 132, 150 });
    screen ({ 596, 282, 276, 50 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::note (g, r, "Intensity moves every band along the map. Busy Mix shortens the low tails when hits come fast. Both are one value for the game to drive."); });
    screen ({ 28, 372, 544, 252 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRate (g, r); });
    screen ({ 596, 372, 276, 208 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::title (g, r, "EVERY SPEAKER"); sk::game::drawMeters (g, r.withTrimmedTop (22.0f).reduced (6.0f, 4.0f), meters); });
    key ("< EXTRAS", { 596, 588, 276, 36 }, 11.0f, [] { return false; }, [this] { setPage (1); }, "Back to the extras page.");
    beginPage (0);

    // ---- the path strip above every page; the scope is the shared graph
    PathSetup ps;
    ps.splitY = 255; ps.stretch = { scopeScreen };
    ps.topDraw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawScope (g, r); };
    ps.inLevel = [this] { return haveView ? view.inLevel : 0.0f; };
    ps.blocks = [this] { return pathBlocks(); };
    pathStrip (std::move (ps));
}

// one line a block: name, two short values, on / off, the pages its controls are on
std::vector<sk::path::Block> AnvilConsole::pathBlocks() const
{
    using namespace sk::path;
    auto P = [this] (int i) { return typed.getParam (i); };
    auto pct = [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; };
    auto hz = [] (float v) { return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + "K" : juce::String (juce::roundToInt (v)); };
    bool shaped = false, driven = false;
    for (int i = 0; i < 4; ++i) { shaped = shaped || std::abs (P (pAtk0 + i)) > 0.5f || std::abs (P (pSus0 + i)) > 0.5f; driven = driven || P (pDrv0 + i) > 0.5f; }
    const int st = juce::jlimit (0, 2, juce::roundToInt (P (pStMode))), wp = juce::jlimit (0, 5, juce::roundToInt (P (pWeapon)));
    return {
        { "IN", "", "", true, 0, true },
        { "SPLIT", hz (P (pX1)) + " HZ", hz (P (pX2)) + "/" + hz (P (pX3)), true, pageMain | pageExtras },       // crossovers (main); each band's solo and mute (extras)
        { "SHAPE", "RNG " + juce::String (P (pRange), 0) + " DB", "FLOOR " + juce::String (juce::roundToInt (P (pFloor))), shaped, pageMain | pageExtras },
        { "FOLLOW", "SPD " + pct (P (pSpeed)), juce::String (P (pFast), 1) + "/" + juce::String (juce::roundToInt (P (pSlow))) + "MS", true, pageMain | pageExtras },
        { "SAT", juce::roundToInt (P (pSatPos)) == 0 ? juce::String ("BEFORE") : juce::String ("AFTER"), "HIT " + pct (P (pHitSat)), driven || std::abs (P (pHitSat)) > 0.5f, pageMain | pageExtras },
        { "STEREO", juce::String (kStModeNames[st]).toUpperCase().upToFirstOccurrenceOf (" ", false, false), "C" + juce::String (juce::roundToInt (P (pCentre))) + " R" + juce::String (juce::roundToInt (P (pRear))), true, pageExtras },
        { "INTENSITY", juce::String (kWeaponNames[wp]).toUpperCase(), pct (P (pIntens)), P (pIntens) > 0.5f, pageGame },
        { "BUSY", pct (P (pBusy)), "", P (pBusy) > 0.5f, pageGame },
        { "MIX", pct (P (pMix)), juce::String (P (pOutput), 1) + " DB", true, pageMain },
    };
}
