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
        // One idea each, named for what it does. Every preset is level-matched to the input (Output) except the Loud ones, and measured in tests/t_presets.cpp.
        static const std::vector<sk::Preset> p =
        {
            { "Vessel",                   {} },
            // Tone: which bands stand out
            { "Tame: Even Out",           { { pAmount, -80 }, { pFocus, 10 }, { pThreshold, 1 }, { pRange, 15 }, { pSpeed, 100 }, { pOutput, 6.8f } } },
            { "Tame: Spikes Only",        { { pAmount, -100 }, { pFocus, 100 }, { pThreshold, 3 }, { pRange, 15 }, { pSpeed, 80 }, { pOutput, 3.9f } } },
            { "Tame: Harsh Highs",        { { pAmount, 0 }, { pCross1, 1000 }, { pCross2, 3000 }, { pHigh, 8 }, { pSquash, 70 }, { pDynThresh, -26 }, { pLiquid, 0 }, { pOutput, 7.5f } } },
            { "Emphasize: Presence",      { { pAmount, 100 }, { pFocus, 25 }, { pThreshold, 2 }, { pRange, 15 }, { pSpeed, 100 }, { pOutput, -8.8f } } },
            { "Emphasize: Air",           { { pAmount, 0 }, { pCross2, 6000 }, { pHigh, 3 }, { pSizzle, 60 }, { pLiquid, 4 }, { pOutput, -0.6f } } },
            // Dynamics: how loud things are against each other
            { "Glue: Light",              { { pAmount, 0 }, { pSquash, 25 }, { pDynThresh, -20 }, { pLiquid, 1 }, { pOutput, 2.9f } } },
            { "Glue: Thick",              { { pAmount, 0 }, { pSquash, 55 }, { pDynThresh, -26 }, { pLiquid, 2 }, { pOutput, 7.9f } } },
            { "Level: Even It Out",       { { pAmount, 0 }, { pSquash, 85 }, { pDynThresh, -30 }, { pLoudness, 20 }, { pLiquid, 0 }, { pOutput, 10.6f } } },
            // Transients: the front and the tail of every hit
            { "Punch: Sharper Hits",      { { pAmount, 0 }, { pSplash, 100 }, { pPool, -20 }, { pOutput, -0.4f } } },
            { "Punch: Softer Hits",       { { pAmount, 0 }, { pSplash, -70 }, { pOutput, 0.2f } } },
            { "Tails: Longer",            { { pAmount, 0 }, { pPool, 100 }, { pSplash, -20 }, { pOutput, 0 } } },
            { "Tails: Tighter",           { { pAmount, 0 }, { pPool, -100 }, { pLiquid, 3 }, { pOutput, 0.1f } } },
            { "Clean: Remove Noise",      { { pAmount, 0 }, { pHush, 80 }, { pOutput, 0 } } },
            // Loudness and colour
            { "Loud: Safe",               { { pAmount, 0 }, { pLoudness, 50 }, { pSquash, 30 }, { pDynThresh, -20 }, { pHeat, 12 }, { pCeiling, -1 }, { pLiquid, 2 }, { pOutput, 2.1f } } },
            { "Loud: Slam",               { { pAmount, 0 }, { pLoudness, 70 }, { pSquash, 70 }, { pDynThresh, -26 }, { pSplash, 60 }, { pHeat, 30 }, { pHeatStyle, 1 }, { pLiquid, 3 }, { pOutput, 8 } } },
            { "Warm: Tape",               { { pAmount, 0 }, { pHeat, 12 }, { pHeatStyle, 2 }, { pLow, 2 }, { pHigh, -2 }, { pSquash, 12 }, { pLiquid, 1 }, { pOutput, 1.1f } } },
            { "Grit: Overdrive",          { { pAmount, 0 }, { pHeat, 100 }, { pHeatStyle, 0 }, { pOutput, -0.6f } } },
            // Big: one-knob loudness for sound design, the way a loudness maximizer is used (a nice push, a hard push, one band at a time). All are louder than the input on purpose.
            { "Big: Nice",                { { pAmount, 0 }, { pLoudness, 35 }, { pLiquid, 1 }, { pHeat, 10 }, { pCeiling, -1 }, { pOutput, -2.5f } } },
            { "Big: Push",                { { pAmount, 0 }, { pLoudness, 60 }, { pLiquid, 0 }, { pHeat, 25 }, { pSplash, 30 }, { pCeiling, -1 }, { pOutput, -2.9f } } },
            { "Big: Stress",              { { pAmount, 0 }, { pLoudness, 100 }, { pLiquid, 3 }, { pHeat, 60 }, { pCeiling, -1 }, { pOutput, -0.2f } } },
            { "Big: Lows",                { { pAmount, 0 }, { pLoudness, 60 }, { pLow, 12 }, { pMid, -6 }, { pHigh, -6 }, { pCeiling, -1 }, { pOutput, -6 } } },
            { "Big: Mids",                { { pAmount, 0 }, { pLoudness, 60 }, { pLow, -6 }, { pMid, 12 }, { pHigh, -6 }, { pCeiling, -1 }, { pOutput, -5.7f } } },
            { "Big: Highs",               { { pAmount, 0 }, { pLoudness, 60 }, { pLow, -6 }, { pMid, -6 }, { pHigh, 12 }, { pSizzle, 30 }, { pCeiling, -1 }, { pOutput, -4.5f } } },
            { "Big: Quiet Floor",         { { pAmount, 0 }, { pLoudness, 60 }, { pHush, 80 }, { pHeat, 15 }, { pCeiling, -1 }, { pOutput, -4.2f } } },
            { "Big: Small Sound Bigger",  { { pAmount, 0 }, { pLoudness, 70 }, { pLiquid, 2 }, { pHeat, 40 }, { pHeatStyle, 2 }, { pSizzle, 25 }, { pCeiling, -1 }, { pOutput, -2.5f } } },
            // The master direction
            { "Take Away",                { { pAmount, 0 }, { pTake, -100 }, { pFocus, 50 }, { pSpeed, 100 }, { pThreshold, 1 }, { pRange, 15 }, { pOutput, 7.6f } } },
            { "Give Life",                { { pAmount, 0 }, { pTake, 100 }, { pFocus, 50 }, { pSpeed, 100 }, { pThreshold, 1 }, { pRange, 15 }, { pOutput, -12.8f } } },
            // Storm and a sound
            { "Storm: Rolling",           { { pAmount, -20 }, { pStorm, 40 }, { pLiquid, 2 }, { pSpeed, 15 }, { pOutput, -1.4f } } },
            { "Storm: Whiplash",          { { pAmount, 0 }, { pStorm, 75 }, { pLiquid, 3 }, { pOutput, -3.6f } } },
            { "Voice: Telephone",         { { pAmount, 0 }, { pCross1, 400 }, { pCross2, 3200 }, { pLow, -12 }, { pMid, 3 }, { pHigh, -12 }, { pSquash, 40 }, { pHeat, 20 }, { pHeatStyle, 1 }, { pOutput, 4.4f } } },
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
            case pHush: return "A denoiser in front of the dynamics. Each zone that is quieter than a floor is turned down before Loudness, Squash and the rest see it, so a boost does not lift the noise with it. The floor rises from very quiet to a firm gate as you turn it up; 0 is off.";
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
