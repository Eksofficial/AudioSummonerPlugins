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
            { "Skirmish at Dawn", { { pIntensity, 40 }, { pFront, 70 }, { pDensity, 35 }, { pDepth, 40 }, { pSteel, 75 }, { pArrows, 30 }, { pBlasts, 0 }, { pClamor, 20 }, { pRing, 40 }, { pSurge, 60 }, { pReverb, 30 }, { pDecay, 2.6f }, { pAir, 70 } } },
            { "Gate Battering", { { pIntensity, 80 }, { pFront, 30 }, { pDensity, 60 }, { pDepth, 25 }, { pWidth, 60 }, { pSteel, 60 }, { pArrows, 55 }, { pBlasts, 40 }, { pClamor, 60 }, { pRing, 30 }, { pSurge, 30 }, { pReverb, 40 }, { pDecay, 3 } } },
            { "Trebuchet Barrage", { { pIntensity, 70 }, { pFront, 250 }, { pDensity, 40 }, { pDepth, 120 }, { pSteel, 0 }, { pArrows, 10 }, { pBlasts, 100 }, { pClamor, 50 }, { pSurge, 55 }, { pReverb, 50 }, { pDecay, 4 }, { pAir, 85 }, { pLevel, 5 } } },
            { "Tournament Melee", { { pIntensity, 55 }, { pFront, 12 }, { pDensity, 40 }, { pDepth, 8 }, { pWidth, 55 }, { pSteel, 100 }, { pArrows, 0 }, { pBlasts, 0 }, { pClamor, 30 }, { pRing, 75 }, { pVariation, 55 }, { pSurge, 35 }, { pReverb, 18 } } },
            { "Ambush in the Forest", { { pIntensity, 65 }, { pFront, 20 }, { pDensity, 55 }, { pDepth, 50 }, { pWidth, 100 }, { pSteel, 80 }, { pArrows, 60 }, { pBlasts, 0 }, { pClamor, 20 }, { pRing, 35 }, { pVariation, 85 }, { pSurge, 75 }, { pReverb, 25 }, { pAir, 80 } } },
            { "Last Stand", { { pIntensity, 100 }, { pFront, 10 }, { pDensity, 95 }, { pDepth, 40 }, { pWidth, 100 }, { pSteel, 100 }, { pArrows, 50 }, { pBlasts, 25 }, { pClamor, 75 }, { pRing, 50 }, { pVariation, 90 }, { pSurge, 25 }, { pReverb, 30 } } },
            { "Boarding the Ship", { { pIntensity, 75 }, { pFront, 8 }, { pDensity, 65 }, { pDepth, 15 }, { pWidth, 70 }, { pSteel, 90 }, { pArrows, 35 }, { pBlasts, 15 }, { pClamor, 40 }, { pRing, 60 }, { pVariation, 70 }, { pSurge, 50 }, { pReverb, 12 }, { pDecay, 1 } } },
            { "Raid on the Village", { { pIntensity, 60 }, { pFront, 40 }, { pDensity, 45 }, { pDepth, 80 }, { pWidth, 100 }, { pSteel, 55 }, { pArrows, 40 }, { pBlasts, 30 }, { pClamor, 55 }, { pRing, 25 }, { pVariation, 95 }, { pSurge, 85 }, { pReverb, 25 } } },
            { "War in the Far Hills", { { pIntensity, 55 }, { pFront, 300 }, { pDensity, 60 }, { pDepth, 150 }, { pWidth, 100 }, { pSteel, 50 }, { pArrows, 30 }, { pBlasts, 60 }, { pClamor, 90 }, { pRing, 20 }, { pSurge, 65 }, { pReverb, 55 }, { pDecay, 5 }, { pAir, 95 }, { pLevel, 8 } } },
            { "Arena Gladiators", { { pIntensity, 70 }, { pFront, 18 }, { pDensity, 30 }, { pDepth, 5 }, { pWidth, 45 }, { pSteel, 100 }, { pArrows, 0 }, { pBlasts, 0 }, { pClamor, 65 }, { pRing, 55 }, { pVariation, 60 }, { pSurge, 40 }, { pReverb, 45 }, { pDecay, 2.8f } } },
        };
        return p;
    }

    // One line of help per parameter (hover tooltips).
    inline const char* help (int p)
    {
        switch (p)
        {
            case pIntensity: return "How fierce the battle is: rate, loudness and how close the fighting comes.";
            case pFront: return "How far away the front line is.";
            case pDensity: return "How many things happen at once.";
            case pDepth: return "How deep the battlefield is behind the front line.";
            case pWidth: return "How wide the battle spreads.";
            case pSteel: return "Amount of blade and shield clashes at the front line.";
            case pArrows: return "Arrow volleys whooshing in and landing around you.";
            case pBlasts: return "Siege fire far away: your hits slowed right down plus rumble, after their time of flight.";
            case pClamor: return "A distant wash and rumble of the battle beyond.";
            case pRing: return "Metallic ring on the steel clashes.";
            case pVariation: return "How much each hit is re-pitched, cut and changed so nothing repeats.";
            case pSurge: return "Slow random swells of the battle.";
            case pListen: return "Capture hits from your input into the Arsenal.";
            case pSensitivity: return "How easily an input hit is captured.";
            case pReverb: return "Amount of battlefield reverb.";
            case pDecay: return "Length of the battlefield reverb.";
            case pAir: return "How much distance dulls the highs.";
            case pLevel: return "Level of the battle.";
            case pDry: return "Your original sound mixed in.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
