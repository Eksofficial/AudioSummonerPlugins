#pragma once

// Delve DSP (plain C++, no JUCE, no allocation in process()): eight places for a D&D table, made only of numbers.
//
//   A place   - a bed (a held chord on the loop grid, wind with gusts from a looping noise table, a sub note and a rumble), the
//               terrain's own textures (rain, surf, a fire, crickets, the murmur of a tavern, a whistling wind, the hum of a cave, an
//               arcane shimmer), its own room (decay and darkness of the reverb), a heartbeat and a high unease as danger rises, events
//               (drips, creaks, knocks, whispers, scrapes, bells, roars, chains, birds, frogs, clinks) and a creature (ghost, spiders,
//               beast, stalker, orc horde, undead, dragon, aberration) that comes closer with danger and Menace.
//   Loops     - every partial of the bed has a whole number of cycles in Loop Length, the noise is a table of exactly that length, and
//               every slow movement, wave, cricket, talker, drum and heartbeat has a whole number of cycles in it too, so the bed repeats
//               exactly after Loop Length. Events and creatures are drawn once every 10 ms from a hash of the tick: while you play, the
//               tick number keeps counting (they never repeat); in an export (`setExact`) it counts within the loop (they repeat exactly).
//   Tension   - each place has its own Danger; the Tension dial adds to it, combat takes it to the top. It builds at Tension Rise and
//               eases at Tension Fall. What danger does: the drone beats more, the air narrows, a heartbeat comes in, a high unease, the
//               events thin out, the crickets fall silent, and the creature comes close.
//   Combat    - ROLL INITIATIVE: a fanfare, then the bed ducks, war drums and a harsher drone come in, the creature attacks. Each NEXT
//               ROUND makes the battle grow (Round Swell): louder, sixteenths with ghost notes, a boom, clanging iron. VICTORY: a
//               fanfare and the aftermath. BLOODIED muffles the world, rings in the ears and brings the heart in through the fight.
//               REST: a campfire (and crickets outdoors), no danger, no creatures.
//   Travel    - changing Place starts the new place and fades the old one out: Fade, Door (the old one shut off behind you, the new
//               one opens up from muffled), Stinger, Cut.
//   Pads      - eight cues, each a small scene in time (crit hit, crit miss, trap, door, secret, spell, reveal, roar).
// Everything is mixed into a Bus (stereo, binaural, 5.1, 7.1) with one shared room.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "DelveParams.h"
#include "DelveVoice.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace dlv
{
    constexpr double kTwoPi = 6.283185307179586;
    constexpr int kPartials = 48;       // 4 notes x 3 detune copies x 4 harmonics
    constexpr int kVoices = 32;
    constexpr int kPadVoices = 24;
    constexpr double kMaxLoop = 40.0;

    struct KindDef
    {
        double drone, air, sub, choir;   // how much of each the kind has
        double airHz, airQ, wave, vowel; // where the wind sits, how narrow, how much it swells, which vowel
        double evMix[11];                // how likely each event type is (drips, creaks, knocks, whispers, scrapes, bells, roars, chains, birds, frogs, clinks)
        double airRate;                  // cycles of the wind's swell per loop = airRate * Loop Length / 20
        double trim;                     // evens the kinds out (measured bed RMS, see tests)
        // 1.5: the terrain's own textures (0..1 unless marked) and its room
        double res, rain, surf, fire, insects, crowd, whistle, arcane;
        double bubbles, sparkle, thunder;   // events a minute
        double rt60, damp, wet;             // the room: decay, how dark its tail, how much of the place reaches it
        bool outdoor;                       // a rest here has crickets
    };
    inline const KindDef& kind (int k)
    {
        //                 drone  air   sub  choir  airHz  Q    wave vowel  drips creak knock whisp scrape bell roar chain bird frog clink  rate trim
        //                 res  rain surf fire insct crowd whstl arcane   bub/m spk/m thd/m   rt60 damp   wet  outdoor
        static const KindDef t[kKinds] =
        {
            /* Cavern   */ { 0.45, 0.35, 0.90, 0.00,  520.0, 0.8, 0.15, 0.2, { 5, 1, 1, 0.5, 2, 0.0, 0.3, 0.3, 0, 0, 0 }, 3, 0.68,
                             0.8, 0.0, 0.0, 0.0, 0.0, 0.0, 0.15, 0.0,   0, 0, 0,     3.2, 3500, 1.0, false },
            /* Crypt    */ { 0.85, 0.20, 0.70, 0.55,  420.0, 1.0, 0.10, 0.7, { 1, 2, 2, 3, 2, 1.0, 0.2, 1.5, 0, 0, 0 }, 2, 0.75,
                             0.5, 0.0, 0.0, 0.0, 0.0, 0.0, 0.10, 0.0,   0, 0, 0,     2.6, 3000, 0.9, false },
            /* Forest   */ { 0.15, 0.85, 0.20, 0.00, 2300.0, 0.7, 0.35, 0.5, { 0.3, 3, 0.5, 1, 0.3, 0.0, 0.3, 0.0, 4, 0.5, 0 }, 5, 1.83,
                             0.0, 0.0, 0.0, 0.0, 0.6, 0.0, 0.0, 0.0,    0, 0, 0,     0.9, 6000, 0.45, true },
            /* Swamp    */ { 0.50, 0.50, 0.55, 0.10,  950.0, 0.9, 0.25, 0.4, { 3, 1, 0.5, 1.5, 0.5, 0.0, 0.4, 0.0, 1, 4, 0 }, 3, 0.91,
                             0.0, 0.15, 0.0, 0.0, 0.8, 0.0, 0.0, 0.0,   10, 0, 0,    1.2, 4500, 0.5, true },
            /* Storm    */ { 0.20, 1.00, 0.70, 0.00, 1500.0, 0.8, 0.70, 0.5, { 0, 2, 0.5, 0.3, 0, 0.0, 0.2, 1.0, 0, 0, 0 }, 6, 0.53,
                             0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.5, 0.0,    0, 0, 1.5,   1.5, 4000, 0.6, false },
            /* Coast    */ { 0.20, 0.70, 0.80, 0.00,  700.0, 0.8, 0.40, 0.4, { 1, 3, 1, 0.3, 0.3, 1.0, 0.2, 1.0, 1.5, 0, 0 }, 4, 0.69,
                             0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0,    0, 0, 0,     1.0, 5000, 0.4, true },
            /* Ruins    */ { 0.45, 0.70, 0.35, 0.30, 1050.0, 2.8, 0.40, 0.6, { 1, 2, 2, 2, 2, 1.0, 0.4, 1.0, 1, 0, 0 }, 3, 1.14,
                             0.2, 0.0, 0.0, 0.0, 0.0, 0.0, 0.35, 0.0,   0, 0, 0,     1.8, 4500, 0.7, true },
            /* Castle   */ { 0.65, 0.12, 0.45, 0.95,  600.0, 1.0, 0.10, 0.3, { 0.5, 1.5, 1.5, 2, 1, 2.0, 0.2, 1.0, 0, 0, 0.5 }, 2, 1.04,
                             0.2, 0.0, 0.0, 0.4, 0.0, 0.0, 0.0, 0.0,    0, 0, 0,     3.0, 4000, 1.0, false },
            /* Abyss    */ { 1.00, 0.05, 1.00, 0.35,  300.0, 0.7, 0.20, 0.8, { 0, 0.5, 0.5, 2, 1, 1.0, 1.0, 0.0, 0, 0, 0 }, 2, 0.54,
                             1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,    0, 0, 0,     5.0, 2500, 1.0, false },
            /* Mountain */ { 0.30, 0.90, 0.55, 0.00, 1900.0, 1.5, 0.45, 0.4, { 0.5, 1.5, 1, 0.5, 2, 0.5, 1.0, 0.5, 1, 0, 0 }, 4, 0.92,
                             0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.8, 0.0,    0, 0, 0,     2.2, 5000, 0.5, true },
            /* Tavern   */ { 0.20, 0.10, 0.30, 0.00,  500.0, 1.0, 0.10, 0.3, { 0, 3, 3, 0, 0.5, 0.0, 0.0, 0.0, 0, 0, 6 }, 2, 0.73,
                             0.0, 0.0, 0.0, 0.6, 0.0, 1.0, 0.0, 0.0,    0, 0, 0,     0.7, 5000, 0.5, false },
            /* Dungeon  */ { 0.55, 0.30, 0.60, 0.15,  650.0, 1.0, 0.15, 0.5, { 3, 1.5, 2, 1, 2.5, 0.0, 0.5, 3.0, 0, 0, 0 }, 2, 0.88,
                             0.5, 0.0, 0.0, 0.0, 0.0, 0.0, 0.10, 0.0,   0, 0, 0,     1.9, 3500, 0.9, false },
            /* Tower    */ { 0.60, 0.25, 0.35, 0.50, 1200.0, 1.2, 0.20, 0.6, { 0, 2, 1, 2, 0.5, 3.0, 0.0, 0.5, 0, 0, 1 }, 3, 1.20,
                             0.0, 0.0, 0.0, 0.2, 0.0, 0.0, 0.2, 0.8,    0, 4, 0,     2.0, 6000, 0.8, false },
            /* Feywild  */ { 0.35, 0.50, 0.15, 0.45, 2600.0, 0.8, 0.40, 0.7, { 0.5, 0.5, 0, 1.5, 0, 3.0, 0.0, 0.0, 4, 1, 0 }, 4, 2.03,
                             0.0, 0.0, 0.0, 0.0, 0.7, 0.0, 0.0, 0.3,    0, 8, 0,     1.6, 9000, 0.7, true },
            /* Underdark*/ { 0.80, 0.15, 0.90, 0.20,  350.0, 0.8, 0.15, 0.6, { 4, 0.5, 1, 2, 2.5, 0.0, 0.6, 0.5, 0, 0, 0 }, 2, 0.59,
                             1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,    4, 0, 0,     4.5, 2800, 1.0, false },
            /* Lair     */ { 0.70, 0.35, 1.00, 0.25,  400.0, 0.8, 0.30, 0.5, { 0.5, 0.5, 1, 0.5, 2, 0.0, 1.0, 1.0, 0, 0, 0 }, 2, 0.55,
                             0.6, 0.0, 0.0, 0.5, 0.0, 0.0, 0.0, 0.0,    14, 0, 0,    4.0, 3000, 1.0, false },
        };
        return t[std::max (0, std::min (kKinds - 1, k))];
    }

    inline void chordSemis (int c, int* s, int& n)
    {
        static const int tab[8][4] = { { 0, 0, 0, 0 }, { 0, 7, 0, 0 }, { 0, 3, 7, 0 }, { 0, 3, 6, 9 }, { 0, 1, 2, 6 }, { 0, 5, 7, 0 }, { 0, 12, 19, 0 }, { 0, 6, 12, 0 } };
        static const int cnt[8] = { 1, 2, 3, 4, 4, 3, 3, 3 };
        c = std::max (0, std::min (7, c));
        n = cnt[c];
        for (int i = 0; i < 4; ++i) s[i] = tab[c][i];
    }

    // what the engine tells every place each control step
    struct Ctx
    {
        double sr = 48000.0;
        int N = 960000;                 // samples in one loop
        int ticks = 2000;               // 10 ms ticks in one loop
        const float* w0 = nullptr;      // the looping noise (left, right), N samples each
        const float* w1 = nullptr;
        const float* prm = nullptr;
        const sk::Spatial* spatial = nullptr;
        bool exact = false, snap = false;
        uint32_t seed = 7;
        double tension = 0, threat = 0.5, rise = 20, fall = 8;
        double combat = 0;              // smoothed 0..1
        bool combatOn = false;
        bool aftermath = false;
        double bpm = 112, combatGain = 0.7, duck = 0.55, width = 0.8;
        // 1.5: the encounter
        double blood = 0.0, rest = 0.0, roundAmt = 0.0;   // smoothed 0..1
        bool restOn = false;
        int round = 1;
    };

    // one texture's filters for one side (rain, fire, surf, whistle)
    struct TexSide
    {
        sk::Biquad washHp, washLp, pat[3], plop, fireLp, crk[2], pop, surfLp, whistle, resBp[3], crowdF1[3], crowdF2[3];
        double gust1 = 0.0, gust2 = 0.0;
        void reset()
        {
            for (sk::Biquad* b : { &washHp, &washLp, &plop, &fireLp, &pop, &surfLp, &whistle }) b->reset();
            for (auto& b : pat) b.reset();
            for (auto& b : crk) b.reset();
            for (auto& b : resBp) b.reset();
            for (auto& b : crowdF1) b.reset();
            for (auto& b : crowdF2) b.reset();
            gust1 = gust2 = 0.0;
        }
    };

    // Everything one place needs. Two of them exist at a time (the place you are in and the one you are leaving).
    struct Place
    {
        bool active = false;
        int loc = 0;
        double g = 1.0, door = 0.0;
        int pos = 0, tj = 0, nextB = 0;
        long long periodNo = 0;
        double dreadSm = 0.0, presence = 0.0;
        int keyN = 0, keyRoot = -1, keyChord = -1;
        int nPart = 0;
        int k[kPartials] = {}, idx[kPartials] = {};
        double amp[kPartials] = {}, damp[kPartials] = {}, tgtAmp[kPartials] = {};
        float pl[kPartials] = {}, pr[kPartials] = {};
        int subK = 1, sub2K = 2;
        double subA = 0.0, subAT = 0.0, rumA = 0.0, rumAT = 0.0, airA = 0.0, airAT = 0.0, uneaseA = 0.0, uneaseAT = 0.0;
        double svfL[2] = {}, svfR[2] = {}, svfF = 0.1, svfQ = 1.0, hissL[2] = {}, hissR[2] = {};
        double rumLpL = 0.0, rumLpR = 0.0;
        int uk[3] = {};
        sk::Biquad darkL, darkR;
        std::array<sk::Lp1, sk::MaxV> doorLp {};
        double bedGain = 1.0;
        int lastStep = -1, lastBeat = -1, lastStalk = -1;
        int offL = 0, offR = 0;
        double lfoPhase[4] = {};
        double sendAcc = 0.0;
        uint32_t salt = 1;
        sk::Rng rng;
        std::array<Voice, kVoices> vox {};
        int nextVoice = 0;
        float enAz = 0.0f, enDist = 1.0f;
        int evCount = 0, enCount = 0;

        void start (const Ctx& c, int location)
        {
            active = true; loc = location; g = 1.0; door = 0.0; pos = 0; tj = 0; nextB = 0; periodNo = 0;
            keyN = 0; keyRoot = keyChord = -1; nPart = 0;
            for (int i = 0; i < kPartials; ++i) { idx[i] = 0; amp[i] = damp[i] = tgtAmp[i] = 0.0; }
            subA = subAT = rumA = rumAT = airA = airAT = uneaseA = uneaseAT = 0.0;
            for (int i = 0; i < 2; ++i) svfL[i] = svfR[i] = hissL[i] = hissR[i] = 0.0;
            rumLpL = rumLpR = 0.0;
            darkL.bypass(); darkL.reset(); darkR.bypass(); darkR.reset();
            for (auto& l : doorLp) { l.s = 0.0; l.c = sk::lpCoef (450.0, c.sr); }
            lastStep = lastBeat = lastStalk = -1;
            for (auto& v : vox) v.on = false;
            nextVoice = 0; sendAcc = 0.0; evCount = enCount = 0;
            const float* P = c.prm + kGlobals + loc * kLP;
            salt = hashMix (c.seed, (uint32_t) loc * 977u + 13u, (uint32_t) P[lVar]);
            rng.seed (salt);
            // where in the noise table this place reads, and where its slow movements start
            offL = (int) (hash01 (salt, 1u) * c.N) % c.N; offR = (int) (hash01 (salt, 2u) * c.N) % c.N;
            for (int i = 0; i < 4; ++i) lfoPhase[i] = hash01 (salt, 10u + (uint32_t) i);
            dreadSm = targetDread (c);
            presence = 0.0;
            texL.reset(); texR.reset();
            for (int i = 0; i < 8; ++i) { texA[i] = 0.0; texAT[i] = 0.0; }
            surfL = surfR = surfLT = surfRT = 0.0; tinA = tinAT = 0.0; bedSend = 0.0; gustL = gustR = 0.55; gustCtl = 0; texKind = -1;
            for (int i = 0; i < 3; ++i) offT[i] = (int) (hash01 (salt, 60u + (uint32_t) i) * c.N) % c.N;
        }

        // ---- 1.5: the terrain's textures (all of them loop: they are made from the looping noise and from movements with a whole number
        // of cycles in the loop, so a filter fed from them settles into the same loop)
        TexSide texL, texR;
        double texA[8] = {}, texAT[8] = {};          // rain, surf, fire, insects, crowd, whistle, resonance, arcane
        double surfL = 0, surfR = 0, surfLT = 0, surfRT = 0, tinA = 0, tinAT = 0, bedSend = 0, gustL = 0.55, gustR = 0.55;
        int gustCtl = 0, texKind = -1, offT[3] = {};
        int crK[3] = {}, crIdx[3] = {}, crPulse[3] = {}, crChirp[3] = {}, crPres[3] = {};   // crickets: carrier, pulse, chirp, presence cycles
        int tlK[6] = {}, tlIdx[6] = {}; double tlPan[6] = {}; int tlSyl[6][3] = {}; double tlPh[6][3] = {};   // the tavern's talkers
        int arK[4] = {}, arIdx[4] = {}, tinK = 1, tinIdx = 0;
        int surfCyc[2] = { 1, 1 };

        void layoutTex (const Ctx& c, const KindDef& kd, double f0)
        {
            (void) kd;
            const double ls = (double) c.N / c.sr;
            auto kOf = [&] (double hz) { return std::max (1, (int) std::lround (hz * (double) c.N / c.sr)); };
            auto cyc = [&] (double hz) { return std::max (1, (int) std::lround (hz * ls)); };
            for (int i = 0; i < 3; ++i)
            {
                const double fc = 3900.0 + 1300.0 * hash01 (salt, 70u + (uint32_t) i);
                crK[i] = kOf (fc); crIdx[i] = (int) (((long long) crK[i] * pos) % c.N);
                crPulse[i] = cyc (26.0 + 12.0 * hash01 (salt, 71u + (uint32_t) i));
                crChirp[i] = cyc (1.3 + 1.6 * hash01 (salt, 72u + (uint32_t) i));
                crPres[i] = std::max (1, cyc (0.05 + 0.08 * hash01 (salt, 73u + (uint32_t) i)));
            }
            for (int i = 0; i < 6; ++i)
            {
                const double hz = (i % 3 == 0 ? 210.0 : 105.0) * (1.0 + 0.35 * hash01 (salt, 80u + (uint32_t) i));   // some higher voices
                tlK[i] = kOf (hz); tlIdx[i] = (int) (((long long) tlK[i] * pos) % c.N);
                tlPan[i] = (double) i / 5.0;
                for (int j = 0; j < 3; ++j)
                {
                    static const double syl[3] = { 4.6, 2.1, 0.23 };
                    tlSyl[i][j] = cyc (syl[j] * (0.8 + 0.45 * hash01 (salt, 90u + (uint32_t) (i * 3 + j))));
                    tlPh[i][j] = hash01 (salt, 120u + (uint32_t) (i * 3 + j));
                }
            }
            static const double arR[4] = { 8.0, 12.0, 15.0, 20.0 };
            for (int i = 0; i < 4; ++i) { arK[i] = kOf (f0 * arR[i] * (f0 * arR[i] > 6000.0 ? 0.5 : 1.0)); arIdx[i] = (int) (((long long) arK[i] * pos) % c.N); }
            tinK = kOf (6240.0); tinIdx = (int) (((long long) tinK * pos) % c.N);
            surfCyc[0] = std::max (1, (int) std::lround (ls / 8.5)); surfCyc[1] = std::max (1, (int) std::lround (ls / 12.5));
            // the resonance: the room's hum, three narrow bands on the notes of the drone, an octave or two up
            int semi[4], nn;
            const float* P = c.prm + kGlobals + loc * kLP;
            chordSemis ((int) std::lround (P[lChord]), semi, nn);
            for (int i = 0; i < 3; ++i)
            {
                const double f = f0 * 2.0 * std::pow (2.0, (double) semi[i % nn] / 12.0) * (i == 2 ? 2.0 : 1.0) * (1.0 + 0.004 * (double) i);
                texL.resBp[i].bandpass (c.sr, f, 40.0); texR.resBp[i].bandpass (c.sr, f * 1.003, 40.0);
                resNorm[i] = 0.5 / std::sqrt (3.14159265 * f / (40.0 * c.sr));
            }
            // fixed filters
            for (TexSide* t : { &texL, &texR })
            {
                const double sk2 = t == &texL ? 1.0 : 1.06;
                t->washHp.highpass (c.sr, 1300.0, 0.6); t->washLp.lowpass (c.sr, 9000.0, 0.6);
                t->pat[0].bandpass (c.sr, 2300.0 * sk2, 3.5); t->pat[1].bandpass (c.sr, 3500.0 * sk2, 4.0); t->pat[2].bandpass (c.sr, 5300.0 * sk2, 3.0);
                t->plop.bandpass (c.sr, 1150.0 * sk2, 7.0);
                t->fireLp.lowpass (c.sr, 380.0, 0.7);
                t->crk[0].bandpass (c.sr, 1900.0 * sk2, 2.5); t->crk[1].bandpass (c.sr, 4300.0 * sk2, 2.0);
                t->pop.bandpass (c.sr, 620.0 * sk2, 3.0);
                for (int i = 0; i < 3; ++i) { t->crowdF1[i].bandpass (c.sr, 600.0, 3.0); t->crowdF2[i].bandpass (c.sr, 1500.0, 4.0); }
            }
        }
        double resNorm[3] = { 1, 1, 1 };
        double crEnv[3] = {}, crD[3] = {}, tlEnv[6] = {}, tlD[6] = {}, arEnv[4] = {}, arD[4] = {};

        // every 32 samples: the envelopes of the crickets, the talkers and the arcane shimmer (ramped across the 32 samples)
        void texCtl (const Ctx& c)
        {
            auto ramp = [] (double& e, double& dd, double t) { dd = (t - e) * (1.0 / 32.0); };
            if (texA[3] > 1e-6 || texAT[3] > 1e-6)
                for (int i = 0; i < 3; ++i)
                {
                    const double pulse = std::pow (std::max (0.0, lfo (c, crPulse[i], 0.1 * i)), 6.0);
                    const double chirp = smooth01 (-0.1, 0.35, lfo (c, crChirp[i], 0.37 * i));
                    const double pres = smooth01 (-0.4, 0.5, lfo (c, crPres[i], lfoPhase[i]));
                    ramp (crEnv[i], crD[i], pulse * chirp * pres);
                }
            if (texA[4] > 1e-6 || texAT[4] > 1e-6)
                for (int i = 0; i < 6; ++i)
                {
                    const double x = lfo (c, tlSyl[i][0], tlPh[i][0]) + 0.8 * lfo (c, tlSyl[i][1], tlPh[i][1]) + 1.1 * lfo (c, tlSyl[i][2], tlPh[i][2]) - 0.4;
                    ramp (tlEnv[i], tlD[i], std::pow (std::max (0.0, x * 0.5), 1.5));
                }
            if (texA[7] > 1e-6 || texAT[7] > 1e-6)
                for (int i = 0; i < 4; ++i) ramp (arEnv[i], arD[i], 0.5 + 0.5 * lfo (c, 3 + 2 * i, lfoPhase[i & 3] + 0.25 * i));
        }

        // one sample of the textures (adds to L and R, returns what goes to the room)
        inline double texProcess (const Ctx& c, double& L, double& R, const float* T, double invN)
        {
            for (int i = 0; i < 8; ++i) texA[i] += (texAT[i] - texA[i]) * 0.002;
            tinA += (tinAT - tinA) * 0.002;
            surfL += (surfLT - surfL) * 0.004; surfR += (surfRT - surfR) * 0.004;
            auto tsin = [&] (int& ix, int kk) { const double x = (double) ix * invN; const int i0 = (int) x; const double v = (double) T[i0] + (x - (double) i0) * (double) (T[i0 + 1] - T[i0]); ix += kk; if (ix >= c.N) ix -= c.N; return v; };
            const int p0 = (pos + offT[0]) % c.N, p1 = (pos + offT[1]) % c.N, p2 = (pos + offT[2]) % c.N;
            const double a0 = (double) c.w0[p0], a1 = (double) c.w1[p1], a2 = (double) c.w0[p2], b2 = (double) c.w1[p2];
            double tL = 0.0, tR = 0.0;
            const bool rain = texA[0] > 1e-6, fire = texA[2] > 1e-6;
            double hpL = 0.0, hpR = 0.0;
            if (rain || fire || texA[1] > 1e-6) { hpL = texL.washHp.process (a0); hpR = texR.washHp.process (a1); }
            if (rain)
            {
                // the wash, a patter of drops (each a little ring at its own pitch), and now and then a big drop
                const double r = texA[0];
                tL += texL.washLp.process (hpL) * 0.45 * r; tR += texR.washLp.process (hpR) * 0.45 * r;
                const double thr = 1.0 - (80.0 + 600.0 * std::min (1.0, r * 1.6)) / c.sr;
                const double iL = std::abs (a2) > thr ? b2 * b2 * b2 * 9.0 : 0.0, iR = std::abs (b2) > thr ? a2 * a2 * a2 * 9.0 : 0.0;
                const double band = (a0 > 0.0 ? 0 : 1);
                double pL = 0.0, pR = 0.0;
                pL += texL.pat[0].process (band == 0 ? iL : 0.0) + texL.pat[1].process (band == 1 ? iL : 0.0) + texL.pat[2].process (a1 > 0.4 ? iL : 0.0);
                pR += texR.pat[0].process (band == 1 ? iR : 0.0) + texR.pat[1].process (band == 0 ? iR : 0.0) + texR.pat[2].process (a1 < -0.4 ? iR : 0.0);
                const double thb = 1.0 - 6.0 * r / c.sr;
                pL += texL.plop.process (std::abs (a1) > thb ? 14.0 * a2 : 0.0); pR += texR.plop.process (std::abs (a0) > thb ? 14.0 * b2 : 0.0);
                tL += pL * r; tR += pR * r;
            }
            if (texA[1] > 1e-6)
            {
                const double s = texA[1];
                tL += (texL.surfLp.process (a0) * 1.6 + hpL * 0.25 * surfL) * surfL * s;
                tR += (texR.surfLp.process (a1) * 1.6 + hpR * 0.25 * surfR) * surfR * s;
            }
            if (fire)
            {
                // a low roar that breathes with the gusts, crackles (small sharp bursts), pops, and the hiss of the wood
                const double f = texA[2];
                const double flick = 0.55 + 0.45 * std::min (1.2, gustL);
                tL += texL.fireLp.process (a2) * 1.3 * flick * f; tR += texR.fireLp.process (b2) * 1.3 * flick * f;
                const double thr = 1.0 - 22.0 / c.sr, thp = 1.0 - 1.2 / c.sr;
                const double cL = std::abs (a1) > thr ? a2 * 11.0 : 0.0, cR = std::abs (a0) > thr ? b2 * 11.0 : 0.0;
                tL += (texL.crk[0].process (cL) + 0.7 * texL.crk[1].process (cL)) * f;
                tR += (texR.crk[0].process (cR) + 0.7 * texR.crk[1].process (cR)) * f;
                tL += texL.pop.process (std::abs (b2) > thp ? 25.0 * a0 : 0.0) * f; tR += texR.pop.process (std::abs (a2) > thp ? 25.0 * a1 : 0.0) * f;
                tL += hpL * 0.05 * f; tR += hpR * 0.05 * f;
            }
            if (texA[3] > 1e-6)
            {
                const double s = texA[3] * 0.11;
                for (int i = 0; i < 3; ++i)
                {
                    crEnv[i] += crD[i];
                    const double v = tsin (crIdx[i], crK[i]) * crEnv[i] * s;
                    const double pn = 0.2 + 0.3 * (double) i;
                    tL += v * (1.0 - pn); tR += v * pn;
                }
            }
            if (texA[4] > 1e-6)
            {
                // the murmur of a room of people: six voices, each a buzz through two moving vowel bands, talking in syllables
                const double s = texA[4] * 0.9;
                for (int i = 0; i < 6; ++i)
                {
                    tlEnv[i] += tlD[i];
                    const double saw = 2.0 * (double) tlIdx[i] / (double) c.N - 1.0;
                    tlIdx[i] += tlK[i]; if (tlIdx[i] >= c.N) tlIdx[i] -= c.N;
                    TexSide& t = i < 3 ? texL : texR;
                    const int j = i % 3;
                    const double v = (t.crowdF1[j].process (saw * tlEnv[i]) + 0.55 * t.crowdF2[j].process (saw * tlEnv[i])) * s;
                    const double pn = i < 3 ? 0.15 + 0.15 * j : 0.55 + 0.15 * j;
                    tL += v * (1.0 - pn); tR += v * pn;
                }
            }
            if (texA[5] > 1e-6)
            {
                const double s = texA[5] * 3.0;
                tL += texL.whistle.process (a2) * gustL * gustL * gustL * s; tR += texR.whistle.process (b2) * gustR * gustR * gustR * s;
            }
            if (texA[6] > 1e-6)
            {
                const double s = texA[6] * 0.05;
                for (int i = 0; i < 3; ++i) { tL += texL.resBp[i].process (a0) * resNorm[i] * s; tR += texR.resBp[i].process (a1) * resNorm[i] * s; }
            }
            if (texA[7] > 1e-6)
            {
                const double s = texA[7] * 0.012;
                for (int i = 0; i < 4; ++i)
                {
                    arEnv[i] += arD[i];
                    const double v = tsin (arIdx[i], arK[i]) * arEnv[i] * s;
                    tL += v * (i & 1 ? 0.3 : 0.7); tR += v * (i & 1 ? 0.7 : 0.3);
                }
            }
            else for (int i = 0; i < 4; ++i) { arIdx[i] += arK[i]; if (arIdx[i] >= c.N) arIdx[i] -= c.N; }
            if (texA[3] <= 1e-6) for (int i = 0; i < 3; ++i) { crIdx[i] += crK[i]; if (crIdx[i] >= c.N) crIdx[i] -= c.N; }
            if (texA[4] <= 1e-6) for (int i = 0; i < 6; ++i) { tlIdx[i] += tlK[i]; if (tlIdx[i] >= c.N) tlIdx[i] -= c.N; }
            L += tL; R += tR;
            return (tL + tR) * bedSend;
        }

        double targetDread (const Ctx& c) const
        {
            const float* P = c.prm + kGlobals + loc * kLP;
            const double base = P[lDread] * 0.01;
            double t = base + (1.0 - base) * c.tension;
            if (c.aftermath) t = std::min (t, 0.08);
            if (c.restOn) t = std::min (t, 0.03);
            return c.combatOn ? 1.0 : t;
        }

        static double smooth01 (double a, double b, double x) { const double t = std::max (0.0, std::min (1.0, (x - a) / (b - a))); return t * t * (3.0 - 2.0 * t); }

        // an LFO that turns a whole number of times in one loop
        double lfo (const Ctx& c, int cycles, double phase) const
        {
            return sinPh ((double) cycles * (double) pos / (double) c.N + phase);
        }

        void layout (const Ctx& c)
        {
            const float* P = c.prm + kGlobals + loc * kLP;
            const int root = (int) std::lround (P[lRoot]), chord = (int) std::lround (P[lChord]);
            if (root == keyRoot && chord == keyChord && c.N == keyN && (int) std::lround (P[lKind]) == texKind) return;
            texKind = (int) std::lround (P[lKind]);
            keyRoot = root; keyChord = chord; keyN = c.N;
            int semi[4], nn;
            chordSemis (chord, semi, nn);
            const double f0 = 32.7032 * std::pow (2.0, (double) root / 12.0);
            static const int copyOff[3] = { 0, 1, 6 };
            nPart = 0;
            for (int n = 0; n < nn; ++n)
                for (int cp = 0; cp < 3; ++cp)
                    for (int h = 1; h <= 4; ++h)
                    {
                        const double f = f0 * std::pow (2.0, (double) semi[n] / 12.0) * (double) h;
                        int kk = (int) std::lround (f * (double) c.N / c.sr) + copyOff[cp] * h;
                        if (kk < 1 || kk > (int) (0.45 * c.N)) { k[nPart] = 0; }
                        else k[nPart] = kk;
                        const int i = nPart++;
                        idx[i] = k[i] > 0 ? (int) (((long long) k[i] * (long long) pos) % c.N) : 0;
                        const double sd = (double) (n * 12 + cp * 4 + h);
                        const double wd = 0.25 + 0.75 * hash01 (salt, 40u + (uint32_t) n, (uint32_t) (cp * 4 + h));
                        pl[i] = (float) std::sqrt (wd); pr[i] = (float) std::sqrt (1.0 - wd);
                        (void) sd;
                    }
            subK = std::max (1, (int) std::lround (f0 * (root >= 12 ? 0.5 : 1.0) * (double) c.N / c.sr));
            sub2K = subK + 1;
            uk[0] = (int) std::lround (1900.0 * c.N / c.sr); uk[1] = (int) std::lround (2770.0 * c.N / c.sr); uk[2] = (int) std::lround (4110.0 * c.N / c.sr);
            subIdx = (int) (((long long) subK * pos) % c.N); sub2Idx = (int) (((long long) sub2K * pos) % c.N);
            for (int i = 0; i < 3; ++i) uIdx[i] = (int) (((long long) uk[i] * pos) % c.N);
            layoutTex (c, kind ((int) std::lround (P[lKind])), f0);
        }
        int subIdx = 0, sub2Idx = 0, uIdx[3] = {};

        // every 32 samples: what the dials and the state ask for
        void control (const Ctx& c, double dtc)
        {
            const float* P = c.prm + kGlobals + loc * kLP;
            layout (c);
            const KindDef& kd = kind ((int) std::lround (P[lKind]));

            // tension
            const double tgt = targetDread (c);
            if (c.snap) dreadSm = tgt;
            else
            {
                const double tau = std::max (0.5, (tgt > dreadSm ? c.rise : c.fall) / 3.0);
                dreadSm += (tgt - dreadSm) * (1.0 - std::exp (-dtc / tau));
            }
            const double d = dreadSm, cb = c.combat;
            const double u = std::max (d, cb);                       // how strained the bed is
            const double duck = 1.0 - c.duck * cb;
            const double lvl = sk::dbToLin (P[lLevel]) * duck * kd.trim;
            presence = smooth01 (0.18, 0.7, d) * (c.aftermath || c.restOn ? 0.0 : 1.0);
            if (c.combatOn) presence = 1.0;
            const double bl = c.blood, rs = c.rest * (1.0 - cb), ra = c.roundAmt * cb;

            // the drone
            const double drone = P[lDrone] * 0.01 * kd.drone, motion = P[lMotion] * 0.01;
            const double dark = P[lDark] * 0.01;
            for (int i = 0; i < nPart; ++i)
            {
                if (k[i] <= 0) { tgtAmp[i] = 0.0; continue; }
                const int cp = (i / 4) % 3, h = i % 4 + 1;
                const double cpAmp = cp == 0 ? 1.0 : (cp == 1 ? 0.8 * (1.0 - u) : 0.95 * u);
                const double f = (double) k[i] * c.sr / (double) c.N;
                // the choir: three formants, moving with the vowel
                const double v = std::max (0.0, std::min (1.0, kd.vowel + 0.35 * motion * lfo (c, 1 + (i % 2), (double) i * 0.137)));
                const double F1 = 450.0 + 270.0 * v, F2 = 800.0 + 450.0 * v, F3 = 2700.0 - 120.0 * v;
                auto g = [f] (double fc, double bw) { const double x = (f - fc) / bw; return std::exp (-0.5 * x * x); };
                const double formant = 1.0 + 3.0 * (g (F1, 140.0) + 0.7 * g (F2, 220.0) + 0.25 * g (F3, 380.0));
                const double ch = kd.choir * (P[lChord] < 0 ? 0 : 1.0);
                const double shape = (1.0 - ch) + ch * formant * 0.5;
                const double roll = std::pow ((double) h, -(1.15 + 1.5 * dark + 0.6 * (1.0 - u)));
                const double breathe = 1.0 + motion * 0.55 * lfo (c, 1 + ((i / 4) % 3), (double) (i / 4) * 0.21 + lfoPhase[0]);
                const double harsh = ra * (cp == 2 ? 1.0 : 0.3) * std::min (1.0, (double) (h - 1) * 0.6);   // the battle grows: its top opens
                tgtAmp[i] = drone * 0.075 * cpAmp * roll * shape * breathe * lvl * (1.0 + 0.35 * cb + 0.5 * harsh) * (1.0 - 0.45 * rs) * (1.0 - 0.3 * bl);
            }
            for (int i = 0; i < nPart; ++i) damp[i] = (tgtAmp[i] - amp[i]) / 32.0;

            // sub, rumble, air, unease
            const double wt = P[lWeight] * 0.01 * kd.sub;
            subAT = wt * (0.16 + 0.12 * u) * lvl;
            rumAT = wt * 0.55 * (0.65 + 0.35 * lfo (c, 2, lfoPhase[1] )) * lvl * (0.7 + 0.5 * u);
            // gusts: a slow random speed from the looping noise (two one-poles at about 0.15 Hz), half the swell; the wind rises in pitch as it
            // blows harder (the wake's band moves with the speed)
            {
                const int pL = (pos + offT[0]) % c.N, pR = (pos + offT[1]) % c.N;
                const double a1 = 1.0 - std::exp (-6.283185 * 0.15 * dtc);
                texL.gust1 += ((double) c.w0[pL] - texL.gust1) * a1; texL.gust2 += (texL.gust1 - texL.gust2) * a1;
                texR.gust1 += ((double) c.w1[pR] - texR.gust1) * a1; texR.gust2 += (texR.gust1 - texR.gust2) * a1;
                const double sd = std::sqrt (a1 / 12.0);   // the spread of uniform noise (variance 1/3) through two one-poles: a / 12
                gustL = std::max (0.05, std::min (1.3, 0.55 + 0.32 * texL.gust2 / sd));
                gustR = std::max (0.05, std::min (1.3, 0.55 + 0.32 * texR.gust2 / sd));
            }
            const double gust = 0.5 * (gustL + gustR);
            const double swell = 0.5 * (0.5 + 0.5 * lfo (c, std::max (1, (int) std::lround (kd.airRate * c.N / (20.0 * c.sr))), lfoPhase[2])) + 0.5 * gust;
            airAT = P[lAir] * 0.01 * kd.air * (1.0 - kd.wave * 0.75 + kd.wave * 0.75 * swell) * 0.42 * lvl * (1.0 - 0.35 * d) * (1.0 - 0.5 * bl);
            const double fc = kd.airHz * (1.0 + 0.4 * motion * lfo (c, 3, lfoPhase[3])) * (0.8 + 0.4 * gust) * (1.0 - 0.4 * d) * (1.0 - 0.45 * dark);
            svfF = 2.0 * std::sin (3.14159265358979 * std::min (0.2, fc / c.sr)); svfQ = 1.0 / kd.airQ;
            const double un = smooth01 (0.25, 1.0, d);
            uneaseAT = un * 0.03 * lvl;

            // the textures of the terrain; a rest lights a fire (and in the wild the crickets start)
            {
                const double air01 = P[lAir] * 0.01, calm = 1.0 - 0.5 * d;
                const double tex = lvl * (1.0 - 0.4 * bl) * smooth01 (0.0, 0.3, air01);   // Air at 0 is a still, silent place
                texAT[0] = kd.rain * (0.4 + 0.6 * air01) * tex * (1.0 + 0.3 * d);
                texAT[1] = kd.surf * (0.5 + 0.5 * air01) * tex;
                texAT[2] = std::min (1.0, kd.fire + 0.75 * rs) * tex * (1.0 - 0.5 * cb);
                texAT[3] = std::min (1.0, kd.insects + (kd.outdoor ? 0.55 * rs : 0.0)) * tex * calm * (1.0 - 0.9 * cb);
                texAT[4] = kd.crowd * tex * (1.0 - 0.6 * d) * (1.0 - 0.8 * cb);
                texAT[5] = kd.whistle * air01 * tex * (1.0 + 0.5 * d);
                texAT[6] = kd.res * (0.4 + 0.6 * P[lDrone] * 0.01) * tex * (1.0 + 0.4 * d) * (1.0 - 0.4 * rs);
                texAT[7] = kd.arcane * tex * (0.5 + 0.5 * P[lDrone] * 0.01);
                // the surf: waves of their own strength, each a whole number in the loop
                auto wave = [&] (int set, double off) -> double
                {
                    const double x = (double) surfCyc[set] * (double) pos / (double) c.N + off;
                    const double ph = x - std::floor (x);
                    const int w = (int) std::floor (x) % std::max (1, surfCyc[set]);
                    const double strength = 0.55 + 0.45 * hash01 (salt, 200u + (uint32_t) set, (uint32_t) w);
                    const double e = ph < 0.32 ? std::pow (ph / 0.32, 2.2) : std::exp (-(ph - 0.32) * 4.5);
                    return e * strength;
                };
                surfLT = 0.75 * wave (0, lfoPhase[0]) + 0.35 * wave (1, lfoPhase[1]);
                surfRT = 0.75 * wave (0, lfoPhase[0] + 0.06) + 0.35 * wave (1, lfoPhase[1] + 0.5);
                if (texAT[1] > 1e-6)
                {
                    texL.surfLp.lowpass (c.sr, 220.0 + 3800.0 * surfL * surfL, 0.7);
                    texR.surfLp.lowpass (c.sr, 220.0 + 3800.0 * surfR * surfR, 0.7);
                }
                if (texAT[5] > 1e-6)
                {
                    texL.whistle.bandpass (c.sr, kd.airHz * 0.7 * (0.7 + 0.6 * gustL), 14.0);
                    texR.whistle.bandpass (c.sr, kd.airHz * 0.74 * (0.7 + 0.6 * gustR), 14.0);
                }
                if (texAT[4] > 1e-6)
                    for (int i = 0; i < 3; ++i)
                    {
                        const double vL = 0.5 + 0.5 * lfo (c, tlSyl[i][1] + 1, tlPh[i][2]), vR = 0.5 + 0.5 * lfo (c, tlSyl[i + 3][1] + 1, tlPh[i + 3][2]);
                        texL.crowdF1[i].bandpass (c.sr, 380.0 + 450.0 * vL, 3.0); texL.crowdF2[i].bandpass (c.sr, 1000.0 + 1300.0 * (1.0 - vL), 4.0);
                        texR.crowdF1[i].bandpass (c.sr, 380.0 + 450.0 * vR, 3.0); texR.crowdF2[i].bandpass (c.sr, 1000.0 + 1300.0 * (1.0 - vR), 4.0);
                    }
                bedSend = P[lSpace] * 0.01 * kd.wet * 0.3;
            }

            const double cut = (400.0 + 17600.0 * std::pow (1.0 - 0.96 * dark, 2.0)) * (1.0 - 0.25 * rs);   // (bloodied muffles the whole mix, see Dsp)
            darkL.lowpass (c.sr, cut, 0.62); darkR.lowpass (c.sr, cut, 0.62);
            bedGain = 1.0;
        }

        // events and enemies: a draw every 10 ms
        void spawn (const Ctx& c, int type, uint32_t seed, double a, double b, double cc, double dd, double metres, double lvlLin, double delay = 0.0)
        {
            Voice* v = nullptr;
            for (int n = 0; n < kVoices; ++n) { Voice& q = vox[(size_t) ((nextVoice + n) % kVoices)]; if (! q.on) { v = &q; nextVoice = (nextVoice + n + 1) % kVoices; break; } }
            if (v == nullptr) { v = &vox[(size_t) nextVoice]; nextVoice = (nextVoice + 1) % kVoices; }
            v->start (c.sr, type, seed, a, b, cc, dd, delay);
            v->gain = lvlLin * sk::distanceGain (metres) ;
            v->dist.c = sk::lpCoef (sk::airCutoff (metres, 1.0), c.sr); v->dist.s = 0.0;
            const double d01 = std::min (1.0, metres / 40.0);
            const double sp = P_space (c);
            v->send = sp * (0.12 + 0.88 * std::min (1.0, std::sqrt (d01) * 1.4)) * kind ((int) std::lround ((c.prm + kGlobals + loc * kLP)[lKind])).wet;
            const double az = (hash01 (seed, 77u) * 2.0 - 1.0) * 3.14159265358979 * (0.35 + 0.65 * c.width);
            c.spatial->placePan (v->pan, az, 0.0, std::sin (az) * (0.3 + 0.7 * c.width));
        }
        double P_space (const Ctx& c) const { return (c.prm + kGlobals + loc * kLP)[lSpace] * 0.01; }

        void eventTick (const Ctx& c, uint32_t key)
        {
            const float* P = c.prm + kGlobals + loc * kLP;
            const KindDef& kd = kind ((int) std::lround (P[lKind]));
            const double tickS = 0.01;
            const double d = dreadSm, cb = c.combat, rs = c.rest * (1.0 - cb);
            // natural events: thinner with dread, nearly gone in combat, slow to return after it, quieter at rest
            double rate = P[lEvRate] * (1.0 - 0.55 * d) * (1.0 - 0.9 * cb) * (c.aftermath ? 0.35 : 1.0) * (1.0 - 0.4 * rs);
            if (rate > 0.0 && hash01 (salt, key, 1u) < rate / 60.0 * tickS)
            {
                int ev = (int) std::lround (P[lEvKind]);
                const uint32_t sd = hashMix (salt, key, 2u);
                if (ev == 0)
                {
                    double tot = 0.0; for (int i = 0; i < 11; ++i) tot += kd.evMix[i];
                    double r = hash01 (sd, 3u) * std::max (1e-9, tot);
                    ev = 8; for (int i = 0; i < 11; ++i) { r -= kd.evMix[i]; if (r <= 0.0) { ev = i + 1; break; } }
                }
                const double dist01 = P[lDist] * 0.01 * std::sqrt (hash01 (sd, 4u));
                const double metres = 1.0 + 39.0 * dist01 * dist01;
                const double lvl = sk::dbToLin (P[lEvLevel]);
                sk::Rng r; r.seed (sd);
                switch (ev)
                {
                    case 1: spawn (c, vDrip,    sd, r.range (900.0, 2900.0), r.range (0.025, 0.075), 0, 0, metres, lvl * 0.55); break;
                    case 2: spawn (c, vCreak,   sd, r.range (18.0, 52.0), r.range (330.0, 720.0), r.range (0.5, 1.7), r.range (-0.5, 0.8), metres, lvl * 0.9); break;
                    case 3: spawn (c, vKnock,   sd, r.range (65.0, 135.0), (double) (1 + r.below (3)), r.range (0.16, 0.34), r.range (0.05, 0.1), metres, lvl * 0.9); break;
                    case 4: spawn (c, vWhisper, sd, r.uni(), r.range (3.0, 7.0), r.range (1.1, 2.6), 0, metres, lvl * 0.6); break;
                    case 5: spawn (c, vScrape,  sd, r.range (450.0, 1000.0), r.range (1800.0, 3400.0), r.range (22.0, 55.0), r.range (0.5, 1.5), metres, lvl * 0.7); break;
                    case 6: spawn (c, vChime,   sd, r.range (150.0, 900.0), r.range (0.1, 0.6), 0, r.range (0.5, 1.2), metres, lvl * 0.5); break;
                    case 7: spawn (c, vShout,   sd, 0, r.chance (0.7) ? sk::Shout::Roar : sk::Shout::Howl, r.range (1.3, 1.9), 0, std::max (metres, 14.0), lvl * 0.9); break;
                    case 9: spawn (c, vBird,    sd, r.uni(), r.range (2500.0, 4500.0), 0, 0, std::max (metres, 6.0), lvl * 0.55); break;
                    case 10: spawn (c, vCroak,  sd, r.range (18.0, 45.0), r.range (400.0, 1100.0), 0, 0, metres, lvl * 0.6); break;
                    case 11: spawn (c, vClink,  sd, r.range (1800.0, 4200.0), (double) (1 + r.below (3)), 0, 0, std::max (metres, 2.0), lvl * 0.5); break;
                    default: spawn (c, vMetal,  sd, r.range (180.0, 700.0), 0, 0, r.range (0.2, 1.0), metres, lvl * 0.7); break;
                }
                ++evCount;
            }

            // the terrain's own one-offs: bubbling mud or lava, sparks of magic, thunder far off
            {
                const double lv = sk::dbToLin (P[lEvLevel]) * (1.0 - 0.5 * cb);
                const uint32_t sd = hashMix (salt, key, 40u);
                sk::Rng r; r.seed (sd);
                if (kd.bubbles > 0.0 && hash01 (salt, key, 41u) < kd.bubbles * (1.0 - 0.4 * rs) / 60.0 * tickS)
                {
                    const bool lava = kd.fire > 0.3;
                    spawn (c, vBubbles, sd, lava ? r.range (90.0, 200.0) : r.range (160.0, 380.0), (double) (3 + r.below (6)), r.range (0.6, 1.6), 0,
                           r.range (3.0, 14.0), lv * 0.5);
                    ++evCount;
                }
                if (kd.sparkle > 0.0 && hash01 (salt, key, 42u) < kd.sparkle / 60.0 * tickS)
                {
                    spawn (c, vSparkle, sd, r.range (900.0, 1600.0), r.range (0.3, 1.2), r.range (0.8, 1.8), r.range (0.2, 0.5), r.range (4.0, 16.0), lv * 0.25);
                    ++evCount;
                }
                if (kd.thunder > 0.0 && hash01 (salt, key, 43u) < kd.thunder * (0.6 + 0.8 * d) / 60.0 * tickS)
                {
                    spawn (c, vThunder, sd, r.range (0.1, 0.6), 0, 0, 0, 30.0, lv * 1.6);
                    ++evCount;
                }
            }

            // the creature
            const int en = (int) std::lround (P[lEnemy]);
            if (en > 0 && presence > 0.01)
            {
                const double threat = c.threat;
                const double close = std::max (0.0, std::min (1.0, presence * (0.3 + 0.7 * threat) + 0.35 * cb));
                const double lvl = sk::dbToLin (P[lEnLevel]) * (0.25 + 0.75 * smooth01 (0.05, 0.6, presence));
                const double mult = presence * (0.4 + 0.6 * threat) * (1.0 + 1.6 * cb);
                const uint32_t sd = hashMix (salt, key, 5u);
                sk::Rng r; r.seed (sd);
                const double dist01 = std::max (0.05, std::min (1.0, 0.96 - 0.86 * close + 0.12 * (r.uni() - 0.5)));
                const double metres = 1.0 + 39.0 * dist01 * dist01;
                enDist = (float) dist01;
                auto roll = [&] (double perMin, uint32_t salt2) { return hash01 (salt, key, salt2) < perMin * mult / 60.0 * tickS; };
                switch (en)
                {
                    case 1:   // a ghost: cold breaths, whispers, a moan far off
                        if (roll (4.0, 6u)) { spawn (c, vBreath, sd, r.range (900.0, 1400.0), r.range (0.1, 0.4), r.range (2.4, 3.8), 0, metres, lvl * 0.8); ++enCount; }
                        if (roll (6.0, 13u)) { spawn (c, vWhisper, hashMix (sd, 1u), r.uni(), r.range (3.0, 6.0), r.range (1.4, 2.6), 0, metres, lvl * 0.7); ++enCount; }
                        if (roll (1.5, 14u)) { spawn (c, vShout, hashMix (sd, 2u), 0, sk::Shout::Moan, r.range (0.9, 1.3), 0, std::max (metres, 10.0), lvl * 0.6); ++enCount; }
                        break;
                    case 2:   // spiders
                        if (roll (16.0, 7u)) { spawn (c, vSkitter, sd, r.range (3000.0, 5200.0), (double) (6 + r.below (14)), 0, 0, metres, lvl * 0.7); ++enCount; }
                        break;
                    case 3:   // a beast: growls from the chest, a roar when it is close or fighting
                        if (roll (5.0, 8u))
                        {
                            const bool big = cb > 0.5 || r.chance (0.2 + 0.5 * close);
                            if (big) spawn (c, vShout, sd, 0, sk::Shout::Roar, r.range (1.3, 1.8), 0, metres, lvl * 0.9);
                            else spawn (c, vBeast, sd, r.range (70.0, 110.0), r.range (1.0, 1.5), r.range (1.0, 2.0), 0, metres, lvl * 0.9);
                            ++enCount;
                        }
                        break;
                    case 4:   // a stalker: steps that come faster as it nears (see beatTick), and a breath now and then
                        if (roll (3.0, 9u)) { spawn (c, vBreath, sd, r.range (500.0, 900.0), r.range (0.5, 1.0), r.range (2.2, 3.6), 0, metres, lvl * 0.8); ++enCount; }
                        break;
                    case 5:   // an orc horde: shouts, orders barked, howls, the clatter of their gear
                        if (roll (14.0, 10u))
                        {
                            static const int ks[4] = { sk::Shout::Roar, sk::Shout::Howl, sk::Shout::Command, sk::Shout::Grunt };
                            spawn (c, vShout, sd, 0, ks[r.below (4)], r.range (1.0, 1.7), 0, metres * r.range (0.8, 1.3), lvl * 0.8); ++enCount;
                        }
                        if (roll (6.0, 11u)) { spawn (c, vMetal, hashMix (sd, 1u), r.range (300.0, 800.0), 0, 0, r.range (0.2, 0.5), metres, lvl * 0.4); ++enCount; }
                        break;
                    case 6:   // the undead: moans, rattling bones (their slow feet are in beatTick)
                        if (roll (5.0, 15u)) { spawn (c, vShout, sd, 0, sk::Shout::Moan, r.range (0.9, 1.4), 0, metres * r.range (0.8, 1.3), lvl * 0.75); ++enCount; }
                        if (roll (6.0, 16u)) { spawn (c, vRattle, hashMix (sd, 1u), r.range (900.0, 1800.0), (double) (4 + r.below (8)), r.range (0.3, 0.8), 0, metres, lvl * 0.7); ++enCount; }
                        break;
                    case 7:   // a dragon: huge slow breaths, a growl you feel, in combat a roar and its wings
                        if (roll (3.0, 17u)) { spawn (c, vBreath, sd, r.range (250.0, 420.0), r.range (0.6, 1.0), r.range (3.0, 4.5), 0, metres, lvl * 1.0); ++enCount; }
                        if (roll (2.5, 18u)) { spawn (c, vBeast, hashMix (sd, 1u), r.range (38.0, 52.0), 2.2, r.range (2.0, 3.5), 0, metres, lvl * 1.1); ++enCount; }
                        if (cb > 0.5 && roll (1.2, 19u)) { spawn (c, vShout, hashMix (sd, 2u), 0, sk::Shout::Roar, 2.0, 0, std::max (metres, 8.0), lvl * 1.2); ++enCount; }
                        if (cb > 0.5 && roll (2.0, 20u)) { spawn (c, vWhoosh, hashMix (sd, 3u), r.range (150.0, 250.0), r.range (500.0, 900.0), r.range (0.6, 1.0), 0.4, metres, lvl * 0.9); ++enCount; }
                        break;
                    default:  // an aberration: wet bubbling, whispers in no tongue, skittering, a rasp
                        if (roll (4.0, 21u)) { spawn (c, vBubbles, sd, r.range (120.0, 300.0), (double) (4 + r.below (6)), r.range (0.6, 1.4), 0, metres, lvl * 0.6); ++enCount; }
                        if (roll (4.0, 22u)) { spawn (c, vWhisper, hashMix (sd, 1u), r.uni(), r.range (5.0, 9.0), r.range (1.2, 2.4), 0, metres, lvl * 0.65); ++enCount; }
                        if (roll (5.0, 23u)) { spawn (c, vSkitter, hashMix (sd, 2u), r.range (1800.0, 3200.0), (double) (6 + r.below (10)), 0, 0, metres, lvl * 0.6); ++enCount; }
                        if (roll (2.0, 24u)) { spawn (c, vBreath, hashMix (sd, 3u), r.range (400.0, 700.0), 1.0, r.range (2.0, 3.2), 0, metres, lvl * 0.8); ++enCount; }
                        break;
                }
                enAz = (float) ((hash01 (salt, key, 12u) * 2.0 - 1.0) * 3.14159265358979);
            }
        }

        // the steps of a stalker, the undead and a dragon, the heart and the drums (all of them on the loop grid)
        void beatTick (const Ctx& c)
        {
            const float* P = c.prm + kGlobals + loc * kLP;
            const double cb = c.combat, bl = c.blood, ra = c.roundAmt * cb;
            // the heartbeat: with dread, or when the party is bloodied (then through the fight too, fast and loud)
            const double heart = std::max (smooth01 (0.32, 0.9, dreadSm) * (1.0 - cb), bl);
            if (heart > 0.02)
            {
                const double bpm = std::max (52.0 + 52.0 * dreadSm, bl > 0.5 ? 110.0 + 20.0 * cb : 0.0);
                const int M = std::max (2, (int) std::lround (bpm * (double) c.N / c.sr / 60.0));
                const int beat = (int) ((long long) pos * M / c.N);
                if (beat != lastBeat)
                {
                    lastBeat = beat;
                    const double per = (double) c.N / c.sr / (double) M;
                    const double lv = heart * 0.7 * (1.0 + 0.8 * bl) * sk::dbToLin (P[lLevel]) * std::max (0.2, P[lWeight] * 0.01 + 0.3);
                    spawn (c, vTom, hashMix (salt, (uint32_t) beat, 20u), 48.0, 0.8, 0.0, 0.45, 2.0, lv);
                    spawn (c, vTom, hashMix (salt, (uint32_t) beat, 21u), 42.0, 0.8, 0.0, 0.4, 2.0, lv * 0.7, per * 0.2);
                }
            }
            else lastBeat = -1;

            // the war drums: eighths at first; as the rounds go on, sixteenths with ghost notes, a boom on three, and clanging iron
            if (cb > 0.02)
            {
                const int bars = std::max (1, (int) std::lround (c.bpm * (double) c.N / c.sr / 240.0));
                const int step = (int) ((long long) pos * bars * 16 / c.N);
                if (step != lastStep)
                {
                    lastStep = step;
                    static const double pat[8] = { 1.0, 0.0, 0.4, 0.0, 0.85, 0.45, 0.55, 0.3 };
                    const int s16 = step % 16, bar = step / 16;
                    const bool on8 = (s16 & 1) == 0;
                    const int s = s16 / 2;
                    double a = on8 ? pat[s] : 0.0;
                    if (on8 && bar % 4 == 3 && s >= 4) a = 0.6 + 0.4 * (double) (s - 4) / 3.0;   // a fill every fourth bar
                    if (! on8 && ra > 0.25 && hash01 (salt, (uint32_t) step, 25u) < (ra - 0.25) * 1.2) a = 0.22;   // ghost notes
                    const double lv0 = cb * c.combatGain * 1.3 * (1.0 + 0.6 * ra) * (1.0 - 0.25 * bl);
                    if (a > 0.0)
                    {
                        const double lv = a * lv0;
                        const double f = 58.0 + 12.0 * (s == 5 || s == 6 ? 1.0 : 0.0) + 6.0 * hash01 (salt, (uint32_t) step, 22u);
                        spawn (c, vTom, hashMix (salt, (uint32_t) step, 23u), on8 ? f : f * 1.35, 1.3, 0.55, on8 ? 0.5 : 0.25, 3.0, lv);
                        if (on8 && s == 0) spawn (c, vTom, hashMix (salt, (uint32_t) step, 24u), 38.0, 0.9, 0.0, 0.9, 3.0, lv * 0.8);
                    }
                    if (on8 && s == 4 && ra > 0.5) spawn (c, vTom, hashMix (salt, (uint32_t) step, 26u), 33.0, 0.9, 0.2, 1.1, 4.0, lv0 * 0.9 * (ra - 0.3));
                    if (on8 && (s == 2 || s == 6) && ra > 0.75) spawn (c, vMetal, hashMix (salt, (uint32_t) step, 27u), 240.0 + 120.0 * (s == 6), 0, 0, 0.35, 6.0, lv0 * 0.35);
                }
            }
            else lastStep = -1;

            // the feet of whatever is coming: a stalker's quick steps, the undead's slow shuffle, a dragon's tread
            const int en = (int) std::lround (P[lEnemy]);
            if ((en == 4 || en == 6 || en == 7) && presence > 0.08)
            {
                const double close = std::max (0.0, std::min (1.0, presence * (0.3 + 0.7 * c.threat) + 0.35 * cb));
                const double per = en == 4 ? 1.15 - 0.6 * close : (en == 6 ? 1.6 - 0.5 * close : 2.4 - 0.9 * close);
                const int M = std::max (4, (int) std::lround ((double) c.N / c.sr / per));
                const int st = (int) ((long long) pos * M / c.N);
                if (st != lastStalk)
                {
                    lastStalk = st;
                    sk::Rng r; r.seed (hashMix (salt, (uint32_t) st, 30u));
                    const double dist01 = std::max (0.06, 0.95 - 0.88 * close);
                    const double metres = 1.0 + 39.0 * dist01 * dist01;
                    const double lv = sk::dbToLin (P[lEnLevel]) * (0.3 + 0.7 * smooth01 (0.08, 0.5, presence)) * 1.3;
                    const uint32_t sd = hashMix (salt, (uint32_t) st, 31u);
                    if (en == 4) spawn (c, vStep, sd, r.range (55.0, 85.0), r.range (0.35, 0.8), 0, 0, metres, lv);
                    else if (en == 6)
                    {
                        spawn (c, vStep, sd, r.range (50.0, 70.0), r.range (0.6, 1.0), 0, 0, metres, lv * 0.7);
                        spawn (c, vScrape, hashMix (sd, 1u), r.range (300.0, 500.0), r.range (700.0, 1200.0), r.range (12.0, 25.0), r.range (0.4, 0.8), metres, lv * 0.35, 0.08);
                    }
                    else
                    {
                        spawn (c, vTom, sd, r.range (30.0, 36.0), 0.7, 0.35, 1.2, metres, lv * 1.4);
                        spawn (c, vRumble, hashMix (sd, 1u), 0, 0, 0, 0, metres, lv * 0.25);
                    }
                    ++enCount;
                }
            }
            else lastStalk = -1;
        }

        // one sample into the place's own bus; returns the sum sent to the room
        inline void process (const Ctx& c, sk::Bus& bus, double& send)
        {
            if ((pos & 31) == 0) control (c, 32.0 / c.sr);
            if (pos == nextB)
            {
                const uint32_t key = c.exact ? (uint32_t) tj : (uint32_t) (tj + periodNo * (long long) c.ticks);
                eventTick (c, key);
                tj = (tj + 1) % c.ticks;
                nextB = (int) ((long long) tj * c.N / c.ticks);
            }
            beatTick (c);

            // the bed
            const double invN = 8192.0 / (double) c.N;
            double L = 0.0, R = 0.0;
            const float* T = sinTable();
            for (int i = 0; i < nPart; ++i)
            {
                amp[i] += damp[i];
                if (k[i] <= 0) continue;
                const double x = (double) idx[i] * invN;
                const int ix = (int) x;
                const double s = (double) T[ix] + (x - (double) ix) * (double) (T[ix + 1] - T[ix]);
                const double v = s * amp[i];
                L += v * (double) pl[i]; R += v * (double) pr[i];
                idx[i] += k[i]; if (idx[i] >= c.N) idx[i] -= c.N;
            }
            subA += (subAT - subA) * 0.002; rumA += (rumAT - rumA) * 0.002; airA += (airAT - airA) * 0.002; uneaseA += (uneaseAT - uneaseA) * 0.002;
            auto tab = [&] (int i) { const double x = (double) subIdx * invN; (void) i; const int ix = (int) x; return (double) T[ix] + (x - (double) ix) * (double) (T[ix + 1] - T[ix]); };
            {
                const double x2 = (double) sub2Idx * invN; const int i2 = (int) x2;
                const double s2 = (double) T[i2] + (x2 - (double) i2) * (double) (T[i2 + 1] - T[i2]);
                const double sub = (tab (0) + s2) * subA;
                L += sub; R += sub;
                subIdx += subK; if (subIdx >= c.N) subIdx -= c.N;
                sub2Idx += sub2K; if (sub2Idx >= c.N) sub2Idx -= c.N;
            }
            const int pL = (pos + offL) % c.N, pR = (pos + offR) % c.N;
            const double nL = (double) c.w0[pL], nR = (double) c.w1[pR];
            if (airA > 1e-7)
            {
                // a state-variable band-pass for the wind, and a high hiss
                svfL[0] += svfF * svfL[1]; double hi = nL - svfL[0] - svfQ * svfL[1]; svfL[1] += svfF * hi;
                svfR[0] += svfF * svfR[1]; double hi2 = nR - svfR[0] - svfQ * svfR[1]; svfR[1] += svfF * hi2;
                L += (svfL[1] + 0.25 * svfL[0]) * airA; R += (svfR[1] + 0.25 * svfR[0]) * airA;
            }
            else { svfL[0] = svfL[1] = svfR[0] = svfR[1] = 0.0; }
            const double rL = (rumLpL += (nL - rumLpL) * 0.012), rR = (rumLpR += (nR - rumLpR) * 0.012);
            L += rL * rumA * 3.0; R += rR * rumA * 3.0;
            if (uneaseA > 1e-7)
            {
                double un = 0.0;
                for (int i = 0; i < 3; ++i)
                {
                    const double x = (double) uIdx[i] * invN; const int ix = (int) x;
                    un += ((double) T[ix] + (x - (double) ix) * (double) (T[ix + 1] - T[ix])) * (0.55 + 0.45 * lfo (c, 2 + i * 3, lfoPhase[i]));
                    uIdx[i] += uk[i]; if (uIdx[i] >= c.N) uIdx[i] -= c.N;
                }
                const double hiss = (hissL[0] += 0.3 * (nL - hissL[0]), nL - hissL[0]);   // highs of the noise
                un *= uneaseA * 0.9;
                L += un + hiss * uneaseA * 1.4; R += un * 0.9 - 0.0 + (nR - hissR[0]) * uneaseA * 1.4;
                hissR[0] += 0.3 * (nR - hissR[0]);
            }
            if ((pos & 31) == 0) texCtl (c);
            const double tsend = texProcess (c, L, R, T, invN);
            L = darkL.process (L); R = darkR.process (R);

            sk::Pan lp, rp;
            c.spatial->bed (lp, -1, 1.0, 0.0);
            c.spatial->bed (rp, +1, 0.0, 1.0);
            bus.add (L * g * bedGain, lp); bus.add (R * g * bedGain, rp);

            // the voices
            double sd = 0.0;
            for (auto& v : vox)
            {
                if (! v.on) continue;
                double s = v.tick();
                s = v.dist.process (s) * v.gain;
                if (s != 0.0) { bus.add (s * g, v.pan); sd += s * v.send * g; }
            }
            send += sd + tsend * g * bedGain;

            if (++pos >= c.N) { pos = 0; ++periodNo; }
        }
    };

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr int SLOTS = 0;

        struct View
        {
            int cur = 0, prev = -1;
            float travel = 1.0f, dread = 0.0f, combat = 0.0f, level = 0.0f, loopPos = 0.0f, enAz = 0.0f, enDist = 1.0f, presence = 0.0f;
            int state = 0, evSeq = 0, enSeq = 0, padSeq = 0, lastPad = -1, round = 1;
            float blood = 0.0f, rest = 0.0f;
            bool running = true;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxLoop * sr) + 16;
            w0.assign ((size_t) cap, 0.0f); w1.assign ((size_t) cap, 0.0f);
            limiter.prepare (sr);
            fdn.prepare (sr, 2.5, 987654u);
            spatial.prepare (sr);
            spatial.setMode (sk::OutMode::stereo);
            const sk::ParamInfo* tab = paramTable();
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = tab[i].def;
            last.fill (-1.0e9f);
            cOut = sk::timeCoef (0.010, sr);
            dirty = true; noiseKey = 0;
            reset();
        }

        void reset()
        {
            for (auto& p : place) p.active = false;
            for (auto& v : pad) v.on = false;
            fdn.reset(); limiter.reset();
            outG = tOut; combatSm = 0.0; xf = 1.0; travelActive = false; ctlCount = 0; started = false; aftermathLeft = 0.0;
            wasCombat = false; nextPad = 0; bloodSm = restSm = roundSm = 0.0;
            for (auto& b : bloodLp) { b.bypass(); b.reset(); } bloodLpOn = false;
        }

        // exports: events and enemies repeat exactly after one loop, and nothing eases (the dials act at once)
        void setExact (bool on) { exact = on; }
        double loopSeconds() const { return (double) N / sr; }
        int loopSamples() const { return N; }

        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }
        void setOutput (sk::OutMode m, double lfe) { spatial.setMode (m); spatial.setLfe (lfe); outs = spatial.outputs(); if (m == sk::OutMode::stereo) outs = 2; }
        void regenerate (unsigned int) {}
        void setTransport (double, double, bool) {}

        void command (int c)
        {
            if (c >= cmdPad0 && c < cmdPad0 + 8) firePad (c - cmdPad0);
            else if (c == cmdResolve) { combatOff(); }
            else if (c == cmdInitiative)
            {
                const uint32_t sd = hashMix (ctx.seed, 700u, (uint32_t) ++padSeq);
                padStart (vWhoosh, hashMix (sd, 1u), 300.0, 2400.0, 0.7, 0.8, 3.0, 0.7, 0.0, 0.5);
                padStart (vFanfare, sd, rootHz() * 2.0, 1.0, 0, 0, 4.0, 0.8, 0.45, 0.6);
                lastPad = 8;
            }
            else if (c == cmdRound)
            {
                const uint32_t sd = hashMix (ctx.seed, 710u, (uint32_t) ++padSeq);
                padStart (vChime, sd, rootHz() * 2.0, 0.2, 0, 0.7, 6.0, 0.6, 0.0, 0.7);
                padStart (vTom, hashMix (sd, 1u), 44.0, 1.0, 0.3, 0.8, 4.0, 0.8, 0.0, 0.4);
                lastPad = 9;
            }
            else if (c == cmdVictory)
            {
                const uint32_t sd = hashMix (ctx.seed, 720u, (uint32_t) ++padSeq);
                padStart (vFanfare, sd, rootHz() * 4.0, 0.0, 0, 0, 4.0, 0.8, 0.0, 0.6);
                combatOff();
                lastPad = 10;
            }
        }

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;
            const float oldLoc = prm[(size_t) pLoc];
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            N = std::min (cap - 8, (int) std::lround ((double) v[pLoop] * sr));
            ticks = std::max (1, (int) std::lround ((double) N / (0.01 * sr)));
            const uint32_t seed = (uint32_t) v[pSeed];
            if (N != noiseN || seed != noiseSeed || noiseKey == 0) buildNoise (seed);
            tOut = sk::dbToLin (v[pOutput]);
            {
                // each terrain has its own room: a tavern is small and dry, a lair or the Underdark huge and dark
                const int lc = std::max (0, std::min (kLoc - 1, (int) std::lround (v[pLoc]) - 1));
                const float* PL = v + kGlobals + lc * kLP;
                const KindDef& kd = kind ((int) std::lround (PL[lKind]));
                fdn.set (1.4, kd.rt60 * (0.6 + 0.8 * PL[lSpace] * 0.01), kd.damp, exact ? 0.0 : 1.0);
            }
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            ctx.sr = sr; ctx.N = N; ctx.ticks = ticks; bind();
            ctx.exact = exact; ctx.snap = exact; ctx.seed = seed;
            ctx.tension = v[pTension] * 0.01; ctx.threat = v[pThreat] * 0.01; ctx.rise = v[pRise]; ctx.fall = v[pFall];
            ctx.bpm = v[pBpm]; ctx.combatGain = sk::dbToLin (v[pCombatLevel]); ctx.duck = v[pDuck] * 0.01; ctx.width = v[pWidth] * 0.01;
            dry = v[pDry] * 0.01; runOn = v[pRun] > 0.5f;
            const bool cmb = v[pCombat] > 0.5f;
            if (cmb && ! wasCombat) { aftermathLeft = 0.0; }
            if (! cmb && wasCombat) { aftermathLeft = v[pAfter]; }
            wasCombat = cmb;
            ctx.combatOn = cmb;
            ctx.round = std::max (1, (int) std::lround (v[pRound]));
            roundT = std::max (0.0, std::min (1.0, (double) (ctx.round - 1) * v[pRoundSwell] * 0.01 / 8.0));
            bloodT = v[pBloodied] > 0.5f ? 1.0 : 0.0;
            ctx.restOn = v[pRest] > 0.5f && ! cmb;
            if (exact) { bloodSm = bloodT; restSm = ctx.restOn ? 1.0 : 0.0; roundSm = roundT; ctx.blood = bloodSm; ctx.rest = restSm; ctx.roundAmt = roundSm; }
            const int loc = std::max (0, std::min (kLoc - 1, (int) std::lround (v[pLoc]) - 1));
            if (! started) { startPlace (loc, false); started = true; }
            else if (loc != place[cur].loc || (oldLoc != v[pLoc] && ! travelActive && place[cur].loc != loc)) travelTo (loc);
        }

        inline void process (double inL, double inR, double* out)
        {
            for (int i = 0; i < sk::MaxOut; ++i) out[i] = 0.0;
            if (! started) { return; }
            bind();   // (a copy of the engine, from Lock Randomness, must not read the other copy's tables)
            if (++ctlCount >= 32)
            {
                ctlCount = 0;
                const double dtc = 32.0 / sr;
                combatSm += ((ctx.combatOn ? 1.0 : 0.0) - combatSm) * (ctx.snap ? 1.0 : (1.0 - std::exp (-dtc / (ctx.combatOn ? 0.35 : 1.8))));
                if (aftermathLeft > 0.0) aftermathLeft = std::max (0.0, aftermathLeft - dtc);
                ctx.aftermath = aftermathLeft > 0.0 && ! ctx.combatOn;
                ctx.combat = combatSm;
                if (! ctx.snap)
                {
                    bloodSm += (bloodT - bloodSm) * (1.0 - std::exp (-dtc / 0.6));
                    restSm += ((ctx.restOn ? 1.0 : 0.0) - restSm) * (1.0 - std::exp (-dtc / 2.5));
                    roundSm += (roundT - roundSm) * (1.0 - std::exp (-dtc / 1.0));
                }
                ctx.blood = bloodSm; ctx.rest = restSm; ctx.roundAmt = roundSm;
                if (travelActive)
                {
                    xf = std::min (1.0, xf + dtc / travelLen);
                    setTravelGains();
                    if (xf >= 1.0) { travelActive = false; place[1 - cur].active = false; }
                }
            }

            spatial.begin (bus);
            double send = 0.0;
            if (runOn)
            {
                Place& a = place[cur];
                spatial.begin (pb);
                double s1 = 0.0;
                a.process (ctx, pb, s1);
                applyDoor (a, pb);
                bus.mix (pb); send += s1;
                if (travelActive && place[1 - cur].active)
                {
                    spatial.begin (pb);
                    double s2 = 0.0;
                    place[1 - cur].process (ctx, pb, s2);
                    applyDoor (place[1 - cur], pb);
                    bus.mix (pb); send += s2;
                }
                for (auto& v : pad)
                {
                    if (! v.on) continue;
                    double s = v.tick();
                    s = v.dist.process (s) * v.gain;
                    bus.add (s, v.pan); send += s * v.send;
                }
                double o[8], fl, fr;
                fdn.processMulti (send * 0.4, o, fl, fr);
                spatial.reverb (bus, o, fl, fr);
            }
            double o8[sk::MaxOut];
            spatial.render (bus, o8);
            // bloodied: the whole world muffles (as if through the blood in your ears) and a thin ring sits on top of it.
            // The ring has a whole number of cycles in the loop, so a bloodied export still loops.
            if (bloodSm > 0.001)
            {
                if (ctlCount == 0)
                {
                    const double cut = 18000.0 * std::pow (0.09, bloodSm);   // 1.6 kHz when fully bloodied
                    for (auto& b : bloodLp) b.lowpass (sr, cut, 0.6);
                }
                const int nb = std::max (2, outs);
                for (int i = 0; i < nb; ++i) o8[i] = bloodLp[(size_t) i].process (o8[i]);
                const int pp = place[cur].pos;
                const int tk = std::max (1, (int) std::lround (6240.0 * (double) N / sr));
                const double ring = sinPh ((double) (((long long) tk * pp) % N) / (double) N) * 0.006 * bloodSm * bloodSm;
                o8[0] += ring; o8[1] += ring * 0.9;
            }
            else if (bloodLpOn) { for (auto& b : bloodLp) { b.bypass(); b.reset(); } }
            bloodLpOn = bloodSm > 0.001;
            outG += (tOut - outG) * (1.0 - cOut);
            double io[8];
            const int n = std::max (2, outs);
            for (int i = 0; i < n; ++i) io[i] = o8[i] * outG;
            io[0] += inL * dry * outG; io[1] += inR * dry * outG;
            limiter.process (io, n);
            double lvl = 0.0;
            for (int i = 0; i < sk::MaxOut; ++i) out[i] = i < n && std::isfinite (io[i]) ? io[i] : 0.0;
            for (int i = 0; i < n; ++i) lvl = std::max (lvl, std::abs (io[i]));
            levelSm = std::max (lvl, levelSm * 0.9995);
        }

        void fillView (View& vw) const
        {
            const Place& a = place[cur];
            vw.cur = a.loc; vw.prev = travelActive && place[1 - cur].active ? place[1 - cur].loc : -1;
            vw.travel = (float) xf; vw.dread = (float) a.dreadSm; vw.combat = (float) combatSm;
            vw.level = (float) std::min (1.0, levelSm * 1.6); vw.loopPos = N > 0 ? (float) a.pos / (float) N : 0.0f;
            vw.enAz = a.enAz; vw.enDist = a.enDist; vw.presence = (float) a.presence;
            vw.evSeq = a.evCount; vw.enSeq = a.enCount; vw.padSeq = padSeq; vw.lastPad = lastPad;
            vw.running = runOn;
            vw.round = ctx.round; vw.blood = (float) bloodSm; vw.rest = (float) restSm;
            int st = sCalm;
            const double d = a.dreadSm;
            if (ctx.combatOn || combatSm > 0.5) st = sCombat;
            else if (ctx.aftermath) st = sAftermath;
            else if (ctx.restOn) st = sResting;
            else if (d >= 0.45) st = sHunted;
            else if (d >= 0.15) st = sUneasy;
            vw.state = st;
        }

        void getPlace (int which, const Place*& p) const { p = &place[which & 1]; }
        double dreadOf() const { return place[cur].dreadSm; }

    private:
        void bind() { ctx.w0 = w0.data(); ctx.w1 = w1.data(); ctx.prm = prm.data(); ctx.spatial = &spatial; }

        void buildNoise (uint32_t seed)
        {
            sk::Rng a, b; a.seed (hashMix (seed, 101u)); b.seed (hashMix (seed, 202u));
            for (int i = 0; i < N; ++i) { w0[(size_t) i] = (float) a.bip(); w1[(size_t) i] = (float) b.bip(); }
            noiseN = N; noiseSeed = seed; noiseKey = 1;
        }

        void startPlace (int loc, bool silentIn)
        {
            (void) silentIn;
            place[cur].start (ctx, loc);
        }

        void combatOff()
        {
            // RESOLVE: the aftermath begins at once (the Combat switch itself is the host's)
            aftermathLeft = prm[(size_t) pAfter];
            combatSm = std::min (combatSm, 0.6);
        }

        void travelTo (int loc)
        {
            const int type = (int) std::lround (prm[(size_t) pTravel]);
            const double len = std::max (0.2, (double) prm[(size_t) pTravelTime]);
            const int old = cur;
            cur = 1 - cur;
            place[cur].start (ctx, loc);
            if (exact) { place[old].active = false; travelActive = false; xf = 1.0; place[cur].g = 1.0; place[cur].door = 0.0; return; }
            // a Cut is a 40 ms crossfade (a hard switch of two beds is a click)
            travelActive = true; xf = 0.0; travelType = type == 3 ? 0 : type; travelLen = type == 3 ? 0.04 : (type == 2 ? std::min (len, 1.2) : len);
            if (type == 2) fireSting();
            setTravelGains();
        }

        void setTravelGains()
        {
            Place& a = place[cur]; Place& b = place[1 - cur];
            const double x = xf, hp = 1.5707963267948966;
            switch (travelType)
            {
                case 0: a.g = std::sin (x * hp); b.g = std::cos (x * hp); a.door = 0.0; b.door = 0.0; break;
                case 1:   // a door: the old place is shut off at once and fades; the new one opens from muffled
                    b.g = std::cos (std::min (1.0, x / 0.45) * hp) * 0.8; b.door = std::min (1.0, x / 0.2);
                    a.g = x < 0.3 ? 0.0 : std::sin (std::min (1.0, (x - 0.3) / 0.7) * hp);
                    a.door = x < 0.3 ? 1.0 : std::max (0.0, 1.0 - (x - 0.3) / 0.6);
                    break;
                default: a.g = x < 0.15 ? 0.0 : std::sin (std::min (1.0, (x - 0.15) / 0.5) * hp); b.g = x < 0.1 ? 1.0 : std::cos (std::min (1.0, (x - 0.1) / 0.1) * hp); a.door = 0.0; b.door = 0.0; break;
            }
        }

        void applyDoor (Place& p, sk::Bus& b)
        {
            if (p.door <= 0.001) return;
            for (int i = 0; i < b.n; ++i) { const double x = b.v[i]; const double y = p.doorLp[(size_t) i].process (x); b.v[i] = x + p.door * (y - x); }
        }

        Voice& padVoice() { for (int n = 0; n < kPadVoices; ++n) { Voice& v = pad[(size_t) ((nextPad + n) % kPadVoices)]; if (! v.on) { nextPad = (nextPad + n + 1) % kPadVoices; return v; } } Voice& v = pad[(size_t) nextPad]; nextPad = (nextPad + 1) % kPadVoices; return v; }

        void padStart (int type, uint32_t sd, double a, double b, double c, double d, double metres, double lvl, double delay = 0.0, double sendAmt = 0.5)
        {
            Voice& v = padVoice();
            v.start (sr, type, sd, a, b, c, d, delay);
            v.gain = lvl * sk::distanceGain (metres) * sk::dbToLin (prm[(size_t) pOneLevel]);
            v.dist.c = sk::lpCoef (sk::airCutoff (metres, 1.0), sr); v.dist.s = 0.0;
            v.send = sendAmt;
            const double az = (hash01 (sd, 9u) * 2.0 - 1.0) * 3.14159265358979 * 0.8;
            spatial.placePan (v.pan, az, 0.0, std::sin (az) * 0.7);
        }

        void fireSting() { padStart (vSting, hashMix (ctx.seed, 300u + (uint32_t) padSeq), 98.0, 0, 0, 0, 3.0, 0.5, 0.0, 0.6); ++padSeq; }

        double rootHz() const
        {
            const float* P = prm.data() + kGlobals + place[cur].loc * kLP;
            return 32.7032 * std::pow (2.0, (double) std::lround (P[lRoot]) / 12.0) * 2.0;   // the place's key, an octave over the drone's root
        }

        // the cue pads: small scenes in time, not single sounds
        void firePad (int i)
        {
            const uint32_t sd = hashMix (ctx.seed, 500u + (uint32_t) i, (uint32_t) ++padSeq);
            sk::Rng r; r.seed (sd);
            auto h = [&] (uint32_t k) { return hashMix (sd, k); };
            lastPad = i;
            switch (i)
            {
                case 0:   // CRIT HIT: the swing, then blade and armour, a body blow and the clatter of what came loose
                    padStart (vWhoosh, h (1), 250.0, 1800.0, 0.32, 0.85, 2.0, 0.9, 0.0, 0.3);
                    padStart (vMetal, h (2), r.range (380.0, 520.0), 0, 0, 0.8, 2.5, 1.2, 0.30, 0.6);
                    padStart (vKnock, h (3), 60.0, 1, 0.2, 0.12, 2.5, 1.4, 0.30, 0.4);
                    padStart (vTom, h (4), 52.0, 1.2, 0.6, 0.5, 2.5, 1.2, 0.31, 0.4);
                    padStart (vRattle, h (5), 1400.0, 6, 0.5, 0, 3.0, 0.6, 0.38, 0.5);
                    break;
                case 1:   // CRIT MISS: a wild swing that falls away, then the weapon hits the floor and bounces
                    padStart (vWhoosh, h (1), 1600.0, 200.0, 0.55, 0.3, 2.0, 0.8, 0.0, 0.3);
                    padStart (vMetal, h (2), 610.0, 0, 0, 0.5, 4.0, 1.0, 0.60, 0.6);
                    padStart (vMetal, h (3), 640.0, 0, 0, 0.35, 4.0, 0.55, 0.86, 0.6);
                    padStart (vMetal, h (4), 660.0, 0, 0, 0.25, 4.0, 0.3, 1.02, 0.6);
                    padStart (vRattle, h (5), 1800.0, 5, 0.4, 0, 4.0, 0.4, 1.1, 0.5);
                    break;
                case 2:   // TRAP: a click under your foot, the chain runs, the slam
                    padStart (vKnock, h (1), 1400.0, 1, 0.1, 0.02, 1.5, 0.8, 0.0, 0.2);
                    padStart (vMetal, h (2), 300.0, 0, 0, 0.6, 3.0, 0.5, 0.12, 0.5);
                    padStart (vRattle, h (3), 900.0, 14, 0.7, 0, 3.0, 0.7, 0.15, 0.5);
                    padStart (vKnock, h (4), 48.0, 1, 0.5, 0.3, 3.0, 1.4, 0.85, 0.9);
                    padStart (vRumble, h (5), 0, 0, 0, 0, 3.0, 0.6, 0.85, 0.3);
                    break;
                case 3:   // DOOR: the latch, a long creak, the thud
                    padStart (vMetal, h (1), 900.0, 0, 0, 0.15, 2.0, 0.4, 0.0, 0.4);
                    padStart (vCreak, h (2), 26.0, 420.0, 2.2, 0.4, 2.0, 1.0, 0.12, 0.5);
                    padStart (vKnock, h (3), 58.0, 1, 0.3, 0.25, 2.5, 1.6, 2.3, 0.8);
                    break;
                case 4:   // SECRET: a shimmer and a bell
                    padStart (vSparkle, h (1), 1200.0, 1.0, 1.6, 0.6, 3.0, 0.7, 0.0, 0.7);
                    padStart (vChime, h (2), rootHz() * 4.0, 0.3, 0, 0.8, 5.0, 0.6, 0.15, 0.8);
                    break;
                case 5:   // SPELL: the gathering rush, the sparks, the release
                    padStart (vWhoosh, h (1), 200.0, 3500.0, 1.1, 0.9, 2.5, 0.9, 0.0, 0.6);
                    padStart (vSparkle, h (2), 700.0, 2.0, 1.2, 0.9, 3.0, 0.7, 0.2, 0.7);
                    padStart (vTom, h (3), 40.0, 1.5, 0.4, 1.0, 3.0, 0.9, 1.05, 0.6);
                    padStart (vRumble, h (4), 0, 0, 0, 0, 3.0, 0.5, 1.05, 0.4);
                    break;
                case 6:   // REVEAL: the dread sting
                    padStart (vSting, sd, r.range (80.0, 110.0), 0, 0, 0, 3.0, 0.6, 0.0, 0.6);
                    break;
                default:  // ROAR: the throat, the scream on top, the ground
                    padStart (vBeast, h (1), 55.0, 2.0, 2.2, 0, 6.0, 1.6, 0.0, 0.6);
                    padStart (vShout, h (2), 0, sk::Shout::Roar, 1.9, 0, 10.0, 1.8, 0.05, 0.7);
                    padStart (vRumble, h (3), 0, 0, 0, 0, 4.0, 0.6, 0.1, 0.3);
                    break;
            }
        }

        double sr = 48000.0;
        int cap = 0, N = 960000, ticks = 2000, noiseN = 0, outs = 2, cur = 0, ctlCount = 0, nextPad = 0, travelType = 0;
        uint32_t noiseSeed = 0, noiseKey = 0;
        std::vector<float> w0, w1;
        std::array<float, kNumParams> prm {}, last {};
        std::array<Place, 2> place;
        std::array<Voice, kPadVoices> pad {};
        Ctx ctx;
        sk::Spatial spatial;
        sk::Bus bus, pb;
        sk::Fdn8 fdn;
        sk::Limiter limiter;
        double cOut = 0.99, outG = 1.0, tOut = 1.0, dry = 1.0, levelSm = 0.0;
        std::array<sk::Biquad, sk::MaxOut> bloodLp {};
        bool bloodLpOn = false;
        double bloodSm = 0.0, restSm = 0.0, roundSm = 0.0, bloodT = 0.0, roundT = 0.0;
        double combatSm = 0.0, xf = 1.0, travelLen = 5.0, aftermathLeft = 0.0;
        bool exact = false, dirty = true, started = false, travelActive = false, wasCombat = false, runOn = true;
        int padSeq = 0, lastPad = -1;
    };
}
