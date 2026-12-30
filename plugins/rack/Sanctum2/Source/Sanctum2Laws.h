#pragma once

// Sanctum 2: what a dial does to the card behind it. law() takes the card's own settings (as you left them) and turns them, as far
// as the dial says; the window calls the same function, so the knobs on the card stand where the engine has them. The first
// Sanctum's ranges are passed on purpose: at full a card must change the sound plainly (docs/SANCTUM2.md has the measurements).

#include "Sanctum2Params.h"

namespace snc
{
    // the helpers a dial brings beside its card
    struct Aux
    {
        double hg = 0, hf = 7000, pg = 0, pf = 3200, bg = 0, bf = 320, lg = 0, lf = 110; bool eq = false;   // an EQ after the card
        double attack = 0, sustain = 0; bool strike = false;    // a second Strike
        double clip = 0; bool shear = false;                    // a ceiling for what Punch throws up (dB)
        bool twice = false;                                     // the card once more, after itself
        double send = 0, dry = 1;                               // Apse: the room and the sound in front of it
        double spread = 0;                                      // Wings
        double push = 1;                                        // Absolve
    };

    // (a helper stays in on both sides of 0, neutral where it is not needed: a mover crosses 0 many times, and a filter let in late clicks)
    // x: -1..1. v: every parameter (kNumParams), changed in place
    inline Aux rawLaw (int card, float x, float* v)
    {
        Aux a;
        const float n = x < 0.0f ? -x : 0.0f, p = x > 0.0f ? x : 0.0f;   // how far below and above 0
        auto eq = [&a] (double hg, double pg, double bg, double lg) { a.eq = true; a.hg = hg; a.pg = pg; a.bg = bg; a.lg = lg; };
        switch (card)
        {
            // ---- Weight
            case mUndertow: v[unWeight] += 170.0f * x; v[unRoom] += 45.0f * p + 70.0f * n; a.eq = true; a.lg = -9.0 * n; a.lf = 140; break;
            case mGilding:  v[gdLowBoost] += 17.0f * p; v[gdHighAtten] += 5.0f * p; v[gdLowAtten] += 17.0f * n; v[gdHighBoost] += 4.0f * n; break;
            // ---- Bite
            case mLitany:   v[eqHg] += 10.0f * p - 18.0f * n; v[eqPg] += 15.0f * p - 13.0f * n; v[eqBg] += -12.0f * p + 5.0f * n; v[eqLg] += -6.0f * p + 4.0f * n; eq (-9 * n, -4 * n, 0, 0); break;
            case mVeil:     v[vlHp] *= std::pow (22.0f, p); v[vlDrive] += 130.0f * p; v[vlLp] *= std::pow (0.045f, n); break;
            case mHush:     v[hsAmt] += 90.0f * p + 170.0f * n; v[hsFreq] *= std::pow (0.62f, n);
                            if (p > 0) eq (10 * p, 16 * p, -10 * p, -5 * p); else eq (-9 * n, -7 * n, 0, 0); break;
            case mAbsolve:  v[abDepth] += 100.0f * n - 100.0f * p; a.push = 1.0 + 1.6 * (n + p); a.twice = true;
                            if (p > 0) eq (9 * p, 8 * p, -5 * p, -3 * p); else eq (-16 * n, -12 * n, 0, 3 * n); break;
            // ---- Punch
            case mStrike:   v[stAttack] += 130.0f * x; v[stSustain] += -130.0f * p + 120.0f * n; a.twice = true; a.shear = true; a.clip = 10 - 12 * std::min (1.0f, 8 * p); break;
            case mVigil:    v[vgThr] += 33.0f * std::sqrt (p); v[vgRange] += 70.0f * p; v[vgRel] -= 20.0f * p;
                            a.strike = true; a.attack = -130.0 * n; a.sustain = 130.0 * n; break;
            case mCovenant: v[cvThr] -= 34.0f * p; a.strike = true; a.attack = 70.0 * p - 130.0 * n; a.sustain = -55.0 * p + 130.0 * n;
                            v[cvThr] -= 14.0f * n; break;
            // ---- Dirt
            case mBrand:    v[brDrive] += 170.0f * p; v[brHunger] += 40.0f * p; v[brTone] += 15.0f * p; break;
            case mScroll:   v[scDrive] += 170.0f * p; v[scWow] += 150.0f * p; v[scFlutter] += 140.0f * p; v[scAge] += 130.0f * p; v[scHiss] += 60.0f * p; v[scBump] += 60.0f + 60.0f * p; break;
            case mShear:    v[srInput] += 24.0f * p; v[srCeil] -= 3.0f * p; v[srShatter] += 100.0f * p; break;
            // ---- Close
            case mShackle:  v[shSqueeze] += 150.0f * p; v[shStrain] += 110.0f * p; eq (5 * p, 3 * p, 0, 3 * p); break;
            case mFlagellant: v[flVow] -= 28.0f * p; v[flPenance] += 8.0f * p; eq (5 * p, 3 * p, 0, 3 * p); break;
            case mBinding:  v[cpThr] -= 40.0f * p; v[cpRatio] += 14.0f * p; eq (5 * p, 3 * p, 0, 3 * p); break;
            // ---- Space
            case mApse:     v[rvSize] += 60.0f * p; v[rvDecay] += 6.0f * p; a.send = 2.4 * p * (0.35 + 0.65 * p); a.dry = 1.0 - 0.7 * p * p; break;
            case mEchoes:   v[ecFb] += 55.0f * p; v[ecMix] += 100.0f * p; break;
            case mChoir:    v[chDepth] += 110.0f * p; v[chAge] += 60.0f * p; v[chMix] += 190.0f * p; a.twice = true; break;
            case mWings:    v[wgWidth] += 260.0f * p; v[wgFlap] += 20.0f * p; a.spread = 1.7 * p; break;
            case mPilgrim:  v[pgDistance] += 100.0f * p; v[pgAir] += 50.0f * p * 0.6f; break;
            default: break;
        }
        return a;
    }

    // how far a parameter may go once the dial is on top of the hand: its own range, or as far as the dial alone takes it
    struct Reach { float lo[kNumParams], hi[kNumParams]; };
    inline const Reach& reach()
    {
        static const Reach r = []
        {
            Reach q;
            for (int i = 0; i < kNumParams; ++i) { q.lo[i] = kParams[i].lo; q.hi[i] = kParams[i].hi; }
            for (int d = 0; d < kNumDials; ++d) for (int c : cardsOf (d)) for (float x : { -1.0f, 1.0f })
            {
                float v[kNumParams];
                for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
                rawLaw (c, x, v);
                for (int i = 0; i < kNumParams; ++i) { q.lo[i] = std::min (q.lo[i], v[i]); q.hi[i] = std::max (q.hi[i], v[i]); }
            }
            return q;
        }();
        return r;
    }
    inline Aux law (int card, float x, float* v)
    {
        const Aux a = rawLaw (card, x, v);
        const auto rg = moduleRange (card);
        const auto& r = reach();
        for (int i = rg.first; i <= rg.last && i >= 0; ++i) v[i] = std::clamp (v[i], r.lo[i], r.hi[i]);
        if (rg.twist >= 0) v[rg.twist] = std::clamp (v[rg.twist], r.lo[rg.twist], r.hi[rg.twist]);
        return a;
    }

    // has the hand moved this card away from where it does nothing? (its small slider and its kind of circuit do not count)
    inline bool handSet (int card, const float* v)
    {
        const auto rg = moduleRange (card);
        auto moved = [v] (int i) { const auto& k = kParams[i]; return k.kind == 0 && std::abs (v[i] - k.def) > (k.hi - k.lo) * 0.003f; };
        for (int i = rg.first + 1; i <= rg.last; ++i) if (i != smallParam (card) && moved (i)) return true;
        return rg.twist >= 0 && moved (rg.twist);
    }
}
