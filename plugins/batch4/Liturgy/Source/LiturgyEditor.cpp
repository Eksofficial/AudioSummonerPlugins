#include "LiturgyEditor.h"
#include <algorithm>
#include <cmath>

using namespace ltg;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void liturgyPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff06090b);
        P.panel = juce::Colour (0xff0f171c);
        P.line = juce::Colour (0xff2a3b45);
        P.ink = juce::Colour (0xffdcecf2);
        P.dim = juce::Colour (0xff86a0ad);
        P.accent = juce::Colour (0xff5fd0e6);
        P.accent2 = juce::Colour (0xffe8fbff);
        P.glow = juce::Colour (0xff6fe0ff);
    }

    // the little cog beside the title
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const auto ctr = r.getCentre();
        const float R = r.getWidth() * 0.5f;
        juce::Path p;
        for (int i = 0; i < 8; ++i)
        {
            const float a = (float) i * kTwoPi / 8.0f;
            const float w = kTwoPi / 8.0f * 0.28f;
            p.addQuadrilateral (ctr.x + std::sin (a - w) * R * 0.78f, ctr.y - std::cos (a - w) * R * 0.78f,
                                ctr.x + std::sin (a - w * 0.6f) * R, ctr.y - std::cos (a - w * 0.6f) * R,
                                ctr.x + std::sin (a + w * 0.6f) * R, ctr.y - std::cos (a + w * 0.6f) * R,
                                ctr.x + std::sin (a + w) * R * 0.78f, ctr.y - std::cos (a + w) * R * 0.78f);
        }
        p.addEllipse (ctr.x - R * 0.8f, ctr.y - R * 0.8f, R * 1.6f, R * 1.6f);
        g.setColour (c);
        g.fillPath (p);
        g.setColour (sk::rite::pal().bg);
        g.fillEllipse (ctr.x - R * 0.42f, ctr.y - R * 0.42f, R * 0.84f, R * 0.84f);
    }

    const char* const kAbout =
        "Liturgy is a deep, cold machine voice for games and film: an ancient machine intelligence, an intoned digital priest, a vast synthetic choir of one. "
        "Your voice is listened to for its loudness, its bands and its rhythm (its pitch is ignored), then re-sung on one note.\n\n"
        "Root, Octave and Scale choose the note and what stands on it. Intone is how hard the pitch is locked. Three voices speak: the Vocoder (your speech shapes a "
        "chant stack of saws, pulses, a square drone or pitched noise), the Cant (an invented machine speech of made-up syllables, fired by your rhythm and intoned on the "
        "root) and the Rite Choir (a quiet sustained choir that swells with you). Depth adds a sub-octave, Metal rings a modulator and resonator tuned to the root, Crush "
        "degrades it digitally. Glitch tears the voice with data stutters, freezes, skips, bit-bursts and dropouts (seeded, optionally tempo-synced). The Chamber is a small "
        "metallic room, or a long cold Cathedral.\n\n"
        "Awakening is the macro: 0 is your own voice, untouched; 100 is the full machine.\n\n"
        "How it differs from Lich: Lich turns a voice into a creature: it pushes the pitch down and warps the formants for ghouls, wraiths, demons and dragons, with growl, rasp, breath, "
        "ghost doubles, rot and distortion. Liturgy does none of that. It never makes a creature: the pitch is locked to a note and a scale like a chant, the voices are vocoder "
        "and formant carriers, the character is clinical and digital, its speech-like rhythm comes from your own envelope, and its damage is data glitches and tuned metal.\n\n"
        "REROLL gives a different seed (different syllables, glitches and wander); Lock Randomness keeps one. Delta Solo (in the settings) plays only what the plugin is changing.";
}

juce::AudioProcessorEditor* LiturgyTraits::createEditor (sk::SkProcessorBase& p)
{
    liturgyPalette();
    return sk::rite::makeEditor<LiturgyEditor> (static_cast<LiturgyProcessor&> (p));
}

//==============================================================================
LiturgyStage::LiturgyStage (LiturgyProcessor& p) : Stage (p), typed (p) {}

void LiturgyStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    cantSm += (view.cant - cantSm) * 0.35f;
    choirSm += (view.choir - choirSm) * 0.2f;
    awakeSm += ((haveView ? view.awaken : param (pAwakening) * 0.01f) - awakeSm) * 0.2f;
    glitchSm += (view.glitch - glitchSm) * 0.5f;
    for (int i = 0; i < kCogs; ++i)
    {
        bandSm[(size_t) i] += (view.band[(size_t) i] - bandSm[(size_t) i]) * 0.35f;
        const float dir = (i & 1) ? -1.0f : 1.0f;
        angle[(size_t) i] += dir * dt * (0.15f + 2.4f * bandSm[(size_t) i] * (0.3f + awakeSm));
    }
    hubAngle += dt * (0.1f + 0.8f * levelSm);
    if (view.syllables != lastSyl) { lastSyl = view.syllables; pulse = 1.0f; }
    pulse *= 0.82f;
    if (view.glitchCount != lastGlitch) { lastGlitch = view.glitchCount; tear = 1.0f; }
    tear *= 0.9f;
}

void LiturgyStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();
    const float t = (float) time;

    // the choir: a quiet halo behind the cogs
    arc (g, c, 62.0f + 14.0f * choirSm, 0.0f, kTwoPi, P.accent.withAlpha (0.05f + 0.2f * choirSm), 10.0f);

    // the twelve cogs, meshed on a ring
    const float ringR = 98.0f;
    const float jitterX = tear > 0.05f ? std::sin (t * 90.0f) * 5.0f * tear : 0.0f;
    for (int i = 0; i < kCogs; ++i)
    {
        const float az = (float) i * kTwoPi / (float) kCogs;
        auto p = onCircle (c, ringR, az);
        p.x += jitterX * ((i % 3) - 1);
        const float e = juce::jlimit (0.0f, 1.0f, bandSm[(size_t) i]);
        const int teeth = 9 + (i % 3);
        const float rIn = 17.0f, rOut = 23.0f;
        glow (g, p, 26.0f, P.glow, 0.04f + 0.4f * e * (0.3f + awakeSm));
        juce::Path cog;
        for (int k = 0; k < teeth; ++k)
        {
            const float a0 = angle[(size_t) i] + (float) k * kTwoPi / (float) teeth, w = kTwoPi / (float) teeth * 0.5f;
            const auto q = [&] (float a, float r) { return juce::Point<float> (p.x + std::sin (a) * r, p.y - std::cos (a) * r); };
            if (k == 0) cog.startNewSubPath (q (a0, rIn)); else cog.lineTo (q (a0, rIn));
            cog.lineTo (q (a0 + w * 0.15f, rOut));
            cog.lineTo (q (a0 + w * 0.65f, rOut));
            cog.lineTo (q (a0 + w * 0.85f, rIn));
        }
        cog.closeSubPath();
        g.setColour (P.panel);
        g.fillPath (cog);
        g.setColour (P.line.interpolatedWith (P.accent, 0.25f + 0.75f * e));
        g.strokePath (cog, juce::PathStrokeType (1.2f));
        // spokes
        g.setColour (P.line.interpolatedWith (P.accent2, e * 0.8f).withAlpha (0.8f));
        for (int s = 0; s < 3; ++s)
        {
            const float a = angle[(size_t) i] + (float) s * kTwoPi / 3.0f;
            g.drawLine (p.x, p.y, p.x + std::sin (a) * (rIn - 3.0f), p.y - std::cos (a) * (rIn - 3.0f), 1.0f);
        }
        g.setColour (P.accent.withAlpha (0.25f + 0.7f * e));
        g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f);
    }

    // glitch: slices torn sideways off the inner ring
    if (tear > 0.08f)
    {
        for (int k = 0; k < 5; ++k)
        {
            const float y = c.y - 60.0f + std::fmod ((float) k * 37.0f + t * 211.0f, 120.0f);
            const float off = std::sin (t * 71.0f + (float) k * 5.1f) * 22.0f * tear;
            g.setColour (P.accent2.withAlpha (0.35f * tear));
            g.fillRect (c.x - 40.0f + off, y, 80.0f, 1.6f);
        }
    }

    // the hub: an iris that opens with Awakening, a pulse for each cant syllable
    {
        const float R = 40.0f;
        glow (g, c, 54.0f, P.glow, 0.10f + 0.35f * levelSm + 0.3f * pulse * cantSm);
        g.setColour (P.bg);
        g.fillEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f);
        g.setColour (P.accent.withAlpha (0.8f));
        g.drawEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f, 1.4f);
        tickRing (g, c, R + 3.0f, 36, 2.5f, P.accent.withAlpha (0.5f), hubAngle, 6, 1.0f);
        // iris blades
        const float open = 6.0f + 24.0f * awakeSm;
        for (int b = 0; b < 8; ++b)
        {
            const float a = hubAngle * 0.6f + (float) b * kTwoPi / 8.0f;
            juce::Path blade;
            blade.addTriangle (c.x + std::sin (a) * R * 0.96f, c.y - std::cos (a) * R * 0.96f,
                               c.x + std::sin (a + 0.9f) * open, c.y - std::cos (a + 0.9f) * open,
                               c.x + std::sin (a + 0.45f) * R * 0.5f, c.y - std::cos (a + 0.45f) * R * 0.5f);
            g.setColour (P.panel.brighter (0.15f));
            g.fillPath (blade);
            g.setColour (P.line);
            g.strokePath (blade, juce::PathStrokeType (0.8f));
        }
        const float er = 3.0f + 5.0f * pulse * cantSm + 3.0f * levelSm;
        glow (g, c, er * 3.0f, P.glow, 0.7f);
        g.setColour (P.accent2);
        g.fillEllipse (c.x - er, c.y - er, er * 2.0f, er * 2.0f);
    }
}

void LiturgyStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    const auto c = centre();
    if (std::hypot (p.x - c.x, p.y - c.y) < 150.0f)
    {
        dragging = true;
        startY = p.y;
        dragBegin (pAwakening);
    }
}

void LiturgyStage::stageDrag (juce::Point<float> p, const juce::MouseEvent&)
{
    if (dragging) dragSet (dragStartValue - (p.y - startY) / 2.2f);
}

void LiturgyStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pAwakening, param (pAwakening) + w.deltaY * 25.0f);
}

//==============================================================================
LiturgyEditor::LiturgyEditor (LiturgyProcessor& p)
    : Editor (p, { "Liturgy", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);

    // nine dials on the ring, 40 degrees apart
    static const struct { int param; const char* label; } dials[9] = {
        { pAwakening, "Awakening" }, { pRoot, "Root" }, { pScale, "Scale" }, { pIntone, "Intone" }, { pCadence, "Cadence" },
        { pGlitch, "Glitch" }, { pDepth, "Depth" }, { pChamber, "Chamber" }, { pMix, "Mix" } };
    for (int i = 0; i < 9; ++i) nodes9[(size_t) i] = node (dials[i].param, dials[i].label, 40.0f * (float) i);

    button ("REROLL", [this] { typed.reroll(); })->setTooltip ("A different seed: new syllables, glitches and inflections.");

    setting (pOctave, "Octave");
    setting (pVocoder, "Vocoder");
    setting (pCant, "Cant");
    setting (pChoir, "Rite choir");
    setting (pCarrier, "Carrier");
    setting (pDetune, "Detune");
    setting (pUnison, "Unison");
    setting (pGate, "Gate");
    setting (pMetal, "Metal");
    setting (pCrush, "Crush");
    setting (pGlitchRate, "Glitch rate");
    setting (pGlitchChance, "Glitch chance");
    setting (pGlitchSync, "Rate sync");
    setting (pRoom, "Room");
    setting (pDelta, "Delta Solo");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
}

void LiturgyEditor::tick()
{
    if (stage.haveView)
    {
        const auto& v = stage.view;
        nodes9[0]->lit = v.awaken;
        nodes9[4]->lit = v.cant;
        nodes9[5]->lit = v.glitch;
        nodes9[7]->lit = v.choir;
        for (auto* n : { nodes9[0], nodes9[4], nodes9[5], nodes9[7] }) n->repaint();
    }
}

void LiturgyEditor::status (juce::String& s)
{
    const int key = juce::jlimit (0, 11, (int) std::lround (typed.getParam (pRoot)));
    const int oct = juce::jlimit (1, 4, (int) std::lround (typed.getParam (pOctave)));
    const int scale = juce::jlimit (0, 4, (int) std::lround (typed.getParam (pScale)));
    const float a = typed.getParam (pAwakening) * 0.01f;
    s = juce::String (kRoots[key]) + juce::String (oct) + " " + kScales[scale] + "   .   " + (a < 0.2f ? "human" : (a < 0.6f ? "stirring" : (a < 0.9f ? "awake" : "machine")))
        + "   .   " + juce::String ((int) std::lround (typed.getParam (pIntone))) + "% intoned";
}
