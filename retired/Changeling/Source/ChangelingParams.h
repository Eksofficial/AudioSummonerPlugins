#pragma once

// Changeling parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace chn
{
    enum ParamIndex
    {
        pMode,                                          // Roll / Cycle / Drift
        pAmount,                                        // macro: scales every range below
        pPitch, pTone, pLevel, pDecay, pStereo, pTiming, pAttack,   // how far each roll may go (+/-)
        pSens, pHold, pFloor,                           // the hit detector
        pNoRepeat, pCycle, pDrift,
        pLook,                                          // look-ahead (reported latency)
        pMix, pOutput,
        pSeed,
        pDelta,                                         // hear only what the plugin changes
        kNumParams
    };

    enum Command { cmdReset = 0 };
    enum Mode { mRoll = 0, mCycle = 1, mDrift = 2 };

    inline const char* const kModeNames[3] = { "Roll", "Cycle", "Drift" };
    inline const char* const kLookNames[6] = { "Off", "4 ms", "8 ms", "12 ms", "16 ms", "24 ms" };
    inline constexpr double kLookMs[6] = { 0.0, 4.0, 8.0, 12.0, 16.0, 24.0 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("mode",    "Mode",         kModeNames, 0),
        sk::cont ("amount",    "Amount",       0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont ("pitch",     "Pitch",        0.0f, 1200.0f, 1.0f, 350.0f, 0, "ct"),
        sk::cont ("tone",      "Tone",         0.0f, 12.0f, 0.1f, 6.0f, 1, "dB"),
        sk::cont ("level",     "Level",        0.0f, 12.0f, 0.1f, 4.0f, 1, "dB"),
        sk::cont ("decay",     "Decay",        0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont ("stereo",    "Stereo",       0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("timing",    "Timing",       0.0f, 12.0f, 0.1f, 4.0f, 1, "ms"),
        sk::cont ("attack",    "Attack",       0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont ("sens",      "Sensitivity",  0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("hold",      "Holdoff",      20.0f, 500.0f, 1.0f, 100.0f, 0, "ms", 120.0f),
        sk::cont ("floor",     "Floor",       -70.0f, -20.0f, 1.0f, -55.0f, 0, "dB"),
        sk::cont ("norepeat",  "No-repeat",    0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("cycle",     "Cycle Length", 2.0f, 16.0f, 1.0f, 4.0f, 0, ""),
        sk::cont ("drift",     "Drift Speed",  0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::choice ("look",    "Look-ahead",   kLookNames, 2),
        sk::cont ("mix",       "Mix",          0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("output",    "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("seed",      "Seed",         1.0f, 9999.0f, 1.0f, 1.0f, 0, ""),
        sk::toggle ("delta",   "Delta Solo", false),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Footsteps",     {} },
            { "Gunfire",       { { pPitch, 120 }, { pTone, 3 }, { pLevel, 2.5f }, { pDecay, 60 }, { pStereo, 15 }, { pTiming, 2 }, { pAttack, 10 }, { pSens, 65 }, { pHold, 60 } } },
            { "UI Clicks",     { { pPitch, 350 }, { pTone, 6 }, { pLevel, 2 }, { pDecay, 20 }, { pStereo, 10 }, { pTiming, 1 }, { pAttack, 15 }, { pSens, 60 }, { pHold, 40 }, { pFloor, -50 }, { pLook, 1 } } },
            { "Impacts",       { { pPitch, 220 }, { pTone, 5 }, { pLevel, 4 }, { pDecay, 70 }, { pStereo, 30 }, { pTiming, 4 }, { pAttack, 30 }, { pSens, 45 }, { pHold, 120 } } },
            { "Sword Hits",    { { pPitch, 300 }, { pTone, 7 }, { pLevel, 3 }, { pDecay, 55 }, { pStereo, 35 }, { pTiming, 3 }, { pAttack, 35 }, { pHold, 100 }, { pLook, 3 } } },
            { "Voice Barks",   { { pPitch, 100 }, { pTone, 3 }, { pLevel, 3 }, { pDecay, 20 }, { pStereo, 10 }, { pTiming, 1.5f }, { pAttack, 10 }, { pSens, 40 }, { pHold, 200 } } },
            { "Rapid Fire",    { { pPitch, 80 }, { pTone, 3 }, { pLevel, 2 }, { pDecay, 30 }, { pStereo, 12 }, { pTiming, 1 }, { pAttack, 10 }, { pSens, 70 }, { pHold, 25 }, { pNoRepeat, 85 }, { pLook, 3 } } },
            { "Subtle",        { { pAmount, 35 } } },
            { "Wild",          { { pAmount, 100 }, { pPitch, 600 }, { pTone, 10 }, { pLevel, 8 }, { pDecay, 80 }, { pStereo, 60 }, { pTiming, 8 }, { pAttack, 60 }, { pNoRepeat, 90 } } },
            { "Cycle 4",       { { pMode, mCycle }, { pCycle, 4 } } },
            { "Cycle 8",       { { pMode, mCycle }, { pCycle, 8 }, { pNoRepeat, 80 } } },
            { "Drift Only",    { { pMode, mDrift }, { pAmount, 50 }, { pPitch, 60 }, { pTone, 3 }, { pLevel, 1.5f }, { pStereo, 15 }, { pDrift, 35 } } },
            { "Slow Drift",    { { pMode, mDrift }, { pAmount, 60 }, { pPitch, 40 }, { pTone, 2.5f }, { pLevel, 1 }, { pStereo, 10 }, { pDrift, 12 } } },
            { "Zero Latency",  { { pLook, 0 }, { pTiming, 0 }, { pPitch, 150 } } },
            // creatures and vocals (1.7)
            { "Growl Variations",   { { pPitch, 180 }, { pTone, 5 }, { pLevel, 3.5f }, { pDecay, 50 }, { pStereo, 20 }, { pTiming, 3 }, { pAttack, 25 }, { pSens, 40 }, { pHold, 260 }, { pNoRepeat, 85 } } },
            { "Monster Roars",      { { pPitch, 140 }, { pTone, 6 }, { pLevel, 4 }, { pDecay, 65 }, { pStereo, 30 }, { pTiming, 5 }, { pAttack, 30 }, { pSens, 35 }, { pHold, 400 }, { pNoRepeat, 90 }, { pLook, 4 } } },
            { "Creature Snarls",    { { pPitch, 260 }, { pTone, 7 }, { pLevel, 3 }, { pDecay, 35 }, { pStereo, 25 }, { pTiming, 2 }, { pAttack, 15 }, { pSens, 50 }, { pHold, 180 }, { pNoRepeat, 80 } } },
            { "Hiss and Screech",   { { pPitch, 420 }, { pTone, 9 }, { pLevel, 3 }, { pDecay, 40 }, { pStereo, 35 }, { pTiming, 2.5f }, { pAttack, 20 }, { pSens, 45 }, { pHold, 220 } } },
            { "Zombie Moans",       { { pMode, mDrift }, { pAmount, 70 }, { pPitch, 160 }, { pTone, 4 }, { pLevel, 2 }, { pStereo, 25 }, { pDrift, 18 } } },
            { "Pain Grunts",        { { pPitch, 110 }, { pTone, 3 }, { pLevel, 3 }, { pDecay, 25 }, { pStereo, 8 }, { pTiming, 1.5f }, { pAttack, 12 }, { pSens, 45 }, { pHold, 220 }, { pNoRepeat, 85 } } },
            { "Efforts and Breaths", { { pPitch, 90 }, { pTone, 2.5f }, { pLevel, 2.5f }, { pDecay, 30 }, { pStereo, 10 }, { pTiming, 2 }, { pAttack, 20 }, { pSens, 35 }, { pHold, 300 }, { pFloor, -60 } } },
            { "Crowd Shouts",       { { pMode, mCycle }, { pCycle, 12 }, { pAmount, 90 }, { pPitch, 300 }, { pTone, 5 }, { pLevel, 4 }, { pStereo, 60 }, { pTiming, 6 }, { pNoRepeat, 90 }, { pHold, 150 } } },
            { "Laugh and Giggle",   { { pPitch, 380 }, { pTone, 6 }, { pLevel, 3 }, { pDecay, 30 }, { pStereo, 20 }, { pTiming, 4 }, { pAttack, 25 }, { pSens, 55 }, { pHold, 90 }, { pNoRepeat, 85 } } },
            { "Vocal Chops",        { { pPitch, 700 }, { pTone, 8 }, { pLevel, 4 }, { pDecay, 45 }, { pStereo, 30 }, { pTiming, 3 }, { pAttack, 40 }, { pSens, 60 }, { pHold, 70 }, { pNoRepeat, 90 }, { pLook, 3 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pMode:     return "Roll: every hit gets a fresh random roll. Cycle: round-robin through a few pre-rolled variants. Drift: no per-hit jumps, a slow wander of pitch, tone, level and stereo (for sustained sounds; needs at least 8 ms look-ahead).";
            case pAmount:   return "The macro: scales every range below at once. 0 passes the sound through unchanged, only delayed by the look-ahead. Drag the circle up and down.";
            case pPitch:    return "How far a roll may move the pitch, plus or minus, in cents (100 = a semitone). Upward shifts need look-ahead: with little of it they fade back to the true pitch early.";
            case pTone:     return "How far a roll may tilt the tone, plus or minus: brighter or duller hits.";
            case pLevel:    return "How far a roll may change the level, plus or minus.";
            case pDecay:    return "How much a roll may shorten or lengthen the hit's tail.";
            case pStereo:   return "How far a roll may move the hit left or right.";
            case pTiming:   return "How far a roll may shift the hit in time, plus or minus (the look-ahead gives it room to move earlier).";
            case pAttack:   return "How much a roll may soften the hit's attack.";
            case pSens:     return "How easily a hit is noticed: it listens for a jump above the sound's recent level, so quiet and loud hits both count.";
            case pHold:     return "After a hit, how long to ignore more (stops one hit from counting twice, or a ring-out from counting as a new hit).";
            case pFloor:    return "Sounds quieter than this are never counted as hits.";
            case pNoRepeat: return "A new roll must differ from the last two by at least this much (in the ranges you have set), so neighbouring hits never sound alike.";
            case pCycle:    return "Cycle mode: how many variants to go round.";
            case pDrift:    return "Drift mode: how fast the wander moves, slow to quick.";
            case pLook:     return "How far ahead the plugin hears. It is reported to the host as latency, and gives the roll time to land before the hit does. Off = no latency (then pitch-ups and early timing are limited).";
            case pMix:      return "Dry (delayed to line up) against the changed sound.";
            case pOutput:   return "Output level.";
            case pSeed:     return "The roll for hit N comes from Seed + N, so the same seed gives the same variations every render. The count restarts when playback starts or when you press RESET.";
            case pDelta:    return "Plays only what the plugin is changing: the changed sound minus the original, lined up in time.";
            default:        return "";
        }
    }
}
