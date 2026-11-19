#include "GnomicideEditor.h"

using namespace gnm;
using sk::cantrip::rgb;

namespace
{
    void gnomePalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff1b140d); P.edge = juce::Colour (0xff5a4527); P.gold = juce::Colour (0xffd9a441);
        P.ink = juce::Colour (0xfff3e7cc); P.dim = juce::Colour (0xffa8977a); P.well = juce::Colour (0xff0f0b07);
        P.btn = juce::Colour (0xffb8402c); P.btnInk = juce::Colour (0xfffff3dc);
    }

    const uint32_t kBodies[5][2] = { { 0x3c64c8, 0x2a448e }, { 0x3f9a48, 0x2a6a32 }, { 0x8a48c8, 0x5e2e90 }, { 0xc88a2a, 0x8e5e1a }, { 0x2a9aa8, 0x1a6a76 } };

    std::map<char, uint32_t> gnomeColours (int body)
    {
        return { { 'R', rgb (0xef7556) }, { 'r', rgb (0xcc402c) }, { 'd', rgb (0x8a2a1e) }, { 's', rgb (0xf3c597) }, { 'S', rgb (0xc98a62) },
                 { 'e', rgb (0x1a0e0a) }, { 'm', rgb (0x7a1a1a) }, { 'w', rgb (0xf6f1e6) }, { 'W', rgb (0xc7beb0) },
                 { 'b', rgb (kBodies[body][0]) }, { 'B', rgb (kBodies[body][1]) }, { 'k', rgb (0x5a3a22) } };
    }
}

juce::AudioProcessorEditor* GnomicideTraits::createEditor (sk::SkProcessorBase& p)
{
    gnomePalette();
    return sk::cantrip::makeEditor<GnomicideEditor> (static_cast<GnomicideProcessor&> (p));
}

//==============================================================================
GnomeGarden::GnomeGarden (GnomicideProcessor& p) : Scene (p), typed (p)
{
    for (int b = 0; b < 5; ++b)
    {
        const auto c = gnomeColours (b);
        gnomeSpr[(size_t) b][0] = sk::cantrip::makeSprite ({
            "....R.....", "...RR.....", "...Rrd....", "..Rrrd....", "..Rrrrd...", ".Rrrrrrd..", "rrrrrrrrdd",
            ".sesseSs..", ".sssssSs..", "wwwwwwwWW.", "bwwwwwWWB.", "bbwwwWWBB.", "bbbbbbBBB.", ".bbbbBBB..", ".kk..kk..." }, c);
        gnomeSpr[(size_t) b][1] = sk::cantrip::makeSprite ({   // panic: arms up, mouth open
            "s...R....s", "b..RR....b", "b..Rrd...b", "b.Rrrd...b", "b.Rrrrd..b", ".Rrrrrrd..", "rrrrrrrrdd",
            ".sesseSs..", ".ssmmsSs..", "wwwmmwwWW.", ".wwwwwWW..", ".bwwwWWB..", ".bbbbbBB..", ".bbbbBBB..", "kk....kk.." }, c);
        gnomeSpr[(size_t) b][2] = sk::cantrip::makeSprite ({   // gasp
            "....R.....", "...RR.....", "...Rrd....", "..Rrrd....", "..Rrrrd...", ".Rrrrrrd..", "rrrrrrrrdd",
            ".sesseSs..", ".sssmsSs..", "wwwmmwwWW.", "bwwwwwWWB.", "bbwwwWWBB.", "bbbbbbBBB.", ".bbbbBBB..", ".kk..kk..." }, c);
    }
    bootSpr = sk::cantrip::makeSprite ({ ".....LLLLLL.....", ".....LlllLL.....", ".....LlllLL.....", ".....LlllLL.....", ".....LlllLL.....",
                                         "....LLlllLLL....", "...LLLllllLLL...", "..LLLLLlllLLLLL.", ".LLLLLLLLLLLLLLL", "DDDDDDDDDDDDDDDD" },
                                       { { 'L', rgb (0x7a5232) }, { 'l', rgb (0x9a6e44) }, { 'D', rgb (0x3e2614) } });
    hammerSpr = sk::cantrip::makeSprite ({ "MMwwwwwwMM", "MMwWWWWwMM", "MMwWWWWwMM", "MMwwwwwwMM", "....hh....", "....hh....", "....hh....",
                                           "....hH....", "....hH....", "....hH....", "....hH...." },
                                         { { 'M', rgb (0x9aa4ae) }, { 'w', rgb (0x8a5a32) }, { 'W', rgb (0xb07a46) }, { 'h', rgb (0xc89464) }, { 'H', rgb (0x8a5a32) } });
    anvilSpr = sk::cantrip::makeSprite ({ "GGGGGGGGGGGGGGGG", "gGGGGGGGGGGGGGgg", ".ggggggggggggg..", "....gggggggg....", ".....gggggg.....", "....ggggggggg...", "...dddddddddddd.." },
                                        { { 'G', rgb (0x8a929c) }, { 'g', rgb (0x5a626c) }, { 'd', rgb (0x3a4048) } });
    cartSpr = sk::cantrip::makeSprite ({ "wwwwwwwwwwwwwwwwww", "wWWWWWWWWWWWWWWWWw", "wWwwwwwwwwwwwwwwWw", "wWWWWWWWWWWWWWWWWw", "wwwwwwwwwwwwwwwwww",
                                         "..oooo......oooo..", ".oOOOOo....oOOOOo.", ".oOooOo....oOooOo.", ".oOOOOo....oOOOOo.", "..oooo......oooo.." },
                                       { { 'w', rgb (0x7a5232) }, { 'W', rgb (0xa8743e) }, { 'o', rgb (0x4a3020) }, { 'O', rgb (0x8a6a4a) } });
    hatSpr = sk::cantrip::makeSprite ({ "..R..", ".RR..", ".Rrd.", "Rrrrd", "rrrrr", "..y.." }, { { 'R', rgb (0xef7556) }, { 'r', rgb (0xcc402c) }, { 'd', rgb (0x8a2a1e) }, { 'y', rgb (0xffd23a) } });
    flatSpr = gnomeSpr[0][0];
    buildGarden();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void GnomeGarden::buildGarden()
{
    garden.assign ((size_t) (W * H), 0u);
    juce::Random r (7);
    auto put = [this] (int x, int y, uint32_t c) { if (x >= 0 && y >= 0 && x < W && y < H) garden[(size_t) (y * W + x)] = c; };
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const float v = r.nextFloat();
            put (x, y, rgb (v < 0.12f ? 0x4b7a2a : v < 0.82f ? 0x5b8f34 : v < 0.95f ? 0x68a03c : 0x79b448));
        }
    for (int k = 0; k < 90; ++k)   // tufts
    {
        const int x = r.nextInt (W - 2), y = 16 + r.nextInt (H - 18);
        put (x, y, rgb (0x84c050)); put (x + 1, y - 1, rgb (0x84c050)); put (x, y + 1, rgb (0x3f6a22)); put (x + 1, y + 1, rgb (0x3f6a22));
    }
    for (int x = 0; x < W; ++x)    // the path
        for (int y = 82; y < 100; ++y)
        {
            const float e = std::abs ((float) y - 91.0f + std::sin ((float) x / 18.0f) * 3.0f);
            if (e < 6.5f)
            {
                const float v = r.nextFloat();
                put (x, y, rgb (e > 5.5f ? 0x7a5a34 : v < 0.2f ? 0xa07a4c : v < 0.9f ? 0xb58c5a : 0xc9a06a));
            }
        }
    for (int k = 0; k < 18; ++k)   // pebbles on the path
    {
        const int x = r.nextInt (W - 3);
        const int y = 88 + r.nextInt (6) + (int) (std::sin ((float) x / 18.0f) * -3.0f);
        put (x, y, rgb (0xd8c8a8)); put (x + 1, y, rgb (0xbca888)); put (x, y + 1, rgb (0x8a7458));
    }
    for (int x = 0; x < W; x += 9)  // the fence
    {
        for (int y = 1; y < 15; ++y) { put (x + 1, y, rgb (0x3b2414)); put (x + 2, y, rgb (0xc89464)); put (x + 3, y, rgb (0xa8784a)); put (x + 4, y, rgb (0xa8784a)); put (x + 5, y, rgb (0x3b2414)); }
        put (x + 2, 0, rgb (0x3b2414)); put (x + 3, 0, rgb (0x3b2414)); put (x + 4, 0, rgb (0x3b2414));
    }
    for (int x = 0; x < W; ++x) { put (x, 5, rgb (0x3b2414)); put (x, 6, rgb (0x9a6a3e)); put (x, 7, rgb (0x3b2414)); put (x, 11, rgb (0x3b2414)); put (x, 12, rgb (0x9a6a3e)); }
    for (int x = 0; x < W; ++x) { put (x, 15, rgb (0x3f6a22)); put (x, 16, rgb (0x46742a)); }
    const uint32_t fl[3][2] = { { 0xe8586a, 0xffd0d4 }, { 0xf0d040, 0xfff4a0 }, { 0x8ab0ff, 0xe0ecff } };
    for (int k = 0; k < 26; ++k)   // flowers
    {
        const int x = 3 + r.nextInt (W - 8), y = 20 + r.nextInt (H - 26);
        if (y > 78 && y < 102) continue;
        const auto* c = fl[k % 3];
        put (x + 1, y + 2, rgb (0x2f5a1c)); put (x + 1, y + 3, rgb (0x2f5a1c));
        put (x, y, rgb (c[0])); put (x + 2, y, rgb (c[0])); put (x + 1, y - 1, rgb (c[0])); put (x + 1, y + 1, rgb (c[0])); put (x + 1, y, rgb (c[1]));
    }
    // mushrooms
    for (auto pt : { juce::Point<int> (14, 104), juce::Point<int> (206, 60), juce::Point<int> (120, 112) })
    {
        const char* rows[6] = { ".RRRR.", "RwRRwR", "RRRRRR", "..WW..", "..WW..", ".WWWW." };
        for (int j = 0; j < 6; ++j)
            for (int i = 0; i < 6; ++i)
            {
                const char ch = rows[j][i];
                if (ch == 'R') put (pt.x + i, pt.y + j, rgb (0xc8302a));
                else if (ch == 'w') put (pt.x + i, pt.y + j, rgb (0xffffff));
                else if (ch == 'W') put (pt.x + i, pt.y + j, rgb (0xefe4d0));
            }
    }
}

void GnomeGarden::resetGnomes (int n)
{
    const size_t oldSize = gnomes.size();
    gnomes.resize ((size_t) n);
    juce::Random r ((int) (42 + oldSize));
    for (size_t i = oldSize; i < (size_t) n; ++i)
    {
        auto& g = gnomes[i];
        g.x = 10.0f + r.nextFloat() * 190.0f; g.y = 24.0f + r.nextFloat() * 88.0f;
        g.tx = g.x; g.ty = g.y; g.body = (int) (i % 5); g.bob = r.nextFloat() * 6.0f; g.wait = r.nextFloat() * 2.0f;
        g.alive = true; g.flat = false;
    }
}

int GnomeGarden::gnomeAt (juce::Point<float> p) const
{
    int best = -1;
    float bd = 12.0f;
    for (int i = 0; i < (int) gnomes.size(); ++i)
    {
        const auto& g = gnomes[(size_t) i];
        if (! g.alive) continue;
        const float d = std::hypot (p.x - (g.x + 5.0f), p.y - (g.y + 8.0f));
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

void GnomeGarden::beginSmash (int v)
{
    if (v < 0)
    {
        std::vector<int> alive;
        for (int i = 0; i < (int) gnomes.size(); ++i) if (gnomes[(size_t) i].alive && ! gnomes[(size_t) i].flat) alive.push_back (i);
        if (alive.empty()) return;
        v = alive[(size_t) rnd.nextInt ((int) alive.size())];
    }
    victim = v;
    smashAge = 0.0f;
    hitShown = view.hit;
    gnomes[(size_t) v].wait = 9.0f;   // it freezes, looking up
    gnomes[(size_t) v].fear = 0.0f;
}

void GnomeGarden::update (float dt)
{
    haveView = typed.copyView (view) || haveView;
    const int horde = juce::jlimit (1, 150, (int) std::lround (param (pHorde)));
    if (horde != shownHorde) { resetGnomes (horde); shownHorde = horde; victim = -1; }
    const int mood = haveView ? juce::jlimit (0, 4, view.mood) : juce::jlimit (0, 4, (int) std::lround (param (pMood)));
    static const float speeds[5] = { 7.0f, 11.0f, 24.0f, 13.0f, 14.0f };

    if (lastScatters < 0) { lastScatters = view.scatters; lastSmashes = view.smashes; lastSurvivors = view.survivors; lastHappies = view.happies; }
    if (view.happies != lastHappies)
    {
        lastHappies = view.happies;
        if (juce::isPositiveAndBelow (view.happyGnome, (int) gnomes.size()))
        {
            auto& h = gnomes[(size_t) view.happyGnome];
            h.happy = 1.6f; h.fear = 0.0f;
            for (auto& o : gnomes)   // the ones nearby cheer with it
                if (o.alive && &o != &h && std::hypot (o.x - h.x, o.y - h.y) < 40.0f) o.cheer = juce::jmax (o.cheer, 1.0f);
        }
    }
    if (view.scatters != lastScatters)
    {
        lastScatters = view.scatters;
        scatterAge = 0.0f;
        if (fearFrom.x <= 0.0f) fearFrom = { 112.0f, 70.0f };
    }
    scatterAge += dt;
    // (the engine shrieks a beat late, so do the gnomes)
    if (scatterAge > 0.12f && scatterAge < 0.2f)
        for (auto& g : gnomes) if (g.alive) g.fear = 1.3f;
    if (scatterAge > 0.5f) fearFrom = {};

    if (view.smashes != lastSmashes)
    {
        lastSmashes = view.smashes;
        beginSmash (wantVictim);
        wantVictim = -1;
    }
    if (view.survivors != lastSurvivors)
    {
        lastSurvivors = view.survivors;
        if (juce::isPositiveAndBelow (victim, (int) gnomes.size()))
        {
            auto& g = gnomes[(size_t) victim];
            g.alive = true; g.flat = true; g.wait = 0.0f; g.tx = g.x < 112.0f ? -20.0f : 244.0f; g.ty = g.y;
            owAge = 0.0f;
        }
    }
    owAge += dt;

    // the smash itself
    if (smashAge < 99.0f && juce::isPositiveAndBelow (victim, (int) gnomes.size()))
    {
        auto& g = gnomes[(size_t) victim];
        const float impactAt = hitShown == 4 ? 0.6f : (hitShown == 2 ? 0.25f : 0.07f);
        const float before = smashAge;
        smashAge += dt;
        if (before < impactAt && smashAge >= impactAt)
        {
            g.alive = false;
            const float cx = g.x + 5.0f, cy = g.y + 10.0f;
            const uint32_t cols[5] = { rgb (kBodies[g.body][0]), rgb (0xf6f1e6), rgb (0xcc402c), rgb (0xf3c597), rgb (0xb86a3a) };
            const int nb = hitShown == 1 ? 10 : 18;
            if (hitShown != 4)
                for (int k = 0; k < nb; ++k)
                    bits.push_back ({ cx, cy, (rnd.nextFloat() - 0.5f) * 90.0f, -20.0f - rnd.nextFloat() * 70.0f, 1.2f + rnd.nextFloat(), cols[k % 5] });
            Bit hat { cx, cy - 6.0f, (rnd.nextFloat() - 0.5f) * 30.0f, hitShown == 4 ? -30.0f : -110.0f, 3.0f, rgb (0xcc402c), true };
            bits.push_back (hat);
            for (auto& o : gnomes)
                if (o.alive && &o != &g) { if (mood == 3) o.cheer = 1.6f; else o.gasp = 1.8f; }
        }
        if (smashAge > 2.8f)
        {
            if (! g.alive)
            {
                g.alive = true;
                g.flat = false;
                g.x = rnd.nextBool() ? -10.0f : 226.0f;
                g.y = 24.0f + rnd.nextFloat() * 88.0f;
                g.tx = 25.0f + rnd.nextFloat() * 170.0f;
                g.ty = g.y;
                g.wait = 0.0f;
                g.bob = rnd.nextFloat() * 6.0f;
                for (int k = 0; k < 6; ++k)
                    bits.push_back ({ g.x + 5.0f, g.y + 12.0f, (rnd.nextFloat() - 0.5f) * 20.0f, -15.0f - rnd.nextFloat() * 25.0f, 0.7f, rgb (0x7a5a34) });
            }
            smashAge = 99.0f;
        }
    }

    // flying shards and the hat (gravity, bounces)
    for (auto& b : bits)
    {
        b.vy += 220.0f * dt;
        b.x += b.vx * dt; b.y += b.vy * dt;
        const float ground = 118.0f;
        if (b.y > ground && b.vy > 0.0f)
        {
            if (b.hat && b.bounces < 2) { b.vy *= -0.45f; b.vx *= 0.6f; ++b.bounces; b.y = ground; }
            else { b.vy = 0.0f; b.vx *= 0.8f; b.y = ground; }
        }
        b.life -= dt * (b.hat ? 0.4f : 0.55f);
    }
    bits.erase (std::remove_if (bits.begin(), bits.end(), [] (const Bit& b) { return b.life <= 0.0f; }), bits.end());

    // the horde wanders, flees or freezes
    const bool hush = view.quiet > 0.45f;
    for (int i = 0; i < (int) gnomes.size(); ++i)
    {
        auto& g = gnomes[(size_t) i];
        g.talk = i < gnm::Dsp::NSPK ? view.speaking[(size_t) i] : (rnd.nextFloat() < view.chatter * 0.05f ? 0.6f : g.talk * 0.9f);
        g.gasp = juce::jmax (0.0f, g.gasp - dt);
        g.cheer = juce::jmax (0.0f, g.cheer - dt);
        g.happy = juce::jmax (0.0f, g.happy - dt);
        if (! g.alive) continue;
        g.bob += dt * (g.fear > 0.0f ? 18.0f : (g.happy > 0.0f || mood == 4 ? 12.0f : 8.0f));
        if (g.fear > 0.0f)
        {
            g.fear -= dt;
            float dx = g.x - fearFrom.x, dy = g.y - fearFrom.y;
            if (fearFrom.x <= 0.0f) { dx = g.x - 112.0f; dy = g.y - 70.0f; }
            const float d = juce::jmax (1.0f, std::hypot (dx, dy));
            g.vx = dx / d * 48.0f; g.vy = dy / d * 34.0f;
        }
        else if (hush || (i == victim && smashAge < 99.0f) || g.happy > 0.6f) { g.vx = g.vy = 0.0f; }
        else
        {
            g.wait -= dt;
            const float dx = g.tx - g.x, dy = g.ty - g.y, d = std::hypot (dx, dy);
            const float sp = speeds[mood] * (g.flat ? 0.4f : 1.0f);
            if (d < 2.0f || g.wait > 0.0f)
            {
                g.vx = g.vy = 0.0f;
                if (g.wait <= 0.0f && ! g.flat)
                {
                    g.tx = juce::jlimit (6.0f, 206.0f, g.x + (rnd.nextFloat() - 0.5f) * 80.0f);
                    g.ty = juce::jlimit (20.0f, 104.0f, g.y + (rnd.nextFloat() - 0.5f) * 40.0f);
                    g.wait = rnd.nextFloat() * (mood == 2 ? 0.4f : (mood == 4 ? 1.0f : 2.0f));
                }
            }
            else { g.vx = dx / d * sp; g.vy = dy / d * sp; }
        }
        g.x += g.vx * dt; g.y += g.vy * dt;
        if (! g.flat) { g.x = juce::jlimit (-4.0f, 214.0f, g.x); g.y = juce::jlimit (18.0f, 106.0f, g.y); }
        else if (g.x < -16.0f || g.x > 236.0f)
        {
            g.flat = false;
            g.x = rnd.nextBool() ? -8.0f : 224.0f;
            g.y = 24.0f + rnd.nextFloat() * 84.0f;
            g.tx = 25.0f + rnd.nextFloat() * 170.0f;
            g.ty = g.y;
            g.wait = 0.2f;
            for (int k = 0; k < 4; ++k)
                bits.push_back ({ g.x + 5.0f, g.y + 12.0f, (rnd.nextFloat() - 0.5f) * 15.0f, -10.0f - rnd.nextFloat() * 20.0f, 0.5f, rgb (0x7a5a34) });
        }
    }
}

void GnomeGarden::render (sk::cantrip::Pix& px)
{
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) px.set (x, y, garden[(size_t) (y * W + x)]);
    const int mood = haveView ? juce::jlimit (0, 4, view.mood) : juce::jlimit (0, 4, (int) std::lround (param (pMood)));

    // gnomes, back to front
    std::vector<int> order;
    for (int i = 0; i < (int) gnomes.size(); ++i) order.push_back (i);
    std::sort (order.begin(), order.end(), [this] (int a, int b) { return gnomes[(size_t) a].y < gnomes[(size_t) b].y; });
    for (int i : order)
    {
        const auto& g = gnomes[(size_t) i];
        if (! g.alive) continue;
        const int x = (int) g.x, moving = (std::abs (g.vx) + std::abs (g.vy)) > 0.5f ? 1 : 0;
        const int hop = g.happy > 0.0f ? (int) std::abs (std::sin (g.bob * 1.5f) * 4.0f)
                                        : (moving || mood == 4 ? (int) std::abs (std::sin (g.bob) * 2.0f) : 0);
        const int y = (int) g.y - hop;
        px.blendRect (x + 2, (int) g.y + 16, 9, 2, juce::Colour (0xff142808), 0.4f);
        const int pose = g.fear > 0.0f || g.cheer > 0.0f || g.happy > 0.0f ? 1 : (g.gasp > 0.0f ? 2 : 0);
        if (g.flat) px.spriteSquash (gnomeSpr[(size_t) g.body][0], x, (int) g.y, 0.5f, g.vx < 0.0f);
        else px.sprite (gnomeSpr[(size_t) g.body][(size_t) pose], x, y, g.vx < 0.0f);
        // talk bubbles, fright marks
        if (g.happy > 0.0f)   // a little heart
        {
            const int hx = x + 3, hy = y - 8 - (int) ((1.6f - g.happy) * 4.0f);
            const uint32_t hc = rgb (0xff5a7a);
            px.set (hx, hy, hc); px.set (hx + 1, hy, hc); px.set (hx + 3, hy, hc); px.set (hx + 4, hy, hc);
            for (int k = 0; k < 5; ++k) px.set (hx + k, hy + 1, hc);
            px.set (hx + 1, hy + 2, hc); px.set (hx + 2, hy + 2, hc); px.set (hx + 3, hy + 2, hc); px.set (hx + 2, hy + 3, hc);
        }
        else if (g.fear > 0.0f || (g.gasp > 1.2f && mood != 3)) px.text ("!", x + 3, y - 9, rgb (0xffffff), rgb (0x1a0e0a));
        else if (g.talk > 0.3f && ! g.flat)
        {
            px.rect (x + 8, y - 6, 7, 5, rgb (0xf6f1e6));
            px.set (x + 8, y - 1, rgb (0xf6f1e6));
            const int dots = 1 + ((int) (time * 6.0 + i) % 3);
            for (int k = 0; k < dots; ++k) px.set (x + 9 + k * 2, y - 4, rgb (0x3a2a20));
        }
    }
    if (owAge < 1.6f && juce::isPositiveAndBelow (victim, (int) gnomes.size()))
    {
        const auto& g = gnomes[(size_t) victim];
        px.rect ((int) g.x - 2, (int) g.y - 2, 15, 9, rgb (0xf6f1e6));
        px.text ("OW", (int) g.x, (int) g.y - 1, rgb (0x7a1a1a), 0u);
    }

    // the smash
    if (smashAge < 99.0f && juce::isPositiveAndBelow (victim, (int) gnomes.size()))
    {
        const auto& g = gnomes[(size_t) victim];
        const int gx = (int) g.x, gy = (int) g.y;
        const float a = smashAge;
        auto fall = [&] (const sk::cantrip::Sprite& s, float dur)
        {
            const float k = juce::jlimit (0.0f, 1.0f, a / dur);
            const int y = (int) (-20.0f + (gy + 16 - s.h + 20.0f) * k * k);
            if (a < 0.9f) { px.blendRect (gx - 2, gy + 15, s.w, 3, juce::Colour (0xff000000), 0.25f + 0.3f * k); px.sprite (s, gx + 5 - s.w / 2, y); }
        };
        switch (hitShown)
        {
            case 0: fall (hammerSpr, 0.07f); break;
            case 1: fall (bootSpr, 0.07f); break;
            case 3: fall (anvilSpr, 0.07f); break;
            case 2:
            {
                // it rolls in from the left and reaches the gnome on the hit, wherever the gnome stands
                const float speed = (W + 30.0f) / 0.9f;
                const int cx = (int) (gx + 5 - cartSpr.w / 2 + speed * (a - 0.25f));
                if (cx < W) px.sprite (cartSpr, cx, gy + 4);
                break;
            }
            default:   // catapulted: up and away, then a puff far off
            {
                if (a < 0.6f)
                {
                    const float k = a / 0.6f;
                    px.sprite (gnomeSpr[(size_t) g.body][1], (int) (gx + 90.0f * k), (int) (gy - 140.0f * k + 120.0f * k * k));
                }
                else if (a < 1.2f)
                {
                    const int r = (int) ((a - 0.6f) * 14.0f);
                    for (int k = 0; k < 10; ++k)
                        px.set ((int) (gx + 90 + std::cos (k * 0.63f) * r), (int) (gy - 20 + std::sin (k * 0.63f) * r * 0.6f), rgb (0xe8e0c8));
                }
                break;
            }
        }
        if (a > 0.06f && a < 0.25f && hitShown != 4)   // impact flash
            for (int k = 0; k < 8; ++k)
                px.set (gx + 5 + (int) (std::cos (k * 0.785f) * (6.0f + a * 40.0f)), gy + 12 + (int) (std::sin (k * 0.785f) * (3.0f + a * 20.0f)), rgb (0xfff4c0));
    }

    for (auto& b : bits)
    {
        if (b.hat) px.sprite (hatSpr, (int) b.x - 3, (int) b.y - 7);
        else { px.set ((int) b.x, (int) b.y, b.c); px.set ((int) b.x + 1, (int) b.y, b.c); }
    }

}

void GnomeGarden::sceneDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    for (auto m : { juce::Point<float> (17.0f, 107.0f), juce::Point<float> (209.0f, 63.0f), juce::Point<float> (123.0f, 115.0f) })
    {
        if (std::hypot (p.x - m.x, p.y - m.y) < 10.0f)
        {
            for (int k = 0; k < 15; ++k)
            {
                bits.push_back ({ m.x, m.y, (rnd.nextFloat() - 0.5f) * 25.0f, -5.0f - rnd.nextFloat() * 25.0f, 0.8f, rgb (rnd.nextBool() ? 0x4ade80 : 0xa855f7) });
            }
            typed.sendCommand (cmdScatter);
            return;
        }
    }

    const int g = gnomeAt (p);
    if (g < 0) return;
    if (e.mods.isPopupMenu()) { wantVictim = g; typed.sendCommand (cmdSmash); }   // right-click: smash that one
    else typed.postEvent (gnm::evHappy, (float) g);                                // click: make it happy
}

void GnomeGarden::sceneMove (juce::Point<float> p)
{
    bool overMushroom = false;
    for (auto m : { juce::Point<float> (17.0f, 107.0f), juce::Point<float> (209.0f, 63.0f), juce::Point<float> (123.0f, 115.0f) })
    {
        if (std::hypot (p.x - m.x, p.y - m.y) < 10.0f) { overMushroom = true; break; }
    }
    setMouseCursor ((overMushroom || gnomeAt (p) >= 0) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

//==============================================================================
GnomicideEditor::GnomicideEditor (GnomicideProcessor& p)
    : Editor (p, { "Gnomicide", sk::ui::Emblem::hat,
                   "A horde of tiny gnomes made of your sound. They chatter along with your track and say your words back, tiny and very high "
                   "(Mimic; Babble turns drums and music into gnome talk). Only peaks scare them: they scatter screaming, then go quiet. Their mood "
                   "follows what happens autonomously in real time. Click a gnome to make it happy. Press SMASH, or right-click a gnome, to drop something on one: "
                   "the squeak, the hit, the shards, the gasps, and the hat landing last. Automate the Smash switch to smash at the same spot every time.", true }),   // (ribbonUp: the CANTRIP ribbon ran under the preset bar)
      typed (p), garden (p)
{
    setScene (garden);
    bar (pHorde);
    bar (pReact);
    bar (pSqueak);
    button ("SMASH", [this] { typed.sendCommand (cmdSmash); });
    bar (pMix);
    // (13 settings don't fit one drawer: two pages)
    settingPage ("Gnomes");
    setting (pChatter);
    setting (pMimic);
    setting (pBabble);
    setting (pMoodSwing);
    setting (pDistance);
    setting (pSmashLevel);
    settingPage ("Output");
    setting (pOutput);
    setting (pCeiling);
    outputSettings();
    settingButton ("RESEED", [this] { typed.reroll(); });
}

void GnomicideEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    Dsp::View v;
    if (typed.copyView (v))
    {
        left = juce::String (v.horde) + (v.horde == 1 ? " gnome" : " gnomes");
        right = juce::String ("Mood: ") + gnm::kMoods[juce::jlimit (0, 4, v.mood)];
        if (v.smashes > 0) right = juce::String (v.smashes) + " smashed  -  " + right;
    }
}
