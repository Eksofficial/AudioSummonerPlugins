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

    // the plate is 860 x 212: the gears stand on an ellipse in the middle (the lists stand at the sides)
    const juce::Point<float> c { getWidth() * 0.5f, 94.0f };
    const float rx = 160.0f, ry = 66.0f;
    const float t = (float) time;
    const float bigOut = 40.0f, bigIn = 34.0f;
    const float smallOut = 25.0f, smallIn = 20.0f;
    const auto accent = skc::brass;
    const auto gld = gold();
    const auto emb = ember();
    auto E = [&] (float f, float a) { return juce::Point<float> (c.x + f * rx * std::sin (a), c.y - f * ry * std::cos (a)); };

    // the choir: a quiet halo behind everything
    glow (g, c, ry * 1.5f, accent, 0.05f + 0.22f * choirSm + 0.06f * inSm);

    // the ring: dashed track, 48 ticks turning slowly
    {
        juce::Path e, dashed;
        e.addEllipse (c.x - rx, c.y - ry, rx * 2.0f, ry * 2.0f);
        const float dashes[] = { 4.0f, 5.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, e, dashes, 2);
        g.setColour (accent.withAlpha (0.28f));
        g.fillPath (dashed);
    }
    for (int i = 0; i < 48; ++i)
    {
        const float a = ringSpin + (float) i * kTwoPi / 48.0f;
        const float f1 = 1.0f + ((i % 4 == 0) ? 0.1f : 0.05f);
        g.setColour (accent.withAlpha ((i % 4 == 0) ? 0.5f : 0.22f));
        g.drawLine (E (1.0f, a).x, E (1.0f, a).y, E (f1, a).x, E (f1, a).y, 1.0f);
    }

    // glitch: slices torn sideways across the ring
    const float jitter = tear > 0.05f ? std::sin (t * 90.0f) * 5.0f * tear : 0.0f;
    if (tear > 0.08f)
        for (int k = 0; k < 6; ++k)
        {
            const float y = c.y - ry + std::fmod ((float) k * 61.0f + t * 233.0f, ry * 2.0f);
            const float off = std::sin (t * 71.0f + (float) k * 5.1f) * 26.0f * tear;
            g.setColour (skc::spark.withAlpha (0.28f * tear));
            g.fillRect (c.x - rx * 0.8f + off, y, rx * 1.6f, 1.6f);
        }

    // the twelve vocoder bands: bars between the great gear and the ring
    for (int i = 0; i < kCogs; ++i)
    {
        const float a = (float) i * kTwoPi / (float) kCogs + kTwoPi / 24.0f + ringSpin * 0.5f;
        const float e = juce::jlimit (0.0f, 1.0f, bandSm[(size_t) i]);
        const float rd = std::hypot (rx * std::sin (a), ry * std::cos (a));
        const float f0 = (bigOut + 7.0f) / rd;
        const float f1 = f0 + juce::jmax (4.0f / rd, (0.93f - f0) * e);
        const auto p0 = E (f0, a), p1 = E (f1, a);
        g.setColour (accent.withAlpha (0.12f + 0.2f * e));
        g.drawLine (p0.x, p0.y, p1.x, p1.y, 4.0f);
        g.setColour (juce::Colour (skc::line).interpolatedWith (skc::spark, 0.2f + 0.8f * e).withAlpha (0.4f + 0.6f * e));
        g.drawLine (p0.x, p0.y, p1.x, p1.y, 1.5f);
    }

    // four small gears on the ring (the diagonals)
    for (int i = 1; i < 5; ++i)
    {
        const float az = kPi * 0.25f + (float) (i - 1) * kPi * 0.5f;
        auto p = E (1.0f, az);
        p.x += jitter * (float) ((i % 3) - 1);
        const int teeth = (i & 1) ? 9 : 11;
        const float hot = juce::jlimit (0.0f, 1.0f, pulse * cantSm * 1.5f + 0.5f * inSm);
        glow (g, p, smallOut * 1.9f, hot > 0.4f ? emb : accent, 0.04f + 0.3f * hot);
        const auto gp = gearPath (p, smallIn, smallOut, teeth, angle[(size_t) i]);
        g.setColour (skc::panel);
        g.fillPath (gp);
        g.setColour (gld.interpolatedWith (emb, juce::jlimit (0.0f, 1.0f, pulse * cantSm * 2.0f)).withAlpha (0.55f + 0.45f * hot));
        g.strokePath (gp, juce::PathStrokeType (1.3f));
        g.setColour (gld.withAlpha (0.55f));
        for (int s = 0; s < 3; ++s)
        {
            const float a = angle[(size_t) i] + (float) s * kTwoPi / 3.0f;
            const auto q = polar (p, smallIn - 3.0f, a);
            g.drawLine (p.x, p.y, q.x, q.y, 1.1f);
        }
        g.drawEllipse (p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f, 1.0f);
        g.setColour (emb.withAlpha (0.35f + 0.65f * hot));
        g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f);
    }

    // the great gear, with Awakening written in it
    {
        glow (g, c, bigOut * 1.8f, accent, 0.06f + 0.3f * inSm + 0.2f * pulse * cantSm);
        const auto gp = gearPath (c, bigIn, bigOut, 18, angle[0]);
        g.setColour (skc::bg);
        g.fillPath (gp);
        g.setColour (gld);
        g.strokePath (gp, juce::PathStrokeType (1.6f));
        // an Awakening arc inside the rim, ember where the machine has taken over
        juce::Path track, fill;
        const float r0 = bigIn - 6.0f, a0 = -kPi * 0.75f, a1 = kPi * 0.75f;
        track.addCentredArc (c.x, c.y, r0, r0, 0.0f, a0, a1, true);
        g.setColour (skc::line);
        g.strokePath (track, juce::PathStrokeType (2.5f));
        fill.addCentredArc (c.x, c.y, r0, r0, 0.0f, a0, a0 + (a1 - a0) * juce::jlimit (0.0f, 1.0f, awakeSm), true);
        g.setColour (gld.interpolatedWith (emb, awakeSm));
        g.strokePath (fill, juce::PathStrokeType (2.5f));

        const int awake = juce::roundToInt (param (pAwakening));
        g.setColour (skc::dim);
        g.setFont (skc::sans (8.0f, true).withExtraKerningFactor (0.2f));
        g.drawText ("AWAKE", juce::Rectangle<float> (c.x - 30.0f, c.y - 21.0f, 60.0f, 10.0f), juce::Justification::centred, false);
        g.setColour (skc::spark);
        g.setFont (grimoire::on() ? grimoire::display (26.0f) : skc::title (22.0f));
        g.drawText (juce::String (awake), juce::Rectangle<float> (c.x - 30.0f, c.y - 12.0f, 60.0f, 26.0f), juce::Justification::centred, false);
        g.setColour (gld);
        g.setFont (grimoire::on() ? grimoire::italic (11.0f) : skc::sans (9.0f));
        g.drawText (stateWord (param (pAwakening) * 0.01f), juce::Rectangle<float> (c.x - 30.0f, c.y + 14.0f, 60.0f, 12.0f), juce::Justification::centred, false);
    }

    if (! haveView || proc.getEnvFrameCount() == 0)
        infoBox (g, { c.x - 130.0f, 3.0f, 260.0f, 20.0f }, "Speak into it: the gears turn with your voice");
    else
        infoBox (g, { c.x - 101.0f, 3.0f, 202.0f, 20.0f }, "Drag: up/down turns Awakening");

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
void LiturgyCaption::paint (juce::Graphics& g)
{
    g.setColour (skc::brass);
    g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.18f));
    g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
}

void LiturgyGear::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    g.setColour (down ? skc::text : (over ? skc::text.withAlpha (0.9f) : skc::brass));
    for (int i = 0; i < 8; ++i)
    {
        const float a = (float) i / 8.0f * kTwoPi;
        g.drawLine (c.x + 6.0f * std::sin (a), c.y - 6.0f * std::cos (a), c.x + 9.0f * std::sin (a), c.y - 9.0f * std::cos (a), 2.4f);
    }
    g.drawEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f, 1.6f);
    g.drawEllipse (c.x - 2.5f, c.y - 2.5f, 5.0f, 5.0f, 1.2f);
}

LiturgyDelta::LiturgyDelta (sk::SkProcessorBase& p) : juce::Button ("Delta")
{
    setClickingTogglesState (true);
    setTooltip (juce::String ("Delta Solo (lit = on): ") + p.paramHelp (pDelta));
    attachment = std::make_unique<juce::ButtonParameterAttachment> (*p.state->getParameter (p.info (pDelta).id), *this, nullptr);
}

void LiturgyDelta::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const bool on = getToggleState();
    juce::Path t;
    t.addTriangle (c.x, c.y - 8.0f, c.x + 8.5f, c.y + 6.0f, c.x - 8.5f, c.y + 6.0f);
    if (on) { g.setColour (ember().withAlpha (0.28f)); g.fillPath (t); }
    g.setColour (on ? ember() : (down ? skc::text : (over ? skc::text.withAlpha (0.9f) : skc::brass)));
    g.strokePath (t, juce::PathStrokeType (1.6f));
    if (on) g.fillEllipse (c.x - 2.0f, c.y - 0.7f, 4.0f, 4.0f);
}

//==============================================================================
namespace
{
    using PBase = sk::SkProcessorBase;

    float nrm (PBase& p, int idx)
    {
        const auto& in = p.info (idx);
        return juce::jlimit (0.0f, 1.0f, (p.getParam (idx) - in.lo) / (in.hi - in.lo));
    }
    float hsh (int i, float seed) { const float v = std::sin ((float) i * 12.9898f + seed) * 43758.5453f; return v - std::floor (v); }

    // The small pictures at the top of the cards (viewBox 150 x 46). Each one moves with every parameter on its card;
    // all deterministic (a fixed hash, no random state).
    void drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box, PBase& p)
    {
        const float s = box.getHeight() / 46.0f;
        g.addTransform (juce::AffineTransform::scale (s).translated (box.getCentreX() - 75.0f * s, box.getY()));
        const auto gld = skc::brass, dimGld = skc::brass.withAlpha (0.45f);

        switch (which)
        {
            case 0:   // the note: Root and Octave set the height of the note on the staff (and its name), Intone how dead flat the line is
            {
                const float in = nrm (p, pIntone);
                const int key = juce::jlimit (0, 11, juce::roundToInt (p.getParam (pRoot)));
                const int oct = juce::jlimit (1, 4, juce::roundToInt (p.getParam (pOctave)));
                const float y0 = 38.0f - 30.0f * (float ((oct - 1) * 12 + key) / 47.0f);
                g.setColour (skc::line.withAlpha (0.55f));
                for (int k = 0; k < 4; ++k) g.drawLine (10.0f, 12.0f + 9.0f * (float) k, 140.0f, 12.0f + 9.0f * (float) k, 1.0f);
                auto wob = [&] (float x) { return y0 + (1.0f - in) * (5.0f * std::sin (x * 0.21f + 1.0f) + 3.0f * std::sin (x * 0.47f)); };
                juce::Path w;
                for (float x = 10.0f; x <= 140.0f; x += 2.0f) { if (x == 10.0f) w.startNewSubPath (x, wob (x)); else w.lineTo (x, wob (x)); }
                g.setColour (gld.withAlpha (0.35f + 0.65f * in));
                g.strokePath (w, juce::PathStrokeType (1.0f + 0.8f * in));
                const float by = wob (75.0f);
                g.setColour (gld.withAlpha (0.25f));
                g.fillEllipse (75.0f - 7.0f, by - 7.0f, 14.0f, 14.0f);
                g.setColour (skc::spark);
                g.fillEllipse (75.0f - 3.5f, by - 3.5f, 7.0f, 7.0f);
                g.setColour (skc::dim);
                g.setFont (skc::sans (9.0f, true));
                g.drawText (juce::String (kRoots[key]) + juce::String (oct), juce::Rectangle<float> (8.0f, 0.0f, 30.0f, 11.0f), juce::Justification::centredLeft, false);
                break;
            }
            case 1:   // the chant: Unison stacks the waves, Detune spreads them apart, the Choir is the halo, the Vocoder lifts the bands
            {
                const float vo = nrm (p, pVocoder), ch = nrm (p, pChoir), dt = nrm (p, pDetune);
                const int n = juce::jlimit (1, 7, juce::roundToInt (p.getParam (pUnison)));
                g.setColour (gld.withAlpha (0.03f + 0.2f * ch));
                g.fillEllipse (15.0f, 0.0f, 120.0f, 34.0f);
                g.setColour (gld.withAlpha (0.02f + 0.12f * ch));
                g.fillEllipse (35.0f, 5.0f, 80.0f, 24.0f);
                for (int k = 0; k < n; ++k)
                {
                    const float off = n > 1 ? ((float) k / (float) (n - 1) - 0.5f) * 2.0f : 0.0f;
                    juce::Path w;
                    for (float x = 10.0f; x <= 140.0f; x += 2.5f)
                    {
                        const float y = 15.0f + 6.0f * std::sin ((x - 10.0f) * 0.14f * (1.0f + off * dt * 0.25f) + off * dt * 2.0f);
                        if (x == 10.0f) w.startNewSubPath (x, y); else w.lineTo (x, y);
                    }
                    g.setColour (gld.withAlpha (0.55f));
                    g.strokePath (w, juce::PathStrokeType (1.0f));
                }
                for (int i = 0; i < 14; ++i)
                {
                    const float e = juce::jlimit (0.1f, 1.0f, 0.25f + 0.75f * hsh (i, 2.0f)) * vo;
                    const float h = 2.0f + 14.0f * e;
                    g.setColour (juce::Colour (skc::line).interpolatedWith (skc::spark, e).withAlpha (0.4f + 0.6f * e));
                    g.fillRect (12.0f + 9.5f * (float) i, 44.0f - h, 5.0f, h);
                }
                break;
            }
            case 2:   // the cant: Cadence packs in more syllables, Cant makes them taller, Gate is the line they must clear
            {
                const float ca = nrm (p, pCant), cd = nrm (p, pCadence), gt = nrm (p, pGate);
                const int n = 4 + juce::roundToInt (cd * 8.0f);
                const float w = 124.0f / (float) n, thr = gt * 0.7f, full = 4.0f + 30.0f * ca;
                for (int i = 0; i < n; ++i)
                {
                    const float lvl = 0.25f + 0.75f * hsh (i, 6.0f), h = full * lvl;
                    g.setColour ((lvl > thr ? juce::Colour (skc::spark).withAlpha (0.85f) : juce::Colour (skc::dim).withAlpha (0.35f)));
                    g.fillRoundedRectangle (13.0f + (float) i * w, 42.0f - h, juce::jmax (2.0f, w - 2.5f), h, 1.2f);
                }
                const float dashes[] = { 3.0f, 3.0f };
                g.setColour (skc::rust.withAlpha (0.75f));
                g.drawDashedLine (juce::Line<float> (6.0f, 42.0f - full * thr, 144.0f, 42.0f - full * thr), dashes, 2, 1.0f);
                g.setColour (dimGld);
                g.drawLine (8.0f, 43.0f, 142.0f, 43.0f, 1.0f);
                break;
            }
            case 3:   // the metal: Metal rings the comb, Depth swells the sub wave under it, Crush steps the wave into stairs
            {
                const float de = nrm (p, pDepth), me = nrm (p, pMetal), cr = nrm (p, pCrush);
                for (int i = 0; i < 12; ++i)
                {
                    const float k = 1.0f - 0.06f * (float) i;
                    g.setColour (gld.withAlpha (juce::jlimit (0.0f, 1.0f, 0.2f + 0.8f * me * k)));
                    g.drawLine (14.0f + 11.0f * (float) i, 3.0f, 14.0f + 11.0f * (float) i, 3.0f + (2.0f + 16.0f * me) * k, 1.6f);
                }
                const float hold = 1.0f + std::floor (cr * 7.0f), lev = 2.0f + std::floor ((1.0f - cr) * 14.0f);
                juce::Path w;
                for (float x = 10.0f; x <= 140.0f; x += 1.0f)
                {
                    const float xs = std::floor ((x - 10.0f) / hold) * hold;
                    const float v = std::round (std::sin (xs * 0.07f) * lev * 0.5f) / (lev * 0.5f);
                    const float y = 34.0f - (3.0f + 9.0f * de) * v;
                    if (x == 10.0f) w.startNewSubPath (x, y); else w.lineTo (x, y);
                }
                g.setColour (skc::spark.withAlpha (0.4f + 0.6f * juce::jmax (de, 0.35f)));
                g.strokePath (w, juce::PathStrokeType (1.3f + 0.8f * de));
                break;
            }
            case 4:   // the glitch: Rate cuts the line into more slots, Chance picks which are torn, Glitch tears them further
            {
                const float gl = nrm (p, pGlitch), rt = nrm (p, pGlitchRate), cn = nrm (p, pGlitchChance);
                const int n = 4 + juce::roundToInt (rt * 12.0f);
                const float w = 130.0f / (float) n;
                for (int i = 0; i < n; ++i)
                {
                    const float x0 = 10.0f + (float) i * w;
                    const bool fired = hsh (i, 3.0f) < cn && gl > 0.02f;
                    const float dy = fired ? (hsh (i, 8.0f) - 0.5f) * 2.0f * gl * 9.0f : 0.0f;
                    const float dx = fired ? (hsh (i, 9.0f) - 0.5f) * gl * w : 0.0f;
                    juce::Path seg;
                    for (float xx = 0.0f; xx <= w; xx += 1.5f)
                    {
                        const float y = 24.0f + dy + 8.0f * std::sin ((x0 + xx) * 0.18f);
                        if (xx == 0.0f) seg.startNewSubPath (x0 + dx + xx, y); else seg.lineTo (x0 + dx + xx, y);
                    }
                    g.setColour (fired ? juce::Colour (skc::spark) : dimGld);
                    g.strokePath (seg, juce::PathStrokeType (fired ? 1.5f : 1.0f));
                    if (fired)
                    {
                        const float bh = 4.0f + 12.0f * gl;
                        g.setColour (skc::spark.withAlpha (0.12f + 0.3f * gl));
                        g.fillRect (x0 + dx, 24.0f + dy - bh * 0.5f, w, bh);
                        g.setColour (skc::rust.withAlpha (0.8f));
                        g.fillRect (x0 + dx + hsh (i, 1.0f) * w * 0.6f, 24.0f + dy + bh * 0.5f + 2.0f, 2.0f, 2.0f);
                    }
                }
                break;
            }
            default:  // the vault: Chamber is the echoes round the arch (Room: the arch is a cathedral), Mix the dry and wet bars,
            {         // Output lifts them, Ceiling is the lid that clips them
                const float ch = nrm (p, pChamber), mix = nrm (p, pMix), out = nrm (p, pOutput), ce = nrm (p, pCeiling);
                const bool cath = juce::roundToInt (p.getParam (pRoom)) == 1;
                const float rx = cath ? 15.0f : 9.0f, topY = 44.0f - (cath ? 18.0f : 12.0f);
                auto arch = [&] (float cx, float topy, float r, juce::Colour col)
                {
                    juce::Path a;
                    a.startNewSubPath (cx - r, 44.0f);
                    a.lineTo (cx - r, topy);
                    a.addCentredArc (cx, topy, r, r, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, false);
                    a.lineTo (cx + r, 44.0f);
                    g.setColour (col);
                    g.strokePath (a, juce::PathStrokeType (1.0f));
                };
                arch (38.0f, topY, rx, gld);
                const int echoes = juce::roundToInt (ch * 4.0f);
                for (int i = 0; i < echoes; ++i)
                    arch (38.0f, topY - 2.5f * (float) (i + 1), rx + 3.5f * (float) (i + 1), gld.withAlpha ((0.2f + 0.6f * ch) * (1.0f - 0.18f * (float) i)));
                const float lid = 36.0f * (0.3f + 0.7f * ce), H = 36.0f * (0.2f + 0.8f * out);
                auto bar = [&] (float x, float h, juce::Colour col)
                {
                    const bool clipped = h > lid;
                    h = juce::jmin (h, lid);
                    g.setColour (col);
                    g.fillRect (x, 44.0f - h, 22.0f, h);
                    if (clipped) { g.setColour (skc::rust); g.fillRect (x, 44.0f - h, 22.0f, 2.0f); }
                };
                bar (88.0f, H * (1.0f - mix), juce::Colour (skc::dim).withAlpha (0.5f));
                bar (116.0f, H * mix, gld);
                const float dashes[] = { 3.0f, 3.0f };
                g.setColour (skc::rust.withAlpha (0.8f));
                g.drawDashedLine (juce::Line<float> (84.0f, 44.0f - lid, 144.0f, 44.0f - lid), dashes, 2, 1.0f);
                g.setColour (dimGld);
                g.drawLine (84.0f, 44.5f, 144.0f, 44.5f, 1.0f);
                break;
            }
        }
    }

    // The gear's pop-up: the rarely used options.
    class SettingsPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit SettingsPanel (sk::SkProcessorBase& p) : proc (p)
        {
            // 1.9: Shift and Formant stand on the YOUR VOICE card, Delta Solo is the icon on the plate
            headphones = std::make_unique<sk::ui::ToggleRow> (p, p.headphonesParam(), "Headphones (Binaural)");
            lfe = std::make_unique<sk::ui::Row> (p, p.lfeParam(), "LFE Send");
            lock = std::make_unique<sk::ui::ToggleRow> (p, p.lockParam(), "Lock Randomness (repeatable)");
            int y = 30;
            for (juce::Component* c : { (juce::Component*) headphones.get(), (juce::Component*) lfe.get(), (juce::Component*) lock.get() })
            {
                c->setBounds (14, y, 272, 22);
                addAndMakeVisible (*c);
                y += 26;
            }
            setSize (300, y + 8);
            update();
            sk::motion::decorateSliders (*this);
            startTimerHz (5);
        }
        ~SettingsPanel() override { stopTimer(); }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            g.setColour (skc::brass);
            g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.15f));
            g.drawText ("MORE", 14, 8, 272, 16, juce::Justification::centredLeft, false);
        }

    private:
        void timerCallback() override { update(); }
        void update()
        {
            const bool surround = proc.getOutputMode() >= 2;
            lfe->setDimmed (! surround, "5.1 / 7.1 only");
            headphones->setAlpha (surround ? 0.4f : 1.0f);
            headphones->setInterceptsMouseClicks (! surround, ! surround);
        }

        sk::SkProcessorBase& proc;
        std::unique_ptr<sk::ui::ToggleRow> headphones, lock;
        std::unique_ptr<sk::ui::Row> lfe;
    };
}

//==============================================================================
LiturgyEditor::LiturgyEditor (LiturgyProcessor& p)
    : Editor (p, { "Litur", "gy", "a cold machine voice, intoned on one note",
                   "LITURGY", "MACHINE CHOIR", { "CHANT" }, sk::ui::Emblem::eye, 3, "BOOK IV", 4, 6 }),
      map (p)
{
    setMap (map);

    // ---- the plate (860 x 212), 1.9: KEY on the left (what you set once per file), the gears and Awakening in the
    // middle, BLEND on the right (what you play with), Delta Solo and the gear in the corner.
    auto list = [this] (int param, int cols, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, cols);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    plate (std::make_unique<LiturgyCaption> ("KEY"), { 18, 6, 200, 18 });
    plate (std::make_unique<sk::ui::ChoiceGrid> (proc, pRoot, 6), { 14, 24, 208, 46 });   // the twelve notes as chips
    list (pScale, 2, { 14, 74, 208, 75 });
    plate (std::make_unique<sk::ui::Row> (proc, pOctave, "Octave"), { 14, 152, 208, 22 });
    plate (std::make_unique<sk::ui::Row> (proc, pVoice, "Voice"), { 14, 178, 208, 22 });

    plate (std::make_unique<LiturgyCaption> ("BLEND"), { 654, 6, 140, 18 });
    plate (std::make_unique<sk::ui::Row> (proc, pSource, "Generated"), { 650, 26, 176, 22 });
    plate (std::make_unique<sk::ui::Row> (proc, pLead, "Tuned Voice"), { 650, 52, 176, 22 });
    plate (std::make_unique<sk::ui::Row> (proc, pIntone, "Intone"), { 650, 78, 176, 22 });
    plate (std::make_unique<sk::ui::Row> (proc, pMix, "Mix"), { 650, 104, 176, 22 });

    // Awakening is the main control: its own wide slider under the gears (dragging the gears does the same)
    plate (std::make_unique<sk::ui::Row> (proc, pAwakening, "Awakening"), { 260, 184, 360, 22 });

    plate (std::make_unique<LiturgyDelta> (proc), { 802, 5, 22, 22 });
    {
        auto gb = std::make_unique<LiturgyGear>();
        gb->onClick = [this] { openSettings(); };
        gear = plate (std::move (gb), { 830, 5, 22, 22 });
    }

    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box)
                                                                               { drawArt (which, g, box, proc); });
    };

    // ---- the row of six cards (74 px header and picture, dial = diameter + 46, rows 33, last row ends by 262)
    // 1.9: card I holds what is done to your own voice (no picture: its old one drew Root, Octave and Intone, now on the plate)
    wideCard (0, "YOUR VOICE", "bent, not replaced");
    dial (0, pRobot, "Robot", 46);
    row (0, pShift);
    row (0, pFormant);

    // five rows, no dial: Carrier joins the chant card (it was a list on the plate)
    wideCard (0, "THE CHANT", "your voice, many", art (1));
    row (0, pVocoder);
    row (0, pCarrier);
    row (0, pChoir, "Rite Choir");
    row (0, pDetune);
    row (0, pUnison);

    wideCard (0, "THE CANT", "speech, no words", art (2));
    dial (0, pCant, "Cant", 46);
    row (0, pCadence);
    row (0, pGate);
    button (0, "REROLL", [this] { proc.reroll(); })->setTooltip ("Draw new made-up syllables for the Cant.");

    wideCard (0, "THE METAL", "weight and ring", art (3));
    dial (0, pMetal, "Metal", 46);
    row (0, pDepth);
    row (0, pCrush);
    row (0, pMight);

    wideCard (0, "THE GLITCH", "the data tears", art (4));
    dial (0, pGlitch, "Glitch", 46);
    row (0, pGlitchRate, "Rate");
    row (0, pGlitchChance, "Chance");
    row (0, pGlitchSync, "Sync");

    wideCard (0, "THE VAULT", "room, and out", art (5));
    dial (0, pChamber, "Chamber", 46);
    row (0, pRoom);
    row (0, pOutput);
    row (0, pCeiling);

    finish();
}

void LiturgyEditor::openSettings()
{
    if (gear != nullptr)
        juce::CallOutBox::launchAsynchronously (std::make_unique<SettingsPanel> (proc), getLocalArea (gear, gear->getLocalBounds()), this);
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
