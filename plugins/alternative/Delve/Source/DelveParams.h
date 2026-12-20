#pragma once

// Delve parameter table and presets: eight places for a D&D session (a tavern, a forest, a dungeon, a dragon's lair...), each a
// synthesized bed (drone, air, weight, the terrain's textures), events and a creature, with a danger that builds, a battle in rounds
// (initiative, rounds, bloodied, victory), a rest, travel between places and eight cues. Nothing here uses a recording.

#include "SkParams.h"
#include <deque>
#include <string>
#include <vector>

namespace dlv
{
    constexpr int kLoc = 8;       // places
    constexpr int kLP  = 18;      // settings of one place

    // 1.5: names for a D&D table. The first ten kinds, six creatures and nine event kinds keep their old sound and number (projects
    // and presets that chose them still get them); the rest are new.
    constexpr int kKinds = 16, kEnemies = 9, kEvents = 12, kStates = 6;
    inline const char* const kKindNames[kKinds]  = { "Cavern", "Crypt", "Forest", "Swamp", "Storm", "Coast", "Ruins", "Castle Hall", "Abyss", "Mountain Pass",
                                                     "Tavern", "Dungeon", "Wizard Tower", "Feywild", "Underdark", "Dragon's Lair" };
    inline const char* const kChordNames[8]    = { "Root", "Fifth", "Minor", "Diminished", "Cluster", "Sus", "Octaves", "Tritone" };
    inline const char* const kEventNames[kEvents] = { "Mixed", "Drips", "Creaks", "Knocks", "Whispers", "Scrapes", "Bells", "Roars", "Chains", "Birds", "Frogs", "Clinks" };
    inline const char* const kEnemyNames[kEnemies] = { "None", "Ghost", "Spiders", "Beast", "Stalker", "Orc Horde", "Undead", "Dragon", "Aberration" };
    inline const char* const kTravelNames[4]   = { "Fade", "Door", "Stinger", "Cut" };
    inline const char* const kStateNames[kStates] = { "EXPLORING", "UNEASY", "HUNTED", "COMBAT", "AFTERMATH", "RESTING" };
    // the eight table cues (one-shots)
    inline const char* const kPadNames[8]      = { "CRIT HIT", "CRIT MISS", "TRAP", "DOOR", "SECRET", "SPELL", "REVEAL", "ROAR" };
    inline const char* const kPadTips[8]       = { "A critical hit: a blade bites into steel and bone, with a heavy thump.",
                                                   "A critical miss: a wild swing at the air, then a dropped weapon clattering on stone.",
                                                   "A trap is sprung: a click, a rattle of chain and a slam.",
                                                   "A heavy door: the latch, a long creak and the thud of it opening.",
                                                   "A secret is found: a rising shimmer and a bell.",
                                                   "A spell is cast: a rush of air that rises into a burst of light and a boom.",
                                                   "A dramatic reveal: a dread sting, a dissonant swell and a hit.",
                                                   "A dragon roars: a huge throat, a roar on top and the ground rumbling." };

    enum Global
    {
        pLoc, pTravel, pTravelTime,
        pTension, pThreat, pRise, pFall,
        pCombat, pBpm, pCombatLevel, pDuck, pAfter,
        pLoop, pSeed, pOneLevel, pWidth, pRun,
        pDry, pOutput, pCeiling,
        kGlobals
    };

    enum LocParam
    {
        lKind, lLevel, lDrone, lRoot, lChord, lAir, lWeight, lDark, lMotion,
        lEvRate, lEvKind, lEvLevel, lDist,
        lEnemy, lEnLevel, lDread, lSpace, lVar
    };

    constexpr int lp (int loc, int k) { return kGlobals + loc * kLP + k; }
    // 1.5: the encounter (after the places, so every older parameter keeps its number for the Summoner Link and automation)
    enum Encounter { pRound = kGlobals + kLoc * kLP, pRoundSwell, pBloodied, pRest, kParamsEnd };
    constexpr int kNumParams = kParamsEnd;

    // 0..7 the table cues; Initiative, Next Round and Victory play their cue (the editor also sets Combat and Round)
    enum Command { cmdPad0 = 0, cmdResolve = 10, cmdInitiative = 11, cmdRound = 12, cmdVictory = 13 };
    enum State { sCalm = 0, sUneasy, sHunted, sCombat, sAftermath, sResting };

    inline const char* keep (const std::string& s)
    {
        static std::deque<std::string> store;
        store.push_back (s);
        return store.back().c_str();
    }

    // the defaults of each place (a small crawl): kind, root, chord, dread, enemy
    struct LocDef { int kind, root, chord, dread, enemy, evKind; };
    inline const LocDef kLocDefs[kLoc] =
    {
        { 10, 7, 5,  5, 0, 0 },   // Tavern (the party sets out)
        { 2,  7, 0, 15, 3, 0 },   // Forest (a beast)
        { 11, 2, 2, 35, 2, 0 },   // Dungeon (spiders)
        { 1,  2, 2, 50, 6, 0 },   // Crypt (undead)
        { 0,  3, 1, 30, 5, 0 },   // Cavern (an orc horde)
        { 14, 1, 4, 60, 8, 0 },   // Underdark (an aberration)
        { 12, 9, 6, 30, 1, 0 },   // Wizard Tower (a ghost)
        { 15, 0, 3, 80, 7, 0 },   // Dragon's Lair
    };

    inline const std::vector<sk::ParamInfo>& paramVec()
    {
        static const std::vector<sk::ParamInfo> v = []
        {
            std::vector<sk::ParamInfo> p =
            {
                sk::cont   ("loc",       "Place",     1.0f, 8.0f, 1.0f, 1.0f, 0, ""),
                sk::choice ("travel",    "Travel",       kTravelNames, 0),
                sk::cont   ("travelt",   "Travel Time",  0.2f, 30.0f, 0.1f, 5.0f, 1, "s", 6.0f),
                sk::cont   ("tension",   "Tension",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
                sk::cont   ("threat",    "Menace",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
                sk::cont   ("rise",      "Tension Rise", 1.0f, 120.0f, 1.0f, 20.0f, 0, "s", 20.0f),
                sk::cont   ("fall",      "Tension Fall", 1.0f, 120.0f, 1.0f, 8.0f, 0, "s", 20.0f),
                sk::toggle ("combat",    "Combat",       false),
                sk::cont   ("bpm",       "Battle Tempo", 70.0f, 180.0f, 1.0f, 112.0f, 0, "bpm"),
                sk::cont   ("combatlvl", "Battle Level", -24.0f, 6.0f, 0.1f, -3.0f, 1, "dB"),
                sk::cont   ("duck",      "Duck",         0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
                sk::cont   ("after",     "Aftermath",    0.0f, 60.0f, 1.0f, 14.0f, 0, "s", 15.0f),
                sk::cont   ("loop",      "Loop Length",  8.0f, 40.0f, 0.5f, 20.0f, 1, "s", 20.0f),
                sk::cont   ("seed",      "Seed",         0.0f, 999.0f, 1.0f, 7.0f, 0, ""),
                sk::cont   ("onelvl",    "Cue Level", -24.0f, 6.0f, 0.1f, -2.0f, 1, "dB"),
                sk::cont   ("width",     "Width",        0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
                sk::toggle ("run",       "Run",          true),
                sk::cont   ("dry",       "Dry",          0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
                sk::cont   ("output",    "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
                sk::cont   ("ceiling",   "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
            };
            for (int l = 0; l < kLoc; ++l)
            {
                const auto& d = kLocDefs[l];
                auto id = [l] (const char* s) { return keep ("l" + std::to_string (l + 1) + s); };
                auto nm = [l] (const char* s) { return keep ("Place " + std::to_string (l + 1) + " " + s); };
                p.push_back (sk::choice (id ("kind"),   nm ("Terrain"),        kKindNames, d.kind));
                p.push_back (sk::cont   (id ("level"),  nm ("Bed Level"),   -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"));
                p.push_back (sk::cont   (id ("drone"),  nm ("Drone"),       0.0f, 100.0f, 1.0f, 60.0f, 0, "%"));
                p.push_back (sk::cont   (id ("root"),   nm ("Root"),        0.0f, 24.0f, 1.0f, (float) d.root, 0, "st"));
                p.push_back (sk::choice (id ("chord"),  nm ("Chord"),       kChordNames, d.chord));
                p.push_back (sk::cont   (id ("air"),    nm ("Air"),         0.0f, 100.0f, 1.0f, 55.0f, 0, "%"));
                p.push_back (sk::cont   (id ("weight"), nm ("Weight"),      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"));
                p.push_back (sk::cont   (id ("dark"),   nm ("Dark"),        0.0f, 100.0f, 1.0f, 40.0f, 0, "%"));
                p.push_back (sk::cont   (id ("motion"), nm ("Motion"),      0.0f, 100.0f, 1.0f, 40.0f, 0, "%"));
                p.push_back (sk::cont   (id ("evrate"), nm ("Event Rate"),  0.0f, 60.0f, 0.1f, 8.0f, 1, "/min", 10.0f));
                p.push_back (sk::choice (id ("evkind"), nm ("Event Kind"),  kEventNames, d.evKind));
                p.push_back (sk::cont   (id ("evlvl"),  nm ("Event Level"), -24.0f, 6.0f, 0.1f, -3.0f, 1, "dB"));
                p.push_back (sk::cont   (id ("dist"),   nm ("Distance"),    0.0f, 100.0f, 1.0f, 60.0f, 0, "%"));
                p.push_back (sk::choice (id ("enemy"),  nm ("Creature"),       kEnemyNames, d.enemy));
                p.push_back (sk::cont   (id ("enlvl"),  nm ("Creature Level"), -24.0f, 6.0f, 0.1f, -4.0f, 1, "dB"));
                p.push_back (sk::cont   (id ("dread"),  nm ("Danger"),       0.0f, 100.0f, 1.0f, (float) d.dread, 0, "%"));
                p.push_back (sk::cont   (id ("space"),  nm ("Space"),       0.0f, 100.0f, 1.0f, 35.0f, 0, "%"));
                p.push_back (sk::cont   (id ("var"),    nm ("Variation"),   0.0f, 99.0f, 1.0f, (float) (l * 11), 0, ""));
            }
            p.push_back (sk::cont   ("round",      "Round",       1.0f, 20.0f, 1.0f, 1.0f, 0, ""));
            p.push_back (sk::cont   ("roundswell", "Round Swell", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"));
            p.push_back (sk::toggle ("bloodied",   "Bloodied",    false));
            p.push_back (sk::toggle ("rest",       "Rest",        false));
            return p;
        }();
        return v;
    }
    inline const sk::ParamInfo* paramTable() { return paramVec().data(); }

    inline std::vector<sk::Preset> makePresets()
    {
        using V = std::vector<std::pair<int, float>>;
        std::vector<sk::Preset> ps;
        auto add = [&] (const char* name, V v) { ps.push_back ({ name, v }); };
        // one place: kind, root, chord, dread, enemy, drone, air, weight, dark, motion, events/min, event kind
        auto place = [] (V& v, int l, int kind, int root, int chord, int dread, int enemy, int drone, int air, int weight, int dark, int motion, float ev, int evk)
        {
            v.push_back ({ lp (l, lKind), (float) kind });     v.push_back ({ lp (l, lRoot), (float) root });
            v.push_back ({ lp (l, lChord), (float) chord });   v.push_back ({ lp (l, lDread), (float) dread });
            v.push_back ({ lp (l, lEnemy), (float) enemy });   v.push_back ({ lp (l, lDrone), (float) drone });
            v.push_back ({ lp (l, lAir), (float) air });       v.push_back ({ lp (l, lWeight), (float) weight });
            v.push_back ({ lp (l, lDark), (float) dark });     v.push_back ({ lp (l, lMotion), (float) motion });
            v.push_back ({ lp (l, lEvRate), ev });             v.push_back ({ lp (l, lEvKind), (float) evk });
        };
        // 1.3: a place's own bed level, event level, distance, enemy level, space and variation
        auto extras = [] (V& v, int l, float bed, float evl, float dist, float enl, float space, float var)
        {
            v.push_back ({ lp (l, lLevel), bed });     v.push_back ({ lp (l, lEvLevel), evl });
            v.push_back ({ lp (l, lDist), dist });     v.push_back ({ lp (l, lEnLevel), enl });
            v.push_back ({ lp (l, lSpace), space });   v.push_back ({ lp (l, lVar), var });
        };
        auto G = [] (V& v, float threat, float after, float loop, float seed, float oneLvl, float width)
        {
            v.push_back ({ pThreat, threat }); v.push_back ({ pAfter, after }); v.push_back ({ pLoop, loop });
            v.push_back ({ pSeed, seed });     v.push_back ({ pOneLevel, oneLvl }); v.push_back ({ pWidth, width });
        };
        add ("Delve", {});
        { V v;   // the keep: cold stone, then up
            place (v, 0, 0, 2, 1, 15, 1, 55, 40, 70, 55, 35, 7, 1);
            place (v, 1, 1, 0, 2, 45, 3, 75, 15, 60, 60, 45, 5, 4);
            place (v, 2, 9, 5, 0, 20, 0, 25, 80, 45, 35, 50, 3, 7);
            place (v, 3, 7, 7, 6, 35, 2, 70, 10, 40, 45, 35, 4, 6);
            place (v, 4, 6, 9, 5, 40, 4, 40, 65, 30, 40, 45, 6, 8);
            place (v, 5, 8, 1, 4, 80, 5, 100, 0, 100, 65, 60, 4, 2);
            place (v, 6, 0, 4, 3, 55, 3, 60, 30, 80, 70, 40, 6, 3);
            place (v, 7, 1, 11, 3, 90, 5, 85, 25, 70, 55, 70, 8, 4);
            const float bd[8] = { -1, -2, 0, -2, -1, -3, -2, -3 }; const float ev[8] = { -3, -5, -2, -4, -3, -6, -4, -5 };
            const float ds[8] = { 45, 60, 85, 50, 65, 35, 40, 55 }; const float en[8] = { -4, -3, -5, -4, -3, -2, -3, -2 };
            const float sp[8] = { 55, 70, 80, 65, 60, 45, 50, 75 }; const float vr[8] = { 3, 17, 29, 41, 53, 65, 77, 89 };
            for (int l = 0; l < kLoc; ++l) extras (v, l, bd[l], ev[l], ds[l], en[l], sp[l], vr[l]);
            G (v, 60, 24, 24, 313, -4, 85); v.push_back ({ pTravelTime, 6 });
            add ("Haunted Keep", v); }
        { V v;
            place (v, 0, 2, 7, 0, 10, 0, 15, 70, 25, 30, 55, 3, 1);
            place (v, 1, 2, 5, 1, 18, 2, 20, 80, 30, 25, 60, 5, 2);
            place (v, 2, 3, 5, 1, 40, 1, 55, 45, 50, 45, 40, 6, 5);
            place (v, 3, 4, 7, 5, 30, 0, 30, 100, 65, 40, 70, 3, 1);
            place (v, 4, 9, 2, 6, 25, 0, 30, 85, 55, 35, 55, 2, 7);
            place (v, 5, 0, 3, 1, 45, 3, 55, 40, 70, 55, 40, 7, 1);
            place (v, 6, 6, 9, 2, 55, 4, 50, 60, 35, 40, 50, 6, 8);
            place (v, 7, 3, 3, 3, 75, 5, 65, 40, 60, 55, 60, 8, 4);
            const float bd[8] = { -3, -3, -2, 0, -1, -2, -2, -2 }; const float ev[8] = { -4, -3, -3, -5, -3, -4, -4, -4 };
            const float ds[8] = { 80, 70, 55, 90, 85, 50, 60, 45 }; const float en[8] = { -5, -4, -4, -5, -5, -3, -4, -3 };
            const float sp[8] = { 70, 65, 50, 85, 90, 55, 60, 50 }; const float vr[8] = { 8, 19, 30, 41, 52, 63, 74, 85 };
            for (int l = 0; l < kLoc; ++l) extras (v, l, bd[l], ev[l], ds[l], en[l], sp[l], vr[l]);
            G (v, 40, 10, 32, 21, -3, 100); v.push_back ({ pTravelTime, 8 });
            add ("Wild Frontier", v); }
        { V v;
            place (v, 0, 5, 4, 0, 12, 0, 25, 85, 70, 40, 100, 3, 1);
            place (v, 1, 0, 2, 1, 30, 1, 50, 40, 85, 55, 40, 8, 1);
            place (v, 2, 7, 0, 6, 40, 0, 80, 10, 50, 40, 40, 4, 6);
            place (v, 3, 8, 3, 3, 55, 2, 90, 5, 90, 70, 55, 3, 4);
            place (v, 4, 1, 1, 2, 60, 3, 70, 20, 70, 60, 45, 5, 4);
            place (v, 5, 5, 7, 7, 75, 5, 55, 55, 95, 55, 80, 6, 8);
            place (v, 6, 0, 0, 4, 85, 5, 85, 20, 100, 70, 50, 7, 3);
            place (v, 7, 8, 5, 4, 100, 5, 100, 0, 100, 75, 70, 6, 2);
            const float bd[8] = { -2, -1, 0, -1, -1, -3, -2, -3 }; const float ev[8] = { -4, -5, -3, -5, -4, -3, -4, -6 };
            const float ds[8] = { 70, 40, 55, 50, 45, 60, 35, 30 }; const float en[8] = { -5, -4, -5, -4, -3, -4, -3, -3 };
            const float sp[8] = { 75, 60, 85, 50, 55, 80, 60, 90 }; const float vr[8] = { 2, 13, 24, 35, 46, 57, 68, 79 };
            for (int l = 0; l < kLoc; ++l) extras (v, l, bd[l], ev[l], ds[l], en[l], sp[l], vr[l]);
            G (v, 65, 22, 28, 606, -4, 90); v.push_back ({ pCombatLevel, -5 }); v.push_back ({ pTravelTime, 6 });
            add ("Sunken Temple", v); }
        { V v;
            for (int l = 0; l < kLoc; ++l) place (v, l, l == 3 ? 4 : (l % 2 ? 6 : 9), l * 2, l % 2 ? 5 : 0, 35 + 7 * l, l % 6, 25, 90, 50, 30, 60, 5, l % 2 ? 8 : 5);
            for (int l = 0; l < kLoc; ++l) extras (v, l, -3.f, -3.f, 40.f + 5 * l, -3.f, 45.f, 10.f * l + 5);
            G (v, 85, 8, 16, 944, -3, 85); v.push_back ({ pCombatLevel, -4 }); v.push_back ({ pBpm, 126 }); v.push_back ({ pDuck, 65 });
            add ("Siege Night", v); }
        { V v;
            for (int l = 0; l < kLoc; ++l) place (v, l, 8, l * 3, 4, 70 + 4 * l, 5, 100, 0, 100, 60 + 3 * l, 70, 3, 4);
            for (int l = 0; l < kLoc; ++l) extras (v, l, -2.f, -6.f, 30.f, -3.f, 70.f + 3 * l, 9.f * l + 3);
            G (v, 90, 40, 36, 666, -6, 70); v.push_back ({ pDuck, 40 });
            add ("Nothing Below", v); }
        { V v;
            for (int l = 0; l < kLoc; ++l) place (v, l, 0, l, 1, 20, 0, 40, 40, 60, 50, 30, 6, 1);
            for (int l = 0; l < kLoc; ++l) extras (v, l, -4.f, -5.f, 70.f, -6.f, 60.f, 4.f * l + 1);
            G (v, 15, 8, 24, 48, -6, 75);
            add ("Quiet Caverns", v); }
        { V v; v.push_back ({ pTension, 60 }); v.push_back ({ pRise, 6 }); v.push_back ({ pFall, 20 });
            G (v, 75, 36, 30, 77, -5, 85);
            add ("Slow Dread", v); }
        { V v; v.push_back ({ pCombat, 1 }); v.push_back ({ pBpm, 138 }); v.push_back ({ pDuck, 70 });
            G (v, 90, 10, 16, 138, -2, 85); v.push_back ({ pCombatLevel, -2 });
            add ("Fight Now", v); }
        { V v; v.push_back ({ pTravel, 1 }); v.push_back ({ pTravelTime, 4 });
            G (v, 35, 14, 24, 5, -3, 90); v.push_back ({ pLoc, 2 });
            add ("Doors Between Rooms", v); }
        { V v; v.push_back ({ pTravel, 2 }); v.push_back ({ pTravelTime, 2 });
            G (v, 60, 6, 16, 12, -3, 80); v.push_back ({ pDuck, 60 });
            add ("Stinger Cuts", v); }
        // 1.2: presets that use the globals and each place's own levels, distance, space and variation
        { V v;   // a long crawl: quiet beds, close enemies, a long aftermath
            place (v, 0, 0, 2, 1, 20, 1, 50, 45, 65, 55, 35, 6, 1);
            place (v, 1, 1, 0, 2, 50, 3, 70, 20, 60, 60, 45, 5, 4);
            place (v, 2, 6, 7, 5, 35, 2, 40, 60, 40, 45, 45, 5, 6);
            v.push_back ({ pLoc, 2 }); v.push_back ({ pThreat, 70 }); v.push_back ({ pCombatLevel, -6 }); v.push_back ({ pAfter, 30 });
            v.push_back ({ pLoop, 28 }); v.push_back ({ pSeed, 314 }); v.push_back ({ pOneLevel, -6 }); v.push_back ({ pWidth, 90 }); v.push_back ({ pOutput, -1 });
            for (int l = 0; l < 3; ++l) { v.push_back ({ lp (l, lLevel), -2.f }); v.push_back ({ lp (l, lEvLevel), -5.f }); v.push_back ({ lp (l, lDist), 45.f + 10 * l });
                                          v.push_back ({ lp (l, lEnLevel), -2.f }); v.push_back ({ lp (l, lSpace), 55.f }); v.push_back ({ lp (l, lVar), 12.f * (l + 1) }); }
            add ("Long Crawl, Close Enemies", v); }
        { V v;   // an open place that is mostly air: wide, far, roomy
            place (v, 0, 4, 7, 0, 15, 0, 20, 90, 30, 30, 70, 4, 1);
            place (v, 1, 9, 5, 1, 25, 0, 25, 85, 40, 35, 60, 3, 7);
            v.push_back ({ pLoc, 1 }); v.push_back ({ pThreat, 30 }); v.push_back ({ pLoop, 36 }); v.push_back ({ pSeed, 77 }); v.push_back ({ pOneLevel, -3 }); v.push_back ({ pWidth, 100 }); v.push_back ({ pDry, 100 });
            for (int l = 0; l < 2; ++l) { v.push_back ({ lp (l, lLevel), 1.f }); v.push_back ({ lp (l, lDist), 85.f }); v.push_back ({ lp (l, lSpace), 85.f }); v.push_back ({ lp (l, lEvLevel), -1.f }); v.push_back ({ lp (l, lVar), 40.f + 20 * l }); }
            add ("Far Open Country", v); }
        { V v;   // short loop, loud combat, hot ceiling for a trailer
            place (v, 0, 7, 3, 3, 70, 5, 85, 15, 85, 60, 60, 7, 4);
            v.push_back ({ pLoc, 1 }); v.push_back ({ pThreat, 95 }); v.push_back ({ pCombat, 1 }); v.push_back ({ pBpm, 150 }); v.push_back ({ pCombatLevel, 0 }); v.push_back ({ pDuck, 60 });
            v.push_back ({ pAfter, 6 }); v.push_back ({ pLoop, 12 }); v.push_back ({ pSeed, 900 }); v.push_back ({ pOneLevel, 0 }); v.push_back ({ pCeiling, -2 });
            v.push_back ({ lp (0, lEnLevel), 2.f }); v.push_back ({ lp (0, lDist), 30.f }); v.push_back ({ lp (0, lSpace), 20.f }); v.push_back ({ lp (0, lVar), 5.f });
            add ("Trailer Fight, Short Loop", v); }
        // 1.5: a session for a D&D table
        { V v;   // the tavern, the road and a ruined keep: an evening that starts warm
            place (v, 0, 10, 7, 5, 0, 0, 20, 10, 40, 40, 30, 14, 11);
            place (v, 1, 2, 7, 0, 10, 3, 15, 70, 30, 30, 55, 6, 9);
            place (v, 2, 6, 9, 5, 30, 5, 40, 60, 40, 40, 45, 5, 0);
            place (v, 3, 11, 2, 2, 40, 2, 55, 25, 60, 55, 40, 6, 0);
            place (v, 4, 1, 2, 2, 55, 6, 75, 15, 60, 60, 45, 5, 0);
            place (v, 5, 13, 4, 5, 15, 0, 35, 60, 25, 25, 60, 6, 0);
            place (v, 6, 12, 9, 6, 30, 1, 60, 30, 40, 40, 50, 4, 0);
            place (v, 7, 15, 0, 3, 75, 7, 85, 20, 100, 60, 60, 5, 0);
            const float bd[8] = { -2, -2, -2, -2, -2, -3, -2, -2 }; const float ev[8] = { -6, -4, -4, -4, -4, -4, -5, -4 };
            const float ds[8] = { 35, 75, 60, 50, 55, 70, 45, 45 }; const float en[8] = { -6, -4, -4, -3, -3, -5, -4, -2 };
            const float sp[8] = { 30, 70, 65, 60, 70, 70, 55, 85 }; const float vr[8] = { 4, 15, 26, 37, 48, 59, 70, 81 };
            for (int l = 0; l < kLoc; ++l) extras (v, l, bd[l], ev[l], ds[l], en[l], sp[l], vr[l]);
            G (v, 60, 18, 28, 1220, -3, 90); v.push_back ({ pTravel, 1 }); v.push_back ({ pTravelTime, 5 }); v.push_back ({ pRoundSwell, 60 });
            add ("Tavern to Dragon", v); }
        { V v;   // a single boss room: the dragon is close and the battle grows fast
            place (v, 0, 15, 0, 3, 85, 7, 90, 20, 100, 60, 65, 5, 0);
            extras (v, 0, -6.f, -6.f, 45.f, -5.f, 80.f, 13.f);
            G (v, 90, 20, 24, 451, -2, 90); v.push_back ({ pCombatLevel, -2 }); v.push_back ({ pBpm, 120 }); v.push_back ({ pRoundSwell, 85 }); v.push_back ({ pDuck, 60 });
            add ("Boss Fight: Dragon", v); }
        { V v;   // camp for the night in the woods: a long rest
            place (v, 0, 2, 7, 0, 5, 3, 10, 55, 25, 35, 45, 5, 9);
            extras (v, 0, -2.f, -5.f, 80.f, -5.f, 50.f, 22.f);
            G (v, 30, 14, 32, 88, -4, 95); v.push_back ({ pRest, 1 });
            add ("Camp in the Woods", v); }
        return ps;
    }
    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = makePresets(); return p; }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pRound:      return "The combat round. NEXT ROUND moves it on (and sounds the turn); ROLL INITIATIVE starts it at 1. Each round the battle grows: harder drums, a harsher drone, louder.";
            case pRoundSwell: return "How much the battle grows each round. At 0 every round sounds the same; at 100 it is at its fiercest by round 9.";
            case pBloodied:   return "Someone is badly hurt. Hearing narrows (the highs close, the air thins), a heartbeat pounds through everything, even the fight, and a faint ringing sits on top.";
            case pRest:       return "A rest. The danger goes, creatures stay away, the place settles and warms and a campfire crackles (in the wild, crickets too). Combat ends a rest.";
            default: break;
        }
        if (i >= kGlobals)
        {
            switch ((i - kGlobals) % kLP)
            {
                case lKind:   return "The terrain. It sets the bed (drone, wind, weight, choir and its own textures: rain, surf, fire, crickets, a tavern crowd, bubbling mud or lava), how big and wet the room is, and which events are likely: Cavern, Crypt, Forest, Swamp, Storm, Coast, Ruins, Castle Hall, Abyss, Mountain Pass, Tavern, Dungeon, Wizard Tower, Feywild, Underdark, Dragon's Lair.";
                case lLevel:  return "Level of this place's bed (drone, air, weight and unease).";
                case lDrone:  return "How much of the held chord (the drone) is in the bed. Its notes sit on the loop grid, so it loops without a seam.";
                case lRoot:   return "The note of the drone, in semitones above C1 (a low C is 0, 12 is C2).";
                case lChord:  return "The notes of the drone: Root alone, a Fifth, Minor, Diminished, a Cluster (neighbouring notes beat against each other), Sus, Octaves or a Tritone.";
                case lAir:    return "How much wind, rushing and hiss is in the bed. The kind sets where it sits; Dark closes it.";
                case lWeight: return "How much low end: a sub note, a slow rumble, and the heartbeat that arrives as dread rises.";
                case lDark:   return "How closed the place sounds: it rolls the highs off the whole bed.";
                case lMotion: return "How much the bed slowly breathes and shifts (the drone's loudness, the wind's pitch, the choir's vowel). It repeats once every Loop Length.";
                case lEvRate: return "How many events a minute happen here when it is calm. Dread thins them out and combat all but stops them.";
                case lEvKind: return "What the events are: drips, creaks, knocks, whispers, scrapes, bells, distant roars, chains, birds and owls, frogs, or the clink of mugs and glasses. Mixed picks from the ones this terrain likes.";
                case lEvLevel:return "Level of this place's events.";
                case lDist:   return "How far away events happen: far ones are quieter, darker and sit more in the room.";
                case lEnemy:  return "The creature that lurks here. Nothing is heard below a little danger; as danger and Menace rise it comes closer. A Ghost breathes and whispers, Spiders' legs tick, a Beast snarls, a Stalker's footsteps close in, an Orc Horde howls and chatters, the Undead moan, shuffle and rattle, a Dragon breathes and growls deep below, an Aberration gurgles, whispers and skitters.";
                case lEnLevel:return "Level of this place's creature.";
                case lDread:  return "How dangerous this place is on its own. The Tension dial adds to it; combat takes it to the top, a rest takes it away.";
                case lSpace:  return "How much of this place's events and enemies sit in its room (a big echoing space at 100).";
                case lVar:    return "Which variation of this place: the same number always sounds the same.";
                default:      return "";
            }
        }
        switch (i)
        {
            case pLoc:      return "The place you are in. Moving to another is a Travel: the old place fades out and the new one comes in.";
            case pTravel:   return "How a move sounds. Fade: a crossfade. Door: the old place is shut off behind you and the new one opens up from muffled. Stinger: a hit and a cut. Cut: straight there.";
            case pTravelTime: return "How long the move takes.";
            case pTension:  return "A live tension dial: it adds to the place's own Dread. It builds at Tension Rise and eases at Tension Fall.";
            case pThreat:   return "Menace: how close the creatures dare to come when the danger is high.";
            case pRise:     return "How long tension takes to build when it rises.";
            case pFall:     return "How long tension takes to ease when it falls.";
            case pCombat:   return "Combat: the ambience ducks, war drums and a harsh drone come in, the creature closes in and attacks, events stop. ROLL INITIATIVE switches it on with a cue; VICTORY switches it off with a fanfare. Switching it off starts the aftermath.";
            case pBpm:      return "Tempo of the battle drums. It is rounded so the drums fit the loop exactly.";
            case pCombatLevel: return "Level of the battle layer (drums and the harsh drone).";
            case pDuck:     return "How far the ambience ducks in combat.";
            case pAfter:    return "How long the aftermath lasts once combat ends: creatures stay gone, events return slowly, the drone eases down.";
            case pLoop:     return "How long the bed's loop is. Everything periodic in the bed (the drone, the wind, the breathing) repeats exactly after this long, so the files you drag out loop without a seam. Events do not repeat while you play.";
            case pSeed:     return "Changes every place at once: the noise, the events and the enemies.";
            case pOneLevel: return "Level of the table cues (the eight one-shot pads, Initiative, Next Round and Victory).";
            case pWidth:    return "How wide the bed and the events are spread.";
            case pRun:      return "Off: silent (the track passes through).";
            case pDry:      return "How much of the track's own sound passes through.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            default:        return "";
        }
    }
}
