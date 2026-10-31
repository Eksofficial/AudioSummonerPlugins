#include "MyconidEditor.h"
#include <cmath>

using namespace myc;

namespace
{
    void myconidPalette()
    {
        // Classic: deep Underdark obsidian, bioluminescent cyan, spore violet, moss green
        skc::classic() = {
            juce::Colour (0xff0a0f12), // bg
            juce::Colour (0xff121919), // panel
            juce::Colour (0xff080c0d), // mapBg
            juce::Colour (0xff1e3532), // border
            juce::Colour (0xff2d4c46), // line
            juce::Colour (0xffe2f4ed), // text
            juce::Colour (0xff82a69d), // dim
            juce::Colour (0xff3bf0c8), // brass (bioluminescent teal)
            juce::Colour (0xff7ce6ff), // steel
            juce::Colour (0xffb866e8), // rust (spore violet)
            juce::Colour (0xff2a5638), // tree (moss)
            juce::Colour (0xffd8e878), // spark (spore gold)
            juce::Colour (0xffe8524a), // alert
            juce::Colour (0xff101818), // menuBg
            juce::Colour (0xff1c302c)  // menuHi
        };
        // Grimoire accent: vibrant glowing spore emerald & bioluminescent accents
        skc::grimoireAccent() = {
            juce::Colour (0xff3bf0c8),
            juce::Colour (0xff7ce6ff),
            juce::Colour (0xffc48bf0),
            juce::Colour (0xff0e2c24)
        };
    }
}

juce::AudioProcessorEditor* MyconidTraits::createEditor (sk::SkProcessorBase& p)
{
    myconidPalette();
    return sk::ui::makeEditor<MyconidEditor> (static_cast<MyconidProcessor&> (p));
}

//==============================================================================
MyconidMap::MyconidMap (MyconidProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

void MyconidMap::initSpores()
{
    if (sporesInit) return;
    spores.resize ((size_t) kMaxSpores);
    juce::Random rng (42);
    const auto b = getLocalBounds().toFloat();
    const float w = b.getWidth() > 10.0f ? b.getWidth() : 540.0f;
    const float h = b.getHeight() > 10.0f ? b.getHeight() : 472.0f;

    for (size_t i = 0; i < spores.size(); ++i)
    {
        spores[i].x = rng.nextFloat() * w;
        spores[i].y = rng.nextFloat() * h;
        spores[i].vx = (rng.nextFloat() - 0.5f) * 0.6f;
        spores[i].vy = -0.2f - rng.nextFloat() * 0.5f;
        spores[i].radius = 1.0f + rng.nextFloat() * 2.2f;
        spores[i].alpha = 0.35f + rng.nextFloat() * 0.55f;
        spores[i].phase = rng.nextFloat() * juce::MathConstants<float>::twoPi;
        spores[i].orbitDist = 35.0f + rng.nextFloat() * 220.0f;
        spores[i].orbitAngle = rng.nextFloat() * juce::MathConstants<float>::twoPi;
        spores[i].type = (int) (i % 4);
    }
    sporesInit = true;
}

void MyconidMap::emitBurst (juce::Point<float> origin, int count)
{
    juce::Random rng ((juce::int64) (time * 1000.0));
    int spawned = 0;
    for (auto& sp : spores)
    {
        if (rng.nextFloat() < 0.45f)
        {
            sp.x = origin.x + (rng.nextFloat() - 0.5f) * 30.0f;
            sp.y = origin.y + (rng.nextFloat() - 0.5f) * 20.0f;
            const float angle = rng.nextFloat() * juce::MathConstants<float>::twoPi;
            const float speed = 1.2f + rng.nextFloat() * 3.5f;
            sp.vx = std::cos (angle) * speed;
            sp.vy = std::sin (angle) * speed - 0.6f;
            sp.alpha = 0.95f;
            if (++spawned >= count) break;
        }
    }
}

void MyconidMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    initSpores();

    capBreath += (view.capPulse - capBreath) * 0.3f;
    meldGlow += (view.meldingEnergy - meldGlow) * 0.2f;
    rotJitter = view.rotAmount;
    taintAnim += (view.taint - taintAnim) * 0.15f;
    fairyRingPulse += (view.circleDance - fairyRingPulse) * 0.25f;

    // Trigger visual spore puff if engine reports high transient, beat pulse, or manual burst
    if ((view.sporeEject > 0.4f || view.circleDance > 0.7f) && burstTrigger <= 0.05f)
    {
        const auto b = getLocalBounds().toFloat();
        emitBurst ({ b.getCentreX(), b.getCentreY() - 30.0f }, 18);
    }
    burstTrigger = std::max (view.sporeEject, view.circleDance);

    // Update spore particles (linear drift or Fairy Ring orbital vortex)
    const auto b = getLocalBounds().toFloat();
    const float driftK = 0.5f + typed.getParam (pSporeDrift) * 0.01f;
    const float vAmt = view.vortexAmount;
    const float vRate = typed.getParam (pVortexRate);
    const auto centerPt = juce::Point<float> (b.getCentreX(), b.getCentreY() - 10.0f);

    for (size_t i = 0; i < spores.size(); ++i)
    {
        auto& sp = spores[i];
        sp.phase += 0.04f;

        if (vAmt > 0.05f)
        {
            // Orbital swirling vortex around the Sovereign
            const float orbitSpeed = (0.008f + 0.035f * vRate) * vAmt;
            sp.orbitAngle += orbitSpeed * (1.0f + 60.0f / (sp.orbitDist + 30.0f));
            sp.orbitDist += std::sin ((float) time * 0.5f + (float) i) * 0.2f;
            if (sp.orbitDist > 250.0f) sp.orbitDist = 30.0f;

            const float targetX = centerPt.x + std::cos (sp.orbitAngle) * sp.orbitDist;
            const float targetY = centerPt.y + std::sin (sp.orbitAngle) * (sp.orbitDist * 0.62f);

            sp.x += (targetX - sp.x) * 0.15f;
            sp.y += (targetY - sp.y) * 0.15f;
        }
        else
        {
            // Natural subterranean draft
            const float wind = std::sin ((float) time * 0.8f + (float) i * 0.3f) * 0.45f * driftK;
            sp.x += (sp.vx + wind);
            sp.y += sp.vy * driftK;

            // Wrap around bounds
            if (sp.y < 10.0f)
            {
                sp.y = b.getBottom() - 40.0f;
                sp.x = b.getX() + 20.0f + (b.getWidth() - 40.0f) * ((float) i / (float) spores.size());
            }
            if (sp.x < 10.0f) sp.x = b.getRight() - 15.0f;
            if (sp.x > b.getRight() - 10.0f) sp.x = 15.0f;
        }
    }
}

//------------------------------------------------------------------------------
// Paint Background: Cavern depth, rocky contours and stalactites
//------------------------------------------------------------------------------
void MyconidMap::drawCavernBackdrop (juce::Graphics& g, juce::Rectangle<float> b, juce::Colour bioGlow)
{
    // Atmospheric dark gradient
    juce::ColourGradient grad (juce::Colour (0xff070c0e), b.getCentreX(), b.getY(),
                               juce::Colour (0xff101b1b), b.getCentreX(), b.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRect (b);

    // Deep ambient subterranean glow behind the Sovereign
    const auto c = juce::Point<float> (b.getCentreX(), b.getCentreY() - 20.0f);
    glow (g, c, 180.0f, bioGlow.withAlpha (0.45f + 0.3f * capBreath), 0.5f);
    if (meldGlow > 0.05f)
        glow (g, { c.x, b.getBottom() - 80.0f }, 210.0f, juce::Colour (0xff203848), 0.35f * meldGlow);
}

void MyconidMap::drawStalactites (juce::Graphics& g, juce::Rectangle<float> b, juce::Colour bioGlow)
{
    const auto stone = juce::Colour (0xff152222);
    const auto edge  = juce::Colour (0xff243834);

    juce::Path p;
    p.startNewSubPath (b.getX(), b.getY());

    static constexpr float kStal[] = {
        0.0f, 15.0f, 35.0f, 75.0f, 55.0f, 20.0f,
        80.0f, 30.0f, 120.0f, 95.0f, 105.0f, 25.0f,
        155.0f, 60.0f, 180.0f, 110.0f, 170.0f, 20.0f,
        220.0f, 40.0f, 250.0f, 85.0f, 240.0f, 18.0f,
        290.0f, 45.0f, 320.0f, 100.0f, 310.0f, 25.0f,
        360.0f, 55.0f, 385.0f, 80.0f, 375.0f, 20.0f,
        425.0f, 30.0f, 450.0f, 90.0f, 440.0f, 22.0f,
        490.0f, 50.0f, 520.0f, 70.0f, 540.0f, 15.0f
    };

    const float scaleX = b.getWidth() / 540.0f;
    for (size_t i = 0; i < sizeof (kStal) / sizeof (kStal[0]); i += 2)
    {
        const float x = b.getX() + kStal[i] * scaleX;
        const float y = b.getY() + kStal[i + 1] * 0.75f;
        p.lineTo (x, y);
    }
    p.lineTo (b.getRight(), b.getY());
    p.closeSubPath();

    g.setColour (stone);
    g.fillPath (p);
    g.setColour (edge);
    g.strokePath (p, juce::PathStrokeType (1.2f));

    // Little bioluminescent water drips hanging from stalactite tips
    for (float tipX : { 75.0f, 180.0f, 320.0f, 450.0f })
    {
        const float x = b.getX() + tipX * scaleX;
        const float y = b.getY() + 75.0f;
        const float gl = 0.5f + 0.5f * std::sin ((float) time * 3.0f + tipX);
        g.setColour (bioGlow.withAlpha (gl * 0.7f));
        g.fillEllipse (x - 1.5f, y, 3.0f, 4.5f);
    }
}

//------------------------------------------------------------------------------
// Paint Circle Dance / Fairy Ring: concentric rhythmic floor ring
//------------------------------------------------------------------------------
void MyconidMap::drawFairyRing (juce::Graphics& g, juce::Point<float> c, juce::Colour bioGlow)
{
    const float ringY = c.y + 110.0f;
    const float ringRadius = 140.0f;

    // Expanding beat wavefront from Circle Dance tempo sync
    if (view.beatPhase > 0.0f || fairyRingPulse > 0.05f)
    {
        const float waveR = 40.0f + 160.0f * view.beatPhase;
        const float waveAlpha = (1.0f - view.beatPhase) * 0.55f + fairyRingPulse * 0.35f;
        g.setColour (bioGlow.withAlpha (waveAlpha));
        g.drawEllipse (c.x - waveR, ringY - waveR * 0.42f, waveR * 2.0f, waveR * 0.84f, 1.4f);
    }

    // Sacred fairy ring mushroom markers
    const int dots = 16;
    for (int k = 0; k < dots; ++k)
    {
        const float angle = ((float) k / (float) dots) * juce::MathConstants<float>::twoPi + view.vortexAngle;
        const float dx = std::cos (angle) * ringRadius;
        const float dy = std::sin (angle) * (ringRadius * 0.38f);
        const float dotPulse = 0.4f + 0.6f * std::sin ((float) time * 2.5f + (float) k);

        glow (g, { c.x + dx, ringY + dy }, 8.0f, bioGlow, dotPulse * 0.5f);
        g.setColour (bioGlow.withAlpha (dotPulse * 0.85f));
        g.fillEllipse (c.x + dx - 2.0f, ringY + dy - 2.0f, 4.0f, 4.0f);
    }
}

void MyconidMap::drawMossyGround (juce::Graphics& g, juce::Rectangle<float> b)
{
    const float yGround = b.getBottom() - 85.0f;
    const auto soil = juce::Colour (0xff0f1718);
    const auto moss = juce::Colour (0xff1e3a2b);
    const auto mossBright = juce::Colour (0xff2b563d);

    juce::Path ground;
    ground.startNewSubPath (b.getX(), b.getBottom());
    ground.lineTo (b.getX(), yGround + 20.0f);
    ground.quadraticTo (b.getX() + 120.0f, yGround - 15.0f, b.getX() + 200.0f, yGround + 10.0f);
    ground.quadraticTo (b.getCentreX(), yGround - 5.0f, b.getX() + 340.0f, yGround + 12.0f);
    ground.quadraticTo (b.getX() + 440.0f, yGround - 22.0f, b.getRight(), yGround + 15.0f);
    ground.lineTo (b.getRight(), b.getBottom());
    ground.closeSubPath();

    g.setColour (soil);
    g.fillPath (ground);
    g.setColour (skc::border);
    g.strokePath (ground, juce::PathStrokeType (1.4f));

    for (int k = 0; k < 6; ++k)
    {
        const float mx = b.getX() + 45.0f + (float) k * 80.0f;
        const float my = yGround + (k % 2 == 0 ? 8.0f : -4.0f);
        juce::Path m;
        m.addRoundedRectangle (mx, my, 55.0f, 14.0f, 6.0f);
        g.setColour (k % 2 == 0 ? moss : mossBright);
        g.fillPath (m);
    }
}

//------------------------------------------------------------------------------
// Paint Mycelial Hyphae Network: branching luminous root cords
//------------------------------------------------------------------------------
void MyconidMap::drawHyphaeNetwork (juce::Graphics& g, juce::Point<float> root, juce::Colour bioGlow)
{
    const auto b = getLocalBounds().toFloat();
    const auto hyphaeBase = juce::Colour (0xff20453d);

    const juce::Point<float> targets[myc::Dsp::kNumNodes] = {
        { b.getX() + 65.0f, b.getBottom() - 65.0f },
        { b.getX() + 115.0f, b.getBottom() - 40.0f },
        { b.getX() + 185.0f, b.getBottom() - 30.0f },
        { b.getX() + 40.0f, b.getCentreY() + 40.0f },
        { b.getRight() - 50.0f, b.getCentreY() - 20.0f },
        { b.getRight() - 85.0f, b.getBottom() - 50.0f },
        { b.getRight() - 140.0f, b.getBottom() - 35.0f },
        { b.getCentreX() + 60.0f, b.getBottom() - 25.0f }
    };

    const int activeNodes = std::max (3, std::min (myc::Dsp::kNumNodes, (int) std::lround (typed.getParam (pNetworkNodes))));

    for (int i = 0; i < activeNodes; ++i)
    {
        const auto tgt = targets[i];
        const float act = juce::jlimit (0.0f, 1.0f, view.hyphaeActivity[(size_t) i] * 5.0f);

        juce::Path cord;
        cord.startNewSubPath (root);

        const float midX = (root.x + tgt.x) * 0.5f + (i % 2 == 0 ? -18.0f : 18.0f);
        const float midY = (root.y + tgt.y) * 0.5f + 14.0f;
        cord.quadraticTo (midX, midY, tgt.x, tgt.y);

        g.setColour (hyphaeBase.withAlpha (0.6f + 0.4f * act));
        g.strokePath (cord, juce::PathStrokeType (1.5f + 1.2f * act, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (act > 0.05f)
        {
            const float pulseT = std::fmod ((float) time * 1.6f + (float) i * 0.35f, 1.0f);
            const float px = (1.0f - pulseT) * (1.0f - pulseT) * root.x + 2.0f * (1.0f - pulseT) * pulseT * midX + pulseT * pulseT * tgt.x;
            const float py = (1.0f - pulseT) * (1.0f - pulseT) * root.y + 2.0f * (1.0f - pulseT) * pulseT * midY + pulseT * pulseT * tgt.y;

            glow (g, { px, py }, 16.0f, bioGlow, act * 0.65f);
            g.setColour (bioGlow.withAlpha (act));
            g.fillEllipse (px - 2.5f, py - 2.5f, 5.0f, 5.0f);
        }

        juce::Path branch;
        branch.startNewSubPath (midX, midY);
        branch.lineTo (midX + (i % 2 == 0 ? -22.0f : 24.0f), midY + 18.0f);
        g.setColour (hyphaeBase.withAlpha (0.4f + 0.3f * act));
        g.strokePath (branch, juce::PathStrokeType (0.9f));
    }
}

//------------------------------------------------------------------------------
// Paint Satellite Fungal Colonies: Puffballs, Shelf Fungi, Spindle Toadstools
//------------------------------------------------------------------------------
void MyconidMap::drawSatelliteColonies (juce::Graphics& g, juce::Rectangle<float> b, juce::Colour bioGlow)
{
    const auto violetGlow = juce::Colour (0xffb866e8);
    const auto goldGlow   = juce::Colour (0xffd8e878);

    // Colony 1: Violet Puffball Cluster (bottom-left)
    {
        const float px = b.getX() + 65.0f, py = b.getBottom() - 60.0f;
        const float puffScale = 1.0f + 0.25f * view.sporeEject;

        glow (g, { px, py }, 28.0f * puffScale, violetGlow, 0.35f + 0.45f * view.sporeEject);
        g.setColour (juce::Colour (0xff653288));
        g.fillEllipse (px - 14.0f * puffScale, py - 14.0f * puffScale, 28.0f * puffScale, 28.0f * puffScale);
        g.setColour (violetGlow.withAlpha (0.85f));
        g.drawEllipse (px - 14.0f * puffScale, py - 14.0f * puffScale, 28.0f * puffScale, 28.0f * puffScale, 1.2f);
        g.setColour (juce::Colour (0xff201030));
        g.fillEllipse (px - 3.0f, py - 10.0f * puffScale, 6.0f, 3.5f);

        g.setColour (juce::Colour (0xff552875));
        g.fillEllipse (px + 14.0f, py + 2.0f, 16.0f, 16.0f);
        g.setColour (violetGlow.withAlpha (0.7f));
        g.drawEllipse (px + 14.0f, py + 2.0f, 16.0f, 16.0f, 1.0f);
    }

    // Colony 2: Bioluminescent Shelf / Bracket Fungi (left rock wall & right ledges)
    {
        for (int i = 0; i < 3; ++i)
        {
            const float sx = b.getRight() - 32.0f - (float) i * 8.0f;
            const float sy = b.getCentreY() - 30.0f + (float) i * 26.0f;
            const float sw = 36.0f - (float) i * 6.0f;
            const float sh = 12.0f;

            juce::Path shelf;
            shelf.addRoundedRectangle (sx, sy, sw, sh, 4.0f);
            glow (g, { sx + sw * 0.5f, sy + sh * 0.5f }, 24.0f, bioGlow, 0.4f);
            g.setColour (juce::Colour (0xff1b554e));
            g.fillPath (shelf);

            g.setColour (bioGlow.withAlpha (0.85f));
            g.strokePath (shelf, juce::PathStrokeType (1.2f));
            g.drawLine (juce::Line<float> (sx + 4.0f, sy + 4.0f, sx + sw - 6.0f, sy + 4.0f), 1.0f);
        }

        {
            const float sx = b.getX() + 15.0f, sy = b.getCentreY() + 45.0f;
            juce::Path shelf;
            shelf.addRoundedRectangle (sx, sy, 34.0f, 11.0f, 4.0f);
            glow (g, { sx + 17.0f, sy + 5.5f }, 20.0f, bioGlow, 0.35f);
            g.setColour (juce::Colour (0xff1b554e));
            g.fillPath (shelf);
            g.setColour (bioGlow.withAlpha (0.8f));
            g.strokePath (shelf, juce::PathStrokeType (1.1f));
        }
    }

    // Colony 3: Slender Spindle Toadstools (right foreground)
    {
        const float tx = b.getRight() - 90.0f, ty = b.getBottom() - 55.0f;
        const float sway = std::sin ((float) time * 1.5f) * 3.0f;

        for (int i = 0; i < 3; ++i)
        {
            const float ox = (float) (i - 1) * 14.0f;
            const float h  = 30.0f + (float) (i == 1 ? 12.0f : 0.0f);

            g.setColour (juce::Colour (0xff32665a));
            g.drawLine (juce::Line<float> (tx + ox, ty, tx + ox + sway * 0.5f, ty - h), 1.6f);

            const float capX = tx + ox + sway * 0.5f, capY = ty - h;
            glow (g, { capX, capY }, 18.0f, goldGlow, 0.35f);

            juce::Path bell;
            bell.startNewSubPath (capX - 8.0f, capY + 3.0f);
            bell.quadraticTo (capX, capY - 10.0f, capX + 8.0f, capY + 3.0f);
            bell.quadraticTo (capX, capY + 1.0f, capX - 8.0f, capY + 3.0f);
            bell.closeSubPath();

            g.setColour (juce::Colour (0xff245044));
            g.fillPath (bell);
            g.setColour (goldGlow.withAlpha (0.9f));
            g.strokePath (bell, juce::PathStrokeType (1.2f));
        }
    }
}

//------------------------------------------------------------------------------
// Paint The Myconid Sovereign (with Zuggtmoy's Taint Corruption Mode)
//------------------------------------------------------------------------------
void MyconidMap::drawSovereign (juce::Graphics& g, juce::Point<float> c, float s, juce::Colour bioGlow)
{
    const auto violet = juce::Colour (0xffb866e8);
    const auto gold   = juce::Colour (0xffd8e878);
    const auto taintNeon = juce::Colour (0xffff1493);

    const float pulse = capBreath * 0.15f;
    const float scale = s * (1.0f + pulse);
    const float tK = view.taint;

    // 1. Fleshy Stalk & Mantle
    {
        const float stalkTopY = c.y - 10.0f * scale;
        const float stalkBotY = c.y + 115.0f * scale;

        juce::Path trunk;
        trunk.startNewSubPath (c.x - 22.0f * scale, stalkTopY);
        trunk.quadraticTo (c.x - 14.0f * scale, c.y + 45.0f * scale, c.x - 32.0f * scale, stalkBotY);
        trunk.lineTo (c.x + 32.0f * scale, stalkBotY);
        trunk.quadraticTo (c.x + 14.0f * scale, c.y + 45.0f * scale, c.x + 22.0f * scale, stalkTopY);
        trunk.closeSubPath();

        const auto trunkBase = juce::Colour (0xff122b28).interpolatedWith (juce::Colour (0xff2d0818), tK);
        g.setColour (trunkBase);
        g.fillPath (trunk);
        g.setColour (bioGlow.darker (0.4f));
        g.strokePath (trunk, juce::PathStrokeType (1.4f));

        // Corrupted twitching tendrils if Zuggtmoy's Taint is active
        if (tK > 0.05f)
        {
            for (float side : { -1.0f, 1.0f })
            {
                juce::Path tendril;
                const float rootY = c.y + 35.0f * scale;
                const float wag = std::sin ((float) time * 6.0f + side) * 12.0f * tK;
                tendril.startNewSubPath (c.x + side * 16.0f * scale, rootY);
                tendril.quadraticTo (c.x + side * (35.0f + wag) * scale, rootY + 15.0f,
                                     c.x + side * (45.0f - wag) * scale, rootY + 35.0f);
                g.setColour (taintNeon.withAlpha (0.75f * tK));
                g.strokePath (tendril, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        }

        // Vertical fiber striations on the trunk
        for (float side : { -1.0f, -0.5f, 0.0f, 0.5f, 1.0f })
        {
            const float ox = side * 14.0f * scale;
            g.setColour (bioGlow.withAlpha (0.35f + 0.3f * capBreath));
            g.drawLine (juce::Line<float> (c.x + ox * 0.6f, stalkTopY + 5.0f, c.x + ox * 1.4f, stalkBotY - 8.0f), 1.1f);
        }

        // Fungal collar (Annulus ring)
        juce::Path collar;
        collar.addRoundedRectangle (c.x - 28.0f * scale, stalkTopY + 8.0f * scale, 56.0f * scale, 14.0f * scale, 6.0f);
        g.setColour (juce::Colour (0xff1e463d).interpolatedWith (juce::Colour (0xff4a1028), tK));
        g.fillPath (collar);
        g.setColour (bioGlow.withAlpha (0.75f));
        g.strokePath (collar, juce::PathStrokeType (1.2f));

        // Twin sensory eye-spores
        const float eyeY = stalkTopY + 24.0f * scale;
        for (float es : { -1.0f, 1.0f })
        {
            const float ex = c.x + es * 10.0f * scale;
            glow (g, { ex, eyeY }, 12.0f, bioGlow, 0.6f + 0.4f * capBreath);
            g.setColour (tK > 0.4f ? taintNeon : juce::Colour (0xfff0ffff));
            g.fillEllipse (ex - 2.5f, eyeY - 3.5f, 5.0f, 7.0f);
        }
    }

    // 2. The Sovereign's Majestic Cap
    {
        const float capW = 150.0f * scale;
        const float capH = 80.0f * scale;
        const float capY = c.y - 45.0f * scale;

        // Radiant bioluminescent aura around the cap
        glow (g, { c.x, capY + 10.0f }, capW * 0.75f, bioGlow, 0.35f + 0.45f * capBreath);
        glow (g, { c.x, capY - 15.0f }, capW * 0.6f, violet, 0.25f + 0.35f * capBreath);

        // Underside gill bed
        juce::Path gills;
        gills.startNewSubPath (c.x - capW * 0.48f, capY + 20.0f);
        gills.quadraticTo (c.x, capY + 34.0f, c.x + capW * 0.48f, capY + 20.0f);
        gills.lineTo (c.x, capY + 5.0f);
        gills.closeSubPath();
        g.setColour (juce::Colour (0xff0a1816));
        g.fillPath (gills);

        for (int i = -14; i <= 14; ++i)
        {
            const float u = (float) i / 14.0f;
            const float gx = c.x + u * capW * 0.46f;
            const float gy = capY + 20.0f + (1.0f - std::abs (u)) * 12.0f;
            g.setColour (bioGlow.withAlpha (0.4f + 0.4f * capBreath));
            g.drawLine (juce::Line<float> (c.x, capY + 8.0f, gx, gy), 1.0f);
        }

        // Main sweeping outer cap
        juce::Path cap;
        cap.startNewSubPath (c.x - capW * 0.5f, capY + 22.0f);
        cap.cubicTo (c.x - capW * 0.45f, capY - capH * 0.5f,
                     c.x - capW * 0.25f, capY - capH,
                     c.x, capY - capH);
        cap.cubicTo (c.x + capW * 0.25f, capY - capH,
                     c.x + capW * 0.45f, capY - capH * 0.5f,
                     c.x + capW * 0.5f, capY + 22.0f);
        cap.quadraticTo (c.x + capW * 0.25f, capY + 16.0f, c.x, capY + 24.0f);
        cap.quadraticTo (c.x - capW * 0.25f, capY + 16.0f, c.x - capW * 0.5f, capY + 22.0f);
        cap.closeSubPath();

        const auto capTop = juce::Colour (0xff4b2c6d).interpolatedWith (juce::Colour (0xff7a0e3c), tK);
        const auto capBot = juce::Colour (0xff1b564e).interpolatedWith (juce::Colour (0xff3d1222), tK);
        juce::ColourGradient capGrad (capTop, c.x, capY - capH, capBot, c.x, capY + 22.0f, false);
        g.setGradientFill (capGrad);
        g.fillPath (cap);
        g.setColour (bioGlow);
        g.strokePath (cap, juce::PathStrokeType (1.8f));

        // Radiating bioluminescent vein patterns across the cap surface
        for (int v = -5; v <= 5; ++v)
        {
            if (v == 0) continue;
            const float dir = (float) v / 5.0f;
            juce::Path vein;
            vein.startNewSubPath (c.x, capY - capH + 12.0f);
            vein.quadraticTo (c.x + dir * capW * 0.22f, capY - capH * 0.35f,
                              c.x + dir * capW * 0.44f, capY + 18.0f);
            g.setColour ((v % 2 == 0 ? bioGlow : violet).withAlpha (0.6f + 0.35f * capBreath));
            g.strokePath (vein, juce::PathStrokeType (1.3f));
        }

        // Concentric tiered growth rings on the crown
        for (float cr : { 0.25f, 0.45f, 0.65f })
        {
            juce::Path ring;
            const float rw = capW * cr * 0.55f;
            const float rh = capH * cr * 0.45f;
            ring.addEllipse (c.x - rw, capY - capH * 0.75f - rh * 0.3f, rw * 2.0f, rh * 2.0f);
            g.setColour (gold.withAlpha (0.45f + 0.3f * capBreath));
            g.strokePath (ring, juce::PathStrokeType (1.1f));
        }
    }
}

//------------------------------------------------------------------------------
// Paint Spore Particles: Drifting twinkling bioluminescent clouds
//------------------------------------------------------------------------------
void MyconidMap::drawSporeParticles (juce::Graphics& g, juce::Point<float> c, juce::Colour bioGlow)
{
    (void) c;
    const auto violet = juce::Colour (0xffb866e8);
    const auto gold   = juce::Colour (0xffd8e878);
    const auto emerald= juce::Colour (0xff48f078);

    for (const auto& sp : spores)
    {
        const float twinkle = 0.55f + 0.45f * std::sin (sp.phase);
        const float a = juce::jlimit (0.0f, 1.0f, sp.alpha * twinkle);

        juce::Colour col = bioGlow;
        if (sp.type == 1) col = violet;
        else if (sp.type == 2) col = gold;
        else if (sp.type == 3) col = emerald;

        glow (g, { sp.x, sp.y }, sp.radius * 4.0f, col, a * 0.45f);
        g.setColour (juce::Colours::white.withAlpha (a));
        g.fillEllipse (sp.x - sp.radius * 0.5f, sp.y - sp.radius * 0.5f, sp.radius, sp.radius);
    }
}

//------------------------------------------------------------------------------
// Main Paint Entry Point
//------------------------------------------------------------------------------
void MyconidMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto b = getLocalBounds().toFloat();
    const auto sovereignCenter = juce::Point<float> (b.getCentreX(), b.getCentreY() - 10.0f);
    const auto rootPoint = juce::Point<float> (b.getCentreX(), b.getBottom() - 80.0f);

    // Compute dynamic bioluminescent color modulated by Zuggtmoy's Taint
    const auto cyanBase = juce::Colour (0xff3bf0c8);
    const auto taintMagenta = juce::Colour (0xffff1493);
    const auto bioGlow = cyanBase.interpolatedWith (taintMagenta, view.taint);

    // 1. Cavern backdrop & stalactites
    drawCavernBackdrop (g, b, bioGlow);
    drawStalactites (g, b, bioGlow);
    drawFairyRing (g, sovereignCenter, bioGlow);
    drawMossyGround (g, b);

    // 2. Hyphae Network and Satellite Colonies
    drawHyphaeNetwork (g, rootPoint, bioGlow);
    drawSatelliteColonies (g, b, bioGlow);

    // 3. The Sovereign
    drawSovereign (g, sovereignCenter, 1.0f, bioGlow);

    // 4. Drifting Spore Cloud
    drawSporeParticles (g, sovereignCenter, bioGlow);

    // 5. Interactive Drag Cursor (Spores up/down, Rapport sideways)
    {
        const float x = b.getX() + 24.0f + (b.getWidth() - 48.0f) * param (pRapport) / 100.0f;
        const float y = b.getBottom() - 30.0f - (b.getHeight() - 70.0f) * param (pSpores) / 100.0f;

        glow (g, { x, y }, 16.0f, bioGlow, 0.4f);
        g.setColour (bioGlow.withAlpha (0.9f));
        g.drawEllipse (x - 6.0f, y - 6.0f, 12.0f, 12.0f, 1.4f);
        g.fillEllipse (x - 2.0f, y - 2.0f, 4.0f, 4.0f);
    }

    // 6. Header/Footer telemetry overlays
    g.setFont (skc::sans (9.5f, true));
    g.setColour (skc::dim);
    const juce::String casteStr = kSporeTypes[juce::jlimit (0, kNumSporeTypes - 1, (int) std::lround (param (pSporeType)))];
    juce::String status = "CASTE: " + casteStr.toUpperCase();
    if (view.taint > 0.05f) status += "  -  TAINT " + juce::String ((int) std::lround (view.taint * 100.0f)) + "%";
    if (view.vortexAmount > 0.05f) status += "  -  VORTEX " + juce::String ((int) std::lround (view.vortexAmount * 100.0f)) + "%";

    g.drawText (status,
                juce::Rectangle<float> (b.getRight() - 250.0f, b.getBottom() - 22.0f, 238.0f, 12.0f),
                juce::Justification::centredRight, false);

    infoBox (g, { 12.0f, 10.0f, 280.0f, 22.0f }, "Drag: Spores / Rapport  -  Click: Spore Puff", false);
    endClip (g);
}

void MyconidMap::mouseDown (const juce::MouseEvent& e)
{
    dragStart = e.position;
    dragBegin (pSpores, pRapport);
    emitBurst (e.position, 24);
    repaint();
}

void MyconidMap::mouseDrag (const juce::MouseEvent& e)
{
    dragSet (pSpores, dragV0 - (e.position.y - dragStart.y) / 4.0f);
    dragSet (pRapport, dragH0 + (e.position.x - dragStart.x) / 4.0f);
}

void MyconidMap::mouseUp (const juce::MouseEvent&) { dragEnd(); }
void MyconidMap::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pSpores, pRapport }); }

//==============================================================================
MyconidEditor::MyconidEditor (MyconidProcessor& p)
    : Editor (p, { "My", "conid", "the fungal spore network",
                   "MYCONID", "THE SPORE NETWORK",
                   { "COLONY", "RAPPORT", "PACIFY", "TRANCE", "OUTPUT" },
                   sk::ui::Emblem::leaf, 0 }),
      typed (p), map (p)
{
    setMap (map);

    // Four headline Grimoire sigil knobs
    knob (pSpores, "Spores");
    knob (pMelding, "Melding");
    knob (pRot, "Rot");
    knob (pBloom, "Bloom");

    // Page 0: COLONY
    heading (0, "THE SOVEREIGN & CASTE");
    choices (0, pSporeType, 4);
    row (0, pCapSize);
    choices (0, pPuffRate, 4);
    heading (0, "CIRCLE DANCE (TEMPO SYNC)");
    choices (0, pPuffSync, 3);
    heading (0, "SUBTERRANEAN SPREAD");
    row (0, pColonySpread);
    row (0, pSporeDrift);
    note (0, "Circle Dance locks spore bursts to host tempo. Cap Size shifts its acoustic body resonance.", 3);

    // Page 1: RAPPORT & FAIRY RING VORTEX
    heading (1, "ACOUSTIC TELEPATHY");
    row (1, pRapport, "Level");
    row (1, pCrossBleed, "Cross-Bleed");
    heading (1, "MYCELIAL HYPHAE");
    row (1, pNetworkNodes, "Conduits");
    row (1, pHyphaeDelay, "Delay");
    choices (1, pCavityTune, 4);
    heading (1, "FAIRY RING ORBITAL VORTEX");
    row (1, pVortex, "Vortex");
    row (1, pVortexRate, "Rate");
    note (1, "Fairy Ring sweeps hyphae reflections and spore particles in a 360-degree orbital rotation around you.", 3);

    // Page 2: PACIFY
    heading (2, "VELVET TRANSIENT MELTER");
    row (2, pPacify, "Soften");
    row (2, pSloth, "Inertia");
    heading (2, "MOSS BED DAMPING");
    row (2, pMossCutoff, "Cutoff");
    choices (2, pMeltTone, 3);
    note (2, "Pacifying spores dissolve aggressive peaks and harsh transients into soft, pillowy subterranean moss.", 3);

    // Page 3: TRANCE, ZUGGTMOY'S TAINT & RESURRECT
    heading (3, "HALLUCINOGEN PHANTASM");
    row (3, pHallucinate, "Flutter");
    row (3, pPhantasmRate, "Rate");
    heading (3, "ZUGGTMOY'S TAINT");
    row (3, pTaint, "Corruption");
    heading (3, "ANIMATING SPORES");
    row (3, pResurrect, "Sprouts");
    choices (3, pResurrectSync, 4);
    row (3, pDecayFlutter, "Grain Jitter");
    note (3, "Zuggtmoy's Taint infuses demonic wavefolding and chaotic ring mod, turning the colony toxic and aggressive.", 3);

    // Page 4: OUTPUT
    heading (4, "LEVELS & FIELD");
    row (4, pMix);
    row (4, pWidth);
    row (4, pOutput);
    row (4, pCeiling);
}

void MyconidEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("CASTE");
    values.add (kSporeTypes[juce::jlimit (0, kNumSporeTypes - 1, (int) std::lround (typed.getParam (pSporeType)))]);

    labels.add ("F0");
    myc::Dsp::View vw;
    if (typed.copyView (vw) && vw.f0 > 0.0f)
        values.add (juce::String ((int) std::lround (vw.f0)) + " Hz");
    else
        values.add ("-");

    labels.add ("SPORES");
    values.add (juce::String ((int) std::lround (typed.getParam (pSpores))) + " %");

    rightLabel = "MELDING";
    rightValue = juce::String ((int) std::lround (typed.getParam (pMelding))) + " %";
}
