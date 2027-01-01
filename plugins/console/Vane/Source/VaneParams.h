#pragma once

// Vane parameter table and presets: a surround filter. One of Conflagration's Filters (OTA, Ladder, Comb, Formant; LP, HP, BP, Notch) on every channel
// of the track, each with its own cutoff: set by hand for each speaker, by Front/Back and Left/Right, or by Orbit (a bright spot that travels round the room).

#include "SkParams.h"
#include <vector>

namespace vne
{
    inline const char* const kKindNames[4] = { "OTA", "Ladder", "Comb", "Formant" };
    inline const char* const kModeNames[4] = { "LP", "HP", "BP", "Notch" };
    inline const char* const kDivNames[4]  = { "1 Bar", "2 Bars", "4 Bars", "8 Bars" };
    inline constexpr double kDivBeats[4]   = { 4.0, 8.0, 16.0, 32.0 };
    inline const char* const kPathNames[4] = { "Circle", "Figure 8", "Ping-pong", "Random" };
    inline const char* const kWhoNames[3]  = { "All", "Rear Only", "Front Only" };
    inline const char* const kPassNames[3]   = { "Pass", "Sweep", "Fly-by" };
    inline const char* const kLayoutNames[3] = { "Stereo", "5.1", "7.1" };
    inline const char* const kSpeaker[8]   = { "Left", "Right", "Centre", "LFE", "Surr L", "Surr R", "Rear L", "Rear R" };

    enum ParamIndex
    {
        pKind, pMode, pCut, pReso, pDrive, pPhase,
        pFrontBack, pLeftRight, pOrbit, pRate, pSync, pDiv, pLfe,
        pS0, pS1, pS2, pS3, pS4, pS5, pS6, pS7,
        pMix, pOutput, pCeiling,
        pPath, pPhaseSpread, pSmooth, pResoFB, pLinkPairs, pLfeFollow, pLfeMute,       // page 2
        pFolAmt, pFolAtk, pFolRel, pFolWho,
        pSolo0, pSolo1, pSolo2, pSolo3, pSolo4, pSolo5, pSolo6, pSolo7,
        pStereo,                                                                         // Stereo First
        pPreview, pPassKind, pTurns, pPassLayout, pPassBin,                              // headphone preview and the pass export
        pOcc, pOccSide, pOccWidth, pOccLeak,                                             // page 3: Occlusion
        pFly, pFlyAuto, pFlyTime, pFlyPos, pFlyAxis, pFlyReach, pFlyDist, pFlyDopp,      // page 3: Fly-by
        pOrbHold, pOrbAngle,                                                             // the Orbit by hand
        pGDist, pFlyLoop,                                                           // the game Distance; 1.17.0: the flight loops, shared by every console (SkDistance.h)
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("kind",      "Filter",        kKindNames, 0),
        sk::choice ("mode",      "Mode",          kModeNames, 0),
        sk::cont   ("cut",       "Cutoff",        80.0f, 20000.0f, 1.0f, 1200.0f, 0, "Hz", 1000.0f),
        sk::cont   ("reso",      "Reso",          0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("drive",     "Drive",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("phase",     "Phase",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("frontback", "Front / Back",  -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("leftright", "Left / Right",  -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("orbit",     "Orbit",         0.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("rate",      "Orbit Rate",    1.0f, 240.0f, 0.5f, 12.0f, 1, "rpm", 30.0f),
        sk::toggle ("sync",      "Orbit Sync",    false),
        sk::choice ("div",       "One Turn",      kDivNames, 2),
        sk::toggle ("lfeOn",       "Filter the LFE", false),
        sk::cont   ("s0",        "Left",          -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("s1",        "Right",         -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("s2",        "Centre",        -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("s3",        "LFE",           -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("s4",        "Surround L",    -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("s5",        "Surround R",    -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("s6",        "Rear L",        -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("s7",        "Rear R",        -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("mix",       "Mix",           0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",    "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",   "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("path",      "Orbit Path",    kPathNames, 0),
        sk::cont   ("phasespread", "Phase Spread", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("smooth",    "Smooth",        1.0f, 400.0f, 1.0f, 6.0f, 0, "ms", 30.0f),
        sk::cont   ("resofb",    "Reso Front / Back", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("linkpairs", "Link Pairs",    false),
        sk::toggle ("lfefollow", "LFE Follows",   false),
        sk::toggle ("lfemute",   "Mute the LFE",  false),
        sk::cont   ("folamt",    "Follow Amount", -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("folatk",    "Follow Attack", 1.0f, 500.0f, 1.0f, 10.0f, 0, "ms", 60.0f),
        sk::cont   ("folrel",    "Follow Release", 5.0f, 2000.0f, 1.0f, 200.0f, 0, "ms", 300.0f),
        sk::choice ("folwho",    "Follow Moves",  kWhoNames, 0),
        sk::toggle ("solo0", "Solo Left", false), sk::toggle ("solo1", "Solo Right", false), sk::toggle ("solo2", "Solo Centre", false), sk::toggle ("solo3", "Solo LFE", false),
        sk::toggle ("solo4", "Solo Surround L", false), sk::toggle ("solo5", "Solo Surround R", false), sk::toggle ("solo6", "Solo Rear L", false), sk::toggle ("solo7", "Solo Rear R", false),
        sk::toggle ("stereo",    "Stereo First",  false),
        sk::toggle ("preview",   "Headphone Preview", false),
        sk::choice ("passkind",  "Export Kind",   kPassNames, 0),
        sk::cont   ("turns",     "Sweep Turns",   1.0f, 8.0f, 1.0f, 2.0f, 0, ""),
        sk::choice ("passlayout", "Export Layout", kLayoutNames, 1),
        sk::toggle ("passbin",   "Export Headphone File", true),
        sk::cont   ("occ",       "Occlusion",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("occside",   "Wall Side",     -180.0f, 180.0f, 1.0f, 90.0f, 0, "deg"),
        sk::cont   ("occwidth",  "Wall Width",    30.0f, 360.0f, 1.0f, 140.0f, 0, "deg"),
        sk::cont   ("occleak",   "Leak",          0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::toggle ("fly",       "Fly-by",        false),
        sk::toggle ("flyauto",   "Fly-by Auto",   true),
        sk::cont   ("flytime",   "Fly Time",      0.5f, 30.0f, 0.01f, 4.0f, 2, "s", 4.0f),
        sk::cont   ("flypos",    "Fly Position",  0.0f, 100.0f, 0.1f, 0.0f, 1, "%"),
        sk::cont   ("flyaxis",   "Pass Side",     -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont   ("flyreach",  "Reach",         20.0f, 85.0f, 1.0f, 70.0f, 0, "deg"),
        sk::cont   ("flydist",   "Closest",       1.0f, 60.0f, 0.5f, 8.0f, 1, "m", 8.0f),
        sk::cont   ("flydopp",   "Doppler",       0.0f, 300.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("orbhold",   "Orbit Hold",    false),
        sk::cont   ("orbangle",  "Orbit Angle",   -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont   ("gdist", "Distance", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("flyloop", "Fly Loop", false),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Vane",              {} },                                                  // (what a new Vane opens with)
            { "Dark Behind You",   { { pCut, 5000 }, { pReso, 15 }, { pFrontBack, -2.5f }, { pResoFB, 30 }, { pSmooth, 40 } } },
            { "Air Absorption",    { { pCut, 9000 }, { pReso, 10 }, { pFrontBack, -3.2f }, { pLeftRight, 0 }, { pSmooth, 80 } } },
            { "Muffled Next Door", { { pMode, 0 }, { pCut, 700 }, { pReso, 10 }, { pFrontBack, -1.0f }, { pDrive, 0 }, { pSmooth, 60 }, { pOcc, 30 }, { pOccSide, 0 }, { pOccWidth, 360 }, { pOccLeak, 30 } } },
            { "Tilted Left",       { { pCut, 2400 }, { pReso, 30 }, { pLeftRight, -2.0f }, { pSmooth, 40 }, { pResoFB, 10 } } },
            { "Orbit Sweep",       { { pCut, 1500 }, { pReso, 45 }, { pOrbit, 2.5f }, { pRate, 14 }, { pPath, 1 }, { pPhaseSpread, 20 }, { pSmooth, 50 }, { pDrive, 14 }, { pResoFB, 10 }, { pPhase, 12 } } },
            { "Slow Orbit Pad",    { { pCut, 2200 }, { pReso, 30 }, { pOrbit, 2.0f }, { pSync, 1 }, { pDiv, 3 }, { pPhaseSpread, 40 }, { pSmooth, 60 }, { pResoFB, 10 }, { pRate, 12 }, { pPhase, 12 } } },
            { "Whirlwind",         { { pKind, 1 }, { pMode, 2 }, { pCut, 1100 }, { pReso, 60 }, { pOrbit, 3.5f }, { pRate, 60 }, { pDrive, 20 }, { pPath, 3 }, { pResoFB, 20 }, { pSmooth, 50 }, { pPhaseSpread, 25 } } },
            { "Ladder Squeeze",    { { pKind, 1 }, { pCut, 900 }, { pReso, 55 }, { pDrive, 25 }, { pFrontBack, -1.5f }, { pResoFB, -20 }, { pFolAmt, 1 }, { pSmooth, 50 }, { pFolAtk, 8 }, { pFolRel, 250 } } },
            { "High Pass Rear",    { { pMode, 1 }, { pCut, 250 }, { pReso, 20 }, { pFrontBack, 2.0f }, { pSmooth, 30 }, { pDrive, 6 } } },
            { "Telephone Behind",  { { pMode, 2 }, { pCut, 1400 }, { pReso, 35 }, { pFrontBack, 1.0f }, { pS4, 0.5f }, { pS5, 0.5f }, { pS6, 1.0f }, { pS7, 1.0f }, { pResoFB, 40 }, { pOutput, 10 }, { pSmooth, 50 } } },
            { "Comb Room",         { { pKind, 2 }, { pMode, 0 }, { pCut, 220 }, { pReso, 55 }, { pFrontBack, 1.0f }, { pLeftRight, 0.5f }, { pMix, 60 }, { pResoFB, 20 }, { pSmooth, 90 }, { pDrive, 14 }, { pPhase, 10 } } },
            { "Metal Pipes",       { { pKind, 2 }, { pMode, 2 }, { pCut, 440 }, { pReso, 70 }, { pOrbit, 1.2f }, { pRate, 8 }, { pMix, 55 }, { pPath, 2 }, { pPhaseSpread, 30 }, { pSmooth, 90 }, { pDrive, 14 }, { pResoFB, 10 } } },
            { "Odd Harmonic Hall", { { pKind, 2 }, { pMode, 1 }, { pCut, 160 }, { pReso, 60 }, { pFrontBack, 2.0f }, { pMix, 50 }, { pResoFB, 25 }, { pSmooth, 90 }, { pDrive, 14 }, { pPhase, 10 } } },
            { "Notch Circle",      { { pKind, 2 }, { pMode, 3 }, { pCut, 600 }, { pReso, 80 }, { pOrbit, 1.8f }, { pRate, 20 }, { pPath, 1 }, { pPhaseSpread, 50 }, { pSmooth, 90 }, { pDrive, 14 }, { pResoFB, 10 } } },
            { "Choir Around You",  { { pKind, 3 }, { pCut, 1000 }, { pReso, 55 }, { pFrontBack, 1.2f }, { pLeftRight, 1.0f }, { pMix, 85 }, { pSmooth, 100 }, { pDrive, 14 }, { pResoFB, 10 }, { pPhase, 10 } } },
            { "Vowel Orbit",       { { pKind, 3 }, { pMode, 1 }, { pCut, 1000 }, { pReso, 50 }, { pOrbit, 1.6f }, { pRate, 10 }, { pMix, 90 }, { pPath, 3 }, { pSmooth, 80 }, { pDrive, 14 }, { pResoFB, 10 }, { pPhaseSpread, 25 }, { pPhase, 10 } } },
            { "Singing Corners",   { { pKind, 3 }, { pMode, 2 }, { pCut, 900 }, { pReso, 65 }, { pS0, -1 }, { pS1, 1 }, { pS4, 1.5f }, { pS5, -1.5f }, { pS6, 0 }, { pS7, 2 }, { pResoFB, -30 }, { pSmooth, 50 }, { pDrive, 14 }, { pPhase, 10 } } },
            { "Phased Sweep",      { { pKind, 0 }, { pCut, 1300 }, { pReso, 55 }, { pPhase, 80 }, { pOrbit, 2.2f }, { pRate, 18 }, { pPath, 2 }, { pPhaseSpread, 60 }, { pSmooth, 50 }, { pDrive, 14 }, { pResoFB, 10 } } },
            { "Underwater Room",   { { pCut, 600 }, { pReso, 40 }, { pFrontBack, -1.0f }, { pOrbit, 0.8f }, { pRate, 5 }, { pDrive, 10 }, { pPath, 3 }, { pSmooth, 150 }, { pOcc, 20 }, { pOccLeak, 40 }, { pResoFB, 10 }, { pPhaseSpread, 25 }, { pPhase, 12 }, { pOccWidth, 160 } } },
            { "Opening Door",      { { pCut, 3500 }, { pReso, 20 }, { pS0, -2.5f }, { pS4, -2.5f }, { pS6, -2.5f }, { pSmooth, 200 }, { pOcc, 40 }, { pOccSide, -90 }, { pOccLeak, 30 }, { pOccWidth, 160 } } },
            { "Heard Through Wall", { { pCut, 450 }, { pReso, 12 }, { pFrontBack, 0.5f }, { pLeftRight, 1.5f }, { pOcc, 50 }, { pOccSide, 90 }, { pOccLeak, 20 }, { pSmooth, 100 }, { pDrive, 6 }, { pOccWidth, 160 } } },
            { "Bright Front, Dull Back", { { pCut, 7000 }, { pReso, 20 }, { pFrontBack, -3.0f }, { pS2, 0.5f }, { pResoFB, -20 }, { pSmooth, 50 } } },
            { "Filtered LFE",      { { pCut, 140 }, { pReso, 25 }, { pLfe, 1 }, { pS3, 0 }, { pSmooth, 20 }, { pDrive, 6 } } },
            { "Stereo Tilt",       { { pStereo, 1 }, { pCut, 2400 }, { pReso, 30 }, { pLeftRight, 1.5f }, { pSmooth, 50 }, { pResoFB, 10 } } },
            { "Stereo Auto-Pan Filter", { { pStereo, 1 }, { pCut, 1400 }, { pReso, 50 }, { pOrbit, 2.0f }, { pRate, 24 }, { pPath, 0 }, { pSmooth, 50 }, { pDrive, 14 }, { pResoFB, 10 }, { pPhaseSpread, 25 }, { pPhase, 12 } } },
            { "Stereo Ping-Pong Wah", { { pStereo, 1 }, { pMode, 2 }, { pCut, 1000 }, { pReso, 65 }, { pOrbit, 2.5f }, { pRate, 40 }, { pPath, 2 }, { pSmooth, 50 }, { pDrive, 14 }, { pResoFB, 10 }, { pPhaseSpread, 25 }, { pPhase, 12 } } },
            { "Stereo Slow Breath", { { pStereo, 1 }, { pCut, 2200 }, { pReso, 25 }, { pOrbit, 1.5f }, { pSync, 1 }, { pDiv, 2 }, { pPath, 2 }, { pSmooth, 60 }, { pPhaseSpread, 25 }, { pRate, 12 }, { pPhase, 12 } } },
            { "Stereo Phase Wide", { { pStereo, 1 }, { pCut, 1600 }, { pReso, 45 }, { pPhase, 90 }, { pPhaseSpread, 60 }, { pOrbit, 1.5f }, { pRate, 10 }, { pSmooth, 50 }, { pDrive, 14 }, { pResoFB, 10 } } },
            { "Stereo Dull Right",  { { pStereo, 1 }, { pCut, 6000 }, { pReso, 15 }, { pS1, -2.0f }, { pSmooth, 50 } } },
            { "Stereo Envelope Wah", { { pStereo, 1 }, { pMode, 2 }, { pCut, 500 }, { pReso, 70 }, { pFolAmt, 3.0f }, { pFolAtk, 5 }, { pFolRel, 180 }, { pLeftRight, 0.6f }, { pOutput, 12 }, { pSmooth, 90 }, { pDrive, 14 }, { pResoFB, 10 } } },
            { "Linked Pairs Orbit", { { pCut, 1600 }, { pReso, 40 }, { pOrbit, 2.5f }, { pRate, 12 }, { pLinkPairs, 1 }, { pSmooth, 50 }, { pResoFB, 10 }, { pPhaseSpread, 25 }, { pPhase, 12 } } },
            { "Figure 8 Room", { { pCut, 1400 }, { pReso, 45 }, { pPath, 1 }, { pOrbit, 3.0f }, { pRate, 10 }, { pSmooth, 50 }, { pDrive, 14 }, { pResoFB, 10 }, { pPhaseSpread, 25 }, { pPhase, 12 } } },
            { "Ping-Pong Room", { { pCut, 1500 }, { pReso, 40 }, { pPath, 2 }, { pOrbit, 2.5f }, { pRate, 18 }, { pSmooth, 50 }, { pResoFB, 10 }, { pPhaseSpread, 25 }, { pPhase, 12 } } },
            { "Wandering Filter", { { pCut, 1300 }, { pReso, 50 }, { pPath, 3 }, { pOrbit, 2.0f }, { pRate, 20 }, { pSmooth, 80 }, { pDrive, 14 }, { pResoFB, 10 }, { pPhaseSpread, 25 }, { pPhase, 12 } } },
            { "Twisted Orbit", { { pCut, 1500 }, { pReso, 45 }, { pOrbit, 2.5f }, { pRate, 10 }, { pPhaseSpread, 70 }, { pSmooth, 50 }, { pDrive, 14 }, { pResoFB, 10 }, { pPhase, 12 } } },
            { "Rear Opens on Hits", { { pCut, 900 }, { pReso, 35 }, { pFolAmt, 2.5f }, { pFolWho, 1 }, { pFolAtk, 10 }, { pFolRel, 400 }, { pResoFB, 20 }, { pSmooth, 50 }, { pDrive, 6 } } },
            { "Brightness Ducks", { { pCut, 5000 }, { pReso, 20 }, { pFolAmt, -2.5f }, { pFolAtk, 5 }, { pFolRel, 300 }, { pSmooth, 50 } } },
            { "LFE Follows the Room", { { pCut, 400 }, { pReso, 30 }, { pLfe, 1 }, { pLfeFollow, 1 }, { pOrbit, 2.0f }, { pRate, 12 }, { pSmooth, 90 }, { pDrive, 6 }, { pResoFB, 10 }, { pPhaseSpread, 25 }, { pPhase, 12 } } },
            { "Resonant Rears", { { pCut, 1200 }, { pReso, 40 }, { pResoFB, 70 }, { pFrontBack, 1.5f }, { pSmooth, 50 } } },
            { "Slow Glide Filter", { { pCut, 1800 }, { pReso, 35 }, { pOrbit, 1.5f }, { pRate, 6 }, { pSmooth, 250 }, { pResoFB, 10 }, { pPhaseSpread, 25 }, { pPhase, 12 } } },
            { "Band-Pass No LFE", { { pMode, 2 }, { pCut, 1000 }, { pReso, 45 }, { pLfeMute, 1 }, { pFrontBack, 1.0f }, { pOutput, 10 }, { pSmooth, 50 }, { pDrive, 14 }, { pResoFB, 10 } } },
            // 1.13.0: presets for the GAME page (Occlusion, Fly-by) and Orbit Hold, and the LFE's own cutoff
            { "Wall on the Right",   { { pOcc, 70 }, { pOccSide, 90 }, { pOccWidth, 160 }, { pOccLeak, 10 }, { pCut, 18000 }, { pSmooth, 20 } } },
            { "Door Shut Behind",    { { pOcc, 90 }, { pOccSide, 180 }, { pOccWidth, 200 }, { pOccLeak, 5 }, { pCut, 18000 }, { pSmooth, 20 } } },
            { "Arrow Fly-by",        { { pFly, 1 }, { pFlyTime, 1.2f }, { pFlyDist, 3 }, { pFlyDopp, 150 }, { pFlyReach, 80 }, { pCut, 18000 }, { pSmooth, 20 }, { pOccLeak, 12 } } },
            { "Cart Passing Behind", { { pFly, 1 }, { pFlyTime, 6.0f }, { pFlyAxis, 180 }, { pFlyDist, 12 }, { pFlyDopp, 80 }, { pFlyReach, 60 }, { pCut, 18000 }, { pSmooth, 20 }, { pOccLeak, 12 } } },
            { "Hand-Placed Fly-by",  { { pFly, 1 }, { pFlyAuto, 0 }, { pFlyPos, 35 }, { pFlyDist, 5 }, { pCut, 18000 }, { pSmooth, 20 }, { pOccLeak, 12 } } },
            { "Bright Corner Held",  { { pCut, 1500 }, { pReso, 45 }, { pOrbit, 2.5f }, { pOrbHold, 1 }, { pOrbAngle, 135 }, { pS3, -2 }, { pSmooth, 50 }, { pDrive, 14 }, { pResoFB, 10 }, { pPhaseSpread, 25 }, { pRate, 12 }, { pPhase, 12 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        if (i == pFlyLoop) return "On: FIRE starts a flight that runs again and again (each pass over the Fly Time), until LOOP is turned off (the pass that is running finishes).";
        if (i == pGDist) return "How far the sound is from the listener, the same on every console: 0 is untouched, 20 is 2 m, 40 is 4 m, 60 is 8 m, 80 is 16 m, 100 is 32 m. Farther is quieter (-2.5 dB a doubling), duller (air takes the top) and has a little more room and echo; a change glides over about half a second.";
        switch (i)
        {
            case pKind:      return "The kind of filter. Smooth (OTA): a gentle slope, 12 dB an octave. Warm (Ladder): a steep slope with a bite, 24 dB an octave. Ringing (Comb): a tuned pipe that rings at a pitch. Vowels (Formant): a mouth that sings A, E, I, O, U as you turn the Vowel.";
            case pMode:      return "What the filter lets through: the lows (low-pass, LP), the highs (high-pass, HP), a band (band-pass, BP), or all but a band (Notch). With Ringing it chooses the harmonics that ring: all, the odd ones, all with a soft top, or cut out instead of ringing. With Vowels it chooses the voice: Bass, Tenor, Alto or Soprano.";
            case pCut:       return "Where the filter works, in the whole room: the pitch where it starts to cut (Ringing: the pitch it rings at; Vowels: the vowel it sings). Each speaker moves it by its own offset (the dots on the room screen, Front / Back, Left / Right and Orbit).";
            case pReso:      return "How much the filter rings at its cutoff.";
            case pDrive:     return "Saturation before the filter.";
            case pPhase:     return "A phaser: a few notches round the cutoff that move with it, for a swirl. 0 is off. Turn up Orbit to hear it sweep.";
            case pFrontBack: return "How much brighter the rear speakers are than the front, in octaves. Negative darkens what is behind you, as air does: -2 puts the rears two octaves lower.";
            case pLeftRight: return "How much brighter the right side is than the left, in octaves. Negative is darker on the right.";
            case pOrbit:     return "A bright spot that travels round the room: speakers it passes open up by this many octaves, the ones opposite close by as much. 0 is off.";
            case pRate:      return "How fast the Orbit turns, in turns per minute. Not used while Orbit Sync is on.";
            case pSync:      return "The Orbit turns with the song's tempo (One Turn sets the length).";
            case pDiv:       return "Only used with Orbit Sync on: the length of one turn of the room.";
            case pLfe:       return "Also filter the LFE channel. Off leaves the low-frequency channel untouched.";
            case pS0: case pS1: case pS2: case pS3: case pS4: case pS5: case pS6: case pS7:
                             return "This speaker's own cutoff offset, in octaves, on top of everything else. Drag its dot on the room screen, or turn this dial.";
            case pMix:       return "Dry to filtered, on every channel.";
            case pOutput:    return "Output level.";
            case pCeiling:   return "Maximum output level (look-ahead limiter, on every pair of channels).";
            case pPath:      return "The path the Orbit's bright spot takes: Circle round the room, a Figure 8, Ping-pong (it swings from side to side) or Random (it wanders).";
            case pPhaseSpread: return "How much of the Orbit's turn the speakers share: 0 is the plain orbit, each speaker opening as the spot passes it; higher brings them closer together, and at 100 (Circle, Figure 8) every speaker opens and closes at once. In Ping-pong it puts them out of step instead.";
            case pSmooth:    return "How fast a cutoff glides when it changes. Short is a jump, long is a slow glide (no zipper noise).";
            case pResoFB:    return "Makes the rear speakers more resonant than the front (positive) or the other way round (negative).";
            case pLinkPairs: return "Each pair of speakers (Left and Right, the surrounds, the rears) takes the average of its two offsets, so a pair always sounds the same.";
            case pLfeFollow: return "The LFE takes the average of all the speakers' offsets instead of its own (needs Filter the LFE).";
            case pLfeMute:   return "Silences the LFE channel.";
            case pFolAmt:    return "How far the level of the input moves the cutoffs, in octaves, at full level (negative closes them).";
            case pFolAtk: case pFolRel: return "How fast the follower rises and falls with the input.";
            case pFolWho:    return "Which speakers the follower moves: all, the rear ones only, or the front ones only.";
            case pStereo:    return "Treats the track as a stereo pair first: the filter has a left and a right side only. Left / Right, the Left and Right dials and the Orbit work on those two sides (the Orbit becomes a stereo sweep, left against right), Front / Back is ignored, and on a 5.1 or 7.1 track the other speakers copy the side they are on (the centre takes the average).";
            case pSolo0: case pSolo1: case pSolo2: case pSolo3: case pSolo4: case pSolo5: case pSolo6: case pSolo7: return "Listen to this speaker alone. With any speaker soloed, the others are silent.";
            case pPreview:   return "Monitoring only: folds the speakers down to a stereo headphone mix (the head's delay and shadow between the ears, a duller rear), so you can hear the Orbit with headphones. Switch it off for the real output.";
            case pPassKind:  return "Pass: your sound goes through the filter once, with the Orbit running at its own Rate (or the song's tempo). Sweep: the Orbit makes exactly Sweep Turns turns over the length of the sound, whatever the Rate. Fly-by: your sound is flown past you once over its own length, on the path set on the GAME page (Fly Time is not used).";
            case pTurns:     return "For Sweep: how many whole turns the Orbit makes over the length of your sound.";
            case pPassLayout: return "How many speakers the exported pass has: Stereo, 5.1 or 7.1. Your sound is sent to every speaker, so the Orbit's bright spot is what moves it round the room.";
            case pOcc:       return "A wall between the source and the speakers on one side: how much it blocks. The speakers behind the wall go dull and quieter. A game can drive this one value as a door shuts or a wall comes between.";
            case pOccSide:   return "Which side the wall is on, as an angle from the front (0 front, 90 right, 180 behind, -90 left). The speakers round this angle are the ones it covers.";
            case pOccWidth:  return "How much of the room the wall covers, in degrees round the listener.";
            case pOccLeak:   return "How much of the sound still gets through the wall unmuffled (a thin wall, a crack under the door).";
            case pFly:       return "Fly-by: the sound is a thing that flies past you on a straight path, placed round the speakers with its level, dullness and Doppler pitch following the distance. Off passes the sound as it is.";
            case pFlyAuto:   return "On: the flight starts when you press FIRE and runs for the Flight Time (a game fires it); Position is not used. Off (PLACE BY HAND): Position places the source on its path (a game can drive that).";
            case pFlyTime:   return "How long the pass takes, from far on one side to far on the other.";
            case pFlyPos:    return "Where the source is on its path (0 far on one side, 50 closest, 100 far on the other). Used while PLACE BY HAND is on.";
            case pFlyAxis:   return "Which way the closest point lies: 0 passes in front of you, 180 behind you, 90 on your right.";
            case pFlyReach:  return "How far round it starts and ends, as an angle from the closest point. Larger is a longer, faster run.";
            case pFlyDist:   return "How close the source gets, in metres. Closer is louder, with a bigger Doppler swing.";
            case pFlyDopp:   return "How much the pitch bends as it passes: 100 is physical, 0 none, 300 exaggerated.";
            case pOrbHold:   return "Holds the Orbit's bright spot where you put it instead of letting it turn: drag the spot round the room screen, or set Orbit Angle. Off lets it turn again from there.";
            case pOrbAngle:  return "Where the Orbit's bright spot stands while Orbit Hold is on, as an angle from the front (0 front, 90 right, 180 behind, -90 left). Drag the spot on the room screen to set it.";
            case pPassBin:   return "Also export a stereo headphone file of the pass (the same fold as Headphone Preview).";
            default:         return "";
        }
    }
    // The preset menu's groups, one letter per preset above, in order: '-' at the top (Init), M Music, P Post and mix, G Game and design
    // (SkPresetMenu.h). Add a letter when a preset is added: a string of the wrong length leaves the menu flat.
    inline const char* presetGroups() { return "-GGGPMMGMPGMGMMMMMMGGGPPPMMMMPMPMMMMGPPMMPGGGGGG"; }
}
