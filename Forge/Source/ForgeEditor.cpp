#include "ForgeEditor.h"
#include <algorithm>
#include <cmath>
#include <functional>

using namespace frg;

namespace
{
    void forgePalette()
    {
        // Dark metallic forge with molten amber accents
        skc::classic() = {
            juce::Colour (0xff0a0908), juce::Colour (0xff1a1816), juce::Colour (0xff060403), juce::Colour (0xff3a3530),
            juce::Colour (0xff4a423a), juce::Colour (0xffd0c0b0), juce::Colour (0xff7a6a5a), juce::Colour (0xffffa040),
            juce::Colour (0xffd0c0b0), juce::Colour (0xffc43a14), juce::Colour (0xff261c16), juce::Colour (0xfff0e0d0),
            juce::Colour (0xffff8020), juce::Colour (0xff1a140d), juce::Colour (0xff403020)
        };
        skc::grimoireAccent() = { juce::Colour (0xffffa040), juce::Colour (0xffffd080), juce::Colour (0xffc9a46a), juce::Colour (0xff1f1a10) };
    }

    constexpr float kPi = juce::MathConstants<float>::pi;
    constexpr float kTwoPi = juce::MathConstants<float>::twoPi;

    void setParamPlain (sk::SkProcessorBase& proc, int index, float plain)
    {
        if (auto* p = proc.state->getParameter (proc.info (index).id))
        {
            const auto& in = proc.info (index);
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (in.lo, in.hi, plain)));
            p->endChangeGesture();
        }
    }

    juce::Font monoFont (float h)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, juce::Font::plain)).withExtraKerningFactor (0.08f);
    }

    // furnace colour: dull red, orange, then white-hot
    juce::Colour heatColour (float h)
    {
        h = juce::jlimit (0.0f, 1.0f, h);
        const juce::Colour red (0xffb02a14), orange (0xffff8a20), white (0xfffff0c8);
        return h < 0.5f ? red.interpolatedWith (orange, h * 2.0f) : orange.interpolatedWith (white, (h - 0.5f) * 2.0f);
    }

    juce::Colour materialColour (int m)
    {
        switch (m)
        {
            case 1:  return juce::Colour (0xffd8e4f0);   // mercury
            case 2:  return juce::Colour (0xffffb830);   // gold
            case 3:  return juce::Colour (0xff7dff3a);   // vitriol
            default: return juce::Colour (0xff7488ac);   // lead
        }
    }

    juce::Path gearPath (juce::Point<float> c, float rOut, float rIn, int teeth, float angle)
    {
        juce::Path p;
        const float pitch = kTwoPi / (float) teeth;
        for (int i = 0; i < teeth; ++i)
        {
            const float a = angle + (float) i * pitch;
            const float as[4] = { a - 0.40f * pitch, a - 0.20f * pitch, a + 0.20f * pitch, a + 0.40f * pitch };
            const float rs[4] = { rIn, rOut, rOut, rIn };
            for (int k = 0; k < 4; ++k)
            {
                const juce::Point<float> pt (c.x + std::cos (as[k]) * rs[k], c.y + std::sin (as[k]) * rs[k]);
                if (i == 0 && k == 0) p.startNewSubPath (pt); else p.lineTo (pt);
            }
        }
        p.closeSubPath();
        return p;
    }
}

//==============================================================================
ForgeMap::ForgeMap (ForgeProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
    buildTree();
}

void ForgeMap::resized() {}

void ForgeMap::buildTree()
{
    tree.clear();
    juce::Random rnd (21);
    std::function<void (float, float, float, float, int)> grow = [&] (float x, float y, float ang, float len, int level)
    {
        if (level > 6) return;
        const float x1 = x + std::cos (ang) * len, y1 = y + std::sin (ang) * len;
        tree.push_back ({ x, y, x1, y1, level, rnd.nextFloat() });
        const int kids = level < 2 ? 2 : (rnd.nextFloat() < 0.35f ? 3 : 2);
        for (int k = 0; k < kids; ++k)
        {
            const float spread = ((float) k - (float) (kids - 1) * 0.5f) * (0.55f + 0.2f * rnd.nextFloat()) + (rnd.nextFloat() - 0.5f) * 0.25f;
            grow (x1, y1, ang + spread, len * (0.74f + 0.06f * rnd.nextFloat()), level + 1);
        }
    };
    grow (0.5f, 0.97f, -kPi * 0.5f, 0.17f, 0);
}

juce::Rectangle<float> ForgeMap::chipRect (int i) const
{
    const float w = (float) getWidth(), h = (float) getHeight();
    const float cw = 78.0f, gap = 8.0f, total = 4.0f * cw + 3.0f * gap;
    return { (w - total) * 0.5f + (float) i * (cw + gap), h - 34.0f, cw, 22.0f };
}

void ForgeMap::emitSparks (juce::Point<float> at, int n, bool strike)
{
    static juce::Random rnd (9);
    for (int i = 0; i < n && sparks.size() < 220; ++i)
    {
        Spark s;
        s.x = at.x + (rnd.nextFloat() - 0.5f) * 8.0f;
        s.y = at.y;
        const float a = strike ? -kPi * (0.15f + 0.7f * rnd.nextFloat()) : -kPi * (0.3f + 0.4f * rnd.nextFloat());
        const float sp = strike ? 2.0f + 5.0f * rnd.nextFloat() : 0.8f + 2.0f * rnd.nextFloat();
        s.vx = std::cos (a) * sp * (strike ? 1.4f : 0.8f);
        s.vy = std::sin (a) * sp;
        s.maxLife = s.life = (strike ? 0.7f : 1.1f) * (0.5f + rnd.nextFloat());
        s.size = 1.0f + 1.6f * rnd.nextFloat();
        s.strike = strike;
        sparks.push_back (s);
    }
}

//------------------------------------------------------------------------------
void ForgeMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    const float w = (float) getWidth(), h = (float) getHeight();
    const float dt = 1.0f / 30.0f;

    envSm    += (view.env - envSm) * 0.4f;
    clunkSm  += (view.clunk - clunkSm) * 0.6f;
    hitSm    += (view.hit - hitSm) * 0.5f;
    steamSm  += (view.steam - steamSm) * 0.3f;
    crackleSm += (view.crackle - crackleSm) * 0.5f;
    levelSm  += (view.level - levelSm) * 0.4f;

    if (view.mode != shownMode) { shownMode = view.mode; modeFade = 0.0f; sparks.clear(); puffs.clear(); bubbles.clear(); }
    modeFade = juce::jmin (1.0f, modeFade + dt * 4.0f);

    const float pres = typed.getParam (pPressure) * 0.01f;
    const float heat = typed.getParam (pHeat) * 0.01f;
    const float melt = typed.getParam (pMelt);
    const float spores = typed.getParam (pSpores) * 0.01f;
    const float growth = typed.getParam (pGrowth) * 0.01f;
    const float corrode = typed.getParam (pCorrode) * 0.01f;
    static juce::Random rnd (3);

    gearAngle += (0.3f + 2.8f * pres + 3.0f * envSm) * dt;

    const bool hitNow = view.hit > 0.85f && lastHit <= 0.85f;
    lastHit = view.hit;

    if (shownMode == 0)
    {
        if (hitNow) emitSparks ({ w * 0.80f, h * 0.76f }, 14, true);
        if (clunkSm > 0.6f && rnd.nextFloat() < 0.35f) emitSparks ({ w * 0.80f, h * 0.76f }, 2, true);
        // a trickle of embers from the furnace
        if (rnd.nextFloat() < 0.15f + 0.5f * heat + 0.5f * envSm) emitSparks ({ w * (0.2f + 0.6f * rnd.nextFloat()), h * 0.97f }, 1, false);
        // steam from the pipes while there is sound
        if (rnd.nextFloat() < (0.08f + 0.9f * steamSm) * (0.3f + pres) && puffs.size() < 70)
            puffs.push_back ({ w * (rnd.nextBool() ? 0.09f : 0.15f), h * 0.13f, (rnd.nextFloat() - 0.3f) * 0.5f, -0.5f - rnd.nextFloat() * 0.7f, 5.0f + rnd.nextFloat() * 5.0f, 1.0f });
    }
    else if (shownMode == 1)
    {
        // spores rise from the tips
        const float rate = (0.05f + 0.9f * spores) * (0.4f + 0.8f * envSm + 0.3f);
        if (rnd.nextFloat() < rate && sparks.size() < 160)
        {
            const auto& sg = tree[(size_t) rnd.nextInt ((int) tree.size())];
            if ((float) sg.level <= growth * 6.5f)
                emitSparks ({ sg.x1 * w, sg.y1 * h }, 1, false);
        }
        if (hitNow) for (int i = 0; i < 6; ++i) emitSparks ({ w * (0.3f + 0.4f * rnd.nextFloat()), h * (0.4f + 0.4f * rnd.nextFloat()) }, 1, false);
    }
    else
    {
        const float cx = w * 0.5f, top = h * 0.46f;
        const float rate = 0.12f + 0.7f * envSm + 0.25f * (std::abs (melt) / 24.0f);
        if (rnd.nextFloat() < rate && bubbles.size() < 60)
        {
            const float size = juce::jlimit (2.0f, 13.0f, 7.5f - melt * 0.22f + (rnd.nextFloat() - 0.5f) * 3.0f);
            bubbles.push_back ({ cx + (rnd.nextFloat() - 0.5f) * w * 0.26f, top + h * 0.20f, size, 0.5f + (melt + 24.0f) * 0.03f + rnd.nextFloat() * 0.8f, 1.0f });
        }
        if (hitNow) for (int i = 0; i < 4; ++i) bubbles.push_back ({ cx + (rnd.nextFloat() - 0.5f) * w * 0.2f, top + h * 0.2f, 5.0f + rnd.nextFloat() * 6.0f, 1.2f + rnd.nextFloat(), 1.0f });
        // acid fumes
        if (view.material == 3 && rnd.nextFloat() < 0.1f + 0.5f * corrode && puffs.size() < 70)
            puffs.push_back ({ cx + (rnd.nextFloat() - 0.5f) * w * 0.28f, top - 4.0f, (rnd.nextFloat() - 0.5f) * 0.4f, -0.4f - rnd.nextFloat() * 0.5f, 6.0f + rnd.nextFloat() * 8.0f, 1.0f });
    }

    for (auto& s : sparks)
    {
        s.x += s.vx; s.y += s.vy;
        if (s.strike) { s.vy += 0.22f; s.vx *= 0.985f; }
        else { s.vy -= 0.01f; s.vx += (rnd.nextFloat() - 0.5f) * 0.12f; }
        s.life -= dt;
    }
    sparks.erase (std::remove_if (sparks.begin(), sparks.end(), [w, h] (const Spark& s) { return s.life <= 0.0f || s.x < -10.0f || s.x > w + 10.0f || s.y > h + 10.0f || s.y < -10.0f; }), sparks.end());

    for (auto& p : puffs) { p.x += p.vx; p.y += p.vy; p.r += 0.35f; p.life -= dt * 0.7f; }
    puffs.erase (std::remove_if (puffs.begin(), puffs.end(), [] (const Puff& p) { return p.life <= 0.0f; }), puffs.end());

    for (auto& b : bubbles) { b.y -= b.vy * 1.3f; b.life -= dt * (0.9f + 0.6f); }
    bubbles.erase (std::remove_if (bubbles.begin(), bubbles.end(), [h] (const Bubble& b) { return b.life <= 0.0f || b.y < h * 0.40f; }), bubbles.end());
}

//------------------------------------------------------------------------------
void ForgeMap::paintBackdrop (juce::Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff050302), 0.0f, 0.0f, juce::Colour (0xff120d09), 0.0f, h, false));
    g.fillRect (0.0f, 0.0f, w, h);

    // iron rafters
    g.setColour (juce::Colour (0xff0b0806));
    for (int i = 0; i < 5; ++i) g.fillRect (w * ((float) i / 5.0f) + 10.0f, 0.0f, 5.0f, h * 0.26f);
    g.fillRect (0.0f, h * 0.06f, w, 6.0f);
    g.fillRect (0.0f, h * 0.20f, w, 3.0f);

    // the glow of the engine behind everything
    juce::Colour core = shownMode == 0 ? heatColour (typed.getParam (pHeat) * 0.01f)
                      : shownMode == 1 ? juce::Colour (0xff4ad88a) : materialColour (view.material);
    const float strength = 0.16f + 0.3f * envSm + (shownMode == 0 ? 0.25f * typed.getParam (pHeat) * 0.01f : 0.0f);
    glow (g, { w * 0.5f, h * 0.98f }, w * 0.62f, core, strength);
}

void ForgeMap::paintSparks (juce::Graphics& g)
{
    for (const auto& s : sparks)
    {
        const float t = juce::jlimit (0.0f, 1.0f, s.life / s.maxLife);
        juce::Colour c;
        if (shownMode == 1) c = juce::Colour (0xffbaff9a).interpolatedWith (juce::Colour (0xff2a8a5a), 1.0f - t);
        else if (shownMode == 2) c = materialColour (view.material).interpolatedWith (juce::Colours::white, 0.3f * t);
        else c = juce::Colour (0xfffff0b8).interpolatedWith (juce::Colour (0xffd02a10), 1.0f - t);
        if (t > 0.3f) glow (g, { s.x, s.y }, s.size * 4.0f, c, 0.35f * t);
        g.setColour (c.withAlpha (0.35f + 0.65f * t));
        g.fillEllipse (s.x - s.size * 0.5f, s.y - s.size * 0.5f, s.size, s.size);
    }
}

//------------------------------------------------------------------------------
void ForgeMap::paintIronclad (juce::Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    const float u = juce::jmin (w / 540.0f, h / 360.0f);
    const float heat = typed.getParam (pHeat) * 0.01f, pres = typed.getParam (pPressure) * 0.01f, oil = typed.getParam (pOil) * 0.01f;
    const auto hc = heatColour (heat);

    // three meshing gears
    const juce::Point<float> c1 (w * 0.23f, h * 0.60f);
    const float r1 = 62.0f * u, r2 = 44.0f * u, r3 = 56.0f * u;
    const juce::Point<float> c2 = c1 + juce::Point<float> (std::cos (-0.62f), std::sin (-0.62f)) * (r1 + r2 - 5.0f * u);
    const juce::Point<float> c3 = c2 + juce::Point<float> (std::cos (0.42f), std::sin (0.42f)) * (r2 + r3 - 5.0f * u);
    struct G { juce::Point<float> c; float r; int teeth; float dir; float off; };
    const G gears[3] = { { c1, r1, 16, 1.0f, 0.0f }, { c2, r2, 11, -1.0f, kPi / 11.0f }, { c3, r3, 15, 1.0f, 0.3f } };
    const float base = gearAngle;
    for (int i = 0; i < 3; ++i)
    {
        const auto& gr = gears[i];
        const float a = gr.dir * base * (16.0f / (float) gr.teeth) + gr.off;
        const auto path = gearPath (gr.c, gr.r, gr.r - 10.0f * u, gr.teeth, a);
        glow (g, gr.c, gr.r * 1.4f, hc, 0.08f + 0.22f * heat);
        g.setColour (juce::Colour (0xff1a1410));
        g.fillPath (path);
        g.setColour (juce::Colour (0xff6a5a4a).interpolatedWith (hc, 0.35f * heat + 0.2f * envSm));
        g.strokePath (path, juce::PathStrokeType (1.6f));
        // spokes and hub
        g.setColour (juce::Colour (0xff3a3028));
        for (int s = 0; s < 5; ++s)
        {
            const float sa = a + (float) s * kTwoPi / 5.0f;
            g.drawLine (gr.c.x + std::cos (sa) * gr.r * 0.22f, gr.c.y + std::sin (sa) * gr.r * 0.22f,
                        gr.c.x + std::cos (sa) * (gr.r - 12.0f * u), gr.c.y + std::sin (sa) * (gr.r - 12.0f * u), 3.0f);
        }
        g.setColour (juce::Colour (0xff0a0705));
        g.fillEllipse (gr.c.x - gr.r * 0.2f, gr.c.y - gr.r * 0.2f, gr.r * 0.4f, gr.r * 0.4f);
        g.setColour (hc.withAlpha (0.4f + 0.5f * envSm));
        g.drawEllipse (gr.c.x - gr.r * 0.2f, gr.c.y - gr.r * 0.2f, gr.r * 0.4f, gr.r * 0.4f, 1.2f);
    }

    // pipes and steam
    for (float px : { 0.09f, 0.15f })
    {
        g.setColour (juce::Colour (0xff201812));
        g.fillRect (w * px - 5.0f, 0.0f, 10.0f, h * 0.13f);
        g.setColour (juce::Colour (0xff4a3c2e));
        g.drawRect (w * px - 5.0f, 0.0f, 10.0f, h * 0.13f, 1.0f);
        g.fillRect (w * px - 8.0f, h * 0.12f, 16.0f, 5.0f);
    }
    for (const auto& p : puffs)
    {
        g.setColour (juce::Colour (0xffd8d0c8).withAlpha (0.12f * p.life));
        g.fillEllipse (p.x - p.r, p.y - p.r, p.r * 2.0f, p.r * 2.0f);
    }

    // the hydraulic hammer and the anvil
    const float ax = w * 0.80f, anvilTop = h * 0.78f;
    const float headY = anvilTop - 18.0f * u - 74.0f * u * (1.0f - clunkSm);
    g.setColour (juce::Colour (0xff2a2018));
    g.fillRect (ax - 4.0f * u, 0.0f, 8.0f * u, headY);
    g.setColour (juce::Colour (0xff5a4a3a));
    g.drawRect (ax - 4.0f * u, 0.0f, 8.0f * u, headY, 1.0f);
    juce::Path head;
    head.addRoundedRectangle (ax - 30.0f * u, headY, 60.0f * u, 18.0f * u, 3.0f);
    g.setColour (juce::Colour (0xff1c1510));
    g.fillPath (head);
    g.setColour (hc.withAlpha (0.35f + 0.6f * clunkSm));
    g.strokePath (head, juce::PathStrokeType (1.5f));
    juce::Path anvil;
    anvil.startNewSubPath (ax - 44.0f * u, anvilTop);
    anvil.lineTo (ax + 44.0f * u, anvilTop);
    anvil.lineTo (ax + 30.0f * u, anvilTop + 12.0f * u);
    anvil.lineTo (ax + 18.0f * u, anvilTop + 12.0f * u);
    anvil.lineTo (ax + 24.0f * u, anvilTop + 34.0f * u);
    anvil.lineTo (ax - 24.0f * u, anvilTop + 34.0f * u);
    anvil.lineTo (ax - 18.0f * u, anvilTop + 12.0f * u);
    anvil.lineTo (ax - 30.0f * u, anvilTop + 12.0f * u);
    anvil.closeSubPath();
    g.setColour (juce::Colour (0xff17110d));
    g.fillPath (anvil);
    g.setColour (juce::Colour (0xff6a5848));
    g.strokePath (anvil, juce::PathStrokeType (1.4f));
    if (clunkSm > 0.05f) glow (g, { ax, anvilTop - 2.0f }, 46.0f * u, hc, 0.7f * clunkSm);

    // gauges: oil and pressure
    for (int k = 0; k < 2; ++k)
    {
        const juce::Point<float> gc (w * (0.07f + 0.115f * (float) k), h * 0.90f);
        const float gr = 20.0f * u;
        const float v = k == 0 ? oil : pres;
        g.setColour (juce::Colour (0xff0c0907));
        g.fillEllipse (gc.x - gr, gc.y - gr, gr * 2.0f, gr * 2.0f);
        g.setColour (juce::Colour (0xff6a5848));
        g.drawEllipse (gc.x - gr, gc.y - gr, gr * 2.0f, gr * 2.0f, 1.6f);
        for (int t = 0; t <= 8; ++t)
        {
            const float a = kPi * 0.75f + kPi * 1.5f * ((float) t / 8.0f);
            g.setColour (juce::Colour (0xff4a3c2e));
            g.drawLine (gc.x + std::cos (a) * gr * 0.78f, gc.y + std::sin (a) * gr * 0.78f, gc.x + std::cos (a) * gr * 0.92f, gc.y + std::sin (a) * gr * 0.92f, 1.0f);
        }
        const float na = kPi * 0.75f + kPi * 1.5f * v;
        g.setColour (k == 0 ? juce::Colour (0xffe0a040) : juce::Colour (0xffe05a30));
        g.drawLine (gc.x, gc.y, gc.x + std::cos (na) * gr * 0.8f, gc.y + std::sin (na) * gr * 0.8f, 2.0f);
        g.setColour (juce::Colour (0xff7a6a5a));
        g.setFont (monoFont (8.0f));
        g.drawText (k == 0 ? "OIL" : "PRESS", juce::Rectangle<float> (gc.x - 24.0f, gc.y + gr + 1.0f, 48.0f, 10.0f), juce::Justification::centred, false);
    }
}

//------------------------------------------------------------------------------
void ForgeMap::paintMycelium (juce::Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    const float growth = typed.getParam (pGrowth) * 0.01f, decay = typed.getParam (pDecay) * 0.01f;
    const float para = typed.getParam (pParasite) * 0.01f, spores = typed.getParam (pSpores) * 0.01f;
    const juce::Colour live (0xff62f0a0), rotten (0xff8a6a3a);
    const juce::Colour col = live.interpolatedWith (rotten, decay * 0.75f);

    // soil
    juce::Path soil;
    soil.startNewSubPath (0.0f, h);
    soil.lineTo (0.0f, h * 0.93f);
    soil.quadraticTo (w * 0.25f, h * 0.90f, w * 0.5f, h * 0.94f);
    soil.quadraticTo (w * 0.75f, h * 0.98f, w, h * 0.92f);
    soil.lineTo (w, h);
    soil.closeSubPath();
    g.setColour (juce::Colour (0xff0a0806));
    g.fillPath (soil);

    // the tree grows with Growth
    const float reach = growth * 6.6f;
    for (const auto& sg : tree)
    {
        const float f = juce::jlimit (0.0f, 1.0f, reach - (float) sg.level);
        if (f <= 0.0f) continue;
        const float x0 = sg.x0 * w, y0 = sg.y0 * h;
        const float x1 = x0 + (sg.x1 * w - x0) * f, y1 = y0 + (sg.y1 * h - y0) * f;
        const float thick = 3.4f - 0.45f * (float) sg.level;
        // a pulse runs up every cord with your sound
        const float pulse = std::fmod ((float) time * 0.9f + sg.phase + 0.12f * (float) sg.level, 1.0f);
        const float lit = 0.25f + 0.55f * envSm * (0.4f + 0.6f * std::sin (pulse * kPi));
        g.setColour (col.withAlpha (juce::jlimit (0.0f, 1.0f, lit)));
        g.drawLine (x0, y0, x1, y1, juce::jmax (0.8f, thick));
        if (f > 0.99f && sg.level >= 5)
        {
            glow (g, { x1, y1 }, 9.0f, col, 0.2f + 0.5f * spores * (0.5f + 0.5f * std::sin ((float) time * 2.0f + sg.phase * 9.0f)));
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.fillEllipse (x1 - 1.4f, y1 - 1.4f, 2.8f, 2.8f);
        }
        // parasite: crackles run along the cords
        if (crackleSm > 0.05f && (int) (sg.phase * 97.0f) % 5 == (int) (time * 12.0) % 5)
        {
            g.setColour (juce::Colour (0xffff7a3a).withAlpha (0.9f * crackleSm));
            g.drawLine (x0, y0, x1, y1, 1.4f);
        }
    }
    glow (g, { w * 0.5f, h * 0.94f }, 60.0f, col, 0.25f + 0.3f * envSm);
    (void) para;
}

//------------------------------------------------------------------------------
void ForgeMap::paintCrucible (juce::Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    const float u = juce::jmin (w / 540.0f, h / 360.0f);
    const int mat = juce::jlimit (0, 3, view.material);
    const float shift = typed.getParam (pShift) * 0.01f, corrode = typed.getParam (pCorrode) * 0.01f, melt = typed.getParam (pMelt);
    const juce::Colour liq = materialColour (mat);
    const float cx = w * 0.5f, top = h * 0.46f, bowlW = w * 0.36f, bowlH = h * 0.34f;

    // fire under the cauldron
    for (int i = -3; i <= 3; ++i)
    {
        const float fx = cx + (float) i * bowlW * 0.14f;
        const float fl = 0.5f + 0.5f * std::sin ((float) time * (7.0f + (float) i) + (float) i * 1.7f);
        juce::Path flame;
        flame.startNewSubPath (fx - 9.0f * u, h * 0.84f);
        flame.quadraticTo (fx - 4.0f * u, h * 0.84f - (14.0f + 14.0f * fl) * u, fx + (float) (i % 2) * 3.0f, h * 0.84f - (24.0f + 18.0f * fl + 14.0f * envSm) * u);
        flame.quadraticTo (fx + 4.0f * u, h * 0.84f - (12.0f + 10.0f * fl) * u, fx + 9.0f * u, h * 0.84f);
        flame.closeSubPath();
        g.setColour (juce::Colour (0xffff7a20).withAlpha (0.55f));
        g.fillPath (flame);
    }
    glow (g, { cx, h * 0.80f }, bowlW * 0.9f, juce::Colour (0xffff6a20), 0.28f + 0.2f * envSm);

    // the bowl
    juce::Path bowl;
    bowl.startNewSubPath (cx - bowlW * 0.5f, top);
    bowl.cubicTo (cx - bowlW * 0.55f, top + bowlH * 0.8f, cx - bowlW * 0.25f, top + bowlH * 1.05f, cx, top + bowlH * 1.05f);
    bowl.cubicTo (cx + bowlW * 0.25f, top + bowlH * 1.05f, cx + bowlW * 0.55f, top + bowlH * 0.8f, cx + bowlW * 0.5f, top);
    bowl.closeSubPath();

    g.saveState();
    g.reduceClipRegion (bowl);
    // liquid fills the bowl up to a level set by Shift
    const float level = top + bowlH * (0.55f - 0.30f * shift);
    juce::Path liquidArea = bowl;
    g.setColour (juce::Colour (0xff0a0807));
    g.fillPath (bowl);
    g.saveState();
    g.reduceClipRegion (juce::Rectangle<int> (0, (int) level - 6, (int) w, (int) h));
    g.setGradientFill (juce::ColourGradient (liq.withAlpha (0.95f), cx, level, liq.darker (0.7f).withAlpha (0.95f), cx, top + bowlH * 1.05f, false));
    g.fillPath (liquidArea);
    g.restoreState();

    // the surface moves with your sound
    juce::Path surf;
    surf.startNewSubPath (cx - bowlW * 0.5f, level);
    for (int i = 0; i <= 40; ++i)
    {
        const float x = cx - bowlW * 0.5f + bowlW * (float) i / 40.0f;
        const float wave = std::sin ((float) time * (2.0f + 0.5f * (melt + 24.0f) * 0.1f) + (float) i * 0.5f) * (1.0f + 5.0f * envSm);
        surf.lineTo (x, level + wave);
    }
    g.setColour (liq.interpolatedWith (juce::Colours::white, 0.45f).withAlpha (0.9f));
    g.strokePath (surf, juce::PathStrokeType (1.8f));
    if (mat == 1) // mercury: a mirror sheen
    {
        g.setColour (juce::Colours::white.withAlpha (0.18f + 0.15f * envSm));
        g.fillRect (cx - bowlW * 0.32f, level + 6.0f, bowlW * 0.64f, 2.0f);
    }
    if (mat == 2) // gold: sparkles
    {
        static juce::Random sp (4);
        for (int i = 0; i < 5; ++i)
        {
            const float sx = cx + (sp.nextFloat() - 0.5f) * bowlW * 0.7f, sy = level + 4.0f + sp.nextFloat() * (bowlH * 0.3f);
            g.setColour (juce::Colours::white.withAlpha (0.2f + 0.5f * sp.nextFloat() * (0.4f + envSm)));
            g.fillRect (sx, sy, 1.6f, 1.6f);
        }
    }
    if (mat == 3 || corrode > 0.4f) // corrosion pits
    {
        for (int i = 0; i < (int) (3 + 8 * corrode); ++i)
        {
            const float px = cx + std::sin ((float) i * 12.9f) * bowlW * 0.36f, py = level + 10.0f + std::fmod ((float) i * 17.3f, bowlH * 0.4f);
            g.setColour (juce::Colour (0xff04140a).withAlpha (0.6f));
            g.fillEllipse (px, py, 4.0f + (float) (i % 3) * 2.0f, 3.0f);
        }
    }
    // bubbles
    for (const auto& b : bubbles)
    {
        if (b.y < level - 4.0f) continue;
        g.setColour (liq.interpolatedWith (juce::Colours::white, 0.5f).withAlpha (0.55f * b.life));
        g.drawEllipse (b.x - b.r, b.y - b.r, b.r * 2.0f, b.r * 2.0f, 1.2f);
        g.setColour (juce::Colours::white.withAlpha (0.25f * b.life));
        g.fillEllipse (b.x - b.r * 0.4f, b.y - b.r * 0.5f, b.r * 0.4f, b.r * 0.3f);
    }
    g.restoreState();

    g.setColour (juce::Colour (0xff5a4a3a));
    g.strokePath (bowl, juce::PathStrokeType (3.0f));
    g.setColour (liq.withAlpha (0.55f));
    g.strokePath (bowl, juce::PathStrokeType (1.0f));
    // the rim and handles
    g.setColour (juce::Colour (0xff7a6a5a));
    g.fillRect (cx - bowlW * 0.53f, top - 4.0f, bowlW * 1.06f, 5.0f);

    // fumes above the bowl
    for (const auto& p : puffs)
    {
        g.setColour (liq.withAlpha (0.12f * p.life));
        g.fillEllipse (p.x - p.r, p.y - p.r, p.r * 2.0f, p.r * 2.0f);
    }

    // the four materials
    g.setFont (monoFont (9.0f));
    static const char* const names[4] = { "LEAD", "MERCURY", "GOLD", "VITRIOL" };
    const int cur = (int) std::lround (typed.getParam (pMaterial));
    for (int i = 0; i < 4; ++i)
    {
        const auto r = chipRect (i);
        const bool on = i == cur;
        const auto c = materialColour (i);
        g.setColour (juce::Colour (0xff0b0806).withAlpha (0.85f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (c.withAlpha (on ? 0.95f : 0.35f));
        g.drawRoundedRectangle (r, 4.0f, on ? 1.6f : 1.0f);
        g.fillEllipse (r.getX() + 8.0f, r.getCentreY() - 3.5f, 7.0f, 7.0f);
        g.setColour (juce::Colours::white.withAlpha (on ? 0.9f : 0.45f));
        g.drawText (names[i], r.withTrimmedLeft (18.0f), juce::Justification::centredLeft, false);
    }
}

//------------------------------------------------------------------------------
void ForgeMap::paintHud (juce::Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    static const char* const modes[3] = { "IRONCLAD", "MYCELIUM", "CRUCIBLE" };
    static const char* const mats[4] = { "LEAD", "MERCURY", "GOLD", "VITRIOL" };
    const juce::Colour label = juce::Colours::white.withAlpha (0.30f), value = juce::Colours::white.withAlpha (0.72f);
    const juce::Colour ac = shownMode == 0 ? heatColour (0.45f + 0.5f * typed.getParam (pHeat) * 0.01f)
                          : shownMode == 1 ? juce::Colour (0xff62f0a0) : materialColour (view.material);

    g.setColour (ac.withAlpha (0.7f));
    g.setFont (monoFont (10.5f).withExtraKerningFactor (0.4f));
    g.drawText ("F O R G E", juce::Rectangle<float> (14.0f, 10.0f, 200.0f, 14.0f), juce::Justification::centredLeft, false);

    struct Line { const char* l; juce::String v; };
    const Line lines[] = {
        { "ENGINE", modes[juce::jlimit (0, 2, view.mode)] },
        { shownMode == 2 ? "MATERIAL" : "HITS", shownMode == 2 ? juce::String (mats[juce::jlimit (0, 3, view.material)]) : juce::String (view.hit > 0.5f ? "STRIKE" : "--") },
        { "INPUT",  juce::String::formatted ("%03d", juce::roundToInt (envSm * 100.0f)) },
        { "OUTPUT", juce::String::formatted ("%03d", juce::roundToInt (levelSm * 100.0f)) }
    };
    g.setFont (monoFont (9.5f));
    float y = 12.0f;
    for (const auto& l : lines)
    {
        g.setColour (label);
        g.drawText (l.l, juce::Rectangle<float> (w - 170.0f, y, 80.0f, 12.0f), juce::Justification::centredRight, false);
        g.setColour (value);
        g.drawText (l.v, juce::Rectangle<float> (w - 84.0f, y, 74.0f, 12.0f), juce::Justification::centredRight, false);
        y += 13.0f;
    }

    g.setColour (label);
    g.setFont (monoFont (9.0f));
    const char* hint = shownMode == 0 ? "drag: pressure / heat" : shownMode == 1 ? "drag: growth / spores" : "drag: shift / melt   click a chip: material";
    g.drawText (hint, juce::Rectangle<float> (14.0f, 26.0f, 300.0f, 12.0f), juce::Justification::centredLeft, false);

    // output meter along the bottom edge
    g.setColour (juce::Colour (0xff1a1410));
    g.fillRect (0.0f, h - 3.0f, w, 3.0f);
    g.setColour (ac.withAlpha (0.9f));
    g.fillRect (0.0f, h - 3.0f, w * juce::jlimit (0.0f, 1.0f, levelSm), 3.0f);
}

//------------------------------------------------------------------------------
void ForgeMap::paint (juce::Graphics& g)
{
    beginClip (g);
    paintBackdrop (g);
    if (shownMode == 0) paintIronclad (g);
    else if (shownMode == 1) paintMycelium (g);
    else paintCrucible (g);
    paintSparks (g);

    // dark vignette
    const float w = (float) getWidth(), h = (float) getHeight();
    const juce::Colour dk (0xff020101);
    g.setGradientFill (juce::ColourGradient (dk.withAlpha (0.8f), 0.0f, 0.0f, dk.withAlpha (0.0f), w * 0.18f, 0.0f, false));
    g.fillRect (0.0f, 0.0f, w * 0.18f, h);
    g.setGradientFill (juce::ColourGradient (dk.withAlpha (0.8f), w, 0.0f, dk.withAlpha (0.0f), w * 0.82f, 0.0f, false));
    g.fillRect (w * 0.82f, 0.0f, w * 0.18f, h);
    if (modeFade < 1.0f)
    {
        g.setColour (dk.withAlpha (1.0f - modeFade));
        g.fillRect (0.0f, 0.0f, w, h);
    }
    if (haveView) paintHud (g);
    endClip (g);
}

//------------------------------------------------------------------------------
void ForgeMap::mouseDown (const juce::MouseEvent& e)
{
    if (shownMode == 2)
        for (int i = 0; i < 4; ++i)
            if (chipRect (i).contains (e.position))
            {
                setParamPlain (proc, pMaterial, (float) i);
                dragMode = -1;
                return;
            }
    dragStart = e.position;
    dragMode = shownMode;
    if (shownMode == 0) dragBegin (pHeat, pPressure);
    else if (shownMode == 1) dragBegin (pSpores, pGrowth);
    else dragBegin (pMelt, pShift);
}

void ForgeMap::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMode < 0) return;
    const float dx = e.position.x - dragStart.x, dy = e.position.y - dragStart.y;
    if (dragMode == 0) { dragSet (pHeat, dragV0 - dy / 3.0f); dragSet (pPressure, dragH0 + dx / 4.0f); }
    else if (dragMode == 1) { dragSet (pSpores, dragV0 - dy / 3.0f); dragSet (pGrowth, dragH0 + dx / 4.0f); }
    else { dragSet (pMelt, dragV0 - dy / 5.0f); dragSet (pShift, dragH0 + dx / 4.0f); }
}

void ForgeMap::mouseDoubleClick (const juce::MouseEvent&)
{
    if (shownMode == 0) resetParams ({ pHeat, pPressure });
    else if (shownMode == 1) resetParams ({ pSpores, pGrowth });
    else resetParams ({ pMelt, pShift });
}

//==============================================================================
ForgeEditor::ForgeEditor (ForgeProcessor& p)
    : Editor (p, { "THE", "FORGE", "INDUSTRIAL TRANSMUTER", "FORGE", "INDUSTRIAL TRANSMUTER", { "IRONCLAD", "MYCELIUM", "CRUCIBLE", "OUTPUT" }, sk::ui::Emblem::flame, 1 }),
      typed (p), forgeMap (p)
{
    setMap (forgeMap);

    knob (pHeat, "HEAT");
    knob (pSpores, "SPORES");
    knob (pMelt, "MELT");
    knob (pMix, "MIX");

    // The tabs are the engines: click one and that engine runs.
    heading (0, "STEEL AND STEAM");
    row (0, pOil, "Oil");
    row (0, pHeat, "Heat");
    row (0, pPressure, "Pressure");
    row (0, pClunks, "Clunks");
    note (0, "Oil darkens and damps the plates. Pressure chugs the gears and rings the steel. Every hit of your sound drops a hydraulic clunk.", 4);

    heading (1, "SPORES AND ROT");
    row (1, pSpores, "Spores");
    row (1, pGrowth, "Growth");
    row (1, pDecay, "Decay");
    row (1, pParasite, "Parasite");
    note (1, "Spores shimmer an octave and a fifth up. Growth smears and widens (mono too). Parasite crackles only while you play.", 4);

    heading (2, "THE MELT");
    choices (2, pMaterial, 2);
    row (2, pMelt, "Melt");
    row (2, pShift, "Shift");
    row (2, pCorrode, "Corrode");
    note (2, "Melt shifts the pitch, Shift blends it with your own sound, and Corrode pushes the chosen material harder.", 3);

    heading (3, "MASTER FORGE");
    row (3, pMix, "Mix");
    row (3, pOutput, "Output");
    row (3, pCeiling, "Ceiling");
    outputSection (3);
    button (3, "RESEED", [this] { typed.reroll(); });

    finish();
    ready = true;
    tabNow = juce::jlimit (0, 2, (int) std::lround (typed.getParam (pMode)));
    selectTab (tabNow);
}

void ForgeEditor::tabChanged (int index)
{
    if (! ready || index > 2) return;
    tabNow = index;
    if ((int) std::lround (typed.getParam (pMode)) != index)
        setParamPlain (typed, pMode, (float) index);
}

// a preset or automation changed the engine: follow it with the tab
void ForgeEditor::tick()
{
    if (! ready) return;
    const int m = juce::jlimit (0, 2, (int) std::lround (typed.getParam (pMode)));
    if (m != tabNow && tabNow <= 2) selectTab (m);
}

void ForgeEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    static const char* const mats[4] = { "Lead", "Mercury", "Gold", "Vitriol" };
    const int m = juce::jlimit (0, 2, (int) std::lround (typed.getParam (pMode)));
    labels.add ("ENGINE");
    values.add (kModes[m]);
    labels.add ("MATERIAL");
    values.add (m == 2 ? mats[juce::jlimit (0, 3, (int) std::lround (typed.getParam (pMaterial)))] : "-");
    rightLabel = "MIX";
    rightValue = juce::String ((int) std::lround (typed.getParam (pMix))) + " %";
}

juce::AudioProcessorEditor* ForgeTraits::createEditor (sk::SkProcessorBase& p)
{
    forgePalette();
    return sk::ui::makeEditor<ForgeEditor> (static_cast<ForgeProcessor&> (p));
}
