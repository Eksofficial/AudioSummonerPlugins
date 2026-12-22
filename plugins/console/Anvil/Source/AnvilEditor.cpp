#include "AnvilEditor.h"
#include "AnvilAssets.h"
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
    const float gx = 64.0f, gy = 44.0f, cw = 66.0f, ch = kCellH;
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
        const float rad = (8.0f + age * (34.0f + 40.0f * in)) * juce::jlimit (0.5f, 1.0f, r.getHeight() / 250.0f), al = juce::jlimit (0.0f, 1.0f, 1.0f - age);
        g.setColour (bandColour (age < 0.4f ? 0 : 1).withAlpha (al * 0.8f)); g.drawEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 1.0f + 2.5f * al * (0.3f + in));
    }
    g.setColour (bandColour (0)); g.fillEllipse (c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f);
    g.setColour (kText); g.setFont (mono (10.0f));
    const int w = haveView ? view.weapon : 0;
    g.drawText (juce::String (kWeaponNames[juce::jlimit (0, 5, w)]).toUpperCase() + "  " + juce::String (juce::roundToInt (in * 100.0f)) + "%", juce::Rectangle<float> (c.x - 80.0f, a.getBottom() - 12.0f, 160.0f, 14.0f), juce::Justification::centred, false);
}

//==============================================================================
// the saturator picker (opened from a band's saturator key): the six saturators with a picture of each curve, and a larger picture and a line about the one chosen or under the mouse
namespace
{
    struct SatPicker : juce::Component
    {
        std::function<int()> current; std::function<float()> drive; std::function<void (int)> onPick; std::function<juce::Colour()> colour;
        int hover = -1;
        static constexpr int cols = 3, cw = 128, chh = 104;
        static juce::Rectangle<float> cell (int i) { return { (float) ((i % cols) * cw + 2), (float) ((i / cols) * chh + 2), (float) cw - 4, (float) chh - 4 }; }
        static void curvePath (juce::Path& p, int type, float d, juce::Rectangle<float> a)
        {
            for (int i = 0; i <= 96; ++i)
            {
                const double u = -1.0 + 2.0 * i / 96.0, y = anv::Dsp::curveAt (type, u * 0.5, (double) d) * 2.0;
                const float x = a.getX() + a.getWidth() * (float) i / 96.0f, yy = a.getCentreY() - (float) std::clamp (y, -1.15, 1.15) / 1.15f * a.getHeight() * 0.5f;
                if (i == 0) p.startNewSubPath (x, yy); else p.lineTo (x, yy);
            }
        }
        static void axes (juce::Graphics& g, juce::Rectangle<float> a)
        {
            g.setColour (kTextDim.withAlpha (0.3f)); g.drawVerticalLine ((int) a.getCentreX(), a.getY(), a.getBottom()); g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
            g.drawLine (a.getX(), a.getBottom(), a.getRight(), a.getY(), 0.6f);
        }
        void paint (juce::Graphics& g) override
        {
            const int cur = current ? current() : 0, shown = hover >= 0 ? hover : cur;
            const auto bc = colour ? colour() : kLit;
            for (int i = 0; i < anv::kTypes; ++i)
            {
                const auto c = cell (i);
                g.setColour (kScreen); g.fillRoundedRectangle (c, 4.0f);
                g.setColour (i == cur ? bc : (i == hover ? kTextDim : kTextDim.withAlpha (0.25f))); g.drawRoundedRectangle (c, 4.0f, i == cur ? 2.0f : 1.0f);
                const auto a = c.reduced (12.0f, 6.0f).withTrimmedBottom (16.0f);
                axes (g, a);
                juce::Path p; curvePath (p, i, 0.5f, a);
                g.setColour (i == cur ? bc : kText); g.strokePath (p, juce::PathStrokeType (1.6f));
                g.setColour (i == cur ? bc : kTextDim); g.setFont (mono (9.0f));
                g.drawText (juce::String (anv::kTypeNames[i]).toUpperCase(), c.withTrimmedTop (c.getHeight() - 16.0f), juce::Justification::centred, true);
            }
            const auto big = juce::Rectangle<float> (392.0f, 2.0f, 186.0f, 128.0f);
            g.setColour (kScreen); g.fillRoundedRectangle (big, 5.0f);
            const auto a = big.reduced (14.0f, 14.0f);
            axes (g, a);
            const float d = juce::jmax (0.25f, drive ? drive() : 0.5f);
            juce::Path p; curvePath (p, shown, d, a);
            g.setColour (bc); g.strokePath (p, juce::PathStrokeType (2.0f));
            g.setColour (kTextDim); g.setFont (mono (7.5f));
            g.drawText ("OUT AT " + juce::String (juce::roundToInt (d * 100.0f)) + "% DRIVE", big.reduced (6.0f, 3.0f).withHeight (10.0f), juce::Justification::left, false);
            g.setColour (kInk); g.setFont (mono (10.0f)); g.drawText (juce::String (anv::kTypeNames[shown]).toUpperCase() + (shown == cur ? "  (CHOSEN)" : ""), juce::Rectangle<float> (392.0f, 136.0f, 186.0f, 14.0f), juce::Justification::centredLeft, true);
            g.setColour (kInkDim); g.setFont (mono (8.0f, false));
            g.drawFittedText (anv::kTypeInfo[shown], juce::Rectangle<int> (392, 154, 186, 60), juce::Justification::topLeft, 6);
        }
        int cellAt (juce::Point<int> pt) const { for (int i = 0; i < anv::kTypes; ++i) if (cell (i).contains (pt.toFloat())) return i; return -1; }
        void mouseMove (const juce::MouseEvent& e) override { const int h = cellAt (e.getPosition()); if (h != hover) { hover = h; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { const int i = cellAt (e.getPosition()); if (i >= 0 && onPick) { onPick (i); repaint(); } }
    };
}

//==============================================================================
sk::con::Key* AnvilConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); markChoice (k, param); return k;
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
        float m8[8]; const int mask = typed.copyMeters (m8); float w8[8]; typed.copyWetMeters (w8); meters.update (m8, mask, w8);
        for (auto& a : ripples) a += 1.0f / 30.0f / 1.1f;
        ripples.erase (std::remove_if (ripples.begin(), ripples.end(), [] (float a) { return a > 1.0f; }), ripples.end());
        if (msgTicks > 0) --msgTicks;
        if (getPage() == 2) repaint();
    }
    if (listening)
    {
        const float sec = haveView && view.analysing ? view.anaSec : 0.0f;       // the first views after the press may still be the last listening's
        // the engine was restarted while it listened (Lock Randomness at a play start, a new sample rate): ask again, or the key would stay stuck
        if (haveView && view.analysing) lostTicks = 0;
        else if (++lostTicks >= 15) { typed.sendCommand (Dsp::cmdAnalyse); lostTicks = 0; }
        if (sec >= 10.0f) autoFinish();
    }
    else if (autoShow > 0) --autoShow;
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}

// AUTO PLACE: the first press starts listening to the input (play the sound); the next press, or ten seconds of sound heard, places the three crossovers.
void AnvilConsole::autoPress()
{
    if (! listening) { typed.sendCommand (Dsp::cmdAnalyse); listening = true; lostTicks = 0; view.analysing = false; view.anaSec = 0.0f; return; }
    if (! haveView || ! view.analysing || view.anaSec < 0.5f) { autoText = "PLAY IT"; autoShow = 90; return; }
    autoFinish();
}

void AnvilConsole::autoFinish()
{
    typed.sendCommand (Dsp::cmdStopAnalyse); listening = false;
    const auto pl = Dsp::autoPlace (view.spec.data());
    if (! pl.ok) { autoText = "NOTHING HEARD"; autoShow = 90; return; }
    typed.setParamFromUi (pX1, pl.x[0]); typed.setParamFromUi (pX2, pl.x[1]); typed.setParamFromUi (pX3, pl.x[2]);
    autoText = "PLACED"; autoShow = 150;
}

// the four saturators: each band's curve at the Drive set, in the band's colour
void AnvilConsole::drawCurves (juce::Graphics& g, juce::Rectangle<float> r)
{
    sk::game::title (g, r, "THE FOUR SATURATORS . CURVES AT THE DRIVE SET");
    const auto a = r.reduced (14.0f, 0.0f).withTrimmedTop (30.0f).withTrimmedBottom (10.0f).withWidth (juce::jmin (r.getHeight() - 40.0f, r.getWidth() * 0.4f));
    g.setColour (kTextDim.withAlpha (0.3f)); g.drawVerticalLine ((int) a.getCentreX(), a.getY(), a.getBottom()); g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
    g.drawLine (a.getX(), a.getBottom(), a.getRight(), a.getY(), 0.6f);
    for (int b = 0; b < 4; ++b)
    {
        const int ty = juce::roundToInt (typed.getParam (pType0 + b)); const double d = typed.getParam (pDrv0 + b) * 0.01 * typed.getParam (pDepth0 + b) * 0.01;
        juce::Path p;
        for (int i = 0; i <= 80; ++i)
        {
            const double u = -1.0 + 2.0 * i / 80.0, y = d < 1.0e-4 ? u : anv::Dsp::curveAt (ty, u * 0.5, d) * 2.0;
            const float x = a.getX() + a.getWidth() * (float) i / 80.0f, yy = a.getCentreY() - (float) std::clamp (y, -1.15, 1.15) / 1.15f * a.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath (x, yy); else p.lineTo (x, yy);
        }
        g.setColour (bandColour (b).withAlpha (0.9f)); g.strokePath (p, juce::PathStrokeType (1.6f));
        const auto row = juce::Rectangle<float> (a.getRight() + 18.0f, a.getY() + 4.0f + (float) b * 30.0f, r.getRight() - a.getRight() - 30.0f, 22.0f);
        g.setColour (bandColour (b)); g.fillRect (row.getX(), row.getCentreY() - 1.0f, 14.0f, 3.0f);
        g.setFont (mono (9.0f)); g.drawText (juce::String (kBandNames[b]).toUpperCase(), row.withTrimmedLeft (20.0f), juce::Justification::centredLeft, false);
        g.setColour (kText); g.drawText (juce::String (kTypeNames[juce::jlimit (0, kTypes - 1, ty)]).toUpperCase() + "  " + juce::String (juce::roundToInt (d * 100.0)) + "%", row, juce::Justification::centredRight, false);
    }
}

AnvilConsole::AnvilConsole (AnvilProcessor& p) : Console (p, "Anvil", "Transient shaper . saturator", kW, kH), typed (p)
{
    footFaders (pMix, pOutput);

    //==========================================================================
    // MAIN. The glass: the crossovers | Auto Place, Speed, Ceiling; every band's gain over time in the middle. Under it the four bands.
    {
        const juce::Rectangle<int> G (30, 72, 840, 264);
        panel ({ 20, 64, 860, 280 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawScope (g, pad.reduced (4.0f, 2.0f)); });
        valueCell (cellRect (G, false, 0), "LOW / LOW MID", pX1);
        valueCell (cellRect (G, false, 1), "LM / HIGH MID", pX2);
        valueCell (cellRect (G, false, 2), "HM / HIGH", pX3);
        actionCell (cellRect (G, true, 0), "AUTO PLACE",
                    [this] { if (listening) return juce::String (haveView && view.analysing ? view.anaSec : 0.0f, 1) + " S"; return autoShow > 0 ? autoText : juce::String ("PLACE"); },
                    [this] { return juce::String (listening ? "CLICK WHEN DONE" : "CLICK TO LISTEN"); }, [this] { return listening; }, [this] { autoPress(); },
                    "Places the three crossovers for you. Press it, play the sound for a few seconds (drums, a loop, a phrase), then press it again (or wait ten seconds of sound): the crossovers are set where the sound's spectrum splits into four parts, in a quiet spot where there is one.");
        valueCell (cellRect (G, true, 1), "SPEED", pSpeed);
        valueCell (cellRect (G, true, 2), "CEILING", pCeiling);
    }
    // the saturator picker: one popover, for the band whose key opened it
    const int satPop = popPanel ("SATURATOR", "Click a saturator to choose it for this band. The small picture is its curve at 50 % drive: the wave goes in along the bottom and comes out along the side. Click outside to close.", 600, 262, { 150, 200 });
    picker = std::make_unique<SatPicker>();
    {
        auto* mp = static_cast<SatPicker*> (picker.get());
        mp->current = [this] { return juce::roundToInt (typed.getParam (pType0 + pickTarget)); };
        mp->drive = [this] { return typed.getParam (pDrv0 + pickTarget) * 0.01f; };
        mp->onPick = [this] (int i) { typed.setParamFromUi (pType0 + pickTarget, (float) i); };
        mp->colour = [this] { return bandColour (pickTarget); };
        mp->setBounds (10, 28, 584, 220);
        popPanels[(size_t) satPop]->addAndMakeVisible (*mp);
    }
    // the four bands, one card each
    for (int i = 0; i < 4; ++i)
    {
        const int x = 20 + i * 217, w = 209;
        card ({ (float) x, 352.0f, (float) w, 188.0f }, juce::String (kBandNames[i]));
        toggleKey (pSolo0 + i, "S", { x + w - 66, 356, 28, 16 }, 8.5f);
        toggleKey (pMute0 + i, "M", { x + w - 34, 356, 28, 16 }, 8.5f);
        auto* satKey = key ({}, { x + 8, 376, w - 16, 22 }, 9.5f, [] { return false; }, [this, i, satPop] { pickTarget = i; openPop (satPop); }, typed.paramHelp (pType0 + i));
        cycles.push_back ({ satKey, pType0 + i }); markChoice (satKey, pType0 + i);
        const int dw = (w - 12) / 4;
        dial (pAtk0 + i, "Attack", { x + 6, 402, dw, 80 }); dial (pSus0 + i, "Sustain", { x + 6 + dw, 402, dw, 80 });
        dial (pLvl0 + i, "Level", { x + 6 + 2 * dw, 402, dw, 80 }); dial (pDepth0 + i, "Depth", { x + 6 + 3 * dw, 402, dw, 80 });
        auto* f = fader (pDrv0 + i, "DRIVE", { x + 8, 484, w - 16, 22 }, 46.0f); f->pillW = 54.0f;
        screen ({ x + 6, 508, w - 12, 28 }, [this, i] (juce::Graphics& g, juce::Rectangle<float> r) { drawMini (g, r, i); });
    }

    //==========================================================================
    // PAGE 2: EXTRAS. The glass: where the saturator sits, Hit Sat, Sat Blend | Stereo, Oversample, Delta Listen; the four curves and the bands.
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    beginPage (1);
    {
        const juce::Rectangle<int> G (30, 72, 840, 264);
        const int split = 480;
        panel ({ 20, 64, 860, 280 });
        glass (G, [this, G, split] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            const float sx = (float) (split - G.getX());
            drawCurves (g, pad.withRight (sx).reduced (2.0f, 2.0f));
            g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect (sx, pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f);
            drawScope (g, pad.withLeft (sx + 1.0f).reduced (2.0f, 2.0f));
        });
        choiceCell (cellRect (G, false, 0), "SAT SITS", pSatPos);
        valueCell (cellRect (G, false, 1), "HIT SAT", pHitSat);
        valueCell (cellRect (G, false, 2), "SAT BLEND", pSatMix);
        choiceCell (cellRect (G, true, 0), "STEREO", pStMode);
        toggleCell (cellRect (G, true, 1), "OVERSAMPLE", pOver, "4X", "OFF");
        toggleCell (cellRect (G, true, 2), "DELTA LISTEN", pDelta);
    }
    card ({ 20, 352, 452, 188 }, "THE FOLLOWERS", "HOW EACH BAND HEARS A HIT");
    dial (pRange, "Range", { 30, 378, 108, 112 }); dial (pFloor, "Floor", { 138, 378, 108, 112 }); dial (pFast, "Fast", { 246, 378, 108, 112 }); dial (pSlow, "Slow", { 354, 378, 108, 112 });
    card ({ 480, 352, 400, 188 }, "SURROUND", "5.1 AND 7.1 TRACKS");
    dial (pCentre, "Centre", { 492, 378, 108, 112 }); dial (pRear, "Rear", { 600, 378, 108, 112 });
    toggleKey (pLfe, "SHAPE THE LFE", { 720, 412, 148, 34 }, 10.0f);

    //==========================================================================
    // PAGE 3: GAME. One Intensity for the whole hit: the band, the Intensity map on the glass, the hit rate and the output meters
    beginPage (2);
    gameBand (pIntens, "Intensity");                                              // the game dial, THE GAME SENDS, Distance (SkGameBand.h)
    {
        const juce::Rectangle<int> G (30, 206, 840, 190);
        const juce::Rectangle<int> map (40, 208, 720, 186);
        panel ({ 20, 198, 860, 206 });
        glass (G, [this, G, map] (juce::Graphics& g, juce::Rectangle<float>) { drawMap (g, (map - G.getPosition()).toFloat()); }, false, true);
        choiceCell (cellRect (G, true, 0, 2), "WEAPON", pWeapon);
        valueCell (cellRect (G, true, 1, 2), "BUSY MIX", pBusy);
        gridTouch.setBounds (map.getX() + 64, map.getY() + 44, 264, (int) (kCellH * 4));
        auto cellAt = [] (juce::Point<float> p) { return juce::jlimit (0, 3, (int) (p.y / kCellH)) * 4 + juce::jlimit (0, 3, (int) (p.x / 66.0f)); };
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
    card ({ 20, 412, 560, 128 }, {});
    screen ({ 28, 420, 544, 114 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRate (g, r); });
    card ({ 588, 412, 292, 128 }, "EVERY SPEAKER");
    screen ({ 596, 430, 276, 104 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::drawMeters (g, r.reduced (6.0f, 4.0f), meters); });
    beginPage (0);
    enable3D (AnvilAssets::getNamedResource, "Anvil");                       // the 3D look (a test, off by default): plates for every page in Assets/
}
