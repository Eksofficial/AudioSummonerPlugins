#include "LeviathanEditor.h"

using namespace lvt;

namespace
{
    void leviathanPalette()
    {
        // Classic: the deep - black-green water, bioluminescent teal, drowned gold
        skc::classic() = { juce::Colour (0xff071114), juce::Colour (0xff0d1a1f), juce::Colour (0xff081a22), juce::Colour (0xff1f3a44),
                           juce::Colour (0xff2a4d58), juce::Colour (0xffd9eef2), juce::Colour (0xff7e9aa2), juce::Colour (0xff3fd0c8),
                           juce::Colour (0xffe8c37a), juce::Colour (0xffe06a5a), juce::Colour (0xff123038), juce::Colour (0xffe8fffd),
                           juce::Colour (0xff6ff5ea), juce::Colour (0xff0d1a1f), juce::Colour (0xff16444a) };
        // Grimoire: this plugin's own colour
        skc::grimoireAccent() = { juce::Colour (0xff2fb8c4), juce::Colour (0xff6fe3ea), juce::Colour (0xffd8b46a), juce::Colour (0xff0b2228) };
    }

    constexpr float kMaxDepth = 200.0f;
}

juce::AudioProcessorEditor* LeviathanTraits::createEditor (sk::SkProcessorBase& p)
{
    leviathanPalette();
    return sk::ui::makeEditor<LeviathanEditor> (static_cast<LeviathanProcessor&> (p));
}

//==============================================================================
LeviMap::LeviMap (LeviathanProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

float LeviMap::yForDepth (float d) const
{
    const float top = surfaceY() + 14.0f, bot = floorY() - 22.0f;
    return top + (bot - top) * std::log1p (juce::jlimit (0.0f, kMaxDepth, d)) / std::log1p (kMaxDepth);
}

float LeviMap::depthForY (float y) const
{
    const float top = surfaceY() + 14.0f, bot = floorY() - 22.0f;
    const float u = juce::jlimit (0.0f, 1.0f, (y - top) / (bot - top));
    return std::expm1 (u * std::log1p (kMaxDepth));
}

void LeviMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    depthShown += ((haveView ? view.depth : param (pDepth)) - depthShown) * 0.25f;
}

void LeviMap::drawFloor (juce::Graphics& g, int space)
{
    const float w = (float) getWidth(), fy = floorY();
    juce::Path floor;
    floor.startNewSubPath (0.0f, (float) getHeight());
    for (float x = 0.0f; x <= w; x += 10.0f)
        floor.lineTo (x, fy + 6.0f * std::sin (x * 0.02f) + 4.0f * std::sin (x * 0.053f + 1.0f));
    floor.lineTo (w, (float) getHeight());
    floor.closeSubPath();
    g.setColour (skc::tree.brighter (0.15f));
    g.fillPath (floor);

    switch (space)
    {
        case 1:   // kelp
            for (int k = 0; k < 9; ++k)
            {
                const float x = 30.0f + (w - 60.0f) * (float) k / 8.0f + 10.0f * std::sin ((float) k * 7.3f);
                juce::Path s;
                s.startNewSubPath (x, fy + 4.0f);
                const float h = 120.0f + 60.0f * std::sin ((float) k * 2.1f);
                for (int i = 1; i <= 8; ++i)
                {
                    const float u = (float) i / 8.0f;
                    s.lineTo (x + 10.0f * u * std::sin ((float) time * 0.8f + (float) k + u * 3.0f), fy - h * u);
                }
                g.setColour (skc::tree.brighter (0.6f).withAlpha (0.8f));
                g.strokePath (s, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            break;
        case 2:   // trench walls
        {
            juce::Path l, r;
            l.startNewSubPath (0.0f, surfaceY() + 60.0f); l.lineTo (w * 0.22f, fy - 40.0f); l.lineTo (w * 0.36f, (float) getHeight()); l.lineTo (0.0f, (float) getHeight()); l.closeSubPath();
            r.startNewSubPath (w, surfaceY() + 80.0f); r.lineTo (w * 0.8f, fy - 30.0f); r.lineTo (w * 0.64f, (float) getHeight()); r.lineTo (w, (float) getHeight()); r.closeSubPath();
            g.setColour (skc::bg.withAlpha (0.85f));
            g.fillPath (l); g.fillPath (r);
            break;
        }
        case 3:   // the wreck
        {
            const float x = w * 0.66f;
            juce::Path hull;
            hull.startNewSubPath (x - 90.0f, fy - 30.0f);
            hull.lineTo (x + 80.0f, fy - 44.0f);
            hull.quadraticTo (x + 70.0f, fy, x + 30.0f, fy + 4.0f);
            hull.lineTo (x - 70.0f, fy + 4.0f);
            hull.closeSubPath();
            g.setColour (skc::panel.brighter (0.2f));
            g.fillPath (hull);
            g.setColour (skc::line);
            g.strokePath (hull, juce::PathStrokeType (1.5f));
            g.drawLine (x - 10.0f, fy - 38.0f, x + 20.0f, fy - 150.0f, 3.0f);   // broken mast
            g.drawLine (x + 5.0f, fy - 100.0f, x + 44.0f, fy - 92.0f, 2.0f);
            break;
        }
        default: break;
    }
}

void LeviMap::drawCreature (juce::Graphics& g, int kind, juce::Point<float> p, float s, float call, float facing)
{
    const auto c = skc::steel.withAlpha (0.55f + 0.4f * call);
    glow (g, p, 40.0f * s, skc::brass, 0.08f + 0.4f * call);
    g.setColour (c);
    const auto t = juce::AffineTransform::scale (facing * s, s).translated (p);
    juce::Path body;
    switch (kind)
    {
        case 1:   // the Drowned Choir: pale hollow faces, mouths open
            for (int k = 0; k < 3; ++k)
            {
                const float ox = (float) (k - 1) * 26.0f, oy = 6.0f * std::sin ((float) time * 0.6f + (float) k * 2.0f) - (k == 1 ? 6.0f : 0.0f);
                const juce::Point<float> c0 = juce::Point<float> (ox, oy).transformedBy (t);
                g.setColour (c);
                g.drawEllipse (c0.x - 9.0f * s, c0.y - 12.0f * s, 18.0f * s, 24.0f * s, 1.3f);
                g.setColour (skc::bg);
                g.fillEllipse (c0.x - 5.0f * s, c0.y - 5.0f * s, 3.5f * s, 3.0f * s);
                g.fillEllipse (c0.x + 1.5f * s, c0.y - 5.0f * s, 3.5f * s, 3.0f * s);
                const float m = 3.0f + 5.0f * call;
                g.fillEllipse (c0.x - 2.5f * s, c0.y + 2.0f * s, 5.0f * s, m * s);
                g.setColour (c.withAlpha (0.3f));
                g.drawLine (c0.x, c0.y + 12.0f * s, c0.x + 4.0f * std::sin ((float) time + (float) k), c0.y + 34.0f * s, 1.0f);
            }
            break;
        case 2:   // the Leviathan: a long serpent with a glowing eye
        {
            juce::Path sp;
            sp.startNewSubPath (-70.0f, 0.0f);
            for (int i = 1; i <= 14; ++i)
            {
                const float u = (float) i / 14.0f;
                sp.lineTo (-70.0f + 150.0f * u, 10.0f * std::sin (u * 9.0f + (float) time * 1.5f));
            }
            g.strokePath (sp, juce::PathStrokeType (14.0f * (0.6f + 0.4f * s), juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);
            juce::Point<float> eye (-64.0f, -3.0f);
            eye.applyTransform (t);
            glow (g, eye, 12.0f, skc::alert, 0.4f + 0.6f * call);
            g.setColour (skc::alert);
            g.fillEllipse (eye.x - 2.5f, eye.y - 2.5f, 5.0f, 5.0f);
            break;
        }
        case 3:   // Whispers: smoke curls that circle you
            for (int k = 0; k < 4; ++k)
            {
                juce::Path w;
                const float a0 = (float) time * 0.7f + (float) k * 1.57f;
                for (int i = 0; i <= 16; ++i)
                {
                    const float u = (float) i / 16.0f;
                    const float rr = 8.0f + 26.0f * u;
                    const juce::Point<float> q (std::cos (a0 + u * 4.0f) * rr, std::sin (a0 + u * 4.0f) * rr * 0.5f);
                    if (i == 0) w.startNewSubPath (q); else w.lineTo (q);
                }
                g.setColour (c.withAlpha (0.25f + 0.5f * call));
                g.strokePath (w, juce::PathStrokeType (1.2f), t);
            }
            break;
        case 4:   // the Deep One: one vast eye, and reaching arms
        {
            for (int k = 0; k < 6; ++k)
            {
                juce::Path arm;
                const float base = -0.8f + (float) k * 0.32f;
                arm.startNewSubPath (0.0f, 0.0f);
                for (int i = 1; i <= 10; ++i)
                {
                    const float u = (float) i / 10.0f;
                    arm.lineTo (std::sin (base) * 70.0f * u + 8.0f * std::sin (u * 6.0f + (float) time * 0.8f + (float) k),
                                -std::cos (base) * 60.0f * u * -1.0f);
                }
                g.setColour (c.withAlpha (0.5f));
                g.strokePath (arm, juce::PathStrokeType (3.0f * (1.0f - 0.0f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::scale (s, s).translated (p));
            }
            const float er = 16.0f * s;
            g.setColour (skc::bg);
            g.fillEllipse (p.x - er * 1.5f, p.y - er, er * 3.0f, er * 2.0f);
            g.setColour (c);
            g.drawEllipse (p.x - er * 1.5f, p.y - er, er * 3.0f, er * 2.0f, 1.5f);
            glow (g, p, er * 2.0f, skc::alert, 0.3f + 0.6f * call);
            g.setColour (skc::alert);
            g.fillEllipse (p.x - er * 0.25f, p.y - er * 0.85f, er * 0.5f, er * 1.7f);
            break;
        }
        default: break;
    }
}

void LeviMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto b = getLocalBounds().toFloat();
    const float sy = surfaceY();
    const int space = juce::jlimit (0, 4, (int) std::lround (param (pSpace)));
    const float sub = haveView ? view.submerge : param (pSubmerge) / 100.0f;

    // sky, and water darkening with depth
    g.setGradientFill (juce::ColourGradient (skc::steel.withAlpha (0.12f), 0.0f, 0.0f, skc::mapBg, 0.0f, sy, false));
    g.fillRect (b.withHeight (sy));
    g.setGradientFill (juce::ColourGradient (skc::brass.withAlpha (0.16f), 0.0f, sy, skc::bg, 0.0f, floorY(), false));
    g.fillRect (b.withTrimmedTop (sy));

    // light rays from the surface
    for (int k = 0; k < 6; ++k)
    {
        const float x = b.getWidth() * ((float) k + 0.5f) / 6.0f + 20.0f * std::sin ((float) time * 0.3f + (float) k);
        juce::Path ray;
        ray.addTriangle (x - 8.0f, sy, x + 8.0f, sy, x + 40.0f, sy + 200.0f);
        g.setColour (skc::spark.withAlpha (0.035f));
        g.fillPath (ray);
    }

    drawFloor (g, space);

    // the surface: waves, or ice
    if (space == 4)
    {
        juce::Path ice;
        ice.startNewSubPath (0.0f, 0.0f);
        ice.lineTo (0.0f, sy);
        for (float x = 0.0f; x <= b.getWidth(); x += 18.0f)
        {
            ice.lineTo (x + 6.0f, sy + 10.0f + 8.0f * std::abs (std::sin (x * 0.13f)));
            ice.lineTo (x + 18.0f, sy);
        }
        ice.lineTo (b.getWidth(), 0.0f);
        ice.closeSubPath();
        g.setColour (skc::spark.withAlpha (0.25f));
        g.fillPath (ice);
    }
    {
        juce::Path wave;
        wave.startNewSubPath (0.0f, sy);
        for (float x = 0.0f; x <= b.getWidth(); x += 6.0f)
            wave.lineTo (x, sy + 3.0f * std::sin (x * 0.04f + (float) time * 1.6f) + 1.5f * std::sin (x * 0.11f - (float) time));
        g.setColour (skc::spark.withAlpha (0.7f));
        g.strokePath (wave, juce::PathStrokeType (1.6f));
    }

    // depth scale on the left
    g.setFont (skc::sans (8.5f, true));
    for (float d : { 0.0f, 5.0f, 20.0f, 50.0f, 100.0f, 200.0f })
    {
        const float y = yForDepth (d);
        g.setColour (skc::line.withAlpha (0.6f));
        g.fillRect (12.0f, y, 8.0f, 1.0f);
        g.setColour (skc::dim);
        g.drawText (juce::String ((int) d) + " m", juce::Rectangle<float> (24.0f, y - 6.0f, 50.0f, 12.0f), juce::Justification::centredLeft, false);
    }

    const float cx = b.getCentreX();
    const float youY = sub < 0.5f ? sy - 18.0f : yForDepth (depthShown);
    const juce::Point<float> you (cx, youY);

    // sonar rings
    if (haveView && view.sincePing < 2.5f)
    {
        const float r = view.sincePing * 260.0f;
        g.setColour (skc::alert.withAlpha (0.5f * (1.0f - view.sincePing / 2.5f)));
        g.drawEllipse (you.x - r, you.y - r, r * 2.0f, r * 2.0f, 1.5f);
        const float back = 2.0f * view.sonarRange / 1480.0f;
        if (view.sincePing > back)
        {
            const float r2 = juce::jmax (0.0f, 300.0f - (view.sincePing - back) * 260.0f);
            g.setColour (skc::alert.withAlpha (0.35f * (1.0f - view.sincePing / 2.5f)));
            g.drawEllipse (you.x - r2, you.y - r2, r2 * 2.0f, r2 * 2.0f, 1.0f);
        }
    }

    // the creature
    if (haveView && view.creature > 0)
    {
        const float d = view.creatureDist;
        const float hx = std::sin (view.creatureAz) * (b.getWidth() * 0.5f - 60.0f) * juce::jlimit (0.15f, 1.0f, std::log1p (d) / std::log1p (500.0f) * 1.25f);
        float y = youY;
        if (view.creature == 4) y = floorY() - 46.0f;
        else if (view.creature == 2) y = juce::jmin (floorY() - 30.0f, youY + 60.0f + 20.0f * std::sin ((float) time * 0.2f));
        else if (view.creature == 3) y = juce::jmax (sy + 30.0f, youY - 40.0f);
        else y = youY + 30.0f * std::cos (view.creatureAz);
        if (view.encMode == 2) y = juce::jmap (juce::jlimit (0.0f, 1.0f, (view.prox - 0.3f) / 0.7f), y, sy + 30.0f);   // it rises to the surface
        const float scale = juce::jlimit (0.35f, 1.4f, 60.0f / (d + 20.0f) + 0.35f);
        const float facing = std::cos (view.creatureAz * 0.5f + (float) time * 0.01f) > 0.0f ? -1.0f : 1.0f;
        drawCreature (g, view.creature, { cx + hx, y }, scale, view.creatureCall, facing);
    }

    // the surfacing: the water breaks
    if (haveView && view.surge > 0.02f)
    {
        g.setColour (skc::spark.withAlpha (0.5f * view.surge));
        g.fillRect (0.0f, sy - 2.0f, b.getWidth(), 4.0f);
        for (int r = 1; r <= 3; ++r)
        {
            const float rr = (1.0f - view.surge) * 160.0f * (float) r + 10.0f;
            g.setColour (skc::spark.withAlpha (0.4f * view.surge / (float) r));
            g.drawEllipse (cx + std::sin (view.creatureAz) * 120.0f - rr, sy - rr * 0.12f, rr * 2.0f, rr * 0.24f, 1.2f);
        }
    }

    // whales singing far off: long dark shapes at the edge of the light
    if (haveView)
        for (int k = 0; k < Dsp::NWH; ++k)
        {
            const float lv = view.whaleLevel[(size_t) k];
            if (lv <= 0.01f) continue;
            const float wx = cx + std::sin (view.whaleAz[(size_t) k]) * (b.getWidth() * 0.5f - 50.0f);
            const float wy = juce::jmin (floorY() - 40.0f, youY + 50.0f + 18.0f * (float) k) + 6.0f * std::sin ((float) time * 0.3f + (float) k);
            const float dir = std::sin (view.whaleAz[(size_t) k]) > 0.0f ? -1.0f : 1.0f;
            juce::Path w;
            w.addEllipse (wx - 34.0f, wy - 7.0f, 68.0f, 14.0f);
            w.startNewSubPath (wx - dir * 32.0f, wy);
            w.lineTo (wx - dir * 48.0f, wy - 9.0f + 3.0f * std::sin ((float) time * 1.3f));
            w.lineTo (wx - dir * 46.0f, wy + 1.0f);
            w.lineTo (wx - dir * 48.0f, wy + 9.0f + 3.0f * std::sin ((float) time * 1.3f));
            w.closeSubPath();
            g.setColour (skc::spark.withAlpha (0.12f + 0.35f * lv));
            g.strokePath (w, juce::PathStrokeType (1.2f));
            for (int r = 1; r <= 2; ++r)   // its song, rippling out
            {
                const float rr = 20.0f + std::fmod ((float) time * 24.0f + (float) r * 30.0f, 60.0f);
                g.setColour (skc::spark.withAlpha (0.25f * lv * (1.0f - rr / 80.0f)));
                g.drawEllipse (wx - rr, wy - rr * 0.4f, rr * 2.0f, rr * 0.8f, 1.0f);
            }
        }

    // the siren: a pale light drifting above you
    if (haveView && view.sirenLevel > 0.01f)
    {
        const juce::Point<float> sp (cx + std::sin (view.sirenAz) * 150.0f, juce::jmax (sy + 24.0f, youY - 70.0f) + 5.0f * std::sin ((float) time * 0.8f));
        glow (g, sp, 26.0f, juce::Colour (0xffcfe8ff), 0.15f + 0.4f * view.sirenLevel);
        g.setColour (juce::Colour (0xffeaf6ff).withAlpha (0.4f + 0.5f * view.sirenLevel));
        g.fillEllipse (sp.x - 2.5f, sp.y - 2.5f, 5.0f, 5.0f);
    }

    // the undertow: currents swirling around you
    if (haveView && view.undertow > 0.01f)
        for (int k = 0; k < 3; ++k)
        {
            const float r = 34.0f + 16.0f * (float) k;
            juce::Path arc;
            const float a0 = view.swirl + (float) k * 2.1f;
            arc.addCentredArc (you.x, you.y, r, r * 0.55f, 0.0f, a0, a0 + 1.6f, true);
            g.setColour (skc::spark.withAlpha (0.35f * view.undertow * (1.0f - 0.25f * (float) k)));
            g.strokePath (arc, juce::PathStrokeType (1.0f));
        }

    drawListener (g, you, 0.0f, sub < 0.5f ? "ABOVE" : "YOU");

    // pressure: the edges close in with the pump
    if (haveView && param (pPressure) > 1.0f)
    {
        const float k = view.pump * param (pPressure) / 100.0f;
        g.setGradientFill (juce::ColourGradient (skc::bg.withAlpha (0.0f), b.getCentreX(), b.getCentreY(), skc::bg.withAlpha (0.55f * k),
                                                 0.0f, 0.0f, true));
        g.fillRect (b);
    }

    // readouts
    g.setColour (skc::text);
    g.setFont (skc::title (16.0f));
    g.drawText ((depthShown < 10.0f ? juce::String (depthShown, 1) : juce::String (juce::roundToInt (depthShown))) + " m", juce::Rectangle<float> (b.getRight() - 120.0f, sy + 10.0f, 108.0f, 22.0f),
                juce::Justification::centredRight, false);
    g.setColour (skc::dim);
    g.setFont (skc::sans (9.5f, true));
    if (haveView && view.creature > 0)
        g.drawText (juce::String (kCreatures[view.creature]).toUpperCase() + "  " + juce::String (juce::roundToInt (view.creatureDist)) + " m"
                        + (view.encMode == 2 ? juce::String ("  -  ") + kStages[view.stage] : juce::String()),
                    juce::Rectangle<float> (b.getRight() - 220.0f, sy + 32.0f, 208.0f, 12.0f), juce::Justification::centredRight, false);
    g.drawText (juce::String (kSpaces[space]).toUpperCase(), juce::Rectangle<float> (b.getRight() - 220.0f, floorY() + 14.0f, 208.0f, 12.0f),
                juce::Justification::centredRight, false);
    infoBox (g, { 12.0f, 10.0f, 270.0f, 22.0f }, "Drag up/down: dive  -  sideways: creature distance", false);
    endClip (g);
}

void LeviMap::mouseDown (const juce::MouseEvent& e)
{
    dragStart = e.position;
    dragBegin (pDepth, pCreatureDist);
    dragSet (pDepth, depthForY (e.position.y));
}

void LeviMap::mouseDrag (const juce::MouseEvent& e)
{
    dragSet (pDepth, depthForY (e.position.y));
    dragSet (pCreatureDist, dragH0 * std::pow (2.0f, (e.position.x - dragStart.x) / 120.0f));
}

void LeviMap::mouseUp (const juce::MouseEvent&) { dragEnd(); }
void LeviMap::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pDepth, pCreatureDist }); }

//==============================================================================
LeviathanEditor::LeviathanEditor (LeviathanProcessor& p)
    : Editor (p, { "Levia", "than", "one sound below the surface",
                   "LEVIATHAN", "UNDERWATER WORLD", { "WATER", "LIFE", "ENCOUNTER", "SPACE", "OUTPUT" }, sk::ui::Emblem::tentacle, 1 }),
      typed (p), map (p)
{
    setMap (map);

    knob (pSubmerge);
    knob (pDepth);
    knob (pMuffle);
    knob (pWhale, "Whales");
    knob (pCreatureLevel, "Creature");

    // (Submerge, Depth, Muffle and Whale Song live on the big knobs only)
    heading (0, "WATER");
    row (0, pPressure);
    row (0, pWobble);
    heading (0, "VOICES OF THE DEEP");
    row (0, pUndertow);
    row (0, pSiren);
    button (0, "CALL A WHALE", [this] { typed.sendCommand (cmdWhale); });

    heading (1, "CREATURE");
    choices (1, pCreature, 3);
    row (1, pCreatureLevel, "Level");
    row (1, pCreatureDist, "Distance");
    row (1, pCurrent);
    button (1, "CALL IT", [this] { typed.sendCommand (cmdCall); });
    heading (1, "SONAR");
    row (1, pSonar, "Level");
    row (1, pSonarRate, "Every");
    row (1, pSonarRange, "Range");
    button (1, "PING", [this] { typed.sendCommand (cmdPing); });

    heading (2, "ANSWERS");
    choices (2, pAnswer, 3);
    toggle (2, pCreatureFeed);
    heading (2, "ENCOUNTER");
    choices (2, pEncounter, 3);
    row (2, pEncTime, "Length");
    row (2, pCoil);
    row (2, pSurge);
    button (2, "SUMMON", [this] { typed.sendCommand (cmdRise); });

    heading (3, "SPACE");
    choices (3, pSpace, 3);
    row (3, pTail);
    row (3, pSpaceSounds);

    heading (4, "OUTPUT");
    row (4, pWidth);
    row (4, pDry);
    row (4, pCeiling);
    outputSection (4);
    button (4, "RESEED", [this] { typed.reroll(); });

    finish();
}

void LeviathanEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("DEPTH");  values.add (fmt (pDepth));
    labels.add ("SPACE");  values.add (fmt (pSpace));
    rightLabel = "CREATURE";
    rightValue = fmt (pCreature);
}
