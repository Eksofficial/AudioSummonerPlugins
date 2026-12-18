#pragma once

// Vessel parameter table, liquids, presets and help.

#include "SkParams.h"

namespace vsl
{
    enum ParamIndex
    {
        // Tone (the water EQ)
        pAmount, pFocus, pThreshold, pRange, pBands, pLift,
        // The tank
        pLiquid, pSpeed, pCross1, pCross2, pWall3, pWalls, pWallHeight, pWallLeak,
        // Dynamics (three zones)
        pLoudness, pSquash, pDynThresh, pSplash, pPool, pHush, pLow, pMid, pHigh,
        // Finish
        pHeat, pHeatStyle, pSizzle, pStorm, pMix, pOutput, pCeiling, pListen,
        pTake,   // 1.5: the master Remove <-> Add
        pZSplash, pZPool = pZSplash + 3,   // 2.0.0 (Shroom folded in): each zone's own Splash and Pool, added to the master ones
        pPush = pZPool + 3, pClip,   // 2.1.0 (like Matterize): gain into the squash and the ceiling, and a soft clip at the ceiling
        pMaterials, pMaterial,        // 2.4.0: the vessel holds a material (sand, dirt...) instead of a liquid
        pMatch,                       // 2.8.0: Match, the output is held at the loudness of the input (turned up or down)
        pShapeLow, pShapeBody, pShapePresence, pShapeAir,   // 2.9.0: a plain four-band EQ that always does what it says
        kNumParams = pShapeAir + 1
    };

    // UI events (Dsp::event)
    enum Event { evPour = 0, evScoop, evStir, evFlatten };

    inline const char* const kBandNames[] = { "32 bands", "64 bands" };

    // A liquid (what fills the vessel) sets how the water moves (Tone) and how the zones breathe (Dynamics).
    struct Liquid
    {
        const char* name;
        double envMul;               // detector time multiplier
        double attMs, relMs;         // gain falls / recovers: settle time of the gain spring
        double zeta;                 // < 1 snaps (heavy), > 1 creeps (thick)
        double c2Mul, dampMul, speedMul;   // tank: wave coupling, damping, tide speed
        // 2.4.0, materials only (a liquid leaves them 0 and moves exactly as before):
        double stick = 0.0;          // static friction: the gain holds until the target is this many dB away, then slips
        double repose = 0.0;         // 0..1: the release is fast while far from rest and settles slowly near it, like a pile collapsing
        double grain = 0.0;          // 0..1: level-dependent grit on the gain while it is working
    };
    inline const Liquid kLiquids[] =
    {
        { "Font",       1.0,   6.0,  140.0, 0.85, 1.0, 1.0, 1.0 },
        { "Chrism",     1.5,  15.0,  300.0, 1.10, 0.6, 1.5, 0.6 },
        { "Mead",       2.0,  40.0,  700.0, 1.80, 0.2, 3.0, 0.35 },
        { "Quicksilver", 0.6,   1.5,   60.0, 0.45, 1.8, 0.3, 1.6 },
        { "Elixir",     0.5,   2.0,   80.0, 0.70, 1.2, 0.5, 1.4 },
        { "Ichor",      0.8,   3.0,  100.0, 0.60, 0.25, 1.0, 1.0 },
        { "Pitch",      4.0, 120.0, 2500.0, 2.50, 0.1, 4.0, 0.12 },
    };
    constexpr int kNumLiquids = 7;
    // Materials (2.4.0): the same tank and zones, but the gain moves like a heap: it sticks, slips and settles
    inline const Liquid kMaterials[] =
    {
        //            env   att   rel   zeta  c2   damp  speed  stick repose grain
        { "Sand",       0.8,  4.0,   90.0, 0.90, 0.8, 1.2, 1.0,  0.4, 0.6, 0.10 },
        { "Dirt",       1.8, 25.0,  450.0, 1.60, 0.25, 2.8, 0.45, 1.2, 0.3, 0.03 },
        { "Gravel",     0.9,  8.0,  160.0, 0.70, 1.0, 0.9, 1.1,  1.5, 0.7, 0.35 },
        { "Clay",       3.0, 60.0, 1200.0, 2.20, 0.15, 3.5, 0.25, 2.0, 0.2, 0.0 },
        { "Rock",       0.6,  1.5,  220.0, 0.50, 1.9, 0.25, 1.3, 2.5, 0.5, 0.0 },
        { "Iron filings", 0.5, 2.0,  70.0, 0.60, 1.5, 0.4, 1.5,  0.8, 0.4, 0.50 },
    };
    constexpr int kNumMaterials = 6;
    inline const char* const kMaterialNames[] = { "Sand", "Dirt", "Gravel", "Clay", "Rock", "Iron filings" };
    inline const char* const kHeatNames[] = { "Ember", "Brand", "Chalice" };
    inline const char* const kLiquidNames[] = { "Font", "Chrism", "Mead", "Quicksilver", "Elixir", "Ichor", "Pitch" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("amount",    "Tame / Emphasize", -100.0f, 100.0f, 1.0f, -40.0f, 0, "%"),
        sk::cont   ("focus",     "Focus",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("threshold", "Tone Threshold", 0.0f, 12.0f, 0.1f, 3.0f, 1, "dB"),
        sk::cont   ("range",     "Range",       3.0f, 36.0f, 0.1f, 12.0f, 1, "dB"),
        sk::choice ("bands",     "Bands",       kBandNames, 0),
        sk::toggle ("lift",      "Lift Cool Bands", false),

        sk::choice ("liquid",    "Liquid",      kLiquidNames, 0),
        sk::cont   ("speed",     "Speed",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("cross1",    "Zone 1 | 2",  60.0f, 1000.0f, 1.0f, 250.0f, 0, "Hz", 250.0f),
        sk::cont   ("cross2",    "Zone 2 | 3",  1000.0f, 10000.0f, 1.0f, 2500.0f, 0, "Hz", 3000.0f),
        sk::cont   ("wall3",     "Extra Wall",  0.0f, 20000.0f, 1.0f, 0.0f, 0, "Hz", 1000.0f),
        sk::toggle ("walls",     "Walls In Tank", true),
        sk::cont   ("wallHeight","Wall Height", 55.0f, 100.0f, 1.0f, 90.0f, 0, "%"),
        sk::cont   ("wallLeak",  "Wall Leak",   0.0f, 100.0f, 1.0f, 12.0f, 0, "%"),

        sk::cont   ("loudness",  "Loudness",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("squash",    "Squash",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("dynThresh", "Squash Threshold", -48.0f, 0.0f, 0.5f, -18.0f, 1, "dB"),
        sk::cont   ("splash",    "Splash",      -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pool",      "Pool",        -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("hush",      "Hush",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("low",       "Zone 1 Push", -24.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("mid",       "Zone 2 Push", -24.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("high",      "Zone 3 Push", -24.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),

        sk::cont   ("heat",      "Heat",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("heatStyle", "Heat Style",  kHeatNames, 0),
        sk::cont   ("sizzle",    "Sizzle",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("storm",     "Storm",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("mix",       "Mix",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",    "Output",      -36.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",   "Ceiling",     -12.0f, 0.0f, 0.1f, -0.3f, 1, "dB"),
        sk::toggle ("listen",    "Hear Change", false),
        sk::cont   ("take",      "Remove / Add", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("zsplash1",  "Zone 1 Splash", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"), sk::cont ("zsplash2", "Zone 2 Splash", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"), sk::cont ("zsplash3", "Zone 3 Splash", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("zpool1",    "Zone 1 Pool", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"), sk::cont ("zpool2", "Zone 2 Pool", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"), sk::cont ("zpool3", "Zone 3 Pool", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("push",      "Push",        0.0f, 30.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("clip",      "Clip",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("materials", "Materials",   false),
        sk::choice ("material",  "Material",    kMaterialNames, 0),
        sk::toggle ("match",     "Match",       false),
        sk::cont   ("shapeLow",  "Shape Low",    -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("shapeBody", "Shape Body",   -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("shapePres", "Shape Presence", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("shapeAir",  "Shape Air",    -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        // One idea each, named for what it does. Every preset is level-matched to the input (Output) except the Loud ones, and measured in tests/t_presets.cpp.
        static const std::vector<sk::Preset> p =
        {
            { "Vessel",                   {} },
            // 2.0.0: every preset is pushed to the end of what it does (Output refitted by tests/t_calib.cpp)
            { "Tame: Even Out", { { pAmount, -100 }, { pFocus, 5 }, { pThreshold, 0.5f }, { pRange, 30 }, { pSpeed, 100 }, { pMatch, 1 }, { pWallLeak, 25 }, { pWallHeight, 85 } } },
            { "Tame: Spikes Only", { { pAmount, -100 }, { pFocus, 100 }, { pThreshold, 1.5f }, { pRange, 30 }, { pSpeed, 90 }, { pMatch, 1 }, { pBands, 1 }, { pWallLeak, 5 }, { pWallHeight, 95 }, { pOutput, 0.2f }} },
            { "Tame: Harsh Highs", { { pAmount, 0 }, { pCross1, 1000 }, { pCross2, 3000 }, { pHigh, 20 }, { pSquash, 100 }, { pDynThresh, -36 }, { pLiquid, 0 }, { pMatch, 1 }, { pWallLeak, 20 }, { pShapePresence, -4 }, { pShapeAir, -3 }, { pOutput, 0.4f }} },
            { "Emphasize: Presence", { { pAmount, 100 }, { pFocus, 15 }, { pThreshold, 1 }, { pRange, 30 }, { pSpeed, 100 }, { pMatch, 1 }, { pLift, 1 }, { pWallLeak, 20 }, { pShapePresence, 5 }, { pShapeAir, 2.5f }, { pShapeBody, -1.5f }, { pOutput, -2.6f }} },
            { "Emphasize: Air", { { pAmount, 0 }, { pCross2, 6000 }, { pHigh, 6 }, { pSizzle, 100 }, { pLiquid, 4 }, { pMatch, 1 }, { pLift, 1 }, { pWallLeak, 20 }, { pShapeAir, 10 }, { pShapePresence, 2 }, { pOutput, 0 }} },
            { "Glue: Light", { { pAmount, 0 }, { pSquash, 45 }, { pDynThresh, -26 }, { pLiquid, 1 }, { pShapeLow, 1 }, { pShapeAir, 1.5f }, { pMatch, 1 }, { pOutput, 0.4f }} },
            { "Glue: Thick", { { pAmount, 0 }, { pSquash, 85 }, { pDynThresh, -34 }, { pLiquid, 2 }, { pShapeLow, 2 }, { pShapeBody, 1.5f }, { pMatch, 1 }, { pOutput, 0.4f }} },
            { "Level: Even It Out", { { pAmount, 0 }, { pSquash, 100 }, { pDynThresh, -42 }, { pLoudness, 50 }, { pLiquid, 0 }, { pOutput, 21 } } },
            { "Punch: Sharper Hits", { { pAmount, 0 }, { pSplash, 100 }, { pPool, -35 }, { pShapePresence, 2.5f }, { pShapeLow, 2 }, { pMatch, 1 }, { pOutput, 0.3f }} },
            { "Punch: Softer Hits", { { pAmount, 0 }, { pSplash, -100 }, { pPool, 0 }, { pShapeAir, -2 }, { pMatch, 1 }, { pOutput, -0.1f }} },
            { "Tails: Longer", { { pAmount, 0 }, { pPool, 100 }, { pSplash, -30 }, { pLiquid, 2 }, { pShapeBody, 1.5f }, { pMatch, 1 } } },
            { "Tails: Tighter", { { pAmount, 0 }, { pPool, -100 }, { pHush, 35 }, { pZPool, -60 }, { pZPool + 1, -60 }, { pZPool + 2, -60 }, { pLiquid, 3 }, { pSplash, 40 }, { pMatch, 1 }, { pOutput, 0 }} },
            { "Clean: Remove Noise", { { pAmount, 0 }, { pHush, 100 }, { pOutput, 0 } } },
            { "Loud: Safe", { { pAmount, 0 }, { pLoudness, 75 }, { pSquash, 50 }, { pDynThresh, -26 }, { pHeat, 25 }, { pCeiling, -1 }, { pLiquid, 2 }, { pOutput, 6.6f } } },
            { "Loud: Slam", { { pAmount, 0 }, { pLoudness, 100 }, { pSquash, 100 }, { pDynThresh, -36 }, { pSplash, 50 }, { pPush, 8 }, { pClip, 30 }, { pHeat, 60 }, { pHeatStyle, 1 }, { pLiquid, 3 }, { pOutput, 15.1f } } },
            { "Warm: Tape", { { pAmount, 0 }, { pHeat, 35 }, { pHeatStyle, 2 }, { pLow, 6 }, { pHigh, -8 }, { pSquash, 30 }, { pLiquid, 1 }, { pShapeLow, 4 }, { pShapeBody, 2 }, { pShapeAir, -3 }, { pOutput, 0.3f } } },
            { "Grit: Overdrive", { { pAmount, 0 }, { pHeat, 100 }, { pHeatStyle, 0 }, { pSizzle, 40 }, { pClip, 40 }, { pPush, 6 }, { pOutput, -5 } } },
            { "Big: Nice", { { pAmount, 0 }, { pLoudness, 60 }, { pLiquid, 1 }, { pHeat, 20 }, { pSplash, 35 }, { pShapeLow, 2 }, { pShapeAir, 2.5f }, { pCeiling, -2 }, { pOutput, -4.8f } } },
            { "Big: Push", { { pAmount, 0 }, { pLoudness, 85 }, { pLiquid, 0 }, { pHeat, 45 }, { pSplash, 70 }, { pClip, 25 }, { pShapeLow, 3 }, { pShapePresence, 1.5f }, { pShapeAir, 3 }, { pCeiling, -1 }, { pOutput, -3.8f } } },
            { "Big: Stress", { { pAmount, 0 }, { pLoudness, 100 }, { pLiquid, 3 }, { pHeat, 100 }, { pSizzle, 30 }, { pSplash, 60 }, { pClip, 40 }, { pShapeLow, 3 }, { pCeiling, -1 }, { pOutput, 0.4f } } },
            { "Big: Lows", { { pAmount, 0 }, { pLoudness, 80 }, { pCross1, 150 }, { pLow, 24 }, { pMid, -12 }, { pHigh, -12 }, { pShapeLow, 9 }, { pShapeBody, 2 }, { pCeiling, -1 }, { pOutput, -5.7f } } },
            { "Big: Mids", { { pAmount, 0 }, { pLoudness, 80 }, { pCross1, 200 }, { pCross2, 3500 }, { pLiquid, 1 }, { pLow, -12 }, { pMid, 24 }, { pHigh, -12 }, { pCeiling, -1 }, { pOutput, -4.2f } } },
            { "Big: Highs", { { pAmount, 0 }, { pLoudness, 80 }, { pCross2, 5000 }, { pLiquid, 4 }, { pLow, -12 }, { pMid, -12 }, { pHigh, 24 }, { pSizzle, 60 }, { pShapeAir, 8 }, { pShapePresence, 3 }, { pCeiling, -1 }, { pOutput, -3.6f } } },
            { "Big: Quiet Floor", { { pAmount, 0 }, { pLoudness, 80 }, { pHush, 85 }, { pHeat, 25 }, { pCeiling, -1 }, { pOutput, -5 } } },
            { "Big: Small Sound Bigger", { { pAmount, 0 }, { pLoudness, 100 }, { pLiquid, 2 }, { pHeat, 70 }, { pHeatStyle, 2 }, { pSizzle, 50 }, { pCeiling, -1 }, { pOutput, -2.4f } } },
            // per zone (Shroom folded in): the front and the tail of each hit, one third of the spectrum at a time
            { "Zones: Kick Thump, Snare Snap", { { pAmount, 0 }, { pZSplash, 80 }, { pZSplash + 1, 30 }, { pZSplash + 2, 100 }, { pZPool, -60 }, { pZPool + 2, -100 }, { pOutput, 0 } } },
            { "Loud: Wall", { { pAmount, 0 }, { pPush, 24 }, { pClip, 70 }, { pLoudness, 100 }, { pSquash, 80 }, { pDynThresh, -36 }, { pHeat, 30 }, { pLiquid, 3 }, { pCeiling, -1 }, { pOutput, 10.9f } } },
            { "Loud: Clipped Hit", { { pAmount, 0 }, { pPush, 12 }, { pClip, 100 }, { pSplash, 60 }, { pSquash, 40 }, { pDynThresh, -30 }, { pLiquid, 3 }, { pCeiling, -1 }, { pOutput, 10.3f } } },
            { "Morph: Breathing EQ", { { pAmount, -70 }, { pFocus, 20 }, { pRange, 24 }, { pSpeed, 80 }, { pLiquid, 3 }, { pMatch, 1 }, { pWallLeak, 30 }, { pWallHeight, 80 } } },
            { "Morph: Chasing Peaks", { { pAmount, 90 }, { pFocus, 85 }, { pThreshold, 1 }, { pRange, 30 }, { pSpeed, 100 }, { pLiquid, 3 }, { pMatch, 1 }, { pWallLeak, 8 }, { pOutput, -1.5f }} },
            { "Morph: Slow Tide", { { pAmount, -60 }, { pFocus, 30 }, { pRange, 24 }, { pSpeed, 12 }, { pLiquid, 2 }, { pLift, 1 }, { pWallLeak, 10 }, { pMatch, 1 }, { pOutput, 0.3f }} },
            { "Morph: Spectral Seesaw", { { pAmount, 100 }, { pFocus, 0 }, { pThreshold, 1 }, { pRange, 30 }, { pSpeed, 70 }, { pLiquid, 4 }, { pWallLeak, 60 }, { pWallHeight, 70 }, { pMatch, 1 }, { pOutput, -0.2f }} },
            { "Morph: Tone Follows Hits", { { pAmount, 70 }, { pFocus, 60 }, { pRange, 24 }, { pSpeed, 100 }, { pLiquid, 3 }, { pSplash, 35 }, { pPool, 25 }, { pShapePresence, 1.5f }, { pMatch, 1 }, { pOutput, -0.1f }} },
            { "Morph: Frozen Walls", { { pAmount, -80 }, { pFocus, 50 }, { pRange, 36 }, { pSpeed, 40 }, { pLiquid, 5 }, { pWallLeak, 0 }, { pWallHeight, 100 }, { pLift, 1 }, { pMatch, 1 }, { pOutput, 1.1f }} },
            { "Morph: Stormy Mood", { { pAmount, 60 }, { pFocus, 70 }, { pRange, 30 }, { pSpeed, 60 }, { pLiquid, 6 }, { pStorm, 70 }, { pShapeAir, 3 }, { pShapeLow, 2 }, { pMatch, 1 }, { pOutput, 0.3f }} },
            { "Zones: Long Low, Dry Top",     { { pAmount, 0 }, { pZPool, 100 }, { pZPool + 1, 0 }, { pZPool + 2, -100 }, { pZSplash + 2, 40 }, { pOutput, 0 } } },
            { "Take Away", { { pAmount, 0 }, { pTake, -100 }, { pFocus, 50 }, { pSpeed, 100 }, { pThreshold, 0.5f }, { pRange, 36 }, { pMatch, 1 }, { pBands, 1 }, { pWallLeak, 10 }, { pOutput, 0.8f }} },
            { "Give Life", { { pAmount, 0 }, { pTake, 100 }, { pFocus, 50 }, { pSpeed, 100 }, { pThreshold, 0.5f }, { pRange, 36 }, { pMatch, 1 }, { pWallLeak, 10 }, { pOutput, 0.2f }} },
            { "Storm: Rolling", { { pAmount, -20 }, { pStorm, 70 }, { pLiquid, 2 }, { pSpeed, 15 }, { pOutput, -1.4f }, { pWallLeak, 40 } } },
            { "Storm: Whiplash", { { pAmount, 0 }, { pStorm, 100 }, { pLiquid, 3 }, { pOutput, -2.7f }, { pWallLeak, 5 } } },
            { "Voice: Telephone", { { pAmount, 0 }, { pCeiling, -2 }, { pCross1, 400 }, { pCross2, 3200 }, { pLow, -24 }, { pMid, 6 }, { pHigh, -24 }, { pSquash, 60 }, { pHeat, 40 }, { pHeatStyle, 1 }, { pOutput, 4.7f } } },
            // 2.6.0: milder and sideways settings: gentle tone and glue, parallel (Mix), the slow and the narrow liquids, a bass split, a lower ceiling, a subtle Storm, the extra wall
            { "Gentle: Smooth Tone", { { pAmount, -50 }, { pFocus, 20 }, { pThreshold, 1.5 }, { pRange, 10 }, { pSpeed, 40 }, { pLiquid, 1 }, { pOutput, 2.9f }, { pWallLeak, 30 } } },
            { "Gentle: Presence Touch", { { pAmount, 60 }, { pFocus, 20 }, { pThreshold, 1.5 }, { pRange, 8 }, { pSpeed, 50 }, { pLiquid, 4 }, { pOutput, -2.9f } } },
            { "Gentle: Glue Whisper", { { pAmount, 0 }, { pSquash, 10 }, { pDynThresh, -14 }, { pLiquid, 0 }, { pOutput, 0.4f } } },
            { "Parallel: Glue", { { pAmount, 0 }, { pSquash, 100 }, { pDynThresh, -30 }, { pLiquid, 0 }, { pMix, 55 }, { pPush, 10 }, { pOutput, 6.5f } } },
            { "Parallel: Heat", { { pAmount, 0 }, { pHeat, 100 }, { pHeatStyle, 0 }, { pSizzle, 40 }, { pMix, 70 }, { pOutput, 1.8f } } },
            { "Tame: Resonance Hunter", { { pAmount, -85 }, { pFocus, 100 }, { pThreshold, 2 }, { pRange, 20 }, { pSpeed, 70 }, { pBands, 1 }, { pLiquid, 5 }, { pWallLeak, 5 }, { pMatch, 1 }, { pOutput, 0.1f }} },
            { "Tame: Notch Wall", { { pAmount, -60 }, { pFocus, 30 }, { pThreshold, 2 }, { pRange, 18 }, { pWall3, 3000 }, { pWallHeight, 70 }, { pWallLeak, 0 }, { pMatch, 1 }, { pOutput, 0.2f }} },
            { "Level: Slow Leveler", { { pAmount, 0 }, { pSquash, 70 }, { pDynThresh, -34 }, { pLoudness, 30 }, { pLiquid, 2 }, { pMatch, 1 }, { pOutput, 0.4f }} },
            { "Clean: Gentle Hush", { { pAmount, 0 }, { pHush, 65 }, { pOutput, 0 } } },
            { "Bass: Tight Low End", { { pAmount, 0 }, { pCross1, 120 }, { pCross2, 1000 }, { pLow, 6 }, { pSquash, 70 }, { pDynThresh, -30 }, { pZPool, -50 }, { pLiquid, 3 }, { pOutput, 11.3f } } },
            { "Bass: Sub Lift", { { pAmount, 0 }, { pCross1, 100 }, { pLow, 10 }, { pLoudness, 40 }, { pHeat, 20 }, { pHeatStyle, 2 }, { pCeiling, -2 }, { pOutput, -6.7f } } },
            { "Dialogue: Even and Safe", { { pAmount, -30 }, { pCross1, 150 }, { pCross2, 4000 }, { pHush, 40 }, { pSquash, 50 }, { pDynThresh, -30 }, { pLoudness, 30 }, { pLiquid, 1 }, { pCeiling, -3 }, { pOutput, 10.7f } } },
            { "Voice: Warm Radio", { { pAmount, -20 }, { pCross1, 200 }, { pLow, 4 }, { pHigh, -6 }, { pHeat, 25 }, { pHeatStyle, 2 }, { pSquash, 40 }, { pLiquid, 1 }, { pOutput, 2.7f } } },
            { "Storm: Subtle", { { pAmount, -10 }, { pStorm, 25 }, { pLiquid, 1 }, { pSpeed, 40 }, { pOutput, 0.3f } } },
            // 2.9.0: the Shape EQ and the stronger transient layer: more extreme tones, fuller bus and drum settings, creative and loud ones
            { "Shape: Warm Bloom", { { pAmount, 0 }, { pShapeLow, 12 }, { pShapeBody, 6 }, { pShapeAir, -9 }, { pHeat, 20 }, { pHeatStyle, 2 }, { pSquash, 25 }, { pDynThresh, -24 }, { pLiquid, 1 }, { pMatch, 1 }, { pOutput, 0.3f }} },
            { "Shape: Smile Curve", { { pAmount, 0 }, { pShapeLow, 6 }, { pShapeBody, -3 }, { pShapePresence, -2 }, { pShapeAir, 6 }, { pMatch, 1 } } },
            { "Shape: Bright and Forward", { { pAmount, 0 }, { pShapePresence, 6 }, { pShapeAir, 5 }, { pShapeBody, -2 }, { pSizzle, 30 }, { pMatch, 1 } } },
            { "Shape: Dark Room", { { pAmount, 0 }, { pShapeAir, -12 }, { pShapePresence, -4 }, { pShapeLow, 3 }, { pPool, 40 }, { pMatch, 1 } } },
            { "Shape: Boxy Cleanup", { { pAmount, -50 }, { pFocus, 40 }, { pRange, 18 }, { pShapeBody, -8 }, { pShapePresence, 2 }, { pMatch, 1 } } },
            { "Shape: Telephone Slam", { { pAmount, 0 }, { pShapeLow, -18 }, { pShapeAir, -18 }, { pShapePresence, 12 }, { pShapeBody, 6 }, { pSquash, 70 }, { pDynThresh, -34 }, { pHeat, 40 }, { pHeatStyle, 1 }, { pOutput, 12.6f } } },
            { "Mix Bus: Glue and Gloss", { { pAmount, 0 }, { pSquash, 40 }, { pDynThresh, -24 }, { pLiquid, 1 }, { pShapeLow, 1.5f }, { pShapeAir, 2.5f }, { pHeat, 12 }, { pHeatStyle, 2 }, { pMatch, 1 }, { pOutput, 0.3f }} },
            { "Mix Bus: Fuller", { { pAmount, 0 }, { pLoudness, 45 }, { pSquash, 30 }, { pDynThresh, -26 }, { pSplash, 35 }, { pClip, 15 }, { pShapeLow, 3 }, { pShapeBody, 1 }, { pShapePresence, 1.5f }, { pShapeAir, 2 }, { pCeiling, -1 }, { pOutput, 5.2f } } },
            { "Mix Bus: Loud and Open", { { pAmount, 0 }, { pLoudness, 80 }, { pPush, 10 }, { pClip, 35 }, { pSplash, 55 }, { pShapeLow, 2 }, { pShapeAir, 3 }, { pHeat, 15 }, { pCeiling, -0.8f }, { pOutput, -6.2f } } },
            { "Mix Bus: Wide Open Air", { { pAmount, 0 }, { pShapeAir, 8 }, { pShapePresence, 2 }, { pSizzle, 40 }, { pLiquid, 4 }, { pMatch, 1 } } },
            { "Drums: Snap and Room", { { pAmount, 0 }, { pSplash, 100 }, { pPool, 50 }, { pZSplash + 2, 60 }, { pShapePresence, 4 }, { pShapeLow, 2 }, { pMatch, 1 }, { pOutput, 0.1f }} },
            { "Drums: Fat Kick", { { pAmount, 0 }, { pZSplash, 70 }, { pZPool, -30 }, { pShapeLow, 6 }, { pShapeBody, 2 }, { pSquash, 30 }, { pDynThresh, -26 }, { pMatch, 1 }, { pOutput, 0.4f }} },
            { "Drums: Crushed Room", { { pAmount, 0 }, { pSquash, 100 }, { pDynThresh, -40 }, { pLiquid, 3 }, { pPool, 100 }, { pMix, 40 }, { pPush, 8 }, { pLoudness, 60 }, { pClip, 40 }, { pOutput, 8.5f } } },
            { "Drums: Gated Tail", { { pAmount, 0 }, { pPool, -100 }, { pHush, 80 }, { pZPool, -80 }, { pZPool + 1, -80 }, { pSplash, 60 }, { pLiquid, 3 }, { pMatch, 1 }, { pOutput, -0.1f }} },
            { "Vocal: Upfront Pop", { { pAmount, 0 }, { pShapePresence, 8 }, { pShapeAir, 6 }, { pShapeBody, -5 }, { pSquash, 45 }, { pDynThresh, -28 }, { pHush, 20 }, { pSplash, 20 }, { pLiquid, 0 }, { pMatch, 1 }, { pOutput, 0.4f }} },
            { "Vocal: Warm Close", { { pAmount, 0 }, { pShapeLow, 9 }, { pShapeBody, 6 }, { pShapeAir, -10 }, { pSquash, 35 }, { pDynThresh, -28 }, { pLiquid, 1 }, { pHeat, 15 }, { pHeatStyle, 2 }, { pMatch, 1 }, { pOutput, 0.4f }} },
            { "Vocal: De-mud and Shine", { { pAmount, -50 }, { pFocus, 40 }, { pRange, 20 }, { pShapeBody, -5 }, { pShapeAir, 5 }, { pMatch, 1 } } },
            { "Creative: Broken Radio", { { pAmount, 0 }, { pShapeLow, -18 }, { pShapeAir, -14 }, { pShapePresence, 9 }, { pShapeBody, 5 }, { pHeat, 70 }, { pHeatStyle, 1 }, { pClip, 50 }, { pPush, 14 }, { pOutput, -8.9f } } },
            { "Creative: Pumping Water", { { pAmount, 0 }, { pSquash, 100 }, { pDynThresh, -40 }, { pLiquid, 2 }, { pPool, 60 }, { pStorm, 30 }, { pMatch, 1 }, { pOutput, 0.5f }} },
            { "Creative: Underwater", { { pAmount, -30 }, { pShapeAir, -18 }, { pShapePresence, -14 }, { pShapeBody, 4 }, { pHigh, -20 }, { pStorm, 40 }, { pLiquid, 6 }, { pSpeed, 20 }, { pPool, 80 }, { pMatch, 1 }, { pOutput, 0.3f }} },
            { "Creative: Melting Tone", { { pAmount, -80 }, { pFocus, 30 }, { pRange, 30 }, { pSpeed, 20 }, { pLiquid, 6 }, { pStorm, 80 }, { pHeat, 25 }, { pMatch, 1 }, { pOutput, 0.2f }} },
            { "Creative: Crystal Shatter", { { pAmount, 0 }, { pShapeAir, 18 }, { pShapePresence, 9 }, { pSizzle, 80 }, { pSplash, 100 }, { pPool, -80 }, { pLiquid, 4 }, { pMatch, 1 }, { pOutput, 0.1f }} },
            { "Creative: Tape Saturated Low", { { pAmount, 0 }, { pShapeLow, 12 }, { pHeat, 30 }, { pHeatStyle, 2 }, { pSquash, 40 }, { pDynThresh, -28 }, { pShapeAir, -14 }, { pShapePresence, -5 }, { pClip, 20 }, { pOutput, 7.3f } } },
            { "Extreme: Brickwall Bus", { { pAmount, 0 }, { pLoudness, 100 }, { pSquash, 90 }, { pDynThresh, -34 }, { pPush, 18 }, { pClip, 80 }, { pSplash, 70 }, { pShapeLow, 3 }, { pShapePresence, 2 }, { pCeiling, -0.5f }, { pOutput, 17.1f } } },
            { "Extreme: Wall of Sound", { { pAmount, 0 }, { pLoudness, 100 }, { pPush, 24 }, { pClip, 100 }, { pHeat, 50 }, { pHeatStyle, 1 }, { pMix, 80 }, { pSplash, 40 }, { pShapeBody, 3 }, { pShapeAir, 3 }, { pCeiling, -0.5f }, { pOutput, -2.4f } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        if (p >= pZSplash && p < pZSplash + 3) return "Zone Splash: this zone's own transient attack, added to the master Splash. Shape the front of the lows, mids or highs of every hit separately.";
        if (p >= pZPool && p < pZPool + 3) return "Zone Pool: this zone's own sustain, added to the master Pool. Lengthen the tail of the lows and tighten the highs, or the other way round.";
        switch (p)
        {
            case pAmount: return "Tone. Which way the tank's water goes: left of centre drains the bands that are too loud (tames them), right of centre fills them (emphasizes what already stands out). 0 is no tone shaping.";
            case pFocus: return "What counts as loud. Low: loud against the whole sound (evens out the tone). High: loud against its neighbours (only narrow spikes and ringing move).";
            case pThreshold: return "How far a band must stand above or below what it is compared with before the water moves.";
            case pRange: return "The most the tank can cut or boost any band.";
            case pBands: return "32 bands (about a third of an octave each) or 64 (finer, a little more CPU).";
            case pLift: return "The quiet bands rise a little as the loud ones drain (and the reverse when emphasizing).";
            case pLiquid: return "What fills the vessel. Font: holy water, quick and clean. Chrism: anointing oil, smooth and slow. Mead: thick ritual glue. Quicksilver: heavy, hard and instant. Elixir: light and sparkling. Ichor: black, narrow spikes. Pitch: barely moves. It sets how the tone water moves and how fast the zones squash and let go.";
            case pSpeed: return "How fast the tone water follows the sound and returns to flat when it goes quiet.";
            case pCross1: case pCross2: return "Where the sound splits into three zones for Loudness, Squash, Splash, Pool and Hush. These are also walls in the tank. Zone 2 | 3 is kept at least 1.5 times Zone 1 | 2 (Zone 1 | 2 at 800 Hz with Zone 2 | 3 at 1000 Hz splits at 800 Hz and 1200 Hz).";
            case pWall3: return "An extra wall in the tank at this frequency (0 = none; below 30 Hz also none). It only affects the tone water.";
            case pWalls: return "Walls in the tank at the zone crossovers. Water inside a bucket evens out, so a bucket reacts to its whole region.";
            case pWallHeight: return "How tall the walls are. Water above a wall spills into the next bucket, which limits how far one region can rise.";
            case pWallLeak: return "How fast neighbouring buckets trade water through a gap at the base. 0 is sealed.";
            case pLoudness: return "Pushes each zone into the squash and fills the tank, so the sound gets louder without the peaks running away. The push is capped at +22 dB per zone (with Zone Push), and the ceiling holds the top.";
            case pSquash: return "Compression, zone by zone. 0 is none; 100 is about 10 to 1. How fast it grabs and lets go comes from the Liquid.";
            case pDynThresh: return "Where Squash starts (measured after Loudness has pushed the zone).";
            case pSplash: return "Transient shaper, the attack. Up lifts the front of each hit; down softens it. Works on the difference between the fast and slow water layers, so it does not depend on level.";
            case pPool: return "Transient shaper, the sustain. Up lifts the tail after each hit; down tightens it.";
            case pHush: return "A denoiser in front of the dynamics. Each zone that is quieter than a floor is turned down before Loudness, Squash and the rest see it, so a boost does not lift the noise with it. The floor rises from very quiet to a firm gate as you turn it up; 0 is off.";
            case pLow: case pMid: case pHigh: return "Pushes this zone harder (or less) into the dynamics.";
            case pHeat: return "Clipping at the end that adds harmonics and grit without making the sound louder (it is level-matched for a typical signal). More Heat clips earlier.";
            case pHeatStyle: return "Ember: soft and warm. Brand: hard and aggressive. Chalice: lopsided, with even harmonics for a thicker, warmer sound.";
            case pSizzle: return "Adds air and fizz: only the highs (above about 4 kHz) are saturated and the new harmonics are added back, so the low end stays clean.";
            case pStorm: return "A hand stirring the tank, like alt-clicking and dragging the mouse around faster and faster: the EQ curve sloshes across the spectrum, band against band, without being pushed down or up as a whole. The sound's own changes whip up waves too. 0 does nothing.";
            case pMix: return "Dry to processed.";
            case pOutput: return "Output level. With Match on, a trim around the matched level.";
            case pShapeLow: return "Shape Low: a plain low shelf at 110 Hz, up to 18 dB either way. It always does what it says, whatever the sound is doing: weight and thump up, boom and rumble down.";
            case pShapeBody: return "Shape Body: a wide bell at 320 Hz. Up for warmth and size, down to clear mud and boxiness.";
            case pShapePresence: return "Shape Presence: a wide bell at 3 kHz. Up to bring a sound forward and make it bite, down to push it back and take harshness off.";
            case pShapeAir: return "Shape Air: a high shelf at 9 kHz. Up for sheen and air, down to darken. It comes after the Tone water and before the squash, so a boost here also feeds the dynamics.";
            case pMatch: return "Holds the loudness of the output at the loudness of the input, so a tone or dynamics change is heard as a change of sound, not of level. Output trims from there.";
            case pPush: return "Gain into the squash and the ceiling, after the tone and before the zones, as on Matterize: the sound gets much louder, the squash grabs harder and the ceiling holds the top. Output is not turned down for you.";
            case pMaterials: return "Fill the vessel with a material instead of a liquid. Materials move the gain like a heap: it sticks, then slips, then settles. Off: the seven liquids, exactly as before.";
            case pMaterial: return "What fills the vessel (with Materials on). Sand: fine, quick, a little grit. Dirt: thick and slow, soaks up the tone. Gravel: coarse, it sticks and slips with grit. Clay: the slowest and heaviest. Rock: hard and ringing, holds then lets go all at once. Iron filings: quick, grainy and bright.";
            case pClip: return "A soft clip at the ceiling before the limiter: rounds the peaks off so the limiter has less to do and the sound stays loud and dense.";
            case pCeiling: return "The highest the output may go: a look-ahead limiter (8 ms, true peak, slow release) that holds loud bass without pops. Adds 8 ms of latency, which the host compensates.";
            case pListen: return "Plays only what Vessel adds or removes (processed minus original).";
            case pTake: return "One control for the direction: left REMOVES (tames loud bands, drains quiet debris, a little squash), right ADDS (emphasizes what stands out, lifts quiet bands, adds loudness and air). 0 is neutral. It works on top of the other controls.";
            default: return "";
        }
    }
}
