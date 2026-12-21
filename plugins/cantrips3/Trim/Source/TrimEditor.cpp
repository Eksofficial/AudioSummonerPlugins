#include "TrimEditor.h"
#include <cmath>

using namespace trm;
using namespace sk::con;

juce::AudioProcessorEditor* TrimTraits::createEditor (sk::SkProcessorBase& p)
{
    setColours (juce::Colour (0xff8fe3d0), juce::Colour (0xff3fbfa3), juce::Colour (0xff0f1a19), juce::Colour (0xffe4f5f1), juce::Colour (0xff7fa39b));
    skc::grimoireAccent() = { juce::Colour (0xff8fe3d0), juce::Colour (0xffc8fff2), juce::Colour (0xffd8d2c4), juce::Colour (0xff5fd8bb) };
    auto content = std::make_unique<TrimConsole> (static_cast<TrimProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), TrimConsole::kW, TrimConsole::kH, 0.7f);
}

namespace
{
    float dbOf (float lin) { return 20.0f * std::log10 (juce::jmax (1.0e-6f, lin)); }
    float meterPos (float lin) { return juce::jlimit (0.0f, 1.0f, (dbOf (lin) + 60.0f) / 60.0f); }
    juce::String dbText (float lin) { const float d = dbOf (lin); return d <= -59.5f ? juce::String ("-INF") : juce::String (d, 1); }
}

//==============================================================================
// the meters: a bar per channel, RMS filled and the peak as a line, the input as a thin bar beside it
void TrimConsole::drawMeters (juce::Graphics& g, juce::Rectangle<float> r, bool all)
{
    int ch[8]; int n = 0;
    for (int c = 0; c < 8; ++c) if (hasSlot (c) && (all || c < 2 || ! hasSlot (0))) ch[n++] = c;
    if (n == 0) return;
    const auto a = r.withTrimmedTop (24.0f).withTrimmedBottom (22.0f).reduced (10.0f, 0.0f);
    g.setColour (kTextDim.withAlpha (0.22f));
    for (int dB : { 0, -6, -12, -24, -36, -48 })
    {
        const float y = a.getBottom() - a.getHeight() * (float) (dB + 60) / 60.0f;
        g.drawHorizontalLine ((int) y, a.getX() + 26.0f, a.getRight());
        g.setColour (kTextDim); g.setFont (mono (7.5f)); g.drawText (juce::String (dB), juce::Rectangle<float> (a.getX(), y - 5.0f, 24.0f, 10.0f), juce::Justification::centredRight, false);
        g.setColour (kTextDim.withAlpha (0.22f));
    }
    const auto bars = a.withTrimmedLeft (30.0f);
    const float bw = bars.getWidth() / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const int c = ch[i];
        const float x = bars.getX() + bw * (float) i + 3.0f, w = juce::jmax (6.0f, bw - 6.0f);
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRect (x, a.getY(), w, a.getHeight());
        const float in = haveView ? meterPos (view.inPk[c]) : 0.0f, rms = haveView ? meterPos (view.outRms[c]) : 0.0f, pk = haveView ? meterPos (view.outPk[c]) : 0.0f;
        g.setColour (kTextDim.withAlpha (0.55f)); g.fillRect (x, a.getBottom() - a.getHeight() * in, 3.0f, a.getHeight() * in);
        g.setColour (kLit.withAlpha (0.85f)); g.fillRect (x + 5.0f, a.getBottom() - a.getHeight() * rms, w - 5.0f, a.getHeight() * rms);
        g.setColour (pk >= 0.999f ? kRed : kText); g.fillRect (x + 5.0f, a.getBottom() - a.getHeight() * pk - 1.0f, w - 5.0f, 2.0f);
        g.setColour (kTextDim); g.setFont (mono (8.0f));
        g.drawText (kSlotShort[c], juce::Rectangle<float> (x - 4.0f, a.getBottom() + 3.0f, w + 8.0f, 10.0f), juce::Justification::centred, false);
        if (haveView && n <= 4) { g.setColour (kText); g.drawText (dbText (view.outPk[c]), juce::Rectangle<float> (x - 6.0f, a.getY() - 12.0f, w + 12.0f, 10.0f), juce::Justification::centred, false); }
    }
}

// the goniometer: Side across, Mid up (a mono sound is a vertical line, anti-phase a flat one)
void TrimConsole::drawGonio (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float side = juce::jmin (r.getWidth(), r.getHeight());
    const auto sq = juce::Rectangle<float> (side, side).withCentre (r.getCentre());
    const float cx = sq.getCentreX(), cy = sq.getCentreY(), R = side * 0.5f - 4.0f;
    g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillEllipse (sq.reduced (2.0f));
    g.setColour (kTextDim.withAlpha (0.3f));
    g.drawLine (cx - R, cy, cx + R, cy, 1.0f); g.drawLine (cx, cy - R, cx, cy + R, 1.0f);
    g.drawLine (cx - R * 0.7071f, cy - R * 0.7071f, cx + R * 0.7071f, cy + R * 0.7071f, 0.8f); g.drawLine (cx - R * 0.7071f, cy + R * 0.7071f, cx + R * 0.7071f, cy - R * 0.7071f, 0.8f);
    g.setColour (kTextDim); g.setFont (mono (7.5f));
    g.drawText ("M", juce::Rectangle<float> (cx - 8.0f, sq.getY() + 1.0f, 16.0f, 10.0f), juce::Justification::centred, false);
    g.drawText ("L", juce::Rectangle<float> (cx - R * 0.78f - 8.0f, cy - R * 0.78f - 4.0f, 16.0f, 10.0f), juce::Justification::centred, false);
    g.drawText ("R", juce::Rectangle<float> (cx + R * 0.78f - 8.0f, cy - R * 0.78f - 4.0f, 16.0f, 10.0f), juce::Justification::centred, false);
    if (! haveView) return;
    // the scale follows the loudest of the recent points (a sqrt curve, so quiet sounds still show)
    float mx = 1.0e-4f;
    for (int i = 0; i < Dsp::kGonio; ++i) mx = juce::jmax (mx, std::abs (view.gx[i]), std::abs (view.gy[i]));
    const float k = R / std::sqrt (juce::jmax (0.02f, mx));
    for (int j = 0; j < Dsp::kGonio; ++j)
    {
        const int i = (view.gpos + j) % Dsp::kGonio;
        const float sx = view.gx[i], my = view.gy[i];
        const float m = std::sqrt (sx * sx + my * my);
        if (m < 1.0e-6f) continue;
        const float s = k * std::sqrt (m) / m;
        const float age = (float) j / (float) Dsp::kGonio;
        g.setColour (kLit.withAlpha (0.15f + 0.75f * age));
        g.fillRect (cx + sx * s - 0.8f, cy - my * s - 0.8f, 1.6f, 1.6f);
    }
}

void TrimConsole::drawTop (juce::Graphics& g, juce::Rectangle<float> r)
{
    const bool sm = r.getHeight() < 140.0f;
    const auto left = r.withWidth (r.getWidth() * 0.5f);
    const auto right = r.withTrimmedLeft (r.getWidth() * 0.5f);
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> LEVEL . PEAK AND RMS", left.withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    g.drawText (">> THE IMAGE", right.withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    drawMeters (g, left, true);
    g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect (right.getX(), r.getY() + 8.0f, 1.0f, r.getHeight() - 16.0f);
    // the goniometer on the left of the image, the readouts on the right
    const auto gon = right.withTrimmedTop (22.0f).withTrimmedBottom (6.0f).withWidth (juce::jmin (right.getHeight() - 28.0f, right.getWidth() * 0.5f)).translated (8.0f, 0.0f);
    drawGonio (g, gon);
    const auto rd = right.withTrimmedLeft (gon.getWidth() + 22.0f).withTrimmedTop (26.0f).withTrimmedRight (12.0f);
    if (! hasSlot (0) || ! hasSlot (1)) { g.setColour (kTextDim); g.setFont (mono (9.0f)); g.drawFittedText ("A MONO TRACK: NO PAIR TO SHOW", rd.toNearestInt(), juce::Justification::topLeft, 3); return; }
    // the phase correlation bar, -1 to +1
    const float corr = haveView ? view.corr : 1.0f;
    g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("CORRELATION", rd.withHeight (12.0f), juce::Justification::centredLeft, false);
    g.setColour (corr < -0.2f ? kRed : kText); g.setFont (mono (10.0f));
    g.drawText (haveView && view.silent ? juce::String ("--") : juce::String (corr, 2), rd.withHeight (12.0f), juce::Justification::centredRight, false);
    const auto bar = juce::Rectangle<float> (rd.getX(), rd.getY() + 16.0f, rd.getWidth(), 10.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRect (bar);
    g.setColour (kTextDim.withAlpha (0.5f)); g.fillRect (bar.getCentreX() - 0.5f, bar.getY(), 1.0f, bar.getHeight());
    {
        const float x = bar.getCentreX() + bar.getWidth() * 0.5f * corr;
        g.setColour ((corr < 0.0f ? kRed : kLit).withAlpha (0.8f));
        g.fillRect (juce::jmin (x, bar.getCentreX()), bar.getY() + 2.0f, std::abs (x - bar.getCentreX()), bar.getHeight() - 4.0f);
        g.setColour (kText); g.fillRect (x - 1.0f, bar.getY(), 2.0f, bar.getHeight());
    }
    g.setColour (kTextDim); g.setFont (mono (7.5f));
    g.drawText ("-1", bar.translated (0.0f, 11.0f).withHeight (9.0f), juce::Justification::centredLeft, false);
    g.drawText ("+1", bar.translated (0.0f, 11.0f).withHeight (9.0f), juce::Justification::centredRight, false);
    if (sm) return;
    // the Mid/Side balance: how loud the Side is against the Mid
    const float bal = haveView ? view.balDb : -60.0f;
    const auto br = rd.withTrimmedTop (48.0f);
    g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("SIDE / MID", br.withHeight (12.0f), juce::Justification::centredLeft, false);
    g.setColour (kText); g.setFont (mono (10.0f));
    g.drawText (haveView && view.silent ? juce::String ("--") : (bal <= -59.5f ? juce::String ("MONO") : juce::String (bal, 1) + " DB"), br.withHeight (12.0f), juce::Justification::centredRight, false);
    const auto bb = juce::Rectangle<float> (br.getX(), br.getY() + 16.0f, br.getWidth(), 10.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRect (bb);
    // a share: 0 all Mid, 1 all Side
    const float share = haveView && ! view.silent ? 1.0f / (1.0f + std::pow (10.0f, -bal / 10.0f)) : 0.0f;
    g.setColour (kLit.withAlpha (0.55f)); g.fillRect (bb.withWidth (bb.getWidth() * (1.0f - share)));
    g.setColour (kText.withAlpha (0.55f)); g.fillRect (bb.withTrimmedLeft (bb.getWidth() * (1.0f - share)));
    g.setColour (kTextDim); g.setFont (mono (7.5f));
    g.drawText ("MID", bb.translated (0.0f, 11.0f).withHeight (9.0f), juce::Justification::centredLeft, false);
    g.drawText ("SIDE", bb.translated (0.0f, 11.0f).withHeight (9.0f), juce::Justification::centredRight, false);
    // what a mono fold loses, and what Auto Gain is doing
    drawMono (g, rd.withTrimmedTop (96.0f).withHeight (34.0f));
    if (typed.getParam (pAuto) > 0.5f && haveView)
    {
        g.setColour (kTextDim); g.setFont (mono (8.5f));
        g.drawText ("AUTO GAIN " + juce::String (view.autoDb >= 0.0f ? "+" : "") + juce::String (view.autoDb, 1) + " DB", rd.withTrimmedTop (140.0f).withHeight (12.0f), juce::Justification::centredLeft, false);
    }
}

// the safe-mono check: what folding the pair to mono loses (0 dB for a mono sound, -3 dB for wide noise, far below for anti-phase)
void TrimConsole::drawMono (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float m = haveView ? view.monoDb : 0.0f;
    const bool silent = ! haveView || view.silent;
    const juce::String verdict = silent ? "MONO --" : (m > -3.5f ? "MONO SAFE" : (m > -6.0f ? "MONO: CHECK" : "MONO: LOSS"));
    g.setColour (silent ? kTextDim : (m > -3.5f ? kLit : (m > -6.0f ? kText : kRed))); g.setFont (mono (10.5f));
    g.drawText (verdict, r.withHeight (14.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText (silent ? juce::String ("A MONO FOLD LOSES --") : ("A MONO FOLD LOSES " + juce::String (-juce::jmax (-60.0f, m), 1) + " DB"), r.withTrimmedTop (16.0f).withHeight (12.0f), juce::Justification::centredLeft, false);
}

void TrimConsole::drawLayout (juce::Graphics& g, juce::Rectangle<float> r)
{
    int n = 0; for (int c = 0; c < 8; ++c) if (hasSlot (c)) ++n;
    const juce::String lay = n == 1 ? "MONO" : (n == 2 ? "STEREO" : (n == 4 ? "QUAD" : (n == 5 ? "5.0" : (n == 6 ? "5.1" : (n == 8 ? "7.1" : juce::String (n) + " CHANNELS")))));
    g.setColour (kText); g.setFont (mono (10.0f)); g.drawText ("THIS TRACK: " + lay, r.reduced (10.0f, 6.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    juce::String flips;
    for (int c = 0; c < 8; ++c) if (hasSlot (c) && typed.getParam (pFlip0 + c) > 0.5f) flips << kSlotShort[c] << " ";
    g.drawFittedText ("FLIPPED: " + (flips.isEmpty() ? juce::String ("NONE") : flips.trim()) + ". The mid/side tools, the nudge and the check work on the front pair. Swap L/R swaps every left and right pair.",
                      r.reduced (10.0f, 6.0f).withTrimmedTop (18.0f).toNearestInt(), juce::Justification::topLeft, 4);
}

//==============================================================================
// a value cell that reads -INF at the bottom of its range
sk::con::GlassHit* TrimConsole::gainCell (juce::Rectangle<int> r, const juce::String& top, int param)
{
    GlassCell c; c.r = r; c.top = [top] { return top; };
    c.big = [this, param]
    {
        const float v = typed.getParam (param);
        if (v <= kGainFloor + 0.05f) return juce::String ("-INF DB");
        return skc::formatValue (typed.info (param), v).toUpperCase();
    };
    c.gauge = [this, param] { return normOf (param); };
    auto* h = addCell (std::move (c));
    makeValue (h, [param] { return param; });
    h->setTooltip (typed.paramHelp (param) + " Drag up and down; double-click resets; right-click locks it from RND.");
    sk::help::setTipTitle (*h, juce::String (typed.info (param).name));
    return h;
}

void TrimConsole::tick()
{
    if (typed.copyView (view)) haveView = true;
    { float m8[8]; const int mk = typed.copyMeters (m8); float w8[8]; typed.copyWetMeters (w8); meters.update (m8, mk, w8); }
}

TrimConsole::TrimConsole (TrimProcessor& p) : Console (p, "Trim", "Gain . polarity . mid / side", kW, kH), typed (p)
{
    footFaders (-1, pFader);                                                       // the Fader, long, at the foot of every page

    //==========================================================================
    // MAIN. The glass: the meters and the image, with Input Gain, Fine Trim, Auto Gain | Width, Mono Below, Check as cells.
    {
        const juce::Rectangle<int> G (30, 72, 840, 264);
        panel ({ 20, 64, 860, 280 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawTop (g, pad); });
        gainCell (cellRect (G, false, 0), "INPUT GAIN", pGain);
        valueCell (cellRect (G, false, 1), "FINE TRIM", pTrim);
        toggleCell (cellRect (G, false, 2), "AUTO GAIN", pAuto);
        valueCell (cellRect (G, true, 0), "WIDTH", pWidth);
        valueCell (cellRect (G, true, 1), "MONO BELOW", pMonoBelow);
        choiceCell (cellRect (G, true, 2), "CHECK", pCheck);
    }
    card ({ 20, 352, 216, 188 }, "POLARITY . NUDGE");
    toggleKey (pFlip0, "FLIP L", { 28, 376, 98, 32 }, 10.5f);
    toggleKey (pFlip1, "FLIP R", { 130, 376, 98, 32 }, 10.5f);
    dial (pNudge, "Nudge", { 28, 414, 96, 82 });
    screen ({ 130, 418, 98, 114 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const float nd = typed.getParam (pNudge);
        const double sr = haveView ? view.sr : 48000.0;
        g.setColour (kText); g.setFont (mono (10.0f));
        g.drawText (std::abs (nd) < 0.005f ? juce::String ("IN TIME") : (nd > 0.0f ? juce::String ("R LATER") : juce::String ("L LATER")), r.reduced (6.0f, 6.0f).withHeight (14.0f), juce::Justification::centred, false);
        g.setColour (kTextDim); g.setFont (mono (8.5f));
        g.drawText (juce::String (std::abs (nd) * 0.001 * sr, 1) + " SAMPLES", r.reduced (6.0f, 6.0f).withTrimmedTop (18.0f).withHeight (12.0f), juce::Justification::centred, false);
        g.drawFittedText ("Line the pair up, then flip if it still thins out.", r.reduced (6.0f, 6.0f).withTrimmedTop (38.0f).toNearestInt(), juce::Justification::centredTop, 5);
    });
    label ("MORE ON EXTRAS", { 28.0f, 500.0f, 98.0f, 34.0f }, true);

    card ({ 244, 352, 300, 188 }, "MID / SIDE");
    choiceKeys (pMsMode, { "Stereo", "Encode", "Decode" }, { 252, 376, 92, 28 }, 96, 0, 9.5f);
    dial (pMidGain, "Mid", { 252, 412, 96, 82 });
    dial (pSideGain, "Side", { 348, 412, 96, 82 });
    toggleKey (pMidMute, "MUTE M", { 448, 412, 88, 26 }, 9.5f);
    toggleKey (pSideMute, "MUTE S", { 448, 441, 88, 26 }, 9.5f);
    toggleKey (pMidSolo, "SOLO M", { 448, 470, 88, 26 }, 9.5f);
    toggleKey (pSideSolo, "SOLO S", { 448, 499, 88, 26 }, 9.5f);
    label ("WIDTH AND MONO BELOW ON THE GLASS", { 252.0f, 500.0f, 192.0f, 34.0f }, true);

    card ({ 552, 352, 160, 188 }, "CHECK");
    {
        const char* nm[3] = { "MONO", "LT/RT", "LO/RO" };
        for (int i = 0; i < 3; ++i)
            key (nm[i], { 560, 376 + 34 * i, 144, 30 }, 10.5f, [this, i] { return juce::roundToInt (typed.getParam (pCheck)) == i + 1; },
                 [this, i] { typed.setParamFromUi (pCheck, juce::roundToInt (typed.getParam (pCheck)) == i + 1 ? 0.0f : (float) (i + 1)); },
                 juce::String (typed.paramHelp (pCheck)) + " Click again to go back to the real output.");
    }
    screen ({ 560, 480, 144, 52 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawMono (g, r.reduced (8.0f, 6.0f)); });

    card ({ 720, 352, 160, 188 }, "EXTRAS");
    toggleKey (pDc, "DC REMOVE", { 728, 376, 144, 30 }, 10.0f);
    toggleKey (pSwapLR, "SWAP L/R", { 728, 410, 144, 30 }, 10.0f);
    toggleKey (pSwapMS, "SWAP M/S", { 728, 444, 144, 30 }, 10.0f);
    screen ({ 728, 480, 144, 52 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (kTextDim); g.setFont (mono (8.5f));
        g.drawFittedText ("Swap M/S turns the middle out to the sides: weird stereo for free.", r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 4);
    });

    //==========================================================================
    // EXTRAS. The glass: every channel's meter, with Fader Glide, Nudge, M/S Mode | Mid Gain, Side Gain, Width as cells. Under it: a flip for
    // every channel of the track (the ones the track does not have are greyed) and what the track is.
    beginPage (1);
    {
        const juce::Rectangle<int> G (30, 72, 840, 264);
        panel ({ 20, 64, 860, 280 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            g.setColour (kText); g.setFont (mono (11.0f));
            g.drawText (">> EVERY CHANNEL . OUT (THE THIN BAR IS IN)", pad.withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
            drawMeters (g, pad, true);
        });
        valueCell (cellRect (G, false, 0), "FADER GLIDE", pGlide);
        valueCell (cellRect (G, false, 1), "NUDGE", pNudge);
        choiceCell (cellRect (G, false, 2), "M/S MODE", pMsMode);
        valueCell (cellRect (G, true, 0), "MID GAIN", pMidGain);
        valueCell (cellRect (G, true, 1), "SIDE GAIN", pSideGain);
        valueCell (cellRect (G, true, 2), "WIDTH", pWidth);
    }
    card ({ 20, 352, 860, 188 }, "POLARITY . EVERY CHANNEL");
    for (int c = 0; c < 8; ++c)
    {
        auto* k = key ("FLIP " + juce::String (kSlotShort[c]), { 28 + 106 * c, 378, 100, 40 }, 10.0f, [this, c] { return typed.getParam (pFlip0 + c) > 0.5f; },
                       [this, c] { flip (typed.info (pFlip0 + c).id); }, juce::String (typed.paramHelp (pFlip0 + c)));
        k->enabledIf = [this, c] { return hasSlot (c); };
    }
    screen ({ 28, 428, 844, 104 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawLayout (g, r); });
    beginPage (0);
}
