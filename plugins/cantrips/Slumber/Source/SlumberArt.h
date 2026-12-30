#pragma once

// Slumber's pixel scene (1.0.0): a many-eyed beast asleep on a heap of cushions in a dark room. It breathes. What it dreams
// is in the bubble (a small picture for each preset). When something happens by itself an eye opens and the dream says what.

#include "SkCantrip.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

namespace slm::art
{
    using sk::cantrip::Pix; using sk::cantrip::rgb; using sk::cantrip::Sprite; using sk::cantrip::makeSprite;

    inline float hash (int a, int b) { uint32_t h = (uint32_t) a * 374761393u + (uint32_t) b * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return (float) ((h ^ (h >> 16)) & 0xffffu) / 65535.0f; }
    inline float bayer (int x, int y) { static const int m[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 }; return ((float) m[(y & 3) * 4 + (x & 3)] + 0.5f) / 16.0f; }
    // a tone 0..1 on a ramp of five colours, dithered between neighbours
    inline uint32_t ramp (const uint32_t (&c)[6], float t, int x, int y)
    {
        t = std::clamp (t, 0.0f, 0.999f) * 5.0f; const int i = (int) t;
        return rgb (c[(t - (float) i) > bayer (x, y) ? i + 1 : i]);
    }
    static const uint32_t kFur[6]  = { 0x2a0a12, 0x4a1018, 0x751a1e, 0xa52a24, 0xd0452c, 0xf07a48 };
    static const uint32_t kPil[6]  = { 0x1a1430, 0x261d45, 0x362a5e, 0x4a3b7c, 0x6450a0, 0x8a76c4 };
    static const uint32_t kWall[6] = { 0x0c0a16, 0x110e1e, 0x161228, 0x1c1732, 0x241d3e, 0x2c244a };

    struct Eye { float x, y; int r; };
    // on the body (its own place, before breathing); the first is on the face
    inline const std::vector<Eye>& eyes()
    {
        static const std::vector<Eye> e = { { 62, 86, 4 }, { 75, 79, 3 }, { 53, 78, 2 }, { 92, 68, 4 }, { 112, 62, 3 }, { 106, 78, 3 }, { 128, 70, 4 }, { 146, 74, 3 }, { 124, 85, 2 }, { 140, 88, 3 }, { 158, 86, 2 }, { 94, 88, 2 } };
        return e;
    }

    struct State
    {
        float time = 0, breath = 0, level = 0, stir = 0;   // stir: 1 just after a roll, falls to 0
        int accident = -1, preset = 0, dream = 0, eyeOpen = 0; float open = 0; bool held = false, old = false; float kept = 0;
        juce::String presetName;
    };

    // the body as a height field: the largest of a few round lumps
    inline float lump (float x, float y, float cx, float cy, float rx, float ry)
    {
        const float a = (x - cx) / rx, b = (y - cy) / ry, d = 1.0f - a * a - b * b; return d > 0 ? std::sqrt (d) : 0.0f;
    }

    // the preset a name belongs to (a kept dream is called "Ghost Choir, dream 417"), or -1
    inline juce::String baseName (const juce::String& n) { return n.contains (", dream ") ? n.upToFirstOccurrenceOf (", dream ", false, false) : n; }

    // one small picture for each preset, in the order of presets()
    inline Sprite dreamPicture (int k)
    {
        const std::map<char, uint32_t> c { { 'a', rgb (0x2a2548) }, { 'b', rgb (0x4a5f9a) }, { 'c', rgb (0x8fb4e0) }, { 'w', rgb (0xf4ecd8) }, { 'y', rgb (0xf2c860) }, { 'r', rgb (0xd0452c) }, { 'd', rgb (0x751a1e) }, { 'g', rgb (0x6a6480) }, { 'k', rgb (0x15101f) } };
        switch (k)
        {
            case 1:  // submarine hull
                return makeSprite ({ "..........gg............", "..........g.............", "..........g.............", "........ggggg...........", "........gyygg...........", "...bbbbbbbbbbbbbbbb.....", "..bcccccccccccccccbb..g.", ".bbbkkbbbkkbbbkkbbbbbbg.", ".bbbkybbbkybbbkybbbbbgg.", "..bbbbbbbbbbbbbbbbbb..g.", "...aaaaaaaaaaaaaaaa.....", "........................", ".c....c.......c.....c...", "..cccc.ccccccc.ccccc.cc." }, c, 0);
            case 3:  // ghost choir
                return makeSprite ({ "........................", "....www..........www....", "...wwwww........wwwww...", "..wwkwkww..www.wwkwkww..", "..wwkwkww.wwwwwwwkwkww..", "..wwwwwww.wkwkwwwwwwww..", "..wwkkkww.wkwkwwwkkkww..", "..wwkkkwwwwwwwwwwkkkww..", "..wwwwwww.wkkkwwwwwwww..", "..wwwwwww.wkkkwwwwwwww..", "..wwwwwww.wwwwwwwwwwww..", "..w.ww.ww.wwwwww.ww.ww..", "..........w.ww.w........", "........................" }, c, 0);
            case 5:  // backwards dream: an hourglass running up
                return makeSprite ({ ".......yyyyyyyyyy.......", "........c......c........", "........cyyyyyyc........", "........cyyyyyyc........", ".........cyyyyc....r....", "..........cyyc....rrr...", "...........yy....rrrrr..", "...........yy......r....", "..........c..c.....r....", ".........c.yy.c....r....", "........c......c...r....", "........c..yy..c........", "........c.yyyy.c........", ".......yyyyyyyyyy......." }, c, 0);
            case 6:  // deep space
                return makeSprite ({ "..w..............w......", "........................", "..........yyyy......w...", "........yyyyyyyy........", "...w...yyyyyyyyyr.......", ".......yyyyyyyrrr...cc..", "......cyyyyyrrrrr.cc....", "......cccyyrrrrccc......", "....cc..rrccccccd.......", "..cc....rrrrrrrd........", "..........rrrd.....w....", "........................", "....w........w..........", "...................w...." }, c, 0);
            case 8:  // crystal cave
                return makeSprite ({ "...........c............", "..........ccw...........", "....c.....ccw.....c.....", "...ccw....bcw....ccw....", "...bcw...bbccw...bcw....", "...bcw...bbccw..bbccw...", "..bbccw..bbccw..bbccw...", "..bbccw.bbbccw..bbccw...", "..bbccw.bbbcccw.bbccw...", ".bbbccwbbbbcccwbbbcccw..", ".bbbcccbbbbcccwbbbcccw..", ".abbcccabbbcccbabbcccb..", "aaabbbaaaabbbbaaabbbbaaa", "aaaaaaaaaaaaaaaaaaaaaaaa" }, c, 0);
            case 12: // sleeping giant: a hill with a face
                return makeSprite ({ "..................ww....", ".................wwww...", "..................ww....", "...........gg...........", ".........gggggg.........", "........gggggggg........", ".......gggggggggg.......", "......ggkkgggkkggg......", ".....gggggggggggggg.....", "....ggggggkkkggggggg....", "...ggggggkkkkkggggggg...", "..gggggggggggggggggggg..", "bbbbbbbbbbbbbbbbbbbbbbbb", "aaaaaaaaaaaaaaaaaaaaaaaa" }, c, 0);
            case 2:  // frozen moment: a snowflake
                return makeSprite ({ "...........w............", "........w..w..w.........", ".........w.w.w..........", "...w......www......w....", "....w.w....w....w.w.....", ".....ww....c....ww......", "...wwwwcc..c..ccwwww....", ".........ccwcc..........", "...wwwwcc..c..ccwwww....", ".....ww....c....ww......", "....w.w....w....w.w.....", "...w......www......w....", ".........w.w.w..........", "........w..w..w........." }, c, 0);
            case 4:  // machine lullaby: a cog and a note
                return makeSprite ({ "......gg..........yyyy..", "...g..gg..g.......y..y..", "...gggggggg.......y..y..", "....gggggg........y..y..", "...gggkkggg.......y.yy..", ".ggggkkkkgggg....yy.yy..", ".ggggkkkkgggg....yy.....", "...gggkkggg.............", "....gggggg....bb.bb.....", "...gggggggg...bbbbb.....", "...g..gg..g..bbkkkbb....", "......gg......bkkkb.....", ".............bbkkkbb....", "..............bbbbb....." }, c, 0);
            case 7:  // slow motion city
                return makeSprite ({ "........................", "............bb.....w....", "............bb..........", ".....bbbb...bb..........", ".....bybb.bbbbbb........", ".....bbbb.bybbyb..bbbb..", "..bbbbbyb.bbbbbb..bybb..", "..bybbbbb.bbybbb..bbbb..", "..bbbbybb.bybbyb..bbyb..", "..bbybbbb.bbbbbb..bybb..", "..bbbbbyb.bybbbb..bbbb..", "aaaaaaaaaaaaaaaaaaaaaaaa", "..rrrrrrrrrr....yyyyyyy.", "aaaaaaaaaaaaaaaaaaaaaaaa" }, c, 0);
            case 9:  // burnt tape
                return makeSprite ({ ".............y..........", "...........y.r..y.......", "..........yr.rr.r.......", ".gggggggggrrrrrrrgggg...", ".gwwwwwwwwwdrrdwwwwwg...", ".gwwwwwwwwwwddwwwwwwg...", ".gkkkkkkkkkkkkkkkkkkg...", ".gkkwwwkkkkkkkkwwwkkg...", ".gkwwkwwkkddkkwwkwwkg...", ".gkkwwwkkkkkkkkwwwkkg...", ".gkkkkkkkkkkkkkkkkkkg...", ".ggggaaaaaaaaaaaagggg...", ".ggggaaaaaaaaaaaagggg...", "........................" }, c, 0);
            case 10: // wind through pipes
                return makeSprite ({ "..c.....................", "ccccc....cc.............", ".........ccccc...ccc....", "...gg.........ccc.......", "...gg....gg.............", "...gg.gg.gg..gg.........", "...gg.gg.gg..gg.gg......", "...gg.gg.gg..gg.gg.gg...", "...gg.gg.gg..gg.gg.gg...", "...gk.gg.gk..gg.gk.gg...", "...gg.gk.gg..gk.gg.gk...", "...gg.gg.gg..gg.gg.gg...", "..yyyyyyyyyyyyyyyyyyyy..", "..yyyyyyyyyyyyyyyyyyyy.." }, c, 0);
            case 11: // cathedral never ends
                return makeSprite ({ "...........y............", "..........yyy...........", "...........y............", "..........ggg...........", ".........ggggg..........", "....g...ggggggg...g.....", "...ggg..ggrcrgg..ggg....", "...ggg.gggcycggg.ggg....", "...gkg.gggrcrggg.gkg....", "...gggggggggggggggggg...", "...gkgggcgggggcgggkgg...", "...gggggcggkggcgggggg...", "...gkgggcgkkkgcgggkgg...", "bbbbbbbbbbkkkbbbbbbbbbbb" }, c, 0);
            case 13: // shimmer bed: a bed under stars
                return makeSprite ({ "....y......w........y...", "...yyy...........w.yyy..", "....y....y..........y...", "........yyy....w........", "..w......y..............", "................y.......", "..g............yyy......", "..g.............y....g..", "..g.wwww.............g..", "..gwwwwwrrrrrrrrrrrrrg..", "..grrrrrrrrrrrrrrrrrrg..", "..gddddddddddddddddddg..", "..g..................g..", "........................" }, c, 0);
            case 14: // moth fog
                return makeSprite ({ "........................", "..........w..w..........", "...ccc.....ww.....ccc...", "..cwwwcc...gg...ccwwwc..", "..cwywwwc..gg..cwwwywc..", "..cwwwwwwc.gg.cwwwwwwc..", "...cwwwwwwcggcwwwwwwc...", "....ccwwwwcggcwwwwcc....", ".....cwywcwggwcwywc.....", ".....cwwwc.gg.cwwwc.....", "......ccc..gg..ccc......", "aa..aaaaaaa....aaaaa..aa", "..aaaa...aaaaaaa...aaaa.", "aaa...aaaaaa...aaaaaa..." }, c, 0);
            case 15: // slow machine: a snail with a cog for a shell
                return makeSprite ({ "............g...........", "........g..ggg..g.......", ".........ggggggg........", "........ggkkkkggg....y.y", ".......gggkggggkgg...y.y", "........ggkgkkgkg....yyy", ".......gggkgggkggg..yyyy", "........ggkkkkkgg...yyky", ".........ggggggg...yyyyy", "......yyyygggggyyyyyyyy.", "....yyyyyyyyyyyyyyyyyy..", "..yyyyyyyyyyyyyyyyyyy...", "........................", "cccccccccccccccccccccccc" }, c, 0);
            case -1: // a preset of your own: a star
                return makeSprite ({ "...........y............", "..........yyy...........", "..........yyy...........", ".........yyyyy..........", "...yyyyyyyyyyyyyyyyy....", ".....yyyyyyyyyyyyy......", ".......yyyyyyyyy........", "........yyyyyyy.........", ".......yyyyyyyyy........", ".......yyyy.yyyy........", "......yyy.....yyy.......", ".....yy.........yy......", "........................", "........................" }, c, 0);
            default: // empty warehouse
                return makeSprite ({ "...........gg...........", ".........gggggg.........", ".......gggggggggg.......", ".....gggggggggggggg.....", "...gggggggggggggggggg...", "...gaaaaaaaaaaaaaaaag...", "...gaaaaaaaaaaaaaaaag...", "...gaayaaaaaaaaaayaag...", "...gaaaaaaaaaaaaaaaag...", "...gaaaaakkkkkkaaaaag...", "...gaaaaakkkkkkaaaaag...", "...gaaaaakkwkkkaaaaag...", "...gaaaaakkwkkkaaaaag...", "bbbbbbbbbbbbbbbbbbbbbbbb" }, c, 0);
        }
    }

    // Keeps what does not change from one frame to the next: the room with its cushions, and the beast at each height of its breath.
    class Painter
    {
    public:
        void draw (Pix& px, const State& s);
    private:
        static constexpr int W = 224, H = 126, floorY = 104;
        void room (Pix& px);
        const std::vector<uint32_t>& beast (int up4, int roll);
        std::vector<uint32_t> wall;
        std::map<int, std::vector<uint32_t>> bodies;
        Sprite pic; int picFor = -99;
    };

    inline void Painter::room (Pix& px)
    {
        // ---- the room: brick wall, a window with the moon, the floor ----
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
        {
            const int row = y / 8, off = (row & 1) * 9; const bool mortar = y % 8 == 0 || (x + off) % 18 == 0;
            const float moon = std::max (0.0f, 1.0f - std::hypot ((float) x - 34.0f, ((float) y - 30.0f) * 1.1f) / 105.0f);
            float t = 0.12f + 0.55f * moon + (hash ((x + off) / 18, row) - 0.5f) * 0.14f;
            if (mortar) t -= 0.16f;
            if (y >= floorY) { const int pl = (y - floorY) / 7; t = 0.10f + 0.28f * moon + (((y - floorY) % 7 == 0 || (x + pl * 23) % 46 == 0) ? -0.10f : 0.06f); }
            px.set (x, y, ramp (kWall, t, x, y));
        }
        // the window
        for (int y = 12; y < 52; ++y) for (int x = 17; x < 51; ++x)
        {
            const float ax = (float) x - 33.5f; const bool arch = y >= 28 || ax * ax + std::pow ((float) y - 28.5f, 2.0f) < 16.5f * 16.5f;
            const bool in = (y >= 28 && y < 50 && std::abs (ax) < 14.5f) || (y < 28 && ax * ax + std::pow ((float) y - 28.5f, 2.0f) < 14.5f * 14.5f);
            if (! arch) continue;
            if (! in) { px.set (x, y, rgb (0x3a3158)); continue; }
            const float md = std::hypot (ax - 3.0f, (float) y - 28.0f);
            uint32_t c = rgb (0x1a2146);
            if (hash (x, y) > 0.975f) c = rgb (0x7a86b8);
            if (md < 7.6f) c = rgb (md < 6.6f && hash (x / 2, y / 2 + 7) > 0.84f ? 0xd8cda8 : 0xf4ecd8);
            if (x == 33 || y == 36) c = rgb (0x3a3158);
            px.set (x, y, c);
        }
        // moonlight on the floor
        for (int y = floorY; y < H; ++y) for (int x = 30 + (y - floorY) * 2; x < 84 + (y - floorY) * 2; ++x) if (bayer (x, y) < 0.32f) px.blend (x, y, juce::Colour (0xff8a90d0), 0.30f);

        // ---- the cushions ----
        auto cushion = [&] (float cx, float cy, float rx, float ry, float dark, uint32_t trim)
        {
            for (int y = (int) (cy - ry); y <= (int) (cy + ry); ++y) for (int x = (int) (cx - rx); x <= (int) (cx + rx); ++x)
            {
                const float a = std::abs ((float) x - cx) / rx, b = std::abs ((float) y - cy) / ry, e = a * a * a + b * b * b; if (e > 1.0f) continue;
                const float l = 0.62f - 0.45f * ((float) y - cy) / ry - 0.18f * ((float) x - cx) / rx - dark;
                px.set (x, y, e > 0.86f ? rgb (trim) : ramp (kPil, l * 0.8f, x, y));
            }
        };
        cushion (60, 107, 40, 10, 0.05f, 0x8a6a2c); cushion (158, 106, 38, 10, 0.20f, 0x5e481e); cushion (110, 110, 52, 11, 0.12f, 0x74592a);

    }

    // the beast's fur, W x H, 0 = nothing there
    inline const std::vector<uint32_t>& Painter::beast (int up4, int rollPx)
    {
        const int key = (up4 + 100) * 1000 + rollPx + 100;
        if (const auto it = bodies.find (key); it != bodies.end()) return it->second;
        if (bodies.size() > 80) bodies.clear();
        auto& img = bodies[key]; img.assign ((size_t) (W * H), 0u);
        auto put = [&] (int x, int y, uint32_t c) { if ((unsigned) x < (unsigned) W && (unsigned) y < (unsigned) H) img[(size_t) (y * W + x)] = c; };
        const float up = (float) up4 * 0.25f, roll = (float) rollPx;
        std::vector<float> hgt ((size_t) (W * H), 0.0f); std::vector<uint8_t> part ((size_t) (W * H), 0);
        for (int y = 36; y < 116; ++y) for (int x = 30; x < 206; ++x)
        {
            const float fx = (float) x - roll, fy = (float) y;
            struct L { float h; int id; } best { 0, 0 };
            auto add = [&] (float v, float k, int id) { if (v * k > best.h) best = { v * k, id }; };
            add (lump (fx, fy, 122, 84 - up * 0.6f, 60, 31 + up), 1.0f, 1);
            add (lump (fx, fy, 92, 86 - up * 0.4f, 40, 25 + up * 0.7f), 1.02f, 1);
            add (lump (fx, fy, 160, 92, 30, 18), 1.0f, 1);
            add (lump (fx, fy, 63, 88 + up * 0.3f, 26, 18), 1.12f, 2);                                // the head, on its paws
            add (lump (fx, fy, 74, 71 + up * 0.3f, 5, 9), 1.25f, 2); add (lump (fx, fy, 50, 72 + up * 0.3f, 5, 8), 1.25f, 2);   // ears
            add (lump (fx, fy, 50, 105, 15, 6), 1.3f, 3); add (lump (fx, fy, 78, 106, 14, 6), 1.3f, 3);  // paws
            for (int i = 0; i < 40; ++i) { const float q = (float) i / 39.0f; add (lump (fx, fy, 178.0f - 74.0f * q, 101.0f + 8.0f * std::sin (q * 3.1f), 7.0f - 2.6f * q, 5.4f - 1.6f * q), 1.4f, 4); }   // the tail round it
            hgt[(size_t) (y * W + x)] = best.h; part[(size_t) (y * W + x)] = (uint8_t) best.id;
        }
        auto P = [&] (int x, int y) { return part[(size_t) (std::clamp (y, 0, H - 1) * W + std::clamp (x, 0, W - 1))]; };
        auto Z = [&] (int x, int y) { return hgt[(size_t) (std::clamp (y, 0, H - 1) * W + std::clamp (x, 0, W - 1))]; };
        for (int y = 34; y < 118; ++y) for (int x = 28; x < 208; ++x)
        {
            const int id = P (x, y);
            if (id == 0)
            {
                if (P (x + 1, y) || P (x - 1, y) || P (x, y + 1) || P (x, y - 1)) put (x, y, rgb (0x14060c));
                continue;
            }
            const bool seam = (P (x, y - 1) != id && P (x, y - 1) != 0 && P (x, y - 1) < id) || (P (x + 1, y) != id && P (x + 1, y) != 0 && P (x + 1, y) < id) || (P (x - 1, y) != id && P (x - 1, y) != 0 && P (x - 1, y) < id);
            if (seam) { put (x, y, rgb (0x2a0a12)); continue; }
            const float nx = (Z (x - 2, y) - Z (x + 2, y)) * 7.0f, ny = (Z (x, y - 2) - Z (x, y + 2)) * 5.0f;
            float t = 0.36f - 0.17f * nx - 0.26f * ny * 1.0f;                                         // the moon is up and to the left
            t += 0.16f * (hash (x / 2 + y, y / 3) - 0.5f);                                            // tufts
            if (((x + (y * 3) / 2) % 11 == 0) && hash (x / 11, y / 4) > 0.45f) t -= 0.14f;
            put (x, y, ramp (kFur, t, x, y));
        }
        // the nose and the mouth
        const int hx = (int) std::lround (roll), hy = (int) std::lround (up * 0.3f);
        for (int j = 0; j < 3; ++j) for (int k = 0; k < 4; ++k) put (41 + k + hx, 90 + j + hy, rgb (0x14060c)); put (41 + hx, 90 + hy, rgb (0x8a5a5a));
        for (int i = 0; i < 9; ++i) put (43 + i + hx, 97 + hy + (i > 5 ? -1 : 0), rgb (0x2a0a12));

        return img;
    }

    inline void Painter::draw (Pix& px, const State& s)
    {
        if (wall.empty())
        {
            room (px); wall.resize ((size_t) (W * H));
            for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) wall[(size_t) (y * W + x)] = px.get (x, y).getARGB();
        }
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) px.set (x, y, wall[(size_t) (y * W + x)]);
        for (int y = 15; y < 48; ++y) for (int x = 20; x < 48; ++x)   // the stars twinkle
            if (wall[(size_t) (y * W + x)] == rgb (0x7a86b8) && std::sin (s.time * 2.0f + (float) x) > 0.0f) px.set (x, y, rgb (0xf4ecd8));

        const int up4 = (int) std::lround (4.0f * (1.6f * std::sin (s.breath) + 1.2f * s.level)), rollPx = (int) std::lround (5.0f * std::sin (s.stir * 6.2831853f) * s.stir);
        const float up = (float) up4 * 0.25f, roll = (float) rollPx;
        const auto& fur = beast (up4, rollPx);
        for (int y = 30; y < 120; ++y) for (int x = 20; x < 214; ++x) if (const auto c = fur[(size_t) (y * W + x)]; c != 0u) px.set (x, y, c);

        // ---- the eyes ----
        const auto& E = eyes();
        for (size_t i = 0; i < E.size(); ++i)
        {
            const bool face = E[i].x < 80; const float yy = E[i].y - (face ? -up * 0.3f : up * 0.7f);
            const int cx = (int) std::lround (E[i].x + roll), cy = (int) std::lround (yy), r = E[i].r;
            float op = 0;
            if (s.accident >= 0) { const int first = s.accident * 2; if ((int) i == first % 12 || (int) i == (first + 1) % 12 || i == 0) op = s.open; }
            if (s.held) op = 1.0f;
            if (op < 0.2f)
            {   // shut: a curved lid with lashes
                for (int k = -r; k <= r; ++k) { const int d = (k * k) / (r + 1); px.set (cx + k, cy + 1 - d + r / 2, rgb (0x1c070d)); px.set (cx + k, cy - d + r / 2, rgb (0xa52a24)); }
                px.set (cx - r - 1, cy + 1, rgb (0x1c070d)); px.set (cx + r + 1, cy + 1, rgb (0x1c070d));
                continue;
            }
            const int h = std::max (1, (int) std::lround ((float) r * op));
            for (int j = -h - 1; j <= h + 1; ++j) for (int k = -r - 2; k <= r + 2; ++k)
            {
                const float d = std::pow ((float) k / ((float) r + 1.6f), 2.0f) + std::pow ((float) j / ((float) h + 0.9f), 2.0f);
                if (d > 1.0f) continue;
                uint32_t c = d > 0.72f ? rgb (0x14060c) : rgb (0xf7e8b0);
                if (d <= 0.72f && std::hypot ((float) k + 0.6f, (float) j) < (float) r * 0.62f) c = rgb (0xf2a030);
                if (d <= 0.72f && std::abs (k + 0.6f) < 1.1f && std::abs (j) < r) c = rgb (0x14060c);
                px.set (cx + k, cy + j, c);
            }
        }
        // "z z z" while nothing happens
        if (s.accident < 0 && ! s.held)
            for (int i = 0; i < 3; ++i)
            {
                const float q = std::fmod (s.time * 0.28f + (float) i / 3.0f, 1.0f); if (q > 0.92f) continue;
                const int zx = 40 - (int) (7.0f * std::sin (q * 7.0f) + 6.0f * q), zy = 80 - (int) (24.0f * q);
                px.text (i == 1 ? "Z" : "z", zx, zy, rgb (q > 0.6f ? 0x6a6480 : 0xb8aee0), 0);
            }

        // ---- the dream ----
        const float wob = std::sin (s.time * 0.8f) * 1.2f;
        auto blob = [&] (float cx, float cy, float rx, float ry, uint32_t c) { for (int y = (int) (cy - ry); y <= (int) (cy + ry); ++y) for (int x = (int) (cx - rx); x <= (int) (cx + rx); ++x) if (std::pow (((float) x - cx) / rx, 2.0f) + std::pow (((float) y - cy) / ry, 2.0f) <= 1.0f) px.set (x, y, c); };
        const bool acc = s.accident >= 0;
        const uint32_t paper = rgb (acc ? 0xfbe9b8 : 0xc9c2ea), edge = rgb (0x14102a);
        const float bx = 150, by = 31 + wob;
        for (int pass = 0; pass < 2; ++pass)
        {
            const float g = pass == 0 ? 1.4f : 0.0f; const uint32_t c = pass == 0 ? edge : paper;
            blob (bx, by, 44 + g, 17 + g, c); blob (bx - 38, by + 3, 17 + g, 13 + g, c); blob (bx + 40, by + 2, 20 + g, 14 + g, c); blob (bx - 16, by - 7, 21 + g, 12 + g, c); blob (bx + 18, by - 7, 20 + g, 12 + g, c); blob (bx + 4, by + 8, 28 + g, 12 + g, c);
            blob (98, 49 + wob * 0.6f, 5 + g, 4 + g, c); blob (88, 58 + wob * 0.3f, 3 + g, 2.4f + g, c);
        }
        if (! acc)
        {
            if (picFor != s.preset) { pic = dreamPicture (s.preset); picFor = s.preset; }
            for (int y = 0; y < 18; ++y) for (int x = 0; x < 28; ++x) if ((x > 0 && x < 27) || (y > 0 && y < 17)) px.set (103 + x, (int) (21 + wob) + y, rgb (0x1a1836));
            px.sprite (pic, 104, (int) (22 + wob));
            // the name, up to three lines of ten letters
            juce::StringArray lines; juce::String line;
            for (const auto& w : juce::StringArray::fromTokens (s.presetName.toUpperCase(), " ", ""))
            {
                if (line.isNotEmpty() && line.length() + 1 + w.length() > 10) { lines.add (line); line = {}; }
                line = (line.isEmpty() ? w : line + " " + w).substring (0, 10);
            }
            lines.add (line);
            const int n = juce::jmin (3, lines.size()), step = n > 2 ? 9 : 10, ty = (int) (by) - (n * step) / 2;
            for (int i = 0; i < n; ++i) px.text (lines[i], 135, ty + i * step, rgb (0x2a2548), 0);
        }
        else
        {
            static const char* const w1[6] = { "BACKWARDS", "HALF", "TWICE", "STUCK ON", "THE TAPE", "HUMMING" };
            static const char* const w2[6] = { "", "SPEED", "AS FAST", "A MOMENT", "SLIPS", "ALONG" };
            const juce::String a (w1[s.accident]), b (w2[s.accident]); const int ty = (int) (by) - (b.isEmpty() ? 4 : 8);
            px.text (a, 151 - a.length() * 3, ty, rgb (0x751a1e), 0); if (b.isNotEmpty()) px.text (b, 151 - b.length() * 3, ty + 10, rgb (0x751a1e), 0);
        }
        // which dream it is
        const juce::String num = s.old ? juce::String ("YOUR OLD PROJECT'S SOUND") : (s.dream > 0 ? "DREAM " + juce::String (s.dream) : juce::String ("NO DREAM YET"));
        px.text (s.kept > 0.0f ? juce::String ("KEPT IN YOUR PRESETS") : num, 5, 115, rgb (s.kept > 0.0f ? 0xffe08a : 0xd8b25a));
        if (s.held) px.text ("HELD", W - 30, 115, rgb (0xffe08a));
    }
}
