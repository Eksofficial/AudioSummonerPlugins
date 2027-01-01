#pragma once

// Anvil parameter table and presets: a multiband transient shaper with a saturator in every band.
// Four bands (three Linkwitz-Riley crossovers). Each band has an Attack and a Sustain dial (no threshold: the attack is found as the fast level running
// ahead of the slow level), a Drive with a choice of nine saturators, and a Level. The saturation can follow the transient (Hit Sat), so the drive
// bites only on the hit, or only on the tail.

#include "SkParams.h"
#include <vector>

namespace anv
{
    inline constexpr int kTypes = 9;        // the six curves, then (1.21.0) the three colours: always add at the end, the index is saved
    inline constexpr int kColour = 6, tIron = 6, tVelvet = 7, tHalo = 8;
    inline const char* const kTypeNames[kTypes] = { "Tape", "Tube", "Diode", "Fold", "Clip", "Fuzz", "Iron", "Velvet", "Halo" };
    inline const char* const kTypeInfo[kTypes] = {
        "Smooth and even on both halves of the wave (odd harmonics): warmth, then a rounded squash. The safe one.",
        "Lopsided, so even harmonics too: thicker and sweeter, the low mids bloom. Good on bass, voices and drum bodies.",
        "One hard side and one soft side: a grainy, buzzy bite that grows quickly with the Drive.",
        "The wave folds back on itself at the top: a metallic, ringing edge with many high partials. Best on highs, used lightly.",
        "A hard clipper with a small knee: flat tops, loud and bright, the peaks simply stop. For snare cracks and slammed transients.",
        "Part rectified: an octave above and a buzzing fuzz. Rude on purpose; strong on high mids and guitars, gritty on hits.",
        "Colour. Thickness: the low notes of the band gain gentle 2nd and 3rd harmonics, like a sound through a transformer. Quiet and loud get the same.",
        "Colour. Softness: the upper half of the band eases down while it is loud, so splashes and spikes round off. Hardly any harmonics.",
        "Colour. Shine: octaves of the band's upper half and nothing else, with the mud filtered out. For air on voices, cymbals and pads." };
    inline const char* const kPosNames[2]    = { "Before Shaping", "After Shaping" };
    inline const char* const kStModeNames[3] = { "Linked", "Dual", "Mid / Side" };
    inline const char* const kWeaponNames[6] = { "Custom", "Pistol", "Rifle", "Shotgun", "Sword", "Explosion" };
    inline const char* const kBandNames[4]   = { "LOW", "LOW MID", "HIGH MID", "HIGH" };

    enum ParamIndex
    {
        pAtk0, pAtk1, pAtk2, pAtk3,
        pSus0, pSus1, pSus2, pSus3,
        pDrv0, pDrv1, pDrv2, pDrv3,
        pLvl0, pLvl1, pLvl2, pLvl3,
        pX1, pX2, pX3, pSpeed, pMix, pOutput, pCeiling,
        pType0, pType1, pType2, pType3,                    // page 2
        pSolo0, pSolo1, pSolo2, pSolo3,
        pMute0, pMute1, pMute2, pMute3,
        pDepth0, pDepth1, pDepth2, pDepth3,
        pSatPos, pHitSat, pSatMix, pOver, pRange, pFloor, pFast, pSlow, pStMode, pCentre, pRear, pLfe, pDelta,
        pIntens, pWeapon, pBusy,                                                    // page 3
        pIgA0, pIgA1, pIgA2, pIgA3, pIgS0, pIgS1, pIgS2, pIgS3, pIgD0, pIgD1, pIgD2, pIgD3, pIgL0, pIgL1, pIgL2, pIgL3,
        pGDist,                                                                     // the game Distance, shared by every console (SkDistance.h)
        pDrvAll,                                                                    // 1.21.0: Drive All, on the main page
        kNumParams
    };

    // What Intensity does in each band for each weapon: Attack, Sustain, Drive and Level (percent; 100 is the full range, a Level of 100 is +6 dB).
    // Row 0 is the Custom map's start (the sixteen cells on the window are yours to change).
    inline const float kWeaponGrid[6][16] =
    {
        {  50,  60,  50,  30,    -20, -20, -10,   0,    30,  30,  30,  20,     0,   0,   0,   0 },
        {  20,  50,  70,  60,    -30, -40, -30, -20,    10,  30,  50,  40,     0,   0,  10,  10 },
        {  30,  60,  60,  50,    -20, -30, -20, -10,    20,  40,  40,  30,    10,   0,   0,   0 },
        {  60,  70,  50,  30,     10,   0, -10, -20,    40,  40,  30,  20,    20,  10,   0,   0 },
        {   0,  20,  50,  80,    -10,   0,  20,  30,     0,  10,  30,  60,   -10,   0,  10,  20 },
        {  50,  40,  20,   0,     60,  50,  30,  10,    50,  40,  20,  10,    30,  20,   0, -10 },
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("atk0", "Low Attack", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("atk1", "Low Mid Attack", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("atk2", "High Mid Attack", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("atk3", "High Attack", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("sus0", "Low Sustain", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("sus1", "Low Mid Sustain", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("sus2", "High Mid Sustain", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("sus3", "High Sustain", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("drv0", "Low Drive", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("drv1", "Low Mid Drive", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("drv2", "High Mid Drive", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("drv3", "High Drive", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("lvl0", "Low Level", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("lvl1", "Low Mid Level", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("lvl2", "High Mid Level", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("lvl3", "High Level", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("x1",      "Crossover 1", 40.0f, 400.0f, 1.0f, 150.0f, 0, "Hz", 120.0f),
        sk::cont   ("x2",      "Crossover 2", 200.0f, 3000.0f, 1.0f, 900.0f, 0, "Hz", 800.0f),
        sk::cont   ("x3",      "Crossover 3", 1500.0f, 12000.0f, 1.0f, 4500.0f, 0, "Hz", 4000.0f),
        sk::cont   ("speed",   "Shaper Speed", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("mix",     "Mix",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",  "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling", "Ceiling",     -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choiceGrown ("type0", "Low Saturator", kTypeNames, 0, 6),
        sk::choiceGrown ("type1", "Low Mid Saturator", kTypeNames, 0, 6),
        sk::choiceGrown ("type2", "High Mid Saturator", kTypeNames, 0, 6),
        sk::choiceGrown ("type3", "High Saturator", kTypeNames, 0, 6),
        sk::toggle ("solo0", "Low Solo", false),
        sk::toggle ("solo1", "Low Mid Solo", false),
        sk::toggle ("solo2", "High Mid Solo", false),
        sk::toggle ("solo3", "High Solo", false),
        sk::toggle ("mute0", "Low Mute", false),
        sk::toggle ("mute1", "Low Mid Mute", false),
        sk::toggle ("mute2", "High Mid Mute", false),
        sk::toggle ("mute3", "High Mute", false),
        sk::cont ("depth0", "Low Amount", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("depth1", "Low Mid Amount", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("depth2", "High Mid Amount", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("depth3", "High Amount", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("satpos",  "Saturator Place", kPosNames, 1),
        sk::cont   ("hitsat",  "Drive Follows", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("satmix",  "Saturator Mix", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("over",    "Oversample",  true),
        sk::cont   ("range",   "Most Change", 3.0f, 18.0f, 0.5f, 12.0f, 1, "dB"),
        sk::cont   ("floor",   "Lift Floor",  -90.0f, -30.0f, 1.0f, -60.0f, 0, "dB"),
        sk::cont   ("fast",    "Hit Reaction", 0.1f, 10.0f, 0.05f, 1.0f, 2, "ms", 1.0f),
        sk::cont   ("slow",    "Hit Length", 5.0f, 120.0f, 0.5f, 35.0f, 1, "ms", 30.0f),
        sk::choice ("stmode",  "Stereo",      kStModeNames, 0),
        sk::cont   ("centre",  "Centre Amount", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("rear",    "Rear Amount", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("lfeOn",     "Shape the Sub (LFE)", false),
        sk::toggle ("delta",   "Delta Listen", false),
        sk::cont   ("intens",  "Intensity",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("weapon",  "Weapon",      kWeaponNames, 0),
        sk::cont   ("busy",    "Keep Lows Tight", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("iga0", "Map Low Attack", -100.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("iga1", "Map Low Mid Attack", -100.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("iga2", "Map High Mid Attack", -100.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("iga3", "Map High Attack", -100.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("igs0", "Map Low Sustain", -100.0f, 100.0f, 1.0f, -20.0f, 0, "%"),
        sk::cont ("igs1", "Map Low Mid Sustain", -100.0f, 100.0f, 1.0f, -20.0f, 0, "%"),
        sk::cont ("igs2", "Map High Mid Sustain", -100.0f, 100.0f, 1.0f, -10.0f, 0, "%"),
        sk::cont ("igs3", "Map High Sustain", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("igd0", "Map Low Drive", -100.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("igd1", "Map Low Mid Drive", -100.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("igd2", "Map High Mid Drive", -100.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("igd3", "Map High Drive", -100.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont ("igl0", "Map Low Level", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("igl1", "Map Low Mid Level", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("igl2", "Map High Mid Level", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("igl3", "Map High Level", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("gdist", "Distance", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("drvall", "Drive All", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init",               { } },
            { "Punch Drums", { { pAtk0, 30 }, { pAtk1, 45 }, { pAtk2, 55 }, { pAtk3, 25 }, { pSus0, 0 }, { pSus1, -10 }, { pSus2, -15 }, { pSus3, -5 }, { pDrv0, 10 }, { pDrv1, 10 }, { pDrv2, 20 }, { pDrv3, 10 }, { pLvl0, 0 }, { pLvl1, 0 }, { pLvl2, 0 }, { pLvl3, 0 }, { pHitSat, 40 }, { pSatMix, 80 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatPos, 0 }, { pIntens, 30 }, { pBusy, 10 } } },
            { "Snap the Snare", { { pAtk0, 0 }, { pAtk1, 40 }, { pAtk2, 70 }, { pAtk3, 40 }, { pSus0, 0 }, { pSus1, -25 }, { pSus2, -10 }, { pSus3, 0 }, { pDrv0, 0 }, { pDrv1, 15 }, { pDrv2, 30 }, { pDrv3, 15 }, { pX2, 1200 }, { pType0, 0 }, { pType1, 2 }, { pType2, 2 }, { pType3, 0 }, { pHitSat, 60 }, { pX1, 120 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatPos, 0 }, { pSatMix, 85 }, { pIntens, 30 }, { pBusy, 10 } } },
            { "Kick Thump", { { pAtk0, 60 }, { pAtk1, 30 }, { pAtk2, 0 }, { pAtk3, 0 }, { pSus0, 10 }, { pSus1, -20 }, { pSus2, 0 }, { pSus3, 0 }, { pDrv0, 20 }, { pDrv1, 5 }, { pDrv2, 0 }, { pDrv3, 0 }, { pX1, 110 }, { pX2, 600 }, { pHitSat, 70 }, { pType0, 1 }, { pType1, 0 }, { pType2, 0 }, { pType3, 0 }, { pX3, 4000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatPos, 0 }, { pSatMix, 85 }, { pIntens, 30 }, { pBusy, 10 } } },
            { "Dry Out the Room", { { pAtk0, 10 }, { pAtk1, 20 }, { pAtk2, 20 }, { pAtk3, 10 }, { pSus0, -40 }, { pSus1, -60 }, { pSus2, -60 }, { pSus3, -50 }, { pFloor, -70 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pRange, 10 }, { pFast, 0.8f }, { pSlow, 40 } } },
            { "Bring Up the Room", { { pAtk0, -10 }, { pAtk1, -10 }, { pAtk2, -15 }, { pAtk3, -10 }, { pSus0, 30 }, { pSus1, 40 }, { pSus2, 45 }, { pSus3, 40 }, { pFloor, -55 }, { pRange, 15 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pFast, 0.8f }, { pSlow, 55 } } },
            { "Tight Bass", { { pAtk0, 25 }, { pAtk1, 15 }, { pAtk2, 0 }, { pAtk3, 0 }, { pSus0, -35 }, { pSus1, -20 }, { pSus2, 0 }, { pSus3, 0 }, { pDrv0, 15 }, { pDrv1, 10 }, { pDrv2, 0 }, { pDrv3, 0 }, { pX1, 90 }, { pX2, 500 }, { pType0, 1 }, { pType1, 1 }, { pType2, 0 }, { pType3, 0 }, { pFast, 2.0f }, { pSlow, 50 }, { pX3, 4000 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pSatPos, 0 }, { pSatMix, 85 }, { pHitSat, 10 } } },
            { "Pluck Guitar", { { pAtk0, 0 }, { pAtk1, 35 }, { pAtk2, 50 }, { pAtk3, 30 }, { pSus0, 0 }, { pSus1, 10 }, { pSus2, 10 }, { pSus3, 0 }, { pDrv0, 0 }, { pDrv1, 10 }, { pDrv2, 15 }, { pDrv3, 0 }, { pX2, 1500 }, { pX3, 5000 }, { pType0, 0 }, { pType1, 1 }, { pType2, 1 }, { pType3, 0 }, { pHitSat, 40 }, { pX1, 140 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 55 }, { pSatPos, 0 }, { pSatMix, 85 } } },
            { "Piano Sustain", { { pAtk0, -15 }, { pAtk1, -10 }, { pAtk2, -15 }, { pAtk3, -20 }, { pSus0, 25 }, { pSus1, 30 }, { pSus2, 25 }, { pSus3, 15 }, { pFloor, -60 }, { pRange, 10 }, { pSlow, 60 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pFast, 0.8f } } },
            { "Vocal Bite", { { pAtk0, 0 }, { pAtk1, 10 }, { pAtk2, 40 }, { pAtk3, 25 }, { pSus0, 0 }, { pSus1, -5 }, { pSus2, -10 }, { pSus3, -10 }, { pDrv0, 0 }, { pDrv1, 0 }, { pDrv2, 15 }, { pDrv3, 0 }, { pX1, 200 }, { pX2, 1800 }, { pX3, 6000 }, { pType0, 0 }, { pType1, 0 }, { pType2, 1 }, { pType3, 0 }, { pSatPos, 0 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatMix, 85 }, { pHitSat, 10 }, { pDepth3, 90 } } },
            { "Drum Bus Glue", { { pAtk0, 20 }, { pAtk1, 20 }, { pAtk2, 25 }, { pAtk3, 15 }, { pSus0, 5 }, { pSus1, 10 }, { pSus2, 10 }, { pSus3, 10 }, { pDrv0, 15 }, { pDrv1, 15 }, { pDrv2, 15 }, { pDrv3, 10 }, { pSpeed, 35 }, { pMix, 100 }, { pSatMix, 70 }, { pType0, 0 }, { pType1, 0 }, { pType2, 0 }, { pType3, 0 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 55 }, { pSatPos, 0 }, { pHitSat, 20 }, { pIntens, 30 }, { pBusy, 10 } } },
            { "Parallel Crunch", { { pAtk0, 20 }, { pAtk1, 35 }, { pAtk2, 40 }, { pAtk3, 30 }, { pDrv0, 35 }, { pDrv1, 50 }, { pDrv2, 60 }, { pDrv3, 45 }, { pMix, 45 }, { pSatMix, 100 }, { pType0, 2 }, { pType1, 2 }, { pType2, 2 }, { pType3, 2 }, { pHitSat, 50 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 } } },
            { "Tape Slam", { { pAtk0, 25 }, { pAtk1, 30 }, { pAtk2, 30 }, { pAtk3, 20 }, { pSus0, 0 }, { pSus1, 0 }, { pSus2, 0 }, { pSus3, 0 }, { pDrv0, 45 }, { pDrv1, 45 }, { pDrv2, 35 }, { pDrv3, 25 }, { pType0, 0 }, { pType1, 0 }, { pType2, 0 }, { pType3, 0 }, { pHitSat, 80 }, { pSatPos, 1 }, { pLvl0, 0 }, { pLvl1, 0 }, { pLvl2, -1 }, { pLvl3, -2 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatMix, 85 }, { pIntens, 30 }, { pBusy, 10 } } },
            { "Tube Body", { { pSus0, 15 }, { pSus1, 20 }, { pSus2, 15 }, { pSus3, 0 }, { pDrv0, 40 }, { pDrv1, 45 }, { pDrv2, 30 }, { pDrv3, 10 }, { pType0, 1 }, { pType1, 1 }, { pType2, 1 }, { pType3, 1 }, { pHitSat, -70 }, { pLvl0, 0 }, { pLvl1, 0 }, { pLvl2, 0 }, { pLvl3, 0 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pRange, 14 }, { pFloor, -64 }, { pFast, 0.8f }, { pSlow, 55 }, { pSatPos, 0 }, { pSatMix, 85 } } },
            { "Folded Tops", { { pAtk0, 0 }, { pAtk1, 0 }, { pAtk2, 20 }, { pAtk3, 50 }, { pDrv0, 0 }, { pDrv1, 0 }, { pDrv2, 30 }, { pDrv3, 70 }, { pType0, 0 }, { pType1, 0 }, { pType2, 3 }, { pType3, 3 }, { pLvl0, 0 }, { pLvl1, 0 }, { pLvl2, 0 }, { pLvl3, -3 }, { pHitSat, 60 }, { pDepth0, 100 }, { pDepth1, 100 }, { pDepth2, 100 }, { pDepth3, 80 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatPos, 0 }, { pSatMix, 85 } } },
            { "Lofi Diode Break", { { pOver, 0 }, { pAtk0, 30 }, { pAtk1, 30 }, { pAtk2, 30 }, { pAtk3, 30 }, { pDrv0, 60 }, { pDrv1, 60 }, { pDrv2, 60 }, { pDrv3, 60 }, { pType0, 2 }, { pType1, 2 }, { pType2, 2 }, { pType3, 2 }, { pMix, 60 }, { pSatMix, 100 }, { pLvl0, -2 }, { pLvl1, -2 }, { pLvl2, -2 }, { pLvl3, -3 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pHitSat, 20 }, { pIntens, 30 }, { pBusy, 10 } } },
            { "Percussion Clarity", { { pAtk0, 0 }, { pAtk1, 20 }, { pAtk2, 50 }, { pAtk3, 60 }, { pSus0, 0 }, { pSus1, -10 }, { pSus2, -20 }, { pSus3, -30 }, { pX2, 1500 }, { pX3, 6000 }, { pSpeed, 65 }, { pFast, 0.5f }, { pX1, 140 }, { pRange, 10 }, { pFloor, -58 }, { pSlow, 40 } } },
            { "Soft Transients", { { pAtk0, -40 }, { pAtk1, -40 }, { pAtk2, -50 }, { pAtk3, -50 }, { pSus0, 5 }, { pSus1, 10 }, { pSus2, 10 }, { pSus3, 5 }, { pRange, 10 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 55 } } },
            { "Gentle Sustain Lift", { { pSus0, 10 }, { pSus1, 15 }, { pSus2, 15 }, { pSus3, 15 }, { pFloor, -65 }, { pRange, 8 }, { pSlow, 70 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pFast, 0.8f } } },
            { "Low End Only", { { pAtk0, 50 }, { pAtk1, 20 }, { pAtk2, 0 }, { pAtk3, 0 }, { pSus0, 0 }, { pSus1, 0 }, { pSus2, 0 }, { pSus3, 0 }, { pMute0, 0 }, { pMute1, 0 }, { pMute2, 0 }, { pMute3, 0 }, { pSolo0, 1 }, { pSolo1, 1 }, { pSolo2, 0 }, { pSolo3, 0 }, { pX1, 120 }, { pX2, 400 }, { pX3, 4000 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 } } },
            { "Cymbal Tamer", { { pAtk0, 0 }, { pAtk1, 0 }, { pAtk2, -20 }, { pAtk3, -50 }, { pSus0, 0 }, { pSus1, 0 }, { pSus2, 0 }, { pSus3, -30 }, { pX3, 6500 }, { pSpeed, 60 }, { pDepth3, 70 }, { pFast, 0.5 }, { pSlow, 25 }, { pX1, 140 }, { pX2, 1000 }, { pRange, 10 }, { pFloor, -58 } } },
            { "Transient Delta", { { pAtk0, 50 }, { pAtk1, 50 }, { pAtk2, 50 }, { pAtk3, 50 }, { pDelta, 1 } } },
            { "Mid / Side Snap", { { pAtk0, 20 }, { pAtk1, 40 }, { pAtk2, 50 }, { pAtk3, 40 }, { pDrv0, 0 }, { pDrv1, 10 }, { pDrv2, 20 }, { pDrv3, 15 }, { pStMode, 2 }, { pHitSat, 40 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatPos, 0 }, { pSatMix, 85 } } },
            { "Dual Mono Edge", { { pAtk0, 30 }, { pAtk1, 40 }, { pAtk2, 40 }, { pAtk3, 30 }, { pStMode, 1 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 } } },
            { "Film Impact", { { pAtk0, 40 }, { pAtk1, 50 }, { pAtk2, 40 }, { pAtk3, 20 }, { pSus0, -10 }, { pSus1, -15 }, { pSus2, -10 }, { pSus3, -5 }, { pDrv0, 20 }, { pDrv1, 15 }, { pDrv2, 10 }, { pDrv3, 0 }, { pCentre, 100 }, { pRear, 60 }, { pLfe, 1 }, { pHitSat, 50 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatPos, 0 }, { pSatMix, 85 }, { pIntens, 30 }, { pBusy, 10 } } },
            { "Dialogue Presence", { { pAtk0, 0 }, { pAtk1, 15 }, { pAtk2, 35 }, { pAtk3, 20 }, { pSus0, 0 }, { pSus1, -10 }, { pSus2, -10 }, { pSus3, -15 }, { pCentre, 100 }, { pRear, 0 }, { pX2, 1400 }, { pX3, 5000 }, { pType0, 0 }, { pType1, 0 }, { pType2, 1 }, { pType3, 0 }, { pX1, 160 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pDepth3, 90 } } },
            { "Rear Room Tail", { { pAtk0, 0 }, { pAtk1, 0 }, { pAtk2, 0 }, { pAtk3, 0 }, { pSus0, 25 }, { pSus1, 30 }, { pSus2, 25 }, { pSus3, 20 }, { pCentre, 0 }, { pRear, 100 }, { pFloor, -70 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pRange, 14 }, { pFast, 0.8f }, { pSlow, 55 } } },
            { "Bright Fold Rear", { { pAtk0, 0 }, { pAtk1, 0 }, { pAtk2, 30 }, { pAtk3, 50 }, { pDrv0, 0 }, { pDrv1, 0 }, { pDrv2, 35 }, { pDrv3, 60 }, { pType0, 0 }, { pType1, 0 }, { pType2, 3 }, { pType3, 3 }, { pCentre, 30 }, { pRear, 100 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatPos, 0 }, { pSatMix, 85 }, { pHitSat, 10 } } },
            { "Hit Only Saturation", { { pDrv0, 50 }, { pDrv1, 50 }, { pDrv2, 50 }, { pDrv3, 50 }, { pHitSat, 100 }, { pAtk0, 15 }, { pAtk1, 15 }, { pAtk2, 15 }, { pAtk3, 15 }, { pType0, 1 }, { pType1, 1 }, { pType2, 1 }, { pType3, 1 }, { pSatMix, 100 }, { pIntens, 40 }, { pBusy, 20 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatPos, 0 } } },
            { "Tail Only Saturation", { { pDrv0, 50 }, { pDrv1, 50 }, { pDrv2, 50 }, { pDrv3, 50 }, { pHitSat, -100 }, { pSus0, 10 }, { pSus1, 10 }, { pSus2, 10 }, { pSus3, 10 }, { pType0, 0 }, { pType1, 0 }, { pType2, 0 }, { pType3, 0 }, { pIntens, 30 }, { pBusy, 10 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 55 }, { pSatPos, 0 }, { pSatMix, 85 } } },
            { "Pistol Shot",   { { pWeapon, 1 }, { pIntens, 60 }, { pBusy, 20 }, { pType2, 2 }, { pType3, 1 }, { pHitSat, 60 }, { pRange, 15 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 } } },
            { "Rifle Burst",   { { pWeapon, 2 }, { pIntens, 70 }, { pBusy, 60 }, { pSus0, -10 }, { pType1, 2 }, { pHitSat, 50 }, { pFast, 0.5 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pSlow, 40 } } },
            { "Shotgun Blast", { { pWeapon, 3 }, { pIntens, 85 }, { pBusy, 30 }, { pType0, 1 }, { pType1, 2 }, { pHitSat, 70 }, { pRange, 18 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 } } },
            { "Sword Ring",    { { pWeapon, 4 }, { pIntens, 65 }, { pBusy, 10 }, { pType2, 3 }, { pType3, 3 }, { pHitSat, -30 }, { pSlow, 80 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f } } },
            { "Big Explosion", { { pWeapon, 5 }, { pIntens, 90 }, { pBusy, 40 }, { pType0, 1 }, { pType1, 1 }, { pHitSat, 50 }, { pLfe, 1 }, { pRange, 18 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 } } },
            { "Light to Heavy Hit", { { pWeapon, 0 }, { pIntens, 50 }, { pType1, 1 }, { pType2, 1 }, { pHitSat, 30 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pBusy, 10 } } },
            // 1.6.0: presets that use Depth, a Custom intensity map and Busy Mix
            { "Half-Depth Drum Bus", { { pAtk0, 20 }, { pAtk1, 25 }, { pAtk2, 30 }, { pAtk3, 20 }, { pDrv0, 15 }, { pDrv1, 15 }, { pDrv2, 20 }, { pDrv3, 10 }, { pDepth0, 50 }, { pDepth1, 60 }, { pDepth2, 80 }, { pDepth3, 40 }, { pStMode, 1 }, { pSatMix, 70 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatPos, 0 }, { pHitSat, 20 }, { pIntens, 30 }, { pBusy, 10 } } },
            { "Custom Map: Creature Hit", { { pWeapon, 0 }, { pIntens, 60 }, { pIgA0, 40 }, { pIgA1, 50 }, { pIgA2, 30 }, { pIgA3, 10 }, { pIgS0, 20 }, { pIgS1, 10 }, { pIgS2, -10 }, { pIgS3, -20 },
                                            { pIgD0, 50 }, { pIgD1, 40 }, { pIgD2, 20 }, { pIgD3, 0 }, { pIgL0, 20 }, { pIgL1, 10 }, { pIgL2, 0 }, { pIgL3, -10 }, { pType0, 1 }, { pType1, 1 }, { pBusy, 30 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 } } },
            { "Rapid Fire Rifle", { { pWeapon, 2 }, { pIntens, 70 }, { pBusy, 70 }, { pHitSat, 40 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 } } },
            // 1.10.0: the Clip and Fuzz saturators, more for music, post and games
            { "Clip the Snare",     { { pAtk1, 30 }, { pAtk2, 60 }, { pAtk3, 30 }, { pSus1, -15 }, { pSus2, -10 }, { pDrv1, 25 }, { pDrv2, 45 }, { pDrv3, 15 }, { pType1, 4 }, { pType2, 4 }, { pType3, 0 }, { pHitSat, 70 }, { pLvl2, -1 }, { pX2, 1200 }, { pX1, 120 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatPos, 0 }, { pSatMix, 85 }, { pIntens, 30 }, { pBusy, 10 } } },
            { "808 Clip",           { { pAtk0, 35 }, { pSus0, 15 }, { pDrv0, 55 }, { pDrv1, 30 }, { pType0, 4 }, { pType1, 4 }, { pX1, 120 }, { pHitSat, 30 }, { pLvl0, -2 }, { pSatMix, 85 }, { pX2, 700 }, { pX3, 4000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 55 }, { pIntens, 30 }, { pBusy, 10 } } },
            { "Fuzz Guitar Edge",   { { pAtk1, 20 }, { pAtk2, 35 }, { pDrv1, 30 }, { pDrv2, 55 }, { pDrv3, 20 }, { pType1, 1 }, { pType2, 5 }, { pType3, 0 }, { pSatMix, 70 }, { pLvl2, -2 }, { pX2, 1400 }, { pX3, 5500 }, { pX1, 140 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatPos, 0 }, { pHitSat, 10 } } },
            { "Room Mic Smash",     { { pAtk0, 30 }, { pAtk1, 40 }, { pAtk2, 40 }, { pAtk3, 20 }, { pSus0, 30 }, { pSus1, 35 }, { pSus2, 30 }, { pSus3, 20 }, { pDrv0, 40 }, { pDrv1, 50 }, { pDrv2, 50 }, { pDrv3, 30 }, { pType0, 4 }, { pType1, 4 }, { pType2, 4 }, { pType3, 0 }, { pMix, 50 }, { pLvl0, -3 }, { pLvl1, -3 }, { pLvl2, -3 }, { pLvl3, -3 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 14 }, { pFloor, -64 }, { pFast, 0.8f }, { pSlow, 55 }, { pHitSat, -20 }, { pIntens, 30 }, { pBusy, 10 } } },
            { "Bass DI Grit",       { { pAtk0, 10 }, { pAtk1, 25 }, { pSus0, 5 }, { pDrv0, 20 }, { pDrv1, 45 }, { pDrv2, 25 }, { pType0, 1 }, { pType1, 5 }, { pType2, 2 }, { pX1, 100 }, { pX2, 700 }, { pSatMix, 75 }, { pLvl1, -2 }, { pX3, 4000 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 55 }, { pSatPos, 0 }, { pHitSat, 10 } } },
            { "Breakbeat Fuzz",     { { pAtk0, 25 }, { pAtk1, 35 }, { pAtk2, 45 }, { pAtk3, 35 }, { pSus0, -10 }, { pSus1, -15 }, { pSus2, -15 }, { pSus3, -10 }, { pDrv1, 40 }, { pDrv2, 50 }, { pDrv3, 30 }, { pType1, 5 }, { pType2, 5 }, { pType3, 4 }, { pMix, 70 }, { pLvl2, -2 }, { pLvl3, -2 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatPos, 0 }, { pSatMix, 85 }, { pHitSat, 20 }, { pIntens, 30 }, { pBusy, 10 } } },
            { "Crisp Footsteps",    { { pAtk0, -10 }, { pAtk1, 15 }, { pAtk2, 35 }, { pAtk3, 30 }, { pSus0, -10 }, { pSus1, -20 }, { pSus2, -25 }, { pSus3, -20 }, { pDrv2, 10 }, { pType2, 0 }, { pX1, 180 }, { pX2, 1500 }, { pRange, 10 }, { pX3, 5000 }, { pSpeed, 58 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatPos, 0 }, { pSatMix, 85 }, { pHitSat, 20 }, { pIntens, 30 }, { pBusy, 10 } } },
            { "Door Slam Weight",   { { pAtk0, 45 }, { pAtk1, 30 }, { pAtk2, 10 }, { pSus0, -15 }, { pSus1, -20 }, { pSus2, -10 }, { pDrv0, 30 }, { pDrv1, 15 }, { pType0, 1 }, { pType1, 0 }, { pHitSat, 50 }, { pLvl0, -1 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatPos, 0 }, { pSatMix, 85 }, { pIntens, 30 }, { pBusy, 10 } } },
            { "Trailer Hit Clip",   { { pAtk0, 50 }, { pAtk1, 50 }, { pAtk2, 40 }, { pAtk3, 25 }, { pSus0, 10 }, { pDrv0, 45 }, { pDrv1, 40 }, { pDrv2, 30 }, { pDrv3, 10 }, { pType0, 4 }, { pType1, 4 }, { pType2, 1 }, { pHitSat, 80 }, { pLfe, 1 }, { pRear, 70 }, { pLvl0, -3 }, { pLvl1, -3 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 55 }, { pIntens, 30 }, { pBusy, 10 } } },
            { "Soft Dialogue Edges", { { pAtk1, -10 }, { pAtk2, -20 }, { pAtk3, -25 }, { pSus2, 5 }, { pDrv1, 10 }, { pType1, 1 }, { pX1, 180 }, { pX2, 2200 }, { pX3, 7000 }, { pSatMix, 60 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 55 }, { pSatPos, 0 }, { pHitSat, 10 }, { pDepth3, 90 } } },
            { "Punch Impact Clip",  { { pWeapon, 0 }, { pIntens, 55 }, { pAtk0, 30 }, { pAtk1, 40 }, { pAtk2, 30 }, { pDrv0, 25 }, { pDrv1, 30 }, { pType0, 4 }, { pType1, 4 }, { pHitSat, 60 }, { pBusy, 20 }, { pOutput, -3 }, { pX1, 120 }, { pX2, 1100 }, { pX3, 5000 }, { pSpeed, 58 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 } } },
            { "Creature Roar Fuzz", { { pSus0, 15 }, { pSus1, 25 }, { pSus2, 20 }, { pDrv1, 40 }, { pDrv2, 50 }, { pType1, 1 }, { pType2, 5 }, { pHitSat, -40 }, { pIntens, 40 }, { pSatMix, 80 }, { pLvl2, -2 }, { pOutput, -4 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pRange, 14 }, { pFloor, -64 }, { pFast, 0.8f }, { pSlow, 55 }, { pSatPos, 0 } } },
            { "Magic Zap Fold",     { { pAtk2, 40 }, { pAtk3, 60 }, { pSus3, -20 }, { pDrv2, 40 }, { pDrv3, 60 }, { pType2, 3 }, { pType3, 3 }, { pHitSat, 60 }, { pIntens, 50 }, { pLvl3, -3 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f }, { pSlow, 40 }, { pSatPos, 0 }, { pSatMix, 85 } } },
            { "Heavy Melee",        { { pWeapon, 4 }, { pIntens, 75 }, { pBusy, 25 }, { pType0, 1 }, { pType1, 4 }, { pType2, 2 }, { pHitSat, 50 }, { pSlow, 60 }, { pX1, 140 }, { pX2, 1000 }, { pX3, 4500 }, { pSpeed, 45 }, { pRange, 10 }, { pFloor, -58 }, { pFast, 0.8f } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pGDist: return "How far the sound is from the listener, the same on every console: 0 is untouched, 20 is 2 m, 40 is 4 m, 60 is 8 m, 80 is 16 m, 100 is 32 m. Farther is quieter (-2.5 dB a doubling), duller (air takes the top) and has a little more room and echo; a change glides over about half a second.";
            case pAtk0: case pAtk1: case pAtk2: case pAtk3: return "How much the start of every sound in this band is turned up (positive) or softened (negative). The attack is found as the fast level running ahead of the slow one, so there is no threshold to set.";
            case pSus0: case pSus1: case pSus2: case pSus3: return "How much of this band's body and tail is turned up (positive) or dried out (negative). It leaves the start of a hit alone and does not lift the noise floor (see Lift Floor on the Extras page).";
            case pDrv0: case pDrv1: case pDrv2: case pDrv3: return "How hard this band is saturated. The make-up gain is set for a loud sound (a -12 dBFS tone keeps about its level), so on loud material the dial changes the colour more than the loudness; quiet sound comes up a lot as it is driven (a -30 dBFS tone by about 19 dB at Drive 100).";
            case pLvl0: case pLvl1: case pLvl2: case pLvl3: return "This band's level after the shaper and the saturator.";
            case pX1: return "Where the Low band ends and the Low Mid band begins (a 24 dB per octave Linkwitz-Riley split: the bands add back flat).";
            case pX2: return "Where the Low Mid band ends and the High Mid band begins.";
            case pX3: return "Where the High Mid band ends and the High band begins.";
            case pSpeed: return "How quickly the shaper reacts, in all bands. Faster catches shorter clicks, slower works on the larger swing of a phrase. It is greyed while no band is being shaped.";
            case pDrvAll: return "Adds this much to the Drive of all four bands; their own dials stay where they are. A band stops at 100 (MAX), the others keep rising. What it adds is held to about the same loudness, so you hear the tone and not a jump in level. A band with Amount at 0 stays clean. A factory preset sets it back to 0.";
            case pMix: return "Dry to shaped. The dry sound is delayed and phase-matched to line up with the bands, so a blend does not comb at the crossovers.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter on every pair of channels).";
            case pType0: case pType1: case pType2: case pType3: return "The saturator in this band. Tape: smooth and symmetric (odd harmonics). Tube: lopsided, with even harmonics. Diode: a hard side and a soft side. Fold: the wave folds back on itself, a metallic edge. Clip: a hard clipper, flat tops. Fuzz: part rectified, an octave and a buzz. The colours change the tone with far less distortion. Iron: thickness. Velvet: loud highs rounded off. Halo: shine, octaves only. Click to pick from the pictures.";
            case pSolo0: case pSolo1: case pSolo2: case pSolo3: return "Hear this band alone (several can be soloed together).";
            case pMute0: case pMute1: case pMute2: case pMute3: return "Silence this band.";
            case pDepth0: case pDepth1: case pDepth2: case pDepth3: return "How much of this band's Attack, Sustain and Drive is applied: 0 leaves the band as it is, 100 is the dial settings in full.";
            case pSatPos: return "Whether the saturator comes before the shaper (it saturates the sound as it is, then the shaper works on the result) or after it (a boosted transient is driven harder).";
            case pHitSat: return "Where in each sound the Drive works. Up (HITS): it bites on the attack and eases off in the tail. Down (TAILS): it works on the tail and leaves the attack clean. In the middle (EVENLY) it is the same all through. It needs some Drive on a band.";
            case pSatMix: return "How much of the saturation is mixed in: 0 is none, 100 is all of it. Attack, Sustain and Level are not affected.";
            case pOver: return "Runs the saturators at four times the sample rate, so the new highs do not fold back as a harsh alias. Costs more CPU.";
            case pRange: return "The most a band can be turned up or down by Attack or Sustain at 100 %. Turn this up when 100 % is not enough.";
            case pFloor: return "Below this level Sustain leaves the sound alone, so quiet room noise is not pulled up between hits.";
            case pFast: return "How soon a hit is noticed: the shorter, the sooner Attack starts to work on it. Shaper Speed on the main page scales it.";
            case pSlow: return "How long a hit counts as a hit. Longer: more of the sound belongs to Attack, and Sustain takes over later. Shaper Speed on the main page scales it.";
            case pStMode: return "Linked: every channel gets the same gain, so the stereo image holds. Dual: each channel is shaped alone. Mid / Side: the middle and the sides are shaped alone.";
            case pCentre: return "On a 5.1 or 7.1 track: how much of the shaping the centre channel gets.";
            case pRear: return "On a 5.1 or 7.1 track: how much of the shaping the surround and rear channels get.";
            case pLfe: return "Also shape the subwoofer channel, the LFE (it goes through the same bands). Off passes it untouched.";
            case pIntens: return "How heavy the hit is, from 0 (the sound as set on the main page) to 100 (the whole Intensity map applied). One value for the game to drive: the attack, the body, the drive and the level of every band move together.";
            case pWeapon: return "Which Intensity map is used. Custom is the sixteen cells you set; the others are maps built for a pistol, a rifle, a shotgun, a sword and an explosion.";
            case pBusy: return "Keeps the low end tight in a busy mix. It counts the hits of the last two seconds and the faster they come, the more the low bands' tails are shortened, so a firefight does not turn to mud. 0 is off.";
            case pIgA0: case pIgA1: case pIgA2: case pIgA3: return "How far this band's Attack moves at Intensity 100 (Custom map).";
            case pIgS0: case pIgS1: case pIgS2: case pIgS3: return "How far this band's Sustain moves at Intensity 100 (Custom map).";
            case pIgD0: case pIgD1: case pIgD2: case pIgD3: return "How far this band's Drive moves at Intensity 100 (Custom map).";
            case pIgL0: case pIgL1: case pIgL2: case pIgL3: return "How far this band's Level moves at Intensity 100 (Custom map; 100 is +6 dB).";
            case pDelta: return "Listen to what the plugin adds or takes away: the shaped sound minus the dry sound.";
            default: return "";
        }
    }
    // The preset menu's groups, one letter per preset above, in order: '-' at the top (Init), M Music, P Post and mix, G Game and design
    // (SkPresetMenu.h). Add a letter when a preset is added: a string of the wrong length leaves the menu flat.
    inline const char* presetGroups() { return "-MMMPPMMMMMMMMMMMPPPMPMMPPPPGGGGGGGGMGG" "MMMMMMPPPPGGGG"; }
}
