#include "LiturgyEditor.h"
#include <algorithm>
#include <cmath>

using namespace ltg;

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;
    constexpr float kTwoPi = juce::MathConstants<float>::twoPi;

    void liturgyPalette()
    {
        // Classic: dark ink, cold steel, old gold gears and ember
        skc::classic() = { juce::Colour (0xff0b1013), juce::Colour (0xff121a1f), juce::Colour (0xff0e161b), juce::Colour (0xff263640),
                           juce::Colour (0xff35495a), juce::Colour (0xffdcecf2), juce::Colour (0xff86a0ad), juce::Colour (0xff5fc7c0),
                           juce::Colour (0xffc9a46a), juce::Colour (0xffd9622e), juce::Colour (0xff1f3a40), juce::Colour (0xffe8fbff),
                           juce::Colour (0xffff8a4a), juce::Colour (0xff121a1f), juce::Colour (0xff1f4a4c) };
        // Grimoire: a cold steel-teal / verdigris (ember belongs to Warband), old gold as the second colour
        skc::grimoireAccent() = { juce::Colour (0xff4fa99a), juce::Colour (0xff7fd1bf), juce::Colour (0xffc9a46a), juce::Colour (0xff0d2a2a) };
    }

    juce::Colour gold()  { return skc::steel; }   // old gold in both styles (second colour / classic steel slot)
    juce::Colour ember() { return grimoire::on() ? grimoire::col::ember : skc::rust; }

    juce::Point<float> polar (juce::Point<float> c, float r, float a) { return { c.x + std::sin (a) * r, c.y - std::cos (a) * r }; }

    // a toothed wheel
    juce::Path gearPath (juce::Point<float> c, float rIn, float rOut, int teeth, float ang)
    {
        juce::Path p;
        const float w = kTwoPi / (float) teeth;
        for (int k = 0; k < teeth; ++k)
        {
            const float a0 = ang + (float) k * w;
            const auto q0 = polar (c, rIn, a0), q1 = polar (c, rOut, a0 + 0.18f * w);
            const auto q2 = polar (c, rOut, a0 + 0.5f * w), q3 = polar (c, rIn, a0 + 0.68f * w);
            if (k == 0) p.startNewSubPath (q0); else p.lineTo (q0);
            p.lineTo (q1);
            p.lineTo (q2);
            p.lineTo (q3);
        }
        p.closeSubPath();
        return p;
    }

    const char* stateWord (float a)
    {
        return a < 0.2f ? "human" : (a < 0.6f ? "stirring" : (a < 0.9f ? "awake" : "machine"));
    }
}

juce::AudioProcessorEditor* LiturgyTraits::createEditor (sk::SkProcessorBase& p)
{
    liturgyPalette();
    return sk::ui::makeEditor<LiturgyEditor> (static_cast<LiturgyProcessor&> (p));
}

//==============================================================================
LiturgyMap::LiturgyMap (LiturgyProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

juce::Point<float> LiturgyMap::centre() const { return { getWidth() * 0.5f, getHeight() * 0.5f }; }

void LiturgyMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    const float dt = 1.0f / 30.0f;
    const float inLevel = haveView ? view.in : inNow;
    inSm += (inLevel - inSm) * 0.3f;
    cantSm += (view.cant - cantSm) * 0.35f;
    choirSm += (view.choir - choirSm) * 0.2f;
    awakeSm += ((haveView ? view.awaken : param (pAwakening) * 0.01f) - awakeSm) * 0.2f;
    glitchSm += (view.glitch - glitchSm) * 0.5f;
    for (int i = 0; i < kCogs; ++i)
        bandSm[(size_t) i] += (view.band[(size_t) i] - bandSm[(size_t) i]) * 0.35f;

    // speed follows the voice; the ring wheels counter-turn
    const float speed = 0.12f + 2.2f * inSm * (0.3f + awakeSm);
    angle[0] += dt * speed * 0.45f;
    for (int i = 1; i < 5; ++i)
        angle[(size_t) i] += dt * speed * ((i & 1) ? -1.0f : 1.0f) * (0.9f + 0.25f * (float) (i % 2));
    ringSpin += dt * (0.03f + 0.15f * inSm);

    if (view.syllables != lastSyl) { lastSyl = view.syllables; pulse = 1.0f; }
    pulse *= 0.82f;
    if (view.glitchCount != lastGlitch) { lastGlitch = view.glitchCount; tear = 1.0f; }
    tear *= 0.9f;
}

void LiturgyMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g);

    const auto c = centre();
    const float t = (float) time;
    const float ringR = juce::jmin ((float) getWidth(), (float) getHeight()) * 0.5f - 52.0f;
    const float bigOut = 76.0f, bigIn = 65.0f;
    const float smallOut = 40.0f, smallIn = 33.0f;
    const auto accent = skc::brass;
    const auto gld = gold();
    const auto emb = ember();

    // the choir: a quiet halo behind everything
    glow (g, c, ringR * 0.95f, accent, 0.05f + 0.22f * choirSm + 0.06f * inSm);

    // the ring: dashed track, 48 ticks turning slowly
    dashedRing (g, c, ringR, 0.28f);
    for (int i = 0; i < 48; ++i)
    {
        const float a = ringSpin + (float) i * kTwoPi / 48.0f;
        const float r1 = ringR + ((i % 4 == 0) ? 7.0f : 3.5f);
        g.setColour (accent.withAlpha ((i % 4 == 0) ? 0.5f : 0.22f));
        g.drawLine (polar (c, ringR, a).x, polar (c, ringR, a).y, polar (c, r1, a).x, polar (c, r1, a).y, 1.0f);
    }

    // glitch: slices torn sideways across the ring
    const float jitter = tear > 0.05f ? std::sin (t * 90.0f) * 5.0f * tear : 0.0f;
    if (tear > 0.08f)
        for (int k = 0; k < 6; ++k)
        {
            const float y = c.y - ringR + std::fmod ((float) k * 61.0f + t * 233.0f, ringR * 2.0f);
            const float off = std::sin (t * 71.0f + (float) k * 5.1f) * 26.0f * tear;
            g.setColour (skc::spark.withAlpha (0.28f * tear));
            g.fillRect (c.x - ringR * 0.8f + off, y, ringR * 1.6f, 1.6f);
        }

    // the twelve vocoder bands: radial bars between the great gear and the ring
    const float barIn = bigOut + 14.0f, barMax = ringR - smallOut - 14.0f - barIn;
    for (int i = 0; i < kCogs; ++i)
    {
        const float a = (float) i * kTwoPi / (float) kCogs + kTwoPi / 24.0f + ringSpin * 0.5f;
        const float e = juce::jlimit (0.0f, 1.0f, bandSm[(size_t) i]);
        const float len = 6.0f + barMax * e;
        const auto p0 = polar (c, barIn, a), p1 = polar (c, barIn + len, a);
        g.setColour (accent.withAlpha (0.12f + 0.2f * e));
        g.drawLine (p0.x, p0.y, p1.x, p1.y, 5.0f);
        g.setColour (juce::Colour (skc::line).interpolatedWith (skc::spark, 0.2f + 0.8f * e).withAlpha (0.4f + 0.6f * e));
        g.drawLine (p0.x, p0.y, p1.x, p1.y, 1.6f);
    }

    // four small gears on the ring (the diagonals)
    for (int i = 1; i < 5; ++i)
    {
        const float az = kPi * 0.25f + (float) (i - 1) * kPi * 0.5f;
        auto p = polar (c, ringR, az);
        p.x += jitter * (float) ((i % 3) - 1);
        const int teeth = (i & 1) ? 9 : 11;
        const float hot = juce::jlimit (0.0f, 1.0f, pulse * cantSm * 1.5f + 0.5f * inSm);
        glow (g, p, smallOut * 1.9f, hot > 0.4f ? emb : accent, 0.04f + 0.3f * hot);
        const auto gp = gearPath (p, smallIn, smallOut, teeth, angle[(size_t) i]);
        g.setColour (skc::panel);
        g.fillPath (gp);
        g.setColour (gld.interpolatedWith (emb, juce::jlimit (0.0f, 1.0f, pulse * cantSm * 2.0f)).withAlpha (0.55f + 0.45f * hot));
        g.strokePath (gp, juce::PathStrokeType (1.4f));
        g.setColour (gld.withAlpha (0.55f));
        for (int s = 0; s < 3; ++s)
        {
            const float a = angle[(size_t) i] + (float) s * kTwoPi / 3.0f;
            const auto q = polar (p, smallIn - 4.0f, a);
            g.drawLine (p.x, p.y, q.x, q.y, 1.2f);
        }
        g.drawEllipse (p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f, 1.0f);
        g.setColour (emb.withAlpha (0.35f + 0.65f * hot));
        g.fillEllipse (p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f);
    }

    // the great gear, with Awakening written in it
    {
        glow (g, c, bigOut * 1.8f, accent, 0.06f + 0.3f * inSm + 0.2f * pulse * cantSm);
        const auto gp = gearPath (c, bigIn, bigOut, 18, angle[0]);
        g.setColour (skc::bg);
        g.fillPath (gp);
        g.setColour (gld);
        g.strokePath (gp, juce::PathStrokeType (1.8f));
        // an Awakening arc inside the rim, ember where the machine has taken over
        juce::Path track, fill;
        const float r0 = bigIn - 9.0f, a0 = -kPi * 0.75f, a1 = kPi * 0.75f;
        track.addCentredArc (c.x, c.y, r0, r0, 0.0f, a0, a1, true);
        g.setColour (skc::line);
        g.strokePath (track, juce::PathStrokeType (3.0f));
        fill.addCentredArc (c.x, c.y, r0, r0, 0.0f, a0, a0 + (a1 - a0) * juce::jlimit (0.0f, 1.0f, awakeSm), true);
        g.setColour (gld.interpolatedWith (emb, awakeSm));
        g.strokePath (fill, juce::PathStrokeType (3.0f));
        // slow inner ticks
        for (int i = 0; i < 24; ++i)
        {
            const float a = angle[0] * -1.5f + (float) i * kTwoPi / 24.0f;
            g.setColour (accent.withAlpha (0.25f));
            g.drawLine (polar (c, 28.0f, a).x, polar (c, 28.0f, a).y, polar (c, 32.0f, a).x, polar (c, 32.0f, a).y, 1.0f);
        }

        const int awake = juce::roundToInt (param (pAwakening));
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.0f, true).withExtraKerningFactor (0.2f));
        g.drawText ("AWAKE", juce::Rectangle<float> (c.x - 40.0f, c.y - 27.0f, 80.0f, 12.0f), juce::Justification::centred, false);
        g.setColour (skc::spark);
        g.setFont (grimoire::on() ? grimoire::display (34.0f) : skc::title (28.0f));
        g.drawText (juce::String (awake), juce::Rectangle<float> (c.x - 40.0f, c.y - 17.0f, 80.0f, 36.0f), juce::Justification::centred, false);
        g.setColour (gld);
        g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (10.0f));
        g.drawText (stateWord (param (pAwakening) * 0.01f), juce::Rectangle<float> (c.x - 40.0f, c.y + 18.0f, 80.0f, 14.0f), juce::Justification::centred, false);
    }

    infoBox (g, { (float) getWidth() - 214.0f, 12.0f, 202.0f, 24.0f }, "Drag: up/down turns Awakening");
    if (! haveView || proc.getEnvFrameCount() == 0)
        infoBox (g, { c.x - 130.0f, (float) getHeight() - 36.0f, 260.0f, 24.0f }, "Speak into it: the gears turn with your voice");

    endClip (g);
}

void LiturgyMap::mouseDown (const juce::MouseEvent& e)
{
    dragStart = e.position;
    dragBegin (pAwakening, -1);
}

void LiturgyMap::mouseDrag (const juce::MouseEvent& e)
{
    dragSet (pAwakening, dragV0 + (dragStart.y - e.position.y) / 2.2f);
}

void LiturgyMap::mouseUp (const juce::MouseEvent&) { dragEnd(); }
void LiturgyMap::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pAwakening }); }

void LiturgyMap::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    dragBegin (pAwakening, -1);
    dragSet (pAwakening, param (pAwakening) + w.deltaY * 25.0f);
    dragEnd();
}

//==============================================================================
LiturgyEditor::LiturgyEditor (LiturgyProcessor& p)
    : Editor (p, { "Litur", "gy", "a cold machine voice, intoned on one note",
                   "LITURGY", "MACHINE CHOIR", { "VOICE", "CANT", "GLITCH", "DEPTH", "CHAMBER", "OUTPUT" }, sk::ui::Emblem::eye, 2, "BOOK IV", 4 }),
      map (p)
{
    setMap (map);

    // the always-visible strip: Awakening and the three voices
    knob (pAwakening);
    knob (pVocoder);
    knob (pCant);
    knob (pChoir, "Rite Choir");

    heading (0, "THE NOTE");
    row (0, pRoot);
    row (0, pOctave);
    row (0, pIntone);
    choices (0, pScale, 3);
    heading (0, "THE CHANT");
    choices (0, pCarrier, 2);
    row (0, pDetune);
    row (0, pUnison);
    row (0, pMix);

    heading (1, "THE CANT");
    row (1, pCadence);
    row (1, pGate);
    note (1, "The Cant is an invented machine speech of made-up syllables, fired by your rhythm and intoned on the root. "
             "Its level is the Cant knob above; Cadence sets how fast it speaks, Gate how loud you must be before it does.", 6);
    heading (1, "SYLLABLES");
    button (1, "REROLL", [this] { proc.reroll(); });

    heading (2, "DATA GLITCH");
    row (2, pGlitch);
    row (2, pGlitchRate);
    row (2, pGlitchChance);
    choices (2, pGlitchSync, 3);

    heading (3, "WEIGHT & METAL");
    row (3, pDepth);
    row (3, pMetal);
    row (3, pCrush);
    note (3, "Depth is a sub-octave under the root. Metal rings a modulator and resonator tuned to it. Crush is a clinical digital edge.", 4);

    heading (4, "THE CHAMBER");
    row (4, pChamber);
    choices (4, pRoom, 2);
    note (4, "Chamber is short and metallic; Cathedral is long and cold.", 2);

    heading (5, "OUTPUT");
    row (5, pMix);
    row (5, pOutput);
    row (5, pCeiling);
    toggle (5, pDelta);
    outputSection (5);

    finish();
}

void LiturgyEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const double sr = proc.getSampleRate();
    const double ms = sr > 0.0 ? 1000.0 * proc.getLatencySamples() / sr : 0.0;
    labels.add ("LATENCY");   values.add (juce::String (ms, 1) + " ms");
    labels.add ("INTONE");    values.add (fmt (pIntone));
    labels.add ("CEILING");   values.add (fmt (pCeiling));

    const int key = juce::jlimit (0, 11, (int) std::lround (proc.getParam (pRoot)));
    const int oct = juce::jlimit (1, 4, (int) std::lround (proc.getParam (pOctave)));
    const int scale = juce::jlimit (0, 4, (int) std::lround (proc.getParam (pScale)));
    rightLabel = "KEY";
    rightValue = juce::String (kRoots[key]) + juce::String (oct) + " " + kScales[scale];
}
