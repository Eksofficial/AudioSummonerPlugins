#pragma once

// Palisade's controls, presets, keys and help. Every stake has seven settings of its own (at() finds them); the rest is shared by the row.

#include "SkParams.h"
#include "SkScatter.h"
#include "SkSteps.h"
#include "PalisadeRow.h"
#include "PalisadeStones.h"

namespace pal
{
    constexpr int kStakes = Row::kStakes;
    enum One_ { oMat = 0, oWith, oTune, oRing, oSpot, oShape, oLevel, kNumOne };                   // what a stake has
    enum Param
    {
        pBounce = kStakes * kNumOne, pRail, pBuzz, pDrive, pYard,                                  // the dials on the right
        pStones, pPath, pSnap,                                                                     // the second row of buttons
        pThrow, pPace, pPress, pBody, pYardTime, pWidth, pVelocity, pTakes, pVary, pVolume,        // the drawer
        pRandom, pRandomEnd = pRandom + 10,                                                        // a random amount for each dial, in the order of kDials
        kNumParams = pRandomEnd
    };
    constexpr int kNumDials = 10;
    inline constexpr int kDials[kNumDials] = { oTune, oRing, oSpot, oShape, oLevel, pBounce, pRail, pBuzz, pDrive, pYard };
    constexpr int at (int stake, int what) { return stake * kNumOne + what; }

    enum With { byHand = 0, byStick, byMallet, kNumWith };
    inline const char* const kMatNames[] = { "Hide", "Wood", "Iron", "Bamboo", "Tongue", "Circuit" };
    inline const char* const kWithNames[] = { "Hand", "Stick", "Mallet" };
    inline const char* const kStoneNames[] = { "None", "One", "Two", "Three" };
    inline const char* const kPathNames[] = { "Along", "To and fro", "Wandering", "One stake", "Skipping" };
    inline const char* const kSnapNames[] = { "Free", "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" };
    inline constexpr double kGrid[] = { 0, 1, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125 };
    inline const char* const kThrowNames[] = { "When asked", "With every hit" };
    inline const char* const kTakeNames[] = { "New each hit", "The same", "Eight in turn" };
    inline const char* const kStrokeNames[] = { "Open", "Slap", "Mute", "Bass" };

#define PAL_STAKE(n, mat, with, tune, ring, spot, shape, level) \
        sk::choice ("s" n "mat", "Stake " n " material", kMatNames, mat), sk::choice ("s" n "with", "Stake " n " struck by", kWithNames, with), \
        sk::cont ("s" n "tune", "Stake " n " tune", 24, 108, 0.01f, tune, 2, ""), sk::cont ("s" n "ring", "Stake " n " ring", 0, 100, 1, ring, 0, "%"), sk::cont ("s" n "spot", "Stake " n " spot", 0, 100, 1, spot, 0, "%"), \
        sk::cont ("s" n "shape", "Stake " n " shape", 0, 100, 1, shape, 0, "%"), sk::cont ("s" n "level", "Stake " n " level", -30, 6, 0.1f, level, 1, "dB")
    // (what the controls start at is the first preset, Whole row)
    inline const sk::ParamInfo kParams[kNumParams] = {
        PAL_STAKE ("1", hide, byHand, 50, 58, 50, 0, 0),
        PAL_STAKE ("2", hide, byHand, 55, 54, 50, 0, 0),
        PAL_STAKE ("3", hide, byHand, 59, 50, 50, 0, -1),
        PAL_STAKE ("4", bamboo, byStick, 62, 50, 50, 0, -4),
        PAL_STAKE ("5", tongue, byHand, 74, 52, 50, 0, -3),
        PAL_STAKE ("6", iron, byStick, 73, 34, 50, 0, -8),
        PAL_STAKE ("7", wood, byStick, 81, 28, 50, 0, -5),
        PAL_STAKE ("8", wood, byStick, 98, 34, 50, 0, -10),
        sk::cont ("bounce", "Bounce", 0, 100, 1, 60, 0, "%"),
        sk::cont ("rail", "Rail", 0, 100, 1, 40, 0, "%"),
        sk::cont ("buzz", "Buzz", 0, 100, 1, 0, 0, "%"),
        sk::cont ("drive", "Drive", 0, 100, 1, 15, 0, "%"),
        sk::cont ("yard", "Yard", 0, 100, 1, 22, 0, "%"),
        sk::choice ("stones", "Stones", kStoneNames, 1),
        sk::choice ("path", "Path", kPathNames, 1),
        sk::choice ("snap", "Snap", kSnapNames, 4),
        sk::choice ("throw", "Stones fall", kThrowNames, 0),
        sk::cont ("pace", "Throw", 0.08f, 1.2f, 0.01f, 0.42f, 2, "s", 0.4f),
        sk::cont ("press", "Press range", 1, 12, 0.1f, 7, 1, "st"),
        sk::cont ("body", "Body", 0, 100, 1, 50, 0, "%"),
        sk::cont ("yardtime", "Yard length", 0.2f, 4, 0.1f, 0.7f, 1, "s", 1.0f),
        sk::cont ("width", "Width", 0, 100, 1, 60, 0, "%"),
        sk::cont ("velocity", "Velocity", 0, 100, 1, 80, 0, "%"),
        sk::choice ("takes", "Takes", kTakeNames, 0),
        sk::cont ("vary", "Vary", 0, 100, 1, 20, 0, "%"),
        sk::cont ("volume", "Volume", -24, 12, 0.1f, 0, 1, "dB"),
        sk::scatter::amount ("tunernd", "Tune random"),
        sk::scatter::amount ("ringrnd", "Ring random"),
        sk::scatter::amount ("spotrnd", "Spot random"),
        sk::scatter::amount ("shapernd", "Shape random"),
        sk::scatter::amount ("levelrnd", "Level random"),
        sk::scatter::amount ("bouncernd", "Bounce random"),
        sk::scatter::amount ("railrnd", "Rail random"),
        sk::scatter::amount ("buzzrnd", "Buzz random"),
        sk::scatter::amount ("drivernd", "Drive random"),
        sk::scatter::amount ("yardrnd", "Yard random"),
    };
#undef PAL_STAKE

    inline const char* help (int i)
    {
        if (i < pBounce)
            switch (i % kNumOne)
            {
                case oMat:   return "What the stake is made of: hide for congas and tabla, wood for blocks and claves, iron for bells, bamboo for tubes and jars, a tongue for kalimba, a circuit for electronic ones.";
                case oWith:  return "What strikes it: a hand, a stick or a felt mallet. The stones strike by themselves.";
                case oTune:  return "The stake's note. It stands higher when it is tuned higher.";
                case oRing:  return "How long it rings.";
                case oSpot:  return "Where it is struck: to the left nearer the middle and rounder, to the right nearer the edge and sharper.";
                case oShape: return "Hide: a plain skin to a tabla. Wood: a plain bar to a tuned one. Iron: a cowbell to a bell. Bamboo: a tube to a jar. Tongue: a kalimba to a tongue drum. Circuit: a conga, a cowbell, a zap.";
                default:     return "The stake's own level.";
            }
        switch (i)
        {
            case pBounce:    return "How much speed a stone keeps at each landing. At the top it never comes to rest until you catch it.";
            case pRail:      return "All stakes stand in one rail: those that share a note hum along with each other.";
            case pBuzz:      return "Something loose on the stakes that rattles when they swing hard.";
            case pDrive:     return "Saturation: thicker and louder.";
            case pYard:      return "The sound of the yard behind the row.";
            case pStones:    return "How many stones fly when you drop them. Key 46, a Shift-clicked step or a stone thrown by hand lets them go.";
            case pPath:      return "Where a stone jumps next.";
            case pSnap:      return "Free: the stones fall as they do. Otherwise each is thrown so that it lands on this grid. How hard it lands does not change.";
            case pThrow:     return "When asked: a key, a step or your hand drops the stones. With every hit: each open stroke drops them too.";
            case pPace:      return "How long a stone at full speed stays in the air.";
            case pPress:     return "How far the hand can bend a stake: by dragging it, with the pitch and mod wheels, or with aftertouch.";
            case pBody:      return "How much the hollow under each stake sounds.";
            case pYardTime:  return "How long the yard takes to fall silent.";
            case pWidth:     return "How far apart the stakes stand.";
            case pVelocity:  return "How much a key's velocity changes the hit.";
            case pTakes:     return "New each hit: every hit differs. The same: they are all alike. Eight in turn: eight takes, round and round.";
            case pVary:      return "How much hits differ in strength and spot.";
            case pVolume:    return "Level, before the limiter that keeps the output under 0 dB.";
            default:         return i >= pRandom && i < pRandomEnd ? "How far each hit may move this dial by itself, either way, for that hit only. You can also right-drag the dial." : "";
        }
    }

    // ---------- presets ----------
    struct One { int mat, with; float tune, ring, spot, shape, level; };
    struct All { float bounce = 60, rail = 40, buzz = 0, drive = 15, yard = 22, stones = 1, path = 1, snap = 4, asks = 0, pace = .42f, press = 7, body = 50, yardT = .7f, width = 60, vary = 20; };
    // a row of the pattern: a letter for each step. O S M B a hard open stroke, slap, mute, bass; o s m b a soft one; * drops the stones there (with an open stroke)
    struct Made { const char* name; float volume; All all; One one[kStakes]; const char* rows[kStakes]; };

    namespace detail
    {
        struct Scale { const char* name; int n, note[8]; };
        inline Made make (const char* name, float vol, All all, One like, std::initializer_list<float> notes, std::initializer_list<const char*> rows)
        { Made m { name, vol, all, {}, {} }; int i = 0; for (auto& o : m.one) o = like; for (float n : notes) if (i < kStakes) m.one[i++].tune = n; i = 0; for (auto& r : m.rows) r = ""; for (const char* r : rows) if (i < kStakes) m.rows[i++] = r; return m; }
        inline Made make (const char* name, float vol, All all, std::initializer_list<One> ones, std::initializer_list<const char*> rows)
        { Made m { name, vol, all, {}, {} }; int i = 0; for (const auto& o : ones) if (i < kStakes) m.one[i++] = o; i = 0; for (auto& r : m.rows) r = ""; for (const char* r : rows) if (i < kStakes) m.rows[i++] = r; return m; }
    }
    inline const std::vector<Made>& made()
    {
        static const std::vector<Made> v = []
        {
            using detail::make; const One H { hide, byHand, 60, 54, 50, 0, 0 }, W { wood, byStick, 60, 40, 50, 0, 0 }, I { iron, byStick, 60, 45, 50, 0, -3 }, B { bamboo, byStick, 60, 50, 50, 0, 0 }, T { tongue, byHand, 60, 56, 50, 0, 0 }, C { circuit, byHand, 60, 45, 50, 0, 0 };
            auto with = [] (One o, int by, float ring, float shape = 0, float spot = 50, float level = 0) { o.with = by; o.ring = ring; o.shape = shape; o.spot = spot; o.level = level; return o; }; auto on = [] (One o, float tune, float level = 0) { o.tune = tune; o.level = level; return o; };
            std::vector<Made> a;
            a.push_back (make ("Whole row", 0, {}, { { hide, byHand, 50, 58, 50, 0, 0 }, { hide, byHand, 55, 54, 50, 0, 0 }, { hide, byHand, 59, 50, 50, 0, -1 }, { bamboo, byStick, 62, 50, 50, 0, -4 }, { tongue, byHand, 74, 52, 50, 0, -3 }, { iron, byStick, 73, 34, 50, 0, -8 }, { wood, byStick, 81, 28, 50, 0, -5 }, { wood, byStick, 98, 34, 50, 0, -10 } },
                               { "B.m...m.B.m.....", "....S.......O.O.", ".......o...S...o", "..o..o...o...o..", "o.......o.....o.", "O...m...O...m...", "", "O..O..O...O.O..." }));
            // hands
            a.push_back (make ("Three congas", -1, { 60, 30, 0, 10, 24 }, H, { 47, 52, 57, 45, 50, 55, 60, 64 }, { "......O.........", "B.mSB.O.m.SmB.OO", "...o..S...oS..o." }));
            a.push_back (make ("Bongo fire", 1.5, { 45, 20, 0, 15, 18 }, with (H, byHand, 38, 0, 58), { 62, 69, 57, 64, 71, 74, 76, 79 }, { "..o...o...o.O.O.", "OmsmO.smOmsmO..s" }));
            a.push_back (make ("Tabla pair", -0.5, { 40, 25, 0, 5, 20, 1, 3, 5, 0, .3f, 9 }, { { hide, byHand, 41, 66, 45, 85, 1 }, { hide, byHand, 62, 60, 60, 100, 0 }, { hide, byHand, 62, 60, 35, 100, 0 }, { hide, byHand, 60, 60, 60, 100, 0 }, { hide, byHand, 65, 60, 60, 100, 0 }, { hide, byHand, 67, 60, 60, 100, 0 }, { hide, byHand, 69, 60, 60, 100, 0 }, { hide, byHand, 74, 60, 60, 100, 0 } },
                               { "B...B.b.B...m.b.", "O.m.....O.m.o.mm", "....O.o.....O..." }));
            a.push_back (make ("Talking drum", -5.5, { 50, 20, 0, 20, 26, 1, 3, 5, 0, .35f, 12 }, with (H, byStick, 60, 15, 40), { 50, 52, 55, 57, 60, 62, 64, 67 }, { "O..o......O.....", "...o..O.........", "......o.O...o.o.", "............O..O" }));
            a.push_back (make ("Night council", -6.5, { 70, 60, 0, 25, 45, 1, 1, 2, 0, .8f, 5, 70, 1.6f }, with (H, byMallet, 72), { 36, 41, 43, 48, 50, 53, 55, 60 }, { "O.......O..o....", "......O.......O.", "", "...o.......o...." }));
            // wood
            a.push_back (make ("Clave and blocks", 0.5, { 55, 10, 0, 10, 20 }, { { wood, byStick, 99, 36, 50, 0, -5 }, { wood, byStick, 80, 26, 50, 0, 0 }, { wood, byStick, 75, 28, 50, 0, 0 }, { wood, byStick, 70, 30, 50, 0, 0 }, { wood, byStick, 87, 24, 50, 0, -2 }, { wood, byMallet, 50, 62, 50, 100, 2 }, { wood, byMallet, 55, 60, 50, 100, 2 }, { wood, byMallet, 57, 58, 50, 100, 2 } },
                               { "O..O..O...O.O...", "o.o..o..o...oo..", "...o...o..o....o", "", "", "O......o........", "...o......o....o", "........O...o..." }));
            a.push_back (make ("Log song", 0.5, { 60, 50, 0, 15, 28 }, with (W, byMallet, 66, 100), { 45, 48, 50, 52, 55, 57, 60, 62 }, { "O.......O.......", "", "...o.......o....", "", "......O.......o.", ".o.......o......", "....o.......O...", "..........o....." }));
            a.push_back (make ("Marimba row", -1, { 65, 45, 0, 0, 25, 2, 2, 4 }, with (W, byMallet, 74, 100, 45), { 57, 60, 62, 64, 67, 69, 72, 74 }, { "O.....o...O.....", "", "..o.....o.....o.", "", "....O.o.....o...", "", "........O.......", "............O..." }));
            a.push_back (make ("Dry sticks", 7, { 50, 0, 20, 35, 10, 2, 2, 6, 0, .25f }, with (W, byStick, 14, 0, 65), { 76, 79, 83, 86, 88, 91, 95, 98 }, { "O...o...O..o....", "..s...s....s..s.", "", ".o.....o.o......", "", "", "......o........o" }));
            a.push_back (make ("Temple blocks", 3, { 70, 25, 0, 5, 38, 1, 0, 0, 0, .5f, 3, 90, 1.4f }, with (W, byMallet, 48, 30), { 62, 65, 67, 70, 72, 74, 77, 79 }, { "O.........*.....", "...o............", "", "....O...........", "......o.........", "", ".......O........" }));
            // iron
            a.push_back (make ("Cowbell street", 1.5, { 55, 15, 0, 30, 14 }, with (I, byStick, 36), { 73, 78, 69, 81, 85, 88, 90, 93 }, { "O.m.O.m.O.m.O.mm", "..o..o....o..o..", "", "", "......o.......o." }));
            a.push_back (make ("Agogo talk", -2, { 55, 25, 0, 10, 20 }, with (I, byStick, 52, 35), { 81, 86, 77, 74, 88, 93, 96, 98 }, { "O.O...o.O...oo..", "...O.o....O.....", "", "", "..............o." }));
            a.push_back (make ("Small bells", -8, { 75, 90, 0, 0, 40, 2, 2, 0, 0, .7f, 2, 20, 2.2f }, with (I, byMallet, 78, 100, 45), { 69, 72, 74, 76, 79, 81, 84, 86 }, { "O...............", "", "......o.........", "", "...........o....", "", "", "..*............." }));
            a.push_back (make ("Forge row", 0.5, { 45, 40, 25, 45, 30, 1, 1, 4 }, with (I, byStick, 40, 0, 70), { 52, 55, 59, 62, 66, 71, 74, 80 }, { "O.......O.......", "....O.......O..o", "..o...o...o...o.", "", "", ".......s.......s" }));
            a.push_back (make ("Rust chimes", -6, { 85, 100, 45, 15, 42, 3, 2, 0, 0, .9f, 2, 30, 2.6f, 90 }, with (I, byStick, 70, 60, 55), { 64, 67, 71, 74, 76, 79, 83, 86 }, { "*...............", "", "", "", "........*......." }));
            // bamboo
            a.push_back (make ("Bamboo tubes", -3, { 60, 30, 0, 5, 24 }, B, { 57, 60, 62, 64, 67, 69, 72, 74 }, { "O.......O.......", "", "...o......o.....", "..O..o......o...", "......O.......o.", "............O...", "", "" }));
            a.push_back (make ("Clay jars", -4, { 50, 20, 0, 10, 26, 1, 3, 5, 0, .3f, 9 }, with (B, byHand, 60, 100), { 38, 43, 45, 50, 52, 55, 57, 62 }, { "B.....B...B.....", "", "...o........o...", "....S...m...S.m.", "", ".......o......o." }));
            a.push_back (make ("Rain pipes", -3, { 80, 55, 0, 0, 45, 3, 2, 0, 0, .55f, 2, 60, 2.0f, 95, 35 }, with (B, byStick, 46, 20, 60), { 67, 69, 72, 74, 76, 79, 81, 84 }, { "*...............", "", "", "..........*....." }));
            // tongues
            a.push_back (make ("Thumb piano", -2.5, { 65, 55, 35, 5, 20 }, T, { 60, 64, 67, 69, 71, 72, 74, 76 }, { "O.......O.......", "..........o.....", "..o......o..o...", ".......o........", "...o...........o", ".....o..........", "", "" }));
            a.push_back (make ("Steel tongues", -8.5, { 80, 100, 0, 0, 38, 2, 2, 2, 0, .7f, 2, 40, 1.9f }, with (T, byMallet, 78, 100, 45), { 55, 59, 62, 64, 66, 67, 69, 71 }, { "O.......O.......", "", "...o.......o....", "", "......O.........", "", "............o...", "..............o." }));
            a.push_back (make ("Rattling tines", -4.5, { 50, 40, 100, 30, 16, 1, 1, 5 }, with (T, byHand, 48, 10, 66), { 48, 51, 53, 55, 58, 60, 63, 65 }, { "O..o....O..o....", "", "......O.......O.", "..o.......o.....", "", "....O.......O..." }));
            a.push_back (make ("Music box", -6.5, { 90, 70, 0, 0, 36, 2, 0, 4, 0, .5f, 2, 20, 1.5f }, with (T, byStick, 60, 0, 72), { 84, 88, 91, 93, 95, 96, 100, 103 }, { "*...............", "", "", "", "", "........*......." }));
            // circuits
            a.push_back (make ("Circuit congas", -1.5, { 55, 0, 0, 20, 12 }, { on (C, 45), on (C, 52), on (C, 59), on (C, 64), { circuit, byHand, 73, 42, 50, 50, -7 }, { circuit, byHand, 67, 36, 50, 100, -6 }, { circuit, byHand, 81, 20, 50, 25, -6 }, { circuit, byHand, 88, 14, 50, 25, -6 } },
                               { "O.......O..o....", "...O.o......O...", "......o.o.S...OO", "", "..o...m...o...m.", ".......O........", ".o..o..o..o..o..", "" }));
            a.push_back (make ("Zap yard", 3.5, { 70, 0, 0, 40, 30, 2, 4, 4, 0, .4f, 12 }, with (C, byHand, 34, 90), { 48, 55, 60, 62, 67, 72, 74, 79 }, { "O.....*.....O...", "", "...s............", "..........S....." }));
            a.push_back (make ("Blip row", 1.5, { 85, 0, 0, 10, 30, 3, 4, 4, 0, .5f, 2, 50, .9f, 90 }, with (C, byHand, 22, 22), { 72, 75, 77, 79, 82, 84, 87, 89 }, { "*.......*......." }));
            // stones
            a.push_back (make ("Falling stone", 3, { 72, 45, 0, 10, 32, 1, 1, 0, 0, .55f, 3, 50, 1.1f }, { on (W, 57), on (W, 62), on (H, 57), on (B, 64), on (T, 69), on (B, 71), on (I, 81, -6), on (W, 88, -2) }, { "*...............", "", "", "", "", "", "", "........*......." }));
            a.push_back (make ("Two arguments", -3, { 78, 30, 0, 20, 24, 2, 2, 4, 0, .5f }, { on (H, 48), on (W, 74), on (H, 55), on (I, 74, -7), on (H, 60), on (W, 81), on (B, 67), on (W, 86, -3) }, { "*...............", "", "........*......." }));
            a.push_back (make ("Never still", -9.5, { 100, 40, 0, 10, 28, 3, 2, 4, 0, .45f, 2, 50, .9f, 80 }, with (T, byStick, 52, 40), { 57, 60, 64, 65, 67, 69, 72, 76 }, { "*..............." }));
            a.push_back (make ("Marble stairs", 3.5, { 84, 35, 0, 0, 42, 1, 0, 0, 0, .36f, 2, 60, 1.8f }, with (W, byStick, 46, 60, 55), { 84, 81, 79, 76, 74, 72, 69, 67 }, { "*...............", "", "", "", "........*......." }));
            a.push_back (make ("Stone clock", -2, { 100, 20, 0, 15, 20, 2, 4, 2, 0, .5f }, { on (H, 45), on (W, 88), on (I, 85, -8), on (H, 52), on (W, 83), on (B, 62), on (H, 57), on (I, 90, -8) }, { "*...............", "", "", "....S.......S...", "", "", "......o......o.." }));
            a.push_back (make ("Avalanche", -1.5, { 88, 50, 30, 45, 40, 3, 2, 0, 1, .7f, 5, 70, 1.5f, 85, 40 }, { on (H, 40), on (W, 60), on (H, 47), on (B, 52), on (H, 52), on (W, 71), on (I, 66, -6), on (W, 79) }, { "O.......O.....O.", "", "....O...........", "", "...........O...." }));
            return a;
        }();
        return v;
    }
    constexpr int kNumPresets = 32;
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> v = []
        {
            std::vector<sk::Preset> a;
            for (const auto& m : made())
            {
                sk::Preset p { m.name, {} };
                for (int i = 0; i < kStakes; ++i) { const auto& o = m.one[i]; const float q[kNumOne] = { (float) o.mat, (float) o.with, o.tune, o.ring, o.spot, o.shape, o.level }; for (int w = 0; w < kNumOne; ++w) p.values.push_back ({ at (i, w), q[w] }); }
                const auto& q = m.all; for (const auto& s : { std::pair<int, float> { pBounce, q.bounce }, { pRail, q.rail }, { pBuzz, q.buzz }, { pDrive, q.drive }, { pYard, q.yard }, { pStones, q.stones }, { pPath, q.path }, { pSnap, q.snap }, { pThrow, q.asks }, { pPace, q.pace }, { pPress, q.press }, { pBody, q.body }, { pYardTime, q.yardT }, { pWidth, q.width }, { pVary, q.vary }, { pVolume, m.volume } }) p.values.push_back (s);
                a.push_back (std::move (p));
            }
            return a;
        }();
        return v;
    }
    inline const Made& presetMade (int i) { return made()[(size_t) std::clamp (i, 0, kNumPresets - 1)]; }
    // the stake a preset is about: the first its pattern strikes
    inline int presetStake (int i) { const auto& m = presetMade (i); for (int s = 0; s < 32; ++s) for (int r = 0; r < kStakes; ++r) if ((int) std::char_traits<char>::length (m.rows[r]) > s && m.rows[r][s] != '.') return r; return 0; }

    // ---------- the steps: a row is a stake, a step's stroke is its row value, a mark drops the stones there ----------
    constexpr int kFirstKey = 36;
    inline void preparePattern (sk::steps::Pattern& p) { p.tuned = true; p.voices = kStakes; p.strokes = kNumStrokes; p.markAlone = true; p.note.store (kFirstKey); }
    inline void showOff (sk::steps::Pattern& p, int preset)
    {
        p.clear(); p.length.store (16); p.rate.store (3); p.swing.store (0); p.note.store (kFirstKey); const auto& m = presetMade (preset);
        for (int r = 0; r < kStakes; ++r) for (int i = 0; m.rows[r][i] != 0 && i < 32; ++i)
        {
            const char ch = m.rows[r][i]; if (ch == '.') continue; const int c = sk::steps::Pattern::cell (r, i); const bool hard = ch < 'a';
            const char low = hard ? (char) (ch + 32) : ch; p.on[c].store (ch == '*' ? 0 : 1); p.mark[c].store (ch == '*' ? 1 : 0); p.row[c].store ((std::uint8_t) (ch == '*' ? open : low == 's' ? slap : low == 'm' ? mute : low == 'b' ? bass : open)); p.velocity[c].store (ch == '*' ? 118 : hard ? 116 : 78);
        }
    }

    // ---------- the keys ----------
    enum KeyKind { keyNone = 0, keyStake, keyLast, keyStone, keyCatch, keyTune, keyStoneAt };
    struct Key { int kind, stake, stroke; };
    // 36 to 43 the stakes, open. The same stakes an octave lower (24 to 31) slapped, two octaves lower (12 to 19) muted, three (0 to 7) with the bass stroke. 44 mutes and 45 is the bass of the stake struck last, 46 drops the stones on it, 47 catches them.
    inline int keyFor (int stake, int stroke) { return kFirstKey + stake - 12 * std::clamp (stroke, 0, 3); }
    // 48 and up play the stake struck last as a melody.
    // 8 to 11 and 20 to 23 drop the stones on stake 1 to 8 (46 drops them on the stake struck last): what a marked step is in a MIDI file
    inline int stoneKey (int stake) { stake = std::clamp (stake, 0, 7); return stake < 4 ? 8 + stake : 16 + stake; }
    inline Key keyOf (int note)
    {
        if (note >= 0 && note <= 7) return { keyStake, note, bass };
        if (note >= 12 && note <= 19) return { keyStake, note - 12, mute };
        if (note >= 24 && note <= 31) return { keyStake, note - 24, slap };
        if (note >= 36 && note <= 43) return { keyStake, note - 36, open };
        if (note == 44) return { keyLast, 0, mute };
        if (note == 45) return { keyLast, 0, bass };
        if (note >= 8 && note <= 11) return { keyStoneAt, note - 8, open };
        if (note >= 20 && note <= 23) return { keyStoneAt, note - 16, open };
        if (note == 46) return { keyStone, 0, open };
        if (note == 47) return { keyCatch, 0, open };
        if (note >= 48) return { keyTune, 0, open };
        return { keyNone, 0, open };
    }
    // a step as it is written into a MIDI file: the stroke's key, and for a mark the key of its own stake's stones at the step's strength
    inline void midiEdit (sk::steps::Hit& h) { h.note = keyFor (h.lane, h.stroke); h.markNote = stoneKey (h.lane); h.markVelocity = h.velocity; h.markLast = true; }

    // ---------- the window's values in the machine's own units ----------
    inline double hzOf (double note) { return 440.0 * std::exp2 ((note - 69.0) / 12.0); }
    inline double ringOf (int mat, double u) { static constexpr double lo[kNumMaterials] = { 0.06, 0.03, 0.06, 0.05, 0.10, 0.03 }, hi[kNumMaterials] = { 4.0, 2.0, 8.0, 2.0, 8.0, 3.0 }; return lo[mat] * std::pow (hi[mat] / lo[mat], std::clamp (u, 0.0, 1.0)); }
    inline Skin skinOf (const float* v, int i)
    {
        Skin s; s.material = std::clamp ((int) std::lround (v[at (i, oMat)]), 0, kNumMaterials - 1); s.hz = hzOf (v[at (i, oTune)]); s.ring = ringOf (s.material, v[at (i, oRing)] * 0.01); s.lean = (v[at (i, oSpot)] - 50.0) / 50.0;
        s.shape = v[at (i, oShape)] * 0.01; if (s.material == hide) { s.loaded = s.shape; s.shape = 0; s.sag = 0.35 * (1 - 0.8 * s.loaded); s.dark = 0.72 + 0.2 * s.loaded; } s.buzz = v[pBuzz] * 0.01; s.body = v[pBody] * 0.01; s.range = v[pPress]; s.pressLoss = 0.45; return s;
    }
}
