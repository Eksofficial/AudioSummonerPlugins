#include "PenroseEditor.h"
#include <algorithm>
#include <cmath>

using namespace pen;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void penrosePalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff141729);
        P.line = juce::Colour (0xff30365a);
        P.ink = juce::Colour (0xffeceaff);
        P.dim = juce::Colour (0xff9a9ac8);
        P.accent = juce::Colour (0xff8f9bff);
        P.accent2 = juce::Colour (0xffdfe3ff);
        P.glow = juce::Colour (0xff9aa8ff);
    }

    // the little stair beside the title
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        juce::Path p;
        const float x = r.getX(), y = r.getBottom(), w = r.getWidth() / 3.0f, h = r.getHeight() / 3.0f;
        p.startNewSubPath (x, y);
        p.lineTo (x, y - h);
        p.lineTo (x + w, y - h);
        p.lineTo (x + w, y - 2.0f * h);
        p.lineTo (x + 2.0f * w, y - 2.0f * h);
        p.lineTo (x + 2.0f * w, y - 3.0f * h);
        p.lineTo (x + 3.0f * w, y - 3.0f * h);
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
    }

    const char* const kAbout =
        "Penrose makes any sound rise forever, or fall forever, like the Shepard tone: the sound that seems to climb and climb and never get any higher.\n\n"
        "The trick is a stair of voices an octave apart that all climb together. The loudest are in the middle of the climb and the ones at the very top and bottom are silent, "
        "so as a voice fades out at the top another fades in at the bottom, and your ear never finds an end. Climb is how fast it goes (semitones per second); Reach is how many "
        "octaves tall the stair is; Bell is how few octaves are heard at once (narrow makes each rising line stand out); Centre moves the whole stair up or down.\n\n"
        "Weave chooses how the voices are made. At 0 each voice is a pitch-shifted copy of your sound (best on pads, voices, tones). At 100 each voice is a resonant filter "
        "climbing through your sound (best on noise, drums, cymbals, because nothing is shifted so the hits stay); with Notches on, the filters cut instead of lift. In between uses both. "
        "Grain sets the size of the shifted grains (tight or smooth) and Sharpness how narrow the filters are.\n\n"
        "Feedback sends the climbing sound round again at the Echo time, each repeat one step higher, so echoes rise forever. Spread moves left and right out of step for a wide, shimmering image. "
        "Tone softens it. FREEZE holds the last moment of the input and climbs it forever. Direction is up, down, or up and down.\n\n"
        "Sync to tempo locks the climb to the song position (Bars per octave), so it repeats exactly every time the song loops, and Echo snaps to a note length. "
        "Double-click the stair, or press RESET CLIMB, to start the climb again from the bottom. The sound is delayed by about 52 ms (the plugin reports it), so dry, shifted and filtered parts line up.";
}

juce::AudioProcessorEditor* PenroseTraits::createEditor (sk::SkProcessorBase& p)
{
    penrosePalette();
    return sk::rite::makeEditor<PenroseEditor> (static_cast<PenroseProcessor&> (p));
}

//==============================================================================
PenroseStage::PenroseStage (PenroseProcessor& p) : Stage (p), typed (p) {}

void PenroseStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pClimb, param (pClimb) + w.deltaY * 6.0f);
}

void PenroseStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    inSm += (view.in - inSm) * 0.3f;
    for (int k = 0; k < pen::Dsp::kV; ++k) ampSm[(size_t) k] += (view.amp[(size_t) k] - ampSm[(size_t) k]) * 0.5f;
}

void PenroseStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();
    const float t = (float) time;
    const float R0 = 36.0f, R1 = 108.0f;
    const float weave = param (pWeave) * 0.01f, feed = param (pFeed) * 0.01f;
    const bool frozen = haveView && view.frozen;

    // echoes: rings that spread outward while feedback sends the sound round again
    if (feed > 0.02f)
    {
        const int rings = 1 + (int) (feed * 4.0f);
        for (int i = 0; i < rings; ++i)
        {
            const float ph = std::fmod (t * (0.25f + 0.3f * feed) + (float) i / (float) rings, 1.0f);
            const float rr = R1 + 4.0f + ph * 24.0f;
            g.setColour (P.accent.withAlpha ((1.0f - ph) * 0.35f * feed));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.0f);
        }
    }

    // the outer ring, and a quiet halo that breathes with the input
    g.setColour (P.line.withAlpha (0.6f));
    g.drawEllipse (c.x - R1 - 8.0f, c.y - R1 - 8.0f, (R1 + 8.0f) * 2.0f, (R1 + 8.0f) * 2.0f, 0.8f);
    glow (g, c, 70.0f + 20.0f * inSm, P.glow, 0.04f + 0.25f * levelSm);

    // the spiral the voices climb
    {
        juce::Path sp;
        for (int i = 0; i <= 90; ++i)
        {
            const float u = (float) i / 90.0f;
            const auto q = onCircle (c, R0 + (R1 - R0) * u, u * kTwoPi);
            if (i == 0) sp.startNewSubPath (q); else sp.lineTo (q);
        }
        g.setColour (P.line.withAlpha (0.85f));
        g.strokePath (sp, juce::PathStrokeType (1.0f));
        // the steps: a tick at each octave on the stair
        const int V = haveView && view.V > 0 ? view.V : (int) param (pReach);
        for (int k = 0; k < V; ++k)
        {
            const float u = (float) k / (float) V;
            const float a = u * kTwoPi, r = R0 + (R1 - R0) * u;
            g.setColour (P.line.withAlpha (0.9f));
            g.drawLine (onCircle (c, r - 3.0f, a).x, onCircle (c, r - 3.0f, a).y, onCircle (c, r + 3.0f, a).x, onCircle (c, r + 3.0f, a).y, 1.0f);
        }
    }

    // the voices: lit stones on the spiral; the sweep's filters are drawn as arcs at the same places
    if (haveView)
    {
        const float bandHalf = 0.05f + 0.22f * (1.0f - param (pSharp) * 0.01f);
        for (int k = 0; k < view.V; ++k)
        {
            const float u = view.u[(size_t) k], a = juce::jlimit (0.0f, 1.0f, ampSm[(size_t) k] * 1.7f);
            if (a < 0.02f) continue;
            const float ang = u * kTwoPi, r = R0 + (R1 - R0) * u;
            const auto q = onCircle (c, r, ang);
            if (weave > 0.04f)
                arc (g, c, r, ang - bandHalf, ang + bandHalf, P.accent2.withAlpha ((0.15f + 0.8f * a) * juce::jmin (1.0f, weave * 1.6f)), 1.5f + 2.5f * a);
            const float stone = 1.0f - weave * 0.6f;
            glow (g, q, 12.0f + 12.0f * a, P.glow, (0.1f + 0.5f * a) * stone);
            g.setColour (P.accent2.withAlpha ((0.25f + 0.75f * a) * stone));
            g.fillEllipse (q.x - 2.0f - 3.0f * a, q.y - 2.0f - 3.0f * a, 4.0f + 6.0f * a, 4.0f + 6.0f * a);
        }
    }

    // frozen: frost round the stair
    if (frozen)
    {
        g.setColour (P.accent2.withAlpha (0.22f + 0.08f * std::sin (t * 2.0f)));
        g.drawEllipse (c.x - R1 - 14.0f, c.y - R1 - 14.0f, (R1 + 14.0f) * 2.0f, (R1 + 14.0f) * 2.0f, 1.4f);
        for (int i = 0; i < 24; ++i)
        {
            const float a = kTwoPi * (float) i / 24.0f;
            const auto p0 = onCircle (c, R1 + 14.0f, a), p1 = onCircle (c, R1 + 14.0f + (i % 2 ? 5.0f : 9.0f), a);
            g.drawLine (p0.x, p0.y, p1.x, p1.y, 1.0f);
        }
    }

    // the middle: how fast, and how it is made
    {
        juce::String big, sub;
        if (haveView && view.synced)
        {
            big = kBarNames[juce::jlimit (0, 5, juce::roundToInt (param (pBars)))];
            sub = view.playing ? "PER OCTAVE" : "PER OCTAVE (STOPPED)";
        }
        else
        {
            const int d = juce::roundToInt (param (pDir));
            big = juce::String (d == 0 ? "+" : (d == 1 ? "-" : "+/-")) + juce::String (param (pClimb), 1);
            sub = "SEMITONES / SEC";
        }
        g.setColour (P.ink);
        g.setFont (cinzel (24.0f).withExtraKerningFactor (0.06f));
        g.drawText (big, juce::Rectangle<float> (c.x - 70.0f, c.y - 22.0f, 140.0f, 28.0f), juce::Justification::centred, false);
        g.setColour (P.accent);
        g.setFont (cinzel (9.5f).withExtraKerningFactor (0.3f));
        g.drawText (sub, juce::Rectangle<float> (c.x - 90.0f, c.y + 6.0f, 180.0f, 13.0f), juce::Justification::centred, false);
        juce::String how = weave < 0.05f ? "STACK" : (weave > 0.95f ? (param (pNotch) > 0.5f ? "NOTCH SWEEP" : "SWEEP") : "STACK + SWEEP");
        if (frozen) how = "FROZEN  " + how;
        g.setColour (P.dim);
        g.setFont (cinzel (9.0f).withExtraKerningFactor (0.3f));
        g.drawText (how, juce::Rectangle<float> (c.x - 90.0f, c.y + 20.0f, 180.0f, 13.0f), juce::Justification::centred, false);
    }
}

//==============================================================================
PenroseEditor::PenroseEditor (PenroseProcessor& p)
    : Editor (p, { "Penrose", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);

    // nine dials on the ring
    static const struct { int param; const char* label; } dials[9] = {
        { pClimb, "Climb" }, { pReach, "Reach" }, { pWeave, "Weave" }, { pBell, "Bell" }, { pCentre, "Centre" },
        { pFeed, "Feedback" }, { pEcho, "Echo" }, { pSpread, "Spread" }, { pMix, "Mix" } };
    for (int i = 0; i < 9; ++i) nodes9[(size_t) i] = node (dials[i].param, dials[i].label, 40.0f * (float) i);

    freezeButton = button ("FREEZE", [this] { setFreeze (typed.getParam (pFreeze) < 0.5f); });
    freezeButton->setTooltip ("Hold the last moment of the input and climb it forever. Click again to let go.");
    button ("RESET CLIMB", [this] { typed.sendCommand (cmdReset); })->setTooltip ("Start the climb again from the bottom of the stair (double-click the stair too).");

    setting (pDir, "Direction");
    setting (pSync, "Sync to tempo");
    setting (pBars, "Bars per octave");
    setting (pGrain, "Grain");
    setting (pSharp, "Sharpness");
    setting (pNotch, "Notches");
    setting (pTone, "Tone");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
}

void PenroseEditor::setFreeze (bool on)
{
    if (auto* prm = typed.state->getParameter (typed.info (pFreeze).id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (on ? 1.0f : 0.0f);
        prm->endChangeGesture();
    }
}

void PenroseEditor::tick()
{
    if (stage.haveView)
    {
        const auto& v = stage.view;
        freezeButton->setToggleState (typed.getParam (pFreeze) > 0.5f, juce::dontSendNotification);
        nodes9[0]->lit = v.level;
        nodes9[5]->lit = typed.getParam (pFeed) * 0.01f;
        nodes9[2]->lit = typed.getParam (pWeave) * 0.01f;
        for (auto* n : { nodes9[0], nodes9[2], nodes9[5] }) n->repaint();
    }
}

void PenroseEditor::status (juce::String& s)
{
    const auto& v = stage.view;
    if (! stage.haveView) { s = "Put it on a track and play something"; return; }
    if (v.frozen) { s = "Frozen: climbing the last moment forever"; return; }
    if (v.synced) { s = v.playing ? "Locked to the song position" : "Sync is on: press play, or it climbs freely at the tempo"; return; }
    s = juce::String (v.V) + " octaves tall  .  " + (v.fb > 0.02f ? "echoes rise at " + juce::String (juce::roundToInt (v.echoMs)) + " ms" : juce::String ("no feedback"));
}
