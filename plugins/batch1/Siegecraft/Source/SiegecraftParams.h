#pragma once

// Siegecraft parameter table and presets.

#include "SkParams.h"

namespace sgc
{
    enum ParamIndex
    {
        pFury, pSwell, pSpread, pFlow, pWaveLen,
        pJourney, pRoute, pReach, pWalk, pTide, pEbb,
        pWall, pWallDist, pWallBear,
        pArchers, pArchDist, pArchBear,
        pCavalry, pCavDist, pCavBear,
        pSiege, pSiegeDist, pSiegeBear,
        pMurmur, pRoar, pDrums, pHorns, pDrumSync,
        pPitchSpread, pVariation,
        pReverb, pDecay, pLevel, pDry, pCeiling,
        pFromInput,
        pHaze, pEcho,
        pFar,
        pInside,
        pFollow,
        kNumParams
    };


    // Your sounds: the engine's memory slots are grouped into banks. Nothing is generated:
    // a bank with no sounds in it is silent.
    // (No voices: Siegecraft is for foley and ambience. The last bank is the ambience: wind, field tone, distant crowd walla.)
    enum Bank { bSteel = 0, bFlight, bImpact, bHoof, bSiege, bDrum, bHorn, bCrowd, bDebris, bGate, kBanks };   // 2.16.0: the last two are for Inside Walls
    inline constexpr int kBankFirst[kBanks] = { 0, 4, 6, 8, 10, 12, 15, 17, 22, 25 };   // (new banks go at the end: a session keeps its sounds by tile)
    inline constexpr int kBankCount[kBanks] = { 4, 2, 2, 2, 2, 3, 2, 5, 3, 2 };
    inline const char* const kBankNames[kBanks] = { "Steel", "Flight", "Impacts", "Hooves", "Siege", "Drums", "Horns", "Ambience", "Debris", "Gate" };
    inline constexpr int kSlots = 27;
    inline constexpr double kSlotSeconds = 8.0;   // 2.9.0: 8 s (was 3): an ambience bed needs room; a hit plays only its start
    // the premix: how loud each bank's sounds play (K-weighted dB at unit peak, see SkSlotPrep.h): the ambience sits well under a hit
    inline constexpr float kBankTargetDb[kBanks] = { -12.0f, -20.0f, -16.0f, -19.0f, -15.0f, -16.0f, -18.0f, -26.0f, -18.0f, -15.0f };

    // Journey: you walk a route through the battlefield. Advance: straight ahead
    // through the lines. Flank: an arc round the side, looking at the fight.
    inline const char* const kRoutes[] = { "Advance", "Flank Left", "Flank Right" };

    // Battle Flow. Endless: Fury and Swell, as before. Waves: the battle has an arc of
    // Wave Length that repeats: muster (drums, horns), clash, melee, falter, lull.
    inline const char* const kFlows[] = { "Endless", "Waves" };
    enum Phase { phMuster = 0, phClash = 1, phMelee = 2, phFalter = 3, phLull = 4 };
    inline const char* const kPhaseNames[] = { "MUSTER", "CLASH", "MELEE", "FALTER", "LULL" };

    // the four regiments, in parameter order
    enum Unit { uWall = 0, uArchers = 1, uCavalry = 2, uSiege = 3, kUnits = 4 };
    inline constexpr int unitLevel (int u) { return pWall + 3 * u; }
    inline constexpr int unitDist  (int u) { return pWall + 3 * u + 1; }
    inline constexpr int unitBear  (int u) { return pWall + 3 * u + 2; }

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("fury",        "Fury",             0.0f, 100.0f, 1.0f,  55.0f, 0, "%"),
        sk::cont ("swell",       "Swell",            0.0f, 100.0f, 1.0f,  45.0f, 0, "%"),
        sk::cont ("spread",      "Spread",           0.0f, 100.0f, 1.0f,  40.0f, 0, "%"),
        sk::choice ("flow",      "Battle Flow",      kFlows, 1),
        sk::cont ("waveLen",     "Wave Length",     20.0f, 240.0f, 1.0f,  75.0f, 0, "s", 70.0f),
        sk::cont ("journey",     "Journey",          0.0f, 100.0f, 1.0f,   0.0f, 0, "%"),
        sk::choice ("route",     "Route",            kRoutes, 0),
        sk::cont ("reach",       "Route Length",    20.0f, 300.0f, 1.0f, 150.0f, 0, "m", 120.0f),
        sk::cont ("walk",        "Walk Time",        0.0f, 120.0f, 1.0f,   0.0f, 0, "s"),
        sk::cont ("tide",        "Tide",          -100.0f, 100.0f, 1.0f,   0.0f, 0, "%"),
        sk::cont ("ebb",         "Ebb",     0.0f, 100.0f, 1.0f,  35.0f, 0, "%"),
        sk::cont ("wall",        "Shield Wall",      0.0f, 100.0f, 1.0f,  80.0f, 0, "%"),
        sk::cont ("wallDist",    "Wall Distance",    5.0f, 300.0f, 1.0f,  60.0f, 0, "m", 60.0f),
        sk::cont ("wallBear",    "Wall Bearing",  -180.0f, 180.0f, 1.0f,   0.0f, 0, "deg"),
        sk::cont ("archers",     "Archers",          0.0f, 100.0f, 1.0f,  35.0f, 0, "%"),
        sk::cont ("archDist",    "Archer Distance",  5.0f, 300.0f, 1.0f, 140.0f, 0, "m", 60.0f),
        sk::cont ("archBear",    "Archer Bearing", -180.0f, 180.0f, 1.0f,  0.0f, 0, "deg"),
        sk::cont ("cavalry",     "Cavalry",          0.0f, 100.0f, 1.0f,  20.0f, 0, "%"),
        sk::cont ("cavDist",     "Cavalry Distance", 5.0f, 300.0f, 1.0f,  90.0f, 0, "m", 60.0f),
        sk::cont ("cavBear",     "Cavalry Bearing", -180.0f, 180.0f, 1.0f, -50.0f, 0, "deg"),
        sk::cont ("siege",       "Siege",    0.0f, 100.0f, 1.0f,  20.0f, 0, "%"),
        sk::cont ("siegeDist",   "Siege Distance",   5.0f, 300.0f, 1.0f, 200.0f, 0, "m", 60.0f),
        sk::cont ("siegeBear",   "Siege Bearing",  -180.0f, 180.0f, 1.0f, 30.0f, 0, "deg"),
        sk::cont ("murmur",      "Murmur",           0.0f, 100.0f, 1.0f,  30.0f, 0, "%"),
        sk::cont ("roar",        "Army Roar",        0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("drums",       "Drums",        0.0f, 100.0f, 1.0f,  45.0f, 0, "%"),
        sk::cont ("horns",       "Horns",        0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::toggle ("drumSync",  "Drums on Tempo",   false),
        sk::cont ("pitchSpread", "Pitch Spread",     0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("variation",   "Variation",        0.0f, 100.0f, 1.0f,  60.0f, 0, "%"),
        sk::cont ("reverb",      "Reverb",           0.0f, 100.0f, 1.0f,  25.0f, 0, "%"),
        sk::cont ("decay",       "Decay",     0.3f,   6.0f, 0.1f,   2.2f, 1, "s", 1.6f),
        sk::cont ("level",       "Battle Level",   -24.0f,  12.0f, 0.1f,   4.0f, 1, "dB"),
        sk::cont ("dry",         "Dry",              0.0f, 100.0f, 1.0f,   0.0f, 0, "%"),
        sk::cont ("ceiling",     "Ceiling",        -12.0f,   0.0f, 0.1f,  -1.0f, 1, "dB"),
        sk::toggle ("fromInput", "Build From Input", true),
        sk::cont ("haze",        "Haze",    0.0f, 100.0f, 1.0f,  80.0f, 0, "%"),
        sk::cont ("echo",        "Distant Echo",     0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("farBattle",   "Far Battle",       0.0f, 100.0f, 1.0f,  45.0f, 0, "%"),
        sk::cont ("insideWalls", "Inside Walls",     0.0f, 100.0f, 1.0f,   0.0f, 0, "%"),
        sk::toggle ("followTransport", "Follow Timeline", true),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Shield Wall Clash",  {  { pHaze, 45 },{ pFury, 70 }, { pSpread, 30 }, { pWall, 100 }, { pWallDist, 25 }, { pArchers, 15 }, { pArchDist, 90 }, { pCavalry, 0 }, { pSiege, 0 }, { pReverb, 20 }, { pSwell, 55 }, { pPitchSpread, 35 }, { pVariation, 45 }, { pMurmur, 15 }, { pEcho, 25 }, { pArchBear, -20 }, { pWallBear, 10 } } },
            { "Distant Siege",      { { pFar, 60 },  { pHaze, 90 }, { pMurmur, 40 },{ pFury, 45 }, { pSpread, 60 }, { pWall, 55 }, { pWallDist, 190 }, { pArchers, 25 }, { pArchDist, 230 }, { pCavalry, 0 },
                                      { pSiege, 75 }, { pSiegeDist, 240 }, { pReverb, 45 }, { pDecay, 3.6f }, { pLevel, 6.0f }, { pSwell, 40 }, { pPitchSpread, 50 }, { pVariation, 60 }, { pEcho, 45 }, { pArchBear, 30 }, { pWallBear, -10 } } },
            { "Arrow Storm",        { { pFury, 75 }, { pSpread, 50 }, { pWall, 25 }, { pWallDist, 70 }, { pArchers, 100 }, { pArchDist, 110 }, { pCavalry, 0 }, { pSiege, 5 }, { pSwell, 60 }, { pPitchSpread, 45 }, { pVariation, 55 }, { pMurmur, 15 }, { pHaze, 45 }, { pEcho, 30 }, { pArchBear, -35 }, { pWallBear, 20 } } },
            { "Castle Breach",      { { pFar, 55 }, { pFury, 90 }, { pSpread, 45 }, { pWall, 85 }, { pWallDist, 45 }, { pArchers, 45 }, { pArchDist, 120 }, { pCavalry, 10 },
                                      { pSiege, 65 }, { pSiegeDist, 150 }, { pSiegeBear, -20 }, { pReverb, 35 }, { pDecay, 2.8f }, { pLevel, 3 }, { pSwell, 65 }, { pPitchSpread, 40 }, { pVariation, 50 }, { pMurmur, 15 }, { pHaze, 40 }, { pEcho, 40 }, { pArchBear, 10 }, { pWallBear, 0 } } },
            { "Cavalry Charge",     { { pFury, 85 }, { pSpread, 70 }, { pWall, 40 }, { pWallDist, 30 }, { pArchers, 10 }, { pCavalry, 100 }, { pCavDist, 70 }, { pCavBear, 0 }, { pSiege, 0 }, { pSwell, 60 }, { pPitchSpread, 55 }, { pVariation, 65 }, { pMurmur, 15 }, { pHaze, 35 }, { pEcho, 30 }, { pArchBear, 15 }, { pWallBear, 10 } } },
            { "Duel",               { { pFar, 0 },  { pHaze, 30 }, { pMurmur, 10 },{ pFlow, 0 }, { pRoar, 0 }, { pDrums, 0 }, { pHorns, 0 }, { pFury, 55 }, { pSpread, 10 }, { pWall, 40 }, { pWallDist, 6 }, { pArchers, 0 }, { pCavalry, 0 }, { pSiege, 0 }, { pReverb, 15 }, { pEcho, 10 }, { pSwell, 50 }, { pPitchSpread, 25 }, { pVariation, 35 }, { pWallBear, -10 } } },
            { "Aftermath",          { { pFar, 20 },  { pMurmur, 55 }, { pHaze, 85 },{ pFlow, 0 }, { pRoar, 15 }, { pDrums, 0 }, { pHorns, 15 }, { pFury, 15 }, { pSpread, 80 }, { pWall, 25 }, { pWallDist, 140 }, { pArchers, 5 }, { pCavalry, 0 }, { pSiege, 10 },
                                      { pSiegeDist, 260 }, { pReverb, 45 }, { pDecay, 4.0f }, { pLevel, 10.0f }, { pSwell, 30 }, { pPitchSpread, 60 }, { pVariation, 70 }, { pEcho, 45 }, { pArchBear, 30 }, { pWallBear, 20 } } },
            { "Night Raid",         { { pFar, 20 }, { pDrums, 0 }, { pHorns, 25 }, { pRoar, 30 }, { pFury, 50 }, { pSwell, 80 }, { pSpread, 60 }, { pWall, 60 }, { pWallDist, 35 }, { pArchers, 50 }, { pArchDist, 100 }, { pCavalry, 15 },
                                      { pCavBear, 80 }, { pSiege, 10 }, { pReverb, 30 }, { pPitchSpread, 50 }, { pVariation, 60 }, { pMurmur, 25 }, { pHaze, 35 }, { pEcho, 35 }, { pArchBear, -35 }, { pWallBear, 0 } } },
            { "Endless War",        { { pFar, 65 }, { pFlow, 0 }, { pRoar, 70 }, { pDrums, 60 }, { pFury, 100 }, { pSpread, 90 }, { pWall, 100 }, { pWallDist, 80 }, { pArchers, 70 }, { pArchDist, 160 }, { pCavalry, 55 },
                                      { pCavDist, 120 }, { pSiege, 55 }, { pReverb, 35 }, { pDecay, 3.0f }, { pLevel, 1 }, { pSwell, 70 }, { pPitchSpread, 65 }, { pVariation, 75 }, { pMurmur, 15 }, { pHaze, 45 }, { pEcho, 40 }, { pArchBear, 10 }, { pWallBear, 10 } } },
            { "Siege Engines Only", { { pFar, 0 }, { pRoar, 20 }, { pDrums, 20 }, { pFury, 65 }, { pSpread, 60 }, { pWall, 0 }, { pArchers, 0 }, { pCavalry, 0 }, { pSiege, 100 }, { pSiegeDist, 160 }, { pReverb, 50 }, { pDecay, 4.5f }, { pSwell, 50 }, { pPitchSpread, 50 }, { pVariation, 60 }, { pMurmur, 15 }, { pHaze, 40 }, { pEcho, 50 } } },
            { "Skirmish at Dawn",   { { pFury, 40 }, { pSpread, 50 }, { pWall, 70 }, { pWallDist, 70 }, { pArchers, 30 }, { pCavalry, 15 }, { pSiege, 0 }, { pReverb, 30 }, { pDecay, 2.6f }, { pSwell, 40 }, { pPitchSpread, 45 }, { pVariation, 55 }, { pMurmur, 25 }, { pHaze, 45 }, { pEcho, 35 }, { pArchBear, -20 }, { pWallBear, 20 } } },
            { "Gate Battering",     { { pInside, 70 }, { pFury, 80 }, { pSpread, 30 }, { pWall, 60 }, { pWallDist, 30 }, { pArchers, 55 }, { pArchDist, 80 }, { pCavalry, 0 },
                                      { pSiege, 45 }, { pSiegeDist, 90 }, { pReverb, 40 }, { pDecay, 3 }, { pSwell, 60 }, { pPitchSpread, 35 }, { pVariation, 45 }, { pMurmur, 15 }, { pHaze, 35 }, { pEcho, 40 }, { pArchBear, 30 }, { pWallBear, 0 } } },
            { "Trebuchet Barrage",  { { pFury, 70 }, { pSpread, 45 }, { pWall, 0 }, { pArchers, 10 }, { pCavalry, 0 }, { pSiege, 100 }, { pSiegeDist, 250 },
                                      { pReverb, 50 }, { pDecay, 4 }, { pLevel, 4 }, { pSwell, 55 }, { pPitchSpread, 40 }, { pVariation, 50 }, { pMurmur, 15 }, { pHaze, 40 }, { pEcho, 50 }, { pArchBear, -35 } } },
            { "Tournament Melee",   { { pFar, 10 }, { pFlow, 0 }, { pRoar, 75 }, { pDrums, 30 }, { pHorns, 60 }, { pFury, 55 }, { pSpread, 35 }, { pWall, 100 }, { pWallDist, 12 }, { pArchers, 0 }, { pCavalry, 20 }, { pCavDist, 25 }, { pSiege, 0 }, { pReverb, 18 }, { pEcho, 20 }, { pSwell, 50 }, { pPitchSpread, 40 }, { pVariation, 50 }, { pMurmur, 25 }, { pHaze, 30 }, { pWallBear, -10 } } },
            { "Ambush in the Forest", {  { pMurmur, 45 }, { pHaze, 60 },{ pFlow, 0 }, { pDrums, 0 }, { pHorns, 70 }, { pRoar, 35 }, { pFury, 65 }, { pSwell, 75 }, { pSpread, 100 }, { pWall, 80 }, { pWallDist, 20 }, { pWallBear, -40 }, { pArchers, 60 }, { pArchDist, 60 },
                                      { pArchBear, 50 }, { pCavalry, 0 }, { pSiege, 0 }, { pReverb, 25 }, { pEcho, 25 }, { pPitchSpread, 70 }, { pVariation, 80 } } },
            { "Last Stand",         { { pFar, 60 }, { pFury, 100 }, { pSwell, 25 }, { pSpread, 80 }, { pWall, 100 }, { pWallDist, 10 }, { pArchers, 50 }, { pArchDist, 70 },
                                      { pCavalry, 30 }, { pCavDist, 40 }, { pSiege, 25 }, { pReverb, 30 }, { pEcho, 30 }, { pLevel, 1 }, { pPitchSpread, 60 }, { pVariation, 70 }, { pMurmur, 15 }, { pHaze, 30 }, { pArchBear, -20 }, { pWallBear, 0 } } },
            { "Boarding the Ship",  { { pFar, 0 }, { pDrums, 55 }, { pDrumSync, 0 }, { pHorns, 30 }, { pFury, 75 }, { pSpread, 40 }, { pWall, 90 }, { pWallDist, 8 }, { pArchers, 35 }, { pArchDist, 50 }, { pCavalry, 0 }, { pSiege, 15 },
                                      { pSiegeDist, 120 }, { pReverb, 12 }, { pDecay, 1 }, { pEcho, 20 }, { pLevel, 3 }, { pSwell, 60 }, { pPitchSpread, 40 }, { pVariation, 50 }, { pMurmur, 15 }, { pHaze, 30 }, { pArchBear, 30 }, { pWallBear, 10 } } },
            { "Raid on the Village", { { pFury, 60 }, { pSwell, 85 }, { pSpread, 90 }, { pWall, 55 }, { pWallDist, 40 }, { pArchers, 40 }, { pCavalry, 40 }, { pCavDist, 60 },
                                      { pSiege, 30 }, { pReverb, 25 }, { pPitchSpread, 65 }, { pVariation, 75 }, { pMurmur, 15 }, { pHaze, 40 }, { pEcho, 30 }, { pArchBear, -35 }, { pWallBear, -10 } } },
            { "War in the Far Hills", { { pFar, 70 }, { pRoar, 75 }, { pDrums, 60 }, { pHorns, 60 }, { pWaveLen, 120 }, { pFury, 55 }, { pSpread, 100 }, { pWall, 50 }, { pWallDist, 300 }, { pArchers, 30 }, { pArchDist, 300 }, { pCavalry, 25 },
                                      { pCavDist, 260 }, { pSiege, 60 }, { pSiegeDist, 300 }, { pReverb, 55 }, { pDecay, 5 }, { pLevel, 6 }, { pSwell, 50 }, { pPitchSpread, 70 }, { pVariation, 80 }, { pMurmur, 25 }, { pHaze, 90 }, { pEcho, 55 }, { pArchBear, 10 }, { pWallBear, 20 } } },
            { "March Through the Lines", { { pFury, 70 }, { pSpread, 55 }, { pWalk, 50 }, { pReach, 170 }, { pEbb, 40 }, { pWall, 90 }, { pWallDist, 90 }, { pArchers, 40 },
                                      { pArchDist, 170 }, { pCavalry, 30 }, { pCavDist, 110 }, { pCavBear, 25 }, { pSiege, 45 }, { pSiegeDist, 230 }, { pSiegeBear, -20 }, { pReverb, 30 }, { pSwell, 55 }, { pPitchSpread, 50 }, { pVariation, 60 }, { pMurmur, 15 }, { pHaze, 50 }, { pEcho, 35 }, { pArchBear, 15 }, { pWallBear, 0 } } },
            { "Flanking the Wall",  { { pFury, 65 }, { pSpread, 40 }, { pRoute, 1 }, { pWalk, 40 }, { pReach, 140 }, { pWall, 100 }, { pWallDist, 80 }, { pWallBear, 15 },
                                      { pArchers, 30 }, { pArchDist, 150 }, { pCavalry, 0 }, { pSiege, 15 }, { pReverb, 25 }, { pSwell, 50 }, { pPitchSpread, 40 }, { pVariation, 50 }, { pMurmur, 15 }, { pHaze, 45 }, { pEcho, 30 }, { pArchBear, -20 } } },
            { "The Tide Turns",     { { pFury, 75 }, { pSwell, 70 }, { pSpread, 60 }, { pEbb, 90 }, { pWall, 90 }, { pWallDist, 70 }, { pArchers, 45 }, { pCavalry, 25 }, { pSiege, 35 }, { pReverb, 30 }, { pPitchSpread, 50 }, { pVariation, 60 }, { pMurmur, 15 }, { pHaze, 45 }, { pEcho, 35 }, { pArchBear, 30 }, { pWallBear, -10 } } },
            { "Besieged",           { { pFury, 80 }, { pTide, 45 }, { pEbb, 20 }, { pSpread, 40 }, { pWall, 60 }, { pWallDist, 40 }, { pArchers, 65 }, { pArchDist, 110 },
                                      { pCavalry, 0 }, { pSiege, 90 }, { pSiegeDist, 190 }, { pReverb, 40 }, { pDecay, 3.2f }, { pLevel, 0 }, { pSwell, 60 }, { pPitchSpread, 40 }, { pVariation, 50 }, { pMurmur, 15 }, { pHaze, 40 }, { pEcho, 40 }, { pArchBear, -35 }, { pWallBear, 20 } } },
            { "The Battle Unfolds",  { { pFar, 55 }, { pFlow, 1 }, { pWaveLen, 90 }, { pFury, 75 }, { pRoar, 65 }, { pDrums, 60 }, { pHorns, 65 }, { pWall, 90 }, { pWallDist, 55 },
                                      { pArchers, 50 }, { pArchDist, 130 }, { pCavalry, 45 }, { pCavDist, 90 }, { pSiege, 30 }, { pSiegeDist, 220 }, { pReverb, 30 }, { pDecay, 2.6f }, { pSwell, 60 }, { pPitchSpread, 40 }, { pVariation, 50 }, { pMurmur, 15 }, { pHaze, 40 }, { pEcho, 35 }, { pArchBear, 10 }, { pWallBear, 0 } } },
            { "War Drums at Dawn",   { { pFlow, 1 }, { pWaveLen, 120 }, { pFury, 50 }, { pDrums, 100 }, { pHorns, 75 }, { pRoar, 45 }, { pWall, 60 }, { pWallDist, 150 },
                                      { pArchers, 20 }, { pArchDist, 200 }, { pCavalry, 0 }, { pSiege, 0 }, { pReverb, 45 }, { pDecay, 3.8f }, { pSwell, 45 }, { pPitchSpread, 40 }, { pVariation, 50 }, { pMurmur, 25 }, { pHaze, 60 }, { pEcho, 45 }, { pArchBear, 15 }, { pWallBear, 10 } } },
            { "Horns of the Host",   { { pFlow, 1 }, { pWaveLen, 60 }, { pFury, 65 }, { pHorns, 100 }, { pDrums, 55 }, { pRoar, 60 }, { pWall, 70 }, { pWallDist, 100 },
                                      { pCavalry, 50 }, { pCavDist, 120 }, { pReverb, 40 }, { pDecay, 3.5f }, { pSwell, 50 }, { pPitchSpread, 40 }, { pVariation, 50 }, { pMurmur, 15 }, { pHaze, 50 }, { pEcho, 40 }, { pArchBear, -20 }, { pWallBear, -10 } } },
            { "Roar of Ten Thousand", { { pFar, 75 }, { pFlow, 0 }, { pFury, 85 }, { pRoar, 100 }, { pDrums, 40 }, { pSpread, 80 }, { pWall, 100 }, { pWallDist, 90 },
                                      { pArchers, 30 }, { pCavalry, 30 }, { pSiege, 0 }, { pReverb, 35 }, { pDecay, 3.0f }, { pSwell, 60 }, { pPitchSpread, 60 }, { pVariation, 70 }, { pMurmur, 15 }, { pHaze, 50 }, { pEcho, 40 }, { pArchBear, 30 }, { pWallBear, 20 } } },
            { "Field of the Wounded", { { pFar, 10 },  { pMurmur, 60 }, { pHaze, 80 },{ pFlow, 0 }, { pFury, 8 }, { pSwell, 20 }, { pRoar, 10 }, { pDrums, 0 }, { pHorns, 15 }, { pWall, 30 }, { pWallDist, 120 },
                                      { pArchers, 0 }, { pCavalry, 0 }, { pSiege, 5 }, { pSiegeDist, 280 }, { pReverb, 45 }, { pDecay, 4.2f }, { pLevel, 12 }, { pPitchSpread, 40 }, { pVariation, 50 }, { pEcho, 45 }, { pWallBear, 0 } } },
            { "Drummers' Duel",      { { pFlow, 1 }, { pWaveLen, 80 }, { pDrums, 100 }, { pDrumSync, 1 }, { pHorns, 35 }, { pRoar, 40 }, { pFury, 60 }, { pWall, 45 },
                                      { pArchers, 15 }, { pCavalry, 0 }, { pSiege, 0 }, { pReverb, 35 }, { pSwell, 50 }, { pPitchSpread, 40 }, { pVariation, 50 }, { pMurmur, 15 }, { pHaze, 40 }, { pEcho, 40 }, { pArchBear, 10 }, { pWallBear, 10 } } },
            { "Rout",               { { pFury, 70 }, { pTide, -55 }, { pEbb, 30 }, { pSpread, 70 }, { pWall, 40 }, { pWallDist, 60 }, { pArchers, 20 }, { pCavalry, 85 },
                                      { pCavDist, 80 }, { pCavBear, 0 }, { pSiege, 10 }, { pReverb, 30 }, { pSwell, 55 }, { pPitchSpread, 55 }, { pVariation, 65 }, { pMurmur, 15 }, { pHaze, 40 }, { pEcho, 35 }, { pArchBear, 15 }, { pWallBear, -10 } } },
            { "Arena Gladiators",   { { pFar, 0 },  { pHaze, 35 }, { pMurmur, 20 },{ pFlow, 0 }, { pRoar, 90 }, { pDrums, 25 }, { pHorns, 45 }, { pFury, 70 }, { pSpread, 15 }, { pWall, 100 }, { pWallDist, 18 }, { pArchers, 0 }, { pCavalry, 0 }, { pSiege, 0 }, { pReverb, 45 }, { pDecay, 2.8f }, { pEcho, 15 }, { pLevel, 2 }, { pSwell, 55 }, { pPitchSpread, 30 }, { pVariation, 40 }, { pWallBear, 20 } } },
            // 2.10: presets that use Journey, Pitch Spread, Variation and From Input
            { "March To The Gates",   { { pJourney, 60 }, { pRoute, 1 }, { pWalk, 45 }, { pReach, 150 }, { pFury, 55 }, { pSpread, 50 }, { pPitchSpread, 30 }, { pVariation, 75 }, { pWall, 100 }, { pWallDist, 120 }, { pHaze, 40 }, { pSwell, 50 }, { pMurmur, 25 }, { pEcho, 30 }, { pArchBear, 30 }, { pWallBear, 0 } } },
            { "Uniform Drilled Line",  { { pFar, 15 }, { pFury, 40 }, { pSpread, 20 }, { pPitchSpread, 5 }, { pVariation, 15 }, { pWall, 100 }, { pWallDist, 30 }, { pDrums, 45 }, { pSwell, 40 }, { pMurmur, 25 }, { pHaze, 35 }, { pEcho, 30 }, { pArchBear, -35 }, { pWallBear, 10 } } },
            { "Ragged Mob, Wild Pitch", { { pFury, 80 }, { pSpread, 75 }, { pPitchSpread, 85 }, { pVariation, 95 }, { pWall, 80 }, { pWallDist, 50 }, { pMurmur, 35 }, { pHaze, 25 }, { pSwell, 60 }, { pEcho, 30 }, { pArchBear, 10 }, { pWallBear, -10 } } },
            // 2.13: presets for the controls the older ones never touched (Dry, Ceiling, From Input, Flank routes, Tide, bearings, extremes)
            { "Flank Left, Slow Walk", { { pJourney, 30 }, { pRoute, 1 }, { pReach, 280 }, { pWalk, 100 }, { pFury, 45 }, { pSpread, 60 }, { pWall, 70 }, { pWallDist, 80 }, { pWallBear, -70 }, { pCavalry, 40 }, { pCavDist, 70 }, { pCavBear, -120 }, { pHaze, 55 }, { pSwell, 40 } } },
            { "Flank Right, Short Dash", { { pJourney, 70 }, { pRoute, 2 }, { pReach, 25 }, { pWalk, 8 }, { pFury, 70 }, { pSpread, 50 }, { pWall, 85 }, { pWallDist, 30 }, { pWallBear, 80 }, { pArchers, 40 }, { pArchBear, 110 }, { pHaze, 30 }, { pEcho, 25 } } },
            { "Pushed Back",           { { pFury, 65 }, { pTide, -100 }, { pEbb, 75 }, { pSpread, 55 }, { pWall, 90 }, { pWallDist, 50 }, { pCavalry, 50 }, { pHaze, 65 }, { pEcho, 55 }, { pSwell, 60 } } },
            { "Advance of the Host",   { { pFury, 60 }, { pTide, 100 }, { pEbb, 10 }, { pSpread, 45 }, { pWall, 100 }, { pWallDist, 25 }, { pDrums, 70 }, { pHorns, 55 }, { pHaze, 30 }, { pEcho, 20 }, { pSwell, 50 } } },
            { "Siege From The Rear",   { { pFury, 50 }, { pSiege, 90 }, { pSiegeDist, 60 }, { pSiegeBear, 170 }, { pWall, 40 }, { pWallDist, 150 }, { pWallBear, -150 }, { pArchers, 15 }, { pCavalry, 0 }, { pReverb, 40 }, { pDecay, 4.5f }, { pHaze, 55 } } },
            { "Whisper Before Dawn",   { { pFar, 0 }, { pFlow, 0 }, { pFury, 3 }, { pSwell, 10 }, { pSpread, 20 }, { pMurmur, 100 }, { pRoar, 0 }, { pDrums, 0 }, { pHorns, 5 }, { pWall, 10 }, { pWallDist, 200 }, { pArchers, 0 }, { pCavalry, 0 }, { pSiege, 0 }, { pReverb, 55 }, { pDecay, 6.0f }, { pLevel, 8 }, { pHaze, 90 }, { pEcho, 55 } } },
            { "Close and Clear",       { { pFlow, 0 }, { pFury, 100 }, { pSwell, 85 }, { pSpread, 10 }, { pRoar, 100 }, { pMurmur, 0 }, { pWall, 100 }, { pWallDist, 8 }, { pArchers, 0 }, { pCavalry, 0 }, { pSiege, 0 }, { pReverb, 12 }, { pDecay, 0.3f }, { pLevel, 0 }, { pHaze, 5 }, { pEcho, 0 } } },
            { "Short Wave, Fast Battle", { { pFlow, 1 }, { pWaveLen, 20 }, { pFury, 70 }, { pDrums, 80 }, { pDrumSync, 1 }, { pHorns, 60 }, { pRoar, 60 }, { pWall, 70 }, { pHaze, 45 } } },
            { "One Long Campaign",     { { pFlow, 1 }, { pWaveLen, 240 }, { pFury, 55 }, { pDrums, 60 }, { pHorns, 50 }, { pRoar, 50 }, { pWall, 60 }, { pWallDist, 120 }, { pSiege, 30 }, { pSiegeDist, 240 }, { pHaze, 60 }, { pEcho, 45 }, { pDecay, 5.0f } } },
            { "Battle Under Your Sound", { { pFromInput, 1 }, { pDry, 50 }, { pFury, 45 }, { pWall, 60 }, { pArchers, 20 }, { pCavalry, 15 }, { pHaze, 55 }, { pEcho, 35 }, { pSwell, 40 } } },
            { "Loaded Sounds Only",    { { pFromInput, 0 }, { pFury, 55 }, { pWall, 80 }, { pHaze, 50 }, { pEcho, 40 } } },
            { "Safe Ceiling",          { { pFury, 90 }, { pSwell, 70 }, { pRoar, 90 }, { pDrums, 70 }, { pWall, 100 }, { pCeiling, -6 }, { pLevel, 3 }, { pHaze, 40 } } },
        };
        return p;
    }

    // does this factory preset say what the parameter should be? (and if so, what)
    inline bool presetNames (int preset, int param, float* value = nullptr)
    {
        if (preset < 0 || preset >= (int) presets().size()) return false;
        for (const auto& v : presets()[(size_t) preset].values)
            if (v.first == param) { if (value != nullptr) *value = v.second; return true; }
        return false;
    }

    // One line of help per parameter (hover tooltips).
    inline const char* help (int p)
    {
        switch (p)
        {
            case pFury: return "How fierce the whole battle is: how fast every regiment acts, how loud, how close the fighting comes.";
            case pSwell: return "Slow random swells of the battle: how much Fury rises and falls on its own.";
            case pSpread: return "How far each regiment spreads out around its place on the map.";
            case pFlow: return "Endless: the battle rages on, rising and falling with Swell. Waves: it has an arc that repeats every Wave Length: the muster (drums and horns), the clash (a roar, everyone at once), the melee, the falter and a lull with the wounded.";
            case pWaveLen: return "How long one wave of the battle takes, from muster to lull (Battle Flow: Waves).";
            case pMurmur: return "A low, dark, steady bed of your Ambience sounds under everything, whatever the fight is doing (Warband's Murmur): far-off wind, a field, a camp. It is there when the Army Roar is off, so a quiet scene is never empty. 0 = none.";
            case pEcho: return "The echo of a far army: everything that is going on comes back dark and late (a third of a second, then a little over half a second) from the hills and the walls, and it rises with the distance. 0 = none.";
            case pFollow: return "On: the battle plays only while your DAW's timeline is moving, and falls silent (the tail rings out) when it stops. Off: it plays all the time. Presets leave this as you set it.";
            case pInside: return "Behind castle walls: the army outside is muffled, the stone echoes, arrows and shells pelt the wall around you (some clear it), rubble falls and the gate rattles (load your own in Debris and Gate; until then your Impacts stand in). 0 = out in the open field, where one arrow or shell in five comes at you and the rest hit the Shield Wall.";
            case pFar: return "A battle beyond the battle: your own steel, impacts, hooves and siege, far behind the regiments, dark and wet and spread wide. It thickens with Fury and gives way under the hits in front, over a low tread of feet and hooves. 0 = none.";
            case pHaze: return "How far away everything sounds. The far sounds lose their top end and sit back until they are mostly low end; the close ones are spared most of it. Low is a clear, close battle; high is a battle heard across a valley.";
            case pRoar: return "The swell of the whole field: overlapping slices of your Ambience sounds from where the fighting is. It rises with Fury and bursts at the clash.";
            case pDrums: return "War drums, from your Drums sounds: the enemy's drummers by their lines, yours behind you at the muster. They beat faster and harder as Fury rises, and stop in the lull.";
            case pHorns: return "War horns, from your Horns sounds: the call to arms, the advance, the charge, and the recall when the enemy falls back.";
            case pDrumSync: return "The drums keep the host tempo (8th notes) instead of following Fury.";
            case pJourney: return "Where you stand on your route through the battlefield: 0 at the start, 100 at the end. The regiments stay put and you walk past them. Automate it, or use Walk Time.";
            case pRoute: return "Advance: straight ahead through the lines. Flank: an arc round the side, looking at the fight. It only matters once you walk it: raise Journey or Walk Time.";
            case pReach: return "How long the route is.";
            case pWalk: return "Walk the route by itself, there and back, in this many seconds each way. 0 = you place yourself with Journey.";
            case pTide: return "Pushes the whole battle toward you (+) or away from you (-). Automate it.";
            case pEbb: return "How much the front surges and falls back on its own, slowly.";
            case pWall: return "Shield Wall: your Steel sounds, in flurries of clashes. 0 = absent.";
            case pWallDist: return "How far away the Shield Wall is (drag it on the map).";
            case pWallBear: return "Which way the Shield Wall is: 0 ahead, negative left, positive right.";
            case pArchers: return "Archers: volleys of your Flight sounds that arc in and land around you (your Impacts). 0 = absent.";
            case pArchDist: return "How far away the archers are (drag them on the map).";
            case pArchBear: return "Which way the archers are.";
            case pCavalry: return "Cavalry: charges of your Hooves sounds sweeping across the field, galloping closer. 0 = absent.";
            case pCavDist: return "How far away the cavalry charge is (drag it on the map).";
            case pCavBear: return "Which way the cavalry comes from.";
            case pSiege: return "Siege Engines: your Siege sounds heard after their time of flight, a shell (a Flight sound slowed right down) and a landing. 0 = absent.";
            case pSiegeDist: return "How far away the siege engines are (drag them on the map).";
            case pSiegeBear: return "Which way the siege engines are.";
            case pPitchSpread: return "How far apart the pitches of your sounds are, each time one plays (evenly spread, plus a little random).";
            case pVariation: return "How different every play of a sound is from the next: where it starts, how long it lasts, how it fades in and out, its level, its tone and a slow wobble.";
            case pReverb: return "Amount of battlefield reverb.";
            case pDecay: return "Length of the battlefield reverb.";
            case pLevel: return "Level of the battle.";
            case pDry: return "Your original sound mixed in. At 0 the track you play into Siegecraft is not heard, only the battle Build From Input makes from it.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pFromInput: return "Siegecraft listens to its track and builds its banks from what it hears: hits become steel, impacts, hooves, drums and siege booms, pads and tones become horns and the ambience, noise becomes arrows in flight; renewed as you play. Sounds you load always come first; an empty slot fills from your input. Off: only your loaded sounds. Nothing reaches the input on an empty track: play sound into it, load your own, or use STARTER SOUNDS.";
            default: return "";
        }
    }
}
