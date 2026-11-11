#pragma once

// Conflux parameter table, Manifestations (presets), Sacraments and help.
//
// A Ritual is a ring of up to 8 slots; each slot holds one of nine Invocations
// (or is empty). An Invocation can sit in the ring once, so every Invocation has
// one fixed set of parameters. Ten Bindings switch special reactions between
// pairs of Invocations; six Sigils each drive one control.

#include "SkParams.h"

namespace cfx
{
    enum Inv { iVoid = 0, iEcho, iCorr, iMany, iDist, iDisp, iVeil, iFrag, iSupp, kNumInv };
    constexpr int kSlots = 8, kLanes = 2, kPlaces = kSlots + kLanes, kSigils = 6, kBinds = 10;

    enum ParamIndex
    {
        pSlot0, pSlot1, pSlot2, pSlot3, pSlot4, pSlot5, pSlot6, pSlot7,
        // The Void (reverb)
        pVdDepth, pVdHunger, pVdHold, pVdBloom, pVdDark, pVdMix,
        // The Echo (delay)
        pEcTime, pEcSpawn, pEcLife, pEcDrift, pEcDecay, pEcMix,
        // Corruption (distortion)
        pCoDrive, pCoRot, pCoPurify, pCoTone, pCoMix,
        // The Many (chorus)
        pMnVoices, pMnUnrest, pMnSpread, pMnLag, pMnMix,
        // Disturbance (flanger)
        pDsDepth, pDsMass, pDsPull, pDsFeedback, pDsMix,
        // Displacement (phaser)
        pPhStages, pPhRate, pPhPlanes, pPhDepth, pPhMix,
        // The Veil (filter)
        pVlAperture, pVlHide, pVlColour, pVlFocus, pVlMix,
        // Fragmentation (granular)
        pFgSource, pFgSize, pFgDensity, pFgScatter, pFgPitch, pFgMix,
        // Suppression (compressor)
        pSpThresh, pSpRatio, pSpAttack, pSpRelease, pSpRestraint, pSpTarget,
        // Bindings
        pBind0, pBind1, pBind2, pBind3, pBind4, pBind5, pBind6, pBind7, pBind8, pBind9,
        // Sigils (target, depth, rate) x 6
        pSg0Target, pSg0Depth, pSg0Rate, pSg1Target, pSg1Depth, pSg1Rate, pSg2Target, pSg2Depth, pSg2Rate,
        pSg3Target, pSg3Depth, pSg3Rate, pSg4Target, pSg4Depth, pSg4Rate, pSg5Target, pSg5Depth, pSg5Rate,
        // master
        pMix, pOutput, pCeiling,
        // added in 1.1.0: the parallel lane, neighbour bleed, Eclipse gate
        pLane0, pLane1, pLaneLevel, pBleed, pEclGate,
        kNumParams
    };

    enum Command { cmdPurify = 0 };

    // slot value 0 = empty, otherwise Inv + 1
    inline const char* const kSlotNames[] = { "Empty", "The Void", "The Echo", "Corruption", "The Many", "Disturbance",
                                              "Displacement", "The Veil", "Fragmentation", "Suppression" };
    inline const char* const kInvNames[kNumInv]  = { "The Void", "The Echo", "Corruption", "The Many", "Disturbance",
                                                      "Displacement", "The Veil", "Fragmentation", "Suppression" };
    inline const char* const kInvFns[kNumInv]    = { "Reverb", "Delay", "Distortion", "Chorus", "Flanger",
                                                      "Phaser", "Filter", "Granular", "Compressor" };
    inline const char* const kInvKeys[kNumInv]   = { "void", "echo", "corr", "many", "dist", "disp", "veil", "frag", "supp" };
    inline const char* const kSuppTargets[] = { "Whole Ritual", "The Void", "The Echo", "Corruption", "The Many",
                                                "Disturbance", "Displacement", "The Veil", "Fragmentation" };
    inline const char* const kSigilNames[kSigils] = { "Heartbeat", "Hunger", "Whisper", "Eclipse", "Pact", "Tide" };

    // the controls of each Invocation, in the order the editor shows them (last is Mix, Suppression has none)
    struct InvControls { int n; int p[6]; };
    inline const InvControls kControls[kNumInv] = {
        { 6, { pVdDepth, pVdHunger, pVdHold, pVdBloom, pVdDark, pVdMix } },
        { 6, { pEcTime, pEcSpawn, pEcLife, pEcDrift, pEcDecay, pEcMix } },
        { 5, { pCoDrive, pCoRot, pCoPurify, pCoTone, pCoMix } },
        { 5, { pMnVoices, pMnUnrest, pMnSpread, pMnLag, pMnMix } },
        { 5, { pDsDepth, pDsMass, pDsPull, pDsFeedback, pDsMix } },
        { 5, { pPhStages, pPhRate, pPhPlanes, pPhDepth, pPhMix } },
        { 5, { pVlAperture, pVlHide, pVlColour, pVlFocus, pVlMix } },
        { 6, { pFgSource, pFgSize, pFgDensity, pFgScatter, pFgPitch, pFgMix } },
        { 5, { pSpThresh, pSpRatio, pSpAttack, pSpRelease, pSpRestraint, 0 } },
    };
    // the Mix parameter of an Invocation (-1: none)
    inline int mixParam (int inv)
    {
        static const int m[kNumInv] = { pVdMix, pEcMix, pCoMix, pMnMix, pDsMix, pPhMix, pVlMix, pFgMix, -1 };
        return m[inv];
    }

    // the control a neighbour's Omen nudges (never a Mix, never a delay time)
    inline int bleedParam (int inv)
    {
        static const int b[kNumInv] = { pVdDepth, pEcDrift, pCoDrive, pMnUnrest, pDsDepth, pPhDepth, pVlHide, pFgDensity, pSpRestraint };
        return b[inv];
    }

    // what a Sigil can drive: the first controls of each Invocation (never a Mix); 0 = nothing
    constexpr int kNumTargets = 40;
    inline const int kTargetParam[kNumTargets] = {
        pVdDepth, pVdHunger, pVdHold, pVdBloom, pVdDark,
        pEcTime, pEcSpawn, pEcLife, pEcDrift, pEcDecay,
        pCoDrive, pCoRot, pCoPurify, pCoTone,
        pMnVoices, pMnUnrest, pMnSpread, pMnLag,
        pDsDepth, pDsMass, pDsPull, pDsFeedback,
        pPhStages, pPhRate, pPhPlanes, pPhDepth,
        pVlAperture, pVlHide, pVlColour, pVlFocus,
        pFgSource, pFgSize, pFgDensity, pFgScatter, pFgPitch,
        pSpThresh, pSpRatio, pSpAttack, pSpRelease, pSpRestraint };
    inline const char* const kTargets[kNumTargets + 1] = {
        "None",
        "Void: Depth", "Void: Hunger", "Void: Hold", "Void: Bloom", "Void: Dark",
        "Echo: Time", "Echo: Spawn", "Echo: Lifespan", "Echo: Drift", "Echo: Decay",
        "Corruption: Drive", "Corruption: Rot", "Corruption: Purify", "Corruption: Tone",
        "Many: Voices", "Many: Unrest", "Many: Spread", "Many: Lag",
        "Disturbance: Depth", "Disturbance: Mass", "Disturbance: Pull", "Disturbance: Feedback",
        "Displacement: Stages", "Displacement: Rate", "Displacement: Planes", "Displacement: Depth",
        "Veil: Aperture", "Veil: Hide", "Veil: Colour", "Veil: Focus",
        "Fragmentation: Source", "Fragmentation: Size", "Fragmentation: Density", "Fragmentation: Scatter", "Fragmentation: Pitch",
        "Suppression: Threshold", "Suppression: Ratio", "Suppression: Attack", "Suppression: Release", "Suppression: Restraint" };

    // the ten Bindings: from, to
    struct BindDef { int from, to; const char* name; const char* text; };
    inline const BindDef kBindDefs[kBinds] = {
        { iEcho, iVoid, "Echo to Void",                 "Each repeat falls deeper into the Void as it ages." },
        { iCorr, iVeil, "Corruption to Veil",           "Rot eats the Veil's top end over time." },
        { iFrag, iMany, "Fragmentation to The Many",    "Every grain stirs another voice and adds to the unrest." },
        { iSupp, iVoid, "Suppression to Void",          "The Void inhales whenever the restrained sound is loud." },
        { iEcho, iFrag, "Echo to Fragmentation",        "Grains are taken from the live ghosts." },
        { iVoid, iDist, "Void to Disturbance",          "Hollow pulls the comb." },
        { iCorr, iEcho, "Corruption to Echo",           "Ghosts inherit the damage and rot faster." },
        { iMany, iDisp, "The Many to Displacement",     "The choir spreads across the planes." },
        { iVeil, iSupp, "Veil to Suppression",          "What the Veil conceals, Suppression restrains harder." },
        { iDisp, iVoid, "Displacement to Void",         "The plane the sound sits in sets the Void's width." },
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("slot1", "Slot 1", kSlotNames, 2),
        sk::choice ("slot2", "Slot 2", kSlotNames, 1),
        sk::choice ("slot3", "Slot 3", kSlotNames, 7),
        sk::choice ("slot4", "Slot 4", kSlotNames, 4),
        sk::choice ("slot5", "Slot 5", kSlotNames, 9),
        sk::choice ("slot6", "Slot 6", kSlotNames, 0),
        sk::choice ("slot7", "Slot 7", kSlotNames, 0),
        sk::choice ("slot8", "Slot 8", kSlotNames, 0),

        sk::cont ("voidDepth",  "Void Depth",   0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("voidHunger", "Void Hunger",  0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("voidHold",   "Void Hold",    0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("voidBloom",  "Void Bloom",   0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont ("voidDark",   "Void Dark",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("voidMix",    "Void Mix",     0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),

        sk::cont ("echoTime",   "Echo Time",    40.0f, 1500.0f, 1.0f, 320.0f, 0, "ms", 300.0f),
        sk::cont ("echoSpawn",  "Echo Spawn",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("echoLife",   "Echo Lifespan", 0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont ("echoDrift",  "Echo Drift",   0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("echoDecay",  "Echo Decay",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("echoMix",    "Echo Mix",     0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),

        sk::cont ("corrDrive",  "Corruption Drive",  0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("corrRot",    "Corruption Rot",    0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("corrPurify", "Corruption Purify", 0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont ("corrTone",   "Corruption Tone",   0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("corrMix",    "Corruption Mix",    0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::cont ("manyVoices", "Many Voices", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("manyUnrest", "Many Unrest", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("manySpread", "Many Spread", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("manyLag",    "Many Lag",    0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("manyMix",    "Many Mix",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),

        sk::cont ("distDepth",    "Disturbance Depth",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("distMass",     "Disturbance Mass",     0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont ("distPull",     "Disturbance Pull",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("distFeedback", "Disturbance Feedback", -100.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("distMix",      "Disturbance Mix",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),

        sk::cont ("dispStages", "Displacement Stages", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("dispRate",   "Displacement Rate",   0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("dispPlanes", "Displacement Planes", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("dispDepth",  "Displacement Depth",  0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("dispMix",    "Displacement Mix",    0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),

        sk::cont ("veilAperture", "Veil Aperture", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("veilHide",     "Veil Hide",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("veilColour",   "Veil Colour",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("veilFocus",    "Veil Focus",    0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("veilMix",      "Veil Mix",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::cont ("fragSource",  "Fragmentation Source",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("fragSize",    "Fragmentation Size",    0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("fragDensity", "Fragmentation Density", 0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont ("fragScatter", "Fragmentation Scatter", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("fragPitch",   "Fragmentation Pitch",   -12.0f, 12.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont ("fragMix",     "Fragmentation Mix",     0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),

        sk::cont   ("suppThresh",    "Suppression Threshold", -40.0f, 0.0f, 0.1f, -18.0f, 1, "dB"),
        sk::cont   ("suppRatio",     "Suppression Ratio",     1.0f, 20.0f, 0.1f, 4.0f, 1, ":1", 4.0f),
        sk::cont   ("suppAttack",    "Suppression Attack",    0.1f, 100.0f, 0.1f, 8.0f, 1, "ms", 10.0f),
        sk::cont   ("suppRelease",   "Suppression Release",   20.0f, 1000.0f, 1.0f, 180.0f, 0, "ms", 200.0f),
        sk::cont   ("suppRestraint", "Suppression Restraint", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::choice ("suppTarget",    "Suppression Target",    kSuppTargets, 0),

        sk::toggle ("bindEchoVoid",   "Bind Echo to Void", true),
        sk::toggle ("bindCorrVeil",   "Bind Corruption to Veil", true),
        sk::toggle ("bindFragMany",   "Bind Fragmentation to Many", true),
        sk::toggle ("bindSuppVoid",   "Bind Suppression to Void", true),
        sk::toggle ("bindEchoFrag",   "Bind Echo to Fragmentation", true),
        sk::toggle ("bindVoidDist",   "Bind Void to Disturbance", true),
        sk::toggle ("bindCorrEcho",   "Bind Corruption to Echo", true),
        sk::toggle ("bindManyDisp",   "Bind Many to Displacement", true),
        sk::toggle ("bindVeilSupp",   "Bind Veil to Suppression", true),
        sk::toggle ("bindDispVoid",   "Bind Displacement to Void", true),

        sk::choice ("sig1Target", "Heartbeat Target", kTargets, 0), sk::cont ("sig1Depth", "Heartbeat Depth", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"), sk::cont ("sig1Rate", "Heartbeat Rate", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("sig2Target", "Hunger Target",    kTargets, 0), sk::cont ("sig2Depth", "Hunger Depth",    -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"), sk::cont ("sig2Rate", "Hunger Rate",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("sig3Target", "Whisper Target",   kTargets, 0), sk::cont ("sig3Depth", "Whisper Depth",   -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"), sk::cont ("sig3Rate", "Whisper Rate",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("sig4Target", "Eclipse Target",   kTargets, 0), sk::cont ("sig4Depth", "Eclipse Depth",   -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"), sk::cont ("sig4Rate", "Eclipse Rate",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("sig5Target", "Pact Target",      kTargets, 0), sk::cont ("sig5Depth", "Pact Depth",      -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"), sk::cont ("sig5Rate", "Pact Rate",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("sig6Target", "Tide Target",      kTargets, 0), sk::cont ("sig6Depth", "Tide Depth",      -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"), sk::cont ("sig6Rate", "Tide Rate",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),

        sk::cont ("mix",     "Master Mix", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("output",  "Output",     -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling", "Ceiling",    -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),

        sk::choice ("lane1", "Lane 1", kSlotNames, 0),
        sk::choice ("lane2", "Lane 2", kSlotNames, 0),
        sk::cont   ("laneLevel", "Lane Level", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("bleed",     "Neighbour Bleed", 0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("eclGate",   "Eclipse Gate",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    inline int sigTargetParam (int sigil) { return pSg0Target + sigil * 3; }
    inline int sigDepthParam  (int sigil) { return pSg0Depth + sigil * 3; }
    inline int sigRateParam   (int sigil) { return pSg0Rate + sigil * 3; }

    //==========================================================================
    // Manifestations (presets)
    enum SlotValue { sEmpty = 0, sVoid, sEcho, sCorr, sMany, sDist, sDisp, sVeil, sFrag, sSupp };
    inline int targetIndex (int param)   // value of a Sigil target for a parameter
    {
        for (int i = 0; i < kNumTargets; ++i) if (kTargetParam[i] == param) return i + 1;
        return 0;
    }

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "The Drowned Hours", { { pSlot0, sCorr }, { pSlot1, sEcho }, { pSlot2, sVoid }, { pSlot3, sVeil }, { pSlot4, sMany }, { pSlot5, sSupp }, { pSlot6, sFrag },
                                     { pEcTime, 380 }, { pVdDepth, 70 }, { pVdHunger, 55 }, { pVdHold, 40 }, { pVdMix, 50 }, { pEcMix, 45 }, { pFgMix, 20 },
                                     { pSg1Target, 3 }, { pSg1Depth, 60 }, { pSg2Target, 16 }, { pSg2Depth, 50 }, { pSg0Target, 7 }, { pSg0Depth, 40 } } },
            { "Shattered Choir",   { { pSlot0, sFrag }, { pSlot1, sMany }, { pSlot2, sDisp }, { pSlot3, sEcho }, { pSlot4, sVoid }, { pSlot5, sSupp }, { pSlot6, sEmpty },
                                     { pFgDensity, 70 }, { pFgSize, 25 }, { pFgMix, 55 }, { pMnVoices, 85 }, { pMnMix, 60 }, { pEcSpawn, 15 }, { pEcMix, 35 },
                                     { pSg2Target, 16 }, { pSg2Depth, 50 }, { pSg5Target, 24 }, { pSg5Depth, 40 } } },
            { "Bent Hours",        { { pSlot0, sDist }, { pSlot1, sVoid }, { pSlot2, sEcho }, { pSlot3, sCorr }, { pSlot4, sVeil }, { pSlot5, sDisp }, { pSlot6, sSupp }, { pSlot7, sMany },
                                     { pDsDepth, 65 }, { pDsPull, 70 }, { pDsFeedback, 55 }, { pDsMix, 55 }, { pVdMix, 40 }, { pEcMix, 35 }, { pCoDrive, 30 }, { pMnMix, 35 },
                                     { pSg3Target, 21 }, { pSg3Depth, 70 } } },
            { "Cathedral of Ash",  { { pSlot0, sCorr }, { pSlot1, sVoid }, { pSlot2, sVeil }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pCoDrive, 55 }, { pCoRot, 50 }, { pCoMix, 70 }, { pVdDepth, 85 }, { pVdHold, 55 }, { pVdBloom, 50 }, { pVdMix, 60 }, { pVlHide, 55 } } },
            { "Whisper Court",     { { pSlot0, sMany }, { pSlot1, sEcho }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pMnVoices, 85 }, { pMnUnrest, 60 }, { pMnMix, 60 }, { pEcDrift, 50 }, { pEcDecay, 55 }, { pEcTime, 260 }, { pVdDepth, 50 }, { pVdMix, 35 },
                                     { pSg2Target, 16 }, { pSg2Depth, 45 } } },
            { "Rot Garden",        { { pSlot0, sCorr }, { pSlot1, sEcho }, { pSlot2, sVeil }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pCoRot, 80 }, { pCoDrive, 50 }, { pEcDecay, 70 }, { pEcLife, 70 }, { pVlHide, 60 }, { pVlAperture, 65 },
                                     { pSg1Target, 12 }, { pSg1Depth, 40 } } },
            { "Hollow Pulse",      { { pSlot0, sSupp }, { pSlot1, sVoid }, { pSlot2, sEcho }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pSpTarget, 1 }, { pSpThresh, -26 }, { pSpRatio, 8 }, { pSpRestraint, 85 }, { pVdDepth, 75 }, { pVdHunger, 70 }, { pVdMix, 60 },
                                     { pSg0Target, 1 }, { pSg0Depth, 45 } } },
            { "The Undertow",      { { pSlot0, sDisp }, { pSlot1, sDist }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pPhRate, 12 }, { pPhDepth, 80 }, { pPhPlanes, 75 }, { pDsMass, 80 }, { pDsPull, 60 }, { pVdDepth, 70 }, { pVdMix, 50 } } },
            { "Fragments of a Prayer", { { pSlot0, sFrag }, { pSlot1, sVeil }, { pSlot2, sEcho }, { pSlot3, sVoid }, { pSlot4, sEmpty },
                                     { pFgSource, 60 }, { pFgMix, 60 }, { pFgSize, 45 }, { pFgScatter, 60 }, { pVlHide, 55 }, { pEcMix, 45 }, { pVdMix, 40 } } },
            { "Eclipse",           { { pSlot0, sVeil }, { pSlot1, sVoid }, { pSlot2, sDisp }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pVlHide, 70 }, { pVlFocus, 75 }, { pVdDepth, 80 }, { pVdBloom, 45 }, { pPhDepth, 70 },
                                     { pSg3Target, 27 }, { pSg3Depth, 70 }, { pSg3Rate, 25 } } },
            { "Quiet Haunt",       { { pSlot0, sVoid }, { pSlot1, sEcho }, { pSlot2, sEmpty }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pVdMix, 30 }, { pVdDepth, 55 }, { pEcMix, 25 }, { pEcSpawn, 45 }, { pEcDrift, 40 } } },
            { "Choir of Many",     { { pSlot0, sMany }, { pSlot1, sDisp }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pMnVoices, 100 }, { pMnSpread, 90 }, { pMnMix, 70 }, { pPhPlanes, 80 }, { pPhMix, 45 }, { pVdMix, 40 } } },
            { "Starved Gods",      { { pSlot0, sCorr }, { pSlot1, sVoid }, { pSlot2, sSupp }, { pSlot3, sVeil }, { pSlot4, sEmpty },
                                     { pCoDrive, 60 }, { pVdHunger, 90 }, { pVdDepth, 80 }, { pVdHold, 60 }, { pVdMix, 65 }, { pSpTarget, 1 }, { pSpThresh, -22 },
                                     { pSg1Target, 2 }, { pSg1Depth, 70 } } },
            { "Two Rooms",         { { pSlot0, sCorr }, { pSlot1, sEcho }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pLane0, sMany }, { pLane1, sDisp }, { pLaneLevel, 60 }, { pCoDrive, 35 }, { pCoMix, 60 }, { pVdMix, 40 }, { pMnVoices, 85 }, { pMnMix, 70 } } },
            { "Eclipsed Choir",    { { pSlot0, sMany }, { pSlot1, sVeil }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pEclGate, 100 }, { pSg3Rate, 20 }, { pSg2Target, 16 }, { pSg2Depth, 80 }, { pSg1Target, 27 }, { pSg1Depth, 70 }, { pSg4Target, 3 }, { pSg4Depth, 60 },
                                     { pMnVoices, 80 }, { pVdDepth, 75 }, { pVdMix, 55 } } },
            { "Open Covenant",     { } },
        };
        return p;
    }

    // the Grimoire's categories, one per factory Manifestation (same order as presets())
    inline const char* const kCategories[] = { "Ruin", "Choir", "Ruin", "Space", "Choir", "Ruin", "Motion", "Motion", "Space", "Motion", "Quiet", "Choir", "Space", "Space", "Choir", "Quiet" };
    inline const char* const kCategoryNames[] = { "Ruin", "Choir", "Space", "Motion", "Quiet" };
    constexpr int kNumCategories = 5;

    //==========================================================================
    // Sacraments: fixed pairs or trios of Invocations with their settings. The editor
    // places them in the first free slots (taking them from wherever they were) and
    // sets their controls; the Bindings between them are switched on.
    struct Sacrament
    {
        const char* name;
        int n;
        int parts[3];                                   // Inv values
        std::vector<std::pair<int, float>> values;      // control settings
    };

    inline const std::vector<Sacrament>& sacraments()
    {
        static const std::vector<Sacrament> s =
        {
            { "Drowned Cathedral", 2, { iEcho, iVoid, 0 },  { { pEcTime, 420 }, { pEcSpawn, 20 }, { pEcMix, 55 }, { pVdDepth, 80 }, { pVdHold, 45 }, { pVdBloom, 35 }, { pVdMix, 60 } } },
            { "Rotting Choir",     2, { iCorr, iMany, 0 },  { { pCoDrive, 45 }, { pCoRot, 70 }, { pCoMix, 70 }, { pMnVoices, 80 }, { pMnUnrest, 70 }, { pMnMix, 65 } } },
            { "Shattered Veil",    2, { iFrag, iVeil, 0 },  { { pFgDensity, 70 }, { pFgSize, 25 }, { pFgMix, 55 }, { pVlHide, 70 }, { pVlFocus, 70 } } },
            { "Bent Gate",         2, { iDist, iVoid, 0 },  { { pDsPull, 75 }, { pDsDepth, 65 }, { pDsMix, 55 }, { pVdDepth, 65 }, { pVdHunger, 60 }, { pVdMix, 50 } } },
            { "Hungry Hollow",     2, { iSupp, iVoid, 0 },  { { pSpTarget, 1 }, { pSpThresh, -24 }, { pSpRestraint, 85 }, { pVdHunger, 80 }, { pVdDepth, 75 }, { pVdMix, 60 } } },
            { "Ash Whisper",       3, { iCorr, iVeil, iEcho }, { { pCoRot, 65 }, { pVlHide, 55 }, { pEcDecay, 60 }, { pEcMix, 40 } } },
            { "Twin Moons",        2, { iDisp, iMany, 0 },  { { pPhPlanes, 80 }, { pPhDepth, 75 }, { pMnVoices, 75 }, { pMnSpread, 90 } } },
            { "The Last Echo",     3, { iEcho, iCorr, iVoid }, { { pEcLife, 80 }, { pEcDecay, 60 }, { pCoRot, 60 }, { pVdDepth, 85 }, { pVdHold, 50 } } },
        };
        return s;
    }

    //==========================================================================
    inline const char* help (int p)
    {
        switch (p)
        {
            case pSlot0: case pSlot1: case pSlot2: case pSlot3: case pSlot4: case pSlot5: case pSlot6: case pSlot7:
                return "Which Invocation stands in this place on the ring. Sound travels clockwise round the ring, in at the top and out at the top. An Invocation can stand in the ring once.";
            case pVdDepth:  return "How deep the Void is: the size of the space and how much of the sound is sent into it.";
            case pVdHunger: return "How much the Void eats the dry sound while it is loud. The tail stays and the source is swallowed.";
            case pVdHold:   return "How long the Void keeps what it swallowed. At the top it hangs for many seconds.";
            case pVdBloom:  return "The tail swells in after the sound, as if it was coming back from a long way off.";
            case pVdDark:   return "How much of the highs the Void absorbs. Low is bright, high is dark.";
            case pVdMix:    return "Dry to Void.";
            case pEcTime:   return "The time between the ghosts.";
            case pEcSpawn:  return "How hard a hit must be to spawn ghosts. At 0 everything echoes, like an ordinary delay. Higher and only the hits are echoed.";
            case pEcLife:   return "How many ghosts follow and how long they last.";
            case pEcDrift:  return "Every ghost ages: it drifts in pitch more and more the later it comes.";
            case pEcDecay:  return "Older ghosts also dull and break up into noise.";
            case pEcMix:    return "Dry to ghosts.";
            case pCoDrive:  return "How hard the sound pushes into the damaged curve.";
            case pCoRot:    return "How fast the curve rots while sound passes through. The more it rots the more broken the sound.";
            case pCoPurify: return "How fast the rot heals when the sound is quiet. The PURIFY button heals it at once.";
            case pCoTone:   return "The highs left after the damage.";
            case pCoMix:    return "Dry to Corruption.";
            case pMnVoices: return "How many voices there are. The number also follows how much is going on in the sound.";
            case pMnUnrest: return "How much the voices drift and argue with each other.";
            case pMnSpread: return "How far across the stereo field the voices stand.";
            case pMnLag:    return "How far behind some of the voices fall.";
            case pMnMix:    return "Dry to choir.";
            case pDsDepth:  return "How far the comb can be dragged.";
            case pDsMass:   return "How heavy the comb is. Heavy bends slowly and keeps moving; light follows at once.";
            case pDsPull:   return "How much the outside force (a Sigil or the Void's Hollow) drags the comb.";
            case pDsFeedback: return "Resonance of the comb. Negative hollows the sound out instead.";
            case pDsMix:    return "Dry to Disturbance.";
            case pPhStages: return "How many all-pass stages: few is gentle, many is deep.";
            case pPhRate:   return "How fast the sound moves between planes.";
            case pPhPlanes: return "How far apart the planes are: the sweep also moves the sound between middle and sides.";
            case pPhDepth:  return "How wide the sweep is.";
            case pPhMix:    return "Dry to Displacement.";
            case pVlAperture: return "How open the Veil is. Closed hides the highs.";
            case pVlHide:   return "How much of the loudest parts of the sound the Veil conceals.";
            case pVlColour: return "The tint of what is left: dark to bright.";
            case pVlFocus:  return "How selective the Veil is: only the very loudest band, or many.";
            case pVlMix:    return "Dry to Veil.";
            case pFgSource: return "Where the grains come from: the sound going through (0), or the ghosts of the Echo (100).";
            case pFgSize:   return "How long each fragment is.";
            case pFgDensity: return "How many fragments there are.";
            case pFgScatter: return "How far back in time the fragments are taken from, and how widely they are placed.";
            case pFgPitch:  return "Pitch of the fragments, in semitones.";
            case pFgMix:    return "Dry to fragments.";
            case pSpThresh: return "Where Suppression begins to hold the sound back.";
            case pSpRatio:  return "How hard it holds.";
            case pSpAttack: return "How quickly it grips.";
            case pSpRelease: return "How quickly it lets go.";
            case pSpRestraint: return "How much of the effect is applied.";
            case pSpTarget: return "What is restrained: the whole Ritual, or the effect of just one Invocation, with the detector listening to that Invocation.";
            case pMix:      return "Dry to the whole Ritual.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            default: break;
        }
        switch (p)
        {
            case pLane0: case pLane1: return "A parallel lane: these Invocations process the input on their own and are added to the ring's sound. An Invocation already standing in the ring is ignored here.";
            case pLaneLevel: return "How loud the parallel lane is added to the ring.";
            case pBleed: return "How much each Invocation is stirred by the Omens of its neighbours on the ring. 0 keeps them apart.";
            case pEclGate: return "How much the Eclipse Sigil opens and closes the other five: at 100% they only act while the Eclipse is open.";
            default: break;
        }
        if (p >= pBind0 && p <= pBind9) return kBindDefs[p - pBind0].text;
        if (p >= pSg0Target && p <= pSg5Rate)
        {
            switch ((p - pSg0Target) % 3)
            {
                case 0: return "What this Sigil drives.";
                case 1: return "How far it pushes the control, up or down.";
                default: return "How fast the Sigil moves.";
            }
        }
        return "";
    }
}
