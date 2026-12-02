#pragma once

// Mods and Switches (plain C++).
//
// Mods: eight slots, each "source moves target by amount". Sources belong to the hit (Velocity, Note, Random,
// Take, Combo) or run all the time (Beat, LFO 1, LFO 2, Input level). A one-shot reads them when it starts;
// a held sound (Gate, Loop) follows the running ones while it plays. A mod adds to what the parameter (and any
// RTPC route) already gives: amount is a share of the target's whole range, either way.
//
// Switches: two selectors (the Switch A / Switch B parameters, four states each), the way game middleware
// switches a footstep by surface. Each state holds up to eight overrides: "this parameter becomes this value".
// Any sound parameter can be overridden, generators and FX types included.
//
// Order for every hit: the sound -> switch overrides -> RTPC routes -> mods -> macros -> Era.
// Both are saved with the session (Dsp::saveExtra).

#include "ConjureRtpc.h"

namespace conjure
{
    //==========================================================================
    constexpr int kMods = 8;
    enum ModSource { mVelocity = 0, mNote, mRandom, mTake, mBeat, mCombo, mLfo1, mLfo2, mInput, mSourceCount };
    inline const char* const kModSources[] = { "Velocity", "Note", "Random", "Take", "Beat", "Combo", "LFO 1", "LFO 2", "Input" };
    static_assert (sizeof (kModSources) / sizeof (kModSources[0]) == mSourceCount, "kModSources out of step");

    struct Mod { int source = mVelocity; int target = -1; float amount = 0.5f; int curve = cLinear; };
    struct ModDef { int n = 0; Mod m[kMods]; };

    // Source values: 0..1, or -1..1 for the ones that swing both ways (Random, the LFOs).
    struct ModCtx { float s[mSourceCount] = {}; };

    inline bool isRunningSource (int s) { return s == mBeat || s == mLfo1 || s == mLfo2 || s == mInput; }

    inline void applyMods (const ModDef& d, const ModCtx& c, float* v)
    {
        for (int k = 0; k < d.n && k < kMods; ++k)
        {
            const Mod& m = d.m[k];
            if (m.source < 0 || m.source >= mSourceCount || ! isRouteTarget (m.target)) continue;
            const double x = c.s[m.source];
            const double sh = x < 0.0 ? -shape (-x, m.curve) : shape (x, m.curve);
            const auto& p = params()[m.target];
            const double y = v[m.target] + m.amount * sh * (p.hi - p.lo);
            v[m.target] = (float) std::max ((double) p.lo, std::min ((double) p.hi, y));
        }
    }

    // does any mod read a source that keeps moving?
    inline bool hasRunningMods (const ModDef& d)
    {
        for (int k = 0; k < d.n && k < kMods; ++k)
            if (isRunningSource (d.m[k].source) && isRouteTarget (d.m[k].target) && d.m[k].amount != 0.0f) return true;
        return false;
    }

    //==========================================================================
    constexpr int kSwitches = 2, kSwStates = 4, kSwOver = 8;
    enum SwitchSet { swCustom = 0, swSurface, swSize, swElement, swSetCount };
    inline const char* const kSwitchSets[] = { "Custom", "Surface", "Size", "Element" };
    inline const char* switchStateName (int set, int state)
    {
        static const char* n[swSetCount][kSwStates] = { { "1", "2", "3", "4" },
                                                        { "Grass", "Stone", "Wood", "Metal" },
                                                        { "Small", "Medium", "Large", "Huge" },
                                                        { "Fire", "Ice", "Lightning", "Poison" } };
        return n[set < 0 || set >= swSetCount ? 0 : set][state < 0 || state >= kSwStates ? 0 : state];
    }

    struct Override { int param = -1; float value = 0.0f; };
    struct SwitchDef
    {
        int set[kSwitches] = {};                         // which names the states carry (SwitchSet)
        Override o[kSwitches][kSwStates][kSwOver];
    };

    // What a switch may override: the sound (layers, FX, master, macros, Era, variation, gate, loop, choke).
    inline bool isSwitchTarget (int i)
    {
        if (i < 0 || i >= kNumParams) return false;
        if (i >= kGlobal) return true;
        switch (i)
        {
            case pWeight: case pSparkle: case pGrit: case pSize: case pDecay: case pMagic: case pEra:
            case pVPitch: case pVTime: case pVTone: case pVLevel: case pVSwap:
            case pGate: case pLoop: case pChoke:
            case pTilt: case pPunch: case pSpace: case pRoomSize: case pRoomDecay: case pDamp: case pWidth: case pOcclude: case pGain:
                return true;
            default: return false;
        }
    }

    inline void applySwitches (const SwitchDef& d, float* v)
    {
        for (int s = 0; s < kSwitches; ++s)
        {
            const int st = std::max (0, std::min (kSwStates - 1, (int) std::lround (v[pSwitchA + s])));
            for (const auto& o : d.o[s][st])
            {
                if (! isSwitchTarget (o.param)) continue;
                const auto& p = params()[o.param];
                v[o.param] = std::max (p.lo, std::min (p.hi, o.value));
            }
        }
    }

    inline bool switchUsed (const SwitchDef& d, int s)
    {
        for (int st = 0; st < kSwStates; ++st)
            for (const auto& o : d.o[s][st]) if (isSwitchTarget (o.param)) return true;
        return false;
    }

    // Ready-made states for a switch, worked out from the sound as it is now (`cur`): starting points to edit.
    inline void switchTemplate (int set, const float* cur, Override out[kSwStates][kSwOver])
    {
        for (int st = 0; st < kSwStates; ++st) for (int i = 0; i < kSwOver; ++i) out[st][i] = Override();
        int n[kSwStates] = {};
        auto add = [&] (int st, int param, float value)
        {
            if (n[st] >= kSwOver || ! isSwitchTarget (param)) return;
            const auto& p = params()[param];
            out[st][n[st]++] = { param, std::max (p.lo, std::min (p.hi, value)) };
        };
        auto lv = [&] (int layer, float atLeast) { return std::max (cur[pl (layer, lLevel)], atLeast); };
        const int fxT = pfx (1, 3, 0);       // the Body layer's last FX slot is the one a template uses
        switch (set)
        {
            case swSurface:
                add (0, pl (0, lGen), gBurst);  add (0, pl (0, lP1), 25);  add (0, pl (3, lGen), gFizz);   add (0, pl (3, lLevel), lv (3, 40));
                add (0, pl (1, lLevel), cur[pl (1, lLevel)] * 0.6f);       add (0, pTilt, cur[pTilt] + 3);
                add (1, pl (0, lGen), gClick);  add (1, pl (0, lP1), 70);  add (1, pl (3, lGen), gDust);   add (1, pl (3, lLevel), lv (3, 40));
                add (1, pPunch, cur[pPunch] + 20);
                add (2, pl (0, lGen), gThwack); add (2, pl (0, lPitch), -5); add (2, pl (3, lGen), gCrack);
                add (2, fxT, fxComb); add (2, fxT + 1, 45); add (2, fxT + 2, 55); add (2, fxT + 3, 60);
                add (3, pl (0, lGen), gClick);  add (3, pl (0, lP1), 95);  add (3, pl (2, lGen), gShimmer); add (3, pl (2, lLevel), lv (2, 35));
                add (3, fxT, fxRing); add (3, fxT + 1, 60); add (3, fxT + 3, 45); add (3, pTilt, cur[pTilt] - 3);
                break;
            case swSize:
                add (0, pSize, -50); add (0, pWeight, -35); add (0, pDecay, -20);
                add (2, pSize, 40);  add (2, pWeight, 35);
                add (3, pSize, 80);  add (3, pWeight, 65);  add (3, pDecay, 25); add (3, pSpace, cur[pSpace] + 15);
                break;
            case swElement:
                add (0, pl (3, lGen), gCrack);    add (0, pl (3, lLevel), lv (3, 45)); add (0, pl (2, lGen), gRumble); add (0, pl (2, lLevel), lv (2, 40));
                add (0, pGrit, std::max (cur[pGrit], 30.0f));
                add (1, pl (3, lGen), gSparkle);  add (1, pl (3, lLevel), lv (3, 45)); add (1, pl (2, lGen), gShimmer); add (1, pl (2, lLevel), lv (2, 40));
                add (1, pSparkle, 50); add (1, pTilt, cur[pTilt] - 2);
                add (2, pl (3, lGen), gElectric); add (2, pl (3, lLevel), lv (3, 45)); add (2, pl (0, lGen), gCrack);
                add (2, pGrit, std::max (cur[pGrit], 25.0f)); add (2, pPunch, cur[pPunch] + 20);
                add (3, pl (3, lGen), gBubbles);  add (3, pl (3, lLevel), lv (3, 45));
                add (3, fxT, fxChop); add (3, fxT + 1, 55); add (3, fxT + 2, 60); add (3, fxT + 3, 80); add (3, pMagic, 30);
                break;
            default: break;
        }
    }
}
