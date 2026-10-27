#include "ReliquaryEditor.h"

using namespace rlq;

namespace
{
    void relicPalette()
    {
        // Classic: dark wood, reliquary gold, candle light
        skc::classic() = { juce::Colour (0xff120f0b), juce::Colour (0xff1c1712), juce::Colour (0xff17120d), juce::Colour (0xff3a3024),
                           juce::Colour (0xff4d4030), juce::Colour (0xfff1e8d6), juce::Colour (0xffa0937c), juce::Colour (0xffe0b25a),
                           juce::Colour (0xffffd98a), juce::Colour (0xffd96a4a), juce::Colour (0xff2e2418), juce::Colour (0xfffff8e8),
                           juce::Colour (0xffffe0a0), juce::Colour (0xff1c1712), juce::Colour (0xff4a3a20) };
        // Grimoire: this plugin's own colour
        skc::grimoireAccent() = { juce::Colour (0xffd9a441), juce::Colour (0xfff0cd80), juce::Colour (0xffc9b28a), juce::Colour (0xff2a200f) };
    }

    juce::String noteName (float hz)
    {
        if (hz <= 1.0f) return {};
        const int m = (int) std::lround (69.0 + 12.0 * std::log2 (hz / 440.0));
        return juce::String (kNotes[((m % 12) + 12) % 12]) + juce::String (m / 12 - 1);
    }
}

juce::AudioProcessorEditor* ReliquaryTraits::createEditor (sk::SkProcessorBase& p)
{
    relicPalette();
    return sk::ui::makeEditor<ReliquaryEditor> (static_cast<ReliquaryProcessor&> (p));
}

//==============================================================================
RelicMap::RelicMap (ReliquaryProcessor& p)
    : MapBase (p), typed (p),
      shot (p, "Reliquary", cmdRing, Dsp::kMaxSeconds, [] (std::vector<float>& v) { v[(size_t) pDry] = 0.0f; v[(size_t) pTrigger] = 0.0f; })
{
    ringButton.onClick = [this] { typed.sendCommand (cmdRing); };
    addAndMakeVisible (ringButton);
    armButton.onClick = [this] { typed.sendCommand (cmdArm); };
    armButton.setTooltip ("Arm, then play something on the track: it is recorded as your sound and strikes the relic. Click again to cancel.");
    addAndMakeVisible (armButton);
    shot.chip.readyText = "DRAG RELIC TO DAW";
    shot.chip.busyText = "CASTING THE RELIC...";
    addAndMakeVisible (shot.chip);
}

void RelicMap::resized()
{
    ringButton.setBounds (getWidth() - 12 - 96, 12, 96, 30);
    armButton.setBounds (getWidth() - 12 - 96, 48, 96, 24);
    shot.chip.setBounds (getWidth() - 12 - 96 - 8 - 160, 12, 160, 30);
}

juce::String RelicMap::soundLabel() const { return shot.hasSound() ? shot.soundName() : juce::String ("Built-in mallet"); }

void RelicMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    shot.poll (view.memVersion);
    if (haveView) shot.pollCaptures (view.captures);
    armButton.setToggleState (view.armed || view.recording, juce::dontSendNotification);
    armButton.setButtonText (view.recording ? "RECORDING" : (view.armed ? "ARMED..." : "ARM INPUT"));
    errorAge += 1.0f / 30.0f;
    for (int k = 0; k < Dsp::NB; ++k) shown[(size_t) k] += (view.level[(size_t) k] - shown[(size_t) k]) * 0.4f;
}

void RelicMap::drawRelic (juce::Graphics& g, int relic, juce::Rectangle<float> r, float shake)
{
    const auto c = r.getCentre();
    const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
    const float jit = shake * 2.5f * std::sin ((float) time * 47.0f);
    auto P = [&] (float x, float y) { return juce::Point<float> (c.x + x * s + jit, c.y + y * s); };
    const auto ink = skc::text.withAlpha (0.88f);
    const juce::PathStrokeType line (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    const auto gold = skc::brass;
    g.setColour (ink);

    switch (relic)
    {
        case 0:   // a bell hanging from a beam
        {
            g.drawLine (juce::Line<float> ({ c.x - s * 0.9f, c.y - s * 0.85f }, { c.x + s * 0.9f, c.y - s * 0.85f }), 3.0f);
            const float sw = 0.05f * shake * std::sin ((float) time * 3.0f);
            auto B = [&] (float x, float y) { const float a = sw; return P (x * std::cos (a) - (y + 0.85f) * std::sin (a), (y + 0.85f) * std::cos (a) + x * std::sin (a) - 0.85f); };
            juce::Path bell;
            bell.startNewSubPath (B (-0.08f, -0.85f)); bell.lineTo (B (-0.08f, -0.72f));
            bell.cubicTo (B (-0.36f, -0.7f), B (-0.38f, -0.2f), B (-0.44f, 0.25f));
            bell.quadraticTo (B (-0.5f, 0.42f), B (-0.62f, 0.48f)); bell.lineTo (B (0.62f, 0.48f));
            bell.quadraticTo (B (0.5f, 0.42f), B (0.44f, 0.25f));
            bell.cubicTo (B (0.38f, -0.2f), B (0.36f, -0.7f), B (0.08f, -0.72f)); bell.lineTo (B (0.08f, -0.85f));
            g.setColour (skc::bg); g.fillPath (bell);
            g.setColour (ink); g.strokePath (bell, line);
            g.drawLine (juce::Line<float> (B (-0.4f, 0.12f), B (0.4f, 0.12f)), 1.0f);
            g.drawLine (juce::Line<float> (B (-0.42f, 0.2f), B (0.42f, 0.2f)), 1.0f);
            g.fillEllipse (juce::Rectangle<float> (B (-0.07f, 0.48f), B (0.07f, 0.62f)));
            break;
        }
        case 1:   // a bone flute, lying across
        {
            juce::Path f;
            f.addRoundedRectangle (juce::Rectangle<float> (P (-0.85f, -0.07f), P (0.85f, 0.07f)), 0.06f * s);
            g.setColour (skc::bg); g.fillPath (f);
            g.setColour (ink); g.strokePath (f, line);
            for (float x : { -0.85f, 0.85f }) g.drawEllipse (juce::Rectangle<float> (P (x - 0.07f, -0.11f), P (x + 0.07f, 0.11f)), 1.4f);
            for (int i = 0; i < 6; ++i) g.drawEllipse (juce::Rectangle<float> (P (-0.3f + 0.17f * (float) i - 0.025f, -0.025f), P (-0.3f + 0.17f * (float) i + 0.025f, 0.025f)), 1.2f);
            g.drawLine (juce::Line<float> (P (-0.6f, 0.0f), P (-0.42f, 0.0f)), 1.0f);
            break;
        }
        case 2:   // a curled war horn
        {
            juce::Path h;
            h.startNewSubPath (P (-0.8f, -0.05f));
            h.cubicTo (P (-0.3f, -0.15f), P (0.25f, -0.55f), P (0.55f, -0.2f));
            h.cubicTo (P (0.8f, 0.1f), P (0.6f, 0.55f), P (0.15f, 0.5f));
            h.lineTo (P (0.1f, 0.78f));
            h.cubicTo (P (0.8f, 0.85f), P (1.05f, 0.1f), P (0.7f, -0.35f));
            h.cubicTo (P (0.35f, -0.8f), P (-0.35f, -0.25f), P (-0.8f, 0.05f));
            h.closeSubPath();
            g.setColour (skc::bg); g.fillPath (h);
            g.setColour (ink); g.strokePath (h, line);
            for (int i = 0; i < 3; ++i) g.drawLine (juce::Line<float> (P (-0.5f + 0.25f * (float) i, -0.12f - 0.08f * (float) i), P (-0.48f + 0.25f * (float) i, 0.0f - 0.1f * (float) i)), 1.2f);
            break;
        }
        case 3:   // a music box, open, with its comb
        {
            juce::Path box;
            box.addRectangle (juce::Rectangle<float> (P (-0.7f, 0.0f), P (0.7f, 0.5f)));
            box.startNewSubPath (P (-0.7f, 0.0f)); box.lineTo (P (-0.6f, -0.6f)); box.lineTo (P (0.8f, -0.6f)); box.lineTo (P (0.7f, 0.0f));
            g.setColour (skc::bg); g.fillRect (juce::Rectangle<float> (P (-0.7f, 0.0f), P (0.7f, 0.5f)));
            g.setColour (ink); g.strokePath (box, line);
            g.drawEllipse (juce::Rectangle<float> (P (-0.45f, 0.08f), P (0.05f, 0.3f)), 1.2f);   // the drum
            for (int i = 0; i < 9; ++i) g.drawLine (juce::Line<float> (P (0.12f + 0.055f * (float) i, 0.06f), P (0.12f + 0.055f * (float) i, 0.32f - 0.012f * (float) i)), 1.2f);
            g.drawLine (juce::Line<float> (P (0.75f, 0.25f), P (0.95f, 0.25f)), 1.4f);   // the key
            g.drawEllipse (juce::Rectangle<float> (P (0.92f, 0.17f), P (1.02f, 0.33f)), 1.2f);
            break;
        }
        case 4:   // a gong in its frame
        {
            g.drawLine (juce::Line<float> (P (-0.85f, 0.95f), P (-0.75f, -0.9f)), 2.4f);
            g.drawLine (juce::Line<float> (P (0.85f, 0.95f), P (0.75f, -0.9f)), 2.4f);
            g.drawLine (juce::Line<float> (P (-0.92f, -0.82f), P (0.92f, -0.82f)), 3.0f);
            g.drawLine (juce::Line<float> (P (-0.25f, -0.82f), P (-0.18f, -0.55f)), 1.0f);
            g.drawLine (juce::Line<float> (P (0.25f, -0.82f), P (0.18f, -0.55f)), 1.0f);
            const auto gc = P (0.0f, 0.05f);
            g.setColour (skc::bg); g.fillEllipse (gc.x - 0.6f * s, gc.y - 0.6f * s, 1.2f * s, 1.2f * s);
            g.setColour (ink);
            g.drawEllipse (gc.x - 0.6f * s, gc.y - 0.6f * s, 1.2f * s, 1.2f * s, 1.8f);
            g.drawEllipse (gc.x - 0.5f * s, gc.y - 0.5f * s, 1.0f * s, 1.0f * s, 1.0f);
            g.drawEllipse (gc.x - 0.14f * s, gc.y - 0.14f * s, 0.28f * s, 0.28f * s, 1.4f);
            break;
        }
        case 5:   // a harp strung with tendons
        {
            juce::Path fr;
            fr.startNewSubPath (P (-0.55f, 0.85f)); fr.lineTo (P (-0.55f, -0.75f));
            fr.cubicTo (P (-0.1f, -0.95f), P (0.3f, -0.3f), P (0.65f, -0.35f));
            fr.lineTo (P (-0.55f, 0.85f));
            g.strokePath (fr, line);
            for (int i = 1; i < 9; ++i)
            {
                const float u = (float) i / 9.0f;
                const float x = -0.55f + 1.2f * u * 0.95f, yTop = -0.78f + 0.45f * u + 0.1f * std::sin (u * 3.0f);
                const float yBot = 0.85f - 1.2f * u;
                const float wob = shake * 0.012f * std::sin ((float) time * (30.0f + 7.0f * (float) i));
                juce::Path st; st.startNewSubPath (P (x, yTop)); st.quadraticTo (P (x + wob, (yTop + yBot) * 0.5f), P (x, yBot));
                g.setColour (skc::rust.brighter (0.4f).withAlpha (0.85f));
                g.strokePath (st, juce::PathStrokeType (1.2f));
            }
            g.setColour (ink);
            break;
        }
        default:  // iron chimes on a ring
        {
            g.drawLine (juce::Line<float> (P (-0.7f, -0.85f), P (0.7f, -0.85f)), 2.6f);
            for (int i = 0; i < 6; ++i)
            {
                const float x = -0.55f + 0.22f * (float) i, len = 1.2f - 0.12f * (float) i;
                const float sw = shake * 0.03f * std::sin ((float) time * 2.3f + (float) i);
                g.drawLine (juce::Line<float> (P (x, -0.85f), P (x + sw, -0.7f)), 1.0f);
                g.setColour (skc::bg); g.fillRect (juce::Rectangle<float> (P (x - 0.035f + sw, -0.7f), P (x + 0.035f + sw, -0.7f + len)));
                g.setColour (ink); g.drawRect (juce::Rectangle<float> (P (x - 0.035f + sw, -0.7f), P (x + 0.035f + sw, -0.7f + len)), 1.3f);
            }
            break;
        }
    }

    // age: cracks and rust spots
    if (view.age > 0.02f)
    {
        juce::Random rr (7 + relic);
        const int n = (int) (view.age * 8.0f);
        for (int i = 0; i < n; ++i)
        {
            float x = rr.nextFloat() * 0.8f - 0.4f, y = rr.nextFloat() * 0.8f - 0.45f;
            juce::Path cr; cr.startNewSubPath (P (x, y));
            for (int k = 0; k < 3; ++k) { x += (rr.nextFloat() - 0.5f) * 0.15f; y += 0.05f + rr.nextFloat() * 0.08f; cr.lineTo (P (x, y)); }
            g.setColour (skc::rust.withAlpha (0.4f + 0.5f * view.age));
            g.strokePath (cr, juce::PathStrokeType (1.0f));
        }
    }
    if (shake > 0.03f) glow (g, c, s * (0.6f + 0.6f * shake), gold, 0.25f * shake);
}

void RelicMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto b = getLocalBounds().toFloat();
    const int relic = juce::jlimit (0, 6, (int) std::lround (param (pRelic)));
    const auto rr = relicRect();
    float shake = 0.0f;
    for (int k = 0; k < view.banks; ++k) shake = juce::jmax (shake, shown[(size_t) k]);

    // the altar and two candles
    {
        const float y = rr.getBottom() + 6.0f;
        g.setColour (skc::line.withAlpha (0.7f));
        g.drawLine (rr.getX() - 40.0f, y, rr.getRight() + 40.0f, y, 1.6f);
        g.drawLine (rr.getX() - 20.0f, y + 8.0f, rr.getRight() + 20.0f, y + 8.0f, 1.0f);
        for (float x : { rr.getX() - 60.0f, rr.getRight() + 60.0f })
        {
            g.setColour (skc::text.withAlpha (0.55f));
            g.drawRect (juce::Rectangle<float> (x - 6.0f, y - 46.0f, 12.0f, 46.0f), 1.0f);
            const float fl = 0.85f + 0.15f * std::sin ((float) time * 8.0f + x);
            glow (g, { x, y - 56.0f }, 24.0f * fl, skc::brass, 0.3f + 0.3f * shake);
            juce::Path f;
            f.startNewSubPath (x, y - 66.0f * fl);
            f.quadraticTo (x + 5.0f, y - 54.0f, x, y - 48.0f);
            f.quadraticTo (x - 5.0f, y - 54.0f, x, y - 66.0f * fl);
            g.setColour (skc::brass.withAlpha (0.85f));
            g.fillPath (f);
        }
    }

    drawRelic (g, relic, rr, shake);

    // the notes it plays, glowing as they ring
    {
        const int n = view.banks;
        const float w = 64.0f, y = b.getBottom() - 34.0f;
        const float x0 = b.getCentreX() - (float) n * w * 0.5f;
        for (int k = 0; k < n; ++k)
        {
            const auto cell = juce::Rectangle<float> (x0 + (float) k * w + 4.0f, y, w - 8.0f, 22.0f);
            const float lv = shown[(size_t) k];
            g.setColour (skc::bg.withAlpha (0.8f));
            g.fillRoundedRectangle (cell, 3.0f);
            g.setColour (skc::brass.withAlpha (0.25f + 0.75f * lv));
            g.drawRoundedRectangle (cell, 3.0f, 1.0f);
            g.setColour (skc::text.withAlpha (0.5f + 0.5f * lv));
            g.setFont (skc::sans (10.0f, true));
            g.drawText (noteName (view.hz[(size_t) k]), cell, juce::Justification::centred, false);
        }
    }

    // the sound card
    sk::render::drawSoundCard (g, cardRect(), shot.wave(), shot.soundName(), shot.soundSeconds(), shot.hasSound(), cardHover, dropping, "Built-in mallet");
    if (shot.hasSound())
    {
        const auto x = cardRect().removeFromRight (18.0f).removeFromTop (18.0f).reduced (4.0f);
        g.setColour (cardHover ? skc::text : skc::dim);
        g.drawLine (x.getX(), x.getY(), x.getRight(), x.getBottom(), 1.3f);
        g.drawLine (x.getRight(), x.getY(), x.getX(), x.getBottom(), 1.3f);
    }
    if (view.armed || view.recording)
    {
        const float a = 0.5f + 0.5f * std::sin ((float) time * 6.0f);
        const auto cr = cardRect();
        g.setColour (skc::rust.withAlpha (0.4f + 0.6f * a));
        g.fillEllipse (cr.getRight() + 8.0f, cr.getY() + 6.0f, 10.0f, 10.0f);
        g.setFont (skc::sans (9.5f, true));
        g.drawText (view.recording ? "RECORDING" : "PLAY SOMETHING", juce::Rectangle<float> (cr.getRight() + 22.0f, cr.getY() + 4.0f, 120.0f, 14.0f),
                    juce::Justification::centredLeft, false);
        if (view.recording)
        {
            g.setColour (skc::rust.withAlpha (0.8f));
            g.fillRect (cr.getX(), cr.getBottom() + 2.0f, cr.getWidth() * view.recProgress, 2.0f);
        }
    }

    g.setColour (skc::dim);
    g.setFont (skc::sans (9.0f, true));
    g.drawText (juce::String (kRelics[relic]).toUpperCase() + "  -  " + juce::String (kPlaces[juce::jlimit (0, 2, (int) std::lround (param (pPlace)))]).toUpperCase(),
                juce::Rectangle<float> (b.getRight() - 230.0f, b.getBottom() - 54.0f, 218.0f, 12.0f), juce::Justification::centredRight, false);
    if (errorAge < 4.0f)
        infoBox (g, { cardRect().getX(), cardRect().getBottom() + 6.0f, 300.0f, 22.0f }, error, false);
    else if (relicHover && ! view.active)
        infoBox (g, { rr.getCentreX() - 70.0f, rr.getY() - 4.0f, 140.0f, 22.0f }, "Click to ring it");
    endClip (g);

    if (dropping)
    {
        g.setColour (skc::alert.withAlpha (0.08f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);
    }
}

//==============================================================================
void RelicMap::browse()
{
    shot.browse ([safe = juce::Component::SafePointer<RelicMap> (this)] (const juce::String& err)
    {
        if (safe != nullptr && err.isNotEmpty()) safe->showError (err);
    });
}

void RelicMap::forget() { shot.forget(); repaint(); }

bool RelicMap::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void RelicMap::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f))
        {
            juce::String err;
            if (! shot.load (juce::File (f), err)) showError (err);
            break;
        }
    repaint();
}

void RelicMap::mouseDown (const juce::MouseEvent& e)
{
    if (cardRect().contains (e.position))
    {
        const auto x = cardRect().removeFromRight (18.0f).removeFromTop (18.0f);
        if (shot.hasSound() && x.contains (e.position)) forget();
        else browse();
        return;
    }
    if (relicRect().contains (e.position)) typed.sendCommand (cmdRing);
}

void RelicMap::mouseMove (const juce::MouseEvent& e)
{
    const bool h = cardRect().contains (e.position), r = relicRect().contains (e.position);
    if (h != cardHover || r != relicHover) { cardHover = h; relicHover = r; repaint(); }
    setMouseCursor (h || r ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void RelicMap::mouseExit (const juce::MouseEvent&) { cardHover = relicHover = false; repaint(); }

//==============================================================================
ReliquaryEditor::ReliquaryEditor (ReliquaryProcessor& p)
    : Editor (p, { "Reli", "quary", "your sound strikes an old relic",
                   "RELIQUARY", "RELIC RESONATOR", { "RELIC", "TUNING", "AGE & PLACE", "OUTPUT" }, sk::ui::Emblem::bell, 1 }),
      typed (p), map (p)
{
    setMap (map);

    knob (pRing);
    knob (pBright, "Bright");
    knob (pAge);
    knob (pSpace);
    knob (pStrike, "Sound");

    heading (0, "RELIC");
    choices (0, pRelic, 2);
    heading (0, "YOUR SOUND");
    button (0, "LOAD SOUND...", [this] { map.browse(); });
    button (0, "ARM: RECORD FROM THE TRACK", [this] { typed.sendCommand (cmdArm); });
    button (0, "USE THE BUILT-IN MALLET", [this] { map.forget(); });
    heading (0, "RINGING");
    choices (0, pTrigger, 1);
    row (0, pThrough);
    button (0, "RING", [this] { typed.sendCommand (cmdRing); });

    heading (1, "NOTE");
    choices (1, pNote, 6);
    row (1, pOctave);
    heading (1, "PLAY");
    choices (1, pPlay, 3);
    choices (1, pChord, 3);
    row (1, pArpRate);

    heading (2, "AGE");
    note (2, "Cracks put it out of tune and make it beat, rust dulls it, and old relics lose tines.", 2);
    heading (2, "PLACE");
    choices (2, pPlace, 3);

    heading (3, "OUTPUT");
    row (3, pDry);
    row (3, pOutput);
    row (3, pCeiling);
    outputSection (3);
    button (3, "RESEED", [this] { typed.reroll(); });

    finish();
}

void ReliquaryEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("RELIC"); values.add (fmt (pRelic));
    labels.add ("SOUND"); values.add (map.soundLabel().substring (0, 18));
    rightLabel = "NOTE";
    rightValue = fmt (pNote) + juce::String ((int) std::lround (typed.getParam (pOctave)));
}
