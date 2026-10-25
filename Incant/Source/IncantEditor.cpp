#include "IncantEditor.h"

using namespace inc;

namespace
{
    void incantPalette()
    {
        // Classic: midnight violet, starlight and arcane gold
        skc::classic() = { juce::Colour (0xff110f17), juce::Colour (0xff19161f), juce::Colour (0xff17141f), juce::Colour (0xff332d40),
                           juce::Colour (0xff463e57), juce::Colour (0xffe6e0f0), juce::Colour (0xff9a90ab), juce::Colour (0xffc9a2ff),
                           juce::Colour (0xffe0c27a), juce::Colour (0xffd0607a), juce::Colour (0xff2c2638), juce::Colour (0xfffbf3ff),
                           juce::Colour (0xffffb35c), juce::Colour (0xff19161f), juce::Colour (0xff3d2f58) };
        // Grimoire: this plugin's own colour (ember belongs to Warband)
        skc::grimoireAccent() = { juce::Colour (0xff9c6ce4), juce::Colour (0xffc09bff), juce::Colour (0xffd8b65a), juce::Colour (0xff1e1430) };
    }

    juce::String noteName (float f0)
    {
        if (f0 <= 0.0f) return "-";
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int m = juce::roundToInt (69.0f + 12.0f * std::log2 (f0 / 440.0f));
        return juce::String (names[((m % 12) + 12) % 12]) + juce::String (m / 12 - 1);
    }
}

juce::AudioProcessorEditor* IncantTraits::createEditor (sk::SkProcessorBase& p)
{
    incantPalette();
    return new IncantEditor (static_cast<IncantProcessor&> (p));
}

//==============================================================================
IncantCircle::IncantCircle (IncantProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

void IncantCircle::tick()
{
    haveView = typed.copyView (view) || haveView;
    chargeShown += (view.charge - chargeShown) * 0.25f;
    spin += 0.002f + 0.02f * chargeShown * view.power;

    // shimmer motes rising from the circle
    const auto c = juce::Point<float> (getWidth() * 0.5f, getHeight() * 0.5f);
    const float R = juce::jmin (getWidth(), getHeight()) * 0.36f;
    const int want = (int) (90.0f * juce::jlimit (0.0f, 1.0f, view.shimmer * 1.5f + 0.1f * param (pShimmer) / 100.0f));
    for (int i = 0; i < (int) motes.size(); ++i)
    {
        auto& m = motes[(size_t) i];
        if (m.life <= 0.0f)
        {
            if (i >= want) continue;
            const float a = rng.nextFloat() * juce::MathConstants<float>::twoPi;
            m.x = c.x + std::sin (a) * R * (0.7f + 0.35f * rng.nextFloat());
            m.y = c.y - std::cos (a) * R * (0.7f + 0.35f * rng.nextFloat());
            m.vy = -0.3f - rng.nextFloat() * 0.9f;
            m.life = 1.0f;
        }
        m.y += m.vy;
        m.x += std::sin ((float) time * 2.0f + (float) i) * 0.2f;
        m.life -= 0.012f;
    }
}

void IncantCircle::rune (juce::Graphics& g, int kind, juce::Point<float> p, float s, float level, const juce::String& name)
{
    glow (g, p, s * (1.6f + 2.4f * level), skc::brass, 0.15f + 0.55f * level);
    g.setColour (skc::panel);
    g.fillEllipse (p.x - s, p.y - s, s * 2.0f, s * 2.0f);
    g.setColour (skc::brass.withAlpha (0.4f + 0.6f * level));
    g.drawEllipse (p.x - s, p.y - s, s * 2.0f, s * 2.0f, 1.2f);

    // each layer gets its own simple rune
    juce::Path r;
    const float k = s * 0.55f;
    switch (kind)
    {
        case 0: r.startNewSubPath (p.x, p.y - k); r.lineTo (p.x, p.y + k); r.startNewSubPath (p.x - k, p.y + k * 0.2f); r.lineTo (p.x, p.y + k); r.lineTo (p.x + k, p.y + k * 0.2f);
                r.startNewSubPath (p.x - k, p.y - k * 0.3f); r.lineTo (p.x, p.y + k * 0.5f); r.lineTo (p.x + k, p.y - k * 0.3f); break;   // abyss: double down
        case 1: r.startNewSubPath (p.x, p.y - k); r.lineTo (p.x, p.y + k); r.startNewSubPath (p.x - k, p.y + k * 0.2f); r.lineTo (p.x, p.y + k); r.lineTo (p.x + k, p.y + k * 0.2f); break;  // deep
        case 2: r.startNewSubPath (p.x - k, p.y + k); r.lineTo (p.x, p.y - k); r.lineTo (p.x + k, p.y + k); r.startNewSubPath (p.x - k * 0.5f, p.y + k * 0.1f); r.lineTo (p.x + k * 0.5f, p.y + k * 0.1f); break; // fifth
        case 3: r.startNewSubPath (p.x, p.y + k); r.lineTo (p.x, p.y - k); r.startNewSubPath (p.x - k, p.y - k * 0.2f); r.lineTo (p.x, p.y - k); r.lineTo (p.x + k, p.y - k * 0.2f); break;  // high
        case 4: r.addCentredArc (p.x, p.y, k, k, 0.0f, -2.2f, 2.2f, true); r.startNewSubPath (p.x - k * 0.35f, p.y - k * 0.1f); r.lineTo (p.x - k * 0.35f, p.y + k * 0.15f);
                r.startNewSubPath (p.x + k * 0.35f, p.y - k * 0.1f); r.lineTo (p.x + k * 0.35f, p.y + k * 0.15f); break;   // ghost
        default: for (int i = 0; i < 3; ++i) { const float rr = k * (0.35f + 0.33f * (float) i); r.addCentredArc (p.x, p.y, rr, rr, 0.0f, -1.0f, 1.0f, true); } break; // resonance
    }
    g.setColour (skc::text.withAlpha (0.55f + 0.45f * level));
    g.strokePath (r, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (skc::dim);
    g.setFont (skc::sans (9.0f, true));
    g.drawText (name, juce::Rectangle<float> (p.x - 40.0f, p.y + s + 3.0f, 80.0f, 11.0f), juce::Justification::centred, false);
}

void IncantCircle::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.04f);
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.36f;
    const float pc = chargeShown * view.power;

    // power aura
    glow (g, c, R * (1.1f + 0.5f * pc), skc::brass, 0.06f + 0.3f * pc);

    // outer ring: ticks, and the charge filling clockwise
    g.setColour (skc::text.withAlpha (0.18f));
    for (int i = 0; i < 72; ++i)
    {
        const float a = (float) i / 72.0f * juce::MathConstants<float>::twoPi + spin;
        const float r0 = R + 8.0f, r1 = R + ((i % 3) ? 12.0f : 17.0f);
        g.drawLine (c.x + r0 * std::sin (a), c.y - r0 * std::cos (a), c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), 1.0f);
    }
    {
        juce::Path track, fill;
        track.addCentredArc (c.x, c.y, R + 3.0f, R + 3.0f, 0.0f, 0.0f, juce::MathConstants<float>::twoPi, true);
        g.setColour (skc::line);
        g.strokePath (track, juce::PathStrokeType (3.0f));
        if (chargeShown > 0.002f)
        {
            fill.addCentredArc (c.x, c.y, R + 3.0f, R + 3.0f, 0.0f, 0.0f, juce::MathConstants<float>::twoPi * chargeShown, true);
            g.setColour (skc::brass.withAlpha (0.4f + 0.6f * view.power));
            g.strokePath (fill, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    g.setColour (skc::text.withAlpha (0.2f));
    g.drawEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f, 1.0f);

    // the star inside, turning with the power
    {
        juce::Path star;
        for (int i = 0; i <= 7; ++i)
        {
            const float a = (float) ((i * 3) % 7) / 7.0f * juce::MathConstants<float>::twoPi - spin * 0.7f;
            const float x = c.x + std::sin (a) * R * 0.92f, y = c.y - std::cos (a) * R * 0.92f;
            if (i == 0) star.startNewSubPath (x, y); else star.lineTo (x, y);
        }
        g.setColour (skc::brass.withAlpha (0.12f + 0.4f * pc + 0.25f * inNow));
        g.strokePath (star, juce::PathStrokeType (1.0f));
    }

    // pitch trail: your voice, traced around the inner circle
    if (haveView)
    {
        juce::Path trail;
        bool penDown = false;
        const float r0 = R * 0.36f, r1 = R * 0.78f;
        for (int k = 0; k < Dsp::HIST; ++k)
        {
            const int idx = (view.histPos + k) % Dsp::HIST;
            const float m = view.pitchHist[(size_t) idx];
            const float a = (float) k / Dsp::HIST * juce::MathConstants<float>::twoPi * 0.92f - juce::MathConstants<float>::pi * 0.96f;
            if (m <= 0.0f) { penDown = false; continue; }
            const float u = juce::jlimit (0.0f, 1.0f, (m - 36.0f) / 48.0f);
            const float rr = r0 + (r1 - r0) * u;
            const float x = c.x + std::sin (a) * rr, y = c.y - std::cos (a) * rr;
            if (! penDown) { trail.startNewSubPath (x, y); penDown = true; } else trail.lineTo (x, y);
        }
        g.setColour (skc::spark.withAlpha (0.7f));
        g.strokePath (trail, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // runes for each layer around the circle
    {
        const float lv[6] = { view.layer[0], view.layer[1], view.layer[2], view.layer[3], view.ghost, view.resonance };
        const char* names[6] = { "ABYSS", "DEEP", "FIFTH", "HIGH", "GHOST", "RESONANCE" };
        const int params[6] = { pAbyss, pDeep, pFifth, pHigh, pGhost, pResonance };
        for (int i = 0; i < 6; ++i)
        {
            const float a = (float) i / 6.0f * juce::MathConstants<float>::twoPi + juce::MathConstants<float>::pi / 6.0f;
            const auto p = c + juce::Point<float> (std::sin (a) * (R + 42.0f), -std::cos (a) * (R + 42.0f));
            const float on = param (params[i]) > 0.5f ? 1.0f : 0.35f;
            g.setOpacity (on);
            rune (g, i, p, 13.0f, juce::jlimit (0.0f, 1.0f, lv[i]), names[i]);
            g.setOpacity (1.0f);
        }
    }

    // sparks
    if (haveView)
        for (int k = 0; k < Dsp::NS; ++k)
        {
            const float age = view.sparkAge[(size_t) k];
            if (age > 0.35f) continue;
            const float a = view.sparkAngle[(size_t) k];
            juce::Path bolt;
            juce::Random br ((juce::int64) (a * 1000.0f));
            float rr = R + 6.0f;
            bolt.startNewSubPath (c.x + std::sin (a) * rr, c.y - std::cos (a) * rr);
            for (int s = 0; s < 5; ++s)
            {
                rr += 9.0f;
                const float j = (br.nextFloat() - 0.5f) * 0.25f;
                bolt.lineTo (c.x + std::sin (a + j) * rr, c.y - std::cos (a + j) * rr);
            }
            g.setColour (skc::spark.withAlpha (1.0f - age / 0.35f));
            g.strokePath (bolt, juce::PathStrokeType (1.3f));
        }

    // shimmer motes
    for (auto& m : motes)
        if (m.life > 0.0f)
        {
            g.setColour (skc::spark.withAlpha (m.life * 0.6f));
            g.fillEllipse (m.x - 1.0f, m.y - 1.0f, 2.0f, 2.0f);
        }

    // the note at the centre, with its ghost just behind
    {
        const juce::String note = haveView && view.voiced > 0.5f ? noteName (view.f0) : juce::String ("-");
        const auto nf = grimoire::on() ? grimoire::display (40.0f) : skc::title (32.0f);
        if (view.ghost > 0.02f)
        {
            g.setColour (skc::steel.withAlpha (0.15f + 0.4f * view.ghost));
            g.setFont (nf);
            g.drawText (note, juce::Rectangle<float> (c.x - 70.0f + 5.0f, c.y - 30.0f - 3.0f, 140.0f, 44.0f), juce::Justification::centred, false);
        }
        g.setColour (skc::text.withAlpha (0.6f + 0.4f * inNow));
        g.setFont (nf);
        g.drawText (note, juce::Rectangle<float> (c.x - 70.0f, c.y - 30.0f, 140.0f, 44.0f), juce::Justification::centred, false);
        g.setColour (skc::dim);
        g.setFont (skc::sans (10.0f));
        g.drawText (haveView && view.voiced > 0.5f ? juce::String (view.f0, 1) + " Hz" : "speak or chant",
                    juce::Rectangle<float> (c.x - 70.0f, c.y + 14.0f, 140.0f, 14.0f), juce::Justification::centred, false);
        g.setColour (skc::brass);
        g.setFont (skc::sans (9.5f, true));
        g.drawText ("POWER " + juce::String (juce::roundToInt (chargeShown * 100.0f)) + " %",
                    juce::Rectangle<float> (c.x - 70.0f, c.y + 30.0f, 140.0f, 12.0f), juce::Justification::centred, false);
    }

    legend (g, { 12.0f, 12.0f }, { { skc::spark, 2.0f, false, "Your pitch" }, { skc::brass, 3.0f, false, "Charge" } });
    infoBox (g, { b.getRight() - 214.0f, 12.0f, 202.0f, 24.0f }, "Drag: up/down power, sideways width");
    endClip (g);
}

void IncantCircle::mouseDown (const juce::MouseEvent& e) { dragStart = e.position; dragBegin (pPower, pWidth); }

void IncantCircle::mouseDrag (const juce::MouseEvent& e)
{
    dragSet (pPower, dragV0 + (dragStart.y - e.position.y) * 0.4f);
    dragSet (pWidth, dragH0 + (e.position.x - dragStart.x) * 0.3f);
}

void IncantCircle::mouseUp (const juce::MouseEvent&) { dragEnd(); }
void IncantCircle::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pPower, pWidth }); }

//==============================================================================
IncantEditor::IncantEditor (IncantProcessor& p)
    : Editor (p, { "In", "cant", "one voice, summoned into a sorcerer",
                   "INCANT", "SPELL AND VOICE DESIGNER", { "POWER", "LAYERS", "TAIL", "OUTPUT" }, sk::ui::Emblem::rune }),
      typed (p), circle (p)
{
    setMap (circle);

    knob (pPower);
    knob (pDeep, "Octaves");
    knob (pGhost);
    knob (pShimmer);

    heading (0, "POWER");
    row (0, pPower);
    row (0, pChargeTime);
    row (0, pRelease);
    row (0, pSparks);
    heading (0, "CHARACTER");
    row (0, pCharacter, "Demon / Angel");
    row (0, pResonance);
    row (0, pResRing);

    heading (1, "OCTAVES");
    row (1, pAbyss);
    row (1, pDeep);
    row (1, pFifth);
    row (1, pHigh);
    heading (1, "GHOST");
    row (1, pGhost);
    row (1, pGhostOffset);

    heading (2, "SHIMMER");
    row (2, pShimmer);
    choices (2, pInterval, 2);
    row (2, pTail);

    heading (3, "OUTPUT");
    row (3, pWidth);
    row (3, pDry);
    row (3, pWet);
    row (3, pCeiling);

    outputSection (3);

    finish();
}

void IncantEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("DRY");     values.add (fmt (pDry));
    labels.add ("WET");     values.add (fmt (pWet));
    labels.add ("CEILING"); values.add (fmt (pCeiling));
    inc::Dsp::View v;
    rightLabel = "VOICE";
    rightValue = typed.copyView (v) && v.voiced > 0.5f ? noteName (v.f0) + "  " + juce::String (juce::roundToInt (v.f0)) + " Hz" : juce::String ("listening");
}
