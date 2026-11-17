#include "SlumberEditor.h"
#include <algorithm>
#include <cmath>

using namespace slm;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    // an old black card: pale ash for text, blood red for what is live and for the border
    const juce::Colour kRed (0xffc4241c);

    void slumberPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff070404);
        P.panel = juce::Colour (0xff140a0a);
        P.line = juce::Colour (0xff561816);
        P.ink = juce::Colour (0xfff0d8d2);
        P.dim = juce::Colour (0xffa0716a);
        P.accent = juce::Colour (0xffdc2b21);
        P.accent2 = juce::Colour (0xfff0d8d2);
        P.glow = juce::Colour (0xffff4b3b);
    }

    // the little mark beside the title: a closed eye
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path p;
        const float cx = r.getCentreX(), cy = r.getCentreY() - 1.0f;
        p.startNewSubPath (r.getX() + 1.0f, cy);
        p.quadraticTo (cx, cy + r.getHeight() * 0.55f, r.getRight() - 1.0f, cy);
        g.strokePath (p, juce::PathStrokeType (1.6f));
        for (int i = -1; i <= 1; ++i)
            g.drawLine (cx + (float) i * 4.0f, cy + 3.2f - (float) (i * i) * 0.8f, cx + (float) i * 5.0f, cy + 6.0f, 1.0f);
    }

    const char* const kAbout =
        "Slumber makes a long, slow bed out of any sound: a field recording, a footstep, a voice, a hit. It is an effect for ambience, dream sequences and anything that should hang in the air.\n\n"
        "The eight dials. Drone is a soft oscillator under your sound; Pitch sets its note (and the resonator's). Loop mixes in the loop: switch LOOP REC on, play, switch it off, and the last stretch (up to 5 s) repeats at Speed (negative is backwards, 0 stops it). "
        "Tone closes or opens the filter in one dial. Echo is the repeats, Fog is a big soft reverb, Mix is dry and wet.\n\n"
        "FREEZE holds the echo and the fog where they are and lets no new sound in; turn it off to let go. In the gear: the echo's Model (Tape, BBD, Digital), time, spread, wobble, drive, noise and filters; the filter mode, the resonator; Drift, which moves the drone, filter and echo time very slowly; where the loop plays and what it records.\n\n"
        "On the card: a sleeper under a crowd of eyes. The eyes open from the head backward as the bed grows, the pupils widen with the level, and Freeze opens them all.";

    constexpr float kCardW = 520.0f, kCardH = 420.0f;
    constexpr float kArtX = 175.0f, kArtY = 56.0f;   // the sleeper on the card (stage coordinates), 170 x 170 units
}

juce::AudioProcessorEditor* SlumberTraits::createEditor (sk::SkProcessorBase& p)
{
    slumberPalette();
    return sk::rite::makeEditor<SlumberEditor> (static_cast<SlumberProcessor&> (p));
}

//==============================================================================
SlumberStage::SlumberStage (SlumberProcessor& p) : Stage (p), typed (p) {}

void SlumberStage::build()
{
    built = true;
    const auto& P = sk::rite::pal();
    card = sk::card::makeCard ((int) kCardW, (int) kCardH, P.bg, kRed, 7331u);
    body = sk::card::stipple ((int) art::W, (int) art::H, art::makeDots(), juce::Colour (0xff4d0d0c), juce::Colour (0xffe8362c));
    eyes = art::makeEyes (kEyes);
    open.fill (0.0f); blink.fill (0.0f);
}

void SlumberStage::stageDouble (juce::Point<float>)
{
    setParam (pFreeze, param (pFreeze) < 0.5f ? 1.0f : 0.0f);
}

void SlumberStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pMix, param (pMix) + w.deltaY * 20.0f);
}

void SlumberStage::update (float dt)
{
    if (! built) build();
    if (typed.copyView (view)) haveView = true;

    // how big the bed is: the dials that make it, and what is coming out
    const float dials = 0.30f * param (pDrone) * 0.01f + 0.25f * param (pLoop) * 0.01f + 0.25f * param (pEcho) * 0.01f + 0.30f * param (pFog) * 0.01f;
    const float lvl = haveView ? juce::jlimit (0.0f, 1.0f, view.outLevel * 1.4f) : 0.0f;
    const float bed = juce::jlimit (0.0f, 1.0f, 0.25f * dials * (1.0f + param (pMix) * 0.01f) * 2.0f + 0.5f * lvl);
    bedSm += (bed - bedSm) * 0.05f;
    levelSm += (lvl - levelSm) * 0.25f;
    freezeSm += ((haveView ? view.freeze : (param (pFreeze) > 0.5f ? 1.0f : 0.0f)) - freezeSm) * 0.1f;

    const float want = juce::jlimit (0.0f, (float) kEyes, bedSm * (float) kEyes * 1.1f + freezeSm * (float) kEyes);
    for (int i = 0; i < kEyes; ++i)
    {
        const float target = juce::jlimit (0.0f, 1.0f, want - (float) i);
        open[(size_t) i] += (target - open[(size_t) i]) * (target > open[(size_t) i] ? 0.06f : 0.03f);
        blink[(size_t) i] = std::max (0.0f, blink[(size_t) i] - dt * 4.0f);
    }
    nextBlink -= dt;
    if (nextBlink <= 0.0f)
    {
        blinkEye = (blinkEye * 7 + 5) % kEyes;
        blink[(size_t) blinkEye] = 1.0f;
        nextBlink = 2.5f + 3.0f * (float) std::fmod (time * 1.618, 1.0);
    }
}

void SlumberStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built) build();
    const auto& P = pal();
    const juce::Point<float> mid (kArtX + 85.0f, kArtY + 100.0f);

    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));

    // a red breath behind the sleeper: it rises with the bed
    glow (g, mid, 150.0f, P.glow, 0.05f + 0.20f * bedSm + 0.10f * freezeSm);

    // the sleeper breathes
    const float breath = 1.0f + 0.012f * std::sin ((float) time * 0.7f);
    const auto xf = juce::AffineTransform::scale (breath, breath, 85.0f, 140.0f).translated (kArtX, kArtY);
    g.drawImageTransformed (body, juce::AffineTransform::scale (0.5f).followedBy (xf));

    // the eyes
    for (int i = 0; i < (int) eyes.size(); ++i)
    {
        const auto& e = eyes[(size_t) i];
        const auto c = juce::Point<float> (e.x, e.y).transformedBy (xf);
        const float o = open[(size_t) i] * (1.0f - 0.9f * blink[(size_t) i]);
        const float rr = e.r * breath;
        if (o < 0.08f)
        {
            // closed: a lid, a line with lashes
            juce::Path lid;
            lid.startNewSubPath (c.x - rr, c.y);
            lid.quadraticTo (c.x, c.y + rr * 0.5f, c.x + rr, c.y);
            g.setColour (juce::Colour (0xff8f1b16).withAlpha (0.9f));
            g.strokePath (lid, juce::PathStrokeType (1.1f));
            continue;
        }
        // open: a rounded red eye, a dark iris, a pupil that widens with the level
        const float h = rr * (0.25f + 0.75f * o);
        const juce::Colour red = juce::Colour (0xffc9231c).interpolatedWith (juce::Colour (0xffff5646), 0.35f * freezeSm);
        if (o > 0.3f) glow (g, c, rr * 2.2f, P.glow, 0.10f * o + 0.18f * freezeSm);
        juce::Path eye;
        eye.addRoundedRectangle (c.x - rr, c.y - h, rr * 2.0f, h * 2.0f, rr * 0.8f);
        g.setColour (red);
        g.fillPath (eye);
        g.setColour (juce::Colour (0xff1a0504));
        g.drawEllipse (c.x - rr, c.y - h, rr * 2.0f, h * 2.0f, 0.9f);
        const float pr = std::min (h, rr) * (0.45f + 0.28f * levelSm);
        g.setColour (juce::Colour (0xff060202));
        g.fillEllipse (c.x - pr, c.y - pr, pr * 2.0f, pr * 2.0f);
        g.setColour (juce::Colour (0xffffb3a8).withAlpha (0.8f * o));
        g.fillEllipse (c.x - pr * 0.55f, c.y - pr * 0.75f, pr * 0.45f, pr * 0.45f);
    }

    // the title and the line, in a pixel-ish mono face, as on the picture
    g.setColour (juce::Colour (0xffdc2b21));
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 24.0f * sk::kTextScale, juce::Font::bold)));
    g.drawText ("Slumber", juce::Rectangle<float> (kCardW * 0.5f - 90.0f, 238.0f, 180.0f, 30.0f), juce::Justification::centred);
    g.setColour (juce::Colour (0xffb12019));
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 10.0f * sk::kTextScale, juce::Font::plain)));
    g.drawText ("Holds the room", juce::Rectangle<float> (kCardW * 0.5f - 90.0f, 270.0f, 180.0f, 14.0f), juce::Justification::centred);
    g.drawText ("while you sleep.", juce::Rectangle<float> (kCardW * 0.5f - 90.0f, 285.0f, 180.0f, 14.0f), juce::Justification::centred);

    // a four-point star: the Freeze mark, brighter when it is on
    {
        const juce::Point<float> sc (kCardW * 0.5f, 322.0f);
        const float s = 8.0f + 3.0f * freezeSm, t = 1.6f;
        juce::Path st;
        st.startNewSubPath (sc.x, sc.y - s); st.quadraticTo (sc.x + t, sc.y - t, sc.x + s, sc.y);
        st.quadraticTo (sc.x + t, sc.y + t, sc.x, sc.y + s); st.quadraticTo (sc.x - t, sc.y + t, sc.x - s, sc.y);
        st.quadraticTo (sc.x - t, sc.y - t, sc.x, sc.y - s); st.closeSubPath();
        glow (g, sc, 22.0f, P.glow, 0.10f + 0.45f * freezeSm);
        g.setColour (juce::Colour (0xffdc2b21).withAlpha (0.65f + 0.35f * freezeSm));
        g.fillPath (st);
    }
}

//==============================================================================
SlumberEditor::SlumberEditor (SlumberProcessor& p)
    : Editor (p, { "Slumber", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);

    static const struct { int param; const char* label; } dials[8] = {
        { pDrone, "Drone" }, { pPitch, "Pitch" }, { pLoop, "Loop" }, { pSpeed, "Speed" },
        { pTone, "Tone" }, { pEcho, "Echo" }, { pFog, "Fog" }, { pMix, "Mix" } };
    // clockwise from just right of the top, so the title and the sleeper keep the middle
    for (int i = 0; i < 8; ++i) node (dials[i].param, dials[i].label, 22.5f + 45.0f * (float) i);

    freezeButton = button ("FREEZE", [this] { flip (pFreeze); });
    freezeButton->setTooltip ("Hold the echo and the fog where they are and let no new sound in. Press again to let go (double-click the card too).");
    recButton = button ("LOOP REC", [this] { flip (pLoopRec); });
    recButton->setTooltip ("On: record into the loop (up to 5 s). Off: the recorded sound starts looping.");
    button ("CLEAR LOOP", [this] { typed.sendCommand (Dsp::cmdClearLoop); })->setTooltip ("Forget the recorded loop.");

    // the gear: two pages
    setting (pModel, "Echo model");
    setting (pTime, "Echo time");
    setting (pSpread, "Spread");
    setting (pWobble, "Wobble shape");
    setting (pWobbleRate, "Wobble rate");
    setting (pWobbleDepth, "Wobble depth");
    setting (pDrive, "Drive");
    setting (pNoise, "Noise");
    setting (pEchoHp, "Echo high-pass");
    setting (pEchoLp, "Echo low-pass");
    settingsPage();
    setting (pFilter, "Filter");
    setting (pReso, "Resonance");
    setting (pResMix, "Resonator");
    setting (pResDecay, "Resonator decay");
    setting (pDrift, "Drift");
    setting (pLoopSrc, "Loop records");
    setting (pLoopPost, "Loop plays");
    setting (pOutput, "Output");
    outputSettings();
}

void SlumberEditor::flip (int param)
{
    if (auto* prm = typed.state->getParameter (typed.info (param).id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (typed.getParam (param) < 0.5f ? 1.0f : 0.0f);
        prm->endChangeGesture();
    }
}

void SlumberEditor::tick()
{
    if (freezeButton != nullptr) freezeButton->setToggleState (typed.getParam (pFreeze) > 0.5f, juce::dontSendNotification);
    if (recButton != nullptr) recButton->setToggleState (typed.getParam (pLoopRec) > 0.5f, juce::dontSendNotification);
}

void SlumberEditor::status (juce::String& s)
{
    if (! stage.haveView) { s = "Put it on a track and play something, or just listen"; return; }
    const auto& v = stage.view;
    if (v.recording) { s = "Recording the loop: " + juce::String (v.recSec, 1) + " s"; return; }
    if (v.freeze > 0.5f) { s = "Frozen"; return; }
    if (v.hasLoop) { s = "Loop " + juce::String (v.loopSec, 1) + " s"; return; }
    s = "Listening";
}
