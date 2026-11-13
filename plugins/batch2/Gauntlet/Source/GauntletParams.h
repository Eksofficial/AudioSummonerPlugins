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
        sk::cont   ("ceiling",    "Ceiling",           -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("easeIn",     "Ease In",           0.0f, 8.0f, 0.05f, 0.0f, 2, "s", 2.0f),
        sk::cont   ("relax",      "Relax",             0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("relaxTime",  "Relax Time",        2.0f, 90.0f, 0.5f, 16.0f, 1, "s", 16.0f),
        sk::cont   ("tilt",       "Wet Tilt",          -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("duck",       "Duck",              0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("drift",      "Drift",             0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    // Presets are lane mixes (how loud each lane's gestures are, and their
    // colour). They never touch the take, the lookahead or the Familiar.
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "The Coven",        { { pRcMix, 45 }, { pFsRes, 45 }, { pCdHeat, 8 }, { pDcMix, 85 } } },
            { "Echo Hall",        { { pRcMix, 80 }, { pRcFeedback, 65 }, { pRcGrain, 320 }, { pRcDiv, 3 }, { pFsMix, 50 }, { pCdMix, 40 }, { pDcMix, 40 } } },
            { "Meat Grinder",     { { pCdHeat, 25 }, { pCdBoil, 70 }, { pCdMix, 100 }, { pPerkKiln, 1 }, { pDcMix, 100 }, { pRcMix, 25 }, { pFsMix, 60 } } },
            { "Glitch Run",       { { pDcMix, 100 }, { pDcSmooth, 1.2f }, { pPerkDouble, 1 }, { pRcDiv, 6 }, { pRcGrain, 90 }, { pRcMix, 45 }, { pCdMix, 50 } } },
            { "Drowned Well",     { { pFsMix, 100 }, { pFsDepth, 85 }, { pFsRes, 60 }, { pPerkChoir, 1 }, { pRcMix, 30 }, { pCdMix, 40 }, { pDcMix, 40 } } },
            { "Rising Dark",      { { pFsType, 2 }, { pFsDepth, 70 }, { pFsRes, 35 }, { pRcMix, 40 } } },
            { "Witch's Brew",     { { pCdHeat, 15 }, { pCdBoil, 60 }, { pCdCool, 20 }, { pPerkEmber, 1 }, { pRcMix, 30 } } },
            { "Bone Reading",     { { pDcMix, 100 }, { pRcMix, 25 }, { pFsMix, 50 }, { pCdMix, 50 } } },
            { "Swarm of Wisps",   { { pRcDiv, 6 }, { pRcGrain, 90 }, { pRcFeedback, 35 }, { pRcMix, 70 }, { pPerkTide, 1 } } },
            { "Long Grains",      { { pRcDiv, 1 }, { pRcGrain, 1200 }, { pRcFeedback, 30 }, { pRcTone, -20 }, { pRcMix, 60 }, { pPerkGhost, 1 } } },
            { "Slow Ping",        { { pRcDiv, 1 }, { pRcGrain, 420 }, { pRcFeedback, 40 }, { pRcTone, -30 }, { pRcMix, 60 } } },
            { "Full Gauntlet",    { { pRcFeedback, 50 }, { pRcMix, 50 }, { pFsRes, 50 }, { pCdHeat, 10 }, { pCdBoil, 50 }, { pPerkBoneEcho, 1 } } },
            { "Gentle Familiar",  { { pSkill, 85 }, { pFuryDrive, 0 }, { pFuryHalo, 0 }, { pRcMix, 35 }, { pFsRes, 30 }, { pCdMix, 50 }, { pDcMix, 50 }, { pToneMove, 25 } } },
            // the three old Hungering Rune presets, as the Rune perk
            { "The Hungering Maw", { { pPerkRune, 1 }, { pRnMix, 70 }, { pRnEat, 60 }, { pCdHeat, 25 }, { pCdBoil, 40 } } },
            { "Void Devourer",    { { pPerkRune, 1 }, { pRnMix, 85 }, { pRnEat, 100 }, { pRcMix, 30 } } },
            { "The Complete Rite", { { pPerkRune, 1 }, { pRnMix, 40 }, { pRcDiv, 3 }, { pRcMix, 35 }, { pFsDepth, 60 }, { pFsRes, 40 }, { pCdHeat, 15 } } },
            // second set: one lane at a time, hit detection, band splits, themes
            // (the new ones follow the same rule: no Lookahead or Prediction, so loading one never changes the reported latency)
            { "Wisp Cathedral",   { { pRcMix, 90 }, { pRcFeedback, 78 }, { pRcGrain, 600 }, { pRcDiv, 2 }, { pRcTone, -15 }, { pFsMix, 0 }, { pCdMix, 0 }, { pDcMix, 0 }, { pPerkGhost, 1 }, { pMix, 70 } } },
            { "Well of Glass",    { { pFsType, 1 }, { pFsDepth, 90 }, { pFsRes, 75 }, { pFsMix, 100 }, { pRcMix, 0 }, { pCdMix, 0 }, { pDcMix, 0 }, { pPerkChoir, 1 } } },
            { "Brazier Only",     { { pCdHeat, 30 }, { pCdBoil, 65 }, { pCdCool, 14 }, { pCdTone, 20 }, { pCdMix, 100 }, { pRcMix, 0 }, { pFsMix, 0 }, { pDcMix, 0 } } },
            { "Stutter Engine",   { { pDcMix, 100 }, { pDcSmooth, 0.8f }, { pPerkDouble, 1 }, { pPerkBoneEcho, 1 }, { pRcMix, 0 }, { pFsMix, 0 }, { pCdMix, 0 }, { pSensBones, 75 } } },
            { "Light Touch",      { { pRcMix, 20 }, { pFsMix, 40 }, { pFsRes, 25 }, { pCdMix, 30 }, { pDcMix, 30 }, { pSkill, 70 }, { pFuryDrive, 0 }, { pFuryHalo, 0 }, { pMix, 40 } } },
            { "Everything Hit",   { { pSensWisp, 90 }, { pSensWell, 80 }, { pSensBrazier, 90 }, { pSensBones, 90 }, { pSkill, 90 }, { pRcMix, 50 }, { pRcFeedback, 55 }, { pCdHeat, 12 }, { pCdBoil, 55 } } },
            { "Sparse Omens",     { { pSensWisp, 20 }, { pSensWell, 25 }, { pSensBrazier, 25 }, { pSensBones, 20 }, { pSkill, 40 }, { pRcMix, 65 }, { pRcFeedback, 60 }, { pRcGrain, 500 }, { pFsMix, 70 } } },
            { "Low Tide",         { { pEdgeBrazier, 100 }, { pEdgeWell, 200 }, { pEdgeBones, 600 }, { pEdgeWisp, 4000 }, { pSensBrazier, 75 }, { pCdHeat, 20 }, { pCdBoil, 60 }, { pCdCool, 16 }, { pCdTone, -30 }, { pFsType, 0 }, { pFsDepth, 80 }, { pRcMix, 25 } } },
            { "Speaking Stones",  { { pEdgeBones, 1800 }, { pEdgeWell, 700 }, { pEdgeWisp, 9000 }, { pEdgeBrazier, 120 }, { pSensBones, 65 }, { pFsType, 1 }, { pFsDepth, 55 }, { pFsRes, 50 }, { pRcMix, 35 }, { pRcTone, 20 }, { pCdMix, 40 }, { pDcMix, 60 }, { pWidth, 110 } } },
            { "Drum Bus Pyre",    { { pEdgeBrazier, 180 }, { pEdgeBones, 1400 }, { pEdgeWisp, 8000 }, { pSensBrazier, 70 }, { pSensBones, 70 }, { pSensWisp, 65 }, { pCdHeat, 28 }, { pCdBoil, 70 }, { pCdCool, 10 }, { pPerkKiln, 1 }, { pDcMix, 80 }, { pRcMix, 30 }, { pFsMix, 40 }, { pMix, 85 } } },
            { "Wide Procession",  { { pEdgeWisp, 6000 }, { pEdgeWell, 350 }, { pEdgeBrazier, 140 }, { pEdgeBones, 1000 }, { pRcMix, 50 }, { pRcDiv, 3 }, { pFsMix, 70 }, { pCdMix, 70 }, { pDcMix, 70 }, { pWidth, 130 }, { pFuryWidth, 1 } } },
            { "Quick Eyes",       { { pSensWisp, 60 }, { pSensBones, 60 }, { pSensBrazier, 60 }, { pRcDiv, 6 }, { pRcGrain, 120 }, { pRcFeedback, 35 }, { pRcMix, 45 }, { pDcMix, 90 }, { pDcSmooth, 1.5f } } },
            { "Oracle",           { { pSkill, 80 }, { pRcMix, 55 }, { pRcFeedback, 55 }, { pFsMix, 70 }, { pFsRes, 55 }, { pCdHeat, 10 }, { pDcMix, 70 } } },
            { "Scorched Choir",   { { pCdHeat, 40 }, { pCdBoil, 80 }, { pCdCool, 24 }, { pCdTone, 30 }, { pPerkEmber, 1 }, { pPerkChoir, 1 }, { pFsType, 1 }, { pFsRes, 65 }, { pRcMix, 30 }, { pFuryDrive, 1 } } },
            { "Crypt Whisper",    { { pRcDiv, 1 }, { pRcGrain, 800 }, { pRcFeedback, 70 }, { pRcTone, -45 }, { pRcMix, 70 }, { pFsType, 0 }, { pFsDepth, 90 }, { pFsRes, 55 }, { pFsMix, 80 }, { pCdMix, 20 }, { pDcMix, 25 }, { pPerkGhost, 1 }, { pWidth, 120 }, { pMix, 75 } } },
            { "Wall of Fire",     { { pCdHeat, 55 }, { pCdBoil, 90 }, { pCdCool, 30 }, { pCdTone, 10 }, { pPerkKiln, 1 }, { pPerkEmber, 1 }, { pRcMix, 20 }, { pFsMix, 30 }, { pDcMix, 50 }, { pFuryDrive, 1 }, { pOutput, -3 }, { pMix, 100 } } },
            { "Shatter Glass",    { { pDcMix, 100 }, { pDcSmooth, 0.5f }, { pPerkDouble, 1 }, { pRcDiv, 6 }, { pRcGrain, 40 }, { pRcFeedback, 20 }, { pRcTone, 60 }, { pRcMix, 60 }, { pEdgeWisp, 11000 }, { pSensWisp, 80 }, { pFsType, 2 }, { pFsDepth, 60 }, { pFsRes, 70 }, { pCdMix, 30 } } },
            { "Dry Ghosts",       { { pMix, 30 }, { pRcMix, 70 }, { pRcFeedback, 60 }, { pFsMix, 60 }, { pFsRes, 50 }, { pCdMix, 40 }, { pDcMix, 60 }, { pPerkGhost, 1 } } },
            { "Vocal Haunt",      { { pEdgeWell, 500 }, { pEdgeBones, 1600 }, { pEdgeWisp, 8000 }, { pEdgeBrazier, 160 }, { pSensWell, 70 }, { pSensWisp, 55 }, { pSensBrazier, 25 }, { pFsType, 1 }, { pFsDepth, 50 }, { pFsRes, 40 }, { pRcDiv, 3 }, { pRcFeedback, 50 }, { pRcMix, 50 }, { pCdMix, 20 }, { pDcMix, 30 }, { pPerkChoir, 1 }, { pMix, 60 } } },
            { "Full Mix Rite",    { { pSensWisp, 55 }, { pSensWell, 55 }, { pSensBrazier, 55 }, { pSensBones, 55 }, { pRcMix, 45 }, { pRcFeedback, 50 }, { pFsRes, 45 }, { pCdHeat, 8 }, { pDcMix, 80 }, { pSkill, 75 }, { pMix, 80 } } },
            // 1.11: time and colour: every layer now changes slowly, over the song, and in colour, so the presets stop sounding alike
            { "Slow Burn",        { { pEaseIn, 4.0f }, { pRelax, 55 }, { pRelaxTime, 24 }, { pCdHeat, 22 }, { pCdBoil, 65 }, { pCdCool, 20 }, { pRcMix, 35 }, { pTilt, -35 } } },
            { "Breathing Ghosts", { { pEaseIn, 1.5f }, { pRelax, 40 }, { pRelaxTime, 10 }, { pDuck, 60 }, { pRcMix, 75 }, { pRcFeedback, 62 }, { pRcGrain, 360 }, { pRcDiv, 3 }, { pFsMix, 50 }, { pDrift, 40 } } },
            { "Drowning Pad",     { { pEaseIn, 6.0f }, { pRelax, 25 }, { pRelaxTime, 30 }, { pTilt, -60 }, { pFsMix, 100 }, { pFsDepth, 90 }, { pFsRes, 62 }, { pPerkChoir, 1 }, { pRcMix, 30 }, { pCdMix, 0 }, { pDcMix, 0 }, { pDrift, 30 } } },
            { "Pumping Pyre",     { { pDuck, 85 }, { pCdHeat, 30 }, { pCdBoil, 70 }, { pCdMix, 100 }, { pTilt, 25 }, { pRcMix, 20 }, { pEaseIn, 0.5f } } },
            { "Glass Rain",       { { pTilt, 80 }, { pRcDiv, 6 }, { pRcGrain, 60 }, { pRcFeedback, 45 }, { pRcTone, 55 }, { pRcMix, 80 }, { pFsMix, 0 }, { pCdMix, 0 }, { pDcMix, 30 }, { pDrift, 70 }, { pEaseIn, 2.5f }, { pRelax, 45 }, { pRelaxTime, 12 } } },
            { "Tidal Stutter",    { { pDcMix, 100 }, { pDcSmooth, 2.5f }, { pDuck, 55 }, { pDrift, 85 }, { pRcMix, 25 }, { pRelax, 35 }, { pRelaxTime, 8 }, { pEaseIn, 1.0f } } },
            { "The Long Descent", { { pEaseIn, 8.0f }, { pRelax, 90 }, { pRelaxTime, 60 }, { pRcMix, 55 }, { pRcFeedback, 70 }, { pRcGrain, 700 }, { pFsMix, 70 }, { pFsDepth, 85 }, { pCdHeat, 20 }, { pCdBoil, 80 }, { pTilt, -45 } } },
            { "Held Breath",      { { pEaseIn, 3.0f }, { pRelax, 70 }, { pRelaxTime, 6 }, { pDuck, 30 }, { pCdMix, 40 }, { pRcMix, 40 }, { pFsMix, 60 }, { pDcMix, 50 }, { pMix, 60 } } },
            { "Final Toll",       { { pRcDiv, 0 }, { pRcGrain, 1500 }, { pRcFeedback, 85 }, { pRcTone, -35 }, { pRcMix, 80 }, { pCdHeat, 35 }, { pCdBoil, 75 }, { pPerkGhost, 1 }, { pPerkLongFury, 1 }, { pPerkRune, 1 }, { pRnMix, 50 }, { pRnEat, 70 }, { pOutput, -2 } } },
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
            case pWidth: return "Stereo width of the whole chain.";
            case pMix: return "Dry input against the whole chain.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
