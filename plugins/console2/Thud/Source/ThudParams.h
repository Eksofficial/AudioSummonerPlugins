#pragma once

// Thud parameter table and presets: a low-end designer. A detector finds the hits; each gets a tuned thump (sine, triangle, soft square, pulse or super saw,
// always low end only); or Swell lets the thump rise with a whoosh. Make Room clears the dry sound's lows while the thump plays.

#include "SkParams.h"
#include <vector>

namespace thd
{
    inline const char* const kModeNames[3]  = { "Impact", "Whoosh", "Whoosh + Impact" };
    inline const char* const kShapeNames[5] = { "Sine", "Triangle", "Soft Square", "Pulse", "Super Saw" };
    inline const char* const kVelNames[4]   = { "Soft", "Linear", "Hard", "Fixed" };
    inline const char* const kSubModeNames[2] = { "Fixed", "Follow Note" };
    inline const char* const kToneNames[2] = { "Tube", "Tape" };
    inline const char* const kSoloNames[6] = { "Off", "Sub 1", "Sub 2", "Tone", "Stabilise", "All Added" };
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
        pPunch, pGate, pSwFloor, pSwTop,                                                                                             // 1.7.0
        pS1On, pS1Gain, pS1Freq, pS1Mode, pS1Att, pS1Dec,                                                                            // 1.13.0: Bass, Sub 1
        pS2On, pS2Gain, pS2Freq, pS2Width, pS2Smooth, pS2Inv,                                                                        // Sub 2
        pToneAmt, pToneType, pStabAmt, pSwapAmt, pSwapFreq, pBassSolo,                                                               // Tone, Stabilise, Swap, Solo
        pSize, pTail, pBigOver, pWindup,                                                                                             // 1.18.0: Size and what it brings in (ThudSize.h)
        pSlowLv, pSlowSpeed, pSlowTone, pLate, pWide, pRumbleLv, pRumbleHz, pUneven, pShockLv, pShockMany, pRingLv,                  // on a hit (Slow, Wide: on a whoosh too)
        pWindLv, pWindLo, pWindHi, pGust, pWindFall, pPushLv, pHeldLv,                                                               // on a whoosh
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
        sk::cont   ("level",    "Level",        -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("room",     "Make Room",    0.0f, 18.0f, 0.5f, 3.0f, 1, "dB"),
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
        sk::cont   ("lowLock",     "Low-End Lock", 2.0f, 8.0f, 0.1f, 4.0f, 1, "x"),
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
        sk::cont   ("punch",    "Punch",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("gate",     "Gate",         -80.0f, -20.0f, 0.5f, -50.0f, 1, "dB"),
        sk::cont   ("swfloor",  "Whoosh Floor", -80.0f, -20.0f, 0.5f, -54.0f, 1, "dB"),
        sk::cont   ("swtop",    "Whoosh Top",   -40.0f, 0.0f, 0.5f, -6.0f, 1, "dB"),
        sk::toggle ("s1on",     "Sub 1",        false),
        sk::cont   ("s1gain",   "Sub 1 Gain",   -24.0f, 12.0f, 0.1f, -6.0f, 1, "dB"),
        sk::cont   ("s1freq",   "Sub 1 Freq",   25.0f, 120.0f, 0.5f, 45.0f, 1, "Hz", 50.0f),
        sk::choice ("s1mode",   "Sub 1 Lock",   kSubModeNames, 0),
        sk::cont   ("s1att",    "Sub 1 Attack", 1.0f, 200.0f, 1.0f, 20.0f, 0, "ms", 30.0f),
        sk::cont   ("s1dec",    "Sub 1 Decay",  20.0f, 1000.0f, 1.0f, 150.0f, 0, "ms", 200.0f),
        sk::toggle ("s2on",     "Sub 2",        false),
        sk::cont   ("s2gain",   "Sub 2 Gain",   -24.0f, 12.0f, 0.1f, -6.0f, 1, "dB"),
        sk::cont   ("s2freq",   "Sub 2 Freq",   30.0f, 200.0f, 0.5f, 80.0f, 1, "Hz", 80.0f),
        sk::cont   ("s2width",  "Sub 2 Width",  0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("s2smooth", "Sub 2 Smooth", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::toggle ("s2inv",    "Sub 2 Invert", false),
        sk::cont   ("toneamt",  "Tone",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("tonetype", "Tone Type",    kToneNames, 0),
        sk::cont   ("stabamt",  "Stabilise",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("swapamt",  "Low-End Swap", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("swapfreq", "Swap Below",   40.0f, 200.0f, 1.0f, 100.0f, 0, "Hz", 100.0f),
        sk::choice ("basssolo", "Solo Added",   kSoloNames, 0),
        sk::cont   ("size",     "Size",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("tail",     "Tail",         0.3f, 8.0f, 0.05f, 5.5f, 2, "s", 2.0f),
        sk::cont   ("bigover",  "Big Over",     -60.0f, 0.0f, 0.5f, -36.0f, 1, "dB"),
        sk::cont   ("windup",   "Wind-up",      0.0f, 1000.0f, 5.0f, 0.0f, 0, "ms"),
        sk::cont   ("slowlv",   "Slow",         0.0f, 100.0f, 1.0f, 75.0f, 0, "%"),
        sk::cont   ("slowspd",  "Slow Speed",   0.1f, 1.0f, 0.01f, 0.25f, 2, "x", 0.35f),
        sk::cont   ("slowtone", "Slow Tone",    200.0f, 6000.0f, 10.0f, 1300.0f, 0, "Hz", 1200.0f),
        sk::cont   ("late",     "Late",         0.0f, 120.0f, 1.0f, 45.0f, 0, "ms", 40.0f),
        sk::cont   ("wide",     "Wide",         0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("rumblelv", "Rumble",       0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont   ("rumblehz", "Rumble Pitch", 28.0f, 140.0f, 1.0f, 52.0f, 0, "Hz", 60.0f),
        sk::cont   ("uneven",   "Uneven",       0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("shocklv",  "Shocks",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("shockmany", "How Many",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("ringlv",   "Ring",         0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("windlv",   "Wind",         0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("windlo",   "Wind Low",     30.0f, 400.0f, 1.0f, 70.0f, 0, "Hz", 100.0f),
        sk::cont   ("windhi",   "Wind High",    150.0f, 4000.0f, 10.0f, 650.0f, 0, "Hz", 800.0f),
        sk::cont   ("gust",     "Gusts",        0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("windfall", "Fall",         20.0f, 1500.0f, 1.0f, 80.0f, 0, "ms", 200.0f),
        sk::cont   ("pushlv",   "Push",         0.0f, 100.0f, 1.0f, 65.0f, 0, "%"),
        sk::cont   ("heldlv",   "Held Note",    0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init",                { } },
            { "Footstep Soft",       { { pSens, 50 }, { pPitch, 62 }, { pDrop, 5 }, { pLength, 120 }, { pLevel, -3 }, { pVelocity, 0 }, { pRoom, 2 }, { pSmall, 30 }, { pRetrig, 150 }, { pPunch, 10 }, { pWeight, 48 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 } } },
            { "Footstep Boot",       { { pSens, 50 }, { pPitch, 52 }, { pDrop, 7 }, { pLength, 170 }, { pLevel, 0 }, { pRoom, 3.5 }, { pClick, 20 }, { pSmall, 25 }, { pRetrig, 150 }, { pPunch, 20 }, { pWeight, 45 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 } } },
            { "Footstep Gravel",     { { pSens, 48 }, { pPitch, 66 }, { pDrop, 4 }, { pLength, 90 }, { pLevel, -4 }, { pVelocity, 0 }, { pRoom, 2 }, { pAir, 20 }, { pHuman, 30 }, { pRetrig, 130 }, { pPunch, 5 }, { pWeight, 44 }, { pHpf, 50 }, { pLpf, 5000 }, { pSmall, 15 } } },
            { "Door Slam",           { { pSens, 45 }, { pPitch, 45 }, { pDrop, 9 }, { pLength, 380 }, { pLevel, 1 }, { pRoom, 5 }, { pAir, 25 }, { pSmall, 30 }, { pRetrig, 250 }, { pPunch, 30 }, { pWeight, 57 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pClick, 15 }, { pLfeSend, -4 } } },
            { "Door Creak Close",    { { pSens, 45 }, { pPitch, 50 }, { pDrop, 4 }, { pLength, 260 }, { pAttack, 25 }, { pLevel, -2 }, { pRoom, 3 }, { pVelocity, 0 }, { pHpf, 90 }, { pHuman, 35 }, { pSmall, 20 }, { pRetrig, 300 }, { pWeight, 50 }, { pLpf, 5000 } } },
            { "Wood Impact",         { { pSens, 50 }, { pPitch, 70 }, { pDrop, 6 }, { pLength, 140 }, { pLevel, 1 }, { pRoom, 2 }, { pClick, 25 }, { pRetrig, 150 }, { pPunch, 25 }, { pWeight, 45 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 }, { pSmall, 15 } } },
            { "Stone Impact",        { { pSens, 48 }, { pPitch, 42 }, { pDrop, 8 }, { pLength, 300 }, { pLevel, 1 }, { pRoom, 5 }, { pShape, 1 }, { pAir, 20 }, { pRetrig, 200 }, { pPunch, 20 }, { pWeight, 57 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 }, { pClick, 15 }, { pLfeSend, -4 } } },
            { "Metal Clang Weight",  { { pSens, 50 }, { pPitch, 60 }, { pDrop, 5 }, { pLength, 260 }, { pLevel, -2 }, { pRoom, 2.5 }, { pShape, 2 }, { pSmall, 30 }, { pRetrig, 180 }, { pPunch, 15 }, { pWeight, 54 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 }, { pClick, 15 } } },
            { "Punch Light",         { { pSens, 58 }, { pPitch, 70 }, { pDrop, 8 }, { pLength, 110 }, { pLevel, 2 }, { pRoom, 2 }, { pClick, 30 }, { pRetrig, 100 }, { pPunch, 40 }, { pWeight, 49 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 }, { pSmall, 15 }, { pHardHit, 30 } } },
            { "Punch Heavy",         { { pSens, 55 }, { pPitch, 50 }, { pDrop, 12 }, { pLength, 230 }, { pLevel, 3 }, { pRoom, 5.5 }, { pClick, 25 }, { pSmall, 30 }, { pRetrig, 120 }, { pPunch, 50 }, { pWeight, 50 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 }, { pHardHit, 30 } } },
            { "Body Hit",            { { pSens, 55 }, { pPitch, 48 }, { pDrop, 9 }, { pLength, 190 }, { pLevel, 1 }, { pRoom, 4 }, { pAir, 15 }, { pHuman, 25 }, { pRetrig, 140 }, { pPunch, 30 }, { pWeight, 48 }, { pHpf, 50 }, { pLpf, 5000 }, { pSmall, 15 } } },
            { "Gunshot Pistol",      { { pSens, 65 }, { pPitch, 58 }, { pDrop, 12 }, { pLength, 180 }, { pLevel, 4 }, { pRoom, 5 }, { pClick, 35 }, { pRetrig, 40 }, { pLfeSend, -3 }, { pPunch, 55 }, { pWeight, 53 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 }, { pSmall, 15 }, { pHardHit, 30 } } },
            { "Gunshot Rifle",       { { pSens, 65 }, { pPitch, 48 }, { pDrop, 14 }, { pLength, 320 }, { pLevel, 3 }, { pRoom, 6 }, { pAir, 30 }, { pRetrig, 50 }, { pLfeSend, -3 }, { pPunch, 60 }, { pWeight, 58 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 }, { pClick, 15 }, { pHardHit, 30 } } },
            { "Shotgun",             { { pSens, 62 }, { pPitch, 40 }, { pDrop, 16 }, { pLength, 420 }, { pLevel, 3 }, { pRoom, 6.5 }, { pAir, 35 }, { pLfeSend, -2 }, { pRetrig, 80 }, { pPunch, 50 }, { pWeight, 66 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 }, { pClick, 15 }, { pHardHit, 30 } } },
            { "Explosion Small",     { { pSens, 40 }, { pPitch, 38 }, { pDrop, 12 }, { pLength, 700 }, { pAttack, 4 }, { pLevel, 2 }, { pRoom, 6 }, { pAir, 40 }, { pShape, 2 }, { pLfeSend, -2 }, { pRetrig, 350 }, { pPunch, 35 }, { pWeight, 81 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 } } },
            { "Explosion Large",     { { pSens, 38 }, { pPitch, 30 }, { pDrop, 14 }, { pLength, 1000 }, { pAttack, 10 }, { pLevel, 3 }, { pRoom, 7 }, { pAir, 50 }, { pShape, 4 }, { pDetune, 35 }, { pLfeSend, 0 }, { pRetrig, 400 }, { pPunch, 25 }, { pWeight, 79 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 }, { pSawSpread, 70 } } },
            { "UI Click Weighted",   { { pSens, 70 }, { pPitch, 90 }, { pDrop, 4 }, { pLength, 50 }, { pLevel, -4 }, { pVelocity, 3 }, { pRoom, 1 }, { pSmall, 50 }, { pRetrig, 40 }, { pWeight, 40 }, { pHpf, 120 }, { pLpf, 5000 } } },
            { "UI Confirm",          { { pSens, 70 }, { pPitch, 80 }, { pDrop, -3 }, { pAttack, 8 }, { pLength, 90 }, { pLevel, -4 }, { pVelocity, 3 }, { pRoom, 1 }, { pSmall, 50 }, { pRetrig, 40 }, { pWeight, 46 }, { pHpf, 120 }, { pLpf, 5000 } } },
            { "Magic Impact",        { { pSens, 45 }, { pPitch, 55 }, { pDrop, -5 }, { pAttack, 30 }, { pLength, 500 }, { pLevel, 0 }, { pShape, 4 }, { pDetune, 30 }, { pSawSpread, 80 }, { pRoom, 3.5 }, { pRetrig, 300 }, { pWeight, 69 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 }, { pClick, 15 }, { pAir, 20 }, { pLfeSend, -4 } } },
            { "Sword Hit",           { { pSens, 60 }, { pPitch, 74 }, { pDrop, 6 }, { pLength, 130 }, { pLevel, 0 }, { pRoom, 2 }, { pClick, 30 }, { pHuman, 20 }, { pRetrig, 80 }, { pPunch, 20 }, { pWeight, 50 }, { pHpf, 50 }, { pLpf, 5000 }, { pSmall, 15 } } },
            { "Armour Fall",         { { pSens, 45 }, { pPitch, 56 }, { pDrop, 6 }, { pLength, 340 }, { pLevel, 0 }, { pRoom, 4 }, { pShape, 2 }, { pAir, 30 }, { pHuman, 30 }, { pRetrig, 200 }, { pPunch, 10 }, { pWeight, 57 }, { pHpf, 50 }, { pLpf, 4000 }, { pSmall, 15 }, { pLfeSend, -4 } } },
            { "Kick Reinforce Tight", { { pSens, 58 }, { pPitch, 55 }, { pDrop, 9 }, { pLength, 120 }, { pLevel, 3 }, { pRoom, 2 }, { pVelocity, 2 }, { pHpf, 40 }, { pLpf, 2500 }, { pRetrig, 100 }, { pPunch, 55 }, { pWeight, 50 }, { pSmall, 15 }, { pClick, 15 }, { pHardHit, 30 } } },
            { "Kick Reinforce Deep", { { pSens, 56 }, { pPitch, 42 }, { pDrop, 12 }, { pLength, 260 }, { pLevel, 3 }, { pRoom, 6 }, { pHpf, 40 }, { pLpf, 2500 }, { pLfeSend, -3 }, { pRetrig, 110 }, { pPunch, 40 }, { pWeight, 56 }, { pSmall, 15 }, { pClick, 15 }, { pHardHit, 30 } } },
            { "Snare Body",          { { pSens, 58 }, { pPitch, 95 }, { pDrop, 6 }, { pLength, 100 }, { pLevel, -1 }, { pRoom, 2 }, { pHpf, 120 }, { pLpf, 8000 }, { pShape, 1 }, { pRetrig, 90 }, { pPunch, 20 }, { pWeight, 43 }, { pHuman, 12 }, { pSmall, 15 }, { pClick, 15 } } },
            { "Tom Floor",           { { pSens, 55 }, { pPitch, 75 }, { pDrop, 7 }, { pLength, 280 }, { pLevel, -1 }, { pRoom, 3 }, { pShape, 1 }, { pHpf, 70 }, { pRetrig, 120 }, { pPunch, 25 }, { pWeight, 53 }, { pLpf, 5000 }, { pHuman, 12 }, { pSmall, 15 }, { pClick, 15 } } },
            { "Laptop-Safe Thump",   { { pPitch, 70 }, { pDrop, 6 }, { pLength, 150 }, { pLevel, 0 }, { pSmall, 80 }, { pRoom, 2 }, { pSens, 55 }, { pRetrig, 120 }, { pPunch, 20 }, { pWeight, 52 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 } } },
            { "Sub Only LFE",        { { pPitch, 40 }, { pDrop, 10 }, { pLength, 300 }, { pLevel, 2 }, { pRoute, 3 }, { pLfeSend, 0 }, { pRoom, 3.5 }, { pSens, 50 }, { pRetrig, 150 }, { pPunch, 15 }, { pWeight, 59 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 }, { pAir, 20 } } },
            { "Colossal Step",       { { pSens, 45 }, { pWeight, 100 }, { pLength, 500 }, { pAttack, 6 }, { pLevel, 3 }, { pRoom, 6 }, { pShape, 4 }, { pDetune, 30 }, { pAir, 30 }, { pLfeSend, -2 }, { pRetrig, 400 }, { pPunch, 30 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 }, { pSawSpread, 70 } } },
            { "Boss Slam",           { { pSens, 42 }, { pWeight, 90 }, { pLength, 700 }, { pAttack, 8 }, { pLevel, 1 }, { pRoom, 7 }, { pShape, 3 }, { pPWidth, 35 }, { pPwmDepth, 20 }, { pPwmRate, 0.6f }, { pAir, 40 }, { pLfeSend, 0 }, { pRetrig, 400 }, { pPunch, 35 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 }, { pClick, 15 } } },
            { "Distant Thud",        { { pSens, 50 }, { pPitch, 55 }, { pLength, 240 }, { pLevel, 0 }, { pDistance, 70 }, { pRoom, 3.5 }, { pAir, 30 }, { pClick, 20 }, { pRetrig, 200 }, { pWeight, 51 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 }, { pSmall, 15 } } },
            { "Mix Bus Glue",        { { pSens, 50 }, { pPitch, 50 }, { pDrop, 4 }, { pLength, 140 }, { pLevel, -6 }, { pVelocity, 0 }, { pRoom, 2 }, { pMix, 60 }, { pLock, 3 }, { pSmall, 15 }, { pRetrig, 90 }, { pPunch, 10 }, { pWeight, 47 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 } } },
            { "Tuned Boom in Key",   { { pSens, 48 }, { pPitch, 55 }, { pDrop, 8 }, { pLength, 420 }, { pLevel, 1 }, { pSnap, 100 }, { pRoot, 9 }, { pScale, 2 }, { pRoom, 5 }, { pSmall, 30 }, { pRetrig, 300 }, { pPunch, 20 }, { pWeight, 68 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pAir, 20 }, { pLfeSend, -4 } } },
            { "Whoosh Swell",        { { pMode, 1 }, { pPitch, 52 }, { pDrop, -7 }, { pAttack, 250 }, { pLength, 300 }, { pLevel, 0 }, { pRoom, 3 }, { pPreroll, 80 }, { pWeight, 53 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pAir, 20 }, { pLfeSend, -4 }, { pSwFloor, -52 }, { pSwTop, -12 } } },
            { "Riser Thump",         { { pMode, 1 }, { pPitch, 48 }, { pDrop, -14 }, { pAttack, 600 }, { pLength, 500 }, { pLevel, 1 }, { pShape, 4 }, { pDetune, 40 }, { pRoom, 3.5 }, { pPreroll, 120 }, { pWeight, 69 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pAir, 20 }, { pLfeSend, -4 }, { pSawSpread, 70 }, { pSwFloor, -52 }, { pSwTop, -12 } } },
            { "Sword Whoosh + Hit",  { { pMode, 2 }, { pPitch, 62 }, { pDrop, -5 }, { pAttack, 120 }, { pLength, 200 }, { pLevel, -2 }, { pRoom, 3 }, { pClick, 25 }, { pPreroll, 40 }, { pSens, 55 }, { pRetrig, 150 }, { pPunch, 30 }, { pWeight, 51 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 }, { pSwFloor, -52 }, { pSwTop, -12 } } },
            { "Fly-by Swell",        { { pMode, 1 }, { pPitch, 58 }, { pDrop, -6 }, { pAttack, 350 }, { pLength, 450 }, { pLevel, -1 }, { pShape, 1 }, { pRoom, 2.5 }, { pPreroll, 100 }, { pWeight, 70 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pAir, 20 }, { pLfeSend, -4 }, { pSwFloor, -52 }, { pSwTop, -12 } } },
            { "Super Saw Slam",      { { pSens, 50 }, { pPitch, 46 }, { pDrop, 10 }, { pLength, 380 }, { pLevel, 1 }, { pShape, 4 }, { pDetune, 45 }, { pSawSpread, 80 }, { pRoom, 5.5 }, { pLfeSend, -3 }, { pRetrig, 250 }, { pPunch, 30 }, { pWeight, 63 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 }, { pClick, 15 }, { pAir, 20 } } },
            { "Super Saw Drone Step", { { pSens, 50 }, { pPitch, 38 }, { pDrop, 3 }, { pAttack, 40 }, { pLength, 650 }, { pLevel, 0 }, { pShape, 4 }, { pDetune, 20 }, { pRoom, 5 }, { pRetrig, 200 }, { pWeight, 76 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 }, { pAir, 20 }, { pLfeSend, -4 }, { pSawSpread, 70 } } },
            { "Pulse Thud",          { { pSens, 55 }, { pPitch, 58 }, { pDrop, 7 }, { pLength, 200 }, { pLevel, 2 }, { pShape, 3 }, { pPWidth, 30 }, { pRoom, 3.5 }, { pRetrig, 120 }, { pPunch, 25 }, { pWeight, 47 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 }, { pSmall, 15 }, { pPwmRate, 0.5f }, { pPwmDepth, 10 } } },
            { "PWM Boss Step",       { { pSens, 45 }, { pPitch, 44 }, { pDrop, 6 }, { pAttack, 20 }, { pLength, 600 }, { pLevel, 1 }, { pShape, 3 }, { pPWidth, 40 }, { pPwmDepth, 35 }, { pPwmRate, 0.8f }, { pRoom, 5.5 }, { pRetrig, 350 }, { pPunch, 10 }, { pWeight, 73 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 }, { pAir, 20 }, { pLfeSend, -4 } } },
            // 1.1.0: presets that use Swell, Look-ahead, Low-End Lock, Phase Align, Fine and Seed
            { "Game Swell Rider",      { { pMode, 1 }, { pSwell, 60 }, { pPitch, 45 }, { pLength, 400 }, { pLevel, 0 }, { pWeight, 63 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pAir, 20 }, { pLfeSend, -4 }, { pSwFloor, -52 }, { pSwTop, -12 } } },
            { "Tight Look-ahead Kick", { { pLook, 5 }, { pLock, 3 }, { pPitch, 50 }, { pLength, 180 }, { pWeight, 60 }, { pSens, 58 }, { pRetrig, 100 }, { pPunch, 50 }, { pHpf, 50 }, { pLpf, 5000 }, { pSmall, 15 }, { pClick, 15 }, { pHardHit, 30 } } },
            { "Free Phase Saw Boom",   { { pAlign, 0 }, { pLock, 6 }, { pShape, 4 }, { pDetune, 30 }, { pSeed, 42 }, { pFine, -20 }, { pPitch, 40 }, { pLength, 600 }, { pLevel, 0 }, { pSens, 45 }, { pRetrig, 350 }, { pPunch, 20 }, { pWeight, 73 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 }, { pAir, 20 }, { pLfeSend, -4 }, { pSawSpread, 70 } } },
            { "Distant Swell Rumble",  { { pMode, 2 }, { pDistance, 60 }, { pSwell, 40 }, { pPitch, 38 }, { pLength, 500 }, { pSens, 45 }, { pRetrig, 300 }, { pWeight, 67 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pAir, 20 }, { pLfeSend, -4 }, { pSwFloor, -52 }, { pSwTop, -12 } } },
            { "Heavy Hitter",        { { pSens, 52 }, { pPitch, 52 }, { pDrop, 6 }, { pLength, 260 }, { pLevel, 3 }, { pVelocity, 2 }, { pHardHit, 80 }, { pRoom, 4 }, { pShape, 1 }, { pRetrig, 150 }, { pPunch, 40 }, { pWeight, 56 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 }, { pSmall, 15 } } },
            // 1.5.0: music and mix
            { "808 Under Kick (A min)",  { { pSens, 58 }, { pPitch, 55 }, { pDrop, 10 }, { pLength, 650 }, { pLevel, 1 }, { pSnap, 100 }, { pRoot, 9 }, { pScale, 2 }, { pRoom, 5.5 }, { pVelocity, 2 }, { pHpf, 40 }, { pLpf, 2500 }, { pSmall, 35 }, { pRetrig, 120 }, { pPunch, 35 }, { pWeight, 82 }, { pClick, 15 }, { pAir, 20 }, { pLfeSend, -4 }, { pHardHit, 30 } } },
            { "Trap Long Sub (F min)",   { { pSens, 58 }, { pPitch, 44 }, { pDrop, 12 }, { pLength, 900 }, { pLevel, 1 }, { pSnap, 100 }, { pRoot, 5 }, { pScale, 2 }, { pRoom, 6 }, { pHpf, 40 }, { pLpf, 2500 }, { pShape, 1 }, { pSmall, 40 }, { pRetrig, 150 }, { pPunch, 30 }, { pWeight, 79 }, { pHuman, 12 }, { pAir, 20 }, { pLfeSend, -4 } } },
            { "House Kick Body",         { { pSens, 60 }, { pPitch, 52 }, { pDrop, 8 }, { pLength, 200 }, { pLevel, -1 }, { pRoom, 4 }, { pVelocity, 3 }, { pHpf, 40 }, { pLpf, 2500 }, { pClick, 15 }, { pRetrig, 90 }, { pPunch, 45 }, { pWeight, 53 }, { pSmall, 15 }, { pHardHit, 30 } } },
            { "Rock Kick Punch",         { { pSens, 58 }, { pPitch, 62 }, { pDrop, 9 }, { pLength, 140 }, { pLevel, 2 }, { pRoom, 2 }, { pVelocity, 2 }, { pHpf, 45 }, { pLpf, 3000 }, { pClick, 25 }, { pRetrig, 90 }, { pPunch, 55 }, { pWeight, 49 }, { pSmall, 15 }, { pHardHit, 30 } } },
            { "Cinematic Hit (D min)",   { { pSens, 40 }, { pPitch, 37 }, { pDrop, 14 }, { pLength, 900 }, { pAttack, 6 }, { pLevel, 1 }, { pSnap, 100 }, { pRoot, 2 }, { pScale, 2 }, { pRoom, 6.5 }, { pShape, 4 }, { pDetune, 25 }, { pAir, 35 }, { pLfeSend, -3 }, { pRetrig, 400 }, { pPunch, 30 }, { pWeight, 77 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 }, { pSawSpread, 70 } } },
            { "Taiko Weight",            { { pSens, 50 }, { pPitch, 64 }, { pDrop, 7 }, { pLength, 420 }, { pLevel, 0 }, { pRoom, 4 }, { pShape, 1 }, { pHpf, 50 }, { pHuman, 30 }, { pHardHit, 50 }, { pRetrig, 250 }, { pPunch, 30 }, { pWeight, 64 }, { pLpf, 4000 }, { pSmall, 15 }, { pClick, 15 }, { pAir, 20 }, { pLfeSend, -4 } } },
            { "Bass Note Doubler",       { { pSens, 45 }, { pRetrig, 120 }, { pPitch, 55 }, { pDrop, 0 }, { pAttack, 8 }, { pLength, 500 }, { pLevel, -4 }, { pSnap, 100 }, { pRoom, 2 }, { pHpf, 30 }, { pLpf, 1200 }, { pMix, 70 }, { pWeight, 71 }, { pHuman, 12 }, { pSmall, 15 }, { pAir, 20 }, { pLfeSend, -4 } } },
            { "Synthwave Pulse Kick",    { { pSens, 60 }, { pPitch, 50 }, { pDrop, 9 }, { pLength, 260 }, { pLevel, 1 }, { pShape, 3 }, { pPWidth, 35 }, { pPwmDepth, 15 }, { pRoom, 4 }, { pHpf, 40 }, { pLpf, 2500 }, { pRetrig, 100 }, { pPunch, 40 }, { pWeight, 50 }, { pSmall, 15 }, { pClick, 15 }, { pPwmRate, 0.5f }, { pHardHit, 30 } } },
            { "Mix: Thin Kick Fix",      { { pSens, 55 }, { pPitch, 54 }, { pDrop, 6 }, { pLength, 160 }, { pLevel, -2 }, { pRoom, 2 }, { pVelocity, 0 }, { pHpf, 40 }, { pLpf, 2500 }, { pMix, 80 }, { pRetrig, 90 }, { pPunch, 35 }, { pWeight, 52 }, { pSmall, 15 }, { pClick, 15 } } },
            { "Mix: Drum Bus Floor",     { { pSens, 50 }, { pPitch, 50 }, { pDrop, 5 }, { pLength, 180 }, { pLevel, -7 }, { pRoom, 2 }, { pVelocity, 0 }, { pHpf, 40 }, { pLpf, 3000 }, { pMix, 60 }, { pLock, 3 }, { pRetrig, 80 }, { pPunch, 15 }, { pWeight, 51 }, { pHuman, 12 }, { pSmall, 15 } } },
            { "Mix: Trailer Bus Weight", { { pSens, 45 }, { pPitch, 40 }, { pDrop, 8 }, { pLength, 500 }, { pLevel, -4 }, { pRoom, 2.5 }, { pVelocity, 2 }, { pMix, 70 }, { pShape, 1 }, { pLfeSend, -6 }, { pRetrig, 300 }, { pPunch, 20 }, { pWeight, 69 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 }, { pAir, 20 }, { pHardHit, 30 } } },
            { "Mix: Dialogue-Safe Boom", { { pSens, 45 }, { pPitch, 45 }, { pDrop, 6 }, { pLength, 300 }, { pLevel, -4 }, { pRoom, 1 }, { pHpf, 30 }, { pLpf, 1500 }, { pLock, 3 }, { pMix, 70 }, { pRetrig, 250 }, { pWeight, 53 }, { pHuman, 12 }, { pSmall, 15 }, { pAir, 20 }, { pLfeSend, -4 } } },
            { "Mix: Small Speaker Lift", { { pSens, 50 }, { pPitch, 60 }, { pDrop, 4 }, { pLength, 150 }, { pLevel, -5 }, { pRoom, 1 }, { pSmall, 70 }, { pMix, 70 }, { pRetrig, 120 }, { pPunch, 15 }, { pWeight, 48 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 } } },
            { "Mix: LFE From Hits",      { { pSens, 50 }, { pPitch, 42 }, { pDrop, 8 }, { pLength, 300 }, { pLevel, 0 }, { pRoute, 3 }, { pLfeSend, 0 }, { pRoom, 0 }, { pRetrig, 200 }, { pPunch, 10 }, { pWeight, 57 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pSmall, 15 }, { pAir, 20 } } },
            // 1.7.0: whooshes (the thump follows the sound's level: Whoosh Floor is where it starts, Whoosh Top where it is full), creatures and voices
            { "Whoosh: Low Pass-by",     { { pMode, 1 }, { pPitch, 45 }, { pDrop, -12 }, { pAttack, 120 }, { pLength, 350 }, { pSwFloor, -50 }, { pSwTop, -12 }, { pShape, 1 }, { pPreroll, 60 }, { pRoom, 4 }, { pWeight, 60 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pAir, 20 }, { pLfeSend, -4 } } },
            { "Whoosh: Sub Riser",       { { pMode, 1 }, { pPitch, 40 }, { pDrop, -24 }, { pAttack, 400 }, { pLength, 300 }, { pSwFloor, -60 }, { pSwTop, -10 }, { pShape, 4 }, { pDetune, 25 }, { pPreroll, 150 }, { pRoom, 5 }, { pWeight, 59 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pAir, 20 }, { pLfeSend, -4 }, { pSawSpread, 70 } } },
            { "Whoosh: Fist Swing",      { { pMode, 1 }, { pPitch, 70 }, { pDrop, -5 }, { pAttack, 40 }, { pLength, 120 }, { pSwFloor, -45 }, { pSwTop, -15 }, { pPreroll, 30 }, { pLevel, -3 }, { pRoom, 2 }, { pWeight, 44 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 } } },
            { "Whoosh: Car Pass",        { { pMode, 1 }, { pPitch, 38 }, { pDrop, -3 }, { pAttack, 600 }, { pLength, 800 }, { pSwFloor, -55 }, { pSwTop, -15 }, { pShape, 2 }, { pPreroll, 200 }, { pRoom, 4 }, { pWeight, 83 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pAir, 20 }, { pLfeSend, -4 } } },
            { "Whoosh Into Impact",      { { pMode, 2 }, { pPitch, 48 }, { pDrop, -7 }, { pAttack, 150 }, { pLength, 260 }, { pSwFloor, -48 }, { pSwTop, -10 }, { pSens, 50 }, { pRetrig, 400 }, { pPunch, 50 }, { pPreroll, 80 }, { pRoom, 6 }, { pWeight, 56 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 }, { pClick, 15 }, { pHardHit, 30 } } },
            { "Spell Cast Whoosh + Hit", { { pMode, 2 }, { pPitch, 58 }, { pDrop, -12 }, { pAttack, 200 }, { pLength, 400 }, { pSwFloor, -50 }, { pSwTop, -12 }, { pShape, 4 }, { pDetune, 30 }, { pSens, 48 }, { pRetrig, 400 }, { pPunch, 20 }, { pPreroll, 100 }, { pAir, 20 }, { pWeight, 65 }, { pHpf, 50 }, { pLpf, 4000 }, { pHuman, 12 }, { pLfeSend, -4 }, { pSawSpread, 70 } } },
            { "Creature Stomp",          { { pSens, 45 }, { pRetrig, 300 }, { pPitch, 40 }, { pDrop, 10 }, { pLength, 500 }, { pPunch, 30 }, { pHardHit, 50 }, { pHuman, 30 }, { pShape, 1 }, { pRoom, 8 }, { pLfeSend, -3 }, { pWeight, 73 }, { pHpf, 50 }, { pLpf, 4000 }, { pSmall, 15 }, { pClick, 15 }, { pAir, 20 } } },
            { "Creature Roar Weight",    { { pMode, 1 }, { pPitch, 42 }, { pDrop, -5 }, { pAttack, 80 }, { pLength, 300 }, { pSwFloor, -45 }, { pSwTop, -12 }, { pShape, 2 }, { pHpf, 80 }, { pLpf, 3000 }, { pRoom, 4 }, { pWeight, 61 }, { pHuman, 12 }, { pAir, 20 }, { pLfeSend, -4 } } },
            { "Voice: Giant Weight",     { { pMode, 1 }, { pPitch, 50 }, { pDrop, 0 }, { pAttack, 30 }, { pLength, 150 }, { pSwFloor, -50 }, { pSwTop, -12 }, { pHpf, 100 }, { pLpf, 4000 }, { pMix, 80 }, { pRoom, 3 }, { pWeight, 46 }, { pHuman, 12 } } },
            // 1.10: Gate (the quietest hit that triggers)
            { "Voice: Only Loud Hits",   { { pMode, 0 }, { pGate, -32 }, { pPitch, 48 }, { pDrop, -10 }, { pLength, 160 }, { pMix, 70 }, { pWeight, 46 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 }, { pSmall, 15 } } },
            { "Voice: Catch Soft Hits",  { { pMode, 0 }, { pGate, -68 }, { pPitch, 55 }, { pDrop, -8 }, { pLength, 120 }, { pMix, 60 }, { pWeight, 48 }, { pHpf, 50 }, { pLpf, 5000 }, { pHuman, 12 }, { pSmall, 15 } } },
            // 1.13: Bass (Sub 1, Sub 2, Tone, Stabilise, Low-End Swap). Sens 0 and Gate -20 still let a loud, sharp hit trigger a thump, so Level -24 keeps it 24 dB down: only the bass is heard (1.13.3).
            { "Bass: Sub Under Kick",    { { pS1On, 1 }, { pS1Freq, 48 }, { pS1Gain, -4 }, { pS1Att, 8 }, { pS1Dec, 120 }, { pStabAmt, 30 }, { pSens, 0 }, { pGate, -20 }, { pLevel, -24 }, { pRoom, 0 } } },
            { "Bass: Octave Under Bass", { { pS2On, 1 }, { pS2Freq, 90 }, { pS2Gain, -5 }, { pS2Width, 60 }, { pS2Smooth, 30 }, { pStabAmt, 25 }, { pSens, 0 }, { pGate, -20 }, { pLevel, -24 }, { pRoom, 0 } } },
            { "Bass: Fatten Thin Bass",  { { pS1On, 1 }, { pS1Mode, 1 }, { pS1Gain, -6 }, { pS1Att, 15 }, { pS1Dec, 180 }, { pS2On, 1 }, { pS2Gain, -8 }, { pToneAmt, 35 }, { pStabAmt, 40 }, { pSens, 0 }, { pGate, -20 }, { pLevel, -24 }, { pRoom, 0 } } },
            { "Bass: Swap Muddy Lows",   { { pS1On, 1 }, { pS1Mode, 1 }, { pS1Gain, -3 }, { pS2On, 1 }, { pS2Gain, -6 }, { pSwapAmt, 100 }, { pSwapFreq, 90 }, { pStabAmt, 35 }, { pSens, 0 }, { pGate, -20 }, { pLevel, -24 }, { pRoom, 0 } } },
            { "Bass: Tape Warmth",       { { pToneAmt, 55 }, { pToneType, 1 }, { pStabAmt, 30 }, { pSens, 0 }, { pGate, -20 }, { pLevel, -24 }, { pRoom, 0 } } },
            // 1.18.0: Size
            { "Cliff Falls", { { pSize, 90 }, { pTail, 6 }, { pSlowSpeed, 0.3f }, { pSlowLv, 85 }, { pShockLv, 85 }, { pShockMany, 80 }, { pRumbleLv, 65 }, { pRingLv, 35 }, { pUneven, 80 }, { pPitch, 48 }, { pDrop, 9 }, { pLength, 420 }, { pPunch, 20 }, { pSens, 48 }, { pRetrig, 350 }, { pRoom, 4 }, { pLfeSend, -3 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Giant's Fist", { { pSize, 70 }, { pTail, 3.5f }, { pSlowSpeed, 0.28f }, { pSlowTone, 1800 }, { pSlowLv, 80 }, { pShockLv, 20 }, { pRumbleLv, 45 }, { pRingLv, 65 }, { pPitch, 50 }, { pDrop, 14 }, { pLength, 380 }, { pPunch, 45 }, { pHardHit, 40 }, { pSens, 52 }, { pRetrig, 300 }, { pRoom, 5 }, { pLfeSend, -3 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Cannon in a Valley", { { pSize, 88 }, { pTail, 7 }, { pSlowSpeed, 0.35f }, { pSlowLv, 90 }, { pSlowTone, 1000 }, { pShockLv, 45 }, { pShockMany, 30 }, { pRumbleLv, 80 }, { pRingLv, 30 }, { pLate, 60 }, { pWide, 80 }, { pPitch, 45 }, { pDrop, 12 }, { pLength, 500 }, { pPunch, 35 }, { pSens, 45 }, { pRetrig, 450 }, { pRoom, 4 }, { pLfeSend, -2 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Castle Gate", { { pSize, 65 }, { pTail, 3 }, { pSlowSpeed, 0.45f }, { pSlowLv, 90 }, { pSlowTone, 2400 }, { pShockLv, 35 }, { pShockMany, 40 }, { pRumbleLv, 35 }, { pRingLv, 40 }, { pLate, 20 }, { pPitch, 52 }, { pDrop, 7 }, { pLength, 360 }, { pPunch, 25 }, { pSens, 48 }, { pRetrig, 300 }, { pRoom, 4 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Meteor", { { pLevel, -3 }, { pSize, 100 }, { pTail, 8 }, { pSlowSpeed, 0.18f }, { pSlowLv, 90 }, { pSlowTone, 1600 }, { pShockLv, 60 }, { pShockMany, 65 }, { pRumbleLv, 85 }, { pRingLv, 60 }, { pLate, 70 }, { pWide, 90 }, { pPitch, 42 }, { pDrop, 18 }, { pLength, 700 }, { pPunch, 30 }, { pWindup, 900 }, { pWindLv, 80 }, { pWindLo, 45 }, { pWindHi, 1400 }, { pSens, 42 }, { pRetrig, 500 }, { pRoom, 5 }, { pLfeSend, 0 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Titan Step", { { pSize, 62 }, { pTail, 2.4f }, { pSlowSpeed, 0.25f }, { pSlowLv, 70 }, { pSlowTone, 900 }, { pShockLv, 15 }, { pRumbleLv, 60 }, { pRumbleHz, 46 }, { pRingLv, 60 }, { pUneven, 40 }, { pPitch, 44 }, { pDrop, 8 }, { pLength, 420 }, { pPunch, 15 }, { pSens, 50 }, { pRetrig, 350 }, { pHuman, 20 }, { pRoom, 5 }, { pLfeSend, -2 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Hull Breach", { { pLevel, -2 }, { pSize, 80 }, { pTail, 5 }, { pSlowSpeed, 0.4f }, { pSlowLv, 100 }, { pSlowTone, 3200 }, { pShockLv, 65 }, { pShockMany, 45 }, { pRumbleLv, 50 }, { pRumbleHz, 66 }, { pRingLv, 45 }, { pGust, 80 }, { pPitch, 46 }, { pDrop, -6 }, { pAttack, 12 }, { pLength, 520 }, { pShape, 2 }, { pSens, 46 }, { pRetrig, 400 }, { pRoom, 4 }, { pWide, 75 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Falling Tower", { { pSize, 95 }, { pTail, 8 }, { pSlowSpeed, 0.34f }, { pSlowLv, 75 }, { pShockLv, 100 }, { pShockMany, 100 }, { pRumbleLv, 90 }, { pUneven, 90 }, { pRingLv, 20 }, { pLate, 55 }, { pWide, 80 }, { pPitch, 45 }, { pDrop, 8 }, { pLength, 450 }, { pSens, 45 }, { pRetrig, 500 }, { pRoom, 3 }, { pLfeSend, -2 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Thunder Under It", { { pSize, 85 }, { pTail, 7 }, { pSlowLv, 25 }, { pSlowTone, 700 }, { pShockLv, 0 }, { pRumbleLv, 100 }, { pRumbleHz, 58 }, { pUneven, 100 }, { pRingLv, 10 }, { pLate, 90 }, { pWide, 60 }, { pPitch, 50 }, { pDrop, 5 }, { pLength, 300 }, { pLevel, -4 }, { pSens, 45 }, { pRetrig, 500 }, { pRoom, 2 }, { pLfeSend, -3 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Trailer Slam", { { pSize, 78 }, { pTail, 4.5f }, { pSlowSpeed, 0.22f }, { pSlowLv, 70 }, { pSlowTone, 1500 }, { pShockLv, 0 }, { pRumbleLv, 45 }, { pUneven, 30 }, { pRingLv, 90 }, { pLate, 15 }, { pPitch, 55 }, { pDrop, 17 }, { pLength, 600 }, { pPunch, 35 }, { pShape, 1 }, { pSens, 50 }, { pRetrig, 500 }, { pRoom, 6 }, { pSmall, 25 }, { pLfeSend, -1 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Giant Swing", { { pMode, 1 }, { pSize, 85 }, { pWindLv, 80 }, { pWindLo, 55 }, { pWindHi, 600 }, { pPushLv, 80 }, { pSlowLv, 80 }, { pSlowSpeed, 0.35f }, { pGust, 65 }, { pWindFall, 90 }, { pHeldLv, 0 }, { pSwFloor, -42 }, { pSwTop, -12 }, { pRoom, 2 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Staff to Tree Trunk", { { pMode, 1 }, { pSize, 100 }, { pWindLv, 60 }, { pWindLo, 40 }, { pWindHi, 420 }, { pPushLv, 100 }, { pSlowLv, 100 }, { pSlowSpeed, 0.28f }, { pGust, 55 }, { pWindFall, 60 }, { pHeldLv, 0 }, { pSwFloor, -40 }, { pSwTop, -11 }, { pRoom, 2 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Dragon Wing", { { pMode, 1 }, { pLevel, -2 }, { pSize, 95 }, { pWindLv, 75 }, { pWindLo, 38 }, { pWindHi, 380 }, { pPushLv, 100 }, { pSlowLv, 70 }, { pSlowSpeed, 0.3f }, { pGust, 90 }, { pWindFall, 220 }, { pHeldLv, 0 }, { pSwFloor, -44 }, { pSwTop, -14 }, { pRoom, 3 }, { pPreroll, 60 }, { pLfeSend, -3 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Heavy Cloak", { { pMode, 1 }, { pSize, 55 }, { pWindLv, 55 }, { pWindLo, 90 }, { pWindHi, 1100 }, { pPushLv, 50 }, { pSlowLv, 100 }, { pSlowSpeed, 0.5f }, { pGust, 100 }, { pWindFall, 110 }, { pHeldLv, 0 }, { pSwFloor, -46 }, { pSwTop, -14 }, { pRoom, 1 }, { pWide, 80 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Boulder Past", { { pMode, 1 }, { pLevel, -1 }, { pSize, 90 }, { pWindLv, 65 }, { pWindLo, 45 }, { pWindHi, 320 }, { pPushLv, 90 }, { pSlowLv, 90 }, { pSlowSpeed, 0.3f }, { pGust, 40 }, { pWindFall, 350 }, { pHeldLv, 25 }, { pPitch, 40 }, { pDrop, -4 }, { pAttack, 200 }, { pLength, 400 }, { pSwFloor, -46 }, { pSwTop, -12 }, { pRoom, 3 }, { pPreroll, 120 }, { pLfeSend, -3 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Storm Gust", { { pMode, 1 }, { pLevel, -4 }, { pSize, 80 }, { pWindLv, 100 }, { pWindLo, 70 }, { pWindHi, 1600 }, { pPushLv, 45 }, { pSlowLv, 40 }, { pSlowSpeed, 0.5f }, { pGust, 100 }, { pWindFall, 700 }, { pHeldLv, 0 }, { pSwFloor, -50 }, { pSwTop, -14 }, { pRoom, 0 }, { pWide, 90 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Slow Pass", { { pMode, 1 }, { pLevel, -1.5f }, { pSize, 75 }, { pWindLv, 80 }, { pWindLo, 60 }, { pWindHi, 700 }, { pPushLv, 60 }, { pSlowLv, 60 }, { pSlowSpeed, 0.4f }, { pGust, 35 }, { pWindFall, 900 }, { pHeldLv, 15 }, { pPitch, 45 }, { pDrop, -5 }, { pAttack, 400 }, { pLength, 700 }, { pSwFloor, -50 }, { pSwTop, -14 }, { pRoom, 2 }, { pPreroll, 200 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Three Great Swings", { { pMode, 1 }, { pSize, 80 }, { pWindLv, 85 }, { pWindLo, 60 }, { pWindHi, 900 }, { pPushLv, 75 }, { pSlowLv, 85 }, { pSlowSpeed, 0.35f }, { pGust, 60 }, { pWindFall, 45 }, { pHeldLv, 0 }, { pSwFloor, -38 }, { pSwTop, -11 }, { pRoom, 2 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Wind-up and Slam", { { pMode, 0 }, { pSize, 85 }, { pTail, 5 }, { pWindup, 750 }, { pWindLv, 85 }, { pWindLo, 55 }, { pWindHi, 1300 }, { pSlowLv, 80 }, { pSlowSpeed, 0.27f }, { pShockLv, 35 }, { pRumbleLv, 60 }, { pRingLv, 55 }, { pPitch, 48 }, { pDrop, 14 }, { pLength, 480 }, { pPunch, 40 }, { pSens, 48 }, { pRetrig, 500 }, { pRoom, 5 }, { pLfeSend, -2 }, { pHpf, 50 }, { pLpf, 5000 } } },
            { "Breath of Something Large", { { pMode, 1 }, { pLevel, -1 }, { pSize, 90 }, { pWindLv, 70 }, { pWindLo, 80 }, { pWindHi, 480 }, { pPushLv, 55 }, { pSlowLv, 100 }, { pSlowSpeed, 0.4f }, { pGust, 75 }, { pWindFall, 260 }, { pHeldLv, 10 }, { pPitch, 42 }, { pDrop, -3 }, { pAttack, 90 }, { pLength, 260 }, { pSwFloor, -48 }, { pSwTop, -14 }, { pRoom, 2 }, { pHpf, 90 }, { pLpf, 4000 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        if (i == pGDist) return "How far the sound is from the listener, the same on every console: 0 is untouched, 20 is 2 m, 40 is 4 m, 60 is 8 m, 80 is 16 m, 100 is 32 m. Farther is quieter (-2.5 dB a doubling), duller (air takes the top) and has a little more room and echo; a change glides over about half a second.";
        switch (i)
        {
            case pSens:     return "How big a rise counts as a hit. The detector compares a fast follower with a slow one, so there is no fixed threshold in dB: turn it up to catch smaller hits.";
            case pRetrig:   return "The shortest time between two hits. A ring-out or a double hit inside this time gives one thump.";
            case pPitch:    return "The note of the thump, in Hz (after Weight). Snap pulls it to the Scale's nearest note.";
            case pDrop:     return "How far the pitch moves into the note, in semitones. Positive starts above and falls into it (a kick). Negative starts below and rises into it (a whoosh).";
            case pAttack:   return "How long the thump takes to come up. 1 ms is a hit; a few hundred ms is a soft swell for a whoosh.";
            case pLength:   return "How long the thump takes to fade by 60 dB.";
            case pMode:     return "Impact: a thump under every hit. Whoosh: the thump follows the sound's own level, rising in pitch as it gets louder (a pass-by, a riser, a roar); Whoosh Floor and Top set its range. Whoosh + Impact: both, so the end of a whoosh gets its hit.";
            case pShape:    return "The tone of the thump: Sine, Triangle, Soft Square, Pulse (Width and PWM on SOUND) or Super Saw (seven detuned saws). Every shape is held to the low end by Low-End Lock.";
            case pWeight:   return "One dial for size (the graph on SOUND shows it): 50 leaves the settings alone, lower is lighter (higher, shorter), higher is heavier (lower, longer, a bigger drop).";
            case pVelocity: return "How closely the thump follows the hit's loudness: Soft (quiet hits are lifted), Linear (in step with the hit), Hard (loud hits stand out), Fixed (the same every time).";
            case pLevel:    return "The thump's peak against the hit's own peak: at 0 dB a thump as loud as the hit, so a quiet hit gets a quiet thump and a loud hit a loud one (Velocity sets how closely it follows). In Whoosh it is the swell's level.";
            case pRoom:     return "While a thump plays, turns the sound's own lows down by this much so the two do not pile into mud. Scaled by Mix, so Mix 0 leaves the sound alone.";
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
            case pClick:    return "A very short tick on the front of the thump. One of two things Thud makes above the low end (the other is Air). It follows the hit, the Velocity and the Level, like the thump.";
            case pAir:      return "A soft burst of noise in the tail of the thump. Above the low end, like Click, and as loud as the hit asks.";
            case pHuman:    return "Each thump is a little different in pitch and level, the same way every time for the same Seed.";
            case pSeed:     return "Which random draw Humanize and the Super Saw use. The same number gives the same hits.";
            case pAlign:    return "Matches the thump's direction to the first low half-wave of the hit, so the two add instead of cancel.";
            case pRoute:    return "Where the thump goes on a surround track: the front pair, the centre, round the room, or only the LFE.";
            case pLfeSend:  return "How much of the thump goes to the LFE channel (low-passed at 120 Hz).";
            case pListen:   return "Thump Only mutes the sound to hear the thump alone. Detector plays what the detector hears.";
            case pPreroll:  return "Holds the sound back so a Swell can start before the whoosh peaks. Costs this much latency, reported to the host.";
            case pLock:     return "The tone is low-passed at this multiple of the thump's note (never above 400 Hz), so a saw or a pulse is thick and low, never bright. Punch opens it for the first moment of the hit.";
            case pPWidth:   return "The width of the Pulse shape: 50 is a square.";
            case pPwmRate:  return "How fast the Pulse width moves.";
            case pPwmDepth: return "How far the Pulse width moves.";
            case pDetune:   return "How far the outer Super Saw voices are detuned from the centre, in cents.";
            case pSawSpread: return "How wide the Super Saw voices are spread: left and right, or round the room on a surround track.";
            case pHardHit:  return "The harder the hit, the more the thump changes: it falls up to three semitones lower, drops further into its note (up to five semitones more) and gets a saturated edge. Quiet hits stay as they are. 0 turns it off (the sound is then as before). FIRE HARD on the main page always plays the hardest case.";
            case pWetOnly:  return "Solo the wet: you hear only the thump, with none of the original sound. The same as Listen > Thump Only, on a key you can reach at once. Saved with the preset.";
            case pDistance: return "(Not on the window; old sessions keep it. The GAME page's Distance is the one to use.) A far hit: the click and the air go, the thump is shorter, quieter and darker.";
            case pSwell:    return "(Not on the window; a game or Puppeteer can set it.) Sets the whoosh level directly (0 follows the sound).";
            case pPunch:    return "A fast knock on the front: the thump starts up to two octaves higher and falls into its note within about 10 ms, a little louder at the start. The beater of a kick, the crack of a body blow.";
            case pGate:     return "The quietest a hit can be and still trigger, in dB. Raise it to ignore soft footsteps or the tail of a room.";
            case pSwFloor:  return "Whoosh: the level where the thump starts to rise. Below it there is none.";
            case pSwTop:    return "Whoosh: the level where the thump is full and its pitch has risen all the way. Set it near the loudest part of the whoosh.";
            case pS1On:     return "Sub 1: a held low tone under the sound. Its level follows the sound's own lows, so silence stays silent.";
            case pS1Gain:   return "Sub 1's level: at 0 dB about as loud as the sound's own lows.";
            case pS1Freq:   return "Sub 1's note in Hz, when it is Fixed.";
            case pS1Mode:   return "Fixed: Sub 1 stays at Freq. Follow Note: it takes the note heard around Sub 2's Freq, moved by octaves to between 30 and 80 Hz.";
            case pS1Att:    return "How fast Sub 1 comes up when the lows get louder.";
            case pS1Dec:    return "How fast Sub 1 falls when the lows stop.";
            case pS2On:     return "Sub 2: a low tone one octave under the note it hears around its Freq.";
            case pS2Gain:   return "Sub 2's level: at 0 dB about as loud as the note it hears.";
            case pS2Freq:   return "The middle of the range where Sub 2 listens for a note.";
            case pS2Width:  return "How wide that range is: a third of an octave each side at 0, an octave and a half at 100.";
            case pS2Smooth: return "How slowly Sub 2 glides to a new note: up to 200 ms.";
            case pS2Inv:    return "Turns Sub 2's polarity over. Try it when the sub makes the lows thinner.";
            case pToneAmt:  return "Saturates the sound's lows and the added bass together, so they can be heard on small speakers. Only what the saturation changes is added.";
            case pToneType: return "Tube bends one side of the wave more than the other: warmer, with the octave in it. Tape bends both the same: firmer.";
            case pStabAmt:  return "Evens out the low end under 150 Hz: loud notes come down, and part of that is given back as level.";
            case pSwapAmt:  return "Takes the sound's own lows out so the added bass can stand in for them.";
            case pSwapFreq: return "Low-End Swap takes out what is below this.";
            case pBassSolo: return "Plays only what one part of the bass adds, without the sound or the thumps. It needs at least one part switched on.";
            case pSize:     return "From a kick to something colossal. At 0 Thud is only its thump. Turned up, it brings in the layers under Slow, Rumble, Shocks and Ring (Wind and Push on a whoosh), slows and lowers them and lets them last; their dials say what they are at 100.";
            case pTail:     return "How long the big layers take to die away at Size 100. A lower Size shortens it.";
            case pBigOver:  return "Only hits with a peak over this get the big layers. Quieter ones keep the plain thump. Raise it when small sounds between the hits set off a long rumble.";
            case pWindup:   return "Wind that rises into each hit, starting this long before it. The sound is held back by the same time, reported to the host, so it lines up on playback but not when you play live. It needs Size above 0, and Whoosh alone does not use it.";
            case pSlowLv:   return "The sound's own hit, played at a fraction of its speed: a pebble becomes a boulder and is still your recording. On a whoosh, its own air, lower.";
            case pSlowSpeed: return "How slow. 0.5x is an octave down and twice as long, 0.25x is two octaves and four times.";
            case pSlowTone: return "How bright the slowed sound opens. It closes as it dies away.";
            case pLate:     return "How long after the hit the big layers start. The bigger the thing, the later its weight arrives.";
            case pWide:     return "How far apart the left and right of the slowed sound and the shocks are.";
            case pRumbleLv: return "Ground noise under the hit, swelling in uneven waves.";
            case pRumbleHz: return "Where the rumble sits. Under 45 Hz needs a subwoofer.";
            case pUneven:   return "How much the rumble comes and goes. At 0 it is an even roar.";
            case pShockLv:  return "Smaller blows after the first: the hit itself again, slower and duller by chance, thinning out. They start above Size 30.";
            case pShockMany: return "How many shocks there are.";
            case pRingLv:   return "The thump's note hangs on, sinking up to an octave below Pitch and never quite steady.";
            case pWindLv:   return "Torn air made for the whoosh, different on each side. It gets louder and brighter as your sound blows harder (between Whoosh Floor and Top). Wind-up uses it too.";
            case pWindLo:   return "The wind's colour when the whoosh is quiet.";
            case pWindHi:   return "The wind's colour when the whoosh is at its hardest.";
            case pGust:     return "How much the wind tears and flutters.";
            case pWindFall: return "How fast the wind dies when the whoosh does. Short keeps separate swings apart.";
            case pPushLv:   return "The shove of air under a big swing: low, soft and moving, with no note.";
            case pHeldLv:   return "The low note that follows the whoosh (Pitch, Drop and Shape), as Thud did it before Size.";
            default:        return "";
        }
    }
    // The preset menu's groups, one letter per preset above, in order: '-' at the top (Init), H Huge impacts, W Whooshes (1.18.0), M Music, P Post and mix, G Game and design
    // (SkPresetMenu.h). Add a letter when a preset is added: a string of the wrong length leaves the menu flat.
    inline const char* presetGroups() { return "-GGGGGGGGGGGGGGGGGGGGGMMMMPPGGGMMGGGGGGGGGMGGG" "MMMMMMMMPPPPPP" "GGGGGGGGG" "GG" "MMMPP" "HHHHHHHHHH" "WWWWWWWWWW"; }
    inline const char* presetGroupTitle (int n) { static const char* const t[] = { "H HUGE IMPACTS", "W WHOOSHES" }; return n >= 0 && n < 2 ? t[n] : nullptr; }
}
