#include "HauntEditor.h"

using namespace hnt;

namespace
{
    // how many metres from the listener to the map edge, per space (at 100 % size)
    constexpr float viewRadius[6] = { 12.0f, 40.0f, 22.0f, 45.0f, 26.0f, 50.0f };

    void hauntPalette()
    {
        // Classic: cold stone, candle and verdigris
        skc::classic() = { juce::Colour (0xff0f1114), juce::Colour (0xff171a1e), juce::Colour (0xff15181c), juce::Colour (0xff2c3138),
                           juce::Colour (0xff3d444d), juce::Colour (0xffdde1e4), juce::Colour (0xff8a939c), juce::Colour (0xff9fc3b8),
                           juce::Colour (0xffb7c4cf), juce::Colour (0xffb0574a), juce::Colour (0xff2a3036), juce::Colour (0xfff4f1dc),
                           juce::Colour (0xffd8b56a), juce::Colour (0xff171a1e), juce::Colour (0xff2b3a3a) };
        // Grimoire: this plugin's own colour (ember belongs to Warband)
        skc::grimoireAccent() = { juce::Colour (0xff5bc4a8), juce::Colour (0xff8ee6cc), juce::Colour (0xffcfc8b0), juce::Colour (0xff0f201d) };
    }
}

juce::AudioProcessorEditor* HauntTraits::createEditor (sk::SkProcessorBase& p)
{
    hauntPalette();
    return sk::ui::makeEditor<HauntEditor> (static_cast<HauntProcessor&> (p));
}

//==============================================================================
HauntMap::HauntMap (HauntProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
}

juce::Point<float> HauntMap::centre() const { return { getWidth() * 0.5f, getHeight() * 0.52f }; }

float HauntMap::pxPerMetre() const
{
    const int s = juce::jlimit (0, 5, view.space);
    return (float) juce::jmin (getWidth(), getHeight()) * 0.46f / (viewRadius[s] * juce::jmax (0.5f, view.sizeK));
}

juce::Point<float> HauntMap::toScreen (float xm, float ym) const
{
    const auto c = centre();
    const float k = pxPerMetre();
    return { c.x + xm * k, c.y - ym * k };
}

void HauntMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    const auto p = toScreen (view.presX, view.presY);
    presShown = presShown.isOrigin() ? p : presShown + (p - presShown) * 0.12f;
    for (int k = 0; k < Dsp::NE; ++k)
    {
        const float t = juce::jmax (0.15f, view.echoTime[(size_t) k]);
        echoPhase[(size_t) k] = std::fmod (echoPhase[(size_t) k] + (1.0f / 30.0f) / t, 1.0f);
    }
}

void HauntMap::drawPlan (juce::Graphics& g, int space)
{
    const float k = pxPerMetre();
    const float sz = juce::jmax (0.5f, view.sizeK);
    const auto c = centre();
    juce::Path floor, details;
    auto rectM = [&] (juce::Path& p, float x0, float y0, float x1, float y1)
    {
        const auto a = toScreen (x0 * sz, y1 * sz), b = toScreen (x1 * sz, y0 * sz);
        p.addRectangle (juce::Rectangle<float> (a, b));
    };
    auto dotM = [&] (juce::Path& p, float x, float y, float r)
    {
        const auto q = toScreen (x * sz, y * sz);
        p.addEllipse (q.x - r * k * sz, q.y - r * k * sz, r * 2.0f * k * sz, r * 2.0f * k * sz);
    };

    switch (space)
    {
        case 0: // crypt: low vault, pillars and sarcophagi
            rectM (floor, -8.0f, -6.0f, 8.0f, 7.0f);
            for (float x : { -4.5f, 4.5f }) for (float y : { -3.0f, 1.0f, 5.0f }) dotM (details, x, y, 0.45f);
            rectM (details, -1.2f, 3.5f, 1.2f, 5.6f);
            rectM (details, -6.8f, -4.8f, -5.6f, -2.6f);
            rectM (details, 5.6f, -4.8f, 6.8f, -2.6f);
            break;
        case 1: // cathedral: cross-shaped nave with columns
            rectM (floor, -6.0f, -14.0f, 6.0f, 38.0f);
            rectM (floor, -16.0f, 16.0f, 16.0f, 26.0f);
            for (float y = -10.0f; y < 36.0f; y += 5.0f) { dotM (details, -4.2f, y, 0.55f); dotM (details, 4.2f, y, 0.55f); }
            dotM (details, 0.0f, 33.0f, 1.6f);
            break;
        case 2: // cave: ragged chamber
        {
            juce::Random r (17);
            for (int i = 0; i <= 36; ++i)
            {
                const float a = (float) i / 36.0f * juce::MathConstants<float>::twoPi;
                const float rad = (13.0f + 5.0f * std::sin (a * 3.0f + 1.0f) + 2.5f * (r.nextFloat() - 0.5f)) * sz;
                const auto q = c + juce::Point<float> (std::sin (a) * rad * k, -std::cos (a) * rad * k);
                if (i == 0) floor.startNewSubPath (q); else floor.lineTo (q);
            }
            floor.closeSubPath();
            juce::Random s (23);
            for (int i = 0; i < 14; ++i) dotM (details, (s.nextFloat() - 0.5f) * 20.0f, (s.nextFloat() - 0.5f) * 20.0f, 0.3f + 0.4f * s.nextFloat());
            break;
        }
        case 3: // flooded tunnel: long passage, water lines
            rectM (floor, -48.0f, -3.0f, 48.0f, 3.0f);
            for (int i = 0; i < 9; ++i)
            {
                const float y = -2.4f + 0.6f * (float) i;
                const float ph = (float) time * 0.8f + (float) i;
                for (float x = -46.0f; x < 46.0f; x += 6.0f)
                {
                    const auto a = toScreen ((x + std::sin (ph + x) * 0.6f) * sz, y * sz);
                    details.addLineSegment (juce::Line<float> (a, a + juce::Point<float> (3.0f * k * sz, 0.0f)), 0.6f);
                }
            }
            break;
        case 4: // catacombs: a grid of passages with burial niches
            for (float x = -24.0f; x <= 24.0f; x += 8.0f) rectM (floor, x - 1.5f, -24.0f, x + 1.5f, 24.0f);
            for (float y = -24.0f; y <= 24.0f; y += 8.0f) rectM (floor, -24.0f, y - 1.5f, 24.0f, y + 1.5f);
            for (float x = -24.0f; x <= 24.0f; x += 8.0f)
                for (float y = -20.0f; y <= 20.0f; y += 8.0f) { rectM (details, x + 1.5f, y - 0.6f, x + 2.4f, y + 0.6f); rectM (details, x - 2.4f, y - 0.6f, x - 1.5f, y + 0.6f); }
            break;
        default: // abyss: no walls, only darkness falling away
            for (int i = 6; i >= 1; --i)
            {
                const float rr = (float) i * 8.0f * sz * k;
                g.setColour (skc::bg.withAlpha (0.12f));
                g.fillEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f);
            }
            floor.addEllipse (c.x - 6.0f * k * sz, c.y - 6.0f * k * sz, 12.0f * k * sz, 12.0f * k * sz);
            break;
    }

    floor.setUsingNonZeroWinding (true);
    g.setColour (skc::panel.brighter (0.08f).withAlpha (0.85f));
    g.fillPath (floor);
    g.setColour (skc::line);
    g.strokePath (floor, juce::PathStrokeType (1.5f));
    g.setColour (skc::line.withAlpha (0.8f));
    g.fillPath (details);
}

void HauntMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto b = getLocalBounds().toFloat();
    const auto c = centre();
    const float k = pxPerMetre();

    // the darkness around the floor
    g.setColour (skc::mapBg.darker (0.35f));
    g.fillRect (b);
    drawPlan (g, view.space);

    // the room breathing: a faint glow with the tail
    glow (g, c, b.getWidth() * 0.55f, skc::brass, 0.05f + 0.12f * view.tail);

    // drips: ripples where water falls
    if (haveView)
        for (int i = 0; i < Dsp::ND; ++i)
        {
            const float age = view.dripAge[(size_t) i];
            if (age > 1.6f) continue;
            const auto p = toScreen (view.dripX[(size_t) i], view.dripY[(size_t) i]);
            for (int r = 0; r < 3; ++r)
            {
                const float rr = 3.0f + (age * 22.0f) - (float) r * 6.0f;
                if (rr <= 0.0f) continue;
                g.setColour (skc::steel.withAlpha (juce::jmax (0.0f, 0.5f * (1.0f - age / 1.6f))));
                g.drawEllipse (p.x - rr, p.y - rr * 0.5f, rr * 2.0f, rr, 1.0f);
            }
        }

    // answering echoes: ripples coming back from the walls
    if (haveView)
        for (int i = 0; i < Dsp::NE; ++i)
        {
            const float lvl = view.echoLevel[(size_t) i];
            const float pan = view.echoPan[(size_t) i];
            const float dist = juce::jmin (view.echoTime[(size_t) i] * 343.0f * 0.5f, viewRadius[juce::jlimit (0, 5, view.space)] * view.sizeK * 0.92f);
            const float ang = std::asin (juce::jlimit (-1.0f, 1.0f, pan)) + (i % 2 ? 0.0f : 0.0f);
            const float yy = (i == 2 || i == 3) ? -1.0f : 1.0f;   // two answer from behind
            const auto w = c + juce::Point<float> (std::sin (ang) * dist * k, -yy * std::cos (ang) * dist * k);
            g.setColour (skc::brass.withAlpha (0.2f + 0.6f * lvl));
            g.fillEllipse (w.x - 3.0f, w.y - 3.0f, 6.0f, 6.0f);
            const float ph = echoPhase[(size_t) i];
            const float travelled = ph * w.getDistanceFrom (c);
            juce::Path arc;
            const float dir = std::atan2 (c.x - w.x, -(c.y - w.y));
            arc.addCentredArc (w.x, w.y, travelled, travelled, 0.0f, dir - 0.5f, dir + 0.5f, true);
            g.setColour (skc::brass.withAlpha ((0.15f + 0.6f * lvl) * (1.0f - ph)));
            g.strokePath (arc, juce::PathStrokeType (1.4f));
            const float cents = view.echoCents[(size_t) i];
            g.setColour (skc::dim.withAlpha (0.5f + 0.5f * lvl));
            g.setFont (skc::sans (9.0f));
            g.drawText ((cents >= 0 ? "+" : "") + juce::String (juce::roundToInt (cents)) + " ct",
                        juce::Rectangle<float> (w.x - 30.0f, w.y + 5.0f, 60.0f, 11.0f), juce::Justification::centred, false);
        }

    // whispers trailing behind you
    if (haveView)
        for (int i = 0; i < Dsp::NW; ++i)
        {
            const float lvl = view.whisperLevel[(size_t) i];
            const float x = (i == 2 ? 0.0f : (i == 0 ? -1.0f : 1.0f)) * (16.0f + 6.0f * (float) i);
            const float y = 34.0f + 14.0f * (float) i;
            juce::Path wisp;
            const float t = (float) time * (1.3f + 0.2f * (float) i);
            wisp.startNewSubPath (c.x + x, c.y + y);
            for (int s = 1; s <= 12; ++s)
            {
                const float u = (float) s / 12.0f;
                wisp.lineTo (c.x + x + std::sin (t + u * 7.0f) * 6.0f * u, c.y + y + u * 26.0f);
            }
            g.setColour (skc::text.withAlpha (0.08f + 0.6f * lvl));
            g.strokePath (wisp, juce::PathStrokeType (1.2f + 1.5f * lvl));
        }

    // the presence: smoke with two embers for eyes
    if (haveView && param (pPresence) > 0.5f)
    {
        const auto p = presShown;
        const float prox = view.presProx, lvl = view.presLevel;
        for (int i = 0; i < 6; ++i)
        {
            const float a = (float) time * 0.6f + (float) i;
            const float rr = (16.0f + 8.0f * prox) * (0.6f + 0.4f * std::sin (a * 1.3f));
            const auto q = p + juce::Point<float> (std::sin (a) * 7.0f, std::cos (a * 0.8f) * 5.0f);
            g.setColour (juce::Colours::black.withAlpha (0.18f + 0.1f * prox));
            g.fillEllipse (q.x - rr, q.y - rr, rr * 2.0f, rr * 2.0f);
        }
        glow (g, p, 26.0f + 20.0f * lvl, skc::rust, 0.12f + 0.35f * lvl);
        const float eye = 0.25f + 0.75f * juce::jmax (lvl, prox * 0.6f);
        g.setColour (skc::rust.brighter (0.3f).withAlpha (eye));
        g.fillEllipse (p.x - 5.0f, p.y - 2.0f, 3.0f, 2.2f);
        g.fillEllipse (p.x + 2.0f, p.y - 2.0f, 3.0f, 2.2f);
    }

    // reverse ghosts: a phrase coming back backwards, a wisp gathering itself
    if (haveView)
        for (int i = 0; i < Dsp::NR; ++i)
        {
            const float lvl = view.revLevel[(size_t) i];
            if (lvl < 0.01f) continue;
            const auto p = toScreen (view.revX[(size_t) i], view.revY[(size_t) i]);
            glow (g, p, 10.0f + 26.0f * lvl, skc::steel, 0.15f + 0.45f * lvl);
            juce::Path spiral;
            for (int s = 0; s <= 24; ++s)
            {
                const float u = (float) s / 24.0f;
                const float a = u * 9.0f - (float) time * 2.5f;
                const float rr = (1.0f - u) * (8.0f + 18.0f * lvl);
                const auto q = p + juce::Point<float> (std::sin (a) * rr, std::cos (a) * rr * 0.7f);
                if (s == 0) spiral.startNewSubPath (q); else spiral.lineTo (q);
            }
            g.setColour (skc::steel.withAlpha (0.25f + 0.6f * lvl));
            g.strokePath (spiral, juce::PathStrokeType (1.2f));
        }

    // the wail: a pale shape drifting high above the room
    if (haveView && param (pWail) > 0.5f)
    {
        const auto p = toScreen (view.wailX, view.wailY) + juce::Point<float> (0.0f, std::sin ((float) time * 0.9f) * 4.0f);
        const float lvl = view.wailLevel;
        glow (g, p, 14.0f + 26.0f * lvl, skc::text, 0.08f + 0.3f * lvl);
        juce::Path ghost;
        const float w = 9.0f, h = 15.0f;
        ghost.startNewSubPath (p.x - w, p.y + h * 0.6f);
        ghost.lineTo (p.x - w, p.y - h * 0.2f);
        ghost.quadraticTo (p.x - w, p.y - h, p.x, p.y - h);
        ghost.quadraticTo (p.x + w, p.y - h, p.x + w, p.y - h * 0.2f);
        ghost.lineTo (p.x + w, p.y + h * 0.6f);
        for (int k = 0; k < 4; ++k)   // ragged hem
        {
            const float x0 = p.x + w - (float) (k + 1) * (2.0f * w / 4.0f);
            const float wob = std::sin ((float) time * 3.0f + (float) k) * 2.0f;
            ghost.quadraticTo (x0 + w / 4.0f, p.y + h * 0.3f + wob, x0, p.y + h * 0.6f + wob);
        }
        ghost.closeSubPath();
        g.setColour (skc::text.withAlpha (0.12f + 0.5f * lvl));
        g.fillPath (ghost);
        g.setColour (skc::mapBg.withAlpha (0.8f));
        g.fillEllipse (p.x - 4.5f, p.y - 8.0f, 2.6f, 4.0f);
        g.fillEllipse (p.x + 1.9f, p.y - 8.0f, 2.6f, 4.0f);
        g.fillEllipse (p.x - 2.0f, p.y - 1.0f + 2.0f * lvl, 4.0f, 3.0f + 5.0f * lvl);   // the open mouth
    }

    // the source you placed
    {
        const auto s = toScreen (view.srcX, view.srcY);
        glow (g, s, 12.0f + 22.0f * inNow, skc::spark, 0.35f + 0.5f * inNow);
        g.setColour (skc::spark);
        g.fillEllipse (s.x - 4.0f, s.y - 4.0f, 8.0f, 8.0f);
        g.setColour (skc::text);
        g.setFont (skc::sans (9.0f, true));
        g.drawText ("SOUND", juce::Rectangle<float> (s.x - 30.0f, s.y - 18.0f, 60.0f, 11.0f), juce::Justification::centred, false);
        g.setColour (skc::text.withAlpha (0.25f));
        const float dash[] = { 3.0f, 4.0f };
        g.drawDashedLine (juce::Line<float> (c, s), dash, 2, 1.0f);
    }

    drawListener (g, c);

    legend (g, { 12.0f, 12.0f }, { { skc::brass, 3.0f, false, kSpaces[juce::jlimit (0, 5, view.space)] },
                                   { skc::text, 2.0f, false, "Whispers" }, { skc::rust, 3.0f, false, "Presence" },
                                   { skc::steel, 2.5f, false, "Reverse" } });
    infoBox (g, { b.getRight() - 200.0f, 12.0f, 188.0f, 24.0f }, "Drag to place the sound");
    endClip (g);
}

void HauntMap::moveSource (juce::Point<float> p)
{
    const auto c = centre();
    const float k = pxPerMetre();
    const float xm = (p.x - c.x) / k, ym = (c.y - p.y) / k;
    dragSet (pSrcDist, juce::jlimit (0.5f, 30.0f, std::hypot (xm, ym)));
    dragSet (pSrcAngle, std::atan2 (xm, ym) * 180.0f / juce::MathConstants<float>::pi);
}

void HauntMap::mouseDown (const juce::MouseEvent& e) { dragBegin (pSrcDist, pSrcAngle); moveSource (e.position); }
void HauntMap::mouseDrag (const juce::MouseEvent& e) { moveSource (e.position); }
void HauntMap::mouseUp (const juce::MouseEvent&) { dragEnd(); }
void HauntMap::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pSrcDist, pSrcAngle }); }

//==============================================================================
HauntEditor::HauntEditor (HauntProcessor& p)
    : Editor (p, { "", "Haunt", "one sound, summoned into a haunted place",
                   "HAUNT", "EERIE LIVING SPACES", { "SPACE", "ECHOES", "PRESENCE", "OUTPUT" }, sk::ui::Emblem::ghost }),
      map (p)
{
    setMap (map);

    knob (pEchoes);
    knob (pWhispers);
    knob (pPresence);
    knob (pUnrest);

    heading (0, "THE PLACE");
    choices (0, pSpace, 3);
    row (0, pSize);
    row (0, pDecay);
    row (0, pDarkness);
    row (0, pDrips);
    heading (0, "THE SOUND");
    row (0, pSrcDist);
    row (0, pSrcAngle);

    // (Echoes, Whispers, Presence and Unrest live on the big knobs only)
    heading (1, "ANSWERS");
    row (1, pEchoTime);
    row (1, pDrift);
    row (1, pEchoFb);
    heading (1, "WHISPERS");
    row (1, pWhisperDelay);

    heading (2, "THE PRESENCE");
    row (2, pPresenceSpeed);
    row (2, pApproach);
    row (2, pPresPitch);
    heading (2, "GHOSTS");
    row (2, pReverse);
    row (2, pWail);

    heading (3, "WEATHER (OPTIONAL BED)");
    row (3, pWeather, "Amount");
    row (3, pWeatherWind);
    row (3, pWeatherRain);
    row (3, pWeatherThunder);
    button (3, "STRIKE", [this] { proc.sendCommand (cmdStrike); });
    heading (3, "MIX");
    row (3, pDirect);
    row (3, pRoom);
    row (3, pCeiling);
    heading (3, "SPIRITS");
    button (3, "STIR THE SPIRITS (RESEED)", [this] { proc.reroll(); });

    outputSection (3);

    finish();
}

void HauntEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("DIRECT");  values.add (fmt (pDirect));
    labels.add ("ROOM");    values.add (fmt (pRoom));
    labels.add ("CEILING"); values.add (fmt (pCeiling));
    rightLabel = "THE PLACE";
    rightValue = fmt (pSpace);
}
