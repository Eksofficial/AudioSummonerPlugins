#pragma once

// Bonecrawl's game: a cultist who fights on their own in an angled stone room.
// Plain C++ (no JUCE) so whole runs can be simulated offline. The editor paints
// it (BonecrawlArt.h) and wires its events to the DSP. World units are floor
// tiles; the room is N x N, with walls along x = 0 and y = 0.

#include "BonecrawlParams.h"
#include <vector>
#include <string>
#include <functional>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cctype>

namespace bcr
{
    struct Gear { int slot = 0, type = 0, rarity = 0, seed = 0; float amount = 0.0f; };

    inline uint32_t rarityRgb (int r)
    {
        static const uint32_t c[6] = { 0xffb8b0a0u, 0xff5ad05au, 0xff4a8cffu, 0xffb45affu, 0xffff9a2au, 0xffff3a5au };
        return c[std::max (0, std::min (5, r))];
    }

    struct Rng
    {
        uint32_t s = 0x9e3779b9u;
        void seed (uint32_t v) { s = v * 2654435761u + 0x6d2b79f5u; if (s == 0) s = 1; }
        uint32_t u() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
        float f() { return (float) (u() >> 8) * (1.0f / 16777216.0f); }
        int i (int n) { return n <= 0 ? 0 : (int) (u() % (uint32_t) n); }
        float range (float a, float b) { return a + (b - a) * f(); }
        bool chance (float p) { return f() < p; }
    };

    // the room's fixed features (shared with the painter)
    struct Door { int wall; float u; bool stairs, big; };   // wall 0: x = 0 (screen left), 1: y = 0 (screen right)
    inline const Door kDoors[4] = { { 0, 2.8f, false, false }, { 0, 7.6f, true, false }, { 1, 3.2f, false, false }, { 1, 8.2f, false, true } };
    struct Torch { int wall; float u; };
    inline const Torch kTorches[6] = { { 0, 1.2f }, { 0, 5.2f }, { 0, 10.2f }, { 1, 1.4f }, { 1, 5.8f }, { 1, 10.6f } };
    constexpr float kRoom = 12.0f;
    constexpr float kTorchZ = 1.75f;
    constexpr float kCircleX = 6.4f, kCircleY = 6.4f, kCircleR = 1.5f;   // the ritual circle

    class Game
    {
    public:
        enum Kind { skeleton = 0, demon = 1, boss = 2 };
        struct Enemy
        {
            int kind = 0, id = 0;
            float x = 0, y = 0, hp = 1, maxHp = 1, dmg = 1, speed = 1, cd = 0.6f, flash = 0, dead = -1;
            float face = 0, walk = 0, atk = 0, burn = 0, enter = 0;
            bool elite = false, fireKill = false, moving = false;
        };
        struct Bolt { float x, y, z, vx, vy, vz, life, dmg; int target; bool crit; };
        struct Patch { float x, y, t, life, size; uint32_t seed; };
        struct Drop { int kind = 0; float x = 0, y = 0, t = 0; int value = 0; Gear gear; };   // 0 coins, 1 potion, 2 gear
        struct Text { float x, y, z, t; std::string s; uint32_t c; };
        enum PartKind { ember, spark, smoke, blood, bone, heal, glint };
        struct Particle { int kind; float x, y, z, vx, vy, vz, t, life, size; uint32_t c; };
        enum StainKind { stBlood, stScorch, stBones, stCorpse };
        struct Stain { int kind; float x, y, r; uint32_t seed; };
        struct Flash { float x, y, z, t, life, power; uint32_t c; };

        // hooks (the editor posts events to the DSP and reads the gear parameters)
        std::function<void (int, float, float)> post;
        std::function<Gear (int)> equipped;

        // ---- the run (saved with the project) ----
        int level = 1, xp = 0, gold = 0, floor = 1, potions = 2, kills = 0, best = 1;
        float hp = 60.0f;
        bool hasBag = false;
        Gear bag;
        bool camping = false;

        int maxHp() const { return 52 + level * 8; }
        int xpNeed() const { return (int) (20.0 * std::pow ((double) level, 1.4)); }
        int potionPrice() const { return 20 + 5 * floor; }
        int gamblePrice() const { return 50 + 15 * floor; }
        int upgradePrice (int rarity) const { return 60 * (rarity + 1) * std::max (1, floor / 2); }

        // ---- the hero ----
        float hx = 7.5f, hy = 7.5f, face = 0.785f, walk = 0, castT = 0, novaT = -1, novaX = 0, novaY = 0;
        float hurtT = 0, dyingT = 0, diedT = 0, atkCd = 0, novaCd = 2.0f, kiteT = 0, kiteCd = 0, kdx = 0, kdy = 0, lvlT = 0;
        bool moving = false;
        float campX = 6.0f, campY = 6.0f;

        // ---- the floor ----
        std::vector<Enemy> enemies;
        std::vector<Bolt> bolts;
        std::vector<Patch> patches;
        std::vector<Drop> drops;
        std::vector<Text> texts;
        std::vector<Particle> parts;
        std::vector<Stain> stains;     // the painter bakes these into the floor and clears them
        std::vector<Flash> flashes;
        std::string banner;
        uint32_t bannerC = 0xfffff4c0u;
        float bannerT = 0;
        bool stairsOpen = false;
        float stairsT = 0;
        int roomVersion = 0;
        double time = 0;
        Rng rnd;

        Game() { rnd.seed (12345u); newFloor(); }

        //======================================================================
        void say (float x, float y, float z, const std::string& s, uint32_t c) { texts.push_back ({ x, y, z, 1.1f, s, c }); }
        void shout (const std::string& s, uint32_t c) { banner = s; bannerC = c; bannerT = 2.4f; }

        std::string save() const
        {
            char b[256];
            std::snprintf (b, sizeof (b), "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.3f", level, xp, gold, floor, potions, kills, best,
                           hasBag ? 1 : 0, bag.slot, bag.type, bag.rarity, (double) bag.amount);
            return b;
        }
        void load (const std::string& s)
        {
            std::vector<std::string> t;
            std::string cur;
            for (char ch : s) { if (ch == ',') { t.push_back (cur); cur.clear(); } else cur += ch; }
            t.push_back (cur);
            if (t.size() < 7) return;
            auto I = [&t] (size_t k) { return std::atoi (t[k].c_str()); };
            auto cl = [] (int v, int lo, int hi) { return std::max (lo, std::min (hi, v)); };
            level = cl (I (0), 1, 999); xp = std::max (0, I (1)); gold = std::max (0, I (2));
            floor = cl (I (3), 1, 9999); potions = cl (I (4), 0, 5); kills = std::max (0, I (5)); best = cl (I (6), 1, 9999);
            hp = (float) maxHp();
            hasBag = false;
            if (t.size() >= 12 && I (7) > 0)
            {
                bag.slot = cl (I (8), 0, kSlots - 1); bag.type = cl (I (9), 0, sk::affix::kNumTypes - 1);
                bag.rarity = cl (I (10), 0, 5); bag.amount = std::max (0.0f, std::min (1.0f, (float) std::atof (t[11].c_str())));
                hasBag = bag.type > 0;
            }
            camping = false;
            newFloor();
        }
        void newRun()
        {
            level = 1; xp = 0; gold = 0; floor = 1; potions = 2; kills = 0; hasBag = false;
            hp = (float) maxHp();
            camping = false;
            newFloor();
        }

        void newFloor()
        {
            enemies.clear(); bolts.clear(); patches.clear(); drops.clear(); texts.clear(); parts.clear(); stains.clear(); flashes.clear();
            floorKills = 0; bossDone = (floor % 5) != 0; bossSpawned = false; stairsOpen = false; stairsT = 0; target = -1;
            hx = 7.6f; hy = 7.2f; face = -2.3f; novaT = -1; castT = 0; kiteT = 0;
            spawnT = 1.5f;
            ++roomVersion;
        }

        //======================================================================
        float damage() const
        {
            const auto w = gear (0);
            return 5.0f + level * 1.6f + (w.type > 0 ? w.rarity * 3.0f + w.amount * 6.0f : 0.0f);
        }
        float armour() const
        {
            const auto h = gear (4), a = gear (2);
            return std::min (0.6f, (h.type > 0 ? 0.04f + h.rarity * 0.04f : 0.0f) + (a.type > 0 ? 0.03f + a.rarity * 0.03f : 0.0f) + level * 0.005f);
        }
        float speed() const { const auto b = gear (3); return 2.1f * (1.0f + (b.type > 0 ? 0.06f + b.rarity * 0.05f : 0.0f)); }
        float mult() const { return (float) std::pow (1.18, floor - 1); }
        float pan (float x, float y) const { return std::max (-1.0f, std::min (1.0f, (x - y) / (kRoom * 0.6f))); }

        bool canCamp() const
        {
            for (auto& e : enemies) if (e.dead < 0.0f) return false;
            return dyingT <= 0.0f && diedT <= 0.0f;
        }
        // returns false (and says why) when it can't
        bool toggleCamp()
        {
            if (camping) { camping = false; spawnT = 2.0f; shout ("BACK TO THE FIGHT", 0xfffff4c0u); return true; }
            if (! canCamp()) { say (hx, hy, 2.0f, "MONSTERS NEARBY!", 0xffff5a4au); return false; }
            camping = true;
            target = -1;
            bolts.clear();
            campX = std::max (3.2f, std::min (8.8f, hx));
            campY = std::max (3.2f, std::min (8.8f, hy));
            hx = campX - 0.9f; hy = campY - 0.9f; face = 0.785f;
            return true;
        }
        // the camp's three stalls (0 merchant, 1 chest, 2 anvil) and the fire
        void stallPos (int i, float& x, float& y) const
        {
            static const float o[3][2] = { { -1.5f, 0.9f }, { 0.95f, 0.95f }, { 0.9f, -1.5f } };
            x = campX + o[i][0]; y = campY + o[i][1];
        }

        void drinkPotion()
        {
            if (potions <= 0 || hp >= maxHp() || dyingT > 0.0f) return;
            --potions;
            hp = std::min ((float) maxHp(), hp + maxHp() * 0.5f);
            send (evPotion, 0.0f, 0.0f);
            say (hx, hy, 2.0f, "+HP", 0xffff8a7au);
            for (int k = 0; k < 14; ++k)
                addPart (heal, hx + rnd.range (-0.3f, 0.3f), hy + rnd.range (-0.3f, 0.3f), rnd.range (0.1f, 1.2f), 0, 0, rnd.range (0.5f, 1.2f), rnd.range (0.6f, 1.1f), 1.0f, 0xffff5040u);
        }

        Gear rollGear (int minRarity)
        {
            Gear g;
            g.slot = rnd.i (kSlots);
            g.type = kFamily[g.slot][rnd.i (4)];
            double odds[6] = { 55.0, 27.0, 12.0, 4.5, 1.3, 0.2 };
            const double sh = std::min (40.0, (floor - 1) * 1.6);
            odds[0] -= sh; odds[1] += sh * 0.35; odds[2] += sh * 0.3; odds[3] += sh * 0.22; odds[4] += sh * 0.1; odds[5] += sh * 0.03;
            double total = 0; for (double o : odds) total += o;
            double x = rnd.f() * total;
            for (int i = 0; i < 6; ++i) { if (x < odds[i]) { g.rarity = i; break; } x -= odds[i]; }
            g.rarity = std::max (g.rarity, minRarity);
            g.amount = rarityLo (g.rarity) + (rarityHi (g.rarity) - rarityLo (g.rarity)) * rnd.f();
            g.seed = rnd.i (1000);
            return g;
        }
        static float rarityLo (int r) { static const float lo[6] = { 0.15f, 0.2f, 0.3f, 0.4f, 0.55f, 0.7f }; return lo[std::max (0, std::min (5, r))]; }
        static float rarityHi (int r) { static const float hi[6] = { 0.35f, 0.45f, 0.6f, 0.75f, 0.9f, 1.0f }; return hi[std::max (0, std::min (5, r))]; }

        //======================================================================
        void step (float dt, float inLevel, int onsets)
        {
            time += dt;
            if (lastOnsets < 0) lastOnsets = onsets;
            for (auto& t : texts) { t.t -= dt; t.z += 0.6f * dt; }
            texts.erase (std::remove_if (texts.begin(), texts.end(), [] (const Text& t) { return t.t <= 0.0f; }), texts.end());
            for (auto& f : flashes) f.t += dt;
            flashes.erase (std::remove_if (flashes.begin(), flashes.end(), [] (const Flash& f) { return f.t >= f.life; }), flashes.end());
            bannerT = std::max (0.0f, bannerT - dt);
            hurtT = std::max (0.0f, hurtT - dt);
            castT = std::max (0.0f, castT - dt);
            lvlT = std::max (0.0f, lvlT - dt);
            if (novaT >= 0.0f) { novaT += dt; if (novaT > 0.7f) novaT = -1.0f; }
            stairsT = stairsOpen ? std::min (1.0f, stairsT + dt * 0.6f) : 0.0f;
            stepParticles (dt);
            stepPatches (dt);
            if (stains.size() > 600) stains.erase (stains.begin(), stains.begin() + (long) (stains.size() - 600));

            if (camping)
            {
                hp = std::min ((float) maxHp(), hp + maxHp() * 0.25f * dt);
                lastOnsets = onsets;
                moving = false;
                if (rnd.chance (dt * 18.0f))
                    addPart (ember, campX + rnd.range (-0.2f, 0.2f), campY + rnd.range (-0.2f, 0.2f), 0.4f, rnd.range (-0.2f, 0.2f), rnd.range (-0.2f, 0.2f), rnd.range (0.6f, 1.4f), rnd.range (0.8f, 1.6f), 1.0f, 0xffff8a30u);
                return;
            }
            if (dyingT > 0.0f)
            {
                dyingT -= dt;
                for (auto& e : enemies) if (e.dead >= 0.0f) e.dead += dt;
                if (dyingT <= 0.0f) finishDeath();
                return;
            }
            if (diedT > 0.0f) { diedT -= dt; lastOnsets = onsets; return; }

            atkCd -= dt; novaCd -= dt; kiteCd -= dt;
            // the track brings them: louder, more; every hit, maybe a skeleton
            spawnT -= dt * (0.35f + 2.2f * inLevel);
            if (! stairsOpen && spawnT <= 0.0f) { spawn (false); spawnT = std::max (0.8f, 3.2f - floor * 0.12f); }
            if (! stairsOpen && onsets != lastOnsets && rnd.chance (0.35f)) spawn (true);
            lastOnsets = onsets;

            heroAI (dt);
            if (dyingT > 0.0f) return;
            stepBolts (dt);
            stepEnemies (dt);
            if (dyingT > 0.0f) return;
            pickUp (dt);

            if (! stairsOpen && floorKills >= 6 + floor * 2 && bossDone)
            {
                stairsOpen = true;
                shout ("THE WAY DOWN OPENS", 0xfffff4c0u);
            }
            const auto& sd = kDoors[1];
            if (stairsOpen && stairsT > 0.6f && dist (hx, hy, 0.75f, sd.u) < 0.45f)
            {
                ++floor; best = std::max (best, floor);
                send (evStairs, 0.0f, 0.0f);
                newFloor();
                shout ("DEPTH " + std::to_string (floor), 0xfffff4c0u);
            }
        }

        int target = -1;   // an enemy id

    private:
        int floorKills = 0, lastOnsets = -1, nextId = 1;
        bool bossDone = true, bossSpawned = false;
        float spawnT = 1.0f;

        Gear gear (int s) const { return equipped ? equipped (s) : Gear {}; }
        void send (int ev, float a, float b) { if (post) post (ev, a, b); }
        static float dist (float ax, float ay, float bx, float by) { return std::hypot (ax - bx, ay - by); }
        static float clampf (float v, float lo, float hi) { return std::max (lo, std::min (hi, v)); }

        void addPart (int kind, float x, float y, float z, float vx, float vy, float vz, float life, float size, uint32_t c)
        {
            if (parts.size() > 700) return;
            parts.push_back ({ kind, x, y, z, vx, vy, vz, 0.0f, life, size, c });
        }

        Enemy* byId (int id)
        {
            for (auto& e : enemies) if (e.id == id && e.dead < 0.0f) return &e;
            return nullptr;
        }

        //======================================================================
        void spawn (bool fromOnset)
        {
            const int cap = std::min (10, 3 + floor / 2);
            int alive = 0;
            for (auto& e : enemies) if (e.dead < 0.0f) ++alive;
            if (alive >= cap) return;
            Enemy e;
            e.id = nextId++;
            // from a dark doorway, or out of the dark at the front
            const int w = rnd.i (5);
            if (w < 3)
            {
                const auto& d = kDoors[w == 0 ? 0 : (w == 1 ? 2 : 3)];
                e.x = d.wall == 0 ? 0.55f : d.u; e.y = d.wall == 0 ? d.u : 0.55f;
            }
            else if (w == 3) { e.x = 11.6f; e.y = rnd.range (3.0f, 10.5f); }
            else { e.x = rnd.range (3.0f, 10.5f); e.y = 11.6f; }
            const float m = mult();
            const bool bossTime = ! bossDone && ! bossSpawned && floorKills >= (6 + floor * 2) / 2;
            if (bossTime)
            {
                e.kind = boss; e.hp = e.maxHp = 260.0f * m; e.dmg = 11.0f * m; e.speed = 0.75f;
                e.x = kDoors[3].u; e.y = 0.7f;
                bossSpawned = true;
                send (evRoar, 0.0f, 0.0f);
                shout ("THE PIT LORD AWAKENS", 0xffff5a4au);
            }
            else if (floor >= 3 && rnd.chance (0.25f)) { e.kind = demon; e.hp = e.maxHp = 30.0f * m; e.dmg = 6.0f * m; e.speed = 1.05f; }
            else { e.kind = skeleton; e.hp = e.maxHp = 12.0f * m; e.dmg = 3.0f * m; e.speed = fromOnset ? 1.3f : 0.95f; }
            if (e.kind != boss && rnd.chance (0.08f)) { e.elite = true; e.hp = e.maxHp = e.hp * 2.5f; e.dmg *= 1.4f; }
            e.face = std::atan2 (hy - e.y, hx - e.x);
            e.walk = rnd.range (0.0f, 6.0f);
            enemies.push_back (e);
        }

        void gore (const Enemy& e, int n, float force)
        {
            const float z = e.kind == boss ? 1.8f : 0.9f;
            for (int k = 0; k < n; ++k)
            {
                const float a = rnd.range (0.0f, 6.2832f), v = rnd.range (0.4f, 1.6f) * force;
                if (e.kind == skeleton)
                    addPart (bone, e.x, e.y, z, std::cos (a) * v, std::sin (a) * v, rnd.range (0.5f, 2.5f), rnd.range (1.0f, 2.2f), rnd.range (0.6f, 1.2f), 0xffd8ceb4u);
                else
                    addPart (blood, e.x, e.y, z, std::cos (a) * v, std::sin (a) * v, rnd.range (0.3f, 2.2f), 2.0f, rnd.range (0.6f, 1.3f), e.kind == boss ? 0xff5a0a06u : 0xff6a0c0au);
            }
        }

        void hitEnemy (Enemy& e, float dmg, bool crit, bool fire)
        {
            e.hp -= dmg;
            e.flash = 0.14f;
            if (fire) e.burn = std::max (e.burn, 1.0f);
            send (evHit, crit ? 1.0f : 0.0f, pan (e.x, e.y));
            say (e.x, e.y, e.kind == boss ? 3.4f : 1.8f, std::to_string ((int) dmg), crit ? 0xffffd04au : 0xfffff0dcu);
            gore (e, crit ? 10 : 5, crit ? 1.3f : 1.0f);
            if (e.hp <= 0.0f) killEnemy (e, fire);
        }

        void killEnemy (Enemy& e, bool fire)
        {
            if (e.dead >= 0.0f) return;
            e.dead = 0.0f;
            e.fireKill = fire;
            ++kills; ++floorKills;
            send (evDie, (float) e.kind, pan (e.x, e.y));
            gore (e, e.kind == boss ? 40 : (e.elite ? 22 : 12), 1.5f);
            if (e.kind != skeleton) stains.push_back ({ stBlood, e.x, e.y, e.kind == boss ? 0.9f : 0.45f, rnd.u() });
            const float m = mult();
            gainXp ((int) ((e.kind == boss ? 80.0f : e.kind == demon ? 10.0f : 4.0f) * m * (e.elite ? 3.0f : 1.0f)));
            auto near = [this, &e] (float r) { return std::make_pair (clampf (e.x + rnd.range (-r, r), 1.0f, kRoom - 1.0f), clampf (e.y + rnd.range (-r, r), 1.0f, kRoom - 1.0f)); };
            if (rnd.chance (0.85f) || e.elite || e.kind == boss)
            {
                auto p = near (0.35f);
                drops.push_back ({ 0, p.first, p.second, 0.0f, (int) ((3 + rnd.i (6)) * m * (e.elite ? 3 : 1)), {} });
            }
            if (rnd.chance (e.kind == demon ? 0.25f : 0.14f)) { auto p = near (0.4f); drops.push_back ({ 1, p.first, p.second, 0.0f, 0, {} }); }
            if (e.kind == boss)
            {
                bossDone = true;
                for (int k = 0; k < 4; ++k) { auto p = near (1.0f); Drop d { 2, p.first, p.second, 0.0f, 0, {} }; d.gear = rollGear (3); drops.push_back (d); }
                auto p = near (0.8f);
                drops.push_back ({ 1, p.first, p.second, 0.0f, 0, {} });
            }
            else if (e.elite || rnd.chance (e.kind == demon ? 0.5f : 0.32f))
            {
                auto p = near (0.4f);
                Drop d { 2, p.first, p.second, 0.0f, 0, {} };
                d.gear = rollGear (e.elite ? 2 : (e.kind == demon ? 1 : 0));
                drops.push_back (d);
            }
        }

        void gainXp (int n)
        {
            xp += n;
            while (xp >= xpNeed())
            {
                xp -= xpNeed();
                ++level;
                hp = (float) maxHp();
                lvlT = 1.6f;
                send (evLevel, 0.0f, 0.0f);
                say (hx, hy, 2.3f, "LEVEL UP!", 0xffffd04au);
                for (int k = 0; k < 30; ++k)
                {
                    const float a = rnd.range (0.0f, 6.2832f);
                    addPart (glint, hx + std::cos (a) * 0.45f, hy + std::sin (a) * 0.45f, rnd.range (0.0f, 0.4f), 0, 0, rnd.range (0.8f, 2.0f), rnd.range (0.8f, 1.4f), 1.0f, 0xffffd060u);
                }
            }
        }

        void heroDies()
        {
            dyingT = 2.0f;
            target = -1;
            bolts.clear();
            stains.push_back ({ stBlood, hx, hy, 0.6f, rnd.u() });
        }
        void finishDeath()
        {
            dyingT = 0.0f;
            gold = (int) (gold * 0.75f);
            floor = std::max (1, floor - 1);
            hp = (float) maxHp();
            newFloor();
            diedT = 1.6f;
        }

        //======================================================================
        void moveHero (float dx, float dy, float dt, float k = 1.0f)
        {
            const float d = std::hypot (dx, dy);
            if (d < 1.0e-4f) return;
            const float s = speed() * k * dt;
            hx = clampf (hx + dx / d * s, 1.0f, kRoom - 1.0f);
            hy = clampf (hy + dy / d * s, 1.0f, kRoom - 1.0f);
            face = std::atan2 (dy, dx);
            walk += s * 5.5f;
            moving = true;
        }
        void walkTo (float x, float y, float dt)
        {
            if (dist (x, y, hx, hy) > 0.08f) moveHero (x - hx, y - hy, dt);
        }

        void heroAI (float dt)
        {
            moving = false;
            if (hp < maxHp() * 0.38f && potions > 0) drinkPotion();

            // a ring of fire when they crowd in
            if (novaCd <= 0.0f)
            {
                int near = 0;
                for (auto& e : enemies)
                    if (e.dead < 0.0f && dist (e.x, e.y, hx, hy) < (e.kind == boss ? 2.6f : 1.9f)) near += e.kind == boss ? 2 : 1;
                if (near >= 3) nova();
            }

            // pick a target: the nearest, unless the current one is about as near
            Enemy* t = byId (target);
            {
                Enemy* bestE = nullptr;
                float bd = 1.0e9f;
                for (auto& e : enemies)
                    if (e.dead < 0.0f) { const float d = dist (e.x, e.y, hx, hy); if (d < bd) { bd = d; bestE = &e; } }
                if (bestE != nullptr && (t == nullptr || bd < dist (t->x, t->y, hx, hy) * 0.6f)) t = bestE;
                target = t != nullptr ? t->id : -1;
            }

            kiteT -= dt;
            if (t != nullptr)
            {
                const float d = dist (t->x, t->y, hx, hy);
                int adj = 0;
                float ax = 0, ay = 0;
                for (auto& e : enemies)
                {
                    if (e.dead >= 0.0f) continue;
                    const float dd = std::max (0.05f, dist (e.x, e.y, hx, hy));
                    if (dd < (e.kind == boss ? 1.7f : 1.05f)) { ++adj; ax += (hx - e.x) / dd; ay += (hy - e.y) / dd; }
                }
                if (kiteT <= 0.0f && kiteCd <= 0.0f && adj > 0 && (hp < maxHp() * 0.6f || adj >= 2))
                {
                    // step back, away from them and toward the open middle
                    const float cx = kRoom * 0.5f - hx, cy = kRoom * 0.5f - hy, cl = std::max (0.1f, std::hypot (cx, cy));
                    const float al = std::max (0.1f, std::hypot (ax, ay));
                    kdx = ax / al + 0.7f * cx / cl; kdy = ay / al + 0.7f * cy / cl;
                    kiteT = 0.65f; kiteCd = 2.4f;
                }
                const float range = t->kind == boss ? 4.4f : 3.9f;
                // grab loot lying close by when nothing is at arm's length
                const Drop* near = nullptr;
                if (adj == 0 && d > 2.2f)
                    for (const auto& dr : drops)
                        if (dr.t >= 0.3f && ! (dr.kind == 2 && hasBag) && ! (dr.kind == 1 && potions >= 5) && dist (dr.x, dr.y, hx, hy) < 1.3f) { near = &dr; break; }
                if (kiteT > 0.0f) moveHero (kdx, kdy, dt, 1.15f);
                else if (near != nullptr) walkTo (near->x, near->y, dt);
                else if (d > range) moveHero (t->x - hx, t->y - hy, dt);
                else
                {
                    face = std::atan2 (t->y - hy, t->x - hx);
                    if (atkCd <= 0.0f) cast (*t);
                }
            }
            else
            {
                // loot, then the stairs, then back to the circle
                const Drop* loot = nullptr;
                float bd = 1.0e9f;
                for (const auto& dr : drops)
                {
                    if (dr.t < 0.3f || (dr.kind == 2 && hasBag) || (dr.kind == 1 && potions >= 5)) continue;
                    const float d = dist (dr.x, dr.y, hx, hy);
                    if (d < bd) { bd = d; loot = &dr; }
                }
                if (loot != nullptr) walkTo (loot->x, loot->y, dt);
                else if (stairsOpen && stairsT > 0.6f) walkTo (0.7f, kDoors[1].u, dt);
                else if (dist (hx, hy, kCircleX + 0.6f, kCircleY + 0.6f) > 1.4f) walkTo (kCircleX + 0.6f, kCircleY + 0.6f, dt);
                else face += dt * 0.15f * std::sin ((float) time * 0.4f);
            }
        }

        void cast (Enemy& t)
        {
            atkCd = 0.5f;
            castT = 0.32f;
            send (evSwing, 0.0f, pan (hx, hy));
            const float fx = std::cos (face), fy = std::sin (face);
            Bolt b;
            b.x = hx + fx * 0.38f - fy * 0.12f; b.y = hy + fy * 0.38f + fx * 0.12f; b.z = 1.15f;
            const float tz = t.kind == boss ? 1.8f : 0.95f;
            const float dx = t.x - b.x, dy = t.y - b.y, dz = tz - b.z, dl = std::max (0.1f, std::sqrt (dx * dx + dy * dy + dz * dz));
            const float v = 8.5f;
            b.vx = dx / dl * v; b.vy = dy / dl * v; b.vz = dz / dl * v;
            b.life = 1.2f; b.target = t.id;
            b.crit = rnd.chance (0.15f);
            b.dmg = damage() * (b.crit ? 2.0f : 1.0f) * (0.85f + 0.3f * rnd.f());
            bolts.push_back (b);
        }

        void nova()
        {
            novaCd = 5.0f;
            novaT = 0.0f; novaX = hx; novaY = hy;
            send (evWhirl, 0.0f, 0.0f);
            flashes.push_back ({ hx, hy, 0.8f, 0.0f, 0.6f, 3.0f, 0xffff8a30u });
            for (auto& e : enemies)
                if (e.dead < 0.0f && dist (e.x, e.y, hx, hy) < (e.kind == boss ? 2.9f : 2.3f))
                    hitEnemy (e, damage() * 1.5f, false, true);
            for (int k = 0; k < 7; ++k)
            {
                const float a = k * 0.8976f + rnd.range (-0.25f, 0.25f), r = rnd.range (1.0f, 1.6f);
                patches.push_back ({ clampf (hx + std::cos (a) * r, 0.6f, kRoom - 0.4f), clampf (hy + std::sin (a) * r, 0.6f, kRoom - 0.4f), 0.0f, rnd.range (2.0f, 3.0f), rnd.range (0.7f, 1.1f), rnd.u() });
            }
            for (int k = 0; k < 40; ++k)
            {
                const float a = rnd.range (0.0f, 6.2832f), v = rnd.range (2.0f, 4.0f);
                addPart (ember, hx, hy, 0.5f, std::cos (a) * v, std::sin (a) * v, rnd.range (0.2f, 1.2f), rnd.range (0.5f, 1.0f), 1.3f, 0xffffa040u);
            }
        }

        void stepBolts (float dt)
        {
            for (auto& b : bolts)
            {
                b.life -= dt;
                if (auto* t = byId (b.target))
                {
                    // steer gently toward its target
                    const float tz = t->kind == boss ? 1.8f : 0.95f;
                    const float dx = t->x - b.x, dy = t->y - b.y, dz = tz - b.z, dl = std::max (0.05f, std::sqrt (dx * dx + dy * dy + dz * dz));
                    const float v = std::sqrt (b.vx * b.vx + b.vy * b.vy + b.vz * b.vz), k = std::min (1.0f, dt * 8.0f);
                    b.vx += (dx / dl * v - b.vx) * k; b.vy += (dy / dl * v - b.vy) * k; b.vz += (dz / dl * v - b.vz) * k;
                }
                b.x += b.vx * dt; b.y += b.vy * dt; b.z += b.vz * dt;
                for (int k = 0; k < 2; ++k)
                    addPart (ember, b.x + rnd.range (-0.05f, 0.05f), b.y + rnd.range (-0.05f, 0.05f), b.z + rnd.range (-0.05f, 0.05f),
                             -b.vx * 0.05f + rnd.range (-0.3f, 0.3f), -b.vy * 0.05f + rnd.range (-0.3f, 0.3f), rnd.range (0.1f, 0.6f), rnd.range (0.25f, 0.5f), 0.9f, 0xffff9a30u);
                if (rnd.chance (0.4f)) addPart (smoke, b.x, b.y, b.z, 0, 0, 0.3f, rnd.range (0.5f, 0.9f), 0.8f, 0xff1a1614u);
                Enemy* hit = nullptr;
                for (auto& e : enemies)
                {
                    if (e.dead >= 0.0f) continue;
                    const float r = e.kind == boss ? 0.7f : 0.38f;
                    if (dist (e.x, e.y, b.x, b.y) < r) { hit = &e; break; }
                }
                if (hit != nullptr || b.life <= 0.0f || b.x < 0.2f || b.y < 0.2f || b.x > kRoom || b.y > kRoom)
                {
                    flashes.push_back ({ b.x, b.y, b.z, 0.0f, 0.3f, hit != nullptr ? 1.6f : 0.8f, 0xffffa040u });
                    for (int k = 0; k < (hit != nullptr ? 14 : 6); ++k)
                    {
                        const float a = rnd.range (0.0f, 6.2832f), v = rnd.range (1.0f, 3.5f);
                        addPart (spark, b.x, b.y, b.z, std::cos (a) * v, std::sin (a) * v, rnd.range (0.0f, 2.5f), rnd.range (0.2f, 0.45f), 1.0f, 0xffffc060u);
                    }
                    if (hit != nullptr) hitEnemy (*hit, b.dmg, b.crit, true);
                    b.life = -99.0f;
                }
            }
            bolts.erase (std::remove_if (bolts.begin(), bolts.end(), [] (const Bolt& b) { return b.life <= -50.0f; }), bolts.end());
        }

        void stepPatches (float dt)
        {
            for (auto& p : patches)
            {
                p.t += dt;
                const float k = std::min (1.0f, std::min (p.t * 6.0f, (p.life - p.t) * 2.0f));
                if (rnd.chance (dt * 14.0f * k))
                    addPart (ember, p.x + rnd.range (-0.25f, 0.25f), p.y + rnd.range (-0.25f, 0.25f), 0.3f, rnd.range (-0.15f, 0.15f), rnd.range (-0.15f, 0.15f), rnd.range (0.8f, 1.8f), rnd.range (0.6f, 1.2f), 1.0f, 0xffff8a30u);
                if (rnd.chance (dt * 4.0f * k)) addPart (smoke, p.x, p.y, 0.8f, 0, 0, 0.5f, rnd.range (1.2f, 2.0f), 1.4f, 0xff1c1714u);
                if (camping || dyingT > 0.0f) continue;
                for (auto& e : enemies)
                    if (e.dead < 0.0f && dist (e.x, e.y, p.x, p.y) < 0.55f * p.size + (e.kind == boss ? 0.4f : 0.0f))
                    {
                        e.hp -= damage() * 0.6f * dt;
                        e.burn = std::max (e.burn, 0.5f);
                        if (e.hp <= 0.0f) killEnemy (e, true);
                    }
            }
            for (auto& p : patches)
                if (p.t >= p.life) stains.push_back ({ stScorch, p.x, p.y, 0.45f * p.size, p.seed });
            patches.erase (std::remove_if (patches.begin(), patches.end(), [] (const Patch& p) { return p.t >= p.life; }), patches.end());
        }

        void stepEnemies (float dt)
        {
            for (auto& e : enemies)
            {
                if (e.dead >= 0.0f) { e.dead += dt; continue; }
                e.enter = std::min (1.0f, e.enter + dt * 1.5f);
                e.flash = std::max (0.0f, e.flash - dt);
                e.burn = std::max (0.0f, e.burn - dt);
                if (e.burn > 0.0f && rnd.chance (dt * 20.0f))
                    addPart (ember, e.x + rnd.range (-0.2f, 0.2f), e.y + rnd.range (-0.2f, 0.2f), rnd.range (0.3f, e.kind == boss ? 2.4f : 1.3f),
                             0, 0, rnd.range (0.5f, 1.2f), rnd.range (0.4f, 0.8f), 0.9f, 0xffff8a30u);
                const float dx = hx - e.x, dy = hy - e.y, d = std::max (0.01f, std::hypot (dx, dy));
                e.face = std::atan2 (dy, dx);
                const float reach = e.kind == boss ? 1.35f : (e.kind == demon ? 0.85f : 0.75f);
                e.moving = false;
                if (e.atk > 0.0f)
                {
                    e.atk -= dt;
                    if (e.atk <= 0.0f && d < reach * 1.4f)
                    {
                        const float dmg = e.dmg * (1.0f - armour());
                        hp -= dmg; hurtT = 0.25f;
                        send (evHurt, 0.0f, pan (hx, hy));
                        say (hx, hy, 2.0f, "-" + std::to_string ((int) std::ceil (dmg)), 0xffff5a4au);
                        for (int k = 0; k < 4; ++k)
                        {
                            const float a = rnd.range (0.0f, 6.2832f);
                            addPart (blood, hx, hy, 1.0f, std::cos (a), std::sin (a), rnd.range (0.3f, 1.5f), 2.0f, 0.8f, 0xff6a0c0au);
                        }
                        if (hp <= 0.0f) { hp = 0.0f; heroDies(); return; }
                    }
                }
                else if (d > reach)
                {
                    const float s = e.speed * dt;
                    e.x += dx / d * s; e.y += dy / d * s;
                    e.walk += s * (e.kind == boss ? 3.0f : 6.0f);
                    e.moving = true;
                }
                else
                {
                    e.cd -= dt;
                    if (e.cd <= 0.0f) { e.cd = e.kind == boss ? 1.6f : 1.2f; e.atk = e.kind == boss ? 0.5f : 0.35f; }
                }
            }
            // keep them from standing in each other
            for (size_t i = 0; i < enemies.size(); ++i)
                for (size_t j = i + 1; j < enemies.size(); ++j)
                {
                    auto& a = enemies[i]; auto& b = enemies[j];
                    if (a.dead >= 0.0f || b.dead >= 0.0f) continue;
                    const float r = (a.kind == boss || b.kind == boss) ? 1.1f : 0.55f;
                    const float dx = b.x - a.x, dy = b.y - a.y, d = std::hypot (dx, dy);
                    if (d < r && d > 1.0e-4f) { const float p = (r - d) * 0.5f; a.x -= dx / d * p; a.y -= dy / d * p; b.x += dx / d * p; b.y += dy / d * p; }
                    else if (d <= 1.0e-4f) { b.x += 0.1f; }
                }
            for (auto& e : enemies)
                if (e.dead < 0.0f && e.enter >= 1.0f) { e.x = clampf (e.x, 0.6f, kRoom - 0.4f); e.y = clampf (e.y, 0.6f, kRoom - 0.4f); }
            // the long dead leave their mark on the floor
            for (auto& e : enemies)
                if (e.dead > 3.0f)
                    stains.push_back ({ e.fireKill ? stScorch : (e.kind == skeleton ? stBones : stCorpse), e.x, e.y, e.kind == boss ? 1.0f : 0.4f, (uint32_t) e.id * 7919u });
            enemies.erase (std::remove_if (enemies.begin(), enemies.end(), [] (const Enemy& e) { return e.dead > 3.0f; }), enemies.end());
        }

        void stepParticles (float dt)
        {
            for (auto& p : parts)
            {
                p.t += dt;
                switch (p.kind)
                {
                    case ember: p.vz += (0.6f - p.vz) * dt * 1.5f; p.vx *= 1.0f - dt * 1.5f; p.vy *= 1.0f - dt * 1.5f;
                                p.vx += (rnd.f() - 0.5f) * dt * 3.0f; p.vy += (rnd.f() - 0.5f) * dt * 3.0f; break;
                    case smoke: p.size += dt * 0.8f; p.vx += 0.15f * dt; break;
                    case heal: case glint: p.vz *= 1.0f - dt; break;
                    default: p.vz -= 9.0f * dt; break;
                }
                p.x += p.vx * dt; p.y += p.vy * dt; p.z += p.vz * dt;
                if (p.z <= 0.0f && (p.kind == spark || p.kind == blood || p.kind == bone))
                {
                    p.z = 0.0f;
                    if (p.kind == blood) { stains.push_back ({ stBlood, p.x, p.y, 0.05f + 0.07f * p.size, rnd.u() }); p.t = p.life; }
                    else if (p.kind == spark) p.t = p.life;
                    else { p.vx *= 0.3f; p.vy *= 0.3f; p.vz = std::abs (p.vz) * 0.25f; if (p.vz < 0.3f) { p.vz = 0; p.vx = 0; p.vy = 0; } }
                }
            }
            parts.erase (std::remove_if (parts.begin(), parts.end(), [] (const Particle& p) { return p.t >= p.life; }), parts.end());
        }

        void pickUp (float dt)
        {
            for (auto& dr : drops)
            {
                dr.t += dt;
                if (dr.t < 0.3f || dist (dr.x, dr.y, hx, hy) > 0.45f) continue;
                if (dr.kind == 0)
                {
                    gold += dr.value; send (evCoin, 0.0f, pan (dr.x, dr.y));
                    say (dr.x, dr.y, 1.2f, "+" + std::to_string (dr.value), 0xffe8b84au); dr.t = -99.0f;
                }
                else if (dr.kind == 1) { if (potions < 5) { ++potions; dr.t = -99.0f; send (evCoin, 0.0f, pan (dr.x, dr.y)); } }
                else if (! hasBag)
                {
                    hasBag = true; bag = dr.gear; dr.t = -99.0f;
                    send (evLoot, (float) bag.rarity, pan (dr.x, dr.y));
                    std::string r = kRarityNames[bag.rarity];
                    for (auto& ch : r) ch = (char) std::toupper ((unsigned char) ch);
                    say (dr.x, dr.y, 1.6f, r, rarityRgb (bag.rarity));
                }
            }
            drops.erase (std::remove_if (drops.begin(), drops.end(), [] (const Drop& d) { return d.t < -1.0f; }), drops.end());
        }
    };
}
