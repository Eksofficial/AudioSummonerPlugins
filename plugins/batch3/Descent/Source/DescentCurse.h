#pragma once

// Descent 2.0: the curses (plain C++, no JUCE).
//
// Every enemy curses your sound with a real effect: Boom, Mud, Harsh, Dull,
// Flat, Spiky, Narrow, Gated. CurseFx holds all eight, each with its own
// depth (0..1, smoothed), so a boss can stack them. They ride the beat:
// Harsh pulses on it, Boom swells, the Barbarian rages up in steps, the Rat
// Swarm scrabbles in grains. Theatrical variants per enemy: the Archer's
// volleys pan left to right, the King's surge is a sub drop. When the enemy
// dies the curses leave with a cleanse flourish.
//
// Also here: which curse each of the 24 enemies casts, their intent
// schedule (shown one bar ahead) and the bosses' phases.

#include "DescentEar.h"
#include <cstdint>
#include <string>

namespace dsc
{
    // Events from the game (Dsp::event (type, a, b, c)), posted by the editor.
    enum DspEvent
    {
        evAlive = 1,   // a: 1 a fight is on, 0 none. Send it every UI tick; without it for a second the curses leave
        evCurse,       // a: curse, b: depth 0..1, c: variant (CurseVariant)
        evIntent,      // a: next bar's curse mask, b: its multiplier, c: its move (echoed in the View)
        evInvoke,      // a: slot, b: strength (1, 2 = Perfect), c: length in beats
        evUnravel,     // a: slot, b: beats (the slot falls silent)
        evCleanse,     // the enemy died: curses wash out with a flourish
        evSurge,       // a: strength 1..3, lands on the next beat
        evStatus,      // a: your blood 0..1, b: the enemy's 0..1, c: Resolve pips (echoed in the View)
        evFightSeed,   // a: seed & 0xffff, b: seed >> 16 (the curse's own randomness for this fight)
        evFightEnd,    // curses off now (a fight left without a death: fled, died, sandbox)
    };

    enum CurseVariant { cvPlain = 0, cvVolley, cvScrabble, cvSurge, cvRage, kNumVariants };

    //==========================================================================
    class CurseFx
    {
    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            grain.init ((int) (0.25 * sr));
            depthC = 1.0 - std::exp (-1.0 / (0.04 * sr));
            gateCoef = 1.0 - std::exp (-1.0 / (0.0015 * sr));
            rmsE.set (sr, 0.3, 0.8);
            flatE.set (sr, 0.0001, 0.006);
            flatR.set (sr, 0.02, 0.06);
            flatL.set (sr, 0.008, 0.05);
            spkF.set (sr, 0.0001, 0.003); spkS.set (sr, 0.006, 0.08);
            reset();
        }
        void seed (uint32_t s) { rng.seed (s * 747796405u + 2891336453u); seedV = s; }
        void reset()
        {
            for (auto& d : depth) d = 0.0;
            for (auto& d : target) d = 0.0;
            for (auto& c : bq) for (auto& f : c) f.reset();
            grain.clear();
            gateG = 1.0; subPh = 0.0; subEnv = 0.0; surgePending = 0.0; surgeT = 1.0; flourish = 0.0; flourishT = 1.0;
            rmsE.v = flatE.v = flatR.v = flatL.v = spkF.v = spkS.v = 0.0;
            click = 0.0; clickCool = 0; ctl = 0; lastBar = -1; lastStep32 = -1; grainOff = 0.0; grainOn = false; ratOpen = true;
            pattern = 0xffff; releaseC = depthC;
            rng.seed (seedV * 747796405u + 2891336453u);
        }

        // the depth this curse moves to (0..1) and how it acts
        void setTarget (int c, double d, int v)
        {
            if (c < 0 || c >= kNumCurses) return;
            target[(size_t) c] = sk::clampd (d, 0.0, 1.0);
            if (v >= 0 && v < kNumVariants) variant[(size_t) c] = v;
            releaseC = depthC;
        }
        void allOff() { for (auto& t : target) t = 0.0; releaseC = depthC; }
        // the enemy dies: the curses wash out over a beat, with a flourish
        void cleanse() { for (auto& t : target) t = 0.0; flourish = 1.0; flourishT = 0.0; releaseC = -1.0; }
        // a surge lands on the next beat (strength 1..3)
        void surge (double strength) { surgePending = sk::clampd (strength, 0.0, 3.0); }
        void setScale (double s) { scale = sk::clampd (s, 0.0, 1.0); }

        double depthOf (int c) const { return depth[(size_t) c] * scale; }
        bool active() const
        {
            for (int c = 0; c < kNumCurses; ++c) if (depth[(size_t) c] > 1.0e-4 || target[(size_t) c] > 0.0) return true;
            return flourish > 1.0e-4 || subEnv > 1.0e-4;
        }

        //======================================================================
        // pos: song position in beats; beat: samples per beat
        inline void process (double& l, double& r, double pos, double beat)
        {
            const double beatPh = pos - std::floor (pos);
            const double stepPh = pos * 4.0 - std::floor (pos * 4.0);
            const int beatInBar = (int) std::floor (std::fmod (std::max (0.0, pos), 4.0));
            const long long bar = (long long) std::floor (pos / 4.0);
            const double relC = releaseC > 0.0 ? releaseC : 1.0 - std::exp (-1.0 / (0.35 * beat));
            for (int c = 0; c < kNumCurses; ++c)
            {
                const double t = target[(size_t) c];
                depth[(size_t) c] += (t - depth[(size_t) c]) * (t > depth[(size_t) c] ? depthC : relC);
                if (depth[(size_t) c] < 1.0e-5 && t <= 0.0) depth[(size_t) c] = 0.0;
            }
            const double inLev = std::sqrt (rmsE.process ((l * l + r * r) * 0.5));
            (void) inLev;
            const bool tick = (ctl++ & 31) == 0;

            // ---- Narrow: the stereo image collapses (hardest on the beat) ----
            if (const double D = depthOf (cNarrow); D > 0.0)
            {
                const double d = D * (0.8 + 0.2 * std::exp (-3.0 * beatPh));
                const double m = 0.5 * (l + r), s = 0.5 * (l - r) * (1.0 - 0.75 * d);
                l = m + s; r = m - s;
            }
            // ---- Dull: a lid on the top ----
            if (const double D = depthOf (cDull); D > 0.0)
            {
                if (tick)
                {
                    const double fc = 18000.0 * std::pow (0.8, D) * (1.0 + 0.12 * std::sin (sk::twoPi * (pos / 4.0)));
                    bq[0][0].lowpass (sr, fc, 0.6); bq[0][1] = bq[0][0];
                    bq[0][2].highShelf (sr, 4500.0, -5.0 * D);
                    copyCoef (0);
                }
                l = bq[0][2].process (bq[0][1].process (bq[0][0].process (l)));
                r = bq[1][2].process (bq[1][1].process (bq[1][0].process (r)));
            }
            else if (tick) resetIdle (0);
            // ---- Mud: a fog at 300 Hz, breathing with the bar ----
            if (const double D = depthOf (cMud); D > 0.0)
            {
                if (tick)
                {
                    const double d = D * (0.88 + 0.12 * std::sin (sk::twoPi * (pos / 4.0)));
                    bq[2][0].peaking (sr, 250.0, 0.7, 16.0 * d);
                    bq[2][1].peaking (sr, 1100.0, 0.8, -5.0 * d);
                    bq[2][2].lowShelf (sr, 60.0, -4.0 * d);
                    copyCoef (2);
                }
                l = bq[2][2].process (bq[2][1].process (bq[2][0].process (l)));
                r = bq[3][2].process (bq[3][1].process (bq[3][0].process (r)));
            }
            else if (tick) resetIdle (2);
            // ---- Boom: swollen sub, swelling on the beat; the King's surge is a sub drop ----
            if (const double D = depthOf (cBoom); D > 0.0 || subEnv > 1.0e-5)
            {
                if (tick)
                {
                    // it swells on the hits: most of the boom lands right on the beat
                    const double d = D * (0.1 + 0.9 * std::exp (-10.0 * beatPh)) + 0.4 * subEnv * scale;
                    bq[4][0].lowShelf (sr, 110.0, 12.0 * d);
                    bq[4][1].peaking (sr, 55.0, 1.0, 5.0 * d);
                    bq[4][2].bypass();
                    copyCoef (4);
                }
                l = bq[4][1].process (bq[4][0].process (l));
                r = bq[5][1].process (bq[5][0].process (r));
            }
            else if (tick) resetIdle (4);
            // the surge (any curse can carry one; the sub drop sits under Boom)
            if (surgePending > 0.0 && beatPh < 0.02 && surgeT >= 1.0) { surgeT = 0.0; surgeAmt = surgePending; surgePending = 0.0; subPh = 0.0; }
            if (surgeT < 1.0)
            {
                surgeT += 1.0 / beat;
                const double f = 110.0 * std::pow (32.0 / 110.0, std::min (1.0, surgeT));
                subPh += f / sr; if (subPh >= 1.0) subPh -= 1.0;
                subEnv = std::pow (std::max (0.0, 1.0 - surgeT), 1.5) * std::min (1.0, surgeAmt / 3.0 + 0.4);
                const double s = sk::sin01 (subPh) * subEnv * std::min (0.5, inLev * 2.5 + 0.02) * scale * (variant[cBoom] == cvSurge ? 1.0 : 0.6);
                l += s; r += s;
            }
            else subEnv = 0.0;
            // ---- Harsh: a piercing band, pulsing on the beat; the Archer's volleys fly left to right ----
            if (const double D = depthOf (cHarsh); D > 0.0)
            {
                if (tick) { bq[6][0].bandpass (sr, 4200.0, 1.4); bq[6][1].bandpass (sr, 4200.0, 1.4); copyCoef (6); }
                if (variant[cHarsh] == cvVolley)
                {
                    const double m = 0.5 * (l + r);
                    const double b = bq[6][1].process (bq[6][0].process (m));
                    const int st = (int) std::floor (beatPh * 4.0);
                    const double pulse = st < 3 ? 0.25 + 0.75 * std::exp (-stepPh * 6.0) : 0.25;   // three arrows a beat
                    const double k = 3.0 * D * pulse * (1.0 + 0.5 * surgeKick());
                    double gl, gr; sk::panGains (-0.9 + 1.8 * beatPh, gl, gr);
                    l += b * k * gl * 1.41; r += b * k * gr * 1.41;
                }
                else
                {
                    const double pulse = 0.35 + 0.65 * std::exp (-beatPh * 7.0);
                    const double k = 2.8 * D * pulse * (1.0 + 0.5 * surgeKick());
                    l += bq[6][1].process (bq[6][0].process (l)) * k;
                    r += bq[7][1].process (bq[7][0].process (r)) * k;
                }
            }
            else if (tick) resetIdle (6);
            // ---- Flat: squashed, lifeless ----
            if (const double D = depthOf (cFlat); D > 0.0)
            {
                // a leveller rides every 1/16 to the same loudness (the punch goes),
                // a fast limiter takes the peaks, a clip close to the RMS, then make-up
                const double pe = flatL.process ((l * l + r * r) * 0.5);
                const double gl = std::pow ((inLev * inLev + 1.0e-12) / (pe + 1.0e-12), 0.3 * D);
                const double glc = std::max (0.1, std::min (4.0, gl));
                l *= glc; r *= glc;
                const double e = flatE.process (std::max (std::abs (l), std::abs (r)));
                const double thr = std::max (1.0e-5, inLev * sk::dbToLin (6.0 - 9.0 * D));
                const double g = e > thr ? std::pow (thr / e, D) : 1.0;
                l *= g; r *= g;
                // then a clip just over what is left (its own fast RMS)
                const double post = std::sqrt (flatR.process ((l * l + r * r) * 0.5));
                const double ceil = std::max (1.0e-6, post * sk::dbToLin (1.0 + 11.0 * (1.0 - D)));
                l = ceil * std::tanh (l / ceil); r = ceil * std::tanh (r / ceil);
                const double mk = sk::dbToLin (6.0 * D);
                l *= mk; r *= mk;
            }
            // ---- Spiky: clicky overshoots (the Barbarian's rage climbs through the bar) ----
            if (const double D0 = depthOf (cSpiky); D0 > 0.0)
            {
                const double D = variant[cSpiky] == cvRage ? D0 * (0.45 + 0.2 * beatInBar) : D0;
                const double x = 0.5 * (std::abs (l) + std::abs (r));
                const double f = spkF.process (x), s = spkS.process (x);
                const double tr = std::max (0.0, f - 1.25 * s) / (s + 1.0e-5);
                const double g = 1.0 + std::min (4.0, 6.0 * D * tr);
                l *= g; r *= g;
                if (clickCool > 0) --clickCool;
                if (f > 2.0 * s && s > 1.0e-4 && clickCool == 0) { click = D * std::min (0.6, s * 5.0); clickCool = (int) (0.06 * sr); }
                if (click > 1.0e-6)
                {
                    const double n = rng.bip() * click;
                    l += n; r += n * 0.8;
                    click *= std::exp (-1.0 / (0.0007 * sr));
                }
            }
            // ---- Gated: chopped into holes on the 16ths (the Rat Swarm scrabbles in grains) ----
            if (const double D = depthOf (cGated); D > 0.0)
            {
                if (bar != lastBar)
                {
                    lastBar = bar;
                    // a new pattern each bar: never all open, never all shut
                    uint32_t p = 0;
                    for (int k = 0; k < 16; ++k) if (! rng.chance (0.35 + 0.25 * D)) p |= 1u << k;
                    if ((p & 0xffffu) == 0xffffu) p &= ~(1u << (1 + rng.below (15)));
                    if ((p & 0xffffu) == 0) p = 0x1111u;
                    pattern = p | 1u;   // the downbeat stays
                }
                const int st = (int) std::floor (std::fmod (std::max (0.0, pos), 4.0) * 4.0) & 15;
                const double shut = sk::dbToLin (-40.0 * D);   // the holes go deeper with the depth
                double want = (pattern >> st) & 1u ? (stepPh < 0.85 || D < 0.5 ? 1.0 : 0.5 + 0.5 * shut) : shut;
                grain.push (0.5 * (l + r));
                if (variant[cGated] == cvScrabble)
                {
                    const long long s32 = (long long) std::floor (pos * 8.0);
                    if (s32 != lastStep32)
                    {
                        lastStep32 = s32;
                        ratOpen = rng.chance (0.55);
                        grainOn = rng.chance (0.35);
                        grainOff = (0.01 + 0.05 * rng.uni()) * sr;
                    }
                    want = ratOpen ? want : shut;
                    if (grainOn)
                    {
                        const double gph = pos * 8.0 - std::floor (pos * 8.0);
                        const double gw = std::sin (sk::pi * gph);
                        const double gs = grain.read (grainOff) * gw * D * 0.9;
                        l = l * (1.0 - 0.5 * D) + gs; r = r * (1.0 - 0.5 * D) + gs * 0.9;
                    }
                }
                gateG += (want - gateG) * gateC();
                l *= gateG; r *= gateG;
            }
            else { gateG = 1.0; lastBar = -1; }

            // ---- the cleanse flourish: a rising shimmer as the curse lets go ----
            if (flourish > 1.0e-4)
            {
                flourishT += 1.0 / beat;
                if (tick) { bq[8][0].bandpass (sr, 600.0 * std::pow (15.0, std::min (1.0, flourishT / 0.75)), 3.0); copyCoef (8); }
                flourish = std::max (0.0, 1.0 - flourishT);
                const double m = 0.5 * (l + r);
                const double b = bq[8][0].process (m) * flourish * 1.2 * scale;
                double gl, gr; sk::panGains (std::sin (sk::twoPi * flourishT * 2.0) * 0.7, gl, gr);
                l += b * gl; r += b * gr;
            }
            if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.0; for (auto& c : bq) for (auto& f : c) f.reset(); }
        }

    private:
        inline double surgeKick() const { return surgeT < 1.0 ? std::max (0.0, 1.0 - surgeT) * surgeAmt : 0.0; }
        inline double gateC() const { return gateCoef; }
        void copyCoef (int k) { for (int i = 0; i < 3; ++i) { auto z1 = bq[(size_t) k + 1][(size_t) i].z1, z2 = bq[(size_t) k + 1][(size_t) i].z2; bq[(size_t) k + 1][(size_t) i] = bq[(size_t) k][(size_t) i]; bq[(size_t) k + 1][(size_t) i].z1 = z1; bq[(size_t) k + 1][(size_t) i].z2 = z2; } }
        void resetIdle (int k) { for (int i = 0; i < 3; ++i) { bq[(size_t) k][(size_t) i].reset(); bq[(size_t) k + 1][(size_t) i].reset(); } }

        double sr = 48000.0, gateCoef = 0.01, depthC = 0.001, releaseC = 0.001, scale = 1.0;
        std::array<double, kNumCurses> depth {}, target {};
        std::array<int, kNumCurses> variant {};
        // pairs of rows per effect (left, right): 0 dull, 2 mud, 4 boom, 6 harsh, 8 flourish
        std::array<std::array<sk::Biquad, 3>, 10> bq;
        sk::Ring grain;
        sk::Env rmsE, flatE, flatR, flatL, spkF, spkS;
        sk::Rng rng;
        uint32_t seedV = 1, pattern = 0xffff;
        double gateG = 1.0, subPh = 0.0, subEnv = 0.0, surgePending = 0.0, surgeT = 1.0, surgeAmt = 0.0, flourish = 0.0, flourishT = 1.0;
        double click = 0.0, grainOff = 0.0;
        int clickCool = 0, ctl = 0;
        long long lastBar = -1, lastStep32 = -1;
        bool grainOn = false, ratOpen = true;
    };

    //==========================================================================
    // The fight: intent moves (one per bar, shown a bar ahead)
    enum Move { mvCurse = 0, mvHeavy, mvHeal, mvRegrow, mvBless, mvEnrage, mvSurge, mvUnravel, mvPurge, mvApproach, kNumMoves };
    inline const char* const kMoveNames[kNumMoves] = { "curses", "curses hard", "heals", "regrows", "blesses you", "rages", "SURGES", "unravels a rite", "purges", "approaches" };
    inline float moveMul (int mv)
    {
        switch (mv) { case mvHeavy: case mvPurge: return 2.0f; case mvSurge: return 3.0f; case mvApproach: return 0.0f; default: return 1.0f; }
    }

    struct EnemyCurseDef
    {
        int phases;              // 1, or the boss's phase count (switching on its blood)
        uint8_t mask[9];         // curses per phase (bit c = curse c)
        int variant;             // CurseVariant
        const char* pattern;     // intent cycle, a letter per bar: c curse, C hard, h heal, g regrow,
                                 // b bless, e rage, s surge, u unravel, p purge
        bool neverMisses;        // its hits can't be parried
    };
    constexpr uint8_t B (int c) { return (uint8_t) (1u << c); }

    // The 24 enemies, in the order of game::kEnemies
    inline const EnemyCurseDef kEnemyCurses[24] =
    {
        // Act I: the Catacombs
        { 1, { B (cDull) },                         cvPlain,    "ccCc",  false },   // Goblin Cutpurse: steals the top
        { 1, { B (cHarsh) },                        cvVolley,   "cCcC",  false },   // Skeleton Archer: harsh volleys
        { 1, { B (cMud) },                          cvPlain,    "cchC",  false },   // Goblin Shaman: mud, heals (it comes back)
        { 1, { B (cGated) },                        cvScrabble, "cccC",  false },   // Bone Rat Swarm: a scrabble of holes
        { 1, { B (cSpiky) },                        cvPlain,    "cCcc",  false },   // Rattling Skeleton
        { 1, { (uint8_t) (B (cFlat) | B (cBoom)) }, cvPlain,    "cCcC",  false },   // Grave Knight
        { 1, { B (cSpiky) },                        cvRage,     "ceCe",  false },   // Goblin Warchief: enraging
        { 3, { B (cBoom), B (cMud), (uint8_t) (B (cBoom) | B (cMud)) }, cvSurge, "cCcs", false },   // The Goblin King
        // Act II: the Drowned Temple
        { 1, { B (cMud) },                          cvPlain,    "cCcc",  false },   // Drowned Ghoul
        { 1, { B (cNarrow) },                       cvPlain,    "ccCc",  false },   // Skeleton Mage
        { 1, { B (cGated) },                        cvPlain,    "cbcC",  false },   // Village Priest (+ blessing)
        { 1, { B (cFlat) },                         cvPlain,    "cCcc",  false },   // Squire
        { 1, { B (cBoom) },                         cvPlain,    "ccgC",  false },   // Bog Troll: regrows
        { 1, { B (cDull) },                         cvPlain,    "cbCc",  false },   // Paladin (+ blessings)
        { 1, { (uint8_t) (B (cNarrow) | B (cGated)) }, cvPlain, "cCeC",  false },   // Lich's Herald
        { 3, { B (cDull), B (cNarrow), B (cHarsh) }, cvPlain,   "cCcp",  false },   // The Inquisitor: harsh on a purge
        // Act III: the Hall of Heroes
        { 1, { B (cFlat) },                         cvPlain,    "cCcC",  false },   // Knight
        { 1, { B (cHarsh) },                        cvVolley,   "CcCc",  true  },   // Ranger: never misses
        { 1, { B (cFlat) },                         cvPlain,    "chcC",  false },   // Cleric: heals
        { 1, { B (cGated) },                        cvPlain,    "cbcC",  false },   // Bard (+ blessings)
        { 1, { B (cSpiky) },                        cvRage,     "eCeC",  false },   // Barbarian: enraging
        { 1, { (uint8_t) (B (cBoom) | B (cDull)) }, cvSurge,    "cCsc",  false },   // Champion
        { 1, { B (cNarrow) },                       cvPlain,    "cuCc",  false },   // Archmage: unravels a rite
        { 9, { B (cBoom), B (cMud), B (cHarsh), B (cDull), B (cFlat), B (cSpiky), B (cNarrow), B (cGated),
               (uint8_t) (B (cBoom) | B (cHarsh) | B (cNarrow) | B (cGated)) }, cvSurge, "cCcs", false },   // The Chosen One
    };

    struct Intent { int move = mvApproach; int mask = 0; float mul = 0.0f; };

    inline int moveFromLetter (char ch)
    {
        switch (ch) { case 'C': return mvHeavy; case 'h': return mvHeal; case 'g': return mvRegrow; case 'b': return mvBless; case 'e': return mvEnrage;
                      case 's': return mvSurge; case 'u': return mvUnravel; case 'p': return mvPurge; default: return mvCurse; }
    }

    // The enemy's move on fight bar 'bar' (bar 0 is the approach). Deterministic for a seed.
    inline Intent intentFor (int enemy, int phase, int bar, uint32_t seed)
    {
        Intent in;
        if (enemy < 0 || enemy >= 24) return in;
        const auto& d = kEnemyCurses[enemy];
        const int ph = std::max (0, std::min (d.phases - 1, phase));
        in.mask = d.mask[ph];
        if (bar <= 0) { in.move = mvApproach; in.mul = 0.0f; return in; }
        const int len = (int) std::char_traits<char>::length (d.pattern);
        const int off = (int) ((seed >> 7) % (uint32_t) std::max (1, len));
        in.move = moveFromLetter (d.pattern[(bar - 1 + off) % len]);
        // a boss on its last phase surges more often
        if (d.phases > 1 && ph == d.phases - 1 && in.move == mvCurse && (bar % 3) == 0) in.move = mvSurge;
        in.mul = moveMul (in.move);
        return in;
    }

    // How deep the curse goes for an intent (base: from act, tier and regrowth)
    inline double intentDepth (const Intent& in, double base)
    {
        if (in.move == mvApproach) return 0.0;
        return sk::clampd (base * (0.8 + 0.2 * in.mul), 0.0, 1.0);
    }

    inline int curseCount (int mask) { int n = 0; for (int c = 0; c < kNumCurses; ++c) if (mask & (1 << c)) ++n; return n; }
}
