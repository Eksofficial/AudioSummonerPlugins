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
        // 1.4.0: glue, edge and better tracking (appended)
        pSqueeze, pGlue, pEdge, pSubWarm, pAuto, pStability,
        kNumParams
    };

    enum Type { tPure = 0, tStack, tPulse, tReese, tFm, tTable, tChoir, tIron, tRumble, tBoom, kNumTypes };
    enum Quant { qOff = 0, qChromatic, qMajor, qMinor, qPenta, qFifths, qOctaves };
    enum Dist { dSoft = 0, dTube, dFold, dHard, dRectify, dCrush };

    inline const char* const kTypeNames[kNumTypes] = { "Pure Sub", "Saw Stack", "Pulse Wall", "Reese", "FM Growl", "Wavetable", "Throat Choir", "Iron", "Rumble", "Boom" };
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
        sk::cont ("follow",   "Follow",       0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont ("drive",    "Drive",        0.0f, 100.0f, 1.0f, 38.0f, 0, "%"),
        sk::cont ("width",    "Width",        0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("cavern",   "Cavern",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("dry",      "Dry",          0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::choice ("type",   "Type",         kTypeNames, 0),
        sk::cont ("detune",   "Detune",       0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::toggle ("subOct", "Sub Octave", false),

        sk::toggle ("track",  "Track Pitch", true),
        sk::cont ("note",     "Note",         12.0f, 72.0f, 1.0f, 33.0f, 0, "midi"),
        sk::cont ("transpose","Transpose",    -36.0f, 12.0f, 1.0f, 0.0f, 0, "st"),
        sk::toggle ("fold",   "Fold to Range", true),
        sk::cont ("floor",    "Floor",        20.0f, 80.0f, 1.0f, 26.0f, 0, "Hz", 40.0f),
        sk::cont ("span",     "Span",         1.0f, 3.0f, 0.1f, 1.4f, 1, "oct"),
        sk::cont ("glide",    "Glide",        0.0f, 1000.0f, 1.0f, 60.0f, 0, "ms", 150.0f),
        sk::choice ("quant",  "Quantize",     kQuantNames, 0),
        sk::choice ("key",    "Key",          kKeyNames, 0),
        sk::cont ("confid",   "Pitch Strictness", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("detect",   "Detect Low-pass", 100.0f, 500.0f, 5.0f, 500.0f, 0, "Hz", 250.0f),
        sk::choice ("look",   "Look-ahead",   kLookNames, 0),

        sk::choice ("followSrc", "Follow Source", kSrcNames, 0),
        sk::cont ("attack",   "Attack",       1.0f, 200.0f, 1.0f, 4.0f, 0, "ms", 30.0f),
        sk::cont ("release",  "Release",      20.0f, 2000.0f, 1.0f, 220.0f, 0, "ms", 300.0f),
        sk::cont ("thresh",   "Threshold",    -60.0f, 0.0f, 0.5f, -42.0f, 1, "dB"),
        sk::cont ("window",   "Window",       12.0f, 60.0f, 1.0f, 30.0f, 0, "dB"),
        sk::cont ("curve",    "Curve",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("drop",     "Hit Drop",     0.0f, 36.0f, 0.5f, 0.0f, 1, "st"),
        sk::cont ("dropTime", "Drop Time",    20.0f, 500.0f, 1.0f, 120.0f, 0, "ms", 120.0f),
        sk::cont ("hitSens",  "Hit Sensitivity", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),

        sk::cont ("cutoff",   "Filter",       40.0f, 4000.0f, 1.0f, 200.0f, 0, "Hz", 300.0f),
        sk::cont ("reso",     "Resonance",    0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont ("filtFollow","Filter Follow", 0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::choice ("dist",   "Distortion",   kDistNames, 0),
        sk::cont ("tone",     "Top Cut",      200.0f, 12000.0f, 10.0f, 800.0f, 0, "Hz", 1500.0f),
        sk::cont ("cavTime",  "Cavern Time",  0.5f, 12.0f, 0.1f, 3.0f, 1, "s", 3.0f),
        sk::cont ("slam",     "Slam",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("dryLows",  "Dry Lows Cut", 20.0f, 300.0f, 1.0f, 20.0f, 0, "Hz", 80.0f),

        sk::cont ("output",   "Output",       -24.0f, 12.0f, 0.1f, -9.0f, 1, "dB"),   // 1.1.0: quieter by default (was 0 dB, Bass 70, Sub 60): it adds to the sound, like Slumber's bed
        sk::cont ("ceiling",  "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),

        sk::cont ("squeeze",  "Squeeze",      0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("glue",     "Glue",         0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("edge",     "Edge",         0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("subWarm",  "Sub Warmth",   0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("auto",     "Auto Level",   0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("stability","Pitch Stability", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            // the dials not named keep the defaults (Floor 26, Span 1.4, Filter 200 Hz, Top Cut 800 Hz, Squeeze 30, Glue 25, Edge 25)
            { "Earthquake",       { { pType, tRumble }, { pShape, 45 }, { pBass, 80 }, { pSub, 80 }, { pDrive, 30 }, { pDistMode, dHard }, { pEdge, 35 }, { pSqueeze, 45 }, { pGlue, 30 }, { pSlam, 40 }, { pCavern, 15 }, { pRelease, 600 }, { pCutoff, 220 }, { pSpan, 1.3f } } },
            { "Clean Sub",        { { pType, tPure }, { pShape, 0 }, { pBass, 20 }, { pSub, 90 }, { pDrive, 0 }, { pWidth, 0 }, { pEdge, 0 }, { pSqueeze, 25 }, { pGlue, 15 }, { pSubWarm, 10 }, { pFollow, 85 } } },
            { "Warm Sub",         { { pType, tPure }, { pShape, 35 }, { pBass, 55 }, { pSub, 70 }, { pDrive, 15 }, { pSubWarm, 40 }, { pSqueeze, 30 }, { pWidth, 10 }, { pEdge, 15 } } },
            { "808 Boom",         { { pType, tBoom }, { pShape, 55 }, { pDrop, 18 }, { pDropTime, 70 }, { pDrive, 35 }, { pSub, 70 }, { pEdge, 25 }, { pSqueeze, 40 }, { pSlam, 25 }, { pFloor, 32 } } },
            { "Kick Reinforcer",  { { pType, tBoom }, { pShape, 25 }, { pDrop, 14 }, { pDropTime, 45 }, { pBass, 55 }, { pSub, 75 }, { pDrive, 22 }, { pDryLows, 80 }, { pSqueeze, 35 }, { pEdge, 20 }, { pGlue, 30 }, { pFloor, 34 } } },
            { "Saw Wall",         { { pType, tStack }, { pShape, 75 }, { pDetune, 40 }, { pCutoff, 260 }, { pFiltFollow, 45 }, { pDrive, 40 }, { pWidth, 55 }, { pSlam, 30 }, { pEdge, 40 }, { pSqueeze, 40 }, { pGlue, 30 } } },
            { "Reese Rot",        { { pType, tReese }, { pShape, 60 }, { pDetune, 45 }, { pCutoff, 300 }, { pReso, 35 }, { pDrive, 45 }, { pDistMode, dTube }, { pEdge, 45 }, { pWidth, 50 }, { pSqueeze, 40 }, { pGlue, 25 } } },
            { "Pulse Tectonic",   { { pType, tPulse }, { pShape, 40 }, { pDetune, 55 }, { pCutoff, 220 }, { pDrive, 28 }, { pWidth, 45 }, { pSlam, 25 }, { pEdge, 30 }, { pSqueeze, 35 } } },
            { "Growler",          { { pType, tFm }, { pShape, 55 }, { pDetune, 30 }, { pDrive, 38 }, { pDistMode, dFold }, { pCutoff, 420 }, { pFiltFollow, 40 }, { pWidth, 35 }, { pEdge, 55 }, { pSqueeze, 35 } } },
            { "Morph Machine",    { { pType, tTable }, { pShape, 35 }, { pDetune, 20 }, { pFiltFollow, 45 }, { pDrive, 32 }, { pWidth, 45 }, { pCavern, 10 }, { pEdge, 25 }, { pSqueeze, 30 } } },
            { "Throat of Giants", { { pType, tChoir }, { pShape, 50 }, { pDetune, 35 }, { pBass, 75 }, { pSub, 60 }, { pCavern, 30 }, { pCavTime, 5 }, { pWidth, 55 }, { pSqueeze, 35 }, { pEdge, 20 }, { pGlue, 25 } } },
            { "Anvil Fall",       { { pType, tIron }, { pShape, 60 }, { pDetune, 20 }, { pDrop, 12 }, { pDropTime, 160 }, { pDrive, 32 }, { pDistMode, dRectify }, { pCavern, 22 }, { pEdge, 40 }, { pSqueeze, 30 } } },
            { "Dragon Breath",    { { pType, tRumble }, { pShape, 70 }, { pBass, 85 }, { pSub, 70 }, { pDrive, 55 }, { pDistMode, dHard }, { pCutoff, 380 }, { pFiltFollow, 55 }, { pCavern, 35 }, { pCavTime, 6 }, { pEdge, 60 }, { pSqueeze, 55 }, { pSlam, 40 } } },
            { "Subterranean",     { { pType, tPure }, { pShape, 30 }, { pDetune, 30 }, { pBass, 40 }, { pSub, 80 }, { pFloor, 22 }, { pSpan, 1.2f }, { pRelease, 900 }, { pCavern, 40 }, { pCavTime, 8 }, { pSubWarm, 35 }, { pSqueeze, 30 } } },
            { "Fixed Drone",      { { pTrack, 0 }, { pNote, 28 }, { pType, tReese }, { pFollow, 20 }, { pRelease, 1200 }, { pShape, 40 }, { pDrive, 32 }, { pCavern, 30 }, { pSqueeze, 40 }, { pGlue, 30 } } },
            { "Follow the Bass",  { { pType, tStack }, { pQuant, qChromatic }, { pGlide, 30 }, { pFold, 0 }, { pTranspose, -12 }, { pFollow, 90 }, { pDryLows, 90 }, { pSqueeze, 35 }, { pEdge, 25 } } },
            { "Minor Dread",      { { pType, tStack }, { pQuant, qMinor }, { pKey, 9 }, { pGlide, 150 }, { pShape, 55 }, { pCutoff, 240 }, { pFollow, 50 }, { pCavern, 35 }, { pSqueeze, 40 }, { pEdge, 30 } } },
            { "Power Fifths",     { { pType, tReese }, { pQuant, qFifths }, { pKey, 4 }, { pGlide, 90 }, { pDrive, 42 }, { pWidth, 50 }, { pSlam, 30 }, { pEdge, 40 }, { pSqueeze, 40 } } },
            { "Trailer Hit",      { { pType, tBoom }, { pShape, 90 }, { pDrop, 24 }, { pDropTime, 260 }, { pBass, 85 }, { pSub, 90 }, { pDrive, 45 }, { pCavern, 55 }, { pCavTime, 7 }, { pSlam, 55 }, { pLook, 2 }, { pEdge, 35 }, { pSqueeze, 55 }, { pGlue, 35 } } },
            { "Meteor",           { { pType, tIron }, { pShape, 45 }, { pDrop, 24 }, { pDropTime, 380 }, { pDrive, 38 }, { pCavern, 50 }, { pCavTime, 9 }, { pSlam, 40 }, { pSqueeze, 40 }, { pEdge, 35 } } },
            { "Gearbox",          { { pType, tFm }, { pShape, 70 }, { pDetune, 60 }, { pDistMode, dCrush }, { pDrive, 45 }, { pCutoff, 500 }, { pWidth, 20 }, { pEdge, 55 }, { pSqueeze, 40 } } },
            { "Pressure Wave",    { { pType, tPure }, { pShape, 20 }, { pBass, 35 }, { pSub, 100 }, { pAttack, 20 }, { pRelease, 400 }, { pSlam, 60 }, { pDryLows, 60 }, { pSubWarm, 30 }, { pSqueeze, 50 }, { pGlue, 40 } } },
            { "Wide and Heavy",   { { pType, tStack }, { pShape, 100 }, { pDetune, 55 }, { pWidth, 90 }, { pDrive, 50 }, { pSlam, 45 }, { pCavern, 15 }, { pSub, 70 }, { pEdge, 40 }, { pSqueeze, 45 }, { pGlue, 30 } } },
            // 1.4.0: the edgy ones
            { "Sledgehammer",     { { pType, tBoom }, { pShape, 35 }, { pDrop, 20 }, { pDropTime, 55 }, { pDrive, 50 }, { pDistMode, dHard }, { pEdge, 70 }, { pSqueeze, 60 }, { pGlue, 40 }, { pSlam, 45 }, { pSub, 80 }, { pHitSens, 70 }, { pFloor, 34 } } },
            { "Rust Teeth",       { { pType, tFm }, { pShape, 80 }, { pDetune, 70 }, { pDrive, 55 }, { pDistMode, dFold }, { pEdge, 80 }, { pCutoff, 480 }, { pReso, 30 }, { pSqueeze, 50 }, { pWidth, 30 }, { pGlue, 30 } } },
            { "Knife Edge",       { { pType, tStack }, { pShape, 50 }, { pDetune, 20 }, { pDrive, 55 }, { pDistMode, dRectify }, { pEdge, 90 }, { pCutoff, 350 }, { pReso, 45 }, { pFiltFollow, 55 }, { pSqueeze, 40 }, { pFollow, 90 }, { pAttack, 2 } } },
            { "Cinder",           { { pType, tRumble }, { pShape, 55 }, { pBass, 70 }, { pSub, 40 }, { pDrive, 40 }, { pDistMode, dTube }, { pEdge, 60 }, { pCutoff, 300 }, { pWidth, 40 }, { pCavern, 25 }, { pSqueeze, 40 } } },
            { "Grave Digger",     { { pType, tPure }, { pShape, 45 }, { pBass, 60 }, { pSub, 85 }, { pFloor, 24 }, { pSpan, 1.2f }, { pDrive, 25 }, { pSubWarm, 50 }, { pEdge, 30 }, { pSqueeze, 45 }, { pRelease, 700 }, { pCavern, 20 }, { pSlam, 30 } } },
            { "Tank Tread",       { { pType, tPulse }, { pShape, 55 }, { pDetune, 35 }, { pBass, 70 }, { pSub, 60 }, { pDrive, 45 }, { pDistMode, dHard }, { pEdge, 55 }, { pRelease, 120 }, { pSqueeze, 55 }, { pGlue, 35 }, { pFollow, 95 }, { pWidth, 25 } } },
            { "Ritual Kick",      { { pType, tBoom }, { pShape, 45 }, { pDrop, 16 }, { pDropTime, 90 }, { pBass, 60 }, { pSub, 75 }, { pDrive, 30 }, { pDistMode, dTube }, { pEdge, 30 }, { pSqueeze, 45 }, { pCavern, 20 }, { pCavTime, 4 }, { pHitSens, 60 } } },
            { "Blackout",         { { pType, tPure }, { pShape, 25 }, { pBass, 30 }, { pSub, 100 }, { pFollow, 100 }, { pAttack, 2 }, { pRelease, 160 }, { pDrive, 10 }, { pSqueeze, 55 }, { pGlue, 45 }, { pSlam, 50 }, { pDryLows, 70 }, { pFloor, 22 }, { pSpan, 1.2f } } },
            { "Warhorn",          { { pType, tChoir }, { pShape, 70 }, { pDetune, 55 }, { pBass, 85 }, { pSub, 50 }, { pDrive, 35 }, { pEdge, 35 }, { pCutoff, 320 }, { pWidth, 60 }, { pCavern, 40 }, { pCavTime, 6 }, { pSqueeze, 40 }, { pFloor, 36 }, { pSpan, 1.6f } } },
            { "Mine Collapse",    { { pType, tRumble }, { pShape, 80 }, { pBass, 90 }, { pSub, 70 }, { pDrive, 50 }, { pDistMode, dCrush }, { pEdge, 50 }, { pRelease, 900 }, { pCavern, 45 }, { pCavTime, 9 }, { pSlam, 55 }, { pSqueeze, 55 }, { pDrop, 10 }, { pDropTime, 300 }, { pHitSens, 60 } } },
            { "Industrial Sub",   { { pType, tTable }, { pShape, 60 }, { pDetune, 40 }, { pDrive, 48 }, { pDistMode, dFold }, { pEdge, 65 }, { pFiltFollow, 50 }, { pCutoff, 260 }, { pSqueeze, 50 }, { pGlue, 35 }, { pWidth, 35 } } },
            { "Bone Saw",         { { pType, tStack }, { pShape, 100 }, { pDetune, 85 }, { pDrive, 60 }, { pDistMode, dHard }, { pEdge, 85 }, { pCutoff, 520 }, { pReso, 40 }, { pFiltFollow, 60 }, { pSqueeze, 55 }, { pFollow, 85 }, { pWidth, 45 } } },
            { "Under the Floor",  { { pType, tPure }, { pShape, 20 }, { pBass, 25 }, { pSub, 90 }, { pFloor, 22 }, { pSpan, 1.1f }, { pDrive, 0 }, { pSubWarm, 60 }, { pSqueeze, 35 }, { pGlue, 25 }, { pCavern, 10 }, { pFollow, 90 }, { pDry, 80 }, { pDryLows, 40 } } },
            { "Detonator",        { { pType, tBoom }, { pShape, 70 }, { pDrop, 28 }, { pDropTime, 140 }, { pBass, 85 }, { pSub, 85 }, { pDrive, 55 }, { pEdge, 60 }, { pSqueeze, 60 }, { pGlue, 40 }, { pSlam, 60 }, { pCavern, 30 }, { pCavTime, 5 }, { pLook, 1 } } },
            { "Boss Entrance",    { { pType, tReese }, { pShape, 80 }, { pDetune, 70 }, { pDrive, 50 }, { pDistMode, dTube }, { pEdge, 55 }, { pWidth, 70 }, { pCavern, 35 }, { pCavTime, 7 }, { pSlam, 50 }, { pSqueeze, 50 }, { pGlue, 35 }, { pFloor, 30 }, { pSpan, 1.5f } } },
            { "Cathedral Collapse", { { pType, tIron }, { pShape, 70 }, { pDetune, 40 }, { pDrop, 14 }, { pDropTime, 350 }, { pCavern, 70 }, { pCavTime, 11 }, { pDrive, 35 }, { pEdge, 35 }, { pSqueeze, 40 }, { pSlam, 35 }, { pWidth, 70 } } },
            { "Sewer Gator",      { { pType, tFm }, { pShape, 45 }, { pDetune, 85 }, { pBass, 70 }, { pDrive, 42 }, { pEdge, 50 }, { pCutoff, 240 }, { pFiltFollow, 50 }, { pRelease, 300 }, { pWidth, 30 }, { pSqueeze, 45 }, { pCavern, 20 } } },
            { "Hellmouth",        { { pType, tChoir }, { pShape, 90 }, { pDetune, 60 }, { pBass, 90 }, { pSub, 70 }, { pDrive, 55 }, { pDistMode, dFold }, { pEdge, 75 }, { pCutoff, 400 }, { pFiltFollow, 60 }, { pCavern, 45 }, { pCavTime, 8 }, { pSqueeze, 55 }, { pSlam, 40 } } },
            { "Anvil Chorus",     { { pType, tIron }, { pShape, 80 }, { pDetune, 60 }, { pDrive, 40 }, { pDistMode, dRectify }, { pEdge, 55 }, { pWidth, 55 }, { pCavern, 30 }, { pSqueeze, 40 }, { pGlue, 30 }, { pDrop, 8 }, { pDropTime, 200 } } },
            { "Dying Reactor",    { { pType, tTable }, { pShape, 75 }, { pDetune, 45 }, { pFollow, 30 }, { pRelease, 1500 }, { pDrive, 35 }, { pDistMode, dTube }, { pEdge, 40 }, { pWidth, 60 }, { pCavern, 40 }, { pCavTime, 8 }, { pSqueeze, 45 }, { pGlue, 30 }, { pSlam, 30 } } },
            { "Pitch Black",      { { pType, tPure }, { pShape, 35 }, { pBass, 50 }, { pSub, 90 }, { pFloor, 44 }, { pSpan, 1.0f }, { pTranspose, -12 }, { pSubWarm, 40 }, { pSqueeze, 40 }, { pGlue, 30 }, { pDrive, 15 } } },
            { "Siege Engine",     { { pType, tPulse }, { pShape, 70 }, { pDetune, 60 }, { pDrive, 50 }, { pDistMode, dHard }, { pEdge, 60 }, { pCutoff, 260 }, { pWidth, 40 }, { pSqueeze, 55 }, { pGlue, 40 }, { pSlam, 45 }, { pAttack, 2 }, { pRelease, 200 } } },
            { "Tremor Stack",     { { pType, tStack }, { pShape, 60 }, { pDetune, 30 }, { pDrive, 30 }, { pWidth, 80 }, { pEdge, 30 }, { pSqueeze, 40 }, { pCavern, 20 }, { pSlam, 30 } } },
            { "Stompbox",         { { pType, tBoom }, { pShape, 20 }, { pDrop, 12 }, { pDropTime, 40 }, { pBass, 70 }, { pSub, 40 }, { pDrive, 60 }, { pDistMode, dFold }, { pEdge, 70 }, { pSqueeze, 55 }, { pGlue, 30 }, { pFollow, 100 }, { pHitSens, 70 }, { pDryLows, 100 } } },
            { "Dread Choir",      { { pType, tChoir }, { pShape, 40 }, { pDetune, 40 }, { pQuant, qMinor }, { pKey, 2 }, { pGlide, 200 }, { pBass, 70 }, { pSub, 55 }, { pCavern, 50 }, { pCavTime, 8 }, { pWidth, 70 }, { pSqueeze, 35 }, { pEdge, 25 }, { pCutoff, 260 } } },
            { "Subwoofer Abuse",  { { pType, tPure }, { pShape, 60 }, { pBass, 40 }, { pSub, 100 }, { pSubWarm, 70 }, { pDrive, 40 }, { pDistMode, dHard }, { pEdge, 45 }, { pSqueeze, 70 }, { pGlue, 50 }, { pSlam, 60 }, { pFloor, 26 }, { pSpan, 1.2f } } },
            { "Lava Flow",        { { pType, tReese }, { pShape, 35 }, { pDetune, 30 }, { pFollow, 60 }, { pRelease, 800 }, { pDrive, 38 }, { pEdge, 40 }, { pCutoff, 280 }, { pFiltFollow, 45 }, { pCavern, 40 }, { pCavTime, 7 }, { pWidth, 60 }, { pSqueeze, 45 } } },
            { "Gutter Growl",     { { pType, tFm }, { pShape, 65 }, { pDetune, 40 }, { pDrive, 48 }, { pDistMode, dTube }, { pEdge, 65 }, { pCutoff, 340 }, { pSqueeze, 50 }, { pFollow, 85 }, { pWidth, 25 } } },
            { "Thunderclap",      { { pType, tBoom }, { pShape, 60 }, { pDrop, 30 }, { pDropTime, 200 }, { pBass, 80 }, { pSub, 80 }, { pDrive, 40 }, { pEdge, 50 }, { pCavern, 55 }, { pCavTime, 8 }, { pSlam, 55 }, { pSqueeze, 55 }, { pHitSens, 65 } } },
            { "Gentle Giant",     { { pType, tPure }, { pShape, 30 }, { pDetune, 20 }, { pBass, 50 }, { pSub, 70 }, { pDrive, 10 }, { pSubWarm, 35 }, { pSqueeze, 30 }, { pGlue, 30 }, { pWidth, 20 }, { pCutoff, 160 }, { pAttack, 10 }, { pRelease, 500 }, { pEdge, 10 } } },
            { "Concrete",         { { pType, tRumble }, { pShape, 30 }, { pBass, 70 }, { pSub, 60 }, { pDrive, 35 }, { pDistMode, dCrush }, { pEdge, 45 }, { pCutoff, 240 }, { pSqueeze, 50 }, { pGlue, 35 }, { pWidth, 20 } } },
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
            case pTranspose: return "Shifts the tracked or fixed pitch, in semitones.";
            case pFold:    return "Folds the pitch by octaves into the range between Floor and Floor times 2 to the Span, so a high note still gives a bass of the same note name.";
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
            case pWindow:  return "How many dB above the Threshold the input must be to reach the full bass.";
            case pCurve:   return "The shape of the follow: below the middle only loud parts get bass; above it quiet parts get bass too.";
            case pDrop:    return "On every hit in the input the bass starts higher and falls to its note, by this many semitones.";
            case pDropTime: return "How long the fall takes.";
            case pHitSens: return "How easily a sudden rise in the input counts as a hit (it fires the Hit Drop and the Boom).";
            case pCutoff:  return "A low-pass on the body.";
            case pReso:    return "Resonance of that filter.";
            case pFiltFollow: return "How far the filter opens when the input is loud, up to three octaves.";
            case pDistMode: return "Soft (tanh), Tube (lopsided, even harmonics), Fold (wavefolder), Hard Clip, Rectify (octave-up) or Crush (steps).";
            case pTone:    return "A low-pass after the distortion that takes the buzz off the top.";
            case pCavTime: return "How long the Cavern rings.";
            case pSlam:    return "A three-band squash and push on the bass (the kit's Slam): denser, heavier, never quieter.";
            case pDryLows: return "Cuts the lows of your own sound so the generated bass has the bottom to itself. 20 is off.";
            case pOutput:  return "Level of the whole thing.";
            case pCeiling: return "Maximum output level (a slow, true-peak limiter made for bass).";
            case pSqueeze: return "A compressor on the generated bass alone: it evens the bass out and pulls up the tails, so it is dense and heavy. 0 is off.";
            case pGlue:    return "A bus compressor on the bass and your sound together (it does not listen below 90 Hz), so the two behave as one. 0 is off.";
            case pEdge:    return "Teeth: the mids of the body (150 Hz to 1 kHz) are folded and clipped hard and mixed back in, more on every hit. The sub and the very top are left alone.";
            case pSubWarm: return "Adds harmonics to the clean sub so it can be heard on small speakers, without making it dirty.";
            case pAuto:    return "Reads the level of the input against its own recent loudest part, so a quiet source drives the bass as hard as a loud one. 0 uses the fixed Threshold and Window only.";
            case pStability: return "How sure the pitch must be before the bass jumps to a new note. Low follows fast legato lines; high ignores glitches and octave errors.";
            default:       return "";
        }
    }
}
