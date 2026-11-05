#pragma once

// Descent: the run (plain C++, no JUCE, so it can be simulated and tested).
//
// You are a cultist going down through the Catacombs (goblins and
// skeletons). That is the run: one act, eight floors, a boss at the bottom.
// Clearing it opens deeper descents: the Drowned Temple (ghouls, priests, a
// paladin) and the Hall of Heroes (knights, clerics, the Chosen One).
//
// 2.0: the enemies are mix problems. Each one CURSES your sound (Boom, Mud,
// Harsh, Dull, Flat, Spiky, Narrow, Gated: DescentCurse.h) and you hear it.
// Your rites are the chain on your track, and they are the cure: the Ear
// (DescentEar.h) compares your output with the clean input every beat, and
// how well you undo the curse is the damage you deal. What leaks through
// drains your blood. The enemy shows its next move one bar ahead (intent).
// INVOKE a slot (spends 1 of 3 Resolve pips, they refill on the beat) to
// boost that rite for a bar; on the beat it is a Perfect (double). Invoking
// a family that cures the coming curse PARRIES it. SACRIFICE spends blood
// for double damage. Heroes "bless" you: a bad effect sits in your chain
// until you purge it. Dying ends the run; insight carries over.
//
// The plugin feeds fightBeat() the Ear's real verdict; the bot and the
// balance sim use the remedy table (DescentRemedy.h) through simReading().
// The run talks to the engine through 'dsp' (events for Dsp::event, in
// order; the editor forwards them and clears the list).

#include "DescentParams.h"
#include "DescentCurse.h"
#include "DescentRemedy.h"
#include "SkDsp.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace dsc::game
{
    // Balance (tuned by simulating thousands of runs with the remedy table:
    // on Cultist the simple bot clears the Catacombs about 1 in 10 runs; a
    // player who reads the intent does better)
    constexpr double kAct1Scale = 0.8, kHpMul = 2.4, kAtkMul = 1.7;

    // The fight's numbers (one place, so the balance sim can try others)
    struct Tune
    {
        double strike = 2.6;           // your damage per beat at a full cure, before power
        double powerK = 0.07;          // + this per point of power
        double qExp = 1.0;             // cure -> damage curve (above 1: half a cure is less than half the damage)
        double drain = 0.42;           // blood per beat, per point of the enemy's attack, at a fully leaking curse
        double partingK = 0.30;        // the parting blow of an enemy that escapes (x its attack x the HP it kept)
        double tierHp[3] = { 1.0, 0.95, 0.85 };
        double actHp[3] = { 1.0, 0.38, 0.27 };     // deeper enemies' 1.x blood, brought to the 2.0 damage scale
        double actAtk[3] = { 1.0, 0.48, 0.38 };
        double depthBase[3] = { 0.65, 0.8, 0.95 };   // curse depth by act
        double depthTier = 0.08;       // + this per tier
        double diffDepth[3] = { 0.8, 1.0, 1.1 };
        double wardK = 0.12;           // ward per beat per point of guard
        double invokeAmt = 0.3;        // an invoke's boost (x strength x the gesture), as rite amount
        double parryCure = 0.25;       // a family parries a curse if one of its rites cures this much of it
        double weaken = 0.88;          // a well cured curse loses this much depth per bar
        int resolveBeats = 2;          // a Resolve pip comes back every this many beats
    };
    inline Tune& tune() { static Tune t; return t; }

    // One command for the engine (Dsp::event (type, a, b, c))
    struct DspCmd { int type = 0; float a = 0, b = 0, c = 0; };

    using std::string;

    //==========================================================================
    // Relics (0..6 also change the sound: they are parameters too)
    struct RelicDef { const char* name; const char* text; int unlock; };
    inline const RelicDef kRelics[] =
    {
        { "Profane Bell",      "Every echo rings a fifth up. Time rites +2 power.", 0 },
        { "Drummer's Skull",   "Drive rites follow your track's hits. Drive rites +2 power, +1 tempo.", 0 },
        { "Blood Moon",        "Moving rites lock to the beat. Motion rites count double.", 40 },
        { "Iron Lung",         "Glue at the end of the chain. +4 guard.", 0 },
        { "Black Sigil",       "The rite in slot 1 is a quarter louder, and half again as strong.", 70 },
        { "Choir of Bones",    "The Fallen Choir sings an octave and a fifth up. Space rites +2 power.", 100 },
        { "Black Candle",      "Blessings sound half as strong and cost you nothing in a fight.", 0 },
        { "Coin of Charon",    "+50% souls.", 0 },
        { "Thorned Crown",     "Whoever hits you takes 3.", 0 },
        { "Sand of the Pit",   "SACRIFICE is ready when a fight starts.", 0 },
        { "Bone Dice",         "Rewards offer four rites.", 25 },
        { "Leech Jar",         "Heal 4 after every fight.", 0 },
        { "Glass Eye",         "15% of your strikes hit twice as hard.", 55 },
        { "Ember Heart",       "Start every fight with 10 ward.", 0 },
        { "Forbidden Quill",   "Empowering at an altar empowers a second rite too.", 130 },
        { "Vampire Fang",      "Heal 1 every beat you deal 10 or more.", 160 },
        { "Tome of Pacts",     "+15 max blood.", 0 },
        { "Goblin Ear Necklace", "Goblins take double damage.", 0 },
        { "Shattered Halo",    "Heroes take 30% more damage.", 85 },
        { "Demon Contract",    "+4 power. Every fight costs 3 blood to start.", 190 },
    };
    constexpr int kNumRelics = (int) (sizeof (kRelics) / sizeof (kRelics[0]));
    enum { rProfaneBell = 0, rSkull, rBloodMoon, rIronLung, rSigil, rChoir, rCandle, rCharon, rThorns, rSand, rDice, rLeech, rGlassEye,
           rEmber, rQuill, rFang, rTome, rGoblinEars, rHalo, rContract };

    // Rites that start locked, and the insight that opens them
    struct Unlock { int module; int cost; };
    inline const Unlock kRiteUnlocks[] =
    {
        { mDeathRattle, 10 }, { mFever, 20 }, { mSeasick, 30 }, { mFallenChoir, 45 }, { mTheVoid, 60 }, { mTwistedFold, 75 },
        { mUnholyFifth, 90 }, { mRitualSweep, 110 }, { mBackwardPrayer, 125 }, { mWraithWind, 145 }, { mPossession, 165 },
        { mTongues, 185 }, { mPhantasm, 210 }, { mIronMaiden, 240 }, { mInfernalBells, 270 }, { mBoneSnap, 300 },
    };

    //==========================================================================
    // Enemies
    enum Kind { kGoblin = 0, kSkeleton, kBeast, kHero };
    enum Special { spNone = 0, spHeals, spBlesses, spArmored, spSwarm, spEnrage, spSurge };
    struct EnemyDef
    {
        const char* name; int kind, act, tier, hp, atk, every, armor, weak, resist, special;
        const char* line;   // what it does, shown on the fight screen
    };
    inline const EnemyDef kEnemies[] =
    {
        // Act I: the Catacombs
        { "Goblin Cutpurse",    kGoblin,   0, 0, 26,  4, 2, 0, famDrive,   famSpace,   spNone,    "quick and greedy" },
        { "Skeleton Archer",    kSkeleton, 0, 0, 24,  6, 3, 1, famDynamics, famTime,   spNone,    "slow, sharp arrows" },
        { "Goblin Shaman",      kGoblin,   0, 0, 30,  4, 3, 0, famPitch,   famSpace,   spHeals,   "heals itself" },
        { "Bone Rat Swarm",     kBeast,    0, 0, 22,  2, 1, 0, famSpace,   famPitch,   spSwarm,   "bites every beat" },
        { "Rattling Skeleton",  kSkeleton, 0, 0, 34,  5, 2, 2, famDynamics, famTime,   spArmored, "armoured in old bone" },
        { "Grave Knight",       kSkeleton, 0, 1, 70,  8, 2, 3, famDynamics, famDrive,  spArmored, "rusted plate, heavy blows" },
        { "Goblin Warchief",    kGoblin,   0, 1, 64,  6, 2, 1, famDrive,   famMotion,  spEnrage,  "grows angrier every beat" },
        { "The Goblin King",    kGoblin,   0, 2, 150, 7, 2, 2, famDrive,   famSpace,   spSurge,   "every few blows, a crushing surge" },
        // Act II: the Drowned Temple
        { "Drowned Ghoul",      kBeast,    1, 0, 60,  8, 2, 1, famFilter,  famSpace,   spNone,    "wet and hungry" },
        { "Skeleton Mage",      kSkeleton, 1, 0, 52, 11, 3, 2, famDynamics, famPitch,  spNone,    "casts slow bolts" },
        { "Village Priest",     kHero,     1, 0, 58,  7, 2, 1, famPitch,   famFilter,  spBlesses, "blesses you (a curse, to you)" },
        { "Squire",             kHero,     1, 0, 66,  9, 2, 3, famMotion,  famDrive,   spArmored, "eager, well armoured" },
        { "Bog Troll",          kBeast,    1, 0, 80,  9, 3, 1, famDrive,   famDynamics, spHeals,  "regrows what you cut" },
        { "Paladin",            kHero,     1, 1, 120, 12, 2, 4, famPitch,  famDrive,   spBlesses, "holy light and blessings" },
        { "Lich's Herald",      kSkeleton, 1, 1, 110, 10, 2, 2, famDynamics, famTime,  spEnrage,  "a rival cult's champion" },
        { "The Inquisitor",     kHero,     1, 2, 260, 11, 2, 4, famFilter, famSpace,   spBlesses, "purges, blesses, surges" },
        // Act III: the Hall of Heroes
        { "Knight",             kHero,     2, 0, 110, 13, 2, 5, famPitch,  famDrive,   spArmored, "a wall of steel" },
        { "Ranger",             kHero,     2, 0, 95,  16, 3, 2, famSpace,  famMotion,  spNone,    "never misses" },
        { "Cleric",             kHero,     2, 0, 100, 10, 2, 3, famFilter, famPitch,   spHeals,   "heals and blesses" },
        { "Bard",               kHero,     2, 0, 90,  12, 2, 2, famTime,   famMotion,  spBlesses, "sings holy songs at you" },
        { "Barbarian",          kHero,     2, 0, 130, 14, 3, 1, famDynamics, famDrive, spEnrage,  "rages" },
        { "Champion",           kHero,     2, 1, 200, 17, 2, 5, famPitch,  famDynamics, spSurge,  "the people's favourite" },
        { "Archmage",           kHero,     2, 1, 170, 20, 3, 3, famDrive,  famFilter,  spBlesses, "unravels your rites" },
        { "The Chosen One",     kHero,     2, 2, 420, 16, 2, 5, famPitch,  famSpace,   spSurge,   "prophecy says you lose" },
    };
    constexpr int kNumEnemies = (int) (sizeof (kEnemies) / sizeof (kEnemies[0]));
    inline const char* const kActNames[3] = { "The Catacombs", "The Drowned Temple", "The Hall of Heroes" };
    inline const char* const kDifficulties[3] = { "Initiate", "Cultist", "Arch-Heretic" };

    //==========================================================================
    enum RoomType { roomFight = 0, roomElite, roomEvent, roomMarket, roomAltar, roomBoss };
    enum Screen { scMap = 0, scFight, scReward, scReplace, scMarket, scEvent, scAltar, scPickRite, scRelic, scDead, scVictory, scSandbox };
    // fx: what just happened, for the screen (value in brackets)
    enum Fx { fxHit = 0, fxCrit, fxHurt, fxWard, fxHeal, fxBless, fxSacrifice, fxWin, fxEnemyHeal, fxSurge,
              // 2.0
              fxInvoke,      // (slot) an invoke, off the beat
              fxPerfect,     // (slot) an invoke on the beat: double
              fxParry,       // (curse mask) the coming curse is parried
              fxParried,     // (curse mask) a parried curse lands softly
              fxCurse,       // (curse mask) a curse lands
              fxPhase,       // (phase) a boss changes phase
              fxEscape,      // (blood lost) the enemy got away with a parting blow
              fxUnravel,     // (slot) the Archmage unravels a rite for a bar
              fxEnrage,      // (rage)
              fxNoResolve,   // an invoke with no Resolve left
              fxCured,       // (curse) a curse weakens: you cured it well for a bar
            };

    struct Rite { int module = mEmpty, level = 1, rarity = 0; };
    inline const char* const kRarityNames[4] = { "Common", "Rare", "Epic", "Legendary" };

    inline float riteAmount (const Rite& r)
    {
        if (r.module == mEmpty) return 0.0f;
        if (r.module >= kFirstCurse) return std::min (1.0f, 0.35f + 0.2f * (float) (r.level - 1));
        return std::min (1.0f, 0.24f + 0.16f * (float) r.rarity + 0.12f * (float) (r.level - 1));
    }

    struct Node { int type = roomFight; float x = 0.5f; std::vector<int> links; };

    struct FxEvent { int kind = 0, value = 0; };

    struct Stats { double power = 0, guard = 0, tempo = 0, clarity = 0; };

    // What the run remembers between sessions (insight and unlocks)
    struct Meta
    {
        int insight = 0, runs = 0, wins = 0, bestAct = 0, bestFloor = 0;
        int cleared = 0;   // 2.0: bit a = act a's boss has fallen (opens the next, deeper descent)
        bool riteOpen (int m) const
        {
            for (auto& u : kRiteUnlocks) if (u.module == m) return insight >= u.cost;
            return m > mEmpty && m < kFirstCurse;
        }
        bool relicOpen (int r) const { return insight >= kRelics[r].unlock; }
        // a run may start in this act: the Catacombs always, deeper once the act above is cleared
        bool actOpen (int a) const { return a == 0 || (a > 0 && a < 3 && (cleared & (1 << (a - 1))) != 0); }
        string save() const { std::ostringstream o; o << "M2 " << insight << ' ' << runs << ' ' << wins << ' ' << bestAct << ' ' << bestFloor << ' ' << cleared; return o.str(); }
        void load (const string& s)
        {
            std::istringstream i (s); string tag; i >> tag;
            if (tag != "M1" && tag != "M2") return;
            i >> insight >> runs >> wins >> bestAct >> bestFloor;
            if (tag == "M2") i >> cleared;
            if (tag == "M1" && wins > 0) cleared = 7;   // a 1.x win went all the way down
            if (i.fail()) cleared = std::max (0, cleared);
        }
    };

    //==========================================================================
    // The fight's live numbers (what the screen shows; saved with the run)
    struct FightState
    {
        int bar = 0, bars = 8;            // bar 0 is the approach; the fight ends after 'bars' (bosses: overtime)
        int beatInFight = 0;              // valid beats so far
        int phase = 0, rage = 0, regrow = 0;
        int resolve = 3, resolveClock = 0;
        Intent now, next;                 // this bar's move, and next bar's (the intent, shown a bar ahead)
        bool parryNext = false, parriedNow = false;
        double weak = 1.0;                // the curse weakens when you cure it well
        double depth = 0.0;               // the curse's depth this bar
        int unravelSlot = -1;             // silenced this bar
        uint32_t fightSeed = 1;
        std::array<int, kSlots> invokeLeft {};       // beats of boost left, per slot
        std::array<int, kSlots> invokeStrength {};   // 1, or 2 = Perfect
        // the last beat's verdict
        float quality = 0, leak = 0;      // cure 0..1 (afflicted axes only), leak 0..2
        int lastDamage = 0, lastDrain = 0;
        double dmgAcc = 0, drainAcc = 0;  // fractions carried to the next beat
        int paused = 0;                   // beats the Ear could not score (silence, a jump, offline)
        int landedAt = -1;
        double barQ = 0, wardFrac = 0; int barN = 0;
    };

    //==========================================================================
    class Run
    {
    public:
        // ---- state (all saved) ----
        uint32_t seed = 1;
        sk::Rng rng;
        int difficulty = 1, act = 0, floor = -1, at = -1, screen = scMap;
        int hp = 60, maxHp = 60, souls = 40;
        std::vector<Rite> chain;          // up to kSlots, in order
        std::vector<int> relics;
        std::vector<std::vector<Node>> map;   // [floor][node]
        bool daily = false, sandbox = false, started = false, insightClaimed = false;
        std::vector<int> path;            // the node taken on each floor of this act
        int elitesKilled = 0, bossesKilled = 0, floorsCleared = 0, insightGained = 0;
        int startAct = 0, endAct = 0;     // 2.0: the descent (one act by default; "deeper" goes on)
        int clearedMask = 0;              // acts whose boss fell in this run
        bool floorClock = false;          // 2.0: playing the song walks the map
        int clockBars = 0;

        // the current room
        int enemy = -1, enemyHp = 0, enemyMaxHp = 0, ward = 0, beat = 0, charge = 0, frenzy = 0, attacks = 0;
        bool blessedThisFight = false;
        FightState f;
        std::vector<Rite> offers;         // reward / market rites
        std::vector<int> prices;          // market prices (rites, then relic, purge, empower)
        std::vector<int> relicOffers;
        int marketRelic = -1, eventId = 0, pendingFrom = 0;   // pendingFrom: 0 reward, 1 market
        Rite pending;                     // a rite waiting for a free slot
        int pickFor = 0;                  // scPickRite: 0 altar empower, 1 market empower
        bool marketPurgeUsed = false, marketEmpowerUsed = false;
        string message;                   // the last thing that happened, for the screen

        std::vector<FxEvent> fx;          // since the screen last looked (not saved)
        std::vector<DspCmd> dsp;          // for the engine, in order (not saved): forward and clear

        //======================================================================
        // startAct: 0 the Catacombs (always open), 1 or 2 a deeper descent (Meta::actOpen)
        void begin (uint32_t s, int diff, bool isDaily, const Meta& meta, int startIn = 0)
        {
            *this = Run();
            seed = s; difficulty = std::max (0, std::min (2, diff)); daily = isDaily; started = true;
            rng.seed (s * 2654435761u + 77u);
            startAct = endAct = act = meta.actOpen (startIn) ? std::max (0, std::min (2, startIn)) : 0;
            chain = { { mEmberPact, 1, 0 }, { mCrypt, 1, 0 } };
            maxHp = hp = 60;
            souls = 40;
            // a deeper descent starts with what the acts above would have given
            for (int a = 0; a < act; ++a)
            {
                maxHp += 10; hp = maxHp; souls += 60;
                for (int k = 0; k < 2; ++k) { Rite r { randomRite (meta), 1, std::min (3, 1 + a) }; bool dup = false; for (auto& x : chain) if (x.module == r.module) dup = true; if (! dup && (int) chain.size() < kSlots) chain.push_back (r); }
                const int rel = randomRelic (meta); gainRelic (rel);
            }
            buildMap();
            message = "You descend into " + string (kActNames[act]) + ".";
        }

        bool has (int relic) const { return std::find (relics.begin(), relics.end(), relic) != relics.end(); }

        // ---- the map ----
        void buildMap()
        {
            map.assign (8, {});
            for (int f = 0; f < 8; ++f)
            {
                const int n = f == 7 ? 1 : (f == 0 ? 3 : 2 + rng.below (3));
                for (int k = 0; k < n; ++k)
                {
                    Node nd;
                    nd.x = n == 1 ? 0.5f : 0.12f + 0.76f * (float) k / (float) (n - 1) + (float) (rng.uni() - 0.5) * 0.06f;
                    if (f == 7) nd.type = roomBoss;
                    else if (f == 0) nd.type = roomFight;
                    else if (f == 6) nd.type = roomAltar;
                    else
                    {
                        const double u = rng.uni();
                        nd.type = u < 0.46 ? roomFight : (u < 0.62 && f >= 3 ? roomElite : (u < 0.80 ? roomEvent : (u < 0.90 ? roomMarket : roomAltar)));
                        if (nd.type == roomElite && f < 3) nd.type = roomFight;
                    }
                    map[(size_t) f].push_back (nd);
                }
            }
            // paths: each node goes to its nearest one or two below; nobody is left unreachable
            for (int f = 0; f < 7; ++f)
            {
                auto& cur = map[(size_t) f];
                auto& nxt = map[(size_t) f + 1];
                std::vector<int> incoming (nxt.size(), 0);
                for (auto& nd : cur)
                {
                    int best = 0; float bd = 9.0f;
                    for (int k = 0; k < (int) nxt.size(); ++k) if (std::abs (nxt[(size_t) k].x - nd.x) < bd) { bd = std::abs (nxt[(size_t) k].x - nd.x); best = k; }
                    nd.links.push_back (best); ++incoming[(size_t) best];
                    if (nxt.size() > 1 && rng.chance (0.55))
                    {
                        const int other = best + (nd.x > nxt[(size_t) best].x ? 1 : -1);
                        if (other >= 0 && other < (int) nxt.size()) { nd.links.push_back (other); ++incoming[(size_t) other]; }
                    }
                }
                for (int k = 0; k < (int) nxt.size(); ++k)
                    if (incoming[(size_t) k] == 0)
                    {
                        int best = 0; float bd = 9.0f;
                        for (int j = 0; j < (int) cur.size(); ++j) if (std::abs (cur[(size_t) j].x - nxt[(size_t) k].x) < bd) { bd = std::abs (cur[(size_t) j].x - nxt[(size_t) k].x); best = j; }
                        cur[(size_t) best].links.push_back (k);
                    }
            }
            floor = -1; at = -1;
            path.clear();
        }

        bool canGo (int f, int k) const
        {
            if (screen != scMap || sandbox || f != floor + 1 || f < 0 || f >= (int) map.size()) return false;
            if (k < 0 || k >= (int) map[(size_t) f].size()) return false;
            if (floor < 0) return true;
            const auto& l = map[(size_t) floor][(size_t) at].links;
            return std::find (l.begin(), l.end(), k) != l.end();
        }

        void go (int f, int k, const Meta& meta)
        {
            if (! canGo (f, k)) return;
            floor = f; at = k;
            path.push_back (k);
            message.clear();
            switch (map[(size_t) f][(size_t) k].type)
            {
                case roomFight: startFight (0); break;
                case roomElite: startFight (1); break;
                case roomBoss:  startFight (2); break;
                case roomEvent: eventId = rng.below (8); screen = scEvent; break;
                case roomMarket: openMarket (meta); break;
                default: screen = scAltar; break;
            }
        }

        //======================================================================
        // ---- your strength, from your rites and relics ----
        Stats statsFor (int targetKind, int weak, int resist) const
        {
            Stats st;
            int count[kNumFamilies] = {};
            for (auto& r : chain) ++count[familyOf (r.module)];
            for (int i = 0; i < (int) chain.size(); ++i)
            {
                const auto& r = chain[(size_t) i];
                const int fam = familyOf (r.module);
                if (fam == famNone) continue;
                double p = 0, g = 0, t = 0, c = 0;
                switch (fam)
                {
                    case famDrive:    p = 4; break;
                    case famTime:     p = 2; t = 3; break;
                    case famMotion:   p = 1; t = 2; g = 1; break;
                    case famSpace:    g = 4; break;
                    case famPitch:    p = 3; c = 1; break;
                    case famFilter:   c = 3; g = 1; break;
                    case famDynamics: p = 1; g = 2; c = 1; break;
                    default:          // a blessing
                        if (has (rCandle)) break;
                        switch (r.module)
                        {
                            case mHiss: c = -2; break; case mWow: t = -2; break; case mMud: c = -3; break;
                            case mCrackle: p = -1; break; default: p = -2; break;
                        }
                        break;
                }
                double k = fam == famCurse ? 1.0 : (1.0 + 0.6 * (r.level - 1)) * (1.0 + 0.35 * r.rarity);
                if (fam != famCurse && count[fam] >= 3) k *= 1.6; else if (fam != famCurse && count[fam] >= 2) k *= 1.25;
                if (i == 0 && has (rSigil)) k *= 1.5;
                if (fam == famMotion && has (rBloodMoon)) k *= 2.0;
                if (fam == famTime && has (rProfaneBell)) p += 2;
                if (fam == famDrive && has (rSkull)) { p += 2; t += 1; }
                if (fam == famSpace && has (rChoir)) p += 2;
                // the enemy's weakness and resistance
                const double wk = fam == weak ? 1.5 : (fam == resist ? 0.5 : 1.0);
                st.power += p * k * wk; st.guard += g * k; st.tempo += t * k; st.clarity += c * k;
            }
            if (has (rIronLung)) st.guard += 4;
            if (has (rContract)) st.power += 4;
            double mult = 1.0;
            if (targetKind == kGoblin && has (rGoblinEars)) mult *= 2.0;
            if (targetKind == kHero && has (rHalo)) mult *= 1.3;
            st.power = std::max (1.0, st.power * mult);
            st.guard = std::max (0.0, st.guard); st.tempo = std::max (0.0, st.tempo); st.clarity = std::max (0.0, st.clarity);
            return st;
        }

        double enemyScale() const { static const double d[3] = { 0.8, 1.0, 1.15 }; static const double a[3] = { kAct1Scale, 1.1, 1.15 }; return d[difficulty] * a[act]; }
        static double hpMul() { return kHpMul; }
        static double atkMul() { return kAtkMul; }

        //======================================================================
        // ---- fights (2.0: the enemy curses your sound, your chain is the cure) ----
        static constexpr double kPerfectWindow = 0.12;   // beats either side of the beat
        static constexpr int kMaxResolve = 3;

        const EnemyCurseDef& curseDef() const { return kEnemyCurses[std::max (0, std::min (kNumEnemies - 1, enemy))]; }
        static int fightBarsFor (int e)
        {
            const auto& d = kEnemyCurses[std::max (0, std::min (kNumEnemies - 1, e))];
            return kEnemies[e].tier == 2 ? 2 + 2 * d.phases + (d.phases <= 3 ? 4 : 0) : 8;
        }
        static double drainMul (int move)
        {
            switch (move)
            {
                case mvHeavy: case mvPurge: return 1.6; case mvSurge: return 2.2; case mvHeal: return 0.8; case mvRegrow: return 0.9;
                case mvEnrage: return 1.1; case mvApproach: return 0.0; default: return 1.0;
            }
        }
        double baseDepth() const
        {
            const auto& T = tune();
            const int tier = enemy >= 0 ? kEnemies[enemy].tier : 0;
            return sk::clampd ((T.depthBase[act] + T.depthTier * tier + 0.08 * f.regrow) * T.diffDepth[difficulty] * f.weak, 0.15, 1.0);
        }
        double enemyAttack() const { return enemy < 0 ? 0.0 : kEnemies[enemy].atk * enemyScale() * atkMul() * tune().actAtk[act] / std::max (1, kEnemies[enemy].every); }
        int resolveBeats (const Stats& st) const { return st.tempo >= 8 ? std::max (1, tune().resolveBeats - 1) : tune().resolveBeats; }

        void cmd (int type, double a = 0, double b = 0, double c = 0)
        {
            if (dsp.size() >= 1024) dsp.erase (dsp.begin(), dsp.begin() + 512);   // nobody is forwarding them (a 1.x editor)
            dsp.push_back ({ type, (float) a, (float) b, (float) c });
        }
        void sendCurses()
        {
            const auto& d = curseDef();
            for (int c = 0; c < kNumCurses; ++c)
                cmd (evCurse, c, (f.now.mask & (1 << c)) != 0 ? f.depth : 0.0, d.variant);
        }
        void sendStatus() { cmd (evStatus, maxHp > 0 ? (double) hp / maxHp : 0.0, enemyMaxHp > 0 ? (double) std::max (0, enemyHp) / enemyMaxHp : 0.0, f.resolve); }
        // the editor calls this every UI tick in a fight (the engine drops the curses without it)
        void keepAlive() { if (screen == scFight && ! sandbox && enemy >= 0) cmd (evAlive, 1); }
        // everything the engine needs to know about this fight (a new editor, or the engine restarted)
        void resync()
        {
            if (screen != scFight || sandbox || enemy < 0) { cmd (evFightEnd); return; }
            cmd (evFightSeed, f.fightSeed & 0xffffu, f.fightSeed >> 16);
            cmd (evAlive, 1);
            sendCurses();
            cmd (evIntent, f.next.mask, f.next.mul, f.next.move);
            sendStatus();
        }

        void startFight (int tier)
        {
            std::vector<int> pool;
            for (int i = 0; i < kNumEnemies; ++i) if (kEnemies[i].act == act && kEnemies[i].tier == tier) pool.push_back (i);
            enemy = pool.empty() ? 0 : pool[(size_t) rng.below ((int) pool.size())];
            const auto& e = kEnemies[enemy];
            enemyMaxHp = enemyHp = std::max (1, (int) std::lround (e.hp * enemyScale() * hpMul() * tune().tierHp[std::max (0, std::min (2, tier))] * tune().actHp[act]));
            ward = has (rEmber) ? 10 : 0;
            beat = 0; frenzy = 0; attacks = 0;
            charge = has (rSand) ? 8 : 0;
            blessedThisFight = false;
            if (has (rContract)) hp = std::max (1, hp - 3);
            f = FightState();
            f.bars = fightBarsFor (enemy);
            f.fightSeed = rng.next() | 1u;
            f.resolve = kMaxResolve;
            f.next = intentFor (enemy, 0, 1, f.fightSeed);
            screen = scFight;
            message = string (e.name) + ": " + e.line + ". Next bar: " + intentText (f.next) + ".";
            resync();
        }

        // "HARSH x2", "MUD + BOOM", "heals" ... for the intent line
        static string intentText (const Intent& in)
        {
            if (in.move == mvApproach) return "approaches";
            string s;
            for (int c = 0; c < kNumCurses; ++c) if (in.mask & (1 << c)) { if (! s.empty()) s += " + "; s += kCurseNames[c]; }
            for (auto& ch : s) ch = (char) std::toupper ((unsigned char) ch);
            if (in.move != mvCurse) s += string (" (") + kMoveNames[in.move] + ")";
            if (in.mul > 1.01f) s += " x" + std::to_string ((int) std::lround (in.mul));
            return s;
        }

        // ---- which family cures which curse (from the remedy table: the right family parries) ----
        static int parryMask (int fam)
        {
            static const std::array<int, kNumFamilies> t = []
            {
                std::array<int, kNumFamilies> m {};
                for (int mod = 1; mod < kFirstCurse; ++mod)
                    for (int c = 0; c < kNumCurses; ++c)
                        if (remedy::cure (mod, 1, 0.5, c, 1.0) >= (float) tune().parryCure) m[(size_t) familyOf (mod)] |= 1 << c;
                return m;
            }();
            return fam >= 0 && fam < kNumFamilies ? t[(size_t) fam] : 0;
        }
        static bool familyParries (int fam, int mask) { return (parryMask (fam) & mask) != 0; }

        // a slot's amount as the engine hears it (the bot's view; the plugin hears it for real)
        double heardAmount (int s) const
        {
            if (s < 0 || s >= (int) chain.size()) return 0.0;
            const auto& r = chain[(size_t) s];
            double a = riteAmount (r);
            if (s == 0 && has (rSigil)) a *= 1.25;
            if (r.module >= kFirstCurse && has (rCandle)) a *= 0.5;
            if (r.module < kFirstCurse && f.invokeLeft[(size_t) s] > 0) a += tune().invokeAmt * f.invokeStrength[(size_t) s] * 0.6;
            return std::min (1.3, a);
        }
        // the table's cure of the whole chain on one curse (signed: above 1 over-corrects)
        double chainCure (int c, double depth) const
        {
            double sum = 0.0;
            for (int s = 0; s < (int) chain.size(); ++s)
                if (s != f.unravelSlot) sum += remedy::cure (chain[(size_t) s].module, chain[(size_t) s].level, heardAmount (s), c, depth);
            return sum;
        }
        // the Ear's verdict as the remedy table predicts it (bot, balance sim, the 1.x editor)
        EarReading simReading() const
        {
            EarReading r;
            r.count = beat; r.valid = true;
            for (int c = 0; c < kNumCurses; ++c)
            {
                if ((f.now.mask & (1 << c)) == 0 || f.depth <= 0.0) { r.leak[(size_t) c] = 0.0f; continue; }
                const double u = 1.0 - chainCure (c, f.depth);
                r.heard[(size_t) c] = true; r.ref[(size_t) c] = 1.0f; r.out[(size_t) c] = (float) u;
                r.leak[(size_t) c] = (float) std::min (3.0, std::abs (u));
            }
            return r;
        }
        // Oracle: the best slot to invoke against the coming curse (-1 none helps)
        int oracleSlot() const
        {
            int best = -1; double bv = 0.05;
            for (int s = 0; s < (int) chain.size(); ++s)
            {
                if (chain[(size_t) s].module >= kFirstCurse) continue;
                double v = 0.0;
                for (int c = 0; c < kNumCurses; ++c) if (f.next.mask & (1 << c)) v += remedy::cure (chain[(size_t) s].module, chain[(size_t) s].level, riteAmount (chain[(size_t) s]), c, 1.0);
                if (v > bv) { bv = v; best = s; }
            }
            return best;
        }

        int beatsToAttack() const { return screen == scFight ? (4 - f.beatInFight % 4) % 4 : 0; }   // beats until the next bar lands
        int enemyDamageNext() const   // blood a beat, next bar, if your cure stays as it is
        {
            if (enemy < 0) return 0;
            return (int) std::lround (tune().drain * enemyAttack() * std::max (0.25, (double) f.leak) * drainMul (f.next.move) * (1.0 + 0.15 * f.rage));
        }
        bool sacrificeReady() const { return screen == scFight && charge >= 8 && frenzy == 0; }

        // SACRIFICE: your blood for four beats of double damage
        void sacrifice()
        {
            if (! sacrificeReady()) return;
            const int cost = std::max (4, maxHp / 10);
            if (hp <= cost) return;
            hp -= cost; charge = 0; frenzy = 4; ward += 6;
            fx.push_back ({ fxSacrifice, cost });
            sendStatus();
        }

        // INVOKE a slot: 1 Resolve, the rite is boosted for a bar with its gesture.
        // beats: the song position now (View::beats). Returns 0 nothing, 1 invoked, 2 Perfect.
        int invoke (int slot, double beats)
        {
            if (screen != scFight || sandbox || enemy < 0 || slot < 0 || slot >= (int) chain.size()) return 0;
            const int mod = chain[(size_t) slot].module;
            if (mod == mEmpty || mod >= kFirstCurse) return 0;
            if (f.resolve <= 0) { fx.push_back ({ fxNoResolve, slot }); return 0; }
            --f.resolve;
            const double ph = beats - std::floor (beats);
            const bool perfect = std::min (ph, 1.0 - ph) <= kPerfectWindow;
            const int strength = perfect ? 2 : 1;
            f.invokeLeft[(size_t) slot] = 4; f.invokeStrength[(size_t) slot] = strength;
            cmd (evInvoke, slot, strength, 4);
            if (perfect) charge = std::min (8, charge + 1);
            fx.push_back ({ perfect ? fxPerfect : fxInvoke, slot });
            if (! curseDef().neverMisses && f.next.move != mvApproach && ! f.parryNext && familyParries (familyOf (mod), f.next.mask))
            {
                f.parryNext = true;
                fx.push_back ({ fxParry, f.next.mask });
            }
            sendStatus();
            return strength;
        }

        // A new bar of the fight: the intent lands, the next one is shown.
        void landBar()
        {
            const auto& d = curseDef();
            f.landedAt = f.beatInFight;
            f.bar = f.beatInFight / 4;
            if (f.bar <= 0) return;
            // bosses: a new phase on their blood, or on the clock (so every phase is heard)
            if (d.phases > 1)
            {
                const double lost = 1.0 - (double) std::max (0, enemyHp) / std::max (1, enemyMaxHp);
                const int byHp = (int) std::floor (lost * d.phases);
                const int byBar = (f.bar - 1) / std::max (1, (f.bars - 1) / d.phases);
                const int ph = std::min (d.phases - 1, std::max (f.phase, std::max (byHp, byBar)));
                if (ph != f.phase) { f.phase = ph; f.weak = 1.0; fx.push_back ({ fxPhase, ph }); }
            }
            f.now = f.next;
            f.now.mask = d.mask[std::max (0, std::min (d.phases - 1, f.phase))];
            if (f.bar > f.bars) { ++f.rage; fx.push_back ({ fxEnrage, f.rage }); }   // a boss in overtime
            f.parriedNow = f.parryNext; f.parryNext = false;
            f.unravelSlot = -1;
            const bool soft = f.parriedNow;
            switch (f.now.move)
            {
                case mvHeal:
                    if (enemyHp < enemyMaxHp) { const int h = enemyMaxHp / 10; enemyHp = std::min (enemyMaxHp, enemyHp + h); fx.push_back ({ fxEnemyHeal, h }); }
                    f.weak = 1.0;   // the curse comes back
                    break;
                case mvRegrow:
                    { const int h = enemyMaxHp * 6 / 100; enemyHp = std::min (enemyMaxHp, enemyHp + h); fx.push_back ({ fxEnemyHeal, h }); }
                    ++f.regrow; f.weak = 1.0;
                    break;
                case mvBless:
                    if (! soft && ! blessedThisFight)
                    {
                        blessedThisFight = true;
                        static const int bl[5] = { mHiss, mWow, mMud, mCrackle, mSquash };
                        const int c = bl[rng.below (5)];
                        addCurse (c);
                        fx.push_back ({ fxBless, c });
                        message = string (kEnemies[enemy].name) + " blessed you: " + kModuleNames[c] + ".";
                    }
                    break;
                case mvEnrage: ++f.rage; fx.push_back ({ fxEnrage, f.rage }); break;
                case mvSurge: cmd (evSurge, soft ? 1.0 : 2.5); fx.push_back ({ fxSurge, 0 }); break;
                case mvUnravel:
                    if (! soft)
                    {
                        // it unravels the rite that hurts it most
                        int best = -1; double bv = -1e9;
                        for (int s = 0; s < (int) chain.size(); ++s)
                        {
                            if (chain[(size_t) s].module >= kFirstCurse) continue;
                            double v = 0.0;
                            for (int c = 0; c < kNumCurses; ++c) if (f.now.mask & (1 << c)) v += remedy::cure (chain[(size_t) s].module, chain[(size_t) s].level, riteAmount (chain[(size_t) s]), c, 1.0);
                            if (v > bv) { bv = v; best = s; }
                        }
                        if (best >= 0) { f.unravelSlot = best; cmd (evUnravel, best, 4); fx.push_back ({ fxUnravel, best }); }
                    }
                    break;
                case mvPurge: if (! soft) ward = 0; break;
                default: break;
            }
            f.depth = intentDepth (f.now, baseDepth()) * (soft ? 0.6 : 1.0);
            ++attacks;
            sendCurses();
            fx.push_back ({ soft ? fxParried : fxCurse, f.now.mask });
            f.next = intentFor (enemy, f.phase, f.bar + 1, f.fightSeed);
            if (d.phases > 1) f.next.mask = d.mask[std::max (0, std::min (d.phases - 1, f.phase))];
            cmd (evIntent, f.next.mask, f.next.mul, f.next.move);
        }

        // One beat of the song, with the Ear's verdict on the beat that just ended.
        void fightBeat (const Meta& meta, const EarReading& r)
        {
            if (screen != scFight || enemy < 0) return;
            if (! r.valid) { ++f.paused; return; }   // silence, a jump, an offline render: the fight waits
            const auto& T = tune();
            const auto& e = kEnemies[enemy];
            if (f.beatInFight % 4 == 0 && f.landedAt != f.beatInFight) landBar();
            const auto st = statsFor (e.kind, e.weak, e.resist);
            ++beat; ++f.beatInFight;

            // Resolve comes back on the beat; invokes run out
            if (++f.resolveClock >= resolveBeats (st)) { f.resolveClock = 0; f.resolve = std::min (kMaxResolve, f.resolve + 1); }
            for (auto& k : f.invokeLeft) if (k > 0) --k;

            if (f.now.move != mvApproach && f.depth > 0.0)
            {
                // the cure, on the afflicted axes only (over-correcting counts as leaking)
                double q = 0.0, L = 0.0; int n = 0;
                for (int c = 0; c < kNumCurses; ++c)
                {
                    if ((f.now.mask & (1 << c)) == 0 || ! r.heard[(size_t) c]) continue;
                    const double lk = std::min (2.0, std::max (0.0, (double) r.leak[(size_t) c]));
                    q += 1.0 - lk; L += lk; ++n;
                }
                if (n > 0) { q /= n; L /= n; } else { q = 0.25; L = 0.5; }   // nothing for the curse to bite on
                f.quality = (float) std::max (0.0, q); f.leak = (float) L;

                // you strike
                const double armour = std::min (0.5, e.armor * (0.8 + 0.2 * act) * 0.05 - st.clarity * 0.01);
                double dmg = T.strike * (1.0 + st.power * T.powerK) * std::pow (std::max (0.0, q), T.qExp) * (1.0 - std::max (0.0, armour));
                const bool crit = dmg > 0.0 && has (rGlassEye) && rng.chance (0.15);
                if (crit) dmg *= 2.0;
                if (frenzy > 0) { dmg *= 2.0; --frenzy; }
                f.dmgAcc += dmg;
                const int dd = (int) std::floor (f.dmgAcc);
                f.dmgAcc -= dd;
                f.lastDamage = dd;
                if (dd > 0)
                {
                    enemyHp -= dd;
                    fx.push_back ({ crit ? fxCrit : fxHit, dd });
                    if (has (rFang) && dd >= 10 && hp < maxHp) ++hp;
                }
                if (enemyHp <= 0) { winFight (meta); return; }

                // what leaks through drains your blood (your ward takes it first)
                double drain = T.drain * enemyAttack() * L * drainMul (f.now.move) * (f.parriedNow ? 0.5 : 1.0) * (1.0 + 0.15 * f.rage);
                drain *= 1.0 - std::min (0.4, st.clarity * 0.02);
                f.drainAcc += drain;
                int hit = (int) std::floor (f.drainAcc);
                f.drainAcc -= hit;
                const int absorbed = std::min (ward, hit);
                ward -= absorbed; hit -= absorbed;
                f.lastDrain = hit;
                if (hit > 0)
                {
                    hp -= hit;
                    fx.push_back ({ f.now.move == mvSurge ? fxSurge : fxHurt, hit });
                    if (has (rThorns) && f.beatInFight % 4 == 1) { enemyHp -= 3; if (enemyHp <= 0) { winFight (meta); return; } }
                }
                if (hp <= 0) { hp = 0; die (meta); return; }
                f.barQ += q; ++f.barN;
            }

            // your ward builds (it fades a little each beat); SACRIFICE charges
            const int wg = (int) std::floor (st.guard * T.wardK + f.wardFrac);
            f.wardFrac = st.guard * T.wardK + f.wardFrac - wg;
            ward = std::min ((int) (st.guard * 1.5) + 10, (int) (ward * 0.9) + wg);
            if (wg > 0 && beat % 4 == 0) fx.push_back ({ fxWard, wg });
            charge = std::min (8, charge + (beat % 2 == 0 ? 1 : 0) + (st.tempo >= 6 ? 1 : 0));

            if (f.beatInFight % 4 == 0)
            {
                // a bar well cured: the curse loses its grip
                if (f.barN > 0 && f.barQ / f.barN > 0.6) { f.weak *= T.weaken; fx.push_back ({ fxCured, f.now.mask }); }
                f.barQ = 0.0; f.barN = 0;
                // the fight is over: it gets away (a boss never does: it rages on)
                if (f.beatInFight >= f.bars * 4 && e.tier < 2) { escape (meta); return; }
            }
            sendStatus();
        }

        // The 1.x editor (and anything without an Ear) plays on the remedy table.
        void fightBeat (const Meta& meta)
        {
            if (screen != scFight || enemy < 0) return;
            if (f.beatInFight % 4 == 0 && f.landedAt != f.beatInFight) landBar();
            fightBeat (meta, simReading());
        }

        // The enemy outlasted the fight: it escapes with a parting blow.
        void escape (const Meta& meta)
        {
            const double frac = (double) std::max (0, enemyHp) / std::max (1, enemyMaxHp);
            const int blow = (int) std::lround (tune().partingK * kEnemies[enemy].atk * enemyScale() * atkMul() * tune().actAtk[act] * frac * 4.0);
            hp -= blow;
            fx.push_back ({ fxEscape, blow });
            cmd (evFightEnd);
            if (hp <= 0) { hp = 0; die (meta); return; }
            souls += 4;
            message = string ("The ") + kEnemies[enemy].name + " got away (-" + std::to_string (blow) + " blood). Cure faster next time.";
            enemy = -1;
            screen = scMap;
        }

        void addCurse (int c)
        {
            Rite r { c, 1, 0 };
            for (auto& x : chain) if (x.module == c) { x.level = std::min (3, x.level + 1); return; }
            if ((int) chain.size() < kSlots) { chain.push_back (r); return; }
            // full: the blessing takes the weakest rite's place
            int weakest = -1; double wv = 1e9;
            for (int i = 0; i < (int) chain.size(); ++i)
                if (chain[(size_t) i].module < kFirstCurse) { const double v = chain[(size_t) i].rarity * 3 + chain[(size_t) i].level; if (v < wv) { wv = v; weakest = i; } }
            if (weakest >= 0) chain[(size_t) weakest] = r;
        }

        void winFight (const Meta& meta)
        {
            const auto& e = kEnemies[enemy];
            fx.push_back ({ fxWin, 0 });
            cmd (evCleanse);   // the curse leaves with a flourish
            ++floorsCleared;
            if (has (rLeech)) hp = std::min (maxHp, hp + 4);
            int gain = 12 + rng.below (9) + 8 * act;
            if (e.tier == 1) gain += 15;
            if (e.tier == 2) gain += 40;
            if (has (rCharon)) gain = gain * 3 / 2;
            souls += gain;
            message = "You cured the " + string (e.name) + "'s curse. +" + std::to_string (gain) + " souls.";
            if (e.tier == 2)
            {
                ++bossesKilled;
                clearedMask |= 1 << act;
                rollRelicOffers (meta, 3);
                screen = scRelic;
                return;
            }
            if (e.tier == 1)
            {
                ++elitesKilled;
                const int rel = randomRelic (meta);
                if (rel >= 0) { gainRelic (rel); message += " It carried " + string (kRelics[rel].name) + "."; }
            }
            rollOffers (meta, has (rDice) ? 4 : 3, e.tier);
            pendingFrom = 0;
            screen = scReward;
        }

        //======================================================================
        // ---- rewards ----
        int rollRarity (int tier)
        {
            const double u = rng.uni() - 0.06 * act - 0.12 * tier;
            return u < 0.03 ? 3 : (u < 0.15 ? 2 : (u < 0.45 ? 1 : 0));
        }
        int randomRite (const Meta& meta)
        {
            std::vector<int> pool;
            for (int m = 1; m < kFirstCurse; ++m) if (meta.riteOpen (m)) pool.push_back (m);
            return pool[(size_t) rng.below ((int) pool.size())];
        }
        void rollOffers (const Meta& meta, int n, int tier)
        {
            offers.clear();
            while ((int) offers.size() < n)
            {
                Rite r { randomRite (meta), 1, rollRarity (tier) };
                bool dup = false;
                for (auto& o : offers) if (o.module == r.module) dup = true;
                if (! dup) offers.push_back (r);
            }
        }
        int randomRelic (const Meta& meta)
        {
            std::vector<int> pool;
            for (int i = 0; i < kNumRelics; ++i) if (meta.relicOpen (i) && ! has (i)) pool.push_back (i);
            return pool.empty() ? -1 : pool[(size_t) rng.below ((int) pool.size())];
        }
        void rollRelicOffers (const Meta& meta, int n)
        {
            relicOffers.clear();
            for (int k = 0; k < n * 4 && (int) relicOffers.size() < n; ++k)
            {
                const int r = randomRelic (meta);
                if (r >= 0 && std::find (relicOffers.begin(), relicOffers.end(), r) == relicOffers.end()) relicOffers.push_back (r);
            }
        }
        void gainRelic (int r)
        {
            if (r < 0 || has (r)) return;
            relics.push_back (r);
            if (r == rTome) { maxHp += 15; hp += 15; }
        }

        // Taking a rite: the same rite again empowers it; a free slot takes it; otherwise choose one to give up.
        void takeRite (const Rite& r)
        {
            for (auto& x : chain)
                if (x.module == r.module)
                {
                    x.level = std::min (3, x.level + 1); x.rarity = std::max (x.rarity, r.rarity);
                    message = string (kModuleNames[r.module]) + " grows stronger.";
                    afterTake();
                    return;
                }
            if ((int) chain.size() < kSlots) { chain.push_back (r); message = string (kModuleNames[r.module]) + " joins your chain."; afterTake(); return; }
            pending = r;
            screen = scReplace;
        }
        void afterTake() { screen = pendingFrom == 1 ? scMarket : scMap; checkFloorEnd(); }

        void chooseOffer (int i)
        {
            if (screen != scReward || i < 0 || i >= (int) offers.size()) return;
            const auto r = offers[(size_t) i];
            offers.clear();
            takeRite (r);
        }
        void skipReward() { if (screen != scReward) return; souls += 8; offers.clear(); message = "You leave it. +8 souls."; screen = scMap; checkFloorEnd(); }

        void replaceSlot (int slot)
        {
            if (screen != scReplace) return;
            if (slot < 0 || slot >= (int) chain.size()) { screen = pendingFrom == 1 ? scMarket : scMap; checkFloorEnd(); return; }   // keep the chain
            if (chain[(size_t) slot].module >= kFirstCurse) { message = "A blessing can't be given up like that. Purge it at the Black Market."; return; }
            message = string (kModuleNames[chain[(size_t) slot].module]) + " gives way to " + kModuleNames[pending.module] + ".";
            chain[(size_t) slot] = pending;
            afterTake();
        }

        void chooseRelic (int i, const Meta& meta)
        {
            if (screen != scRelic) return;
            if (i >= 0 && i < (int) relicOffers.size()) gainRelic (relicOffers[(size_t) i]);
            relicOffers.clear();
            nextAct (meta);
        }

        void nextAct (const Meta& meta)
        {
            (void) meta;
            if (act >= endAct)
            {
                screen = scVictory;
                static const char* const won[3] = { "The Goblin King falls. The Catacombs are yours, and the Drowned Temple waits below.",
                                                    "The Inquisitor falls. The Temple is yours, and the Hall of Heroes waits below.",
                                                    "The Chosen One falls. The surface is yours." };
                message = won[std::max (0, std::min (2, act))];
                return;
            }
            ++act;
            maxHp += 10;
            hp = maxHp;
            buildMap();
            screen = scMap;
            message = "Deeper: " + string (kActNames[act]) + ". Your blood is restored.";
        }
        // After a victory: keep going down with this chain (the run gets longer)
        bool canDescendDeeper() const { return screen == scVictory && act < 2; }
        void descendDeeper (const Meta& meta) { if (! canDescendDeeper()) return; endAct = act + 1; nextAct (meta); }

        // Floor Clock: while the song plays, every second bar on the map walks on (call once per bar)
        void clockBar (const Meta& meta)
        {
            if (! floorClock || sandbox || ! started || screen != scMap) { clockBars = 0; return; }
            if (++clockBars < 2) return;
            clockBars = 0;
            const int nf = floor + 1;
            if (nf < 0 || nf >= (int) map.size()) return;
            for (int k = 0; k < (int) map[(size_t) nf].size(); ++k) if (canGo (nf, k)) { go (nf, k, meta); return; }
        }

        void checkFloorEnd() {}

        // ---- the Black Market (a demon's stall) ----
        void openMarket (const Meta& meta)
        {
            offers.clear();
            for (int k = 0; k < 3; ++k) { Rite r { randomRite (meta), 1, rollRarity (1) }; bool dup = false; for (auto& o : offers) if (o.module == r.module) dup = true; if (! dup) offers.push_back (r); }
            prices.clear();
            static const int base[4] = { 45, 80, 130, 220 };
            for (auto& o : offers) prices.push_back (base[o.rarity] + rng.below (10));
            marketRelic = randomRelic (meta);
            marketPurgeUsed = marketEmpowerUsed = false;
            pendingFrom = 1;
            screen = scMarket;
            message = "A demon spreads its wares on a slab.";
        }
        int relicPrice() const { return 150; }
        int purgePrice() const { return 60; }
        int empowerPrice() const { return 70; }

        void buyRite (int i)
        {
            if (screen != scMarket || i < 0 || i >= (int) offers.size() || offers[(size_t) i].module == mEmpty) return;
            if (souls < prices[(size_t) i]) { message = "Not enough souls."; return; }
            souls -= prices[(size_t) i];
            const auto r = offers[(size_t) i];
            offers[(size_t) i].module = mEmpty;
            takeRite (r);
        }
        void buyRelic()
        {
            if (screen != scMarket || marketRelic < 0) return;
            if (souls < relicPrice()) { message = "Not enough souls."; return; }
            souls -= relicPrice(); gainRelic (marketRelic);
            message = string ("You own the ") + kRelics[marketRelic].name + " now."; marketRelic = -1;
        }
        bool hasCurse() const { for (auto& r : chain) if (r.module >= kFirstCurse) return true; return false; }
        void buyPurge()
        {
            if (screen != scMarket || marketPurgeUsed || ! hasCurse()) return;
            if (souls < purgePrice()) { message = "Not enough souls."; return; }
            souls -= purgePrice(); marketPurgeUsed = true;
            for (int i = 0; i < (int) chain.size(); ++i)
                if (chain[(size_t) i].module >= kFirstCurse) { message = string (kModuleNames[chain[(size_t) i].module]) + " is purged."; chain.erase (chain.begin() + i); break; }
        }
        void buyEmpower()
        {
            if (screen != scMarket || marketEmpowerUsed) return;
            if (souls < empowerPrice()) { message = "Not enough souls."; return; }
            pickFor = 1; screen = scPickRite;
        }
        void leaveMarket() { if (screen == scMarket) { screen = scMap; offers.clear(); } }

        // ---- altars ----
        void altarHeal()
        {
            if (screen != scAltar) return;
            const int h = std::max (1, maxHp * 3 / 10);
            hp = std::min (maxHp, hp + h);
            message = "You bleed on the altar, and the altar bleeds back. +" + std::to_string (h) + " blood.";
            screen = scMap;
        }
        void altarEmpower() { if (screen == scAltar) { pickFor = 0; screen = scPickRite; } }

        void pickRite (int slot)
        {
            if (screen != scPickRite) return;
            if (slot < 0 || slot >= (int) chain.size() || chain[(size_t) slot].module >= kFirstCurse || chain[(size_t) slot].level >= 3)
            {
                if (slot < 0) screen = pickFor == 1 ? scMarket : scAltar;
                else message = "That rite can't grow any stronger.";
                return;
            }
            chain[(size_t) slot].level++;
            message = string (kModuleNames[chain[(size_t) slot].module]) + " is empowered.";
            if (pickFor == 1) { souls -= empowerPrice(); marketEmpowerUsed = true; screen = scMarket; return; }
            if (has (rQuill))
                for (int i = 0; i < (int) chain.size(); ++i)
                    if (i != slot && chain[(size_t) i].module < kFirstCurse && chain[(size_t) i].level < 3) { chain[(size_t) i].level++; message += " The Quill writes " + string (kModuleNames[chain[(size_t) i].module]) + " stronger too."; break; }
            screen = scMap;
        }

        // ---- events ----
        struct EventText { const char* title; const char* text; const char* choice[3]; };
        static const EventText& eventText (int i)
        {
            static const EventText ev[8] =
            {
                { "A Weeping Paladin", "Wounded, he begs for mercy in the name of the light.", { "Spare him (+25 souls, a blessing)", "Sacrifice him (-8 blood, a relic)", "" } },
                { "The Goblin Market", "Goblins haggle over a pile of stolen rites.", { "Trade 30 souls for a Rare rite", "Steal one (half the time they notice)", "Leave" } },
                { "Altar of Bones", "It hungers for something that grows back slowly.", { "Offer 8 max blood: empower two rites", "Leave", "" } },
                { "Shrine of Light", "A holy shrine, untouched. It hums.", { "Desecrate it (a relic, and a blessing)", "Leave quickly", "" } },
                { "A Lost Bard", "He is lost, and still singing.", { "Steal his song (a Time rite)", "Let him play (+15 blood)", "" } },
                { "Mirror of the Pit", "Your reflection smiles first.", { "Gaze (a rite turns into another, rarer)", "Shatter it (-6 blood, purge a blessing)", "" } },
                { "Skeleton Recruits", "Old bones that want to serve.", { "Raise them (-20 souls, +6 max blood)", "Grind their bones (a Drive or Dynamics rite)", "" } },
                { "A Demon's Offer", "A contract, already signed in someone else's blood.", { "Sign it (Demon Contract, -8 max blood)", "Refuse", "" } },
            };
            return ev[std::max (0, std::min (7, i))];
        }

        void eventChoice (int c, const Meta& meta)
        {
            if (screen != scEvent) return;
            const auto& t = eventText (eventId);
            if (c < 0 || c > 2 || t.choice[c][0] == 0) return;
            screen = scMap;
            pendingFrom = 0;
            auto riteOfFamily = [&] (int famA, int famB)
            {
                std::vector<int> pool;
                for (int m = 1; m < kFirstCurse; ++m) if (meta.riteOpen (m) && (familyOf (m) == famA || familyOf (m) == famB)) pool.push_back (m);
                return pool.empty() ? randomRite (meta) : pool[(size_t) rng.below ((int) pool.size())];
            };
            switch (eventId)
            {
                case 0:
                    if (c == 0) { souls += 25; addCurse (mHiss); message = "He thanks you, and blesses you. It itches."; }
                    else { hp = std::max (1, hp - 8); const int r = randomRelic (meta); gainRelic (r); message = r >= 0 ? string ("His holy symbol, defiled: ") + kRelics[r].name + "." : "Nothing of worth."; }
                    break;
                case 1:
                    if (c == 0) { if (souls >= 30) { souls -= 30; takeRite ({ randomRite (meta), 1, 1 }); } else message = "They laugh at your purse."; }
                    else if (c == 1) { if (rng.chance (0.5)) takeRite ({ randomRite (meta), 1, rollRarity (0) }); else { hp = std::max (1, hp - 12); message = "They noticed. -12 blood."; } }
                    else message = "You leave them to it.";
                    break;
                case 2:
                    if (c == 0)
                    {
                        maxHp -= 8; hp = std::min (hp, maxHp);
                        int n = 0;
                        for (auto& r : chain) if (n < 2 && r.module < kFirstCurse && r.level < 3) { ++r.level; ++n; }
                        message = "The altar drinks. Two rites grow.";
                    }
                    else message = "You walk on.";
                    break;
                case 3:
                    if (c == 0) { const int r = randomRelic (meta); gainRelic (r); addCurse (mSquash); message = r >= 0 ? string ("Desecrated: ") + kRelics[r].name + ". The light clings to you." : "Desecrated. The light clings to you."; }
                    else message = "It hums louder as you leave.";
                    break;
                case 4:
                    if (c == 0) takeRite ({ riteOfFamily (famTime, famPitch), 1, rollRarity (0) });
                    else { hp = std::min (maxHp, hp + 15); message = "Strangely soothing. +15 blood."; }
                    break;
                case 5:
                    if (c == 0)
                    {
                        std::vector<int> idx;
                        for (int i = 0; i < (int) chain.size(); ++i) if (chain[(size_t) i].module < kFirstCurse) idx.push_back (i);
                        if (! idx.empty())
                        {
                            auto& r = chain[(size_t) idx[(size_t) rng.below ((int) idx.size())]];
                            const int old = r.module;
                            int m = randomRite (meta);
                            for (int k = 0; k < 8; ++k) { bool used = false; for (auto& x : chain) if (x.module == m) used = true; if (! used) break; m = randomRite (meta); }
                            r.module = m; r.rarity = std::min (3, r.rarity + 1);
                            message = string (kModuleNames[old]) + " becomes " + kModuleNames[m] + ".";
                        }
                    }
                    else
                    {
                        hp = std::max (1, hp - 6);
                        bool done = false;
                        for (int i = 0; i < (int) chain.size() && ! done; ++i) if (chain[(size_t) i].module >= kFirstCurse) { chain.erase (chain.begin() + i); done = true; }
                        message = done ? "Shards everywhere. A blessing is gone." : "Shards everywhere. -6 blood.";
                    }
                    break;
                case 6:
                    if (c == 0) { if (souls >= 20) { souls -= 20; maxHp += 6; hp += 6; message = "They stand behind you. +6 max blood."; } else message = "They won't serve for nothing."; }
                    else takeRite ({ riteOfFamily (famDrive, famDynamics), 1, rollRarity (0) });
                    break;
                default:
                    if (c == 0) { gainRelic (rContract); maxHp = std::max (20, maxHp - 8); hp = std::min (hp, maxHp); message = "Signed."; }
                    else message = "The demon shrugs. There are other cultists.";
                    break;
            }
        }

        //======================================================================
        void die (const Meta& meta)
        {
            (void) meta;
            cmd (evFightEnd);
            screen = scDead;
            message = "Your blood runs out on floor " + std::to_string (floor + 1) + " of " + kActNames[act] + ".";
        }

        // Insight for this run (call once when it ends)
        int insightEarned() const { return floorsCleared + 3 * elitesKilled + 10 * bossesKilled + (screen == scVictory ? 15 + 10 * act : 0); }
        // Record a finished run in the meta (deeper descents open; call once, with insightEarned)
        void recordIn (Meta& meta) const
        {
            meta.cleared |= clearedMask;
            if (screen == scVictory) ++meta.wins;
            if (act > meta.bestAct || (act == meta.bestAct && floor > meta.bestFloor)) { meta.bestAct = act; meta.bestFloor = floor; }
        }

        // ---- the chain, by hand ----
        void moveRite (int slot, int dir)
        {
            const int to = slot + dir;
            if (slot < 0 || to < 0 || slot >= (int) chain.size() || to >= (int) chain.size()) return;
            std::swap (chain[(size_t) slot], chain[(size_t) to]);
        }
        bool removeRite (int slot)
        {
            if (slot < 0 || slot >= (int) chain.size() || chain[(size_t) slot].module >= kFirstCurse) return false;
            chain.erase (chain.begin() + slot);
            return true;
        }

        // The parameters this run sounds like (slots, their levels and the sound relics)
        void toParams (float* p) const
        {
            for (int s = 0; s < kSlots; ++s)
            {
                const Rite r = s < (int) chain.size() ? chain[(size_t) s] : Rite();
                p[slotType (s)] = (float) r.module;
                p[slotAmount (s)] = riteAmount (r) * 100.0f;
                p[slotLevel (s)] = r.module == mEmpty || r.module >= kFirstCurse ? 0.0f : (float) (std::max (1, std::min (3, r.level)) - 1);
            }
            const int soundRelic[7] = { pFifthBell, pDrummersSkull, pMoonMirror, pIronLung, pGoldenRatio, pChoirStone, pBlackCandle };
            for (int i = 0; i < 7; ++i) p[soundRelic[i]] = has (i) ? 1.0f : 0.0f;
        }

        //======================================================================
        // ---- saving ----
        string save() const
        {
            std::ostringstream o;
            o.precision (17);
            o << "D2 " << seed << ' ' << rng.s << ' ' << difficulty << ' ' << act << ' ' << floor << ' ' << at << ' ' << screen << ' ' << hp << ' ' << maxHp << ' ' << souls
              << ' ' << (int) daily << ' ' << (int) sandbox << ' ' << (int) started << ' ' << elitesKilled << ' ' << bossesKilled << ' ' << floorsCleared
              << ' ' << enemy << ' ' << enemyHp << ' ' << enemyMaxHp << ' ' << ward << ' ' << beat << ' ' << charge << ' ' << frenzy << ' ' << attacks << ' ' << (int) blessedThisFight
              << ' ' << marketRelic << ' ' << eventId << ' ' << pendingFrom << ' ' << pending.module << ' ' << pending.level << ' ' << pending.rarity << ' ' << pickFor
              << ' ' << (int) marketPurgeUsed << ' ' << (int) marketEmpowerUsed << ' ' << (int) insightClaimed;
            // 2.0
            o << ' ' << startAct << ' ' << endAct << ' ' << clearedMask << ' ' << (int) floorClock << ' ' << clockBars;
            o << ' ' << f.bar << ' ' << f.bars << ' ' << f.beatInFight << ' ' << f.phase << ' ' << f.rage << ' ' << f.regrow << ' ' << f.resolve << ' ' << f.resolveClock
              << ' ' << f.now.move << ' ' << f.now.mask << ' ' << f.now.mul << ' ' << f.next.move << ' ' << f.next.mask << ' ' << f.next.mul
              << ' ' << (int) f.parryNext << ' ' << (int) f.parriedNow << ' ' << f.weak << ' ' << f.depth << ' ' << f.unravelSlot << ' ' << f.fightSeed;
            for (int s = 0; s < kSlots; ++s) o << ' ' << f.invokeLeft[(size_t) s] << ' ' << f.invokeStrength[(size_t) s];
            o << ' ' << f.quality << ' ' << f.leak << ' ' << f.landedAt << ' ' << f.barQ << ' ' << f.barN << ' ' << f.wardFrac << ' ' << f.dmgAcc << ' ' << f.drainAcc;
            auto rites = [&o] (const std::vector<Rite>& v) { o << ' ' << v.size(); for (auto& r : v) o << ' ' << r.module << ' ' << r.level << ' ' << r.rarity; };
            auto ints = [&o] (const std::vector<int>& v) { o << ' ' << v.size(); for (int x : v) o << ' ' << x; };
            rites (chain); ints (relics); rites (offers); ints (prices); ints (relicOffers); ints (path);
            o << ' ' << map.size();
            for (auto& fl : map) { o << ' ' << fl.size(); for (auto& n : fl) { o << ' ' << n.type << ' ' << (int) std::lround (n.x * 1000.0f); ints (n.links); } }
            return o.str();
        }

        // Loads a 2.0 run ("D2") or a 1.x one ("D1": a fight in progress restarts its clock)
        bool load (const string& s)
        {
            std::istringstream i (s);
            string tag; i >> tag;
            if (tag != "D1" && tag != "D2") return false;
            Run r;
            int dly = 0, sbx = 0, stt = 0, bl = 0, pu = 0, eu = 0, ic = 0;
            i >> r.seed >> r.rng.s >> r.difficulty >> r.act >> r.floor >> r.at >> r.screen >> r.hp >> r.maxHp >> r.souls >> dly >> sbx >> stt
              >> r.elitesKilled >> r.bossesKilled >> r.floorsCleared >> r.enemy >> r.enemyHp >> r.enemyMaxHp >> r.ward >> r.beat >> r.charge >> r.frenzy >> r.attacks >> bl
              >> r.marketRelic >> r.eventId >> r.pendingFrom >> r.pending.module >> r.pending.level >> r.pending.rarity >> r.pickFor >> pu >> eu >> ic;
            r.daily = dly != 0; r.sandbox = sbx != 0; r.started = stt != 0; r.blessedThisFight = bl != 0; r.marketPurgeUsed = pu != 0; r.marketEmpowerUsed = eu != 0; r.insightClaimed = ic != 0;
            if (tag == "D2")
            {
                int fc = 0, pn = 0, pd = 0;
                i >> r.startAct >> r.endAct >> r.clearedMask >> fc >> r.clockBars;
                auto& F = r.f;
                i >> F.bar >> F.bars >> F.beatInFight >> F.phase >> F.rage >> F.regrow >> F.resolve >> F.resolveClock
                  >> F.now.move >> F.now.mask >> F.now.mul >> F.next.move >> F.next.mask >> F.next.mul >> pn >> pd >> F.weak >> F.depth >> F.unravelSlot >> F.fightSeed;
                for (int k = 0; k < kSlots; ++k) i >> F.invokeLeft[(size_t) k] >> F.invokeStrength[(size_t) k];
                i >> F.quality >> F.leak >> F.landedAt >> F.barQ >> F.barN >> F.wardFrac >> F.dmgAcc >> F.drainAcc;
                r.floorClock = fc != 0; F.parryNext = pn != 0; F.parriedNow = pd != 0;
            }
            else
            {
                // 1.x ran all three acts in one run
                r.startAct = 0; r.endAct = 2;
            }
            auto rites = [&i] (std::vector<Rite>& v) { size_t n = 0; i >> n; if (n > 64) return false; v.resize (n); for (auto& x : v) i >> x.module >> x.level >> x.rarity; return true; };
            auto ints = [&i] (std::vector<int>& v) { size_t n = 0; i >> n; if (n > 256) return false; v.resize (n); for (auto& x : v) i >> x; return true; };
            if (! rites (r.chain) || ! ints (r.relics) || ! rites (r.offers) || ! ints (r.prices) || ! ints (r.relicOffers) || ! ints (r.path)) return false;
            size_t nf = 0; i >> nf;
            if (nf > 16) return false;
            r.map.resize (nf);
            for (auto& fl : r.map)
            {
                size_t nn = 0; i >> nn; if (nn > 8) return false;
                fl.resize (nn);
                for (auto& n : fl) { int x = 0; i >> n.type >> x; n.x = (float) x / 1000.0f; if (! ints (n.links)) return false; }
            }
            if (i.fail()) return false;
            // sanity: never trust a saved state blindly
            if (r.chain.size() > (size_t) kSlots || r.enemy >= kNumEnemies || r.enemy < -1 || r.act < 0 || r.act > 2) return false;
            if (r.floor >= (int) r.map.size() || (r.floor >= 0 && (r.at < 0 || r.at >= (int) r.map[(size_t) r.floor].size()))) return false;
            for (size_t fl = 0; fl + 1 < r.map.size(); ++fl) for (auto& n : r.map[fl]) for (int l : n.links) if (l < 0 || l >= (int) r.map[fl + 1].size()) return false;
            for (auto& x : r.chain) if (x.module < 0 || x.module >= kNumModules) return false;
            for (auto& x : r.relics) if (x < 0 || x >= kNumRelics) return false;
            r.startAct = std::max (0, std::min (2, r.startAct)); r.endAct = std::max (r.act, std::min (2, r.endAct));
            auto& F = r.f;
            F.resolve = std::max (0, std::min (kMaxResolve, F.resolve)); F.phase = std::max (0, std::min (8, F.phase));
            F.bars = std::max (1, std::min (64, F.bars)); F.unravelSlot = std::max (-1, std::min (kSlots - 1, F.unravelSlot));
            F.now.mask &= 0xff; F.next.mask &= 0xff;
            F.now.move = std::max (0, std::min (kNumMoves - 1, F.now.move)); F.next.move = std::max (0, std::min (kNumMoves - 1, F.next.move));
            F.weak = sk::clampd (F.weak, 0.1, 1.0); F.depth = sk::clampd (F.depth, 0.0, 1.0);
            for (auto& k : F.invokeLeft) k = std::max (0, std::min (8, k));
            for (auto& k : F.invokeStrength) k = std::max (0, std::min (2, k));
            if (r.screen == scFight && r.enemy < 0) r.screen = scMap;
            if (tag == "D1" && r.screen == scFight)
            {
                // a 1.x fight in progress: start its 2.0 clock
                F = FightState(); F.bars = fightBarsFor (r.enemy); F.fightSeed = r.seed | 1u; F.next = intentFor (r.enemy, 0, 1, F.fightSeed);
            }
            *this = r;
            return true;
        }
    };
}
