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
            { "Mix Bus: Glue",            { { pAmount, -10 }, { pFocus, 30 }, { pSquash, 32 }, { pDynThresh, -21 }, { pLiquid, 0 }, { pSpeed, 30 }, { pOutput, 3.7f } } },
            { "Mix Bus: Open",            { { pAmount, 30 }, { pFocus, 15 }, { pLift, 1 }, { pCross2, 7000 }, { pHigh, 2.5f }, { pSizzle, 25 }, { pLiquid, 1 }, { pSpeed, 35 }, { pOutput, -1.4f } } },
            { "Mix Bus: Warm",            { { pAmount, -25 }, { pFocus, 55 }, { pHeat, 30 }, { pHeatStyle, 2 }, { pLow, 2 }, { pHigh, -3 }, { pLiquid, 1 }, { pSpeed, 25 }, { pOutput, 0.3f } } },
            { "Mix Bus: Tight",           { { pAmount, -20 }, { pFocus, 30 }, { pSquash, 35 }, { pDynThresh, -22 }, { pPool, -50 }, { pCross1, 150 }, { pLow, -4 }, { pLiquid, 0 }, { pOutput, 5.9f } } },
            { "Mix Bus: Even Out",        { { pAmount, -45 }, { pFocus, 5 }, { pThreshold, 1.5f }, { pRange, 8 }, { pSpeed, 15 }, { pLift, 1 }, { pOutput, 1.1f } } },
            { "Mix Bus: Punchy Glue",     { { pAmount, 0 }, { pSquash, 45 }, { pDynThresh, -22 }, { pSplash, 100 }, { pLow, 2 }, { pLiquid, 3 }, { pOutput, 3.8f } } },
            { "Mix Bus: Smooth Top",      { { pAmount, -35 }, { pFocus, 40 }, { pHigh, -5 }, { pCross2, 5000 }, { pLiquid, 1 }, { pSpeed, 30 }, { pOutput, 1.7f } } },
            // Drums
            { "Drums: Punch",             { { pAmount, 0 }, { pSplash, 100 }, { pPool, -30 }, { pSquash, 20 }, { pDynThresh, -16 }, { pLow, 2.5f }, { pCross1, 180 }, { pLiquid, 0 }, { pOutput, 0.7f } } },
            { "Drums: Snap",              { { pAmount, 0 }, { pSplash, 100 }, { pPool, -60 }, { pCross1, 500 }, { pCross2, 4500 }, { pLow, -4 }, { pMid, 2 }, { pHigh, 4 }, { pLiquid, 3 }, { pOutput, -2.5f } } },
            { "Drums: Room",              { { pAmount, 0 }, { pSplash, -30 }, { pPool, 100 }, { pSquash, 45 }, { pDynThresh, -26 }, { pLiquid, 2 }, { pOutput, 8.2f } } },
            { "Drums: Tame",              { { pAmount, -70 }, { pFocus, 75 }, { pThreshold, 2 }, { pRange, 14 }, { pCross2, 6000 }, { pHigh, -4 }, { pSplash, -40 }, { pLiquid, 0 }, { pOutput, 1.3f } } },
            { "Drums: Tight Kit",         { { pAmount, 0 }, { pSplash, 30 }, { pPool, -100 }, { pHush, 45 }, { pLiquid, 3 }, { pOutput, 0.0f } } },
            { "Drums: Fat Kit",           { { pAmount, -15 }, { pSquash, 55 }, { pDynThresh, -26 }, { pPool, 30 }, { pLow, 5 }, { pMid, -2 }, { pHigh, 2 }, { pHeat, 30 }, { pHeatStyle, 1 }, { pLiquid, 2 }, { pSpeed, 20 }, { pOutput, 7.8f } } },
            { "Drums: Parallel Smash",    { { pAmount, 0 }, { pSquash, 100 }, { pDynThresh, -40 }, { pLoudness, 50 }, { pLow, 4 }, { pHigh, 4 }, { pMix, 45 }, { pLiquid, 3 }, { pOutput, 7.1f } } },
            { "Drums: Kick Weight",       { { pAmount, 0 }, { pCross1, 120 }, { pLow, 6 }, { pMid, -3 }, { pSplash, 40 }, { pLiquid, 0 }, { pOutput, 0.2f } } },
            { "Drums: Sustain",           { { pAmount, 0 }, { pSplash, -50 }, { pPool, 100 }, { pCross1, 200 }, { pLow, 3 }, { pHigh, 3 }, { pHeat, 20 }, { pLiquid, 1 }, { pOutput, -1.2f } } },
            // Bass
            { "Bass: Tight Low End",      { { pAmount, -35 }, { pFocus, 75 }, { pSquash, 40 }, { pDynThresh, -22 }, { pPool, -75 }, { pCross1, 140 }, { pLow, 2 }, { pLiquid, 3 }, { pOutput, 6.3f } } },
            { "Bass: Sub Control",        { { pAmount, 0 }, { pCross1, 90 }, { pCross2, 1000 }, { pLow, 8 }, { pSquash, 80 }, { pDynThresh, -22 }, { pLiquid, 1 }, { pOutput, 5.2f } } },
            { "Bass: Growl",              { { pAmount, -20 }, { pCross1, 120 }, { pCross2, 1500 }, { pMid, 3 }, { pSquash, 30 }, { pHeat, 60 }, { pHeatStyle, 2 }, { pSizzle, 25 }, { pLiquid, 5 }, { pOutput, 3.4f } } },
            { "Bass: Round",              { { pAmount, -40 }, { pCross2, 1000 }, { pHigh, -8 }, { pLow, 2 }, { pHeat, 18 }, { pLiquid, 1 }, { pOutput, 4.0f } } },
            { "Bass: Clear",              { { pAmount, 25 }, { pFocus, 80 }, { pCross1, 140 }, { pCross2, 1000 }, { pMid, 4 }, { pLow, -2 }, { pSizzle, 10 }, { pLiquid, 4 }, { pOutput, -2.7f } } },
            { "Bass: Even Notes",         { { pAmount, 0 }, { pCross1, 150 }, { pCross2, 1000 }, { pLow, 5 }, { pMid, 3 }, { pSquash, 60 }, { pDynThresh, -24 }, { pLiquid, 2 }, { pSpeed, 15 }, { pOutput, 7.0f } } },
            // Vocals
            { "Vocals: Presence",         { { pAmount, 30 }, { pFocus, 75 }, { pCross1, 300 }, { pCross2, 2800 }, { pMid, -1.5f }, { pHigh, 4 }, { pSizzle, 15 }, { pSquash, 20 }, { pLiquid, 1 }, { pOutput, -0.5f } } },
            { "Vocals: De-mud",           { { pAmount, -55 }, { pFocus, 40 }, { pThreshold, 2 }, { pCross1, 400 }, { pLow, -5 }, { pLiquid, 1 }, { pOutput, 7.9f } } },
            { "Vocals: Smooth",           { { pAmount, -65 }, { pFocus, 85 }, { pRange, 10 }, { pSpeed, 70 }, { pSquash, 25 }, { pDynThresh, -24 }, { pCross2, 3500 }, { pHigh, -2.5f }, { pLiquid, 1 }, { pOutput, 7.7f } } },
            { "Vocals: Intimate",         { { pAmount, -20 }, { pSquash, 30 }, { pDynThresh, -28 }, { pLow, 3 }, { pHigh, -4 }, { pHush, 40 }, { pHeat, 18 }, { pHeatStyle, 2 }, { pLiquid, 6 }, { pOutput, 7.4f } } },
            { "Vocals: Loud Voice",       { { pAmount, -25 }, { pFocus, 70 }, { pLoudness, 55 }, { pSquash, 35 }, { pDynThresh, -22 }, { pHush, 25 }, { pHeat, 12 }, { pSizzle, 18 }, { pLiquid, 1 }, { pOutput, 3.6f } } },
            { "Vocals: Air",              { { pAmount, 0 }, { pCross2, 6000 }, { pHigh, 5 }, { pSizzle, 55 }, { pLiquid, 4 }, { pOutput, -0.1f } } },
            { "Vocals: Level It",         { { pAmount, 0 }, { pSquash, 65 }, { pDynThresh, -24 }, { pLoudness, 25 }, { pLiquid, 1 }, { pOutput, 3.7f } } },
            { "Vocals: Broadcast",        { { pAmount, -15 }, { pSquash, 55 }, { pDynThresh, -26 }, { pCross1, 200 }, { pCross2, 3500 }, { pLow, 4 }, { pMid, -1 }, { pHigh, 4 }, { pHush, 30 }, { pHeat, 25 }, { pHeatStyle, 1 }, { pLiquid, 3 }, { pOutput, 6.2f } } },
            // Guitars and Keys
            { "Guitars: Loud Solo",       { { pAmount, -20 }, { pLoudness, 65 }, { pSquash, 45 }, { pDynThresh, -24 }, { pHeat, 30 }, { pHeatStyle, 2 }, { pLow, -3 }, { pHigh, 2 }, { pLiquid, 0 }, { pOutput, 5.3f } } },
            { "Guitars: Pick Tamer",      { { pAmount, -50 }, { pFocus, 85 }, { pSplash, -70 }, { pPool, 20 }, { pLiquid, 1 }, { pOutput, 2.4f } } },
            { "Guitars: Ring Remover",    { { pAmount, -85 }, { pFocus, 95 }, { pThreshold, 6 }, { pRange, 15 }, { pSpeed, 55 }, { pWalls, 0 }, { pLiquid, 5 }, { pOutput, 1.3f } } },
            { "Guitars: Crunch",          { { pAmount, 0 }, { pHeat, 55 }, { pHeatStyle, 1 }, { pCross1, 300 }, { pCross2, 3000 }, { pLow, -3 }, { pMid, 3 }, { pSquash, 25 }, { pLiquid, 3 }, { pOutput, 0.8f } } },
            { "Keys: Piano Bloom",        { { pAmount, 0 }, { pLow, 3 }, { pPool, 70 }, { pSquash, 15 }, { pDynThresh, -24 }, { pLiquid, 2 }, { pOutput, 3.5f } } },
            { "Keys: Sit Back",           { { pAmount, -45 }, { pFocus, 30 }, { pCross1, 500 }, { pCross2, 3500 }, { pMid, -4 }, { pSquash, 20 }, { pLiquid, 6 }, { pSpeed, 10 }, { pOutput, 3.4f } } },
            { "Keys: Living Pad",         { { pAmount, 45 }, { pFocus, 30 }, { pThreshold, 2 }, { pSpeed, 18 }, { pWallLeak, 25 }, { pLiquid, 1 }, { pOutput, -2.3f } } },
            // Master
            { "Master: Gentle Lift",      { { pAmount, 20 }, { pFocus, 30 }, { pLift, 1 }, { pLoudness, 25 }, { pSquash, 12 }, { pDynThresh, -20 }, { pHeat, 8 }, { pLiquid, 2 }, { pSpeed, 25 }, { pOutput, 0.8f } } },
            { "Master: Loud Safe",        { { pAmount, 10 }, { pFocus, 40 }, { pLift, 1 }, { pLoudness, 60 }, { pSquash, 30 }, { pDynThresh, -18 }, { pHeat, 20 }, { pCeiling, -1 }, { pLiquid, 2 }, { pOutput, 0.2f } } },
            { "Master: Warm",             { { pAmount, -15 }, { pHeat, 35 }, { pHeatStyle, 2 }, { pLow, 2.5f }, { pHigh, -2 }, { pSquash, 15 }, { pLiquid, 2 }, { pOutput, 1.3f } } },
            { "Master: Transparent Glue", { { pAmount, 0 }, { pSquash, 15 }, { pDynThresh, -18 }, { pLiquid, 2 }, { pOutput, 1.7f } } },
            // Sound Design
            { "Sound Design: Underwater", { { pAmount, 40 }, { pFocus, 20 }, { pSpeed, 15 }, { pCross1, 150 }, { pCross2, 1200 }, { pMid, -3 }, { pHigh, -12 }, { pPool, 40 }, { pLiquid, 6 }, { pOutput, 3.7f } } },
            { "Sound Design: Telephone",  { { pAmount, 0 }, { pCross1, 400 }, { pCross2, 3200 }, { pLow, -12 }, { pMid, 3 }, { pHigh, -12 }, { pSquash, 40 }, { pHeat, 20 }, { pHeatStyle, 1 }, { pLiquid, 0 }, { pOutput, 4.4f } } },
            { "Sound Design: Lo-fi Cup",  { { pAmount, 0 }, { pCross1, 600 }, { pCross2, 2000 }, { pLow, -12 }, { pMid, 6 }, { pHigh, -12 }, { pSquash, 40 }, { pHeat, 45 }, { pHeatStyle, 2 }, { pHush, 25 }, { pLiquid, 6 }, { pOutput, 4.3f } } },
            { "Sound Design: Huge",       { { pAmount, 0 }, { pPool, 100 }, { pSquash, 50 }, { pDynThresh, -30 }, { pLoudness, 40 }, { pLow, 4 }, { pHigh, 3 }, { pSizzle, 25 }, { pLiquid, 6 }, { pOutput, 8.9f } } },
            { "Sound Design: Squashed Sea", { { pAmount, -10 }, { pSquash, 85 }, { pDynThresh, -28 }, { pLoudness, 70 }, { pHeat, 15 }, { pLiquid, 2 }, { pOutput, 10.7f } } },
            { "Sound Design: Radio",      { { pAmount, 0 }, { pCross1, 300 }, { pCross2, 4000 }, { pLow, -9 }, { pMid, 2 }, { pHigh, -8 }, { pHeat, 25 }, { pLiquid, 0 }, { pOutput, 0.5f } } },
            { "Sound Design: Megaphone",  { { pAmount, 0 }, { pCross1, 700 }, { pCross2, 3000 }, { pLow, -12 }, { pMid, 8 }, { pHigh, -12 }, { pSquash, 70 }, { pDynThresh, -26 }, { pHeat, 60 }, { pHeatStyle, 1 }, { pLiquid, 3 }, { pOutput, 8.9f } } },
            { "Sound Design: Gate Garden",{ { pAmount, 0 }, { pHush, 100 }, { pPool, -100 }, { pSquash, 20 }, { pLiquid, 3 }, { pOutput, 1.9f } } },
            { "Sound Design: Glass",      { { pAmount, 60 }, { pFocus, 50 }, { pCross2, 5000 }, { pHigh, 7 }, { pLow, -3 }, { pSizzle, 90 }, { pLiquid, 4 }, { pOutput, -3.8f } } },
            // Problem Solvers
            { "Problem: Harsh Fix",       { { pAmount, 0 }, { pCross1, 1000 }, { pCross2, 6000 }, { pMid, 8 }, { pSquash, 70 }, { pDynThresh, -26 }, { pLiquid, 0 }, { pOutput, 7.9f } } },
            { "Problem: Muddy Fix",       { { pAmount, -55 }, { pFocus, 45 }, { pCross1, 350 }, { pLow, -2.5f }, { pLiquid, 1 }, { pOutput, 1.2f } } },
            { "Problem: Thin Fix",        { { pAmount, 20 }, { pFocus, 30 }, { pCross1, 300 }, { pLow, 6 }, { pHeat, 20 }, { pHeatStyle, 2 }, { pLiquid, 1 }, { pOutput, -3.2f } } },
            { "Problem: Boxy Fix",        { { pAmount, 0 }, { pCross1, 300 }, { pCross2, 1100 }, { pMid, 9 }, { pSquash, 65 }, { pDynThresh, -26 }, { pLiquid, 3 }, { pOutput, 6.7f } } },
            { "Problem: Sibilance Fix",   { { pAmount, 0 }, { pCross1, 1000 }, { pCross2, 5500 }, { pHigh, 10 }, { pSquash, 85 }, { pDynThresh, -28 }, { pLiquid, 3 }, { pOutput, 9.8f } } },
            { "Problem: Boom Fix",        { { pAmount, -80 }, { pSquash, 18 }, { pDynThresh, -16 }, { pFocus, 90 }, { pThreshold, 4 }, { pCross1, 200 }, { pLow, -3 }, { pRange, 15 }, { pLiquid, 1 }, { pOutput, 3.1f } } },
            { "Problem: Noise Fix",       { { pAmount, 0 }, { pHush, 100 }, { pTake, -45 }, { pPool, -50 }, { pSplash, 20 }, { pLiquid, 3 }, { pOutput, 2.2f } } },
            { "Problem: Dull Fix",        { { pAmount, 0 }, { pCross1, 1000 }, { pCross2, 4000 }, { pMid, 3 }, { pHigh, 6 }, { pSplash, 20 }, { pLiquid, 4 }, { pOutput, -2.2f } } },
            // The liquids
            { "Font: Clean Water",        { { pAmount, -40 }, { pFocus, 95 }, { pSplash, 60 }, { pPool, -40 }, { pLiquid, 0 }, { pOutput, 1.1f } } },
            { "Chrism: Silk",             { { pAmount, -45 }, { pFocus, 20 }, { pSpeed, 20 }, { pSquash, 15 }, { pHeat, 18 }, { pHigh, -2 }, { pLiquid, 1 }, { pOutput, 2.7f } } },
            { "Mead: Mead Bus",           { { pAmount, -30 }, { pFocus, 10 }, { pLoudness, 20 }, { pSquash, 30 }, { pDynThresh, -20 }, { pPool, 20 }, { pLiquid, 2 }, { pSpeed, 8 }, { pOutput, 2.0f } } },
            { "Quicksilver: Slam",        { { pAmount, 0 }, { pLoudness, 70 }, { pSquash, 70 }, { pDynThresh, -26 }, { pSplash, 100 }, { pHeat, 35 }, { pHeatStyle, 1 }, { pLiquid, 3 }, { pOutput, 7.8f } } },
            { "Elixir: Air",              { { pAmount, 35 }, { pFocus, 60 }, { pSplash, 40 }, { pSizzle, 45 }, { pHigh, 2 }, { pLiquid, 4 }, { pSpeed, 60 }, { pOutput, -2.0f } } },
            { "Ichor: Spike Hunter",      { { pAmount, -100 }, { pSquash, 35 }, { pDynThresh, -22 }, { pFocus, 100 }, { pThreshold, 2 }, { pRange, 18 }, { pSpeed, 100 }, { pLiquid, 5 }, { pOutput, 7.9f } } },
            { "Pitch: The Pitch",         { { pAmount, -60 }, { pFocus, 65 }, { pSquash, 55 }, { pDynThresh, -22 }, { pHeat, 10 }, { pLiquid, 6 }, { pSpeed, 10 }, { pOutput, 5.4f } } },
            // Storm
            { "Storm: Drizzle",           { { pAmount, -15 }, { pStorm, 25 }, { pLiquid, 3 }, { pOutput, -0.5f } } },
            { "Storm: Front",             { { pAmount, 20 }, { pStorm, 55 }, { pLiquid, 0 }, { pLoudness, 25 }, { pSquash, 25 }, { pOutput, -2.0f } } },
            { "Storm: Rolling",           { { pAmount, -20 }, { pStorm, 45 }, { pLiquid, 2 }, { pSpeed, 15 }, { pOutput, -0.9f } } },
            { "Storm: Whiplash",          { { pAmount, 0 }, { pStorm, 70 }, { pLiquid, 3 }, { pSplash, 30 }, { pOutput, -2.2f } } },
            { "Storm: Overflow",          { { pAmount, 0 }, { pStorm, 100 }, { pLiquid, 3 }, { pHeat, 20 }, { pOutput, -2.0f } } },
            // Remove / Add
            { "Remove: Take Away",        { { pAmount, 0 }, { pTake, -60 }, { pFocus, 70 }, { pLiquid, 1 }, { pOutput, 2.8f } } },
            { "Remove: Deep Clean",       { { pAmount, 0 }, { pTake, -100 }, { pFocus, 85 }, { pHush, 40 }, { pSquash, 25 }, { pLiquid, 5 }, { pOutput, 4.3f } } },
            { "Add: Give Life",           { { pAmount, 0 }, { pTake, 55 }, { pFocus, 55 }, { pLiquid, 4 }, { pSpeed, 40 }, { pOutput, -5.9f } } },
            { "Add: Body",                { { pAmount, 0 }, { pTake, 30 }, { pFocus, 15 }, { pCross1, 350 }, { pLow, 5 }, { pHeat, 15 }, { pLiquid, 2 }, { pSpeed, 15 }, { pOutput, -4.5f } } },
            { "Add: Maximum",             { { pAmount, 0 }, { pTake, 100 }, { pFocus, 60 }, { pLiquid, 3 }, { pOutput, -9.7f } } },
            // ---- 1.6: more starting points, by instrument, job and genre
            { "Mix Bus: Wide Open",       { { pAmount, 25 }, { pFocus, 20 }, { pLift, 1 }, { pCross1, 200 }, { pCross2, 4000 }, { pMid, -2 }, { pHigh, 3 }, { pSizzle, 35 }, { pLiquid, 4 }, { pSpeed, 55 }, { pOutput, -0.5f } } },
            { "Mix Bus: Vintage Console", { { pAmount, -20 }, { pFocus, 40 }, { pHeat, 45 }, { pHeatStyle, 1 }, { pSquash, 22 }, { pDynThresh, -20 }, { pLow, 1.5f }, { pHigh, -1.5f }, { pLiquid, 2 }, { pSpeed, 20 }, { pOutput, 2.4f } } },
            { "Mix Bus: Loud Pop",        { { pAmount, 10 }, { pFocus, 25 }, { pLow, 2.5f }, { pPool, -25 }, { pLoudness, 45 }, { pSquash, 40 }, { pDynThresh, -22 }, { pSplash, 40 }, { pHigh, 2.5f }, { pSizzle, 20 }, { pLiquid, 3 }, { pOutput, 1.4f } } },
            { "Mix Bus: Rock Glue",       { { pAmount, -10 }, { pSquash, 50 }, { pDynThresh, -24 }, { pMid, 2 }, { pHeat, 30 }, { pHeatStyle, 2 }, { pLiquid, 5 }, { pSpeed, 60 }, { pOutput, 5.3f } } },
            { "Mix Bus: Dance Pump",      { { pAmount, 0 }, { pSquash, 70 }, { pDynThresh, -28 }, { pSplash, 70 }, { pPool, -40 }, { pCross1, 100 }, { pLow, 3 }, { pLiquid, 3 }, { pSpeed, 85 }, { pOutput, 10.3f } } },
            { "Drums: Gated Room",        { { pAmount, 0 }, { pSplash, 50 }, { pPool, 100 }, { pHush, 70 }, { pSquash, 40 }, { pDynThresh, -30 }, { pLiquid, 3 }, { pOutput, 10.2f } } },
            { "Drums: Crisp Hats",        { { pAmount, 25 }, { pFocus, 65 }, { pCross1, 1000 }, { pCross2, 6000 }, { pLow, -6 }, { pHigh, 4 }, { pSizzle, 40 }, { pSplash, 60 }, { pLiquid, 4 }, { pOutput, -1.0f } } },
            { "Drums: Vintage Kit",       { { pAmount, -25 }, { pHeat, 55 }, { pHeatStyle, 2 }, { pCross2, 5000 }, { pHigh, -4 }, { pLow, 3 }, { pSquash, 30 }, { pDynThresh, -22 }, { pLiquid, 2 }, { pOutput, 4.4f } } },
            { "Drums: Snare Crack",       { { pAmount, 15 }, { pCross1, 700 }, { pCross2, 5000 }, { pMid, 3 }, { pHigh, 2 }, { pSplash, 100 }, { pPool, -70 }, { pLiquid, 5 }, { pOutput, -2.7f } } },
            { "Drums: Big Toms",          { { pAmount, 0 }, { pCross1, 150 }, { pCross2, 1200 }, { pLow, 4 }, { pMid, -3 }, { pPool, 60 }, { pSquash, 30 }, { pDynThresh, -24 }, { pLiquid, 2 }, { pOutput, 6.3f } } },
            { "Drums: Lo-fi Loop",        { { pAmount, -20 }, { pCross1, 300 }, { pCross2, 2500 }, { pLow, 3 }, { pHigh, -9 }, { pHeat, 55 }, { pHeatStyle, 1 }, { pSquash, 45 }, { pDynThresh, -26 }, { pLiquid, 6 }, { pOutput, 7.9f } } },
            { "Bass: Synth Weight",       { { pAmount, 0 }, { pCross1, 70 }, { pCross2, 1000 }, { pLow, 5 }, { pHigh, -5 }, { pSquash, 55 }, { pDynThresh, -26 }, { pLiquid, 3 }, { pOutput, 8.6f } } },
            { "Bass: Finger Pop",         { { pAmount, 20 }, { pCross1, 200 }, { pCross2, 1800 }, { pMid, 4 }, { pHigh, 2 }, { pSplash, 55 }, { pSizzle, 20 }, { pLiquid, 5 }, { pOutput, -4.9f } } },
            { "Bass: Dirty Grit",         { { pAmount, 0 }, { pCross1, 140 }, { pHeat, 75 }, { pHeatStyle, 1 }, { pMid, 2 }, { pSquash, 35 }, { pLiquid, 5 }, { pOutput, 0.9f } } },
            { "Vocals: Rap Forward",      { { pAmount, 10 }, { pFocus, 70 }, { pSquash, 55 }, { pDynThresh, -24 }, { pCross1, 250 }, { pLow, -2 }, { pMid, 2 }, { pHigh, 3 }, { pSizzle, 25 }, { pLiquid, 5 }, { pOutput, 4.3f } } },
            { "Vocals: Soft Whisper",     { { pAmount, -30 }, { pHush, 35 }, { pSquash, 35 }, { pDynThresh, -30 }, { pCross2, 5000 }, { pHigh, 3 }, { pSizzle, 20 }, { pLiquid, 6 }, { pSpeed, 20 }, { pOutput, 10.2f } } },
            { "Vocals: Backing Pad",      { { pAmount, -50 }, { pFocus, 30 }, { pSquash, 40 }, { pDynThresh, -26 }, { pCross1, 300 }, { pMid, -3 }, { pHigh, -3 }, { pPool, 40 }, { pLiquid, 2 }, { pOutput, 8.2f } } },
            { "Vocals: Choir Blend",      { { pAmount, -35 }, { pFocus, 20 }, { pSpeed, 15 }, { pPool, 60 }, { pLow, -2 }, { pHigh, 2 }, { pLiquid, 2 }, { pOutput, 1.8f } } },
            { "Vocals: Radio Pop",        { { pAmount, 35 }, { pFocus, 85 }, { pCross1, 350 }, { pCross2, 3500 }, { pLow, -3 }, { pMid, -2 }, { pLoudness, 35 }, { pSquash, 45 }, { pDynThresh, -24 }, { pHigh, 4 }, { pSizzle, 40 }, { pHeat, 30 }, { pLiquid, 4 }, { pOutput, 1.7f } } },
            { "Guitars: Acoustic Sparkle", { { pAmount, 20 }, { pFocus, 40 }, { pCross2, 5000 }, { pHigh, 4 }, { pSizzle, 45 }, { pSplash, 35 }, { pLiquid, 4 }, { pOutput, -1.6f } } },
            { "Guitars: Wall of Rhythm",  { { pAmount, -25 }, { pHeat, 40 }, { pHeatStyle, 1 }, { pSquash, 45 }, { pDynThresh, -22 }, { pCross1, 250 }, { pLow, -3 }, { pMid, 2 }, { pLiquid, 1 }, { pOutput, 4.6f } } },
            { "Guitars: Clean Chime",     { { pAmount, 15 }, { pFocus, 70 }, { pCross1, 500 }, { pCross2, 4000 }, { pHigh, 3 }, { pLow, -3 }, { pSpeed, 40 }, { pLiquid, 4 }, { pOutput, 0.5f } } },
            { "Keys: Electric Piano",     { { pAmount, -15 }, { pHeat, 25 }, { pHeatStyle, 2 }, { pLow, 2 }, { pPool, 30 }, { pCross2, 4000 }, { pHigh, -2 }, { pLiquid, 1 }, { pOutput, -0.2f } } },
            { "Keys: Organ Glue",         { { pAmount, -40 }, { pFocus, 25 }, { pSquash, 35 }, { pDynThresh, -22 }, { pMid, -3 }, { pCross1, 400 }, { pLiquid, 2 }, { pSpeed, 12 }, { pOutput, 5.1f } } },
            { "Master: Streaming Ready",  { { pAmount, 5 }, { pFocus, 35 }, { pLoudness, 40 }, { pSquash, 25 }, { pDynThresh, -18 }, { pCeiling, -1 }, { pLiquid, 2 }, { pOutput, -1.1f } } },
            { "Master: Wide Air",         { { pAmount, 20 }, { pLift, 1 }, { pCross2, 8000 }, { pHigh, 3 }, { pSizzle, 30 }, { pLiquid, 4 }, { pSpeed, 40 }, { pOutput, -1.0f } } },
            { "Master: Low End Control",  { { pAmount, -15 }, { pFocus, 70 }, { pCross1, 120 }, { pLow, -3 }, { pSquash, 30 }, { pDynThresh, -20 }, { pPool, -30 }, { pLiquid, 1 }, { pOutput, 4.6f } } },
            { "Strings: Smooth Section",  { { pAmount, -55 }, { pFocus, 30 }, { pCross2, 4000 }, { pHigh, -3 }, { pSpeed, 15 }, { pLiquid, 1 }, { pOutput, 1.9f } } },
            { "Strings: Attack Bite",     { { pAmount, 10 }, { pSplash, 70 }, { pCross1, 800 }, { pMid, 3 }, { pSizzle, 20 }, { pLiquid, 5 }, { pOutput, -1.5f } } },
            { "Strings: Wide Pad",        { { pAmount, 20 }, { pFocus, 15 }, { pPool, 80 }, { pCross2, 6000 }, { pHigh, 2 }, { pSpeed, 15 }, { pLiquid, 2 }, { pOutput, -1.0f } } },
            { "Synth: Tame Lead",         { { pAmount, -60 }, { pSquash, 18 }, { pDynThresh, -16 }, { pFocus, 80 }, { pCross1, 700 }, { pCross2, 5000 }, { pHigh, -3 }, { pThreshold, 2 }, { pLiquid, 1 }, { pOutput, 3.0f } } },
            { "Synth: Pluck Snap",        { { pAmount, 0 }, { pSplash, 100 }, { pPool, -80 }, { pCross2, 6000 }, { pHigh, 3 }, { pSizzle, 20 }, { pLiquid, 3 }, { pOutput, -0.9f } } },
            { "Synth: Fat Pad",           { { pAmount, 15 }, { pFocus, 20 }, { pPool, 60 }, { pLow, 3 }, { pHeat, 20 }, { pHeatStyle, 2 }, { pSpeed, 25 }, { pLiquid, 2 }, { pOutput, -1.6f } } },
            { "Synth: Saw Tamer",         { { pAmount, -65 }, { pSquash, 18 }, { pDynThresh, -16 }, { pLow, -2 }, { pHeat, 15 }, { pFocus, 60 }, { pThreshold, 3 }, { pRange, 14 }, { pCross1, 600 }, { pCross2, 4500 }, { pHigh, -2 }, { pLiquid, 5 }, { pOutput, 4.4f } } },
            { "Podcast: Warm Voice",      { { pAmount, -30 }, { pSquash, 55 }, { pDynThresh, -26 }, { pCross1, 200 }, { pLow, 3 }, { pMid, -1 }, { pHush, 35 }, { pHeat, 20 }, { pHeatStyle, 2 }, { pLiquid, 2 }, { pOutput, 8.0f } } },
            { "Podcast: Clear Talk",      { { pAmount, 10 }, { pFocus, 65 }, { pSquash, 50 }, { pDynThresh, -24 }, { pCross1, 300 }, { pLow, -4 }, { pHigh, 3 }, { pHush, 40 }, { pLiquid, 4 }, { pOutput, 5.9f } } },
            { "Podcast: Fix Bad Room",    { { pAmount, -70 }, { pFocus, 70 }, { pThreshold, 2 }, { pCross1, 350 }, { pLow, -4 }, { pPool, -80 }, { pHush, 70 }, { pSquash, 40 }, { pDynThresh, -26 }, { pLiquid, 1 }, { pOutput, 9.0f } } },
            { "Podcast: Voice Over",      { { pAmount, -20 }, { pSquash, 70 }, { pDynThresh, -28 }, { pLoudness, 30 }, { pLow, 2 }, { pHigh, 2 }, { pHush, 30 }, { pLiquid, 3 }, { pOutput, 8.3f } } },
            { "Lo-fi: Dusty Tape",        { { pAmount, -10 }, { pCross2, 4000 }, { pHigh, -7 }, { pLow, 2 }, { pHeat, 60 }, { pHeatStyle, 2 }, { pSquash, 25 }, { pLiquid, 6 }, { pSpeed, 10 }, { pOutput, 1.6f } } },
            { "Lo-fi: Crushed Radio",     { { pAmount, 0 }, { pCross1, 500 }, { pCross2, 3000 }, { pLow, -8 }, { pHigh, -6 }, { pMid, 3 }, { pHeat, 70 }, { pHeatStyle, 1 }, { pSquash, 60 }, { pDynThresh, -26 }, { pLiquid, 3 }, { pOutput, 7.5f } } },
            { "Lo-fi: Vinyl Warmth",      { { pAmount, -20 }, { pHeat, 35 }, { pHeatStyle, 0 }, { pLow, 3 }, { pHigh, -5 }, { pPool, 30 }, { pLiquid, 2 }, { pSpeed, 15 }, { pOutput, -0.1f } } },
            { "Cinematic: Big Trailer",   { { pAmount, 25 }, { pPool, 60 }, { pLoudness, 60 }, { pSquash, 75 }, { pDynThresh, -24 }, { pLow, 6 }, { pHigh, 0 }, { pHeat, 30 }, { pHeatStyle, 1 }, { pStorm, 20 }, { pLiquid, 0 }, { pOutput, 2.8f } } },
            { "Cinematic: Tension Bed",   { { pAmount, -40 }, { pFocus, 25 }, { pPool, 60 }, { pHigh, -4 }, { pLow, 2 }, { pStorm, 25 }, { pSpeed, 10 }, { pLiquid, 2 }, { pOutput, -0.2f } } },
            { "Cinematic: Impact Tail",   { { pAmount, 0 }, { pSplash, 100 }, { pPool, 100 }, { pLow, 3 }, { pHeat, 20 }, { pSizzle, 20 }, { pLiquid, 3 }, { pOutput, -1.2f } } },
            { "Cinematic: Dialogue Lift", { { pAmount, -10 }, { pFocus, 70 }, { pSquash, 40 }, { pDynThresh, -26 }, { pCross1, 250 }, { pLow, -3 }, { pMid, 2 }, { pHigh, 2 }, { pHush, 25 }, { pLiquid, 1 }, { pOutput, 7.3f } } },
            { "Sound Design: Alien Shimmer", { { pAmount, 50 }, { pFocus, 30 }, { pCross2, 4500 }, { pHigh, 6 }, { pSizzle, 70 }, { pStorm, 40 }, { pSpeed, 70 }, { pLiquid, 4 }, { pOutput, -2.6f } } },
            { "Sound Design: Pumping Cave", { { pAmount, 0 }, { pPool, 90 }, { pSquash, 70 }, { pDynThresh, -30 }, { pSplash, 40 }, { pLow, 3 }, { pHigh, -4 }, { pLiquid, 6 }, { pSpeed, 15 }, { pOutput, 11.1f } } },
            { "Sound Design: Broken Speaker", { { pAmount, 0 }, { pCross1, 600 }, { pCross2, 2600 }, { pLow, -10 }, { pHigh, -9 }, { pMid, 4 }, { pHeat, 85 }, { pHeatStyle, 1 }, { pStorm, 30 }, { pLiquid, 5 }, { pOutput, 0.4f } } },
            { "Problem: Harsh Vocal Sibilance", { { pAmount, -85 }, { pSquash, 30 }, { pDynThresh, -20 }, { pFocus, 100 }, { pCross1, 1000 }, { pCross2, 8000 }, { pHigh, -3 }, { pThreshold, 2 }, { pRange, 12 }, { pSpeed, 85 }, { pLiquid, 5 }, { pOutput, 5.8f } } },
            { "Problem: Flat Mix",        { { pAmount, 35 }, { pFocus, 30 }, { pLift, 1 }, { pSplash, 50 }, { pPool, -20 }, { pHigh, 2 }, { pLow, 1.5f }, { pLiquid, 3 }, { pOutput, -2.1f } } },
            // ---- 1.18: creature voices and vocal polish (Output set by tests/t_calib.cpp on the synthetic vocal; not heard)
            { "Creature: Beast Body",     { { pAmount, 0 }, { pCross1, 180 }, { pLow, 5 }, { pMid, 2 }, { pSquash, 55 }, { pDynThresh, -24 }, { pHeat, 40 }, { pHeatStyle, 1 }, { pSizzle, 15 }, { pLoudness, 35 }, { pLiquid, 2 }, { pOutput, 5.5f } } },
            { "Creature: Growl Bite",     { { pAmount, 10 }, { pFocus, 60 }, { pCross1, 250 }, { pCross2, 2200 }, { pMid, 4 }, { pHigh, 3 }, { pHeat, 55 }, { pHeatStyle, 1 }, { pSizzle, 30 }, { pSquash, 50 }, { pDynThresh, -24 }, { pLiquid, 5 }, { pOutput, 5.4f } } },
            { "Creature: Ogre Chest",     { { pAmount, 0 }, { pCross1, 140 }, { pCross2, 1800 }, { pLow, 7 }, { pMid, -2 }, { pHigh, -2 }, { pSquash, 60 }, { pDynThresh, -26 }, { pHeat, 35 }, { pHeatStyle, 2 }, { pPool, 20 }, { pLiquid, 2 }, { pOutput, 8.9f } } },
            { "Creature: Goblin Shriek",  { { pAmount, 20 }, { pFocus, 60 }, { pCross1, 350 }, { pCross2, 3500 }, { pLow, -3 }, { pHigh, 4 }, { pSizzle, 45 }, { pSquash, 45 }, { pDynThresh, -24 }, { pSplash, 30 }, { pHush, 20 }, { pLiquid, 4 }, { pOutput, 7.2f } } },
            { "Creature: Demon Throat",   { { pAmount, 0 }, { pCross1, 160 }, { pCross2, 2000 }, { pLow, 4 }, { pMid, 3 }, { pHeat, 70 }, { pHeatStyle, 1 }, { pSizzle, 25 }, { pSquash, 55 }, { pDynThresh, -26 }, { pStorm, 20 }, { pLiquid, 5 }, { pOutput, 6.5f } } },
            { "Creature: Spirit Whisper", { { pAmount, 25 }, { pFocus, 40 }, { pCross2, 5000 }, { pHigh, 3 }, { pSizzle, 45 }, { pHush, 40 }, { pPool, 40 }, { pSquash, 35 }, { pDynThresh, -28 }, { pLoudness, 20 }, { pLiquid, 6 }, { pOutput, 6.4f } } },
            { "Creature: Monster Glue",   { { pAmount, 10 }, { pCross1, 200 }, { pLow, 5 }, { pMid, 2 }, { pSquash, 70 }, { pDynThresh, -28 }, { pLoudness, 45 }, { pHeat, 30 }, { pHeatStyle, 2 }, { pSizzle, 20 }, { pLiquid, 2 }, { pSpeed, 70 }, { pOutput, 8.7f } } },
            { "Creature: Tame the Harsh", { { pAmount, -50 }, { pFocus, 80 }, { pThreshold, 2 }, { pCross2, 3000 }, { pHigh, -2 }, { pSquash, 30 }, { pDynThresh, -22 }, { pLiquid, 1 }, { pOutput, 7.0f } } },
            { "Vocals: Polish Bright",    { { pAmount, 25 }, { pFocus, 70 }, { pCross1, 300 }, { pCross2, 3500 }, { pLow, -2 }, { pHigh, 3 }, { pSizzle, 35 }, { pSquash, 40 }, { pDynThresh, -24 }, { pLoudness, 30 }, { pLiquid, 4 }, { pOutput, 4.3f } } },
            { "Vocals: Polish Loud",      { { pAmount, 15 }, { pFocus, 60 }, { pCross1, 250 }, { pCross2, 3200 }, { pHigh, 2.5f }, { pSizzle, 25 }, { pSquash, 60 }, { pDynThresh, -26 }, { pLoudness, 55 }, { pHeat, 18 }, { pLiquid, 3 }, { pOutput, 6.5f } } },
            { "Vocals: Air and Body",     { { pAmount, 10 }, { pFocus, 40 }, { pCross1, 250 }, { pCross2, 5000 }, { pLow, 2.5f }, { pHigh, 3 }, { pSizzle, 40 }, { pSquash, 30 }, { pDynThresh, -24 }, { pHeat, 20 }, { pLiquid, 2 }, { pOutput, 4.6f } } },
            { "Problem: Honky Fix",       { { pAmount, -60 }, { pFocus, 75 }, { pCross1, 450 }, { pCross2, 1800 }, { pMid, -3 }, { pThreshold, 2 }, { pLiquid, 5 }, { pOutput, 2.6f } } },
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
