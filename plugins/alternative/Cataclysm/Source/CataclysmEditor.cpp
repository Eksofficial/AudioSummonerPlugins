#include "CataclysmEditor.h"
#include <algorithm>
#include <cmath>

using namespace cat;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void cataclysmPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff1d120c);
        P.line = juce::Colour (0xff523220);
        P.ink = juce::Colour (0xfff4e2cf);
        P.dim = juce::Colour (0xffae8a6c);
        P.accent = juce::Colour (0xffe8742a);
        P.accent2 = juce::Colour (0xffffc58a);
        P.glow = juce::Colour (0xffff6a1c);
    }

    // the little mark beside the title: a fault line with a wave across it
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path p;
        p.startNewSubPath (r.getX(), r.getCentreY());
        p.lineTo (r.getX() + r.getWidth() * 0.25f, r.getCentreY());
        p.lineTo (r.getX() + r.getWidth() * 0.38f, r.getBottom());
        p.lineTo (r.getX() + r.getWidth() * 0.55f, r.getY());
        p.lineTo (r.getX() + r.getWidth() * 0.68f, r.getCentreY());
        p.lineTo (r.getRight(), r.getCentreY());
        g.strokePath (p, juce::PathStrokeType (1.6f));
    }

    juce::String noteName (float midi)
    {
        static const char* const names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int n = juce::roundToInt (midi);
        return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
    }

    const char* const kAbout =
        "Cataclysm listens to a sound and builds a bass and a sub under it. It reads the loudness of the low end of what goes in (it low-passes the sound first, at 500 Hz) and "
        "it guesses the pitch from the same low band. The bass plays that note, folded by octaves into a low range, as loud as the sound is.\n\n"
        "The voice: ten Types, from a clean sine to saw stacks, pulses, a Reese, FM, wavetables, a throat choir, an inharmonic iron ring, resonant noise rumble and a boom that rings out on every hit. "
        "Shape and Detune change each one. The sub stays a clean sine under a body that you can filter, drive, widen and put in a dark cavern.\n\n"
        "Following: Follow is how closely the bass tracks the level; Threshold, Window and Curve shape it. Hit Drop starts the bass high on every hit and drops it onto its note.\n\n"
        "Pitch: TRACK turns the tracker off and plays a fixed Note. Quantize snaps it to a scale, Glide slides, Floor and Span set the range. Look-ahead gives the tracker time to hear a note before the bass for it starts (it costs latency).\n\n"
        "Use it on a bus or on one sound: kicks, impacts, footsteps, a growl, a voice.";
}

juce::AudioProcessorEditor* CataclysmTraits::createEditor (sk::SkProcessorBase& p)
{
    cataclysmPalette();
    return sk::rite::makeEditor<CataclysmEditor> (static_cast<CataclysmProcessor&> (p));
}

//==============================================================================
CataclysmStage::CataclysmStage (CataclysmProcessor& p) : Stage (p), typed (p) {}

void CataclysmStage::stageDouble (juce::Point<float>)
{
    setParam (pTrack, param (pTrack) < 0.5f ? 1.0f : 0.0f);
}

void CataclysmStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pShape, param (pShape) + w.deltaY * 20.0f);
}

void CataclysmStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    if (! haveView) return;
    levelSm += (view.level - levelSm) * 0.25f;
    shake += (view.outLevel - shake) * 0.3f;
    if (lastHits >= 0 && view.hits != lastHits)
    {
        waves[(size_t) nextWave] = { 0.0f, juce::jlimit (0.2f, 1.0f, view.level + 0.2f) };
        nextWave = (nextWave + 1) % (int) waves.size();
    }
    lastHits = view.hits;
    for (auto& w : waves) w.age += dt;
}

void CataclysmStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();
    const float t = (float) time;
    const float lv = levelSm;

    // the cracks: a fixed set of fault lines that open as the level rises
    {
        juce::Random rnd (1234);
        for (int k = 0; k < 11; ++k)
        {
            const float a0 = kTwoPi * (float) k / 11.0f + rnd.nextFloat() * 0.4f;
            const float reach = 50.0f + 120.0f * juce::jlimit (0.0f, 1.0f, lv * (0.6f + 0.5f * rnd.nextFloat()) * 1.15f);
            juce::Path p;
            auto q = onCircle (c, 34.0f, a0);
            p.startNewSubPath (q);
            float r = 34.0f, a = a0;
            while (r < reach)
            {
                r += 9.0f + rnd.nextFloat() * 12.0f;
                a += (rnd.nextFloat() - 0.5f) * 0.32f;
                p.lineTo (onCircle (c, juce::jmin (r, reach), a));
            }
            g.setColour (P.glow.withAlpha (0.10f + 0.5f * lv));
            g.strokePath (p, juce::PathStrokeType (1.0f + 1.6f * lv));
            g.setColour (P.line.withAlpha (0.7f));
            g.strokePath (p, juce::PathStrokeType (0.6f));
        }
    }

    // shockwaves from hits
    for (auto& w : waves)
    {
        if (w.age > 1.2f) continue;
        const float u = w.age / 1.2f, r = 40.0f + 130.0f * std::sqrt (u);
        g.setColour (P.accent.withAlpha (0.55f * (1.0f - u) * w.power));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 2.0f * (1.0f - u) + 0.6f);
    }

    // the card's rings
    for (int k = 0; k < 2; ++k)
    {
        const float r = 100.0f + 14.0f * (float) k;
        g.setColour (P.line.withAlpha (0.8f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.9f);
    }
    tickRing (g, c, 118.0f, 60, 3.0f, P.line.withAlpha (0.8f), t * 0.01f, 5, 1.0f);
    glow (g, c, 70.0f + 30.0f * lv, P.glow, 0.10f + 0.35f * lv);

    // the seismograph: the last two seconds of the output
    {
        const float x0 = c.x - 92.0f, w = 184.0f, yMid = c.y + 6.0f, hh = 36.0f;
        g.setColour (P.line.withAlpha (0.8f));
        g.drawHorizontalLine ((int) yMid, x0, x0 + w);
        if (haveView)
        {
            juce::Path top, bot;
            for (int i = 0; i < kScope; ++i)
            {
                const int idx = (view.scopePos + i) % kScope;
                const float mn = view.scope[(size_t) (2 * idx)], mx = view.scope[(size_t) (2 * idx + 1)];
                const float x = x0 + w * (float) i / (float) (kScope - 1);
                if (i == 0) { top.startNewSubPath (x, yMid - mx * hh); bot.startNewSubPath (x, yMid - mn * hh); }
                else { top.lineTo (x, yMid - mx * hh); bot.lineTo (x, yMid - mn * hh); }
            }
            const float jitter = shake * 1.2f * std::sin (t * 60.0f);
            g.saveState();
            g.addTransform (juce::AffineTransform::translation (0.0f, jitter));
            g.setColour (P.accent2.withAlpha (0.9f));
            g.strokePath (top, juce::PathStrokeType (1.2f));
            g.setColour (P.accent.withAlpha (0.8f));
            g.strokePath (bot, juce::PathStrokeType (1.2f));
            g.restoreState();
        }
    }

    // the note
    {
        const bool tr = haveView ? view.tracking : param (pTrack) > 0.5f;
        const float midi = haveView ? view.midi : 33.0f, hz = haveView ? view.pitchHz : 55.0f;
        g.setColour (P.ink);
        g.setFont (cinzel (26.0f).withExtraKerningFactor (0.06f));
        g.drawText (noteName (midi), juce::Rectangle<float> (c.x - 90.0f, c.y - 66.0f, 180.0f, 32.0f), juce::Justification::centred, false);
        g.setColour (P.dim);
        g.setFont (mono (9.5f));
        g.drawText (juce::String (hz, 1) + " HZ", juce::Rectangle<float> (c.x - 90.0f, c.y - 36.0f, 180.0f, 12.0f), juce::Justification::centred, false);

        const int ty = juce::jlimit (0, kNumTypes - 1, juce::roundToInt (param (pType)));
        g.setColour (P.ink);
        g.setFont (cinzel (13.0f).withExtraKerningFactor (0.1f));
        g.drawText (juce::String (kTypeNames[ty]).toUpperCase(), juce::Rectangle<float> (c.x - 100.0f, c.y + 50.0f, 200.0f, 18.0f), juce::Justification::centred, false);

        const bool sure = haveView && view.voiced && tr;
        g.setColour (P.dim);
        g.setFont (mono (8.5f));
        g.drawText (tr ? (sure ? "TRACKING" : "LISTENING") : "FIXED NOTE", juce::Rectangle<float> (c.x - 90.0f, c.y + 70.0f, 180.0f, 12.0f), juce::Justification::centred, false);
        const float dx = c.x - 48.0f;
        if (tr)
        {
            glow (g, { dx, c.y + 76.0f }, 8.0f, sure ? P.glow : P.dim, sure ? 0.7f : 0.2f);
            g.setColour (sure ? P.accent2 : P.line);
            g.fillEllipse (dx - 2.0f, c.y + 74.0f, 4.0f, 4.0f);
        }
    }
}

//==============================================================================
CataclysmEditor::CataclysmEditor (CataclysmProcessor& p)
    : Editor (p, { "Cataclysm", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);

    static const struct { int param; const char* label; float deg; } dials[8] = {
        { pShape, "Shape", 0.0f }, { pBass, "Bass", 45.0f }, { pSub, "Sub", 90.0f }, { pDrive, "Drive", 135.0f },
        { pCavern, "Cavern", 180.0f }, { pWidth, "Width", 225.0f }, { pDry, "Dry", 270.0f }, { pFollow, "Follow", 315.0f } };
    for (const auto& d : dials) node (d.param, d.label, d.deg);

    trackButton = button ("TRACK", [this] { toggleTrack(); });
    trackButton->setTooltip ("Pitch tracking on or off. Off plays the fixed Note (double-click the card too).");
    button ("NEXT TYPE", [this] { nextType(); })->setTooltip ("Change what makes the bass.");

    // page 1: the voice and the pitch
    setting (pType, "Type");
    setting (pDetune, "Detune");
    setting (pSubOct, "Sub octave");
    setting (pTrack, "Track pitch");
    setting (pNote, "Fixed note");
    setting (pTranspose, "Transpose");
    setting (pFold, "Fold to range");
    setting (pFloor, "Floor");
    setting (pSpan, "Span");
    setting (pGlide, "Glide");
    setting (pQuant, "Quantize");
    setting (pKey, "Key");
    setting (pConfidence, "Pitch strictness");
    setting (pDetect, "Detect low-pass");
    setting (pLook, "Look-ahead");
    settingsPage();
    // page 2: following the amplitude
    setting (pFollowSrc, "Follow source");
    setting (pAttack, "Attack");
    setting (pRelease, "Release");
    setting (pThresh, "Threshold");
    setting (pWindow, "Window");
    setting (pCurve, "Curve");
    setting (pDrop, "Hit drop");
    setting (pDropTime, "Drop time");
    setting (pHitSens, "Hit sensitivity");
    settingsPage();
    // page 3: the sound and the output
    setting (pCutoff, "Filter");
    setting (pReso, "Resonance");
    setting (pFiltFollow, "Filter follow");
    setting (pDistMode, "Distortion");
    setting (pTone, "Top cut");
    setting (pCavTime, "Cavern time");
    setting (pSlam, "Slam");
    setting (pDryLows, "Dry lows cut");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
}

void CataclysmEditor::toggleTrack()
{
    if (auto* prm = typed.state->getParameter (typed.info (pTrack).id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (typed.getParam (pTrack) < 0.5f ? 1.0f : 0.0f);
        prm->endChangeGesture();
    }
}

void CataclysmEditor::nextType()
{
    if (auto* prm = typed.state->getParameter (typed.info (pType).id))
    {
        const int n = (juce::roundToInt (typed.getParam (pType)) + 1) % kNumTypes;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) n));
        prm->endChangeGesture();
    }
}

void CataclysmEditor::tick()
{
    if (trackButton != nullptr)
        trackButton->setToggleState (typed.getParam (pTrack) > 0.5f, juce::dontSendNotification);
}

void CataclysmEditor::status (juce::String& s)
{
    if (! stage.haveView) { s = "Put it on a track and play something low, or just listen"; return; }
    const auto& v = stage.view;
    const int ty = juce::jlimit (0, kNumTypes - 1, juce::roundToInt (typed.getParam (pType)));
    s = juce::String (kTypeNames[ty]) + (v.tracking ? (v.voiced ? "   pitch " + juce::String (v.conf * 100.0f, 0) + " % sure" : "   no pitch yet") : "   fixed note")
        + (v.gr < 0.97f ? "   limiter " + juce::String (juce::roundToInt (-20.0f * std::log10 (juce::jmax (0.01f, v.gr)))) + " dB" : juce::String());
}
