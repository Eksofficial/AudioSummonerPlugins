#include "EffigyEditor.h"
#include <algorithm>
#include <cmath>

using namespace efg;

namespace
{
    const juce::Colour kEmber (0xffe8874a), kBone (0xffe9ddc4), kThread (0xffb0433a);

    // the material's own three colours: body, shade, light
    struct Skin { juce::Colour body, shade, light; };
    Skin skinOf (int m)
    {
        switch (m)
        {
            case matSteel: return { juce::Colour (0xff8f9bab), juce::Colour (0xff414a58), juce::Colour (0xffdfe8f4) };
            case matStone: return { juce::Colour (0xff8d8271), juce::Colour (0xff453f36), juce::Colour (0xffc9bea8) };
            case matFlesh: return { juce::Colour (0xffb4555a), juce::Colour (0xff5c2229), juce::Colour (0xffe8a09a) };
            default:       return { juce::Colour (0xffd8702c), juce::Colour (0xff6e2410), juce::Colour (0xffffd27a) };
        }
    }

    void effigyPalette()
    {
        sk::rite2::slate (kEmber, juce::Colour (0xffffd9a8), juce::Colour (0xffffb066), juce::Colour (0xff06070a));
    }

    // the mark beside the title: a little stick doll with a pin
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        const auto m = r.getCentre();
        g.drawEllipse (m.x - 2.5f, m.y - 8.0f, 5.0f, 5.0f, 1.4f);
        g.drawLine (m.x, m.y - 3.0f, m.x, m.y + 3.0f, 1.4f);
        g.drawLine (m.x - 6.0f, m.y - 1.0f, m.x + 6.0f, m.y - 1.0f, 1.4f);
        g.drawLine (m.x, m.y + 3.0f, m.x - 4.0f, m.y + 8.0f, 1.4f);
        g.drawLine (m.x, m.y + 3.0f, m.x + 4.0f, m.y + 8.0f, 1.4f);
    }

    const char* const kAbout =
        "Effigy is a sound you perform with your mouth and hear in another body.\n\n"
        "Put it on a track with your microphone, or record a take with Arm (or drop a recording on the figure). It listens three ways. A sharp sound (T, K, B, a click) STRIKES the effigy, harder when louder, brighter for a brighter consonant. Breath and hiss (fwoosh, shhh) move AIR over it. A pitched voice (grr, hum, aaah) makes it GRIND, growl or roar, and follows your pitch.\n\n"
        "Material is what it is made of: steel, stone, flesh or fire, all synthesised. Drop up to four recordings of your own on the sockets and Samples puts them in the material's place: each hit plays the sample whose colour is nearest, and breath and voice draw grains out of the longest one, tuned to your pitch.\n\n"
        "Play hears your take again while you change things. DRAG THE TAKES gives you eight variations of it in the current material and one in each of the others. Vary sets how far apart the eight are. Size, Ring and Debris shape the body; Weight is a thump under each hit; Follow is how far it follows your pitch; Sense is how quiet a sound it hears. Vary, Mouth through, Width and Output are under the gear.\n\nA quiet room and a close microphone help: raise or lower Sense if sounds are missed or noise triggers it.";
}

juce::AudioProcessorEditor* EffigyTraits::createEditor (sk::SkProcessorBase& p)
{
    effigyPalette();
    return sk::rite2::makeEditor<EffigyEditor> (static_cast<EffigyProcessor&> (p));
}

//==============================================================================
EffigyStage::EffigyStage (EffigyProcessor& p) : typed (p)
{
    buildBackdrop();
    for (auto& d : dust)
        d = { rnd.nextFloat() * 314.0f, rnd.nextFloat() * 213.0f, -0.08f + 0.16f * rnd.nextFloat(), 0.08f + 0.45f * rnd.nextFloat(),
              rnd.nextFloat() < 0.06f ? 2.2f : 0.7f + 0.8f * rnd.nextFloat(), 0.10f + 0.4f * rnd.nextFloat(), rnd.nextFloat() * 6.28f, rnd.nextInt (10) };
    static const float share[kLimbs] = { 0.11f, 0.11f, 0.33f, 0.10f, 0.10f, 0.18f, 0.07f };   // legs, body, arms, head, jaw
    int i = 0;
    for (int l = 0; l < kLimbs; ++l)
        for (int n = (int) (share[l] * (float) points.size()); n > 0 && i < (int) points.size(); --n, ++i)
            points[(size_t) i] = { l, rnd.nextFloat(), rnd.nextFloat() * 2.0f - 1.0f, rnd.nextFloat() * 6.28f, rnd.nextFloat() * 2.0f - 1.0f, rnd.nextFloat() * 2.0f - 1.0f };
    for (; i < (int) points.size(); ++i) points[(size_t) i] = { 2, rnd.nextFloat(), rnd.nextFloat() * 2.0f - 1.0f, rnd.nextFloat() * 6.28f, rnd.nextFloat() * 2.0f - 1.0f, rnd.nextFloat() * 2.0f - 1.0f };
    setTooltip ("Drop a mouth take on the figure. Drop your own samples on the sockets (or click one); right-click a socket to empty it.");
}

void EffigyStage::filesDropped (const juce::StringArray& files, int x, int y)
{
    dropping = false;
    juce::StringArray audio;
    for (auto& f : files) if (sk::render::isAudioFile (f)) audio.add (f);
    if (audio.isEmpty()) return;
    const int k = socketAt ({ (float) x, (float) y });
    if (k >= 0) { if (onSamples) onSamples (k, audio); }
    else if (onTake) onTake (juce::File (audio[0]));
}

void EffigyStage::mouseDown (const juce::MouseEvent& e)
{
    const int k = socketAt (e.position);
    if (k < 0) return;
    if (e.mods.isPopupMenu()) { if (onClear) onClear (k); }
    else if (onBrowse) onBrowse (k);
}

// the corridor: painted once, at twice the size so it stays sharp when the window is scaled
void EffigyStage::buildBackdrop()
{
    constexpr float W = 314.0f, H = 213.0f;
    backdrop = juce::Image (juce::Image::ARGB, (int) W * 2, (int) H * 2, true);
    juce::Graphics g (backdrop);
    g.addTransform (juce::AffineTransform::scale (2.0f));
    juce::Random r (41);
    const juce::Point<float> vp (148.0f, 104.0f);
   #ifndef SK_GRIMOIRE
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff141b24), vp.x, vp.y - 12.0f, juce::Colour (0xff030405), 0.0f, 0.0f, true));
    g.fillRect (0.0f, 0.0f, W, H);
   #endif
    // the far doorway
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x66708ca8), vp.x, vp.y, juce::Colour (0x00708ca8), vp.x + 58.0f, vp.y, true));
    g.fillRect (vp.x - 60.0f, vp.y - 70.0f, 120.0f, 130.0f);
    // the walls: specks and short streaks in perspective, denser and dimmer far away
    for (int i = 0; i < 5200; ++i)
    {
        const float side = i & 1 ? 1.0f : -1.0f, z = r.nextFloat() * r.nextFloat();   // 0 far .. 1 near
        const float x = vp.x + side * (30.0f + z * 165.0f + r.nextFloat() * 22.0f * (0.3f + z));
        const float y = vp.y + (r.nextFloat() * 2.0f - 1.15f) * (48.0f + z * 130.0f);
        const bool warm = side < 0.0f && r.nextFloat() < 0.07f, pale = r.nextFloat() < 0.04f;
        const auto col = warm ? juce::Colour (0xffd8842e) : pale ? juce::Colour (0xffc9dcec) : juce::Colour (0xff62788e);
        g.setColour (col.withAlpha (0.08f + 0.42f * r.nextFloat() * (1.0f - 0.5f * z)));
        const float s = 0.5f + r.nextFloat() * (0.6f + 1.4f * z);
        g.fillRect (x, y, s * 0.8f, s * (r.nextFloat() < 0.25f ? 3.0f + 5.0f * z : 1.0f));
    }
    // pillars of hanging light
    for (float px : { -92.0f, -44.0f, 46.0f, 70.0f })
        for (int i = 0; i < 260; ++i)
        {
            const float t = r.nextFloat(), spread = std::abs (px) * 0.035f;
            g.setColour (juce::Colour (0xffa9c4da).withAlpha (0.05f + 0.22f * r.nextFloat() * (1.0f - t * 0.6f)));
            g.fillRect (vp.x + px + (r.nextFloat() - 0.5f) * spread * 3.0f, vp.y - std::abs (px) * 0.9f + t * std::abs (px) * 1.75f, 0.8f, 1.0f + 3.0f * r.nextFloat());
        }
    // the wet floor: broken reflections, amber to the left, cold blue to the right
    const float horizon = vp.y + 44.0f;
   #ifndef SK_GRIMOIRE
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x00000000), 0.0f, horizon - 8.0f, juce::Colour (0xee040506), 0.0f, horizon + 14.0f, false));
    g.fillRect (0.0f, horizon - 8.0f, W, H - horizon + 8.0f);
   #endif
    for (int i = 0; i < 1500; ++i)
    {
        const float t = r.nextFloat(), y = horizon + t * (H - horizon), lane = r.nextFloat();
        const bool amber = lane < 0.5f, blue = lane > 0.66f;
        const float centre = vp.x + (amber ? -16.0f - 30.0f * t : blue ? 18.0f + 30.0f * t : 0.0f);
        const float spread = amber || blue ? 8.0f + 22.0f * t : 150.0f;
        const float x = centre + (r.nextFloat() + r.nextFloat() - 1.0f) * spread;
        const auto col = amber ? juce::Colour (0xffe8902e) : blue ? juce::Colour (0xff6fa8d8) : juce::Colour (0xff4a5662);
        g.setColour (col.withAlpha ((amber || blue ? 0.16f + 0.42f * r.nextFloat() : 0.07f + 0.12f * r.nextFloat())));
        g.fillRect (x, y, 1.0f + r.nextFloat() * (3.0f + 9.0f * t), 0.7f + 0.6f * t);
    }
    // grime: dark at the edges
   #ifndef SK_GRIMOIRE   // (the grimoire look keeps the figure on the screen's own ground and its blot)
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, vp.x, vp.y, juce::Colour (0xd9000000), 0.0f, 0.0f, true));
    g.fillRect (0.0f, 0.0f, W, H);
   #endif
}

void EffigyStage::throwSpray (float x, float y, int n, float force)
{
    for (auto& c : spray)
    {
        if (n <= 0) return;
        if (c.life > 0.0f) continue;
        --n;
        const float a = -3.14159f * (0.02f + 0.96f * rnd.nextFloat()), v = (1.0f + 4.5f * rnd.nextFloat()) * (0.4f + force);
        c = { x + 24.0f * (rnd.nextFloat() - 0.5f), y + 30.0f * (rnd.nextFloat() - 0.5f), std::cos (a) * v * 1.4f, std::sin (a) * v, 1.0f, 1.0f + 2.0f * rnd.nextFloat() };
    }
}

void EffigyStage::update()
{
    time += 1.0 / 30.0;
    if (typed.copyView (view)) haveView = true;
    const auto& m = view.m;
    const int mat = juce::roundToInt (param (pMaterial));
    float hit = 0.0f;
    if (haveView && m.hitCount != lastHits)
    {
        if (m.hitCount > lastHits) { hit = std::max (0.1f, m.hit); jolt = hit; hitValue = hit; hitHold = 0.6f; throwSpray (140.0f, 120.0f, (int) (10.0f + 34.0f * hit), hit); }
        lastHits = m.hitCount;
    }
    jolt *= 0.86f;
    jaw += ((haveView ? m.voice : 0.0f) - jaw) * 0.5f;
    breath += ((haveView ? m.air : 0.0f) - breath) * 0.4f;
    hitHold = std::max (0.0f, hitHold - 1.0f / 30.0f);

    // what the readout follows: a fresh hit first, then voice or breath
    mode = hitHold > 0.0f ? 1 : jaw > 0.08f && jaw >= breath ? 2 : breath > 0.08f ? 3 : 0;
    const float target = mode == 1 ? hitValue : mode == 2 ? juce::jlimit (0.0f, 1.0f, std::log (std::max (60.0f, m.pitch) / 60.0f) / std::log (8.0f))
                       : mode == 3 ? m.colour : 0.0f;
    shown += (target - shown) * 0.35f;
    head = (head + 1) % (int) trace.size();
    trace[(size_t) head] = std::max ({ hit, jaw, breath });

    if (breath > 0.08f && rnd.nextFloat() < breath) throwSpray (146.0f, 96.0f, 2, breath * 0.3f);
    for (auto& c : spray)
    {
        if (c.life <= 0.0f) continue;
        c.x += c.vx; c.y += c.vy;
        c.vy += mat == matFire ? -0.18f : 0.30f;
        c.life -= 0.035f;
    }
    // the air of the corridor: falls slowly, is blown back by a hit
    for (auto& d : dust)
    {
        d.x += d.vx + 0.15f * std::sin ((float) time * 0.7f + d.phase) + (d.x - 148.0f) * 0.02f * jolt;
        d.y += d.vy * (1.0f + 1.5f * breath) + (d.y - 110.0f) * 0.02f * jolt;
        if (d.y > 214.0f) { d.y = -2.0f; d.x = rnd.nextFloat() * 314.0f; }
        if (d.x < -3.0f || d.x > 317.0f) { d.x = rnd.nextFloat() * 314.0f; d.y = rnd.nextFloat() * 200.0f; }
    }
}

// where the doll's limbs are now: legs, body, arms, head, jaw
std::array<EffigyStage::Limb, EffigyStage::kLimbs> EffigyStage::pose() const
{
    const float size = param (pSize) * 0.01f, k = 0.86f + 0.12f * size, t = (float) time;
    const juce::Point<float> foot (140.0f, 196.0f);
    const float shake = jolt * 4.0f + jaw * 1.2f;
    auto P = [&] (float x, float y)
    {
        return juce::Point<float> (foot.x + x * k + shake * std::sin (t * 71.0f + y), foot.y + y * k + shake * 0.5f * std::cos (t * 57.0f + x));
    };
    const float sway = 2.0f * std::sin (t * 1.3f), bob = std::sin (t * 1.9f), open = 10.0f * jaw + 4.0f * breath;
    return {{ { P (-9, -58), P (-22, -2), 8.0f * k }, { P (9, -58), P (22, -2), 8.0f * k },
              { P (0, -112 - bob), P (0, -56), 17.0f * k },
              { P (-15, -106 - bob), P (-48 - sway, -68 - 10 * jolt), 6.0f * k }, { P (15, -106 - bob), P (48 + sway, -68 - 10 * jolt), 6.0f * k },
              { P (0, -150 - bob), P (0, -126 - bob), 15.0f * k },
              { P (-11, -118 + open - bob), P (11, -118 + open - bob), 4.0f * k } }};
}

void EffigyStage::drawFigure (juce::Graphics& g)
{
    const int mat = juce::roundToInt (param (pMaterial));
    const Skin s = skinOf (mat);
    const auto limbs = pose();
    const float t = (float) time;

    sk::rite::glow (g, limbs[2].a, 60.0f + 45.0f * jolt + 25.0f * jaw, mat == matFire ? s.body : s.light, 0.07f + 0.22f * jolt + 0.10f * jaw + (mat == matFire ? 0.10f : 0.0f));
    // a faint body under the specks, so the shape reads
    g.setColour (s.shade.withAlpha (0.38f * (1.0f - 0.7f * jolt)));
    for (auto& l : limbs) g.drawLine ({ l.a, l.b }, l.w * 1.5f);

    for (int i = 0; i < (int) points.size(); ++i)
    {
        const auto& p = points[(size_t) i];
        const auto& l = limbs[(size_t) p.limb];
        const auto d = l.b - l.a;
        const float len = std::max (1.0f, l.a.getDistanceFrom (l.b));
        const juce::Point<float> n (-d.y / len, d.x / len);
        auto at = l.a + d * p.u + n * (p.v * l.w);
        const float live = std::sin (t * (mat == matStone ? 1.1f : 3.0f) + p.phase);
        at.x += live * (mat == matStone ? 0.35f : 0.8f) + p.dx * jolt * jolt * 28.0f;
        at.y += std::cos (t * 2.3f + p.phase * 1.7f) * 0.6f + p.dy * jolt * jolt * 20.0f;
        float rise = 0.0f;
        if (mat == matFire)
        {
            rise = std::fmod (t * (0.5f + 0.3f * std::abs (p.dx)) + p.phase * 0.16f, 1.0f);
            at.y -= rise * rise * (18.0f + 26.0f * breath + 14.0f * jaw); at.x += std::sin (t * 7.0f + p.phase) * rise * 3.0f;
        }
        // lit from above and the side
        const float light = juce::jlimit (0.0f, 1.0f, 0.55f - 0.4f * p.v * (n.x >= 0.0f ? 1.0f : -1.0f) + 0.25f * live * (mat == matSteel ? 1.0f : 0.3f));
        auto col = light < 0.5f ? s.shade.interpolatedWith (s.body, light * 2.0f) : s.body.interpolatedWith (s.light, (light - 0.5f) * 2.0f);
        if (mat == matFlesh) col = col.brighter (0.15f * std::max (0.0f, std::sin (t * 4.2f - p.u * 2.0f)));
        g.setColour (col.withAlpha (mat == matFire ? 0.95f * (1.0f - rise) : 0.9f));
        const float sz = mat == matStone ? 1.7f + 0.9f * std::abs (p.dy) : mat == matSteel ? 1.3f + (i % 23 == 0 ? 1.2f : 0.0f) : 1.6f;
        if (mat == matFlesh || mat == matFire) g.fillEllipse (at.x - sz * 0.5f, at.y - sz * 0.5f, sz, sz);
        else g.fillRect (at.x - sz * 0.5f, at.y - sz * 0.5f, sz, sz);
    }
    // the mouth and the eyes
    const auto mouth = (limbs[6].a + limbs[6].b) * 0.5f;
    const float open = 10.0f * jaw + 4.0f * breath;
    g.setColour (juce::Colour (0xee050403)); g.fillEllipse (mouth.x - 7.5f, mouth.y - 4.0f - open * 0.45f, 15.0f, 2.5f + open * 0.8f);
    const float lit = juce::jlimit (0.0f, 1.0f, 0.3f + jolt + jaw * 0.7f);
    const auto face = limbs[5].a + (limbs[5].b - limbs[5].a) * 0.4f;
    for (float x : { -6.0f, 6.0f })
    {
        sk::rite::glow (g, face.translated (x, 0.0f), 9.0f, kEmber, 0.6f * lit);
        g.setColour (kBone.withAlpha (0.4f + 0.6f * lit));
        g.fillEllipse (face.x + x - 1.6f, face.y - 1.6f, 3.2f, 3.2f);
    }
}

// the readout: a crosshair on the figure, a leader line, a named value on a ruler, a trace of the last three seconds
void EffigyStage::drawReadout (juce::Graphics& g)
{
    using sk::rite::mono;
    const auto limbs = pose();
    const auto ink = juce::Colour (0xffc9c6bd), red = juce::Colour (0xffd0443a);
    const auto anchor = mode == 2 || mode == 3 ? (limbs[6].a + limbs[6].b) * 0.5f : mode == 1 ? limbs[2].a.translated (6.0f, 16.0f) : limbs[5].a.translated (6.0f, 9.0f);
    const float x0 = 186.0f, x1 = 304.0f, y = 27.0f;

    g.setColour (ink.withAlpha (0.55f));
    g.drawEllipse (anchor.x - 5.0f, anchor.y - 5.0f, 10.0f, 10.0f, 0.8f);
    g.drawLine (anchor.x - 3.0f, anchor.y, anchor.x + 3.0f, anchor.y, 0.8f); g.drawLine (anchor.x, anchor.y - 3.0f, anchor.x, anchor.y + 3.0f, 0.8f);
    juce::Path lead;
    lead.startNewSubPath (anchor.translated (3.6f, -3.6f)); lead.lineTo (x0 - 10.0f, y); lead.lineTo (x0, y);
    g.strokePath (lead, juce::PathStrokeType (0.8f));
    // corner ticks
    g.drawLine (x0 - 4.0f, 8.0f, x0 + 4.0f, 8.0f, 0.8f); g.drawLine (x0 - 4.0f, 8.0f, x0 - 4.0f, 15.0f, 0.8f);

    static const char* const names[4] = { "LISTENING", "HIT STRENGTH", "VOICE PITCH", "BREATH BRIGHT" };
    const juce::String value = mode == 2 ? juce::String (juce::roundToInt (view.m.pitch)) + " HZ" : juce::String (shown, 2);
    g.setColour (ink);
    g.setFont (mono (8.5f, 0.04f)); g.drawText (names[mode], juce::Rectangle<float> (x0, 12.0f, 90.0f, 12.0f), juce::Justification::centredLeft, false);
    g.setFont (mono (10.0f, 0.04f)); g.drawText (value, juce::Rectangle<float> (x1 - 56.0f, 11.0f, 56.0f, 13.0f), juce::Justification::centredRight, false);
    for (int i = 0; i <= 30; ++i)
    {
        const float x = x0 + (x1 - x0) * (float) i / 30.0f;
        g.setColour (ink.withAlpha (i % 5 == 0 ? 0.8f : 0.4f));
        g.fillRect (x, y, 0.7f, i % 5 == 0 ? 6.0f : 3.5f);
    }
    g.setColour (ink.withAlpha (0.5f)); g.fillRect (x0, y, x1 - x0, 0.7f);
    const float mx = x0 + (x1 - x0) * juce::jlimit (0.0f, 1.0f, shown);
    juce::Path tri; tri.addTriangle (mx - 3.5f, y - 4.5f, mx + 3.5f, y - 4.5f, mx, y + 0.5f);
    g.setColour (red); g.fillPath (tri);
    juce::Path dia; dia.addQuadrilateral (mx, y + 8.0f, mx + 2.5f, y + 10.5f, mx, y + 13.0f, mx - 2.5f, y + 10.5f);
    g.setColour (ink.withAlpha (0.8f)); g.strokePath (dia, juce::PathStrokeType (0.7f));
    // the trace
    juce::Path line;
    const float tx = x0 + 22.0f, base = 56.0f;
    for (int i = 0; i < (int) trace.size(); ++i)
    {
        const float v = trace[(size_t) ((head + 1 + i) % (int) trace.size())];
        const float x = tx + (x1 - 4.0f - tx) * (float) i / (float) (trace.size() - 1);
        const float yy = base - 16.0f * v + 0.8f * std::sin ((float) i * 0.9f + (float) time * 3.0f);
        if (i == 0) line.startNewSubPath (x, yy); else line.lineTo (x, yy);
    }
    g.setColour (ink.withAlpha (0.85f)); g.strokePath (line, juce::PathStrokeType (0.9f));
    g.drawLine (x1, 42.0f, x1, 60.0f, 0.8f); g.drawLine (x1 - 4.0f, 42.0f, x1, 42.0f, 0.8f); g.drawLine (x1 - 4.0f, 60.0f, x1, 60.0f, 0.8f);
    g.setFont (mono (8.0f)); g.drawText ("IN", juce::Rectangle<float> (x0, 49.0f, 18.0f, 10.0f), juce::Justification::centredLeft, false);
    g.setColour (ink.withAlpha (0.6f)); g.setFont (mono (7.5f, 0.08f));
    g.drawText ("AUDIO REACTIVE", juce::Rectangle<float> (x0, 64.0f, x1 - x0, 9.0f), juce::Justification::centred, false);
    g.drawText (haveView && view.recording ? "TAKE RECORDING" : haveView && view.armed ? "TAKE ARMED" : haveView && view.playing ? "TAKE PLAYING"
                : haveView && view.hasTake ? "TAKE KEPT" : "TAKE OPEN", juce::Rectangle<float> (x0, 73.0f, x1 - x0, 9.0f), juce::Justification::centred, false);
}

void EffigyStage::paint (juce::Graphics& g)
{
    using sk::rite::mono;
    using sk::rite::cinzel;
    const auto& P = sk::rite::screenOrPal();
    const int mat = juce::roundToInt (param (pMaterial));
    const Skin s = skinOf (mat);
    const juce::Rectangle<float> all = getLocalBounds().toFloat(), plate = all.withHeight (213.0f);
    const float t = (float) time;

   #ifndef SK_GRIMOIRE
    g.setColour (juce::Colour (0xff06070a)); g.fillRoundedRectangle (all, 9.0f);
   #endif
    g.saveState();
    {
        juce::Path clip; clip.addRoundedRectangle (plate, 9.0f);
        g.reduceClipRegion (clip);
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.drawImage (backdrop, juce::Rectangle<float> (0.0f, 0.0f, 314.0f, 213.0f));

        // the shaft of light, breathing
        juce::Path beam; beam.addQuadrilateral (108.0f, -4.0f, 142.0f, -4.0f, 208.0f, 200.0f, 92.0f, 200.0f);
        const float glowNow = 0.10f + 0.025f * std::sin (t * 0.9f) + 0.18f * jolt + 0.06f * jaw;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffb8d2ea).withAlpha (glowNow), 125.0f, 0.0f, juce::Colour (0x00b8d2ea), 150.0f, 200.0f, false));
        g.fillPath (beam);
        // a lamp far off on the left, flickering
        const float flick = 0.7f + 0.2f * std::sin (t * 13.0f) * std::sin (t * 3.7f) + 0.3f * jolt;
        sk::rite::glow (g, { 62.0f, 84.0f }, 20.0f, juce::Colour (0xffe8902e), 0.35f * flick);
        g.setColour (juce::Colour (0xffffc27a).withAlpha (juce::jlimit (0.0f, 1.0f, flick))); g.drawLine (56.0f, 80.0f, 68.0f, 87.0f, 1.6f);
        // the wet floor moves
        for (int i = 0; i < 46; ++i)
        {
            const float u = (float) ((i * 37) % 46) / 46.0f, y = 152.0f + u * 58.0f;
            const bool amber = (i & 1) != 0;
            const float x = 148.0f + (amber ? -18.0f - 28.0f * u : 20.0f + 28.0f * u) + std::sin (t * (1.3f + 0.04f * (float) i) + (float) i) * (3.0f + 6.0f * u + 9.0f * jolt);
            g.setColour ((amber ? juce::Colour (0xffffa445) : juce::Colour (0xff93c8f0)).withAlpha (0.14f + 0.22f * std::abs (std::sin (t * 2.0f + (float) i * 1.9f))));
            g.fillRect (x - 5.0f - 4.0f * u, y, 10.0f + 8.0f * u, 0.9f);
        }
        // specks behind the figure, the figure, specks before it
        auto specks = [&] (bool front)
        {
            for (int i = front ? 0 : 1; i < (int) dust.size(); i += front ? 4 : 1)
            {
                const auto& d = dust[(size_t) i];
                if (! front && i % 4 == 0) continue;
                const float a = d.alpha * (0.7f + 0.3f * std::sin (t * 2.0f + d.phase)) + 0.3f * jolt;
                g.setColour ((d.tone == 0 ? juce::Colour (0xffe8902e) : d.tone < 4 ? juce::Colour (0xffcfe2f2) : juce::Colour (0xff6d849a)).withAlpha (juce::jlimit (0.0f, 0.9f, a)));
                g.fillRect (d.x, d.y, d.size, d.size * (front ? 1.8f : 1.2f));
            }
        };
        specks (false);
        g.setColour (s.body.withAlpha (0.10f));   // its reflection
        g.fillEllipse (96.0f, 196.0f, 88.0f, 6.0f);
        drawFigure (g);
        for (auto& c : spray)
        {
            if (c.life <= 0.0f) continue;
            g.setColour (s.light.withAlpha (juce::jlimit (0.0f, 1.0f, c.life)));
            if (mat == matFlesh || mat == matFire) g.fillEllipse (c.x, c.y, c.size, c.size);
            else g.fillRect (c.x, c.y, c.size * (mat == matSteel ? 2.0f : 1.3f), mat == matSteel ? 0.9f : c.size);
        }
        specks (true);
        drawReadout (g);
        // the side lettering
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (-1.5707963f, 9.0f, 112.0f));
        g.setColour (juce::Colour (0xffc9c6bd).withAlpha (0.35f)); g.setFont (mono (7.0f, 0.12f));
        g.drawText ("EFFIGY / " + juce::String (kMaterialNames[juce::jlimit (0, kNumMaterials - 1, mat)]).toUpperCase() + " / FIGURE I",
                    juce::Rectangle<float> (-56.0f, 108.0f, 130.0f, 8.0f), juce::Justification::centred, false);
        g.restoreState();
    }
    g.restoreState();

    // the sockets
    const float blend = param (pSamples) * 0.01f;
    for (int i = 0; i < kSamples; ++i)
    {
        const auto r = socket (i);
        const bool full = haveView && view.sampleLen[(size_t) i] > 0, hover = dropping && dropAt == i;
       #ifdef SK_GRIMOIRE
        g.setColour (juce::Colour (sk::gm::screenTheme().card)); g.fillRoundedRectangle (r, 4.0f);
       #else
        g.setColour (juce::Colour (0xff120e0d)); g.fillRoundedRectangle (r, 4.0f);
       #endif
        g.setColour (hover ? kEmber : full ? kEmber.withAlpha (0.35f + 0.55f * blend) : P.line);
        g.drawRoundedRectangle (r, 4.0f, hover ? 2.0f : 1.2f);
        g.setFont (mono (8.0f));
        if (! full)
        {
            g.setColour (P.dim);
            g.drawText ("SAMPLE " + juce::String (i + 1), r.withTrimmedBottom (16.0f), juce::Justification::centred, false);
            g.setColour (P.dim.withAlpha (0.65f));
            g.drawText ("drop / click", r.withTrimmedTop (22.0f), juce::Justification::centred, false);
            continue;
        }
        const auto name = typed.state->state.getProperty ("efgName" + juce::String (i), "Sample " + juce::String (i + 1)).toString();
        g.setColour (P.ink);
        g.drawFittedText (name, r.reduced (4.0f, 3.0f).removeFromTop (26.0f).toNearestInt(), juce::Justification::centred, 2);
        g.setColour (P.dim);
        g.drawText (juce::String (view.sampleLen[(size_t) i] / juce::jmax (1.0, typed.engineSampleRate()), 2) + " s", r.reduced (5.0f, 5.0f), juce::Justification::bottomLeft, false);
        const float c = view.sampleColour[(size_t) i];
        const auto bar = juce::Rectangle<float> (r.getRight() - 33.0f, r.getBottom() - 10.0f, 28.0f, 3.0f);
        g.setColour (P.line); g.fillRect (bar);
        g.setColour (kEmber); g.fillEllipse (bar.getX() + c * (bar.getWidth() - 5.0f), bar.getY() - 1.0f, 5.0f, 5.0f);
    }
    if (dropping && dropAt < 0)
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (plate, 9.0f);
        g.setColour (P.ink); g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP A MOUTH TAKE", plate, juce::Justification::centred, false);
    }
}

//==============================================================================
EffigyEditor::EffigyEditor (EffigyProcessor& p)
    : Editor (p, { "Effigy", kAbout, drawMark, "your voice moves a figure of steel, stone, flesh or fire" }), typed (p), stage (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Effigy", [] (const sk::rite::TakeSet<EffigyProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<EffigyProcessor>::Out& out)
      {
          if (s.meta.size() < 5) return false;
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int slots = juce::jmin ((int) s.meta[1], Dsp::SLOTS, (int) (s.meta.size() - 2) / 3);
          std::vector<float> take;
          std::vector<std::vector<float>> samples ((size_t) kSamples);
          size_t off = 0;
          for (int k = 0; k < slots; ++k)
          {
              const int len = juce::jmax (0, (int) s.meta[(size_t) (2 + k * 3)]);
              if (off + (size_t) len > s.audio.size()) break;
              std::vector<float> v ((size_t) (len / ratio));
              if (! v.empty()) sk::resampleSinc (s.audio.data() + off, len, ratio, v.data(), (int) v.size());
              off += (size_t) len;
              if (k == 0) take = std::move (v); else samples[(size_t) (k - 1)] = std::move (v);
          }
          if (take.size() < 256) return false;
          const int mine = juce::jlimit (0, kNumMaterials - 1, (int) std::lround (s.params[(size_t) pMaterial]));
          auto render = [&] (int material, unsigned seed, const juce::String& label)
          {
              std::vector<float> prm (s.params.begin(), s.params.begin() + kNumParams);
              prm[(size_t) pMaterial] = (float) material;
              std::vector<float> L, R;
              if (! efg::renderTake (take.data(), (int) take.size(), s.rate, prm.data(), seed, samples, L, R, &cancel)) return false;
              out.labels.push_back (label); out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
              return true;
          };
          for (int k = 0; k < 8; ++k)
              if (! render (mine, s.seed + (unsigned) k * 101u, juce::String (kMaterialNames[mine]) + " " + juce::String (k + 1))) return false;
          for (int m = 0; m < kNumMaterials; ++m)
              if (m != mine && ! render (m, s.seed, "in " + juce::String (kMaterialNames[m]))) return false;
          return true;
      })
{
    setStage (stage);

    // the cells: what the effigy is (left), how it listens and follows (right)
    using sk::rite2::Icon;
    cell (false, 0, pSize, "Size", Icon::width);
    cell (false, 1, pRing, "Ring", Icon::tail);
    cell (false, 2, pDebris, "Debris", Icon::noise);
    cell (true, 0, pWeight, "Weight", Icon::gain);
    cell (true, 1, pFollow, "Follow", Icon::wave);
    cell (true, 2, pSense, "Sense", Icon::rings);

    // the dials: the three things your mouth does
    knob (0, pHits, "Hits");
    knob (1, pVoice, "Voice");
    knob (2, pAir, "Air");

    // the switch: what it is made of; Arm and Play beside it
    segments ({ { "Steel", Icon::none }, { "Stone", Icon::none }, { "Flesh", Icon::none }, { "Fire", Icon::none } }).bindChoice (p, pMaterial);
    armPill = &actionPill ("Arm", [this] { return stage.view.armed || stage.view.recording; }, [this] { typed.sendCommand (cmdArm); },
                           "Records the next thing you do on the track as your take.");
    playPill = &actionPill ("Play", [this] { return stage.view.playing; },
                            [this] { if (sound.hasSound()) typed.sendCommand (cmdPlay); else say ("No take yet: Arm, or drop a recording on the figure"); },
                            "Plays your take through the effigy with the settings as they are.");

    // the foot: Samples, and the takes to drag out
    footRow (0, pSamples, "Samples");
    addAndMakeVisible (chip);
    chip.setBounds (30, 554, kW - 60, 30);

    chip.readyText = "DRAG THE TAKES";
    chip.busyText = "BUILDING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return sound.hasSound() && set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag out eight variations of your take in this material, and one in each of the other three. Right-click to save a copy.");

    stage.onTake = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) { say ("Take: " + f.getFileNameWithoutExtension()); typed.sendCommand (cmdPlay); }
        else say (err);
    };
    stage.onSamples = [this] (int first, const juce::StringArray& files) { loadSamples (first, files); };
    stage.onBrowse = [this] (int k) { browseSample (k); };
    stage.onClear = [this] (int k) { clearSample (k); };

    for (auto [param, label] : { std::pair<int, const char*> { pVary, "Vary takes" }, { pMouth, "Mouth through" }, { pWidth, "Width" }, { pOutput, "Output" } })
        setting (param, label);
    settingButton ("LOAD TAKE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) say (e); }); });
    settingButton ("FORGET TAKE", [this]
    {   // (only the take: the samples stay)
        sk::render::setMemorySlot (typed, 0, {}, typed.engineSampleRate(), 0.0f);
        typed.state->state.setProperty ("soundName", "", nullptr);
        sound.refresh();
    });
    settingButton ("NO SAMPLES", [this] { for (int k = 0; k < kSamples; ++k) clearSample (k); });
    enableLightMode (effigyPalette);
}

// all the files at once, into the socket they were dropped on and the ones after it
void EffigyEditor::loadSamples (int first, const juce::StringArray& files)
{
    std::vector<sk::render::SlotLoad> loads;
    juce::String err;
    int k = first;
    for (auto& path : files)
    {
        if (k >= kSamples) break;
        const juce::File f (path);
        std::vector<float> a, m;
        if (! sk::render::loadPacked (f, Dsp::kMaxSeconds, a, m, err) || m.size() < 4) { say (err); continue; }
        typed.state->state.setProperty ("efgName" + juce::String (k), f.getFileNameWithoutExtension(), nullptr);
        loads.push_back ({ k + 1, std::move (a), (double) m[0], m[3] });
        ++k;
    }
    if (loads.empty()) return;
    sk::render::setMemorySlots (typed, loads);
    say (juce::String ((int) loads.size()) + (loads.size() == 1 ? " sample in" : " samples in"));
}

void EffigyEditor::clearSample (int k)
{
    sk::render::setMemorySlots (typed, { { k + 1, {}, typed.engineSampleRate(), 0.0f } });
    typed.state->state.setProperty ("efgName" + juce::String (k), "", nullptr);
}

void EffigyEditor::browseSample (int k)
{
    chooser = std::make_unique<juce::FileChooser> ("Choose samples", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
        [this, k] (const juce::FileChooser& fc)
        {
            juce::StringArray files;
            for (auto& f : fc.getResults()) files.add (f.getFullPathName());
            if (! files.isEmpty()) loadSamples (k, files);
        });
}

void EffigyEditor::tick()
{
    stage.update();
    if (stage.haveView)
    {
        const auto& v = stage.view;
        const bool changed = sound.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) sound.captured();
        lastCaptures = v.captures;
        set.poll (changed, sound.hasSound());
        const juce::String arm = v.recording ? "Rec" : v.armed ? "Armed" : "Arm", play = v.playing ? "Stop" : "Play";
        if (armPill->getButtonText() != arm) armPill->setButtonText (arm);
        if (playPill->getButtonText() != play) playPill->setButtonText (play);
    }
    chip.repaint();
    if (msgTicks > 0) --msgTicks;
}

void EffigyEditor::footer (juce::String& left, juce::String& right)
{
    int n = 0;
    for (int len : stage.view.sampleLen) if (len > 0) ++n;
    left = juce::String (kMaterialNames[juce::jlimit (0, kNumMaterials - 1, juce::roundToInt (typed.getParam (pMaterial)))]).toUpperCase()
         + "   .   " + juce::String (n) + (n == 1 ? " SAMPLE" : " SAMPLES");
    right = sk::gm::layout (proc.getTotalNumOutputChannels()) + "   .   no latency";
}

void EffigyEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    const auto& v = stage.view;
    if (v.recording) { s = "Recording... (it stops when you go quiet)"; return; }
    if (v.armed) { s = "Armed: make your noise on the track"; return; }
    if (! sound.hasSound()) { s = "Speak at it live, or Arm to keep a take and export it"; return; }
    s = "Take: " + sound.soundName() + "  (" + juce::String (sound.seconds(), 2) + " s)   .   " + (set.busy() ? "building the takes..." : "takes ready");
}
