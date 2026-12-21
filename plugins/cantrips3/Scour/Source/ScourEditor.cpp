#include "ScourEditor.h"
#include "SkRiteSound.h"
#include <cmath>

using namespace scr;
using namespace sk::con;

juce::AudioProcessorEditor* ScourTraits::createEditor (sk::SkProcessorBase& p)
{
    setColours (juce::Colour (0xffffc27a), juce::Colour (0xffe0913a), juce::Colour (0xff17130f), juce::Colour (0xfff7ecde), juce::Colour (0xffa8957c));
    skc::grimoireAccent() = { juce::Colour (0xffffc27a), juce::Colour (0xffffe2b8), juce::Colour (0xffd8d2c4), juce::Colour (0xffe0913a) };
    auto content = std::make_unique<ScourConsole> (static_cast<ScourProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), ScourConsole::kW, ScourConsole::kH, 0.7f);
}

namespace
{
    // each module's colour (the spectrum, its card's status)
    const juce::Colour kModCol[kModules] = { juce::Colour (0xff7fd3c4), juce::Colour (0xffb59cff), juce::Colour (0xffff8a7a), juce::Colour (0xffffd37a), juce::Colour (0xff9fe07a) };
    float bandHz (int b) { return 30.0f * std::pow (20000.0f / 30.0f, ((float) b + 0.5f) / (float) Dsp::kBands); }
}

//==============================================================================
// the spectrum: in (dim), out (bright), the removed parts filled in each module's colour, the print dashed, the hum's harmonics as ticks
void ScourConsole::drawSpectrum (juce::Graphics& g, juce::Rectangle<float> r)
{
    const bool sm = r.getHeight() < 140.0f;
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> THE SPECTRUM . IN, OUT AND WHAT EACH MODULE TAKES", r.withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const auto a = r.withTrimmedTop (24.0f).withTrimmedBottom (sm ? 4.0f : 18.0f).reduced (12.0f, 0.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (a);
    const float lo = std::log (30.0f), hi = std::log (20000.0f);
    auto fx = [&] (float f) { return a.getX() + a.getWidth() * (std::log (juce::jlimit (30.0f, 20000.0f, f)) - lo) / (hi - lo); };
    auto dy = [&] (float d) { return a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (d + 100.0f) / 100.0f); };
    g.setFont (mono (8.0f));
    for (float f : { 100.0f, 1000.0f, 10000.0f })
    {
        g.setColour (kTextDim.withAlpha (0.25f)); g.drawVerticalLine ((int) fx (f), a.getY(), a.getBottom());
        if (! sm) { g.setColour (kTextDim); g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "K" : juce::String ((int) f), juce::Rectangle<float> (fx (f) - 18.0f, a.getBottom() + 2.0f, 36.0f, 10.0f), juce::Justification::centred, false); }
    }
    for (int d : { -20, -40, -60, -80 }) { g.setColour (kTextDim.withAlpha (0.18f)); g.drawHorizontalLine ((int) dy ((float) d), a.getX(), a.getRight()); }
    if (! haveView) return;
    auto path = [&] (const float* v)
    {
        juce::Path p;
        for (int b = 0; b < Dsp::kBands; ++b) { const float x = fx (bandHz (b)), y = dy (v[b]); if (b == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); }
        return p;
    };
    auto fill = [&] (const float* v, juce::Colour c)
    {
        juce::Path p = path (v);
        p.lineTo (fx (bandHz (Dsp::kBands - 1)), a.getBottom()); p.lineTo (fx (bandHz (0)), a.getBottom()); p.closeSubPath();
        g.setColour (c.withAlpha (0.28f)); g.fillPath (p);
        g.setColour (c.withAlpha (0.85f)); g.strokePath (path (v), juce::PathStrokeType (1.2f));
    };
    // the removed parts of the spectral modules that are on
    const int specMods[3] = { mNoise, mReverb, mEss };
    for (int i = 0; i < 3; ++i) if (typed.getParam (modOn (specMods[i])) > 0.5f) fill (view.remDb[i], kModCol[specMods[i]]);
    // the print Denoise is using
    if (typed.getParam (pNzOn) > 0.5f)
    {
        juce::Path pr = path (view.printDb), dashed;
        const float dash[2] = { 4.0f, 4.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, pr, dash, 2);
        g.setColour (kModCol[mNoise].withAlpha (0.8f)); g.fillPath (dashed);
    }
    g.setColour (kTextDim.withAlpha (0.8f)); g.strokePath (path (view.inDb), juce::PathStrokeType (1.0f));
    g.setColour (kText); g.strokePath (path (view.outDb), juce::PathStrokeType (1.8f));
    // the hum's harmonics
    if (typed.getParam (pHmOn) > 0.5f)
    {
        g.setColour (kModCol[mHum].withAlpha (0.75f));
        for (int h = 1; h <= view.harmonics; ++h) { const float x = fx (view.humHz * (float) h); g.drawLine (x, a.getY() + 2.0f, x, a.getY() + 12.0f, 1.4f); }
    }
    if (sm) return;
    // the legend, the latency and what the chain is doing
    g.setFont (mono (8.0f));
    float lx = a.getX() + 6.0f;
    auto legend = [&] (const juce::String& t, juce::Colour c) { g.setColour (c); g.fillRect (lx, a.getY() + 6.0f, 8.0f, 8.0f); g.setColour (kTextDim); g.drawText (t, juce::Rectangle<float> (lx + 11.0f, a.getY() + 3.0f, 80.0f, 14.0f), juce::Justification::centredLeft, false); lx += 14.0f + (float) t.length() * 6.0f; };
    legend ("IN", kTextDim); legend ("OUT", kText);
    for (int m = 0; m < kModules; ++m) if (typed.getParam (modOn (m)) > 0.5f) legend (juce::String (kModuleNames[m]).toUpperCase(), kModCol[m]);
    g.setColour (kTextDim);
    juce::String right = "LATENCY " + juce::String (view.latencyMs, 1) + " MS";
    if (view.flushing) right = "CHANGING THE ORDER";
    g.drawText (right, a.reduced (6.0f, 3.0f).withHeight (12.0f), juce::Justification::centredRight, false);
    if (msgTicks > 0) { g.setColour (kLit); g.drawText (msg, a.reduced (6.0f, 3.0f).withTrimmedTop (a.getHeight() - 18.0f), juce::Justification::centredLeft, false); }
    else if (typed.getParam (pNzOn) > 0.5f) { g.setColour (kTextDim.withAlpha (0.8f)); g.drawText ("DROP A SOUND HERE: ITS SPECTRUM BECOMES THE PRINT", a.reduced (6.0f, 3.0f).withTrimmedTop (a.getHeight() - 18.0f), juce::Justification::centredLeft, false); }
}

// a module's card: what it is doing now
void ScourConsole::drawStatus (juce::Graphics& g, juce::Rectangle<float> r, int m)
{
    const bool on = typed.getParam (modOn (m)) > 0.5f;
    const auto c = kModCol[m];
    juce::String big, small;
    if (! haveView || ! on) { big = on ? "--" : "OFF"; }
    else if (m == mNoise)
    {
        static const char* src[3] = { "ADAPTIVE", "LEARNED", "DROPPED" };
        big = view.learning ? "LISTENING" : src[juce::jlimit (0, 2, view.source)];
        small = view.learning ? juce::String (view.learnSec, 1) + " S OF NOISE" : (typed.getParam (pNzFreeze) > 0.5f ? "PRINT FROZEN" : "PRINT IN USE");
    }
    else if (m == mReverb) { big = "RT " + juce::String (view.rt[3], 2) + " S"; small = typed.getParam (pRvAuto) > 0.5f ? "MEASURED AT 1 KHZ" : "SET BY DECAY"; }
    else if (m == mClick) { big = juce::String (juce::roundToInt (view.clicksPerSec)) + " / S"; small = "CLICKS REPAIRED"; }
    else if (m == mEss) { big = "-" + juce::String (view.esRedDb, 1) + " DB"; small = "ON THE ESS BAND NOW"; }
    else { big = juce::String (view.humHz, 1) + " HZ x" + juce::String (view.harmonics); small = typed.getParam (pHmCrackle) > 0.5f ? juce::String (juce::roundToInt (view.cracklesPerSec)) + " CRACKLES / S" : "CRACKLE OFF"; }
    const bool kept = typed.getParam (modKeep (m)) > 0.5f && on;
    g.setColour ((on ? c : kTextDim).withAlpha (on ? 1.0f : 0.6f)); g.setFont (mono (11.0f));
    g.drawText (kept ? "KEEP: " + big : big, r.reduced (8.0f, 2.0f).withHeight (16.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText (small, r.reduced (8.0f, 2.0f).withTrimmedTop (18.0f).withHeight (12.0f), juce::Justification::centredLeft, false);
}

void ScourConsole::moduleCard (int m, int x)
{
    card ({ (float) x, 352.0f, 168.0f, 188.0f }, juce::String (kModuleNames[m]).toUpperCase());
    auto* rd = dial (modRemove (m), "Remove", { x + 4, 372, 80, 82 });
    auto* gd = dial (modGhost (m), "Ghost", { x + 84, 372, 80, 82 });
    rd->greyOn = gd->greyOn = [this, m] { return typed.getParam (modOn (m)) < 0.5f; };
    toggleKey (modOn (m), "ON", { x + 8, 458, 74, 28 }, 10.0f);
    toggleKey (modKeep (m), "KEEP", { x + 86, 458, 74, 28 }, 10.0f);
    screen ({ x + 8, 492, 152, 40 }, [this, m] (juce::Graphics& g, juce::Rectangle<float> r) { drawStatus (g, r, m); });
}

//==============================================================================
bool ScourConsole::isInterestedInFileDrag (const juce::StringArray& files) { return sk::rite::wantsAudio (files); }

// a dropped sound: its mean spectrum (up to 60 s of it, mixed to mono) becomes Denoise's print
void ScourConsole::filesDropped (const juce::StringArray& files, int, int)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    for (auto& f : files)
    {
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (juce::File (f)));
        if (rd == nullptr) continue;
        const int n = (int) juce::jmin<juce::int64> (rd->lengthInSamples, (juce::int64) (rd->sampleRate * 60.0));
        if (n < 256) continue;
        juce::AudioBuffer<float> buf ((int) rd->numChannels, n);
        rd->read (&buf, 0, n, 0, true, true);
        std::vector<float> mono ((size_t) n, 0.0f);
        for (int c = 0; c < buf.getNumChannels(); ++c) { const float* s = buf.getReadPointer (c); for (int i = 0; i < n; ++i) mono[(size_t) i] += s[i] / (float) buf.getNumChannels(); }
        pendingPrint = printFromSound (mono.data(), n, rd->sampleRate);
        pendingSr = rd->sampleRate; sendPos = -1;
        msg = "PRINT: " + juce::File (f).getFileNameWithoutExtension().toUpperCase(); msgTicks = 120;
        typed.setParamFromUi (pNzSource, 2.0f);
        return;
    }
    msg = "THAT FILE COULD NOT BE READ"; msgTicks = 90;
}

void ScourConsole::tick()
{
    if (typed.copyView (view)) haveView = true;
    if (msgTicks > 0) --msgTicks;
    // the dropped print goes over a piece at a time (the event queue holds 512)
    if (! pendingPrint.empty())
    {
        const int K = (int) pendingPrint.size();
        if (sendPos < 0) { if (typed.postEvent (evPrintBegin, (float) pendingSr, (float) K, 0.0f)) sendPos = 0; }
        for (int sent = 0; sendPos >= 0 && sendPos < K && sent < 120; ++sent)
        {
            if (! typed.postEvent (evPrintData, (float) sendPos, pendingPrint[(size_t) sendPos], sendPos + 1 < K ? pendingPrint[(size_t) sendPos + 1] : -200.0f)) break;
            sendPos += 2;
        }
        if (sendPos >= K && typed.postEvent (evPrintEnd)) { pendingPrint.clear(); sendPos = -1; }
    }
}

ScourConsole::ScourConsole (ScourProcessor& p) : Console (p, "Scour", "Restoration . removal", kW, kH), typed (p)
{
    footFaders (-1, pOutput);                                                      // Output, long, at the foot of every page

    //==========================================================================
    // MAIN. The glass: the spectrum, with Morph, Order, Ghost Out | Noise Print, Learn, Freeze as cells. A card for each module.
    {
        const juce::Rectangle<int> G (30, 72, 840, 264);
        panel ({ 20, 64, 860, 280 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawSpectrum (g, pad); });
        valueCell (cellRect (G, false, 0), "MORPH", pMorph);
        choiceCell (cellRect (G, false, 1), "ORDER", pOrder);
        choiceCell (cellRect (G, false, 2), "GHOST OUT", pGhostOut);
        choiceCell (cellRect (G, true, 0), "NOISE PRINT", pNzSource);
        auto* lh = actionCell (cellRect (G, true, 1), "LEARN",
                    [this] { return juce::String (typed.getParam (pNzLearn) > 0.5f ? "LISTENING" : (haveView && view.learnedValid ? "LEARNED" : "LEARN")); },
                    [this] { return typed.getParam (pNzLearn) > 0.5f && haveView ? juce::String (view.learnSec, 1) + " S . CLICK TO STOP" : juce::String ("CLICK, PLAY NOISE"); },
                    [this] { return typed.getParam (pNzLearn) > 0.5f; },
                    [this]
                    {
                        const bool now = typed.getParam (pNzLearn) > 0.5f;
                        if (! now) typed.setParamFromUi (pNzSource, 1.0f);
                        typed.setParamFromUi (pNzLearn, now ? 0.0f : 1.0f);
                    }, typed.paramHelp (pNzLearn));
        lh->param = [] { return (int) pNzLearn; }; lh->rnd = false;
        toggleCell (cellRect (G, true, 2), "FREEZE PRINT", pNzFreeze);
    }
    for (int m = 0; m < kModules; ++m) moduleCard (m, 20 + 172 * m);

    //==========================================================================
    // EXTRAS. The glass: the spectrum, with De-reverb's Tail Starts, Decay, Auto Decay | De-ess's Band, Range, Sensitivity as cells.
    // Cards: Denoise's print and smoothing, De-reverb and De-click, Crackle & Hum.
    beginPage (1);
    {
        const juce::Rectangle<int> G (30, 72, 840, 264);
        panel ({ 20, 64, 860, 280 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawSpectrum (g, pad); });
        valueCell (cellRect (G, false, 0), "TAIL STARTS", pRvTail);
        valueCell (cellRect (G, false, 1), "DECAY", pRvDecay, [this] { return typed.getParam (pRvAuto) > 0.5f; });
        toggleCell (cellRect (G, false, 2), "AUTO DECAY", pRvAuto);
        valueCell (cellRect (G, true, 0), "ESS BAND", pEsFreq);
        valueCell (cellRect (G, true, 1), "ESS RANGE", pEsRange);
        valueCell (cellRect (G, true, 2), "ESS SENS", pEsSens);
    }
    card ({ 20, 352, 300, 188 }, "DENOISE . THE PRINT");
    dial (pNzSmooth, "Smooth", { 28, 372, 96, 82 }); dial (pNzFloor, "Floor", { 124, 372, 96, 82 }); dial (pNzPrintTrim, "Print Level", { 220, 372, 96, 82 });
    choiceKeys (pNzSource, { "Adaptive", "Learned", "Dropped" }, { 28, 462, 92, 28 }, 96, 0, 9.0f);
    key ("CLEAR PRINTS", { 28, 498, 140, 30 }, 9.5f, [] { return false; }, [this] { typed.postEvent (evClearPrint, 3.0f); typed.setParamFromUi (pNzSource, 0.0f); msg = "PRINTS CLEARED"; msgTicks = 90; },
         "Forget the learned and the dropped prints (Denoise goes back to Adaptive).");
    toggleKey (pNzFreeze, "FREEZE", { 176, 498, 136, 30 }, 10.0f);

    card ({ 328, 352, 232, 188 }, "DE-REVERB . DE-CLICK");
    dial (pRvFloor, "Floor", { 336, 372, 72, 82 }); dial (pRvSmooth, "Smooth", { 408, 372, 72, 82 }); dial (pClWidth, "Click Width", { 480, 372, 76, 82 });
    screen ({ 336, 462, 216, 70 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (kTextDim); g.setFont (mono (8.5f));
        juce::String t = "ROOM DECAY BY OCTAVE: ";
        if (haveView) for (int b = 0; b < Spectral::kRt; ++b) t << juce::String (view.rt[b], 1) << (b < Spectral::kRt - 1 ? " " : "");
        g.drawFittedText (t + " S. Past 200 % De-click cuts long events to Click Width.", r.reduced (6.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 5);
    });

    card ({ 568, 352, 312, 188 }, "CRACKLE & HUM");
    choiceKeys (pHmMains, { "Auto", "50 Hz", "60 Hz" }, { 576, 376, 96, 26 }, 100, 0, 9.5f);
    dial (pHmFine, "Fine", { 574, 410, 76, 82 }); dial (pHmHarm, "Harmonics", { 650, 410, 76, 82 }); dial (pHmWidth, "Width", { 726, 410, 76, 82 }); dial (pHmCrackle, "Crackle", { 802, 410, 76, 82 });
    screen ({ 576, 498, 296, 34 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (kTextDim); g.setFont (mono (8.5f));
        g.drawFittedText (haveView ? "HUM AT " + juce::String (view.humHz, 2) + " HZ, " + juce::String (view.harmonics) + " NOTCHES . CRACKLE IS PART OF THIS MODULE'S KEEP AND GHOST" : juce::String(),
                          r.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 3);
    });
    beginPage (0);
}
