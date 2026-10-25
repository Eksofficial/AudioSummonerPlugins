#pragma once

// Siegecraft parameter table and presets.

#include "SkParams.h"

namespace sgc
{
    enum ParamIndex
    {
        pIntensity, pFront, pDensity, pDepth, pWidth,
        pSteel, pArrows, pBlasts, pClamor, pRing,
        pVariation, pSurge, pListen, pSensitivity,
        pReverb, pDecay, pAir, pLevel, pDry, pCeiling,
        kNumParams
    };

    enum Command { cmdClearArsenal = 0, cmdStarterHits = 1 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("intensity",   "Intensity",        0.0f, 100.0f, 1.0f,  55.0f, 0, "%"),
        sk::cont ("front",       "Front Line",       5.0f, 300.0f, 1.0f,  60.0f, 0, "m", 60.0f),
        sk::cont ("density",     "Density",          0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("depth",       "Battle Depth",     0.0f, 150.0f, 1.0f,  40.0f, 0, "m"),
        sk::cont ("width",       "Width",            0.0f, 100.0f, 1.0f,  85.0f, 0, "%"),
        sk::cont ("steel",       "Steel",            0.0f, 100.0f, 1.0f,  80.0f, 0, "%"),
        sk::cont ("arrows",      "Arrows",           0.0f, 100.0f, 1.0f,  35.0f, 0, "%"),
        sk::cont ("blasts",      "Siege Fire",       0.0f, 100.0f, 1.0f,  20.0f, 0, "%"),
        sk::cont ("clamor",      "Distant Clamor",   0.0f, 100.0f, 1.0f,  30.0f, 0, "%"),
        sk::cont ("ring",        "Steel Ring",       0.0f, 100.0f, 1.0f,  40.0f, 0, "%"),
        sk::cont ("variation",   "Variation",        0.0f, 100.0f, 1.0f,  60.0f, 0, "%"),
        sk::cont ("surge",       "Surge",            0.0f, 100.0f, 1.0f,  45.0f, 0, "%"),
        sk::toggle ("listen",    "Capture Hits",     true),
        sk::cont ("sensitivity", "Hit Sensitivity",  0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("reverb",      "Reverb",           0.0f, 100.0f, 1.0f,  25.0f, 0, "%"),
        sk::cont ("decay",       "Reverb Decay",     0.3f,   6.0f, 0.1f,   2.2f, 1, "s", 1.6f),
        sk::cont ("air",         "Air Damping",      0.0f, 100.0f, 1.0f,  60.0f, 0, "%"),
        sk::cont ("level",       "Battle Level",   -24.0f,  12.0f, 0.1f,   0.0f, 1, "dB"),
        sk::cont ("dry",         "Dry",              0.0f, 100.0f, 1.0f,   0.0f, 0, "%"),
        sk::cont ("ceiling",     "Ceiling",        -12.0f,   0.0f, 0.1f,  -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Shield Wall Clash",  { { pIntensity, 70 }, { pFront, 25 }, { pDensity, 65 }, { pDepth, 20 }, { pSteel, 100 }, { pArrows, 15 },
                                      { pBlasts, 0 }, { pRing, 55 }, { pSurge, 40 }, { pClamor, 35 }, { pReverb, 20 } } },
            { "Distant Siege",      { { pIntensity, 45 }, { pFront, 220 }, { pDensity, 55 }, { pDepth, 90 }, { pSteel, 60 }, { pArrows, 25 },
                                      { pBlasts, 70 }, { pClamor, 70 }, { pSurge, 60 }, { pReverb, 45 }, { pDecay, 3.6f }, { pAir, 80 }, { pLevel, 6.0f } } },
            { "Arrow Storm",        { { pIntensity, 75 }, { pFront, 90 }, { pDensity, 70 }, { pSteel, 25 }, { pArrows, 100 }, { pBlasts, 5 },
                                      { pClamor, 25 }, { pRing, 20 }, { pSurge, 55 } } },
            { "Castle Breach",      { { pIntensity, 90 }, { pFront, 45 }, { pDensity, 80 }, { pDepth, 50 }, { pSteel, 85 }, { pArrows, 45 },
                                      { pBlasts, 60 }, { pClamor, 55 }, { pRing, 45 }, { pSurge, 35 }, { pReverb, 35 }, { pDecay, 2.8f } } },
            { "Cavalry Charge",     { { pIntensity, 85 }, { pFront, 15 }, { pDensity, 90 }, { pDepth, 35 }, { pWidth, 100 }, { pSteel, 90 },
                                      { pArrows, 10 }, { pBlasts, 0 }, { pVariation, 80 }, { pSurge, 20 }, { pClamor, 50 } } },
            { "Duel",               { { pIntensity, 60 }, { pFront, 6 }, { pDensity, 12 }, { pDepth, 2 }, { pWidth, 30 }, { pSteel, 100 }, { pArrows, 0 },
                                      { pBlasts, 0 }, { pClamor, 0 }, { pRing, 70 }, { pVariation, 45 }, { pSurge, 30 }, { pReverb, 15 } } },
            { "Aftermath",          { { pIntensity, 15 }, { pFront, 140 }, { pDensity, 12 }, { pDepth, 120 }, { pSteel, 70 }, { pArrows, 5 }, { pBlasts, 10 },
                                      { pClamor, 45 }, { pRing, 60 }, { pSurge, 70 }, { pReverb, 45 }, { pDecay, 4.0f }, { pLevel, 4.0f } } },
            { "Night Raid",         { { pIntensity, 50 }, { pFront, 35 }, { pDensity, 35 }, { pDepth, 60 }, { pSteel, 75 }, { pArrows, 50 }, { pBlasts, 15 },
                                      { pClamor, 15 }, { pRing, 35 }, { pVariation, 85 }, { pSurge, 80 }, { pReverb, 30 }, { pAir, 75 } } },
            { "Endless War",        { { pIntensity, 100 }, { pFront, 80 }, { pDensity, 100 }, { pDepth, 150 }, { pWidth, 100 }, { pSteel, 100 }, { pArrows, 70 },
                                      { pBlasts, 55 }, { pClamor, 80 }, { pRing, 40 }, { pVariation, 100 }, { pSurge, 50 }, { pReverb, 35 }, { pDecay, 3.0f } } },
            { "Siege Engines Only", { { pIntensity, 65 }, { pFront, 160 }, { pDensity, 30 }, { pDepth, 80 }, { pSteel, 0 }, { pArrows, 0 }, { pBlasts, 100 },
                                      { pClamor, 30 }, { pSurge, 60 }, { pReverb, 50 }, { pDecay, 4.5f } } },
        };
        return p;
    }
}
