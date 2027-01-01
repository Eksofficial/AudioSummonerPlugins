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
// The band map under MAIN's graph (1.24.0: its three split lines drag): where it stands, given the rectangle drawScope draws in
juce::Rectangle<float> AnvilConsole::bandMapIn (juce::Rectangle<float> r)
{
    const auto a = r.reduced (12.0f, 26.0f).withTrimmedRight (150.0f).withTrimmedBottom (16.0f);
    return { a.getX(), a.getBottom() + 10.0f, a.getWidth(), 15.0f };
}

// the mouse on the band map: the nearest split line follows it sideways; a double-click puts that one back
class AnvilConsole::SplitDrag : public juce::Component, public juce::SettableTooltipClient
{
public:
    SplitDrag (AnvilConsole& o, juce::Rectangle<float> mapHere) : owner (o), map (mapHere)
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTooltip ("The four bands, low to high. Drag a line sideways to move a split; double-click a line to put it back.");
    }
    ~SplitDrag() override { end(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return;
        end(); held = nearest (e.position.x); prm = owner.typed.state->getParameter (owner.typed.info (pX1 + held).id);
        from = e.position.x - xOf (owner.typed.getParam (pX1 + held));
        if (std::abs (from) > 8.0f) from = 0.0f;                     // pressed beside the line: it comes to the mouse
        if (prm != nullptr) prm->beginChangeGesture();
        owner.splitHot = held; move (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { move (e); }
    void mouseUp (const juce::MouseEvent&) override { end(); }
    void mouseMove (const juce::MouseEvent& e) override { owner.splitHot = nearest (e.position.x); }
    void mouseExit (const juce::MouseEvent&) override { if (prm == nullptr) owner.splitHot = -1; }
    void mouseDoubleClick (const juce::MouseEvent& e) override { const int i = pX1 + nearest (e.position.x); owner.typed.setParamFromUi (i, owner.typed.info (i).def); }
private:
    float xOf (float hz) const { return map.getX() + map.getWidth() * (float) (std::log (juce::jlimit (20.0f, 20000.0f, hz) / 20.0f) / std::log (1000.0f)); }
    int nearest (float x) const
    {
        int best = 0;
        for (int i = 1; i < 3; ++i) if (std::abs (x - xOf (owner.typed.getParam (pX1 + i))) < std::abs (x - xOf (owner.typed.getParam (pX1 + best)))) best = i;
        return best;
    }
    void move (const juce::MouseEvent& e)
    {
        if (prm == nullptr) return;
        float hz = 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (e.position.x - from - map.getX()) / map.getWidth()));
        const auto& info = owner.typed.info (pX1 + held);            // a line stays in its own range and between its neighbours
        const float lo = juce::jmax (info.lo, held > 0 ? owner.typed.getParam (pX1 + held - 1) : info.lo);
        const float hi = juce::jmin (info.hi, held < 2 ? owner.typed.getParam (pX1 + held + 1) : info.hi);
        hz = juce::jlimit (lo, juce::jmax (lo, hi), hz);
        prm->setValueNotifyingHost (prm->convertTo0to1 (hz));
    }
    void end() { if (prm != nullptr) prm->endChangeGesture(); prm = nullptr; }
    AnvilConsole& owner; juce::Rectangle<float> map; juce::RangedAudioParameter* prm = nullptr; int held = 0; float from = 0.0f;
};

void AnvilConsole::drawScope (juce::Graphics& g, juce::Rectangle<float> r)
{
    const bool small = r.getHeight() < 140.0f;                       // the compact shared graph on the other pages
    const float top = small ? 16.0f : 26.0f;
    const bool bandMap = r.getWidth() > 500.0f;                      // MAIN's wide graph also shows where the crossovers fall
    const auto a = r.reduced (12.0f, top).withTrimmedRight (small ? 120.0f : 150.0f).withTrimmedBottom (bandMap ? 16.0f : (small ? 4.0f : 6.0f));
    g.setColour (kText); g.setFont (mono (small ? 9.5f : 11.0f));
    const bool deltaOn = typed.getParam (pDelta) > 0.5f, mixOff = ! deltaOn && typed.getParam (pMix) <= 0.0f;
    if (deltaOn || mixOff) g.setColour (dark ? sk::slate::emberHi : kLit);
    g.drawText (deltaOn ? (bandMap ? ">> YOU HEAR ONLY THE CHANGE (SWITCH IT OFF ON EXTRAS)" : ">> ONLY THE CHANGE") : mixOff ? (bandMap ? ">> MIX IS AT 0: YOU HEAR ONLY THE DRY SOUND" : ">> MIX IS AT 0") : (bandMap ? ">> HOW FAR EACH BAND IS TURNED UP OR DOWN" : ">> GAIN OVER TIME"), r.withHeight (top - 2.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    if (bandMap && lives.mapOn)      // the GAME page's Intensity moves these bands too, and their dials do not show it
    {
        g.setColour (kTextDim); g.setFont (mono (8.5f));
        g.drawText ("THE GAME PAGE ADDS: INTENSITY " + juce::String (juce::roundToInt (typed.getParam (pIntens))) + " %", r.withHeight (top - 2.0f).withRight (a.getRight()), juce::Justification::centredRight, false);
    }
    const float range = juce::jmax (3.0f, typed.getParam (pRange));
    // grid
    g.setColour (kTextDim.withAlpha (0.25f));
    for (int k = -2; k <= 2; ++k) { const float y = a.getCentreY() - k * a.getHeight() * 0.25f; g.drawHorizontalLine ((int) y, a.getX(), a.getRight()); }
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("+" + juce::String (range, 0) + " dB", juce::Rectangle<float> (a.getX() + 2, a.getY(), 60, 10), juce::Justification::left, false);
    if (! small) g.drawText ("-" + juce::String (range, 0) + " dB", juce::Rectangle<float> (a.getX() + 2, a.getBottom() - 10, 60, 10), juce::Justification::left, false);
    if (bandMap)
    {
        // a map of the spectrum, 20 Hz to 20 kHz: each band's stretch in its colour, and the three crossovers at their frequencies
        const auto m = bandMapIn (r);
        auto xOf = [&] (float hzv) { return m.getX() + m.getWidth() * (float) (std::log (juce::jlimit (20.0f, 20000.0f, hzv) / 20.0f) / std::log (1000.0f)); };
        const float f1 = typed.getParam (pX1), f2 = juce::jmax (f1, typed.getParam (pX2)), f3 = juce::jmax (f2, typed.getParam (pX3));
        const float edge[5] = { 20.0f, f1, f2, f3, 20000.0f };
        static const char* const nm[4] = { "LOW", "LOW MID", "HIGH MID", "HIGH" };
        auto hzText = [] (float v) { return v < 1000.0f ? juce::String (juce::roundToInt (v)) + " HZ" : juce::String (v * 0.001f, v < 9950.0f ? 1 : 0) + " KHZ"; };
        g.setFont (mono (8.0f));
        for (int b = 0; b < 4; ++b)
        {
            const float x0 = xOf (edge[b]), x1 = xOf (edge[b + 1]);
            g.setColour (bandColour (b).withAlpha (0.32f)); g.fillRect (x0, m.getY(), juce::jmax (0.0f, x1 - x0), m.getHeight());
            g.setColour (kText.withAlpha (0.92f));
            if (x1 - x0 > 30.0f) g.drawFittedText (nm[b], juce::Rectangle<float> (x0 + 2.0f, m.getY(), x1 - x0 - 4.0f, m.getHeight()).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
        for (int i = 1; i < 4; ++i)
        {
            const float x = xOf (edge[i]);
            const float w = splitHot == i - 1 ? 4.0f : 2.0f;           // the line the mouse would take
            g.setColour (kText); g.fillRect (x - w * 0.5f, m.getY() - 4.0f, w, m.getHeight() + 4.0f);
            g.drawText (hzText (edge[i]), juce::Rectangle<float> (x - 32.0f, m.getBottom() + 2.0f, 64.0f, 10.0f), juce::Justification::centred, false);
        }
    }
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
        g.drawText ((b == 0 ? "LOW" : b == 1 ? "LO-M" : b == 2 ? "HI-M" : "HIGH"), juce::Rectangle<float> (x - 4.0f, bars.getBottom() - 14.0f, w, 12.0f), juce::Justification::centred, false);
    }
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText (small ? "LEVEL . LINE: DRIVE" : "BAR: LEVEL . LINE: DRIVE", bars.withHeight (10.0f).translated (0.0f, small ? -11.0f : -12.0f), juce::Justification::centred, false);
}

void AnvilConsole::drawMini (juce::Graphics& g, juce::Rectangle<float> r, int b)
{
    const auto a = r.reduced (8.0f, 6.0f);
    if (const char* say = lives.bandSays (b)) { g.setFont (mono (8.5f)); g.setColour (kText); g.drawText (say, a, juce::Justification::centred, false); return; }
    const float gdb = haveView ? view.gainDb[(size_t) b] : 0.0f, hit = haveView ? view.hit[(size_t) b] : 0.0f, range = juce::jmax (3.0f, typed.getParam (pRange));
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRect (a.withHeight (8.0f));
    const float mid = a.getCentreX(), u = juce::jlimit (-1.0f, 1.0f, gdb / range) * a.getWidth() * 0.5f;
    g.setColour (bandColour (b).withAlpha (0.9f)); g.fillRect (u >= 0 ? mid : mid + u, a.getY(), std::abs (u), 8.0f);
    g.setColour (kTextDim); g.fillRect (mid - 0.5f, a.getY() - 1.0f, 1.0f, 10.0f);
    g.setFont (mono (8.5f)); g.setColour (kText);
    g.drawText (juce::String (gdb, 1) + " dB", a.withTrimmedTop (11.0f).withWidth (a.getWidth() * 0.5f), juce::Justification::centredLeft, false);
    g.setColour (hit > 0.3f ? (dark ? sk::slate::emberHi : kLit) : kTextDim);
    g.drawText (hit > 0.3f ? "HIT" : "TAIL", a.withTrimmedTop (11.0f).withTrimmedLeft (a.getWidth() * 0.5f), juce::Justification::centredRight, false);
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
    title (g, r, "WHAT A HEAVIER HIT DOES TO EACH BAND");
    static const char* rows[4] = { "ATTACK", "SUSTAIN", "DRIVE", "LEVEL" };
    const float gx = 64.0f, gy = 44.0f, cw = 66.0f, ch = kCellH;
    const float in = haveView ? view.intens : 0.0f, t = now();
    g.setFont (mono (8.5f));
    for (int b = 0; b < 4; ++b)
    {
        g.setColour (bandColour (b));
        g.drawText (juce::String (kBandNames[b]), juce::Rectangle<float> (r.getX() + gx + b * cw, r.getY() + 26.0f, cw, 14.0f), juce::Justification::centred, false);
    }
    for (int row = 0; row < 4; ++row)
    {
        g.setColour (row == mapRow ? kText : kTextDim); g.drawText (rows[row], juce::Rectangle<float> (r.getX() + 6.0f, r.getY() + gy + row * ch, 56.0f, ch), juce::Justification::centredLeft, false);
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
            const int cv = juce::roundToInt (cellValue (row, b));
            g.setColour (cv == 0 ? kTextDim : kText); g.setFont (mono (8.5f));
            g.drawText (cv == 0 ? juce::String ("SAME") : (cv > 0 ? "+" : "") + juce::String (cv), c.withTrimmedTop (c.getHeight() - 13.0f), juce::Justification::centred, false);
        }
    }
    // what to do here, in words, at the top right
    {
        const bool custom = juce::roundToInt (typed.getParam (pWeapon)) == 0;
        const juce::String say = msgTicks > 0 ? msg : (! lives.mapOn ? juce::String ("TURN INTENSITY UP TO HEAR IT") : (custom ? juce::String ("DRAG A BOX UP OR DOWN TO CHANGE IT") : juce::String ("A READY-MADE MAP: PICK CUSTOM TO EDIT")));
        g.setColour (msgTicks > 0 || ! lives.mapOn ? (dark ? sk::slate::emberHi : kLit) : kTextDim); g.setFont (mono (8.5f));
        g.drawText (say, juce::Rectangle<float> (r.getRight() - 14.0f - 260.0f, r.getY() + 4.0f, 260.0f, 12.0f), juce::Justification::centredRight, false);
    }
    // the right: the chosen row (a click on a box chooses it) of each band against Intensity, with a cursor that breathes
    const auto pl = juce::Rectangle<float> (r.getX() + 348.0f, r.getY() + 44.0f, r.getWidth() - 362.0f, ch * 4 - 4.0f);
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText (juce::String (rows[mapRow]) + " AS INTENSITY RISES", juce::Rectangle<float> (pl.getX() - 4.0f, r.getY() + 26.0f, pl.getWidth(), 14.0f), juce::Justification::centredLeft, false);
    g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (pl, 3.0f);
    grid (g, pl, 4, 4);
    for (int b = 0; b < 4; ++b)
    {
        static const int first[4] = { pAtk0, pSus0, pDrv0, pLvl0 };
        const float base = typed.getParam (first[mapRow] + b) * (mapRow == 3 ? 1.0f / 12.0f : 0.01f), gr = cellValue (mapRow, b) * (mapRow == 3 ? 0.005f : 0.01f), low = mapRow == 2 ? 0.0f : -1.0f;      // (a Level of 100 is +6 dB)
        curve (g, pl, [&] (float x) { return 0.5f + 0.5f * juce::jlimit (low, 1.0f, base + gr * x); }, bandColour (b));
        const float yv = 0.5f + 0.5f * juce::jlimit (low, 1.0f, base + gr * in);
        g.setColour (bandColour (b)); g.fillEllipse (pl.getX() + pl.getWidth() * in - 3.0f, pl.getBottom() - pl.getHeight() * yv - 3.0f, 6.0f, 6.0f);
    }
    g.setColour (kText.withAlpha (0.55f + 0.25f * std::sin (t * 5.0f))); g.fillRect (pl.getX() + pl.getWidth() * in - 0.5f, pl.getY(), 1.0f, pl.getHeight());
    g.setColour (kTextDim); g.drawText ("0", pl.withTop (pl.getBottom() + 1.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    g.drawText ("INTENSITY 100", pl.withTop (pl.getBottom() + 1.0f).withHeight (11.0f), juce::Justification::centredRight, false);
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
    g.drawText ("HITS IN 2 S (FILL)", a.withHeight (12.0f).translated (4.0f, 2.0f), juce::Justification::topLeft, false);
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
// the saturator picker (opened from a band's saturator key, or for all four bands): the six curves and the three colours, each with a picture, and a larger
// picture and a line about the one chosen or under the mouse
namespace
{
    // a colour type has no one curve: a picture of what it adds. Iron and Halo: the note and the harmonics put on it (heights in dB, from the engine's own
    // measure of a -12 dBFS tone at Drive 20, 50 and 100). Velvet: how a loud sound's top is let down (the dim line is a quiet one)
    void colourPicture (juce::Graphics& g, int type, float d, juce::Rectangle<float> a, juce::Colour c)
    {
        g.setColour (kTextDim.withAlpha (0.3f)); g.drawHorizontalLine ((int) a.getBottom(), a.getX(), a.getRight());
        if (type == anv::tVelvet)
        {
            auto line = [&] (float drop) { juce::Path p; const float y0 = a.getY() + a.getHeight() * 0.25f; p.startNewSubPath (a.getX(), y0); p.lineTo (a.getX() + a.getWidth() * 0.45f, y0);
                                            p.cubicTo (a.getX() + a.getWidth() * 0.65f, y0, a.getX() + a.getWidth() * 0.65f, y0 + drop, a.getX() + a.getWidth() * 0.85f, y0 + drop); p.lineTo (a.getRight(), y0 + drop); return p; };
            g.setColour (kTextDim.withAlpha (0.6f)); g.strokePath (line (0.0f), juce::PathStrokeType (1.0f));
            g.setColour (c); g.strokePath (line (a.getHeight() * (0.15f + 0.4f * std::sqrt (d))), juce::PathStrokeType (1.8f));
            return;
        }
        static const float iron[3][4] = { { 0, -31, -45, -58 }, { 0, -25, -32, -42 }, { 0, -24, -24, -34 } }, halo[3][4] = { { 0, -33, -99, -72 }, { 0, -24, -99, -53 }, { 0, -18, -99, -40 } };
        const float at = d <= 0.5f ? juce::jlimit (0.0f, 1.0f, (d - 0.2f) / 0.3f) : 1.0f + (d - 0.5f) * 2.0f; const int k = juce::jlimit (0, 1, (int) at); const float f = juce::jlimit (0.0f, 1.0f, at - (float) k);
        for (int h = 0; h < 4; ++h)
        {
            const auto& t = type == anv::tIron ? iron : halo; const float db = t[k][h] + (t[k + 1][h] - t[k][h]) * f, u = juce::jlimit (0.0f, 1.0f, (db + 66.0f) / 66.0f);
            const float w = a.getWidth() * 0.12f, x = a.getX() + a.getWidth() * (0.14f + 0.24f * (float) h) - w * 0.5f;
            g.setColour (h == 0 ? kTextDim.withAlpha (0.55f) : c); g.fillRect (x, a.getBottom() - a.getHeight() * u, w, a.getHeight() * u);
        }
    }
    const char* colourWords (int type) { return type == anv::tIron ? "ADDS 2ND AND 3RD, FROM THE LOWS" : (type == anv::tVelvet ? "ROUNDS OFF LOUD HIGHS" : "ADDS OCTAVES, ON TOP"); }

    struct SatPicker : juce::Component
    {
        std::function<int()> current; std::function<float()> drive; std::function<void (int)> onPick; std::function<juce::Colour()> colour;
        std::function<juce::String()> who; std::function<bool()> canPutBack; std::function<void()> onPutBack;
        int hover = -1;
        static constexpr int cols = 3, cw = 128, chh = 96, head = 14;
        static juce::Rectangle<float> cell (int i) { const int row = i / cols; return { (float) ((i % cols) * cw + 2), (float) (row * chh + 2 + head * (i >= anv::kColour ? 2 : 1)), (float) cw - 4, (float) chh - 4 }; }
        static juce::Rectangle<float> backKey() { return { 392.0f, 262.0f, 186.0f, 24.0f }; }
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
        static void picture (juce::Graphics& g, int type, float d, juce::Rectangle<float> a, juce::Colour c, float thick)
        {
            if (type >= anv::kColour) { colourPicture (g, type, d, a.reduced (4.0f, 2.0f), c); return; }
            axes (g, a); juce::Path p; curvePath (p, type, d, a); g.setColour (c); g.strokePath (p, juce::PathStrokeType (thick));
        }
        void paint (juce::Graphics& g) override
        {
            const int cur = current ? current() : 0, shown = hover >= 0 ? hover : juce::jmax (0, cur);
            const auto bc = colour ? colour() : kLit;
            g.setColour (kInk); g.setFont (mono (8.5f));
            g.drawText ("DISTORTION", juce::Rectangle<float> (4.0f, 0.0f, 200.0f, (float) head), juce::Justification::centredLeft, false);
            g.drawText ("COLOUR . GENTLER, MORE TONE THAN DIRT", juce::Rectangle<float> (4.0f, (float) (2 * chh + head), 380.0f, (float) head), juce::Justification::centredLeft, false);
            for (int i = 0; i < anv::kTypes; ++i)
            {
                const auto c = cell (i);
                g.setColour (kScreen); g.fillRoundedRectangle (c, 4.0f);
                g.setColour (i == cur ? bc : (i == hover ? kTextDim : kTextDim.withAlpha (0.25f))); g.drawRoundedRectangle (c, 4.0f, i == cur ? 2.0f : 1.0f);
                picture (g, i, 0.5f, c.reduced (12.0f, 6.0f).withTrimmedBottom (16.0f), i == cur ? bc : kText, 1.6f);
                g.setColour (i == cur ? bc : kTextDim); g.setFont (mono (9.0f));
                g.drawText (juce::String (anv::kTypeNames[i]).toUpperCase(), c.withTrimmedTop (c.getHeight() - 16.0f), juce::Justification::centred, true);
            }
            const auto big = juce::Rectangle<float> (392.0f, (float) head + 2.0f, 186.0f, 128.0f);
            g.setColour (kInk); g.setFont (mono (8.5f)); if (who) g.drawText (who(), juce::Rectangle<float> (392.0f, 0.0f, 186.0f, (float) head), juce::Justification::centredLeft, false);
            g.setColour (kScreen); g.fillRoundedRectangle (big, 5.0f);
            const float d = juce::jlimit (0.25f, 1.0f, drive ? drive() : 0.5f);
            picture (g, shown, d, big.reduced (14.0f, 16.0f), bc, 2.0f);
            g.setColour (kTextDim); g.setFont (mono (7.5f));
            g.drawText ("AT " + juce::String (juce::roundToInt (d * 100.0f)) + "% DRIVE", big.reduced (6.0f, 3.0f).withHeight (10.0f), juce::Justification::left, false);
            g.setColour (kInk); g.setFont (mono (10.0f)); g.drawText (juce::String (anv::kTypeNames[shown]).toUpperCase() + (shown == cur ? "  (CHOSEN)" : ""), juce::Rectangle<float> (392.0f, 150.0f, 186.0f, 14.0f), juce::Justification::centredLeft, true);
            g.setColour (kInkDim); g.setFont (mono (8.0f, false));
            g.drawFittedText (anv::kTypeInfo[shown], juce::Rectangle<int> (392, 168, 186, 58), juce::Justification::topLeft, 6);
            if (shown >= anv::kColour) g.drawFittedText ("The distortions also get louder with Drive; the colours do not.", juce::Rectangle<int> (392, 230, 186, 24), juce::Justification::topLeft, 2, 1.0f);
            if (canPutBack && canPutBack())
            {
                const auto k = backKey(); g.setColour (kScreen); g.fillRoundedRectangle (k, 4.0f); g.setColour (bc); g.drawRoundedRectangle (k, 4.0f, 1.0f);
                g.setColour (kText); g.setFont (mono (9.0f)); g.drawText ("PUT THE FOUR BACK", k, juce::Justification::centred, false);
            }
        }
        int cellAt (juce::Point<int> pt) const { for (int i = 0; i < anv::kTypes; ++i) if (cell (i).contains (pt.toFloat())) return i; return -1; }
        void mouseMove (const juce::MouseEvent& e) override { const int h = cellAt (e.getPosition()); if (h != hover) { hover = h; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (canPutBack && canPutBack() && backKey().contains (e.position)) { onPutBack(); repaint(); return; }
            const int i = cellAt (e.getPosition()); if (i >= 0 && onPick) { onPick (i); repaint(); }
        }
    };
}

float AnvilConsole::totalDrive (int b) const
{
    const float own = haveView ? view.effDrv[(size_t) b] : juce::jmin (100.0f, typed.getParam (pDrv0 + b) + typed.getParam (pDrvAll));
    return own * 0.01f * typed.getParam (pDepth0 + b) * 0.01f;
}
int AnvilConsole::commonType() const
{
    const int t = juce::roundToInt (typed.getParam (pType0));
    for (int b = 1; b < 4; ++b) if (juce::roundToInt (typed.getParam (pType0 + b)) != t) return -1;
    return t;
}
void AnvilConsole::pickType (int type)
{
    if (pickTarget >= 0) { typed.setParamFromUi (pType0 + pickTarget, (float) type); return; }
    if (! canPutBack) for (int b = 0; b < 4; ++b) putBack[b] = typed.getParam (pType0 + b);       // (trying several one after the other: PUT BACK goes to the first)
    for (int b = 0; b < 4; ++b) if (juce::roundToInt (typed.getParam (pType0 + b)) != type) typed.setParamFromUi (pType0 + b, (float) type);
    canPutBack = true; putBackType = type; putBackPreset = typed.getPresetIndex();
}

//==============================================================================
sk::con::Key* AnvilConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); markChoice (k, param); return k;
}

void AnvilConsole::tick()
{
    lives = live();
    for (auto& f : idleFaders) { const float al = lives.can (f.second) ? 1.0f : 0.42f; if (f.first->getAlpha() != al) f.first->setAlpha (al); }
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
    {   // the strip for all four bands, and what follows it
        const int t = commonType(); const juce::String n = t >= 0 ? juce::String (kTypeNames[juce::jlimit (0, kTypes - 1, t)]).toUpperCase() : juce::String ("MIXED");
        if (allKey != nullptr && allKey->text != n) { allKey->text = n; allKey->repaint(); }
        if (canPutBack && (t != putBackType || typed.getPresetIndex() != putBackPreset)) canPutBack = false;      // a band, a preset or the dice changed them since
        if (const float al = typed.getParam (pDrvAll); al != lastAll) { lastAll = al; for (auto* f : driveFaders) f->repaint(); }
        float m8[8]; liveMask = typed.copyMeters (m8);
        const float al = (liveMask & ~3) != 0 ? 1.0f : 0.42f; for (auto* c : surroundOnly) if (c->getAlpha() != al) c->setAlpha (al);
    }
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
    sk::game::title (g, r, "WHAT EACH SATURATOR DOES TO THE WAVE");
    const auto a = r.reduced (14.0f, 0.0f).withTrimmedTop (30.0f).withTrimmedBottom (10.0f).withWidth (juce::jmin (r.getHeight() - 40.0f, r.getWidth() * 0.4f));
    g.setColour (kTextDim.withAlpha (0.3f)); g.drawVerticalLine ((int) a.getCentreX(), a.getY(), a.getBottom()); g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
    g.drawLine (a.getX(), a.getBottom(), a.getRight(), a.getY(), 0.6f);
    for (int b = 0; b < 4; ++b)
    {
        const int ty = juce::jlimit (0, kTypes - 1, juce::roundToInt (typed.getParam (pType0 + b))); const double d = totalDrive (b);
        juce::Path p;
        for (int i = 0; i <= 80; ++i)
        {
            const double u = -1.0 + 2.0 * i / 80.0, y = d < 1.0e-4 || ty >= kColour ? u : anv::Dsp::curveAt (ty, u * 0.5, d) * 2.0;      // (a colour has no curve of its own: a straight line and its words)
            const float x = a.getX() + a.getWidth() * (float) i / 80.0f, yy = a.getCentreY() - (float) std::clamp (y, -1.15, 1.15) / 1.15f * a.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath (x, yy); else p.lineTo (x, yy);
        }
        g.setColour (bandColour (b).withAlpha (0.9f)); g.strokePath (p, juce::PathStrokeType (1.6f));
        const auto row = juce::Rectangle<float> (a.getRight() + 18.0f, a.getY() + 4.0f + (float) b * 30.0f, r.getRight() - a.getRight() - 30.0f, 22.0f);
        g.setColour (bandColour (b)); g.fillRect (row.getX(), row.getCentreY() - 1.0f, 14.0f, 3.0f);
        g.setFont (mono (9.0f)); g.drawText (juce::String (kBandNames[b]).toUpperCase(), row.withTrimmedLeft (20.0f), juce::Justification::centredLeft, false);
        g.setColour (kText); g.drawText (juce::String (kTypeNames[juce::jlimit (0, kTypes - 1, ty)]).toUpperCase() + "  " + juce::String (juce::roundToInt (d * 100.0)) + "%", row, juce::Justification::centredRight, false);
        if (ty >= kColour) { g.setColour (kTextDim); g.setFont (mono (7.5f)); g.drawText (colourWords (ty), row.translated (0.0f, 13.0f), juce::Justification::centredRight, false); }
    }
}

// EXTRAS: every speaker before and after the shaping, how much the saturators change it, and how far its hits and its body moved. Before Output, the limiter
// and Distance, so it is what the bands do and nothing else. The columns follow the track's own speakers (the monitor key runs a stereo track as 7.1)
void AnvilConsole::drawSpeakers (juce::Graphics& g, juce::Rectangle<float> r)
{
    static const char* nm[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
    const auto satC = juce::Colour (0xffd6788c), was = kTextDim.withAlpha (0.8f), is = kText;
    const auto* bp = typed.state->getParameter ("bypass"); const bool surround = (liveMask & ~3) != 0, off = bp != nullptr && bp->getValue() > 0.5f;
    const float x0 = r.getX() + 34.0f, w = (r.getRight() - 6.0f - x0) / 8.0f, top = r.getY() + 19.0f, bot = r.getBottom() - 46.0f, h = bot - top;
    g.setFont (mono (8.0f));
    auto word = [&] (const char* t, float x, juce::Colour c) { g.setColour (c); g.drawText (t, juce::Rectangle<float> (r.getX() + x, r.getY() + 4.0f, 90.0f, 11.0f), juce::Justification::centredLeft, false); };
    word ("BEFORE", 8.0f, was); word ("AFTER", 50.0f, is); word ("SATURATION", 88.0f, satC);
    bool heard = false, some = false; for (int b = 0; b < 4; ++b) { heard = heard || typed.getParam (pSolo0 + b) > 0.5f; some = some || typed.getParam (pMute0 + b) > 0.5f; }
    const juce::String state = off ? "BYPASSED" : (typed.getParam (pDelta) > 0.5f ? "ONLY THE CHANGE" : (heard ? "WITH SOLO" : (some ? "WITH MUTE" : (surround ? "" : "5.1 / 7.1 TRACKS"))));
    g.setColour (off || heard || some || typed.getParam (pDelta) > 0.5f ? (dark ? sk::slate::emberHi : kLit) : kTextDim);
    g.drawText (state, juce::Rectangle<float> (r.getRight() - 130.0f, r.getY() + 4.0f, 124.0f, 11.0f), juce::Justification::centredRight, false);
    g.setColour (kTextDim.withAlpha (0.3f)); for (float q : { -6.0f, -18.0f, -36.0f }) g.drawHorizontalLine ((int) (bot - h * sk::game::dbPos (juce::Decibels::decibelsToGain (q))), x0, r.getRight() - 6.0f);
    g.setColour (kTextDim);
    g.drawText ("HIT", juce::Rectangle<float> (r.getX() + 8.0f, bot + 3.0f, 30.0f, 12.0f), juce::Justification::centredLeft, false);
    g.drawText ("TAIL", juce::Rectangle<float> (r.getX() + 8.0f, bot + 15.0f, 30.0f, 12.0f), juce::Justification::centredLeft, false);
    g.drawText ("dB", juce::Rectangle<float> (r.getX() + 8.0f, top, 30.0f, 12.0f), juce::Justification::centredLeft, false);
    for (int c = 0; c < 8; ++c)
    {
        const size_t k = (size_t) c; const bool on = ((liveMask >> c) & 1) != 0, shaped = on && haveView && view.spkShaped[k];
        const float x = x0 + w * (float) c, bw = w * 0.30f;
        auto bar = [&] (float bx, float bwid, float lin, juce::Colour col)
        {
            g.setColour (juce::Colours::black.withAlpha (on ? 0.5f : 0.25f)); g.fillRect (bx, top, bwid, h);
            if (on && haveView) { const float p = sk::game::dbPos (lin); g.setColour (col); g.fillRect (bx, bot - h * p, bwid, h * p); }
        };
        bar (x + w * 0.10f, bw, view.spkIn[k], was); bar (x + w * 0.42f, bw, view.spkOut[k], shaped ? is : was); bar (x + w * 0.76f, w * 0.13f, view.spkSat[k], satC);
        auto num = [&] (float y, float v)
        {
            const bool live = shaped && view.spkIn[k] > 0.001f; const int q = juce::roundToInt (v);
            g.setColour (live ? kText : kTextDim.withAlpha (on ? 0.9f : 0.4f)); g.setFont (mono (9.0f));
            g.drawText (! live ? juce::String ("--") : (q > 0 ? "+" : "") + juce::String (q), juce::Rectangle<float> (x - 2.0f, y, w + 4.0f, 12.0f), juce::Justification::centred, false);
        };
        if (on && c == 3 && haveView && ! shaped) { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("DRY", juce::Rectangle<float> (x - 2.0f, bot + 3.0f, w + 4.0f, 12.0f), juce::Justification::centred, false); }
        else { num (bot + 3.0f, view.spkHit[k]); num (bot + 15.0f, view.spkBody[k]); }
        g.setColour (on ? kText : kTextDim.withAlpha (0.45f)); g.setFont (mono (8.5f));
        g.drawText (nm[c], juce::Rectangle<float> (x - 2.0f, bot + 29.0f, w + 4.0f, 12.0f), juce::Justification::centred, false);
    }
}

AnvilConsole::AnvilConsole (AnvilProcessor& p) : Console (p, "Anvil", "Transient shaper . saturator", kW, kH), typed (p)
{
    footFaders (pMix, pOutput, 548, 80);
    undoKeys ({ 366, 556, 52, 24 }, { 422, 556, 52, 24 });
    abKeys ({ 480, 556, 26, 24 }, { 508, 556, 26, 24 });

    //==========================================================================
    // MAIN. The glass: the crossovers | Auto Place, Speed, Ceiling; every band's gain over time in the middle. Under it the four bands.
    {
        const juce::Rectangle<int> G (30, 72, 840, 218);
        panel ({ 20, 64, 860, 234 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawScope (g, pad.reduced (4.0f, 2.0f)); });
        {
            const auto P = padRect (G).toFloat().reduced (4.0f, 2.0f);
            const auto at = bandMapIn (P).expanded (6.0f, 0.0f).withTop (bandMapIn (P).getY() - 10.0f).withBottom (bandMapIn (P).getBottom() + 12.0f).toNearestInt();
            splits = std::make_unique<SplitDrag> (*this, bandMapIn (P).translated ((float) -at.getX(), (float) -at.getY()));
            splits->setBounds (at); addAndMakeVisible (*splits); reg (*splits);
        }
        valueCell (cellRect (G, false, 0), "LOW ENDS AT", pX1, idle (pX1));
        valueCell (cellRect (G, false, 1), "LOW MID ENDS AT", pX2, idle (pX2));
        valueCell (cellRect (G, false, 2), "HIGH MID ENDS AT", pX3, idle (pX3));
        actionCell (cellRect (G, true, 0), "SET THE SPLITS",
                    [this] { if (listening) return juce::String (haveView && view.analysing ? view.anaSec : 0.0f, 1) + " S"; return autoShow > 0 ? autoText : juce::String ("AUTO"); },
                    [this] { return juce::String (listening ? "CLICK WHEN DONE" : "CLICK TO LISTEN"); }, [this] { return listening; }, [this] { autoPress(); },
                    "Places the three splits between the bands for you. Press it, play the sound for a few seconds (drums, a loop, a phrase), then press it again (or wait ten seconds of sound): the splits are set where the sound's spectrum splits into four parts, in a quiet spot where there is one.");
        valueCell (cellRect (G, true, 1), "SHAPER SPEED", pSpeed, idle (pSpeed));
        valueCell (cellRect (G, true, 2), "PEAK CEILING", pCeiling);
    }
    // the saturator picker: one popover, for the band whose key opened it
    const int satPop = popPanel ("SATURATOR", "Click a saturator to choose it. A curve shows the wave going in along the bottom and coming out along the side, at 50 % drive; a colour shows what it adds. Click outside to close.", 600, 380, { 150, 150 });
    picker = std::make_unique<SatPicker>();
    {
        auto* mp = static_cast<SatPicker*> (picker.get());
        mp->current = [this] { return pickTarget < 0 ? commonType() : juce::roundToInt (typed.getParam (pType0 + pickTarget)); };
        mp->drive = [this] { float d = 0.0f; for (int b = 0; b < 4; ++b) if (pickTarget < 0 || pickTarget == b) d = juce::jmax (d, totalDrive (b)); return d; };
        mp->onPick = [this] (int i) { pickType (i); };
        mp->who = [this] { return pickTarget < 0 ? juce::String ("FOR ALL FOUR BANDS") : "FOR THE " + juce::String (kBandNames[pickTarget]) + " BAND"; };
        mp->canPutBack = [this] { return pickTarget < 0 && canPutBack; };
        mp->onPutBack = [this] { for (int b = 0; b < 4; ++b) typed.setParamFromUi (pType0 + b, putBack[b]); canPutBack = false; };
        mp->colour = [this] { return pickTarget < 0 ? kLit : bandColour (pickTarget); };
        mp->setBounds (10, 26, 584, 318);
        popPanels[(size_t) satPop]->addAndMakeVisible (*mp);
    }
    // all four bands at once: one strip under the graph
    panel ({ 20, 304, 860, 40 });
    label ("ALL BANDS", { 32.0f, 304.0f, 76.0f, 40.0f });
    allKey = key ({}, { 112, 313, 196, 22 }, 9.5f, [] { return false; }, [this, satPop] { pickTarget = -1; openPop (satPop); },
                  "The saturator of all four bands at once: click and pick one, and every band takes it. Each band can still be changed on its own afterwards. It reads MIXED while the bands differ. If your host is playing back a band's own saturator lane, that lane takes its band back.");
    allKey->prefix = "SATURATOR: "; allKey->dimIf = [this] { return ! lives.anyDriven(); };
    {
        auto* f = fader (pDrvAll, "DRIVE ALL", { 330, 308, 540, 32 }, 72.0f); f->rnd = false; idleFaders.push_back ({ f, pDrvAll });
        f->pillText = [this] { const int v = juce::roundToInt (typed.getParam (pDrvAll)); return (v > 0 ? "+" : "") + juce::String (v) + " %"; };
    }
    // the four bands, one card each
    for (int i = 0; i < 4; ++i)
    {
        const int x = 20 + i * 217, w = 209;
        card ({ (float) x, 352.0f, (float) w, 188.0f }, juce::String (kBandNames[i]));
        toggleKey (pSolo0 + i, "S", { x + w - 66, 356, 28, 16 }, 8.5f);
        toggleKey (pMute0 + i, "M", { x + w - 34, 356, 28, 16 }, 8.5f);
        auto* satKey = key ({}, { x + 8, 376, w - 16, 22 }, 9.5f, [] { return false; }, [this, i, satPop] { pickTarget = i; openPop (satPop); }, typed.paramHelp (pType0 + i));
        cycles.push_back ({ satKey, pType0 + i }); markChoice (satKey, pType0 + i); satKey->prefix = "SATURATOR: "; satKey->dimIf = idle (pType0 + i);
        const int dw = (w - 12) / 4;
        dial (pAtk0 + i, "Attack", { x + 6, 402, dw, 80 })->greyOn = idle (pAtk0 + i); dial (pSus0 + i, "Sustain", { x + 6 + dw, 402, dw, 80 })->greyOn = idle (pSus0 + i);
        dial (pLvl0 + i, "Level", { x + 6 + 2 * dw, 402, dw, 80 })->greyOn = idle (pLvl0 + i); dial (pDepth0 + i, "Amount", { x + 6 + 3 * dw, 402, dw, 80 })->greyOn = idle (pDepth0 + i);
        auto* f = fader (pDrv0 + i, "DRIVE", { x + 8, 484, w - 16, 22 }, 46.0f); f->pillW = 54.0f; driveFaders.push_back (f); idleFaders.push_back ({ f, pDrv0 + i });
        f->pillText = [this, i] { const float al = typed.getParam (pDrvAll), t = typed.getParam (pDrv0 + i) + al; return al > 0.0f && t >= 99.5f ? juce::String ("MAX") : juce::String (juce::roundToInt (t)) + " %"; };      // with Drive All: the total
        f->mark = [this, i] { const float al = typed.getParam (pDrvAll); return al > 0.0f ? juce::jmin (1.0f, (typed.getParam (pDrv0 + i) + al) * 0.01f) : -1.0f; };
        screen ({ x + 6, 508, w - 12, 28 }, [this, i] (juce::Graphics& g, juce::Rectangle<float> r) { drawMini (g, r, i); });
    }

    //==========================================================================
    // PAGE 2: EXTRAS. The glass: where the saturator sits, what the Drive works on, Saturator Mix | Stereo, Oversample, Only the Change; the four curves and the bands.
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
        choiceCell (cellRect (G, false, 0), "SATURATE", pSatPos, idle (pSatPos));
        valueCell (cellRect (G, false, 1), "DRIVE WORKS ON", pHitSat, idle (pHitSat));
        glassCells.back().big = [this] { const int v = juce::roundToInt (typed.getParam (pHitSat)); return v == 0 ? juce::String ("EVENLY") : juce::String (v > 0 ? "HITS " : "TAILS ") + juce::String (std::abs (v)) + " %"; };
        valueCell (cellRect (G, false, 2), "SATURATOR MIX", pSatMix, idle (pSatMix));
        choiceCell (cellRect (G, true, 0), "STEREO", pStMode, idle (pStMode));
        toggleCell (cellRect (G, true, 1), "OVERSAMPLE", pOver, "4X", "OFF"); glassCells.back().grey = idle (pOver);
        toggleCell (cellRect (G, true, 2), "ONLY THE CHANGE", pDelta);
    }
    card ({ 20, 352, 352, 188 }, "SHAPER FINE TUNING");
    {
        struct Fine { int param; const char* name; const char* one; const char* two; };
        static const Fine fine[4] = { { pRange, "Most Change", "HOW FAR IT GOES", "UP OR DOWN" }, { pFloor, "Lift Floor", "SUSTAIN SKIPS", "WHAT IS QUIETER" },
                                      { pFast, "Reaction", "HOW SOON A HIT", "IS NOTICED" }, { pSlow, "Hit Length", "HOW LONG IT", "COUNTS AS A HIT" } };
        for (int i = 0; i < 4; ++i)
        {
            dial (fine[i].param, fine[i].name, { 26 + i * 85, 384, 84, 108 })->greyOn = idle (fine[i].param);
            auto c = std::make_unique<Caption> (fine[i].one, fine[i].two);
            c->setBounds (24 + i * 85, 500, 88, 26); addAndMakeVisible (*c); reg (*c); captions.push_back (std::move (c));
        }
    }
    card ({ 380, 352, 500, 188 }, "SURROUND", "THE SHAPING ON EACH SPEAKER");
    surroundOnly.push_back (dial (pCentre, "Centre", { 386, 380, 80, 104 })); surroundOnly.push_back (dial (pRear, "Rear", { 466, 380, 80, 104 }));
    toggleKey (pLfe, "SHAPE THE SUB (LFE)", { 392, 498, 148, 28 }, 9.5f); surroundOnly.push_back (keys.back().get());
    screen ({ 556, 374, 316, 158 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSpeakers (g, r); });

    //==========================================================================
    // PAGE 3: GAME. One Intensity for the whole hit: the band, the Intensity map on the glass, the hit rate and the output meters
    beginPage (2);
    gameBand (pIntens, "Intensity");                                              // the game dial, THE GAME SENDS, Distance (SkGameBand.h)
    {
        const juce::Rectangle<int> G (30, 206, 840, 190);
        const juce::Rectangle<int> map (40, 208, 720, 186);
        panel ({ 20, 198, 860, 206 });
        glass (G, [this, G, map] (juce::Graphics& g, juce::Rectangle<float>) { drawMap (g, (map - G.getPosition()).toFloat()); }, false, true);
        choiceCell (cellRect (G, true, 0, 2), "WEAPON", pWeapon, idle (pWeapon));
        valueCell (cellRect (G, true, 1, 2), "KEEP LOWS TIGHT", pBusy);
        gridTouch.setBounds (map.getX() + 64, map.getY() + 44, 264, (int) (kCellH * 4));
        auto cellAt = [] (juce::Point<float> p) { return juce::jlimit (0, 3, (int) (p.y / kCellH)) * 4 + juce::jlimit (0, 3, (int) (p.x / 66.0f)); };
        gridTouch.onDown = [this, cellAt] (juce::Point<float> p)
        {
            mapRow = cellAt (p) / 4;
            if (juce::roundToInt (typed.getParam (pWeapon)) != 0) { msg = "PICK CUSTOM UNDER WEAPON TO EDIT"; msgTicks = 60; return; }
            dragCell = cellAt (p); dragY0 = p.y; dragV0 = typed.getParam (pIgA0 + dragCell);
        };
        gridTouch.onDrag = [this] (juce::Point<float> p) { if (dragCell >= 0) typed.setParamFromUi (pIgA0 + dragCell, juce::jlimit (-100.0f, 100.0f, std::round (dragV0 + (dragY0 - p.y) * 1.5f))); };
        gridTouch.onUp = [this] { dragCell = -1; };
        gridTouch.onDouble = [this, cellAt] (juce::Point<float> p) { if (juce::roundToInt (typed.getParam (pWeapon)) == 0) { const int c = cellAt (p); typed.setParamFromUi (pIgA0 + c, typed.info (pIgA0 + c).def); } };
        gridTouch.setTooltip ("Drag a box up or down: how far that band's Attack, Sustain, Drive or Level moves at Intensity 100. Double-click resets it. Only the Custom map can be edited. A click on any box shows its row in the graph on the right.");
        addAndMakeVisible (gridTouch); reg (gridTouch);
    }
    card ({ 20, 412, 560, 128 }, {});
    screen ({ 28, 420, 544, 114 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRate (g, r); });
    card ({ 588, 412, 292, 128 }, "EVERY SPEAKER");
    screen ({ 596, 430, 276, 104 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::drawMeters (g, r.reduced (6.0f, 4.0f), meters); });
    beginPage (0);
    for (auto& f : faders) if (f->foot && f->currentIndex() == pMix) idleFaders.push_back ({ f.get(), pMix });
    enable3D (AnvilAssets::getNamedResource, "Anvil");                       // the 3D look (a test, off by default): plates for every page in Assets/
}
