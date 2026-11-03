#include "LegionEditor.h"
#include "SkBank.h"

using namespace lgn;

namespace
{
    constexpr float maxMetres = 200.0f;
    constexpr float twoPi = juce::MathConstants<float>::twoPi;
    constexpr float pi = juce::MathConstants<float>::pi;

    void legionPalette()
    {
        // Classic: blued steel, parchment and a crimson banner
        skc::classic() = { juce::Colour (0xff0e1116), juce::Colour (0xff161b22), juce::Colour (0xff141a21), juce::Colour (0xff2b3440),
                           juce::Colour (0xff3a4656), juce::Colour (0xffe2e4e6), juce::Colour (0xff8f98a3), juce::Colour (0xffb9c6d6),
                           juce::Colour (0xff8aa4c4), juce::Colour (0xffc23b4a), juce::Colour (0xff27313d), juce::Colour (0xfff2f6ff),
                           juce::Colour (0xffe0803a), juce::Colour (0xff161b22), juce::Colour (0xff2c3a4c) };
        // Grimoire: this plugin's own colour, a war-banner crimson over steel
        // (ember belongs to Warband)
        skc::grimoireAccent() = { juce::Colour (0xffd2404f), juce::Colour (0xfff06a76), juce::Colour (0xffb8c4d2), juce::Colour (0xff22080c) };
    }

    // the three banners: their own colours on the table
    juce::Colour bannerColour (int b)
    {
        switch (b)
        {
            case 1:  return skc::steel;
            case 2:  return skc::brass.interpolatedWith (skc::spark, 0.3f);
            default: return skc::rust;
        }
    }

    const char* bannerNumeral (int b) { return b == 0 ? "I" : (b == 1 ? "II" : "III"); }
}

juce::AudioProcessorEditor* LegionTraits::createEditor (sk::SkProcessorBase& p)
{
    legionPalette();
    return sk::ui::makeEditor<LegionEditor> (static_cast<LegionProcessor&> (p));
}

//==============================================================================
LegionMap::LegionMap (LegionProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

juce::Point<float> LegionMap::centre() const { return { getWidth() * 0.5f, getHeight() * 0.53f }; }
float LegionMap::maxRadius() const { return getHeight() * 0.47f - 8.0f; }

float LegionMap::toRadius (float m) const { return maxRadius() * std::sqrt (juce::jlimit (0.0f, maxMetres, m) / maxMetres); }

float LegionMap::toMetres (float r) const
{
    const float u = juce::jlimit (0.0f, 1.0f, r / juce::jmax (1.0f, maxRadius()));
    return u * u * maxMetres;
}

juce::Point<float> LegionMap::toScreen (float xm, float ym) const
{
    const auto c = centre();
    const float r = std::hypot (xm, ym);
    if (r < 1.0e-4f) return c;
    const float rp = toRadius (r);
    return { c.x + xm / r * rp, c.y - ym / r * rp };
}

// the banner stands just behind its front rank, at the legion's distance
juce::Point<float> LegionMap::bannerPoint (int b) const
{
    const float az = haveView ? view.bannerAz[b] : param (pBearing1 + b) * pi / 180.0f;
    const float d = juce::jmax (1.5f, haveView ? view.bannerDist[b] : param (pDistance));   // as seen from where you are now
    return toScreen (d * std::sin (az), d * std::cos (az));
}

int LegionMap::bannerAt (juce::Point<float> p) const
{
    const int n = haveView ? view.banners : juce::roundToInt (param (pBanners));
    int best = -1;
    float bestD = 16.0f;
    for (int b = 0; b < n; ++b)
    {
        const auto q = bannerPoint (b) + juce::Point<float> (5.0f, -14.0f);   // the flag, not the foot
        const float d = juce::jmin (q.getDistanceFrom (p), bannerPoint (b).getDistanceFrom (p));
        if (d < bestD) { bestD = d; best = b; }
    }
    return best;
}

void LegionMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    pulse = 0.85f * pulse + 0.15f * juce::jlimit (0.0f, 1.0f, view.onset);

    for (int i = 0; i < NE; ++i)
    {
        const auto& e = view.e[(size_t) i];
        if (e.gain < 0.01f) { act[(size_t) i] *= 0.8f; placed[(size_t) i] = false; continue; }
        const auto p = toScreen (e.x, e.y);
        if (! placed[(size_t) i]) { shown[(size_t) i] = p; placed[(size_t) i] = true; }
        shown[(size_t) i] += (p - shown[(size_t) i]) * 0.4f;
        const float target = std::pow (juce::jlimit (0.0f, 1.0f, e.act), 0.7f);
        act[(size_t) i] += (target - act[(size_t) i]) * (target > act[(size_t) i] ? 0.6f : 0.15f);
    }
}

void LegionMap::drawShield (juce::Graphics& g, juce::Point<float> p, float facing, float s, float a, float alpha, juce::Colour c)
{
    // a kite shield, its point toward the listener
    const auto tf = juce::AffineTransform::rotation (facing).translated (p.x, p.y);
    juce::Path sh;
    sh.startNewSubPath (-s, -s * 0.9f);
    sh.quadraticTo (0.0f, -s * 1.25f, s, -s * 0.9f);
    sh.quadraticTo (s * 0.95f, s * 0.4f, 0.0f, s * 1.5f);
    sh.quadraticTo (-s * 0.95f, s * 0.4f, -s, -s * 0.9f);
    sh.closeSubPath();

    g.setColour (skc::mapBg.withAlpha (0.7f * alpha));
    g.fillPath (sh, juce::AffineTransform::translation (1.0f, 1.5f).followedBy (tf));
    g.setColour (c.darker (0.6f - 0.5f * a).withAlpha (alpha * (0.55f + 0.4f * a)));
    g.fillPath (sh, tf);
    g.setColour (c.brighter (0.2f + 0.6f * a).withAlpha (alpha * (0.5f + 0.5f * a)));
    g.strokePath (sh, juce::PathStrokeType (juce::jmax (0.8f, s * 0.18f)), tf);

    // the boss lights as the copy answers
    const auto boss = juce::Point<float> (0.0f, -s * 0.15f).transformedBy (tf);
    const float br = juce::jmax (0.8f, s * 0.28f);
    g.setColour (skc::spark.withAlpha (alpha * (0.2f + 0.8f * a)));
    g.fillEllipse (boss.x - br, boss.y - br, br * 2.0f, br * 2.0f);
}

void LegionMap::drawBanner (juce::Graphics& g, int b, juce::Point<float> p, bool hot)
{
    const auto col = bannerColour (b);
    const float wave = std::sin ((float) time * 3.2f + (float) b * 1.7f) * (1.5f + 3.0f * (haveView ? view.wind : 0.0f));

    // pole
    g.setColour (skc::text.withAlpha (0.75f));
    g.drawLine (p.x, p.y, p.x, p.y - 26.0f, 1.6f);
    g.fillEllipse (p.x - 2.0f, p.y - 29.0f, 4.0f, 4.0f);
    // the cloth, swallow-tailed, moving in the wind
    juce::Path f;
    f.startNewSubPath (p.x, p.y - 25.0f);
    f.quadraticTo (p.x + 9.0f, p.y - 27.0f + wave * 0.4f, p.x + 19.0f, p.y - 25.0f + wave);
    f.lineTo (p.x + 14.0f, p.y - 19.0f + wave * 0.8f);
    f.lineTo (p.x + 19.0f, p.y - 13.0f + wave);
    f.quadraticTo (p.x + 9.0f, p.y - 15.0f + wave * 0.4f, p.x, p.y - 13.0f);
    f.closeSubPath();
    if (hot) glow (g, { p.x + 9.0f, p.y - 19.0f }, 24.0f, col, 0.35f);
    g.setColour (col.withAlpha (0.92f));
    g.fillPath (f);
    g.setColour (col.brighter (0.5f));
    g.strokePath (f, juce::PathStrokeType (1.0f));

    g.setColour (skc::mapBg);
    g.setFont (skc::sans (9.0f, true));
    g.drawText (bannerNumeral (b), juce::Rectangle<float> (p.x + 1.0f, p.y - 24.0f, 13.0f, 10.0f), juce::Justification::centred);
}

void LegionMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g);
    const auto c = centre();
    const float maxR = maxRadius();

    // the field: trampled ground, fixed
    juce::Random tr (7101);
    for (int i = 0; i < 70; ++i)
    {
        const float x = tr.nextFloat() * (float) getWidth(), y = tr.nextFloat() * (float) getHeight();
        const float s = 1.5f + tr.nextFloat() * 2.5f;
        g.setColour (skc::tree.withAlpha (0.6f));
        if (i % 3 == 0) g.fillEllipse (x - s * 0.5f, y - s * 0.3f, s, s * 0.6f);
        else { g.drawLine (x, y, x - s * 0.4f, y - s, 1.0f); g.drawLine (x, y, x + s * 0.5f, y - s * 0.9f, 1.0f); }
    }

    // wind: streaks drifting across the table
    if (haveView && view.wind > 0.01f)
    {
        juce::Random wr (99);
        for (int i = 0; i < 18; ++i)
        {
            const float speed = 30.0f + wr.nextFloat() * 50.0f;
            const float y = wr.nextFloat() * (float) getHeight();
            const float len = 18.0f + wr.nextFloat() * 30.0f;
            const float x = std::fmod (wr.nextFloat() * 900.0f + (float) time * speed, (float) getWidth() + 120.0f) - 60.0f;
            const float wob = std::sin ((float) time * 1.3f + (float) i) * 3.0f;
            g.setColour (skc::text.withAlpha (0.10f * view.wind));
            g.drawLine (x, y + wob, x + len, y + wob - 2.0f, 1.0f);
        }
    }

    // distance rings
    for (float m : { 5.0f, 15.0f, 40.0f, 100.0f, 200.0f })
    {
        const float r = toRadius (m);
        dashedRing (g, c, r, 0.22f - m / 1600.0f);
        ringLabel (g, { c.x + r * 0.71f + 4.0f, c.y - r * 0.71f }, juce::String (juce::roundToInt (m)) + " M");
    }

    // the speakers this output feeds, as runes on the outer ring
    {
        const int mode = haveView ? view.mode : typed.getOutputMode();
        std::vector<float> az;
        if (mode == (int) sk::OutMode::surround71)      az = { -30, 30, 0, -90, 90, -150, 150 };
        else if (mode == (int) sk::OutMode::surround51) az = { -30, 30, 0, -110, 110 };
        else                                             az = { -30, 30 };
        const float r = maxR + 1.0f;
        for (float a : az)
        {
            const float t = a * pi / 180.0f;
            const juce::Point<float> p { c.x + r * std::sin (t), c.y - r * std::cos (t) };
            juce::Path d;
            d.addTriangle (p.x, p.y - 5.0f, p.x + 4.0f, p.y, p.x - 4.0f, p.y);
            d.addTriangle (p.x - 4.0f, p.y, p.x + 4.0f, p.y, p.x, p.y + 5.0f);
            g.setColour (skc::brass.withAlpha (0.25f + 0.5f * outNow));
            g.fillPath (d);
        }
    }

    // cliffs: a ridge behind you, at Cliff Distance, facing the host
    if (haveView && view.cliffs > 0.01f)
    {
        const float back = view.bannerAz[0] + pi;
        const float r = toRadius (view.cliffDist) - 4.0f;
        juce::Path ridge;
        const int n = 26;
        for (int k = 0; k <= n; ++k)
        {
            const float t = back - 0.7f + 1.4f * (float) k / (float) n;
            const float jag = (k % 2 ? 5.0f : 0.0f) + 2.0f * std::sin ((float) k * 2.3f);
            const float rr = r + jag;
            const juce::Point<float> p { c.x + rr * std::sin (t), c.y - rr * std::cos (t) };
            if (k == 0) ridge.startNewSubPath (p); else ridge.lineTo (p);
        }
        g.setColour (skc::dim.withAlpha (0.25f + 0.5f * view.cliffs));
        g.strokePath (ridge, juce::PathStrokeType (2.0f, juce::PathStrokeType::mitered));
        const juce::Point<float> lp { c.x + (r - 14.0f) * std::sin (back), c.y - (r - 14.0f) * std::cos (back) };
        g.setFont (skc::sans (9.0f));
        g.drawText ("CLIFFS", juce::Rectangle<float> (lp.x - 30.0f, lp.y - 6.0f, 60.0f, 12.0f), juce::Justification::centred);
    }

    // haze: past 100% Spread the legion stops being points and fills the air
    if (haveView && view.spread > 1.0f)
    {
        const float h = juce::jlimit (0.0f, 1.0f, view.spread - 1.0f);
        const float r = toRadius (view.dist + view.depth * 0.5f) + 18.0f;
        juce::ColourGradient cg (skc::steel.withAlpha (0.02f), c.x, c.y, skc::steel.withAlpha (0.0f), c.x + r, c.y, true);
        cg.addColour (0.75, skc::steel.withAlpha (0.16f * h));
        g.setGradientFill (cg);
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    }

    // the charge: chevrons running from the start line to Halt At
    if (haveView && param (pCharge) > 0.5f && view.charge < 0.995f)
    {
        const float from = param (pDistance), to = param (pHalt);
        for (int b = 0; b < view.banners; ++b)
        {
            const float az = view.bannerAz[b];
            for (int k = 0; k < 3; ++k)
            {
                const float u = std::fmod ((float) time * 0.6f + (float) k / 3.0f, 1.0f);
                const float m = from + (to - from) * u;
                const float r = toRadius (m);
                const juce::Point<float> p { c.x + r * std::sin (az), c.y - r * std::cos (az) };
                const float dir = to < from ? 1.0f : -1.0f;   // point toward you on a charge
                const auto tf = juce::AffineTransform::rotation (az + (dir > 0 ? pi : 0.0f)).translated (p.x, p.y);
                juce::Path ch;
                ch.startNewSubPath (-6.0f, 3.0f); ch.lineTo (0.0f, -3.0f); ch.lineTo (6.0f, 3.0f);
                g.setColour (skc::rust.withAlpha (0.55f * std::sin (u * pi)));
                g.strokePath (ch, juce::PathStrokeType (1.6f), tf);
            }
        }
    }

    // the onset ring: every hit runs out from you to the front rank
    if (haveView && pulse > 0.02f)
    {
        const float r = toRadius (view.dist);
        g.setColour (skc::rust.withAlpha (0.08f + 0.3f * pulse));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f + 2.0f * pulse);
    }

    // the legion: farthest first
    if (haveView)
    {
        std::array<int, NE> order {};
        for (int i = 0; i < NE; ++i) order[(size_t) i] = i;
        std::sort (order.begin(), order.end(), [this] (int a, int b)
        {
            return std::hypot (view.e[(size_t) a].x, view.e[(size_t) a].y) > std::hypot (view.e[(size_t) b].x, view.e[(size_t) b].y);
        });

        const float pointAlpha = view.spread > 1.0f ? 1.0f - 0.55f * juce::jlimit (0.0f, 1.0f, view.spread - 1.0f) : 1.0f;
        for (int i : order)
        {
            const auto& e = view.e[(size_t) i];
            if (e.gain < 0.01f || ! placed[(size_t) i]) continue;
            const float r = std::hypot (e.x, e.y);
            const float near = 1.0f - juce::jlimit (0.0f, 1.0f, std::sqrt (r / maxMetres));
            const float s = 3.4f * (0.6f + 0.7f * near);
            const auto p = shown[(size_t) i];
            const float facing = std::atan2 (c.x - p.x, p.y - c.y);   // point toward you
            const float a = act[(size_t) i];
            const auto col = bannerColour (juce::jlimit (0, NBan - 1, e.banner));
            if (a > 0.08f) glow (g, p, s * (3.0f + 4.0f * a), col, 0.25f * a * e.gain);
            drawShield (g, p, facing, s, a, juce::jlimit (0.2f, 1.0f, e.gain) * pointAlpha, col);
        }
    }

    // banners on top, where you can grab them
    {
        const int n = haveView ? view.banners : juce::roundToInt (param (pBanners));
        for (int b = 0; b < n; ++b) drawBanner (g, b, bannerPoint (b), b == dragBanner);
    }

    drawListener (g, c);

    // legend and hints
    const int f = juce::jlimit (0, 7, haveView ? view.formation : juce::roundToInt (param (pFormation)));
    const int soldiers = haveView ? view.soldiers : juce::roundToInt (param (pSize));
    const int md = juce::jlimit (0, kMoodCount - 1, haveView ? view.mood : juce::roundToInt (param (pMood)));
    legend (g, { 12.0f, 12.0f }, { { skc::rust, 3.5f, false, juce::String (soldiers) + " soldiers, " + juce::String (kFormations[f]).toLowerCase() + ", " + juce::String (kMoods[md]).toLowerCase() },
                                   { skc::spark, 2.0f, false, "Lit shields: stepping or striking" } });
    infoBox (g, { (float) getWidth() - 256.0f, 12.0f, 244.0f, 52.0f },
             "Drag a banner to aim it\nDrag the field: distance, wheel all\n(walk away from the start and the field is fixed)");

    if (haveView && view.foldListen)
        infoBox (g, { c.x - 110.0f, (float) getHeight() - 36.0f, 220.0f, 24.0f }, "LISTENING TO THE FOLD-DOWN");

    // Legion makes no sounds of its own: say so until it has some
    if (haveView)
    {
        int have = 0;
        for (auto len : view.slotLen) if (len > 0.0f) ++have;
        if (view.armed >= 0)
            infoBox (g, { c.x - 190.0f, c.y + 46.0f, 380.0f, 34.0f },
                     juce::String ("LISTENING FOR ") + juce::String (kBankNames[juce::jlimit (0, kBanks - 1, view.armed)]).toUpperCase()
                         + ": play sounds into the input until its slots are full.", false);
        else if (have == 0)
            infoBox (g, { c.x - 190.0f, c.y + 46.0f, 380.0f, 46.0f },
                     "BRING YOUR OWN SOUNDS. Legion makes none itself. Open the SOUNDS tab and load footsteps, gear, "
                     "fighting, voices, drums and horns, or click a bank's name and play things into the input. A bank with nothing in it stays silent.", false);

        // the simulation, at a glance
        const juce::String t = juce::String (juce::roundToInt (view.spm)) + " STEPS/MIN   " + juce::String (kEnvironments[juce::jlimit (0, kEnvCount - 1, view.environment)]).toUpperCase()
                             + (view.fight > 0.05f ? "   FIGHTING " + juce::String (juce::roundToInt (view.fight * 100.0f)) + "%" : juce::String ("   WALKING"));
        infoBox (g, { c.x - 150.0f, 12.0f, 300.0f, 22.0f }, t);
        g.setColour (skc::brass.withAlpha (0.2f + 0.8f * view.step));
        g.fillEllipse (c.x - 150.0f - 14.0f, 18.0f, 8.0f, 8.0f);

        // the chant ringing out from the ranks
        if (view.cry > 0.02f)
        {
            const float r = toRadius (view.dist) * (1.0f + 0.25f * (1.0f - view.cry));
            g.setColour (skc::spark.withAlpha (0.5f * view.cry));
            g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f + 3.0f * view.cry);
        }
    }

    // Walk: where you are on your route, and the tide
    if (haveView)
    {
        const bool away = std::abs (view.lx) + std::abs (view.ly) > 0.5f;
        const bool tided = std::abs (view.tide) > 0.04f;
        if (away || tided)
        {
            const juce::String t = (away ? "WALKED " + juce::String (juce::roundToInt (std::hypot (view.lx, view.ly))) + " M" : juce::String())
                                 + (away && tided ? "   " : "")
                                 + (tided ? "TIDE " + juce::String (view.tide > 0.0f ? "+" : "") + juce::String (juce::roundToInt (view.tide * 100.0f)) : juce::String());
            infoBox (g, { c.x - 100.0f, (float) getHeight() - 64.0f, 200.0f, 22.0f }, t);
        }
    }

    endClip (g);
}

//==============================================================================
void LegionMap::gestureBegin (std::initializer_list<int> ids)
{
    gestureIds.assign (ids);
    for (int i : gestureIds)
        if (auto* p = proc.state->getParameter (proc.info (i).id)) p->beginChangeGesture();
}

void LegionMap::gestureEnd()
{
    for (int i : gestureIds)
        if (auto* p = proc.state->getParameter (proc.info (i).id)) p->endChangeGesture();
    gestureIds.clear();
}

void LegionMap::mouseDown (const juce::MouseEvent& e)
{
    dragStart = e.position;
    dragLocked = haveView && std::abs (view.lx) + std::abs (view.ly) > 1.5f;   // the field is seen from where you walked to: no dragging
    if (dragLocked) return;
    dragBanner = bannerAt (e.position);
    dist0 = param (pDistance);
    for (int b = 0; b < NBan; ++b) bearing0[(size_t) b] = param (pBearing1 + b);
    if (dragBanner >= 0) gestureBegin ({ pBearing1 + dragBanner, pDistance });
    else                 gestureBegin ({ pDistance, pBearing1, pBearing2, pBearing3 });
}

void LegionMap::mouseDrag (const juce::MouseEvent& e)
{
    if (dragLocked) return;
    auto wrap = [] (float d) { while (d > 180.0f) d -= 360.0f; while (d < -180.0f) d += 360.0f; return d; };

    if (dragBanner >= 0)
    {
        // aim the banner where you point (minus the Wheel's running turn), pull it in or out
        const auto c = centre();
        const auto d = e.position - c;
        if (d.getDistanceFromOrigin() < 4.0f) return;
        const float turn = haveView ? (view.bannerAz[dragBanner] * 180.0f / pi - param (pBearing1 + dragBanner)) : 0.0f;
        const float az = std::atan2 (d.x, -d.y) * 180.0f / pi;
        dragSet (pBearing1 + dragBanner, std::round (wrap (az - turn)));
        dragSet (pDistance, juce::jmax (1.0f, toMetres (d.getDistanceFromOrigin())));
        return;
    }

    // the field: up/down marches the legion in or out, sideways wheels every banner
    dragSet (pDistance, dist0 * std::pow (2.0f, (dragStart.y - e.position.y) / 120.0f));
    const float rot = (e.position.x - dragStart.x) * 0.5f;
    for (int b = 0; b < NBan; ++b) dragSet (pBearing1 + b, std::round (wrap (bearing0[(size_t) b] + rot)));
}

void LegionMap::mouseUp (const juce::MouseEvent&) { if (! dragLocked) gestureEnd(); dragLocked = false; dragBanner = -1; }

void LegionMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (haveView && std::abs (view.lx) + std::abs (view.ly) > 1.5f) return;
    const int b = bannerAt (e.position);
    if (b >= 0) resetParams ({ pBearing1 + b });
    else        resetParams ({ pDistance, pBearing1, pBearing2, pBearing3 });
}

//==============================================================================
LegionEditor::LegionEditor (LegionProcessor& p)
    : Editor (p, { "Leg", "ion", "an army on the march, and you in the middle of it",
                   "LEGION", "ARMY MARCH SIMULATOR", { "ARMY", "MARCH", "MIX", "WALK", "SOUNDS", "OUTPUT" }, sk::ui::Emblem::banner }),
      map (p)
{
    setMap (map);

    knob (pSize, "Soldiers");
    knob (pSpeed, "Speed");
    knob (pFight, "Fighting");
    knob (pSpread);

    // (Soldiers, Speed, Fighting and Spread live on the big knobs only).
    // Every page fits the panel under the knob strip (about 320 px).
    heading (0, "MOOD");
    choices (0, pMood, 4);
    heading (0, "ENVIRONMENT");
    choices (0, pEnvironment, 5);
    heading (0, "FORMATION");
    choices (0, pFormation, 4);
    row (0, pRagged);
    button (0, "NEW ARMY (REROLL)", [this] { proc.reroll(); });

    heading (1, "THE MARCH");
    toggle (1, pSync);
    toggle (1, pCharge);
    row (1, pChargeTime);
    row (1, pHalt);
    row (1, pWheel);
    heading (1, "WHERE THEY STAND");
    row (1, pDistance);
    row (1, pDepth);
    row (1, pFrontage);
    row (1, pBanners);
    row (1, pGlide);

    heading (2, "WHAT YOU HEAR");
    row (2, pSteps);
    row (2, pArmour);
    row (2, pVoices);
    row (2, pDrums);
    row (2, pHorns);
    row (2, pWeight);
    heading (2, "THE PLACE");
    row (2, pRoom);
    row (2, pWind);

    heading (3, "JOURNEY: YOU WALK THE ARMY");
    choices (3, pRoute, 3);
    row (3, pReach);
    row (3, pWalk);
    journeyRow = row (3, pJourney);
    heading (3, "TIDE: THE ARMY MOVES");
    row (3, pTide);
    row (3, pEbb);
    heading (3, "MILLING");
    row (3, pMilling);

    heading (4, "YOUR SOUNDS");
    {
        std::vector<sk::ui::BankDef> defs;
        for (int bk = 0; bk < kBanks; ++bk) defs.push_back ({ kBankNames[bk], kBankFirst[bk], kBankCount[bk] });
        auto b = std::make_unique<sk::ui::SoundBank<LegionProcessor>> (p, defs, kSlotSeconds);
        bank = b.get();
        b->onArm = [this] (int bk) { proc.sendCommand (bk < 0 ? cmdDisarm : cmdArm + bk); };
        custom (4, std::move (b), 6 * 26);
    }
    note (4, "Legion makes no sounds of its own. Load a few of each: footsteps, gear (mail, plate, scabbards), fighting, voices, drums and horns. Click a tile or drop files on a row, or click a bank's name and play things into the input until its slots are full. More variety sounds like more soldiers.", 6);
    row (4, pSensitivity);

    heading (5, "OUTPUT");
    row (5, pLevel);
    row (5, pCeiling);
    row (5, pWidth);
    choices (5, pCrossover, 2);
    listenButton = button (5, "LISTEN FOLDED", [this]
    {
        wantFold = ! wantFold;
        listenButton->setToggleState (wantFold, juce::dontSendNotification);
        proc.sendCommand (wantFold ? cmdFoldOn : cmdFoldOff);
    });
    listenButton->setTooltip ("Hear the surround mix folded down to stereo, to check nothing cancels.");

    outputSection (5);

    finish();
}

void LegionEditor::tick()
{
    if (journeyRow != nullptr) journeyRow->setDimmed (proc.getParam (pWalk) >= 0.5f, "walking by itself");
    if (bank != nullptr && map.hasView())
    {
        std::vector<float> lens ((size_t) kSlots);
        for (int i = 0; i < kSlots; ++i) lens[(size_t) i] = map.current().slotLen[(size_t) i];
        bank->setLengths (lens);
        bank->setArmed (map.current().armed, map.current().recording);
    }
    // Lock Randomness restarts from a clean engine, which forgets Listen Folded: re-send it
    if (map.hasView() && map.current().foldListen != wantFold)
        proc.sendCommand (wantFold ? cmdFoldOn : cmdFoldOff);
}

void LegionEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("MOOD");     values.add (kMoods[juce::jlimit (0, kMoodCount - 1, juce::roundToInt (proc.getParam (pMood)))]);
    labels.add ("RAGGED");   values.add (fmt (pRagged));
    labels.add ("JOURNEY");  values.add (fmt (pJourney));
    labels.add ("CEILING");  values.add (fmt (pCeiling));

    // fold-down: 0 dB = fully decorrelated, a few dB up = panned copies adding,
    // below 0 = something cancels when the mix is folded to stereo
    rightLabel = "FOLD-DOWN";
    const auto& v = map.current();
    if (! map.hasView() || ! v.foldValid) { rightValue = "-"; return; }
    const float db = v.foldDb;
    const juce::String num = (db >= 0.0f ? "+" : "") + juce::String (db, 1) + " dB";
    if (db < -3.0f)      rightValue = num + " CANCELS";
    else if (db < -1.5f) rightValue = num + " THIN";
    else if (db > 4.5f)  rightValue = num + " BUILD-UP";
    else                 rightValue = num + " SAFE";
}
