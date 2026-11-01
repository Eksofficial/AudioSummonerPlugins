#include "PolymorphEditor.h"

using namespace poly;
using sk::cantrip::rgb;

namespace
{
    void polyPalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff140d1b); P.edge = juce::Colour (0xff45275a); P.gold = juce::Colour (0xffd941a4);
        P.ink = juce::Colour (0xfff3ccf3); P.dim = juce::Colour (0xffa87a97); P.well = juce::Colour (0xff0b070f);
        P.btn = juce::Colour (0xffb82c8b); P.btnInk = juce::Colour (0xfffff3dc);
    }

    uint32_t mix (uint32_t a, uint32_t b, float t)
    {
        return juce::Colour (a).interpolatedWith (juce::Colour (b), juce::jlimit (0.0f, 1.0f, t)).getARGB();
    }

    void line (sk::cantrip::Pix& px, int x0, int y0, int x1, int y1, uint32_t c)
    {
        const int n = juce::jmax (std::abs (x1 - x0), std::abs (y1 - y0), 1);
        for (int i = 0; i <= n; ++i)
            px.set (x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, c);
    }

    // what each species says, and the colour of its notes and puffs
    const char* const kWords[6] = { "BAA", "RIBBIT", "BOK", "ZZ", "OINK", "RAWR" };
    const uint32_t kTint[6] = { 0xf3f4f6, 0x4ade80, 0xfbbf24, 0xfde68a, 0xf9a8d4, 0xc084fc };
    const float kSpeed[6] = { 6.0f, 34.0f, 17.0f, 2.5f, 8.0f, 13.0f };

    constexpr float kPondX = 190.0f, kPondY = 110.0f, kPondRx = 25.0f, kPondRy = 9.0f;
    constexpr int kWizX = 4, kWizY = 82;   // top-left of the wizard sprite

    bool inPond (float x, float y, float pad)
    {
        const float dx = (x - kPondX) / (kPondRx + pad), dy = (y - kPondY) / (kPondRy + pad * 0.5f);
        return dx * dx + dy * dy < 1.0f;
    }
}

juce::AudioProcessorEditor* PolymorphTraits::createEditor (sk::SkProcessorBase& p)
{
    polyPalette();
    return sk::cantrip::makeEditor<PolymorphEditor> (static_cast<PolymorphProcessor&> (p));
}

//==============================================================================
PolymorphPasture::PolymorphPasture (PolymorphProcessor& p) : Scene (p), typed (p)
{
    using sk::cantrip::makeSprite;
    const uint32_t ol = 0xff160c1e;

    wizardSpr = makeSprite ({
        ".....H......", "....HHH.....", "...HHyH.....", "...HHHHH....", "..HHHHHHH...", ".bbbbbbbbb..",
        "...sesss.O..", "...sssss.T..", "...WWWWW.T..", "..RWWWWWRT..", ".RRRWWWRRTs.", ".RRRRWRRR.T.",
        ".RRRRRRRR.T.", ".rRRRRRRr.T.", ".rRRRRRRr.T.", "rrRRRRRRrrT.", "..kk..kk..T." },
        { { 'H', rgb (0x6d28d9) }, { 'y', rgb (0xfde047) }, { 'b', rgb (0xd941a4) }, { 's', rgb (0xfed7aa) }, { 'e', rgb (0x1e1b4b) },
          { 'W', rgb (0xe5e7eb) }, { 'R', rgb (0x7e22ce) }, { 'r', rgb (0x4c1d95) }, { 'T', rgb (0x92400e) }, { 'O', rgb (0xff9ff0) },
          { 'k', rgb (0x1e1b4b) } }, ol);
    wizardCastSpr = makeSprite ({
        "..........O.", ".....H...sT.", "....HHH..sT.", "...HHyH..RT.", "...HHHHH.RT.", "..HHHHHHHR..", ".bbbbbbbbb..",
        "...sesss....", "...ssmss....", "...WWWWW....", "..RWWWWWR...", ".RRRWWWRR...", ".RRRRWRRR...", ".rRRRRRRr...",
        ".rRRRRRRr...", "rrRRRRRRrr..", "..kk..kk...." },
        { { 'H', rgb (0x6d28d9) }, { 'y', rgb (0xfde047) }, { 'b', rgb (0xd941a4) }, { 's', rgb (0xfed7aa) }, { 'e', rgb (0x1e1b4b) },
          { 'm', rgb (0x7a1a1a) }, { 'W', rgb (0xe5e7eb) }, { 'R', rgb (0x7e22ce) }, { 'r', rgb (0x4c1d95) }, { 'T', rgb (0x92400e) },
          { 'O', rgb (0xffffff) }, { 'k', rgb (0x1e1b4b) } }, ol);
    hatSpr = makeSprite ({ "...H..", "..HyH.", ".HHHH.", "bbbbbb" },
                         { { 'H', rgb (0x6d28d9) }, { 'y', rgb (0xfde047) }, { 'b', rgb (0xd941a4) } }, ol);

    const std::map<char, uint32_t> sheep { { 'W', rgb (0xf3f4f6) }, { 'w', rgb (0xc8ccd4) }, { 'f', rgb (0x3b3340) }, { 'e', rgb (0xffffff) }, { 'k', rgb (0x2a2430) } };
    critterSpr[0][0] = makeSprite ({ ".WWWWW....", "WWWWWWWff.", "WWWWWWfeff", "wWWWWWffff", ".wwwwww.f.", ".k.k..k.k." }, sheep, ol);
    critterSpr[0][1] = makeSprite ({ ".WWWWW....", "WWWWWWWff.", "WWWWWWfeff", "wWWWWWffff", ".wwwwww.f.", "..k.k.k.k." }, sheep, ol);

    const std::map<char, uint32_t> frog { { 'G', rgb (0x22c55e) }, { 'g', rgb (0x15803d) }, { 'e', rgb (0xffffff) }, { 'p', rgb (0x052e16) }, { 'b', rgb (0xbef264) } };
    critterSpr[1][0] = makeSprite ({ "..ee.ee..", ".GpeGpeG.", "GGGGGGGGG", "GbbbbbbbG", "gg.....gg" }, frog, ol);
    critterSpr[1][1] = makeSprite ({ ".ee..ee..", "GpeGGpeG.", ".GGGGGGG.", "GbbbbbbbG", "g.......g" }, frog, ol);

    const std::map<char, uint32_t> hen { { 'W', rgb (0xfafaf9) }, { 'w', rgb (0xd6d3d1) }, { 'R', rgb (0xef4444) }, { 'O', rgb (0xf59e0b) }, { 'e', rgb (0x1c1917) }, { 'k', rgb (0xd97706) } };
    critterSpr[2][0] = makeSprite ({ ".....RR..", "....WWWR.", "W...WeWWO", "WW..WWWW.", "WWWWWWWW.", "wWWWWWWw.", ".wwwwww..", "...k.k..." }, hen, ol);
    critterSpr[2][1] = makeSprite ({ ".........", "W........", "WW.......", "WWWWWWRR.", "wWWWWWWWR", ".wwwwWeWO", "...k.k..." }, hen, ol);

    const std::map<char, uint32_t> snail { { 'S', rgb (0xb45309) }, { 's', rgb (0x78350f) }, { 'B', rgb (0xfde68a) }, { 'e', rgb (0x451a03) } };
    critterSpr[3][0] = makeSprite ({ "......e.e", "..SSS..BB", ".SsssS.BB", "SsSSsS.BB", "SsSsSSBBB", "BBBBBBBBBB" }, snail, ol);
    critterSpr[3][1] = makeSprite ({ ".......ee", "..SSS..BB", ".SsssS.BB", "SsSSsS.BB", "SsSsSSBBB", "BBBBBBBBBB" }, snail, ol);

    const std::map<char, uint32_t> pig { { 'P', rgb (0xf9a8d4) }, { 'p', rgb (0xdb2777) }, { 'n', rgb (0xf472b6) }, { 'e', rgb (0x500724) }, { 'k', rgb (0x831843) } };
    critterSpr[4][0] = makeSprite ({ "......pp..", "pPPPPPPPPp", "PPPPPPPePP", "PPPPPPPPnn", "pPPPPPPPnn", ".pPPPPPPP.", ".k.k..k.k." }, pig, ol);
    critterSpr[4][1] = makeSprite ({ "......pp..", "pPPPPPPPPp", "PPPPPPPePP", "PPPPPPPPnn", "pPPPPPPPnn", ".pPPPPPPP.", "..k.k.k.k." }, pig, ol);

    const std::map<char, uint32_t> drake { { 'D', rgb (0xa855f7) }, { 'd', rgb (0x6b21a8) }, { 'w', rgb (0xe879f9) }, { 'e', rgb (0xfde047) }, { 'y', rgb (0xfcd34d) }, { 'k', rgb (0x3b0764) } };
    critterSpr[5][0] = makeSprite ({ "...w.w....", "..wwwww...", ".D.DDD..DD", "DDDDDDDDeD", ".DyyyDDDD.", "..DDDDD..d", "..k...k..." }, drake, ol);
    critterSpr[5][1] = makeSprite ({ "..........", "..........", ".D.DDD..DD", "DDDDDDDDeD", "wwyyyDDDD.", ".wwDDDD..d", "..k...k..." }, drake, ol);

    juce::Random r (11);
    for (size_t i = 0; i < critters.size(); ++i)
    {
        auto& c = critters[i];
        c.x = 50.0f + r.nextFloat() * 140.0f; c.y = 56.0f + r.nextFloat() * 50.0f;
        if (inPond (c.x, c.y, 6.0f)) c.x -= 60.0f;
        c.tx = c.x; c.ty = c.y; c.phase = r.nextFloat() * 6.0f; c.wait = r.nextFloat() * 2.0f; c.blink = r.nextFloat() * 4.0f;
    }
    for (auto& f : flies) f = { 30.0f + r.nextFloat() * 190.0f, 44.0f + r.nextFloat() * 70.0f, r.nextFloat() * 6.0f, 0.5f + r.nextFloat() };
    buildGlade();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void PolymorphPasture::buildGlade()
{
    glade.assign ((size_t) (W * H), 0u);
    juce::Random r (42);
    auto put = [this] (int x, int y, uint32_t c) { if (x >= 0 && y >= 0 && x < W && y < H) glade[(size_t) (y * W + x)] = c; };
    auto at = [this] (int x, int y) { return glade[(size_t) (juce::jlimit (0, H - 1, y) * W + juce::jlimit (0, W - 1, x))]; };

    // dusk sky, dithered bands
    const uint32_t sky[4] = { rgb (0x120a24), rgb (0x2a1446), rgb (0x4f1f5e), rgb (0x8a3c6a) };
    for (int y = 0; y < 40; ++y)
        for (int x = 0; x < W; ++x)
        {
            const float t = (float) y / 38.0f * 3.0f + (r.nextFloat() - 0.5f) * 0.5f;
            put (x, y, sky[juce::jlimit (0, 3, (int) t)]);
        }
    for (int k = 0; k < 40; ++k) stars.push_back ({ r.nextInt (W), r.nextInt (22) });

    // moon with halo and craters
    for (int y = 0; y < 26; ++y)
        for (int x = 166; x < 210; ++x)
        {
            const float d = std::hypot ((float) x - 188.0f, (float) y - 10.0f);
            if (d < 6.0f) put (x, y, rgb (d > 5.0f ? 0xf5e3c8 : 0xfff4e0));
            else if (d < 13.0f) put (x, y, mix (at (x, y), rgb (0xb06aa0), 0.35f * (1.0f - (d - 6.0f) / 7.0f)));
        }
    put (186, 8, rgb (0xe8d2b4)); put (187, 8, rgb (0xe8d2b4)); put (190, 12, rgb (0xe8d2b4)); put (189, 11, rgb (0xeedcc2));

    // two rows of hills
    for (int x = 0; x < W; ++x)
    {
        const int far = 27 + (int) (3.0f * std::sin ((float) x / 23.0f) + 2.0f * std::sin ((float) x / 9.0f + 1.0f));
        const int near = 33 + (int) (2.5f * std::sin ((float) x / 31.0f + 2.0f));
        for (int y = far; y < 40; ++y) put (x, y, rgb (0x2c1a46));
        for (int y = near; y < 40; ++y) put (x, y, rgb (0x1f1636));
    }

    // the wizard's tower on the horizon
    for (int y = 12; y < 40; ++y)
        for (int x = 6; x < 17; ++x)
        {
            const bool mortar = (y % 4 == 0) || ((x + (y / 4) * 3) % 5 == 0);
            put (x, y, rgb (x == 6 ? 0x2a2440 : (mortar ? 0x34304a : (x > 13 ? 0x3e3958 : 0x4a4566))));
        }
    for (int y = 0; y < 13; ++y)
        for (int x = 11 - (y * 7) / 12; x <= 11 + (y * 7) / 12; ++x)
            put (x, y + 1, rgb (x > 11 ? 0x4c1d95 : 0x6d28d9));
    put (11, 0, rgb (0xfde047));

    // meadow, dithered by depth
    for (int y = 40; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const float depth = (float) (y - 40) / (float) (H - 40), v = r.nextFloat();
            const uint32_t base = mix (rgb (0x1d3b36), rgb (0x2c5e3a), depth);
            put (x, y, v < 0.12f ? mix (base, rgb (0x0f2420), 0.4f) : v > 0.9f ? mix (base, rgb (0x5a9a5a), 0.3f) : base);
        }
    for (int k = 0; k < 140; ++k)   // tufts
    {
        const int x = r.nextInt (W - 2), y = 44 + r.nextInt (H - 46);
        const uint32_t hi = mix (rgb (0x3f7a4a), rgb (0x6ab06a), (float) (y - 44) / 80.0f);
        put (x, y, hi); put (x + 1, y - 1, hi); put (x + 2, y, mix (hi, rgb (0x0f2420), 0.5f));
    }

    // paddock fence
    for (int x = 28; x < W; x += 13)
        for (int y = 38; y < 48; ++y) { put (x, y, rgb (0x3b2414)); put (x + 1, y, rgb (0x8a5a36)); put (x + 2, y, rgb (0x5a3a22)); }
    for (int x = 28; x < W; ++x) { put (x, 41, rgb (0x7a5232)); put (x, 42, rgb (0x3b2414)); put (x, 45, rgb (0x7a5232)); put (x, 46, rgb (0x3b2414)); }

    // glowing flowers
    const uint32_t fl[3] = { rgb (0xff7ad9), rgb (0xb07aff), rgb (0x7ae8ff) };
    for (int k = 0; k < 34; ++k)
    {
        const int x = 2 + r.nextInt (W - 5), y = 50 + r.nextInt (H - 54);
        if (inPond ((float) x, (float) y, 4.0f)) continue;
        put (x + 1, y + 1, rgb (0x1f5a2c)); put (x + 1, y + 2, rgb (0x1f5a2c));
        put (x, y, fl[k % 3]); put (x + 2, y, fl[k % 3]); put (x + 1, y - 1, fl[k % 3]); put (x + 1, y, rgb (0xfff7c2));
    }

    // pond with stones and a lily pad
    for (int y = 98; y < H; ++y)
        for (int x = 160; x < W; ++x)
        {
            const float dx = (x - kPondX) / kPondRx, dy = (y - kPondY) / kPondRy, d = dx * dx + dy * dy;
            if (d < 0.78f) put (x, y, rgb (d < 0.35f ? 0x18245a : 0x22336e));
            else if (d < 1.0f) put (x, y, rgb (0x2d4580));
            else if (d < 1.22f) put (x, y, rgb (r.nextFloat() < 0.5f ? 0x5a5a70 : 0x77778e));
        }
    for (auto pt : { juce::Point<int> (178, 106), juce::Point<int> (200, 113) })
    {
        for (int j = -1; j <= 1; ++j) for (int i = -2; i <= 2; ++i) put (pt.x + i, pt.y + j, rgb (0x2f7a3a));
        put (pt.x, pt.y, rgb (0x22336e)); put (pt.x + 1, pt.y - 1, rgb (0xff9ff0));
    }

    // glowing toadstools
    for (auto pt : { juce::Point<int> (34, 64), juce::Point<int> (150, 118), juce::Point<int> (212, 56), juce::Point<int> (96, 52) })
    {
        const char* rows[5] = { ".CCCC.", "CdCCdC", "CCCCCC", "..ss..", "..ss.." };
        for (int j = 0; j < 5; ++j)
            for (int i = 0; i < 6; ++i)
            {
                const char ch = rows[j][i];
                if (ch == 'C') put (pt.x + i, pt.y + j, rgb (0x7c3aed));
                else if (ch == 'd') put (pt.x + i, pt.y + j, rgb (0xe9d5ff));
                else if (ch == 's') put (pt.x + i, pt.y + j, rgb (0xd8c8e8));
            }
    }

    // fairy ring under the wizard
    for (int k = 0; k < 14; ++k)
    {
        const float a = (float) k / 14.0f * juce::MathConstants<float>::twoPi;
        const int x = 10 + (int) (std::cos (a) * 12.0f), y = 101 + (int) (std::sin (a) * 4.0f);
        put (x, y, rgb (0xe9d5ff)); put (x, y - 1, rgb (0xd946ef));
    }
}

float PolymorphPasture::altitude (int i) const
{
    const auto& c = critters[(size_t) i];
    if (c.shown == 5) return 7.0f + 2.5f * std::sin ((float) time * 2.2f + c.phase);
    if (c.shown == 1) return std::sin (juce::jlimit (0.0f, 1.0f, c.hop) * juce::MathConstants<float>::pi) * 7.0f;
    return 0.0f;
}

void PolymorphPasture::pickTarget (int i)
{
    auto& c = critters[(size_t) i];
    const float reach = c.shown == 3 ? 20.0f : 70.0f;
    for (int tries = 0; tries < 6; ++tries)
    {
        c.tx = juce::jlimit (36.0f, 214.0f, c.x + (rnd.nextFloat() - 0.5f) * reach);
        c.ty = juce::jlimit (54.0f, 120.0f, c.y + (rnd.nextFloat() - 0.5f) * reach * 0.5f);
        if (c.shown == 5 || ! inPond (c.tx, c.ty, 6.0f)) return;
    }
    c.tx = c.x; c.ty = c.y;
}

int PolymorphPasture::critterAt (juce::Point<float> p) const
{
    const int n = juce::jmax (0, shownCount);
    int best = -1;
    float bd = 10.0f;
    for (int i = 0; i < n; ++i)
    {
        const auto& c = critters[(size_t) i];
        const float d = std::hypot (p.x - c.x, p.y - (c.y - 5.0f - altitude (i)));
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

void PolymorphPasture::puff (float x, float y, int n, uint32_t c)
{
    for (int k = 0; k < n && parts.size() < 600; ++k)
    {
        const float a = rnd.nextFloat() * juce::MathConstants<float>::twoPi, s = 8.0f + rnd.nextFloat() * 22.0f;
        parts.push_back ({ x, y, std::cos (a) * s, std::sin (a) * s * 0.6f - 6.0f, 0.5f + rnd.nextFloat() * 0.5f, 1.0f, c, 1 });
    }
}

void PolymorphPasture::zapLocal (int i)
{
    castTarget = i;
    castAge = 0.0f;
    critters[(size_t) i].hold = 0.45f;   // keep the old animal until the smoke hides the swap
    critters[(size_t) i].wait = 0.6f;
}

void PolymorphPasture::update (float dt)
{
    haveView = typed.copyView (view) || haveView;
    const int n = juce::jlimit (0, Dsp::kMaxAnimals, haveView ? view.menagerie : (int) std::lround (param (pMenagerie)));
    const float vocal = param (pVocalize) * 0.01f, mutate = param (pMutate) * 0.01f;
    const bool squeak = param (pSqueakMode) > 0.5f;

    if (shownCount >= 0 && n > shownCount)   // newcomers pop in
        for (int i = shownCount; i < n; ++i) { auto& c = critters[(size_t) i]; c.poof = 1.0f; puff (c.x, c.y - 4.0f, 8, rgb (0xe9d5ff)); }
    shownCount = n;

    if (lastZaps < 0) { lastZaps = view.zaps; lastBackfires = view.backfires; }
    lastZaps = view.zaps;
    if (haveView && view.backfires != lastBackfires)
    {
        lastBackfires = view.backfires;
        backfireAge = 0.0f;
        chickenWizard = 3.0f;
        puff ((float) kWizX + 6.0f, (float) kWizY + 8.0f, 18, rgb (0xd8b4fe));
        for (int i = 0; i < Dsp::kMaxAnimals; ++i) { critters[(size_t) i].zapIn = 0.15f + 0.035f * (float) i; critters[(size_t) i].hold = critters[(size_t) i].zapIn + 0.12f; }
    }
    backfireAge += dt;
    chickenWizard = juce::jmax (0.0f, chickenWizard - dt);
    wizardHappy = juce::jmax (0.0f, wizardHappy - dt);

    // the wand: cast, bolt, puff
    if (castAge < 99.0f)
    {
        const float before = castAge;
        castAge += dt;
        if (before < 0.28f && castAge >= 0.28f && juce::isPositiveAndBelow (castTarget, Dsp::kMaxAnimals))
        {
            auto& c = critters[(size_t) castTarget];
            const float cy = c.y - 4.0f - altitude (castTarget);
            c.poof = 1.0f;
            puff (c.x, cy, 16, rgb (0xd8b4fe));
            for (int k = 0; k < 12; ++k)
                parts.push_back ({ c.x, cy, (rnd.nextFloat() - 0.5f) * 70.0f, -10.0f - rnd.nextFloat() * 50.0f, 0.6f + rnd.nextFloat() * 0.5f, 1.1f, rgb (k % 2 ? 0xff9ff0 : 0xfff7c2), 3 });
            if (c.shown == 2 || c.shown == 5)
                for (int k = 0; k < 5; ++k)
                    parts.push_back ({ c.x, cy, (rnd.nextFloat() - 0.5f) * 30.0f, -20.0f - rnd.nextFloat() * 20.0f, 1.6f, 1.6f, rgb (c.shown == 2 ? 0xfafaf9 : 0xe879f9), 4 });
        }
        if (castAge > 0.8f) castAge = 99.0f;
    }

    for (int i = 0; i < Dsp::kMaxAnimals; ++i)
    {
        auto& c = critters[(size_t) i];
        const float a = haveView ? juce::jlimit (0.0f, 1.0f, view.activity[(size_t) i] * 3.0f) : 0.0f;
        c.act += (a - c.act) * 0.3f;
        c.poof = juce::jmax (0.0f, c.poof - dt * 1.6f);
        c.say = juce::jmax (0.0f, c.say - dt);
        c.sayCool = juce::jmax (0.0f, c.sayCool - dt);
        c.blink -= dt; if (c.blink < -0.12f) c.blink = 2.0f + rnd.nextFloat() * 3.0f;

        if (c.zapIn >= 0.0f)
        {
            c.zapIn -= dt;
            if (c.zapIn < 0.0f && i < n) { c.poof = 1.0f; puff (c.x, c.y - 4.0f - altitude (i), 10, rgb (0xd8b4fe)); }
        }
        if (c.hold > 0.0f) c.hold -= dt;
        else if (haveView) c.shown = juce::jlimit (0, 5, view.species[(size_t) i]);
        if (i >= n) continue;

        // wander: each species in its own way
        c.phase += dt;
        const float sp = kSpeed[c.shown] * (squeak ? 1.3f : 1.0f);
        const float dx = c.tx - c.x, dy = c.ty - c.y, d = std::hypot (dx, dy);
        if (c.shown == 1)   // frogs hop
        {
            if (c.hop > 0.0f)
            {
                c.hop += dt / 0.45f;
                if (d > 1.0f) { c.x += dx / d * sp * dt; c.y += dy / d * sp * dt; }
                if (c.hop >= 1.0f) { c.hop = 0.0f; c.wait = 0.6f + rnd.nextFloat() * 1.6f; }
            }
            else if ((c.wait -= dt) <= 0.0f) { pickTarget (i); c.flip = c.tx < c.x; c.hop = 0.01f; }
            c.vx = c.hop > 0.0f ? 1.0f : 0.0f;
        }
        else if (d < 1.5f || c.wait > 0.0f)
        {
            c.vx = c.vy = 0.0f;
            if ((c.wait -= dt) <= 0.0f && d < 1.5f)
            {
                pickTarget (i);
                c.wait = c.shown == 2 ? 0.2f + rnd.nextFloat() * 0.7f : 0.8f + rnd.nextFloat() * 2.5f;
            }
        }
        else
        {
            c.vx = dx / d * sp; c.vy = dy / d * sp;
            c.x += c.vx * dt; c.y += c.vy * dt;
            if (std::abs (c.vx) > 0.3f) c.flip = c.vx < 0.0f;
        }

        // snails leave a trail, drakes spit embers, pigs kick up dust
        if (c.shown == 3 && (c.slime -= dt) <= 0.0f && slime.size() < 240) { slime.push_back ({ c.x - (c.flip ? -4.0f : 4.0f), c.y, 6.0f }); c.slime = 0.3f; }
        if (c.shown == 5 && c.act > 0.45f && rnd.nextFloat() < 0.25f)
            parts.push_back ({ c.x + (c.flip ? -6.0f : 6.0f), c.y - 6.0f - altitude (i), (c.flip ? -1.0f : 1.0f) * (20.0f + rnd.nextFloat() * 20.0f), (rnd.nextFloat() - 0.5f) * 8.0f, 0.4f, 0.4f, rgb (rnd.nextBool() ? 0xfb923c : 0xfde047), 5 });
        if (c.shown == 4 && c.act > 0.6f && rnd.nextFloat() < 0.05f)
            parts.push_back ({ c.x, c.y, (rnd.nextFloat() - 0.5f) * 10.0f, -6.0f, 0.5f, 0.5f, rgb (0x6b5a4a), 0 });

        // they sing along: notes, and now and then a word
        if (c.act > 0.25f && rnd.nextFloat() < 0.04f * vocal + 0.01f && parts.size() < 600)
            parts.push_back ({ c.x, c.y - 10.0f - altitude (i), (rnd.nextFloat() - 0.5f) * 6.0f, -12.0f, 1.2f, 1.2f, rgb (kTint[c.shown]), 2 });
        if (c.act > 0.5f && c.sayCool <= 0.0f && rnd.nextFloat() < 0.02f * vocal)
        {
            int talking = 0;
            for (int k = 0; k < n; ++k) talking += critters[(size_t) k].say > 0.0f ? 1 : 0;
            if (talking < 3) { c.say = 1.1f; c.sayCool = 3.0f + rnd.nextFloat() * 3.0f; }
        }
        // Mutate: the restless magic in them
        if (rnd.nextFloat() < 0.02f * mutate)
            parts.push_back ({ c.x + (rnd.nextFloat() - 0.5f) * 10.0f, c.y - 4.0f - rnd.nextFloat() * 8.0f - altitude (i), 0.0f, -4.0f, 0.6f, 0.6f, rgb (0xf0abfc), 3 });
    }

    for (auto& s : slime) s.life -= dt;
    slime.erase (std::remove_if (slime.begin(), slime.end(), [] (const Slime& s) { return s.life <= 0.0f; }), slime.end());
    for (auto& p : parts)
    {
        p.x += p.vx * dt; p.y += p.vy * dt; p.life -= dt;
        if (p.kind == 1) { p.vx *= 0.9f; p.vy *= 0.9f; }
        else if (p.kind == 4) { p.vy = juce::jmin (p.vy + 40.0f * dt, 6.0f); p.vx = std::sin (p.life * 6.0f) * 10.0f; }
        else if (p.kind == 0 || p.kind == 3) p.vy += 30.0f * dt;
    }
    parts.erase (std::remove_if (parts.begin(), parts.end(), [] (const Part& p) { return p.life <= 0.0f; }), parts.end());
    if (rnd.nextFloat() < 0.15f)   // motes rising from the meadow
        parts.push_back ({ (float) rnd.nextInt (W), (float) (60 + rnd.nextInt (H - 60)), 0.0f, -5.0f - rnd.nextFloat() * 5.0f, 2.5f, 2.5f, rgb (0xffd9f9), 3 });
    for (auto& f : flies) { f.ph += dt * f.sp; f.x += std::cos (f.ph * 0.7f) * 6.0f * dt; f.y += std::sin (f.ph * 1.3f) * 4.0f * dt; }
}

void PolymorphPasture::render (sk::cantrip::Pix& px)
{
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) px.set (x, y, glade[(size_t) (y * W + x)]);
    const float t = (float) time;

    for (size_t k = 0; k < stars.size(); ++k)   // twinkling stars
    {
        const float tw = 0.5f + 0.5f * std::sin (t * (1.0f + (float) (k % 5) * 0.4f) + (float) k);
        if (tw > 0.25f) px.blend (stars[k].x, stars[k].y, juce::Colour (0xfffff4e0), tw);
    }
    const float glow = 0.6f + 0.4f * std::sin (t * 7.0f) * std::sin (t * 3.1f);   // the tower window flickers
    px.rect (10, 20, 2, 3, mix (rgb (0xb45309), rgb (0xfde047), glow));
    px.rect (10, 29, 2, 2, mix (rgb (0x7c2d12), rgb (0xfb923c), 1.0f - glow));

    for (int k = 0; k < 5; ++k)   // the moon on the pond
    {
        const int y = 104 + k * 2, w = 6 - k + (int) (std::sin (t * 2.0f + (float) k) * 1.5f);
        for (int i = -w / 2; i <= w / 2; ++i) px.blend (190 + i + (int) (std::sin (t * 1.3f + (float) k) * 1.5f), y, juce::Colour (0xfffff4e0), 0.55f - (float) k * 0.08f);
    }
    for (int k = 0; k < 14; ++k)   // the fairy ring breathes
    {
        const float a = (float) k / 14.0f * juce::MathConstants<float>::twoPi + t * 0.6f;
        px.blend (10 + (int) (std::cos (a) * 12.0f), 101 + (int) (std::sin (a) * 4.0f) - 2, juce::Colour (0xffff9ff0), 0.4f + 0.4f * std::sin (t * 3.0f + (float) k));
    }
    for (auto& s : slime) px.blend ((int) s.x, (int) s.y, juce::Colour (0xffd9f99d), juce::jmin (0.5f, s.life * 0.12f));

    // everyone, back to front (the wizard too)
    const int n = juce::jmax (0, shownCount);
    std::vector<int> order;
    for (int i = 0; i < n; ++i) order.push_back (i);
    order.push_back (-1);
    std::sort (order.begin(), order.end(), [this] (int a, int b)
    {
        const float ya = a < 0 ? (float) kWizY + 18.0f : critters[(size_t) a].y, yb = b < 0 ? (float) kWizY + 18.0f : critters[(size_t) b].y;
        return ya < yb;
    });
    const bool squeak = param (pSqueakMode) > 0.5f;
    for (int i : order)
    {
        if (i < 0)
        {
            px.blendRect (kWizX + 1, kWizY + 17, 12, 2, juce::Colour (0xff050208), 0.45f);
            if (chickenWizard > 0.0f)
            {
                // backfired on himself: a very cross chicken in a wizard's hat
                const int hop = (int) std::abs (std::sin (t * 9.0f) * 2.0f);
                px.spriteScaled (critterSpr[2][(int) (t * 6.0f) % 2], kWizX - 4, kWizY - 1 - hop, 2);
                px.sprite (hatSpr, kWizX + 6, kWizY - 5 - hop);
            }
            else
            {
                const bool casting = castAge < 0.6f || backfireAge < 0.4f;
                px.sprite (casting ? wizardCastSpr : wizardSpr, kWizX, kWizY - (wizardHappy > 0.0f ? (int) std::abs (std::sin (t * 10.0f) * 2.0f) : 0));
                const int ox = kWizX + (casting ? 11 : 10), oy = kWizY + (casting ? 1 : 7);
                const float pulse = 0.5f + 0.5f * std::sin (t * 4.0f);
                for (int j = -2; j <= 2; ++j) for (int k = -2; k <= 2; ++k)   // the orb glows
                    if (j * j + k * k <= 4 && (j || k)) px.blend (ox + k, oy + j, juce::Colour (0xffff9ff0), (casting ? 0.7f : 0.25f) * (0.6f + 0.4f * pulse));
            }
            continue;
        }
        const auto& c = critters[(size_t) i];
        const auto& set = critterSpr[(size_t) c.shown];
        const float alt = altitude (i);
        const bool moving = std::abs (c.vx) + std::abs (c.vy) > 0.3f;
        int frame = 0;
        switch (c.shown)
        {
            case 1: frame = c.hop > 0.0f ? 1 : 0; break;
            case 2: frame = moving ? (int) (c.phase * 6.0f) % 2 : (std::sin (c.phase * 9.0f + (float) i) > 0.55f ? 1 : 0); break;
            case 3: frame = (int) (c.phase * 1.2f) % 2; break;
            case 5: frame = (int) (c.phase * 8.0f) % 2; break;
            default: frame = moving ? (int) (c.phase * 5.0f) % 2 : 0; break;
        }
        const auto& s = set[(size_t) frame];
        const int bob = (int) (c.act * 3.0f * std::abs (std::sin (c.phase * 10.0f)));
        const int x = (int) c.x - s.w / 2, y = (int) (c.y - alt) - s.h - bob;
        const int sw = c.shown == 5 ? 6 : s.w - 2;
        px.blendRect ((int) c.x - sw / 2, (int) c.y - 1, sw, 2, juce::Colour (0xff050208), c.shown == 5 ? 0.25f : 0.4f);
        if (i == hover)   // a targeting glyph under the one you're pointing at
            for (int k = 0; k < 10; ++k)
            {
                const float a = (float) k / 10.0f * juce::MathConstants<float>::twoPi + t * 2.0f;
                px.set ((int) c.x + (int) (std::cos (a) * 8.0f), (int) c.y + (int) (std::sin (a) * 3.0f), rgb (k % 2 ? 0xff9ff0 : 0xffffff));
            }
        if (c.poof > 0.55f) {}   // hidden in the smoke
        else if (squeak && c.act > 0.2f) px.spriteSquash (s, x, y, 0.75f + 0.25f * std::abs (std::cos (c.phase * 14.0f)), c.flip);
        else px.sprite (s, x, y, c.flip);
        if (c.blink < 0.0f && c.poof <= 0.55f && c.shown != 3)   // blink
        {
            const int ex = c.flip ? x + s.w - 1 - (s.w - 3) : x + s.w - 3;
            px.set (ex, y + 3, px.get (ex - 1, y + 3).getARGB());
        }
        if (c.say > 0.0f && c.poof <= 0.55f)
        {
            const juce::String word = squeak ? "SQK" : kWords[c.shown];
            const int tw = word.length() * 6 + 1, bx = juce::jlimit (1, W - tw - 2, (int) c.x - tw / 2), by = y - 11 - (int) ((1.1f - c.say) * 3.0f);
            px.rect (bx - 1, by - 1, tw + 2, 9, rgb (0xfff7fb));
            px.set ((int) c.x, by + 8, rgb (0xfff7fb)); px.set ((int) c.x, by + 9, rgb (0xfff7fb));
            px.text (word, bx + 1, by, rgb (0x7e22ce), 0u);
        }
    }

    // the bolt
    if (castAge > 0.12f && castAge < 0.36f && juce::isPositiveAndBelow (castTarget, n))
    {
        const auto& c = critters[(size_t) castTarget];
        const int x0 = kWizX + 11, y0 = kWizY + 1, x1 = (int) c.x, y1 = (int) (c.y - 5.0f - altitude (castTarget));
        int px0 = x0, py0 = y0;
        for (int k = 1; k <= 8; ++k)
        {
            const int jx = k < 8 ? rnd.nextInt (7) - 3 : 0, jy = k < 8 ? rnd.nextInt (7) - 3 : 0;
            const int qx = x0 + (x1 - x0) * k / 8 + jx, qy = y0 + (y1 - y0) * k / 8 + jy;
            line (px, px0, py0 + 1, qx, qy + 1, rgb (0xc026d3));
            line (px, px0, py0, qx, qy, rgb (0xfff0ff));
            px0 = qx; py0 = qy;
        }
    }

    for (const auto& p : parts)
    {
        const float k = juce::jlimit (0.0f, 1.0f, p.life / p.max);
        const int x = (int) p.x, y = (int) p.y;
        switch (p.kind)
        {
            case 1:   // smoke puff, swelling as it fades
            {
                const int r = 1 + (int) ((1.0f - k) * 3.0f);
                for (int j = -r; j <= r; ++j) for (int i = -r; i <= r; ++i)
                    if (i * i + j * j <= r * r) px.blend (x + i, y + j, juce::Colour (p.c), 0.75f * k);
                break;
            }
            case 2:   // a note
                px.blend (x, y + 2, juce::Colour (p.c), k); px.blend (x + 1, y + 2, juce::Colour (p.c), k);
                px.blend (x + 1, y + 1, juce::Colour (p.c), k); px.blend (x + 1, y, juce::Colour (p.c), k); px.blend (x + 2, y, juce::Colour (p.c), k);
                break;
            case 3:   // sparkle
                px.blend (x, y, juce::Colour (p.c), k);
                if (k > 0.6f) { px.blend (x - 1, y, juce::Colour (p.c), k * 0.5f); px.blend (x + 1, y, juce::Colour (p.c), k * 0.5f); px.blend (x, y - 1, juce::Colour (p.c), k * 0.5f); px.blend (x, y + 1, juce::Colour (p.c), k * 0.5f); }
                break;
            case 4: px.set (x, y, p.c); px.set (x + 1, y, mix (p.c, 0xff9ca3af, 0.5f)); break;   // feather
            default: px.blend (x, y, juce::Colour (p.c), k); break;
        }
    }
    for (const auto& f : flies)   // fireflies
    {
        const float b = std::sin (f.ph * 2.0f);
        if (b > 0.0f)
        {
            px.blend ((int) f.x, (int) f.y, juce::Colour (0xfffef08a), b);
            px.blend ((int) f.x + 1, (int) f.y, juce::Colour (0xfffef08a), b * 0.3f); px.blend ((int) f.x - 1, (int) f.y, juce::Colour (0xfffef08a), b * 0.3f);
        }
    }
    if (backfireAge < 0.3f) px.blendRect (0, 0, W, H, juce::Colour (0xffffe4fa), 0.7f * (1.0f - backfireAge / 0.3f));
}

void PolymorphPasture::sceneDown (juce::Point<float> p, const juce::MouseEvent&)
{
    if (p.x >= (float) kWizX && p.x < (float) kWizX + 14.0f && p.y >= (float) kWizY - 2.0f && p.y < (float) kWizY + 19.0f)
    {
        wizardHappy = 0.8f;   // he likes the attention
        for (int k = 0; k < 14; ++k)
            parts.push_back ({ (float) kWizX + 11.0f, (float) kWizY + 6.0f, (rnd.nextFloat() - 0.5f) * 40.0f, -20.0f - rnd.nextFloat() * 40.0f, 0.8f, 0.8f, rgb (k % 2 ? 0xfde047 : 0xff9ff0), 3 });
        return;
    }
    if (inPond (p.x, p.y, 0.0f))
    {
        for (int k = 0; k < 16; ++k)
        {
            const float a = (float) k / 16.0f * juce::MathConstants<float>::twoPi;
            parts.push_back ({ p.x, p.y, std::cos (a) * 14.0f, std::sin (a) * 5.0f, 0.6f, 0.6f, rgb (0x93c5fd), 5 });
        }
        return;
    }
    const int i = critterAt (p);
    if (i < 0 || castAge < 0.5f) return;
    zapLocal (i);
    typed.postEvent (evZap, (float) i);
}

void PolymorphPasture::sceneMove (juce::Point<float> p)
{
    hover = critterAt (p);
    const bool wizard = p.x >= (float) kWizX && p.x < (float) kWizX + 14.0f && p.y >= (float) kWizY - 2.0f && p.y < (float) kWizY + 19.0f;
    setMouseCursor ((hover >= 0 || wizard) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

//==============================================================================
PolymorphEditor::PolymorphEditor (PolymorphProcessor& p)
    : Editor (p, { "POLYMORPH", sk::ui::Emblem::hat, "One flick of the wand, and your track gets shaped by the vocal formants and tape-sludges of the creatures grazing in the paddock. They sing along with your track. Click an animal and the apprentice ZAPS it into a new species. WAND BACKFIRE turns the whole flock at once (and, for a moment, the apprentice)." }),
      typed (p), pasture (p)
{
    setScene (pasture);
    bar (pMenagerie, "MENAGERIE");
    bar (pVocalize, "VOCALIZE");
    bar (pMutate, "MUTATE");

    button ("WAND BACKFIRE", [this] { typed.sendCommand (cmdBackfire); });

    setting (pDry, "Dry mix");
    setting (pSqueakMode, "Rubber Squeak");
    outputSettings();
}

void PolymorphEditor::footer (juce::String& left, juce::String& right)
{
    poly::Dsp::View v;
    if (typed.copyView (v))
    {
        left = "Pasture: " + juce::String (v.menagerie) + (v.menagerie == 1 ? " creature" : " creatures");
        right = "Zaps: " + juce::String (v.zaps) + " | Backfires: " + juce::String (v.backfires);
    }
}
