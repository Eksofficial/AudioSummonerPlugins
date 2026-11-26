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
        kNumParams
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
    inline const char* const kHeatNames[] = { "Ember", "Brand", "Chalice" };
    inline const char* const kLiquidNames[] = { "Font", "Chrism", "Mead", "Quicksilver", "Elixir", "Ichor", "Pitch" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("amount",    "Tame / Emphasize", -100.0f, 100.0f, 1.0f, -40.0f, 0, "%"),
        sk::cont   ("focus",     "Focus",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("threshold", "Tone Threshold", 0.0f, 12.0f, 0.1f, 3.0f, 1, "dB"),
        sk::cont   ("range",     "Range",       3.0f, 18.0f, 0.1f, 12.0f, 1, "dB"),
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
        sk::cont   ("low",       "Zone 1 Push", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("mid",       "Zone 2 Push", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("high",      "Zone 3 Push", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),

        sk::cont   ("heat",      "Heat",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("heatStyle", "Heat Style",  kHeatNames, 0),
        sk::cont   ("sizzle",    "Sizzle",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("storm",     "Storm",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("mix",       "Mix",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",    "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",   "Ceiling",     -12.0f, 0.0f, 0.1f, -0.3f, 1, "dB"),
        sk::toggle ("listen",    "Hear Change", false),
        sk::cont   ("take",      "Remove / Add", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Vessel",             {} },
            // Mix Bus
            { "Mix Bus: Glue",                 { { pAmount, -5 }, { pFocus, 35 }, { pSquash, 26 }, { pDynThresh, -19 }, { pLiquid, 2 }, { pSpeed, 18 }, { pOutput, 2.7f } } },
            { "Mix Bus: Open",                 { { pAmount, 0 }, { pTake, 35 }, { pFocus, 20 }, { pCross2, 7500 }, { pHigh, 2 }, { pSizzle, 18 }, { pLiquid, 4 }, { pSpeed, 45 }, { pOutput, -4.1f } } },
            { "Mix Bus: Warm",                 { { pAmount, 0 }, { pTake, -10 }, { pHeat, 28 }, { pHeatStyle, 2 }, { pLow, 2 }, { pHigh, -2.5f }, { pLiquid, 1 }, { pSpeed, 25 }, { pOutput, 0.2f } } },
            { "Mix Bus: Tight",                { { pAmount, -10 }, { pSquash, 33 }, { pDynThresh, -23 }, { pPool, -40 }, { pCross1, 140 }, { pLow, -3 }, { pLiquid, 3 }, { pOutput, 6.3f } } },
            { "Mix Bus: Even Out",             { { pAmount, 0 }, { pTake, -48 }, { pFocus, 5 }, { pThreshold, 1 }, { pRange, 11 }, { pSpeed, 10 }, { pLift, 1 }, { pLiquid, 1 }, { pOutput, 2.2f } } },
            { "Mix Bus: Punchy Glue",          { { pAmount, 0 }, { pSquash, 42 }, { pDynThresh, -21 }, { pSplash, 85 }, { pLow, 1.5f }, { pLiquid, 3 }, { pSpeed, 60 }, { pOutput, 3.2f } } },
            { "Mix Bus: Smooth Top",           { { pAmount, -28 }, { pFocus, 45 }, { pCross2, 4500 }, { pHigh, -5 }, { pSquash, 10 }, { pDynThresh, -16 }, { pLiquid, 1 }, { pOutput, 2.4f } } },
            // Drums
            { "Drums: Punch",                  { { pAmount, 0 }, { pSplash, 85 }, { pPool, -25 }, { pSquash, 15 }, { pDynThresh, -15 }, { pCross1, 170 }, { pLow, 2 }, { pLiquid, 3 }, { pOutput, 0.6f } } },
            { "Drums: Snap",                   { { pAmount, 5 }, { pSplash, 95 }, { pPool, -55 }, { pCross1, 450 }, { pCross2, 4000 }, { pLow, -3 }, { pHigh, 4 }, { pLiquid, 5 }, { pOutput, -1.9f } } },
            { "Drums: Room",                   { { pAmount, 0 }, { pSplash, -35 }, { pPool, 95 }, { pSquash, 42 }, { pDynThresh, -27 }, { pLiquid, 2 }, { pSpeed, 30 }, { pOutput, 8.9f } } },
            { "Drums: Tame",                   { { pAmount, 0 }, { pTake, -55 }, { pFocus, 65 }, { pThreshold, 2 }, { pRange, 14 }, { pCross2, 5500 }, { pHigh, -3 }, { pSplash, -30 }, { pLiquid, 0 }, { pOutput, 2.8f } } },
            { "Drums: Tight Kit",              { { pAmount, 0 }, { pSplash, 25 }, { pPool, -90 }, { pHush, 50 }, { pLiquid, 3 }, { pSpeed, 70 }, { pOutput, 0 } } },
            { "Drums: Fat Kit",                { { pAmount, -10 }, { pSquash, 52 }, { pDynThresh, -27 }, { pPool, 35 }, { pLow, 4.5f }, { pMid, -2 }, { pHeat, 30 }, { pHeatStyle, 1 }, { pLiquid, 2 }, { pSpeed, 20 }, { pOutput, 8.5f } } },
            { "Drums: Parallel Smash",         { { pAmount, 0 }, { pSquash, 95 }, { pDynThresh, -38 }, { pLoudness, 45 }, { pLow, 3 }, { pHigh, 4 }, { pMix, 45 }, { pLiquid, 3 }, { pOutput, 7.1f } } },
            { "Drums: Kick Weight",            { { pAmount, 0 }, { pCross1, 100 }, { pCross2, 1500 }, { pLow, 6 }, { pMid, -2.5f }, { pSplash, 35 }, { pLiquid, 0 }, { pOutput, 0.2f } } },
            { "Drums: Sustain",                { { pAmount, 0 }, { pSplash, -45 }, { pPool, 90 }, { pCross1, 220 }, { pLow, 2.5f }, { pHigh, 3 }, { pHeat, 15 }, { pLiquid, 1 }, { pOutput, -1.6f } } },
            // Bass
            { "Bass: Tight Low End",           { { pAmount, 0 }, { pTake, -30 }, { pFocus, 75 }, { pSquash, 38 }, { pDynThresh, -23 }, { pPool, -70 }, { pCross1, 130 }, { pLow, 2 }, { pLiquid, 3 }, { pOutput, 6.9f } } },
            { "Bass: Sub Control",             { { pAmount, 0 }, { pCross1, 85 }, { pCross2, 1000 }, { pLow, 7 }, { pSquash, 75 }, { pDynThresh, -23 }, { pLiquid, 1 }, { pOutput, 6.1f } } },
            { "Bass: Growl",                   { { pAmount, -15 }, { pCross1, 110 }, { pCross2, 1400 }, { pMid, 3.5f }, { pSquash, 32 }, { pHeat, 55 }, { pHeatStyle, 2 }, { pSizzle, 22 }, { pLiquid, 5 }, { pOutput, 3.1f } } },
            { "Bass: Round",                   { { pAmount, 0 }, { pTake, -35 }, { pCross2, 1000 }, { pHigh, -7 }, { pLow, 2 }, { pHeat, 16 }, { pLiquid, 1 }, { pOutput, 4.1f } } },
            { "Bass: Clear",                   { { pAmount, 0 }, { pTake, 22 }, { pFocus, 80 }, { pCross1, 130 }, { pCross2, 1000 }, { pMid, 4 }, { pLow, -2 }, { pSizzle, 10 }, { pLiquid, 4 }, { pOutput, -4.3f } } },
            { "Bass: Even Notes",              { { pAmount, 0 }, { pCross1, 140 }, { pCross2, 1000 }, { pLow, 4 }, { pMid, 3 }, { pSquash, 58 }, { pDynThresh, -25 }, { pLiquid, 2 }, { pSpeed, 18 }, { pOutput, 7.8f } } },
            // Vocals
            { "Vocals: Presence",              { { pAmount, 0 }, { pTake, 30 }, { pFocus, 75 }, { pCross1, 300 }, { pCross2, 2800 }, { pMid, -1.5f }, { pHigh, 4 }, { pSizzle, 14 }, { pSquash, 18 }, { pLiquid, 1 }, { pOutput, -1.8f } } },
            { "Vocals: De-mud",                { { pAmount, 0 }, { pTake, -50 }, { pFocus, 40 }, { pThreshold, 2 }, { pCross1, 400 }, { pLow, -5 }, { pLiquid, 1 }, { pOutput, 6.7f } } },
            { "Vocals: Smooth",                { { pAmount, 0 }, { pTake, -60 }, { pFocus, 85 }, { pRange, 10 }, { pSpeed, 65 }, { pSquash, 22 }, { pDynThresh, -23 }, { pCross2, 3500 }, { pHigh, -2.5f }, { pLiquid, 1 }, { pOutput, 6.7f } } },
            { "Vocals: Intimate",              { { pAmount, -18 }, { pSquash, 28 }, { pDynThresh, -27 }, { pLow, 3 }, { pHigh, -4 }, { pHush, 38 }, { pHeat, 16 }, { pHeatStyle, 2 }, { pLiquid, 6 }, { pOutput, 6.6f } } },
            { "Vocals: Loud Voice",            { { pAmount, -20 }, { pFocus, 70 }, { pLoudness, 52 }, { pSquash, 33 }, { pDynThresh, -21 }, { pHush, 22 }, { pHeat, 10 }, { pSizzle, 16 }, { pLiquid, 1 }, { pOutput, 2.8f } } },
            { "Vocals: Air",                   { { pAmount, 0 }, { pCross2, 6500 }, { pHigh, 5 }, { pSizzle, 50 }, { pLiquid, 4 }, { pOutput, -0.1f } } },
            { "Vocals: Level It",              { { pAmount, 0 }, { pSquash, 62 }, { pDynThresh, -23 }, { pLoudness, 22 }, { pLiquid, 1 }, { pOutput, 3 } } },
            { "Vocals: Broadcast",             { { pAmount, -12 }, { pSquash, 52 }, { pDynThresh, -25 }, { pCross1, 190 }, { pCross2, 3300 }, { pLow, 4 }, { pMid, -1 }, { pHigh, 4 }, { pHush, 28 }, { pHeat, 22 }, { pHeatStyle, 1 }, { pLiquid, 3 }, { pOutput, 5.6f } } },
            // Guitars
            { "Guitars: Loud Solo",            { { pAmount, -18 }, { pLoudness, 62 }, { pSquash, 42 }, { pDynThresh, -23 }, { pHeat, 28 }, { pHeatStyle, 2 }, { pLow, -3 }, { pHigh, 2 }, { pLiquid, 0 }, { pOutput, 4.7f } } },
            { "Guitars: Pick Tamer",           { { pAmount, 0 }, { pTake, -45 }, { pFocus, 85 }, { pSplash, -65 }, { pPool, 18 }, { pLiquid, 1 }, { pOutput, 2.9f } } },
            { "Guitars: Ring Remover",         { { pAmount, -80 }, { pFocus, 95 }, { pThreshold, 6 }, { pRange, 15 }, { pSpeed, 55 }, { pWalls, 0 }, { pLiquid, 5 }, { pOutput, 2 } } },
            { "Guitars: Crunch",               { { pAmount, 0 }, { pHeat, 52 }, { pHeatStyle, 1 }, { pCross1, 300 }, { pCross2, 3000 }, { pLow, -3 }, { pMid, 3 }, { pSquash, 22 }, { pLiquid, 3 }, { pOutput, 0.9f } } },
            // Keys
            { "Keys: Piano Bloom",             { { pAmount, 0 }, { pLow, 3 }, { pPool, 65 }, { pSquash, 14 }, { pDynThresh, -23 }, { pLiquid, 2 }, { pOutput, 2.8f } } },
            { "Keys: Sit Back",                { { pAmount, 0 }, { pTake, -40 }, { pFocus, 30 }, { pCross1, 500 }, { pCross2, 3500 }, { pMid, -4 }, { pSquash, 18 }, { pLiquid, 6 }, { pSpeed, 10 }, { pOutput, 3.5f } } },
            { "Keys: Living Pad",              { { pAmount, 0 }, { pTake, 40 }, { pFocus, 30 }, { pThreshold, 2 }, { pSpeed, 18 }, { pWallLeak, 25 }, { pLiquid, 1 }, { pOutput, -4.8f } } },
            // Master
            { "Master: Gentle Lift",           { { pAmount, 0 }, { pTake, 18 }, { pFocus, 30 }, { pLift, 1 }, { pLoudness, 22 }, { pSquash, 10 }, { pDynThresh, -19 }, { pHeat, 6 }, { pLiquid, 2 }, { pSpeed, 25 }, { pOutput, -0.5f } } },
            { "Master: Loud Safe",             { { pAmount, 8 }, { pFocus, 40 }, { pLift, 1 }, { pLoudness, 58 }, { pSquash, 28 }, { pDynThresh, -18 }, { pHeat, 18 }, { pCeiling, -1 }, { pLiquid, 2 }, { pOutput, 0.1f } } },
            { "Master: Warm",                  { { pAmount, -14 }, { pHeat, 32 }, { pHeatStyle, 2 }, { pLow, 2.5f }, { pHigh, -2 }, { pSquash, 14 }, { pLiquid, 2 }, { pOutput, 1.2f } } },
            { "Master: Transparent Glue",      { { pAmount, 0 }, { pSquash, 14 }, { pDynThresh, -18 }, { pLiquid, 2 }, { pSpeed, 30 }, { pOutput, 1.7f } } },
            // Sound Design
            { "Sound Design: Underwater",      { { pAmount, 40 }, { pFocus, 20 }, { pSpeed, 15 }, { pCross1, 150 }, { pCross2, 1200 }, { pMid, -3 }, { pHigh, -12 }, { pPool, 40 }, { pLiquid, 6 }, { pOutput, 3.7f } } },
            { "Sound Design: Telephone",       { { pAmount, 0 }, { pCross1, 400 }, { pCross2, 3200 }, { pLow, -12 }, { pHigh, -12 }, { pMid, 3 }, { pSquash, 38 }, { pHeat, 18 }, { pHeatStyle, 1 }, { pLiquid, 0 }, { pOutput, 4.4f } } },
            { "Sound Design: Lo-fi Cup",       { { pAmount, 0 }, { pCross1, 600 }, { pCross2, 2000 }, { pLow, -12 }, { pHigh, -12 }, { pMid, 6 }, { pSquash, 38 }, { pHeat, 42 }, { pHeatStyle, 2 }, { pHush, 22 }, { pLiquid, 6 }, { pOutput, 4.4f } } },
            { "Sound Design: Huge",            { { pAmount, 0 }, { pPool, 100 }, { pSquash, 48 }, { pDynThresh, -30 }, { pLoudness, 38 }, { pLow, 4 }, { pHigh, 3 }, { pSizzle, 22 }, { pLiquid, 6 }, { pOutput, 8.9f } } },
            { "Sound Design: Squashed Sea",    { { pAmount, -8 }, { pSquash, 82 }, { pDynThresh, -28 }, { pLoudness, 68 }, { pHeat, 14 }, { pLiquid, 2 }, { pOutput, 10.8f } } },
            { "Sound Design: Radio",           { { pAmount, 0 }, { pCross1, 300 }, { pCross2, 4000 }, { pLow, -9 }, { pHigh, -8 }, { pMid, 2 }, { pHeat, 22 }, { pLiquid, 0 }, { pOutput, 0.6f } } },
            { "Sound Design: Megaphone",       { { pAmount, 0 }, { pCross1, 700 }, { pCross2, 3000 }, { pLow, -12 }, { pHigh, -12 }, { pMid, 8 }, { pSquash, 68 }, { pDynThresh, -26 }, { pHeat, 58 }, { pHeatStyle, 1 }, { pLiquid, 3 }, { pOutput, 9 } } },
            { "Sound Design: Gate Garden",     { { pAmount, 0 }, { pHush, 100 }, { pPool, -100 }, { pSquash, 20 }, { pLiquid, 3 }, { pOutput, 1.9f } } },
            { "Sound Design: Glass",           { { pAmount, 55 }, { pFocus, 50 }, { pCross2, 5000 }, { pHigh, 7 }, { pLow, -3 }, { pSizzle, 85 }, { pLiquid, 4 }, { pOutput, -3.5f } } },
            // Problem
            { "Problem: Harsh Fix",            { { pAmount, 0 }, { pCross1, 1000 }, { pCross2, 6000 }, { pMid, 8 }, { pSquash, 68 }, { pDynThresh, -26 }, { pLiquid, 0 }, { pOutput, 7.8f } } },
            { "Problem: Muddy Fix",            { { pAmount, 0 }, { pTake, -50 }, { pFocus, 45 }, { pCross1, 350 }, { pLow, -2.5f }, { pLiquid, 1 }, { pOutput, 3.1f } } },
            { "Problem: Thin Fix",             { { pAmount, 0 }, { pTake, 22 }, { pFocus, 30 }, { pCross1, 300 }, { pLow, 6 }, { pHeat, 18 }, { pHeatStyle, 2 }, { pLiquid, 1 }, { pOutput, -4.7f } } },
            { "Problem: Boxy Fix",             { { pAmount, 0 }, { pCross1, 300 }, { pCross2, 1100 }, { pMid, 9 }, { pSquash, 62 }, { pDynThresh, -26 }, { pLiquid, 3 }, { pOutput, 6.7f } } },
            { "Problem: Sibilance Fix",        { { pAmount, 0 }, { pCross1, 1000 }, { pCross2, 5500 }, { pHigh, 10 }, { pSquash, 82 }, { pDynThresh, -28 }, { pLiquid, 3 }, { pOutput, 9.7f } } },
            { "Problem: Boom Fix",             { { pAmount, 0 }, { pTake, -75 }, { pSquash, 16 }, { pDynThresh, -16 }, { pFocus, 90 }, { pThreshold, 4 }, { pCross1, 200 }, { pLow, -3 }, { pRange, 15 }, { pLiquid, 1 }, { pOutput, 3.1f } } },
            { "Problem: Noise Fix",            { { pAmount, 0 }, { pHush, 100 }, { pTake, -40 }, { pPool, -45 }, { pSplash, 18 }, { pLiquid, 3 }, { pOutput, 2.1f } } },
            { "Problem: Dull Fix",             { { pAmount, 0 }, { pCross1, 1000 }, { pCross2, 4000 }, { pMid, 3 }, { pHigh, 6 }, { pSplash, 20 }, { pLiquid, 4 }, { pOutput, -2.2f } } },
            // Font
            { "Font: Clean Water",             { { pAmount, 0 }, { pTake, -35 }, { pFocus, 95 }, { pSplash, 55 }, { pPool, -35 }, { pLiquid, 0 }, { pOutput, 1.7f } } },
            // Chrism
            { "Chrism: Silk",                  { { pAmount, 0 }, { pTake, -40 }, { pFocus, 20 }, { pSpeed, 18 }, { pSquash, 14 }, { pHeat, 16 }, { pHigh, -2 }, { pLiquid, 1 }, { pOutput, 2.5f } } },
            // Mead
            { "Mead: Mead Bus",                { { pAmount, -25 }, { pFocus, 10 }, { pLoudness, 18 }, { pSquash, 28 }, { pDynThresh, -20 }, { pPool, 18 }, { pLiquid, 2 }, { pSpeed, 8 }, { pOutput, 2 } } },
            // Quicksilver
            { "Quicksilver: Slam",             { { pAmount, 0 }, { pLoudness, 68 }, { pSquash, 68 }, { pDynThresh, -25 }, { pSplash, 100 }, { pHeat, 35 }, { pHeatStyle, 1 }, { pLiquid, 3 }, { pOutput, 6.9f } } },
            // Elixir
            { "Elixir: Air",                   { { pAmount, 32 }, { pFocus, 60 }, { pSplash, 38 }, { pSizzle, 42 }, { pHigh, 2 }, { pLiquid, 4 }, { pSpeed, 60 }, { pOutput, -1.9f } } },
            // Ichor
            { "Ichor: Spike Hunter",           { { pAmount, 0 }, { pTake, -90 }, { pSquash, 32 }, { pDynThresh, -21 }, { pFocus, 100 }, { pThreshold, 2 }, { pRange, 18 }, { pSpeed, 100 }, { pLiquid, 5 }, { pOutput, 6.9f } } },
            // Pitch
            { "Pitch: The Pitch",              { { pAmount, 0 }, { pTake, -55 }, { pFocus, 62 }, { pSquash, 52 }, { pDynThresh, -21 }, { pHeat, 8 }, { pLiquid, 6 }, { pSpeed, 10 }, { pOutput, 4.7f } } },
            // Storm
            { "Storm: Drizzle",                { { pAmount, -12 }, { pStorm, 22 }, { pLiquid, 3 }, { pOutput, -1 } } },
            { "Storm: Front",                  { { pAmount, 18 }, { pStorm, 50 }, { pLiquid, 0 }, { pLoudness, 22 }, { pSquash, 22 }, { pOutput, -2.3f } } },
            { "Storm: Rolling",                { { pAmount, -18 }, { pStorm, 42 }, { pLiquid, 2 }, { pSpeed, 15 }, { pOutput, -1.5f } } },
            { "Storm: Whiplash",               { { pAmount, 0 }, { pStorm, 68 }, { pLiquid, 3 }, { pSplash, 30 }, { pOutput, -2.5f } } },
            { "Storm: Overflow",               { { pAmount, 0 }, { pStorm, 100 }, { pLiquid, 3 }, { pHeat, 20 }, { pOutput, -2.1f } } },
            // Remove
            { "Remove: Take Away",             { { pAmount, 0 }, { pTake, -55 }, { pFocus, 70 }, { pLiquid, 1 }, { pOutput, 2.6f } } },
            { "Remove: Deep Clean",            { { pAmount, 0 }, { pTake, -100 }, { pFocus, 85 }, { pHush, 38 }, { pSquash, 22 }, { pLiquid, 5 }, { pOutput, 4.3f } } },
            // Add
            { "Add: Give Life",                { { pAmount, 0 }, { pTake, 50 }, { pFocus, 55 }, { pLiquid, 4 }, { pSpeed, 40 }, { pOutput, -5.4f } } },
            { "Add: Body",                     { { pAmount, 0 }, { pTake, 28 }, { pFocus, 15 }, { pCross1, 350 }, { pLow, 5 }, { pHeat, 14 }, { pLiquid, 2 }, { pSpeed, 15 }, { pOutput, -4.4f } } },
            { "Add: Maximum",                  { { pAmount, 0 }, { pTake, 100 }, { pFocus, 60 }, { pLiquid, 3 }, { pOutput, -9.9f } } },
            // Mix Bus
            { "Mix Bus: Wide Open",            { { pAmount, 0 }, { pTake, 28 }, { pFocus, 15 }, { pLift, 1 }, { pCross1, 200 }, { pCross2, 4200 }, { pMid, -1.5f }, { pHigh, 3 }, { pSizzle, 28 }, { pLiquid, 4 }, { pSpeed, 55 }, { pOutput, -2.9f } } },
            { "Mix Bus: Vintage Console",      { { pAmount, -12 }, { pHeat, 38 }, { pHeatStyle, 1 }, { pSquash, 18 }, { pDynThresh, -19 }, { pLow, 1 }, { pHigh, -1 }, { pLiquid, 2 }, { pOutput, 1.9f } } },
            { "Mix Bus: Loud Pop",             { { pAmount, 5 }, { pLoudness, 42 }, { pSquash, 36 }, { pDynThresh, -22 }, { pSplash, 40 }, { pPool, -15 }, { pHigh, 2 }, { pSizzle, 14 }, { pLiquid, 3 }, { pOutput, 1.6f } } },
            { "Mix Bus: Rock Glue",            { { pAmount, -8 }, { pSquash, 48 }, { pDynThresh, -25 }, { pMid, 2.5f }, { pHeat, 22 }, { pHeatStyle, 2 }, { pLiquid, 5 }, { pSpeed, 65 }, { pOutput, 5.9f } } },
            { "Mix Bus: Dance Pump",           { { pAmount, 0 }, { pSquash, 62 }, { pDynThresh, -27 }, { pSplash, 55 }, { pPool, -50 }, { pCross1, 90 }, { pLow, 3.5f }, { pLiquid, 3 }, { pSpeed, 85 }, { pOutput, 9.5f } } },
            // Drums
            { "Drums: Gated Room",             { { pAmount, 0 }, { pSplash, 45 }, { pPool, 95 }, { pHush, 75 }, { pSquash, 38 }, { pDynThresh, -29 }, { pLiquid, 3 }, { pOutput, 9.4f } } },
            { "Drums: Crisp Hats",             { { pAmount, 20 }, { pFocus, 60 }, { pCross1, 1000 }, { pCross2, 6500 }, { pLow, -8 }, { pHigh, 5 }, { pSizzle, 45 }, { pSplash, 55 }, { pLiquid, 4 }, { pOutput, -1.4f } } },
            { "Drums: Vintage Kit",            { { pAmount, -20 }, { pHeat, 48 }, { pHeatStyle, 2 }, { pCross2, 4800 }, { pHigh, -4 }, { pLow, 3 }, { pSquash, 26 }, { pDynThresh, -21 }, { pLiquid, 2 }, { pOutput, 3.6f } } },
            { "Drums: Snare Crack",            { { pAmount, 12 }, { pCross1, 650 }, { pCross2, 4500 }, { pMid, 3 }, { pHigh, 2.5f }, { pSplash, 100 }, { pPool, -65 }, { pLiquid, 5 }, { pOutput, -2.8f } } },
            { "Drums: Big Toms",               { { pAmount, 0 }, { pCross1, 140 }, { pCross2, 1100 }, { pLow, 4.5f }, { pMid, -3 }, { pPool, 55 }, { pSquash, 28 }, { pDynThresh, -23 }, { pLiquid, 2 }, { pOutput, 5.6f } } },
            { "Drums: Lo-fi Loop",             { { pAmount, -15 }, { pCross1, 280 }, { pCross2, 2200 }, { pLow, 2.5f }, { pHigh, -10 }, { pHeat, 50 }, { pHeatStyle, 1 }, { pSquash, 42 }, { pDynThresh, -25 }, { pLiquid, 6 }, { pOutput, 7.3f } } },
            // Bass
            { "Bass: Synth Weight",            { { pAmount, 0 }, { pCross1, 65 }, { pCross2, 1000 }, { pLow, 4.5f }, { pHigh, -4 }, { pSquash, 52 }, { pDynThresh, -27 }, { pLiquid, 3 }, { pOutput, 9.4f } } },
            { "Bass: Finger Pop",              { { pAmount, 18 }, { pCross1, 190 }, { pCross2, 1700 }, { pMid, 4 }, { pHigh, 2 }, { pSplash, 50 }, { pSizzle, 18 }, { pLiquid, 5 }, { pOutput, -4.7f } } },
            { "Bass: Dirty Grit",              { { pAmount, 0 }, { pCross1, 135 }, { pHeat, 70 }, { pHeatStyle, 1 }, { pMid, 2 }, { pSquash, 32 }, { pLiquid, 5 }, { pOutput, 1.2f } } },
            // Vocals
            { "Vocals: Rap Forward",           { { pAmount, 8 }, { pFocus, 70 }, { pSquash, 52 }, { pDynThresh, -23 }, { pCross1, 240 }, { pLow, -2 }, { pMid, 2 }, { pHigh, 3 }, { pSizzle, 22 }, { pLiquid, 5 }, { pOutput, 3.9f } } },
            { "Vocals: Soft Whisper",          { { pAmount, -28 }, { pHush, 33 }, { pSquash, 32 }, { pDynThresh, -29 }, { pCross2, 4800 }, { pHigh, 3 }, { pSizzle, 18 }, { pLiquid, 6 }, { pSpeed, 18 }, { pOutput, 9.3f } } },
            { "Vocals: Backing Pad",           { { pAmount, -45 }, { pFocus, 28 }, { pSquash, 38 }, { pDynThresh, -25 }, { pCross1, 280 }, { pMid, -3 }, { pHigh, -3 }, { pPool, 38 }, { pLiquid, 2 }, { pOutput, 7.6f } } },
            { "Vocals: Choir Blend",           { { pAmount, -30 }, { pFocus, 18 }, { pSpeed, 14 }, { pPool, 55 }, { pLow, -2 }, { pHigh, 2 }, { pLiquid, 2 }, { pOutput, 1.5f } } },
            { "Vocals: Radio Pop",             { { pAmount, 30 }, { pFocus, 80 }, { pCross1, 340 }, { pCross2, 3300 }, { pLow, -3 }, { pMid, -2 }, { pLoudness, 32 }, { pSquash, 42 }, { pDynThresh, -23 }, { pHigh, 4 }, { pSizzle, 38 }, { pHeat, 28 }, { pLiquid, 4 }, { pOutput, 1 } } },
            // Guitars
            { "Guitars: Acoustic Sparkle",     { { pAmount, 0 }, { pTake, 25 }, { pFocus, 40 }, { pCross2, 5000 }, { pHigh, 4 }, { pSizzle, 42 }, { pSplash, 32 }, { pLiquid, 4 }, { pOutput, -3.7f } } },
            { "Guitars: Wall of Rhythm",       { { pAmount, -22 }, { pHeat, 38 }, { pHeatStyle, 1 }, { pSquash, 42 }, { pDynThresh, -21 }, { pCross1, 250 }, { pLow, -3 }, { pMid, 2 }, { pLiquid, 1 }, { pOutput, 3.9f } } },
            { "Guitars: Clean Chime",          { { pAmount, 14 }, { pFocus, 70 }, { pCross1, 500 }, { pCross2, 4000 }, { pHigh, 3 }, { pLow, -3 }, { pSpeed, 40 }, { pLiquid, 4 }, { pOutput, 0.6f } } },
            // Keys
            { "Keys: Electric Piano",          { { pAmount, -14 }, { pHeat, 24 }, { pHeatStyle, 2 }, { pLow, 2 }, { pPool, 28 }, { pCross2, 4000 }, { pHigh, -2 }, { pLiquid, 1 }, { pOutput, -0.2f } } },
            { "Keys: Organ Glue",              { { pAmount, -38 }, { pFocus, 25 }, { pSquash, 33 }, { pDynThresh, -21 }, { pMid, -3 }, { pCross1, 400 }, { pLiquid, 2 }, { pSpeed, 12 }, { pOutput, 4.5f } } },
            // Master
            { "Master: Streaming Ready",       { { pAmount, 0 }, { pTake, 4 }, { pFocus, 35 }, { pLoudness, 38 }, { pSquash, 24 }, { pDynThresh, -18 }, { pHigh, 1.5f }, { pCeiling, -1 }, { pLiquid, 1 }, { pOutput, -1.6f } } },
            { "Master: Wide Air",              { { pAmount, 0 }, { pTake, 20 }, { pLift, 1 }, { pCross2, 8000 }, { pHigh, 3 }, { pSizzle, 28 }, { pLiquid, 4 }, { pSpeed, 40 }, { pOutput, -2.5f } } },
            { "Master: Low End Control",       { { pAmount, 0 }, { pTake, -15 }, { pFocus, 70 }, { pCross1, 120 }, { pLow, -3 }, { pSquash, 28 }, { pDynThresh, -20 }, { pPool, -30 }, { pLiquid, 1 }, { pOutput, 4.6f } } },
            // Strings
            { "Strings: Smooth Section",       { { pAmount, 0 }, { pTake, -50 }, { pFocus, 30 }, { pCross2, 4000 }, { pHigh, -3 }, { pSpeed, 15 }, { pLiquid, 1 }, { pOutput, 2.8f } } },
            { "Strings: Attack Bite",          { { pAmount, 10 }, { pSplash, 65 }, { pCross1, 800 }, { pMid, 3 }, { pSizzle, 18 }, { pLiquid, 5 }, { pOutput, -1.4f } } },
            { "Strings: Wide Pad",             { { pAmount, 0 }, { pTake, 20 }, { pFocus, 15 }, { pPool, 75 }, { pCross2, 6000 }, { pHigh, 2 }, { pSpeed, 15 }, { pLiquid, 2 }, { pOutput, -2.5f } } },
            // Synth
            { "Synth: Tame Lead",              { { pAmount, 0 }, { pTake, -55 }, { pSquash, 16 }, { pDynThresh, -16 }, { pFocus, 80 }, { pCross1, 700 }, { pCross2, 5000 }, { pHigh, -3 }, { pThreshold, 2 }, { pLiquid, 1 }, { pOutput, 3.2f } } },
            { "Synth: Pluck Snap",             { { pAmount, 0 }, { pSplash, 95 }, { pPool, -75 }, { pCross2, 6000 }, { pHigh, 3 }, { pSizzle, 18 }, { pLiquid, 3 }, { pOutput, -0.9f } } },
            { "Synth: Fat Pad",                { { pAmount, 14 }, { pFocus, 20 }, { pPool, 55 }, { pLow, 3 }, { pHeat, 18 }, { pHeatStyle, 2 }, { pSpeed, 25 }, { pLiquid, 2 }, { pOutput, -1.6f } } },
            { "Synth: Saw Tamer",              { { pAmount, 0 }, { pTake, -58 }, { pSquash, 16 }, { pDynThresh, -16 }, { pLow, -2 }, { pHeat, 14 }, { pFocus, 60 }, { pThreshold, 3 }, { pRange, 14 }, { pCross1, 600 }, { pCross2, 4500 }, { pHigh, -2 }, { pLiquid, 5 }, { pOutput, 3.8f } } },
            // Podcast
            { "Podcast: Warm Voice",           { { pAmount, -28 }, { pSquash, 52 }, { pDynThresh, -26 }, { pCross1, 200 }, { pLow, 3 }, { pMid, -1 }, { pHush, 32 }, { pHeat, 18 }, { pHeatStyle, 2 }, { pLiquid, 2 }, { pOutput, 7.8f } } },
            { "Podcast: Clear Talk",           { { pAmount, 8 }, { pFocus, 65 }, { pSquash, 48 }, { pDynThresh, -24 }, { pCross1, 300 }, { pLow, -4 }, { pHigh, 3 }, { pHush, 38 }, { pLiquid, 4 }, { pOutput, 5.9f } } },
            { "Podcast: Fix Bad Room",         { { pAmount, 0 }, { pTake, -65 }, { pFocus, 70 }, { pThreshold, 2 }, { pCross1, 350 }, { pLow, -4 }, { pPool, -75 }, { pHush, 68 }, { pSquash, 38 }, { pDynThresh, -26 }, { pLiquid, 1 }, { pOutput, 8.9f } } },
            { "Podcast: Voice Over",           { { pAmount, -18 }, { pSquash, 66 }, { pDynThresh, -27 }, { pLoudness, 28 }, { pLow, 2 }, { pHigh, 2 }, { pHush, 28 }, { pLiquid, 3 }, { pOutput, 7.4f } } },
            // Lo-fi
            { "Lo-fi: Dusty Tape",             { { pAmount, -8 }, { pCross2, 4000 }, { pHigh, -7 }, { pLow, 2 }, { pHeat, 56 }, { pHeatStyle, 2 }, { pSquash, 22 }, { pLiquid, 6 }, { pSpeed, 10 }, { pOutput, 1.7f } } },
            { "Lo-fi: Crushed Radio",          { { pAmount, 0 }, { pCross1, 500 }, { pCross2, 3000 }, { pLow, -8 }, { pHigh, -6 }, { pMid, 3 }, { pHeat, 66 }, { pHeatStyle, 1 }, { pSquash, 56 }, { pDynThresh, -26 }, { pLiquid, 3 }, { pOutput, 7.6f } } },
            { "Lo-fi: Vinyl Warmth",           { { pAmount, -18 }, { pHeat, 32 }, { pHeatStyle, 0 }, { pLow, 3 }, { pHigh, -5 }, { pPool, 28 }, { pSpeed, 15 }, { pLiquid, 2 }, { pOutput, -0.1f } } },
            // Cinematic
            { "Cinematic: Big Trailer",        { { pAmount, 22 }, { pPool, 58 }, { pLoudness, 58 }, { pSquash, 72 }, { pDynThresh, -24 }, { pLow, 5 }, { pHeat, 28 }, { pHeatStyle, 1 }, { pStorm, 18 }, { pLiquid, 0 }, { pOutput, 2.8f } } },
            { "Cinematic: Tension Bed",        { { pAmount, 0 }, { pTake, -38 }, { pFocus, 25 }, { pPool, 58 }, { pHigh, -4 }, { pLow, 2 }, { pStorm, 24 }, { pSpeed, 10 }, { pLiquid, 2 }, { pOutput, -0.4f } } },
            { "Cinematic: Impact Tail",        { { pAmount, 0 }, { pSplash, 95 }, { pPool, 95 }, { pLow, 3 }, { pHeat, 18 }, { pSizzle, 18 }, { pLiquid, 3 }, { pOutput, -1.3f } } },
            { "Cinematic: Dialogue Lift",      { { pAmount, -8 }, { pFocus, 68 }, { pSquash, 38 }, { pDynThresh, -26 }, { pCross1, 250 }, { pLow, -3 }, { pMid, 2 }, { pHigh, 2 }, { pHush, 22 }, { pLiquid, 1 }, { pOutput, 7.2f } } },
            // Sound Design
            { "Sound Design: Alien Shimmer",   { { pAmount, 48 }, { pFocus, 30 }, { pCross2, 4500 }, { pHigh, 6 }, { pSizzle, 65 }, { pStorm, 38 }, { pSpeed, 70 }, { pLiquid, 4 }, { pOutput, -3.2f } } },
            { "Sound Design: Pumping Cave",    { { pAmount, 0 }, { pPool, 85 }, { pSquash, 68 }, { pDynThresh, -29 }, { pSplash, 38 }, { pLow, 3 }, { pHigh, -4 }, { pLiquid, 6 }, { pSpeed, 15 }, { pOutput, 10.2f } } },
            { "Sound Design: Broken Speaker",  { { pAmount, 0 }, { pCross1, 600 }, { pCross2, 2600 }, { pLow, -10 }, { pHigh, -9 }, { pMid, 4 }, { pHeat, 82 }, { pHeatStyle, 1 }, { pStorm, 28 }, { pLiquid, 5 }, { pOutput, 0.3f } } },
            // Problem
            { "Problem: Harsh Vocal Sibilance", { { pAmount, -80 }, { pSquash, 28 }, { pDynThresh, -20 }, { pFocus, 100 }, { pCross1, 1000 }, { pCross2, 8000 }, { pHigh, -3 }, { pThreshold, 2 }, { pRange, 12 }, { pSpeed, 85 }, { pLiquid, 5 }, { pOutput, 5.7f } } },
            { "Problem: Flat Mix",             { { pAmount, 32 }, { pFocus, 30 }, { pLift, 1 }, { pSplash, 48 }, { pPool, -18 }, { pHigh, 2 }, { pLow, 1.5f }, { pLiquid, 3 }, { pOutput, -2 } } },
            // Creature
            { "Creature: Beast Body",          { { pAmount, 0 }, { pCross1, 180 }, { pLow, 5 }, { pMid, 2 }, { pSquash, 52 }, { pDynThresh, -24 }, { pHeat, 38 }, { pHeatStyle, 1 }, { pSizzle, 14 }, { pLoudness, 32 }, { pLiquid, 2 }, { pOutput, 5.7f } } },
            { "Creature: Growl Bite",          { { pAmount, 10 }, { pFocus, 60 }, { pCross1, 250 }, { pCross2, 2200 }, { pMid, 4 }, { pHigh, 3 }, { pHeat, 52 }, { pHeatStyle, 1 }, { pSizzle, 28 }, { pSquash, 48 }, { pDynThresh, -24 }, { pLiquid, 5 }, { pOutput, 5.6f } } },
            { "Creature: Ogre Chest",          { { pAmount, 0 }, { pCross1, 140 }, { pCross2, 1800 }, { pLow, 7 }, { pMid, -2 }, { pHigh, -2 }, { pSquash, 58 }, { pDynThresh, -26 }, { pHeat, 32 }, { pHeatStyle, 2 }, { pPool, 20 }, { pLiquid, 2 }, { pOutput, 9 } } },
            { "Creature: Goblin Shriek",       { { pAmount, 20 }, { pFocus, 60 }, { pCross1, 350 }, { pCross2, 3500 }, { pLow, -3 }, { pHigh, 4 }, { pSizzle, 44 }, { pSquash, 42 }, { pDynThresh, -24 }, { pSplash, 28 }, { pHush, 18 }, { pLiquid, 4 }, { pOutput, 7.1f } } },
            { "Creature: Demon Throat",        { { pAmount, 0 }, { pCross1, 160 }, { pCross2, 2000 }, { pLow, 4 }, { pMid, 3 }, { pHeat, 66 }, { pHeatStyle, 1 }, { pSizzle, 24 }, { pSquash, 52 }, { pDynThresh, -26 }, { pStorm, 18 }, { pLiquid, 5 }, { pOutput, 6.8f } } },
            { "Creature: Spirit Whisper",      { { pAmount, 25 }, { pFocus, 40 }, { pCross2, 5000 }, { pHigh, 3 }, { pSizzle, 44 }, { pHush, 38 }, { pPool, 38 }, { pSquash, 32 }, { pDynThresh, -28 }, { pLoudness, 18 }, { pLiquid, 6 }, { pOutput, 6.3f } } },
            { "Creature: Monster Glue",        { { pAmount, 10 }, { pCross1, 200 }, { pLow, 5 }, { pMid, 2 }, { pSquash, 66 }, { pDynThresh, -28 }, { pLoudness, 42 }, { pHeat, 28 }, { pHeatStyle, 2 }, { pSizzle, 18 }, { pLiquid, 2 }, { pSpeed, 68 }, { pOutput, 8.7f } } },
            { "Creature: Tame the Harsh",      { { pAmount, -45 }, { pFocus, 88 }, { pThreshold, 2 }, { pCross2, 3000 }, { pHigh, -3 }, { pSquash, 30 }, { pDynThresh, -22 }, { pLiquid, 5 }, { pSpeed, 70 }, { pOutput, 7.2f } } },
            // Vocals
            { "Vocals: Polish Bright",         { { pAmount, 22 }, { pFocus, 68 }, { pCross1, 290 }, { pCross2, 3300 }, { pLow, -2 }, { pHigh, 3 }, { pSizzle, 32 }, { pSquash, 38 }, { pDynThresh, -23 }, { pLoudness, 28 }, { pLiquid, 4 }, { pOutput, 3.7f } } },
            { "Vocals: Polish Loud",           { { pAmount, 12 }, { pFocus, 58 }, { pCross1, 240 }, { pCross2, 3000 }, { pHigh, 2.5f }, { pSizzle, 22 }, { pSquash, 58 }, { pDynThresh, -25 }, { pLoudness, 50 }, { pHeat, 16 }, { pLiquid, 3 }, { pOutput, 5.9f } } },
            { "Vocals: Air and Body",          { { pAmount, 8 }, { pFocus, 40 }, { pCross1, 240 }, { pCross2, 4800 }, { pLow, 2.5f }, { pHigh, 3 }, { pSizzle, 38 }, { pSquash, 28 }, { pDynThresh, -23 }, { pHeat, 18 }, { pLiquid, 2 }, { pOutput, 4 } } },
            // Problem
            { "Problem: Honky Fix",            { { pAmount, -55 }, { pFocus, 75 }, { pCross1, 450 }, { pCross2, 1800 }, { pMid, -3 }, { pThreshold, 2 }, { pLiquid, 5 }, { pOutput, 3 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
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
            case pHush: return "Quiet zones slowly drain away (an expander, like a gentle denoiser). 0 is off.";
            case pLow: case pMid: case pHigh: return "Pushes this zone harder (or less) into the dynamics.";
            case pHeat: return "Clipping at the end that adds harmonics and grit without making the sound louder (it is level-matched for a typical signal). More Heat clips earlier.";
            case pHeatStyle: return "Ember: soft and warm. Brand: hard and aggressive. Chalice: lopsided, with even harmonics for a thicker, warmer sound.";
            case pSizzle: return "Adds air and fizz: only the highs (above about 4 kHz) are saturated and the new harmonics are added back, so the low end stays clean.";
            case pStorm: return "One knob to push everything: more tone, more squash, more loudness, more heat, a faster and wilder tank, and the sound's changes whip up waves on the surface. 0 does nothing.";
            case pMix: return "Dry to processed.";
            case pOutput: return "Output level.";
            case pCeiling: return "The highest the output may go: a look-ahead limiter (8 ms, true peak, slow release) that holds loud bass without pops. Adds 8 ms of latency, which the host compensates.";
            case pListen: return "Plays only what Vessel adds or removes (processed minus original).";
            case pTake: return "One control for the direction: left REMOVES (tames loud bands, drains quiet debris, a little squash), right ADDS (emphasizes what stands out, lifts quiet bands, adds loudness and air). 0 is neutral. It works on top of the other controls.";
            default: return "";
        }
    }
}
