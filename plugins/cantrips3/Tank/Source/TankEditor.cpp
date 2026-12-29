#include "TankEditor.h"
#include <algorithm>
#include <cmath>

using namespace tnk;

namespace
{
    const juce::Colour kSteel (0xff7fc1cc), kHot (0xffff7a2c), kPale (0xffdfe9ea);

    // each set's wire: colour, how thick, how wide the coil, how many turns (drawn)
    struct Wire { juce::Colour body, shade, light; float thick, radius; int turns; };
    Wire wireOf (int m)
    {
        switch (m)
        {
            case matAmp:    return { juce::Colour (0xffa9b4ba), juce::Colour (0xff3e484f), juce::Colour (0xfff2fafc), 1.5f, 6.5f, 46 };
            case matStudio: return { juce::Colour (0xffc7a868), juce::Colour (0xff57431f), juce::Colour (0xfffff0c4), 1.4f, 7.0f, 54 };
            case matGarage: return { juce::Colour (0xff7c828a), juce::Colour (0xff282c31), juce::Colour (0xffc9d2da), 3.4f, 12.5f, 26 };
            case matSlinky: return { juce::Colour (0xff9fc6d6), juce::Colour (0xff2f5263), juce::Colour (0xffe9fbff), 1.2f, 14.0f, 40 };
            case matCable:  return { juce::Colour (0xff8a8f8c), juce::Colour (0xff303533), juce::Colour (0xffd7ddd9), 4.2f, 5.0f, 34 };
            default:        return { juce::Colour (0xffb0987f), juce::Colour (0xff4b3a2c), juce::Colour (0xfff0dcc4), 1.1f, 3.6f, 70 };
        }
    }

    void tankPalette()
    {
        sk::rite2::slate (kSteel, juce::Colour (0xffd8f3f6), juce::Colour (0xff8fe0ec), juce::Colour (0xff08090b));
    }

    // the mark beside the title: a spring between two hooks
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        juce::Path p;
        const float y = r.getCentreY(), x0 = r.getX() - 1.0f, w = r.getWidth() + 2.0f;
        for (int i = 0; i <= 90; ++i)
        {
            const float t = (float) i / 90.0f, a = t * 6.2832f * 4.5f;
            const juce::Point<float> q (x0 + 2.0f + (w - 4.0f) * t + 2.0f * std::cos (a), y - 5.0f * std::sin (a));
            if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (1.3f));
    }

    void iconKick (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        // a boot of lines against a wall
        const auto m = r.getCentre(); juce::Path p;
        p.startNewSubPath (m.x + 9, m.y - 10); p.lineTo (m.x + 9, m.y + 10);
        p.startNewSubPath (m.x - 11, m.y); p.lineTo (m.x + 3, m.y); p.startNewSubPath (m.x - 2, m.y - 5); p.lineTo (m.x + 3, m.y); p.lineTo (m.x - 2, m.y + 5);
        for (float y : { -7.0f, 7.0f }) { p.startNewSubPath (m.x + 4, m.y + y); p.lineTo (m.x, m.y + y * 1.45f); }
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    void iconPull (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const auto m = r.getCentre(); juce::Path p;
        for (int i = 0; i <= 60; ++i) { const float t = (float) i / 60.0f, a = t * 6.2832f * 4.0f; const juce::Point<float> q (m.x - 12 + 17 * t, m.y - 6 * std::sin (a)); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); }
        p.lineTo (m.x + 12, m.y); p.startNewSubPath (m.x + 8, m.y - 4); p.lineTo (m.x + 12, m.y); p.lineTo (m.x + 8, m.y + 4);
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    void iconSpring (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c) { drawMark (g, r.reduced (1.0f, 0.0f), c); }

    const char* const kAbout =
        "Tank is a spring reverb you can kick, stretch, overheat and break.\n\n"
        "Your track runs through one to six springs in a pan. A spring sends every frequency along at its own speed, so each echo comes back as a chirp. CHIRP sets how far they spread and which come first: to the right it falls, to the left it rises. A short hit through one Bridge Cable with Chirp to the right is the classic laser (try Blaster).\n\n"
        "KICK shoves the pan: the springs crash and slap against it. So does a click on the pan, a MIDI note (its velocity is the force) and, with RATTLE, every loud hit on your track. Without a kick, a pluck or a pull, silence in is silence out.\n\n"
        "STRETCH pulls the springs tight or lets them sag, and bends whatever is ringing. PULL holds them and lets go with a twang; or drag a spring on the screen. A click plucks it. The pitch wheel stretches them too.\n\n"
        "HEAT drives them and feeds them back; from about 70 they howl, at the Howl Tone (under the gear). BREAK wears them out: they sag, then snap one by one and hang there buzzing. SNAP breaks the next one, REPAIR mends them all.\n\n"
        "For a game: drop a sound on the screen (or ARM under the gear) and drag out eight takes of it through the tank, or eight kicks alone.";
}

juce::AudioProcessorEditor* TankTraits::createEditor (sk::SkProcessorBase& p)
{
    tankPalette();
    return sk::rite2::makeEditor<TankEditor> (static_cast<TankProcessor&> (p));
}

//==============================================================================
TankStage::TankStage (TankProcessor& p) : typed (p)
{
    buildPan();
    setTooltip ("Click the pan to kick it. Click a spring to pluck it, or drag it and let go. Drop a sound here for the game takes.");
}

void TankStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files) if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

// the steel pan, painted once at twice the size
void TankStage::buildPan()
{
    pan = juce::Image (juce::Image::ARGB, 628, 440, true);
    juce::Graphics g (pan);
    g.addTransform (juce::AffineTransform::scale (2.0f));
    juce::Random r (23);
    const juce::Rectangle<float> all (kPanX, 8.0f, kPanW, kPanH), in = all.reduced (11.0f, 10.0f);
   #ifdef SK_GRIMOIRE
    const auto gold = sk::gm::col (sk::gm::screenTheme().gold);
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillPath (sk::gm::cut (all.translated (0.0f, 3.0f).expanded (1.5f), 11.0f));
    g.setColour (juce::Colour (0xff333941)); g.fillPath (sk::gm::cut (all, 10.0f));
    g.setColour (gold.withAlpha (0.85f)); g.strokePath (sk::gm::cut (all.reduced (0.6f), 10.0f), juce::PathStrokeType (1.2f));
    g.setColour (juce::Colour (0xff0e1114)); g.fillPath (sk::gm::cut (in, 8.0f));
    g.saveState();
    g.reduceClipRegion (sk::gm::cut (in, 8.0f));
   #else
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (all.translated (0.0f, 4.0f).expanded (2.0f), 8.0f);
    // the rim, lit from above
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff59626a), 0.0f, all.getY(), juce::Colour (0xff23282d), 0.0f, all.getBottom(), false));
    g.fillRoundedRectangle (all, 7.0f);
    g.setColour (juce::Colour (0xffa4b2b9).withAlpha (0.55f)); g.drawRoundedRectangle (all.reduced (0.7f), 6.5f, 0.9f);
    // the floor of the pan
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1c2125), in.getCentreX(), in.getCentreY(), juce::Colour (0xff0b0d10), in.getX(), in.getY(), true));
    g.fillRoundedRectangle (in, 4.0f);
    g.saveState();
    { juce::Path c; c.addRoundedRectangle (in, 4.0f); g.reduceClipRegion (c); }
   #endif
    for (int i = 0; i < 900; ++i)   // brushed steel, scratches, rust
    {
        const float x = in.getX() + r.nextFloat() * in.getWidth(), y = in.getY() + r.nextFloat() * in.getHeight();
        const bool rust = r.nextFloat() < 0.10f;
        g.setColour ((rust ? juce::Colour (0xffa0562c) : juce::Colour (0xff93a6b0)).withAlpha (0.03f + 0.08f * r.nextFloat()));
        if (rust) g.fillEllipse (x, y, 1.0f + 4.0f * r.nextFloat(), 1.0f + 2.0f * r.nextFloat()); else g.fillRect (x, y, 8.0f + 50.0f * r.nextFloat(), 0.5f);
    }
    // pressed ribs
    for (int k = 1; k < 5; ++k)
    {
        const float x = in.getX() + in.getWidth() * (float) k / 5.0f;
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (x - 1.5f, in.getY(), 1.5f, in.getHeight());
        g.setColour (juce::Colour (0xff8ea0aa).withAlpha (0.12f)); g.fillRect (x, in.getY(), 1.0f, in.getHeight());
    }
    // the walls' shadow on the floor
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.75f), 0.0f, in.getY(), juce::Colours::transparentBlack, 0.0f, in.getY() + 22.0f, false)); g.fillRect (in);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.6f), in.getX(), 0.0f, juce::Colours::transparentBlack, in.getX() + 16.0f, 0.0f, false)); g.fillRect (in);
    g.restoreState();
    // rivets
    for (float x : { all.getX() + 5.5f, all.getCentreX(), all.getRight() - 5.5f }) for (float y : { all.getY() + 5.2f, all.getBottom() - 5.2f })
    {
        g.setColour (juce::Colour (0xff15181b)); g.fillEllipse (x - 2.6f, y - 2.2f, 5.6f, 5.6f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc3ced4), x - 1.5f, y - 1.5f, juce::Colour (0xff4c555c), x + 2.0f, y + 2.0f, true)); g.fillEllipse (x - 2.4f, y - 2.4f, 4.8f, 4.8f);
    }
}

float TankStage::rowGap() const { return 158.0f / (float) springs(); }
float TankStage::rowY (int i) const { return kPanY + 19.0f + rowGap() * ((float) i + 0.5f); }
int TankStage::springAt (juce::Point<float> p) const
{
    if (p.x < 24.0f || p.x > 290.0f) return -1;
    const float r = juce::jmin (15.0f, rowGap() * 0.44f);
    for (int i = 0; i < springs(); ++i) if (std::abs (p.y - rowY (i)) < r) return i;
    return -1;
}
float TankStage::stretchPx (int i) const { return 292.0f - 26.0f * juce::jlimit (0.0f, 2.0f, 1.0f - param (pStretch) * 0.01f - 0.9f * pull[(size_t) i]); }

void TankStage::mouseDown (const juce::MouseEvent& e)
{
    if (e.position.y > kPanY + kPanH || e.position.y < kPanY) return;
    dragSpring = springAt (e.position); pulled = false;
    if (dragSpring < 0) { typed.postEvent (evKick, juce::jmax (0.05f, param (pForce) * 0.01f)); }
}
void TankStage::mouseDrag (const juce::MouseEvent& e)
{
    if (dragSpring < 0 || (! pulled && e.getDistanceFromDragStart() < 4)) return;
    pulled = true;
    const auto d = e.getOffsetFromDragStart().toFloat();
    typed.postEvent (evPull, (float) dragSpring, juce::jlimit (-1.0f, 1.0f, (d.x + 0.4f * std::abs (d.y)) / 90.0f));
}
void TankStage::mouseUp (const juce::MouseEvent& e)
{
    if (dragSpring < 0) return;
    if (pulled) typed.postEvent (evLetGo, (float) dragSpring);
    else typed.postEvent (evPluck, (float) dragSpring, e.position.y < rowY (dragSpring) ? -0.6f : 0.6f);
    dragSpring = -1; pulled = false;
}
void TankStage::mouseMove (const juce::MouseEvent& e)
{
    const bool in = e.position.y > kPanY && e.position.y < kPanY + kPanH;
    hover = in ? springAt (e.position) : -1;
    setMouseCursor (! in ? juce::MouseCursor::NormalCursor : hover >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::PointingHandCursor);
}

void TankStage::sparks (float x, float y, int n, float force)
{
    for (auto& s : spark)
    {
        if (n <= 0) return;
        if (s.life > 0.0f) continue;
        --n;
        const float a = rnd.nextFloat() * 6.2832f, v = (0.8f + 4.0f * rnd.nextFloat()) * (0.4f + force);
        s = { x + 16.0f * (rnd.nextFloat() - 0.5f), y, std::cos (a) * v * 1.5f, std::sin (a) * v, 0.7f + 0.3f * rnd.nextFloat() };
    }
}

void TankStage::update()
{
    time += 1.0 / 30.0;
    if (typed.copyView (view)) haveView = true;
    if (! haveView) return;
    if (lastKicks >= 0 && view.kicks > lastKicks) jolt = std::max (jolt, 0.25f + 0.75f * view.kickForce);
    if (lastSnaps >= 0 && view.snaps > lastSnaps) jolt = std::max (jolt, 0.7f);
    lastKicks = view.kicks; lastSnaps = view.snaps;
    jolt *= 0.84f;
    joltX = jolt * 5.0f * std::sin ((float) time * 83.0f); joltY = jolt * 4.0f * std::cos ((float) time * 67.0f);
    glow += (view.glow - glow) * 0.2f;
    for (int i = 0; i < kSprings; ++i)
    {
        const auto& s = view.s[(size_t) i]; const size_t k = (size_t) i;
        swing[k] += (s.swing - swing[k]) * 0.75f;
        pull[k] += (s.pull - pull[k]) * 0.6f;
        if (s.active && s.slap > slapWas[k] + 0.08f) sparks (90.0f + 140.0f * rnd.nextFloat(), rowY (i) + (s.swing > 0 ? 1.0f : -1.0f) * juce::jmin (14.0f, rowGap() * 0.4f), (int) (3.0f + 14.0f * s.slap), s.slap);
        slapWas[k] = s.slap;
        // a loose end swings on its own, shaken by the sound and the kicks
        hangV[k] += (-hang[k] * 0.09f - hangV[k] * 0.06f) + 0.05f * juce::jlimit (-1.0f, 1.0f, s.swing - swingWas[k]) + jolt * 0.10f * (rnd.nextFloat() - 0.5f) + 0.25f * juce::jmin (0.4f, s.level) * (rnd.nextFloat() - 0.5f);
        hang[k] = juce::jlimit (-1.0f, 1.0f, hang[k] + hangV[k]);
        swingWas[k] = s.swing;
        for (size_t q = 0; q < wave[k].size(); ++q) wave[k][q] += (s.wave[q] - wave[k][q]) * 0.7f;
    }
    for (auto& s : spark) if (s.life > 0.0f) { s.x += s.vx; s.y += s.vy; s.vx *= 0.94f; s.vy = s.vy * 0.94f + 0.12f; s.life -= 0.06f; }
}

// the wire's colour at a brightness 0 (away from you) to 1 (lit): cold metal, or glowing with Heat
juce::Colour TankStage::metal (int i, float light) const
{
    const auto w = wireOf (juce::roundToInt (param (pMaterial)));
    auto c = light < 0.5f ? w.shade.interpolatedWith (w.body, light * 2.0f) : w.body.interpolatedWith (w.light, (light - 0.5f) * 2.0f);
    const float wear = view.s[(size_t) i].wear;
    if (wear > 0.02f) c = c.interpolatedWith (juce::Colour (0xff9a4f25), 0.55f * wear * (1.0f - 0.4f * light));
    const float h = juce::jlimit (0.0f, 1.0f, (glow - 0.12f) * 1.14f);
    return h > 0.01f ? c.interpolatedWith (light > 0.6f ? juce::Colour (0xffffd08a) : juce::Colour (0xfff2571b).darker (0.7f * (1.0f - light)), juce::jmin (0.9f, h * 1.1f)) : c;
}

void TankStage::drawSpring (juce::Graphics& g, int i)
{
    const size_t k = (size_t) i;
    const auto w = wireOf (juce::roundToInt (param (pMaterial)));
    const float x0 = 26.0f, x1 = stretchPx (i), y0 = rowY (i), len = x1 - x0;
    const float R = juce::jmin (w.radius, rowGap() * 0.34f), room = juce::jmax (4.0f, rowGap() * 0.5f - R + 3.0f);
    const float thick = juce::jmin (w.thick, R * 0.62f), wear = view.s[k].wear;
    const int turns = w.turns, per = 16;
    auto at = [&] (float t) -> juce::Point<float>
    {
        // its swing (one belly), what travels along it, and the sag of a worn one
        const float f = t * (float) (Dsp::kWave - 1); const int a = juce::jlimit (0, Dsp::kWave - 2, (int) f);
        const float v = wave[k][(size_t) a] + (wave[k][(size_t) a + 1] - wave[k][(size_t) a]) * (f - (float) a);
        const float env = std::sin (juce::MathConstants<float>::pi * t);
        return { x0 + len * t + 1.4f * std::tanh (v * 3.0f), y0 + swing[k] * room * env + room * 0.75f * std::tanh (v * 2.6f) * juce::jmin (1.0f, 6.0f * t * (1.0f - t) + 0.1f) + 7.0f * wear * env };
    };
    // its shadow on the floor
    juce::Path sh; for (int q = 0; q <= 24; ++q) { const auto p = at ((float) q / 24.0f).translated (3.0f, 7.0f); if (q == 0) sh.startNewSubPath (p); else sh.lineTo (p); }
    g.setColour (juce::Colours::black.withAlpha (0.42f)); g.strokePath (sh, juce::PathStrokeType (R * 1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // light in the coil: heat, and the sound in it
    const float lvl = juce::jlimit (0.0f, 1.0f, view.s[k].level * 2.2f);
    if (glow > 0.03f || lvl > 0.02f)
    {
        juce::Path mid; for (int q = 0; q <= 24; ++q) { const auto p = at ((float) q / 24.0f); if (q == 0) mid.startNewSubPath (p); else mid.lineTo (p); }
        const float al = juce::jlimit (0.0f, 0.13f, 0.11f * glow + 0.06f * lvl);
        for (float wd : { 4.6f, 3.7f, 2.9f, 2.1f })   // soft: four passes, wide to narrow
        {
            g.setColour ((glow > 0.25f ? kHot : kSteel).withAlpha (al)); g.strokePath (mid, juce::PathStrokeType (R * wd, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    // the coil: the far halves first, then the near ones, each lit by which way it faces
    for (int side = 0; side < 2; ++side)
    {
        juce::Path body, hi;
        for (int c = 0; c < turns; ++c)
            for (int q = 0; q <= per / 2; ++q)
            {
                const float a = juce::MathConstants<float>::pi * ((float) side + (float) q / (float) (per / 2));   // 0..pi behind, pi..2 pi in front
                const float t = juce::jlimit (0.0f, 1.0f, ((float) c + a / juce::MathConstants<float>::twoPi) / (float) turns);
                const auto m = at (t);
                const juce::Point<float> p (m.x + R * 0.30f * std::sin (a), m.y - R * std::cos (a) * (side == 0 ? 1.0f : 1.0f));
                if (q == 0) body.startNewSubPath (p); else body.lineTo (p);
                if (side == 1 && q >= 1 && q <= 5) { const auto h = p.translated (-0.25f * thick, -0.2f * thick); if (q == 1) hi.startNewSubPath (h); else hi.lineTo (h); }
            }
        const juce::PathStrokeType st (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        if (side == 1) { g.setColour (juce::Colours::black.withAlpha (0.55f)); g.strokePath (body, juce::PathStrokeType (thick + 1.0f)); }
        g.setColour (metal (i, side == 0 ? 0.16f : 0.52f)); g.strokePath (body, st);
        if (side == 1) { g.setColour (metal (i, 0.95f).withAlpha (0.9f)); g.strokePath (hi, juce::PathStrokeType (thick * 0.42f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
    }
    // the hooks
    for (float x : { x0, x1 })
    {
        g.setColour (juce::Colour (0xff0d0f11)); g.fillRoundedRectangle (x - 4.0f, y0 - 5.0f, 8.0f, 11.0f, 2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffaebac0), x, y0 - 5.0f, juce::Colour (0xff454d53), x, y0 + 5.0f, false)); g.fillRoundedRectangle (x - 3.0f, y0 - 5.0f, 6.0f, 9.5f, 1.8f);
    }
}

// a snapped one: two ends hanging from their hooks, the coil let out towards the tip
void TankStage::drawBroken (juce::Graphics& g, int i)
{
    const size_t k = (size_t) i;
    const auto w = wireOf (juce::roundToInt (param (pMaterial)));
    const float y0 = rowY (i), x1 = 290.0f, R = juce::jmin (w.radius, rowGap() * 0.34f), thick = juce::jmin (w.thick, R * 0.62f);
    const float buzz = juce::jlimit (0.0f, 1.0f, view.s[k].level * 3.0f);
    juce::Random r (100 + i * 7);
    const float cut = 0.38f + 0.24f * r.nextFloat();
    for (int end = 0; end < 2; ++end)
    {
        const float dir = end == 0 ? 1.0f : -1.0f, x0 = end == 0 ? 26.0f : x1;
        const float L = 232.0f * (end == 0 ? cut : 0.80f - cut), drop = juce::jmin (34.0f, 8.0f + 0.16f * L);
        const int turns = juce::jmax (4, (int) (w.turns * (end == 0 ? cut : 0.8f - cut)));
        const float sway = hang[k] * (end == 0 ? 1.0f : -0.7f);
        auto at = [&] (float t) -> juce::Point<float>
        {
            return { x0 + dir * L * t * (1.0f - 0.10f * t) + 7.0f * sway * t * t,
                     y0 + drop * t * t + 13.0f * sway * t * t + buzz * 1.6f * t * std::sin ((float) time * 190.0f + t * 9.0f) };
        };
        const int per = 14, total = turns * per;
        for (int side = 0; side < 2; ++side)
        {
            juce::Path p; bool open = false;
            for (int q = 0; q <= total; ++q)
            {
                const float t = (float) q / (float) total, a = juce::MathConstants<float>::twoPi * (float) (q % per) / (float) per;
                const bool front = q % per >= per / 2;
                const float rr = R * (1.0f - 0.45f * std::pow (t, 6.0f)), loose = 1.0f + 2.2f * std::pow (t, 5.0f);
                const auto m = at (t); const juce::Point<float> pt (m.x + rr * 0.30f * loose * std::sin (a), m.y - rr * std::cos (a));
                if (front == (side == 1)) { if (! open) { p.startNewSubPath (pt); open = true; } else p.lineTo (pt); } else open = false;
            }
            if (side == 1) { g.setColour (juce::Colours::black.withAlpha (0.5f)); g.strokePath (p, juce::PathStrokeType (thick + 1.0f)); }
            g.setColour (metal (i, side == 0 ? 0.14f : 0.56f)); g.strokePath (p, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        // the torn tip, a straightened bit of wire
        const auto tip = at (1.0f);
        g.setColour (metal (i, 0.85f)); g.drawLine (tip.x, tip.y, tip.x + dir * 8.0f, tip.y + 7.0f + 4.0f * sway, juce::jmin (1.8f, thick));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffaebac0), x0, y0 - 5.0f, juce::Colour (0xff454d53), x0, y0 + 5.0f, false)); g.fillRoundedRectangle (x0 - 3.0f, y0 - 5.0f, 6.0f, 9.5f, 1.8f);
    }
}

// when each frequency arrives: the first trips of the first spring, time across, low to high upwards
void TankStage::drawChirp (juce::Graphics& g, juce::Rectangle<float> r)
{
    using sk::rite::mono;
    const auto& P = sk::rite::screenOrPal();
    g.setColour (juce::Colour (0xff0d1013)); g.fillRoundedRectangle (r, 4.0f);
    g.setColour (P.line); g.drawRoundedRectangle (r, 4.0f, 1.0f);
    const auto& sp = specOf (juce::roundToInt (param (pMaterial)));
    const double sr = 48000.0; const int K = juce::jmax (1, juce::roundToInt (sr / (2.0 * sp.fc)));
    const double a = -param (pChirp) * 0.01 * sp.maxA, trip = sp.trip * std::pow (2.0, -(param (pStretch) * 0.01 + pull[0])) * 1000.0;
    auto disp = [&] (double hz) { const double w = juce::MathConstants<double>::twoPi * hz / sr; return sp.stages * K * ((1 - a * a) / (1 + 2 * a * std::cos (K * w) + a * a) - 1.0) / sr * 1000.0; };   // ms more or less than the trip
    const auto plot = r.withTrimmedLeft (62.0f).withTrimmedRight (8.0f).reduced (0.0f, 5.0f);
    const double lo = 120.0, hi = sp.fc * 0.93, first = 0.85 * juce::jmax (1.0, trip + juce::jmin (disp (lo), disp (hi))),
                 span = juce::jmax (40.0, 3.1 * (trip + juce::jmax (0.0, disp (lo))) - first);
    for (int m = 1; m < 5; ++m) { g.setColour (P.line.withAlpha (0.4f)); g.fillRect (plot.getX() + plot.getWidth() * (float) m / 5.0f, plot.getY(), 0.7f, plot.getHeight()); }
    g.saveState(); g.reduceClipRegion (plot.expanded (1.0f, 2.0f).toNearestInt());
    for (int n = 5; n >= 1; --n)
    {
        juce::Path p;
        for (int q = 0; q <= 40; ++q)
        {
            const double u = q / 40.0, hz = lo * std::pow (hi / lo, u), t = n * juce::jmax (1.0, trip + disp (hz));
            const juce::Point<float> pt (plot.getX() + plot.getWidth() * (float) ((t - first) / span), plot.getBottom() - plot.getHeight() * (float) u);
            if (q == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        const float al = std::pow (0.62f, (float) (n - 1));
        g.setColour (kSteel.interpolatedWith (kHot, juce::jlimit (0.0f, 1.0f, glow)).withAlpha (al)); g.strokePath (p, juce::PathStrokeType (n == 1 ? 1.9f : 1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.restoreState();
    const float c = param (pChirp);
    g.setColour (P.ink); g.setFont (mono (8.5f, 0.06f));
    g.drawText (c > 2.5f ? "FALLS" : c < -2.5f ? "RISES" : "PLAIN", juce::Rectangle<float> (r.getX() + 8.0f, r.getY() + 6.0f, 52.0f, 11.0f), juce::Justification::centredLeft, false);
    g.setColour (P.dim); g.setFont (mono (8.0f, 0.02f));
    g.drawText (juce::String (juce::roundToInt (span)) + " ms", juce::Rectangle<float> (r.getX() + 8.0f, r.getY() + 20.0f, 52.0f, 11.0f), juce::Justification::centredLeft, false);
}

void TankStage::paint (juce::Graphics& g)
{
    using sk::rite::mono; using sk::rite::cinzel;
    const auto& P = sk::rite::screenOrPal();
    const auto all = getLocalBounds().toFloat();
    const int n = springs(), mat = juce::jlimit (0, kNumMaterials - 1, juce::roundToInt (param (pMaterial)));
   #ifndef SK_GRIMOIRE
    g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle (all, 9.0f);
   #endif
    g.saveState();
    { juce::Path c; c.addRoundedRectangle (all, 9.0f); g.reduceClipRegion (c); }

    // the caption
    g.setFont (mono (9.0f, 0.08f)); g.setColour (P.ink.withAlpha (0.9f));
    g.drawText (juce::String (kMaterialNames[mat]).toUpperCase() + "  X " + juce::String (n), juce::Rectangle<float> (12.0f, 8.0f, 170.0f, 13.0f), juce::Justification::centredLeft, false);
    const int broken = haveView ? juce::jmin (n, view.broken) : 0;
    g.setColour (broken > 0 ? kHot.interpolatedWith (P.ink, 0.2f) : P.dim);
    g.drawText (view.recording ? "RECORDING" : view.armed ? "ARMED" : broken > 0 ? (broken == n ? juce::String ("ALL") : juce::String (broken)) + " BROKEN" : juce::String ("INTACT"), juce::Rectangle<float> (182.0f, 8.0f, 120.0f, 13.0f), juce::Justification::centredRight, false);

    g.saveState();
    g.addTransform (juce::AffineTransform::translation (joltX, joltY));
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    g.drawImage (pan, juce::Rectangle<float> (0.0f, kPanY - 8.0f, 314.0f, 220.0f));
    if (glow > 0.02f) sk::rite::glow (g, { 157.0f, kPanY + kPanH * 0.5f }, 150.0f, kHot, 0.30f * juce::jlimit (0.0f, 1.0f, glow));
    if (hover >= 0 || dragSpring >= 0)
    {
        const int h = dragSpring >= 0 ? dragSpring : hover;
        if (h < n) { const float hh = juce::jmin (34.0f, rowGap() * 0.94f); g.setColour (kSteel.withAlpha (0.10f)); g.fillRoundedRectangle (22.0f, rowY (h) - hh * 0.5f, 272.0f, hh, 5.0f); }
    }
    g.saveState();
    g.reduceClipRegion (juce::Rectangle<float> (kPanX + 3.0f, kPanY + 4.0f, kPanW - 6.0f, kPanH - 8.0f).toNearestInt());
    for (int i = 0; i < n; ++i) if (view.s[(size_t) i].broken) drawBroken (g, i);
    for (int i = 0; i < n; ++i) if (! view.s[(size_t) i].broken) drawSpring (g, i);
    g.restoreState();
    for (auto& s : spark) if (s.life > 0.0f) { g.setColour (juce::Colour (0xffffd9a0).withAlpha (juce::jlimit (0.0f, 1.0f, s.life))); g.drawLine (s.x, s.y, s.x - s.vx * 1.6f, s.y - s.vy * 1.6f, 1.1f); }
    g.restoreState();

    drawChirp (g, { 10.0f, 231.0f, 294.0f, 38.0f });
    if (dropping)
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillRect (all);
        g.setColour (kPale); g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f)); g.drawText ("DROP A SOUND INTO THE TANK", all, juce::Justification::centred, false);
    }
    g.restoreState();
}

//==============================================================================
TankEditor::TankEditor (TankProcessor& p)
    : Editor (p, { "Tank", kAbout, drawMark, "a spring tank you can kick, pull and break" }), typed (p), stage (p), sound (p, Dsp::kMaxSeconds),
      takes (p, "Tank", [] (const sk::rite::TakeSet<TankProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<TankProcessor>::Out& out)
      {
          juce::ScopedNoDenormals nd;
          if (s.meta.size() < 5) return false;
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int len = juce::jmin (juce::jmax (0, (int) s.meta[2]), (int) s.audio.size());
          std::vector<float> src ((size_t) (len / ratio));
          if (src.size() < 64) return false;
          sk::resampleSinc (s.audio.data(), len, ratio, src.data(), (int) src.size());
          for (int k = 0; k < 8; ++k)
          {
              std::vector<float> L, R;
              if (! render::renderTake (s.params, src, s.rate, s.seed, k, L, R, &cancel)) return false;
              out.labels.push_back (juce::String (k + 1)); out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
          }
          return true;
      }),
      kicks (p, "Tank", [this] (const sk::rite::ExportSet<TankProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::ExportSet<TankProcessor>::Out& out)
      {
          juce::ScopedNoDenormals nd;
          const unsigned int seed = seedNow.load();
          auto prm = s.params;
          if (prm[(size_t) pForce] < 8.0f) prm[(size_t) pForce] = 8.0f;
          if (prm[(size_t) pMix] < 60.0f) prm[(size_t) pMix] = 60.0f;   // (a kick alone has no dry sound beside it)
          for (int k = 0; k < 8; ++k)
          {
              std::vector<float> L, R;
              if (! render::renderTake (prm, {}, s.rate, seed, k, L, R, &cancel)) return false;
              out.labels.push_back ("Kick " + juce::String (k + 1)); out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
          }
          return true;
      })
{
    seedNow = p.currentSeed();
    setStage (stage);

    // the cells: what hangs in the pan (left), what you do to it (right)
    using sk::rite2::Icon;
    cell (false, 0, pMaterial, "Springs of").iconFn = iconSpring;
    cell (false, 1, pDecay, "Decay", Icon::tail);
    cell (false, 2, pMix, "Mix", Icon::mix);
    auto& kick = actionCell (true, 0, "Kick", Icon::none, [this] { typed.sendCommand (cmdKick); }, "Kicks the tank with the Kick Force under the gear. A MIDI note does the same, with its velocity as the force; the Kick switch does it from automation.");
    kick.iconFn = iconKick;
    kick.litFn = [this] { return stage.haveView && (stage.view.s[0].slap > 0.15f || stage.view.s[1].slap > 0.15f); };
    kick.valueFn = [this] { return "Force " + juce::String (juce::roundToInt (typed.getParam (pForce))); };
    cell (true, 1, pPull, "Pull").iconFn = iconPull;
    cells.back()->valueFn = [this] { return typed.getParam (pPull) > 0.5f ? juce::String ("Let go") : juce::String ("Pull"); };
    cell (true, 2, pRattle, "Rattle", Icon::click);

    knob (0, pChirp, "Chirp");
    knob (1, pStretch, "Stretch");
    knob (2, pHeat, "Heat");

    segments ({ { "1" }, { "2" }, { "3" }, { "4" }, { "5" }, { "6" } });
    seg->get = [this] { return juce::roundToInt (typed.getParam (pSprings)) - 1; };
    seg->set = [this] (int i) { typed.setParamFromUi (pSprings, (float) (i + 1)); };
    seg->setTooltip (p.paramHelp (pSprings));
    sk::help::setTipTitle (*seg, "Springs");
    actionPill ("Snap", [this] { return brokenCount (typed.getParam (pBreak), juce::roundToInt (typed.getParam (pSprings))) > 0; }, [this]
    {
        const int n = juce::roundToInt (typed.getParam (pSprings)), b = brokenCount (typed.getParam (pBreak), n);
        if (b >= n) { say ("They are all broken: REPAIR mends them"); return; }
        typed.setParamFromUi (pBreak, (float) breakFor (b + 1, n));
    }, "Breaks the next spring (it moves Break to there, so it is saved and can be automated).");
    actionPill ("Repair", [] { return false; }, [this] { typed.setParamFromUi (pBreak, 0.0f); }, "Mends every spring (Break to 0).");

    // the foot: Break, and the two sets to drag out
    footRow (0, pBreak, "Break");
    addAndMakeVisible (takeChip); addAndMakeVisible (kickChip);
    takeChip.setBounds (30, 554, 246, 30); kickChip.setBounds (284, 554, 246, 30);
    takeChip.readyText = "Drag the takes"; takeChip.busyText = "Building...";
    takeChip.files = [this] { return takes.files(); };
    takeChip.busy = [this] { return sound.hasSound() && takes.files().empty() && takes.busy(); };
    takeChip.onDragged = [this] (const std::vector<juce::File>& f) { takes.keep (f); };
    takeChip.setTooltip ("Drag out eight takes of your sound through the tank: the first as you hear it, the others by Vary Takes. Drop a sound on the screen first, or ARM under the gear. Right-click to save a copy.");
    kickChip.readyText = "Drag the kicks"; kickChip.busyText = "Building...";
    kickChip.files = [this] { return kicks.files(); };
    kickChip.busy = [this] { return kicks.files().empty() && kicks.busy(); };
    kickChip.onDragged = [this] (const std::vector<juce::File>& f) { kicks.keep (f); };
    kickChip.setTooltip ("Drag out eight kicks of the tank alone, each different by Vary Takes. Right-click to save a copy.");

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) say ("For the takes: " + f.getFileNameWithoutExtension()); else say (err);
    };

    for (int i : { (int) pForce, (int) pBoing, (int) pHowl, (int) pTone, (int) pWidth, (int) pKeys, (int) pVary, (int) pOutput, (int) pCeiling }) setting (i);
    armButton = settingButton ("ARM INPUT", [this] { typed.sendCommand (cmdArm); });
    armButton->setTooltip ("Keeps the next sound on the track, for the takes.");
    loadButton = settingButton ("LOAD SOUND", [this]
    {
        if (sound.hasSound()) sound.forget();
        else sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) say (e); });
    });
    loadButton->setTooltip ("Loads a sound file for the takes, or forgets the one that is kept.");
    enableLightMode (tankPalette);
}

TankEditor::~TankEditor() = default;

void TankEditor::tick()
{
    stage.update();
    if (++slowTick >= 3)
    {
        slowTick = 0;
        bool changed = false;
        if (stage.haveView)
        {
            const auto& v = stage.view;
            changed = sound.poll (v.memVersion);
            if (lastCaptures >= 0 && v.captures != lastCaptures) sound.captured();
            lastCaptures = v.captures;
            const juce::String load = sound.hasSound() ? "FORGET SOUND" : "LOAD SOUND";
            if (loadButton->getButtonText() != load) loadButton->setButtonText (load);
            const juce::String arm = v.recording ? "RECORDING" : v.armed ? "ARMED" : "ARM INPUT";
            if (armButton->getButtonText() != arm) armButton->setButtonText (arm);
        }
        takes.poll (changed, sound.hasSound());
        if (const auto s = typed.currentSeed(); s != seedNow.load()) { seedNow = s; kicks.renderNow(); }
        kicks.poll();
        takeChip.repaint(); kickChip.repaint();
    }
    if (msgTicks > 0) --msgTicks;
}

void TankEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    right = stage.haveView && stage.view.reduction < 0.98f ? "Limiting " + juce::String (juce::Decibels::gainToDecibels (stage.view.reduction), 1) + " dB"
          : sk::gm::layout (proc.getTotalNumOutputChannels()) + "   .   no latency";
}

void TankEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    if (stage.view.recording) { s = "Recording... (it stops when you go quiet)"; return; }
    if (stage.view.armed) { s = "Armed: play the sound on the track"; return; }
    if (! sound.hasSound()) { s = "Click the pan to kick it, drag a spring and let go. Drop a sound here for the takes."; return; }
    s = "Takes of: " + sound.soundName() + "  (" + juce::String (sound.seconds(), 2) + " s)   .   " + (takes.busy() ? "building..." : "ready");
}
