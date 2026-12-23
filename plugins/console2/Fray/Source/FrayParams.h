#pragma once

// Fray parameter table and presets: distortion, saturation and tremolo in one.
// 24 drive modes (up to three bands, each its own mode and drive), 13 tremolo modes (free or in time with the tempo) that can move the drive, a Damage macro
// (drive plus random dropouts) that walks a sound from clean to broken, and a Spread that turns the tremolo around a surround room.

#include "SkParams.h"
#include <vector>

namespace fry
{
    inline const char* const kModeNames[24] =
    {
        "Tape", "Tube", "Triode", "Pentode", "Transformer", "Soft Diode", "Hard Diode", "Hard Clip", "Soft Clip", "Sine Fold", "Triangle Fold", "Half Rectify",
        "Full Rectify", "Rails", "Fuzz", "Octave Fuzz", "Sine Shaper", "Chebyshev 2", "Chebyshev 3", "Harmonic Stack", "Bit Crush", "Sample Reduce", "Dead Zone", "Staircase"
    };
    // one line for each drive mode: what it does (shown in the mode picker)
    inline const char* const kModeInfo[24] =
    {
        "Tape: smooth, symmetrical saturation. Peaks round off gently, odd harmonics, the safe warm one.",
        "Tube: lopsided, the top squashes more than the bottom. Adds even harmonics: warm and thick.",
        "Triode: a soft, gently asymmetric curve with a tight, singing top. Mild even harmonics.",
        "Pentode: stays clean, then turns a sharp corner into the limit. Punchy, with some grit.",
        "Transformer: very soft, round compression of the peaks. Dense, full lows, little fizz.",
        "Soft Diode: a log curve. Quiet parts are lifted, loud ones soften slowly. Warm, singing overdrive.",
        "Hard Diode: one side clips fast, the other barely. Ragged, buzzy even harmonics.",
        "Hard Clip: a straight line, then a flat cut. Bright, harsh, plenty of odd harmonics.",
        "Soft Clip: a cubic curve that flattens the top. Cleaner than Hard Clip, still crisp.",
        "Sine Fold: past the top the wave turns back on itself. Metallic, bell-like overtones.",
        "Triangle Fold: a harder fold that keeps turning. Raw, buzzing, synth-like.",
        "Half Rectify: the lower half of the wave is cut off. Octave-up and even harmonics, thin and buzzy.",
        "Full Rectify: the wave is flipped upward. An octave up, with the original almost gone.",
        "Rails: the top and bottom stop at different heights, like a starved supply. Gritty, lopsided.",
        "Fuzz: a very high gain with a bias, so the wave sputters near zero. Thick, woolly, spitting.",
        "Octave Fuzz: a fuzz mixed with a rectified copy. A thick octave above that follows what you play.",
        "Sine Shaper: a sine wave bent into the curve. Smooth to start, glassy and hollow when pushed.",
        "Chebyshev 2: adds the second harmonic and nothing else. A clean octave-up shimmer on tones.",
        "Chebyshev 3: adds the third harmonic. A hollow, clarinet-like edge.",
        "Harmonic Stack: the 2nd, 3rd, 4th and 5th harmonics together. Rich, organ-like thickening.",
        "Bit Crush: cuts the number of steps in the level (the drive sets how few). Digital grit and noise. Not oversampled.",
        "Sample Reduce: holds each sample for longer (the drive sets how long). Aliased, radio-like. Not oversampled.",
        "Dead Zone: quiet sounds are cut away completely, loud ones pass. Gates tails, crossover grit.",
        "Staircase: the level is quantised into steps over a soft base. Coarse, game-console crunch."
    };
    inline const char* const kTremNames[13] =
    {
        "Sine", "Triangle", "Square", "Saw Up", "Saw Down", "Opto", "Harmonic", "Stutter Gate", "Random Steps", "Smooth Random", "Ducker", "Engine", "Power Fail"
    };
    inline const char* const kNoteNames[8]  = { "1/1", "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
    inline const double kNoteBeats[8]       = { 4.0, 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    inline const char* const kBandsNames[2] = { "1 Band", "3 Bands" };
    inline const char* const kHTrNames[14] =
    {
        "As Set", "Sine", "Triangle", "Square", "Saw Up", "Saw Down", "Opto", "Harmonic", "Stutter Gate", "Random Steps", "Smooth Random", "Ducker", "Engine", "Power Fail"
    };
    inline const char* const kHitCurveNames[3] = { "Fast Fall", "Straight Fall", "Wobble" };
    inline const char* const kOrderNames[2] = { "Drive then Tremolo", "Tremolo then Drive" };

    enum ParamIndex
    {
        pBands, pMode0, pMode1, pMode2, pDrv0, pDrv1, pDrv2, pTone, pMix, pOutput, pOver, pDamage,
        pTrMode, pTrRate, pTrSync, pTrNote, pTrDepth, pTrShape, pTrSpread, pTrToDrv,
        pX1, pX2, pBias, pFollow, pOrder, pSeed, pLfe, pDelta,                    // page 2
        pHealth, pHDrive, pHTrem, pHRate, pHOut, pHGlide, pHTrMode,              // page 3
        pHitAmt, pHitTime, pHitCurve, pHitThr, pHitFollow, pHitTrem,
        pGDist,                                                                     // the game Distance, shared by every console (SkDistance.h)
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("bands",  "Bands",           kBandsNames, 0),
        sk::choice ("mode0",  "Low Mode",        kModeNames, 0),
        sk::choice ("mode1",  "Mid Mode",        kModeNames, 0),
        sk::choice ("mode2",  "High Mode",       kModeNames, 0),
        sk::cont   ("drv0",   "Low Drive",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("drv1",   "Mid Drive",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("drv2",   "High Drive",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("tone",   "Tone",            -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("mix",    "Mix",             0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output", "Output",          -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::toggle ("over",   "Oversample",      true),
        sk::cont   ("damage", "Damage",          0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("trmode", "Tremolo Mode",    kTremNames, 0),
        sk::cont   ("trrate", "Tremolo Rate",    0.05f, 40.0f, 0.01f, 4.0f, 2, "Hz", 4.0f),
        sk::toggle ("trsync", "Tremolo Sync",    false),
        sk::choice ("trnote", "Tremolo Note",    kNoteNames, 3),
        sk::cont   ("trdepth", "Tremolo Depth",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("trshape", "Tremolo Shape",  0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("trspread", "Tremolo Spread", 0.0f, 360.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont   ("trtodrv", "Tremolo to Drive", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("x1",     "Crossover 1",     60.0f, 1000.0f, 1.0f, 200.0f, 0, "Hz", 300.0f),
        sk::cont   ("x2",     "Crossover 2",     1000.0f, 9000.0f, 1.0f, 3000.0f, 0, "Hz", 3000.0f),
        sk::cont   ("bias",   "Bias",            -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("follow", "Follow",          -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("order",  "Order",           kOrderNames, 0),
        sk::cont   ("seed",   "Seed",            1.0f, 999.0f, 1.0f, 1.0f, 0, ""),
        sk::toggle ("lfeOn",    "Process the LFE", false),
        sk::toggle ("delta",  "Delta Listen",    false),
        sk::cont   ("health", "Health",          0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("hdrive", "Health Drive",    0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("htrem",  "Health Tremolo",  0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("hrate",  "Health Rate",     0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("hout",   "Health Level",    -12.0f, 6.0f, 0.1f, -3.0f, 1, "dB"),
        sk::cont   ("hglide", "Health Glide",    20.0f, 3000.0f, 1.0f, 250.0f, 0, "ms", 300.0f),
        sk::choice ("htrmode", "Health Tremolo Mode", kHTrNames, 0),
        sk::cont   ("hitamt", "Hit Burst",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("hittime", "Hit Time",       20.0f, 3000.0f, 1.0f, 350.0f, 0, "ms", 300.0f),
        sk::choice ("hitcurve", "Hit Curve",     kHitCurveNames, 0),
        sk::cont   ("hitthr", "Hit Threshold",   -60.0f, 0.0f, 0.5f, -20.0f, 1, "dB"),
        sk::toggle ("hitfollow", "Hit Follows Level", true),
        sk::cont   ("hittrem", "Hit Flick",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("gdist", "Distance", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init",             { } },
            { "Warm Tape",        { { pMode0, 0 }, { pDrv0, 35 }, { pTone, -10 }, { pBias, 10 }, { pFollow, 20 } } },
            { "Tube Glow",        { { pMode0, 1 }, { pDrv0, 40 }, { pBias, 20 }, { pFollow, 25 }, { pTone, -8 } } },
            { "Transformer Thump", { { pBands, 1 }, { pMode0, 4 }, { pMode1, 0 }, { pMode2, 0 }, { pDrv0, 55 }, { pDrv1, 10 }, { pDrv2, 0 }, { pX1, 150 }, { pBias, 15 }, { pTone, -8 }, { pFollow, 15 } } },
            { "Guitar Crunch",    { { pMode0, 3 }, { pDrv0, 60 }, { pTone, 10 }, { pBias, -10 }, { pFollow, 30 } } },
            { "Fuzz Face",        { { pMode0, 14 }, { pDrv0, 70 }, { pTone, -20 }, { pBias, 35 }, { pFollow, -20 }, { pDamage, 24 } } },
            { "Octave Growl",     { { pMode0, 15 }, { pDrv0, 55 }, { pMix, 70 }, { pBias, -25 }, { pTone, 0 }, { pFollow, 15 } } },
            { "Wavefolder",       { { pMode0, 9 }, { pDrv0, 65 }, { pFollow, 50 }, { pTone, 0 }, { pBias, 20 } } },
            { "Rectified",        { { pMode0, 12 }, { pDrv0, 50 }, { pMix, 60 }, { pBias, 30 }, { pTone, 0 }, { pFollow, 15 } } },
            { "Even Harmonics",   { { pMode0, 17 }, { pDrv0, 45 }, { pMix, 60 }, { pBias, 40 }, { pTone, 0 }, { pFollow, 15 } } },
            { "Odd Harmonics",    { { pMode0, 18 }, { pDrv0, 45 }, { pMix, 60 }, { pFollow, 30 }, { pTone, 0 }, { pBias, 8 } } },
            { "Lo-Fi Crush",      { { pMode0, 20 }, { pDrv0, 55 }, { pFollow, -30 }, { pTone, 0 }, { pBias, 11 }, { pDamage, 15 } } },
            { "Radio Reduce",     { { pMode0, 21 }, { pDrv0, 60 }, { pTone, 25 }, { pFollow, 40 }, { pHitAmt, 35 }, { pHitCurve, 1 }, { pHitTime, 250 }, { pHitThr, -18 }, { pBias, 20 }, { pDamage, 24 } } },
            { "Three-Band Grit",  { { pBands, 1 }, { pMode0, 1 }, { pMode1, 3 }, { pMode2, 9 }, { pDrv0, 35 }, { pDrv1, 50 }, { pDrv2, 30 }, { pX1, 180 }, { pX2, 4000 }, { pBias, 10 }, { pTone, -8 }, { pFollow, 15 } } },
            { "Keep the Bass Clean", { { pBands, 1 }, { pMode0, 0 }, { pMode1, 3 }, { pMode2, 3 }, { pDrv0, 0 }, { pDrv1, 55 }, { pDrv2, 45 }, { pX1, 220 }, { pX2, 5000 }, { pFollow, 20 } } },
            { "Classic Tremolo",  { { pTrMode, 0 }, { pTrRate, 5 }, { pTrDepth, 60 }, { pTrShape, 55 }, { pTrSpread, 60 } } },
            { "Opto Tremolo",     { { pTrMode, 5 }, { pTrRate, 4.5f }, { pTrDepth, 55 }, { pTrShape, 40 }, { pTrSpread, 60 } } },
            { "Harmonic Tremolo", { { pTrMode, 6 }, { pTrRate, 5.5f }, { pTrDepth, 70 }, { pTrShape, 55 }, { pTrSpread, 60 } } },
            { "Stutter Gate",     { { pTrMode, 7 }, { pTrSync, 1 }, { pTrNote, 5 }, { pTrDepth, 100 }, { pTrShape, 35 } } },
            { "Random Steps",     { { pTrMode, 8 }, { pTrRate, 7 }, { pTrDepth, 80 }, { pTrShape, 40 } } },
            { "Sidechain Pump",   { { pTrMode, 10 }, { pTrDepth, 70 }, { pTrRate, 2 }, { pTrShape, 60 } } },
            { "Engine Idle",      { { pTrMode, 11 }, { pTrRate, 9 }, { pTrDepth, 45 }, { pMode0, 1 }, { pDrv0, 30 }, { pBias, 25 }, { pHealth, 80 }, { pHDrive, 50 }, { pHTrem, 60 }, { pHRate, 55 }, { pHTrMode, 12 }, { pHGlide, 600 }, { pTrToDrv, 25 }, { pTrShape, 45 }, { pHOut, -3 } } },
            { "Power Failing",    { { pTrMode, 12 }, { pTrRate, 6 }, { pTrDepth, 85 }, { pMode0, 20 }, { pDrv0, 25 }, { pDamage, 40 }, { pFollow, -40 }, { pHealth, 70 }, { pHDrive, 40 }, { pHTrem, 70 }, { pHRate, 30 }, { pHTrMode, 13 }, { pHOut, -6 }, { pHGlide, 1200 }, { pBias, 11 }, { pTrToDrv, 25 }, { pTrShape, 45 } } },
            { "Pulsing Distortion", { { pMode0, 3 }, { pDrv0, 45 }, { pTrMode, 0 }, { pTrRate, 3 }, { pTrDepth, 30 }, { pTrToDrv, 80 }, { pBias, 15 }, { pTrShape, 60 }, { pTrSpread, 60 } } },
            { "Breathing Drive",  { { pMode0, 1 }, { pDrv0, 40 }, { pFollow, 70 }, { pBias, 20 }, { pTone, -8 } } },
            { "Rotating Trem",    { { pTrMode, 0 }, { pTrRate, 3 }, { pTrDepth, 70 }, { pTrSpread, 300 }, { pTrShape, 60 } } },
            { "Damaged Machine",  { { pMode0, 20 }, { pDrv0, 40 }, { pDamage, 55 }, { pTrMode, 12 }, { pTrRate, 4 }, { pTrDepth, 50 }, { pBias, 20 }, { pHealth, 60 }, { pHDrive, 70 }, { pHTrem, 50 }, { pHTrMode, 12 }, { pHitAmt, 40 }, { pHitTime, 500 }, { pHitCurve, 1 }, { pTrToDrv, 25 }, { pTrShape, 40 }, { pHitThr, -22 }, { pHOut, -3 }, { pHGlide, 300 } } },
            { "Wrecked",          { { pMode0, 9 }, { pDrv0, 60 }, { pDamage, 90 }, { pTrMode, 8 }, { pTrRate, 9 }, { pTrDepth, 60 }, { pFollow, 40 }, { pHitAmt, 60 }, { pHitTime, 400 }, { pHitTrem, 50 }, { pBias, 8 }, { pTrToDrv, 25 }, { pTrShape, 40 }, { pHitThr, -22 } } },
            { "Wounded",          { { pMode0, 1 }, { pDrv0, 10 }, { pHealth, 45 }, { pHDrive, 60 }, { pHTrem, 35 }, { pHRate, 30 }, { pTrRate, 4 }, { pFollow, -20 }, { pHitAmt, 35 }, { pHitTime, 500 }, { pHitCurve, 2 }, { pHitThr, -24 }, { pTone, -8 }, { pBias, 11 }, { pHOut, -3 }, { pHGlide, 300 } } },
            { "Last Breath",      { { pMode0, 8 }, { pHealth, 15 }, { pHDrive, 80 }, { pHTrem, 70 }, { pHRate, 20 }, { pHTrMode, 13 }, { pHGlide, 700 }, { pBias, -15 }, { pHitAmt, 25 }, { pHitTime, 900 }, { pHitCurve, 2 }, { pHitThr, -22 }, { pHOut, -3 } } },
            { "Radio Dying",      { { pMode0, 20 }, { pDrv0, 15 }, { pHealth, 30 }, { pHDrive, 70 }, { pHTrem, 60 }, { pHTrMode, 8 }, { pHRate, 60 }, { pHOut, -5 }, { pFollow, 30 }, { pHitAmt, 30 }, { pHitTime, 200 }, { pHitCurve, 1 }, { pTone, 0 }, { pBias, 14 }, { pDamage, 18 }, { pHitThr, -22 }, { pHGlide, 300 } } },
            { "Damage Flash",     { { pMode0, 3 }, { pHitAmt, 75 }, { pHitTime, 300 }, { pHitCurve, 0 }, { pHitThr, -24 }, { pBias, 25 }, { pHealth, 85 }, { pHDrive, 50 }, { pHTrem, 30 }, { pOutput, -6 }, { pHitTrem, 15 }, { pHOut, -3 }, { pHGlide, 300 } } },
            { "Stagger",          { { pMode0, 1 }, { pHitAmt, 55 }, { pHitTime, 700 }, { pHitCurve, 2 }, { pHitTrem, 70 }, { pTrMode, 0 }, { pTrRate, 6 }, { pFollow, -30 }, { pHealth, 75 }, { pHTrem, 50 }, { pHRate, 35 }, { pHGlide, 500 }, { pHitThr, -22 }, { pHOut, -3 } } },
            // 1.5.0: presets that use the order, the seed, the second crossover, an even hit burst and the LFE
            { "Chattering Clip", { { pOrder, 1 }, { pMode0, 7 }, { pDrv0, 50 }, { pTrMode, 2 }, { pTrRate, 6 }, { pTrDepth, 70 }, { pBias, 20 }, { pTrToDrv, 25 }, { pTrShape, 45 } } },
            { "Seeded Malfunction", { { pSeed, 137 }, { pDamage, 40 }, { pMode0, 5 }, { pDrv0, 25 }, { pTrMode, 8 }, { pTrRate, 5 }, { pTrDepth, 60 }, { pFollow, 35 }, { pHealth, 65 }, { pHDrive, 55 }, { pHTrem, 55 }, { pHTrMode, 8 }, { pHRate, 50 }, { pBias, 17 }, { pTrToDrv, 25 }, { pTrShape, 55 }, { pHOut, -3 }, { pHGlide, 300 } } },
            { "Fizz on Top", { { pBands, 1 }, { pX1, 250 }, { pX2, 6000 }, { pMode0, 1 }, { pDrv0, 10 }, { pMode1, 0 }, { pDrv1, 20 }, { pMode2, 6 }, { pDrv2, 40 }, { pTone, -8 }, { pBias, 14 }, { pFollow, 15 } } },
            { "Even Flinch", { { pOutput, -3 }, { pHitAmt, 50 }, { pHitFollow, 0 }, { pHitTime, 300 }, { pHitCurve, 2 }, { pMode0, 1 }, { pDrv0, 5 }, { pBias, 30 }, { pTone, -8 }, { pFollow, 15 }, { pHitThr, -22 }, { pHitTrem, 15 } } },
            { "Surround Overdrive", { { pLfe, 1 }, { pMode0, 0 }, { pDrv0, 35 }, { pTrSpread, 90 }, { pTrDepth, 20 }, { pFollow, 15 }, { pBias, 10 }, { pTrToDrv, 25 }, { pTrShape, 55 } } },
            // 1.9.0: more for post and mix, and for games
            { "Dialogue Warmth",     { { pMode0, 0 }, { pDrv0, 12 }, { pTone, -10 }, { pMix, 60 }, { pOver, 1 }, { pBias, 17 }, { pFollow, 15 }, { pDamage, 0 } } },
            { "Bus Glue Tape",       { { pMode0, 0 }, { pDrv0, 20 }, { pTone, -5 }, { pMix, 70 }, { pBias, 10 }, { pOver, 1 }, { pOutput, -1 }, { pFollow, 15 }, { pDamage, 0 } } },
            { "Parallel Drum Smash", { { pMode0, 7 }, { pDrv0, 55 }, { pMix, 35 }, { pTone, 10 }, { pOutput, -2 }, { pBias, 14 }, { pFollow, 15 } } },
            { "Bass Tube Body",      { { pBands, 1 }, { pX1, 180 }, { pX2, 2500 }, { pMode0, 1 }, { pDrv0, 30 }, { pMode1, 2 }, { pDrv1, 20 }, { pMode2, 0 }, { pDrv2, 0 }, { pMix, 80 }, { pTone, -8 }, { pBias, 14 }, { pFollow, 15 } } },
            { "Megaphone",           { { pMode0, 6 }, { pDrv0, 50 }, { pTone, 40 }, { pMix, 100 }, { pOutput, -6 }, { pBias, 11 }, { pFollow, 15 }, { pDamage, 15 } } },
            { "Walkie-Talkie",       { { pMode0, 21 }, { pDrv0, 45 }, { pTone, 35 }, { pTrMode, 8 }, { pTrRate, 6 }, { pTrDepth, 15 }, { pOutput, -1 }, { pBias, 8 }, { pTrToDrv, 25 }, { pTrShape, 40 }, { pDamage, 12 } } },
            { "Old TV Speaker",      { { pMode0, 13 }, { pDrv0, 30 }, { pTone, 25 }, { pMix, 100 }, { pOutput, -3 }, { pBias, 14 }, { pFollow, 15 } } },
            { "Robot Voice Buzz",    { { pMode0, 15 }, { pDrv0, 40 }, { pTrMode, 2 }, { pTrRate, 40 }, { pTrDepth, 40 }, { pMix, 80 }, { pOutput, -5 }, { pBias, 20 }, { pTrToDrv, 25 }, { pTrShape, 60 }, { pDamage, 24 } } },
            { "Low Health Heartbeat", { { pHealth, 30 }, { pHDrive, 70 }, { pHTrem, 70 }, { pHRate, 30 }, { pTrMode, 10 }, { pTrRate, 1.2f }, { pTrDepth, 30 }, { pMode0, 1 }, { pDrv0, 10 }, { pBias, 14 }, { pTrToDrv, 25 }, { pTrShape, 50 }, { pHOut, -3 }, { pHGlide, 300 } } },
            { "Shield Breaking",     { { pHealth, 50 }, { pHDrive, 80 }, { pHTrem, 50 }, { pMode0, 20 }, { pDrv0, 25 }, { pTrMode, 8 }, { pTrRate, 10 }, { pHitAmt, 50 }, { pTone, 0 }, { pBias, 17 }, { pFollow, 15 }, { pHitThr, -22 }, { pHitTrem, 15 }, { pHOut, -3 }, { pHGlide, 300 } } },
            { "Possessed Radio",     { { pMode0, 14 }, { pDrv0, 45 }, { pTone, 20 }, { pTrMode, 12 }, { pTrRate, 3 }, { pTrDepth, 50 }, { pDamage, 40 }, { pOutput, -7 }, { pBias, 17 }, { pTrToDrv, 25 }, { pTrShape, 55 } } },
            { "Explosion Ringing",   { { pHitAmt, 80 }, { pHitTime, 1200 }, { pHitThr, -18 }, { pMode0, 8 }, { pDrv0, 15 }, { pTrMode, 0 }, { pTrRate, 18 }, { pTrDepth, 25 }, { pOutput, -5 }, { pBias, 14 }, { pTrToDrv, 25 }, { pTrShape, 50 }, { pTrSpread, 60 }, { pHitTrem, 15 } } },
            { "Mech Footsteps",      { { pMode0, 4 }, { pDrv0, 35 }, { pHitAmt, 40 }, { pHitTime, 150 }, { pTone, -10 }, { pOutput, -4 }, { pBias, 14 }, { pFollow, 15 }, { pHitThr, -22 } } },
            { "Corrupted Signal",    { { pMode0, 23 }, { pDrv0, 50 }, { pTrMode, 8 }, { pTrRate, 12 }, { pTrDepth, 60 }, { pDamage, 60 }, { pMix, 85 }, { pOutput, -4 }, { pBias, 8 }, { pTrToDrv, 25 }, { pTrShape, 40 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        if (i == pGDist) return "How far the sound is from the listener, the same on every console: 0 is untouched, 20 is 2 m, 40 is 4 m, 60 is 8 m, 80 is 16 m, 100 is 32 m. Farther is quieter (-2.5 dB a doubling), duller (air takes the top) and has a little more room and echo; a change glides over about half a second.";
        switch (i)
        {
            case pBands:    return "1 Band drives the whole sound with the Low mode and drive. 3 Bands splits it at the two crossovers (page 2) and gives the low, mid and high band their own mode and drive, so you can keep the bass clean and wreck the highs.";
            case pMode0: case pMode1: case pMode2: return "Click to pick the kind of distortion from a grid with a picture of each one's curve. The kind of distortion in this band. Tape, Tube, Triode, Pentode and Transformer are warm saturations; the Diodes and Clips are harder; Folds turn the wave back on itself; Rectify makes octaves; Fuzz and Octave Fuzz are fuzz pedals; Rails clips the two halves at different levels; Chebyshev adds a chosen harmonic; Bit Crush and Sample Reduce are digital; Dead Zone is crossover distortion; Staircase quantizes smoothly.";
            case pDrv0: case pDrv1: case pDrv2: return "How hard this band is driven. The level is kept about even, so the dial changes the colour more than the loudness.";
            case pTone:     return "Tilts the sound after the drive: negative darkens (rolls the highs off), positive brightens.";
            case pMix:      return "Dry to driven.";
            case pOutput:   return "Output level.";
            case pOver:     return "Runs the drive at twice the sample rate so the new highs do not fold back as a harsh alias. Costs more CPU.";
            case pDamage:   return "One dial from clean to broken: adds drive in every band, and random short dropouts and sags that get more frequent as it rises (the same pattern for the same Seed).";
            case pTrMode:   return "The shape of the tremolo: Sine, Triangle, Square, Saw Up and Saw Down; Opto (a lamp that lights fast and fades slowly); Harmonic (lows and highs swing against each other); Stutter Gate (chopped on and off); Random Steps and Smooth Random; Ducker (the sound ducks itself when it is loud, a pump); Engine (an idle with a flutter); Power Fail (a wobble that slows down and dies, over and over).";
            case pTrRate:   return "How fast the tremolo goes, in hertz (when Sync is off).";
            case pTrSync:   return "Locks the tremolo to the song's tempo, with the note value you choose.";
            case pTrNote:   return "The note value when Sync is on.";
            case pTrDepth:  return "How deep the tremolo is. 0 is off.";
            case pTrShape:  return "Reshapes the wave: for Square and Stutter Gate the width of the on part, for Sine, Triangle and the Saws how soft or sharp the swing is. The other modes do not use it.";
            case pTrSpread: return "How far the tremolo is out of step from speaker to speaker. On stereo, the right is that far ahead of the left; on a surround track the tremolo travels round the room (360 is a full turn). 0 moves every channel together.";
            case pTrToDrv:  return "Lets the tremolo move the drive, so the distortion pulses with it. Negative: the distortion grows as the sound dips.";
            case pX1:       return "Where the low band ends and the mid band begins (3 Bands).";
            case pX2:       return "Where the mid band ends and the high band begins (3 Bands).";
            case pBias:     return "Pushes the wave off centre before the drive, which adds even harmonics (a warmer, lopsided sound). The drive's own DC is removed.";
            case pFollow:   return "Lets the sound's own level move the drive: positive drives louder passages harder, negative drives quiet parts harder.";
            case pOrder:    return "Whether the tremolo comes after the distortion (the usual way: the swing is clean) or before it (the distortion reacts to the dip, so it chatters).";
            case pSeed:     return "The pattern of the random modes and of Damage's dropouts. The same number gives the same pattern every time. (Not on the window since 1.1.0: new sounds use the default seed; sessions keep theirs.)";
            case pLfe:      return "Also drive the LFE channel. Off passes it untouched.";
            case pHealth:   return "How healthy the thing is, from 100 (clean, nothing added) to 0 (broken). The four Health dials say what it does on the way: more drive, a tremolo, a faster tremolo and a lower level. One value for the game to drive.";
            case pHDrive:   return "How much extra drive Health adds in every band when it is at 0.";
            case pHTrem:    return "How much tremolo depth Health adds at 0.";
            case pHRate:    return "How much faster the tremolo gets at Health 0 (up to three times). With Sync on the tremolo stays on the beat and this does nothing.";
            case pHOut:     return "The level at Health 0, so a broken sound can sit lower (or a little higher) in the mix.";
            case pHGlide:   return "How slowly Health's changes follow the value, so a drop in health is a slide and not a jump.";
            case pHTrMode:  return "The tremolo Health brings in as it falls. As Set uses the mode on the main page; the others swap it, for instance a Stutter Gate for a dying radio.";
            case pHitAmt:   return "How hard a hit kicks the drive. The input's sudden loud sounds (or the FIRE key) start a burst that dies away over Hit Time. 0 is off.";
            case pHitTime:  return "How long a burst takes to die away.";
            case pHitCurve: return "The way a burst dies: a quick fall, a straight fall, or a wobble that shakes as it falls.";
            case pHitThr:   return "How loud a sudden sound has to be to start a burst.";
            case pHitFollow: return "On: a louder hit starts a harder burst.";
            case pHitTrem:  return "A flick of tremolo depth that goes with every burst.";
            case pDelta:    return "Listen to what the effect adds or takes away: the processed sound minus the dry sound.";
            default: return "";
        }
    }
    // The preset menu's groups, one letter per preset above, in order: '-' at the top (Init), M Music, P Post and mix, G Game and design
    // (SkPresetMenu.h). Add a letter when a preset is added: a string of the wrong length leaves the menu flat.
    inline const char* presetGroups() { return "-MMMMMMMMMMMGMMMMMMMMGGMMMGGGGGGGMGMGP" "PPPMPPPGGGGGGG"; }
}
