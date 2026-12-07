#include "VaultEditor.h"
#include <algorithm>
#include <cmath>

using namespace vlt;
using namespace sk::con;

juce::AudioProcessorEditor* VaultTraits::createEditor (sk::SkProcessorBase& p)
{
    sk::con::crt = true;
    setColours (juce::Colour (0xff9fb8f0), juce::Colour (0xff6a7ee8), juce::Colour (0xff10121e), juce::Colour (0xffe6ecfc), juce::Colour (0xff8a98c0));
    skc::grimoireAccent() = { juce::Colour (0xff9fb8f0), juce::Colour (0xffd0dcff), juce::Colour (0xffd8d2c4), juce::Colour (0xff7f9cff) };
    auto content = std::make_unique<VaultConsole> (static_cast<VaultProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), VaultConsole::kW, VaultConsole::kH, 0.7f);
}

//==============================================================================
void VaultConsole::drawTop (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> THE DECAY MAP . HOW LONG EACH PART RINGS", r.withHeight (24.0f).withWidth (r.getWidth() * 0.55f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    g.drawText (">> THE ROOM . 16 LINES", r.withTrimmedLeft (r.getWidth() * 0.58f).withHeight (24.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    // the decay map: a log frequency axis, the four bands as steps, seconds up
    const auto a = r.withWidth (r.getWidth() * 0.55f).reduced (20.0f, 28.0f).withTrimmedBottom (8.0f).withTrimmedRight (6.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (a);
    float mx = 1.0f; if (haveView) for (int b = 0; b < 4; ++b) mx = std::max (mx, view.rt[b]);
    mx = std::max (2.0f, std::ceil (mx));
    g.setColour (kTextDim.withAlpha (0.25f));
    for (int k = 0; k <= 4; ++k) g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * (float) k / 4.0f), a.getX(), a.getRight());
    const float f0 = std::log (30.0f), f1 = std::log (18000.0f);
    auto fx = [&] (float f) { return a.getX() + a.getWidth() * (std::log (f) - f0) / (f1 - f0); };
    const float edges[5] = { 30.0f, 250.0f, 1000.0f, 4000.0f, 18000.0f };
    g.setFont (mono (8.0f));
    for (float f : { 100.0f, 1000.0f, 10000.0f }) { g.setColour (kTextDim.withAlpha (0.25f)); g.drawVerticalLine ((int) fx (f), a.getY(), a.getBottom()); g.setColour (kTextDim); g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "K" : juce::String ((int) f), juce::Rectangle<float> (fx (f) - 18.0f, a.getBottom() - 10.0f, 36.0f, 10.0f), juce::Justification::centred, false); }
    g.setColour (kTextDim); g.drawText (juce::String (mx, 0) + " S", juce::Rectangle<float> (a.getX() + 2.0f, a.getY() + 1.0f, 50.0f, 10.0f), juce::Justification::left, false);
    if (haveView)
    {
        juce::Path p, fill;
        for (int b = 0; b < 4; ++b)
        {
            const float y = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, view.rt[b] / mx);
            // the steps are smoothed a little between bands
            const float xa = fx (edges[b]) + (b > 0 ? 6.0f : 0.0f), xb = fx (edges[b + 1]) - (b < 3 ? 6.0f : 0.0f);
            if (b == 0) { p.startNewSubPath (fx (edges[0]), y); fill.startNewSubPath (fx (edges[0]), a.getBottom()); fill.lineTo (fx (edges[0]), y); }
            p.lineTo (xa, y); p.lineTo (xb, y); fill.lineTo (xa, y); fill.lineTo (xb, y);
            g.setColour (kText); g.setFont (mono (9.0f));
            g.drawText (juce::String (view.rt[b], view.rt[b] < 10.0f ? 2 : 1) + "s", juce::Rectangle<float> ((xa + xb) * 0.5f - 30.0f, y - 14.0f, 60.0f, 12.0f), juce::Justification::centred, false);
        }
        fill.lineTo (fx (edges[4]), a.getBottom()); fill.closeSubPath();
        g.setColour (kLit.withAlpha (0.18f)); g.fillPath (fill);
        g.setColour (kLit); g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));
    }
    // the sixteen lines
    const auto l = r.withTrimmedLeft (r.getWidth() * 0.58f).reduced (14.0f, 28.0f).withTrimmedBottom (8.0f);
    const float bw = l.getWidth() / (float) Dsp::N;
    for (int i = 0; i < Dsp::N; ++i)
    {
        const float x = l.getX() + bw * (float) i + 2.0f, h = l.getHeight();
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRect (x, l.getY(), bw - 4.0f, h);
        const float e = haveView ? view.lineE[i] : 0.0f;
        g.setColour (kLit.withAlpha (0.35f + 0.6f * e)); g.fillRect (x, l.getBottom() - h * e, bw - 4.0f, h * e);
    }
}

void VaultConsole::drawState (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> WHAT THE TAIL IS DOING", r.withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const char* nm[4] = { "BLOOM", "CUT GATE", "DUCK", "FREEZE" };
    const float val[4] = { haveView ? view.bloom : 0.0f, haveView ? view.gate : 1.0f, haveView ? view.duck : 0.0f, haveView ? view.freeze : 0.0f };
    for (int i = 0; i < 4; ++i)
    {
        const float y = r.getY() + 28.0f + 17.0f * (float) i, x = r.getX() + 14.0f;
        g.setColour (kTextDim); g.setFont (mono (9.0f)); g.drawText (nm[i], juce::Rectangle<float> (x, y, 80.0f, 14.0f), juce::Justification::centredLeft, false);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (x + 84.0f, y + 2.0f, 260.0f, 10.0f);
        g.setColour (kLit); g.fillRect (x + 84.0f, y + 2.0f, 260.0f * juce::jlimit (0.0f, 1.0f, val[i]), 10.0f);
    }
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawFittedText ("The room's delays are scaled by Size (x" + juce::String (haveView ? view.sizeMult : 1.0f, 2) + ") and set by the Room Seed (page 2). Another seed is another room.",
                      juce::Rectangle<int> ((int) r.getX() + 380, (int) r.getY() + 28, (int) r.getWidth() - 400, 70), juce::Justification::topLeft, 5);
}

//==============================================================================
sk::con::Key* VaultConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); return k;
}

void VaultConsole::tick()
{
    if (typed.copyView (view)) haveView = true;
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}

VaultConsole::VaultConsole (VaultProcessor& p) : Console (p, "Vault", "Reverb . bloom . freeze", kW, kH), typed (p)
{
    panel ({ 20, 64, 860, 170 });
    screen ({ 28, 72, 844, 154 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawTop (g, r); });
    panel ({ 20, 242, 500, 280 }); panel ({ 528, 242, 212, 280 }); panel ({ 748, 242, 132, 280 });
    panel ({ 20, 530, 860, 112 });

    label ("ROOM", { 34, 247, 200, 14 });
    dial (pSize, "Size", { 26, 270, 98, 118 }); dial (pDecay, "Decay", { 126, 270, 98, 118 }); dial (pPre, "Pre-delay", { 226, 270, 98, 118 }); dial (pDiff, "Diffusion", { 326, 270, 98, 118 }); dial (pDamp, "Damping", { 426, 270, 92, 118 });
    dial (pBass, "Bass Decay", { 26, 394, 98, 118 }); dial (pMod, "Modulation", { 126, 394, 98, 118 }); dial (pEarly, "Early", { 226, 394, 98, 118 }); dial (pPlace, "Place", { 326, 394, 98, 118 }); dial (pWidth, "Width", { 426, 394, 92, 118 });
    label ("TAIL", { 542, 247, 200, 14 });
    dial (pShim, "Shimmer", { 534, 270, 100, 118 }); dial (pBloom, "Bloom", { 634, 270, 100, 118 });
    dial (pDuck, "Duck", { 534, 394, 100, 118 }); toggleKey (pFreeze, "FREEZE", { 640, 420, 94, 40 }, 11.0f);
    label ("OUT", { 762, 247, 100, 14 });
    dial (pMix, "Mix", { 756, 270, 116, 118 }); dial (pOutput, "Output", { 756, 394, 116, 118 });
    screen ({ 28, 536, 844, 100 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawState (g, r); });

    //==========================================================================
    beginPage (1);
    panel ({ 20, 64, 860, 200 }); panel ({ 20, 272, 860, 200 });
    label ("THE TAIL", { 34, 69, 300, 14 }); label ("ROOM AND SURROUND", { 34, 277, 300, 14 });
    dial (pModRate, "Mod Rate", { 28, 90, 100, 100 }); dial (pLowCut, "Low Cut", { 132, 90, 100, 100 }); dial (pHighCut, "High Cut", { 236, 90, 100, 100 }); dial (pGateLen, "Cut Length", { 340, 90, 100, 100 });
    cycleKey (pShimPitch, { 460, 110, 200, 34 });
    {
        auto* n = screen ({ 28, 196, 844, 60 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Low Cut and High Cut act on the reverb only. Cut Length gates the tail that many milliseconds after the sound stops (0 is off). Shimmer Pitch is the interval fed back by Shimmer.", r.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 5); });
        (void) n;
    }
    dial (pSeed, "Room Seed", { 28, 296, 100, 100 });
    toggleKey (pWetOnly, "WET ONLY", { 140, 300, 220, 34 }, 10.5f); toggleKey (pLfe, "REVERB THE LFE TOO", { 140, 342, 220, 34 }, 10.5f);
    {
        auto* n = screen ({ 372, 296, 500, 168 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            const int sl = haveView ? view.slots : 2;
            g.setColour (kTextDim); g.setFont (mono (9.0f));
            g.drawText (sl >= 6 ? "SURROUND TRACK:" : "STEREO TRACK:", r.reduced (10.0f, 6.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
            g.setColour (kText); g.setFont (mono (9.5f));
            g.drawFittedText ("Every speaker gets its own tail, made from the same sixteen lines mixed a different way, so the channels do not sound the same. The early reflections are spread round the speakers. Width works on each left / right pair. The LFE passes dry unless you switch it on. Wet Only mutes the dry sound for a bus or a send.",
                              r.reduced (10.0f, 6.0f).withTrimmedTop (22.0f).toNearestInt(), juce::Justification::topLeft, 10);
        });
        (void) n;
    }
    beginPage (0);
}
