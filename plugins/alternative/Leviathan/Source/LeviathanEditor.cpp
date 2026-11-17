#include "LeviathanEditor.h"
#include <algorithm>
#include <cmath>

using namespace lvt;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    const juce::Colour kSilver (0xff7fa9b8);
    constexpr float kCardW = 520.0f, kCardH = 420.0f;

    void leviPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff05090e);
        P.panel = juce::Colour (0xff0b1520);
        P.line = juce::Colour (0xff25465c);
        P.ink = juce::Colour (0xffd8edf3);
        P.dim = juce::Colour (0xff7d9eae);
        P.accent = juce::Colour (0xff3fa6c8);
        P.accent2 = juce::Colour (0xffd8edf3);
        P.glow = juce::Colour (0xff58c8e8);
    }

    // the little mark beside the title: an eye with a slit pupil
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path e;
        e.startNewSubPath (r.getX(), r.getCentreY());
        e.quadraticTo (r.getCentreX(), r.getY() - 2.0f, r.getRight(), r.getCentreY());
        e.quadraticTo (r.getCentreX(), r.getBottom() + 2.0f, r.getX(), r.getCentreY());
        g.strokePath (e, juce::PathStrokeType (1.4f));
        g.fillEllipse (r.getCentreX() - 1.0f, r.getCentreY() - 3.5f, 2.0f, 7.0f);
    }

    const char* const kAbout =
        "Leviathan puts one sound below the surface, where something lives. Everything down here is made of your sound: with no input the sea is still.\n\n"
        "Submerge crossfades from above the water to under it; Depth darkens and muffles it; Tail is how long the water rings. "
        "Whale Song has whales sing your sound back from far away, stretched and an octave down. Sonar rings a ping with your sound and its echoes come back from the range you set. "
        "The Creature (the Drowned Choir, the Leviathan, Whispers, the Deep One) is voiced by your sound: Level is how loud, Distance how far, and it answers your phrases as often as Answer says. "
        "CALL IT makes it answer the last phrase now, CALL A WHALE sends a whale, PING sends the sonar. The gear holds the rest: the place (Space), Undertow, Siren, the Encounter that closes in and surfaces, Coil, Surge.\n\n"
        "On the card: light wavers overhead and dims with Depth, bubbles rise with your sound, a ring spreads when the sonar pings, and the creature is the great eye in the dark: it opens and comes closer as it nears. Double-click the card for CALL IT.";
}

juce::AudioProcessorEditor* LeviathanTraits::createEditor (sk::SkProcessorBase& p)
{
    leviPalette();
    return sk::rite::makeEditor<LeviathanEditor> (static_cast<LeviathanProcessor&> (p));
}

//==============================================================================
void LeviathanStage::stageDouble (juce::Point<float>) { typed.sendCommand (cmdCall); }

void LeviathanStage::update (float dt)
{
    haveView = typed.copyView (view) || haveView;
    time += dt;
    if (! haveView) return;
    levelSm += (juce::jlimit (0.0f, 1.0f, view.level) - levelSm) * 0.25f;
    proxSm += (juce::jlimit (0.0f, 1.0f, view.prox) - proxSm) * 0.08f;
    callSm += ((view.creatureCall > 0.01f ? 1.0f : 0.0f) - callSm) * 0.15f;
    if (lastPings < 0) lastPings = view.pings;
    if (view.pings != lastPings) { lastPings = view.pings; pingRing = 0.001f; }
    if (pingRing > 0.0f) { pingRing += dt * 0.55f; if (pingRing > 1.0f) pingRing = 0.0f; }

    spawn -= dt;
    if (spawn <= 0.0f && levelSm > 0.02f)
    {
        spawn = 0.35f - 0.3f * levelSm;
        auto& b = bubbles[(size_t) nextBubble];
        nextBubble = (nextBubble + 1) % (int) bubbles.size();
        b.on = true; b.x = 40.0f + 440.0f * (float) std::fmod (time * 7.31f + nextBubble * 0.37f, 1.0f);
        b.y = kCardH - 30.0f; b.r = 1.5f + 3.0f * (float) std::fmod (nextBubble * 0.618f, 1.0f); b.v = 22.0f + 30.0f * levelSm; b.ph = nextBubble * 1.3f;
    }
    for (auto& b : bubbles)
        if (b.on) { b.y -= b.v * dt; if (b.y < 30.0f) b.on = false; }
}

void LeviathanStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built) { built = true; card = sk::card::makeCard ((int) kCardW, (int) kCardH, pal().bg, kSilver); }
    const auto& P = pal();
    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));

    const float depth = haveView ? juce::jlimit (0.0f, 1.0f, view.depth / 200.0f) : 0.1f;
    const float sub = haveView ? juce::jlimit (0.0f, 1.0f, view.submerge) : 1.0f;

    // the surface overhead: wavering lines of light that dim with depth
    {
        const float a = (0.35f * (1.0f - std::sqrt (depth))) * (0.4f + 0.6f * sub);
        for (int k = 0; k < 7; ++k)
        {
            juce::Path p;
            const float y0 = 36.0f + 7.0f * k;
            for (float x = 24.0f; x <= kCardW - 24.0f; x += 6.0f)
            {
                const float y = y0 + 2.5f * std::sin (x * 0.03f + time * (0.6f + 0.1f * k) + k) + 1.5f * std::sin (x * 0.09f - time);
                if (x == 24.0f) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            g.setColour (P.glow.withAlpha (a * (1.0f - 0.1f * k)));
            g.strokePath (p, juce::PathStrokeType (1.0f));
        }
    }

    // the creature: a great eye in the dark, at the side it is on, opening as it comes closer
    {
        const float az = haveView ? std::sin (view.creatureAz) : 0.0f;          // the engine's angle (radians) to the side it stands on
        const float el = haveView ? juce::jlimit (-1.0f, 1.0f, view.creatureEl / (0.5f * kPi)) : 0.0f;
        const juce::Point<float> c (kCardW * 0.5f + az * 150.0f, 215.0f - el * 50.0f);
        const bool present = haveView && view.creature > 0;
        const float open = present ? (0.15f + 0.85f * juce::jmax (proxSm, callSm)) : 0.0f;
        if (open > 0.02f)
        {
            const float w = 34.0f + 70.0f * open, h = 4.0f + 30.0f * open;
            glow (g, c, w * 2.2f, P.glow, 0.05f + 0.18f * open);
            juce::Path eye;
            eye.startNewSubPath (c.x - w, c.y);
            eye.quadraticTo (c.x, c.y - h * 1.9f, c.x + w, c.y);
            eye.quadraticTo (c.x, c.y + h * 1.9f, c.x - w, c.y);
            eye.closeSubPath();
            g.setColour (juce::Colour (0xff0a1c27).withAlpha (0.9f));
            g.fillPath (eye);
            g.setColour (P.accent.withAlpha (0.35f + 0.5f * open));
            g.strokePath (eye, juce::PathStrokeType (1.3f));
            // the iris and the slit
            const float ir = h * 0.95f;
            g.setColour (P.accent.withAlpha (0.25f + 0.4f * open));
            g.fillEllipse (c.x - ir, c.y - ir, ir * 2.0f, ir * 2.0f);
            g.setColour (juce::Colour (0xff02060a));
            g.fillEllipse (c.x - ir * 0.22f, c.y - ir * 0.95f, ir * 0.44f, ir * 1.9f);
            g.setColour (P.ink.withAlpha (0.5f * open));
            g.fillEllipse (c.x - ir * 0.5f, c.y - ir * 0.7f, ir * 0.25f, ir * 0.25f);
        }
    }

    // the whales' songs: long arcs
    if (haveView)
        for (int i = 0; i < Dsp::NWH; ++i)
        {
            const float l = juce::jlimit (0.0f, 1.0f, view.whaleLevel[(size_t) i] * 3.0f);
            if (l < 0.02f) continue;
            const float x = kCardW * 0.5f + std::sin (view.whaleAz[(size_t) i]) * 190.0f, y = 130.0f + 100.0f * i;
            for (int k = 0; k < 3; ++k)
            {
                juce::Path p; p.addCentredArc (x, y, 40.0f + 26.0f * k, 14.0f + 9.0f * k, 0.0f, -1.2f, 1.2f, true);
                g.setColour (P.dim.withAlpha (l * (0.5f - 0.13f * k)));
                g.strokePath (p, juce::PathStrokeType (1.2f));
            }
        }

    // the sonar ring
    if (pingRing > 0.0f)
    {
        const float r = 20.0f + 190.0f * pingRing;
        g.setColour (P.glow.withAlpha (0.55f * (1.0f - pingRing)));
        g.drawEllipse (kCardW * 0.5f - r, 330.0f - r * 0.55f, r * 2.0f, r * 1.1f, 1.4f);
    }

    // bubbles
    for (const auto& b : bubbles)
        if (b.on)
        {
            const float x = b.x + 4.0f * std::sin (b.y * 0.05f + b.ph);
            g.setColour (P.ink.withAlpha (0.25f));
            g.drawEllipse (x - b.r, b.y - b.r, b.r * 2.0f, b.r * 2.0f, 0.9f);
        }

    // the depth, in the corner
    g.setColour (P.dim);
    g.setFont (mono (10.0f));
    g.drawText (juce::String (haveView ? view.depth : 0.0f, 0) + " M", juce::Rectangle<float> (26.0f, kCardH - 40.0f, 90.0f, 14.0f), juce::Justification::centredLeft, false);
    if (haveView && view.encMode == 2)
    {
        g.setColour (P.accent);
        g.drawText (kStages[juce::jlimit (0, 5, view.stage)], juce::Rectangle<float> (kCardW - 150.0f, kCardH - 40.0f, 124.0f, 14.0f), juce::Justification::centredRight, false);
    }
}

//==============================================================================
LeviathanEditor::LeviathanEditor (LeviathanProcessor& p)
    : Editor (p, { "Leviathan", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);

    static const struct { int param; const char* label; } dials[8] = {
        { pSubmerge, "Submerge" }, { pDepth, "Depth" }, { pWhale, "Whale Song" }, { pCreature, "Creature" },
        { pCreatureLevel, "Level" }, { pCreatureDist, "Distance" }, { pTail, "Tail" }, { pSonar, "Sonar" } };
    for (int i = 0; i < 8; ++i)
    {
        auto* n = node (dials[i].param, dials[i].label, 22.5f + 45.0f * (float) i);
        if (dials[i].param == pCreature) { n->choiceFont = 8.0f; n->choiceBoxW = 56.0f; }
    }

    button ("CALL IT", [this] { typed.sendCommand (cmdCall); })->setTooltip ("The creature answers your last phrase now (double-click the card too).");
    button ("CALL A WHALE", [this] { typed.sendCommand (cmdWhale); })->setTooltip ("A whale sings your last phrase back from far away.");
    button ("PING", [this] { typed.sendCommand (cmdPing); })->setTooltip ("Send the sonar once: your sound rings a ping and its echoes come back from the Sonar Range.");

    setting (pMuffle, "Muffle");
    setting (pPressure, "Pressure pump");
    setting (pWobble, "Refraction");
    setting (pSpace, "Space");
    setting (pSpaceSounds, "Space sounds");
    setting (pUndertow, "Undertow");
    setting (pSiren, "Siren");
    setting (pCurrent, "Current");
    setting (pSonarRate, "Sonar every");
    setting (pSonarRange, "Sonar range");
    settingsPage();
    setting (pCreatureFeed, "Replies after you");
    setting (pAnswer, "Answer");
    setting (pEncounter, "Encounter");
    setting (pEncTime, "Encounter length");
    setting (pCoil, "Coil");
    setting (pSurge, "Surge");
    setting (pWidth, "Width");
    setting (pDry, "Dry (above water)");
    setting (pCeiling, "Ceiling");
    outputSettings();
}

void LeviathanEditor::tick() {}

void LeviathanEditor::status (juce::String& s)
{
    if (! stage.haveView) { s = "Put it on a track and play something, or just listen"; return; }
    const auto& v = stage.view;
    if (v.encMode == 2) { s = juce::String ("The serpent: ") + juce::String (kStages[juce::jlimit (0, 5, v.stage)]).toLowerCase(); return; }
    if (v.creature > 0 && v.prox > 0.5f) { s = juce::String (kCreatures[juce::jlimit (0, 4, v.creature)]) + " is close"; return; }
    s = juce::String (kSpaces[juce::jlimit (0, 4, v.space)]) + ", " + juce::String (v.depth, 0) + " m down";
}
