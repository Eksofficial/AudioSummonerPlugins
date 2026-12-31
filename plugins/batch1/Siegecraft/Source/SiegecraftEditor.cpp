#include "SiegecraftEditor.h"
#include "SkBank.h"
#include "SkFolderUI.h"
#include "SiegecraftFolder.h"
#include "SiegecraftLoad.h"

using namespace sgc;

namespace
{
    constexpr float maxMetres = 300.0f;   // 2.9.0: the farthest a regiment can stand (it was 480: the field used the inner half)
    constexpr float kx = 1.8f;       // the field is wider than tall: metres to the side count 1.8 times as far on screen
    constexpr float kBehind = 0.4f;  // ... and what is behind you is squeezed into the little room under you

    const char* const kUnitNames[kUnits] = { "SHIELD WALL", "ARCHERS", "CAVALRY", "SIEGE" };
    const char* const kUnitInitial = "WACS";
    juce::Colour unitColour (int u)
    {
        switch (u) { case uWall: return skc::spark; case uArchers: return skc::text; case uCavalry: return skc::brass; default: return skc::rust; }
    }

    // 2.16.0: the colours a regiment moves in on the map, as in the carousel: rose, ivory, orange, amber
    juce::Colour actColour (int u)
    {
        switch (u) { case uCavalry: return juce::Colour (0xffe8743c); case uSiege: return juce::Colour (0xfff0a55a); default: return unitColour (u); }
    }

    // where you are on your route, in metres from where you start (x to the right, y ahead)
    juce::Point<float> routePoint (int route, float reach, float u)
    {
        if (route == 0) return { 0.0f, reach * u };
        const float side = route == 1 ? -1.0f : 1.0f, a = u * juce::MathConstants<float>::halfPi;
        return { side * 0.7f * reach * (1.0f - std::cos (a)), reach * std::sin (a) };
    }

    void siegePalette()
    {
        // Classic: iron, smoke and torchlight
        skc::classic() = { juce::Colour (0xff121314), juce::Colour (0xff1a1b1d), juce::Colour (0xff1f2023), juce::Colour (0xff35373b),
                           juce::Colour (0xff474a4f), juce::Colour (0xffe2e0da), juce::Colour (0xff9a978f), juce::Colour (0xffd88a3a),
                           juce::Colour (0xffaab3bd), juce::Colour (0xffc9503a), juce::Colour (0xff3a3c30), juce::Colour (0xfffff4d8),
                           juce::Colour (0xffe9a04a), juce::Colour (0xff1a1b1d), juce::Colour (0xff45392a) };
        // Grimoire: this plugin's own colour (ember belongs to Warband)
        skc::grimoireAccent() = { juce::Colour (0xffc8343e), juce::Colour (0xffe8565c), juce::Colour (0xffa9b7c4), juce::Colour (0xff2a1214) };
    }
}

juce::AudioProcessorEditor* SiegecraftTraits::createEditor (sk::SkProcessorBase& p)
{
    siegePalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    return sk::ui::makeEditor<SiegecraftEditor> (static_cast<SiegecraftProcessor&> (p));
}

//==============================================================================
juce::Point<float> SiegeMap::youPos() const { return haveView ? toScreen (view.lx, view.ly) : listener(); }

SiegeMap::SiegeMap (SiegecraftProcessor& p) : MapBase (p), typed (p)
{
    enableExpand();
    lastType.fill (-1);
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

void SiegeMap::resized() { MapBase::resized(); }

// a small gold caption on the plate (BATTLE FLOW, ROUTE)
void SiegeMap::caption (juce::Graphics& g, const juce::String& t, float x, float y)
{
    g.setColour (skc::brass);
    g.setFont (grimoire::on() ? grimoire::display (13.0f).withExtraKerningFactor (0.1f) : skc::title (10.5f));
    g.drawText (t, juce::Rectangle<float> (x, y, 176.0f, 18.0f), juce::Justification::centredLeft, false);
}

// 2.14.0: on the small map YOU stand lower (y 140, was 128), the rings reach nearly to the top (the legend row is only
// drawn blown up) and YOU's emblem is smaller, so the regiments have about 40 % more room between them (they were cramped)
juce::Point<float> SiegeMap::listener() const { return { getWidth() * 0.5f, expanded ? getHeight() * 0.62f : 140.0f }; }

float SiegeMap::maxRadius() const { return listener().y - (expanded ? 36.0f : 12.0f); }   // blown up: leaves the legend row clear

float SiegeMap::kxNow() const { return expanded ? kx : juce::jmin (kx, 196.0f / maxRadius()); }   // small: the field is 400 px wide

float SiegeMap::radiusFor (float m) const
{
    return maxRadius() * std::sqrt (juce::jlimit (0.0f, maxMetres, m) / maxMetres);
}

juce::Point<float> SiegeMap::toScreen (float xm, float ym) const
{
    const auto l = listener();
    const float r = std::hypot (xm, ym);
    if (r < 1.0e-4f) return l;
    const float rp = radiusFor (r);
    return { l.x + xm / r * rp * kxNow(), l.y - ym / r * rp * (ym < 0.0f ? kBehind : 1.0f) };
}

void SiegeMap::addFx (int kind, juce::Point<float> a, juce::Point<float> b, juce::Colour c)
{
    fx[(size_t) fxNext] = { kind, time, a, b, c };
    fxNext = (fxNext + 1) % NFX;
}

void SiegeMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    if (! haveView) return;
    gateShake *= 0.88f;
    const auto you = youPos();
    for (int i = 0; i < MAXE; ++i)
    {
        const auto& e = view.ev[(size_t) i];
        const int was = lastType[(size_t) i];
        if (was == Dsp::tArrow && e.type != Dsp::tArrow) addFx (fxLand, shown[(size_t) i], {}, unitColour (uArchers));
        if (e.type < 0) { lastType[(size_t) i] = -1; flare[(size_t) i] *= 0.7f; continue; }
        const auto p = toScreen (e.x, e.y);
        const bool fresh = was != e.type;
        if (fresh) { shown[(size_t) i] = prev[(size_t) i] = p; flare[(size_t) i] = 1.0f; trail[(size_t) i].fill (p); }
        prev[(size_t) i] = shown[(size_t) i];
        shown[(size_t) i] = p;
        auto& t = trail[(size_t) i];
        std::rotate (t.begin(), t.begin() + 1, t.end());
        t.back() = p;
        if (fresh && e.type == Dsp::tHoof && time - lastHoof > 0.09) { lastHoof = time; addFx (fxHoof, p, {}, actColour (uCavalry)); }
        if (fresh && e.type == Dsp::tSteel && time - lastNear > 0.15 && p.getDistanceFrom (you) < 40.0f) { lastNear = time; addFx (fxLand, p, {}, unitColour (uWall)); }
        if (fresh && e.type == Dsp::tPelt && time - lastKnock > 0.1) { lastKnock = time; addFx (fxHoof, p, {}, skc::spark); }
        if (fresh && e.type == Dsp::tDoor) gateShake = 1.0f;
        lastType[(size_t) i] = e.type;
        flare[(size_t) i] *= 0.88f;
    }
    for (int u = 0; u < kUnits; ++u)
    {
        const float now = view.pulse[(size_t) u];
        if ((now > lastPulse[(size_t) u] + 0.05f || now > 0.93f) && time - lastAct[(size_t) u] > 0.7)
        {
            lastAct[(size_t) u] = time;
            const float d = param (unitDist (u)), bear = param (unitBear (u)) * juce::MathConstants<float>::pi / 180.0f;
            const auto p = toScreen (d * std::sin (bear), d * std::cos (bear));
            addFx (fxAct, p, {}, actColour (u));
            if (u == uWall) addFx (fxStrike, p, you, actColour (u));
        }
        lastPulse[(size_t) u] = now;
    }
}

namespace
{
    void ring (juce::Graphics& g, juce::Point<float> p, float r, juce::Colour c, float alpha, float w)
    {
        if (alpha <= 0.01f || r <= 0.0f) return;
        g.setColour (c.withAlpha (juce::jmin (1.0f, alpha)));
        g.drawEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f, w);
    }
}

void SiegeMap::drawFx (juce::Graphics& g)
{
    const float k = expanded ? 1.6f : 1.0f;
    for (const auto& f : fx)
    {
        const float age = (float) (time - f.t0);
        if (age < 0.0f || age > 1.1f) continue;
        if (f.kind == fxAct)   // three rings off the regiment that acts
        {
            for (int n = 0; n < 3; ++n)
            {
                const float u = (age - 0.12f * (float) n) / 0.7f;
                if (u >= 0.0f && u < 1.0f) ring (g, f.a, (10.0f + 18.0f * u) * k, f.c, 0.85f * (1.0f - u), 1.6f);
            }
        }
        else if (f.kind == fxStrike)   // a streak from the Shield Wall to you, and rings where it arrives
        {
            const float travel = age / 0.45f;
            if (travel < 1.25f)
                for (int n = 7; n >= 0; --n)
                {
                    const float v = travel - 0.04f * (float) n;
                    if (v < 0.0f || v > 1.0f) continue;
                    const auto q = f.a + (f.b - f.a) * (v * v * (3.0f - 2.0f * v));
                    const float r = (3.4f - 0.36f * (float) n) * k;
                    if (n == 0) glow (g, q, 11.0f * k, f.c, 0.6f);
                    g.setColour (f.c.withAlpha (0.95f - 0.11f * (float) n));
                    g.fillEllipse (q.x - r, q.y - r, r * 2.0f, r * 2.0f);
                }
            for (int n = 0; n < 2; ++n)
            {
                const float u = (age - 0.42f - 0.14f * (float) n) / 0.5f;
                if (u >= 0.0f && u < 1.0f) ring (g, f.b, (6.0f + 16.0f * u) * k, skc::spark, 0.8f * (1.0f - u), 1.5f);
            }
        }
        else   // an arrow or a hoof landing
        {
            const float u = age / (f.kind == fxHoof ? 0.55f : 0.65f);
            if (u < 1.0f) ring (g, f.a, (2.5f + 11.0f * u) * k, f.c, 0.85f * (1.0f - u), 1.3f);
        }
    }
    if (! haveView) return;
    for (const auto& f : view.flash)   // siege fire: a shock wave of three rings, where it leaves and where it lands
    {
        if (f.age > 1.5f) continue;
        const auto p = toScreen (f.x, f.y);
        for (int n = 0; n < 3; ++n)
        {
            const float u = (f.age - 0.16f * (float) n) / 1.0f;
            if (u >= 0.0f && u < 1.0f) ring (g, p, (5.0f + 38.0f * std::sqrt (u)) * k, actColour (uSiege), 0.85f * (1.0f - u), 2.4f - 1.4f * u);
        }
    }
}

float SiegeMap::wallBearing() const
{
    float sx = 0.0f, sy = 0.0f;
    for (int u = 0; u < kUnits; ++u)
    {
        const float l = param (unitLevel (u)), a = param (unitBear (u)) * juce::MathConstants<float>::pi / 180.0f;
        sx += l * std::sin (a); sy += l * std::cos (a);
    }
    return std::atan2 (sx, sy);
}

// 2.16.0 Inside Walls: a ring of stone round you with its gate toward the enemy; knocks spark on it and the gate shakes
void SiegeMap::drawWalls (juce::Graphics& g, float amount)
{
    if (amount <= 0.0f) return;
    const float wx = haveView ? view.lx : 0.0f, wy = haveView ? view.ly : 0.0f, gate = wallBearing();
    constexpr float R = 22.0f, half = 0.42f;
    auto at = [&] (float a, float m) { return toScreen (wx + m * std::sin (a), wy + m * std::cos (a)); };
    const float alpha = 0.3f + 0.55f * amount;
    juce::Path wall, stones;
    constexpr int N = 56;
    for (int i = 0; i <= N; ++i)
    {
        const float a = gate + half + (juce::MathConstants<float>::twoPi - 2.0f * half) * (float) i / (float) N;
        const auto p = at (a, R);
        if (i == 0) wall.startNewSubPath (p); else wall.lineTo (p);
        if (i % 4 == 2) { const auto q = at (a, R * 1.16f); stones.startNewSubPath (p); stones.lineTo (q); }   // merlons
    }
    g.setColour (skc::steel.withAlpha (alpha));
    g.strokePath (wall, juce::PathStrokeType (2.6f));
    g.strokePath (stones, juce::PathStrokeType (2.2f));
    // the gate: two posts and the leaf between them
    const float jit = gateShake * 2.6f * std::sin ((float) time * 62.0f);
    const auto a = at (gate - half, R), b = at (gate + half, R);
    const juce::Point<float> off (jit * std::cos (gate), jit * std::sin (gate));
    g.setColour (skc::brass.withAlpha (juce::jmin (1.0f, alpha + 0.4f * gateShake)));
    g.drawLine ({ a + off, b + off }, 3.2f);
    for (const auto& p : { a, b }) g.fillRect (p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f);
    if (gateShake > 0.05f) glow (g, at (gate, R), 14.0f, skc::brass, 0.5f * gateShake);
}

void SiegeMap::drawTrail (juce::Graphics& g, int i, juce::Colour c, float headR)
{
    const auto& t = trail[(size_t) i];
    for (int n = 1; n < TRAIL; n += 2)   // every other past position: dots that grow toward the head
    {
        const float u = (float) n / (float) (TRAIL - 1);
        const float r = headR * (0.3f + 0.7f * u);
        const auto q = t[(size_t) n];
        g.setColour (c.withAlpha (0.1f + 0.85f * u));
        g.fillEllipse (q.x - r, q.y - r, r * 2.0f, r * 2.0f);
    }
}

void SiegeMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g);
    const auto l = listener();               // where the route starts
    const auto you = youPos();               // where you are now
    const auto b = getLocalBounds().toFloat();

    // boxes the regiment names keep clear of
    std::vector<juce::Rectangle<float>> occ;
    const float youR = expanded ? 34.0f : 27.0f;
    occ.push_back (juce::Rectangle<float> (you.x - youR, you.y - youR, youR * 2.0f, youR * 2.0f));
    occ.push_back (stripRect().expanded (3.0f));
    if (! expanded) occ.push_back ({ 202.0f, 8.0f, 114.0f, 46.0f });   // the drum, horn and roar meters
    if (expanded) occ.push_back ({ (float) getWidth() * 0.5f - 200.0f, 0.0f, 400.0f, 29.0f });   // the legend row
    else if (hover) occ.push_back ({ 236.0f, 0.0f, 388.0f, 22.0f });                            // the drag hint
    occ.push_back ({ 0.0f, 0.0f, 200.0f, b.getHeight() });      // the left column
    occ.push_back ({ b.getWidth() - 190.0f, 0.0f, 190.0f, b.getHeight() });   // the right column

    // distance rings
    for (float m : { 25.0f, 60.0f, 120.0f, 200.0f, 300.0f })
    {
        const float r = radiusFor (m);
        juce::Path arc, dashed;
        arc.addCentredArc (l.x, l.y, r * kxNow(), r, 0.0f, -1.5f, 1.5f, true);
        const float dashes[] = { 4.0f, 5.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, arc, dashes, 2);
        g.setColour (skc::brass.withAlpha (0.2f - m / 3000.0f));
        g.fillPath (dashed);
        // distances read along one edge: the horizontal line to your right, just under each ring's end
        const juce::Rectangle<float> rl (l.x + r * kxNow() + 2.0f, l.y + 1.0f, 30.0f, 10.0f);
        g.setColour (skc::dim.withAlpha (0.8f));
        g.setFont (skc::sans (8.0f, true));
        if (expanded) { g.drawText (juce::String (juce::roundToInt (m)) + " M", rl, juce::Justification::centredLeft, false); occ.push_back (rl.expanded (1.0f)); }   // (distances only when the map is blown up)
    }

    // your route through the battlefield
    {
        const int route = juce::jlimit (0, 2, (int) std::lround (param (pRoute)));
        const float reach = param (pReach);
        juce::Path rp, dashed;
        for (int i = 0; i <= 40; ++i)
        {
            const auto q = routePoint (route, reach, (float) i / 40.0f);
            const auto s = toScreen (q.x, q.y);
            if (i == 0) rp.startNewSubPath (s); else rp.lineTo (s);
        }
        const float dashes[] = { 3.0f, 5.0f };
        juce::PathStrokeType (1.4f).createDashedStroke (dashed, rp, dashes, 2);
        g.setColour (skc::brass.withAlpha (0.45f));
        g.fillPath (dashed);
    }

    // the four regiments: each stands where you put it, its arc showing how far it spreads
    const float iNow = haveView ? view.intensityNow : 0.5f;
    const float spread = param (pSpread) / 100.0f;
    for (int u = 0; u < kUnits; ++u)
    {
        const float lv = param (unitLevel (u)) / 100.0f;
        const float d = param (unitDist (u));
        const float bear = param (unitBear (u)) * juce::MathConstants<float>::pi / 180.0f;
        const auto c = unitColour (u);
        const float a = lv > 0.0f ? 1.0f : 0.35f;
        const float rr = radiusFor (d);
        const float half = 0.12f + 1.1f * spread;
        juce::Path arc;
        arc.addCentredArc (l.x, l.y, rr * kxNow(), rr, 0.0f, bear - half, bear + half, true);
        g.setColour (c.withAlpha (0.3f * a));
        g.strokePath (arc, juce::PathStrokeType (2.0f + 5.0f * lv));
        const auto p = toScreen (d * std::sin (bear), d * std::cos (bear));
        const float pulse = haveView ? view.pulse[(size_t) u] : 0.0f;
        glow (g, p, 12.0f + 10.0f * pulse + 8.0f * lv, c, (0.12f + 0.28f * pulse) * a);
        g.setColour (skc::bg);
        g.fillEllipse (p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f);
        g.setColour (c.withAlpha (a));
        g.drawEllipse (p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f, 1.6f);
        g.setFont (skc::sans (10.0f, true));
        g.drawText (juce::String::charToString ((juce::juce_wchar) kUnitInitial[u]), juce::Rectangle<float> (p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f), juce::Justification::centred, false);
        // the tide: the regiment's front is pushed toward you or pulled away from you
        const float tideS = haveView ? juce::jlimit (0.3f, 1.8f, 1.0f - 0.6f * view.tide) : 1.0f;
        if (lv > 0.0f && std::abs (tideS - 1.0f) > 0.04f)
        {
            const float ly0 = haveView ? view.ly : 0.0f, lx0 = haveView ? view.lx : 0.0f;
            const auto gp = toScreen (lx0 + (d * std::sin (bear) - lx0) * tideS, ly0 + (d * std::cos (bear) - ly0) * tideS);
            g.setColour (c.withAlpha (0.35f));
            g.drawLine (p.x, p.y, gp.x, gp.y, 1.0f);
            glow (g, gp, 9.0f, c, 0.45f);
            g.setColour (c.withAlpha (0.9f));
            g.fillEllipse (gp.x - 3.0f, gp.y - 3.0f, 6.0f, 6.0f);
        }
    }

    // siege fire: flash on the horizon and the sound wave rolling toward you
    if (haveView)
        for (const auto& f : view.flash)
        {
            if (f.age > 3.0f) continue;
            const auto p = toScreen (f.x, f.y);
            const float a = juce::jmax (0.0f, 1.0f - f.age / 1.2f);
            glow (g, p, 18.0f + 30.0f * (1.0f - a), skc::brass, 0.7f * a);
            g.setColour (skc::spark.withAlpha (a));
            g.fillEllipse (p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f);
            const float dist = std::hypot (f.x - view.lx, f.y - view.ly);
            const float travelled = f.age * 343.0f;
            if (travelled < dist + 20.0f)
            {
                const float frac = juce::jlimit (0.0f, 1.0f, travelled / juce::jmax (dist, 1.0f));
                const float pr = frac * p.getDistanceFrom (you);
                g.setColour (skc::brass.withAlpha (0.45f * (1.0f - 0.6f * frac)));
                g.drawEllipse (p.x - pr, p.y - pr, pr * 2.0f, pr * 2.0f, 1.2f);
            }
        }

    drawWalls (g, param (pInside) / 100.0f);

    // events
    if (haveView)
        for (int i = 0; i < MAXE; ++i)
        {
            const auto& e = view.ev[(size_t) i];
            if (e.type < 0) continue;
            const auto p = shown[(size_t) i];
            const float en = juce::jlimit (0.0f, 1.0f, e.energy);
            const float fl = flare[(size_t) i];
            switch (e.type)
            {
                case Dsp::tDoor:     // the gate is drawn with the walls
                    break;
                case Dsp::tPelt:
                    g.setColour (skc::spark.withAlpha (0.35f + 0.65f * juce::jmax (en, fl)));
                    g.fillEllipse (p.x - 1.8f, p.y - 1.8f, 3.6f, 3.6f);
                    break;
                case Dsp::tRumble:   // the tread underneath and the swing before a blow are heard, not drawn
                case Dsp::tLead: break;
                case Dsp::tSteel:
                {
                    glow (g, p, 4.0f + 7.0f * fl, skc::spark, 0.1f + 0.3f * fl);
                    g.setColour (skc::spark.withAlpha (0.4f + 0.6f * juce::jmax (en, fl)));
                    const float s = 2.0f + 4.0f * fl;
                    g.drawLine (p.x - s, p.y - s, p.x + s, p.y + s, 1.3f);
                    g.drawLine (p.x - s, p.y + s, p.x + s, p.y - s, 1.3f);
                    break;
                }
                case Dsp::tArrow:
                    glow (g, p, 5.0f, skc::text, 0.22f);
                    drawTrail (g, i, skc::text, expanded ? 2.8f : 2.0f);
                    break;
                case Dsp::tShell:
                    glow (g, p, 13.0f + 6.0f * en, actColour (uSiege), 0.65f);
                    drawTrail (g, i, actColour (uSiege), expanded ? 4.8f : 3.6f);
                    break;
                case Dsp::tHoof:
                    glow (g, p, 5.0f + 8.0f * (en + fl), actColour (uCavalry), 0.2f + 0.4f * fl);
                    g.setColour (actColour (uCavalry).withAlpha (0.4f + 0.6f * juce::jmax (en, fl)));
                    g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f);
                    break;
                case Dsp::tImpact:
                    g.setColour (skc::steel.withAlpha (0.3f + 0.7f * juce::jmax (en, fl)));
                    g.fillEllipse (p.x - 2.0f, p.y - 2.0f, 4.0f, 4.0f);
                    break;
                case Dsp::tBlast:
                    glow (g, p, 20.0f + 30.0f * en, skc::rust, 0.2f + 0.5f * en);
                    break;
                case Dsp::tDrum:    // a drum: a square skin that thumps
                {
                    const float s = 3.0f + 4.0f * fl;
                    glow (g, p, 8.0f + 12.0f * fl, skc::rust, 0.15f + 0.4f * fl);
                    g.setColour (skc::rust.withAlpha (0.45f + 0.55f * juce::jmax (en, fl)));
                    g.fillRect (p.x - s * 0.5f, p.y - s * 0.5f, s, s);
                    break;
                }
                case Dsp::tHorn:    // a horn: its call spreading out in rings
                {
                    glow (g, p, 14.0f + 20.0f * en, skc::brass, 0.2f + 0.4f * en);
                    for (int k = 0; k < 3; ++k)
                    {
                        const float r = 6.0f + 9.0f * k + 6.0f * (float) std::fmod (time * 1.5 + k * 0.33, 1.0);
                        g.setColour (skc::brass.withAlpha (0.45f * (1.0f - k / 3.0f)));
                        g.drawEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f, 1.0f);
                    }
                    break;
                }
                default:
                    g.setColour (skc::dim.withAlpha (0.15f + 0.4f * en));
                    g.fillEllipse (p.x - 1.5f, p.y - 1.5f, 3.0f, 3.0f);
                    break;
            }
        }

    drawFx (g);
    if (haveView && view.halted)   // (or it looks broken)
    {
        g.setColour (skc::brass.withAlpha (0.9f));
        g.setFont (skc::sans (10.0f, true));
        g.drawText ("PRESS PLAY IN YOUR DAW", juce::Rectangle<float> (you.x - 100.0f, you.y - youR - 16.0f, 200.0f, 14.0f), juce::Justification::centred, false);
    }

    // the regiment names, each on the side where there is room (name first, its distance small beneath when it fits);
    // 2.9.0: drawn over the events on a dark backing (sparks and arrows hid them)
    {
        std::array<juce::Point<float>, kUnits> dots;
        for (int u = 0; u < kUnits; ++u)
        {
            const float d = param (unitDist (u));
            const float bear = param (unitBear (u)) * juce::MathConstants<float>::pi / 180.0f;
            dots[(size_t) u] = toScreen (d * std::sin (bear), d * std::cos (bear));
            occ.push_back (juce::Rectangle<float> (dots[(size_t) u].x - 11.0f, dots[(size_t) u].y - 11.0f, 22.0f, 22.0f));
        }
        const auto field = b.reduced (3.0f);
        for (int u = 0; u < kUnits; ++u)
        {
            const auto p = dots[(size_t) u];
            const float lv = param (unitLevel (u)) / 100.0f;
            const float a = lv > 0.0f ? 1.0f : 0.35f;
            const juce::String name (kUnitNames[u]);
            const juce::String sub = lv > 0.0f ? juce::String (juce::roundToInt (param (unitDist (u)))) + " M" : juce::String ("off");
            const float w = juce::GlyphArrangement::getStringWidth (skc::sans (9.0f, true), name) + 6.0f;
            juce::Rectangle<float> pick;
            int side = 0;
            bool two = false, found = false;
            for (int pass = 0; pass < 2 && ! found; ++pass)
                for (int c = 0; c < 4 && ! found; ++c)
                {
                    const float h = pass == 0 ? 22.0f : 12.0f;
                    juce::Rectangle<float> r;
                    if (c == 0)      r = { p.x + 12.0f, p.y - h * 0.5f, w, h };
                    else if (c == 1) r = { p.x - 12.0f - w, p.y - h * 0.5f, w, h };
                    else if (c == 2) r = { p.x - w * 0.5f, p.y + 11.0f, w, h };
                    else             r = { p.x - w * 0.5f, p.y - 11.0f - h, w, h };
                    bool ok = field.contains (r);
                    for (const auto& o : occ) if (ok && o.intersects (r)) ok = false;
                    if (ok) { pick = r; side = c; two = pass == 0; found = true; }
                }
            if (! found) { pick = { p.x + 12.0f, p.y - 6.0f, w, 12.0f }; side = 0; two = false; }
            if (pick.getRight() > field.getRight()) pick.setX (field.getRight() - pick.getWidth());
            occ.push_back (pick);
            const auto just = side == 0 ? juce::Justification::centredLeft : (side == 1 ? juce::Justification::centredRight : juce::Justification::centred);
            const float lit = (float) juce::jlimit (0.0, 1.0, 1.0 - (time - lastAct[(size_t) u]) / 0.8);   // the one that just acted is lit
            g.setColour (skc::bg.withAlpha (0.7f).interpolatedWith (unitColour (u).withAlpha (0.7f), 0.22f * lit));
            g.fillRoundedRectangle ((two ? pick : pick.withHeight (12.0f)).expanded (2.0f, 0.0f), 3.0f);
            g.setColour (skc::text.withAlpha (a));
            g.setFont (skc::sans (9.0f, true));
            g.drawText (name, pick.withHeight (12.0f), just, false);
            if (two)
            {
                g.setColour (skc::dim.withAlpha (a));
                g.setFont (skc::sans (8.0f));
                g.drawText (sub, pick.withTrimmedTop (11.0f), just, false);
            }
        }
    }

    if (expanded) drawListener (g, you, haveView ? view.heading : 0.0f);
    else
    {   // (2.14.0: a smaller emblem on the small map, so the near regiments have room)
        juce::Graphics::ScopedSaveState ss (g);
        g.addTransform (juce::AffineTransform::scale (0.72f, 0.72f, you.x, you.y));
        drawListener (g, you, haveView ? view.heading : 0.0f);
    }

    // left column (under the Battle Flow list): the wave, Fury and the tide
    {
        const auto fontCap = skc::sans (8.5f, true);
        // (2.8.2: blown up, the choice lists are hidden, so the caption says the choice)
        caption (g, expanded ? juce::String ("BATTLE FLOW: ") + juce::String (kFlows[juce::jlimit (0, 1, (int) std::lround (param (pFlow)))]).toUpperCase()
                             : juce::String ("BATTLE FLOW"), 18.0f, 8.0f);
        if (haveView && view.flow == 1)
        {
            const int ph = juce::jlimit (0, 4, view.phase);
            g.setColour (ph == phClash ? skc::spark : (ph == phLull ? skc::steel : skc::brass));
            g.setFont (fontCap);
            g.drawText (kPhaseNames[ph], juce::Rectangle<float> (18.0f, 82.0f, 100.0f, 12.0f), juce::Justification::centredLeft, false);
            const juce::Rectangle<float> bar (18.0f, 96.0f, 168.0f, 3.0f);
            g.setColour (skc::border);
            g.fillRect (bar);
            g.setColour (skc::brass);
            g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, view.phaseU)));
        }
        g.setFont (fontCap);
        g.setColour (skc::dim);
        // 2.14.0: "FURY NOW": the gauge is how fierce the battle is at this moment (Fury, Swell and the wave), not the Fury knob
        g.drawText ("FURY NOW", juce::Rectangle<float> (18.0f, 112.0f, 58.0f, 12.0f), juce::Justification::centredLeft, false);
        const juce::Rectangle<float> gauge (76.0f, 115.0f, 110.0f, 7.0f);
        g.setColour (skc::bg.withAlpha (0.82f));
        g.fillRoundedRectangle (gauge.expanded (2.0f), 3.0f);
        g.setColour (skc::border);
        g.drawRoundedRectangle (gauge, 3.0f, 1.0f);
        g.setColour (skc::brass);
        g.fillRoundedRectangle (gauge.withWidth (gauge.getWidth() * juce::jlimit (0.0f, 1.0f, iNow / 1.4f)), 3.0f);
        const float tideV = haveView ? view.tide : 0.0f;
        g.setColour (tideV > 0.05f ? skc::spark : (tideV < -0.05f ? skc::steel : skc::dim));
        if (expanded) g.drawText ("TIDE " + juce::String (tideV > 0.0f ? "+" : "") + juce::String (juce::roundToInt (tideV * 100.0f)),
                    juce::Rectangle<float> (18.0f, 128.0f, 100.0f, 12.0f), juce::Justification::centredLeft, false);
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.5f));
        if (expanded) g.drawFittedText ("Drag a regiment, or YOU along the dotted route. Double-click resets.", juce::Rectangle<int> (18, 148, 172, 28), juce::Justification::topLeft, 2, 0.9f);
    }

    // the route's caption, and the drums, the horns and the roar (on the small map: top left, clear of Inside Walls and Follow Timeline)
    {
        // 2.14.0: the route only matters once you walk it (Journey or Walk Time): until then its caption says so
        const bool idleRoute = param (pWalk) < 0.5f && param (pJourney) < 0.5f;
        caption (g, expanded ? juce::String ("ROUTE: ") + juce::String (kRoutes[juce::jlimit (0, 2, (int) std::lround (param (pRoute)))]).toUpperCase()
                             : juce::String ("ROUTE"), 680.0f, 8.0f);
        if (idleRoute && ! expanded)
        {
            g.setColour (skc::dim);
            g.setFont (skc::sans (8.5f));
            g.drawText ("Set Journey or Walk Time to walk it", juce::Rectangle<float> (680.0f, 99.0f, 170.0f, 11.0f), juce::Justification::centredLeft, false);
        }
        if (haveView)
        {
            const char* const labels[3] = { "DRUMS", "HORNS", "ROAR" };
            const float vals[3] = { view.drum, view.horn, view.roar };
            g.setFont (skc::sans (8.5f, true));
            const float left = expanded ? 680.0f : 204.0f, top = expanded ? 28.0f : 10.0f, wide = expanded ? 114.0f : 62.0f;   // (big map: under the route, clear of the siege engines)
            for (int k = 0; k < 3; ++k)
            {
                const float y = top + 15.0f * (float) k;
                const float v = juce::jlimit (0.0f, 1.0f, vals[k]);
                const auto c = k == 0 ? skc::rust : (k == 1 ? skc::brass : skc::text);
                g.setColour (c.withAlpha (0.4f + 0.6f * v));
                g.drawText (labels[k], juce::Rectangle<float> (left, y, 46.0f, 12.0f), juce::Justification::centredLeft, false);   // (2.9.0: also on the small map)
                const juce::Rectangle<float> bar (left + 48.0f, y + 3.0f, wide, 5.0f);
                g.setColour (skc::border);
                g.fillRect (bar);
                g.setColour (c.withAlpha (0.9f));
                g.fillRect (bar.withWidth (bar.getWidth() * v));
            }
        }
    }

    // your sounds, bank by bank (click: the sounds panel)
    {
        const auto strip = stripRect();
        g.setColour (skc::bg.withAlpha (0.85f));
        g.fillRoundedRectangle (strip, 6.0f);
        int have = 0, built = 0;
        const float x0 = strip.getX() + 100.0f;   // (clear of the YOUR SOUNDS label)
        const float tw = (strip.getWidth() - 100.0f - 6.0f) / (float) Dsp::SLOTS;
        const juce::Colour bankColour[kBanks] = { skc::spark, skc::text, skc::steel, skc::brass, skc::rust, skc::rust, skc::brass, skc::steel, skc::brass, skc::rust };
        for (int bk = 0; bk < kBanks; ++bk)
            for (int k = 0; k < kBankCount[bk]; ++k)
            {
                const int s = kBankFirst[bk] + k;
                const float len = view.slotLen[(size_t) s];
                const auto tile = juce::Rectangle<float> (x0 + s * tw, strip.getY() + 5.0f, tw - 1.5f, 18.0f);
                g.setColour (skc::panel);
                g.fillRoundedRectangle (tile, 2.0f);
                if (len > 0.001f)
                {
                    ++have;
                    if (view.slotFlag[(size_t) s] == 2) ++built;
                    const auto c = bankColour[bk].withAlpha (view.slotFlag[(size_t) s] == 2 ? 0.45f : 0.85f);   // built from your input: paler
                    const float h = tile.getHeight() * juce::jlimit (0.25f, 1.0f, len / 1.5f);
                    g.setColour (c);
                    g.fillRoundedRectangle (tile.withSizeKeepingCentre (tile.getWidth() - 3.0f, h), 1.5f);
                }
                g.setColour (skc::border);
                g.drawRoundedRectangle (tile, 2.0f, 1.0f);
            }
        g.setColour (skc::text);
        g.setFont (skc::title (9.5f));
        g.drawText ("YOUR SOUNDS", juce::Rectangle<float> (strip.getX() + 8.0f, strip.getY() + 3.0f, 90.0f, 12.0f), juce::Justification::centredLeft, false);
        g.setColour (skc::dim);
        g.setFont (skc::sans (8.5f));
        g.drawText (built > 0 ? juce::String (have - built) + " + " + juce::String (built) + " input" : juce::String (have) + " of " + juce::String (Dsp::SLOTS),
                    juce::Rectangle<float> (strip.getX() + 8.0f, strip.getY() + 14.0f, 78.0f, 11.0f), juce::Justification::centredLeft, false);

        // Siegecraft makes no sounds of its own: say so in the strip until it has some
        if (have == 0)
        {
            const auto hint = strip.withTrimmedLeft (102.0f).reduced (3.0f, 3.0f);
            g.setColour (skc::bg.withAlpha (0.92f));
            g.fillRoundedRectangle (hint, 3.0f);
            g.setColour (skc::dim);
            g.setFont (skc::sans (8.5f));
            // 2.14.0: say what the default is doing (Build From Input listens), read from the setting itself (the engine's report
            // starts as off until the host runs a block), with the input level, and point at the starter sounds
            const bool listening = param (pFromInput) > 0.5f;
            const float inDb = haveView ? view.inputDb : -90.0f;
            const juce::String input = inDb > -70.0f ? "input " + juce::String (juce::roundToInt (inDb)) + " dB" : juce::String ("nothing heard yet");
            const juce::String text = ! expanded
                ? (listening ? "Listening to this track (" + input + "): play sound into it, or click for your own or starter sounds."
                             : juce::String ("No sounds: click to load your own or the starter sounds."))
                : (listening ? "Listening: play sound into this track and Siegecraft builds the battle from it (" + input + "). The track itself is not heard: Dry brings it back. Or click to load your own sounds or the starter sounds."
                             : juce::String ("Siegecraft plays your sounds. Click here to load files or the starter sounds, or turn on Build From Input."));
            g.drawFittedText (text, hint.toNearestInt().reduced (6, 0), juce::Justification::centredLeft, 2, 0.8f);
        }
    }

    if (expanded)
    legend (g, { (float) getWidth() * 0.5f - 165.0f, 3.0f }, { { skc::spark, 3.0f, false, "Steel" }, { skc::text, 1.5f, false, "Arrows" },
                                   { skc::brass, 3.0f, false, "Hooves" }, { skc::rust, 4.0f, false, "Siege fire" }, { skc::dim, 1.5f, false, "Army Roar" } });   // (2.14.0: was "Clamor")
    else if (hover && active == -1)   // 2.14.0: the small map says it can be dragged (the line was only on the blown-up map)
        infoBox (g, { 236.0f, 2.0f, 388.0f, 18.0f }, "Drag a regiment, or YOU along the dotted route. Double-click resets.");

    endClip (g);
}

// the regiment under the pointer, or -1 (2.8.2: within 22 px; a click anywhere used to move the nearest one there)
int SiegeMap::unitAt (juce::Point<float> pos) const
{
    int best = -1;
    float bd = 22.0f;
    for (int u = 0; u < kUnits; ++u)
    {
        const float d = param (unitDist (u));
        const float bear = param (unitBear (u)) * juce::MathConstants<float>::pi / 180.0f;
        const float dd = toScreen (d * std::sin (bear), d * std::cos (bear)).getDistanceFrom (pos);
        if (dd < bd) { bd = dd; best = u; }
    }
    return best;
}

void SiegeMap::mouseDown (const juce::MouseEvent& e)
{
    if (stripRect().contains (e.position))
    {
        if (onSounds) onSounds();
        return;
    }
    if (param (pWalk) < 0.5f && e.position.getDistanceFrom (youPos()) < 24.0f)
    {
        active = -2;   // you: slide along your route
        dragBegin (pJourney, -1);
    }
    else
    {
        active = unitAt (e.position);
        if (active < 0) return;   // empty ground
        dragBegin (unitDist (active), unitBear (active));
    }
    mouseDrag (e);
}

void SiegeMap::mouseDrag (const juce::MouseEvent& e)
{
    if (active == -2)
    {
        const int route = juce::jlimit (0, 2, (int) std::lround (param (pRoute)));
        const float reach = param (pReach);
        float bu = 0.0f, bd = 1.0e9f;
        for (int i = 0; i <= 100; ++i)
        {
            const auto q = routePoint (route, reach, (float) i / 100.0f);
            const float d = toScreen (q.x, q.y).getDistanceFrom (e.position);
            if (d < bd) { bd = d; bu = (float) i / 100.0f; }
        }
        dragSet (pJourney, bu * 100.0f);
        return;
    }
    if (active < 0) return;
    const auto l = listener();
    const float x = (e.position.x - l.x) / kxNow();
    float y = l.y - e.position.y;
    if (y < 0.0f) y /= kBehind;   // (what is behind you is squeezed on screen)
    const float maxR = maxRadius();
    const float frac = juce::jlimit (0.0f, 1.0f, std::hypot (x, y) / maxR);
    dragSet (unitDist (active), maxMetres * frac * frac);
    dragSet (unitBear (active), std::atan2 (x, y) * 180.0f / juce::MathConstants<float>::pi);
}

void SiegeMap::mouseUp (const juce::MouseEvent&) { dragEnd(); active = -1; }

void SiegeMap::mouseExit (const juce::MouseEvent&) { if (hover) { hover = false; repaint(); } }

void SiegeMap::mouseMove (const juce::MouseEvent& e)
{
    if (! hover) { hover = true; repaint(); }
    const bool overYou = param (pWalk) < 0.5f && e.position.getDistanceFrom (youPos()) < 24.0f;
    setMouseCursor (stripRect().contains (e.position) ? juce::MouseCursor::PointingHandCursor
                    : (overYou || unitAt (e.position) >= 0 ? juce::MouseCursor::UpDownLeftRightResizeCursor : juce::MouseCursor::NormalCursor));
}

void SiegeMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (stripRect().contains (e.position)) return;
    if (e.position.getDistanceFrom (youPos()) < 24.0f) { resetParams ({ pJourney }); return; }
    const int u = unitAt (e.position);
    if (u >= 0) resetParams ({ unitDist (u), unitBear (u) });
}

//==============================================================================
namespace
{
    using sk::ui::Row;
    using sk::ui::ToggleRow;

    float norm (float v, float lo, float hi) { return juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)); }

    // The small pictures at the top of the cards (viewBox 150 x 46; the middle 120 shows), each reading every parameter on its card.
    void drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box, sk::SkProcessorBase& p)
    {
        const float s = box.getHeight() / 46.0f;
        g.addTransform (juce::AffineTransform::scale (s).translated (box.getCentreX() - 75.0f * s, box.getY()));
        const auto pv = [&p] (int i) { return p.getParam (i); };
        const auto gold = skc::brass, dimGold = skc::brass.withAlpha (0.45f);
        constexpr float twoPi = juce::MathConstants<float>::twoPi;

        switch (which)
        {
            case 0:   // THE LINES: a shield, an arrow, a lance and a shell; each stands taller and brighter with its regiment's level
            {
                g.setColour (skc::border);
                g.drawLine (16.0f, 42.5f, 134.0f, 42.5f, 1.0f);
                for (int u = 0; u < kUnits; ++u)
                {
                    const float lv = pv (unitLevel (u)) / 100.0f;
                    const float cx = 28.0f + 31.0f * (float) u, base = 42.0f, h = lv > 0.0f ? 8.0f + 30.0f * lv : 5.0f;
                    const auto col = unitColour (u).withAlpha (lv > 0.0f ? 0.4f + 0.6f * lv : 0.25f);
                    g.setColour (col);
                    if (u == uWall)
                    {
                        juce::Path sh;
                        sh.startNewSubPath (cx - 8.0f, base - h); sh.lineTo (cx + 8.0f, base - h); sh.lineTo (cx + 8.0f, base - h * 0.45f);
                        sh.lineTo (cx, base); sh.lineTo (cx - 8.0f, base - h * 0.45f); sh.closeSubPath();
                        g.setColour (col.withMultipliedAlpha (0.3f));
                        g.fillPath (sh);
                        g.setColour (col);
                        g.strokePath (sh, juce::PathStrokeType (1.3f));
                    }
                    else if (u == uArchers)
                    {
                        juce::Path hd;
                        hd.addTriangle (cx - 3.5f, base - h + 6.0f, cx, base - h, cx + 3.5f, base - h + 6.0f);
                        g.drawLine (cx, base, cx, base - h + 3.0f, 1.4f);
                        g.fillPath (hd);
                    }
                    else if (u == uCavalry)
                    {
                        g.drawLine (cx - 7.0f, base, cx + 7.0f, base - h, 1.6f);
                        g.fillEllipse (cx - 9.0f, base - 3.0f, 4.0f, 4.0f);
                    }
                    else
                    {
                        const float r = 2.5f + 3.5f * lv;
                        g.setColour (col.withMultipliedAlpha (0.45f));
                        g.drawLine (cx, base, cx, base - h + r, 1.0f);
                        g.setColour (col);
                        g.fillEllipse (cx - r, base - h - r + 2.0f, r * 2.0f, r * 2.0f);
                    }
                }
                break;
            }
            case 1:   // THE FURY: a wave; Fury is its height, Swell dips its middle, Wave Length its cycles, Spread the band round it
            {
                const float fury = pv (pFury) / 100.0f, swell = pv (pSwell) / 100.0f, spread = pv (pSpread) / 100.0f;
                const float cycles = 5.5f - 4.0f * norm (pv (pWaveLen), 20.0f, 240.0f), amp = 3.0f + 17.0f * fury, half = 2.0f + 9.0f * spread;
                g.setColour (dimGold.withAlpha (0.12f));
                g.fillRect (16.0f, 23.0f - half, 118.0f, half * 2.0f);
                g.setColour (dimGold);
                const float dots[] = { 2.0f, 3.0f };
                g.drawDashedLine (juce::Line<float> (16.0f, 23.0f - half, 134.0f, 23.0f - half), dots, 2, 1.0f);
                g.drawDashedLine (juce::Line<float> (16.0f, 23.0f + half, 134.0f, 23.0f + half), dots, 2, 1.0f);
                juce::Path w;
                for (int i = 0; i <= 59; ++i)
                {
                    const float u = (float) i / 59.0f, env = 1.0f - 0.65f * swell * (0.5f - 0.5f * std::cos (twoPi * 1.5f * u));
                    const float x = 16.0f + 118.0f * u, y = 23.0f - amp * env * std::sin (twoPi * cycles * u);
                    if (i == 0) w.startNewSubPath (x, y); else w.lineTo (x, y);
                }
                g.setColour (gold.withAlpha (0.55f + 0.45f * fury));
                g.strokePath (w, juce::PathStrokeType (1.6f));
                break;
            }
            case 2:   // THE HOST: a murmur, a roar, a drum and a horn, each louder with its own level
            {
                const float murmur = pv (pMurmur) / 100.0f, roar = pv (pRoar) / 100.0f, drums = pv (pDrums) / 100.0f, horns = pv (pHorns) / 100.0f;
                // murmur: a low wavering line, two of them when it is loud
                for (int k = 0; k < 2; ++k)
                {
                    juce::Path m;
                    for (int i = 0; i <= 12; ++i)
                    {
                        const float x = 14.0f + 28.0f * (float) i / 12.0f, y = 26.0f + 9.0f * (float) k + (2.0f + 3.0f * murmur) * std::sin ((float) i * 1.1f + (float) k * 2.0f);
                        if (i == 0) m.startNewSubPath (x, y); else m.lineTo (x, y);
                    }
                    g.setColour (skc::text.withAlpha (0.25f + 0.75f * juce::jlimit (0.0f, 1.0f, murmur * 2.0f - 0.5f * (float) k)));
                    g.strokePath (m, juce::PathStrokeType (1.3f));
                }
                // roar: arcs rolling out
                for (int k = 0; k < 3; ++k)
                {
                    juce::Path a;
                    a.addCentredArc (59.0f, 38.0f, 7.0f + 8.0f * (float) k, 7.0f + 8.0f * (float) k, 0.0f, -1.0f, 1.0f, true);
                    g.setColour (skc::text.withAlpha (0.12f + 0.88f * juce::jlimit (0.0f, 1.0f, roar * 3.0f - (float) k)));
                    g.strokePath (a, juce::PathStrokeType (1.4f));
                }
                // drums: a drum and its sticks
                const float dc = 90.0f, da = 0.35f + 0.65f * drums;
                g.setColour (skc::rust.withAlpha (da * 0.35f));
                g.fillRect (dc - 9.0f, 29.0f, 18.0f, 11.0f);
                g.setColour (skc::rust.withAlpha (da));
                g.drawRect (dc - 9.0f, 29.0f, 18.0f, 11.0f, 1.2f);
                g.drawEllipse (dc - 9.0f, 26.0f, 18.0f, 6.0f, 1.2f);
                const float st = 5.0f + 9.0f * drums;
                g.drawLine (dc - 7.0f, 26.0f - st, dc - 1.0f, 28.0f, 1.4f);
                g.drawLine (dc + 7.0f, 26.0f - st, dc + 1.0f, 28.0f, 1.4f);
                // horns: a horn and its call
                const float ha = 0.35f + 0.65f * horns;
                juce::Path hn;
                hn.startNewSubPath (113.0f, 34.0f); hn.lineTo (122.0f, 32.0f); hn.lineTo (129.0f, 25.0f); hn.lineTo (129.0f, 39.0f); hn.lineTo (122.0f, 34.0f);
                hn.closeSubPath();
                g.setColour (gold.withAlpha (ha * 0.3f));
                g.fillPath (hn);
                g.setColour (gold.withAlpha (ha));
                g.strokePath (hn, juce::PathStrokeType (1.2f));
                for (int k = 0; k < 3; ++k)
                {
                    juce::Path a;
                    a.addCentredArc (129.0f, 32.0f, 3.0f + 3.0f * (float) k, 4.0f + 4.0f * (float) k, 0.0f, 0.5f, 2.6f, true);
                    g.setColour (gold.withAlpha (0.1f + 0.9f * juce::jlimit (0.0f, 1.0f, horns * 3.0f - (float) k)));
                    g.strokePath (a, juce::PathStrokeType (1.0f));
                }
                break;
            }
            case 3:   // THE MARCH: you on the dotted route (Journey), footfalls behind you (Walk Time), the front moving (Tide) and rippling (Ebb)
            {
                const float j = pv (pJourney) / 100.0f, walk = pv (pWalk), tide = pv (pTide) / 100.0f, ebb = pv (pEbb) / 100.0f;
                auto P = [] (float u) { return juce::Point<float> (20.0f + 110.0f * u, 40.0f - 30.0f * std::sqrt (u)); };
                for (int i = 0; i <= 28; ++i)
                {
                    const float u = (float) i / 28.0f, a = u <= j ? 0.8f : 0.3f;
                    g.setColour (gold.withAlpha (a));
                    const auto q = P (u);
                    g.fillEllipse (q.x - 0.9f, q.y - 0.9f, 1.8f, 1.8f);
                }
                // the front: a line across the route, nearer you with a negative Tide, rippling with Ebb
                {
                    const float fu = juce::jlimit (0.1f, 0.97f, 0.72f - 0.26f * tide);
                    const auto c = P (fu);
                    const juce::Point<float> t (110.0f, -15.0f / std::sqrt (juce::jmax (fu, 0.05f)));
                    const float len = t.getDistanceFromOrigin();
                    const juce::Point<float> tn = t / len, nn (-tn.y, tn.x);
                    const float rip = 0.8f + 4.0f * ebb;
                    juce::Path fr;
                    for (int i = 0; i <= 8; ++i)
                    {
                        const float k = ((float) i / 8.0f - 0.5f) * 30.0f, o = (i % 2 ? rip : -rip);
                        const auto q = c + nn * k + tn * o;
                        if (i == 0) fr.startNewSubPath (q); else fr.lineTo (q);
                    }
                    g.setColour (skc::rust.withAlpha (0.85f));
                    g.strokePath (fr, juce::PathStrokeType (1.5f));
                }
                // footfalls behind you, more of them the shorter the Walk Time (a long walk is slow; 0 = you stand where Journey puts you)
                if (walk > 0.5f)
                {
                    const int n = 1 + juce::roundToInt (3.0f * (1.0f - norm (walk, 0.0f, 120.0f)));
                    for (int k = 1; k <= n; ++k)
                    {
                        const auto q = P (juce::jmax (0.0f, j - 0.05f * (float) k));
                        g.setColour (skc::text.withAlpha (0.6f - 0.12f * (float) k));
                        g.fillEllipse (q.x - 1.6f, q.y + 3.0f, 3.2f, 2.2f);
                    }
                }
                const auto y = P (j);
                juce::Path you;
                you.addTriangle (-4.5f, 4.0f, 4.5f, 4.0f, 0.0f, -5.0f);
                g.setColour (skc::text);
                g.fillPath (you, juce::AffineTransform::translation (y.x, y.y));
                break;
            }
            case 4:   // THE FIELD: soldiers on a ladder of pitch (Pitch Spread) and wobble (Variation), in the rings of the room (Reverb, Decay)
            {
                const float rv = pv (pReverb) / 100.0f, dec = norm (pv (pDecay), 0.3f, 6.0f), ps = pv (pPitchSpread) / 100.0f, var = pv (pVariation) / 100.0f;
                for (int k = 0; k < 3; ++k)
                {
                    const float rx = (12.0f + 16.0f * (float) k) * (0.55f + 0.9f * dec);
                    g.setColour (gold.withAlpha (0.06f + rv * (0.7f - 0.2f * (float) k)));
                    g.drawEllipse (75.0f - rx, 24.0f - rx * 0.42f, rx * 2.0f, rx * 0.84f, 1.0f);
                }
                for (int i = 0; i < 7; ++i)
                {
                    const float x = 28.0f + 15.5f * (float) i + var * 4.0f * std::sin ((float) i * 2.4f + 0.5f);
                    const float y = 25.0f - 14.0f * ps * ((float) (i - 3) / 3.0f), r = 1.7f + 1.5f * var * (0.5f + 0.5f * std::sin ((float) i * 1.7f));
                    g.setColour (skc::dim.withAlpha (0.5f));
                    g.drawLine (28.0f + 15.5f * (float) i, 42.0f, x, y, 1.0f);
                    g.setColour (i % 2 ? skc::text : skc::spark);
                    g.fillEllipse (x - r, y - r, r * 2.0f, r * 2.0f);
                }
                break;
            }
            default:  // THE SPOILS: the seal grows with Battle Level, the dry lines with Dry, the bars rise to the Ceiling line
            {
                const float lv = norm (pv (pLevel), -24.0f, 12.0f), dry = pv (pDry) / 100.0f, ce = norm (pv (pCeiling), -12.0f, 0.0f);
                g.setColour (gold);
                const float rr = 8.0f + 12.0f * lv;
                g.drawEllipse (75.0f - rr, 23.0f - rr, rr * 2.0f, rr * 2.0f, 1.0f + 0.8f * lv);
                g.setColour (skc::border);
                g.drawLine (63.0f, 23.0f, 87.0f, 23.0f, 1.0f);
                g.drawLine (75.0f, 11.0f, 75.0f, 35.0f, 1.0f);
                g.setColour (skc::dim.withAlpha (0.25f + 0.75f * dry));
                for (float y : { 14.0f, 22.0f, 30.0f })
                    g.drawLine (20.0f, y, 24.0f + 26.0f * dry, y, 1.2f);
                const float base = 40.0f, cy = 40.0f - (8.0f + 28.0f * ce);
                for (int i = 0; i < 3; ++i)
                {
                    const float h = (6.0f + 28.0f * lv) * (i == 1 ? 1.0f : (i == 0 ? 0.7f : 0.85f));
                    const float top = juce::jmax (cy, base - h), x = 104.0f + (float) i * 9.0f;
                    g.setColour (skc::brass.withAlpha (base - h < cy ? 1.0f : 0.7f));
                    g.fillRect (x, top, 6.0f, base - top);
                }
                g.setColour (skc::alert.withAlpha (0.8f));
                g.drawLine (100.0f, cy, 134.0f, cy, 1.0f);
                break;
            }
        }
    }

    // the small gear in the plate's corner
    class GearButton : public juce::Button
    {
    public:
        GearButton() : juce::Button ("extras") {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (3.0f);
            const auto c = b.getCentre();
            const float r = b.getWidth() * 0.5f;
            g.setColour (down || over ? skc::text : skc::brass);
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
                g.drawLine (c.x + std::cos (a) * r * 0.7f, c.y + std::sin (a) * r * 0.7f, c.x + std::cos (a) * r, c.y + std::sin (a) * r, 2.2f);
            }
            g.drawEllipse (c.x - r * 0.68f, c.y - r * 0.68f, r * 1.36f, r * 1.36f, 1.4f);
            g.drawEllipse (c.x - r * 0.26f, c.y - r * 0.26f, r * 0.52f, r * 0.52f, 1.2f);
        }
    };

    void panelHeading (juce::Graphics& g, const juce::String& t, int x, int y, int w)
    {
        g.setColour (skc::brass);
        g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.12f));
        g.drawText (t, x, y, w, 16, juce::Justification::centredLeft, false);
    }

    // What the old PLACES, MARCH, HOST and OUTPUT pages kept out of the cards: each regiment's exact distance and bearing,
    // the route length, Drums on Tempo, the LFE send and (2.14.0) RENDER. Headphones, Lock Randomness and NEW BATTLE moved
    // onto the plate.
    class ExtrasPanel : public juce::Component, private juce::Timer
    {
    public:
        ExtrasPanel (SiegecraftProcessor& p, SiegecraftEditor& e)
            : proc (p), ed (e), reach (p, pReach, "Route Length"), sync (p, pDrumSync, "Drums on Tempo"), decay (p, pDecay, "Reverb Decay"),
              lfe (p, p.lfeParam(), "LFE Send"), render ("RENDER"), length ("60 S")
        {
            for (int u = 0; u < kUnits; ++u)
            {
                places.push_back (std::make_unique<Row> (p, unitDist (u), juce::String()));
                places.push_back (std::make_unique<Row> (p, unitBear (u), juce::String()));
            }
            render.onClick = [this] { ed.renderBed(); };
            render.setTooltip ("Play the battle as it is set now, with your sounds, offline and save it as a WAV to drag into your DAW: stereo, binaural with Headphones on, 5.1 or 7.1, like your track, at your song's tempo. The battle then winds down and its tail rings out, so the file runs a little longer than the length. With Lock Randomness on, the same take every time; off, a new one.");
            length.setTooltip ("How long RENDER makes the battle: 30, 60, 120 or 240 s. Click to change it.");
            length.onClick = [this] { ed.nextBedSeconds(); timerCallback(); };
            chip.readyText = "DRAG THE TAKE TO YOUR DAW";
            chip.busyText = "RENDERING...";
            chip.file = [this] { return ed.bedFile(); };
            chip.busy = [this] { return ed.bedBusy(); };
            for (auto& r : places) addAndMakeVisible (*r);
            for (juce::Component* c : { (juce::Component*) &reach, (juce::Component*) &sync, (juce::Component*) &decay, (juce::Component*) &lfe,
                                        (juce::Component*) &render, (juce::Component*) &length, (juce::Component*) &chip })
                addAndMakeVisible (c);
            setSize (582, 250);
            timerCallback();
            sk::motion::decorateSliders (*this);
            startTimerHz (5);
        }
        ~ExtrasPanel() override { stopTimer(); }

        void resized() override
        {
            int y = 30;
            for (auto& r : places) { r->setBounds (12, y, 272, 22); y += 26; }
            y = 30;
            reach.setBounds (298, y, 272, 22);  y += 26;
            sync.setBounds (298, y, 272, 22);   y += 26;
            decay.setBounds (298, y, 272, 22);  y += 26 + 30;
            lfe.setBounds (298, y, 272, 22);    y += 30;
            render.setBounds (298, y, 180, 28); length.setBounds (486, y, 84, 28); y += 34;
            chip.setBounds (298, y, 272, 28);
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            panelHeading (g, "PLACES (OR DRAG ON THE MAP)", 12, 8, 272);   // (2.8.2: the longer one was cut off)
            panelHeading (g, "ROUTE, DRUMS AND TAIL", 298, 8, 272);
            panelHeading (g, "SURROUND & RENDERING", 298, 116, 272);
        }

    private:
        void timerCallback() override
        {
            const bool surround = proc.getOutputMode() >= 2;
            lfe.setDimmed (! surround, "5.1 / 7.1 only");
            render.setEnabled (! ed.bedBusy());
            length.setButtonText (juce::String (ed.bedSeconds()) + " S");
            chip.readyText = ed.bedFile().existsAsFile() ? "DRAG THE TAKE TO YOUR DAW" : "NO TAKE YET: PRESS RENDER";
            chip.repaint();
        }

        SiegecraftProcessor& proc;
        SiegecraftEditor& ed;
        std::vector<std::unique_ptr<Row>> places;
        Row reach;
        ToggleRow sync;
        Row decay;
        Row lfe;
        sk::ui::TextButton render, length;
        sk::render::DragChip chip;
    };

    std::vector<sk::ui::BankDef> bankDefs()
    {
        std::vector<sk::ui::BankDef> defs;
        // 2.9.0: each bank says which regiments play it
        static const char* const uses[kBanks] = { "Shield Wall, Cavalry", "Archers, Siege shells", "Archers, Siege, Walls", "Cavalry",
                                                  "Siege", "Drums", "Horns", "Army Roar, Murmur", "Inside Walls: rubble", "Inside Walls: gate" };
        for (int bk = 0; bk < kBanks; ++bk) defs.push_back ({ kBankNames[bk], kBankFirst[bk], kBankCount[bk], nullptr, uses[bk] });
        return defs;
    }

    // "starter" on the tiles the starter kit filled (they read "sound", like anything without a name). It lies over the
    // bank and lets every click through; the tile sizes are the bank's own (SkBank.h).
    class StarterNames : public juce::Component
    {
    public:
        StarterNames (SiegecraftProcessor& p, int labelWidth) : proc (p), labelW (labelWidth) { setInterceptsMouseClicks (false, false); }

        void set (const sgc::Dsp::View& v)
        {
            std::array<bool, Dsp::SLOTS> now {};
            for (int s = 0; s < Dsp::SLOTS; ++s)
                now[(size_t) s] = v.slotFlag[(size_t) s] == 1
                                  && proc.state->state.getProperty ("starterName" + juce::String (s), "").toString().isNotEmpty()
                                  && proc.state->state.getProperty ("bankName" + juce::String (s), "").toString().isEmpty();
            if (now != shown) { shown = now; repaint(); }
        }

        void paint (juce::Graphics& g) override
        {
            constexpr int gap = 4, playW = 14, widest = 5;
            const int h = std::max (18, std::min (26, getHeight() / (int) kBanks));
            const int w = (getWidth() - labelW - gap * widest) / widest;
            g.setFont (skc::sans (9.0f));
            for (int bk = 0; bk < kBanks; ++bk)
                for (int k = 0; k < kBankCount[bk]; ++k)
                {
                    if (! shown[(size_t) (kBankFirst[bk] + k)]) continue;
                    const auto t = juce::Rectangle<int> (labelW + k * (w + gap), bk * h, w, h - 2).toFloat();
                    const auto a = t.reduced (4.0f, 2.0f).withTrimmedRight (26.0f).withTrimmedLeft ((float) playW);
                    g.setColour (skc::panel.overlaidWith (skc::brass.withAlpha (0.22f)));
                    g.fillRect (a);
                    g.setColour (skc::dim);
                    g.drawText ("starter", a, juce::Justification::centredLeft, true);
                }
        }

    private:
        SiegecraftProcessor& proc;
        int labelW;
        std::array<bool, Dsp::SLOTS> shown {};
    };

    // What the old SOUNDS page held: Build From Input and the ten banks of your own sounds.
    class SoundsPanel : public juce::Component, private juce::Timer
    {
    public:
        SoundsPanel (SiegecraftProcessor& p, SiegecraftEditor& e)
            : typed (p), ed (e), fromInput (p, pFromInput, "Build From Input"), bank (p, bankDefs(), kSlotSeconds),
              folder (p, folderTargets(), kSlots, kSlotSeconds), names (p, 126), starter ("STARTER SOUNDS"), undo ("UNDO SOUNDS"),
              note ("FOLDER... points the banks at a folder of your own sounds: each bank takes what fits it (file names, folder names, how the sound behaves), RESHUFFLE picks others. Build From Input listens to this track and fills what is still empty. STARTER SOUNDS fills the empty tiles with a plain kit Siegecraft makes, to try it with. Drop files on a row or a tile to use your own: they always come first. The play mark on a full tile lets you hear it.")
        {
            starter.setTooltip ("Fill the empty tiles with the starter kit Siegecraft makes itself: sword clashes, arrows, impacts, hooves, siege crashes, war drums, horns, wind, a far army. Debris and Gate are left for your own samples. Sounds you loaded are kept.");
            starter.onClick = [this] { mark(); ed.makeStarter(); };
            addAndMakeVisible (starter);
            undo.setTooltip ("Take back the last change to your sounds: a clear, a drop, a folder pick or the starter sounds. Up to three steps, while this window is open.");
            undo.onClick = [this] { stepBack(); };
            undo.setEnabled (false);
            addAndMakeVisible (undo);
            bank.onChanged = [this] { touched = true; };
            folder.onChanged = [this] { touched = true; bank.repaint(); };
            bank.setLabelWidth (126);
            bank.cutter = sgc::cutter();     // 2.16.0: a file with several sounds in it fills several tiles, each from its own attack
            folder.cutter = sgc::cutter();
            folder.takeFn = sgc::bestTake;
            bank.onAudition = [this] (int slot) { typed.sendCommand (slot); };   // 2.9.0: hear a sound before the battle uses it
            addAndMakeVisible (fromInput);
            addAndMakeVisible (folder);
            addAndMakeVisible (bank);
            addAndMakeVisible (names);   // (over the bank)
            addAndMakeVisible (note);
            bank.showNamesOnHover();
            constexpr int w = 640;   // (2.9.0: wider, for what plays each bank)
            noteH = note.heightFor (w - 24);
            setSize (w, 10 + 22 + 6 + 28 + 6 + 11 * 24 + 8 + noteH + 10);
            update();
            sk::motion::decorateSliders (*this);
            startTimerHz (10);
        }
        ~SoundsPanel() override { stopTimer(); }

        void resized() override
        {
            fromInput.setBounds (12, 10, 300, 22);
            starter.setBounds (getWidth() - 12 - 170, 8, 170, 26);
            undo.setBounds (getWidth() - 12 - 170 - 8 - 112, 8, 112, 26);
            folder.setBounds (12, 38, getWidth() - 24, 28);
            bank.setBounds (12, 72, getWidth() - 24, 11 * 24);
            names.setBounds (bank.getBounds());
            note.setBounds (12, 72 + 11 * 24 + 8, getWidth() - 24, noteH);
        }
        void paint (juce::Graphics& g) override { g.fillAll (skc::panel); }

        // the sounds as they are now: what the next change can be taken back to (called as the panel opens, and before the starter sounds)
        void mark() { commit(); now = take(); }
        // the starter sounds went in
        void changedElsewhere() { touched = true; }
        // a folder dropped on the window
        void dropFolder (const juce::StringArray& files) { folder.filesDropped (files, 0, 0); }

    private:
        struct Shot { std::vector<float> audio, meta; juce::StringArray props; };
        static constexpr int kSteps = 3;

        Shot take()
        {
            Shot s;
            typed.readLatestMemory (s.audio, s.meta);
            for (const char* key : { "bankName", "bankFiles", "bankFolder", "starterName" })
                for (int i = 0; i < Dsp::SLOTS; ++i) s.props.add (typed.state->state.getProperty (key + juce::String (i), "").toString());
            return s;
        }
        // several changes at once (a cleared row) are one step
        void commit()
        {
            if (! touched) return;
            touched = false;
            steps.push_back (std::move (now));
            if ((int) steps.size() > kSteps) steps.erase (steps.begin());
            now = take();
            undo.setEnabled (true);
        }
        void stepBack()
        {
            commit();
            if (steps.empty()) return;
            now = std::move (steps.back());
            steps.pop_back();
            if (now.meta.size() >= 2) typed.loadMemory (now.audio, now.meta);
            int n = 0;
            for (const char* key : { "bankName", "bankFiles", "bankFolder", "starterName" })
                for (int i = 0; i < Dsp::SLOTS; ++i) typed.state->state.setProperty (key + juce::String (i), now.props[n++], nullptr);
            std::vector<float> lens ((size_t) Dsp::SLOTS, 0.0f);   // (the tiles at once, also while the host runs no audio)
            if (now.meta.size() >= 2 && now.meta[0] > 1000.0f)
                for (int i = 0; i < Dsp::SLOTS && (size_t) (2 + i * 3) < now.meta.size(); ++i) lens[(size_t) i] = now.meta[(size_t) (2 + i * 3)] / now.meta[0];
            bank.setLengths (lens);
            bank.repaint();
            undo.setEnabled (! steps.empty());
        }

        void timerCallback() override
        {
            commit();
            update();
            starter.setEnabled (! ed.starterBusy());
            starter.setButtonText (ed.starterBusy() ? "MAKING..." : "STARTER SOUNDS");
        }
        void update()
        {
            sgc::Dsp::View v;
            if (! typed.copyView (v)) return;
            std::vector<float> lens ((size_t) Dsp::SLOTS);
            std::vector<bool> forged ((size_t) Dsp::SLOTS);
            for (int i = 0; i < Dsp::SLOTS; ++i) { lens[(size_t) i] = v.slotLen[(size_t) i]; forged[(size_t) i] = v.slotFlag[(size_t) i] == 2; }
            bank.setLengths (lens);
            bank.setForged (forged);
            names.set (v);
        }

        SiegecraftProcessor& typed;
        SiegecraftEditor& ed;
        ToggleRow fromInput;
        sk::ui::SoundBank<SiegecraftProcessor> bank;
        sk::ui::FolderPicker<SiegecraftProcessor> folder;
        StarterNames names;
        sk::ui::TextButton starter, undo;
        sk::ui::Note note;
        int noteH = 30;
        Shot now;
        std::vector<Shot> steps;
        bool touched = false;
    };

    // YOUR SOUNDS over the window: it stays until you close it (the cross button, a click beside it, or Escape), so you can go to
    // your file browser and drag from it, and a folder scan carries on.
    class SoundsSheet : public juce::Component
    {
    public:
        SoundsSheet (SiegecraftProcessor& p, SiegecraftEditor& e) : panel (p, e), close ("CLOSE")
        {
            addAndMakeVisible (panel);
            addAndMakeVisible (close);
            close.onClick = [this] { setVisible (false); };
            setWantsKeyboardFocus (true);
        }
        void open()
        {
            panel.mark();
            setVisible (true);
            toFront (true);
        }
        void resized() override
        {
            panel.setCentrePosition (getWidth() / 2, getHeight() / 2 + 14);
            close.setBounds (panel.getRight() - 84, panel.getY() - 28, 84, 24);
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colours::black.withAlpha (0.6f));
            g.setColour (skc::brass);
            g.drawRect (panel.getBounds().expanded (1), 1);
        }
        void mouseDown (const juce::MouseEvent& e) override { if (! panel.getBounds().contains (e.getPosition())) setVisible (false); }
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k != juce::KeyPress::escapeKey) return false;
            setVisible (false);
            return true;
        }
        SoundsPanel panel;

    private:
        sk::ui::TextButton close;
    };
}

//==============================================================================
SiegecraftEditor::SiegecraftEditor (SiegecraftProcessor& p)
    : Editor (p, { "Siege", "craft", "a battle you walk through",
                   "SIEGECRAFT", "BATTLE GENERATOR", { "BATTLE" }, sk::ui::Emblem::swords, 3, "BOOK I", 1, 6 }),
      typed (p), map (p)
{
    setMap (map);
    setTightRows();   // the FIELD card now holds six rows
    setPosterArtHeight (42);   // (its first row touched the picture)
    map.onSounds = [this] { openSounds(); };

    // ---- the plate (860 x 212): Battle Flow on the left, Route on the right, the sounds button and the gear (plate coordinates)
    auto list = [this] (int param, int cols, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, cols);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    list (pFlow, 1, { 14, 28, 176, 50 });
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pRoute, 1);
        cg->setListStyle (true);
        routeList = plate (std::move (cg), { 672, 28, 172, 69 });
    }
    // 2.14.0: what matters for a take, out of the gear panel and onto the plate's left column: headphones,
    // Lock Randomness (the same battle every time) and NEW BATTLE (a new one)
    phonesRow = plate (std::make_unique<sk::ui::ToggleRow> (proc, p.headphonesParam(), "Headphones"), { 14, 132, 176, 22 });
    plate (std::make_unique<sk::ui::ToggleRow> (proc, p.lockParam(), "Lock Randomness"), { 14, 154, 176, 22 });
    {
        auto b = std::make_unique<sk::ui::TextButton> ("NEW BATTLE");
        b->setTooltip ("Roll a new battle: new random choices for every sound. With Lock Randomness on, the new battle is the one that repeats.");
        b->onClick = [this] { typed.reroll(); };
        plate (std::move (b), { 14, 178, 176, 24 });
    }
    {   // 2.16.0: behind castle walls, on the map's right column under the route
        auto r = std::make_unique<sk::ui::Row> (proc, pInside, "Inside Walls");
        r->setStacked (true);
        plate (std::move (r), { 672, 114, 172, 34 });
    }
    plate (std::make_unique<sk::ui::ToggleRow> (proc, pFollow, "Follow Timeline"), { 672, 150, 176, 20 });
    {
        auto b = std::make_unique<sk::ui::TextButton> ("YOUR SOUNDS...");
        b->setTooltip ("Load your own sounds into the ten banks, the starter sounds, and Build From Input (which listens to this track and builds the banks from it).");
        b->onClick = [this] { openSounds(); };
        soundsButton = plate (std::move (b), { 672, 172, 142, 28 });
    }
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: each regiment's exact distance and bearing, route length, Drums on Tempo, LFE send, and RENDER (a 60 s take to drag into your DAW).");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 820, 174, 24, 24 });   // beside YOUR SOUNDS: the top right corner is the map's expand button
    }

    // ---- the row of six cards
    constexpr int d = 46;
    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box)
                                                                               { drawArt (which, g, box, proc); });
    };

    wideCard (0, "THE LINES", "who stands where", art (0));
    dial (0, pWall, "Shield Wall", d);
    row (0, pArchers, "Archers");
    row (0, pCavalry, "Cavalry");
    row (0, pSiege, "Siege");   // (2.14.0: the host shows the same names: Siege, Drums, Horns, Ebb, Haze, Decay)

    wideCard (0, "THE FURY", "how fierce it rages", art (1));
    dial (0, pFury, "Fury", d);
    row (0, pSwell, "Swell");
    row (0, pSpread, "Spread");
    waveRow = row (0, pWaveLen, "Wave Length");

    wideCard (0, "THE HOST", "roar, drum and horn", art (2));
    dial (0, pRoar, "Army Roar", d);
    row (0, pMurmur, "Murmur");
    row (0, pDrums, "Drums");
    row (0, pHorns, "Horns");

    wideCard (0, "THE MARCH", "you walk the battle", art (3));
    journeyDial = dial (0, pJourney, "Journey", d);
    row (0, pWalk, "Walk Time");
    row (0, pTide, "Tide");
    row (0, pEbb, "Ebb");

    wideCard (0, "THE FIELD", "distance and variety", art (4));
    row (0, pHaze, "Haze");
    row (0, pEcho, "Distant Echo");
    row (0, pFar, "Far Battle");
    row (0, pReverb, "Reverb");
    row (0, pPitchSpread, "Pitch Spread");
    row (0, pVariation, "Variation");

    wideCard (0, "THE SPOILS", "what you carry off", art (5));
    dial (0, pLevel, "Battle Level", d);
    row (0, pDry, "Dry");
    row (0, pCeiling, "Ceiling");

    enableLightMode();
    finish();
}

void SiegecraftEditor::openExtras()
{
    if (gearButton == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (typed, *this), getLocalArea (gearButton, gearButton->getLocalBounds()), this);
}

void SiegecraftEditor::openSounds()
{
    if (sheet == nullptr)
    {
        sheet = std::make_unique<SoundsSheet> (typed, *this);
        addChildComponent (*sheet);
        sheet->setBounds (getLocalBounds());
    }
    if (! sheet->isVisible()) static_cast<SoundsSheet*> (sheet.get())->open();
}

SiegecraftEditor::~SiegecraftEditor() = default;

bool SiegecraftEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f) || juce::File (f).isDirectory()) return true;
    return false;
}
void SiegecraftEditor::fileDragEnter (const juce::StringArray&, int, int) { openSounds(); }
void SiegecraftEditor::filesDropped (const juce::StringArray& files, int, int)
{
    openSounds();
    for (auto& f : files)
        if (juce::File (f).isDirectory()) { static_cast<SoundsSheet*> (sheet.get())->panel.dropFolder (files); return; }
}

int SiegecraftEditor::bedSeconds() const
{
    const int s = (int) typed.state->state.getProperty ("renderSeconds", 60);
    return s == 30 || s == 120 || s == 240 ? s : 60;
}
void SiegecraftEditor::nextBedSeconds()
{
    const int s = bedSeconds();
    typed.state->state.setProperty ("renderSeconds", s == 30 ? 60 : s == 60 ? 120 : s == 120 ? 240 : 30, nullptr);
}

// 2.14.0: STARTER SOUNDS: the kit is made on a thread (about 1 s at 48 kHz) and loaded by tick() on the message thread
void SiegecraftEditor::makeStarter()
{
    const double rate = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0;
    auto res = starterResult;
    starterJob.request ([rate, res] (juce::File&, const std::atomic<bool>& cancel)
    {
        sgc::starter::Kit kit;
        if (! sgc::starter::build (rate, kit, [&cancel] { return cancel.load(); })) return false;
        const juce::ScopedLock sl (res->lock);
        res->kit = std::move (kit);
        res->ready = true;
        return true;
    });
}

// 2.14.0: RENDER: the battle as set now (a private engine, offline; SiegecraftRender.h), saved as a WAV for the drag chip
// (2.17.0: in the track's own output: stereo, binaural with Headphones on, 5.1 or 7.1, not stereo only)
void SiegecraftEditor::renderBed()
{
    std::vector<float> params ((size_t) proc.numParams());
    for (int i = 0; i < proc.numParams(); ++i) params[(size_t) i] = proc.getParam (i);
    std::vector<float> a, m;
    typed.readLatestMemory (a, m);   // (also sounds loaded while the host runs no audio)
    // Lock Randomness on: the take you have; off: a new one each time (it gave the same file again)
    const unsigned int sd = proc.getParam (typed.lockParam()) > 0.5f ? typed.currentSeed()
                                                                      : (unsigned int) juce::Random::getSystemRandom().nextInt (0x7fffffff) | 1u;
    const double bpm = typed.hostBpm.load();
    const double seconds = (double) bedSeconds();
    const double rate = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0;
    const int pi = typed.getPresetIndex();
    const juce::String label = juce::isPositiveAndBelow (pi, typed.numPresets()) && ! typed.presetIsEdited() ? typed.presetName (pi) : juce::String ("Custom");
    const auto folder = sk::render::renderFolder ("Siegecraft");
    const auto mode = (sk::OutMode) proc.getOutputMode();
    const double lfe = proc.getParam (proc.lfeParam()) / 100.0;
    const juce::String layout = mode == sk::OutMode::surround71 ? " 7.1" : mode == sk::OutMode::surround51 ? " 5.1"
                              : mode == sk::OutMode::binaural ? " binaural" : "";
    const auto name = juce::File::createLegalFileName ("Siegecraft - " + label + layout + " - " + juce::Time::getCurrentTime().formatted ("%H%M%S"));
    bedJob.request ([params, a, m, sd, rate, bpm, seconds, folder, name, mode, lfe] (juce::File& out, const std::atomic<bool>& cancel)
    {
        auto d = std::make_unique<sgc::Dsp>();
        d->prepare (rate);
        d->regenerate (sd);
        sk::render::loadSlots (*d, a, m, rate);
        d->memoryReady();
        d->setOutput (mode, lfe);
        const int chans = mode == sk::OutMode::surround71 ? 8 : (mode == sk::OutMode::surround51 ? 6 : 2);
        std::vector<std::vector<float>> ch;
        if (! sgc::take::render (*d, params.data(), rate, bpm, seconds, chans, [&cancel] { return cancel.load(); }, ch)) return false;
        out = folder.getChildFile (name + ".wav");
        if (! sk::render::writeSpeakerWav (out, ch, rate)) return false;
        sk::render::pruneRenders (folder, 12);
        return true;
    });
}

void SiegecraftEditor::tick()
{
    // (2.14.0: the starter sounds were made on their thread: load them into the empty slots only, here on the message thread)
    {
        sgc::starter::Kit kit;
        bool got = false;
        {
            const juce::ScopedLock sl (starterResult->lock);
            if (starterResult->ready) { kit = std::move (starterResult->kit); starterResult->ready = false; got = true; }
        }
        if (got)
        {
            // what is in the tiles now, loads the engine has not taken in yet counted too (the window's picture of them is stale while
            // the host runs no audio, and the starter sounds went over yours)
            std::vector<float> a, m;
            typed.readLatestMemory (a, m);
            auto yours = [&m] (int s)
            {
                const auto i = (size_t) (2 + s * 3);
                return i + 2 < m.size() && m[i] > 64.0f && std::lround (m[i + 2]) == 1;
            };
            std::vector<sk::render::SlotLoad> loads;
            for (int s = 0; s < Dsp::SLOTS && s < (int) kit.audio.size(); ++s)
                if (! kit.audio[(size_t) s].empty() && ! yours (s))   // never over a sound you loaded
                    loads.push_back ({ s, std::move (kit.audio[(size_t) s]), kit.rate, kit.peak[(size_t) s] });
            if (! loads.empty())
            {
                sk::render::setMemorySlots (typed, loads);
                for (const auto& l : loads) typed.state->state.setProperty ("starterName" + juce::String (l.slot), "starter", nullptr);
                if (sheet != nullptr) static_cast<SoundsSheet*> (sheet.get())->panel.changedElsewhere();
            }
        }
    }
    // (2.14.0: Route does nothing until you walk it: dimmed, still clickable)
    if (routeList != nullptr)
    {
        const bool idle = proc.getParam (pWalk) < 0.5f && proc.getParam (pJourney) < 0.5f;
        const float a = idle ? 0.5f : 1.0f;
        if (routeList->getAlpha() != a) routeList->setAlpha (a);
    }
    // (Binaural is for a stereo track: on 5.1 / 7.1 the headphones switch is dimmed, as it was in the gear panel)
    if (phonesRow != nullptr)
    {
        const bool surround = typed.getOutputMode() >= 2;
        if (phonesRow->isEnabled() == surround) { phonesRow->setEnabled (! surround); phonesRow->setAlpha (surround ? 0.4f : 1.0f); }
    }
    // (Wave Length only matters in Waves)
    if (waveRow != nullptr) waveRow->setDimmed (proc.getParam (pFlow) < 0.5f, "Endless");
    // (2.8.2: Journey does nothing while Walk Time walks you; it stayed live)
    if (journeyDial != nullptr)
    {
        const bool walking = proc.getParam (pWalk) > 0.5f;
        if (journeyDial->isEnabled() == walking) { journeyDial->setEnabled (! walking); journeyDial->setAlpha (walking ? 0.4f : 1.0f); }
    }
}

void SiegecraftEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    // 2.14.0: what the cards don't show (they showed Fury, Journey, Tide and Ceiling again): what reaches the input,
    // how many sounds the battle has, and whether the battle repeats (Ceiling is on its card; four items ran into the credit)
    sgc::Dsp::View v;
    const bool haveV = typed.copyView (v);
    int have = 0, built = 0;
    if (haveV) for (int s = 0; s < Dsp::SLOTS; ++s) if (v.slotFlag[(size_t) s] != 0) { ++have; if (v.slotFlag[(size_t) s] == 2) ++built; }
    labels.add ("INPUT");     values.add (! haveV || v.inputDb <= -70.0f ? juce::String ("-") : juce::String (juce::roundToInt (v.inputDb)) + " dB");
    labels.add ("SOUNDS");    values.add (juce::String (have) + " of " + juce::String (Dsp::SLOTS));
    labels.add ("BATTLE");    values.add (proc.getParam (typed.lockParam()) > 0.5f ? "LOCKED" : "FREE");
    juce::ignoreUnused (built);
    int n = 0;
    juce::String phase;
    if (haveV)
    {
        for (auto& e : v.ev) if (e.type >= 0 && e.type != Dsp::tWash && e.type != Dsp::tFar && e.type != Dsp::tRumble && e.type != Dsp::tLead) ++n;
        if (v.flow == 1) phase = juce::String (kPhaseNames[juce::jlimit (0, 4, v.phase)]) + ": ";
    }
    rightLabel = "IN THE FRAY";
    rightValue = phase + juce::String (n) + " sounds";
}
