#pragma once

// Gauntlet 2.0 run: timing, streak and Fury, rounds and trials, perks, score,
// the Familiar (autoplayer), the four takes and the Hungering Rune boss.
//
// Plain C++, no JUCE. Nothing here allocates after construction; the takes
// keep fixed-size buffers. TakeBank::save / load (text) are for the message
// thread only.

#include "GauntletChart.h"
#include <array>
#include <vector>
#include <string>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <atomic>
#include <algorithm>

namespace gnt
{
    // Score, streak and timing tables (starting points; tune by ear).
    struct Timing
    {
        static constexpr double perfectS = 0.035, goodS = 0.080, lateS = 0.150;
        static constexpr int hitsPerTier = 6;
        static constexpr int roundBeats = 32;          // 8 bars of 4/4
        static constexpr int ticksPerBeat = 960;       // takes are stored on this grid
    };

    enum Perk
    {
        perkGhostEcho = 0, perkPitchTide, perkKiln, perkDoubleCast, perkChoir, perkEmberRain, perkBoneEcho, perkLongFury, perkRune,
        kNumPerks
    };
    inline const char* const kPerkNames[kNumPerks] =
        { "Ghost Echo", "Pitch Tide", "Kiln", "Double Cast", "Choir", "Ember Rain", "Bone Echo", "Long Fury", "Hungering Rune" };
    inline const char* const kPerkText[kNumPerks] =
    {
        "Wisp: a Perfect leaves an echo of the hit that comes back next bar.",
        "Wisp: the combo transposes the wisps up a scale.",
        "Brazier: every heat tier one step higher.",
        "Bones: runes play twice.",
        "Well: the vowel sings out, wider and doubled.",
        "Brazier: Perfect strikes spit embers.",
        "Bones: every rune is also thrown into the Wisp echoes.",
        "Fury: a broken streak drops one tier instead of all of them.",
        "???: the Hungering Rune bites on every Perfect and growls with the streak."
    };

    enum Trial { trHitLane = 0, trNoLate, trReachTier, trPerfects, trNoMiss, trRunes, kNumTrials };

    enum Source { srcNone = 0, srcPlayer, srcTake, srcFamiliar };

    //==========================================================================
    // Deterministic noise from a seed and a position (renders repeat).
    inline uint64_t mix64 (uint64_t z)
    {
        z += 0x9e3779b97f4a7c15ull;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
        return z ^ (z >> 31);
    }
    inline double uni64 (uint64_t& s) { s = mix64 (s); return (double) (s >> 11) * (1.0 / 9007199254740992.0); }

    //==========================================================================
    // The Familiar: what it does with one note. Decided from the seed, the
    // lane and the note's beat position, so a render is the same wherever
    // playback starts.
    struct FamiliarPlan { bool hit = false; double errS = 0.0; bool holdFull = false; };

    inline FamiliarPlan familiarPlan (uint32_t seed, int lane, double beatOfNote, double vel, bool hold, double skill)
    {
        skill = sk::clampd (skill, 0.0, 1.0);
        uint64_t s = mix64 ((uint64_t) seed * 0x100000001b3ull ^ (uint64_t) (lane + 1) * 0x9e3779b9ull
                            ^ (uint64_t) (int64_t) std::llround (beatOfNote * 192.0));
        // musical: downbeats and backbeats matter more than sixteenths
        const double f = beatOfNote - std::floor (beatOfNote);
        double imp = 0.55;
        if (f < 0.06 || f > 0.94) imp = 1.0;
        else if (std::abs (f - 0.5) < 0.06) imp = 0.85;
        if (lane == laneWell) imp = 0.9;
        imp = std::min (1.0, imp * (0.8 + 0.25 * vel));
        const double p = imp * (0.6 + 0.4 * skill) + (1.0 - imp) * skill * 0.8;
        FamiliarPlan pl;
        pl.hit = uni64 (s) < p;
        const double sigma = 0.005 + (1.0 - skill) * 0.040;
        pl.errS = (uni64 (s) + uni64 (s) + uni64 (s) - 1.5) * sigma * 2.0 + 0.003 * (1.0 - skill);
        pl.holdFull = hold && uni64 (s) < 0.35 + 0.65 * skill;
        return pl;
    }

    //==========================================================================
    // Takes: events on the song position (ticks of 1/960 beat).
    enum TakeKind { tkDown = 0, tkUp, tkSteer, tkClaim, tkRelease, tkBoss };

    struct TakeEvent
    {
        int64_t tick = 0;
        uint8_t lane = 0, kind = 0;
        uint16_t value = 0;      // steer 0..65535, boss 1 wake / 0 sleep
        uint16_t pass = 0;       // the recording pass that wrote it
    };

    class TakeBank
    {
    public:
        static constexpr int kTakes = 4, kCap = 16384;

        TakeBank() { for (auto& t : ev) t.assign ((size_t) kCap, TakeEvent {}); count.fill (0); }

        int size (int take) const { return count[(size_t) take]; }
        const TakeEvent& at (int take, int i) const { return ev[(size_t) take][(size_t) i]; }
        bool full (int take) const { return count[(size_t) take] >= kCap; }

        int laneCount (int take, int lane) const
        {
            int c = 0;
            for (int i = 0; i < count[(size_t) take]; ++i)
            {
                const auto& e = ev[(size_t) take][(size_t) i];
                if (e.lane == lane && (e.kind == tkDown)) ++c;
            }
            return c;
        }

        // insert keeping the order (ties after existing ones); returns the index or -1
        int insert (int take, const TakeEvent& e, int from = 0)
        {
            auto& v = ev[(size_t) take];
            int& c = count[(size_t) take];
            if (c >= kCap) return -1;
            int i = std::max (0, std::min (from, c));
            while (i > 0 && v[(size_t) (i - 1)].tick > e.tick) --i;
            while (i < c && v[(size_t) i].tick <= e.tick) ++i;
            std::memmove (&v[(size_t) i + 1], &v[(size_t) i], sizeof (TakeEvent) * (size_t) (c - i));
            v[(size_t) i] = e;
            ++c;
            return i;
        }
        void erase (int take, int i)
        {
            auto& v = ev[(size_t) take];
            int& c = count[(size_t) take];
            if (i < 0 || i >= c) return;
            std::memmove (&v[(size_t) i], &v[(size_t) i + 1], sizeof (TakeEvent) * (size_t) (c - i - 1));
            --c;
        }
        void clear (int take, int lane = -1)
        {
            if (lane < 0) { count[(size_t) take] = 0; return; }
            auto& v = ev[(size_t) take];
            int& c = count[(size_t) take];
            int w = 0;
            for (int i = 0; i < c; ++i) if (v[(size_t) i].lane != lane) v[(size_t) w++] = v[(size_t) i];
            c = w;
        }
        int seek (int take, int64_t tick) const   // first event with tick > the given one
        {
            const auto& v = ev[(size_t) take];
            int lo = 0, hi = count[(size_t) take];
            while (lo < hi) { const int m = (lo + hi) / 2; if (v[(size_t) m].tick <= tick) lo = m + 1; else hi = m; }
            return lo;
        }
        void swapWith (TakeBank& o) { for (int t = 0; t < kTakes; ++t) std::swap (ev[(size_t) t], o.ev[(size_t) t]); std::swap (count, o.count); }

        // Text form for the state tree: "GT1" then per take "|t:" and events "tick,lane,kind,value;"
        std::string save() const
        {
            std::string s = "GT1";
            char b[64];
            for (int t = 0; t < kTakes; ++t)
            {
                std::snprintf (b, sizeof (b), "|%d:", t);
                s += b;
                for (int i = 0; i < count[(size_t) t]; ++i)
                {
                    const auto& e = ev[(size_t) t][(size_t) i];
                    std::snprintf (b, sizeof (b), "%lld,%d,%d,%d;", (long long) e.tick, (int) e.lane, (int) e.kind, (int) e.value);
                    s += b;
                }
            }
            return s;
        }
        bool load (const std::string& s)
        {
            count.fill (0);
            if (s.compare (0, 3, "GT1") != 0) return s.empty();
            const char* p = s.c_str() + 3;
            int take = -1;
            while (*p)
            {
                if (*p == '|') { take = std::atoi (p + 1); while (*p && *p != ':') ++p; if (*p) ++p; continue; }
                if (take < 0 || take >= kTakes) return false;
                char* q = nullptr;
                const long long tick = std::strtoll (p, &q, 10); if (q == p || *q != ',') return false; p = q + 1;
                const long lane = std::strtol (p, &q, 10); if (*q != ',') return false; p = q + 1;
                const long kind = std::strtol (p, &q, 10); if (*q != ',') return false; p = q + 1;
                const long val = std::strtol (p, &q, 10); if (*q != ';') return false; p = q + 1;
                if (count[(size_t) take] >= kCap) continue;
                TakeEvent e; e.tick = tick; e.lane = (uint8_t) std::max (0L, std::min (4L, lane));
                e.kind = (uint8_t) std::max (0L, std::min (5L, kind)); e.value = (uint16_t) std::max (0L, std::min (65535L, val));
                insert (take, e, count[(size_t) take]);
            }
            return true;
        }

    private:
        std::array<std::vector<TakeEvent>, kTakes> ev;
        std::array<int, kTakes> count {};
    };

    //==========================================================================
    // What lasts across a Lock Randomness restart (the processor copies a
    // clean engine over the running one on every play): the takes and the
    // best scores. Copy-assigning keeps what is here; copy-constructing copies.
    struct Keep
    {
        TakeBank bank, staged;
        std::atomic<unsigned> seq { 0 };          // odd while the audio thread writes the bank
        std::atomic<bool> stagedReady { false };
        long long bestSong = 0, bestRound = 0;
        int bestStars = 0, bestStreak = 0;

        Keep() = default;
        Keep (const Keep& o) : bank (o.bank), bestSong (o.bestSong), bestRound (o.bestRound), bestStars (o.bestStars), bestStreak (o.bestStreak) {}
        Keep& operator= (const Keep&) { return *this; }

        void beginWrite() { seq.fetch_add (1, std::memory_order_acq_rel); }
        void endWrite()   { seq.fetch_add (1, std::memory_order_acq_rel); }
    };

    //==========================================================================
    struct RoundStats
    {
        int hits = 0, notes = 0, perfects = 0, lates = 0, misses = 0, runes = 0, strikes = 0, maxTier = 1;
        long long score = 0;
        std::array<int, kAllLanes> laneHits {}, laneNotes {}, laneLates {};
    };

    struct TrialState
    {
        int kind = trHitLane, lane = laneBrazier, target = 12, total = 16;
        int count = 0;
        bool done = false, failed = false;
    };

    // The game state: streak, Fury, rounds, trials, perks, score, the boss.
    class Run
    {
    public:
        void reset (uint32_t newSeed)
        {
            seed = newSeed;
            streak = 0; tier = 1; prevTier = 1;
            round = -1; stats = RoundStats {}; prevStats = RoundStats {}; trial = TrialState {};
            songScore = 0; lastStars = 0; lastAcc = 0; lastCleared = false;
            offerOpen = false; offer.fill (-1); offerCount = 0;
            cleanRounds = 0; bossRound = -100; bossNow = false; hunger = 0; bossResult = 0;
            ascensionStarted = false;
        }

        //----------------------------------------------------------------------
        // A hit (any performer). Returns the score it earned.
        long long hit (int lane, int quality, bool player, bool longFury)
        {
            (void) longFury;
            ++streak;
            prevTier = tier;
            tier = std::min (8, 1 + streak / Timing::hitsPerTier);
            ascensionStarted = tier == 8 && prevTier < 8;
            if (bossNow) hunger = std::max (0.0, hunger - (quality == qPerfect ? 0.10 : 0.05));
            if (! player) return 0;
            const long long base = quality == qPerfect ? 300 : (quality == qGood ? 150 : 60);
            const long long sc = base * tier;
            ++stats.hits; ++stats.notes; ++stats.strikes;
            ++stats.laneHits[(size_t) lane]; ++stats.laneNotes[(size_t) lane];
            if (quality == qPerfect) ++stats.perfects;
            if (quality == qLate) { ++stats.lates; ++stats.laneLates[(size_t) lane]; }
            stats.maxTier = std::max (stats.maxTier, tier);
            stats.score += sc; songScore += sc;
            updateTrial();
            return sc;
        }

        // A note went past unstruck while someone plays its lane. True: the Fall plays.
        bool miss (int lane, bool player, bool longFury)
        {
            const bool fall = streak >= Timing::hitsPerTier;
            if (longFury && tier > 1) streak = (tier - 2) * Timing::hitsPerTier;
            else streak = 0;
            prevTier = tier;
            tier = std::min (8, 1 + streak / Timing::hitsPerTier);
            if (bossNow) hunger = std::min (1.0, hunger + 0.15);
            if (player)
            {
                ++stats.misses; ++stats.notes; ++stats.laneNotes[(size_t) lane];
                if (trial.kind == trNoMiss) trial.failed = true;
                updateTrial();
            }
            return fall;
        }

        void holdBonus (double beats) { const long long b = (long long) (beats * 50.0) * tier; stats.score += b; songScore += b; }
        void runeCast (bool player) { if (player) { ++stats.runes; updateTrial(); } }
        void strikeCounted() { ++stats.strikes; }

        //----------------------------------------------------------------------
        // The round clock (beats at the strike line). ownedPerks: bit mask.
        // Returns true when a round just ended.
        bool clock (double beat, unsigned ownedPerks)
        {
            const long long r = (long long) std::floor (beat / Timing::roundBeats);
            if (r == round) return false;
            const bool next = round >= 0 && r == round + 1;
            bool ended = false;
            if (next && stats.strikes >= 4) { finishRound (ownedPerks); ended = true; }
            else if (! next) { cleanRounds = 0; }
            prevStats = stats;
            round = r;
            stats = RoundStats {};
            bossNow = r == bossRound;
            if (bossNow) hunger = 0.25;
            startTrial();
            return ended;
        }

        // pick from the offer: returns the perk (the editor sets its parameter), -1 if none
        int pick (int slot)
        {
            if (! offerOpen || slot < 0 || slot >= offerCount) return -1;
            offerOpen = false;
            return offer[(size_t) slot];
        }
        void dismissOffer() { offerOpen = false; }
        void newSong() { const uint32_t s = seed; reset (s); }

        //----------------------------------------------------------------------
        int streak = 0, tier = 1, prevTier = 1;
        bool ascensionStarted = false;
        long long round = -1;
        RoundStats stats, prevStats;
        TrialState trial;
        long long songScore = 0;
        int lastStars = 0;
        double lastAcc = 0;
        bool lastCleared = false;
        bool offerOpen = false;
        std::array<int, 3> offer { -1, -1, -1 };
        int offerCount = 0;
        int cleanRounds = 0;
        long long bossRound = -100;
        bool bossNow = false;
        double hunger = 0;
        int bossResult = 0;      // 1 beaten, -1 devoured (the last boss)
        bool devourNow = false;  // set when a boss round is lost (the engine plays the collapse)

    private:
        void startTrial()
        {
            uint64_t s = mix64 ((uint64_t) seed ^ (uint64_t) (round * 7919 + 13));
            trial = TrialState {};
            trial.kind = (int) (uni64 (s) * kNumTrials) % kNumTrials;
            // the busiest lane of the last round (or a fair pick)
            int best = -1, bestN = 0;
            for (int l = 0; l < kLanes; ++l) if (prevStats.laneNotes[(size_t) l] > bestN) { bestN = prevStats.laneNotes[(size_t) l]; best = l; }
            trial.lane = best >= 0 && uni64 (s) < 0.6 ? best : (int) (uni64 (s) * kLanes) % kLanes;
            const int seen = prevStats.laneNotes[(size_t) trial.lane];
            switch (trial.kind)
            {
                case trHitLane:   trial.total = seen > 0 ? seen : 16; trial.target = std::max (4, (int) std::lround (trial.total * 0.75)); break;
                case trNoLate:    trial.target = 6; break;
                case trReachTier: trial.target = 4; break;
                case trPerfects:  trial.target = 8; break;
                case trNoMiss:    trial.target = 12; break;
                default:          trial.target = 2; break;
            }
            if (bossNow) { trial.kind = trNoMiss; trial.target = 8; }
        }

        void updateTrial()
        {
            switch (trial.kind)
            {
                case trHitLane:   trial.count = stats.laneHits[(size_t) trial.lane]; break;
                case trNoLate:    trial.count = stats.laneHits[(size_t) trial.lane]; if (stats.laneLates[(size_t) trial.lane] > 0) trial.failed = true; break;
                case trReachTier: trial.count = stats.maxTier; break;
                case trPerfects:  trial.count = stats.perfects; break;
                case trNoMiss:    trial.count = stats.hits; break;
                default:          trial.count = stats.runes; break;
            }
            if (! trial.failed && trial.count >= trial.target) trial.done = true;
        }

        void finishRound (unsigned owned)
        {
            const double acc = stats.notes > 0 ? (double) stats.hits / stats.notes : 0.0;
            lastAcc = acc;
            lastCleared = trial.done && ! trial.failed;
            lastStars = acc >= 0.95 && lastCleared ? 3 : (acc >= 0.8 ? 2 : (acc >= 0.6 ? 1 : 0));
            bool runeEarned = false;
            if (bossNow)
            {
                if (hunger > 0.6) { bossResult = -1; devourNow = true; }
                else { bossResult = 1; runeEarned = true; songScore += 5000LL * tier; }
                cleanRounds = 0;
            }
            else
            {
                cleanRounds = acc >= 0.9 ? cleanRounds + 1 : 0;
                if (cleanRounds >= 3) { bossRound = round + 1; cleanRounds = 0; }   // the next round wakes it
            }
            // the perks on offer: three you do not have yet
            if (lastCleared || runeEarned)
            {
                uint64_t s = mix64 ((uint64_t) seed * 31ull ^ (uint64_t) (round * 104729 + 7));
                int cand[kNumPerks], nc = 0;
                for (int p = 0; p < kNumPerks; ++p) if (! (owned & (1u << p)) && p != perkRune) cand[nc++] = p;
                offerCount = 0;
                if (runeEarned && ! (owned & (1u << perkRune))) offer[(size_t) offerCount++] = perkRune;
                while (offerCount < 3 && nc > 0)
                {
                    const int k = (int) (uni64 (s) * nc) % nc;
                    offer[(size_t) offerCount++] = cand[k];
                    cand[k] = cand[--nc];
                }
                offerOpen = offerCount > 0;
            }
        }

        uint32_t seed = 1;
    };
}
