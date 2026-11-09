#include "HearthEditor.h"

using namespace hth;

namespace
{
    void hearthPalette()
    {
        // Classic: oak, hearth glow and ale
        skc::classic() = { juce::Colour (0xff15110d), juce::Colour (0xff1e1812), juce::Colour (0xff261d15), juce::Colour (0xff3d3124),
                           juce::Colour (0xff52422f), juce::Colour (0xffeee2cc), juce::Colour (0xffa3927a), juce::Colour (0xffe5a04e),
                           juce::Colour (0xffc7b48f), juce::Colour (0xffc8613c), juce::Colour (0xff5a4128), juce::Colour (0xfffff0c9),
                           juce::Colour (0xfff0b25c), juce::Colour (0xff1e1812), juce::Colour (0xff4f3920) };
        // Grimoire: this plugin's own colour (ember belongs to Warband)
        skc::grimoireAccent() = { juce::Colour (0xffe0a040), juce::Colour (0xfff5c26a), juce::Colour (0xffc7a57a), juce::Colour (0xff2b1d0e) };
    }
}

juce::AudioProcessorEditor* HearthTraits::createEditor (sk::SkProcessorBase& p)
{
    hearthPalette();
    return sk::ui::makeEditor<HearthEditor> (static_cast<HearthProcessor&> (p));
}

//==============================================================================
HearthMap::HearthMap (HearthProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::Point<float> HearthMap::toScreen (float x, float y) const
{
    return { getWidth() * 0.5f + x * getWidth() * 0.44f, getHeight() * 0.5f - y * getHeight() * 0.42f };
}

void HearthMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    for (int i = 0; i < Dsp::NT; ++i)
        talkShown[(size_t) i] += (juce::jmax (0.0f, view.talk[(size_t) i]) - talkShown[(size_t) i]) * 0.3f;
}

void HearthMap::drawFire (juce::Graphics& g, juce::Point<float> p, float s, float level)
{
    glow (g, p, s * (3.0f + 2.5f * level), skc::brass, 0.25f + 0.4f * level);
    for (int k = 0; k < 3; ++k)
    {
        const float t = (float) time * (5.0f + (float) k) + (float) k * 2.0f;
        const float h = s * (1.4f + 0.5f * std::sin (t) + 0.6f * level) * (1.0f - 0.25f * (float) k);
        const float w = s * (0.75f - 0.18f * (float) k);
        juce::Path f;
        f.startNewSubPath (p.x - w, p.y + s * 0.4f);
        f.quadraticTo (p.x - w * 0.9f, p.y - h * 0.4f, p.x + std::sin (t * 0.7f) * w * 0.3f, p.y - h);
        f.quadraticTo (p.x + w * 0.9f, p.y - h * 0.4f, p.x + w, p.y + s * 0.4f);
        f.closeSubPath();
        g.setColour ((k == 0 ? skc::rust : (k == 1 ? skc::brass : skc::spark)).withAlpha (0.85f));
        g.fillPath (f);
    }
}

void HearthMap::drawScene (juce::Graphics& g, int setting)
{
    const auto b = getLocalBounds().toFloat();
    const juce::Colour wood = skc::tree, edge = skc::line;

    if (setting == 0)
    {
        // tavern: plank floor, walls, bar, door, hearth
        const auto tl = toScreen (-1.0f, 1.0f), br = toScreen (1.0f, -1.0f);
        const juce::Rectangle<float> room (tl, br);
        g.setColour (wood.withAlpha (0.28f));
        g.fillRect (room);
        g.setColour (wood.withAlpha (0.35f));
        for (float y = room.getY(); y < room.getBottom(); y += 11.0f) g.fillRect (room.getX(), y, room.getWidth(), 1.0f);
        g.setColour (edge);
        g.drawRect (room, 3.0f);
        const auto d0 = toScreen (-1.0f, -0.62f), d1 = toScreen (-1.0f, -0.95f);
        g.setColour (skc::mapBg);
        g.fillRect (juce::Rectangle<float> (d0.x - 3.0f, d0.y, 6.0f, d1.y - d0.y));
        const auto b0 = toScreen (-0.75f, 0.9f), b1 = toScreen (0.35f, 0.8f);
        g.setColour (wood.brighter (0.2f));
        g.fillRoundedRectangle (juce::Rectangle<float> (b0, b1), 3.0f);
        g.setColour (skc::dim);
        g.setFont (skc::sans (8.5f, true));
        g.drawText ("BAR", juce::Rectangle<float> (b0, b1), juce::Justification::centred, false);
        g.drawText ("DOOR", juce::Rectangle<float> (d0.x + 6.0f, d0.y, 40.0f, d1.y - d0.y), juce::Justification::centredLeft, false);
    }
    else if (setting == 3)
    {
        // hall: flagstones, pillars down both sides, braziers at the far end
        const auto tl = toScreen (-1.0f, 1.0f), br = toScreen (1.0f, -1.0f);
        const juce::Rectangle<float> room (tl, br);
        g.setColour (skc::steel.withAlpha (0.14f));
        g.fillRect (room);
        g.setColour (skc::line.withAlpha (0.4f));
        for (float y = room.getY(); y < room.getBottom(); y += 30.0f) g.drawHorizontalLine ((int) y, room.getX(), room.getRight());
        for (float x = room.getX(); x < room.getRight(); x += 30.0f) g.drawVerticalLine ((int) x, room.getY(), room.getBottom());
        g.setColour (skc::line);
        g.drawRect (room, 3.0f);
        for (int i = 0; i < 4; ++i)
            for (int side = 0; side < 2; ++side)
            {
                const auto c = toScreen (side == 0 ? -0.88f : 0.88f, 0.7f - 0.45f * (float) i);
                g.setColour (skc::steel.withAlpha (0.55f));
                g.fillEllipse (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f);
                g.setColour (skc::line);
                g.drawEllipse (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f, 1.0f);
            }
        const auto d0 = toScreen (-0.12f, -1.0f), d1 = toScreen (0.12f, -0.95f);
        g.setColour (skc::mapBg);
        g.fillRect (juce::Rectangle<float> (d0, d1));
        g.setColour (skc::dim);
        g.setFont (skc::sans (8.5f, true));
        g.drawText ("DOOR", juce::Rectangle<float> (d0.x - 10.0f, d0.y - 12.0f, 60.0f, 12.0f), juce::Justification::centredLeft, false);
    }
    else if (setting == 4)
    {
        // street: cobbles, a row of houses down each side
        juce::Random r (13);
        g.setColour (skc::line.withAlpha (0.35f));
        for (int i = 0; i < 260; ++i)
            g.fillEllipse (r.nextFloat() * b.getWidth(), r.nextFloat() * b.getHeight(), 3.0f, 2.0f);
        for (int side = 0; side < 2; ++side)
            for (int i = 0; i < 6; ++i)
            {
                const auto c = toScreen (side == 0 ? -0.93f : 0.93f, 0.85f - 0.34f * (float) i);
                const juce::Rectangle<float> h (c.x - 26.0f, c.y - 22.0f, 52.0f, 44.0f);
                g.setColour (wood.withAlpha (0.8f));
                g.fillRect (h);
                g.setColour (edge);
                g.drawRect (h, 1.5f);
                g.drawLine (h.getX(), h.getY(), h.getCentreX(), h.getCentreY(), 1.0f);
                g.drawLine (h.getRight(), h.getY(), h.getCentreX(), h.getCentreY(), 1.0f);
            }
    }
    else if (setting == 1)
    {
        // village square: cobbles, houses around, a well
        juce::Random r (7);
        g.setColour (skc::line.withAlpha (0.35f));
        for (int i = 0; i < 260; ++i)
        {
            const float x = r.nextFloat() * b.getWidth(), y = r.nextFloat() * b.getHeight();
            g.fillEllipse (x, y, 3.0f, 2.0f);
        }
        const float hx[] = { -0.85f, -0.4f, 0.15f, 0.65f, 0.95f, 0.95f, -0.95f, -0.95f, 0.5f, -0.4f };
        const float hy[] = { 0.98f, 1.0f, 0.98f, 1.0f, 0.4f, -0.3f, 0.2f, -0.5f, -1.0f, -1.0f };
        for (int i = 0; i < 10; ++i)
        {
            const auto c = toScreen (hx[i], hy[i]);
            const juce::Rectangle<float> h (c.x - 30.0f, c.y - 18.0f, 60.0f, 36.0f);
            g.setColour (wood.withAlpha (0.8f));
            g.fillRect (h);
            g.setColour (edge);
            g.drawRect (h, 1.5f);
            g.drawLine (h.getX(), h.getY(), h.getCentreX(), h.getCentreY(), 1.0f);
            g.drawLine (h.getRight(), h.getY(), h.getCentreX(), h.getCentreY(), 1.0f);
            g.drawLine (h.getX(), h.getBottom(), h.getCentreX(), h.getCentreY(), 1.0f);
            g.drawLine (h.getRight(), h.getBottom(), h.getCentreX(), h.getCentreY(), 1.0f);
        }
        const auto w = toScreen (0.0f, 0.1f);
        g.setColour (edge);
        g.drawEllipse (w.x - 12.0f, w.y - 12.0f, 24.0f, 24.0f, 3.0f);
        g.setColour (skc::steel.withAlpha (0.25f));
        g.fillEllipse (w.x - 8.0f, w.y - 8.0f, 16.0f, 16.0f);
    }
    else
    {
        // camp: grass, tents, logs round the fire
        juce::Random r (11);
        g.setColour (skc::tree.withAlpha (0.6f));
        for (int i = 0; i < 120; ++i)
        {
            const float x = r.nextFloat() * b.getWidth(), y = r.nextFloat() * b.getHeight(), s = 3.0f + r.nextFloat() * 3.0f;
            g.drawLine (x, y, x - s * 0.4f, y - s, 1.0f);
            g.drawLine (x, y, x + s * 0.4f, y - s, 1.0f);
        }
        const float tx[] = { -0.7f, 0.7f, -0.75f, 0.7f }, ty[] = { 0.7f, 0.7f, -0.6f, -0.6f };
        for (int i = 0; i < 4; ++i)
        {
            const auto c = toScreen (tx[i], ty[i]);
            juce::Path t;
            t.addTriangle (c.x - 28.0f, c.y + 18.0f, c.x + 28.0f, c.y + 18.0f, c.x, c.y - 22.0f);
            g.setColour (skc::steel.withAlpha (0.35f));
            g.fillPath (t);
            g.setColour (edge);
            g.strokePath (t, juce::PathStrokeType (1.2f));
            g.drawLine (c.x, c.y - 22.0f, c.x, c.y + 18.0f, 1.0f);
        }
        const auto f = toScreen (0.0f, 0.15f);
        for (int i = 0; i < 4; ++i)
        {
            const float a = (float) i / 4.0f * juce::MathConstants<float>::twoPi + 0.4f;
            juce::Path log;
            log.addRoundedRectangle (-22.0f, -5.0f, 44.0f, 10.0f, 4.0f);
            g.setColour (wood.brighter (0.15f));
            g.fillPath (log, juce::AffineTransform::rotation (a + juce::MathConstants<float>::halfPi).translated (f.x + std::sin (a) * 58.0f, f.y - std::cos (a) * 44.0f));
        }
    }
}

void HearthMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto b = getLocalBounds().toFloat();
    const auto& S = Dsp::scene (view.setting);
    drawScene (g, view.setting);

    // tables
    for (int t = 0; t < S.tables; ++t)
    {
        const auto c = toScreen ((float) S.tabX[t], (float) S.tabY[t]);
        g.setColour (view.setting == 2 ? juce::Colours::transparentBlack : skc::tree.brighter (0.25f));
        g.fillEllipse (c.x - 15.0f, c.y - 12.0f, 30.0f, 24.0f);
        if (view.setting != 2) { g.setColour (skc::line); g.drawEllipse (c.x - 15.0f, c.y - 12.0f, 30.0f, 24.0f, 1.0f); }
    }

    // night falls: darken everything except where the fire lights it
    const float night = view.night;
    const auto fp = toScreen ((float) S.fireX, (float) S.fireY);
    if (night > 0.02f)
    {
        g.setColour (juce::Colour (0xff04060c).withAlpha (0.6f * night));
        g.fillRect (b);
    }
    else
    {
        g.setColour (juce::Colour (0xfffff3d0).withAlpha (0.04f));
        g.fillRect (b);
    }
    const float fireParam = param (pFire) / 100.0f;
    if (fireParam > 0.01f)
    {
        glow (g, fp, 120.0f + 140.0f * fireParam, skc::brass, (0.06f + 0.22f * night) * (0.5f + 0.5f * fireParam));
        drawFire (g, fp, 7.0f + 5.0f * fireParam, view.fireLevel);
    }

    // patrons
    if (haveView)
        for (int i = 0; i < Dsp::NT; ++i)
        {
            if (view.talk[(size_t) i] < 0.0f) continue;
            const auto p = toScreen (view.tx[(size_t) i], view.ty[(size_t) i]);
            const float a = talkShown[(size_t) i];
            if (a > 0.2f)
            {
                glow (g, p, 8.0f + 10.0f * a, skc::brass, 0.4f * a);
                juce::Path arc;
                arc.addCentredArc (p.x, p.y, 7.0f + 3.0f * a, 7.0f + 3.0f * a, 0.0f, -0.6f, 0.6f, true);
                g.setColour (skc::spark.withAlpha (0.5f * a));
                g.strokePath (arc, juce::PathStrokeType (1.0f));
            }
            g.setColour (skc::text.withAlpha (0.55f + 0.45f * a));
            g.fillEllipse (p.x - 3.2f, p.y - 3.2f, 6.4f, 6.4f);
        }

    // cups clinking
    if (haveView)
        for (int i = 0; i < Dsp::NCUP; ++i)
        {
            const float age = view.cupAge[(size_t) i];
            if (age > 0.6f) continue;
            const auto p = toScreen (view.cx[(size_t) i], view.cy[(size_t) i]) + juce::Point<float> (8.0f, -6.0f);
            grimoire::star (g, p.x, p.y, 4.0f + 6.0f * (1.0f - age / 0.6f), skc::spark.withAlpha (1.0f - age / 0.6f));
        }

    // walkers and their steps
    if (haveView)
        for (int i = 0; i < Dsp::NWALK; ++i)
        {
            if (view.wOn[(size_t) i] < 0.5f) continue;
            const auto p = toScreen (view.wx[(size_t) i], view.wy[(size_t) i]);
            const float s = view.wStep[(size_t) i];
            if (s > 0.01f)
            {
                g.setColour (skc::steel.withAlpha (0.5f * s));
                const float rr = 4.0f + (1.0f - s) * 10.0f;
                g.drawEllipse (p.x - rr, p.y - rr, rr * 2.0f, rr * 2.0f, 1.0f);
            }
            g.setColour (skc::steel);
            g.fillEllipse (p.x - 3.5f, p.y - 3.5f, 7.0f, 7.0f);
        }

    // wildlife at the edges
    if (haveView)
        for (int i = 0; i < Dsp::NCRIT; ++i)
        {
            const float age = view.crAge[(size_t) i];
            if (age > 12.0f) continue;
            const auto p = toScreen (juce::jlimit (-0.98f, 0.98f, view.crx[(size_t) i]), juce::jlimit (-0.98f, 0.98f, view.cry[(size_t) i]));
            const int type = view.crType[(size_t) i];
            g.setColour (skc::dim.withAlpha (0.8f));
            if (type == 0)
            {
                for (int k = 0; k < 3; ++k)
                {
                    juce::Path w;
                    const float y = p.y - 4.0f + (float) k * 4.0f;
                    w.startNewSubPath (p.x - 6.0f, y);
                    w.quadraticTo (p.x - 3.0f, y - 2.0f * std::sin ((float) time * 20.0f), p.x, y);
                    w.quadraticTo (p.x + 3.0f, y + 2.0f * std::sin ((float) time * 20.0f), p.x + 6.0f, y);
                    g.strokePath (w, juce::PathStrokeType (0.8f));
                }
            }
            else if (type == 1)
            {
                const float flap = std::sin ((float) time * 9.0f) * 3.0f;
                g.drawLine (p.x - 6.0f, p.y - flap, p.x, p.y, 1.2f);
                g.drawLine (p.x, p.y, p.x + 6.0f, p.y - flap, 1.2f);
            }
            else
            {
                g.drawEllipse (p.x - 6.0f, p.y - 3.0f, 5.0f, 5.0f, 1.0f);
                g.drawEllipse (p.x + 1.0f, p.y - 3.0f, 5.0f, 5.0f, 1.0f);
            }
        }

    // you
    drawListener (g, toScreen (view.youX, view.youY));

    // voices learned
    {
        const juce::Rectangle<float> box (12.0f, b.getBottom() - 40.0f, 230.0f, 28.0f);
        g.setColour (skc::bg.withAlpha (0.85f));
        g.fillRoundedRectangle (box, 6.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, view.memSeconds / 16.0f);
        const auto bar = juce::Rectangle<float> (box.getX() + 116.0f, box.getCentreY() - 3.0f, 100.0f, 6.0f);
        g.setColour (skc::border);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (skc::brass);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * frac), 3.0f);
        g.setColour (view.recording > 0.5f ? skc::alert : skc::dim);
        g.fillEllipse (box.getX() + 10.0f, box.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.5f));
        g.drawText ("VOICES " + juce::String (view.memSeconds, 1) + " s", juce::Rectangle<float> (box.getX() + 22.0f, box.getY(), 92.0f, box.getHeight()),
                    juce::Justification::centredLeft, false);
    }
    if (view.memSeconds < 0.3f && param (pCrowd) > 0.5f)
        infoBox (g, { b.getCentreX() - 140.0f, b.getBottom() - 76.0f, 280.0f, 24.0f }, "Feed it a few voices to fill the room");

    legend (g, { 12.0f, 12.0f }, { { skc::text, 3.0f, false, "Patrons" }, { skc::steel, 3.5f, false, "Walking" }, { skc::brass, 3.0f, false, kSettings[juce::jlimit (0, 4, view.setting)] } });
    infoBox (g, { b.getRight() - 190.0f, 12.0f, 178.0f, 24.0f }, "Drag to move yourself");
    endClip (g);
}

void HearthMap::moveYou (juce::Point<float> p)
{
    dragSet (pYouX, (p.x - getWidth() * 0.5f) / (getWidth() * 0.44f));
    dragSet (pYouY, (getHeight() * 0.5f - p.y) / (getHeight() * 0.42f));
}

void HearthMap::mouseDown (const juce::MouseEvent& e) { dragBegin (pYouY, pYouX); moveYou (e.position); }
void HearthMap::mouseDrag (const juce::MouseEvent& e) { moveYou (e.position); }
void HearthMap::mouseUp (const juce::MouseEvent&) { dragEnd(); }
void HearthMap::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pYouX, pYouY }); }

//==============================================================================
HearthEditor::HearthEditor (HearthProcessor& p)
    : Editor (p, { "", "Hearth", "a room that listens, and sits under your sound",
                   "HEARTH", "AMBIENCE BED FOR DIALOGUE & GAMES", { "SCENE", "CROWD", "SOUNDS", "OUTPUT" }, sk::ui::Emblem::flame }),
      typed (p), map (p)
{
    setMap (map);

    knob (pCrowd, "Crowd");
    knob (pDayNight);
    knob (pMurmur);
    knob (pFire);

    heading (0, "SETTING");
    choices (0, pSetting, 3);
    // (Crowd, Day/Night, Murmur and Fire live on the big knobs only)
    row (0, pRoom);
    heading (0, "SITS UNDER YOUR SOUND");
    row (0, pFollow);
    row (0, pDuck);
    row (0, pClear);
    heading (0, "WHERE YOU STAND");
    row (0, pYouX);
    row (0, pYouY);

    heading (1, "PATRONS");
    row (1, pChatter);
    row (1, pBabble);
    heading (1, "CROWD MAKER");
    row (1, pVoiceMix);
    row (1, pVariety);
    row (1, pDistance);
    heading (1, "LEARNING VOICES");
    toggle (1, pLearn, "Learn Voices From Input");
    gateRow = row (1, pGate);
    button (1, "FORGET VOICES", [this] { proc.sendCommand (cmdForget); });

    heading (2, "THE HEARTH");
    row (2, pCups);
    row (2, pSteps);
    row (2, pWildlife);
    heading (2, "THE FIRE");
    choices (2, pFireType, 3);
    fireButton = button (2, "FIRE SOUND: BUILT-IN", [this] { fireMenu(); });
    fireButton->setTooltip ("Load your own fire sound: the crackles and the roar's texture are cut from it.");
    heading (2, "FORTUNE");
    button (2, "NEW FACES (RESEED)", [this] { proc.reroll(); });

    heading (3, "OUTPUT");
    row (3, pLevel);
    row (3, pDry);
    row (3, pCeiling);

    outputSection (3);

    {
        const auto name = proc.state->state.getProperty ("fireSound", "").toString();
        if (name.isNotEmpty()) fireButton->setButtonText ("FIRE SOUND: " + name.toUpperCase().substring (0, 20));
    }
    finish();
}

void HearthEditor::tick()
{
    if (gateRow != nullptr) gateRow->setDimmed (proc.getParam (pLearn) < 0.5f || locked(), locked() ? "frozen (Lock)" : "learning off");
}

void HearthEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("CROWD");   values.add (fmt (pCrowd));
    labels.add ("TIME");    values.add (proc.getParam (pDayNight) < 35.0f ? "day" : (proc.getParam (pDayNight) < 65.0f ? "dusk" : "night"));
    labels.add ("CEILING"); values.add (fmt (pCeiling));
    rightLabel = "THE SCENE";
    rightValue = fmt (pSetting);
}

void HearthEditor::fireMenu()
{
    juce::PopupMenu m;
    const auto name = proc.state->state.getProperty ("fireSound", "").toString();
    m.addItem (1, "Load a fire sound...");
    m.addItem (2, "Use the built-in fire", name.isNotEmpty());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (fireButton),
        [safe = juce::Component::SafePointer<HearthEditor> (this)] (int r)
        {
            if (safe == nullptr) return;
            auto& ed = *safe;
            auto& hp = static_cast<HearthProcessor&> (ed.proc);
            if (r == 2)
            {
                sk::render::setMemorySlot (hp, 1, {}, 48000.0, 0.0f);
                ed.proc.state->state.setProperty ("fireSound", "", nullptr);
                ed.fireButton->setButtonText ("FIRE SOUND: BUILT-IN");
                return;
            }
            if (r != 1) return;
            ed.chooser = std::make_unique<juce::FileChooser> ("Choose a fire sound", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
            ed.chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [safe] (const juce::FileChooser& fc)
                {
                    if (safe == nullptr) return;
                    const auto f = fc.getResult();
                    if (f == juce::File()) return;
                    juce::String err;
                    if (sk::render::loadFileToSlot (static_cast<HearthProcessor&> (safe->proc), f, 1, 12.0, err))
                    {
                        safe->proc.state->state.setProperty ("fireSound", f.getFileNameWithoutExtension(), nullptr);
                        safe->fireButton->setButtonText ("FIRE SOUND: " + f.getFileNameWithoutExtension().toUpperCase().substring (0, 20));
                    }
                    else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Hearth", err);
                });
        });
}
