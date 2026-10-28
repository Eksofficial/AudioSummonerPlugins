#pragma once

// Descent: the run (plain C++, no JUCE, so it can be simulated and tested).
//
// You are a cultist going down through three acts: the Catacombs (goblins
// and skeletons), the Drowned Temple (ghouls, priests, a paladin) and the
// Hall of Heroes (knights, clerics, the Chosen One). Each act is a branching
// map of eight floors: fights, elites, events, the Black Market, altars,
// and a boss at the bottom.
//
// Your rites ARE the chain on your track, and they are also how you fight:
// every family gives power, guard, tempo or clarity. Fights play out on the
// beat of your song. SACRIFICE spends your blood for double damage. Heroes
// curse you with "Blessings", which sit in your chain until you purge them.
// Dying ends the run; insight carries over and unlocks new rites and relics.

#include "DescentParams.h"
#include "SkDsp.h"
#include <algorithm>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace dsc::game
{
    // Balance (tuned by simulating thousands of runs: on Cultist a simple bot
    // clears Act I most of the time, usually falls in Act II, wins about 1 in 10)
    constexpr double kAct1Scale = 0.8, kHpMul = 2.4, kAtkMul = 1.7;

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
    enum Fx { fxHit = 0, fxCrit, fxHurt, fxWard, fxHeal, fxBless, fxSacrifice, fxWin, fxEnemyHeal, fxSurge };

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
        bool riteOpen (int m) const
        {
            for (auto& u : kRiteUnlocks) if (u.module == m) return insight >= u.cost;
            return m > mEmpty && m < kFirstCurse;
        }
        bool relicOpen (int r) const { return insight >= kRelics[r].unlock; }
        string save() const { std::ostringstream o; o << "M1 " << insight << ' ' << runs << ' ' << wins << ' ' << bestAct << ' ' << bestFloor; return o.str(); }
        void load (const string& s) { std::istringstream i (s); string tag; i >> tag; if (tag != "M1") return; i >> insight >> runs >> wins >> bestAct >> bestFloor; }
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

        // the current room
        int enemy = -1, enemyHp = 0, enemyMaxHp = 0, ward = 0, beat = 0, charge = 0, frenzy = 0, attacks = 0;
        bool blessedThisFight = false;
        std::vector<Rite> offers;         // reward / market rites
        std::vector<int> prices;          // market prices (rites, then relic, purge, empower)
        std::vector<int> relicOffers;
        int marketRelic = -1, eventId = 0, pendingFrom = 0;   // pendingFrom: 0 reward, 1 market
        Rite pending;                     // a rite waiting for a free slot
        int pickFor = 0;                  // scPickRite: 0 altar empower, 1 market empower
        bool marketPurgeUsed = false, marketEmpowerUsed = false;
        string message;                   // the last thing that happened, for the screen

        std::vector<FxEvent> fx;          // since the screen last looked (not saved)

        //======================================================================
        void begin (uint32_t s, int diff, bool isDaily, const Meta& meta)
        {
            *this = Run();
            seed = s; difficulty = std::max (0, std::min (2, diff)); daily = isDaily; started = true;
            rng.seed (s * 2654435761u + 77u);
            chain = { { mEmberPact, 1, 0 }, { mCrypt, 1, 0 } };
            maxHp = hp = 60;
            souls = 40;
            act = 0;
            buildMap();
            message = "You descend into " + string (kActNames[0]) + ".";
            (void) meta;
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

        // ---- fights ----
        void startFight (int tier)
        {
            std::vector<int> pool;
            for (int i = 0; i < kNumEnemies; ++i) if (kEnemies[i].act == act && kEnemies[i].tier == tier) pool.push_back (i);
            enemy = pool.empty() ? 0 : pool[(size_t) rng.below ((int) pool.size())];
            const auto& e = kEnemies[enemy];
            enemyMaxHp = enemyHp = std::max (1, (int) std::lround (e.hp * enemyScale() * hpMul()));
            ward = has (rEmber) ? 10 : 0;
            beat = 0; frenzy = 0; attacks = 0;
            charge = has (rSand) ? 8 : 0;
            blessedThisFight = false;
            if (has (rContract)) hp = std::max (1, hp - 3);
            screen = scFight;
            message = string (e.name) + ": " + e.line + ".";
        }

        int enemyDamageNext() const
        {
            if (enemy < 0) return 0;
            const auto& e = kEnemies[enemy];
            double d = e.atk * enemyScale() * atkMul() * (1.0 + 0.12 * attacks * (e.special == spEnrage ? 1 : 0));
            if (e.special == spSurge && attacks % 4 == 3) d *= 2.5;
            return (int) std::lround (d);
        }
        int beatsToAttack() const { if (enemy < 0) return 0; const int ev = kEnemies[enemy].every; return ev - 1 - (beat % ev); }
        bool sacrificeReady() const { return screen == scFight && charge >= 8 && frenzy == 0; }

        // SACRIFICE: your blood for four beats of double damage
        void sacrifice()
        {
            if (! sacrificeReady()) return;
            const int cost = std::max (4, maxHp / 10);
            if (hp <= cost) return;
            hp -= cost; charge = 0; frenzy = 4; ward += 6;
            fx.push_back ({ fxSacrifice, cost });
        }

        // One beat of the song: you strike, your guard builds, the enemy acts.
        void fightBeat (const Meta& meta)
        {
            if (screen != scFight || enemy < 0) return;
            const auto& e = kEnemies[enemy];
            const auto st = statsFor (e.kind, e.weak, e.resist);
            ++beat;

            // you strike
            const double armor = std::max (0.0, e.armor * (0.8 + 0.2 * act) - st.clarity * 0.6);
            double dmg = std::max (1.0, st.power - armor);
            if (beat % 4 == 0) dmg += st.tempo * 1.5;
            bool crit = has (rGlassEye) && rng.chance (0.15);
            if (crit) dmg *= 2.0;
            if (frenzy > 0) { dmg *= 2.0; --frenzy; }
            const int d = std::max (1, (int) std::lround (dmg));
            enemyHp -= d;
            fx.push_back ({ crit ? fxCrit : fxHit, d });
            if (has (rFang) && d >= 10 && hp < maxHp) { ++hp; }
            if (enemyHp <= 0) { winFight (meta); return; }

            // your ward builds (it fades a little each beat)
            const int wg = (int) std::lround (st.guard * 0.5);
            ward = std::min ((int) (st.guard * 3.0) + 10, (int) (ward * 0.85) + wg);
            if (wg > 0 && beat % 2 == 0) fx.push_back ({ fxWard, wg });
            charge = std::min (8, charge + 1 + (st.tempo >= 6 ? 1 : 0));

            // the enemy
            if (e.special == spHeals && beat % 6 == 5 && enemyHp < enemyMaxHp)
            {
                const int h = enemyMaxHp / 10;
                enemyHp = std::min (enemyMaxHp, enemyHp + h);
                fx.push_back ({ fxEnemyHeal, h });
            }
            if (beat % e.every == e.every - 1 || e.special == spSwarm)
            {
                const bool surge = e.special == spSurge && attacks % 4 == 3;
                double raw = enemyDamageNext();
                raw *= 1.0 - std::min (0.5, st.clarity * 0.03);
                int hit = (int) std::lround (raw);
                const int absorbed = std::min (ward, hit);
                ward -= absorbed; hit -= absorbed;
                hp -= hit;
                ++attacks;
                fx.push_back ({ surge ? fxSurge : fxHurt, hit });
                if (has (rThorns)) { enemyHp -= 3; if (enemyHp <= 0) { winFight (meta); return; } }
                // heroes bless you: a curse in your chain
                if (e.special == spBlesses && ! blessedThisFight && hit > 0 && rng.chance (0.35))
                {
                    blessedThisFight = true;
                    static const int curses[5] = { mHiss, mWow, mMud, mCrackle, mSquash };
                    const int c = curses[rng.below (5)];
                    addCurse (c);
                    fx.push_back ({ fxBless, c });
                    message = string (e.name) + " blessed you: " + kModuleNames[c] + ".";
                }
                if (hp <= 0) { hp = 0; die (meta); return; }
            }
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
            ++floorsCleared;
            if (has (rLeech)) hp = std::min (maxHp, hp + 4);
            int gain = 12 + rng.below (9) + 8 * act;
            if (e.tier == 1) gain += 15;
            if (e.tier == 2) gain += 40;
            if (has (rCharon)) gain = gain * 3 / 2;
            souls += gain;
            message = "You destroyed the " + string (e.name) + ". +" + std::to_string (gain) + " souls.";
            if (e.tier == 2)
            {
                ++bossesKilled;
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
            if (act >= 2) { screen = scVictory; message = "The Chosen One falls. The surface is yours."; return; }
            ++act;
            maxHp += 10;
            hp = maxHp;
            buildMap();
            screen = scMap;
            message = "Deeper: " + string (kActNames[act]) + ". Your blood is restored.";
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
            screen = scDead;
            message = "Your blood runs out on floor " + std::to_string (floor + 1) + " of " + kActNames[act] + ".";
        }

        // Insight for this run (call once when it ends)
        int insightEarned() const { return floorsCleared + 3 * elitesKilled + 10 * bossesKilled + (screen == scVictory ? 25 : 0); }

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

        // The parameters this run sounds like (slots and the sound relics)
        void toParams (float* p) const
        {
            for (int s = 0; s < kSlots; ++s)
            {
                const Rite r = s < (int) chain.size() ? chain[(size_t) s] : Rite();
                p[slotType (s)] = (float) r.module;
                p[slotAmount (s)] = riteAmount (r) * 100.0f;
            }
            const int soundRelic[7] = { pFifthBell, pDrummersSkull, pMoonMirror, pIronLung, pGoldenRatio, pChoirStone, pBlackCandle };
            for (int i = 0; i < 7; ++i) p[soundRelic[i]] = has (i) ? 1.0f : 0.0f;
        }

        //======================================================================
        // ---- saving ----
        string save() const
        {
            std::ostringstream o;
            o << "D1 " << seed << ' ' << rng.s << ' ' << difficulty << ' ' << act << ' ' << floor << ' ' << at << ' ' << screen << ' ' << hp << ' ' << maxHp << ' ' << souls
              << ' ' << (int) daily << ' ' << (int) sandbox << ' ' << (int) started << ' ' << elitesKilled << ' ' << bossesKilled << ' ' << floorsCleared
              << ' ' << enemy << ' ' << enemyHp << ' ' << enemyMaxHp << ' ' << ward << ' ' << beat << ' ' << charge << ' ' << frenzy << ' ' << attacks << ' ' << (int) blessedThisFight
              << ' ' << marketRelic << ' ' << eventId << ' ' << pendingFrom << ' ' << pending.module << ' ' << pending.level << ' ' << pending.rarity << ' ' << pickFor
              << ' ' << (int) marketPurgeUsed << ' ' << (int) marketEmpowerUsed << ' ' << (int) insightClaimed;
            auto rites = [&o] (const std::vector<Rite>& v) { o << ' ' << v.size(); for (auto& r : v) o << ' ' << r.module << ' ' << r.level << ' ' << r.rarity; };
            auto ints = [&o] (const std::vector<int>& v) { o << ' ' << v.size(); for (int x : v) o << ' ' << x; };
            rites (chain); ints (relics); rites (offers); ints (prices); ints (relicOffers); ints (path);
            o << ' ' << map.size();
            for (auto& fl : map) { o << ' ' << fl.size(); for (auto& n : fl) { o << ' ' << n.type << ' ' << (int) std::lround (n.x * 1000.0f); ints (n.links); } }
            return o.str();
        }

        bool load (const string& s)
        {
            std::istringstream i (s);
            string tag; i >> tag;
            if (tag != "D1") return false;
            Run r;
            int dly = 0, sbx = 0, stt = 0, bl = 0, pu = 0, eu = 0, ic = 0;
            i >> r.seed >> r.rng.s >> r.difficulty >> r.act >> r.floor >> r.at >> r.screen >> r.hp >> r.maxHp >> r.souls >> dly >> sbx >> stt
              >> r.elitesKilled >> r.bossesKilled >> r.floorsCleared >> r.enemy >> r.enemyHp >> r.enemyMaxHp >> r.ward >> r.beat >> r.charge >> r.frenzy >> r.attacks >> bl
              >> r.marketRelic >> r.eventId >> r.pendingFrom >> r.pending.module >> r.pending.level >> r.pending.rarity >> r.pickFor >> pu >> eu >> ic;
            r.daily = dly != 0; r.sandbox = sbx != 0; r.started = stt != 0; r.blessedThisFight = bl != 0; r.marketPurgeUsed = pu != 0; r.marketEmpowerUsed = eu != 0; r.insightClaimed = ic != 0;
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
            if (r.chain.size() > (size_t) kSlots || r.enemy >= kNumEnemies || r.act < 0 || r.act > 2) return false;
            if (r.floor >= (int) r.map.size() || (r.floor >= 0 && (r.at < 0 || r.at >= (int) r.map[(size_t) r.floor].size()))) return false;
            for (size_t f = 0; f + 1 < r.map.size(); ++f) for (auto& n : r.map[f]) for (int l : n.links) if (l < 0 || l >= (int) r.map[f + 1].size()) return false;
            for (auto& x : r.chain) if (x.module < 0 || x.module >= kNumModules) return false;
            for (auto& x : r.relics) if (x < 0 || x >= kNumRelics) return false;
            *this = r;
            return true;
        }
    };
}
