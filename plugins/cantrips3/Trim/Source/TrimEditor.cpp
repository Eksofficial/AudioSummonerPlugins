#include "TrimEditor.h"
#include <cmath>

using namespace trm;
using sk::rite2::Icon;
using sk::rite2::pal;
using sk::rite2::mono;

namespace
{
    void trimPalette()
    {
        sk::rite2::slate (juce::Colour (0xff4fd1b4), juce::Colour (0xffc8fff2), juce::Colour (0xff6fe8cc));
    }
    float dbOf (float lin) { return 20.0f * std::log10 (juce::jmax (1.0e-6f, lin)); }
    float meterPos (float lin) { return juce::jlimit (0.0f, 1.0f, (dbOf (lin) + 60.0f) / 60.0f); }
    juce::String dbText (float lin) { const float d = dbOf (lin); return d <= -59.5f ? juce::String ("-INF") : juce::String (d, 1); }
    juce::String signedDb (float d, int dec = 1) { return (d > 0.0f ? "+" : "") + juce::String (d, dec) + " dB"; }
    juce::String gainText (float v) { return v <= kGainFloor + 0.05f ? juce::String ("-INF") : (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; }

    // the mark beside the title: a fader cap on a line
    void trimMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        g.drawLine (r.getCentreX(), r.getY(), r.getCentreX(), r.getBottom(), 1.4f);
        g.fillRoundedRectangle (r.getCentreX() - 5.0f, r.getCentreY() - 2.5f, 10.0f, 5.0f, 1.5f);
    }
}

namespace
{
    const char* const kAbout =
        "Trim is a small utility for every track, with no latency.\n\n"
        "The screen: in and out meters of every channel at the sides, the goniometer (Mid up, Side across), the phase correlation bar, "
        "how loud the Side is against the Mid, and what a mono fold would lose.\n\n"
        "Cells: Input Gain (to -INF), Flip (the front pair; every channel of 5.1 and 7.1 under the gear), Nudge (moves Right against Left, "
        "up to 10 ms), Mono Below (the Side under this frequency goes), Check (listen to the Mono, Lt/Rt or Lo/Ro fold) and Auto: "
        "Auto Gain (keeps the output as loud as the input, K-weighted) and Auto Balance (evens out a lopsided recording, left against "
        "right, up to Balance Range under the gear; the sign on the screen says when it is locked, and Listen again in the Auto menu starts it afresh).\n\n"
        "Dials: Mid, Width and Side. The switch: Stereo, Encode (L/R in, M/S out) or Decode (M/S in, L/R out); Solo Mid and Solo Side. "
        "At the foot: Fine Trim and the Fader (its glide is under the gear). Drag a cell or a dial, double-click for its default.";
}

juce::AudioProcessorEditor* TrimTraits::createEditor (sk::SkProcessorBase& p)
{
    trimPalette();
    return sk::rite2::makeEditor<TrimEditor> (static_cast<TrimProcessor&> (p));
}

//==============================================================================
// the meters down one side of the screen: a thin bar per channel, RMS filled and the peak as a line (in on the left, out on the right)
void TrimStage::meters (juce::Graphics& g, juce::Rectangle<float> r, bool out)
{
    const auto& P = sk::rite::screenOrPal();
    int ch[8]; int n = 0;
    for (int c = 0; c < 8; ++c) if (hasSlot (c)) ch[n++] = c;
    if (n == 0) return;
    g.setColour (P.dim); g.setFont (mono (8.0f));
    g.drawText (out ? "OUT" : "IN", r.withHeight (12.0f), juce::Justification::centred, false);
    const auto a = r.withTrimmedTop (16.0f).withTrimmedBottom (14.0f);
    const float bw = a.getWidth() / (float) n;
    float loudest = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const int c = ch[i];
        const float x = a.getX() + bw * (float) i + 0.5f, w = juce::jmax (1.5f, bw - 1.5f);
       #ifdef SK_GRIMOIRE
        g.setColour (juce::Colours::black.withAlpha (0.62f)); g.fillRect (x, a.getY(), w, a.getHeight());
        g.setColour (sk::gm::col (sk::gm::screenTheme().gold, 0.3f)); g.drawRect (juce::Rectangle<float> (x, a.getY(), w, a.getHeight()), 0.8f);
       #else
        g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRect (x, a.getY(), w, a.getHeight());
       #endif
        const float pkLin = haveView ? (out ? view.outPk[c] : view.inPk[c]) : 0.0f;
        const float rms = haveView && out ? meterPos (view.outRms[c]) : 0.0f, pk = meterPos (pkLin);
        loudest = juce::jmax (loudest, pkLin);
        if (out) { g.setColour (P.accent.withAlpha (0.8f)); g.fillRect (x, a.getBottom() - a.getHeight() * rms, w, a.getHeight() * rms); }
       #ifdef SK_GRIMOIRE
        else { g.setColour (P.accent.withAlpha (0.8f)); g.fillRect (x, a.getBottom() - a.getHeight() * pk, w, a.getHeight() * pk); }
       #else
        else { g.setColour (P.dim.withAlpha (0.55f)); g.fillRect (x, a.getBottom() - a.getHeight() * pk, w, a.getHeight() * pk); }
       #endif
        g.setColour (pk >= 0.999f ? juce::Colour (0xffff5a4a) : P.ink); g.fillRect (x, a.getBottom() - a.getHeight() * pk - 1.0f, w, 2.0f);
    }
    g.setColour (P.dim); g.setFont (mono (7.5f));
    g.drawText (haveView ? dbText (loudest) : juce::String ("--"), juce::Rectangle<float> (r.getX() - 6.0f, a.getBottom() + 2.0f, r.getWidth() + 12.0f, 10.0f), juce::Justification::centred, false);
}

// the goniometer: Side across, Mid up (a mono sound is a vertical line, anti-phase a flat one)
void TrimStage::gonio (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& P = sk::rite::screenOrPal();
    const float side = juce::jmin (r.getWidth(), r.getHeight());
    const auto sq = juce::Rectangle<float> (side, side).withCentre (r.getCentre());
    const float cx = sq.getCentreX(), cy = sq.getCentreY(), R = side * 0.5f - 4.0f;
   #ifdef SK_GRIMOIRE
    {
        const auto disc = juce::Rectangle<float> (R * 2.0f + 8.0f, R * 2.0f + 8.0f).withCentre ({ cx, cy });
        const auto gold = sk::gm::col (sk::gm::screenTheme().gold);
        g.setColour (juce::Colour (0xff0b0e0e)); g.fillEllipse (disc);
        g.setColour (gold.withAlpha (0.75f)); g.drawEllipse (disc, 1.2f);
        g.setColour (gold.withAlpha (0.25f)); g.drawEllipse (disc.reduced (5.0f), 0.8f);
        sk::rite2::tickRing (g, { cx, cy }, R - 1.0f, 48, 2.6f, gold.withAlpha (0.45f), 0.0f, 6, 0.9f);
    }
   #else
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (sq.reduced (2.0f));
    sk::rite2::tickRing (g, { cx, cy }, R, 48, 3.0f, P.line.withAlpha (0.8f), 0.0f, 6, 1.0f);
   #endif
    g.setColour (P.line.withAlpha (0.6f));
    g.drawLine (cx - R, cy, cx + R, cy, 1.0f); g.drawLine (cx, cy - R, cx, cy + R, 1.0f);
    g.drawLine (cx - R * 0.7071f, cy - R * 0.7071f, cx + R * 0.7071f, cy + R * 0.7071f, 0.8f); g.drawLine (cx - R * 0.7071f, cy + R * 0.7071f, cx + R * 0.7071f, cy - R * 0.7071f, 0.8f);
    g.setColour (P.dim); g.setFont (mono (7.5f));
    g.drawText ("M", juce::Rectangle<float> (cx - 8.0f, sq.getY() + 6.0f, 16.0f, 10.0f), juce::Justification::centred, false);
    g.drawText ("L", juce::Rectangle<float> (cx - R * 0.74f - 8.0f, cy - R * 0.74f - 2.0f, 16.0f, 10.0f), juce::Justification::centred, false);
    g.drawText ("R", juce::Rectangle<float> (cx + R * 0.74f - 8.0f, cy - R * 0.74f - 2.0f, 16.0f, 10.0f), juce::Justification::centred, false);
    g.drawText ("S", juce::Rectangle<float> (sq.getRight() - 18.0f, cy + 2.0f, 12.0f, 10.0f), juce::Justification::centred, false);
    if (! haveView) return;
    // a fixed scale: the radius is R * sqrt (level), so the rings are -12 dB (half way) and -24 dB (a quarter); full scale reaches the edge
    const float k = R;
    g.setColour (P.line.withAlpha (0.45f));
    g.drawEllipse (cx - R * 0.5f, cy - R * 0.5f, R, R, 0.8f); g.drawEllipse (cx - R * 0.25f, cy - R * 0.25f, R * 0.5f, R * 0.5f, 0.8f);
    g.setColour (P.dim); g.setFont (mono (7.0f));
    g.drawText ("-12", juce::Rectangle<float> (cx + R * 0.5f * 0.7071f + 1.0f, cy + R * 0.5f * 0.7071f - 4.0f, 18.0f, 9.0f), juce::Justification::left, false);
    g.drawText ("-24", juce::Rectangle<float> (cx + R * 0.25f * 0.7071f + 1.0f, cy + R * 0.25f * 0.7071f - 4.0f, 18.0f, 9.0f), juce::Justification::left, false);
    for (int j = 0; j < Dsp::kGonio; ++j)
    {
        const int i = (view.gpos + j) % Dsp::kGonio;
        const float sx = view.gx[i], my = view.gy[i];
        const float m = std::sqrt (sx * sx + my * my);
        if (m < 1.0e-6f) continue;
        const float s = k * std::sqrt (juce::jmin (1.0f, m)) / m;
        const float age = (float) j / (float) Dsp::kGonio;
        g.setColour (P.accent2.withAlpha (0.12f + 0.75f * age));
        g.fillRect (cx + sx * s - 0.8f, cy - my * s - 0.8f, 1.6f, 1.6f);
    }
}

// what Auto Balance does by now, in words: "Right up 4.1 dB"
static juce::String balanceText (float fix)
{
    return std::abs (fix) < 0.05f ? juce::String ("Left = Right") : (fix > 0.0f ? "Right" : "Left") + juce::String (" up ") + juce::String (std::abs (fix), 1) + " dB";
}

// Auto Balance's sign under the goniometer: an outline that fills while it listens, a solid plate with a padlock once it is locked
void TrimStage::balance (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& P = sk::rite::screenOrPal();
    const int st = haveView ? view.balState : (int) Balance::waiting;
    const bool lock = st == Balance::locked;
    if (lock)
    {
        g.setColour (P.accent); g.fillRoundedRectangle (r, 3.0f);
        const auto ink = juce::Colour (0xff0b1513);
        const float x = r.getX() + 13.0f, y = r.getCentreY();
        g.setColour (ink);
        g.fillRoundedRectangle (x - 4.0f, y - 1.0f, 8.0f, 6.0f, 1.0f);
        juce::Path bow; bow.startNewSubPath (x - 2.4f, y); bow.lineTo (x - 2.4f, y - 2.8f); bow.cubicTo (x - 2.4f, y - 6.0f, x + 2.4f, y - 6.0f, x + 2.4f, y - 2.8f); bow.lineTo (x + 2.4f, y);
        g.strokePath (bow, juce::PathStrokeType (1.4f));
        g.setFont (mono (9.5f));
        g.drawFittedText ("LOCKED:  " + balanceText (view.balFixDb).toUpperCase().replace ("DB", "dB"), r.withTrimmedLeft (22.0f).withTrimmedRight (8.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        return;
    }
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r, 3.0f);
    const float prog = haveView ? juce::jlimit (0.0f, 1.0f, view.balProgress) : 0.0f;
    if (prog > 0.0f)
    {
        juce::Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (r.withWidth (r.getWidth() * prog).getSmallestIntegerContainer());
        g.setColour (P.accent.withAlpha (0.28f)); g.fillRoundedRectangle (r, 3.0f);
    }
    g.setColour (P.accent.withAlpha (0.6f)); g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
    g.setColour (P.ink); g.setFont (mono (9.0f));
    g.drawFittedText (st == Balance::waiting ? "BALANCE: WAITING FOR SOUND" : st == Balance::oneSide ? "BALANCE: ONLY ONE SIDE HAS SOUND"
                        : st == Balance::moving ? "BALANCE: THE SIDES KEEP MOVING" : "BALANCE: LISTENING", r.reduced (6.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

void TrimStage::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::screenOrPal();
    const auto r = getLocalBounds().toFloat();
    sk::rite2::drawWell (g, r);
    meters (g, { 10.0f, 10.0f, 34.0f, 220.0f }, false);
    meters (g, { r.getRight() - 44.0f, 10.0f, 34.0f, 220.0f }, true);
    const bool pair = hasSlot (0) && hasSlot (1);
   #ifdef SK_GRIMOIRE
    const auto mid = juce::Rectangle<float> (52.0f, 8.0f, r.getWidth() - 104.0f, 196.0f);   
   #else
    const auto mid = juce::Rectangle<float> (52.0f, 8.0f, r.getWidth() - 104.0f, 214.0f);
   #endif
    if (! pair)
    {
        g.setColour (P.dim); g.setFont (mono (9.0f));
        g.drawFittedText ("A MONO TRACK: NO PAIR TO SHOW", mid.toNearestInt(), juce::Justification::centred, 2);
        return;
    }
    gonio (g, mid);
    if (typed.getParam (pAutoBal) > 0.5f) balance (g, juce::Rectangle<float> (176.0f, 17.0f).withCentre ({ r.getCentreX(), 221.0f }));
    // the correlation bar, -1 to +1
    const float corr = haveView ? view.corr : 1.0f;
    const auto bar = juce::Rectangle<float> (56.0f, 238.0f, r.getWidth() - 112.0f, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (bar, 3.0f);
    g.setColour (P.line); g.fillRect (bar.getCentreX() - 0.5f, bar.getY() - 2.0f, 1.0f, bar.getHeight() + 4.0f);
    const float x = bar.getCentreX() + bar.getWidth() * 0.5f * corr;
    const auto red = juce::Colour (0xffff5a4a);
    const bool silent = ! haveView || view.silent;
    if (! silent)
    {
        g.setColour ((corr < 0.0f ? red : P.accent).withAlpha (0.8f));
        g.fillRect (juce::jmin (x, bar.getCentreX()), bar.getY() + 1.5f, std::abs (x - bar.getCentreX()), bar.getHeight() - 3.0f);
        g.setColour (P.ink); g.fillRect (x - 1.0f, bar.getY() - 1.0f, 2.0f, bar.getHeight() + 2.0f);
    }
    g.setColour (P.dim); g.setFont (mono (7.5f));
    g.drawText ("-1", bar.translated (-16.0f, 0.0f).withWidth (14.0f), juce::Justification::centredRight, false);
    g.drawText ("+1", bar.translated (bar.getWidth() + 2.0f, 0.0f).withWidth (14.0f), juce::Justification::centredLeft, false);
    // the readouts under it
    g.setFont (mono (8.5f));
    const auto ln = juce::Rectangle<float> (14.0f, 252.0f, r.getWidth() - 28.0f, 14.0f);
    g.setColour (corr < -0.2f ? red : P.ink);
    g.drawText ("CORR " + (silent ? juce::String ("--") : (corr >= 0.0f ? "+" : "") + juce::String (corr, 2)), ln, juce::Justification::centredLeft, false);
    g.setColour (P.ink);
    g.drawText ("SIDE " + (silent ? juce::String ("--") : (view.balDb <= -59.5f ? juce::String ("-INF") : signedDb (view.balDb).toUpperCase())), ln, juce::Justification::centred, false);
    const bool loses = haveView && ! silent && view.monoDb < -3.0f;
    g.setColour (loses ? red : P.ink);
    g.drawText ("MONO " + (silent ? juce::String ("--") : signedDb (view.monoDb).toUpperCase()), ln, juce::Justification::centredRight, false);
}

//==============================================================================
TrimEditor::TrimEditor (TrimProcessor& p)
    : Editor (p, { "Trim", kAbout, trimMark, "gain, polarity, mid and side" }), typed (p), stage (p)
{
    setStage (stage);

    // the left cells: Input Gain, the front pair's flip, the nudge
    auto& gain = cell (false, 0, pGain, "Input Gain", Icon::gain);
    gain.valueFn = [this] { return gainText (typed.getParam (pGain)); };
    auto& flip = cell (false, 1, -1, "Flip", Icon::polarity);
    flip.tip = "Polarity of the front pair. Every channel of 5.1 and 7.1 has its own flip under the gear.";
    flip.setTooltip (flip.tip);
    flip.valueFn = [this]
    {
        const bool l = typed.getParam (pFlip0) > 0.5f, r = typed.getParam (pFlip1) > 0.5f;
        return juce::String (l && r ? "L + R" : (l ? "Left" : (r ? "Right" : "Off")));
    };
    flip.subFn = [this]
    {
        int more = 0;
        for (int c = 2; c < 8; ++c) if (typed.getParam (pFlip0 + c) > 0.5f) ++more;
        return more > 0 ? "+" + juce::String (more) + " more" : juce::String();
    };
    flip.litFn = [this] { for (int c = 0; c < 8; ++c) if (typed.getParam (pFlip0 + c) > 0.5f) return true; return false; };
    flip.menuFn = [this] (juce::PopupMenu& m)
    {
        const bool l = typed.getParam (pFlip0) > 0.5f, r = typed.getParam (pFlip1) > 0.5f;
        m.addItem (1, "Off", true, ! l && ! r);
        m.addItem (2, "Left", true, l && ! r);
        m.addItem (3, "Right", true, r && ! l);
        m.addItem (4, "Both", true, l && r);
        m.addSeparator();
        m.addItem (5, "Every channel...");
    };
    flip.pickFn = [this] (int r)
    {
        if (r == 5) { openSettingsPage (1); return; }
        typed.setParamFromUi (pFlip0, (r == 2 || r == 4) ? 1.0f : 0.0f);
        typed.setParamFromUi (pFlip1, (r == 3 || r == 4) ? 1.0f : 0.0f);
    };
    cell (false, 2, pNudge, "Nudge", Icon::clock).subFn = [this]
    {
        if (! stage.haveView) return juce::String();
        const float smp = juce::jmax (stage.view.nudgeL, stage.view.nudgeR);
        return smp < 0.005f ? juce::String() : juce::String (smp, 1) + " smp " + (stage.view.nudgeR > stage.view.nudgeL ? "on R" : "on L");
    };

    // the right cells: Mono Below, the check, Auto Gain
    cell (true, 0, pMonoBelow, "Mono Below", Icon::lowcut).valueFn = [this]
    {
        const float hz = typed.getParam (pMonoBelow);
        return hz < 0.5f ? juce::String ("Off") : juce::String (juce::roundToInt (hz)) + " Hz";
    };
    cell (true, 1, pCheck, "Check", Icon::rings).litFn = [this] { return typed.getParam (pCheck) > 0.5f; };
    // Auto: Auto Gain and Auto Balance, each on or off from the menu
    auto& au = cell (true, 2, -1, "Auto", Icon::autoGain);
    au.tip = "Auto Gain holds the level the mid/side tools would change. Auto Balance evens out a lopsided recording (left against right): it listens for a second or two, then locks.";
    au.setTooltip (au.tip);
    au.valueFn = [this]
    {
        const bool g = typed.getParam (pAuto) > 0.5f, b = typed.getParam (pAutoBal) > 0.5f;
        return juce::String (g && b ? "Gain + Bal" : (g ? "Gain" : (b ? "Balance" : "Off")));
    };
    au.subFn = [this]
    {
        if (! stage.haveView) return juce::String();
        juce::String t;
        if (typed.getParam (pAuto) > 0.5f) t << signedDb (stage.view.autoDb);
        if (typed.getParam (pAutoBal) > 0.5f)
        {
            const float f = stage.view.balFixDb;
            if (t.isNotEmpty()) t << " . ";
            if (stage.view.balState != Balance::locked) t << "listening";
            else t << "locked " << (std::abs (f) < 0.05f ? juce::String ("L = R") : (f > 0.0f ? "R +" : "L +") + juce::String (std::abs (f), 1));
        }
        return t;
    };
    au.litFn = [this] { return typed.getParam (pAuto) > 0.5f || typed.getParam (pAutoBal) > 0.5f; };
    au.menuFn = [this] (juce::PopupMenu& m)
    {
        m.addItem (1, "Auto Gain", true, typed.getParam (pAuto) > 0.5f);
        m.addItem (2, "Auto Balance (left against right)", true, typed.getParam (pAutoBal) > 0.5f);
        m.addSeparator();
        m.addItem (5, "Balance: listen again", typed.getParam (pAutoBal) > 0.5f);
        m.addItem (4, "Hold Balance (lock it now)", true, typed.getParam (pBalHold) > 0.5f);
        m.addItem (3, "Balance Range...");
    };
    au.pickFn = [this] (int r)
    {
        if (r == 1) typed.setParamFromUi (pAuto, typed.getParam (pAuto) > 0.5f ? 0.0f : 1.0f);
        if (r == 2) typed.setParamFromUi (pAutoBal, typed.getParam (pAutoBal) > 0.5f ? 0.0f : 1.0f);
        if (r == 3) openSettingsPage (0);
        if (r == 5) typed.sendCommand (Dsp::cmdListenAgain);
        if (r == 4) typed.setParamFromUi (pBalHold, typed.getParam (pBalHold) > 0.5f ? 0.0f : 1.0f);
    };

    // the knobs: Mid, Width, Side
    knob (0, pMidGain, "Mid");
    knob (1, pWidth, "Width");
    knob (2, pSideGain, "Side");

    // the switch row: the M/S mode, Solo Mid and Solo Side
    segments ({ { "Stereo", Icon::width }, { "Encode", Icon::none }, { "Decode", Icon::none } }).bindChoice (p, pMsMode);
    pill (pMidSolo, "Solo Mid");
    pill (pSideSolo, "Solo Side");

    // the foot: Fine Trim and the Fader
    footRow (0, pTrim, "Fine Trim");
    footRow (1, pFader, "Fader").valueFn = [] (double v) { return gainText ((float) v); };

    // the gear: Balance Range, the Fader's glide, the mutes, DC and the swaps, then every channel's flip
    firstPageTitle ("Settings");
    setting (pBalRange);
    setting (pBalHold);
    setting (pLimit);
    setting (pCeil);
    setting (pGlide);
    setting (pDc);
    setting (pSwapLR);
    setting (pSwapMS);
    settingsPage ("Mid/side");
    setting (pMidMute);
    setting (pSideMute);
    setting (pSurrMs);
    settingsPage ("Polarity by channel");
    for (int c = 0; c < 8; ++c) setting (pFlip0 + c);
    settingsPage ("Level by channel");
    for (int c = 0; c < 8; ++c) setting (pLvl0 + c);
    settingsPage ("Delay by channel");
    for (int c = 2; c < 8; ++c) setting (pDly2 + c - 2);
    enableLightMode (trimPalette);
}

void TrimEditor::tick()
{
    if (typed.copyView (stage.view)) stage.haveView = true;
}

void TrimEditor::status (juce::String& s)
{
    if (! stage.haveView) return;
    const auto& v = stage.view;
    float out = 0.0f;
    for (int c = 0; c < 8; ++c) if ((v.mask >> c) & 1) out = juce::jmax (out, v.outPk[c]);   // every channel the track has (a mono track has no front pair)
    s = "Out peak " + dbText (out) + " dB   .   TP " + juce::String (v.tpDb, 1) + "   .   " + juce::String (juce::jmax (-99.9f, v.lufsM), 1) + " LUFS-M  " + juce::String (juce::jmax (-99.9f, v.lufsS), 1) + " S";
    if (typed.getParam (pLimit) > 0.5f && v.limDb < -0.1f) s << "   .   Limiter " << juce::String (v.limDb, 1) << " dB";
    else if (v.tpDb > 0.0f) s << "   .   OVER";
    const int ck = (int) std::lround (typed.getParam (pCheck));
    if (ck > 0) s << "   .   Listening: " << kCheckNames[juce::jlimit (0, 3, ck)] << " fold";
    if (typed.getParam (pMidSolo) > 0.5f) s << "   .   Mid solo";
    if (typed.getParam (pSideSolo) > 0.5f) s << "   .   Side solo";
    if (! v.silent && v.monoDb < -3.0f) s << "   .   Mono loses " << juce::String (-v.monoDb, 1) << " dB";
    if (typed.getParam (pAutoBal) > 0.5f && v.balHeard)
        s << "   .   Balance: " << balanceText (v.balFixDb).toLowerCase().replace ("db", "dB") << (v.balState == Balance::locked ? ", locked" : ", listening");
}

void TrimEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    int n = 0;
    const int mask = stage.haveView ? stage.view.mask : 3;
    for (int c = 0; c < 8; ++c) if ((mask >> c) & 1) ++n;
    right = n == 1 ? "Mono" : n == 2 ? "Stereo" : n == 4 ? "Quad" : n == 5 ? "5.0" : n == 6 ? "5.1" : n == 8 ? "7.1" : juce::String (n) + " channels";
    right << "   .   0 ms latency";
}
