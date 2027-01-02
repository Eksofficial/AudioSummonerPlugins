#include "ShadeEditor.h"

using namespace shd;

namespace
{
    // the screen and the keys keep these in both looks
    const juce::Colour kNight (0xff101318), kGrid (0xff262c36), kEdge (0xff3c424d), kMist (0xff8fd3c4), kPale (0xffe4e2da),
                       kFaint (0xff7d8491), kEmber (0xffe8683f), kGold (0xffd9b46a), kViolet (0xffa892c8), kBlue (0xff7fa8d8);

    const char* const kAbout =
        "Shade is always listening. Press GRAB and it keeps the last few seconds of what came in, then works out what was in them:\n\n"
        "NOTES: one line at a time, with its bends and volume shape.   CHORDS: several notes at once.\n"
        "DRUMS: kick, snare and other hits.   EFFECT: for sounds with no note, how they move: bend, level, lows, mids, highs, grit, width.\n"
        "MIDI IN: the keys you played into Shade, exactly.\n\n"
        "MIDI keys then play the grab: cut into slices (from note 36), repitched (middle C is as it was), or as the ghost, Shade's own replay "
        "of what it heard. Drag out the MIDI, the audio or the ghost.\n\n"
        "Drop a sound on the window to read it as if you had just grabbed it, or a MIDI file to play it (with its pitch bend and CC11). "
        "In EFFECT, SOUND picks what the movement is played on.";

    void shadePalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff1b1e24);
        P.panel = juce::Colour (0xff15181e);
        P.line = kEdge;
        P.ink = kPale;
        P.dim = juce::Colour (0xff949aa6);
        P.accent = kMist;
        P.accent2 = juce::Colour (0xffeae6da);
        P.glow = juce::Colour (0xff4fb3a2);
       #ifdef SK_GRIMOIRE
        sk::rite::grimoirePalette (P.accent, P.glow);
       #endif
    }

    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        // a shape and its two echoes
        const float d = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
        const auto m = r.getCentre();
        for (int i = 2; i >= 0; --i)
        {
            const float x = m.x + (float) (i - 1) * d * 0.45f;
            juce::Path p;
            p.startNewSubPath (x - d * 0.42f, m.y + d * 0.7f);
            p.lineTo (x - d * 0.42f, m.y - d * 0.15f);
            p.cubicTo (x - d * 0.42f, m.y - d * 0.95f, x + d * 0.42f, m.y - d * 0.95f, x + d * 0.42f, m.y - d * 0.15f);
            p.lineTo (x + d * 0.42f, m.y + d * 0.7f);
            g.setColour (c.withMultipliedAlpha (i == 0 ? 1.0f : i == 1 ? 0.6f : 0.3f));
            g.strokePath (p, juce::PathStrokeType (1.4f));
        }
    }

    sk::rite::Spec shadeSpec()
    {
        auto s = sk::rite::wide::spec ("Shade", kAbout, drawMark);
        s.sub = "it keeps what you just played";
        return s;
    }

    void label (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Colour c, juce::Justification j = juce::Justification::centredLeft, float size = 10.0f)
    {
        g.setColour (c);
        g.setFont (sk::rite::mono (size, 0.0f));
        g.drawText (t, r, j, false);
    }
}

juce::AudioProcessorEditor* ShadeTraits::createEditor (sk::SkProcessorBase& p)
{
    shadePalette();
    return sk::rite::makeEditor<ShadeEditor> (static_cast<ShadeProcessor&> (p));
}

//==============================================================================
void ShadeScreen::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (kNight); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (kEdge); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    r.reduce (10.0f, 8.0f);
    const auto& v = seen.view;
    const bool has = v.takeLen > 0 || ! seen.score.empty();

    auto head = r.removeFromTop (14.0f);
    const int read = (int) std::lround (typed.getParam (pRead));
    juce::String left = v.copying ? "GRABBING" : seen.working ? "LISTENING TO THE GRAB" : ! has ? "ALWAYS LISTENING" : "THE GRAB";
    if (has && ! v.copying && ! seen.working)
    {
        left << "  " << juce::String (seen.score.length > 0.0f ? seen.score.length : seen.waveSeconds, 1) << " s";
        if (seen.score.read == rDrums) left << "  ·  " << (int) seen.score.drums.size() << " hits";
        else if (seen.score.read != rEffect) left << "  ·  " << (int) seen.score.notes.size() << (seen.score.notes.size() == 1 ? " note" : " notes");
    }
    label (g, left, head, kMist, juce::Justification::centredLeft, 10.5f);
    if (! has)
    {
        drawLive (g, r.reduced (0.0f, 10.0f), true);
        label (g, read == rMidiIn ? "Play some keys, then press GRAB." : "Play something, then press GRAB to keep it.",
               r.removeFromBottom (18.0f), kFaint, juce::Justification::centred, 11.0f);
        return;
    }
    drawLive (g, r.removeFromBottom (22.0f), false);
    r.removeFromBottom (6.0f);
    r.removeFromTop (4.0f);
    drawWave (g, r.removeFromTop (46.0f));
    r.removeFromTop (6.0f);
    if (seen.score.empty())
    {
        label (g, seen.working || v.copying ? "..." : "Nothing of that kind was heard. Try another READ AS, or a higher SENSITIVITY.", r, kFaint, juce::Justification::centred, 11.0f);
        return;
    }
    if (seen.score.read == rEffect) drawMovement (g, r);
    else if (seen.score.read == rDrums) drawDrums (g, r);
    else drawNotes (g, r);
}

// the last 30 s of input, with the reach of GRAB lit
void ShadeScreen::drawLive (juce::Graphics& g, juce::Rectangle<float> r, bool big)
{
    const float last = kLastSeconds[juce::jlimit (0, 4, (int) std::lround (typed.getParam (pLast)))];
    const float lit = r.getWidth() * last / 30.0f;
    g.setColour (kMist.withAlpha (0.09f)); g.fillRect (r.withLeft (r.getRight() - lit));
    g.setColour (kMist.withAlpha (0.4f)); g.fillRect (r.getRight() - lit, r.getY(), 1.0f, r.getHeight());
    const int n = Dsp::kHist;
    const float w = r.getWidth() / (float) n, cy = r.getCentreY();
    for (int i = 0; i < n; ++i)
    {
        const float h = juce::jmax (0.5f, std::sqrt (juce::jlimit (0.0f, 1.0f, seen.view.hist[i])) * r.getHeight() * 0.48f);
        g.setColour (i * w >= r.getWidth() - lit ? kMist : kFaint.withAlpha (0.6f));
        g.fillRect (r.getX() + i * w, cy - h, juce::jmax (1.0f, w - 0.6f), h * 2.0f);
    }
    if (! big) label (g, "NOW", r.withTrimmedRight (2.0f).withHeight (10.0f), kPale.withAlpha (0.7f), juce::Justification::centredRight, 8.5f);
}

void ShadeScreen::drawHead (juce::Graphics& g, juce::Rectangle<float> r, float at, float length)
{
    if (at < 0.0f || length <= 0.0f || at > length) return;
    g.setColour (kPale);
    g.fillRect (r.getX() + r.getWidth() * at / length, r.getY(), 1.2f, r.getHeight());
}

void ShadeScreen::drawWave (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (kGrid.withAlpha (0.5f)); g.fillRect (r);
    if (! seen.wave.empty())
    {
        const float w = r.getWidth() / (float) seen.wave.size(), cy = r.getCentreY();
        float top = 0.05f;
        for (float x : seen.wave) top = juce::jmax (top, x);
        g.setColour (kPale.withAlpha (0.75f));
        for (size_t i = 0; i < seen.wave.size(); ++i)
        {
            const float h = juce::jmax (0.4f, seen.wave[i] / top * r.getHeight() * 0.48f);
            g.fillRect (r.getX() + (float) i * w, cy - h, juce::jmax (1.0f, w - 0.4f), h * 2.0f);
        }
    }
    else label (g, "MIDI only: there is no audio", r, kFaint, juce::Justification::centred);
    const float len = seen.waveSeconds > 0.0f ? seen.waveSeconds : seen.score.length;
    if (len <= 0.0f) return;
    for (size_t i = 0; i < seen.score.slices.size(); ++i)
    {
        const float x = r.getX() + r.getWidth() * (float) seen.score.slices[i].start / len;
        const bool lit = (seen.view.lit >> i) & 1u;
        if (lit)
        {
            g.setColour (kEmber.withAlpha (0.25f));
            g.fillRect (juce::Rectangle<float> (x, r.getY(), r.getWidth() * (float) (seen.score.slices[i].end - seen.score.slices[i].start) / len, r.getHeight()));
        }
        g.setColour (kGold.withAlpha (0.8f)); g.fillRect (x, r.getY(), 1.0f, r.getHeight());
        label (g, juce::String ((int) i + 1), { x + 2.0f, r.getY(), 18.0f, 10.0f }, kGold, juce::Justification::centredLeft, 8.5f);
    }
    drawHead (g, r, seen.view.playAt, len);
}

void ShadeScreen::drawNotes (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& s = seen.score;
    const bool lanes = s.read == rNotes && ! s.vol.empty();
    const float length = juce::jmax (0.1f, juce::jmax (s.length, s.duration()));
    auto volume = lanes ? r.removeFromBottom (34.0f) : juce::Rectangle<float>();
    if (lanes) r.removeFromBottom (4.0f);
    r.removeFromLeft (0.0f);
    int lo = 127, hi = 0;
    for (const auto& n : s.played) { lo = juce::jmin (lo, n.midi); hi = juce::jmax (hi, n.midi); }
    lo -= 2; hi += 2;
    while (hi - lo < 12) { --lo; if (hi - lo < 12) ++hi; }
    const float row = r.getHeight() / (float) (hi - lo + 1);
    for (int m = lo; m <= hi; ++m)
    {
        const float y = r.getBottom() - (float) (m - lo + 1) * row;
        if (juce::MidiMessage::isMidiNoteBlack (m)) { g.setColour (kGrid.withAlpha (0.35f)); g.fillRect (r.getX(), y, r.getWidth(), row); }
        if (m % 12 == 0) { g.setColour (kGrid); g.fillRect (r.getX(), y + row - 1.0f, r.getWidth(), 1.0f); label (g, juce::MidiMessage::getMidiNoteName (m, true, true, 4), { r.getX() + 2.0f, y - 4.0f, 30.0f, row + 4.0f }, kFaint, juce::Justification::bottomLeft, 8.5f); }
    }
    const bool bendOn = typed.getParam (pBend) > 0.5f, volOn = typed.getParam (pVol) > 0.5f;
    for (const auto& n : s.played)
    {
        const float x = r.getX() + r.getWidth() * n.start / length, w = juce::jmax (2.0f, r.getWidth() * (n.end - n.start) / length - 1.0f);
        const float y = r.getBottom() - (float) (n.midi - lo + 1) * row;
        g.setColour (kMist.withAlpha (0.25f + 0.6f * (float) n.vel / 127.0f));
        g.fillRoundedRectangle (x, y, w, juce::jmax (3.0f, row), 2.0f);
        if (s.read == rNotes && ! s.bend.empty())
        {
            juce::Path p;
            const int steps = juce::jmax (2, (int) (w / 2.0f));
            for (int i = 0; i <= steps; ++i)
            {
                const float u = (float) i / (float) steps, t = n.src + u * (n.end - n.start) * 0.995f;
                const float yy = y + row * 0.5f - s.laneAt (s.bend, t) * row;
                if (i == 0) p.startNewSubPath (x + u * w, yy); else p.lineTo (x + u * w, yy);
            }
            g.setColour (bendOn ? kEmber : kFaint.withAlpha (0.5f));
            g.strokePath (p, juce::PathStrokeType (1.6f));
        }
    }
    if (lanes)
    {
        g.setColour (kGrid.withAlpha (0.4f)); g.fillRect (volume);
        juce::Path p;
        p.startNewSubPath (volume.getX(), volume.getBottom());
        for (const auto& n : s.played)
        {
            const float x = volume.getX() + volume.getWidth() * n.start / length, w = volume.getWidth() * (n.end - n.start) / length;
            const int steps = juce::jmax (2, (int) (w / 2.0f));
            p.lineTo (x, volume.getBottom());
            for (int i = 0; i <= steps; ++i) { const float u = (float) i / (float) steps; p.lineTo (x + u * w, volume.getBottom() - s.laneAt (s.vol, n.src + u * (n.end - n.start)) * (volume.getHeight() - 2.0f)); }
            p.lineTo (x + w, volume.getBottom());
        }
        p.lineTo (volume.getRight(), volume.getBottom());
        p.closeSubPath();
        g.setColour ((volOn ? kGold : kFaint).withAlpha (0.55f)); g.fillPath (p);
        label (g, "VOLUME", volume.reduced (3.0f, 1.0f), kPale.withAlpha (0.6f), juce::Justification::topRight, 8.5f);
        label (g, "BEND", r.reduced (3.0f, 1.0f), kEmber.withAlpha (0.9f), juce::Justification::topRight, 8.5f);
    }
    drawHead (g, r.withBottom (lanes ? volume.getBottom() : r.getBottom()), seen.view.ghostAt, length);
}

void ShadeScreen::drawDrums (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& s = seen.score;
    const float length = juce::jmax (0.1f, juce::jmax (s.length, s.duration()));
    static const char* names[3] = { "KICK", "SNARE", "OTHER" };
    const juce::Colour cols[3] = { kEmber, kPale, kGold };
    const float row = r.getHeight() / 3.0f;
    for (int k = 0; k < 3; ++k)
    {
        auto lane = juce::Rectangle<float> (r.getX(), r.getY() + row * (float) (2 - k), r.getWidth(), row - 3.0f);
        g.setColour (kGrid.withAlpha (0.4f)); g.fillRect (lane);
        label (g, names[k], lane.reduced (4.0f, 0.0f), kFaint, juce::Justification::centredRight, 9.0f);
        for (const auto& d : s.drums)
            if (d.midi == k)
            {
                const float x = lane.getX() + lane.getWidth() * d.start / length;
                g.setColour (cols[k].withAlpha (0.35f + 0.65f * (float) d.vel / 127.0f));
                g.fillRoundedRectangle (x, lane.getY() + 4.0f, 6.0f, lane.getHeight() - 8.0f, 2.0f);
            }
    }
    drawHead (g, r, seen.view.ghostAt, length);
}

void ShadeScreen::drawMovement (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& s = seen.score;
    const int n = s.move.size();
    auto legend = r.removeFromBottom (12.0f);
    float top = -200.0f, reach = 2.0f;
    for (float v : s.move.c[Movement::level]) top = juce::jmax (top, v);
    for (float v : s.move.c[Movement::bend]) reach = juce::jmax (reach, std::abs (v) * 1.15f);
    g.setColour (kGrid.withAlpha (0.4f)); g.fillRect (r);
    g.setColour (kGrid); g.fillRect (r.getX(), r.getCentreY(), r.getWidth(), 1.0f);
    const int points = juce::jlimit (2, 420, n);
    auto path = [&] (int c, auto&& toY)
    {
        juce::Path p;
        for (int i = 0; i < points; ++i)
        {
            const int k = i * (n - 1) / (points - 1);
            const float x = r.getX() + r.getWidth() * (float) i / (float) (points - 1);
            const float y = toY (s.move.c[(size_t) c][(size_t) k]);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        return p;
    };
    auto unit = [&] (float v) { return r.getBottom() - juce::jlimit (0.0f, 1.0f, v) * (r.getHeight() - 2.0f); };
    {
        auto p = path (Movement::level, [&] (float v) { return unit ((v - top + 48.0f) / 48.0f); });
        p.lineTo (r.getRight(), r.getBottom()); p.lineTo (r.getX(), r.getBottom()); p.closeSubPath();
        g.setColour (kGold.withAlpha (typed.getParam (pVol) > 0.5f ? 0.2f : 0.08f)); g.fillPath (p);
    }
    const juce::Colour cols[5] = { kBlue.withAlpha (0.85f), kViolet.withAlpha (0.85f), kPale.withAlpha (0.65f), kFaint.withAlpha (0.45f), kMist.withAlpha (0.6f) };
    const int which[5] = { Movement::low, Movement::mid, Movement::high, Movement::grit, Movement::width };
    for (int k = 0; k < 5; ++k)
    {
        g.setColour (cols[k]);
        g.strokePath (path (which[k], [&] (float v) { return unit (which[k] == Movement::grit ? v / 0.4f : v); }), juce::PathStrokeType (1.0f));
    }
    g.setColour (typed.getParam (pBend) > 0.5f ? kEmber : kFaint.withAlpha (0.5f));
    g.strokePath (path (Movement::bend, [&] (float v) { return r.getCentreY() - v / reach * r.getHeight() * 0.5f; }), juce::PathStrokeType (2.2f));
    label (g, "+" + juce::String (juce::roundToInt (reach)) + " st", r.reduced (3.0f, 1.0f), kEmber, juce::Justification::topLeft, 8.5f);
    label (g, "-" + juce::String (juce::roundToInt (reach)) + " st", r.reduced (3.0f, 1.0f), kEmber, juce::Justification::bottomLeft, 8.5f);
    static const char* names[7] = { "BEND", "LEVEL", "LOWS", "MIDS", "HIGHS", "GRIT", "WIDTH" };
    const juce::Colour key[7] = { kEmber, kGold, kBlue, kViolet, kPale, kFaint, kMist };
    for (int i = 0; i < 7; ++i)
    {
        const float x = legend.getX() + (float) i * 70.0f;
        g.setColour (key[i]); g.fillRect (x, legend.getCentreY() - 1.0f, 12.0f, 3.0f);
        label (g, names[i], { x + 16.0f, legend.getY(), 52.0f, legend.getHeight() }, kFaint, juce::Justification::centredLeft, 8.5f);
    }
    drawHead (g, r, seen.view.ghostAt, s.length);
}

//==============================================================================
void ShadeKeys::paint (juce::Graphics& g)
{
    const float w = (float) getWidth() / 16.0f;
    const int have = seen.score.take == seen.view.take && seen.view.takeLen > 0 ? (int) seen.score.slices.size() : 0;
    for (int i = 0; i < 16; ++i)
    {
        const auto r = juce::Rectangle<float> ((float) i * w, 0.0f, w, (float) getHeight()).reduced (3.0f, 1.0f);
        const bool there = i < have, lit = ((seen.view.lit >> i) & 1u) != 0 || held == i;
        g.setColour (lit ? kEmber : there ? juce::Colour (0xff232a34) : kNight); g.fillRoundedRectangle (r, 4.0f);
        g.setColour (lit ? kEmber.brighter (0.3f) : there ? kMist : kEdge); g.drawRoundedRectangle (r, 4.0f, there ? 1.4f : 1.0f);
        label (g, juce::String (i + 1), r.withTrimmedBottom (r.getHeight() * 0.42f), lit ? kNight : there ? kPale : kFaint, juce::Justification::centred, 11.0f);
        label (g, juce::MidiMessage::getMidiNoteName (36 + i, true, true, 4), r.withTrimmedTop (r.getHeight() * 0.54f), lit ? kNight : kFaint, juce::Justification::centred, 8.0f);
    }
}

void ShadeKeys::mouseDown (const juce::MouseEvent& e)
{
    const int i = juce::jlimit (0, 15, e.x * 16 / juce::jmax (1, getWidth()));
    held = i;
    typed.postEvent (Dsp::evSlice, (float) i, 1.0f);
    repaint();
}

void ShadeKeys::mouseUp (const juce::MouseEvent&)
{
    if (held >= 0) typed.postEvent (Dsp::evSlice, (float) held, 0.0f);
    held = -1;
    repaint();
}

void ShadeGrab::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (1.5f).translated (0.0f, down ? 1.0f : 0.0f);
    const bool busy = seen.view.copying || seen.working;
    g.setColour (kEmber.withAlpha (down ? 1.0f : over ? 0.95f : 0.86f)); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (kEmber.brighter (0.5f)); g.drawRoundedRectangle (r, 6.0f, 1.4f);
    const juce::Point<float> c (r.getX() + 20.0f, r.getCentreY());
    g.setColour (kNight); g.drawEllipse (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f, 2.0f);
    if (busy)
    {
        const float a = (float) (juce::Time::getMillisecondCounter() % 900) / 900.0f * juce::MathConstants<float>::twoPi;
        juce::Path p; p.addCentredArc (c.x, c.y, 4.5f, 4.5f, a, 0.0f, 4.2f, true);
        g.strokePath (p, juce::PathStrokeType (2.0f));
    }
    else g.fillEllipse (c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f);
    g.setFont (sk::rite::cinzel (15.0f).withExtraKerningFactor (0.18f));
    g.drawText ("GRAB", r.withTrimmedLeft (30.0f), juce::Justification::centred, false);
}

//==============================================================================
ShadeEditor::ShadeEditor (ShadeProcessor& p)
    : sk::rite::wide::Window (p, shadeSpec()), typed (p), screen (p, seen), keys (p, seen), grab (seen)
{
    at (heads[0], { 22, 76, 66, 24 });
    choice (pRead, { 92, 76, 376, 24 }, true);
    at (heads[1], { 486, 76, 80, 24 });
    choice (pKeys, { 570, 76, 290, 24 }, false);
    at (heads[2], { 22, 108, 70, 24 });
    choice (pLast, { 92, 108, 376, 24 }, false);
    at (heads[3], { 486, 108, 80, 24 });
    choice (pQuant, { 570, 108, 290, 24 }, false);

    at (screen, { 20, 140, 840, 264 });
    screen.setTooltip ("Drop a sound here to read it as if you had just grabbed it, or a MIDI file to play it.");
    at (keys, { 20, 409, 840, 34 });
    keys.setTooltip ("The slices of the grab, as MIDI notes 36 up play them.");

    plateAt ({ 20, 447, 840, 80 }, {});
    const std::pair<int, const char*> dials[] = { { pSense, "Sense" }, { pTune, "Tune" }, { pTone, "Tone" }, { pAttack, "Attack" }, { pRelease, "Release" }, { pLevel, "Level" } };
    for (int i = 0; i < 6; ++i) dial (dials[i].first, dials[i].second, 64 + i * 74, 445, 70);
    flip ("BEND LANE", pBend, { 500, 455, 170, 28 });
    flip ("VOLUME LANE", pVol, { 678, 455, 170, 28 });
    flip ("INPUT THROUGH", pThru, { 500, 491, 170, 28 });
    flip ("MIDI OUT", pMidiOut, { 678, 491, 170, 28 });

    at (grab, { 20, 531, 136, 36 });
    grab.setTooltip ("Keep the last few seconds of what came in (REACH says how many).");
    grab.onClick = [this] { typed.postEvent (Dsp::evGrab); seen.view.copying = true; repaint(); };
    hearKey = key ("HEAR", { 162, 531, 70, 36 }, [this] { typed.postEvent (Dsp::evHear, seen.view.hearing ? 0.0f : 1.0f); }, "Play the grab as it is.");
    ghostKey = key ("GHOST", { 236, 531, 78, 36 }, [this] { typed.postEvent (Dsp::evGhost, seen.view.ghosting ? 0.0f : 1.0f); }, "Play Shade's replay of what it heard (MIDI goes out with it).");
    loadKey = key ("LOAD", { 318, 531, 70, 36 }, [this] { browse (false); }, "Open a sound (read as if you had just grabbed it) or a MIDI file.");
    bodyKey = key ("SOUND", { 392, 531, 78, 36 }, [this]
    {
        if (seen.view.bodyLen <= 0) { browse (true); return; }
        sk::rite::openList (*bodyKey, { "Another sound...", "Back to the built-in sound" }, -1, [this] (int i)
        {
            if (i == 0) browse (true);
            else { sk::render::setMemorySlot (typed, Dsp::kBodySlot, {}, 48000.0, 0.0f); typed.state->state.setProperty ("body", "", nullptr); }
        });
    }, "What EFFECT plays the movement on: a sound of your own, or a built-in one.");

    at (midiChip, { 478, 531, 122, 36 });
    at (audioChip, { 606, 531, 122, 36 });
    at (ghostChip, { 734, 531, 126, 36 });
    midiChip.readyText = "Drag MIDI";
    audioChip.readyText = "Drag audio";
    ghostChip.readyText = "Render ghost";
    ghostChip.busyText = "Rendering";
    auto one = [o = out] (juce::File Out::* f) { std::lock_guard<std::mutex> l (o->m); const auto& x = (*o).*f; return x.existsAsFile() ? std::vector<juce::File> { x } : std::vector<juce::File>(); };
    midiChip.files = [one] { return one (&Out::midi); };
    audioChip.files = [one] { return one (&Out::audio); };
    ghostChip.files = [one] { return one (&Out::ghost); };
    midiChip.onDragged = [o = out] (const std::vector<juce::File>& f) { std::lock_guard<std::mutex> l (o->m); for (auto& q : f) o->dragged.addIfNotAlreadyThere (q.getFullPathName()); };
    audioChip.onDragged = midiChip.onDragged;
    ghostChip.onDragged = midiChip.onDragged;
    ghostChip.busy = [this] { return painter.busy(); };
    ghostChip.onClick = [this] { renderGhost(); };
    midiChip.setTooltip ("Drag what was heard into your project as MIDI, with its bends and automation. Right-click to save a copy.");
    audioChip.setTooltip ("Drag the grab into your project as audio. Right-click to save a copy.");
    ghostChip.setTooltip ("Click to render Shade's replay, then drag it into your project.");

    // set once
    setting (p.lfeParam(), "LFE send");
    outputSettings();
   #ifdef SK_GRIMOIRE
    enableLightMode ([] { shadePalette(); });
   #endif
    finish();
    ticker.tick = [this] { animate(); };
    ticker.startTimerHz (30);
}

ShadeEditor::~ShadeEditor()
{
    ticker.stopTimer();
    analyst.stop();
    painter.stop();
    std::lock_guard<std::mutex> l (out->m);
    for (auto& f : out->written) if (! out->dragged.contains (f)) juce::File (f).deleteFile();
}

void ShadeEditor::animate()
{
    typed.copyView (seen.view);
    seen.working = analyst.busy();
    screen.repaint();
    keys.repaint();
    grab.repaint();
}

GhostSettings ShadeEditor::ghostSettings() const
{
    GhostSettings g;
    g.transpose = typed.getParam (pTune);
    g.tone = typed.getParam (pTone) / 100.0f;
    g.bendLane = typed.getParam (pBend) > 0.5f;
    g.volLane = typed.getParam (pVol) > 0.5f;
    return g;
}

juce::uint64 ShadeEditor::ghostHash() const
{
    juce::uint64 h = 1469598103934665603ULL;
    auto mix = [&h] (juce::uint64 v) { h = (h ^ v) * 1099511628211ULL; };
    for (int i : { pQuant, pBend, pVol, pTune, pTone }) mix ((juce::uint64) juce::roundToInt (typed.getParam (i) * 10.0f) + 10000);
    mix (seen.score.take); mix ((juce::uint64) seen.score.read); mix ((juce::uint64) seen.score.sense);
    mix ((juce::uint64) seen.view.bodyLen); mix ((juce::uint64) typed.memoryLoads.load());
    return h;
}

void ShadeEditor::look()
{
    const auto& v = seen.view;
    const int read = juce::jlimit (0, (int) kReads - 1, juce::roundToInt (typed.getParam (pRead)));
    if (awaited != 0) { if (v.take < awaited) return; awaited = 0; }
    const int sense = juce::roundToInt (typed.getParam (pSense));
    if (v.take == 0 || v.copying || sk::rite::wide::mouseHeld()) return;
    const bool fresh = v.scoreTake != v.take || v.scoreRead != read || (read != rMidiIn && v.scoreSense != sense);
    const bool can = read == rMidiIn ? v.keysTake == v.take : v.takeLen > 0;
    const auto want = ((juce::uint64) v.take << 16) | ((juce::uint64) read << 8) | (juce::uint64) (sense + 1);
    if (! fresh || ! can || want == asked) return;
    asked = want;

    auto take = std::make_shared<Take>();
    take->sr = v.sr;
    take->keys.assign (v.keys, v.keys + v.nKeys);
    take->keysLength = v.keysLength;
    if (read != rMidiIn)
    {
        std::vector<float> audio, meta;
        if (! typed.readMemory (audio, meta) || meta.size() < 8) { asked = 0; return; }
        const size_t nl = (size_t) juce::jmax (0.0f, meta[2]), nr = (size_t) juce::jmax (0.0f, meta[5]);
        if (nl == 0 || nl + nr > audio.size()) { asked = 0; return; }
        take->L.assign (audio.begin(), audio.begin() + (long) nl);
        take->R.assign (audio.begin() + (long) nl, audio.begin() + (long) (nl + nr));
    }
    const float bpm = (float) typed.hostBpm.load();
    const unsigned id = v.take;
    analyst.request ([take, read, sense, bpm, id, o = out] (juce::File&, const std::atomic<bool>& cancel)
    {
        auto s = readTake (*take, read, sense, bpm, id, &cancel);
        if (cancel.load()) return false;
        std::lock_guard<std::mutex> l (o->m);
        o->score = std::move (s);
        o->ready = true;
        return false;
    });
}

void ShadeEditor::readWave()
{
    const auto& v = seen.view;
    if (v.copying || (v.take == waveTake && v.takeLen == waveLen)) return;
    waveTake = v.take; waveLen = v.takeLen;
    seen.wave.clear(); seen.waveSeconds = 0.0f;
    if (v.takeLen <= 0) { std::lock_guard<std::mutex> l (out->m); out->audio = juce::File(); return; }
    std::vector<float> audio, meta;
    if (! typed.readMemory (audio, meta) || meta.size() < 8) { waveLen = -1; return; }
    const size_t n = (size_t) juce::jmax (0.0f, meta[2]);
    if (n == 0 || n > audio.size()) { waveLen = -1; return; }
    seen.wave.assign (412, 0.0f);
    for (size_t i = 0; i < n; ++i) { auto& b = seen.wave[i * seen.wave.size() / n]; b = juce::jmax (b, std::abs (audio[i])); }
    seen.waveSeconds = (float) n / juce::jmax (1.0f, meta[0]);
    writeAudio();
}

void ShadeEditor::writeAudio()
{
    std::vector<float> audio, meta;
    if (! typed.readMemory (audio, meta) || meta.size() < 8) return;
    const size_t nl = (size_t) juce::jmax (0.0f, meta[2]), nr = (size_t) juce::jmax (0.0f, meta[5]);
    if (nl == 0 || nl + nr > audio.size()) return;
    const std::vector<float> L (audio.begin(), audio.begin() + (long) nl), R (audio.begin() + (long) nl, audio.begin() + (long) (nl + nr));
    const auto f = sk::render::renderFolder ("Shade").getNonexistentChildFile ("Shade grab", ".wav", false);
    if (! sk::render::writeWav (f, L, R, meta[0])) return;
    std::lock_guard<std::mutex> l (out->m);
    out->replace (out->audio, f);
}

void ShadeEditor::writeMidi()
{
    if (seen.score.empty()) { std::lock_guard<std::mutex> l (out->m); out->midi = juce::File(); return; }
    const auto bytes = toMidi (seen.score, ghostSettings(), seen.score.bpm);
    const auto f = sk::render::renderFolder ("Shade").getNonexistentChildFile ("Shade " + juce::String (kReadNames[seen.score.read]).toLowerCase(), ".mid", false);
    f.getParentDirectory().createDirectory();
    if (! f.replaceWithData (bytes.data(), bytes.size())) return;
    std::lock_guard<std::mutex> l (out->m);
    out->replace (out->midi, f);
}

void ShadeEditor::renderGhost()
{
    if (seen.score.empty()) { say ("Grab something first: there is nothing to replay yet."); return; }
    auto score = std::make_shared<Score> (seen.score);
    auto body = std::make_shared<std::vector<float>>();
    std::vector<float> audio, meta;
    if (score->read == rEffect && typed.readMemory (audio, meta) && meta.size() >= 11)
    {
        const size_t skip = (size_t) (juce::jmax (0.0f, meta[2]) + juce::jmax (0.0f, meta[5])), nb = (size_t) juce::jmax (0.0f, meta[8]);
        if (nb > 0 && skip + nb <= audio.size()) body->assign (audio.begin() + (long) skip, audio.begin() + (long) (skip + nb));
    }
    const auto set = ghostSettings();
    const double sr = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0;
    const float level = juce::Decibels::decibelsToGain (typed.getParam (pLevel));
    const auto hash = ghostHash();
    const auto file = sk::render::renderFolder ("Shade").getNonexistentChildFile ("Shade ghost " + juce::String (++renderNo), ".wav", false);
    painter.request ([score, body, set, sr, level, hash, file, o = out] (juce::File& made, const std::atomic<bool>& cancel)
    {
        std::vector<float> L, R;
        shd::renderGhost (*score, set, body->empty() ? nullptr : body->data(), (int) body->size(), sr, L, R);
        if (cancel.load() || L.empty()) return false;
        for (auto* ch : { &L, &R }) for (auto& x : *ch) x = juce::jlimit (-1.0f, 1.0f, x * level);
        if (! sk::render::writeWav (file, L, R, sr)) return false;
        std::lock_guard<std::mutex> l (o->m);
        o->replace (o->ghost, file);
        o->ghostHash = hash;
        made = file;
        return true;
    });
}

void ShadeEditor::browse (bool body)
{
    chooser = std::make_unique<juce::FileChooser> (body ? "A sound to play the movement on" : "A sound or MIDI file", juce::File(),
                                                   body ? "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3" : "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.mid;*.midi");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<ShadeEditor> (this), body] (const juce::FileChooser& c)
                          {
                              if (safe == nullptr || ! c.getResult().existsAsFile()) return;
                              if (body) safe->loadBody (c.getResult());
                              else if (isMidi (c.getResult().getFullPathName())) safe->loadMidi (c.getResult());
                              else safe->loadTake (c.getResult());
                          });
}

// a file in place of a grab: the first 30 s, both sides
void ShadeEditor::loadTake (const juce::File& f)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));
    if (reader == nullptr || reader->sampleRate < 1000.0 || reader->lengthInSamples < 16) { say ("That file isn't audio I can read."); return; }
    const double from = reader->sampleRate, sr = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : from;
    const int n = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (Dsp::kMaxTake * from));
    juce::AudioBuffer<float> buf (2, n);
    reader->read (&buf, 0, n, 0, true, true);
    if (reader->numChannels < 2) buf.copyFrom (1, 0, buf, 0, 0, n);
    const int m = (int) juce::jmin ((double) n * sr / from, Dsp::kMaxTake * sr);
    std::vector<float> L ((size_t) m), R ((size_t) m);
    sk::resampleSinc (buf.getReadPointer (0), n, from / sr, L.data(), m);
    sk::resampleSinc (buf.getReadPointer (1), n, from / sr, R.data(), m);
    float peak = 0.0f;
    for (int i = 0; i < m; ++i) peak = juce::jmax (peak, std::abs (L[(size_t) i]), std::abs (R[(size_t) i]));

    putTake (L, R, sr, peak, seen.view.take + 1);
    asked = 0;
    say ("Reading " + f.getFileName() + ".");
}

// a new grab in the engine's memory; the SOUND stays as it is
void ShadeEditor::putTake (const std::vector<float>& L, const std::vector<float>& R, double sr, float peak, unsigned number)
{
    std::vector<float> audio, meta, body;
    float bodyPeak = 0.0f, bodyFlag = 0.0f;
    if (typed.readLatestMemory (audio, meta) && meta.size() >= 11)
    {
        const double ratio = meta[0] > 1000.0f ? meta[0] / sr : 1.0;
        const size_t skip = (size_t) (juce::jmax (0.0f, meta[2]) + juce::jmax (0.0f, meta[5])), nb = (size_t) juce::jmax (0.0f, meta[8]);
        if (nb > 0 && skip + nb <= audio.size())
        {
            body.resize ((size_t) ((double) nb / ratio));
            sk::resampleSinc (audio.data() + skip, (int) nb, ratio, body.data(), (int) body.size());
            bodyPeak = meta[9]; bodyFlag = meta[10];
        }
    }
    std::vector<float> na (L), nm { (float) sr, (float) Dsp::kSlots, (float) L.size(), peak, (float) number, (float) R.size(), peak, (float) number, (float) body.size(), bodyPeak, bodyFlag };
    na.insert (na.end(), R.begin(), R.end());
    na.insert (na.end(), body.begin(), body.end());
    typed.loadMemory (std::move (na), std::move (nm));
}

// a MIDI file in place of a grab: nothing to listen to, its notes (or movement) are what was heard
void ShadeEditor::loadMidi (const juce::File& f)
{
    juce::FileInputStream in (f);
    juce::MidiFile file;
    if (! in.openedOk() || f.getSize() > 8 * 1024 * 1024 || ! file.readFrom (in)) { say ("That file isn't MIDI I can read."); return; }
    float bpm = (float) typed.hostBpm.load();
    {
        juce::MidiMessageSequence tempos;
        file.findAllTempoEvents (tempos);
        if (tempos.getNumEvents() > 0)
            if (const double q = tempos.getEventPointer (0)->message.getTempoSecondsPerQuarterNote(); q > 0.0) bpm = (float) (60.0 / q);
    }
    file.convertTimestampTicksToSeconds();
    std::vector<MidiEv> ev;
    for (int t = 0; t < file.getNumTracks(); ++t)
        for (const auto* e : *file.getTrack (t))
        {
            const auto& m = e->message;
            if (m.getChannel() <= 0 || m.getRawDataSize() < 3 || ev.size() >= 200000) continue;
            const auto* d = m.getRawData();
            ev.push_back ({ m.getTimeStamp(), d[0], d[1], d[2] });
        }
    const unsigned number = seen.view.take + 1;
    const auto s = scoreFromMidi (std::move (ev), bpm, juce::roundToInt (typed.getParam (pSense)), number);
    if (s.empty()) { say ("There are no notes in that MIDI file."); return; }
    analyst.request ([] (juce::File&, const std::atomic<bool>&) { return false; });   // (whatever was being listened to is out of date)
    { std::lock_guard<std::mutex> l (out->m); out->ready = false; }
    awaited = number;
    putTake ({}, {}, typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0, 0.0f, number);
    typed.putExtra (save (s));
    typed.setParamFromUi (pRead, (float) s.read);
    typed.setParamFromUi (pKeys, (float) kGhost);
    asked = 0;
    say ("Loaded " + f.getFileName() + ". Keys play it.");
}

void ShadeEditor::loadBody (const juce::File& f)
{
    juce::String error;
    if (! sk::render::loadFileToSlot (typed, f, Dsp::kBodySlot, Dsp::kMaxTake, error)) { say (error); return; }
    typed.state->state.setProperty ("body", f.getFileNameWithoutExtension(), nullptr);
    say ("EFFECT now plays its movement on " + f.getFileName() + ".");
}

void ShadeEditor::filesDropped (const juce::StringArray& files, int x, int y)
{
    const bool body = bodyKey != nullptr && bodyKey->getBounds().expanded (6).contains (x, y);
    for (auto& path : files)
    {
        if (isMidi (path)) { loadMidi (juce::File (path)); break; }
        if (sk::render::isAudioFile (path)) { if (body) loadBody (juce::File (path)); else loadTake (juce::File (path)); break; }
    }
}

// ten times a second
void ShadeEditor::follow()
{
    typed.copyView (seen.view);
    seen.working = analyst.busy();
    const auto& v = seen.view;
    still = v.beat == lastBeat ? still + 1 : 0;
    lastBeat = v.beat;
    seen.alive = still < 10;

    // what the listening found goes to the engine
    {
        std::unique_ptr<Score> found;
        { std::lock_guard<std::mutex> l (out->m); if (out->ready) { found = std::make_unique<Score> (std::move (out->score)); out->ready = false; } }
        if (found != nullptr && found->take >= std::max (v.take, awaited)) typed.putExtra (save (*found));
    }
    // and what the engine holds is what is drawn
    const int quant = juce::roundToInt (typed.getParam (pQuant));
    if (v.scoreTake != keptTake || v.scoreRead != keptRead || v.scoreSense != keptSense)
    {
        const auto text = typed.extraNow();
        Score s;
        if (text.empty() || load (text, s)) { seen.score = std::move (s); keptTake = v.scoreTake; keptRead = v.scoreRead; keptSense = v.scoreSense; keptQuant = -1; }
    }
    if (quant != keptQuant) { seen.score.quantize (quant); keptQuant = quant; }

    readWave();
    look();

    const auto h = ghostHash();
    if (h != midiHash && ! sk::rite::wide::mouseHeld()) { midiHash = h; writeMidi(); }
    bool have = false, same = false;
    { std::lock_guard<std::mutex> l (out->m); have = out->ghost.existsAsFile(); same = have && out->ghostHash == h; }
    ghostChip.readyText = ! have ? "Render ghost" : same ? "Drag ghost" : "Render again";
    midiChip.repaint(); audioChip.repaint(); ghostChip.repaint();

    if (hearKey != nullptr) { hearKey->setToggleState (v.hearing, juce::dontSendNotification); sk::rite::wide::setEnabledLook (*hearKey, v.takeLen > 0); }
    if (ghostKey != nullptr) { ghostKey->setToggleState (v.ghosting, juce::dontSendNotification); sk::rite::wide::setEnabledLook (*ghostKey, ! seen.score.empty()); }
    if (bodyKey != nullptr) bodyKey->setToggleState (v.bodyLen > 0, juce::dontSendNotification);
    if (msgTicks > 0 && --msgTicks == 0) msg.clear();
    repaint (0, getHeight() - 72, getWidth(), 20);
}

void ShadeEditor::status (juce::String& s)
{
    const auto& v = seen.view;
    const int read = juce::roundToInt (typed.getParam (pRead));
    if (msg.isNotEmpty()) s = msg;
    else if (typed.getParam (typed.lockParam()) > 0.5f) s = "Lock random holds the grab as it is. Turn it off in the gear to grab again.";
    else if (! seen.alive) s = "The track isn't running. Press play, or arm the track, so Shade can hear.";
    else if (v.copying) s = "Grabbing...";
    else if (seen.working) s = "Listening to the grab...";
    else if (v.take == 0) s = "Always listening. Press GRAB when you have played something worth keeping.";
    else if (v.takeLen == 0 && ! seen.score.empty() && seen.score.take == v.take && read != rMidiIn) s = "MIDI only: the keys and GHOST play it.";
    else if (read != rMidiIn && v.takeLen == 0) s = "Nothing came in during that stretch.";
    else if (read == rMidiIn && seen.score.empty()) s = "No keys were played into Shade during that stretch.";
    else if (seen.score.read == rEffect) s = "Keys set to GHOST play the movement. SOUND picks what it moves.";
    else s = "Play the keys, or drag it out.";
}

void ShadeEditor::footer (juce::String& left, juce::String& right)
{
    juce::ignoreUnused (left);
    const auto body = typed.state->state.getProperty ("body", "").toString();
    right = seen.view.bodyLen > 0 && body.isNotEmpty() ? "Sound: " + body : juce::String ("Stereo");
}
