#include "WardenEditor.h"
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
    }
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}

WardenConsole::WardenConsole (WardenProcessor& p) : Console (p, "Warden", "Gate . de-esser . limiter", kW, kH), typed (p)
{
    panel ({ 20, 64, 860, 170 });
    screen ({ 28, 72, 844, 154 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawScope (g, r); });
    for (int i = 0; i < 3; ++i) panel ({ (float) (20 + i * 290), 242, 280, 280 });
    panel ({ 20, 530, 860, 112 });

    // the gate / expander
    label ("GATE / EXPANDER", { 34, 247, 200, 14 });
    cycleKey (pGMode, { 28, 266, 264, 26 });
    dial (pGThr, "Threshold", { 26, 296, 90, 94 }); dial (pGRange, "Range", { 116, 296, 90, 94 }); dial (pGRatio, "Ratio", { 206, 296, 90, 94 });
    dial (pGAtk, "Attack", { 26, 394, 90, 94 }); dial (pGHold, "Hold", { 116, 394, 90, 94 }); dial (pGRel, "Release", { 206, 394, 90, 94 });
    // the de-esser
    label ("DE-ESSER", { 324, 247, 200, 14 });
    cycleKey (pDMode, { 318, 266, 264, 26 });
    dial (pDFreq, "Frequency", { 316, 296, 90, 94 }); dial (pDWidth, "Width", { 406, 296, 90, 94 }); dial (pDThr, "Threshold", { 496, 296, 90, 94 });
    dial (pDRatio, "Ratio", { 316, 394, 90, 94 }); dial (pDRange, "Range", { 406, 394, 90, 94 }); dial (pDRel, "Release", { 496, 394, 90, 94 });
    toggleKey (pDListen, "LISTEN", { 318, 490, 130, 26 }, 10.0f); toggleKey (pDFind, "FIND THE S", { 452, 490, 130, 26 }, 10.0f);
    // the limiter
    label ("LIMITER", { 614, 247, 200, 14 });
    toggleKey (pLOn, "LIMITER ON", { 608, 266, 264, 26 }, 10.5f);
    dial (pInput, "Input", { 606, 296, 90, 94 }); dial (pCeiling, "Ceiling", { 696, 296, 90, 94 }); dial (pLRel, "Release", { 786, 296, 90, 94 });
    dial (pLink, "Link", { 606, 394, 90, 94 });
    cycleKey (pLChar, { 700, 400, 172, 26 }); toggleKey (pLAuto, "AUTO RELEASE", { 700, 432, 172, 26 }, 10.0f);
    toggleKey (pSafe, "SAFE EXPORT -1 DB", { 700, 464, 172, 26 }, 9.5f);
    // the report
    screen ({ 28, 536, 560, 100 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawReport (g, r); });
    key ("RESET REPORT", { 600, 540, 130, 28 }, 10.0f, [] { return false; }, [this] { typed.sendCommand (1); }, "Clears the highest peak and the most the limiter took off, to measure a take from the start.");
    {
        auto* n = screen ({ 600, 574, 272, 62 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("The chain runs gate, de-esser, then limiter. The sound is delayed 5 ms (2 for the gate's look-ahead, 3 for the limiter's), reported to the host.", r.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 5); });
        (void) n;
    }

    //==========================================================================
    // PAGE 2
    beginPage (1);
    panel ({ 20, 64, 430, 200 }); panel ({ 458, 64, 422, 200 }); panel ({ 20, 272, 860, 200 });
    label ("THE GATE LISTENS TO", { 34, 69, 300, 14 }); label ("THE DE-ESSER", { 472, 69, 200, 14 }); label ("SURROUND AND LINK", { 34, 277, 300, 14 });
    dial (pGScHP, "High-pass", { 28, 90, 100, 94 }); dial (pGScLP, "Low-pass", { 132, 90, 100, 94 }); dial (pGHyst, "Hysteresis", { 236, 90, 100, 94 });
    {
        auto* n = screen ({ 28, 190, 414, 66 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("The sidechain filters set what the gate listens to: a high-pass keeps rumble from holding it open, a low-pass keeps hiss from doing it. Hysteresis is how far under the threshold it falls before it closes.", r.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 6); });
        (void) n;
    }
    dial (pDAtk, "Attack", { 466, 90, 100, 94 }); dial (pClick, "Click Sens.", { 570, 90, 100, 94 });
    {
        auto* n = screen ({ 466, 190, 406, 66 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Attack is how fast the de-esser turns the band down. Click Sensitivity is for Clicks mode: how small a burst has to be to be caught. Range on page 1 is the most it takes off.", r.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 6); });
        (void) n;
    }
    toggleKey (pDynLfe, "GATE AND DE-ESS THE LFE", { 28, 300, 260, 34 }, 10.5f);
    {
        auto* n = screen ({ 300, 296, 572, 168 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            const int sl = haveView ? view.slots : 2;
            g.setColour (kTextDim); g.setFont (mono (9.0f));
            g.drawText (sl >= 6 ? "SURROUND TRACK:" : "STEREO TRACK:", r.reduced (10.0f, 6.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
            g.setColour (kText); g.setFont (mono (9.5f));
            g.drawFittedText ("Link (page 1) makes the channels follow each other. At 100 % the loudest channel decides for all: the limiter turns every channel down together and the gate and de-esser follow the loudest channel, so a surround or stereo image does not shift. At 0 % every channel works alone. The LFE is left alone by the gate and de-esser unless you switch it on; the limiter always counts it.",
                              r.reduced (10.0f, 6.0f).withTrimmedTop (22.0f).toNearestInt(), juce::Justification::topLeft, 10);
        });
        (void) n;
    }
    beginPage (0);
}
