#include "BrambleEditor.h"
#include "BrambleRender.h"

using namespace brm;
using sk::cantrip::rgb;

namespace
{
    void bramblePalette()
    {
        auto& P = sk::rite::pal();   // (the clearing keeps its own pixel colours)
        P.bg = juce::Colour (0xff0e0e09); P.panel = juce::Colour (0xff191a10); P.line = juce::Colour (0xff4f4a2a);
        P.ink = juce::Colour (0xfff1ead0); P.dim = juce::Colour (0xffa29d7c);
        P.accent = juce::Colour (0xff8fbf4a); P.accent2 = juce::Colour (0xffe2f0b4); P.glow = juce::Colour (0xff9ccf50);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    // Leaf colours per bush: [dark, mid, light, accent]
    const uint32_t kLeafCols[6][4] =
    {
        { 0x2f5f22, 0x3f7a2c, 0x4f9036, 0x5ea43e },   // Shrub
        { 0x22501e, 0x2f6a2a, 0x3a7a30, 0x47883a },   // Hedge
        { 0x6e8e38, 0x8aa848, 0x9cb854, 0xc8d488 },   // Tall Grass
        { 0x6e4420, 0x8a5a2a, 0xa8702e, 0xc08a3a },   // Dry Bramble
        { 0x163828, 0x1f4a3a, 0x2a5a44, 0x34684e },   // Pine Bush
        { 0x5e6e2e, 0x7a8a3a, 0x8a9a46, 0x5a3418 },   // Reeds (accent: the cattail heads)
    };

    const char* modeWord (int mode, int impact)
    {
        if (mode == modeSway) return "Sway loop";
        if (mode == modeBrush) return "Brush Through";
        return kImpacts[juce::jlimit (0, 2, impact)];
    }

    // the mark beside the title: a leaf
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        juce::Path l;
        l.startNewSubPath (r.getX() + 1.0f, r.getBottom() - 1.0f);
        l.quadraticTo (r.getX() + 1.0f, r.getY() + 2.0f, r.getRight() - 1.0f, r.getY() + 1.0f);
        l.quadraticTo (r.getRight() - 2.0f, r.getBottom() - 2.0f, r.getX() + 1.0f, r.getBottom() - 1.0f);
        g.setColour (c);
        g.strokePath (l, juce::PathStrokeType (1.4f));
        g.drawLine (r.getX() + 1.0f, r.getBottom() - 1.0f, r.getRight() - 6.0f, r.getY() + 6.0f, 1.2f);
    }

    const char* const kAbout =
        "Bush foley made of thousands of tiny leaf contacts, with creaking branches, snapping twigs and gusting wind.\n\n"
        "Pick the bush, then what happens to it. Sway: the bush in the wind (drag out seamless loops). Brush Through: someone pushing through it. Impact: something lands in it. Press the button, or click the bush.\n\n"
        "Amount, Leaf Size, Dryness, Creak and Snap are the bush itself. Wind and Air belong to Sway, Speed to Brush Through, Force to Brush Through and Impact; what does nothing in this mode is dimmed.\n\n"
        "In Brush Through and Impact, set Trigger to Input Hits and your track sets it off: a footstep track rustles the bush.\n\n"
        "Drop a short leaf recording on the window (or LOAD) and its grains replace the built-in leaves; Recording is how much of it you hear.\n\n"
        "The export renders every variation by itself: drag them all into your DAW, or SAVE ALL into a folder. The same Seed always gives the same sound.";
}

juce::AudioProcessorEditor* BrambleTraits::createEditor (sk::SkProcessorBase& p)
{
    bramblePalette();
    return sk::rite::makeEditor<BrambleEditor> (static_cast<BrambleProcessor&> (p));
}

//==============================================================================
BushScene::BushScene (BrambleProcessor& p) : Scene (p), typed (p), rnd (11)
{
    const std::map<char, uint32_t> folk { { 'h', rgb (0x6a4a8a) }, { 'H', rgb (0x4a2e66) }, { 's', rgb (0xf0c49a) }, { 'e', rgb (0x1a0e0a) },
                                          { 'c', rgb (0x8a5a32) }, { 'C', rgb (0x5e3a1e) }, { 'b', rgb (0x3a2414) }, { 'g', rgb (0xd9a441) } };
    walk[0] = sk::cantrip::makeSprite ({ "..hhh..", ".hhhhh.", ".hsess.", ".hssss.", "HcccccH", "scccccs", ".ccgcc.", ".ccccc.", ".CC.CC.", ".bb..bb", "bb....b" }, folk);
    walk[1] = sk::cantrip::makeSprite ({ "..hhh..", ".hhhhh.", ".hsess.", ".hssss.", "HcccccH", "scccccs", ".ccgcc.", ".ccccc.", "..CCC..", "..bbb..", "..b.bb." }, folk);
    legs = sk::cantrip::makeSprite ({ "bb.bb", "b...b", "p...p", "p...p", "pp.pp", ".p.p." }, { { 'b', rgb (0x3a2414) }, { 'p', rgb (0x6a4a8a) } });
    rock = sk::cantrip::makeSprite ({ ".gGG.", "gGGGG", "GGGGd", ".Gdd." }, { { 'g', rgb (0xb8b4a8) }, { 'G', rgb (0x8a867a) }, { 'd', rgb (0x5a5850) } });
    cone = sk::cantrip::makeSprite ({ ".k.", "kKk", "KkK", "kKk", ".K." }, { { 'k', rgb (0x8a5a2a) }, { 'K', rgb (0x5e3a1a) } });
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void BushScene::buildBackdrop (int bush)
{
    backdrop.assign ((size_t) (W * H), 0u);
    juce::Random r (3 + bush);
    auto put = [this] (int x, int y, uint32_t c) { if (x >= 0 && y >= 0 && x < W && y < H) backdrop[(size_t) (y * W + x)] = c; };
    const bool pine = bush == 4, autumn = bush == 3, reeds = bush == 5;
    const juce::Colour skyTop (pine ? 0xff6f93b0 : (autumn ? 0xff9fb4c8 : 0xff86b8dc)), skyLow (pine ? 0xffc6d2cc : (autumn ? 0xffeadcbc : 0xffd6e8d4));
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            put (x, y, skyTop.interpolatedWith (skyLow, juce::jlimit (0.0f, 1.0f, (float) y / 70.0f)).getARGB());
    // a soft cloud or two
    for (int k = 0; k < 3; ++k)
    {
        const int cx = 20 + r.nextInt (180), cy = 8 + r.nextInt (16), cw = 18 + r.nextInt (20);
        for (int x = -cw; x <= cw; ++x)
            for (int y = -4; y <= 3; ++y)
                if ((x * x) / (float) (cw * cw) + (y * y) / 14.0f < 1.0f) put (cx + x, cy + y, rgb (0xf2f4ee));
    }
    // far hills (pine: a far forest edge)
    for (int x = 0; x < W; ++x)
    {
        const int top = pine ? 62 + (int) (std::abs (std::sin ((float) x * 0.37f)) * 9.0f + std::sin ((float) x * 0.05f) * 3.0f)
                             : 70 + (int) (std::sin ((float) x * 0.03f + 1.0f) * 6.0f + std::sin ((float) x * 0.11f) * 2.0f);
        for (int y = top; y < 100; ++y) put (x, y, rgb (pine ? 0x3a5a52 : (autumn ? 0x9a9a62 : 0x7fa266)));
    }
    // the ground
    for (int y = 96; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const float v = r.nextFloat();
            uint32_t c = autumn ? (v < 0.2f ? 0x6e6a34 : (v < 0.85f ? 0x7e7a3c : 0x948e48))
                                : (v < 0.2f ? 0x4b7a2a : (v < 0.85f ? 0x5b8f34 : 0x6aa03c));
            if (pine) c = v < 0.3f ? 0x4a5e34 : 0x56683a;
            put (x, y, rgb (c));
        }
    if (reeds)   // water in front of the reed bed
        for (int y = 106; y < H; ++y)
            for (int x = 0; x < W; ++x)
            {
                const float rip = std::sin ((float) x * 0.4f + (float) y * 1.7f);
                put (x, y, rgb (rip > 0.92f ? 0x9cc4dc : (y < 109 ? 0x4a6a5a : 0x3a6488)));
            }
    if (pine)    // fallen needles
        for (int k = 0; k < 120; ++k) put (r.nextInt (W), 100 + r.nextInt (26), rgb (0x8a6a3a));
    if (autumn)  // fallen leaves
        for (int k = 0; k < 90; ++k) { const int x = r.nextInt (W - 1), y = 100 + r.nextInt (25); put (x, y, rgb (0xc0702a)); put (x + 1, y, rgb (0xa85a22)); }
}

void BushScene::buildBush (int bush)
{
    leaves.clear(); blades.clear(); mass.clear();
    juce::Random r (97 * bush + 5);
    for (int i = 0; i < 4; ++i) leafCols[(size_t) i] = rgb (kLeafCols[bush][i]);
    auto leaf = [&] (float x, float y, float h, int ci)
    {
        leaves.push_back ({ x, y, juce::jlimit (0.0f, 1.0f, h), r.nextFloat() * 6.28f, leafCols[(size_t) juce::jlimit (0, 3, ci)], r.nextFloat() < 0.45f });
    };
    // the canopy's solid body, so the bush reads as a bush and not a cloud of dots
    auto inside = [bush] (int x, int y)
    {
        const float fx = (float) x, fy = (float) y;
        if (fy > 101.0f) return false;
        if (bush == 0) { const float u = (fx - 112.0f) / 50.0f, v = (fy - 71.0f) / 28.0f; return u * u + v * v < 1.0f; }
        if (bush == 1) { const float cx = juce::jmax (0.0f, juce::jmax (38.0f - fx, fx - 186.0f)), cy = juce::jmax (0.0f, 66.0f - fy); return fx > 30.0f && fx < 194.0f && fy > 58.0f && cx * cx + cy * cy < 60.0f; }
        if (bush == 4)
            for (int tier = 0; tier < 5; ++tier)
            {
                const float top = 28.0f + (float) tier * 13.0f, base = top + 22.0f;
                if (fy >= top && fy <= base && std::abs (fx - 112.0f) < (6.0f + (float) tier * 8.5f) * (fy - top) / (base - top)) return true;
            }
        return false;
    };
    if (bush == 0 || bush == 1 || bush == 4)
        for (int y = 20; y < 102; ++y)
            for (int x = 0; x < W; ++x)
                if (inside (x, y))
                {
                    const float shade = r.nextFloat();
                    const uint32_t c = juce::Colour (leafCols[(size_t) (shade < 0.55f ? 0 : 1)]).darker (shade < 0.2f ? 0.35f : 0.12f).getARGB();
                    mass.push_back ({ (float) x, (float) y, (101.0f - (float) y) / (bush == 4 ? 75.0f : 62.0f), 0.0f, c, false });
                }
    switch (bush)
    {
        case 0:   // Shrub: a round bush
            for (int k = 0; k < 900; ++k)
            {
                const float a = r.nextFloat() * 6.2832f, d = std::sqrt (r.nextFloat());
                const float x = 112.0f + std::cos (a) * 54.0f * d, y = 70.0f + std::sin (a) * 31.0f * d;
                if (y > 101.0f) continue;
                const int ci = y > 86.0f ? 0 : (y < 54.0f ? 3 : 1 + r.nextInt (2));
                leaf (x, y, (101.0f - y) / 62.0f, ci);
            }
            break;
        case 1:   // Hedge: a long trimmed block
            for (int k = 0; k < 900; ++k)
            {
                const float x = 28.0f + r.nextFloat() * 168.0f, y = 56.0f + r.nextFloat() * 45.0f;
                const float cx = juce::jmax (0.0f, juce::jmax (36.0f - x, x - 188.0f)), cy = juce::jmax (0.0f, 64.0f - y);
                if (cx * cx + cy * cy > 70.0f) continue;
                leaf (x, y, (101.0f - y) / 45.0f * 0.6f, y < 62.0f ? 3 : (y > 92.0f ? 0 : 1 + r.nextInt (2)));
            }
            break;
        case 2:   // Tall Grass
            for (int k = 0; k < 170; ++k)
                blades.push_back ({ 8.0f + r.nextFloat() * 208.0f, 102.0f + r.nextFloat() * 4.0f, 26.0f + r.nextFloat() * 36.0f,
                                    (r.nextFloat() - 0.5f) * 0.35f, r.nextFloat() * 6.28f, leafCols[(size_t) r.nextInt (4)], r.nextFloat() < 0.5f, r.nextFloat() < 0.3f });
            break;
        case 3:   // Dry Bramble: arching canes, thorns, a few late berries
        {
            for (int k = 0; k < 34; ++k)
            {
                const float x0 = 50.0f + r.nextFloat() * 124.0f, dir = r.nextBool() ? 1.0f : -1.0f;
                const float reach = 20.0f + r.nextFloat() * 36.0f, height = 18.0f + r.nextFloat() * 34.0f;
                for (float u = 0.0f; u < 1.0f; u += 0.02f)
                {
                    const float x = x0 + dir * reach * u, y = 101.0f - height * std::sin (u * 3.1416f * 0.9f);
                    const bool fr = r.nextFloat() < 0.5f;
                    leaves.push_back ({ x, y, (101.0f - y) / 56.0f, 0.0f, rgb (0x4a2a1a), fr });
                    leaves.push_back ({ x, y + 1.0f, (101.0f - y) / 56.0f, 0.0f, rgb (0x2e1a10), fr });
                    if (r.nextFloat() < 0.15f) leaves.push_back ({ x + 1.0f, y - 1.0f, (101.0f - y) / 56.0f, 0.0f, rgb (0x8a6a4a), fr });   // a thorn
                    for (int q = 0; q < 2; ++q)
                        if (r.nextFloat() < 0.45f) leaf (x + (r.nextFloat() - 0.5f) * 7.0f, y - 1.0f + (r.nextFloat() - 0.6f) * 6.0f, (101.0f - y) / 56.0f, r.nextInt (4));
                    if (r.nextFloat() < 0.04f) leaves.push_back ({ x, y + 1.0f, (101.0f - y) / 56.0f, 0.0f, rgb (0x7a1a3a), true });
                }
            }
            break;
        }
        case 4:   // Pine Bush: stacked tiers of needles
            for (int k = 0; k < 1100; ++k)
            {
                const int tier = r.nextInt (5);
                const float top = 26.0f + (float) tier * 13.0f, base = top + 24.0f;
                const float y = top + r.nextFloat() * (base - top);
                const float half = 8.0f + (float) tier * 9.0f, w = half * (y - top) / (base - top);
                const float x = 112.0f + (r.nextFloat() * 2.0f - 1.0f) * w;
                if (y > 98.0f) continue;
                leaf (x, y, (101.0f - y) / 75.0f, y - top < 4.0f ? 3 : r.nextInt (3));
            }
            break;
        default:  // Reeds
            for (int k = 0; k < 120; ++k)
            {
                const bool stalk = k < 60;
                blades.push_back ({ 6.0f + r.nextFloat() * 212.0f, 104.0f + r.nextFloat() * 2.0f, stalk ? 52.0f + r.nextFloat() * 40.0f : 26.0f + r.nextFloat() * 30.0f,
                                    (r.nextFloat() - 0.5f) * (stalk ? 0.1f : 0.5f), r.nextFloat() * 6.28f, leafCols[(size_t) r.nextInt (3)], r.nextFloat() < 0.5f,
                                    stalk && r.nextFloat() < 0.6f });
            }
            break;
    }
}

bool BushScene::overBush (juce::Point<float> p) const
{
    return p.y > 20.0f && p.y < 108.0f && p.x > 8.0f && p.x < 216.0f;
}

void BushScene::puff (float x, float y, int n, float spread)
{
    for (int k = 0; k < n && bits.size() < 160; ++k)
        bits.push_back ({ x + (rnd.nextFloat() - 0.5f) * spread, y + (rnd.nextFloat() - 0.5f) * 10.0f,
                          (rnd.nextFloat() - 0.5f) * 30.0f, -10.0f - rnd.nextFloat() * 25.0f, 2.0f + rnd.nextFloat() * 2.5f,
                          rnd.nextFloat() * 6.28f, leafCols[(size_t) (1 + rnd.nextInt (3))] });
}

void BushScene::update (float dt)
{
    typed.copyView (view);
    const int bush = juce::jlimit (0, 5, (int) std::lround (param (pBush)));
    if (bush != shownBush) { shownBush = bush; buildBackdrop (bush); buildBush (bush); bits.clear(); }
    if (lastPuffs < 0) { lastPuffs = view.puffs; lastSnaps = view.snaps; lastBig = view.bigSnaps; lastSteps = view.steps; lastTriggers = view.triggers; }

    const float top = bush == 1 ? 58.0f : (bush == 4 ? 30.0f : 46.0f);
    if (view.puffs != lastPuffs)
    {
        lastPuffs = view.puffs;
        float x = 112.0f;
        if (view.passU >= 0.0f) x = 112.0f + view.passPan * 80.0f;
        else if (view.impactAge < 1.0f) x = 112.0f + view.impactPan * 80.0f;
        puff (x, top + 8.0f, view.mode == modeImpact && view.impact == impBody ? 22 : 10, view.mode == modeSway ? 120.0f : 40.0f);
    }
    if (view.snaps != lastSnaps)
    {
        lastSnaps = view.snaps;
        snapAge = 0.0f; snapX = 112.0f + view.lastSnapPan * 80.0f;
        for (int k = 0; k < 4; ++k)
            bits.push_back ({ snapX, 80.0f, (rnd.nextFloat() - 0.5f) * 60.0f, -40.0f - rnd.nextFloat() * 40.0f, 1.2f, 0.0f, rgb (0x6a4424), true });
    }
    if (view.bigSnaps != lastBig) { lastBig = view.bigSnaps; flash = 1.0f; puff (snapX, top + 10.0f, 14, 50.0f); }
    if (view.steps != lastSteps) { lastSteps = view.steps; stepAge = 0.0f; stepX = 50.0f + rnd.nextFloat() * 124.0f; puff (stepX, 88.0f, 3, 16.0f); }
    snapAge += dt; stepAge += dt;
    flash = juce::jmax (0.0f, flash - dt * 3.0f);

    // the wind sheds a leaf now and then
    if (rnd.nextFloat() < view.agitation * 0.12f * (view.mode == modeSway ? 1.0f : 0.5f))
        puff (60.0f + rnd.nextFloat() * 104.0f, top + 10.0f, 1, 10.0f);
    const float windPush = view.mode == modeSway ? 18.0f + 60.0f * view.gust : 0.0f;
    for (auto& b : bits)
    {
        if (b.twig) { b.vy += 160.0f * dt; b.vx *= 0.99f; }
        else
        {
            b.vy = juce::jmin (b.vy + 40.0f * dt, 16.0f);
            b.vx += (windPush - b.vx) * 0.6f * dt;
            b.x += std::sin (b.ph + (float) time * 5.0f) * 0.35f;
        }
        b.x += b.vx * dt; b.y += b.vy * dt;
        if (b.y > 118.0f) { b.y = 118.0f; b.vy = 0.0f; b.vx = 0.0f; }
        b.life -= dt * 0.5f;
    }
    bits.erase (std::remove_if (bits.begin(), bits.end(), [] (const Bit& b) { return b.life <= 0.0f || b.x < -8.0f || b.x > 232.0f; }), bits.end());
    windLine += dt * (20.0f + 140.0f * view.gust);
}

void BushScene::render (sk::cantrip::Pix& px)
{
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) px.set (x, y, backdrop[(size_t) (y * W + x)]);
    const int bush = shownBush;
    const float t = (float) time;

    // wind streaks in the sky (Sway)
    if (view.mode == modeSway && view.gust > 0.12f)
    {
        const int n = juce::jlimit (1, 6, (int) (view.gust * 7.0f));
        for (int k = 0; k < n; ++k)
        {
            const int y = 10 + (k * 13) % 44;
            const int x = (int) std::fmod (windLine + (float) k * 61.0f, (float) W + 40.0f) - 20;
            px.blendRect (x, y, 10 + k % 3 * 4, 1, juce::Colours::white, 0.25f + 0.25f * view.gust);
        }
    }

    // where the bush is being pushed: the character, the impact
    float pushX = -999.0f, pushAmt = 0.0f;
    float charX = -999.0f;
    if (view.passU >= 0.0f)
    {
        const float dir = view.passDir;
        const float u = view.passU;
        charX = (dir > 0.0f ? -6.0f : 222.0f) + dir * 228.0f * juce::jlimit (0.0f, 1.3f, u * 0.92f);
        pushX = charX + 4.0f; pushAmt = juce::jmin (1.0f, view.agitation);
    }
    else if (view.impactAge < 3.0f)
    {
        pushX = 112.0f + view.impactPan * 80.0f;
        pushAmt = juce::jmax (0.0f, 1.0f - view.impactAge * 0.8f) * (view.impact == impBody ? 1.6f : 1.0f);
    }
    const float swayAmp = bush == 2 || bush == 5 ? 14.0f : (bush == 1 ? 5.0f : 9.0f);
    auto offset = [&] (float x, float h, float ph)
    {
        float dx = view.sway * swayAmp * std::pow (h, 1.6f) + view.agitation * 1.3f * std::sin (t * 9.0f + ph) * (0.3f + h);
        if (pushAmt > 0.0f)
        {
            const float d = x - pushX;
            if (std::abs (d) < 24.0f) dx += (d < 0.0f ? -1.0f : 1.0f) * (1.0f - std::abs (d) / 24.0f) * 6.0f * pushAmt;
        }
        return dx;
    };

    // trunks
    if (bush == 0 || bush == 4)
        for (int y = bush == 4 ? 86 : 88; y < 102; ++y)
        {
            const int dx = (int) std::lround (view.sway * 1.5f * (102 - y) / 14.0f);
            px.rect (110 + dx, y, 4, 1, rgb (0x5a3a22));
            px.set (110 + dx, y, rgb (0x3a2414));
        }

    auto drawLeaves = [&] (bool front)
    {
        for (const auto& l : leaves)
        {
            if (l.front != front) continue;
            const int x = (int) std::lround (l.x + offset (l.x, l.h, l.ph)), y = (int) l.y;
            px.set (x, y, l.c);
            if (bush != 3 && bush != 4) px.set (x + 1, y, l.c);
            if (bush == 0 || bush == 1) px.set (x, y + 1, juce::Colour (l.c).darker (0.25f).getARGB());
        }
    };
    auto drawBlades = [&] (bool front)
    {
        for (const auto& b : blades)
        {
            if (b.front != front) continue;
            const int n = (int) b.len;
            int tipX = 0, tipY = 0;
            for (int i = 0; i < n; ++i)
            {
                const float u = (float) i / b.len;
                const float x = b.x + b.lean * (float) i + offset (b.x, u * b.len / 60.0f, b.ph) * u;
                tipX = (int) std::lround (x); tipY = (int) (b.base - (float) i);
                px.set (tipX, tipY, i < 3 ? juce::Colour (b.c).darker (0.4f).getARGB() : b.c);
            }
            if (b.head)
            {
                if (bush == 5) px.rect (tipX - 1, tipY, 2, 5, leafCols[3]);                   // a cattail
                else { px.set (tipX, tipY - 1, rgb (0xe8dca0)); px.set (tipX + 1, tipY, rgb (0xd8c890)); }   // a seed head
            }
        }
    };

    // the canopy body moves with the sway too (whole rows, so it stays solid)
    for (const auto& m : mass)
        px.set ((int) std::lround (m.x + view.sway * swayAmp * std::pow (m.h, 1.6f)), (int) m.y, m.c);
    drawLeaves (false);
    drawBlades (false);

    // the character pushing through
    if (charX > -20.0f && charX < W + 10.0f)
    {
        const int frame = ((int) (t * 7.0f)) & 1;
        px.spriteScaled (walk[frame], (int) charX - 9, 104 - walk[0].h * 2, 2, view.passDir < 0.0f);
    }
    // what lands in the bush
    if (view.impactAge < 4.0f)
    {
        const float a = view.impactAge, ix = 112.0f + view.impactPan * 80.0f;
        const float topY = bush == 1 ? 58.0f : (bush == 4 ? 34.0f : (bush == 2 ? 66.0f : 48.0f));
        const float groundAt = juce::jmax (0.3f, view.impactLen * 0.85f);
        switch (view.impact)
        {
            case impSmall:
            {
                const float k = juce::jlimit (0.0f, 1.0f, a / 0.6f);
                if (a < 0.08f) for (int s = 1; s < 5; ++s) px.blend ((int) ix, (int) topY - s * 6, juce::Colours::white, 0.4f);
                px.sprite (cone, (int) ix - 2, (int) (topY + 4.0f + (96.0f - topY) * k * k));
                break;
            }
            case impThrown:
            {
                if (a < 0.12f)   // its arc in
                    for (int s = 1; s < 8; ++s) px.blend ((int) ix - s * 8, (int) topY - (int) (std::sin ((float) s * 0.35f) * 14.0f), juce::Colours::white, 0.35f);
                const float k = juce::jlimit (0.0f, 1.0f, a / groundAt);
                px.sprite (rock, (int) ix - 3, (int) (topY + 4.0f + (96.0f - topY) * k * k));
                break;
            }
            default:
            {
                if (a < 0.25f) px.spriteScaled (walk[0], (int) ix - 9, (int) (topY - 30.0f + a * 120.0f), 2, true);
                else if (a < 3.6f)   // legs up out of the bush, kicking at first
                    px.spriteScaled (legs, (int) ix - 7, (int) topY - 16 + (int) std::abs (std::sin (a * 9.0f) * (a < 1.2f ? 2.0f : 0.0f)), 2);
                break;
            }
        }
    }

    drawLeaves (true);
    drawBlades (true);

    // snaps: a white crack
    if (snapAge < 0.18f)
        for (int k = 0; k < 6; ++k)
        {
            const float ang = (float) k * 1.047f + 0.3f, rad = 3.0f + snapAge * 50.0f;
            px.set ((int) (snapX + std::cos (ang) * rad), (int) (80.0f + std::sin (ang) * rad * 0.7f), rgb (0xfff8d8));
        }
    if (stepAge < 0.3f)
        for (int k = 0; k < 4; ++k) px.set ((int) stepX - 3 + k * 2, 100 - (int) (stepAge * 20.0f), rgb (0xe8e0c0));

    for (const auto& b : bits)
    {
        if (b.twig) { px.set ((int) b.x, (int) b.y, b.c); px.set ((int) b.x + 1, (int) b.y + 1, b.c); continue; }
        const bool flip = std::sin (b.ph + t * 6.0f) > 0.0f;
        px.set ((int) b.x, (int) b.y, b.c);
        px.set ((int) b.x + (flip ? 1 : -1), (int) b.y, juce::Colour (b.c).darker (0.3f).getARGB());
    }
    if (flash > 0.0f) px.blendRect (0, 0, W, H, juce::Colours::white, flash * 0.25f);

    if (dropping)
    {
        px.blendRect (0, 0, W, H, juce::Colours::black, 0.6f);
        px.text ("DROP TO LOAD", 76, 50, rgb (0xf1ead0));
        px.text ("YOUR LEAVES", 79, 62, rgb (0xd9a441));
    }
}

void BushScene::sceneDown (juce::Point<float> p, const juce::MouseEvent&)
{
    if (overBush (p)) typed.sendCommand (cmdGo);
}

void BushScene::sceneMove (juce::Point<float> p)
{
    setMouseCursor (overBush (p) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

//==============================================================================
Exporter::Exporter (BrambleProcessor& p) : proc (p) {}

Exporter::~Exporter()
{
    renderer.stop();
    // every render that never went to the DAW (or into a saved copy) goes
    const juce::ScopedLock sl (session->lock);
    for (auto& path : session->all)
        if (! session->kept.contains (path)) juce::File (path).deleteFile();
}

juce::uint64 Exporter::hash() const
{
    juce::uint64 h = 1469598103934665603ull;
    auto mixIn = [&h] (const void* data, size_t n)
    {
        auto* b = static_cast<const unsigned char*> (data);
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
    };
    for (int i = 0; i < kNumParams; ++i)
    {
        if (i == pGo || i == pDry || i == pTrigger || i == pSensitivity) continue;   // they don't change a render
        const float v = proc.getParam (i);
        mixIn (&v, sizeof v);
    }
    mixIn (&memVersion, sizeof memVersion);
    const double r = proc.engineSampleRate();
    mixIn (&r, sizeof r);
    return h;
}

void Exporter::poll()
{
    const auto h = hash();
    if (h != lastHash) { lastHash = h; quiet = 0; pending = true; }
    else ++quiet;
    if (pending && quiet >= 4)   // 0.4 s after the last change
    {
        pending = false;
        request();
    }
}

std::vector<juce::File> Exporter::files() const
{
    const juce::ScopedLock sl (session->lock);
    if (session->batchHash != lastHash || pending) return {};
    std::vector<juce::File> list;
    for (auto& f : session->batch) { list.emplace_back (f); if (! list.back().existsAsFile()) return {}; }
    return list;
}

void Exporter::kept (const std::vector<juce::File>& f)
{
    const juce::ScopedLock sl (session->lock);
    for (auto& file : f) session->kept.addIfNotAlreadyThere (file.getFullPathName());
}

void Exporter::request()
{
    std::vector<float> params ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) params[(size_t) i] = proc.getParam (i);
    std::vector<float> a, m;
    proc.readMemory (a, m);
    const double rate = proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0;
    const int n = juce::jlimit (1, 10, (int) std::lround (params[(size_t) pVariations]));
    const int seed = juce::jlimit (1, 9999, (int) std::lround (params[(size_t) pSeed]));
    const int bush = juce::jlimit (0, 5, (int) std::lround (params[(size_t) pBush]));
    const juce::String what = juce::String (kBushes[bush]) + " " + modeWord ((int) std::lround (params[(size_t) pMode]), (int) std::lround (params[(size_t) pImpact]));
    const auto folder = sk::render::renderFolder ("Bramble");
    const auto stamp = juce::Time::getCurrentTime().formatted ("%H%M%S");
    const auto h = lastHash;
    auto sess = session;
    sess->done.store (0);
    sess->total.store (n);

    renderer.request ([params, a, m, rate, n, seed, what, folder, stamp, h, sess] (juce::File& out, const std::atomic<bool>& cancel)
    {
        juce::StringArray made;
        auto fail = [&made] { for (auto& f : made) juce::File (f).deleteFile(); return false; };
        sess->done.store (0);
        for (int k = 0; k < n; ++k)
        {
            std::vector<float> L, R;
            if (! renderVariation (params, rate, a, m, k, cancel, L, R)) return fail();
            const auto base = juce::File::createLegalFileName ("Bramble - " + what + " - seed " + juce::String (variationSeed (seed, k)) + " - " + stamp);
            auto f = folder.getChildFile (base + ".wav");
            for (int d = 2; f.exists(); ++d) f = folder.getChildFile (base + " (" + juce::String (d) + ").wav");   // never overwrite one a DAW plays
            if (! sk::render::writeWav (f, L, R, rate)) return fail();
            made.add (f.getFullPathName());
            sess->done.store (k + 1);
        }
        if (cancel.load()) return fail();
        const juce::ScopedLock sl (sess->lock);
        for (auto& old : sess->batch)   // the set this one replaces
            if (! sess->kept.contains (old)) { juce::File (old).deleteFile(); sess->all.removeString (old); }
        sess->batch = made;
        sess->batchHash = h;
        sess->all.addArray (made);
        out = juce::File (made[0]);
        return true;
    });
}

void Exporter::saveAll()
{
    const auto f = files();
    if (f.empty()) return;
    chooser = std::make_unique<juce::FileChooser> ("Save all variations into a folder", juce::File::getSpecialLocation (juce::File::userDesktopDirectory));
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
        [f] (const juce::FileChooser& fc)
        {
            const auto dir = fc.getResult();
            if (dir == juce::File() || ! dir.isDirectory()) return;
            for (auto& src : f) src.copyFileTo (dir.getChildFile (src.getFileName()));
        });
}

//==============================================================================
BrambleEditor::BrambleEditor (BrambleProcessor& p) : Window (p, sk::rite::wide::spec ("Bramble", kAbout, drawMark)), typed (p), scene (p), exporter (p)
{
    enableLightMode (bramblePalette);
    at (bushName, { 24, 72, 56, 24 });
    choice (pBush, { 80, 72, 780, 24 }, false);
    at (modeName, { 24, 98, 56, 24 });
    choice (pMode, { 80, 98, 780, 24 }, false);
    at (scene, { 20, 128, 448, 252 });   // the 224 x 126 clearing at twice its size

    plateAt ({ 20, 388, 220, 132 }, "YOUR LEAVES");
    at (soundName, { 28, 416, 204, 20 });
    key ("LOAD", { 30, 442, 96, 26 }, [this] { browseLeaves(); }, "Load a short leaf recording (or drop it on the window).");
    resetButton = key ("RESET", { 134, 442, 96, 26 }, [this] { forgetLeaves(); }, "Forget your recording and go back to the built-in leaves.");
    recording = level (pRecording, "Recording", { 30, 480, 200, 26 }, 74);

    plateAt ({ 248, 388, 220, 132 }, "EXPORT");
    number (pSeed, "Seed", { 258, 414, 200, 22 });
    level (pVariations, "Variations", { 258, 437, 200, 22 });
    loopLength = level (pLoopLength, "Loop length", { 258, 460, 200, 22 });
    key ("NEW SEED", { 258, 486, 96, 26 }, [this] { typed.setParamFromUi (pSeed, (float) (1 + juce::Random::getSystemRandom().nextInt (9999))); }, "Another take: a new random seed.");
    saveButton = key ("SAVE ALL", { 362, 486, 96, 26 }, [this] { exporter.saveAll(); }, "Save every variation into a folder.");

    plateAt ({ 480, 128, 380, 122 }, "THE BUSH");
    static const struct { int param; const char* label; } d[5] = { { pAmount, "Amount" }, { pLeafSize, "Leaf Size" }, { pDryness, "Dryness" }, { pCreak, "Creak" }, { pSnap, "Snap" } };
    for (int i = 0; i < 5; ++i) dial (d[i].param, d[i].label, 480 + 380 * (2 * i + 1) / 10, 158, 74);

    plateAt ({ 480, 258, 380, 154 }, "THE MOTION");
    wind  = dial (pWind,  "Wind",  527, 288);
    air   = dial (pAir,   "Air",   622, 288);
    speed = dial (pSpeed, "Speed", 717, 288);
    force = dial (pForce, "Force", 812, 288);
    at (impactName, { 490, 380, 60, 24 });
    impact = choice (pImpact, { 550, 380, 302, 24 });

    plateAt ({ 480, 420, 380, 100 }, {});
    at (triggerName, { 490, 427, 60, 24 });
    trigger = choice (pTrigger, { 550, 427, 142, 24 });
    sensitivity = level (pSensitivity, "Sensitivity", { 698, 427, 154, 24 }, 70);
    level (pDistance, "Distance", { 490, 458, 180, 24 }, 66);
    level (pWidth, "Width", { 682, 458, 170, 24 }, 72);
    level (pDry, "Dry", { 490, 488, 180, 24 }, 66);
    level (pOutput, "Output", { 682, 488, 170, 24 }, 72);

    goButton = key ("GUST", { 20, 528, 448, 36 }, [this] { typed.sendCommand (cmdGo); }, "Set it off once (or click the bush). To do it at set points in your song, automate Rustle.");
    chip.busyText = "RUSTLING...";
    chip.files = [this] { return exporter.files(); };
    chip.busy = [this] { return exporter.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { exporter.kept (f); };   // many DAWs play the file from where it is: keep it
    chip.setTooltip ("Drag every variation onto your DAW at once (Sway: seamless loops; Brush Through and Impact: one-shots). Right-click to save them into a folder.");
    setDragSet (chip);
    at (chip, { 480, 528, 380, 36 });

    setting (pCeiling, "Ceiling");
    settingButton ("RENDER AGAIN", [this] { exporter.renderNow(); });
    outputSettings();
    finish();
}

bool BrambleEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void BrambleEditor::filesDropped (const juce::StringArray& files, int, int)
{
    scene.dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { loadLeaves (juce::File (f)); return; }
}

void BrambleEditor::loadLeaves (const juce::File& f)
{
    juce::String err;
    if (sk::render::loadFileToSlot (typed, f, 0, 12.0, err))
    {
        typed.state->state.setProperty ("leafSound", f.getFileNameWithoutExtension(), nullptr);
        exporter.bumpMemory();
    }
    else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Bramble", err);
}

void BrambleEditor::browseLeaves()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a leaf recording", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<BrambleEditor> (this)] (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            const auto f = fc.getResult();
            if (f != juce::File()) safe->loadLeaves (f);
        });
}

void BrambleEditor::forgetLeaves()
{
    sk::render::setMemorySlot (typed, 0, {}, 48000.0, 0.0f);
    typed.state->state.setProperty ("leafSound", "", nullptr);
    exporter.bumpMemory();
}

void BrambleEditor::follow()
{
    using sk::rite::wide::setEnabledLook;
    exporter.poll();
    const int m = juce::jlimit (0, 2, pick (pMode));
    words (goButton, m == modeSway ? "GUST" : (m == modeBrush ? "PUSH THROUGH" : "DROP IT"));
    setEnabledLook (*wind, m == modeSway);
    setEnabledLook (*air, m == modeSway);
    setEnabledLook (*speed, m == modeBrush);
    setEnabledLook (*force, m != modeSway);
    setEnabledLook (*impact, m == modeImpact);
    setEnabledLook (impactName, m == modeImpact);
    setEnabledLook (*trigger, m != modeSway);       // (Sway does not listen to the track)
    setEnabledLook (triggerName, m != modeSway);
    setEnabledLook (*sensitivity, m != modeSway && on (pTrigger));
    setEnabledLook (*loopLength, m == modeSway);
    Dsp::View v;
    const bool rec = typed.copyView (v) && v.recording;
    const auto name = typed.state->state.getProperty ("leafSound", "").toString();
    soundName.show (rec ? (name.isNotEmpty() ? name : juce::String ("Your recording")) : juce::String ("Built-in leaves"), rec);
    setEnabledLook (*recording, rec);
    setEnabledLook (*resetButton, rec);
    setEnabledLook (*saveButton, ! exporter.files().empty());
    const int n = juce::jmax (1, pick (pVariations));
    chip.readyText = "DRAG " + juce::String (n) + (m == modeSway ? (n == 1 ? " LOOP OF " : " LOOPS OF ") + juce::String (pick (pLoopLength)) + " S" : juce::String (n == 1 ? " SHOT" : " SHOTS"));
    chip.repaint();
}

void BrambleEditor::status (juce::String& s)
{
    const int m = juce::jlimit (0, 2, pick (pMode));
    s = juce::String (kBushes[juce::jlimit (0, 5, pick (pBush))]) + "   .   "
      + (m == modeSway ? "it sways in the wind" : (on (pTrigger) ? "every hit on the track sets it off" : (m == modeBrush ? "press PUSH THROUGH, or click the bush" : "press DROP IT, or click the bush")));
}
