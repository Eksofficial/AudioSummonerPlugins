#pragma once

// Delve DSP (plain C++, no JUCE, no allocation in process()): eight places made only of numbers.
//
//   A place   - a bed (a held chord on the loop grid, wind from a looping noise table, a sub note and a rumble), a heartbeat and a high
//               unease as dread rises, events (drips, creaks, knocks, whispers, scrapes, chimes, roars, metal) and an enemy (a breath,
//               claws, a growl, footsteps, a horde) that comes closer with dread and Threat.
//   Loops     - every partial of the bed has a whole number of cycles in Loop Length, the noise is a table of exactly that length, and
//               every slow movement and every drum and heartbeat has a whole number of cycles in it too, so the bed repeats exactly after
//               Loop Length. Events and enemies are drawn once every 10 ms from a hash of the tick: while you play, the tick number keeps
//               counting (they never repeat); in an export (`setExact`) it counts within the loop (they repeat exactly).
//   Tension   - each place has its own Dread; the Tension dial adds to it, combat takes it to the top. It builds at Tension Rise and eases
//               at Tension Fall. What dread does: the drone beats more, the air narrows, a heartbeat comes in, a high unease, the events thin
//               out, and the enemy comes close.
//   Combat    - the bed ducks, war drums (a pattern that fits the loop) and a harsher drone come in, the enemy attacks. Switching it off
//               starts the aftermath (enemies gone, tension falls).
//   Travel    - changing Location starts the new place and fades the old one out: Fade, Door (the old one shut off behind you, the new
//               one opens up from muffled), Stinger, Cut.
//   Pads      - eight one-shots (roar, slam, sting, rumble, scream, toll, whispers, shatter).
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
    constexpr int kVoices = 24;
    constexpr int kPadVoices = 14;
    constexpr double kMaxLoop = 40.0;

    struct KindDef
    {
        double drone, air, sub, choir;   // how much of each the kind has
        double airHz, airQ, wave, vowel; // where the wind sits, how narrow, how much it swells, which vowel
        double evMix[8];                 // how likely each event type is (drips, creaks, knocks, whispers, scrapes, chimes, roars, metal)
        double airRate;                  // cycles of the wind's swell per loop = airRate * Loop Length / 20
        double trim;                     // evens the kinds out (measured bed RMS, see tests)
    };
    inline const KindDef& kind (int k)
    {
        static const KindDef t[10] =
        {
            /* Cave     */ { 0.50, 0.45, 0.90, 0.00,  520.0, 0.8, 0.15, 0.2, { 5, 1, 2, 1, 2, 0.0, 0.3, 0.3 }, 3, 0.69 },
            /* Crypt    */ { 0.85, 0.20, 0.70, 0.55,  420.0, 1.0, 0.10, 0.7, { 1, 2, 2, 3, 2, 1.0, 0.2, 1.0 }, 2, 0.79 },
            /* Forest   */ { 0.15, 0.85, 0.20, 0.00, 2300.0, 0.7, 0.35, 0.5, { 0.5, 3, 1, 1.5, 0.5, 0.5, 0.3, 0.0 }, 5, 1.86 },
            /* Marsh    */ { 0.55, 0.60, 0.55, 0.10,  950.0, 0.9, 0.25, 0.4, { 4, 1.5, 1, 2, 1, 0.0, 0.5, 0.0 }, 3, 0.95 },
            /* Storm    */ { 0.20, 1.00, 0.70, 0.00, 1500.0, 0.8, 0.70, 0.5, { 0, 2, 0.5, 0.5, 0, 0.0, 1.0, 2.0 }, 6, 0.92 },
            /* Sea      */ { 0.20, 0.90, 0.80, 0.00,  700.0, 0.8, 1.00, 0.4, { 1, 3, 1, 0.5, 0.5, 1.0, 0.5, 0.5 }, 4, 0.86 },
            /* Ruins    */ { 0.45, 0.70, 0.35, 0.30, 1050.0, 2.8, 0.40, 0.6, { 1, 2, 2, 2, 2, 1.0, 0.4, 1.0 }, 3, 1.17 },
            /* Hall     */ { 0.65, 0.12, 0.45, 0.95,  600.0, 1.0, 0.10, 0.3, { 0.5, 1.5, 1.5, 2, 1, 2.0, 0.2, 1.0 }, 2, 1.28 },
            /* Void     */ { 1.00, 0.05, 1.00, 0.35,  300.0, 0.7, 0.20, 0.8, { 0, 0.5, 0.5, 2, 1, 1.0, 1.0, 0.0 }, 2, 0.57 },
            /* Mountain */ { 0.30, 0.90, 0.55, 0.00, 1900.0, 1.5, 0.45, 0.4, { 0.5, 1.5, 1, 0.5, 2, 0.5, 1.0, 0.5 }, 4, 0.94 },
        };
        return t[std::max (0, std::min (9, k))];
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
        }

        double targetDread (const Ctx& c) const
        {
            const float* P = c.prm + kGlobals + loc * kLP;
            const double base = P[lDread] * 0.01;
            double t = base + (1.0 - base) * c.tension;
            if (c.aftermath) t = std::min (t, 0.08);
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
            if (root == keyRoot && chord == keyChord && c.N == keyN) return;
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
            presence = smooth01 (0.18, 0.7, d) * (c.aftermath ? 0.0 : 1.0);
            if (c.combatOn) presence = 1.0;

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
                tgtAmp[i] = drone * 0.075 * cpAmp * roll * shape * breathe * lvl * (1.0 + 0.35 * cb);
            }
            for (int i = 0; i < nPart; ++i) damp[i] = (tgtAmp[i] - amp[i]) / 32.0;

            // sub, rumble, air, unease
            const double wt = P[lWeight] * 0.01 * kd.sub;
            subAT = wt * (0.16 + 0.12 * u) * lvl;
            rumAT = wt * 0.55 * (0.65 + 0.35 * lfo (c, 2, lfoPhase[1] )) * lvl * (0.7 + 0.5 * u);
            const double swell = 0.5 + 0.5 * lfo (c, std::max (1, (int) std::lround (kd.airRate * c.N / (20.0 * c.sr))), lfoPhase[2]);
            airAT = P[lAir] * 0.01 * kd.air * (1.0 - kd.wave * 0.75 + kd.wave * 0.75 * swell) * 0.42 * lvl * (1.0 - 0.35 * d);
            const double fc = kd.airHz * (1.0 + 0.4 * motion * lfo (c, 3, lfoPhase[3])) * (1.0 - 0.4 * d) * (1.0 - 0.45 * dark);
            svfF = 2.0 * std::sin (3.14159265358979 * std::min (0.2, fc / c.sr)); svfQ = 1.0 / kd.airQ;
            const double un = smooth01 (0.25, 1.0, d);
            uneaseAT = un * 0.03 * lvl;

            const double cut = 400.0 + 17600.0 * std::pow (1.0 - 0.96 * dark, 2.0);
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
            v->send = sp * (0.12 + 0.88 * std::min (1.0, std::sqrt (d01) * 1.4));
            const double az = (hash01 (seed, 77u) * 2.0 - 1.0) * 3.14159265358979 * (0.35 + 0.65 * c.width);
            c.spatial->placePan (v->pan, az, 0.0, std::sin (az) * (0.3 + 0.7 * c.width));
        }
        double P_space (const Ctx& c) const { return (c.prm + kGlobals + loc * kLP)[lSpace] * 0.01; }

        void eventTick (const Ctx& c, uint32_t key)
        {
            const float* P = c.prm + kGlobals + loc * kLP;
            const KindDef& kd = kind ((int) std::lround (P[lKind]));
            const double tickS = 0.01;
            const double d = dreadSm, cb = c.combat;
            // natural events: thinner with dread, nearly gone in combat, slow to return after it
            double rate = P[lEvRate] * (1.0 - 0.55 * d) * (1.0 - 0.9 * cb) * (c.aftermath ? 0.35 : 1.0);
            if (rate > 0.0 && hash01 (salt, key, 1u) < rate / 60.0 * tickS)
            {
                int ev = (int) std::lround (P[lEvKind]);
                const uint32_t sd = hashMix (salt, key, 2u);
                if (ev == 0)
                {
                    double tot = 0.0; for (int i = 0; i < 8; ++i) tot += kd.evMix[i];
                    double r = hash01 (sd, 3u) * std::max (1e-9, tot);
                    ev = 8; for (int i = 0; i < 8; ++i) { r -= kd.evMix[i]; if (r <= 0.0) { ev = i + 1; break; } }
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
                    default: spawn (c, vMetal,  sd, r.range (180.0, 700.0), 0, 0, r.range (0.2, 1.0), metres, lvl * 0.7); break;
                }
                ++evCount;
            }

            // the enemy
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
                    case 1:   // a breather
                        if (roll (5.0, 6u)) { spawn (c, vBreath, sd, r.range (700.0, 1100.0), r.range (0.3, 1.0), r.range (2.0, 3.4), 0, metres, lvl * 0.9); ++enCount; }
                        break;
                    case 2:   // claws
                        if (roll (16.0, 7u)) { spawn (c, vSkitter, sd, r.range (3000.0, 5200.0), (double) (6 + r.below (14)), 0, 0, metres, lvl * 0.7); ++enCount; }
                        break;
                    case 3:   // a growler
                        if (roll (7.0, 8u))
                        {
                            const bool big = cb > 0.5 || r.chance (0.25 + 0.5 * close);
                            spawn (c, vShout, sd, 0, big ? sk::Shout::Roar : sk::Shout::Grunt, r.range (1.3, 1.8), 0, metres, lvl * 0.9); ++enCount;
                        }
                        break;
                    case 4:   // a stalker: steps that come faster as it nears (a whole number of them in the loop), and a breath now and then
                        if (roll (3.0, 9u)) { spawn (c, vBreath, sd, r.range (500.0, 900.0), r.range (0.5, 1.0), r.range (2.2, 3.6), 0, metres, lvl * 0.8); ++enCount; }
                        break;
                    default:  // a horde
                        if (roll (14.0, 10u))
                        {
                            static const int ks[4] = { sk::Shout::Roar, sk::Shout::Howl, sk::Shout::Chant, sk::Shout::Moan };
                            spawn (c, vShout, sd, 0, ks[r.below (4)], r.range (1.0, 1.9), 0, metres * r.range (0.8, 1.3), lvl * 0.8); ++enCount;
                        }
                        if (roll (8.0, 11u)) { spawn (c, vSkitter, hashMix (sd, 1u), r.range (3000.0, 5200.0), (double) (6 + r.below (14)), 0, 0, metres, lvl * 0.6); ++enCount; }
                        break;
                }
                enAz = (float) ((hash01 (salt, key, 12u) * 2.0 - 1.0) * 3.14159265358979);
            }
        }

        // steps of a stalker and the heart and drums (all of them on the loop grid)
        void beatTick (const Ctx& c)
        {
            const float* P = c.prm + kGlobals + loc * kLP;
            const double cb = c.combat;
            // the heartbeat
            const double heart = smooth01 (0.32, 0.9, dreadSm) * (1.0 - cb);
            if (heart > 0.02)
            {
                const double bpm = 52.0 + 52.0 * dreadSm;
                const int M = std::max (2, (int) std::lround (bpm * (double) c.N / c.sr / 60.0));
                const int beat = (int) ((long long) pos * M / c.N);
                if (beat != lastBeat)
                {
                    lastBeat = beat;
                    const double per = (double) c.N / c.sr / (double) M;
                    const double lv = heart * 0.7 * sk::dbToLin (P[lLevel]) * std::max (0.2, P[lWeight] * 0.01 + 0.3);
                    spawn (c, vTom, hashMix (salt, (uint32_t) beat, 20u), 48.0, 0.8, 0.0, 0.45, 2.0, lv);
                    spawn (c, vTom, hashMix (salt, (uint32_t) beat, 21u), 42.0, 0.8, 0.0, 0.4, 2.0, lv * 0.7, per * 0.2);
                }
            }
            else lastBeat = -1;

            // the war drums
            if (cb > 0.02)
            {
                const int bars = std::max (1, (int) std::lround (c.bpm * (double) c.N / c.sr / 240.0));
                const int step = (int) ((long long) pos * bars * 8 / c.N);
                if (step != lastStep)
                {
                    lastStep = step;
                    static const double pat[8] = { 1.0, 0.0, 0.4, 0.0, 0.85, 0.45, 0.55, 0.3 };
                    const int s = step % 8, bar = step / 8;
                    double a = pat[s];
                    if (bar % 4 == 3 && s >= 4) a = 0.6 + 0.4 * (double) (s - 4) / 3.0;   // a fill every fourth bar
                    if (a > 0.0)
                    {
                        const double lv = a * cb * c.combatGain * 1.3;
                        const double f = 58.0 + 12.0 * (s == 5 || s == 6 ? 1.0 : 0.0) + 6.0 * hash01 (salt, (uint32_t) step, 22u);
                        spawn (c, vTom, hashMix (salt, (uint32_t) step, 23u), f, 1.3, 0.55, 0.5, 3.0, lv);
                        if (s == 0) spawn (c, vTom, hashMix (salt, (uint32_t) step, 24u), 38.0, 0.9, 0.0, 0.9, 3.0, lv * 0.8);
                    }
                }
            }
            else lastStep = -1;

            // a stalker's steps
            const int en = (int) std::lround (P[lEnemy]);
            if (en == 4 && presence > 0.08)
            {
                const double close = std::max (0.0, std::min (1.0, presence * (0.3 + 0.7 * c.threat) + 0.35 * cb));
                const double per = 1.15 - 0.6 * close;
                const int M = std::max (4, (int) std::lround ((double) c.N / c.sr / per));
                const int st = (int) ((long long) pos * M / c.N);
                if (st != lastStalk)
                {
                    lastStalk = st;
                    sk::Rng r; r.seed (hashMix (salt, (uint32_t) st, 30u));
                    const double dist01 = std::max (0.06, 0.95 - 0.88 * close);
                    const double metres = 1.0 + 39.0 * dist01 * dist01;
                    spawn (c, vStep, hashMix (salt, (uint32_t) st, 31u), r.range (55.0, 85.0), r.range (0.35, 0.8), 0, 0, metres,
                           sk::dbToLin (P[lEnLevel]) * (0.3 + 0.7 * smooth01 (0.08, 0.5, presence)) * 1.3);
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
            send += sd;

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
            int state = 0, evSeq = 0, enSeq = 0, padSeq = 0, lastPad = -1;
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
            wasCombat = false; nextPad = 0;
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
            fdn.set (1.4, 2.2, 5500.0, exact ? 0.0 : 1.0);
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
            int st = sCalm;
            const double d = a.dreadSm;
            if (ctx.combatOn || combatSm > 0.5) st = sCombat;
            else if (ctx.aftermath) st = sAftermath;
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

        void firePad (int i)
        {
            const uint32_t sd = hashMix (ctx.seed, 500u + (uint32_t) i, (uint32_t) ++padSeq);
            sk::Rng r; r.seed (sd);
            lastPad = i;
            switch (i)
            {
                case 0: padStart (vShout, sd, 0, sk::Shout::Roar, 1.7, 0, 16.0, 2.6, 0.0, 0.7); break;
                case 1: padStart (vKnock, sd, 52.0, 1, 0.5, 0.3, 4.0, 2.2, 0.0, 0.9); break;
                case 2: padStart (vSting, sd, r.range (80.0, 110.0), 0, 0, 0, 3.0, 0.6, 0.0, 0.6); break;
                case 3: padStart (vRumble, sd, 0, 0, 0, 0, 3.0, 0.8, 0.0, 0.3); break;
                case 4: padStart (vShout, sd, 0, sk::Shout::Scream, 1.1, 0, 26.0, 1.8, 0.0, 0.8); break;
                case 5: padStart (vChime, sd, 196.0, 0.35, 0, 1.0, 8.0, 0.9, 0.0, 0.8); break;
                case 6: for (int k = 0; k < 6; ++k) padStart (vWhisper, hashMix (sd, (uint32_t) k), r.uni(), r.range (3.0, 7.0), r.range (1.4, 2.8), 0, r.range (2.0, 9.0), 0.9, k * 0.22, 0.5); break;
                default: padStart (vShatter, sd, 0, 0, 0, 0, 5.0, 2.4, 0.0, 0.7); break;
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
        double combatSm = 0.0, xf = 1.0, travelLen = 5.0, aftermathLeft = 0.0;
        bool exact = false, dirty = true, started = false, travelActive = false, wasCombat = false, runOn = true;
        int padSeq = 0, lastPad = -1;
    };
}
