#include "BonecrawlEditor.h"

using namespace bcr;
using sk::cantrip::rgb;
namespace af = sk::affix;

namespace
{
    void crawlPalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff120d0b); P.edge = juce::Colour (0xff4f3a2c); P.gold = juce::Colour (0xffc9a25a);
        P.ink = juce::Colour (0xfff1e4d4); P.dim = juce::Colour (0xff9c8a78); P.well = juce::Colour (0xff080605);
        P.btn = juce::Colour (0xff3a2418); P.btnInk = juce::Colour (0xfff1e4d4);
    }
    const char* const kBaseNames[5] = { "Sword", "Ring", "Amulet", "Boots", "Helm" };
    uint32_t col (juce::Colour c) { return c.getARGB(); }
}

juce::String bcr::gearName (const Gear& g)
{
    if (g.type <= 0) return juce::String ("No ") + kSlotNames[juce::jlimit (0, 4, g.slot)];
    if (g.rarity >= 5)
    {
        static const char* const uniques[5] = { "Bonebreaker", "the Loop Eternal", "Heart of the Abyss", "Striders of the Void", "Crown of Silence" };
        return juce::String (kBaseNames[g.slot]) + " " + (g.slot == 0 ? "" : "of ") + uniques[g.slot];
    }
    juce::String s = juce::String (af::kPrefix[g.type]) + " " + kBaseNames[juce::jlimit (0, 4, g.slot)];
    if (g.rarity >= 3) s = s + " " + af::kSuffix[g.type];
    return s;
}

juce::String bcr::gearLine (const Gear& g)
{
    if (g.type <= 0) return "Empty";
    return juce::String (kRarityNames[g.rarity]) + " - " + af::describe (g.type, g.amount);
}

juce::AudioProcessorEditor* BonecrawlTraits::createEditor (sk::SkProcessorBase& p)
{
    crawlPalette();
    return sk::cantrip::makeEditor<BonecrawlEditor> (static_cast<BonecrawlProcessor&> (p));
}

//==============================================================================
Dungeon::Dungeon (BonecrawlProcessor& p, BonecrawlEditor& e) : Scene (p), typed (p), owner (e)
{
    using sk::cantrip::makeSprite;
    const std::map<char, uint32_t> kc {
        { 'H', rgb (0x9aa8ba) }, { 'h', rgb (0x647080) }, { 'v', rgb (0x4a0e0e) }, { 'r', rgb (0x9e1a1a) },
        { 'M', rgb (0x546270) }, { 'm', rgb (0x36404c) }, { 'd', rgb (0x1e242c) }, { 'k', rgb (0x121418) },
        { 'C', rgb (0x841616) }, { 'c', rgb (0x4a0c0c) }, { 'S', rgb (0xeef4ff) }, { 's', rgb (0xa8b8cc) },
        { 'w', rgb (0x5a6878) }, { 'B', rgb (0x8a1010) }, { 'b', rgb (0xcc2020) }, { 'g', rgb (0xb88e36) },
        { 'l', rgb (0x2c1f18) }
    };
    knight = makeSprite ({
        ".......hhhh.....",
        "......hHHHHh....",
        ".....hHHddHHh...",
        ".....hdvrvvdh.S.",
        ".....mddkkddm.Sb",
        ".....MmddddmM.Ss",
        "....mCCmmmmCCmSs",
        "...mCCCkddkCCCBS",
        "..mCCCCkddkCCCCB",
        "..mCCmmkggkmmCCw",
        "..mC..mkkkkm..Cl",
        "..mC..mkkkkm..Cl",
        "...C..mddddm..g.",
        "......mddddm....",
        "......mmmmmm....",
        "......dd..dd....",
        "......dd..dd....",
        ".....mmm..mmm...",
        ".....kkk..kkk..."
    }, kc);
    knightSwing = makeSprite ({
        ".......hhhh...........",
        "......hHHHHh..........",
        ".....hHHddHHh.........",
        ".....hdvrvvdh.........",
        ".....mddkkddm.........",
        ".....MmddddmM.........",
        "....mCCmmmmCCm........",
        "...mCCCkddkCCCB.......",
        "..mCCCCkddkCCCCB......",
        "..mCCmmkggkmmCCb.SSSSS",
        "..mC..mkkkkm..ClSbbbbb",
        "..mC..mkkkkm..ClSsbBbb",
        "...C..mddddm..g.Sssbb.",
        "......mddddm....Sssw..",
        "......mmmmmm.....ww...",
        "......dd..dd..........",
        "......dd..dd..........",
        ".....mmm..mmm.........",
        ".....kkk..kkk........."
    }, kc);
    const std::map<char, uint32_t> sc {
        { 'W', rgb (0xdad0b4) }, { 'w', rgb (0x968a74) }, { 'e', rgb (0x120c0a) }, { 'R', rgb (0xff2020) },
        { 'r', rgb (0xaa1414) }, { 'I', rgb (0x7e726a) }, { 'i', rgb (0x4e443c) }, { 'B', rgb (0x881212) },
        { 'b', rgb (0xcc2222) }, { 't', rgb (0x3a3228) }, { 'k', rgb (0x1c1612) }
    };
    skel = makeSprite ({
        "....wwWWww....",
        "...wWWWWWWw...",
        "...wWeRReWw...",
        "...wWWWWWWw...",
        "....wweeww....",
        ".I...wWWw.....",
        ".Ib.wWWWWw....",
        ".IbWWwttwWW.I.",
        ".IbwWwttwWWbI.",
        "..bwWttttWwbI.",
        "..i.wwttww.bI.",
        "....wW..Ww....",
        "....wW..Ww....",
        "....ww..ww....",
        "...wWW..WWw...",
        "...www..www...",
        "..wwkk..kkww.."
    }, sc);
    const std::map<char, uint32_t> dc {
        { 'H', rgb (0xe6d4b8) }, { 'h', rgb (0x544034) }, { 'R', rgb (0xa81c14) }, { 'r', rgb (0xdc2e24) },
        { 'D', rgb (0x4c0a0a) }, { 'Y', rgb (0xffe630) }, { 'y', rgb (0xff7a14) }, { 'C', rgb (0x5c5a62) },
        { 'c', rgb (0x8a1414) }, { 'B', rgb (0xcc2020) }, { 'f', rgb (0x1c0606) }, { 'k', rgb (0x1c1012) }
    };
    demon = makeSprite ({
        "...hh........hh...",
        "..hHHh......hHHh..",
        "...hHhRRRRRRhHh...",
        "C...hRYDRRDYRh...C",
        "Cc..RrrrrrrrrR..cC",
        "Ccb.RrfDffDfrR.bcC",
        ".CcbRRrDrrDrRRbcC.",
        "..cbRRRRRRRRRRbc..",
        "...DRRRRRRRRRRD...",
        "...DDDRRRRRRDDD...",
        "....DDRRRRRRDD....",
        "....DDDk..kDDD....",
        "....DDDk..kDDD....",
        "....kDDk..kDDk....",
        "...kkkk....kkkk...",
        "...DDDD....DDDD..."
    }, dc);
    const std::map<char, uint32_t> bc {
        { 'W', rgb (0xdcd2bc) }, { 'w', rgb (0x8e8270) }, { 'e', rgb (0x180c0c) },
        { 'B', rgb (0x460808) }, { 'b', rgb (0x7e1212) }, { 'r', rgb (0xbb1c1c) }
    };
    bones = makeSprite ({
        "....bbbbbbbb....",
        "..bbbWWbbbbbb...",
        ".bbwWWeWwbWWbbb.",
        "bbwWWWeWwWwwWbbb",
        "bbbbwWwwbWwwWbbb",
        ".bbbbbbbbbbbbbbb",
        "..bbBrbbbbBrbbb.",
        "...BBBBBBBBBBB.."
    }, bc);
    coin = makeSprite ({ ".GG.", "GgGG", "GGGg", ".GG." }, { { 'G', rgb (0xe8b84a) }, { 'g', rgb (0xfff6c0) } });
    potion = makeSprite ({ ".cc.", ".ww.", "wRRw", "RrRR", "RRRR", ".RR." }, { { 'c', rgb (0x8a5a32) }, { 'w', rgb (0xcfd8e0) }, { 'R', rgb (0xe83a2a) }, { 'r', rgb (0xff9a8a) } });
    bagSpr = makeSprite ({ "..bb..", ".bBBb.", "bBBBBb", "bBBBBb", ".bbbb." }, { { 'b', rgb (0x6a4a2a) }, { 'B', rgb (0x9a6e44) } });
    newFloor();
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
}

void Dungeon::load (const juce::String& s)
{
    juce::StringArray t;
    t.addTokens (s, ",", "");
    if (t.size() < 7) return;
    level = juce::jlimit (1, 999, t[0].getIntValue()); xp = juce::jmax (0, t[1].getIntValue()); gold = juce::jmax (0, t[2].getIntValue());
    floor = juce::jlimit (1, 9999, t[3].getIntValue()); potions = juce::jlimit (0, 5, t[4].getIntValue()); kills = juce::jmax (0, t[5].getIntValue());
    best = juce::jlimit (1, 9999, t[6].getIntValue());
    hp = (float) maxHp();
    if (t.size() >= 12 && t[7].getIntValue() > 0)
    {
        hasBag = true;
        bag.slot = juce::jlimit (0, kSlots - 1, t[8].getIntValue()); bag.type = juce::jlimit (0, af::kNumTypes - 1, t[9].getIntValue());
        bag.rarity = juce::jlimit (0, 5, t[10].getIntValue()); bag.amount = juce::jlimit (0.0f, 1.0f, t[11].getFloatValue());
        if (bag.type <= 0) hasBag = false;
    }
    newFloor();
}

juce::String Dungeon::save() const
{
    juce::String s;
    s << level << "," << xp << "," << gold << "," << floor << "," << potions << "," << kills << "," << best << ","
      << (hasBag ? 1 : 0) << "," << bag.slot << "," << bag.type << "," << bag.rarity << "," << juce::String (bag.amount, 3);
    return s;
}

void Dungeon::newFloor()
{
    enemies.clear(); drops.clear(); texts.clear();
    floorKills = 0; bossDone = (floor % 5) != 0; bossSpawned = false; stairsOpen = false; target = -1;
    hx = tx = 112.0f; hy = ty = 100.0f;
    spawnT = 1.5f;
    buildRoom();
}

void Dungeon::splatterBlood (float cx, float cy, int count, float spread, uint32_t col)
{
    const uint32_t bloodTones[4] = { rgb (0x3a0606), rgb (0x5c0c0c), rgb (0x8c1414), rgb (0xbe1c1c) };
    for (int k = 0; k < count; ++k)
    {
        const float ang = rnd.nextFloat() * 6.283185f;
        const float dist = std::pow (rnd.nextFloat(), 1.6f) * spread;
        const int px0 = (int) std::lround (cx + std::cos (ang) * dist);
        const int py0 = (int) std::lround (cy + std::sin (ang) * dist * 0.72f);
        if (px0 >= 4 && px0 < W - 4 && py0 >= 31 && py0 < H - 2)
        {
            const size_t idx = (size_t) (py0 * W + px0);
            const uint32_t bCol = col != 0 ? col : bloodTones[rnd.nextInt (4)];
            const juce::Colour bg (room[idx]);
            room[idx] = bg.interpolatedWith (juce::Colour (bCol), 0.78f).getARGB();
            if (rnd.nextFloat() < 0.35f && px0 + 1 < W - 4)
            {
                const size_t idx2 = (size_t) (py0 * W + px0 + 1);
                room[idx2] = juce::Colour (room[idx2]).interpolatedWith (juce::Colour (bloodTones[0]), 0.65f).getARGB();
            }
        }
    }
}

void Dungeon::buildRoom()
{
    room.assign ((size_t) (W * H), 0u);
    sconceLight.assign ((size_t) (W * H), 0.0f);
    juce::Random r (floor * 977 + 13);
    auto put = [this] (int x, int y, uint32_t c) { if (x >= 0 && y >= 0 && x < W && y < H) room[(size_t) (y * W + x)] = c; };

    // Dark Diablo Catacombs palette per band:
    // 0: Cathedral Crypts (cold weathered dark slate & ash)
    // 1: The Catacombs (decaying mossy tombstone, iron grates, and aged bones)
    // 2: The Depths of Hell (obsidian basalt, charred ash, and glowing volcanic fissures)
    const int band = ((floor - 1) / 5) % 3;
    const uint32_t stone[3][5] = {
        { 0x1f2329, 0x272c33, 0x1a1e24, 0x2e353d, 0x16191f },
        { 0x22262a, 0x1c2024, 0x2a2f35, 0x181a1e, 0x252a30 },
        { 0x261918, 0x331c1a, 0x1c1212, 0x3d201c, 0x180f0f }
    };
    const uint32_t brick[3][3] = {
        { 0x181a20, 0x22262e, 0x2c323c },
        { 0x1c1e22, 0x24282c, 0x2e3438 },
        { 0x1e1212, 0x2c1818, 0x3a2020 }
    };

    // Upper dark void / gothic vaulted roof
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < W; ++x)
            put (x, y, y < 3 ? rgb (0x07080a) : (r.nextBool() ? rgb (0x101317) : rgb (0x0b0d10)));

    // Weathered catacomb masonry wall with deep mortar grooves
    for (int y = 8; y < 30; ++y)
    {
        for (int x = 0; x < W; ++x)
        {
            const int row = (y - 8) / 4, off = (row % 2) * 6;
            const bool jy = (y - 8) % 4 == 0, jx = (x + off) % 12 == 0;
            const float n = r.nextFloat();
            uint32_t c = jy || jx ? rgb (0x0a0c0e) : rgb (brick[band][n < 0.3f ? 0 : n < 0.85f ? 1 : 2]);
            if (! jy && (x + off) % 12 == 1) c = rgb (brick[band][2] + 0x08080a);
            if (y > 26) c = n < 0.5f ? rgb (0x14161a) : rgb (0x0e1012);
            put (x, y, c);
        }
    }
    // Moss and necrotic grime seep down wall seams
    for (int k = 0; k < 25; ++k)
    {
        const int x = r.nextInt (W), y = 9 + r.nextInt (15);
        const uint32_t gr = band == 2 ? rgb (0x4a1810) : rgb (r.nextBool() ? 0x24321c : 0x1c2816);
        put (x, y, gr); put (x + 1, y + 1, gr);
    }
    for (int x = 0; x < W; ++x) put (x, 30, rgb (0x08090a));

    // Flagstone catacomb floor slabs
    int y0 = 31;
    while (y0 < H)
    {
        int x0 = 0;
        const int h = 7 + r.nextInt (5);
        while (x0 < W)
        {
            const int w = 9 + r.nextInt (11);
            const uint32_t base = rgb (stone[band][r.nextInt (5)]);
            for (int y = y0; y < y0 + h; ++y)
                for (int x = x0; x < x0 + w; ++x)
                    put (x, y, base);
            // Chiseled slab bevels
            for (int x = x0; x < x0 + w; ++x)
            {
                put (x, y0, juce::Colour (base).brighter (0.16f).getARGB());
                put (x, y0 + h - 1, juce::Colour (base).darker (0.6f).getARGB());
            }
            for (int y = y0; y < y0 + h; ++y)
            {
                put (x0, y, juce::Colour (base).brighter (0.10f).getARGB());
                put (x0 + w - 1, y, juce::Colour (base).darker (0.55f).getARGB());
            }
            x0 += w;
        }
        y0 += h;
    }

    // Hairline stone cracks and fissures
    for (int k = 0; k < 8; ++k)
    {
        int cx = 15 + r.nextInt (190), cy = 36 + r.nextInt (80);
        for (int i = 0; i < 6; ++i)
        {
            put (cx, cy, band == 2 ? rgb (0x5e1610) : rgb (0x0c0e12));
            cx += (r.nextInt (3) - 1); cy += (r.nextBool() ? 1 : 0);
        }
    }

    // Iron torture / drainage floor grates flush with catacomb floor
    for (int g = 0; g < 2; ++g)
    {
        const int gx = 36 + g * 128 + r.nextInt (16), gy = 56 + r.nextInt (44);
        for (int y = 0; y < 7; ++y)
            for (int x = 0; x < 12; ++x)
            {
                const bool bar = (x % 3 == 0) || (y == 0 || y == 6);
                put (gx + x, gy + y, bar ? rgb (0x4a4c52) : rgb (0x08090a));
            }
    }

    // Ancient dried blood pools and ritual stains baked into stone
    for (int k = 0; k < 4; ++k)
    {
        const int bx = 25 + r.nextInt (170), by = 45 + r.nextInt (65);
        const int rad = 3 + r.nextInt (4);
        for (int dy = -rad; dy <= rad; ++dy)
            for (int dx = -rad; dx <= rad; ++dx)
                if (dx * dx + dy * dy * 1.8f <= (float) (rad * rad) + r.nextFloat() * 2.0f)
                {
                    const size_t idx = (size_t) ((by + dy) * W + (bx + dx));
                    if (by + dy >= 32 && by + dy < H && bx + dx >= 0 && bx + dx < W)
                        room[idx] = juce::Colour (room[idx]).interpolatedWith (juce::Colour (rgb (0x480a0a)), 0.65f).getARGB();
                }
    }

    // Decaying bone fragments and shattered skulls in corners
    for (int k = 0; k < 5; ++k)
    {
        const int x = 16 + r.nextInt (190), y = 35 + r.nextInt (85);
        for (int i = 0; i < 4; ++i) put (x + i, y, rgb (0xbfb69e));
        put (x + 1, y - 1, rgb (0xbfb69e)); put (x + 2, y - 1, rgb (0x120c0a));
    }

    // Heavy Gothic carved pillars on left and right
    for (int px0 : { 2, 212 })
    {
        for (int y = 4; y < H; ++y)
            for (int x = 0; x < 10; ++x)
            {
                const bool rib = (x == 2 || x == 7);
                const uint32_t col = y % 12 == 0 ? rgb (0x14161a) : rib ? rgb (0x444a54) : (x < 3 ? rgb (0x363c44) : x > 6 ? rgb (0x1a1e22) : rgb (0x282e36));
                put (px0 + x, y, col);
            }
        // Corinthian / Gothic column capitals
        for (int x = -1; x < 11; ++x)
        {
            put (px0 + x, 3, rgb (0x48505c));
            put (px0 + x, 4, rgb (0x363c44));
        }
    }

    // Gothic pointed archway at back leading down into deeper dark
    for (int y = 10; y < 31; ++y)
        for (int x = 102; x < 122; ++x)
            put (x, y, rgb (0x040406));
    for (int y = 9; y < 31; ++y) { put (101, y, rgb (0x4a525e)); put (122, y, rgb (0x303640)); }
    for (int x = 101; x < 123; ++x) put (x, 9, rgb (0x4a525e));

    // Heavy iron sconces dripping black tallow with warm torchlight halo
    for (int sx : { 48, 176 })
    {
        put (sx - 2, 17, rgb (0x0e0e12)); put (sx + 2, 17, rgb (0x0e0e12));
        put (sx - 1, 16, rgb (0x3c3e44)); put (sx, 16, rgb (0x545860)); put (sx + 1, 16, rgb (0x3c3e44));
        put (sx, 17, rgb (0x222428)); put (sx, 18, rgb (0x121418));
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
            {
                const float d = std::hypot ((float) (x - sx), (float) (y - 14) * 1.25f) / 52.0f;
                sconceLight[(size_t) (y * W + x)] = juce::jmax (sconceLight[(size_t) (y * W + x)], 1.0f - d);
            }
    }
}

float Dungeon::damage() const
{
    const auto w = owner.equipped (0);
    return 5.0f + level * 1.6f + (w.type > 0 ? w.rarity * 3.0f + w.amount * 6.0f : 0.0f);
}
float Dungeon::armour() const
{
    const auto h = owner.equipped (4), a = owner.equipped (2);
    return juce::jmin (0.6f, (h.type > 0 ? 0.04f + h.rarity * 0.04f : 0.0f) + (a.type > 0 ? 0.03f + a.rarity * 0.03f : 0.0f) + level * 0.005f);
}
float Dungeon::speed() const { const auto b = owner.equipped (3); return 36.0f * (1.0f + (b.type > 0 ? 0.06f + b.rarity * 0.05f : 0.0f)); }

bcr::Gear Dungeon::rollGear (int minRarity)
{
    Gear g;
    g.slot = rnd.nextInt (kSlots);
    g.type = kFamily[g.slot][rnd.nextInt (4)];
    double odds[6] = { 55.0, 27.0, 12.0, 4.5, 1.3, 0.2 };
    const double shift = juce::jmin (40.0, (floor - 1) * 1.6);
    odds[0] -= shift; odds[1] += shift * 0.35; odds[2] += shift * 0.3; odds[3] += shift * 0.22; odds[4] += shift * 0.1; odds[5] += shift * 0.03;
    double total = 0; for (double o : odds) total += o;
    double x = rnd.nextDouble() * total;
    for (int i = 0; i < 6; ++i) { if (x < odds[i]) { g.rarity = i; break; } x -= odds[i]; }
    g.rarity = juce::jmax (g.rarity, minRarity);
    static const float lo[6] = { 0.15f, 0.2f, 0.3f, 0.4f, 0.55f, 0.7f }, hi[6] = { 0.35f, 0.45f, 0.6f, 0.75f, 0.9f, 1.0f };
    g.amount = lo[g.rarity] + (hi[g.rarity] - lo[g.rarity]) * rnd.nextFloat();
    g.seed = rnd.nextInt (1000);
    return g;
}

void Dungeon::spawn (bool fromOnset)
{
    const int cap = juce::jmin (10, 3 + floor / 2);
    int alive = 0;
    for (auto& e : enemies) if (e.dead < 0.0f) ++alive;
    if (alive >= cap) return;
    Enemy e;
    const int side = rnd.nextInt (3);
    e.x = side == 0 ? 4.0f : (side == 1 ? 210.0f : 104.0f + rnd.nextFloat() * 12.0f);
    e.y = side == 2 ? 26.0f : 50.0f + rnd.nextFloat() * 60.0f;
    const float m = mult();
    const bool bossTime = ! bossDone && ! bossSpawned && floorKills >= (6 + floor * 2) / 2;
    if (bossTime)
    {
        e.kind = 2; e.hp = e.maxHp = 260.0f * m; e.dmg = 11.0f * m; e.speed = 10.0f; e.x = 104.0f; e.y = 24.0f;
        bossSpawned = true;
        typed.postEvent (evRoar, 0.0f, 0.0f);
        say (80.0f, 40.0f, "A BOSS AWAKENS", rgb (0xff5a4a));
    }
    else if (floor >= 3 && rnd.nextFloat() < 0.25f) { e.kind = 1; e.hp = e.maxHp = 30.0f * m; e.dmg = 6.0f * m; e.speed = 12.0f; }
    else { e.kind = 0; e.hp = e.maxHp = 12.0f * m; e.dmg = 3.0f * m; e.speed = fromOnset ? 22.0f : 16.0f; }
    if (e.kind != 2 && rnd.nextFloat() < 0.08f) { e.elite = true; e.hp = e.maxHp = e.hp * 2.5f; e.dmg *= 1.4f; }
    e.cd = 1.0f;
    enemies.push_back (e);
}

void Dungeon::hitEnemy (Enemy& e, float dmg, bool crit)
{
    e.hp -= dmg;
    e.flash = 0.12f;
    typed.postEvent (evHit, crit ? 1.0f : 0.0f, pan (e.x));
    say (e.x + 4.0f, e.y - 4.0f, juce::String ((int) dmg), crit ? rgb (0xffd04a) : rgb (0xfff4e0));
    splatterBlood (e.x + (e.kind == 2 ? 14.0f : 7.0f), e.y + (e.kind == 2 ? 22.0f : 12.0f), crit ? 8 : 4, crit ? 12.0f : 7.0f);
    if (e.hp <= 0.0f) killEnemy (e);
}

void Dungeon::killEnemy (Enemy& e)
{
    e.dead = 0.0f;
    ++kills; ++floorKills;
    typed.postEvent (evDie, (float) e.kind, pan (e.x));
    splatterBlood (e.x + (e.kind == 2 ? 14.0f : 7.0f), e.y + (e.kind == 2 ? 22.0f : 12.0f),
                   e.kind == 2 ? 55 : (e.elite ? 28 : 16),
                   e.kind == 2 ? 28.0f : (e.elite ? 16.0f : 10.0f));
    const float m = mult();
    gainXp ((int) ((e.kind == 2 ? 80.0f : e.kind == 1 ? 10.0f : 4.0f) * m * (e.elite ? 3.0f : 1.0f)));
    if (rnd.nextFloat() < 0.85f || e.elite || e.kind == 2) drops.push_back ({ 0, e.x + 4.0f, e.y + 12.0f, 0.0f, (int) ((3 + rnd.nextInt (6)) * m * (e.elite ? 3 : 1)) });
    if (rnd.nextFloat() < (e.kind == 1 ? 0.25f : 0.14f)) drops.push_back ({ 1, e.x + 8.0f, e.y + 14.0f, 0.0f, 0 });
    if (e.kind == 2)
    {
        bossDone = true;
        for (int k = 0; k < 4; ++k) { Drop d { 2, e.x + k * 10.0f, e.y + 20.0f, 0.0f, 0 }; d.gear = rollGear (3); drops.push_back (d); }
        drops.push_back ({ 1, e.x + 20.0f, e.y + 28.0f, 0.0f, 0 });
    }
    else if (e.elite || rnd.nextFloat() < (e.kind == 1 ? 0.5f : 0.32f))
    {
        Drop d { 2, e.x + 2.0f, e.y + 10.0f, 0.0f, 0 };
        d.gear = rollGear (e.elite ? 2 : (e.kind == 1 ? 1 : 0));
        drops.push_back (d);
    }
}

void Dungeon::gainXp (int n)
{
    xp += n;
    while (xp >= xpNeed())
    {
        xp -= xpNeed();
        ++level;
        hp = (float) maxHp();
        typed.postEvent (evLevel, 0.0f, 0.0f);
        say (hx - 10.0f, hy - 20.0f, "LEVEL UP!", rgb (0xffd04a));
    }
}

void Dungeon::heroDies()
{
    diedT = 2.5f;
    splatterBlood (hx + 8.0f, hy + 14.0f, 40, 20.0f, rgb (0x8b0000));
    gold = (int) (gold * 0.75f);
    floor = juce::jmax (1, floor - 1);
    hp = (float) maxHp();
    newFloor();
}

void Dungeon::drinkPotion()
{
    if (potions <= 0 || hp >= maxHp()) return;
    --potions;
    hp = juce::jmin ((float) maxHp(), hp + maxHp() * 0.5f);
    typed.postEvent (evPotion, 0.0f, 0.0f);
    say (hx, hy - 16.0f, "+HP", rgb (0xff8a7a));
}

int Dungeon::enemyAt (juce::Point<float> p) const
{
    int best = -1;
    float bd = 14.0f;
    for (int i = 0; i < (int) enemies.size(); ++i)
    {
        const auto& e = enemies[(size_t) i];
        if (e.dead >= 0.0f) continue;
        const float sz = e.kind == 2 ? 2.0f : 1.0f;
        const float d = std::hypot (p.x - (e.x + 7.0f * sz), p.y - (e.y + 9.0f * sz));
        if (d < bd * sz) { bd = d / sz; best = i; }
    }
    return best;
}

void Dungeon::update (float dt)
{
    typed.copyView (view);
    if (lastOnsets < 0) lastOnsets = view.onsets;
    for (auto& t : texts) { t.t -= dt; t.y -= 12.0f * dt; }
    texts.erase (std::remove_if (texts.begin(), texts.end(), [] (const Text& t) { return t.t <= 0.0f; }), texts.end());
    diedT = juce::jmax (0.0f, diedT - dt);
    swingT = juce::jmax (0.0f, swingT - dt);
    whirlT = juce::jmax (0.0f, whirlT - dt);
    hurtT = juce::jmax (0.0f, hurtT - dt);
    if (resting()) { hp = juce::jmin ((float) maxHp(), hp + maxHp() * 0.25f * dt); lastOnsets = view.onsets; return; }
    if (diedT > 0.0f) return;

    atkCd -= dt; whirlCd -= dt;
    // the track brings them: louder, more; every hit, a skeleton
    spawnT -= dt * (0.35f + 2.2f * view.inLevel);
    const bool canSpawn = ! stairsOpen;
    if (canSpawn && spawnT <= 0.0f) { spawn (false); spawnT = juce::jmax (0.8f, 3.2f - floor * 0.12f); }
    if (canSpawn && view.onsets != lastOnsets && rnd.nextFloat() < 0.35f) spawn (true);
    lastOnsets = view.onsets;

    // ---- Diablo 2 Auto-battler Hero AI ----
    // 1. Auto-potion belt: when under 38% HP and carrying potions
    if (hp < maxHp() * 0.38f && potions > 0)
        drinkPotion();

    // 2. Auto-Whirlwind: when 3+ monsters surround hero
    if (whirlCd <= 0.0f)
    {
        int nearbyCount = 0;
        for (const auto& en : enemies)
            if (en.dead < 0.0f && std::hypot (en.x + 7.0f - (hx + 8.0f), en.y + 9.0f - (hy + 10.0f)) < 30.0f)
                ++nearbyCount;
        if (nearbyCount >= 3)
        {
            whirlCd = 5.0f;
            whirlT = 0.5f;
            typed.postEvent (evWhirl, 0.0f, 0.0f);
            for (auto& en : enemies)
                if (en.dead < 0.0f && std::hypot (en.x + 7.0f - (hx + 8.0f), en.y + 9.0f - (hy + 10.0f)) < (en.kind == 2 ? 38.0f : 28.0f))
                    hitEnemy (en, damage() * 1.5f, false);
        }
    }

    // 3. Target acquisition: lock on nearest alive enemy
    if (target < 0 || target >= (int) enemies.size() || enemies[(size_t) target].dead >= 0.0f)
    {
        float minD = 9999.0f;
        int bestEnemy = -1;
        for (int i = 0; i < (int) enemies.size(); ++i)
        {
            if (enemies[(size_t) i].dead < 0.0f)
            {
                const float d = std::hypot (enemies[(size_t) i].x - hx, enemies[(size_t) i].y - hy);
                if (d < minD) { minD = d; bestEnemy = i; }
            }
        }
        target = bestEnemy;
    }

    if (target >= 0 && target < (int) enemies.size() && enemies[(size_t) target].dead < 0.0f)
    {
        auto& e = enemies[(size_t) target];
        const float sz = e.kind == 2 ? 2.0f : 1.0f;
        tx = e.x + 7.0f * sz - 8.0f;
        ty = e.y + 9.0f * sz - 10.0f;
        if (std::hypot (tx - hx, ty - hy) < 14.0f * sz)
        {
            tx = hx; ty = hy;
            if (atkCd <= 0.0f)
            {
                atkCd = 0.45f;
                swingT = 0.18f;
                facingLeft = e.x < hx;
                typed.postEvent (evSwing, 0.0f, pan (hx));
                const bool crit = rnd.nextFloat() < 0.15f;
                hitEnemy (e, damage() * (crit ? 2.0f : 1.0f) * (0.85f + 0.3f * rnd.nextFloat()), crit);
            }
        }
    }
    else
    {
        target = -1;
        // When floor is clear, march to stairs or pick up drops
        if (stairsOpen)
        {
            tx = 104.0f; ty = 24.0f;
        }
        else if (! drops.empty())
        {
            float minDropD = 9999.0f;
            float bdx = hx, bdy = hy;
            for (const auto& dr : drops)
            {
                if (dr.t >= 0.0f)
                {
                    const float d = std::hypot (dr.x - hx, dr.y - hy);
                    if (d < minDropD) { minDropD = d; bdx = dr.x - 8.0f; bdy = dr.y - 12.0f; }
                }
            }
            if (minDropD < 9990.0f) { tx = bdx; ty = bdy; }
        }
    }
    const float dx = tx - hx, dy = ty - hy, d = std::hypot (dx, dy);
    if (d > 1.0f) { const float s = juce::jmin (d, speed() * dt); hx += dx / d * s; hy += dy / d * s; facingLeft = dx < 0.0f; }
    hx = juce::jlimit (12.0f, 196.0f, hx); hy = juce::jlimit (22.0f, 104.0f, hy);

    // the monsters
    for (auto& e : enemies)
    {
        if (e.dead >= 0.0f) { e.dead += dt; continue; }
        e.flash = juce::jmax (0.0f, e.flash - dt);
        const float sz = e.kind == 2 ? 2.0f : 1.0f;
        const float ex = hx + 8.0f - (e.x + 7.0f * sz), ey = hy + 10.0f - (e.y + 9.0f * sz), ed = std::hypot (ex, ey);
        if (ed > 10.0f * sz) { e.x += ex / ed * e.speed * dt; e.y += ey / ed * e.speed * dt; }
        else
        {
            e.cd -= dt;
            if (e.cd <= 0.0f)
            {
                e.cd = e.kind == 2 ? 1.6f : 1.2f;
                const float dmg = e.dmg * (1.0f - armour());
                hp -= dmg; hurtT = 0.2f;
                typed.postEvent (evHurt, 0.0f, pan (hx));
                say (hx + 4.0f, hy - 6.0f, "-" + juce::String ((int) dmg), rgb (0xff5a4a));
                if (hp <= 0.0f) { heroDies(); return; }
            }
        }
    }
    // clear away the long dead, keeping the target on the same monster
    if (target >= 0)
    {
        int shift = 0;
        for (int i = 0; i < (int) enemies.size(); ++i)
            if (enemies[(size_t) i].dead > 2.5f) { if (i < target) ++shift; else if (i == target) { target = -1; break; } }
        if (target >= 0) target -= shift;
    }
    enemies.erase (std::remove_if (enemies.begin(), enemies.end(), [] (const Enemy& e) { return e.dead > 2.5f; }), enemies.end());
    if (target >= (int) enemies.size()) target = -1;

    // pick things up
    for (auto& dr : drops)
    {
        dr.t += dt;
        if (std::hypot (dr.x - (hx + 8.0f), dr.y - (hy + 16.0f)) > 12.0f || dr.t < 0.3f) continue;
        if (dr.kind == 0) { gold += dr.value; typed.postEvent (evCoin, 0.0f, pan (dr.x)); say (dr.x, dr.y - 6.0f, "+" + juce::String (dr.value), rgb (0xe8b84a)); dr.t = -99.0f; }
        else if (dr.kind == 1) { if (potions < 5) { ++potions; dr.t = -99.0f; typed.postEvent (evCoin, 0.0f, pan (dr.x)); } }
        else if (! hasBag)
        {
            hasBag = true; bag = dr.gear; dr.t = -99.0f;
            typed.postEvent (evLoot, (float) bag.rarity, pan (dr.x));
            say (dr.x - 20.0f, dr.y - 10.0f, juce::String (kRarityNames[bag.rarity]).toUpperCase(), col (af::rarityColour (bag.rarity)));
        }
    }
    drops.erase (std::remove_if (drops.begin(), drops.end(), [] (const Drop& d) { return d.t < -1.0f; }), drops.end());

    // the stairs
    if (! stairsOpen && floorKills >= 6 + floor * 2 && bossDone) { stairsOpen = true; say (90.0f, 36.0f, "STAIRS!", rgb (0xfff4c0)); }
    if (stairsOpen && std::hypot (hx + 8.0f - 112.0f, hy - 24.0f) < 12.0f)
    {
        ++floor; best = juce::jmax (best, floor);
        typed.postEvent (evStairs, 0.0f, 0.0f);
        newFloor();
        say (80.0f, 60.0f, "DEPTH " + juce::String (floor), rgb (0xfff4c0));
    }
}

void Dungeon::render (sk::cantrip::Pix& px)
{
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) px.set (x, y, room[(size_t) (y * W + x)]);
    const float t = (float) time;
    if (stairsOpen)
        for (int k = 0; k < 6; ++k) px.rect (104 + k, 14 + k * 3, 16 - k * 2, 3, rgb (0x5e4e40 - (uint32_t) k * 0x080706));

    // drops
    for (auto& d : drops)
    {
        if (d.kind == 0) px.sprite (coin, (int) d.x - 3, (int) d.y - 3);
        else if (d.kind == 1) px.sprite (potion, (int) d.x - 3, (int) d.y - 6);
        else
        {
            const auto c = af::rarityColour (d.gear.rarity);
            for (int y = 0; y < (int) d.y - 4; ++y) px.blendRect ((int) d.x - 1, y, 3, 1, c, 0.04f + 0.18f * (float) y / d.y);
            px.sprite (bagSpr, (int) d.x - 4, (int) d.y - 6);
        }
    }

    // monsters and the hero, back to front
    struct Thing { float y; int idx; };
    std::vector<Thing> order;
    for (int i = 0; i < (int) enemies.size(); ++i) order.push_back ({ enemies[(size_t) i].y + (enemies[(size_t) i].kind == 2 ? 30.0f : 15.0f), i });
    order.push_back ({ hy + 18.0f, -1 });
    std::sort (order.begin(), order.end(), [] (const Thing& a, const Thing& b) { return a.y < b.y; });
    for (auto& o : order)
    {
        if (o.idx < 0)
        {
            px.blendRect ((int) hx + 3, (int) hy + 19, 12, 2, juce::Colours::black, 0.4f);
            const auto& s = swingT > 0.0f ? knightSwing : knight;
            px.sprite (s, (int) hx - (facingLeft && swingT > 0.0f ? 6 : 0), (int) hy, facingLeft, hurtT > 0.0f ? rgb (0xff8a7a) : 0u);
            if (whirlT > 0.0f)
            {
                for (int k = 0; k < 20; ++k)
                {
                    const float a = k * 0.314f + t * 24.0f;
                    px.set ((int) (hx + 8 + std::cos (a) * 19.0f), (int) (hy + 12 + std::sin (a) * 10.0f), k % 2 ? rgb (0xeef4ff) : rgb (0xcc2020));
                    px.set ((int) (hx + 8 + std::cos (a) * 14.0f), (int) (hy + 12 + std::sin (a) * 7.0f), rgb (0x881010));
                }
            }
            continue;
        }
        const auto& e = enemies[(size_t) o.idx];
        const int ex = (int) e.x, ey = (int) e.y;
        if (e.dead >= 0.0f)
        {
            if (e.kind == 2)
                px.spriteScaled (bones, ex - 6, ey + 20, 2, false, rgb (0x600a0a));
            else if (e.kind == 1)
                px.sprite (bones, ex, ey + 11, false, rgb (0x801010));
            else
                px.sprite (bones, ex, ey + 11);
            continue;
        }
        const uint32_t tint = e.flash > 0.0f ? rgb (0xffffff) : 0u;
        const bool left = e.x > hx;
        if (e.kind == 0) { px.blendRect (ex + 2, ey + 17, 10, 2, juce::Colours::black, 0.4f); px.sprite (skel, ex, ey + (int) std::sin (t * 8.0f + ex), left, tint); }
        else if (e.kind == 1) { px.blendRect (ex + 4, ey + 15, 12, 2, juce::Colours::black, 0.45f); px.sprite (demon, ex, ey + (int) (std::sin (t * 5.0f + ex) * 1.5f), left, tint); }
        else { px.blendRect (ex + 6, ey + 30, 26, 3, juce::Colours::black, 0.55f); px.spriteScaled (demon, ex, ey, 2, left, tint); }
        if (e.elite) px.text ("ELITE", ex - 2, ey - 9, rgb (0xe8b84a));
        if (e.hp < e.maxHp && e.kind != 2)
        {
            px.rect (ex, ey - 3, 14, 2, rgb (0x1e0808));
            px.rect (ex, ey - 3, (int) (14 * e.hp / e.maxHp), 2, rgb (0xd8241e));
        }
    }

    // embers drifting from demons
    for (auto& e : enemies)
        if (e.kind >= 1 && e.dead < 0.0f)
            for (int k = 0; k < 3; ++k) px.set ((int) e.x + 4 + (k * 5 + (int) (t * 7)) % 12, (int) e.y + 12 - (int) std::fmod (t * 14.0f + k * 4.0f, 14.0f), k % 2 ? rgb (0xff7a2a) : rgb (0xffd04a));

    // floating numbers
    for (auto& tx0 : texts) px.text (tx0.s, (int) tx0.x, (int) tx0.y, tx0.c);

    // light: the hero's, the torches', darkness elsewhere
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const float dh = std::hypot ((float) x - (hx + 8.0f), ((float) y - (hy + 12.0f)) * 1.25f) / 72.0f;
            float L = juce::jmax (1.0f - dh, sconceLight[(size_t) (y * W + x)] * (0.88f + 0.12f * std::sin (t * 9.0f + (x > 112 ? 1.0f : 0.0f))));
            for (auto& d : drops) if (d.kind == 2) L = juce::jmax (L, 0.6f - std::hypot ((float) x - d.x, (float) y - d.y) / 22.0f);
            const float edgeDist = std::hypot ((float) (x - W / 2) / (W * 0.52f), (float) (y - H / 2) / (H * 0.52f));
            const float vignette = juce::jlimit (0.0f, 0.4f, (edgeDist - 0.72f) * 0.75f);
            const float a = juce::jlimit (0.0f, 0.88f, 0.82f - L * 1.22f + vignette);
            if (a > 0.02f) px.shade (x, y, a);
        }
    for (int sx : { 48, 176 })   // the flames over the darkness
    {
        const int f = (int) (t * 12.0f + sx) % 3;
        px.rect (sx - 1, 11 - f, 3, 4 + f, rgb (0xd84014));
        px.rect (sx, 12 - f, 1, 3 + f, rgb (0xff8a24));
        px.set (sx, 14, rgb (0xffea78));
        const int emberY = 10 - (int) std::fmod (t * 16.0f + sx, 12.0f);
        px.set (sx + (int) std::sin (t * 8.0f) * 2, emberY, rgb (0xff9e24));
    }

    // Diablo 2 style Life and Mana globes with gothic claws and fluid reflection
    auto orb = [&] (int cx, int cy, float fill, uint32_t c1, uint32_t c2, const juce::String& lbl)
    {
        for (int y = -11; y <= 11; ++y)
            for (int x = -11; x <= 11; ++x)
            {
                if (x * x + y * y > 121) continue;
                const float wave = 0.6f * std::sin (x * 0.5f + t * 4.0f);
                const bool lit = y > 11 - 22.0f * fill + wave;
                px.set (cx + x, cy + y, lit ? (x < -2 ? c1 : c2) : rgb (0x0e0907));
            }
        // Gothic golden filigree prongs & rim
        for (int a = 0; a < 48; ++a) px.set (cx + (int) std::lround (std::cos (a * 0.131f) * 12.0f), cy + (int) std::lround (std::sin (a * 0.131f) * 12.0f), rgb (0xd9a441));
        px.rect (cx - 8, cy + 10, 16, 2, rgb (0x8a6428));
        px.rect (cx - 4, cy + 12, 8, 2, rgb (0x5a3e18));
        // Glass specular arc
        px.rect (cx - 7, cy - 7, 3, 2, rgb (0xffffff));
        px.rect (cx - 5, cy - 5, 2, 2, rgb (0xffeedd));
        if (lbl.isNotEmpty()) px.text (lbl, cx - (lbl.length() * 6) / 2, cy - 3, rgb (0xffffff));
    };
    orb (14, H - 14, juce::jlimit (0.0f, 1.0f, hp / (float) maxHp()), rgb (0xe83a2a), rgb (0x8a120c), juce::String ((int) hp));
    orb (W - 14, H - 14, juce::jlimit (0.0f, 1.0f, 1.0f - whirlCd / 5.0f), rgb (0x3a7aff), rgb (0x122e8a), whirlCd <= 0.0f ? "WW" : "");
    px.text ("DEPTH " + juce::String (floor), 16, 34, rgb (0xc9a25a));
    // the boss's health
    for (auto& e : enemies)
        if (e.kind == 2 && e.dead < 0.0f)
        {
            px.rect (52, 3, 120, 4, rgb (0x2a0808));
            px.rect (52, 3, (int) (120 * e.hp / e.maxHp), 4, rgb (0xd8302a));
            px.text ("THE PIT LORD", 76, 9, rgb (0xff8a7a));
        }
    if (resting())
    {
        px.blendRect (0, 0, W, H, juce::Colour (0xff050302), 0.55f);
        // the fire
        const int cx = 112, cy = 112, f = (int) (t * 10.0f) % 3;
        px.rect (cx - 8, cy + 6, 16, 3, rgb (0x5a3a22));
        px.rect (cx - 4, cy - 2 - f, 8, 8 + f, rgb (0xe8601e)); px.rect (cx - 2, cy - f, 4, 6 + f, rgb (0xffd04a)); px.rect (cx - 1, cy + 2, 2, 3, rgb (0xfff2a8));
        px.text ("CAMP", W / 2 - 12, 38, rgb (0xfff4c0));
        // the merchant's potions, the gambler's chest, the anvil
        static const char* names[3] = { "POTION", "GAMBLE", "UPGRADE" };
        const int prices[3] = { potionPrice(), gamblePrice(), -1 };
        for (int i = 0; i < 3; ++i)
        {
            const auto r = stall (i);
            const int x = (int) r.getX(), y = (int) r.getY(), w = (int) r.getWidth(), h = (int) r.getHeight();
            px.rect (x, y, w, h, rgb (0x2a1e16));
            px.rect (x, y, w, 1, rgb (0xc9a25a)); px.rect (x, y + h - 1, w, 1, rgb (0x6a5232));
            px.rect (x, y, 1, h, rgb (0x6a5232)); px.rect (x + w - 1, y, 1, h, rgb (0x6a5232));
            const int ix = x + w / 2, iy = y + 16;
            if (i == 0) { px.sprite (potion, ix - 6, iy - 6); px.sprite (potion, ix + 1, iy - 6); }
            else if (i == 1)
            {
                px.rect (ix - 8, iy - 4, 16, 9, rgb (0x7a5232)); px.rect (ix - 8, iy - 6, 16, 3, rgb (0xa8743e));
                px.rect (ix - 1, iy - 3, 2, 3, rgb (0xe8b84a));
                if ((int) (t * 3.0f) % 2) px.set (ix + 6, iy - 8, rgb (0xfff4c0));
            }
            else
            {
                px.rect (ix - 9, iy - 4, 18, 3, rgb (0x8a929c)); px.rect (ix - 5, iy - 1, 10, 2, rgb (0x5a626c)); px.rect (ix - 3, iy + 1, 6, 4, rgb (0x5a626c));
                px.rect (ix - 7, iy + 5, 14, 2, rgb (0x3a4048));
            }
            px.text (names[i], x + (w - (int) std::strlen (names[i]) * 6) / 2, y + 27, rgb (0xfff4c0));
            const juce::String price = prices[i] >= 0 ? juce::String (prices[i]) + "G" : juce::String ("PICK");
            px.text (price, x + (w - price.length() * 6) / 2, y + 35, gold >= prices[i] ? rgb (0xe8b84a) : rgb (0x8a6a5a));
        }
        px.text ("CLICK A STALL - THE FIRE HEALS YOU", W / 2 - 99, 22, rgb (0xd8c8b0));
    }
    if (diedT > 0.0f)
    {
        px.blendRect (0, 0, W, H, juce::Colour (0xff200000), 0.6f);
        px.text ("YOU DIED", W / 2 - 24, 54, rgb (0xff4a3a));
        px.text ("LOST SOME GOLD - BACK ONE FLOOR", W / 2 - 93, 66, rgb (0xd8b0a0));
    }
}

void Dungeon::sceneDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    if (diedT > 0.0f) return;
    if (resting()) { campClick (p); return; }
    if (e.mods.isPopupMenu())
    {
        if (whirlCd > 0.0f) return;
        whirlCd = 6.0f; whirlT = 0.5f;
        typed.postEvent (evWhirl, 0.0f, 0.0f);
        for (auto& en : enemies)
            if (en.dead < 0.0f && std::hypot (en.x + 7.0f - (hx + 8.0f), en.y + 9.0f - (hy + 10.0f)) < (en.kind == 2 ? 34.0f : 26.0f))
                hitEnemy (en, damage() * 1.5f, false);
        return;
    }
    const int i = enemyAt (p);
    if (i >= 0) { target = i; return; }
    target = -1;
    tx = p.x - 8.0f; ty = p.y - 16.0f;
}

void Dungeon::sceneMove (juce::Point<float> p)
{
    if (resting())
    {
        bool over = false;
        for (int i = 0; i < 3; ++i) over = over || stall (i).contains (p);
        setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        return;
    }
    setMouseCursor (enemyAt (p) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::CrosshairCursor);
}

bool Dungeon::canCamp() const
{
    for (auto& e : enemies) if (e.dead < 0.0f) return false;
    return diedT <= 0.0f;
}

void Dungeon::toggleCamp()
{
    if (camping) { camping = false; spawnT = 2.0f; say (80.0f, 60.0f, "BACK TO THE FIGHT", rgb (0xfff4c0)); return; }
    if (! canCamp()) { say (hx - 30.0f, hy - 18.0f, "MONSTERS NEARBY!", rgb (0xff5a4a)); return; }
    camping = true;
    target = -1;
}

void Dungeon::campClick (juce::Point<float> p)
{
    if (stall (0).contains (p))
    {
        if (potions >= 5) { say (40.0f, 50.0f, "YOU CARRY 5 ALREADY", rgb (0xd8c8b0)); return; }
        if (gold < potionPrice()) { say (40.0f, 50.0f, "NOT ENOUGH GOLD", rgb (0xff5a4a)); return; }
        gold -= potionPrice(); ++potions;
        typed.postEvent (bcr::evCoin, 0.0f, pan (p.x));
        say (p.x - 6.0f, p.y - 10.0f, "+1 POTION", rgb (0xff8a7a));
    }
    else if (stall (1).contains (p))
    {
        if (hasBag) { say (90.0f, 50.0f, "YOUR BAG IS FULL", rgb (0xd8c8b0)); return; }
        if (gold < gamblePrice()) { say (90.0f, 50.0f, "NOT ENOUGH GOLD", rgb (0xff5a4a)); return; }
        gold -= gamblePrice();
        bag = rollGear (rnd.nextFloat() < 0.35f ? 2 : 1);
        hasBag = true;
        typed.postEvent (bcr::evLoot, (float) bag.rarity, pan (p.x));
        say (p.x - 20.0f, p.y - 10.0f, juce::String (kRarityNames[bag.rarity]).toUpperCase(), col (af::rarityColour (bag.rarity)));
    }
    else if (stall (2).contains (p)) upgradeMenu();
    owner.saveRun();
}

// The anvil: raise one equipped piece a rarity (and its strength with it).
void Dungeon::upgradeMenu()
{
    juce::PopupMenu m;
    bool any = false;
    for (int s = 0; s < kSlots; ++s)
    {
        const auto g = owner.equipped (s);
        if (g.type <= 0 || g.rarity >= 5) continue;
        const int cost = upgradePrice (g.rarity);
        m.addItem (s + 1, juce::String (kSlotNames[s]) + ": " + bcr::gearName (g) + " -> " + kRarityNames[g.rarity + 1] + " (" + juce::String (cost) + " gold)", gold >= cost);
        any = true;
    }
    if (! any) { say (150.0f, 50.0f, "NOTHING TO UPGRADE", rgb (0xd8c8b0)); return; }
    m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<Dungeon> (this)] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto g = safe->owner.equipped (r - 1);
        const int cost = safe->upgradePrice (g.rarity);
        if (g.type <= 0 || g.rarity >= 5 || safe->gold < cost) return;
        static const float lo[6] = { 0.15f, 0.2f, 0.3f, 0.4f, 0.55f, 0.7f }, hi[6] = { 0.35f, 0.45f, 0.6f, 0.75f, 0.9f, 1.0f };
        safe->gold -= cost;
        ++g.rarity;
        g.amount = juce::jlimit (lo[g.rarity], hi[g.rarity], juce::jmax (g.amount, lo[g.rarity] + (hi[g.rarity] - lo[g.rarity]) * 0.5f));
        safe->owner.equip (g);
        safe->typed.postEvent (bcr::evLevel, 0.0f, 0.0f);
        safe->say (150.0f, 50.0f, "UPGRADED!", rgb (0xffd04a));
        safe->owner.saveRun();
    });
}

//==============================================================================
GearRow::GearRow (BonecrawlEditor& e) : owner (e)
{
    using sk::cantrip::makeSprite;
    const std::map<char, uint32_t> ip { { 'G', rgb (0xfff0a0) }, { 'g', rgb (0xe8b84a) }, { 'S', rgb (0xdfe6ee) }, { 's', rgb (0x9aa6b2) }, { 'B', rgb (0x6aa8ff) },
                                        { 'b', rgb (0x2a5ad0) }, { 'L', rgb (0x8a5a32) }, { 'l', rgb (0x5a3a22) }, { 'e', rgb (0x1a0f0a) } };
    icons[0] = makeSprite ({ "......SS", ".....SSs", "....SSs.", "g..SSs..", "ggSSs...", ".gSs....", "gLgg....", "LL......" }, ip);
    icons[1] = makeSprite ({ "..BB..", ".gBBg.", "gg..gg", "g....g", "gg..gg", ".gggg." }, ip);
    icons[2] = makeSprite ({ "g.....g", ".g...g.", "..g.g..", "...g...", "..bBb..", "..bBb..", "...b..." }, ip);
    icons[3] = makeSprite ({ ".LLL..", ".LlL..", ".LlL..", ".LlLL.", ".LllLL", ".LLLLL" }, ip);
    icons[4] = makeSprite ({ ".SSSSS.", "SSSSSSS", "SseeesS", "SSSSSSS", "Ss.e.sS", "S..e..S" }, ip);
}

int GearRow::slotAt (int x) const { return x < 0 ? -1 : x / 27; }

void GearRow::paint (juce::Graphics& g)
{
    const auto& P = sk::cantrip::pal();
    for (int s = 0; s <= kSlots; ++s)
    {
        const juce::Rectangle<int> r (s * 27 + (s == kSlots ? 10 : 0), 0, 24, 22);
        g.setColour (P.well); g.fillRect (r);
        const bool isBag = s == kSlots;
        const auto gear = isBag ? owner.dungeon.bag : owner.equipped (s);
        const bool has = isBag ? owner.dungeon.hasBag : gear.type > 0;
        g.setColour (has ? af::rarityColour (gear.rarity) : P.edge);
        g.drawRect (r, has && gear.rarity >= 3 ? 2 : 1);
        if (has)
        {
            const auto& ic = icons[(size_t) juce::jlimit (0, 4, isBag ? gear.slot : s)];
            sk::cantrip::drawSprite (g, ic, r.getCentreX() - ic.w, r.getCentreY() - ic.h, 2);
        }
        else if (! isBag)
        {
            g.setColour (P.edge.withAlpha (0.6f));
            g.fillRect (r.reduced (8));
        }
        if (isBag && has && (int) (juce::Time::getMillisecondCounter() / 400) % 2) { g.setColour (P.gold); g.drawRect (r.expanded (2), 1); }
    }
    sk::cantrip::drawText (g, "BAG", kSlots * 27 + 38, 4, 2, owner.dungeon.hasBag ? P.gold : P.dim);
}

void GearRow::mouseMove (const juce::MouseEvent& e)
{
    int s = slotAt (e.x);
    if (e.x >= kSlots * 27 + 10) s = kSlots;
    if (s < 0 || s > kSlots) { setTooltip ({}); return; }
    if (s == kSlots)
    {
        setTooltip (owner.dungeon.hasBag ? bcr::gearName (owner.dungeon.bag) + "\n" + bcr::gearLine (owner.dungeon.bag)
                                           + "\nClick: equip it (" + kSlotNames[owner.dungeon.bag.slot] + ").  Right-click: sell it."
                                         : juce::String ("Your bag: walk over loot to pick it up."));
        return;
    }
    const auto g = owner.equipped (s);
    setTooltip (juce::String (kSlotNames[s]) + ": " + bcr::gearName (g) + "\n" + bcr::gearLine (g) + (g.type > 0 ? "\nRight-click: reroll its stats for gold." : ""));
}

void GearRow::mouseDown (const juce::MouseEvent& e)
{
    if (e.x >= kSlots * 27 + 10)
    {
        if (! owner.dungeon.hasBag) return;
        if (e.mods.isPopupMenu()) owner.sellBag(); else owner.equipBag();
        repaint();
        return;
    }
    const int s = slotAt (e.x);
    if (s < 0 || s >= kSlots || ! e.mods.isPopupMenu()) return;
    owner.reroll (s);
    repaint();
}

void StatusRow::paint (juce::Graphics& g)
{
    if (ed == nullptr) return;
    const auto& P = sk::cantrip::pal();
    const auto& d = ed->dungeon;
    if (mode == 0)
    {
        const auto s = "LV " + juce::String (d.level);
        sk::cantrip::drawText (g, s, 0, 4, 2, P.ink);
        const int bx = sk::cantrip::textWidth (s, 2) + 10, bw = getWidth() - bx;
        g.setColour (P.well); g.fillRect (bx, 6, bw, 10);
        g.setColour (P.edge); g.drawRect (bx - 2, 4, bw + 4, 14, 2);
        g.setColour (P.gold); g.fillRect (bx, 6, (int) (bw * juce::jlimit (0.0f, 1.0f, (float) d.xp / (float) d.xpNeed())), 10);
    }
    else
    {
        sk::cantrip::drawText (g, "GOLD " + juce::String (d.gold), 0, 4, 2, P.gold);
        sk::cantrip::drawText (g, "HP " + juce::String ((int) d.hp) + "/" + juce::String (d.maxHp()), 150, 4, 2, juce::Colour (0xffe86a5a));
    }
}

void PotionButton::paint (juce::Graphics& g)
{
    if (ed == nullptr) return;
    const auto& P = sk::cantrip::pal();
    g.setColour (P.edge); g.drawRect (getLocalBounds(), 2);
    const auto s = "POTION X" + juce::String (ed->dungeon.potions);
    sk::cantrip::drawText (g, s, (getWidth() - sk::cantrip::textWidth (s, 2)) / 2, 4, 2, ed->dungeon.potions > 0 ? juce::Colour (0xffff8a7a) : P.dim);
}

void PotionButton::mouseDown (const juce::MouseEvent&) { if (ed != nullptr) { ed->dungeon.drinkPotion(); repaint(); } }

//==============================================================================
BonecrawlEditor::BonecrawlEditor (BonecrawlProcessor& p)
    : Editor (p, { "Bonecrawl", sk::ui::Emblem::sword,
                   "Click to walk, click a monster to fight it, right-click for a whirlwind. Monsters come with your track: louder parts send more, "
                   "and hits send skeletons. Clear a floor and take the stairs down; every fifth floor has a boss. Loot goes in your bag - click it to "
                   "equip. Your five pieces of gear ARE the effect on your track: weapons drive and crush, rings echo, amulets reverberate, boots "
                   "widen, helms muffle. Rarer gear sounds stronger and makes you stronger. When no monster is in the room you can rest at camp: "
                   "the fire heals you, the merchant sells potions, the chest gambles for gear and the anvil upgrades a piece. Your sound only "
                   "changes when you equip something. The run is saved with your project." }),
      typed (p), dungeon (p, *this)
{
    setScene (dungeon);
    status.ed = this; status.mode = 0;
    goldRow.ed = this; goldRow.mode = 1;
    potionButton.ed = this;
    row (status);
    row (gearRow);
    row (goldRow);
    restButton = &button ("REST AT CAMP", [this] { dungeon.toggleCamp(); typed.setParamFromUi (pRest, dungeon.camping ? 1.0f : 0.0f); });
    placeUnder (potionButton);
    setting (pMix);
    setting (pBattle, "Battle Sounds");
    setting (pMuteSfx, "Mute Combat SFX");
    setting (pOutput);
    setting (pCeiling);
    outputSettings();
    settingButton ("RESTORE RUN PROGRESS", [this] { restoreRun(); });
    settingButton ("NEW RUN", [this]
    {
        dungeon.level = 1; dungeon.xp = 0; dungeon.gold = 0; dungeon.floor = 1; dungeon.potions = 2; dungeon.kills = 0; dungeon.hasBag = false;
        dungeon.hp = (float) dungeon.maxHp();
        dungeon.load (dungeon.save());
        saveRun();
    });
    dungeon.load (proc.state->state.getProperty ("run", "").toString());
}

BonecrawlEditor::~BonecrawlEditor() { saveRun(); }

void BonecrawlEditor::saveRun()
{
    proc.state->state.setProperty ("run", dungeon.save(), nullptr);
    snapshotActiveRun();
}

void BonecrawlEditor::snapshotActiveRun()
{
    proc.state->state.setProperty ("actRun", dungeon.save(), nullptr);
    for (int s = 0; s < kSlots; ++s)
    {
        const auto g = equipped (s);
        proc.state->state.setProperty ("actGearT_" + juce::String (s), g.type, nullptr);
        proc.state->state.setProperty ("actGearA_" + juce::String (s), g.amount, nullptr);
        proc.state->state.setProperty ("actGearR_" + juce::String (s), g.rarity, nullptr);
    }
}

void BonecrawlEditor::restoreRun()
{
    const auto r = proc.state->state.getProperty ("actRun", "").toString();
    if (r.isNotEmpty())
        dungeon.load (r);
    for (int s = 0; s < kSlots; ++s)
    {
        const int t = (int) proc.state->state.getProperty ("actGearT_" + juce::String (s), -1);
        if (t >= 0)
        {
            Gear g;
            g.slot = s;
            g.type = t;
            g.amount = (float) proc.state->state.getProperty ("actGearA_" + juce::String (s), 0.0f);
            g.rarity = (int) proc.state->state.getProperty ("actGearR_" + juce::String (s), 0);
            equip (g);
        }
    }
    proc.state->state.setProperty ("run", dungeon.save(), nullptr);
    dungeon.say (60.0f, 40.0f, "RUN PROGRESS RESTORED", rgb (0xffd04a));
    repaint();
}

bcr::Gear BonecrawlEditor::equipped (int slot) const
{
    Gear g;
    g.slot = slot;
    g.type = juce::roundToInt (typed.getParam (slotType (slot)));
    g.amount = typed.getParam (slotAmount (slot)) / 100.0f;
    g.rarity = juce::roundToInt (typed.getParam (slotRarity (slot)));
    return g;
}

void BonecrawlEditor::equip (const bcr::Gear& g)
{
    typed.setParamFromUi (slotType (g.slot), (float) g.type);
    typed.setParamFromUi (slotAmount (g.slot), std::round (g.amount * 100.0f));
    typed.setParamFromUi (slotRarity (g.slot), (float) g.rarity);
}

void BonecrawlEditor::equipBag()
{
    if (! dungeon.hasBag) return;
    const auto old = equipped (dungeon.bag.slot);
    equip (dungeon.bag);
    dungeon.hasBag = false;
    if (old.type > 0) dungeon.gold += 8 * (old.rarity + 1);   // the old piece is sold
    saveRun();
}

void BonecrawlEditor::sellBag()
{
    if (! dungeon.hasBag) return;
    dungeon.gold += 10 * (dungeon.bag.rarity + 1) * juce::jmax (1, dungeon.floor / 2);
    dungeon.hasBag = false;
    saveRun();
}

void BonecrawlEditor::reroll (int slot)
{
    auto g = equipped (slot);
    if (g.type <= 0) return;
    const int cost = 25 * (g.rarity + 1) * juce::jmax (1, dungeon.floor / 2);
    juce::PopupMenu m;
    m.addItem (1, "Reroll " + bcr::gearName (g) + " (" + juce::String (cost) + " gold)", dungeon.gold >= cost);
    m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<BonecrawlEditor> (this), slot, cost] (int r)
    {
        if (safe == nullptr || r != 1 || safe->dungeon.gold < cost) return;
        auto gear = safe->equipped (slot);
        juce::Random rnd;
        static const float lo[6] = { 0.15f, 0.2f, 0.3f, 0.4f, 0.55f, 0.7f }, hi[6] = { 0.35f, 0.45f, 0.6f, 0.75f, 0.9f, 1.0f };
        gear.type = kFamily[slot][rnd.nextInt (4)];
        gear.amount = lo[gear.rarity] + (hi[gear.rarity] - lo[gear.rarity]) * rnd.nextFloat();
        safe->dungeon.gold -= cost;
        safe->equip (gear);
        safe->saveRun();
    });
}

void BonecrawlEditor::tick()
{
    if (++saveTicks >= 50) { saveTicks = 0; saveRun(); }
    if (restButton != nullptr)
        restButton->setButtonText (dungeon.camping ? "BACK TO THE FIGHT" : (dungeon.canCamp() ? "REST AT CAMP" : "CAMP: CLEAR THE ROOM"));
    if ((typed.getParam (pRest) > 0.5f) != dungeon.camping) typed.setParamFromUi (pRest, dungeon.camping ? 1.0f : 0.0f);
}

void BonecrawlEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    left = "Depth " + juce::String (dungeon.floor) + "  -  best " + juce::String (dungeon.best) + "  -  " + juce::String (dungeon.kills) + " slain";
}
