#pragma once

// Incant parameter table and presets.

#include "SkParams.h"

namespace inc
{
    enum ParamIndex
    {
        pPower, pChargeTime, pRelease,
        pAbyss, pDeep, pFifth, pHigh,
        pGhost, pGhostOffset,
        pResonance, pResRing,
        pShimmer, pInterval, pTail,
        pCharacter, pWidth, pDry, pWet, pCeiling,
        pSync, pClose,
        kNumParams
    };

    inline const char* const kIntervals[] = { "Octave Up", "Fifth Up", "Twelfth Up", "Octave Down" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("power",       "Power",            0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("chargeTime",  "Charge Time",      0.2f,  10.0f, 0.1f,   2.5f, 1, "s", 2.0f),
        sk::cont ("release",     "Release",          0.2f,  10.0f, 0.1f,   1.5f, 1, "s", 2.0f),
        sk::cont ("abyss",       "Abyss (-2 oct)",   0.0f, 100.0f, 1.0f,   0.0f, 0, "%"),
        sk::cont ("deep",        "Deep (-1 oct)",    0.0f, 100.0f, 1.0f,  40.0f, 0, "%"),
        sk::cont ("fifth",       "Fifth",            0.0f, 100.0f, 1.0f,   0.0f, 0, "%"),
        sk::cont ("high",        "High (+1 oct)",    0.0f, 100.0f, 1.0f,  15.0f, 0, "%"),
        sk::cont ("ghost",       "Ghost",            0.0f, 100.0f, 1.0f,  35.0f, 0, "%"),
        sk::cont ("ghostOffset", "Ghost Offset",     5.0f,  80.0f, 0.5f,  28.0f, 1, "ms"),
        sk::cont ("resonance",   "Resonance",        0.0f, 100.0f, 1.0f,  25.0f, 0, "%"),
        sk::cont ("resRing",     "Resonance Ring",   0.0f, 100.0f, 1.0f,  60.0f, 0, "%"),
        sk::cont ("shimmer",     "Shimmer",          0.0f, 100.0f, 1.0f,  30.0f, 0, "%"),
        sk::choice ("interval",  "Shimmer Interval", kIntervals, 0),
        sk::cont ("tail",        "Tail",             0.5f,  15.0f, 0.1f,   4.0f, 1, "s", 4.0f),
        sk::cont ("character",   "Character",     -100.0f, 100.0f, 1.0f,   0.0f, 0, ""),
        sk::cont ("width",       "Width",            0.0f, 100.0f, 1.0f,  70.0f, 0, "%"),
        sk::cont ("dry",         "Dry",              0.0f, 100.0f, 1.0f,  85.0f, 0, "%"),
        sk::cont ("wet",         "Wet",              0.0f, 100.0f, 1.0f,  80.0f, 0, "%"),
        sk::cont ("ceiling",     "Ceiling",        -12.0f,   0.0f, 0.1f,  -1.0f, 1, "dB"),
        sk::cont ("sync",        "Sync",             0.0f, 100.0f, 1.0f,  80.0f, 0, "%"),
        sk::cont ("close",       "Closeness",        0.0f, 100.0f, 1.0f,  40.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Archmage",          { { pPower, 60 }, { pDeep, 45 }, { pHigh, 25 }, { pGhost, 40 }, { pResonance, 30 }, { pShimmer, 40 }, { pTail, 5.0f }, { pCharacter, 10 } } },
            { "Lich King",         { { pPower, 70 }, { pAbyss, 35 }, { pDeep, 60 }, { pHigh, 0 }, { pGhost, 55 }, { pGhostOffset, 45 }, { pResonance, 35 },
                                     { pShimmer, 20 }, { pInterval, 3 }, { pCharacter, -70 }, { pDry, 70 } } },
            { "Seraph",            { { pPower, 45 }, { pDeep, 10 }, { pFifth, 30 }, { pHigh, 55 }, { pGhost, 30 }, { pResonance, 20 }, { pShimmer, 65 },
                                     { pTail, 7.0f }, { pCharacter, 80 } } },
            { "Demon Tongue",      { { pPower, 85 }, { pChargeTime, 1.2f }, { pAbyss, 60 }, { pDeep, 70 }, { pHigh, 0 }, { pGhost, 25 }, { pResonance, 45 },
                                     { pResRing, 75 }, { pShimmer, 10 }, { pInterval, 3 }, { pCharacter, -100 }, { pDry, 55 } } },
            { "Oracle's Chorus",   { { pPower, 40 }, { pSync, 55 }, { pDeep, 35 }, { pFifth, 45 }, { pHigh, 35 }, { pGhost, 60 }, { pGhostOffset, 18 }, { pResonance, 15 },
                                     { pShimmer, 45 }, { pInterval, 1 }, { pTail, 6.0f }, { pCharacter, 30 }, { pWidth, 100 } } },
            { "Storm Caller",      { { pPower, 100 }, { pChargeTime, 4.0f }, { pRelease, 3.0f }, { pDeep, 50 }, { pHigh, 30 }, { pGhost, 30 },
                                     { pResonance, 40 }, { pShimmer, 50 }, { pInterval, 2 }, { pTail, 8.0f }, { pCharacter, 20 } } },
            { "Whispering Wraith", { { pPower, 30 }, { pClose, 90 }, { pSync, 55 }, { pDeep, 0 }, { pHigh, 20 }, { pGhost, 100 }, { pGhostOffset, 60 }, { pResonance, 0 }, { pShimmer, 35 },
                                     { pTail, 9.0f }, { pCharacter, 40 }, { pDry, 40 }, { pWet, 100 } } },
            { "Runic Chant",       { { pPower, 55 }, { pAbyss, 20 }, { pDeep, 55 }, { pFifth, 35 }, { pGhost, 20 }, { pResonance, 70 }, { pResRing, 85 },
                                     { pShimmer, 25 }, { pTail, 5.0f }, { pCharacter, -20 } } },
            { "Possessed",         { { pPower, 75 }, { pSync, 35 }, { pClose, 75 }, { pAbyss, 50 }, { pDeep, 20 }, { pHigh, 40 }, { pGhost, 70 }, { pGhostOffset, 12 }, { pResonance, 50 },
                                     { pResRing, 90 }, { pShimmer, 15 }, { pCharacter, -40 }, { pDry, 50 } } },
            { "Celestial Choir",   { { pPower, 35 }, { pSync, 60 }, { pClose, 15 }, { pDeep, 25 }, { pFifth, 50 }, { pHigh, 60 }, { pGhost, 45 }, { pResonance, 25 }, { pShimmer, 85 },
                                     { pTail, 12.0f }, { pCharacter, 60 }, { pWidth, 100 }, { pDry, 60 } } },
            { "Subtle Enchantment", { { pPower, 20 }, { pDeep, 20 }, { pHigh, 10 }, { pGhost, 20 }, { pResonance, 10 }, { pShimmer, 20 }, { pTail, 3.0f },
                                     { pDry, 100 }, { pWet, 50 } } },
        };
        return p;
    }
}
