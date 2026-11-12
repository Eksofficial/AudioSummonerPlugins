#include "LegionEditor.h"
#include "SkBank.h"

using namespace lgn;

namespace
{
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

    // your three banners (blue steel, brass, green), and the foe in crimson
    juce::Colour bannerColour (int b)
    {
        switch (b)
        {
            case 1:  return juce::Colour (0xffc9a45a);
            case 2:  return juce::Colour (0xff86ad6c);
            default: return juce::Colour (0xff6f97c8);
        }
    }
    const juce::Colour foeColour (0xffd8404f);

    const char* bannerNumeral (int b) { return b == 0 ? "I" : (b == 1 ? "II" : "III"); }

    const char* foeStateName (int s)
    {
        static const char* const n[] = { "", "WATCHING", "ADVANCING", "CHARGING", "FIGHTING", "FALLING BACK", "CHASING YOU", "SPRINGING OUT" };
        return n[juce::jlimit (0, 7, s)];
    }

    // "1 O'CLOCK" for an angle around you (0 = ahead, + = right)
    juce::String oClock (float az)
    {
        int h = juce::roundToInt (az / twoPi * 12.0f);
        h = ((h % 12) + 12) % 12;
        return juce::String (h == 0 ? 12 : h) + " O'CLOCK";
    }

    float wrapPi (float a) { while (a > pi) a -= twoPi; while (a < -pi) a += twoPi; return a; }

    // the ground of each environment: its colour, its marks, its road (half width, metres; 0 = none)
    struct Ground { juce::Colour base, mark, road; float roadHalf; };
    Ground groundOf (int env)
    {
        switch (env)
        {
            case eForest:    return { juce::Colour (0xff141d16), juce::Colour (0xff22301f), juce::Colour (0xff2f2a20), 2.5f };
            case ePass:      return { juce::Colour (0xff22232a), juce::Colour (0xff32333b), juce::Colour (0xff34322e), 3.0f };
            case eCourtyard: return { juce::Colour (0xff2a2724), juce::Colour (0xff34302b), juce::Colour (0xff2a2724), 0.0f };
            case eStreets:   return { juce::Colour (0xff1b1917), juce::Colour (0xff2e2a26), juce::Colour (0xff292522), 5.5f };
            case eHall:      return { juce::Colour (0xff2a221d), juce::Colour (0xff342a23), juce::Colour (0xff4a1f24), 2.0f };
            case eSwamp:     return { juce::Colour (0xff19211c), juce::Colour (0xff2c3a26), juce::Colour (0xff2b2a20), 2.0f };
            case eSnow:      return { juce::Colour (0xff3f4650), juce::Colour (0xff535b67), juce::Colour (0xff333a43), 3.0f };
            case eDesert:    return { juce::Colour (0xff3d3222), juce::Colour (0xff4b3e2a), juce::Colour (0xff463a28), 3.0f };
            case eBridge:    return { juce::Colour (0xff10202a), juce::Colour (0xff1c3442), juce::Colour (0xff3b2c1f), 4.5f };
            default:         return { juce::Colour (0xff1b241a), juce::Colour (0xff2c3a26), juce::Colour (0xff3a3226), 3.0f };
        }
    }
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

// you stand low on the field: most of it is ahead of you, where the army is going
juce::Point<float> LegionMap::centre() const { return { getWidth() * 0.5f, getHeight() * 0.64f }; }
float LegionMap::maxRadius() const { return getHeight() * 0.64f - 14.0f; }
float LegionMap::pxPerM() const { return maxRadius() / juce::jmax (10.0f, viewM); }
float LegionMap::toRadius (float m) const { return juce::jmax (0.0f, m) * pxPerM(); }
float LegionMap::toMetres (float r) const { return juce::jmax (0.0f, r) / pxPerM(); }

juce::Point<float> LegionMap::toScreen (float xm, float ym) const
{
    const auto c = centre();
    const float k = pxPerM();
    return { c.x + xm * k, c.y - ym * k };
}

// the banner stands just behind its front rank, at the legion's distance
juce::Point<float> LegionMap::bannerPoint (int b) const
{
    const float az = haveView ? view.bannerAz[b] : param (pBearing1 + b) * pi / 180.0f;
    const float d = juce::jmax (1.5f, haveView ? view.bannerDist[b] : param (pDistance));   // as seen from where you are now
    return toScreen (d * std::sin (az), d * std::cos (az));
}

juce::Point<float> LegionMap::foePoint() const
{
    return toScreen (view.foeDist * std::sin (view.foeAz), view.foeDist * std::cos (view.foeAz));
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

// the foe can be placed while it stands or comes at a bearing of yours (Alert, Battle)
bool LegionMap::foeDraggable() const
{
    return haveView && view.foeVis > 0.3f && (view.scene == sAlert || view.scene == sBattle);
}

bool LegionMap::foeAt (juce::Point<float> p) const
{
    if (! foeDraggable()) return false;
    const auto q = foePoint();
    return juce::jmin (q.getDistanceFrom (p), (q + juce::Point<float> (5.0f, -14.0f)).getDistanceFrom (p)) < 18.0f;
}

void LegionMap::tick()
{
    haveView = typed.copyView (view) || haveView;

    // zoom to fit your army and the foe
    if (haveView)
    {
        float want = view.dist + 0.6f * view.depth;
        if (view.foeVis > 0.05f) want = juce::jmax (want, view.foeDist + 10.0f);
        want = juce::jlimit (24.0f, 320.0f, 1.3f * juce::jmax (16.0f, want));
        viewM = zoomed ? viewM + (want - viewM) * 0.04f : want;
        zoomed = true;
    }

    for (int i = 0; i < NE; ++i)
    {
        const auto& e = view.e[(size_t) i];
        if (e.gain < 0.01f) { act[(size_t) i] *= 0.8f; placed[(size_t) i] = false; vel[(size_t) i] = {}; continue; }
        const auto p = toScreen (e.x, e.y);
        if (! placed[(size_t) i]) { shown[(size_t) i] = p; placed[(size_t) i] = true; }
        const auto prev = shown[(size_t) i];
        shown[(size_t) i] += (p - shown[(size_t) i]) * 0.4f;
        vel[(size_t) i] += ((shown[(size_t) i] - prev) - vel[(size_t) i]) * 0.3f;
        const float target = std::pow (juce::jlimit (0.0f, 1.0f, e.act), 0.7f);
        act[(size_t) i] += (target - act[(size_t) i]) * (target > act[(size_t) i] ? 0.6f : 0.15f);
    }
}

void LegionMap::drawShield (juce::Graphics& g, juce::Point<float> p, float facing, float s, float a, float alpha, juce::Colour c)
{
    // a kite shield, its point the way it faces
    const auto tf = juce::AffineTransform::rotation (facing).translated (p.x, p.y);
    juce::Path sh;
    sh.startNewSubPath (-s, -s * 0.9f);
    sh.quadraticTo (0.0f, -s * 1.25f, s, -s * 0.9f);
    sh.quadraticTo (s * 0.95f, s * 0.4f, 0.0f, s * 1.5f);
    sh.quadraticTo (-s * 0.95f, s * 0.4f, -s, -s * 0.9f);
    sh.closeSubPath();

    g.setColour (juce::Colours::black.withAlpha (0.45f * alpha));
    g.fillPath (sh, juce::AffineTransform::translation (1.0f, 1.5f).followedBy (tf));
    g.setColour (c.darker (0.5f - 0.4f * a).withAlpha (alpha * (0.7f + 0.3f * a)));
    g.fillPath (sh, tf);
    g.setColour (c.brighter (0.3f + 0.6f * a).withAlpha (alpha * (0.6f + 0.4f * a)));
    g.strokePath (sh, juce::PathStrokeType (juce::jmax (0.8f, s * 0.18f)), tf);

    // the boss lights as the body steps or strikes
    const auto boss = juce::Point<float> (0.0f, -s * 0.15f).transformedBy (tf);
    const float br = juce::jmax (0.8f, s * 0.28f);
    g.setColour (skc::spark.withAlpha (alpha * (0.2f + 0.8f * a)));
    g.fillEllipse (boss.x - br, boss.y - br, br * 2.0f, br * 2.0f);
}

void LegionMap::drawBanner (juce::Graphics& g, juce::Point<float> p, juce::Colour col, const juce::String& numeral, bool hot)
{
    const float wave = std::sin ((float) time * 3.2f + p.x * 0.05f) * (1.5f + 3.0f * (haveView ? view.wind : 0.0f));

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

    if (numeral.isNotEmpty())
    {
        g.setColour (skc::mapBg);
        g.setFont (skc::sans (9.0f, true));
        g.drawText (numeral, juce::Rectangle<float> (p.x + 1.0f, p.y - 24.0f, 13.0f, 10.0f), juce::Justification::centred);
    }
}

//==============================================================================
// The ground under the army, scrolling past as it marches (world-anchored tiles,
// so the same tree passes by at the same speed as your steps).
void LegionMap::drawScenery (juce::Graphics& g, int env, float travel)
{
    const auto gr = groundOf (env);
    const auto c = centre();
    const float k = pxPerM();
    const float w = (float) getWidth(), h = (float) getHeight();
    g.setColour (gr.base);
    g.fillAll();

    // the visible patch of the world, in metres (y grows ahead; the world has moved back by `travel`)
    const float x0 = -c.x / k, x1 = (w - c.x) / k;
    const float yLo = -(h - c.y) / k + travel, yHi = c.y / k + travel;
    auto at = [&] (float wx, float wy) { return juce::Point<float> (c.x + wx * k, c.y - (wy - travel) * k); };

    // tiles get bigger as the view zooms out, so the marks stay about as dense on screen
    const float T = viewM > 160.0f ? 80.0f : (viewM > 80.0f ? 40.0f : 20.0f);
    const int tx0 = (int) std::floor (x0 / T), tx1 = (int) std::floor (x1 / T);
    const int ty0 = (int) std::floor (yLo / T), ty1 = (int) std::floor (yHi / T);
    const float minPx = 1.4f;

    // marks on the ground: tufts, pebbles, drifts, ripples
    for (int ty = ty0; ty <= ty1; ++ty)
        for (int tx = tx0; tx <= tx1; ++tx)
        {
            juce::Random r ((juce::int64) (env * 7919 + tx * 131 + ty * 977 + 17));
            for (int n = 0; n < 7; ++n)
            {
                const auto p = at ((tx + r.nextFloat()) * T, (ty + r.nextFloat()) * T);
                const float s = juce::jmax (minPx, (0.3f + 0.5f * r.nextFloat()) * k * T / 20.0f);
                g.setColour (gr.mark);
                switch (env)
                {
                    case eSnow: case eDesert:
                        g.drawLine (p.x - s * 2.5f, p.y, p.x, p.y - s * 0.8f, 1.2f);
                        g.drawLine (p.x, p.y - s * 0.8f, p.x + s * 2.5f, p.y, 1.2f);
                        break;
                    case eBridge:
                        g.drawLine (p.x - s * 2.0f, p.y, p.x + s * 2.0f, p.y, 1.0f);
                        break;
                    case ePass: case eStreets: case eCourtyard: case eHall:
                        g.fillEllipse (p.x - s * 0.5f, p.y - s * 0.4f, s, s * 0.8f);
                        break;
                    default:
                        g.drawLine (p.x, p.y, p.x - s * 0.4f, p.y - s, 1.0f);
                        g.drawLine (p.x, p.y, p.x + s * 0.5f, p.y - s * 0.9f, 1.0f);
                        break;
                }
            }
        }

    // paving and floors: a grid that scrolls
    if (env == eCourtyard || env == eHall)
    {
        const float step = env == eHall ? 4.0f : 3.0f;
        if (step * k > 6.0f)
        {
            g.setColour (gr.mark.withAlpha (0.8f));
            for (float wx = std::floor (x0 / step) * step; wx <= x1; wx += step) g.fillRect (c.x + wx * k, 0.0f, 1.0f, h);
            for (float wy = std::floor (yLo / step) * step; wy <= yHi; wy += step) g.fillRect (0.0f, c.y - (wy - travel) * k, w, 1.0f);
        }
    }

    // the road (or the street, the carpet, the bridge's deck)
    if (gr.roadHalf > 0.0f)
    {
        const float rx0 = c.x - gr.roadHalf * k, rw = 2.0f * gr.roadHalf * k;
        g.setColour (gr.road);
        g.fillRect (rx0, 0.0f, rw, h);
        g.setColour (gr.road.darker (0.35f));
        if (env == eBridge)
        {
            for (float wy = std::floor (yLo / 1.2f) * 1.2f; wy <= yHi && 1.2f * k > 3.0f; wy += 1.2f)   // planks
                g.fillRect (rx0, c.y - (wy - travel) * k, rw, 1.0f);
            g.setColour (juce::Colour (0xff5a4530));
            g.fillRect (rx0 - 2.0f, 0.0f, 2.0f, h);
            g.fillRect (rx0 + rw, 0.0f, 2.0f, h);
        }
        else if (env != eHall)
        {
            for (float u : { -0.45f, 0.45f })   // ruts
                g.fillRect (c.x + u * gr.roadHalf * k - 1.0f, 0.0f, 2.0f, h);
            g.setColour (gr.road.brighter (0.25f));
            for (float wy = std::floor (yLo / 4.0f) * 4.0f; wy <= yHi && 4.0f * k > 5.0f; wy += 4.0f)   // stones at the edges
                for (float side : { -1.0f, 1.0f })
                {
                    const auto p = at (side * gr.roadHalf, wy);
                    g.fillEllipse (p.x - 1.6f, p.y - 1.2f, 3.2f, 2.4f);
                }
        }
    }

    // what stands by the road: trees, rocks, houses, pillars, pools, walls
    const float T2 = juce::jmax (30.0f, T * 1.5f);
    const int sx0 = (int) std::floor (x0 / T2), sx1 = (int) std::floor (x1 / T2);
    const int sy0 = (int) std::floor (yLo / T2), sy1 = (int) std::floor (yHi / T2);
    const float clear = gr.roadHalf + 3.0f;
    for (int ty = sy0; ty <= sy1; ++ty)
        for (int tx = sx0; tx <= sx1; ++tx)
        {
            juce::Random r ((juce::int64) (env * 104729 + tx * 7477 + ty * 3571 + 3));
            const int count = env == eForest ? 7 : (env == eField || env == eSnow || env == eDesert ? 2 : 4);
            for (int n = 0; n < count; ++n)
            {
                const float wx = (tx + r.nextFloat()) * T2, wy = (ty + r.nextFloat()) * T2;
                const float rnd = r.nextFloat();
                if (std::abs (wx) < clear) continue;
                const auto p = at (wx, wy);
                switch (env)
                {
                    case eForest: case eSnow:
                    {
                        const float rr = juce::jmax (3.0f, (2.2f + 1.8f * rnd) * k);
                        g.setColour (juce::Colours::black.withAlpha (0.35f));
                        g.fillEllipse (p.x - rr + 2.0f, p.y - rr + 3.0f, rr * 2.0f, rr * 2.0f);
                        g.setColour (env == eSnow ? juce::Colour (0xff22382a) : juce::Colour (0xff1c3422));
                        g.fillEllipse (p.x - rr, p.y - rr, rr * 2.0f, rr * 2.0f);
                        g.setColour (env == eSnow ? juce::Colour (0xff8f9aa6) : juce::Colour (0xff28462e));
                        g.fillEllipse (p.x - rr * 0.6f - rr * 0.15f, p.y - rr * 0.6f - rr * 0.15f, rr * 1.2f, rr * 1.2f);
                        break;
                    }
                    case eField: case eSwamp:
                    {
                        if (env == eSwamp && rnd < 0.6f)
                        {
                            const float rr = juce::jmax (4.0f, (3.0f + 4.0f * rnd) * k);
                            g.setColour (juce::Colour (0xff10282a));
                            g.fillEllipse (p.x - rr * 1.4f, p.y - rr * 0.8f, rr * 2.8f, rr * 1.6f);
                            g.setColour (juce::Colour (0xff3a4a2a));
                            for (int q = 0; q < 4; ++q) g.drawLine (p.x + rr * (1.4f + 0.1f * q), p.y - 1.0f * q, p.x + rr * (1.4f + 0.1f * q) + 1.0f, p.y - 5.0f - 1.0f * q, 1.0f);
                        }
                        else
                        {
                            const float rr = juce::jmax (2.5f, (1.2f + 1.0f * rnd) * k);
                            g.setColour (juce::Colour (0xff253520));
                            g.fillEllipse (p.x - rr, p.y - rr * 0.8f, rr * 2.0f, rr * 1.6f);
                        }
                        break;
                    }
                    case ePass: case eDesert:
                    {
                        const float rr = juce::jmax (2.5f, (1.0f + 2.5f * rnd) * k);
                        juce::Path rock;
                        rock.addTriangle (p.x - rr, p.y + rr * 0.6f, p.x + rr * 0.2f, p.y - rr, p.x + rr, p.y + rr * 0.5f);
                        g.setColour (env == ePass ? juce::Colour (0xff3a3b44) : juce::Colour (0xff2e2619));
                        g.fillPath (rock);
                        break;
                    }
                    case eStreets:
                    {
                        if (std::abs (wx) > 22.0f) break;
                        const float hw = (3.0f + 2.0f * rnd) * k, hh = (4.0f + 3.0f * rnd) * k;
                        const float hx = wx > 0.0f ? juce::jmax (p.x, c.x + clear * k) : juce::jmin (p.x - 2.0f * hw, c.x - clear * k - 2.0f * hw);
                        g.setColour (juce::Colour (0xff121010));
                        g.fillRect (hx + 2.0f, p.y - hh + 3.0f, 2.0f * hw, 2.0f * hh);
                        g.setColour (juce::Colour (0xff3a2a22));
                        g.fillRect (hx, p.y - hh, 2.0f * hw, 2.0f * hh);
                        g.setColour (juce::Colour (0xff57392c));
                        g.drawLine (hx, p.y, hx + 2.0f * hw, p.y, 1.4f);   // the roof's ridge
                        break;
                    }
                    case eHall:
                    {
                        const float px = (wx > 0.0f ? 9.0f : -9.0f), py = std::round (wy / 8.0f) * 8.0f;
                        const auto q = at (px, py);
                        const float rr = juce::jmax (2.5f, 1.0f * k);
                        g.setColour (juce::Colour (0xff4a3d33));
                        g.fillEllipse (q.x - rr, q.y - rr, rr * 2.0f, rr * 2.0f);
                        break;
                    }
                    default: break;
                }
            }
        }

    // walls and cliffs either side
    auto wallBand = [&] (float fromM, juce::Colour col, bool jagged)
    {
        for (float side : { -1.0f, 1.0f })
        {
            const float ex = c.x + side * fromM * k;
            if (side < 0.0f && ex < 0.0f) continue;
            if (side > 0.0f && ex > w) continue;
            juce::Path band;
            band.startNewSubPath (side < 0.0f ? 0.0f : w, 0.0f);
            const int n = 24;
            for (int i = 0; i <= n; ++i)
            {
                const float sy = h * (float) i / (float) n;
                const float wy = (c.y - sy) / k + travel;
                const float jag = jagged ? (2.0f + 2.0f * std::sin (wy * 0.37f) + 1.5f * std::sin (wy * 1.13f)) * k : 0.0f;
                band.lineTo (ex - side * jag, sy);
            }
            band.lineTo (side < 0.0f ? 0.0f : w, h);
            band.closeSubPath();
            g.setColour (col);
            g.fillPath (band);
        }
    };
    if (env == ePass)      wallBand (16.0f, juce::Colour (0xff121318), true);
    if (env == eCourtyard) wallBand (24.0f, juce::Colour (0xff15130f), false);
    if (env == eHall)      wallBand (15.0f, juce::Colour (0xff120f0c), false);
}

//==============================================================================
// The camp: night falls, tents go up about you, the fire burns just ahead (where
// you hear it), the horses are tethered behind.
void LegionMap::drawCamp (juce::Graphics& g, float camp)
{
    const float k = pxPerM();
    g.setColour (juce::Colour (0xff050914).withAlpha (0.42f * camp));
    g.fillAll();

    // tents, round you
    juce::Random r (4242);
    for (int i = 0; i < 9; ++i)
    {
        const float a = r.nextFloat() * twoPi, d = 9.0f + 18.0f * r.nextFloat();
        const auto p = toScreen (d * std::sin (a), d * std::cos (a));
        const float s = juce::jmax (5.0f, 2.2f * k);
        juce::Path tent;
        tent.addTriangle (p.x - s, p.y + s * 0.7f, p.x + s, p.y + s * 0.7f, p.x, p.y - s * 0.9f);
        g.setColour (juce::Colours::black.withAlpha (0.4f * camp));
        g.fillPath (tent, juce::AffineTransform::translation (2.0f, 2.0f));
        g.setColour (juce::Colour (0xff8a7a5a).withAlpha (0.85f * camp));
        g.fillPath (tent);
        g.setColour (juce::Colour (0xff3a3226).withAlpha (camp));
        g.drawLine (p.x, p.y - s * 0.9f, p.x, p.y + s * 0.7f, 1.0f);
    }

    // the horse lines, behind you to the right
    {
        const float a = 2.4f, d = 18.0f;
        const auto p = toScreen (d * std::sin (a), d * std::cos (a));
        const float s = juce::jmax (3.0f, 1.0f * k);
        const float lit = view.bed[(size_t) bedBeasts] > 0.001f ? 1.0f : 0.5f;
        for (int q = 0; q < 4; ++q)
        {
            const float hx = p.x - 3.0f * s + q * 2.2f * s, hy = p.y + std::sin ((float) time * 0.7f + (float) q) * 0.6f;
            g.setColour (juce::Colour (0xff5a4030).withAlpha (camp * lit));
            g.fillEllipse (hx - s, hy - s * 0.45f, s * 2.0f, s * 0.9f);
            g.fillEllipse (hx + s * 0.8f, hy - s * 0.8f, s * 0.7f, s * 0.5f);
        }
        g.setColour (juce::Colour (0xff6a5a40).withAlpha (0.6f * camp));
        g.drawLine (p.x - 4.0f * s, p.y, p.x + 6.0f * s, p.y, 1.0f);
    }

    // the fire, just ahead and to the left of you, flickering
    {
        const float a = -0.35f, d = 5.0f;
        const auto p = toScreen (d * std::sin (a), d * std::cos (a));
        const float burning = view.bed[(size_t) bedFire] > 0.001f ? 1.0f : 0.45f;
        const float fl = 0.75f + 0.25f * std::sin ((float) time * 11.0f) * std::sin ((float) time * 7.3f + 1.0f);
        glow (g, p, 70.0f * fl, juce::Colour (0xffe0803a), 0.35f * camp * burning);
        glow (g, p, 18.0f * fl, juce::Colour (0xffffc070), 0.8f * camp * burning);
        g.setColour (juce::Colour (0xff3a2a1a).withAlpha (camp));
        g.drawLine (p.x - 6.0f, p.y + 3.0f, p.x + 6.0f, p.y - 2.0f, 2.0f);
        g.drawLine (p.x - 6.0f, p.y - 2.0f, p.x + 6.0f, p.y + 3.0f, 2.0f);
    }
}

//==============================================================================
// The foe: a wedge from you to where you hear it, and a label.
void LegionMap::drawFoe (juce::Graphics& g)
{
    if (! haveView || view.foeVis < 0.05f) return;
    const auto c = centre();

    // its bodies on screen: their centre and how wide they look from you
    float sx = 0.0f, sy = 0.0f, sw = 0.0f;
    for (int i = NF; i < NE; ++i)
        if (placed[(size_t) i] && view.e[(size_t) i].gain > 0.01f) { sx += shown[(size_t) i].x; sy += shown[(size_t) i].y; sw += 1.0f; }
    if (sw < 1.0f) return;
    const juce::Point<float> mid { sx / sw, sy / sw };
    const float midAz = std::atan2 (mid.x - c.x, c.y - mid.y);
    float half = 0.05f;
    for (int i = NF; i < NE; ++i)
        if (placed[(size_t) i] && view.e[(size_t) i].gain > 0.01f)
            half = juce::jmax (half, std::abs (wrapPi (std::atan2 (shown[(size_t) i].x - c.x, c.y - shown[(size_t) i].y) - midAz)));
    half = juce::jmin (half + 0.06f, 1.2f);

    const float reach = juce::jmax (60.0f, mid.getDistanceFrom (c) * 1.15f);
    juce::Path wedge;
    wedge.startNewSubPath (c);
    wedge.addCentredArc (c.x, c.y, reach, reach, 0.0f, midAz - half, midAz + half, false);
    wedge.closeSubPath();
    const float a = view.foeVis * (0.09f + 0.12f * view.contact + 0.05f * view.foeStep);
    g.setGradientFill (juce::ColourGradient (foeColour.withAlpha (a * 1.6f), c.x, c.y, foeColour.withAlpha (a * 0.4f), c.x + reach, c.y, true));
    g.fillPath (wedge);
    g.setColour (foeColour.withAlpha (0.35f * view.foeVis));
    g.strokePath (wedge, juce::PathStrokeType (1.0f));
}

void LegionMap::drawSpeakers (juce::Graphics& g, juce::Point<float> c)
{
    // the speakers this output feeds, as a small compass around you
    const int mode = haveView ? view.mode : typed.getOutputMode();
    struct Spk { float az; const char* name; };
    std::vector<Spk> sp;
    if (mode == (int) sk::OutMode::surround71)      sp = { { -30, "L" }, { 30, "R" }, { 0, "C" }, { -90, "LS" }, { 90, "RS" }, { -150, "LB" }, { 150, "RB" } };
    else if (mode == (int) sk::OutMode::surround51) sp = { { -30, "L" }, { 30, "R" }, { 0, "C" }, { -110, "LS" }, { 110, "RS" } };
    else                                             sp = { { -30, "L" }, { 30, "R" } };
    const float r = 36.0f;
    g.setColour (skc::brass.withAlpha (0.12f));
    g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);
    g.setFont (skc::sans (8.0f, true));
    for (auto& s : sp)
    {
        const float t = s.az * pi / 180.0f;
        const juce::Point<float> p { c.x + r * std::sin (t), c.y - r * std::cos (t) };
        g.setColour (skc::brass.withAlpha (0.35f + 0.5f * outNow));
        g.fillEllipse (p.x - 2.0f, p.y - 2.0f, 4.0f, 4.0f);
        const juce::Point<float> q { c.x + (r + 9.0f) * std::sin (t), c.y - (r + 9.0f) * std::cos (t) };
        g.setColour (skc::dim.withAlpha (0.8f));
        g.drawText (s.name, juce::Rectangle<float> (q.x - 10.0f, q.y - 5.0f, 20.0f, 10.0f), juce::Justification::centred, false);
    }
}

void LegionMap::drawStatus (juce::Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    const auto c = centre();
    const int scene = haveView ? view.scene : juce::roundToInt (param (pScene));
    const int env = juce::jlimit (0, kEnvCount - 1, haveView ? view.environment : juce::roundToInt (param (pEnvironment)));

    // what is happening, top centre: the scene, the pace, the place
    {
        juce::String t = juce::String (kScenes[juce::jlimit (0, kSceneCount - 1, scene)]).toUpperCase();
        juce::String rest = "   " + juce::String (juce::roundToInt (haveView ? view.spm : param (pSpeed))) + " STEPS/MIN   "
                          + juce::String (kEnvironments[env]).toUpperCase();
        if (haveView && view.fight > 0.05f) rest += "   FIGHTING " + juce::String (juce::roundToInt (view.fight * 100.0f)) + "%";
        else if (haveView && view.contact > 0.3f) rest += "   THE LINES HAVE MET";
        if (haveView && view.cry > 0.3f) rest += "   CHANTING";
        if (haveView && scene == sCamp && view.camp < 0.95f) rest += "   MAKING CAMP";
        else if (haveView && scene != sCamp && view.camp > 0.05f) rest += "   STRIKING CAMP";
        g.setFont (skc::sans (10.0f, true));
        const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t + rest) + 34.0f;
        const juce::Rectangle<float> r (c.x - tw * 0.5f, 10.0f, tw, 22.0f);
        g.setColour (skc::bg.withAlpha (0.85f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (skc::brass.withAlpha (0.2f + 0.8f * (haveView ? view.step : 0.0f)));   // a beat on every step
        g.fillEllipse (r.getX() + 9.0f, r.getCentreY() - 4.0f, 8.0f, 8.0f);
        const float sw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t);
        g.setColour (scene == sMarch || scene == sCamp ? skc::brass : foeColour.brighter (0.2f));
        g.drawText (t, juce::Rectangle<float> (r.getX() + 22.0f, r.getY(), sw + 4.0f, r.getHeight()), juce::Justification::centredLeft, false);
        g.setColour (skc::text.withAlpha (0.85f));
        g.drawText (rest, juce::Rectangle<float> (r.getX() + 22.0f + sw, r.getY(), tw, r.getHeight()), juce::Justification::centredLeft, false);
    }

    // the foe's label, by its banner
    if (haveView && view.foeVis > 0.15f)
    {
        const auto fp = foePoint();
        const juce::String l1 = "THE FOE   " + juce::String (view.foeSoldiers);
        const juce::String l2 = juce::String (juce::roundToInt (view.foeDist)) + " M   " + oClock (view.foeAz) + "   " + foeStateName (view.foeState);
        g.setFont (skc::sans (9.5f, true));
        const float bw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), l2) + 18.0f;
        float bx = fp.x + 24.0f, by = fp.y - 40.0f;
        if (bx + bw > w - 6.0f) bx = fp.x - 24.0f - bw;
        bx = juce::jlimit (6.0f, w - bw - 6.0f, bx);
        by = juce::jlimit (40.0f, h - 70.0f, by);
        const juce::Rectangle<float> r (bx, by, bw, 32.0f);
        g.setColour (skc::bg.withAlpha (0.85f * view.foeVis));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (foeColour.withAlpha (0.6f * view.foeVis));
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        g.setColour (foeColour.brighter (0.3f).withAlpha (view.foeVis));
        g.drawText (l1, r.withHeight (16.0f).translated (9.0f, 1.0f), juce::Justification::centredLeft, false);
        g.setColour (skc::text.withAlpha (0.8f * view.foeVis));
        g.setFont (skc::sans (9.0f));
        g.drawText (l2, r.withTrimmedTop (15.0f).translated (9.0f, 0.0f), juce::Justification::centredLeft, false);
    }

    // the campaign: its legs as a strip, where you are in it
    if (haveView && view.arc > 0 && view.legs > 0 && view.campaignLen > 1.0f)
    {
        const juce::Rectangle<float> bar (12.0f, h - 66.0f, w - 24.0f, 24.0f);
        g.setColour (skc::bg.withAlpha (0.85f));
        g.fillRoundedRectangle (bar.expanded (0.0f, 4.0f).withTrimmedTop (-10.0f), 6.0f);
        const auto strip = bar.reduced (8.0f, 4.0f).withTrimmedTop (2.0f);
        auto sceneCol = [] (int sc)
        {
            switch (sc)
            {
                case sAlert:     return juce::Colour (0xffc9923a);
                case sAmbush:    return juce::Colour (0xffe0505e);
                case sBattle:    return juce::Colour (0xffb8303e);
                case sAftermath: return juce::Colour (0xff6a6470);
                case sRout:      return juce::Colour (0xff8a4aa0);
                case sCamp:      return juce::Colour (0xff3a5a8a);
                default:         return juce::Colour (0xff6f7f5a);
            }
        };
        const float len = view.campaignLen;
        g.setFont (skc::sans (8.0f, true));
        for (int i = 0; i < view.legs; ++i)
        {
            const float x0 = strip.getX() + strip.getWidth() * view.legStart[(size_t) i] / len;
            const float x1 = strip.getX() + strip.getWidth() * (view.legStart[(size_t) i] + view.legDur[(size_t) i]) / len;
            const auto seg = juce::Rectangle<float> (x0, strip.getY(), juce::jmax (1.0f, x1 - x0 - 1.0f), strip.getHeight());
            const bool now = i == view.leg;
            g.setColour (sceneCol (view.legScene[(size_t) i]).withAlpha (now ? 0.95f : 0.55f));
            g.fillRect (seg);
            if (seg.getWidth() > 34.0f)
            {
                g.setColour (skc::text.withAlpha (now ? 1.0f : 0.7f));
                g.drawFittedText (juce::String (kScenes[juce::jlimit (0, kSceneCount - 1, (int) view.legScene[(size_t) i])]).toUpperCase(),
                                  seg.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 0.7f);
            }
            // a new place on the road
            if (i > 0 && view.legEnv[(size_t) i] != view.legEnv[(size_t) (i - 1)])
            {
                g.setColour (skc::text.withAlpha (0.6f));
                g.fillRect (x0 - 1.0f, strip.getY() - 3.0f, 1.0f, strip.getHeight() + 3.0f);
            }
        }
        const float px = strip.getX() + strip.getWidth() * juce::jlimit (0.0f, 1.0f, view.campaignT / len);
        g.setColour (skc::spark);
        g.fillRect (px - 1.0f, strip.getY() - 4.0f, 2.0f, strip.getHeight() + 8.0f);
        auto mmss = [] (float t) { const int s = juce::jmax (0, (int) t); return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2); };
        g.setColour (skc::dim);
        g.setFont (skc::sans (8.5f, true));
        g.drawText ("CAMPAIGN: " + juce::String (kArcs[juce::jlimit (0, kArcCount - 1, view.arc)]).toUpperCase()
                        + (view.taken ? "   (SCENE TAKEN BY HAND)" : juce::String()),
                    juce::Rectangle<float> (strip.getX(), bar.getY() - 12.0f, strip.getWidth() * 0.7f, 11.0f), juce::Justification::centredLeft, false);
        g.drawText (mmss (view.campaignT) + " / " + mmss (len),
                    juce::Rectangle<float> (strip.getRight() - 120.0f, bar.getY() - 12.0f, 120.0f, 11.0f), juce::Justification::centredRight, false);
    }

    // the key, bottom left
    legend (g, { 12.0f, h - 34.0f }, { { bannerColour (0), 4.0f, false, "your army" },
                                      { foeColour, 4.0f, false, "the foe (the wedge: where you hear it)" },
                                      { skc::spark, 2.5f, false, "lit: stepping or striking" } });
}

//==============================================================================
void LegionMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto c = centre();
    const int env = juce::jlimit (0, kEnvCount - 1, haveView ? view.environment : juce::roundToInt (param (pEnvironment)));
    drawScenery (g, env, haveView ? view.travel : 0.0f);
    if (haveView && view.camp > 0.01f) drawCamp (g, view.camp);

    // dust kicked up behind your army as it marches (not on snow, water, wood or a floor)
    if (haveView && view.spm > 30.0f && env != eSnow && env != eSwamp && env != eBridge && env != eHall)
    {
        float rear = c.y, cx = 0.0f, n = 0.0f;
        for (int i = 0; i < NF; ++i)
            if (placed[(size_t) i] && view.e[(size_t) i].gain > 0.01f) { rear = juce::jmax (rear, shown[(size_t) i].y); cx += shown[(size_t) i].x; n += 1.0f; }
        if (n > 0.0f)
        {
            cx /= n;
            const float amt = juce::jlimit (0.0f, 1.0f, (view.spm - 30.0f) / 120.0f) * (1.0f - view.fight);
            for (int q = 0; q < 7; ++q)
            {
                const float u = std::fmod ((float) time * 0.35f + (float) q / 7.0f, 1.0f);
                const float px = cx + 30.0f * std::sin ((float) q * 2.1f + (float) time * 0.3f);
                const float py = rear + 6.0f + u * 70.0f;
                const float rr = 8.0f + 26.0f * u;
                g.setColour (juce::Colour (0xffa08a68).withAlpha (0.16f * amt * (1.0f - u)));
                g.fillEllipse (px - rr, py - rr * 0.6f, rr * 2.0f, rr * 1.2f);
            }
        }
    }

    // wind: streaks drifting across the field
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

    // distance rings, labelled, at round numbers that fit this zoom
    for (float m : { 5.0f, 10.0f, 25.0f, 50.0f, 100.0f, 200.0f, 300.0f })
    {
        const float r = toRadius (m);
        if (r < 40.0f || r > maxRadius() * 1.05f) continue;
        dashedRing (g, c, r, 0.16f);
        ringLabel (g, { c.x + r * 0.71f + 4.0f, c.y - r * 0.71f }, juce::String (juce::roundToInt (m)) + " M");
    }

    drawSpeakers (g, c);

    // haze: past 100% Spread the legion stops being points and fills the air
    if (haveView && view.spread > 1.0f)
    {
        const float hz = juce::jlimit (0.0f, 1.0f, view.spread - 1.0f);
        const float r = toRadius (view.dist + view.depth * 0.5f) + 18.0f;
        juce::ColourGradient cg (skc::steel.withAlpha (0.02f), c.x, c.y, skc::steel.withAlpha (0.0f), c.x + r, c.y, true);
        cg.addColour (0.75, skc::steel.withAlpha (0.16f * hz));
        g.setGradientFill (cg);
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    }

    drawFoe (g);

    // both armies, farthest first. Yours point the way they march (up); the foe's point at you.
    // A body on the move trails streaks behind it.
    if (haveView)
    {
        std::array<int, NE> order {};
        for (int i = 0; i < NE; ++i) order[(size_t) i] = i;
        std::sort (order.begin(), order.end(), [this] (int a, int b)
        {
            return std::hypot (view.e[(size_t) a].x, view.e[(size_t) a].y) > std::hypot (view.e[(size_t) b].x, view.e[(size_t) b].y);
        });

        const float k = pxPerM();
        const float pointAlpha = view.spread > 1.0f ? 1.0f - 0.55f * juce::jlimit (0.0f, 1.0f, view.spread - 1.0f) : 1.0f;
        for (int i : order)
        {
            const auto& e = view.e[(size_t) i];
            if (e.gain < 0.01f || ! placed[(size_t) i]) continue;
            const bool foe = i >= NF;
            const float s = juce::jlimit (2.6f, 6.0f, 1.1f * k + 1.6f);
            const auto p = shown[(size_t) i];
            const float a = act[(size_t) i];
            const auto col = foe ? foeColour : bannerColour (juce::jlimit (0, NBan - 1, e.banner));
            const float facing = foe ? std::atan2 (c.x - p.x, p.y - c.y) : pi;
            const float alpha = juce::jlimit (0.2f, 1.0f, e.gain) * pointAlpha;

            const auto v = vel[(size_t) i];
            const float sp = v.getDistanceFromOrigin();
            if (sp > 0.35f)
            {
                const auto dir = v / sp;
                const float len = juce::jmin (20.0f, sp * 7.0f);
                g.setColour (col.withAlpha (0.35f * alpha));
                for (float off : { -0.6f, 0.6f })
                {
                    const juce::Point<float> o { -dir.y * off * s, dir.x * off * s };
                    g.drawLine (p.x + o.x - dir.x * s * 1.6f, p.y + o.y - dir.y * s * 1.6f,
                                p.x + o.x - dir.x * (s * 1.6f + len), p.y + o.y - dir.y * (s * 1.6f + len), 1.0f);
                }
            }
            if (a > 0.08f) glow (g, p, s * (3.0f + 4.0f * a), col, 0.25f * a * e.gain);
            drawShield (g, p, facing, s, a, alpha, col);
        }

        // where the lines have met: sparks between each foe and the nearest of yours
        if (view.contact > 0.05f)
        {
            juce::Random sr ((juce::int64) (time * 12.0));
            int sparks = 0;
            for (int i = NF; i < NE && sparks < 14; ++i)
            {
                if (! placed[(size_t) i] || view.e[(size_t) i].gain < 0.01f) continue;
                int best = -1;
                float bestD = 7.0f * k + 12.0f;
                for (int j = 0; j < NF; ++j)
                {
                    if (! placed[(size_t) j] || view.e[(size_t) j].gain < 0.01f) continue;
                    const float d = shown[(size_t) i].getDistanceFrom (shown[(size_t) j]);
                    if (d < bestD) { bestD = d; best = j; }
                }
                if (best < 0) continue;
                const float flick = juce::jmax (act[(size_t) i], act[(size_t) best]);
                if (sr.nextFloat() > 0.35f + 0.65f * flick) continue;
                const auto m = (shown[(size_t) i] + shown[(size_t) best]) * 0.5f;
                const float rr = (3.0f + 5.0f * sr.nextFloat()) * view.contact;
                glow (g, m, rr * 2.6f, skc::spark, 0.5f * view.contact);
                g.setColour (skc::spark.withAlpha (0.9f * view.contact));
                for (int q = 0; q < 4; ++q)
                {
                    const float t = sr.nextFloat() * twoPi;
                    g.drawLine (m.x + std::cos (t) * rr * 0.4f, m.y + std::sin (t) * rr * 0.4f, m.x + std::cos (t) * rr, m.y + std::sin (t) * rr, 1.1f);
                }
                ++sparks;
            }
        }
    }

    // banners on top, where you can grab them: yours, and the foe's
    {
        const int n = haveView ? view.banners : juce::roundToInt (param (pBanners));
        for (int b = 0; b < n; ++b) drawBanner (g, bannerPoint (b), bannerColour (b), bannerNumeral (b), b == dragBanner);
        if (haveView && view.foeVis > 0.15f)
            drawBanner (g, foePoint(), foeColour.withMultipliedAlpha (view.foeVis), {}, dragFoe);
    }

    drawListener (g, c);
    drawStatus (g);

    infoBox (g, { (float) getWidth() - 214.0f, 40.0f, 202.0f, 34.0f },
             "Drag a banner to aim it, the foe's to place it.\nDrag the field: distance and wheel.");

    if (haveView && view.foldListen)
        infoBox (g, { c.x - 110.0f, (float) getHeight() - 64.0f, 220.0f, 24.0f }, "LISTENING TO THE FOLD-DOWN");

    // Legion makes no sounds of its own: say so until it has some
    if (haveView)
    {
        int have = 0;
        for (auto len : view.slotLen) if (len > 0.0f) ++have;
        if (have == 0)
            infoBox (g, { c.x - 190.0f, c.y - 120.0f, 380.0f, 46.0f },
                     view.fromInput
                        ? juce::String ("LISTENING. Play sound into Legion's track: it builds its army from what it hears (hits become steps, "
                                        "mail, steel and drums; voices become soldiers and horns). Or load your own on the SOUNDS tab.")
                        : juce::String ("BRING YOUR OWN SOUNDS, or turn Build From Input on (SOUNDS tab). Drop sound files on a row there; an empty bank stays silent."),
                     false);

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
            infoBox (g, { (float) getWidth() - 212.0f, 80.0f, 200.0f, 22.0f }, t);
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
    dragFoe = foeAt (e.position);
    dragBanner = dragFoe ? -1 : bannerAt (e.position);
    dist0 = param (pDistance);
    for (int b = 0; b < NBan; ++b) bearing0[(size_t) b] = param (pBearing1 + b);
    if (dragFoe)              gestureBegin ({ pFoeBearing, pFoeDist });
    else if (dragBanner >= 0) gestureBegin ({ pBearing1 + dragBanner, pDistance });
    else                      gestureBegin ({ pDistance, pBearing1, pBearing2, pBearing3 });
}

void LegionMap::mouseDrag (const juce::MouseEvent& e)
{
    if (dragLocked) return;
    auto wrap = [] (float d) { while (d > 180.0f) d -= 360.0f; while (d < -180.0f) d += 360.0f; return d; };
    const auto c = centre();
    const auto d = e.position - c;

    if (dragFoe)
    {
        if (d.getDistanceFromOrigin() < 4.0f) return;
        dragSet (pFoeBearing, std::round (wrap (std::atan2 (d.x, -d.y) * 180.0f / pi)));
        dragSet (pFoeDist, juce::jlimit (10.0f, 300.0f, toMetres (d.getDistanceFromOrigin())));
        return;
    }

    if (dragBanner >= 0)
    {
        // aim the banner where you point (minus the Wheel's running turn), pull it in or out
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

void LegionMap::mouseUp (const juce::MouseEvent&) { if (! dragLocked) gestureEnd(); dragLocked = false; dragBanner = -1; dragFoe = false; }

void LegionMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (haveView && std::abs (view.lx) + std::abs (view.ly) > 1.5f) return;
    if (foeAt (e.position)) { resetParams ({ pFoeBearing, pFoeDist }); return; }
    const int b = bannerAt (e.position);
    if (b >= 0) resetParams ({ pBearing1 + b });
    else        resetParams ({ pDistance, pBearing1, pBearing2, pBearing3 });
}

//==============================================================================
LegionEditor::LegionEditor (LegionProcessor& p)
    : Editor (p, { "Leg", "ion", "an army on the march, and you in the middle of it",
                   "LEGION", "ARMY MARCH SIMULATOR", { "ARMY", "CAMPAIGN", "FOE", "MARCH", "WALK", "MIX", "SOUNDS", "OUTPUT" }, sk::ui::Emblem::banner, 2, "BOOK III", 3 }),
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

    heading (1, "CAMPAIGN");
    choices (1, pArc, 3);
    row (1, pLength);
    choices (1, pClock, 2);
    toggle (1, pTravel);
    heading (1, "THE SCENE NOW");
    choices (1, pScene, 4);
    row (1, pSceneTime);
    note (1, "With a campaign on it picks the scene; choose one to take over until its next leg. NEW ARMY rolls another campaign.", 2);

    heading (2, "THE FOE");
    row (2, pFoeSize);
    row (2, pFoeBearing);
    row (2, pFoeDist);
    row (2, pFoeApproach);
    choices (2, pFoeMood, 4);
    row (2, pFoePitch);
    note (2, "The foe plays your sounds too, transposed and a little harsher. It shows itself in Alert, Ambush, Battle and Rout.", 2);

    heading (3, "THE MARCH");
    toggle (3, pSync);
    toggle (3, pCharge);
    row (3, pChargeTime);
    row (3, pHalt);
    row (3, pWheel);
    heading (3, "WHERE THEY STAND");
    row (3, pDistance);
    row (3, pDepth);
    row (3, pFrontage);
    row (3, pBanners);
    row (3, pGlide);

    heading (4, "JOURNEY: YOU WALK THE ARMY");
    choices (4, pRoute, 3);
    row (4, pReach);
    row (4, pWalk);
    journeyRow = row (4, pJourney);
    heading (4, "TIDE: THE ARMY MOVES");
    row (4, pTide);
    row (4, pEbb);
    heading (4, "MILLING");
    row (4, pMilling);

    heading (5, "WHAT YOU HEAR");
    row (5, pSteps);
    row (5, pArmour);
    row (5, pVoices);
    row (5, pDrums);
    row (5, pHorns);
    row (5, pCampSounds);
    row (5, pBeds);
    row (5, pAmbience);
    heading (5, "THE PLACE");
    row (5, pRoom);
    row (5, pWind);

    toggle (kSoundsTab, pFromInput);
    {
        std::vector<sk::ui::BankDef> defs;
        for (int bk = 0; bk < kBanks; ++bk) defs.push_back ({ kBankNames[bk], kBankFirst[bk], kBankCount[bk], bk == bBeds ? kBedNames : nullptr });
        auto b = std::make_unique<sk::ui::SoundBank<LegionProcessor>> (p, defs, kSlotSeconds);
        bank = b.get();
        custom (kSoundsTab, std::move (b), kBanks * 26);
    }
    row (kSoundsTab, pWeight);
    row (kSoundsTab, pPitchSpread);
    row (kSoundsTab, pVariation);

    heading (7, "OUTPUT");
    row (7, pLevel);
    row (7, pCeiling);
    row (7, pWidth);
    choices (7, pCrossover, 2);
    listenButton = button (7, "LISTEN FOLDED", [this]
    {
        wantFold = ! wantFold;
        listenButton->setToggleState (wantFold, juce::dontSendNotification);
        proc.sendCommand (wantFold ? cmdFoldOn : cmdFoldOff);
    });
    listenButton->setTooltip ("Hear the surround mix folded down to stereo, to check nothing cancels.");

    outputSection (7);

    finish();
    if (sk::ui::memoryEmpty (p)) selectTab (kSoundsTab);   // nothing loaded yet: open on the SOUNDS tab
}

bool LegionEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}
void LegionEditor::fileDragEnter (const juce::StringArray&, int, int) { selectTab (kSoundsTab); }

void LegionEditor::tick()
{
    if (journeyRow != nullptr) journeyRow->setDimmed (proc.getParam (pWalk) >= 0.5f, "walking by itself");
    if (bank != nullptr && map.hasView())
    {
        std::vector<float> lens ((size_t) kSlots);
        for (int i = 0; i < kSlots; ++i) lens[(size_t) i] = map.current().slotLen[(size_t) i];
        bank->setLengths (lens);
        std::vector<bool> forged ((size_t) kSlots);
        for (int i = 0; i < kSlots; ++i) forged[(size_t) i] = map.current().slotFlag[(size_t) i] == 2;
        bank->setForged (forged);
    }
    // Lock Randomness restarts from a clean engine, which forgets Listen Folded: re-send it
    if (map.hasView() && map.current().foldListen != wantFold)
        proc.sendCommand (wantFold ? cmdFoldOn : cmdFoldOff);
}

void LegionEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const auto& v = map.current();
    labels.add ("SCENE");    values.add (kScenes[juce::jlimit (0, kSceneCount - 1, map.hasView() ? v.scene : juce::roundToInt (proc.getParam (pScene)))]);
    labels.add ("MOOD");     values.add (kMoods[juce::jlimit (0, kMoodCount - 1, map.hasView() ? v.mood : juce::roundToInt (proc.getParam (pMood)))]);
    labels.add ("FOE");      values.add (map.hasView() && v.foeVis > 0.05f ? juce::String (foeStateName (v.foeState)).toLowerCase() : juce::String ("-"));
    // what it hears: the input's level and how many slots it has built
    labels.add ("INPUT");
    if (! map.hasView() || ! v.fromInput) values.add ("off");
    else
    {
        int built = 0;
        for (auto f : v.slotFlag) if (f == 2) ++built;
        values.add ((v.inputDb > -59.0f ? juce::String (juce::roundToInt (v.inputDb)) + " dB" : juce::String ("silent")) + ", " + juce::String (built) + " built");
    }

    // fold-down: 0 dB = fully decorrelated, a few dB up = panned copies adding,
    // below 0 = something cancels when the mix is folded to stereo
    rightLabel = "FOLD-DOWN";
    if (! map.hasView() || ! v.foldValid) { rightValue = "-"; return; }
    const float db = v.foldDb;
    const juce::String num = (db >= 0.0f ? "+" : "") + juce::String (db, 1) + " dB";
    if (db < -3.0f)      rightValue = num + " CANCELS";
    else if (db < -1.5f) rightValue = num + " THIN";
    else if (db > 4.5f)  rightValue = num + " BUILD-UP";
    else                 rightValue = num + " SAFE";
}
