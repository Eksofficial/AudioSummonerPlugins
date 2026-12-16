#pragma once

// Reaver parameter table and presets. An effect only: it never makes a sound of its own.

#include "SkParams.h"
#include <vector>

namespace rvr
{
    enum ParamIndex
    {
        pSwing, pTrigger, pPos, pTime, pSync, pDiv, pRest, pSens, pHold,
        pN0x, pN0y, pN1x, pN1y, pN2x, pN2y, pN3x, pN3y,       // the four path nodes, metres (you stand at 0, 0; up is ahead)
        pDoppler, pKinetic, pWeight, pEdge, pWhip, pSweep,
        pSuck, pGap, pDepth,
        pMix, pOutput,
        pMomentum, pWindow, pFatigue, pAlternate,   // 1.7.0: a fight builds up, and tires
        pCeiling,                                   // 1.10.1 (last in the table): the limiter that keeps the middle of the swing from clipping
        pPathMode,                                  // 2.0.0: Weapon (each swing has its own path) or Custom (the four nodes you drag)
        kNumParams
    };

    enum Command { cmdFire = 0 };
    enum Swing { sCleaver = 0, sRapier, sPolearm, sFlail, sRiser, sHammer, sWhip, sThrust, sWhirl, sScythe, kNumSwings };   // 1.10.0: five more
    enum Trigger { tLoop = 0, tFire = 1, tManual = 2 };   // 1.10.0: Manual replaces Scrub (a swing only starts when you press SWING NOW)

    inline const char* const kSwingNames[kNumSwings] = { "Cleaver", "Rapier", "Polearm", "Flail", "Riser", "Hammer", "Whip", "Thrust", "Whirl", "Scythe" };
    inline const char* const kPathModeNames[2] = { "Weapon", "Custom" };
    // 2.0.0: each weapon moves along a path of its own (metres; you stand at 0, 0, up is ahead): four nodes of a cubic Bezier, x then y
    inline constexpr float kWeaponPath[kNumSwings][8] = {
        { -2.6f, -1.2f, -2.2f,  1.6f,  0.4f,  2.6f,  2.2f,  0.9f },   // Cleaver: a diagonal chop from behind your left shoulder to the front right
        { -1.0f,  0.9f, -0.3f,  1.3f,  0.4f,  1.7f,  1.2f,  2.1f },   // Rapier: a small, quick, nearly straight slash
        { -4.0f,  0.4f, -3.2f,  3.4f,  3.2f,  3.4f,  4.0f,  0.4f },   // Polearm: a huge, wide, high sweep
        { -1.5f,  0.5f, -1.0f,  1.5f,  1.0f,  1.5f,  1.5f,  0.5f },   // Flail (orbits: only the size is used)
        {  0.6f, -2.0f,  0.3f,  0.4f, -0.1f,  2.4f,  0.0f,  4.0f },   // Riser: from below and behind straight up and out in front
        {  0.3f, -1.6f,  0.4f,  0.8f, -0.2f,  2.6f,  0.0f,  1.8f },   // Hammer: overhead, a long straight drop with a short rebound
        { -3.0f,  0.5f, -1.0f,  3.2f,  1.0f, -0.8f,  3.0f,  2.6f },   // Whip: an S that cracks at the end
        {  0.0f, -0.6f,  0.0f,  0.9f,  0.0f,  2.2f,  0.0f,  3.6f },   // Thrust: a straight line ahead
        { -1.5f,  0.5f, -1.0f,  1.5f,  1.0f,  1.5f,  1.5f,  0.5f },   // Whirl (orbits)
        {  3.2f,  0.9f,  2.4f,  3.0f, -2.4f,  3.0f, -3.2f,  0.9f },   // Scythe: a low, wide reap from right to left
    };
    inline bool isOrbit (int swing) { return swing == sFlail || swing == sWhirl; }   // swings that circle you instead of following the path
    inline const char* const kAltNames[3] = { "Off", "Left-Right", "Random" };
    inline const char* const kTriggerNames[3] = { "Loop", "On Hit", "Manual" };
    inline const char* const kDivNames[6] = { "1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars" };
    inline constexpr double kDivBeats[6] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("swing",   "Swing",          kSwingNames, 0),
        sk::choice ("trigger", "Trigger",        kTriggerNames, 0),
        sk::cont ("pos",       "Start Offset",   0.0f, 100.0f, 0.1f, 0.0f, 1, "%"),
        sk::cont ("time",      "Swing Time",     80.0f, 4000.0f, 1.0f, 700.0f, 0, "ms", 600.0f),
        sk::toggle ("sync",    "Tempo Sync", false),
        sk::choice ("div",     "Note Length",    kDivNames, 2),
        sk::cont ("rest",      "Rest",           0.0f, 3000.0f, 1.0f, 300.0f, 0, "ms", 500.0f),
        sk::cont ("sens",      "Sensitivity",    0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont ("hold",      "Holdoff",        20.0f, 1500.0f, 1.0f, 250.0f, 0, "ms", 300.0f),
        sk::cont ("n0x",       "Start X",       -4.0f, 4.0f, 0.01f, -3.5f, 2, "m"),
        sk::cont ("n0y",       "Start Y",       -4.0f, 4.0f, 0.01f, -1.2f, 2, "m"),
        sk::cont ("n1x",       "Bend 1 X",      -4.0f, 4.0f, 0.01f, -1.5f, 2, "m"),
        sk::cont ("n1y",       "Bend 1 Y",      -4.0f, 4.0f, 0.01f, 1.8f, 2, "m"),
        sk::cont ("n2x",       "Bend 2 X",      -4.0f, 4.0f, 0.01f, 1.5f, 2, "m"),
        sk::cont ("n2y",       "Bend 2 Y",      -4.0f, 4.0f, 0.01f, 1.8f, 2, "m"),
        sk::cont ("n3x",       "End X",         -4.0f, 4.0f, 0.01f, 3.5f, 2, "m"),
        sk::cont ("n3y",       "End Y",         -4.0f, 4.0f, 0.01f, -1.2f, 2, "m"),
        sk::cont ("doppler",   "Doppler",        0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("kinetic",   "Kinetic",        0.0f, 100.0f, 1.0f, 75.0f, 0, "%"),
        sk::cont ("weight",    "Weight",         0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("edge",      "Edge",           0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("whip",      "Whip",           0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("sweep",     "Sweep",          0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("suck",      "Suction",        0.0f, 1500.0f, 1.0f, 0.0f, 0, "ms", 400.0f),
        sk::cont ("gap",       "Gap",            0.0f, 60.0f, 0.5f, 0.0f, 1, "ms"),
        sk::cont ("depth",     "Gap Depth",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("mix",       "Mix",            0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("output",    "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("momentum",  "Momentum",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("window",    "Combo Window",   0.5f, 6.0f, 0.1f, 2.0f, 1, "s"),
        sk::cont ("fatigue",   "Fatigue",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("alt",     "Alternate",      kAltNames, 0),
        sk::cont ("ceiling",   "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("pathMode", "Path",          kPathModeNames, 0),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Heavy Cleaver",    {} },
            { "Slow Cleave",      { { pTime, 1600 }, { pWeight, 80 }, { pDoppler, 80 }, { pEdge, 60 }, { pKinetic, 80 }, { pWhip, 30 }, { pSweep, 40 }, { pRest, 480 } } },
            { "Swift Rapier",     { { pSwing, sRapier }, { pTime, 380 }, { pEdge, 85 }, { pWhip, 65 }, { pWeight, 20 }, { pDoppler, 90 }, { pKinetic, 90 }, { pSweep, 50 }, { pRest, 110 } } },
            { "Whip Crack",       { { pSwing, sRapier }, { pTime, 220 }, { pEdge, 100 }, { pWhip, 100 }, { pSweep, 55 }, { pWeight, 10 }, { pDoppler, 95 }, { pKinetic, 95 }, { pRest, 70 } } },
            { "Polearm Spin",     { { pSwing, sPolearm }, { pTime, 1100 }, { pDoppler, 85 }, { pWeight, 50 }, { pEdge, 50 }, { pKinetic, 75 }, { pWhip, 25 }, { pSweep, 35 }, { pRest, 330 } } },
            { "Flail Orbit",      { { pSwing, sFlail }, { pTime, 1800 }, { pDoppler, 90 }, { pWeight, 65 }, { pEdge, 45 }, { pKinetic, 75 }, { pWhip, 20 }, { pSweep, 35 }, { pRest, 540 } } },
            { "Strike With Suction", { { pSwing, sRiser }, { pTrigger, tFire }, { pTime, 900 }, { pSuck, 600 }, { pGap, 30 }, { pDepth, 100 }, { pWeight, 40 }, { pEdge, 40 }, { pDoppler, 80 }, { pKinetic, 70 }, { pWhip, 20 }, { pSweep, 30 }, { pSens, 55 }, { pHold, 450 }, { pAlternate, 1 }, { pMomentum, 25 } } },
            { "Slash On Hit",     { { pTrigger, tFire }, { pTime, 450 }, { pEdge, 75 }, { pWeight, 60 }, { pDoppler, 90 }, { pKinetic, 85 }, { pWhip, 40 }, { pSweep, 45 }, { pSuck, 140 }, { pGap, 20 }, { pSens, 55 }, { pHold, 220 }, { pAlternate, 1 }, { pMomentum, 25 } } },
            { "Big Swing, Clean Gap", { { pTrigger, tFire }, { pTime, 1200 }, { pSuck, 350 }, { pGap, 40 }, { pWeight, 80 }, { pEdge, 60 }, { pDoppler, 70 }, { pKinetic, 80 }, { pWhip, 30 }, { pSweep, 40 }, { pSens, 55 }, { pHold, 600 }, { pAlternate, 1 }, { pMomentum, 25 } } },
            { "Blade Loop 1/4",   { { pSync, 1 }, { pDiv, 2 }, { pRest, 250 }, { pWeight, 60 }, { pEdge, 60 }, { pDoppler, 80 }, { pKinetic, 80 }, { pWhip, 30 }, { pSweep, 40 } } },
            { "Fan Loop 1/8",     { { pSwing, sRapier }, { pSync, 1 }, { pDiv, 1 }, { pRest, 120 }, { pWeight, 25 }, { pEdge, 80 }, { pDoppler, 80 }, { pKinetic, 85 }, { pWhip, 40 }, { pSweep, 45 } } },
            { "Manual Pad",       { { pTrigger, tManual }, { pKinetic, 100 }, { pWeight, 60 }, { pEdge, 60 }, { pDoppler, 80 }, { pWhip, 30 }, { pSweep, 40 } } },
            { "Subtle Air",       { { pDoppler, 40 }, { pKinetic, 50 }, { pWeight, 25 }, { pEdge, 35 }, { pWhip, 15 }, { pSweep, 15 }, { pMix, 70 }, { pRest, 210 } } },
            { "Combo Chain",      { { pTrigger, tFire }, { pTime, 520 }, { pMomentum, 80 }, { pWindow, 2.0f }, { pAlternate, 1 }, { pWeight, 60 }, { pEdge, 60 }, { pDoppler, 85 }, { pKinetic, 80 }, { pWhip, 30 }, { pSweep, 40 }, { pSuck, 160 }, { pGap, 20 }, { pSens, 55 }, { pHold, 260 } } },
            { "Desperate Flurry", { { pTrigger, tFire }, { pTime, 420 }, { pMomentum, 40 }, { pFatigue, 80 }, { pAlternate, 2 }, { pWindow, 3.0f }, { pWeight, 60 }, { pEdge, 60 }, { pDoppler, 90 }, { pKinetic, 80 }, { pWhip, 30 }, { pSweep, 40 }, { pSuck, 130 }, { pGap, 20 }, { pSens, 55 }, { pHold, 210 } } },
            { "Wide Pass",        { { pPathMode, 1 }, { pN0x, -4 }, { pN0y, 0.5f }, { pN1x, -2 }, { pN1y, 2.2f }, { pN2x, 2 }, { pN2y, 2.2f }, { pN3x, 4 }, { pN3y, 0.5f }, { pTime, 1000 }, { pWeight, 60 }, { pEdge, 60 }, { pDoppler, 75 }, { pKinetic, 80 }, { pWhip, 30 }, { pSweep, 40 }, { pRest, 300 } } },
            // ---- 1.10.0: the new swings and more starting points
            { "Hammer Slam",      { { pSwing, sHammer }, { pTrigger, tFire }, { pTime, 1100 }, { pSuck, 280 }, { pGap, 30 }, { pDepth, 100 }, { pWeight, 90 }, { pDoppler, 80 }, { pEdge, 40 }, { pKinetic, 70 }, { pWhip, 20 }, { pSweep, 30 }, { pSens, 55 }, { pHold, 550 }, { pAlternate, 1 }, { pMomentum, 25 } } },
            { "Maul Overhead",    { { pSwing, sHammer }, { pTime, 1500 }, { pRest, 500 }, { pWeight, 100 }, { pEdge, 40 }, { pKinetic, 90 }, { pDoppler, 60 }, { pWhip, 20 }, { pSweep, 30 } } },
            { "Siege Hammer On Hit", { { pSwing, sHammer }, { pTrigger, tFire }, { pTime, 1800 }, { pSuck, 500 }, { pGap, 45 }, { pWeight, 100 }, { pMomentum, 40 }, { pEdge, 40 }, { pDoppler, 55 }, { pKinetic, 70 }, { pWhip, 20 }, { pSweep, 30 }, { pSens, 55 }, { pHold, 900 }, { pAlternate, 1 } } },
            { "Bullwhip Crack",   { { pSwing, sWhip }, { pTrigger, tFire }, { pTime, 600 }, { pEdge, 100 }, { pWhip, 100 }, { pSweep, 70 }, { pWeight, 5 }, { pGap, 15 }, { pDoppler, 85 }, { pKinetic, 95 }, { pSuck, 180 }, { pSens, 55 }, { pHold, 300 }, { pAlternate, 1 }, { pMomentum, 25 } } },
            { "Lash Loop",        { { pSwing, sWhip }, { pTime, 700 }, { pRest, 400 }, { pEdge, 90 }, { pWhip, 90 }, { pWeight, 10 }, { pDoppler, 80 }, { pKinetic, 90 }, { pSweep, 50 } } },
            { "Spear Thrust",     { { pSwing, sThrust }, { pTrigger, tFire }, { pTime, 380 }, { pDoppler, 85 }, { pEdge, 70 }, { pWeight, 40 }, { pSuck, 120 }, { pKinetic, 85 }, { pWhip, 35 }, { pSweep, 45 }, { pGap, 20 }, { pSens, 55 }, { pHold, 190 }, { pAlternate, 1 }, { pMomentum, 25 } } },
            { "Fast Jab",         { { pSwing, sThrust }, { pTrigger, tFire }, { pTime, 200 }, { pEdge, 80 }, { pWeight, 15 }, { pMomentum, 60 }, { pWindow, 1.5f }, { pDoppler, 95 }, { pKinetic, 85 }, { pWhip, 40 }, { pSweep, 45 }, { pSuck, 60 }, { pGap, 20 }, { pSens, 55 }, { pHold, 100 }, { pAlternate, 1 } } },
            { "Dagger Stab",      { { pSwing, sThrust }, { pTrigger, tFire }, { pTime, 260 }, { pEdge, 60 }, { pWeight, 25 }, { pDoppler, 40 }, { pGap, 20 }, { pKinetic, 80 }, { pWhip, 30 }, { pSweep, 40 }, { pSuck, 80 }, { pSens, 55 }, { pHold, 130 }, { pAlternate, 1 }, { pMomentum, 25 } } },
            { "Whirlwind",        { { pSwing, sWhirl }, { pTime, 1600 }, { pRest, 200 }, { pDoppler, 90 }, { pKinetic, 90 }, { pEdge, 70 }, { pSweep, 50 }, { pWeight, 30 }, { pWhip, 35 } } },
            { "Spinning Blades",  { { pSwing, sWhirl }, { pTime, 900 }, { pRest, 100 }, { pEdge, 90 }, { pWhip, 60 }, { pWeight, 20 }, { pDoppler, 80 }, { pKinetic, 90 }, { pSweep, 50 } } },
            { "Staff Twirl",      { { pSwing, sWhirl }, { pTime, 1300 }, { pDoppler, 60 }, { pWeight, 30 }, { pEdge, 35 }, { pKinetic, 60 }, { pWhip, 20 }, { pSweep, 30 }, { pRest, 390 } } },
            { "Scythe Reap",      { { pSwing, sScythe }, { pTime, 1400 }, { pRest, 350 }, { pWeight, 70 }, { pDoppler, 80 }, { pEdge, 60 }, { pKinetic, 80 }, { pWhip, 30 }, { pSweep, 40 } } },
            { "Slow Reaper",      { { pSwing, sScythe }, { pTime, 2600 }, { pRest, 900 }, { pWeight, 90 }, { pEdge, 30 }, { pDoppler, 90 }, { pMix, 85 }, { pKinetic, 65 }, { pWhip, 15 }, { pSweep, 25 } } },
            { "Cloak Swish",      { { pSwing, sScythe }, { pTrigger, tFire }, { pTime, 700 }, { pWeight, 10 }, { pEdge, 20 }, { pKinetic, 60 }, { pDoppler, 40 }, { pMix, 75 }, { pWhip, 10 }, { pSweep, 25 }, { pSuck, 210 }, { pGap, 20 }, { pSens, 55 }, { pHold, 350 }, { pAlternate, 1 }, { pMomentum, 25 } } },
            { "Arrow Fly-By",     { { pPathMode, 1 }, { pSwing, sThrust }, { pTrigger, tFire }, { pTime, 500 }, { pN0x, -4 }, { pN0y, -3.5f }, { pN1x, -1 }, { pN1y, -1 }, { pN2x, 1 }, { pN2y, 1 }, { pN3x, 4 }, { pN3y, 3.5f }, { pDoppler, 100 }, { pEdge, 85 }, { pWeight, 10 }, { pKinetic, 90 }, { pWhip, 40 }, { pSweep, 50 }, { pSuck, 150 }, { pGap, 20 }, { pSens, 55 }, { pHold, 250 }, { pAlternate, 1 }, { pMomentum, 25 } } },
            { "Bat Swing",        { { pSwing, sCleaver }, { pTrigger, tFire }, { pTime, 550 }, { pWeight, 60 }, { pEdge, 70 }, { pDoppler, 70 }, { pKinetic, 85 }, { pWhip, 35 }, { pSweep, 45 }, { pSuck, 160 }, { pGap, 20 }, { pSens, 55 }, { pHold, 280 }, { pAlternate, 1 }, { pMomentum, 25 } } },
            { "Kick Whoosh",      { { pSwing, sRiser }, { pTrigger, tFire }, { pTime, 420 }, { pWeight, 55 }, { pEdge, 50 }, { pSuck, 180 }, { pDoppler, 90 }, { pKinetic, 75 }, { pWhip, 25 }, { pSweep, 35 }, { pGap, 20 }, { pSens, 55 }, { pHold, 210 }, { pAlternate, 1 }, { pMomentum, 25 } } },
            { "Wing Flap",        { { pSwing, sScythe }, { pTime, 900 }, { pRest, 150 }, { pWeight, 20 }, { pEdge, 25 }, { pKinetic, 50 }, { pDoppler, 50 }, { pMix, 80 }, { pWhip, 10 }, { pSweep, 25 } } },
            { "Sword Combo Four", { { pSwing, sCleaver }, { pTrigger, tFire }, { pTime, 480 }, { pMomentum, 70 }, { pWindow, 2.0f }, { pAlternate, 1 }, { pEdge, 80 }, { pWeight, 60 }, { pDoppler, 90 }, { pKinetic, 85 }, { pWhip, 40 }, { pSweep, 45 }, { pSuck, 140 }, { pGap, 20 }, { pSens, 55 }, { pHold, 240 } } },
            { "Heavy Combo",      { { pSwing, sHammer }, { pTrigger, tFire }, { pTime, 1000 }, { pMomentum, 50 }, { pWindow, 2.5f }, { pAlternate, 1 }, { pFatigue, 40 }, { pWeight, 90 }, { pEdge, 40 }, { pDoppler, 75 }, { pKinetic, 70 }, { pWhip, 20 }, { pSweep, 30 }, { pSuck, 300 }, { pGap, 20 }, { pSens, 55 }, { pHold, 500 } } },
            { "Synced Whip 1/8",  { { pSwing, sWhip }, { pSync, 1 }, { pDiv, 1 }, { pRest, 80 }, { pEdge, 90 }, { pWhip, 80 }, { pWeight, 10 }, { pDoppler, 80 }, { pKinetic, 90 }, { pSweep, 50 } } },
            { "Synced Hammer 1 Bar", { { pSwing, sHammer }, { pSync, 1 }, { pDiv, 4 }, { pRest, 200 }, { pWeight, 90 }, { pEdge, 40 }, { pDoppler, 80 }, { pKinetic, 70 }, { pWhip, 20 }, { pSweep, 30 } } },
            { "Synced Whirl 2 Bars", { { pSwing, sWhirl }, { pSync, 1 }, { pDiv, 5 }, { pRest, 0 }, { pKinetic, 80 }, { pWeight, 30 }, { pEdge, 60 }, { pDoppler, 80 }, { pWhip, 30 }, { pSweep, 40 } } },
            { "Offset Start",     { { pTrigger, tManual }, { pPos, 40 }, { pTime, 800 }, { pEdge, 70 }, { pWeight, 60 }, { pDoppler, 80 }, { pKinetic, 85 }, { pWhip, 35 }, { pSweep, 45 } } },
            // 2.1: Sensitivity and Holdoff for Fire-on-hit
            { "Touchy, Quick Swings", { { pTrigger, tFire }, { pSens, 80 }, { pHold, 80 }, { pKinetic, 70 }, { pWeight, 60 }, { pEdge, 60 }, { pDoppler, 80 }, { pWhip, 30 }, { pSweep, 40 }, { pSuck, 210 }, { pGap, 20 }, { pAlternate, 1 }, { pMomentum, 25 } } },
            { "Heavy Hits Only",      { { pTrigger, tFire }, { pSens, 25 }, { pHold, 700 }, { pKinetic, 100 }, { pWeight, 60 }, { pEdge, 60 }, { pDoppler, 80 }, { pWhip, 30 }, { pSweep, 40 }, { pSuck, 210 }, { pGap, 20 }, { pAlternate, 1 }, { pMomentum, 25 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pSwing:   return "How the swing moves along its path. Cleaver: slow wind-up, a violent snap at the end, a dragged tail. Rapier: a tight, razor-sharp whip. Polearm: two passes by you, forward and back. Flail: it spins round you, faster and faster. Riser: it gathers speed toward the hit. Hammer: a slow lift, then a fast overhead drop that stops dead. Whip: a long wind-up, then a flick at the end. Thrust: fast out, easing to the target. Whirl: circles you two and a half times, faster than the Flail. Scythe: a smooth, wide, even arc.";
            case pTrigger: return "Loop: swings over and over (with a Rest between). On Hit: your sound starts a swing when it gets loud, and the swing plays once. Manual: a swing starts only when you press SWING NOW (or the Reaver command is sent), and plays once.";
            case pPos:     return "Where on the path every swing starts, 0 to 100 %. 0 starts at the first node; 50 starts halfway along and swings the rest of the way in the same Swing Time.";
            case pTime:    return "How long one swing lasts. Not used while Tempo Sync is on: Note Length sets the length then.";
            case pSync:    return "Loop and On Hit swing lengths follow the host tempo (Note Length), and Loop locks to the song position.";
            case pDiv:     return "Only used with Tempo Sync on: how long one swing cycle is, in note lengths of the host tempo. With Tempo Sync off it does nothing (Swing Time sets the length).";
            case pRest:    return "Loop: silence after each swing, before the next one starts.";
            case pSens:    return "On Hit: how loud (against the sound's recent level) it must get to start a swing.";
            case pHold:    return "On Hit: after a swing starts, how long to ignore more hits.";
            case pPathMode: return "Weapon: every swing follows its own path (a cleaver chops across you, a spear goes straight ahead, a whip snakes, a scythe reaps low). Custom: the four points you drag on the circle (dragging a point switches to Custom, starting from the weapon's own path).";
            case pN0x: case pN0y: return "The first point of the path, in metres. You stand at 0, 0 and up is ahead of you. Drag the points on the circle.";
            case pN1x: case pN1y: case pN2x: case pN2y: return "A bend of the path (a curve, not a corner). Drag it on the circle.";
            case pN3x: case pN3y: return "The last point of the path: where the swing ends. In a swing with Suction or Gap, this is the moment of the hit.";
            case pDoppler: return "How much of the true pitch bend you hear as the sound rushes past: a swing toward you goes up, away goes down.";
            case pKinetic: return "How much loudness follows speed: at 100 % the swing is loudest when it is fastest and fades at either end.";
            case pWeight:  return "Low end that swells as the swing comes close: the push of air from something heavy.";
            case pEdge:    return "High end that opens as the swing speeds up: the cutting edge.";
            case pWhip:    return "A short chirp (the highs smeared in time) that grows with speed: the crack of a whip or a thin blade.";
            case pSweep:   return "A bright band that sweeps up the spectrum with the speed: the 'whoosh' vowel.";
            case pSuck:    return "The last stretch before the hit: the sound swells and brightens as if the air is pulled in. 0 = off.";
            case pGap:     return "A short hole in the sound right before the hit, so a hit sound on another track lands clean.";
            case pDepth:   return "How deep the gap is.";
            case pMomentum: return "A combo builds: every swing that follows another within the Combo Window is a little faster, heavier (more low end) and sharper than the last, up to the fifth. 0 = every swing is the same.";
            case pWindow:   return "How long after one swing starts the next still counts as part of the combo. A longer pause starts again from the first swing.";
            case pFatigue:  return "Swinging a lot tires the arm: swings come slower, duller and a little softer, and the Gap lasts longer. It builds with how often you swing and fades in a few seconds of rest. 0 = never tires.";
            case pCeiling: return "A true-peak limiter on the output (1.5 ms look-ahead), so the loud middle of a swing, where the sound is closest and Weight and the Suction swell stack up, cannot clip. -1 dB by default; 0 is the top.";
            case pAlternate: return "Left-Right: every other swing runs the path mirrored, as a back-hand does. Random: each swing picks a side by chance (the same every time you press play).";
            case pMix:     return "Original sound against the swing. At 100 % you hear only the swing, so between swings (On Hit, Loop's rest) it is silent.";
            case pOutput:  return "Output level.";
            default:       return "";
        }
    }
}
