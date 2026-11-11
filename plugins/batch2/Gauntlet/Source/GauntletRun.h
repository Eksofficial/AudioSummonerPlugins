#pragma once

// Gauntlet 2.0 run: timing windows, streak and Fury, rounds and trials,
// perks, score and stars, the Familiar (autoplayer), the four takes and the
// Hungering Rune boss.
//
// The Conductor ties them to the chart: it judges strikes against the notes
// on the NoteBoard, plays the Familiar and the take, counts misses, keeps the
// round clock, and hands the engine a short list of Actions (gestures, hold
// releases, steering, misses, the Fall, Ascension) to play on the lanes.
//
// Who plays a lane (in order): you (a strike in the last two bars, or a lane
// you touched while recording), the take (it has notes on that lane and the
// transport is playing), the Familiar (if on). A lane nobody plays lets its
// notes pass clean.
//
// Plain C++, no JUCE. Nothing here allocates after construction: the takes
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
    // Timing, score and streak tables (starting points; tune by ear).
    struct Timing
    {
        static constexpr double perfectS = 0.035, goodS = 0.080, lateS = 0.150;
        static constexpr int hitsPerTier = 6;
        static constexpr int roundBeats = 32;          // 8 bars of 4/4
        static constexpr int ticksPerBeat = 960;       // takes are stored on this grid
        static constexpr double claimBeats = 8.0;      // a lane stays yours this long after a strike
        static constexpr double ascensionBeats = 8.0;
    };

    // |strike - note| in seconds -> Perfect / Good / Late (qMiss outside the window)
    inline int judge (double dtSeconds)
    {
        const double d = std::abs (dtSeconds);
        return d <= Timing::perfectS ? qPerfect : (d <= Timing::goodS ? qGood : (d <= Timing::lateS ? qLate : qMiss));
    }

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
    inline const char* const kTrialText[kNumTrials] =
        { "Hit %d of %d on %s", "%d on %s with no Late", "Reach %dx", "%d Perfects", "%d hits without a miss", "Cast %d runes" };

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
    // playback starts. It favours downbeats and backbeats, skips more of the
    // offbeat sixteenths at low skill, and very rarely slips (a real miss).
    struct FamiliarPlan { bool hit = false, slip = false, holdFull = false; double errS = 0.0; };

    inline FamiliarPlan familiarPlan (uint32_t seed, int lane, double beatOfNote, double vel, bool hold, double skill)
    {
        skill = sk::clampd (skill, 0.0, 1.0);
        uint64_t s = mix64 ((uint64_t) seed * 0x100000001b3ull ^ (uint64_t) (lane + 1) * 0x9e3779b9ull
                            ^ (uint64_t) (int64_t) std::llround (beatOfNote * 192.0));
        const double f = beatOfNote - std::floor (beatOfNote);
        double imp = 0.55;
        if (f < 0.06 || f > 0.94) imp = 1.0;
        else if (std::abs (f - 0.5) < 0.06) imp = 0.85;
        if (lane == laneWell || lane == laneRune) imp = 0.9;
        imp = std::min (1.0, imp * (0.8 + 0.25 * vel));
        const double p = imp * (0.6 + 0.4 * skill) + (1.0 - imp) * skill * 0.8;
        FamiliarPlan pl;
        pl.hit = uni64 (s) < p;
        const double sigma = 0.004 + (1.0 - skill) * 0.030;
        pl.errS = (uni64 (s) + uni64 (s) + uni64 (s) - 1.5) * sigma * 2.0 + 0.004 * (1.0 - skill);
        pl.holdFull = hold && uni64 (s) < 0.35 + 0.65 * skill;
        pl.slip = ! pl.hit && uni64 (s) < (1.0 - skill) * 0.15;
        return pl;
    }

    //==========================================================================
    // Takes: events on the song position (ticks of 1/960 beat).
    enum TakeKind { tkDown = 0, tkUp, tkSteer, tkSteerOff, kTakeKinds };

    struct TakeEvent
    {
        int64_t tick = 0;
        uint8_t lane = 0, kind = 0;
        uint16_t value = 0;      // steer 0..65535
        uint16_t pass = 0;       // the recording pass that wrote it (not saved)
    };

    // One edit of the take bank. The engine applies them and lists them in
    // the View (the journal), so the editor can apply the very same edits to
    // its own copy (TakeBank::apply) and save it in the state tree.
    enum OpKind { opAdd = 0, opErase, opClear };
    struct TakeOp
    {
        uint32_t seq = 0;                  // 24-bit, wraps
        uint8_t op = opAdd, take = 0, lane = 0, kind = 0;   // opClear: lane 255 = the whole take
        uint16_t value = 0, pass = 0;
        int64_t a = 0, b = 0;              // opAdd: a = tick; opErase: ticks in (a, b] of other passes
    };
    inline constexpr uint32_t kSeqMask = 0xFFFFFF;

    class TakeBank
    {
    public:
        static constexpr int kTakes = 4, kCap = 16384;

        TakeBank() { for (auto& t : ev) t.assign ((size_t) kCap, TakeEvent {}); count.fill (0); }

        int size (int take) const { return count[(size_t) take]; }
        const TakeEvent& at (int take, int i) const { return ev[(size_t) take][(size_t) i]; }
        bool full (int take) const { return count[(size_t) take] >= kCap; }

        // strikes (key downs) of one lane in a take
        int laneCount (int take, int lane) const { return lane >= 0 && lane < kAllLanes ? downs[(size_t) take][(size_t) lane] : 0; }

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
            count1 (take, e, 1);
            return i;
        }
        // events of one lane with tick in (a, b], except those of one pass
        void eraseRange (int take, int lane, int64_t a, int64_t b, int keepPass)
        {
            auto& v = ev[(size_t) take];
            int& c = count[(size_t) take];
            int w = 0;
            for (int i = 0; i < c; ++i)
            {
                const auto& e = v[(size_t) i];
                const bool gone = e.lane == lane && e.tick > a && e.tick <= b && (int) e.pass != keepPass;
                if (! gone) v[(size_t) w++] = e;
                else count1 (take, e, -1);
            }
            c = w;
        }
        void clear (int take, int lane = -1)
        {
            if (lane < 0) { count[(size_t) take] = 0; downs[(size_t) take].fill (0); return; }
            auto& v = ev[(size_t) take];
            int& c = count[(size_t) take];
            int w = 0;
            for (int i = 0; i < c; ++i) if (v[(size_t) i].lane != lane) v[(size_t) w++] = v[(size_t) i];
            c = w;
            downs[(size_t) take][(size_t) lane] = 0;
        }
        void clearAll() { count.fill (0); for (auto& d : downs) d.fill (0); }
        int seek (int take, int64_t tick) const   // first event with tick > the given one
        {
            const auto& v = ev[(size_t) take];
            int lo = 0, hi = count[(size_t) take];
            while (lo < hi) { const int m = (lo + hi) / 2; if (v[(size_t) m].tick <= tick) lo = m + 1; else hi = m; }
            return lo;
        }
        void swapWith (TakeBank& o) { for (int t = 0; t < kTakes; ++t) std::swap (ev[(size_t) t], o.ev[(size_t) t]); std::swap (count, o.count); std::swap (downs, o.downs); }

        void apply (const TakeOp& o)
        {
            if (o.take >= kTakes) return;
            if (o.op == opAdd)
            {
                TakeEvent e; e.tick = o.a; e.lane = o.lane; e.kind = o.kind; e.value = o.value; e.pass = o.pass;
                insert (o.take, e, count[(size_t) o.take]);
            }
            else if (o.op == opErase) eraseRange (o.take, o.lane, o.a, o.b, o.pass);
            else clear (o.take, o.lane == 255 ? -1 : (int) o.lane);
        }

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
            clearAll();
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
                TakeEvent e; e.tick = tick; e.lane = (uint8_t) std::max (0L, std::min ((long) laneRune, lane));
                e.kind = (uint8_t) std::max (0L, std::min ((long) kTakeKinds - 1, kind)); e.value = (uint16_t) std::max (0L, std::min (65535L, val));
                insert (take, e, count[(size_t) take]);
            }
            return true;
        }

    private:
        void count1 (int take, const TakeEvent& e, int d)
        {
            if (e.kind == tkDown && e.lane < kAllLanes) downs[(size_t) take][(size_t) e.lane] += d;
        }
        std::array<std::vector<TakeEvent>, kTakes> ev;
        std::array<int, kTakes> count {};
        std::array<std::array<int, kAllLanes>, kTakes> downs {};
    };

    //==========================================================================
    // What lasts across a Lock Randomness restart (the processor copies a
    // clean engine over the running one on every play): the takes, the
    // journal, the record arm and the best scores. Copy-assigning keeps what
    // is here; copy-constructing copies.
    struct Keep
    {
        static constexpr int kJournal = 256, kJournalSafe = 200;

        TakeBank bank, staged;
        std::atomic<bool> stagedReady { false };   // loadExtra() -> audio thread
        std::array<TakeOp, kJournal> journal {};
        uint32_t seq = 0, ack = 0;                  // 24-bit
        long long ackAt = -1;                       // sample (engine time) of the last ack; -1 never
        bool recArmed = false;
        uint16_t pass = 0;
        long long bestSong = 0, bestRound = 0;
        int bestStars = 0, bestStreak = 0;
        uint32_t rev = 0;                           // bumps on every change (the View's take counts)

        Keep() = default;
        Keep (const Keep& o) : bank (o.bank), journal (o.journal), seq (o.seq), ack (o.ack), ackAt (o.ackAt), recArmed (o.recArmed), pass (o.pass),
                               bestSong (o.bestSong), bestRound (o.bestRound), bestStars (o.bestStars), bestStreak (o.bestStreak), rev (o.rev) {}
        Keep& operator= (const Keep&) { return *this; }

        uint32_t pendingOps() const { return (seq - ack) & kSeqMask; }
        bool journalRoom() const { return pendingOps() < (uint32_t) kJournalSafe; }

        // apply an edit and list it for the editor; false (nothing done) if the journal is full
        bool post (TakeOp o)
        {
            if (! journalRoom()) return false;
            seq = (seq + 1) & kSeqMask;
            o.seq = seq;
            journal[(size_t) (seq % kJournal)] = o;
            bank.apply (o);
            ++rev;
            return true;
        }
        void acknowledge (uint32_t s, long long now)
        {
            // only forward (within the journal)
            const uint32_t ahead = (s - ack) & kSeqMask;
            if (ahead <= pendingOps()) ack = s & kSeqMask;
            ackAt = now;
        }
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
            streak = 0; tier = 1; prevTier = 1; tierCap = 8;
            round = -1; stats = RoundStats {}; prevStats = RoundStats {}; trial = TrialState {};
            songScore = 0; lastStars = 0; lastAcc = 0; lastCleared = false; lastRoundScore = 0; roundEnded = 0;
            offerOpen = false; offer.fill (-1); offerCount = 0;
            cleanRounds = 0; bossRound = -100; bossNow = false; hunger = 0; bossResult = 0; devourNow = false;
            ascensionStarted = false;
        }

        //----------------------------------------------------------------------
        // A hit. human: you or your take (scores and counts for the round).
        long long hit (int lane, int quality, bool human)
        {
            ++streak;
            prevTier = tier;
            tier = std::min ({ 8, tierCap, 1 + streak / Timing::hitsPerTier });
            ascensionStarted = tier == 8 && prevTier < 8;
            if (bossNow) hunger = std::max (0.0, hunger - (quality == qPerfect ? 0.08 : 0.04));
            if (! human) return 0;
            const long long base = quality == qPerfect ? 300 : (quality == qGood ? 150 : 60);
            const long long sc = base * tier;
            ++stats.hits; ++stats.notes;
            ++stats.laneHits[(size_t) lane]; ++stats.laneNotes[(size_t) lane];
            if (quality == qPerfect) ++stats.perfects;
            if (quality == qLate) { ++stats.lates; ++stats.laneLates[(size_t) lane]; }
            stats.maxTier = std::max (stats.maxTier, tier);
            stats.score += sc; songScore += sc;
            updateTrial();
            return sc;
        }

        // A note went past unstruck (or the Familiar slipped). True: the Fall plays.
        bool miss (int lane, bool human, bool longFury)
        {
            const bool fall = tier >= 2;
            if (longFury && tier > 1) streak = (tier - 2) * Timing::hitsPerTier;
            else streak = 0;
            prevTier = tier;
            tier = std::min ({ 8, tierCap, 1 + streak / Timing::hitsPerTier });
            if (bossNow) hunger = std::min (1.0, hunger + (human ? 0.12 : 0.06));
            if (human)
            {
                ++stats.misses; ++stats.notes; ++stats.laneNotes[(size_t) lane];
                if (trial.kind == trNoMiss) trial.failed = true;
                updateTrial();
            }
            return fall;
        }

        void holdBonus (double beats) { const long long b = (long long) (beats * 50.0) * tier; stats.score += b; songScore += b; }
        void runeCast (bool human) { if (human) { ++stats.runes; updateTrial(); } }
        void strikeCounted() { ++stats.strikes; }
        void setTierCap (int c) { tierCap = std::max (1, std::min (8, c)); if (tier > tierCap) tier = tierCap; }

        //----------------------------------------------------------------------
        // The round clock (beats at the strike line). ownedPerks: bit mask.
        // Returns true when a round just ended (scored).
        bool clock (double beat, unsigned ownedPerks)
        {
            const long long r = (long long) std::floor (beat / Timing::roundBeats);
            if (r == round) return false;
            const bool next = round >= 0 && r == round + 1;
            bool ended = false;
            if (next && stats.strikes >= 4) { finishRound (ownedPerks); ended = true; ++roundEnded; }
            else if (! next) { cleanRounds = 0; if (bossNow) bossRound = -100; }
            prevStats = stats;
            round = r;
            stats = RoundStats {};
            bossNow = r == bossRound;
            hunger = bossNow ? 0.25 : 0.0;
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
        void setSeed (uint32_t s) { seed = s; }

        //----------------------------------------------------------------------
        int streak = 0, tier = 1, prevTier = 1, tierCap = 8;
        bool ascensionStarted = false;
        long long round = -1;
        RoundStats stats, prevStats;
        TrialState trial;
        long long songScore = 0, lastRoundScore = 0;
        int lastStars = 0, roundEnded = 0;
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
            lastRoundScore = stats.score;
            lastCleared = trial.done && ! trial.failed;
            lastStars = acc >= 0.95 && lastCleared ? 3 : (acc >= 0.8 ? 2 : (acc >= 0.6 ? 1 : 0));
            bool runeEarned = false;
            if (bossNow)
            {
                if (hunger > 0.6) { bossResult = -1; devourNow = true; }
                else { bossResult = 1; runeEarned = true; songScore += 5000LL * tier; }
                cleanRounds = 0;
                bossRound = -100;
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
                offerOpen = false;   // no perk offers: the player does not play
            }
        }

        uint32_t seed = 1;
    };

    //==========================================================================
    // What the Conductor asks the lanes to do.
    enum ActionType { acGesture = 0, acRelease, acSteer, acSteerOff, acMiss, acFall, acAscend };
    struct Action
    {
        int type = acGesture, lane = 0, by = byNone, quality = qGood;
        double vel = 1.0, holdLen = 0.0, value = 0.0;   // holdLen: samples (0 tap, -1 still open)
        bool scored = false;                            // a judged note (not an empty strike)
    };

    // Everything the Conductor needs from the engine for one step.
    struct StepCtx
    {
        long long now = 0;          // the engine's sample count (input side)
        long long outNow = 0;       // the input-sample index now at the strike line
        double lineBeat = 0.0;      // song position (beats) at the strike line
        int64_t lineTick = 0;       // lineBeat in take ticks
        bool playing = false;       // the host transport (takes record and play only then)
        double spb = 24000.0, sr = 48000.0;
        bool familiar = true;
        double skill = 0.6;
        int take = 0;
        double offsetS = 0.0;       // Input Offset: your strikes count this much earlier
        bool predicting = false;
        unsigned perks = 0;
    };

    class Conductor
    {
    public:
        static constexpr int kQueue = 64, kSched = 32;
        static constexpr long long kNever = -(1LL << 60);   // times can be negative (the first lookahead)
        enum Owner { ownNone = 0, ownPlayer, ownTake, ownFamiliar };

        void reset (uint32_t newSeed)
        {
            seed = newSeed;
            run.reset (newSeed);
            for (auto& l : lanes) l = LaneState {};
            nq = 0; for (auto& s : sched) s.on = false;
            takeIdx = 0; lastTick = 0; tickValid = false; takeSel = -1;
            recording = false; touched.fill (false); sweep.fill (0);
            ascUntil = kNever; humanUntil = kNever;
            lastStepOut = kNever;
        }

        // a new seed (Lock Randomness, reroll) without starting the run again
        void setSeed (uint32_t s) { seed = s; run.setSeed (s); }

        //----------------------------------------------------------------------
        // You, from the editor (at the start of a block).
        void playerStrike (int lane, bool down, NoteBoard& board, const StepCtx& c)
        {
            if (lane < 0 || lane >= kAllLanes) return;
            auto& ls = lanes[(size_t) lane];
            ls.claimUntil = c.outNow + (long long) (Timing::claimBeats * c.spb);
            humanUntil = ls.claimUntil;
            const long long strikeT = c.outNow - (long long) std::llround (c.offsetS * c.sr);
            if (ls.down && ls.by != byPlayer) release (lane, board, c);   // take over from the take / Familiar
            if (recording && c.playing)
            {
                const int64_t tick = c.lineTick - (int64_t) std::llround (c.offsetS / (c.spb / c.sr) * Timing::ticksPerBeat);
                record (lane, down ? tkDown : tkUp, 0, tick, c);
            }
            if (down) strikeDown (lane, byPlayer, strikeT, board, c);
            else if (ls.down && ls.by == byPlayer) release (lane, board, c);
        }

        void playerSteer (double value, bool on, const StepCtx& c)
        {
            auto& ls = lanes[laneWell];
            ls.claimUntil = std::max (ls.claimUntil, c.outNow + (long long) (Timing::claimBeats * c.spb));
            if (recording && c.playing)
                record (laneWell, on ? tkSteer : tkSteerOff, (uint16_t) std::lround (sk::clampd (value, 0.0, 1.0) * 65535.0), c.lineTick, c);
            Action a; a.type = on ? acSteer : acSteerOff; a.lane = laneWell; a.by = byPlayer; a.value = value;
            push (a);
        }

        // Record arm (into the take chosen by the Take parameter). The editor
        // must acknowledge the journal while recording, or the pass stops.
        void setRecord (bool on, const StepCtx& c)
        {
            if (on == keep.recArmed) return;
            keep.recArmed = on;
            if (! on && recording) stopPass (c);
        }

        void clearTake (int take, int lane)
        {
            if (take < 0 || take >= TakeBank::kTakes) return;
            TakeOp o; o.op = opClear; o.take = (uint8_t) take; o.lane = (uint8_t) (lane < 0 ? 255 : lane);
            keep.post (o);
            takeSel = -1;   // re-seek
        }

        //----------------------------------------------------------------------
        // Once per control tick.
        void step (NoteBoard& board, const StepCtx& c)
        {
            run.setTierCap (c.outNow < humanUntil ? 8 : 1 + (int) std::lround (c.skill * 7.0));
            if (c.take != takeSel) { takeSel = c.take; tickValid = false; if (recording) stopPass (c); refreshTakeLanes(); }
            if (keep.rev != takeRev) refreshTakeLanes();

            recordStep (c);
            takeStep (board, c);
            familiarStep (board, c);
            scheduleStep (board, c);
            holdStep (board, c);
            missStep (board, c);

            if (run.clock (c.lineBeat, c.perks))
            {
                keep.bestRound = std::max (keep.bestRound, run.lastRoundScore);
                keep.bestStars = std::max (keep.bestStars, run.lastStars);
            }
            keep.bestSong = std::max (keep.bestSong, run.songScore);
            keep.bestStreak = std::max (keep.bestStreak, run.streak);
            lastStepOut = c.outNow;
        }

        // the actions of the last calls (the engine drains them)
        int actions() const { return nq; }
        const Action& action (int i) const { return queue[(size_t) i]; }
        void drained() { nq = 0; }

        int owner (int lane, const StepCtx& c) const
        {
            const auto& ls = lanes[(size_t) lane];
            if ((recording && touched[(size_t) lane]) || c.outNow < ls.claimUntil || (ls.down && ls.by == byPlayer)) return ownPlayer;
            if (c.playing && takeLanes[(size_t) lane] && ! (recording && touched[(size_t) lane])) return ownTake;
            if (c.familiar) return ownFamiliar;
            return ownNone;
        }
        bool ascending (long long outNow) const { return outNow < ascUntil; }
        bool isRecording() const { return recording; }
        bool laneDown (int lane) const { return lanes[(size_t) lane].down; }
        int lastResult (int lane) const { return lanes[(size_t) lane].lastResult; }
        long long lastResultAt (int lane) const { return lanes[(size_t) lane].lastResultAt; }
        int takeLaneNotes (int take, int lane) const { return takeCounts[(size_t) take][(size_t) lane]; }

        Run run;
        Keep keep;

    private:
        struct LaneState
        {
            bool down = false;
            int by = byNone, slot = -1;
            uint32_t noteId = 0;
            long long claimUntil = kNever, upAt = kNever, lastResultAt = kNever;
            int lastResult = qPending;
        };
        struct Sched { bool on = false; long long at = 0; Action a; };

        void push (const Action& a) { if (nq < kQueue) queue[(size_t) nq++] = a; }

        // a strike at strikeT (input-sample time at the strike line)
        void strikeDown (int lane, int by, long long strikeT, NoteBoard& board, const StepCtx& c)
        {
            auto& ls = lanes[(size_t) lane];
            if (ls.down) release (lane, board, c);
            const long long win = (long long) (Timing::lateS * c.sr);
            int best = -1; long long bd = win + 1;
            for (int i = 0; i < NoteBoard::kCap; ++i)
            {
                const auto& n = board.lane[(size_t) lane][(size_t) i];
                if (! n.used || n.result != qPending) continue;
                if (n.predicted && ! n.confirmed && ! c.predicting) continue;
                const long long d = std::llabs (n.t - strikeT);
                if (d < bd) { bd = d; best = i; }
            }
            const bool human = by != byFamiliar;
            Action a; a.type = acGesture; a.lane = lane; a.by = by;
            ls.down = true; ls.by = by; ls.slot = -1; ls.noteId = 0; ls.upAt = kNever;
            if (human) run.strikeCounted();
            if (best >= 0)
            {
                auto& n = board.lane[(size_t) lane][(size_t) best];
                const int q = judge ((double) (n.t - strikeT) / c.sr);
                n.result = (int8_t) q; n.by = (int8_t) by;
                run.hit (lane, q, human);
                if (run.ascensionStarted) { ascUntil = c.outNow + (long long) (Timing::ascensionBeats * c.spb); Action as; as.type = acAscend; push (as); }
                a.quality = q; a.vel = n.vel; a.scored = true;
                a.holdLen = n.hold ? (double) (n.end - n.t) : (n.open ? -1.0 : 0.0);
                ls.slot = best; ls.noteId = n.id;
                ls.lastResult = q; ls.lastResultAt = c.outNow;
                // an early strike lands on the hit itself
                if (n.t > c.outNow) { schedule (n.t, a); return; }
            }
            else
            {
                a.quality = qLate; a.vel = 0.45; a.scored = false;
            }
            push (a);
        }

        void release (int lane, NoteBoard& board, const StepCtx& c)
        {
            auto& ls = lanes[(size_t) lane];
            if (! ls.down) return;
            if (const Note* n = board.get (lane, ls.slot, ls.noteId))
                if (n->hold && ls.by != byFamiliar)
                {
                    const double held = (double) std::min (c.outNow, n->end) - (double) n->t;
                    if (held > 0.0) run.holdBonus (held / c.spb);
                }
            ls.down = false; ls.upAt = kNever;
            Action a; a.type = acRelease; a.lane = lane; a.by = ls.by;
            push (a);
        }

        void schedule (long long at, const Action& a)
        {
            for (auto& s : sched) if (! s.on) { s.on = true; s.at = at; s.a = a; return; }
            push (a);   // no room: now
        }
        void scheduleStep (NoteBoard&, const StepCtx& c)
        {
            for (auto& s : sched)
                if (s.on && c.outNow >= s.at) { s.on = false; push (s.a); }
        }

        // hold notes end: a held key past the end of its note lets go by itself
        // only for the Familiar and the take (you let go yourself)
        void holdStep (NoteBoard& board, const StepCtx& c)
        {
            for (int lane = 0; lane < kAllLanes; ++lane)
            {
                auto& ls = lanes[(size_t) lane];
                if (! ls.down) continue;
                if (ls.by == byFamiliar)
                {
                    const Note* n = board.get (lane, ls.slot, ls.noteId);
                    if (ls.upAt == kNever && n != nullptr && ! n->open)
                    {
                        const FamiliarPlan pl = familiarPlan (seed, lane, n->beat, n->vel, n->hold, famSkill);
                        ls.upAt = n->hold ? (pl.holdFull ? n->end : n->t + (n->end - n->t) / 2) : c.outNow + (long long) (0.06 * c.sr);
                    }
                    if (n == nullptr && ls.upAt == kNever) ls.upAt = c.outNow + (long long) (0.06 * c.sr);
                    if (ls.upAt != kNever && c.outNow >= ls.upAt) release (lane, board, c);
                    else if (owner (lane, c) != ownFamiliar) release (lane, board, c);
                }
                else if (ls.by == byTake && owner (lane, c) != ownTake) release (lane, board, c);
            }
        }

        void familiarStep (NoteBoard& board, const StepCtx& c)
        {
            famSkill = c.skill;
            if (! c.familiar) return;
            for (int lane = 0; lane < kAllLanes; ++lane)
            {
                if (owner (lane, c) != ownFamiliar) continue;
                for (int i = 0; i < NoteBoard::kCap; ++i)
                {
                    auto& n = board.lane[(size_t) lane][(size_t) i];
                    if (! n.used || n.result != qPending || n.famHit) continue;
                    if (! n.planned)
                    {
                        const FamiliarPlan pl = familiarPlan (seed, lane, n.beat, n.vel, n.hold, c.skill);
                        n.planned = true;
                        n.famHit = ! pl.hit;    // a note it lets go (famHit = handled)
                        n.famAt = n.t + (long long) std::llround (pl.errS * c.sr);
                        n.famSlip = pl.slip;
                        if (! pl.hit) continue;
                    }
                    if (c.outNow >= n.famAt)
                    {
                        n.famHit = true;
                        strikeDown (lane, byFamiliar, n.famAt, board, c);
                    }
                }
            }
        }

        void missStep (NoteBoard& board, const StepCtx& c)
        {
            const long long win = (long long) (Timing::lateS * c.sr);
            const bool longFury = (c.perks & (1u << perkLongFury)) != 0;
            for (int lane = 0; lane < kAllLanes; ++lane)
            {
                const int own = owner (lane, c);
                for (int i = 0; i < NoteBoard::kCap; ++i)
                {
                    auto& n = board.lane[(size_t) lane][(size_t) i];
                    if (! n.used || n.result != qPending || c.outNow - n.t <= win) continue;
                    n.result = qMiss;
                    if (n.predicted && ! n.confirmed) continue;           // it never came
                    const bool human = own == ownPlayer || own == ownTake;
                    const bool slip = own == ownFamiliar && n.planned && n.famSlip;
                    if (! human && ! slip) continue;                      // passes clean
                    lanes[(size_t) lane].lastResult = qMiss;
                    lanes[(size_t) lane].lastResultAt = c.outNow;
                    const bool fall = run.miss (lane, human, longFury);
                    Action a; a.type = acMiss; a.lane = lane; a.by = human ? byPlayer : byFamiliar; push (a);
                    if (fall) { Action f; f.type = acFall; f.lane = lane; push (f); ascUntil = kNever; }
                }
            }
        }

        //----------------------------------------------------------------------
        // Takes
        void refreshTakeLanes()
        {
            takeRev = keep.rev;
            for (int t = 0; t < TakeBank::kTakes; ++t)
                for (int l = 0; l < kAllLanes; ++l) takeCounts[(size_t) t][(size_t) l] = keep.bank.laneCount (t, l);
            for (int l = 0; l < kAllLanes; ++l)
                takeLanes[(size_t) l] = takeSel >= 0 && takeSel < TakeBank::kTakes && takeCounts[(size_t) takeSel][(size_t) l] > 0;
        }

        void takeStep (NoteBoard& board, const StepCtx& c)
        {
            if (! c.playing || takeSel < 0) { tickValid = false; return; }
            const int64_t now = c.lineTick;
            if (! tickValid || now < lastTick || now > lastTick + 4 * Timing::ticksPerBeat)
            {
                takeIdx = keep.bank.seek (takeSel, now);
                lastTick = now; tickValid = true;
                return;
            }
            if (keep.rev != idxRev) { takeIdx = keep.bank.seek (takeSel, lastTick); idxRev = keep.rev; }
            const double samplesPerTick = c.spb / Timing::ticksPerBeat;
            while (takeIdx < keep.bank.size (takeSel))
            {
                const auto e = keep.bank.at (takeSel, takeIdx);
                if (e.tick > now) break;
                ++takeIdx;
                const int lane = e.lane;
                if (lane >= kAllLanes || owner (lane, c) != ownTake) continue;
                const long long at = c.outNow - (long long) std::llround ((double) (now - e.tick) * samplesPerTick);
                switch (e.kind)
                {
                    case tkDown: strikeDown (lane, byTake, at, board, c); humanUntil = c.outNow + (long long) (Timing::claimBeats * c.spb); break;
                    case tkUp:   if (lanes[(size_t) lane].down && lanes[(size_t) lane].by == byTake) release (lane, board, c); break;
                    case tkSteer: case tkSteerOff:
                    {
                        Action a; a.type = e.kind == tkSteer ? acSteer : acSteerOff; a.lane = laneWell; a.by = byTake; a.value = e.value / 65535.0;
                        push (a);
                        break;
                    }
                    default: break;
                }
            }
            lastTick = now;
            idxRev = keep.rev;
        }

        // Recording: a pass runs while armed, the transport plays and the editor
        // keeps reading the journal. Lanes you play are replaced from where you
        // first strike them (punch-in per lane); a jump back starts a new pass.
        void recordStep (const StepCtx& c)
        {
            const long long sinceAck = c.now - keep.ackAt;
            const bool editorAlive = keep.ackAt >= 0 && sinceAck >= 0 && sinceAck < (long long) (1.0 * c.sr);
            const bool want = keep.recArmed && c.playing && editorAlive && takeSel >= 0;
            if (want && ! recording) startPass (c);
            else if (! want && recording) stopPass (c);
            if (! recording) return;
            if (c.lineTick < recTick)
            {
                // looped back: the next pass replaces this one
                for (int l = 0; l < kAllLanes; ++l) if (touched[(size_t) l]) sweepTo (l, recTick, c);
                keep.pass = (uint16_t) (keep.pass + 1);
                for (int l = 0; l < kAllLanes; ++l) sweep[(size_t) l] = c.lineTick - 1;
            }
            recTick = c.lineTick;
            for (int l = 0; l < kAllLanes; ++l)
                if (touched[(size_t) l] && c.lineTick - sweep[(size_t) l] >= Timing::ticksPerBeat / 4)
                    if (! sweepTo (l, c.lineTick, c)) { stopPass (c); keep.recArmed = false; return; }
        }

        bool sweepTo (int lane, int64_t to, const StepCtx&)
        {
            if (to <= sweep[(size_t) lane]) return true;
            TakeOp o; o.op = opErase; o.take = (uint8_t) takeSel; o.lane = (uint8_t) lane; o.a = sweep[(size_t) lane]; o.b = to; o.pass = keep.pass;
            if (! keep.post (o)) return false;
            sweep[(size_t) lane] = to;
            return true;
        }

        void startPass (const StepCtx& c)
        {
            recording = true;
            keep.pass = (uint16_t) (keep.pass + 1);
            touched.fill (false);
            recTick = c.lineTick;
        }
        void stopPass (const StepCtx& c)
        {
            for (int l = 0; l < kAllLanes; ++l) if (touched[(size_t) l]) sweepTo (l, c.lineTick, c);
            recording = false;
            touched.fill (false);
        }

        void record (int lane, int kind, uint16_t value, int64_t tick, const StepCtx& c)
        {
            if (! recording || takeSel < 0) return;
            if (! touched[(size_t) lane])
            {
                touched[(size_t) lane] = true;
                sweep[(size_t) lane] = std::min (tick, c.lineTick) - 1;
                if (! sweepTo (lane, c.lineTick, c)) return;
            }
            TakeOp o; o.op = opAdd; o.take = (uint8_t) takeSel; o.lane = (uint8_t) lane; o.kind = (uint8_t) kind; o.value = value; o.a = tick; o.pass = keep.pass;
            if (keep.bank.full (takeSel) || ! keep.post (o)) { stopPass (c); keep.recArmed = false; }
        }

        uint32_t seed = 1;
        double famSkill = 0.6;
        std::array<LaneState, kAllLanes> lanes {};
        std::array<Action, kQueue> queue {};
        int nq = 0;
        std::array<Sched, kSched> sched {};
        // takes
        int takeSel = -1, takeIdx = 0;
        int64_t lastTick = 0;
        bool tickValid = false;
        uint32_t takeRev = 0xFFFFFFFFu, idxRev = 0;
        std::array<bool, kAllLanes> takeLanes {};
        std::array<std::array<int, kAllLanes>, TakeBank::kTakes> takeCounts {};
        // recording
        bool recording = false;
        int64_t recTick = 0;
        std::array<bool, kAllLanes> touched {};
        std::array<int64_t, kAllLanes> sweep {};
        long long ascUntil = kNever, humanUntil = kNever, lastStepOut = kNever;
    };
}
