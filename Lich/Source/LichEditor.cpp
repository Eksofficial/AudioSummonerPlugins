#include "LichEditor.h"

using namespace lch;

namespace
{
    void lichPalette()
    {
        // Classic: crypt stone, grave-green soul fire, old bone
        skc::classic() = { juce::Colour (0xff0e0f0c), juce::Colour (0xff171a15), juce::Colour (0xff121510), juce::Colour (0xff2c3327),
                           juce::Colour (0xff3d4636), juce::Colour (0xffe6e8d8), juce::Colour (0xff8f9682), juce::Colour (0xff8fe36b),
                           juce::Colour (0xffd8c69a), juce::Colour (0xffe06a5a), juce::Colour (0xff1f2a1a), juce::Colour (0xfff4fff0),
                           juce::Colour (0xffb6ff8f), juce::Colour (0xff171a15), juce::Colour (0xff2a4420) };
        // Grimoire: this plugin's own colour
        skc::grimoireAccent() = { juce::Colour (0xff7fd65a), juce::Colour (0xffb5f08f), juce::Colour (0xffd8c69a), juce::Colour (0xff142410) };
    }
}

juce::AudioProcessorEditor* LichTraits::createEditor (sk::SkProcessorBase& p)
{
    lichPalette();
    return sk::ui::makeEditor<LichEditor> (static_cast<LichProcessor&> (p));
}

//==============================================================================
LichMap::LichMap (LichProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

void LichMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    jaw += (view.jaw - jaw) * 0.5f;
    eyes += ((0.25f + 0.75f * juce::jmin (1.0f, view.level * 1.5f)) * (0.4f + 0.6f * view.rasp) - eyes) * 0.3f;
}

void LichMap::drawSkull (juce::Graphics& g, juce::Point<float> c, float s, int creature)
{
    auto P = [&] (float x, float y) { return juce::Point<float> (c.x + x * s, c.y + y * s); };
    const auto ink = skc::text.withAlpha (0.85f);
    const juce::PathStrokeType line (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    const auto soul = skc::brass;
    const float rot = view.rotNow;

    // ---- behind the skull: hood (Wraith) or hair (Banshee) ----
    if (creature == 1)
    {
        juce::Path hood;
        hood.startNewSubPath (P (-1.25f, 1.25f));
        hood.cubicTo (P (-1.35f, -0.4f), P (-0.9f, -1.45f), P (0.0f, -1.5f));
        hood.cubicTo (P (0.9f, -1.45f), P (1.35f, -0.4f), P (1.25f, 1.25f));
        g.setColour (ink.withAlpha (0.5f));
        g.strokePath (hood, line);
        for (int i = 0; i < 5; ++i)   // tattered hem
        {
            const float x = -1.2f + 0.6f * (float) i;
            g.drawLine (juce::Line<float> (P (x, 1.25f), P (x + 0.3f, 1.4f + 0.06f * std::sin ((float) time * 2.0f + (float) i))), 1.2f);
        }
    }
    if (creature == 3)
    {
        g.setColour (ink.withAlpha (0.4f));
        for (int i = 0; i < 9; ++i)
        {
            const float side = i < 4 ? -1.0f : 1.0f, k = (float) (i % 5);
            juce::Path h;
            h.startNewSubPath (P (side * (0.35f + 0.12f * k), -0.75f));
            const float sway = 0.12f * std::sin ((float) time * 1.3f + (float) i);
            h.cubicTo (P (side * (0.95f + 0.1f * k), -0.4f), P (side * (0.8f + 0.15f * k) + sway, 0.6f), P (side * (1.0f + 0.12f * k) + sway * 2.0f, 1.5f));
            g.strokePath (h, juce::PathStrokeType (1.0f));
        }
    }

    // ---- the cranium ----
    juce::Path skull;
    skull.startNewSubPath (P (-0.42f, 0.62f));
    skull.cubicTo (P (-0.55f, 0.45f), P (-0.62f, 0.32f), P (-0.66f, 0.18f));
    skull.cubicTo (P (-1.02f, 0.05f), P (-1.02f, -1.0f), P (0.0f, -1.02f));
    skull.cubicTo (P (1.02f, -1.0f), P (1.02f, 0.05f), P (0.66f, 0.18f));
    skull.cubicTo (P (0.62f, 0.32f), P (0.55f, 0.45f), P (0.42f, 0.62f));
    skull.closeSubPath();
    g.setColour (skc::bg.withAlpha (0.9f));
    g.fillPath (skull);
    g.setColour (ink);
    g.strokePath (skull, line);

    // brow and cheekbones
    juce::Path brow;
    brow.startNewSubPath (P (-0.62f, -0.12f)); brow.quadraticTo (P (-0.32f, -0.3f), P (-0.06f, -0.12f));
    brow.startNewSubPath (P (0.62f, -0.12f));  brow.quadraticTo (P (0.32f, -0.3f), P (0.06f, -0.12f));
    brow.startNewSubPath (P (-0.68f, 0.2f));   brow.quadraticTo (P (-0.5f, 0.3f), P (-0.3f, 0.26f));
    brow.startNewSubPath (P (0.68f, 0.2f));    brow.quadraticTo (P (0.5f, 0.3f), P (0.3f, 0.26f));
    g.setColour (ink.withAlpha (0.6f));
    g.strokePath (brow, juce::PathStrokeType (1.2f));

    // eye sockets, with the soul fire in them
    for (float side : { -1.0f, 1.0f })
    {
        const auto e = P (side * 0.33f, 0.04f);
        juce::Path sock;
        sock.addEllipse (e.x - 0.2f * s, e.y - 0.16f * s, 0.4f * s, 0.32f * s);
        g.setColour (juce::Colours::black.withAlpha (0.85f));
        g.fillPath (sock);
        g.setColour (ink);
        g.strokePath (sock, juce::PathStrokeType (1.4f));
        glow (g, e, 0.32f * s * (0.6f + eyes), soul, 0.15f + 0.6f * eyes);
        g.setColour (soul.brighter (0.4f).withAlpha (0.4f + 0.6f * eyes));
        const float pr = 0.035f * s * (1.0f + eyes);
        g.fillEllipse (e.x - pr, e.y - pr, pr * 2.0f, pr * 2.0f);
    }

    // nose
    juce::Path nose;
    nose.startNewSubPath (P (0.0f, 0.2f)); nose.lineTo (P (-0.09f, 0.38f)); nose.lineTo (P (0.0f, 0.34f)); nose.lineTo (P (0.09f, 0.38f)); nose.closeSubPath();
    g.setColour (juce::Colours::black.withAlpha (0.8f)); g.fillPath (nose);
    g.setColour (ink); g.strokePath (nose, juce::PathStrokeType (1.2f));

    // upper teeth
    g.setColour (ink);
    for (int i = 0; i < 6; ++i)
    {
        const float x = -0.3f + 0.12f * (float) i;
        g.drawRect (juce::Rectangle<float> (P (x, 0.5f), P (x + 0.1f, 0.62f)), 1.0f);
    }

    // ---- the jaw (it speaks with you) ----
    const float open = 0.32f * jaw;
    juce::Path j;
    j.startNewSubPath (P (-0.5f, 0.42f + open * 0.4f));
    j.quadraticTo (P (-0.52f, 0.9f + open), P (0.0f, 0.95f + open));
    j.quadraticTo (P (0.52f, 0.9f + open), P (0.5f, 0.42f + open * 0.4f));
    g.strokePath (j, line);
    for (int i = 0; i < 6; ++i)
    {
        const float x = -0.3f + 0.12f * (float) i;
        g.drawRect (juce::Rectangle<float> (P (x, 0.66f + open), P (x + 0.1f, 0.76f + open)), 1.0f);
    }
    if (jaw > 0.05f) glow (g, P (0.0f, 0.68f + open * 0.5f), 0.4f * s * jaw, soul, 0.25f * jaw);

    // ---- what's on top: crown, horns, stitches, bandage ----
    g.setColour (ink);
    if (creature == 2)   // the crown of the lich
    {
        juce::Path crown;
        crown.startNewSubPath (P (-0.62f, -0.62f));
        const float pts[] = { -0.62f, -0.4f, -0.2f, 0.0f, 0.2f, 0.4f, 0.62f };
        for (int i = 0; i < 7; ++i)
            crown.lineTo (P (pts[i], (i % 2 == 0 ? -0.62f : -1.12f) - (i == 3 ? 0.18f : 0.0f) - (i % 2 == 0 ? 0.0f : 0.0f)));
        crown.lineTo (P (0.62f, -0.5f)); crown.lineTo (P (-0.62f, -0.5f)); crown.closeSubPath();
        g.setColour (skc::bg); g.fillPath (crown);
        g.setColour (skc::brass.withAlpha (0.9f)); g.strokePath (crown, line);
        glow (g, P (0.0f, -0.56f), 0.1f * s, soul, 0.5f);
        g.fillEllipse (juce::Rectangle<float> (P (-0.04f, -0.6f), P (0.04f, -0.52f)));
    }
    else if (creature == 5)   // horns
    {
        for (float side : { -1.0f, 1.0f })
        {
            juce::Path h;
            h.startNewSubPath (P (side * 0.45f, -0.72f));
            h.cubicTo (P (side * 0.9f, -0.95f), P (side * 1.15f, -1.2f), P (side * 0.95f, -1.62f));
            h.cubicTo (P (side * 0.98f, -1.25f), P (side * 0.75f, -1.0f), P (side * 0.62f, -0.88f));
            g.setColour (skc::bg); g.fillPath (h);
            g.setColour (ink); g.strokePath (h, line);
        }
    }
    else if (creature == 0)   // ghoul: stitches, and it drools
    {
        g.drawLine (juce::Line<float> (P (-0.1f, -0.98f), P (0.05f, -0.4f)), 1.2f);
        for (int i = 0; i < 5; ++i)
        {
            const auto a = P (-0.1f + 0.03f * (float) i, -0.9f + 0.12f * (float) i);
            g.drawLine (a.x - 0.05f * s, a.y, a.x + 0.05f * s, a.y, 1.0f);
        }
        const float drip = std::fmod ((float) time * 0.35f, 1.0f);
        g.setColour (soul.withAlpha (0.6f * (1.0f - drip)));
        g.fillEllipse (juce::Rectangle<float> (P (0.18f, 0.96f + open + drip * 0.5f), P (0.24f, 1.04f + open + drip * 0.5f)));
    }
    else if (creature == 4)   // revenant: an iron band nailed round the skull
    {
        juce::Path band;
        band.startNewSubPath (P (-0.88f, -0.42f)); band.quadraticTo (P (0.0f, -0.62f), P (0.88f, -0.42f));
        band.lineTo (P (0.85f, -0.3f)); band.quadraticTo (P (0.0f, -0.5f), P (-0.85f, -0.3f)); band.closeSubPath();
        g.setColour (skc::rust.withAlpha (0.35f)); g.fillPath (band);
        g.setColour (ink); g.strokePath (band, juce::PathStrokeType (1.2f));
        for (float x : { -0.6f, -0.2f, 0.2f, 0.6f }) g.fillEllipse (juce::Rectangle<float> (P (x - 0.03f, -0.47f), P (x + 0.03f, -0.41f)));
    }

    // ---- rot: cracks across the bone ----
    if (rot > 0.02f)
    {
        juce::Random r (99);
        const int n = (int) (1 + rot * 9.0f);
        g.setColour (skc::rust.withAlpha (0.5f + 0.4f * rot));
        for (int i = 0; i < n; ++i)
        {
            juce::Path cr;
            float x = r.nextFloat() * 1.2f - 0.6f, y = r.nextFloat() * 0.9f - 0.95f;
            cr.startNewSubPath (P (x, y));
            for (int k = 0; k < 4; ++k)
            {
                x += (r.nextFloat() - 0.5f) * 0.22f; y += 0.06f + r.nextFloat() * 0.12f;
                cr.lineTo (P (x, y));
            }
            g.strokePath (cr, juce::PathStrokeType (1.0f));
        }
    }
}

void LichMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto b = getLocalBounds().toFloat();
    const int creature = juce::jlimit (0, 5, (int) std::lround (param (pCreature)));
    const auto c = juce::Point<float> (b.getCentreX(), b.getCentreY() - 8.0f);
    const float s = 92.0f * std::pow (2.0f, -param (pThroat) / 48.0f);
    const auto soul = skc::brass;

    // the crypt arch behind
    {
        juce::Path arch;
        arch.startNewSubPath (c.x - 210.0f, b.getBottom());
        arch.lineTo (c.x - 210.0f, c.y - 40.0f);
        arch.quadraticTo (c.x - 210.0f, c.y - 175.0f, c.x, c.y - 178.0f);
        arch.quadraticTo (c.x + 210.0f, c.y - 175.0f, c.x + 210.0f, c.y - 40.0f);
        arch.lineTo (c.x + 210.0f, b.getBottom());
        g.setColour (skc::line.withAlpha (0.5f));
        g.strokePath (arch, juce::PathStrokeType (1.2f));
        for (int i = 0; i < 9; ++i)   // stone joints
        {
            const float y = c.y - 20.0f + (float) i * 26.0f;
            g.drawLine (c.x - 222.0f, y, c.x - 198.0f, y, 1.0f);
            g.drawLine (c.x + 198.0f, y, c.x + 222.0f, y, 1.0f);
        }
        // candles
        for (float side : { -1.0f, 1.0f })
        {
            const float x = c.x + side * 170.0f, y = b.getBottom() - 40.0f;
            g.setColour (skc::text.withAlpha (0.6f));
            g.drawRect (juce::Rectangle<float> (x - 5.0f, y - 30.0f, 10.0f, 30.0f), 1.0f);
            const float fl = 0.8f + 0.2f * std::sin ((float) time * 9.0f + side * 3.0f);
            glow (g, { x, y - 40.0f }, 22.0f * fl, soul, 0.35f);
            juce::Path f;
            f.startNewSubPath (x, y - 50.0f * fl);
            f.quadraticTo (x + 5.0f, y - 38.0f, x, y - 32.0f);
            f.quadraticTo (x - 5.0f, y - 38.0f, x, y - 50.0f * fl);
            g.setColour (soul.withAlpha (0.8f));
            g.fillPath (f);
        }
    }

    // the dead, drifting round it
    for (int i = 0; i < Dsp::NDEAD; ++i)
    {
        const float present = juce::jlimit (0.0f, 1.0f, view.dead * 1.2f) * (0.35f + 0.65f * view.deadLevel[(size_t) i]);
        if (present < 0.02f) continue;
        const float a = -2.6f + 1.73f * (float) i + 0.15f * std::sin ((float) time * 0.4f + (float) i);
        const juce::Point<float> p (c.x + std::cos (a) * 175.0f, c.y + std::sin (a) * 95.0f + 6.0f * std::sin ((float) time * 1.1f + (float) i * 2.0f));
        juce::Path w;
        w.startNewSubPath (p.x - 12.0f, p.y + 22.0f);
        w.lineTo (p.x - 12.0f, p.y);
        w.cubicTo (p.x - 12.0f, p.y - 18.0f, p.x + 12.0f, p.y - 18.0f, p.x + 12.0f, p.y);
        w.lineTo (p.x + 12.0f, p.y + 22.0f);
        for (int k = 0; k < 4; ++k)
            w.quadraticTo (p.x + 12.0f - 3.0f - 6.0f * (float) k, p.y + 16.0f + 4.0f * std::sin ((float) time * 3.0f + (float) k), p.x + 6.0f - 6.0f * (float) k, p.y + 22.0f);
        glow (g, p, 30.0f, soul, 0.15f * present);
        g.setColour (skc::text.withAlpha (0.55f * present));
        g.strokePath (w, juce::PathStrokeType (1.2f));
        g.fillEllipse (p.x - 5.0f, p.y - 4.0f, 3.0f, 4.0f);
        g.fillEllipse (p.x + 2.0f, p.y - 4.0f, 3.0f, 4.0f);
    }

    // the whisper: breath curling from the mouth
    if (view.whisper > 0.01f)
    {
        g.setColour (skc::text.withAlpha (0.35f * view.whisper * (0.3f + 0.7f * jaw)));
        for (float side : { -1.0f, 1.0f })
            for (int k = 0; k < 3; ++k)
            {
                juce::Path br;
                const float t = std::fmod ((float) time * 0.5f + (float) k * 0.33f, 1.0f);
                const auto m = juce::Point<float> (c.x + side * 0.4f * s, c.y + 0.75f * s);
                br.startNewSubPath (m);
                br.cubicTo (m.x + side * 30.0f * t, m.y - 10.0f, m.x + side * 60.0f * t, m.y + 14.0f, m.x + side * 100.0f * t, m.y - 6.0f * t);
                g.strokePath (br, juce::PathStrokeType (1.0f));
            }
    }

    drawSkull (g, c, s, creature);

    // the drag cursor: pitch up/down, rot sideways
    {
        const float x = b.getX() + 24.0f + (b.getWidth() - 48.0f) * param (pRot) / 100.0f;
        const float y = b.getBottom() - 30.0f - (b.getHeight() - 70.0f) * (param (pPitch) + 24.0f) / 36.0f;
        g.setColour (skc::brass.withAlpha (0.7f));
        g.drawEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f, 1.2f);
    }
    g.setColour (skc::dim);
    g.setFont (skc::sans (9.0f, true));
    g.drawText (juce::String (kCreatures[creature]).toUpperCase(), juce::Rectangle<float> (b.getRight() - 160.0f, b.getBottom() - 22.0f, 148.0f, 12.0f),
                juce::Justification::centredRight, false);
    if (view.rotNow > 0.01f)
        g.drawText ("ROT " + juce::String ((int) std::lround (view.rotNow * 100.0f)) + " %", juce::Rectangle<float> (12.0f, b.getBottom() - 22.0f, 150.0f, 12.0f),
                    juce::Justification::centredLeft, false);
    infoBox (g, { 12.0f, 10.0f, 250.0f, 22.0f }, "Drag up/down: pitch  -  sideways: rot", false);
    endClip (g);
}

void LichMap::mouseDown (const juce::MouseEvent& e)
{
    dragStart = e.position;
    dragBegin (pPitch, pRot);
}

void LichMap::mouseDrag (const juce::MouseEvent& e)
{
    dragSet (pPitch, dragV0 - (e.position.y - dragStart.y) / 8.0f);
    dragSet (pRot, dragH0 + (e.position.x - dragStart.x) / 3.0f);
}

void LichMap::mouseUp (const juce::MouseEvent&) { dragEnd(); }
void LichMap::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pPitch, pRot }); }

//==============================================================================
LichEditor::LichEditor (LichProcessor& p)
    : Editor (p, { "Li", "ch", "your voice, undead",
                   "LICH", "UNDEAD VOICE", { "CREATURE", "BREATH", "ROT", "OUTPUT" }, sk::ui::Emblem::skull, 1 }),
      typed (p), map (p)
{
    setMap (map);

    knob (pPitch);
    knob (pThroat);
    knob (pRasp);
    knob (pDead, "Dead");
    knob (pRot);

    heading (0, "CREATURE");
    choices (0, pCreature, 3);
    heading (0, "THROAT");
    row (0, pRibcage);
    note (0, "Pitch moves the voice and its throat together. Throat moves only the throat: down for bigger, up for smaller.", 3);

    heading (1, "BREATH");
    row (1, pWhisper);
    heading (1, "THE DEAD");
    row (1, pWidth, "Spread");

    heading (2, "ROT");
    choices (2, pDecay, 3);
    button (2, "RESTORE", [this] { typed.sendCommand (cmdRestore); });
    note (2, "With Rot Over Time on, the voice slowly decays while you play, up to the Rot you set.", 2);

    heading (3, "OUTPUT");
    row (3, pMix);
    row (3, pOutput);
    row (3, pCeiling);
    outputSection (3);
    button (3, "RESEED", [this] { typed.reroll(); });

    finish();
}

void LichEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("CREATURE"); values.add (fmt (pCreature));
    labels.add ("PITCH");    values.add (fmt (pPitch));
    Dsp::View v;
    const bool have = typed.copyView (v);
    rightLabel = "ROT";
    rightValue = have ? juce::String ((int) std::lround (v.rotNow * 100.0f)) + " %" : fmt (pRot);
}
