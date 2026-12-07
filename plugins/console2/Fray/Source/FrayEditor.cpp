#include "FrayEditor.h"
#include <algorithm>
#include <cmath>

using namespace fry;
using namespace sk::con;

juce::AudioProcessorEditor* FrayTraits::createEditor (sk::SkProcessorBase& p)
{
    sk::con::crt = true;
    setColours (juce::Colour (0xfff0a0d8), juce::Colour (0xffe040a8), juce::Colour (0xff181016), juce::Colour (0xfffae4f2), juce::Colour (0xffb48aa8));
    skc::grimoireAccent() = { juce::Colour (0xfff0a0d8), juce::Colour (0xffffd0ee), juce::Colour (0xffd8d2c4), juce::Colour (0xffff60c0) };
    auto content = std::make_unique<FrayConsole> (static_cast<FrayProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), FrayConsole::kW, FrayConsole::kH, 0.7f);
}

static juce::Colour bandColour (int i)
{
    static const juce::uint32 c[3] = { 0xffff6a8a, 0xffffc46b, 0xff6fd0ff };       // low, mid, high
    return juce::Colour (c[juce::jlimit (0, 2, i)]);
}

//==============================================================================
void FrayConsole::drawTop (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> THE CURVE . WHAT THE DRIVE DOES TO A WAVE", r.withHeight (24.0f).withWidth (r.getWidth() * 0.5f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    g.drawText (">> THE TREMOLO . OVER TIME", r.withTrimmedLeft (r.getWidth() * 0.5f).withHeight (24.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    // the curves: a square, the wave in on the bottom, out on the side
    const float side = std::min (r.getHeight() - 36.0f, r.getWidth() * 0.5f - 40.0f);
    const juce::Rectangle<float> a (r.getX() + 20.0f, r.getY() + 28.0f, side, side);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (a);
    g.setColour (kTextDim.withAlpha (0.3f));
    g.drawVerticalLine ((int) a.getCentreX(), a.getY(), a.getBottom()); g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
    g.drawRect (a, 1.0f);
    juce::Path diag; diag.startNewSubPath (a.getX(), a.getBottom()); diag.lineTo (a.getRight(), a.getY());
    g.setColour (kTextDim.withAlpha (0.35f)); g.strokePath (diag, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved));
    if (haveView)
    {
        const int nb = view.bands;
        for (int b = nb - 1; b >= 0; --b)
        {
            juce::Path p;
            for (int i = 0; i < Dsp::kCurve; ++i)
            {
                const float x = a.getX() + a.getWidth() * (float) i / (float) (Dsp::kCurve - 1);
                const float y = a.getCentreY() - juce::jlimit (-1.0f, 1.0f, view.curve[b][i]) * a.getHeight() * 0.5f;
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            g.setColour (nb == 1 ? kLit : bandColour (b)); g.strokePath (p, juce::PathStrokeType (b == 0 || nb == 1 ? 2.2f : 1.6f));
        }
    }
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("IN", juce::Rectangle<float> (a.getRight() - 24.0f, a.getBottom() - 12.0f, 22.0f, 10.0f), juce::Justification::right, false);
    g.drawText ("OUT", juce::Rectangle<float> (a.getX() + 2.0f, a.getY() + 1.0f, 30.0f, 10.0f), juce::Justification::left, false);
    // the key to the colours, to the right of the curves
    const float kx = a.getRight() + 14.0f;
    if (haveView)
    {
        const char* nm[3] = { "LOW", "MID", "HIGH" };
        for (int b = 0; b < (view.bands == 1 ? 1 : 3); ++b)
        {
            const float y = a.getY() + 6.0f + 18.0f * (float) b;
            g.setColour (view.bands == 1 ? kLit : bandColour (b)); g.fillRect (kx, y + 3.0f, 8.0f, 8.0f);
            g.setColour (kText); g.setFont (mono (9.0f));
            g.drawText (view.bands == 1 ? "WHOLE SOUND" : nm[b], juce::Rectangle<float> (kx + 14.0f, y, 90.0f, 14.0f), juce::Justification::centredLeft, false);
        }
    }
    // the tremolo
    const auto t = r.withTrimmedLeft (r.getWidth() * 0.5f + 8.0f).reduced (8.0f, 28.0f).withTrimmedBottom (4.0f).withTrimmedRight (6.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (t);
    g.setColour (kTextDim.withAlpha (0.25f));
    for (int k = 0; k <= 4; ++k) g.drawHorizontalLine ((int) (t.getY() + t.getHeight() * (float) k / 4.0f), t.getX(), t.getRight());
    const float dx = t.getWidth() / (float) (kHist - 1);
    auto line = [&] (const float* src, juce::Colour c, float w)
    {
        juce::Path p;
        for (int i = 0; i < kHist; ++i)
        {
            const int h = (histPos + i) % kHist;
            const float x = t.getX() + i * dx, y = t.getBottom() - t.getHeight() * juce::jlimit (0.0f, 1.0f, src[h]);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (w));
    };
    line (dropHist, juce::Colour (0xffff6a5a).withAlpha (0.8f), 1.2f);
    if (haveView && view.slots >= 2) line (hist[1], juce::Colour (0xff6fd0ff).withAlpha (0.9f), 1.4f);
    line (hist[0], kLit, 1.8f);
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("FULL", juce::Rectangle<float> (t.getX() + 2, t.getY() + 1, 60, 10), juce::Justification::left, false);
    g.drawText ("DIPPED", juce::Rectangle<float> (t.getX() + 2, t.getBottom() - 10, 60, 10), juce::Justification::left, false);
    g.setColour (kText);
    g.drawText ("L", juce::Rectangle<float> (t.getRight() - 90, t.getY() + 1, 24, 10), juce::Justification::right, false);
    g.setColour (juce::Colour (0xff6fd0ff)); g.drawText ("R", juce::Rectangle<float> (t.getRight() - 62, t.getY() + 1, 24, 10), juce::Justification::right, false);
    g.setColour (juce::Colour (0xffff6a5a)); g.drawText ("DROPOUT", juce::Rectangle<float> (t.getRight() - 52, t.getY() + 1, 50, 10), juce::Justification::right, false);
}

void FrayConsole::drawRoom (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> HOW HARD EACH BAND PLAYS", r.withHeight (22.0f).withWidth (260.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    g.drawText (">> THE TREMOLO AT EACH SPEAKER", r.withTrimmedLeft (290.0f).withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const int nb = haveView ? view.bands : 1, sl = haveView ? view.slots : 2;
    const char* bn[3] = { "LOW", "MID", "HIGH" };
    for (int b = 0; b < 3; ++b)
    {
        const float y = r.getY() + 30.0f + 22.0f * (float) b, x = r.getX() + 12.0f, w = 220.0f;
        const bool on = b < nb;
        g.setColour (kTextDim); g.setFont (mono (9.0f));
        g.drawText (nb == 1 ? (b == 0 ? "ALL" : "") : bn[b], juce::Rectangle<float> (x, y, 40.0f, 14.0f), juce::Justification::centredLeft, false);
        if (! on) continue;
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (x + 44.0f, y + 2.0f, w - 44.0f, 10.0f);
        g.setColour (nb == 1 ? kLit : bandColour (b)); g.fillRect (x + 44.0f, y + 2.0f, (w - 44.0f) * (haveView ? view.bandLevel[b] : 0.0f), 10.0f);
    }
    static const char* nm8[8] = { "L", "R", "C", "LFE", "LS", "RS", "LSR", "RSR" };
    const int n = sl >= 8 ? 8 : (sl >= 6 ? 6 : std::max (1, std::min (2, sl)));
    const float x0 = r.getX() + 300.0f, ww = r.getWidth() - 320.0f, bw = ww / 8.0f;
    for (int c = 0; c < 8; ++c)
    {
        const float x = x0 + bw * (float) c + 4.0f, h = r.getHeight() - 58.0f, y0 = r.getY() + 28.0f;
        const bool on = c < n;
        g.setColour (juce::Colours::black.withAlpha (on ? 0.5f : 0.2f)); g.fillRect (x, y0, bw - 8.0f, h);
        if (on && haveView) { g.setColour (kLit.withAlpha (0.9f)); const float m = juce::jlimit (0.0f, 1.0f, view.trM[c]); g.fillRect (x, y0 + h * (1.0f - m), bw - 8.0f, h * m); }
        g.setColour (on ? kText : kTextDim.withAlpha (0.4f)); g.setFont (mono (8.5f));
        g.drawText (nm8[c], juce::Rectangle<float> (x - 4.0f, y0 + h + 2.0f, bw, 12.0f), juce::Justification::centred, false);
    }
}

//==============================================================================
sk::con::Key* FrayConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.0f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); return k;
}

void FrayConsole::tick()
{
    if (typed.copyView (view))
    {
        haveView = true;
        hist[0][histPos] = view.trM[0]; hist[1][histPos] = view.slots >= 2 ? view.trM[1] : view.trM[0]; dropHist[histPos] = view.dropG;
        histPos = (histPos + 1) % kHist;
    }
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}

FrayConsole::FrayConsole (FrayProcessor& p) : Console (p, "Fray", "Drive . tremolo . damage", kW, kH), typed (p)
{
    for (int i = 0; i < kHist; ++i) { hist[0][i] = hist[1][i] = dropHist[i] = 1.0f; }
    panel ({ 20, 64, 860, 170 });
    screen ({ 28, 72, 844, 154 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawTop (g, r); });
    panel ({ 20, 242, 420, 280 }); panel ({ 448, 242, 300, 280 }); panel ({ 756, 242, 124, 280 });
    panel ({ 20, 530, 860, 112 });

    // the drive
    label ("DRIVE", { 34, 247, 200, 14 });
    cycleKey (pMode0, { 28, 266, 98, 26 }); cycleKey (pMode1, { 128, 266, 98, 26 }); cycleKey (pMode2, { 228, 266, 98, 26 }); cycleKey (pBands, { 330, 266, 102, 26 });
    dial (pDrv0, "Low Drive", { 28, 296, 98, 94 }); dial (pDrv1, "Mid Drive", { 128, 296, 98, 94 }); dial (pDrv2, "High Drive", { 228, 296, 98, 94 }); dial (pTone, "Tone", { 330, 296, 100, 94 });
    dial (pMix, "Mix", { 28, 394, 98, 94 }); dial (pOutput, "Output", { 128, 394, 98, 94 });
    toggleKey (pOver, "OVERSAMPLE 2X", { 236, 402, 196, 26 }, 10.0f); toggleKey (pDelta, "DELTA LISTEN", { 236, 434, 196, 26 }, 10.0f);
    {
        auto* n = screen ({ 28, 494, 404, 22 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Mode in the top row of keys, drive under it. In 1 Band only the first (Low) counts.", r.reduced (6.0f, 2.0f).toNearestInt(), juce::Justification::centredLeft, 1); });
        (void) n;
    }
    // the tremolo
    label ("TREMOLO", { 462, 247, 200, 14 });
    cycleKey (pTrMode, { 456, 266, 284, 26 });
    dial (pTrRate, "Rate", { 454, 296, 94, 94 }); dial (pTrDepth, "Depth", { 548, 296, 94, 94 }); dial (pTrShape, "Shape", { 642, 296, 94, 94 });
    dial (pTrSpread, "Spread", { 454, 394, 94, 94 }); dial (pTrToDrv, "To Drive", { 548, 394, 94, 94 });
    toggleKey (pTrSync, "SYNC", { 648, 402, 88, 26 }, 10.0f); cycleKey (pTrNote, { 648, 434, 88, 26 });
    cycleKey (pOrder, { 456, 492, 284, 26 });
    // damage
    label ("DAMAGE", { 770, 247, 100, 14 });
    dial (pDamage, "Damage", { 764, 296, 108, 94 }); dial (pSeed, "Seed", { 764, 394, 108, 94 });

    // the bottom screen
    screen ({ 28, 536, 844, 100 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRoom (g, r); });

    //==========================================================================
    // PAGE 2
    beginPage (1);
    panel ({ 20, 64, 860, 200 }); panel ({ 20, 272, 860, 200 });
    label ("SPLIT AND PUSH", { 34, 69, 300, 14 }); label ("SURROUND", { 34, 277, 300, 14 });
    dial (pX1, "Crossover 1", { 28, 90, 100, 94 }); dial (pX2, "Crossover 2", { 132, 90, 100, 94 }); dial (pBias, "Bias", { 236, 90, 100, 94 }); dial (pFollow, "Follow", { 340, 90, 100, 94 });
    {
        auto* n = screen ({ 28, 190, 844, 66 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("The crossovers split the sound for 3 Bands (Low | Mid | High). Bias pushes the wave off centre before the drive for even harmonics (the DC it makes is taken out). Follow lets the sound's own level move the drive: positive drives the loud parts harder, negative the quiet parts.", r.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 6); });
        (void) n;
    }
    toggleKey (pLfe, "DRIVE THE LFE TOO", { 28, 300, 260, 34 }, 10.5f);
    {
        auto* n = screen ({ 300, 296, 572, 168 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            const int sl = haveView ? view.slots : 2;
            g.setColour (kTextDim); g.setFont (mono (9.0f));
            g.drawText (sl >= 6 ? "SURROUND TRACK:" : "STEREO TRACK:", r.reduced (10.0f, 6.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
            g.setColour (kText); g.setFont (mono (9.5f));
            g.drawFittedText ("Every channel is driven on its own with the same settings. Spread turns the tremolo out of step from speaker to speaker: on stereo the right is that many degrees behind the left; on 5.1 and 7.1 the dip travels round the room (L, C, R, then the surrounds), and 360 is one full turn. The LFE passes untouched unless you switch it on. The random modes and Damage use the Seed, so the same number gives the same pattern.",
                              r.reduced (10.0f, 6.0f).withTrimmedTop (22.0f).toNearestInt(), juce::Justification::topLeft, 10);
        });
        (void) n;
    }
    beginPage (0);
}
