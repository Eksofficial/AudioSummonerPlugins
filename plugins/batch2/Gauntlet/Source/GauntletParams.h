#pragma once

// Gauntlet 2.0 parameter table and presets.
//
// A rhythm run on your own track: the plugin finds the hits in the audio and
// sends them down four lanes (Wisp echo, Well filter, Brazier heat, Bones
// stutter). Strikes throw a gesture onto that exact hit; the Familiar plays
// when you do not. Everything that shapes the sound is a parameter here
// (perks included), so renders match what you heard.
//
// Ids kept from 1.x so old automation lands in the right place: rcSync, rcDiv,
// rcEcho, rcGrain, rcFeedback, rcTone, rcMix, fsType, fsDepth, fsRes, fsMix,
// cdHeat, cdBoil, cdCool, cdTone, cdMix, dcSmooth, dcMix, rnEat, rnMix,
// width, mix, output, ceiling. Gone: slot1..4, rcQuant, rcSpeed, fsFight,
// fsGroove, dcLands, dcLoop, rnDemand, rnBite.

#include "SkParams.h"
#include <cmath>
#include <algorithm>

namespace gnt
{
    enum ParamIndex
    {
        // Wisp (echo)
        pRcSync, pRcDiv, pRcEcho, pRcGrain, pRcFeedback, pRcTone, pRcMix,
        // Well (filter)
        pFsType, pFsDepth, pFsRes, pFsMix,
        // Brazier (heat)
        pCdHeat, pCdBoil, pCdCool, pCdTone, pCdMix,
        // Bones (stutter)
        pDcSmooth, pDcMix,
        // The chart
        pLookahead, pPredict,
        pSensWisp, pSensWell, pSensBrazier, pSensBones,
        pEdgeWisp, pEdgeWell, pEdgeBrazier, pEdgeBones,
        // Who plays
        pFamiliar, pSkill, pOffset, pTake,
        // Fury
        pFuryWidth, pFuryBloom, pFuryDrive, pFuryHalo, pAscension, pFall, pToneMove,
        // Perks (earned in rounds; saved so renders hear them)
        pPerkGhost, pPerkTide, pPerkKiln, pPerkDouble, pPerkChoir, pPerkEmber, pPerkBoneEcho, pPerkLongFury, pPerkRune,
        // ??? (the Hungering Rune)
        pRnEat, pRnMix,
        // Output
        pWidth, pMix, pOutput, pCeiling,
        // 1.11: time and colour on the whole wet signal (all 0 = the old Gauntlet)
        pEaseIn, pRelax, pRelaxTime, pTilt, pDuck, pDrift,
        // 1.12: the output follows the loudness of your own sound
        pLevelMatch,
        kNumParams
    };

    // Editor -> engine events (SkProcessorBase::postEvent)
    enum Event
    {
        evStrike = 1,    // a = lane (0 Wisp, 1 Well, 2 Brazier, 3 Bones), b = 1 key down / 0 key up
        evSteer,         // a = Well path 0 (dark) .. 1 (bright), b = 1 steering / 0 let go
        evPickPerk,      // a = offer slot (0..2): closes the offer; the editor sets the perk's parameter
        evDismissOffer,
        evTakeRecord,    // a = 1 arm / 0 stop (records into the take chosen by the Take parameter)
        evTakeClear,     // a = take (0..3), b = lane (-1 = the whole take)
        evNewRun,        // score, streak, rounds and offers start again
        evTakeBegin,     // a = take: empty it before a restore with evTakePut
        evTakePut,       // a = tick (exact up to 2^24), b = take * 8 + lane, c = kind * 65536 + value
        evTakeSync,      // a = journal sequence of the restored takes (after evTakeBegin / evTakePut)
        evJournalAck,    // a = the last journal sequence the editor applied (send it every frame while open)
        evRestoreBest    // a = best song score, b = best round score, c = best stars * 100000 + best streak
    };

    inline const char* const kLaneNames[] = { "Wisp", "Well", "Brazier", "Bones", "???" };
    inline const char* const kDivs[]      = { "1/2", "1/4", "1/4 D", "1/8", "1/8 D", "1/8 T", "1/16" };
    inline const char* const kFsTypes[]   = { "Low-pass", "Band-pass", "High-pass" };
    inline const char* const kLookahead[] = { "1/2 Beat", "1 Beat", "2 Beats", "1 Bar" };
    inline const char* const kTakes[]     = { "Take I", "Take II", "Take III", "Take IV" };
    inline constexpr double kLookBeats[]  = { 0.5, 1.0, 2.0, 4.0 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::toggle ("rcSync",     "Echo Sync",         true),
        sk::choice ("rcDiv",      "Echo Note",         kDivs, 4),
        sk::cont   ("rcEcho",     "Echo Time",         20.0f, 2000.0f, 1.0f, 375.0f, 0, "ms", 400.0f),
        sk::cont   ("rcGrain",    "Throw Length",      20.0f, 2000.0f, 1.0f, 220.0f, 0, "ms", 220.0f),
        sk::cont   ("rcFeedback", "Echo Feedback",     0.0f, 95.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("rcTone",     "Echo Tone",         -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("rcMix",      "Wisp Mix",          0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),

        sk::choice ("fsType",     "Filter Type",       kFsTypes, 0),
        sk::cont   ("fsDepth",    "Sweep Range",       0.0f, 100.0f, 1.0f, 75.0f, 0, "%"),
        sk::cont   ("fsRes",      "Resonance",         0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("fsMix",      "Well Mix",          0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::cont   ("cdHeat",     "Base Heat",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("cdBoil",     "Overheat",          0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("cdCool",     "Cooling Time",      2.0f, 60.0f, 0.1f, 8.0f, 1, "s", 12.0f),
        sk::cont   ("cdTone",     "Fire Tone",         -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("cdMix",      "Brazier Mix",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::cont   ("dcSmooth",   "Slice Smoothing",   0.5f, 20.0f, 0.1f, 3.0f, 1, "ms", 4.0f),
        sk::cont   ("dcMix",      "Bones Mix",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::choice ("lookahead",  "Lookahead",         kLookahead, 1),
        sk::toggle ("predict",    "Prediction",        false),
        sk::cont   ("sensWisp",   "Wisp Sensitivity",  0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("sensWell",   "Well Sensitivity",  0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("sensBrazier","Brazier Sensitivity", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("sensBones",  "Bones Sensitivity", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("edgeWisp",   "Wisp Band",         2000.0f, 14000.0f, 10.0f, 7000.0f, 0, "Hz", 6000.0f),
        sk::cont   ("edgeWell",   "Well Band",         120.0f, 2000.0f, 1.0f, 300.0f, 0, "Hz", 400.0f),
        sk::cont   ("edgeBrazier","Brazier Band",      60.0f, 400.0f, 1.0f, 150.0f, 0, "Hz", 150.0f),
        sk::cont   ("edgeBones",  "Bones Band",        300.0f, 3000.0f, 1.0f, 1000.0f, 0, "Hz", 1000.0f),

        sk::toggle ("familiar",   "Familiar",          true),
        sk::cont   ("skill",      "Familiar Skill",    0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("inputOffset","Input Offset",      -150.0f, 150.0f, 1.0f, 0.0f, 0, "ms"),
        sk::choice ("take",       "Take",              kTakes, 0),

        sk::toggle ("furyWidth",  "Fury Width",        true),
        sk::toggle ("furyBloom",  "Fury Bloom",        true),
        sk::toggle ("furyDrive",  "Fury Drive",        true),
        sk::toggle ("furyHalo",   "Octave Halo",       true),
        sk::toggle ("ascension",  "Ascension",         true),
        sk::toggle ("fall",       "The Fall",          true),
        sk::cont   ("toneMove",   "Tone Swing",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),

        sk::toggle ("perkGhost",  "Ghost Echo",        false),
        sk::toggle ("perkTide",   "Pitch Tide",        false),
        sk::toggle ("perkKiln",   "Kiln",              false),
        sk::toggle ("perkDouble", "Double Cast",       false),
        sk::toggle ("perkChoir",  "Choir",             false),
        sk::toggle ("perkEmber",  "Ember Rain",        false),
        sk::toggle ("perkBoneEcho","Bone Echo",        false),
        sk::toggle ("perkLongFury","Long Fury",        false),
        sk::toggle ("perkRune",   "Hungering Rune",    false),

        sk::cont   ("rnEat",      "??? Devour",        0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("rnMix",      "??? Mix",           0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::cont   ("width",      "Width",             0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("mix",        "Dry/Wet",           0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",     "Output",            -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",    "Ceiling",           -12.0f, 0.0f, 0.1f, -3.0f, 1, "dB"),
        sk::cont   ("easeIn",     "Ease In",           0.0f, 8.0f, 0.05f, 0.0f, 2, "s", 2.0f),
        sk::cont   ("relax",      "Relax",             0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("relaxTime",  "Relax Time",        2.0f, 90.0f, 0.5f, 16.0f, 1, "s", 16.0f),
        sk::cont   ("tilt",       "Wet Tilt",          -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("duck",       "Duck",              0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("drift",      "Drift",             0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("levelMatch", "Level Match",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
    };

    // Presets (1.12). Every preset sets all four lane mixes (Wisp, Well, Brazier, Bones) and its own colour, wet/dry, width and timing, so
    // a preset no longer rides on the shared defaults (they sounded alike). Their level is looked after by Level Match: none of them sets
    // Output, and none touches the take, the lookahead or the Familiar, so loading one never changes the reported latency.
    using PV = std::vector<std::pair<int, float>>;
    inline PV lanes (float wisp, float well, float brazier, float bones, PV more = {})
    {
        PV v { { pRcMix, wisp }, { pFsMix, well }, { pCdMix, brazier }, { pDcMix, bones } };
        v.insert (v.end(), more.begin(), more.end());
        return v;
    }

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            // all layers, in balance
            { "The Coven",        lanes (60, 40, 50, 50, { { pCdHeat, 12 }, { pCdBoil, 35 }, { pFsRes, 40 }, { pMix, 65 }, { pWidth, 100 } }) },
            // Wisp: echo
            { "Echo Hall",        lanes (90, 0, 0, 0, { { pRcDiv, 3 }, { pRcGrain, 260 }, { pRcFeedback, 62 }, { pRcTone, 15 }, { pTilt, 10 }, { pMix, 90 }, { pWidth, 120 } }) },
            // Brazier: heat
            { "Meat Grinder",     lanes (10, 25, 100, 60, { { pCdHeat, 50 }, { pCdBoil, 90 }, { pCdCool, 20 }, { pCdTone, -35 }, { pPerkKiln, 1 }, { pWidth, 80 }, { pTilt, -15 } }) },
            // Bones: stutter
            { "Glitch Run",       lanes (35, 0, 15, 100, { { pDcSmooth, 0.6f }, { pPerkDouble, 1 }, { pRcDiv, 6 }, { pRcGrain, 70 }, { pRcFeedback, 25 }, { pRcTone, 40 }, { pSensBones, 80 }, { pTilt, 40 }, { pMix, 90 } }) },
            // Well: filter
            { "Drowned Well",     lanes (0, 100, 40, 0, { { pFsType, 0 }, { pFsDepth, 100 }, { pFsRes, 85 }, { pCdHeat, 15 }, { pCdBoil, 30 }, { pTilt, -20 }, { pWidth, 100 } }) },
            { "Rising Dark",      lanes (35, 100, 10, 0, { { pFsType, 2 }, { pFsDepth, 80 }, { pFsRes, 55 }, { pTilt, -25 }, { pMix, 85 } }) },
            { "Witch's Brew",     lanes (40, 40, 90, 15, { { pCdHeat, 20 }, { pCdBoil, 70 }, { pCdCool, 10 }, { pCdTone, 35 }, { pPerkEmber, 1 }, { pRcDiv, 6 }, { pRcTone, 50 }, { pTilt, 20 }, { pDrift, 55 }, { pWidth, 120 }, { pMix, 85 } }) },
            { "Bone Reading",     lanes (0, 60, 0, 100, { { pDcSmooth, 8.0f }, { pSensBones, 70 }, { pEdgeBones, 700 }, { pFsType, 1 }, { pFsDepth, 70 }, { pFsRes, 50 }, { pWidth, 70 } }) },
            { "Swarm of Wisps",   lanes (100, 0, 0, 25, { { pRcDiv, 6 }, { pRcGrain, 60 }, { pRcFeedback, 75 }, { pRcTone, 20 }, { pPerkTide, 1 }, { pTilt, 0 }, { pDrift, 80 }, { pWidth, 140 }, { pMix, 75 } }) },
            { "Long Grains",      lanes (90, 10, 0, 0, { { pRcDiv, 1 }, { pRcGrain, 1400 }, { pRcFeedback, 40 }, { pRcTone, -40 }, { pPerkGhost, 1 }, { pTilt, -40 }, { pEaseIn, 1.5f }, { pMix, 70 } }) },
            { "Slow Ping",        lanes (100, 0, 0, 0, { { pRcDiv, 0 }, { pRcGrain, 40 }, { pRcFeedback, 50 }, { pRcTone, 25 }, { pMix, 60 } }) },
            { "Full Gauntlet",    lanes (70, 80, 80, 80, { { pRcFeedback, 60 }, { pFsRes, 50 }, { pCdHeat, 15 }, { pCdBoil, 60 }, { pPerkGhost, 1 }, { pPerkKiln, 1 }, { pPerkDouble, 1 }, { pPerkBoneEcho, 1 }, { pPerkChoir, 1 }, { pWidth, 140 } }) },
            { "Gentle Familiar",  lanes (20, 30, 60, 20, { { pCdHeat, 15 }, { pCdBoil, 30 }, { pCdTone, -25 }, { pFuryDrive, 0 }, { pFuryHalo, 0 }, { pToneMove, 20 }, { pTilt, -30 }, { pMix, 60 } }) },
            // the Hungering Rune
            { "The Hungering Maw", lanes (10, 30, 60, 40, { { pPerkRune, 1 }, { pRnMix, 90 }, { pRnEat, 70 }, { pCdHeat, 25 }, { pCdBoil, 55 }, { pTilt, -45 }, { pMix, 90 } }) },
            { "Void Devourer",    lanes (40, 0, 0, 0, { { pPerkRune, 1 }, { pRnMix, 100 }, { pRnEat, 100 }, { pRcGrain, 500 }, { pRcFeedback, 80 }, { pTilt, -80 }, { pWidth, 150 } }) },
            { "The Complete Rite", lanes (50, 50, 50, 50, { { pPerkRune, 1 }, { pRnMix, 100 }, { pRnEat, 50 }, { pRcDiv, 3 }, { pFsType, 1 }, { pFsDepth, 60 }, { pFsRes, 60 }, { pCdHeat, 15 }, { pWidth, 110 }, { pTilt, -20 }, { pMix, 85 } }) },
            // second set: one lane at a time, hit detection, band splits, themes
            { "Wisp Cathedral",   lanes (95, 0, 0, 0, { { pRcDiv, 0 }, { pRcGrain, 900 }, { pRcFeedback, 82 }, { pRcTone, -35 }, { pPerkGhost, 1 }, { pWidth, 150 }, { pTilt, -50 }, { pDrift, 30 }, { pMix, 65 } }) },
            { "Well of Glass",    lanes (0, 100, 0, 0, { { pFsType, 1 }, { pFsDepth, 100 }, { pFsRes, 85 }, { pPerkChoir, 1 }, { pTilt, 60 }, { pWidth, 130 } }) },
            { "Brazier Only",     lanes (0, 0, 100, 0, { { pCdHeat, 30 }, { pCdBoil, 40 }, { pCdCool, 6 }, { pCdTone, 40 }, { pPerkKiln, 1 } }) },
            { "Stutter Engine",   lanes (0, 0, 0, 100, { { pDcSmooth, 0.5f }, { pPerkDouble, 1 }, { pPerkBoneEcho, 1 }, { pSensBones, 85 }, { pEdgeBones, 400 }, { pTilt, 20 } }) },
            { "Light Touch",      lanes (100, 0, 0, 30, { { pRcDiv, 6 }, { pRcGrain, 30 }, { pRcFeedback, 20 }, { pRcTone, 100 }, { pTilt, 100 }, { pFuryDrive, 0 }, { pFuryHalo, 0 }, { pMix, 30 } }) },
            { "Everything Hit",   lanes (60, 60, 60, 60, { { pSensWisp, 95 }, { pSensWell, 95 }, { pSensBrazier, 95 }, { pSensBones, 95 }, { pRcFeedback, 50 }, { pCdHeat, 15 }, { pTilt, 15 } }) },
            { "Sparse Omens",     lanes (80, 70, 40, 30, { { pSensWisp, 15 }, { pSensWell, 15 }, { pSensBrazier, 15 }, { pSensBones, 15 }, { pRcDiv, 1 }, { pRcGrain, 700 }, { pRcFeedback, 75 }, { pRcTone, -20 } }) },
            { "Low Tide",         lanes (15, 70, 100, 0, { { pEdgeBrazier, 100 }, { pEdgeWell, 200 }, { pEdgeBones, 500 }, { pEdgeWisp, 3000 }, { pCdHeat, 30 }, { pCdBoil, 60 }, { pCdCool, 30 }, { pCdTone, -60 }, { pFsType, 0 }, { pFsDepth, 90 }, { pTilt, -85 }, { pWidth, 70 } }) },
            { "Speaking Stones",  lanes (20, 70, 0, 80, { { pEdgeBones, 1800 }, { pEdgeWell, 700 }, { pFsType, 1 }, { pFsDepth, 60 }, { pFsRes, 60 }, { pRcTone, 40 }, { pTilt, 35 }, { pWidth, 120 }, { pMix, 90 } }) },
            { "Drum Bus Pyre",    lanes (20, 0, 100, 60, { { pEdgeBrazier, 180 }, { pCdHeat, 28 }, { pCdBoil, 70 }, { pCdCool, 8 }, { pCdTone, 15 }, { pPerkKiln, 1 }, { pWidth, 90 }, { pTilt, 15 }, { pMix, 75 } }) },
            { "Wide Procession",  lanes (40, 60, 70, 40, { { pRcDiv, 5 }, { pRcFeedback, 50 }, { pFuryWidth, 1 }, { pWidth, 150 }, { pDrift, 80 }, { pTilt, 40 } }) },
            { "Quick Eyes",       lanes (60, 0, 0, 90, { { pSensWisp, 70 }, { pSensBones, 70 }, { pRcDiv, 6 }, { pRcGrain, 100 }, { pRcFeedback, 30 }, { pRcTone, 30 }, { pEdgeWisp, 9000 }, { pDcSmooth, 1.2f }, { pMix, 90 } }) },
            { "Oracle",           lanes (70, 100, 0, 0, { { pFsType, 1 }, { pFsDepth, 70 }, { pFsRes, 60 }, { pRcDiv, 2 }, { pRcGrain, 480 }, { pRcFeedback, 60 }, { pRcTone, -10 }, { pPerkChoir, 1 }, { pEaseIn, 2.0f }, { pTilt, -10 }, { pWidth, 120 }, { pMix, 85 } }) },
            { "Scorched Choir",   lanes (0, 80, 90, 0, { { pCdHeat, 40 }, { pCdBoil, 85 }, { pCdCool, 24 }, { pCdTone, 30 }, { pPerkEmber, 1 }, { pPerkChoir, 1 }, { pFsType, 1 }, { pFsRes, 70 }, { pTilt, 20 }, { pWidth, 120 } }) },
            { "Crypt Whisper",    lanes (100, 0, 35, 55, { { pRcDiv, 1 }, { pRcGrain, 1000 }, { pRcFeedback, 82 }, { pRcTone, -70 }, { pCdHeat, 20 }, { pCdBoil, 50 }, { pCdTone, -60 }, { pPerkGhost, 1 }, { pTilt, -60 }, { pWidth, 130 }, { pEaseIn, 2.0f }, { pMix, 80 } }) },
            { "Wall of Fire",     lanes (10, 20, 100, 40, { { pCdHeat, 60 }, { pCdBoil, 95 }, { pCdCool, 40 }, { pPerkKiln, 1 }, { pPerkEmber, 1 }, { pFuryDrive, 1 }, { pTilt, 40 } }) },
            { "Shatter Glass",    lanes (80, 30, 0, 100, { { pDcSmooth, 0.5f }, { pPerkDouble, 1 }, { pRcDiv, 6 }, { pRcGrain, 30 }, { pRcFeedback, 20 }, { pRcTone, 85 }, { pEdgeWisp, 11000 }, { pSensWisp, 90 }, { pFsType, 2 }, { pFsDepth, 70 }, { pFsRes, 75 }, { pTilt, 70 }, { pWidth, 130 } }) },
            { "Dry Ghosts",       lanes (100, 0, 0, 30, { { pRcDiv, 5 }, { pRcGrain, 300 }, { pRcFeedback, 80 }, { pRcTone, -50 }, { pPerkGhost, 1 }, { pTilt, -30 }, { pMix, 45 } }) },
            { "Vocal Haunt",      lanes (30, 100, 0, 0, { { pEdgeWell, 500 }, { pEdgeWisp, 8000 }, { pSensWell, 70 }, { pSensWisp, 55 }, { pFsType, 1 }, { pFsDepth, 70 }, { pFsRes, 60 }, { pRcDiv, 3 }, { pRcFeedback, 40 }, { pPerkChoir, 1 }, { pTilt, 30 }, { pMix, 50 } }) },
            { "Full Mix Rite",    lanes (35, 50, 40, 55, { { pSensWisp, 60 }, { pSensWell, 60 }, { pSensBrazier, 60 }, { pSensBones, 60 }, { pCdHeat, 15 }, { pCdCool, 14 }, { pRcFeedback, 40 }, { pDuck, 35 }, { pTilt, -30 }, { pMix, 65 } }) },
            // 1.11: time and colour
            { "Slow Burn",        lanes (0, 60, 100, 0, { { pEaseIn, 5.0f }, { pRelax, 80 }, { pRelaxTime, 20 }, { pCdHeat, 25 }, { pCdBoil, 70 }, { pCdCool, 40 }, { pCdTone, -50 }, { pTilt, -60 } }) },
            { "Breathing Ghosts", lanes (60, 70, 0, 0, { { pEaseIn, 1.5f }, { pRelax, 40 }, { pRelaxTime, 10 }, { pDuck, 70 }, { pFsType, 2 }, { pFsDepth, 60 }, { pRcDiv, 3 }, { pRcGrain, 350 }, { pRcFeedback, 60 }, { pRcTone, 10 }, { pDrift, 70 }, { pWidth, 140 } }) },
            { "Drowning Pad",     lanes (60, 100, 0, 0, { { pEaseIn, 6.0f }, { pRelax, 25 }, { pRelaxTime, 30 }, { pTilt, -100 }, { pFsType, 0 }, { pFsDepth, 100 }, { pFsRes, 55 }, { pRcDiv, 1 }, { pRcGrain, 1500 }, { pRcFeedback, 70 }, { pRcTone, -70 }, { pPerkChoir, 1 }, { pDrift, 40 }, { pWidth, 140 } }) },
            { "Pumping Pyre",     lanes (0, 0, 100, 40, { { pDuck, 90 }, { pCdHeat, 35 }, { pCdBoil, 70 }, { pTilt, 30 }, { pEaseIn, 0.5f } }) },
            { "Glass Rain",       lanes (100, 50, 0, 20, { { pTilt, 90 }, { pRcDiv, 6 }, { pRcGrain, 50 }, { pRcFeedback, 40 }, { pRcTone, 100 }, { pFsType, 2 }, { pFsDepth, 100 }, { pFsRes, 80 }, { pDrift, 80 }, { pEaseIn, 2.5f }, { pMix, 85 } }) },
            { "Tidal Stutter",    lanes (50, 0, 0, 100, { { pDcSmooth, 3.5f }, { pRcDiv, 3 }, { pRcFeedback, 50 }, { pDuck, 55 }, { pDrift, 100 }, { pRelax, 35 }, { pRelaxTime, 8 }, { pEaseIn, 1.0f }, { pTilt, -10 }, { pWidth, 140 } }) },
            { "The Long Descent", lanes (60, 80, 50, 0, { { pEaseIn, 8.0f }, { pRelax, 95 }, { pRelaxTime, 45 }, { pRcGrain, 800 }, { pRcFeedback, 75 }, { pRcTone, -30 }, { pFsDepth, 90 }, { pCdHeat, 20 }, { pCdBoil, 80 }, { pTilt, -60 }, { pMix, 90 } }) },
            { "Held Breath",      lanes (30, 100, 0, 0, { { pEaseIn, 3.5f }, { pRelax, 70 }, { pRelaxTime, 6 }, { pDuck, 60 }, { pFsType, 1 }, { pFsDepth, 60 }, { pFsRes, 30 }, { pTilt, -40 }, { pMix, 65 } }) },
            { "Final Toll",       lanes (100, 0, 60, 0, { { pRcDiv, 0 }, { pRcGrain, 1800 }, { pRcFeedback, 85 }, { pRcTone, -40 }, { pCdHeat, 35 }, { pCdBoil, 75 }, { pPerkGhost, 1 }, { pPerkLongFury, 1 }, { pPerkRune, 1 }, { pRnMix, 60 }, { pRnEat, 80 }, { pTilt, -20 } }) },
        };
        return p;
    }

    // One line of help per parameter (hover tooltips).
    inline const char* help (int p)
    {
        switch (p)
        {
            case pRcSync: return "Echo time as a note value of the host tempo.";
            case pRcDiv: return "The Wisp echoes' note value when synced.";
            case pRcEcho: return "How far apart the Wisp echoes are when not synced.";
            case pRcGrain: return "How much of the hit each Wisp strike throws into the echoes (velocity stretches it).";
            case pRcFeedback: return "How long a throw keeps echoing (velocity and Perfects push it further).";
            case pRcTone: return "Darker or brighter echoes.";
            case pRcMix: return "How loud the Wisp lane's echo throws are.";
            case pFsType: return "The filter a Well strike sweeps: low-pass, band-pass or high-pass.";
            case pFsDepth: return "How dark a Well sweep starts.";
            case pFsRes: return "The resonance of the Well sweep. Perfect strikes ring harder.";
            case pFsMix: return "How much of the Well's sweeps you hear.";
            case pCdHeat: return "Heat the Brazier keeps even when nothing stokes it: a little drive all the time.";
            case pCdBoil: return "How soon it overheats (chokes and spits), and how much it boils at the higher tiers.";
            case pCdCool: return "How long the heat takes to fade.";
            case pCdTone: return "Darker or brighter fire.";
            case pCdMix: return "How much of the Brazier you hear.";
            case pDcSmooth: return "Fade length at the edges of each Bones slice.";
            case pDcMix: return "How much of the Bones stutters and runes you hear.";
            case pLookahead: return "How far ahead the plugin sees the hits. The audio is delayed this much (reported to the host as latency, so it stays in time).";
            case pPredict: return "Zero latency: learns the bar-by-bar pattern and shows what is coming from earlier bars. Good for loops, weaker on free material.";
            case pSensWisp: return "How easily hats and highs become Wisp notes.";
            case pSensWell: return "How easily pads and held sounds become Well notes.";
            case pSensBrazier: return "How easily kicks and lows become Brazier notes.";
            case pSensBones: return "How easily snares and the mid body become Bones notes.";
            case pEdgeWisp: return "Wisp notes come from above this frequency.";
            case pEdgeWell: return "Well notes come from sustained sound above this frequency.";
            case pEdgeBrazier: return "Brazier notes come from below this frequency.";
            case pEdgeBones: return "Bones notes come from around this frequency.";
            case pFamiliar: return "The Familiar plays the lanes nobody plays (and fills in where a take is empty), so the plugin always sounds like an effect.";
            case pSkill: return "How well the Familiar plays: how many notes it strikes and how close to the beat.";
            case pOffset: return "Calibrates your strikes against what you hear: raise it if your strikes land late.";
            case pTake: return "The take that plays back (and that recording writes into).";
            case pFuryWidth: return "From streak tier 2 the sound widens.";
            case pFuryBloom: return "From tier 3 strikes bloom into reverb.";
            case pFuryDrive: return "From tier 4 a parallel drive joins in.";
            case pFuryHalo: return "From tier 6 an octave halo shines above it all.";
            case pAscension: return "At tier 8 all lanes strike together for 8 beats.";
            case pFall: return "When a streak breaks, the sound drops like a stopping tape before it resets.";
            case pToneMove: return "How much the Tone darkens with misses and opens with Perfects.";
            case pPerkGhost: return "Ghost Echo: a Perfect on Wisp leaves an echo that repeats next bar.";
            case pPerkTide: return "Pitch Tide: the combo transposes the wisps up a scale.";
            case pPerkKiln: return "Kiln: Brazier tiers one step higher.";
            case pPerkDouble: return "Double Cast: Bones runes play twice.";
            case pPerkChoir: return "Choir: the Well's vowel sings out, wider and doubled.";
            case pPerkEmber: return "Ember Rain: Perfect Brazier strikes spit embers.";
            case pPerkBoneEcho: return "Bone Echo: every Bones rune is also thrown into the Wisp echoes.";
            case pPerkLongFury: return "Long Fury: a broken streak drops one tier instead of all of them.";
            case pPerkRune: return "The Hungering Rune: it bites on every Perfect and growls with the streak.";
            case pRnEat: return "How hard the Hungering Rune eats the sound when you fall behind it.";
            case pRnMix: return "How much of the Hungering Rune you hear.";
            case pEaseIn: return "How slowly the effects come in. After a quiet stretch the whole wet signal rises over this long instead of at once. 0 is instant, as before.";
            case pRelax: return "Lowers the layers over time. While the Familiar plays perfectly, the effects would stay at full strength for ever; with Relax they sink (by up to 18 dB) the longer they have been playing, and come back after a quiet moment or when the transport restarts. 0 is off.";
            case pRelaxTime: return "How long Relax takes to sink the layers (most of it is done after about three times this).";
            case pTilt: return "The colour of everything the effects add: darker to the left, brighter to the right. Your own sound is untouched.";
            case pDuck: return "The effects get out of the way of your own sound: they dip when it hits and come back between hits, like a pump.";
            case pDrift: return "The effects drift slowly from side to side across the stereo field.";
            case pLevelMatch: return "Keeps the output as loud as your own sound, whatever the effects add: it turns the whole chain down (or up) slowly so a preset never jumps out louder than the track. 0 is off (the old behaviour).";
            case pWidth: return "Stereo width of the whole chain.";
            case pMix: return "Dry input against the whole chain.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
