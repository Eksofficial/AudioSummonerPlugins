#pragma once

// Thud parameter table and presets: a low-end designer. A detector finds the hits; each gets a tuned thump (sine, triangle, soft square, pulse or super saw,
// always low end only); or Swell lets the thump rise with a whoosh. Make Room clears the dry sound's lows while the thump plays.

#include "SkParams.h"
#include <vector>

namespace thd
{
    inline const char* const kModeNames[3]  = { "Hit", "Swell", "Swell + Hit" };
    inline const char* const kShapeNames[5] = { "Sine", "Triangle", "Soft Square", "Pulse", "Super Saw" };
    inline const char* const kVelNames[4]   = { "Soft", "Linear", "Hard", "Fixed" };
    inline const char* const kRouteNames[4] = { "Front", "Centre", "All Round", "LFE Only" };
    inline const char* const kListenNames[3] = { "Off", "Thump Only", "Detector" };
    inline const char* const kScaleNames[5] = { "Chromatic", "Major", "Minor", "Pentatonic", "Fifths" };
    inline const char* const kRootNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    enum ParamIndex
    {
        pSens, pRetrig, pPitch, pDrop, pAttack, pLength, pMode, pShape, pWeight, pVelocity, pLevel, pRoom, pMix, pOutput, pCeiling,
        pHpf, pLpf, pLook, pSnap, pRoot, pScale, pFine, pSmall, pClick, pAir, pHuman, pSeed, pAlign, pRoute, pLfeSend, pListen,          // page 2
        pPreroll, pLock, pPWidth, pPwmRate, pPwmDepth, pDetune, pSawSpread,
        pDistance, pSwell,                                                                                                          // page 3
        pHardHit, pWetOnly,                                                                                                          // 1.1.0
        pGDist,                                                                     // the game Distance, shared by every console (SkDistance.h)
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("sens",     "Sensitivity",  0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont   ("retrig",   "Retrigger",    10.0f, 500.0f, 1.0f, 60.0f, 0, "ms", 80.0f),
        sk::cont   ("pitch",    "Pitch",        25.0f, 120.0f, 0.5f, 55.0f, 1, "Hz", 55.0f),
        sk::cont   ("drop",     "Drop",         -24.0f, 24.0f, 0.5f, 7.0f, 1, "st"),
        sk::cont   ("attack",   "Attack",       1.0f, 800.0f, 1.0f, 1.0f, 0, "ms", 40.0f),
        sk::cont   ("length",   "Length",       20.0f, 1000.0f, 1.0f, 220.0f, 0, "ms", 220.0f),
        sk::choice ("mode",     "Mode",         kModeNames, 0),
        sk::choice ("shape",    "Shape",        kShapeNames, 0),
        sk::cont   ("weight",   "Weight",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("velocity", "Velocity",     kVelNames, 1),
        sk::cont   ("level",    "Level",        -24.0f, 6.0f, 0.1f, -6.0f, 1, "dB"),
        sk::cont   ("room",     "Make Room",    0.0f, 18.0f, 0.5f, 6.0f, 1, "dB"),
        sk::cont   ("mix",      "Mix",          0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",   "Output",       -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("hpf",      "Detector High-pass", 20.0f, 500.0f, 1.0f, 60.0f, 0, "Hz", 100.0f),
        sk::cont   ("lpf",      "Detector Low-pass", 1000.0f, 12000.0f, 10.0f, 6000.0f, 0, "Hz", 4000.0f),
        sk::cont   ("look",     "Look-ahead",   1.0f, 5.0f, 0.1f, 3.0f, 1, "ms"),
        sk::cont   ("snap",     "Snap to Key",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("root",     "Root",         kRootNames, 0),
        sk::choice ("scale",    "Scale",        kScaleNames, 0),
        sk::cont   ("fine",     "Fine",         -50.0f, 50.0f, 1.0f, 0.0f, 0, "cents"),
        sk::cont   ("small",    "Small Speaker", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("click",    "Click",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("air",      "Air",          0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("human",    "Humanize",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("seed",     "Seed",         1.0f, 999.0f, 1.0f, 1.0f, 0, ""),
        sk::toggle ("align",    "Phase Align",  true),
        sk::choice ("route",    "Route",        kRouteNames, 0),
        sk::cont   ("lfesend",  "LFE Send",     -60.0f, 0.0f, 0.5f, -6.0f, 1, "dB"),
        sk::choice ("listen",   "Listen",       kListenNames, 0),
        sk::cont   ("preroll",  "Pre-roll",     0.0f, 250.0f, 1.0f, 0.0f, 0, "ms"),
        sk::cont   ("lock",     "Low-End Lock", 2.0f, 8.0f, 0.1f, 4.0f, 1, "x"),
        sk::cont   ("pwidth",   "Pulse Width",  5.0f, 95.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("pwmrate",  "PWM Rate",     0.1f, 8.0f, 0.1f, 1.0f, 1, "Hz", 1.0f),
        sk::cont   ("pwmdepth", "PWM Depth",    0.0f, 45.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("detune",   "Detune",       0.0f, 100.0f, 1.0f, 25.0f, 0, "cents"),
        sk::cont   ("sawspread", "Saw Spread",  0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("distance", "Distance",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("swell",    "Swell",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("hardhit",  "Hard Hits",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("wetonly",  "Wet Only",     false),
        sk::cont   ("gdist", "Distance", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init",                { } },
            { "Footstep Soft",       { { pSens, 60 }, { pPitch, 62 }, { pDrop, 5 }, { pLength, 120 }, { pLevel, -9 }, { pVelocity, 0 }, { pRoom, 4 }, { pSmall, 30 } } },
            { "Footstep Boot",       { { pSens, 55 }, { pPitch, 52 }, { pDrop, 7 }, { pLength, 170 }, { pLevel, -6 }, { pRoom, 6 }, { pClick, 20 }, { pSmall, 25 } } },
            { "Footstep Gravel",     { { pSens, 50 }, { pPitch, 66 }, { pDrop, 4 }, { pLength, 90 }, { pLevel, -10 }, { pVelocity, 0 }, { pRoom, 3 }, { pAir, 20 }, { pHuman, 30 } } },
            { "Door Slam",           { { pSens, 55 }, { pPitch, 45 }, { pDrop, 9 }, { pLength, 380 }, { pLevel, -5 }, { pRoom, 8 }, { pAir, 25 }, { pSmall, 30 } } },
            { "Door Creak Close",    { { pSens, 45 }, { pPitch, 50 }, { pDrop, 4 }, { pLength, 260 }, { pAttack, 25 }, { pLevel, -8 }, { pRoom, 5 }, { pVelocity, 0 }, { pHpf, 90 }, { pHuman, 35 }, { pSmall, 20 } } },
            { "Wood Impact",         { { pSens, 55 }, { pPitch, 70 }, { pDrop, 6 }, { pLength, 140 }, { pLevel, -7 }, { pRoom, 5 }, { pClick, 25 } } },
            { "Stone Impact",        { { pSens, 55 }, { pPitch, 42 }, { pDrop, 8 }, { pLength, 300 }, { pLevel, -5 }, { pRoom, 8 }, { pShape, 1 }, { pAir, 20 } } },
            { "Metal Clang Weight",  { { pSens, 55 }, { pPitch, 60 }, { pDrop, 5 }, { pLength, 260 }, { pLevel, -8 }, { pRoom, 4 }, { pShape, 2 }, { pSmall, 30 } } },
            { "Punch Light",         { { pSens, 60 }, { pPitch, 70 }, { pDrop, 8 }, { pLength, 110 }, { pLevel, -6 }, { pRoom, 5 }, { pClick, 30 } } },
            { "Punch Heavy",         { { pSens, 55 }, { pPitch, 50 }, { pDrop, 12 }, { pLength, 230 }, { pLevel, -3 }, { pRoom, 9 }, { pClick, 25 }, { pSmall, 30 } } },
            { "Body Hit",            { { pSens, 55 }, { pPitch, 48 }, { pDrop, 9 }, { pLength, 190 }, { pLevel, -5 }, { pRoom, 7 }, { pAir, 15 }, { pHuman, 25 } } },
            { "Gunshot Pistol",      { { pSens, 65 }, { pPitch, 58 }, { pDrop, 12 }, { pLength, 180 }, { pLevel, -4 }, { pRoom, 8 }, { pClick, 35 }, { pRetrig, 40 }, { pLfeSend, -3 } } },
            { "Gunshot Rifle",       { { pSens, 65 }, { pPitch, 48 }, { pDrop, 14 }, { pLength, 320 }, { pLevel, -3 }, { pRoom, 10 }, { pAir, 30 }, { pRetrig, 50 }, { pLfeSend, -3 } } },
            { "Shotgun",             { { pSens, 65 }, { pPitch, 40 }, { pDrop, 16 }, { pLength, 420 }, { pLevel, -2 }, { pRoom, 11 }, { pAir, 35 }, { pLfeSend, -2 } } },
            { "Explosion Small",     { { pSens, 55 }, { pPitch, 38 }, { pDrop, 12 }, { pLength, 700 }, { pAttack, 4 }, { pLevel, -4 }, { pRoom, 10 }, { pAir, 40 }, { pShape, 2 }, { pLfeSend, -2 } } },
            { "Explosion Large",     { { pSens, 50 }, { pPitch, 30 }, { pDrop, 14 }, { pLength, 1000 }, { pAttack, 10 }, { pLevel, -3 }, { pRoom, 12 }, { pAir, 50 }, { pShape, 4 }, { pDetune, 35 }, { pLfeSend, 0 } } },
            { "UI Click Weighted",   { { pSens, 70 }, { pPitch, 90 }, { pDrop, 4 }, { pLength, 50 }, { pLevel, -10 }, { pVelocity, 3 }, { pRoom, 2 }, { pSmall, 50 } } },
            { "UI Confirm",          { { pSens, 70 }, { pPitch, 80 }, { pDrop, -3 }, { pAttack, 8 }, { pLength, 90 }, { pLevel, -10 }, { pVelocity, 3 }, { pRoom, 2 }, { pSmall, 50 } } },
            { "Magic Impact",        { { pSens, 55 }, { pPitch, 55 }, { pDrop, -5 }, { pAttack, 30 }, { pLength, 500 }, { pLevel, -6 }, { pShape, 4 }, { pDetune, 30 }, { pSawSpread, 80 }, { pRoom, 6 } } },
            { "Sword Hit",           { { pSens, 60 }, { pPitch, 74 }, { pDrop, 6 }, { pLength, 130 }, { pLevel, -8 }, { pRoom, 4 }, { pClick, 30 }, { pHuman, 20 } } },
            { "Armour Fall",         { { pSens, 50 }, { pPitch, 56 }, { pDrop, 6 }, { pLength, 340 }, { pLevel, -6 }, { pRoom, 7 }, { pShape, 2 }, { pAir, 30 }, { pHuman, 30 } } },
            { "Kick Reinforce Tight", { { pSens, 60 }, { pPitch, 55 }, { pDrop, 9 }, { pLength, 120 }, { pLevel, -6 }, { pRoom, 8 }, { pVelocity, 2 }, { pHpf, 40 }, { pLpf, 2500 } } },
            { "Kick Reinforce Deep", { { pSens, 55 }, { pPitch, 42 }, { pDrop, 12 }, { pLength, 260 }, { pLevel, -5 }, { pRoom, 10 }, { pHpf, 40 }, { pLpf, 2500 }, { pLfeSend, -3 } } },
            { "Snare Body",          { { pSens, 55 }, { pPitch, 95 }, { pDrop, 6 }, { pLength, 100 }, { pLevel, -9 }, { pRoom, 4 }, { pHpf, 120 }, { pLpf, 8000 }, { pShape, 1 } } },
            { "Tom Floor",           { { pSens, 55 }, { pPitch, 75 }, { pDrop, 7 }, { pLength, 280 }, { pLevel, -7 }, { pRoom, 5 }, { pShape, 1 }, { pHpf, 70 } } },
            { "Laptop-Safe Thump",   { { pPitch, 70 }, { pDrop, 6 }, { pLength, 150 }, { pLevel, -6 }, { pSmall, 80 }, { pRoom, 5 } } },
            { "Sub Only LFE",        { { pPitch, 40 }, { pDrop, 10 }, { pLength, 300 }, { pLevel, -4 }, { pRoute, 3 }, { pLfeSend, 0 }, { pRoom, 6 } } },
            { "Colossal Step",       { { pSens, 50 }, { pWeight, 100 }, { pLength, 500 }, { pAttack, 6 }, { pLevel, -3 }, { pRoom, 10 }, { pShape, 4 }, { pDetune, 30 }, { pAir, 30 }, { pLfeSend, -2 } } },
            { "Boss Slam",           { { pSens, 50 }, { pWeight, 90 }, { pLength, 700 }, { pAttack, 8 }, { pLevel, -3 }, { pRoom, 12 }, { pShape, 3 }, { pPWidth, 35 }, { pPwmDepth, 20 }, { pPwmRate, 0.6f }, { pAir, 40 }, { pLfeSend, 0 } } },
            { "Distant Thud",        { { pSens, 50 }, { pPitch, 55 }, { pLength, 240 }, { pLevel, -6 }, { pDistance, 70 }, { pRoom, 6 }, { pAir, 30 }, { pClick, 20 } } },
            { "Mix Bus Glue",        { { pSens, 45 }, { pPitch, 50 }, { pDrop, 4 }, { pLength, 140 }, { pLevel, -12 }, { pVelocity, 0 }, { pRoom, 3 }, { pMix, 60 }, { pLock, 3 }, { pSmall, 15 } } },
            { "Tuned Boom in Key",   { { pSens, 55 }, { pPitch, 55 }, { pDrop, 8 }, { pLength, 420 }, { pLevel, -5 }, { pSnap, 100 }, { pRoot, 9 }, { pScale, 2 }, { pRoom, 8 }, { pSmall, 30 } } },
            { "Whoosh Swell",        { { pMode, 1 }, { pPitch, 52 }, { pDrop, -7 }, { pAttack, 250 }, { pLength, 300 }, { pLevel, -6 }, { pRoom, 5 }, { pPreroll, 80 } } },
            { "Riser Thump",         { { pMode, 1 }, { pPitch, 48 }, { pDrop, -14 }, { pAttack, 600 }, { pLength, 500 }, { pLevel, -5 }, { pShape, 4 }, { pDetune, 40 }, { pRoom, 6 }, { pPreroll, 120 } } },
            { "Sword Whoosh + Hit",  { { pMode, 2 }, { pPitch, 62 }, { pDrop, -5 }, { pAttack, 120 }, { pLength, 200 }, { pLevel, -8 }, { pRoom, 5 }, { pClick, 25 }, { pPreroll, 40 } } },
            { "Fly-by Swell",        { { pMode, 1 }, { pPitch, 58 }, { pDrop, -6 }, { pAttack, 350 }, { pLength, 450 }, { pLevel, -7 }, { pShape, 1 }, { pRoom, 4 }, { pPreroll, 100 } } },
            { "Super Saw Slam",      { { pSens, 55 }, { pPitch, 46 }, { pDrop, 10 }, { pLength, 380 }, { pLevel, -5 }, { pShape, 4 }, { pDetune, 45 }, { pSawSpread, 80 }, { pRoom, 9 }, { pLfeSend, -3 } } },
            { "Super Saw Drone Step", { { pSens, 55 }, { pPitch, 38 }, { pDrop, 3 }, { pAttack, 40 }, { pLength, 650 }, { pLevel, -6 }, { pShape, 4 }, { pDetune, 20 }, { pRoom, 8 } } },
            { "Pulse Thud",          { { pSens, 55 }, { pPitch, 58 }, { pDrop, 7 }, { pLength, 200 }, { pLevel, -6 }, { pShape, 3 }, { pPWidth, 30 }, { pRoom, 6 } } },
            { "PWM Boss Step",       { { pSens, 50 }, { pPitch, 44 }, { pDrop, 6 }, { pAttack, 20 }, { pLength, 600 }, { pLevel, -5 }, { pShape, 3 }, { pPWidth, 40 }, { pPwmDepth, 35 }, { pPwmRate, 0.8f }, { pRoom, 9 } } },
            // 1.1.0: presets that use Swell, Look-ahead, Low-End Lock, Phase Align, Fine and Seed
            { "Game Swell Rider",      { { pMode, 1 }, { pSwell, 60 }, { pPitch, 45 }, { pLength, 400 }, { pLevel, -6 } } },
            { "Tight Look-ahead Kick", { { pLook, 5 }, { pLock, 3 }, { pPitch, 50 }, { pLength, 180 }, { pWeight, 60 } } },
            { "Free Phase Saw Boom",   { { pAlign, 0 }, { pLock, 6 }, { pShape, 4 }, { pDetune, 30 }, { pSeed, 42 }, { pFine, -20 }, { pPitch, 40 }, { pLength, 600 }, { pLevel, -4 } } },
            { "Distant Swell Rumble",  { { pMode, 2 }, { pDistance, 60 }, { pSwell, 40 }, { pPitch, 38 }, { pLength, 500 } } },
            { "Heavy Hitter",        { { pSens, 52 }, { pPitch, 52 }, { pDrop, 6 }, { pLength, 260 }, { pLevel, -6 }, { pVelocity, 2 }, { pHardHit, 80 }, { pRoom, 7 }, { pShape, 1 } } },
            // 1.5.0: music and mix
            { "808 Under Kick (A min)",  { { pSens, 58 }, { pPitch, 55 }, { pDrop, 10 }, { pLength, 650 }, { pLevel, -5 }, { pSnap, 100 }, { pRoot, 9 }, { pScale, 2 }, { pRoom, 9 }, { pVelocity, 2 }, { pHpf, 40 }, { pLpf, 2500 }, { pSmall, 35 } } },
            { "Trap Long Sub (F min)",   { { pSens, 58 }, { pPitch, 44 }, { pDrop, 12 }, { pLength, 900 }, { pLevel, -5 }, { pSnap, 100 }, { pRoot, 5 }, { pScale, 2 }, { pRoom, 10 }, { pHpf, 40 }, { pLpf, 2500 }, { pShape, 1 }, { pSmall, 40 } } },
            { "House Kick Body",         { { pSens, 60 }, { pPitch, 52 }, { pDrop, 8 }, { pLength, 200 }, { pLevel, -7 }, { pRoom, 7 }, { pVelocity, 3 }, { pHpf, 40 }, { pLpf, 2500 }, { pClick, 15 } } },
            { "Rock Kick Punch",         { { pSens, 55 }, { pPitch, 62 }, { pDrop, 9 }, { pLength, 140 }, { pLevel, -7 }, { pRoom, 6 }, { pVelocity, 2 }, { pHpf, 45 }, { pLpf, 3000 }, { pClick, 25 } } },
            { "Cinematic Hit (D min)",   { { pSens, 50 }, { pPitch, 37 }, { pDrop, 14 }, { pLength, 900 }, { pAttack, 6 }, { pLevel, -4 }, { pSnap, 100 }, { pRoot, 2 }, { pScale, 2 }, { pRoom, 11 }, { pShape, 4 }, { pDetune, 25 }, { pAir, 35 }, { pLfeSend, -3 } } },
            { "Taiko Weight",            { { pSens, 55 }, { pPitch, 64 }, { pDrop, 7 }, { pLength, 420 }, { pLevel, -6 }, { pRoom, 7 }, { pShape, 1 }, { pHpf, 50 }, { pHuman, 30 }, { pHardHit, 50 } } },
            { "Bass Note Doubler",       { { pSens, 45 }, { pRetrig, 120 }, { pPitch, 55 }, { pDrop, 0 }, { pAttack, 8 }, { pLength, 500 }, { pLevel, -10 }, { pSnap, 100 }, { pRoom, 3 }, { pHpf, 30 }, { pLpf, 1200 }, { pMix, 70 } } },
            { "Synthwave Pulse Kick",    { { pSens, 60 }, { pPitch, 50 }, { pDrop, 9 }, { pLength, 260 }, { pLevel, -7 }, { pShape, 3 }, { pPWidth, 35 }, { pPwmDepth, 15 }, { pRoom, 7 }, { pHpf, 40 }, { pLpf, 2500 } } },
            { "Mix: Thin Kick Fix",      { { pSens, 55 }, { pPitch, 54 }, { pDrop, 6 }, { pLength, 160 }, { pLevel, -10 }, { pRoom, 4 }, { pVelocity, 0 }, { pHpf, 40 }, { pLpf, 2500 }, { pMix, 80 } } },
            { "Mix: Drum Bus Floor",     { { pSens, 50 }, { pPitch, 50 }, { pDrop, 5 }, { pLength, 180 }, { pLevel, -13 }, { pRoom, 3 }, { pVelocity, 0 }, { pHpf, 40 }, { pLpf, 3000 }, { pMix, 60 }, { pLock, 3 } } },
            { "Mix: Trailer Bus Weight", { { pSens, 45 }, { pPitch, 40 }, { pDrop, 8 }, { pLength, 500 }, { pLevel, -10 }, { pRoom, 4 }, { pVelocity, 2 }, { pMix, 70 }, { pShape, 1 }, { pLfeSend, -6 } } },
            { "Mix: Dialogue-Safe Boom", { { pSens, 45 }, { pPitch, 45 }, { pDrop, 6 }, { pLength, 300 }, { pLevel, -10 }, { pRoom, 2 }, { pHpf, 30 }, { pLpf, 1500 }, { pLock, 3 }, { pMix, 70 } } },
            { "Mix: Small Speaker Lift", { { pSens, 50 }, { pPitch, 60 }, { pDrop, 4 }, { pLength, 150 }, { pLevel, -11 }, { pRoom, 2 }, { pSmall, 70 }, { pMix, 70 } } },
            { "Mix: LFE From Hits",      { { pSens, 55 }, { pPitch, 42 }, { pDrop, 8 }, { pLength, 300 }, { pLevel, -6 }, { pRoute, 3 }, { pLfeSend, 0 }, { pRoom, 0 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        if (i == pGDist) return "How far the sound is from the listener, the same on every console: 0 is untouched, 20 is 2 m, 40 is 4 m, 60 is 8 m, 80 is 16 m, 100 is 32 m. Farther is quieter (-2.5 dB a doubling), duller (air takes the top) and has a little more room and echo; a change glides over about half a second. Shared with the other consoles on this track while the track link is on.";
        switch (i)
        {
            case pSens:     return "How big a rise counts as a hit. The detector compares a fast follower with a slow one, so there is no fixed threshold in dB: turn it up to catch smaller hits.";
            case pRetrig:   return "The shortest time between two hits. A ring-out or a double hit inside this time gives one thump.";
            case pPitch:    return "The note of the thump, in Hz (after Weight). Snap to Key (page 2) can tune it to the song's key.";
            case pDrop:     return "How far the pitch moves into the note, in semitones. Positive starts above and falls into it (a kick). Negative starts below and rises into it (a whoosh).";
            case pAttack:   return "How long the thump takes to come up. 1 ms is a hit; a few hundred ms is a soft swell for a whoosh.";
            case pLength:   return "How long the thump takes to fade by 60 dB.";
            case pMode:     return "(Swell is not on the window since 1.1.0; sessions and presets that use it still play it.) Hit: a thump under every hit. Swell: the thump rises and falls with the sound's own level (a whoosh, a riser). Swell + Hit: both, so the end of a whoosh gets its impact.";
            case pShape:    return "The tone of the thump: Sine, Triangle, Soft Square, Pulse (with Width and PWM, page 2) or Super Saw (seven detuned saws). Every shape is held to the low end by Low-End Lock.";
            case pWeight:   return "One dial for size (the graph under WEIGHT... shows it): 50 leaves the settings alone, lower is lighter (higher, shorter), higher is heavier (lower, longer, a bigger drop).";
            case pVelocity: return "How a hit's loudness sets its thump: Soft (a quiet hit still gets a thump), Linear, Hard (only loud hits), Fixed (the same every time).";
            case pLevel:    return "The level of the thump against the sound.";
            case pRoom:     return "While a thump plays, turns the sound's own lows down by this much, so the two do not pile into mud.";
            case pMix:      return "How much thump is added (the dry sound always plays).";
            case pOutput:   return "Output level.";
            case pCeiling:  return "The highest the output can go (look-ahead true-peak limiter).";
            case pHpf:      return "The detector ignores everything below this.";
            case pLpf:      return "The detector ignores everything above this.";
            case pLook:     return "How far ahead the detector sees: the dry sound is held back this long so the thump lands on the front of the hit. Reported to the host as latency.";
            case pSnap:     return "How far the thump's note is pulled to the nearest note of the Scale (0 leaves it free, 100 is exactly in key).";
            case pRoot:     return "The key note of the Scale.";
            case pScale:    return "Which notes Snap to Key can land on.";
            case pFine:     return "Detunes the thump from the note, in cents.";
            case pSmall:    return "Adds the octave above the thump so it can be heard on a laptop or a phone speaker.";
            case pClick:    return "A very short tick on the front of the thump. One of two things Thud makes above the low end (the other is Air).";
            case pAir:      return "A soft burst of noise in the tail of the thump. Above the low end, like Click.";
            case pHuman:    return "Each thump is a little different in pitch and level, the same way every time for the same Seed.";
            case pSeed:     return "Which random draw Humanize and the Super Saw use. The same number gives the same hits.";
            case pAlign:    return "Matches the thump's direction to the first low half-wave of the hit, so the two add instead of cancel.";
            case pRoute:    return "Where the thump goes on a surround track: the front pair, the centre, round the room, or only the LFE.";
            case pLfeSend:  return "How much of the thump goes to the LFE channel (low-passed at 120 Hz).";
            case pListen:   return "Thump Only mutes the sound to hear the thump alone. Detector plays what the detector hears.";
            case pPreroll:  return "Holds the sound back so a Swell can start before the whoosh peaks. Costs this much latency, reported to the host.";
            case pLock:     return "The tone is low-passed at this multiple of the thump's note (never above 400 Hz), so a saw or a pulse is thick and low, never bright.";
            case pPWidth:   return "The width of the Pulse shape: 50 is a square.";
            case pPwmRate:  return "How fast the Pulse width moves.";
            case pPwmDepth: return "How far the Pulse width moves.";
            case pDetune:   return "How far the outer Super Saw voices are detuned from the centre, in cents.";
            case pSawSpread: return "How wide the Super Saw voices are spread: left and right, or round the room on a surround track.";
            case pHardHit:  return "The harder the hit, the more the thump changes: it falls up to three semitones lower, drops further into its note (up to five semitones more) and gets a saturated edge. Quiet hits stay as they are. 0 turns it off (the sound is then as before). FIRE HARD on the main page always plays the hardest case.";
            case pWetOnly:  return "Solo the wet: you hear only the thump, with none of the original sound. The same as Listen > Thump Only, on a key you can reach at once. Saved with the preset.";
            case pDistance: return "(Not on the window since 1.1.0; old sessions keep it.) A far hit: the click and the air go, the thump is shorter, quieter and darker.";
            case pSwell:    return "(Not on the window since 1.1.0; old sessions keep it.) A game can set the swell level directly with this (0 follows the sound).";
            default:        return "";
        }
    }
    // The preset menu's groups, one letter per preset above, in order: '-' at the top (Init), M Music, P Post and mix, G Game and design
    // (SkPresetMenu.h). Add a letter when a preset is added: a string of the wrong length leaves the menu flat.
    inline const char* presetGroups() { return "-GGGGGGGGGGGGGGGGGGGGGMMMMPPGGGMMGGGGGGGGGMGGG" "MMMMMMMMPPPPPP"; }
}
