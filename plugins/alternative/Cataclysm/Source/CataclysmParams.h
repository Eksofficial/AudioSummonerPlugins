#pragma once

// Cataclysm parameter table and presets: a bass and sub generator that follows what you play into it.

#include "SkParams.h"
#include <vector>

namespace cat
{
    enum ParamIndex
    {
        // the eight dials on the ring
        pBass, pSub, pShape, pFollow, pDrive, pWidth, pCavern, pDry,
        // what it plays
        pType, pDetune, pSubOct,
        // pitch
        pTrack, pNote, pTranspose, pFold, pFloor, pSpan, pGlide, pQuant, pKey, pConfidence, pDetect, pLook,
        // following the amplitude
        pFollowSrc, pAttack, pRelease, pThresh, pWindow, pCurve, pDrop, pDropTime, pHitSens,
        // the sound
        pCutoff, pReso, pFiltFollow, pDistMode, pTone, pCavTime, pSlam, pDryLows,
        pOutput, pCeiling,
        // 1.7.0 (after Lowender and Enforcer; appended, so older sessions load the same)
        pSubSrc, pRange,                       // where the sub comes from (oscillator, subharmonic, both); which range of the input it listens to
        pDuck, pDuckFreq, pDuckRel,            // the dry lows give way to the bass
        pTrigOn, pTrigFreq, pTrigWidth, pTrigThr,   // hits are found in a band of their own
        pHitAtk, pHitDec, pHitSus,             // the shape of the bass on each hit
        kNumParams
    };

    enum Type { tPure = 0, tStack, tPulse, tReese, tFm, tTable, tChoir, tIron, tRumble, tBoom, kNumTypes };
    enum Quant { qOff = 0, qChromatic, qMajor, qMinor, qPenta, qFifths, qOctaves };
    enum Dist { dSoft = 0, dTube, dFold, dHard, dRectify, dCrush };

    inline const char* const kTypeNames[kNumTypes] = { "Pure Sub", "Saw Stack", "Pulse Wall", "Reese", "FM Growl", "Wavetable", "Throat Choir", "Iron", "Rumble", "Boom" };
    inline const char* const kSubSrcNames[3] = { "Oscillator", "Subharmonic", "Both" };
    inline const char* const kRangeNames[4] = { "Custom", "Sub", "Low", "Mid" };
    inline const double kRangeDetect[4] = { 0.0, 90.0, 150.0, 260.0 };   // the low-pass the input is read through (Custom: the Detect Low-pass dial)
    inline const char* const kQuantNames[7] = { "Off", "Chromatic", "Major", "Minor", "Pentatonic", "Fifths", "Octaves" };
    inline const char* const kKeyNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    inline const char* const kSrcNames[2] = { "Low Band", "Full Band" };
    inline const char* const kDistNames[6] = { "Soft", "Tube", "Fold", "Hard Clip", "Rectify", "Crush" };
    inline const char* const kLookNames[4] = { "Off", "30 ms", "60 ms", "100 ms" };
    inline const double kLookSecs[4] = { 0.0, 0.030, 0.060, 0.100 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("bass",     "Bass",         0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont ("sub",      "Sub",          0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont ("shape",    "Shape",        0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("follow",   "Follow",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("drive",    "Drive",        0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("width",    "Width",        0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("cavern",   "Cavern",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("dry",      "Dry",          0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::choice ("type",   "Type",         kTypeNames, 0),
        sk::cont ("detune",   "Detune",       0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::toggle ("subOct", "Sub Octave", false),

        sk::toggle ("track",  "Track Pitch", true),
        sk::cont ("note",     "Note",         12.0f, 72.0f, 1.0f, 33.0f, 0, "midi"),
        sk::cont ("transpose","Transpose",    -36.0f, 12.0f, 1.0f, 0.0f, 0, "st"),
        sk::toggle ("fold",   "Fold to Range", true),
        sk::cont ("floor",    "Floor",        20.0f, 80.0f, 1.0f, 30.0f, 0, "Hz", 40.0f),
        sk::cont ("span",     "Span",         1.0f, 3.0f, 0.1f, 2.0f, 1, "oct"),
        sk::cont ("glide",    "Glide",        0.0f, 1000.0f, 1.0f, 60.0f, 0, "ms", 150.0f),
        sk::choice ("quant",  "Quantize",     kQuantNames, 0),
        sk::choice ("key",    "Key",          kKeyNames, 0),
        sk::cont ("confid",   "Pitch Strictness", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("detect",   "Detect Low-pass", 100.0f, 500.0f, 5.0f, 500.0f, 0, "Hz", 250.0f),
        sk::choice ("look",   "Look-ahead",   kLookNames, 0),

        sk::choice ("followSrc", "Follow Source", kSrcNames, 0),
        sk::cont ("attack",   "Attack",       1.0f, 200.0f, 1.0f, 3.0f, 0, "ms", 30.0f),
        sk::cont ("release",  "Release",      20.0f, 2000.0f, 1.0f, 100.0f, 0, "ms", 300.0f),
        sk::cont ("thresh",   "Threshold",    -60.0f, 0.0f, 0.5f, -42.0f, 1, "dB"),
        sk::cont ("window",   "Window",       12.0f, 60.0f, 1.0f, 30.0f, 0, "dB"),
        sk::cont ("curve",    "Curve",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("drop",     "Hit Drop",     0.0f, 36.0f, 0.5f, 0.0f, 1, "st"),
        sk::cont ("dropTime", "Drop Time",    20.0f, 500.0f, 1.0f, 120.0f, 0, "ms", 120.0f),
        sk::cont ("hitSens",  "Hit Sensitivity", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),

        sk::cont ("cutoff",   "Filter",       40.0f, 4000.0f, 1.0f, 400.0f, 0, "Hz", 300.0f),
        sk::cont ("reso",     "Resonance",    0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont ("filtFollow","Filter Follow", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("dist",   "Distortion",   kDistNames, 0),
        sk::cont ("tone",     "Top Cut",      200.0f, 12000.0f, 10.0f, 2500.0f, 0, "Hz", 1500.0f),
        sk::cont ("cavTime",  "Cavern Time",  0.5f, 12.0f, 0.1f, 3.0f, 1, "s", 3.0f),
        sk::cont ("slam",     "Slam",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("dryLows",  "Dry Lows Cut", 20.0f, 300.0f, 1.0f, 20.0f, 0, "Hz", 80.0f),

        sk::cont ("output",   "Output",       -24.0f, 12.0f, 0.1f, -9.0f, 1, "dB"),   // 1.1.0: quieter by default (was 0 dB, Bass 70, Sub 60): it adds to the sound, like Slumber's bed
        sk::cont ("ceiling",  "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),

        sk::choice ("subSrc", "Sub Source",   kSubSrcNames, 0),
        sk::choice ("range",  "Range",        kRangeNames, 0),
        sk::cont ("duck",     "Duck",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("duckFreq", "Duck Below",   40.0f, 300.0f, 1.0f, 120.0f, 0, "Hz", 100.0f),
        sk::cont ("duckRel",  "Duck Release", 20.0f, 500.0f, 1.0f, 120.0f, 0, "ms", 120.0f),
        sk::toggle ("trigOn", "Trigger Filter", false),
        sk::cont ("trigFreq", "Trigger Band", 40.0f, 8000.0f, 1.0f, 100.0f, 0, "Hz", 400.0f),
        sk::cont ("trigWidth","Trigger Width", 0.3f, 3.0f, 0.1f, 1.0f, 1, "oct"),
        sk::cont ("trigThr",  "Trigger Level", -60.0f, 0.0f, 0.5f, -36.0f, 1, "dB"),
        sk::cont ("hitAtk",   "Hit Attack",   0.0f, 40.0f, 0.5f, 0.0f, 1, "ms"),
        sk::cont ("hitDec",   "Hit Decay",    30.0f, 2000.0f, 1.0f, 400.0f, 0, "ms", 300.0f),
        sk::cont ("hitSus",   "Hit Sustain",  0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Earthquake",       { { pType, tRumble }, { pBass, 80 }, { pSub, 80 }, { pShape, 45 }, { pDrive, 25 }, { pCavern, 15 }, { pSlam, 35 }, { pRelease, 600 }, { pFloor, 28 } } },
            { "Clean Sub",        { { pType, tPure }, { pShape, 0 }, { pBass, 20 }, { pSub, 90 }, { pDrive, 0 }, { pWidth, 0 }, { pFollow, 85 } } },
            { "Warm Sub",         { { pType, tPure }, { pShape, 35 }, { pBass, 60 }, { pSub, 70 }, { pDrive, 12 }, { pWidth, 10 } } },
            { "808 Boom",         { { pType, tBoom }, { pShape, 55 }, { pDrop, 18 }, { pDropTime, 70 }, { pDrive, 30 }, { pSub, 70 }, { pFold, 1 }, { pFloor, 36 }, { pSlam, 20 } } },
            { "Kick Reinforcer",  { { pType, tBoom }, { pShape, 25 }, { pDrop, 14 }, { pDropTime, 45 }, { pBass, 60 }, { pSub, 75 }, { pDrive, 18 }, { pDryLows, 80 }, { pCavern, 0 } } },
            { "Saw Wall",         { { pType, tStack }, { pShape, 75 }, { pDetune, 40 }, { pCutoff, 350 }, { pFiltFollow, 70 }, { pDrive, 40 }, { pWidth, 65 }, { pSlam, 30 } } },
            { "Reese Rot",        { { pType, tReese }, { pShape, 60 }, { pDetune, 45 }, { pCutoff, 500 }, { pReso, 35 }, { pDrive, 45 }, { pDistMode, dTube }, { pWidth, 55 } } },
            { "Pulse Tectonic",   { { pType, tPulse }, { pShape, 40 }, { pDetune, 55 }, { pCutoff, 300 }, { pDrive, 25 }, { pWidth, 50 }, { pSlam, 25 } } },
            { "Growler",          { { pType, tFm }, { pShape, 55 }, { pDetune, 30 }, { pDrive, 35 }, { pDistMode, dFold }, { pCutoff, 800 }, { pFiltFollow, 60 }, { pWidth, 40 } } },
            { "Morph Machine",    { { pType, tTable }, { pShape, 35 }, { pDetune, 20 }, { pFiltFollow, 60 }, { pDrive, 30 }, { pWidth, 50 }, { pCavern, 10 } } },
            { "Throat of Giants", { { pType, tChoir }, { pShape, 50 }, { pDetune, 35 }, { pBass, 80 }, { pSub, 60 }, { pCavern, 30 }, { pCavTime, 5 }, { pWidth, 60 } } },
            { "Anvil Fall",       { { pType, tIron }, { pShape, 60 }, { pDetune, 20 }, { pDrop, 12 }, { pDropTime, 160 }, { pDrive, 30 }, { pDistMode, dRectify }, { pCavern, 25 } } },
            { "Dragon Breath",    { { pType, tRumble }, { pShape, 70 }, { pBass, 90 }, { pSub, 70 }, { pDrive, 55 }, { pDistMode, dHard }, { pCutoff, 600 }, { pFiltFollow, 80 }, { pCavern, 35 }, { pCavTime, 6 } } },
            { "Subterranean",     { { pType, tPure }, { pShape, 30 }, { pDetune, 30 }, { pBass, 45 }, { pSub, 80 }, { pFloor, 24 }, { pSpan, 1.5f }, { pRelease, 900 }, { pCavern, 40 }, { pCavTime, 8 } } },
            { "Fixed Drone",      { { pTrack, 0 }, { pNote, 28 }, { pType, tReese }, { pFollow, 20 }, { pRelease, 1200 }, { pShape, 40 }, { pDrive, 30 }, { pCavern, 30 } } },
            { "Follow the Bass",  { { pType, tStack }, { pTrack, 1 }, { pQuant, qChromatic }, { pGlide, 30 }, { pFold, 0 }, { pTranspose, -12 }, { pFollow, 90 }, { pDryLows, 90 } } },
            { "Minor Dread",      { { pType, tStack }, { pQuant, qMinor }, { pKey, 9 }, { pGlide, 150 }, { pShape, 55 }, { pCutoff, 300 }, { pFollow, 50 }, { pCavern, 35 } } },
            { "Power Fifths",     { { pType, tReese }, { pQuant, qFifths }, { pKey, 4 }, { pGlide, 90 }, { pDrive, 40 }, { pWidth, 55 }, { pSlam, 30 } } },
            { "Trailer Hit",      { { pType, tBoom }, { pShape, 90 }, { pDrop, 24 }, { pDropTime, 260 }, { pBass, 90 }, { pSub, 90 }, { pDrive, 45 }, { pDistMode, dSoft }, { pCavern, 55 }, { pCavTime, 7 }, { pSlam, 55 }, { pLook, 2 } } },
            { "Meteor",           { { pType, tIron }, { pShape, 45 }, { pDrop, 24 }, { pDropTime, 380 }, { pDrive, 35 }, { pCavern, 50 }, { pCavTime, 9 }, { pSlam, 40 } } },
            { "Gearbox",          { { pType, tFm }, { pShape, 70 }, { pDetune, 60 }, { pDistMode, dCrush }, { pDrive, 40 }, { pCutoff, 1200 }, { pWidth, 20 } } },
            { "Pressure Wave",    { { pType, tPure }, { pShape, 20 }, { pBass, 40 }, { pSub, 100 }, { pAttack, 30 }, { pRelease, 400 }, { pSlam, 60 }, { pDryLows, 60 } } },
            { "Wide and Heavy",   { { pType, tStack }, { pShape, 100 }, { pDetune, 55 }, { pWidth, 90 }, { pDrive, 50 }, { pSlam, 45 }, { pCavern, 15 }, { pSub, 70 } } },
            // ---- 1.7.0: after Lowender and Enforcer (Output set by ear-free rules: the loudness of the old presets; not heard)
            { "Kick Sub",           { { pType, tPure }, { pSubSrc, 2 }, { pRange, 2 }, { pShape, 0 }, { pBass, 25 }, { pSub, 85 }, { pDuck, 70 }, { pDuckFreq, 110 }, { pTrigOn, 1 }, { pTrigFreq, 70 }, { pTrigWidth, 1.2f }, { pHitAtk, 1 }, { pHitDec, 260 }, { pHitSus, 15 }, { pDrop, 8 }, { pDropTime, 60 }, { pWidth, 0 }, { pDryLows, 60 } } },
            { "Kick Boom",          { { pType, tBoom }, { pSubSrc, 0 }, { pShape, 40 }, { pBass, 60 }, { pSub, 80 }, { pDuck, 80 }, { pDuckFreq, 130 }, { pDuckRel, 160 }, { pTrigOn, 1 }, { pTrigFreq, 65 }, { pHitDec, 350 }, { pHitSus, 0 }, { pDrop, 14 }, { pDropTime, 80 }, { pSlam, 25 } } },
            { "Impact Sub",         { { pType, tIron }, { pSubSrc, 2 }, { pRange, 3 }, { pShape, 55 }, { pBass, 55 }, { pSub, 85 }, { pDuck, 60 }, { pTrigOn, 1 }, { pTrigFreq, 120 }, { pTrigWidth, 1.5f }, { pHitAtk, 2 }, { pHitDec, 900 }, { pHitSus, 10 }, { pDrop, 12 }, { pDropTime, 160 }, { pCavern, 25 }, { pCavTime, 4 } } },
            { "Subharmonic Warm",   { { pType, tPure }, { pSubSrc, 1 }, { pRange, 2 }, { pShape, 15 }, { pBass, 15 }, { pSub, 90 }, { pDuck, 40 }, { pDuckFreq, 100 }, { pDrive, 10 }, { pWidth, 0 } } },
            { "Subharmonic Dual",   { { pType, tPure }, { pSubSrc, 2 }, { pRange, 3 }, { pShape, 20 }, { pBass, 25 }, { pSub, 75 }, { pDuck, 50 }, { pDrive, 15 } } },
            { "Voice Sub",          { { pType, tPure }, { pSubSrc, 1 }, { pRange, 3 }, { pBass, 0 }, { pSub, 70 }, { pDuck, 25 }, { pDuckFreq, 150 }, { pFollowSrc, 0 }, { pRelease, 140 } } },
            { "Creature Weight",    { { pType, tRumble }, { pSubSrc, 2 }, { pRange, 3 }, { pShape, 65 }, { pBass, 65 }, { pSub, 70 }, { pDuck, 55 }, { pDuckFreq, 160 }, { pDrive, 35 }, { pDistMode, dTube }, { pWidth, 40 } } },
            { "Roar Floor",         { { pType, tChoir }, { pSubSrc, 2 }, { pRange, 3 }, { pShape, 50 }, { pBass, 60 }, { pSub, 65 }, { pDuck, 45 }, { pHitAtk, 8 }, { pHitDec, 600 }, { pHitSus, 60 }, { pCavern, 20 } } },
            { "Foot Thud",          { { pType, tPure }, { pSubSrc, 0 }, { pRange, 2 }, { pBass, 30 }, { pSub, 90 }, { pDuck, 60 }, { pDuckFreq, 140 }, { pTrigOn, 1 }, { pTrigFreq, 90 }, { pTrigWidth, 1.0f }, { pHitDec, 220 }, { pHitSus, 0 }, { pDrop, 6 }, { pDropTime, 50 } } },
            { "Giant Step",         { { pType, tBoom }, { pSubSrc, 2 }, { pRange, 1 }, { pShape, 70 }, { pBass, 70 }, { pSub, 90 }, { pDuck, 75 }, { pTrigOn, 1 }, { pTrigFreq, 60 }, { pHitDec, 700 }, { pHitSus, 0 }, { pDrop, 16 }, { pDropTime, 140 }, { pCavern, 35 }, { pCavTime, 5 } } },
            { "Door Slam Low",      { { pType, tIron }, { pSubSrc, 0 }, { pShape, 40 }, { pBass, 45 }, { pSub, 75 }, { pDuck, 55 }, { pTrigOn, 1 }, { pTrigFreq, 150 }, { pTrigWidth, 1.5f }, { pHitDec, 500 }, { pHitSus, 0 }, { pDrop, 10 }, { pDropTime, 90 } } },
            { "Explosion Floor",    { { pType, tRumble }, { pSubSrc, 2 }, { pRange, 3 }, { pShape, 60 }, { pBass, 75 }, { pSub, 80 }, { pDuck, 65 }, { pDrive, 30 }, { pSlam, 40 }, { pHitAtk, 4 }, { pHitDec, 1400 }, { pHitSus, 25 }, { pCavern, 30 }, { pCavTime, 6 } } },
            { "Trailer Drop",       { { pType, tBoom }, { pSubSrc, 2 }, { pRange, 1 }, { pShape, 90 }, { pBass, 85 }, { pSub, 95 }, { pDuck, 80 }, { pTrigOn, 1 }, { pTrigFreq, 80 }, { pTrigWidth, 1.5f }, { pHitDec, 1800 }, { pHitSus, 0 }, { pDrop, 24 }, { pDropTime, 300 }, { pSlam, 50 }, { pCavern, 45 }, { pCavTime, 8 } } },
            { "Gun Thump",          { { pType, tPure }, { pSubSrc, 0 }, { pBass, 25 }, { pSub, 80 }, { pDuck, 45 }, { pTrigOn, 1 }, { pTrigFreq, 110 }, { pTrigWidth, 2.0f }, { pHitDec, 240 }, { pHitSus, 0 }, { pDrop, 10 }, { pDropTime, 40 } } },
            { "Engine Bed",         { { pType, tReese }, { pSubSrc, 2 }, { pRange, 3 }, { pShape, 45 }, { pBass, 45 }, { pSub, 60 }, { pDuck, 35 }, { pFollow, 70 }, { pRelease, 400 }, { pDrive, 30 } } },
            { "Synth Bass Weight",  { { pType, tStack }, { pSubSrc, 1 }, { pRange, 3 }, { pBass, 35 }, { pSub, 80 }, { pDuck, 50 }, { pDuckFreq, 160 }, { pDryLows, 20 } } },
            { "808 Under Kick",     { { pType, tBoom }, { pSubSrc, 0 }, { pShape, 55 }, { pBass, 50 }, { pSub, 90 }, { pDuck, 85 }, { pDuckFreq, 140 }, { pTrigOn, 1 }, { pTrigFreq, 55 }, { pTrigWidth, 1.0f }, { pHitAtk, 2 }, { pHitDec, 600 }, { pHitSus, 30 }, { pDrop, 10 }, { pDropTime, 70 } } },
            { "Gated Sub",          { { pType, tPure }, { pSubSrc, 2 }, { pRange, 2 }, { pBass, 20 }, { pSub, 85 }, { pDuck, 55 }, { pTrigOn, 1 }, { pTrigFreq, 100 }, { pTrigThr, -30 }, { pHitDec, 180 }, { pHitSus, 0 }, { pRelease, 90 } } },
            { "Thin Source Fix",    { { pType, tPure }, { pSubSrc, 1 }, { pRange, 3 }, { pBass, 20 }, { pSub, 90 }, { pDuck, 30 }, { pDuckFreq, 90 }, { pDry, 100 } } },
            { "Heavy Tail",         { { pType, tIron }, { pSubSrc, 2 }, { pRange, 2 }, { pShape, 50 }, { pBass, 50 }, { pSub, 80 }, { pDuck, 50 }, { pHitDec, 1200 }, { pHitSus, 40 }, { pCavern, 40 }, { pCavTime, 7 } } },
            { "Sub Only",           { { pType, tPure }, { pSubSrc, 2 }, { pRange, 2 }, { pBass, 0 }, { pSub, 100 }, { pDuck, 60 }, { pDuckFreq, 110 }, { pDry, 100 } } },
            { "Dry Out Of The Way", { { pType, tPure }, { pSubSrc, 2 }, { pRange, 2 }, { pBass, 30 }, { pSub, 80 }, { pDuck, 100 }, { pDuckFreq, 160 }, { pDuckRel, 200 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pBass:    return "The level of the body: the generated sound that sits on top of the clean sub (this is the layer that gets the filter and the drive).";
            case pSub:     return "The level of the clean sub sine underneath. It skips the drive and the filter, so it stays pure however dirty the body is.";
            case pShape:   return "The character of the Type: sine warmth, stack height, pulse width, wobble, FM index, wavetable position, throat formant, ring depth, resonance or boom tail.";
            case pFollow:  return "How much the bass follows the loudness of what goes in. 0 holds it at full level whenever the input is above the Threshold; 100 makes it track every swell and dip.";
            case pDrive:   return "Distortion on the body (not on the sub). The Distortion setting picks what kind.";
            case pWidth:   return "Stereo width from a chorus on everything above about 140 Hz. The lows always stay mono.";
            case pCavern:  return "A dark reverb on the highs of the body. The lows are kept out so the sub stays tight.";
            case pDry:     return "The level of your own sound passing through.";
            case pType:    return "What makes the bass: Pure Sub, Saw Stack, Pulse Wall, Reese, FM Growl, Wavetable, Throat Choir, Iron (ring-modulated bell), Rumble (resonant noise) or Boom (a hit that rings out).";
            case pDetune:  return "Spread or grind for the Type: beating sines, a wider stack, pulse movement, FM beating, vibrato, or an inharmonic ring.";
            case pSubOct:  return "Plays the sub sine an octave under the body.";
            case pTrack:   return "On: the pitch of the bass follows the pitch of the input (the input is low-passed first). Off: it plays the fixed Note.";
            case pNote:    return "The note played when Track Pitch is off (a MIDI number: 33 is A1, 55 Hz).";
            case pTranspose: return "Shifts the pitch after it has been folded into the range, in semitones (a shift of 12 is a real octave). The bass never goes above E1 (41.2 Hz): a shift that would go above it drops by octaves.";
            case pFold:    return "Folds the pitch by octaves into the range between Floor and Floor times 2 to the Span, so a high note still gives a bass of the same note name. The range never goes above E1 (41.2 Hz).";
            case pFloor:   return "The lowest note the bass is allowed to play.";
            case pSpan:    return "How many octaves above the Floor the bass may go.";
            case pGlide:   return "How quickly the bass slides to a new pitch. 0 jumps.";
            case pQuant:   return "Snaps the pitch to a scale so a wobbly input makes clean notes.";
            case pKey:     return "The key note for the scales and the fifths.";
            case pConfidence: return "How sure the pitch tracker must be. Higher ignores doubtful pitches and holds the last note; lower follows everything, even noise.";
            case pDetect:  return "The input is low-passed here before the pitch is guessed (and before the level is read, with Low Band). Lower can help with a noisy or bright input.";
            case pLook:    return "Delays your sound and the bass together so the pitch is known before a note starts. Costs that much latency.";
            case pFollowSrc: return "Where the level is read: only the low band (the bass of the input) or the whole sound.";
            case pAttack:  return "How fast the bass rises with the input.";
            case pRelease: return "How slowly the bass lets go.";
            case pThresh:  return "Below this input level there is no bass.";
            case pWindow:  return "How far below the loudest recent input the level can fall before the bass is gone: a window of 30 dB means an input 30 dB under its recent peak gives no bass; in between the bass follows the input's amplitude.";
            case pCurve:   return "The shape of the follow: 50 follows the amplitude one to one (half the input, half the bass); below that only loud parts get bass; above it quiet parts get bass too.";
            case pDrop:    return "On every hit in the input the bass starts higher and falls to its note, by this many semitones.";
            case pDropTime: return "How long the fall takes.";
            case pHitSens: return "How easily a sudden rise in the input counts as a hit (it fires the Hit Drop and the Boom).";
            case pCutoff:  return "A low-pass on the body.";
            case pReso:    return "Resonance of that filter.";
            case pFiltFollow: return "How far the filter opens when the input is loud, up to four octaves.";
            case pDistMode: return "Soft (tanh), Tube (lopsided, even harmonics), Fold (wavefolder), Hard Clip, Rectify (octave-up) or Crush (steps).";
            case pTone:    return "A low-pass after the distortion that takes the buzz off the top.";
            case pCavTime: return "How long the Cavern rings.";
            case pSlam:    return "A three-band squash and push on the bass (the kit's Slam): denser, heavier, never quieter.";
            case pDryLows: return "Cuts the lows of your own sound so the generated bass has the bottom to itself. 20 is off.";
            case pOutput:  return "Level of the whole thing.";
            case pSubSrc:  return "Where the sub comes from. Oscillator: a clean sine at the tracked pitch. Subharmonic: the input's own waveform divided down by octaves in two bands (the sub stays locked to the input even when the pitch tracker is unsure; never above E1). Both: the two together.";
            case pRange:   return "Which part of the input is read: Sub (below about 90 Hz), Low (150 Hz), Mid (260 Hz), or Custom (the Detect Low-pass dial). It sets the low-pass in front of the pitch tracker, the level reader and the subharmonic bands.";
            case pDuck:    return "Makes room: the lows of your own sound (below Duck Below) are turned down by as much bass as is playing, so the bass and your sound do not pile up.";
            case pDuckFreq: return "Your own sound is ducked below this frequency.";
            case pDuckRel: return "How fast your sound's lows come back after the bass lets go.";
            case pTrigOn:  return "On: hits are found in a band of the input (Trigger Band and Width) instead of in the whole low band, so a kick can fire the hit shape and the Hit Drop while a bass line under it does not.";
            case pTrigFreq: return "The centre of the band the hits are found in.";
            case pTrigWidth: return "How wide that band is, in octaves.";
            case pTrigThr: return "A hit only counts when its band is louder than this.";
            case pHitAtk:  return "How fast the bass swells at the start of each hit.";
            case pHitDec:  return "How long the bass takes to fall from the top of a hit to its sustain level.";
            case pHitSus:  return "The level the bass settles at after a hit's decay. 100 leaves the bass as it is; lower makes every hit a thump that dies away.";
            case pCeiling: return "Maximum output level (a slow, true-peak limiter made for bass).";
            default:       return "";
        }
    }
}
