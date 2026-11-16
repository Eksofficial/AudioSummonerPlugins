#pragma once

// Conflux parameter table (the Conflux 1.2 to 1.4 contract). Generated once by a script, now edited by hand.
// Order of ParamIndex == order of kParams. Never reorder without changing both.

#include "SkParams.h"
#include <vector>

namespace cfx
{
    inline sk::ParamInfo hidden (sk::ParamInfo p) { p.automatable = false; return p; }   // saved and in presets, not offered to host automation

    enum Inv { iVoid = 0, iEcho, iCorr, iMany, iDist, iDisp, iVeil, iFrag, iSupp, iHalt, iStammer, iRend, iStill, iClang, iAether, iOrbit, iTremor, iReson, iGate, kNumInv };
    constexpr int kSlots = 8, kLanes = 3, kPlaces = kSlots + kLanes, kSigils = 8, kBinds = 22, kMacros = 4, kPadDest = 5, kNumTargets = 90;

    // slot / lane values: 0 = empty, otherwise Inv + 1
    inline const char* const kSlotNames[] = { "Empty", "The Void", "The Echo", "Decay", "The Many", "Disturbance", "Displacement", "The Veil", "Fragmentation", "Suppression", "The Halt", "The Stammer", "Rend", "Stillness", "Clang", "Aether", "Orbit", "Tremor", "Resonators", "Gate" };
    inline const char* const kInvNames[kNumInv] = { "The Void", "The Echo", "Decay", "The Many", "Disturbance", "Displacement", "The Veil", "Fragmentation", "Suppression", "The Halt", "The Stammer", "Rend", "Stillness", "Clang", "Aether", "Orbit", "Tremor", "Resonators", "Gate" };
    inline const char* const kInvFns[kNumInv] = { "Reverb", "Delay", "Distortion", "Chorus", "Flanger", "Phaser", "Filter", "Granular", "Compressor", "Tape stop", "Stutter", "Buffer mangler", "Stretch and freeze", "Ring mod", "Shimmer", "Auto-pan", "Tremolo", "Tuned bodies", "Gate" };
    inline const char* const kInvKeys[kNumInv] = { "void", "echo", "corr", "many", "dist", "disp", "veil", "frag", "supp", "halt", "stammer", "rend", "still", "clang", "aether", "orbit", "tremor", "reson", "gate" };
    inline const char* const kInvDisc[kNumInv] = { "Space", "Space", "Matter", "Form", "Form", "Form", "Form", "Time", "Matter", "Time", "Time", "Time", "Time", "Matter", "Space", "Space", "Form", "Matter", "Matter" };   // Space, Time, Matter, Form
    inline const char* const kDisciplines[4] = { "Space", "Time", "Matter", "Form" };
    inline const char* const kOmenNames[kNumInv][2] = { { "Hollow", "Hunger" }, { "Ghosts", "Age" }, { "Rot", "Spark" }, { "Crowd", "Unrest" }, { "Bend", "Pull" }, { "Plane", "Drift" }, { "Concealed", "Aperture" }, { "Shards", "Spill" }, { "Weight", "Breath" }, { "Slowing", "Wow" }, { "Repeat", "Stack" }, { "Tear", "Scratch" }, { "Hold", "Smear" }, { "Ring", "Pitch" }, { "Rise", "Glow" }, { "Angle", "Sweep" }, { "Pulse", "Depth" }, { "Ring", "Glow" }, { "Open", "Chatter" } };
    // Omen sources for the Augur Sigil: "Auto" then every Invocation's two Omens
    inline const char* const kOmenSources[] = { "Auto (all Omens)", "Void: Hollow", "Void: Hunger", "Echo: Ghosts", "Echo: Age", "Decay: Rot", "Decay: Spark", "Many: Crowd", "Many: Unrest", "Disturbance: Bend", "Disturbance: Pull", "Displacement: Plane", "Displacement: Drift", "Veil: Concealed", "Veil: Aperture", "Fragmentation: Shards", "Fragmentation: Spill", "Suppression: Weight", "Suppression: Breath", "Halt: Slowing", "Halt: Wow", "Stammer: Repeat", "Stammer: Stack", "Rend: Tear", "Rend: Scratch", "Stillness: Hold", "Stillness: Smear", "Clang: Ring", "Clang: Pitch", "Aether: Rise", "Aether: Glow", "Orbit: Angle", "Orbit: Sweep", "Tremor: Pulse", "Tremor: Depth", "Resonators: Ring", "Resonators: Glow", "Gate: Open", "Gate: Chatter" };
    inline const char* const kSuppTargets[] = { "Whole Ritual", "The Void", "The Echo", "Decay", "The Many", "Disturbance", "Displacement", "The Veil", "Fragmentation" };   // value t >= 1 restrains Inv t - 1 (Void .. Fragmentation); the time and matter Invocations cannot be targeted
    inline const char* const kSigilNames[kSigils] = { "Heartbeat", "Famine", "Whisper", "Eclipse", "Pact", "Tide", "Augur", "Scribe" };

    // what each Sigil does (the hover text of its card)
    inline const char* const kSigilDesc[kSigils] = {
        "Heartbeat follows how loud your sound is: it rises with every hit and falls in the gaps. Use it to make a control breathe with the playing.",
        "Famine builds while the sound is quiet and drains while it plays: a control that grows hungrier the longer there is silence.",
        "Whisper drifts to a new random value now and then and glides there: a slow, unpredictable wander.",
        "Eclipse is a slow, smooth swell, closing and opening like an eclipse. With Eclipse Gate on, the other Sigils only act while it is open.",
        "Pact follows your sound's loudness together with the Omens of the Invocations in the ring, so it moves with what the Ritual is doing.",
        "Tide is a steady wave, rising and falling at the Rate (free, or on the beat).",
        "Augur follows one Omen, a live value an Invocation publishes about itself (for example the Void's Hollow). Choose which one in the Augur's source.",
        "Scribe plays a curve you draw, over and over, at the Rate (free, or on the beat).",
    };    inline const char* const kSigilShapes[] = { "Smooth", "Random", "Step", "Curve" };
    inline const char* const kMacroNames[kMacros] = { "Wreck", "Morph", "Mangle", "Drown" };
    inline const char* const kPadAxes[] = { "X", "Y", "X + Y" };
    inline const char* const kSyncNames[] = { "Free", "1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/4T", "1/8T", "1/16T", "1/4.", "1/8." };
    constexpr int kNumSyncs = 12;
    inline const char* const kNoteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    inline const char* const kScaleNames[] = { "Minor", "Major", "Dorian", "Fifths", "Whole Tone", "Chromatic" };
    inline const char* const kDecayModes[] = { "Curve", "Bits", "Circuit", "Fold", "Mangle" };
    inline const char* const kHaltModes[] = { "Manual", "Tape Stop", "Reverse", "Fwd-Rev" };
    inline const char* const kPatShapes[] = { "Gate", "Rise", "Fall", "Pulse" };
    inline const char* const kPatDrives[] = { "Off", "Stammer steps", "Halt stops", "Tremor shape", "Any control" };
    constexpr int kPatterns = 3, kPatFields = 6;
    inline const char* const kStamDivs[] = { "1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T" };
    inline const char* const kStamTrigs[] = { "Always", "On Hits", "Switch" };
    inline const char* const kStamLens[] = { "16", "32", "48", "64" };
    inline const char* const kRendZones[] = { "1", "2", "3", "4", "5", "6", "7" };
    inline const char* const kRendModes[] = { "Reverse", "Skip", "Tear", "Bit Shift", "Pitch Drop", "Freeze" };
    inline const char* const kAetherIntervals[] = { "Octave", "Fifth", "Octave + Fifth", "Two Octaves" };
    inline const char* const kOrbitShapes[] = { "Sine", "Triangle", "Square", "Random" };
    inline const char* const kTremShapes[] = { "Sine", "Square", "Saw", "Random" };
    inline const char* const kResBodies[] = { "Bell", "Chamber", "Strings" };
    // what a Sigil, macro or pad axis can drive: [0] = nothing, [i + 1] = kTargetParam[i]
    inline const char* const kTargets[kNumTargets + 1] = { "None",
        "Void: Depth",
        "Void: Hunger",
        "Void: Hold",
        "Void: Bloom",
        "Void: Dark",
        "Echo: Time",
        "Echo: Spawn",
        "Echo: Lifespan",
        "Echo: Drift",
        "Echo: Wither",
        "Decay: Drive",
        "Decay: Rot",
        "Decay: Purify",
        "Decay: Tone",
        "Many: Voices",
        "Many: Unrest",
        "Many: Spread",
        "Many: Lag",
        "Disturbance: Depth",
        "Disturbance: Mass",
        "Disturbance: Pull",
        "Disturbance: Feedback",
        "Displacement: Stages",
        "Displacement: Rate",
        "Displacement: Planes",
        "Displacement: Depth",
        "Veil: Aperture",
        "Veil: Hide",
        "Veil: Colour",
        "Veil: Focus",
        "Fragmentation: Source",
        "Fragmentation: Size",
        "Fragmentation: Density",
        "Fragmentation: Scatter",
        "Fragmentation: Pitch",
        "Suppression: Threshold",
        "Suppression: Ratio",
        "Suppression: Attack",
        "Suppression: Release",
        "Suppression: Restraint",
        "Halt: Speed",
        "Halt: Stop Time",
        "Halt: Wow",
        "Halt: Flutter",
        "Stammer: Slice",
        "Stammer: Pitch Step",
        "Stammer: Gate",
        "Rend: Tear",
        "Rend: Scratch",
        "Rend: Rate",
        "Stillness: Stretch",
        "Stillness: Grain",
        "Stillness: Smear",
        "Stillness: Pitch",
        "Clang: Tune",
        "Clang: Partials",
        "Clang: Colour",
        "Clang: Follow",
        "Clang: Decay",
        "Aether: Rise",
        "Aether: Shine",
        "Aether: Decay",
        "Aether: Size",
        "Aether: Dark",
        "Orbit: Rate",
        "Orbit: Width",
        "Orbit: Phase",
        "Tremor: Rate",
        "Tremor: Depth",
        "Tremor: Offset",
        "Resonators: Ring",
        "Resonators: Damp",
        "Gate: Threshold",
        "Gate: Hold",
        "Gate: Release",
        "Gate: Range",
        "Gate: Look",
        "Sigil: Heartbeat Rate",
        "Sigil: Famine Rate",
        "Sigil: Whisper Rate",
        "Sigil: Eclipse Rate",
        "Sigil: Pact Rate",
        "Sigil: Tide Rate",
        "Sigil: Augur Rate",
        "Sigil: Scribe Rate",
        "Master: Low",
        "Master: Mid",
        "Master: High",
        "Master: Pan",
        "Master: Width" };

    enum ParamIndex
    {
        pSlot0, pSlot1, pSlot2, pSlot3, pSlot4, pSlot5, pSlot6, pSlot7,
        pLane0, pLane1, pLane2, pVdDepth,
        pVdHunger, pVdHold, pVdBloom, pVdDark, pVdMix, pEcTime, pEcSpawn, pEcLife,
        pEcDrift, pEcDecay, pEcMix, pEcSync, pCoDrive, pCoRot, pCoPurify, pCoTone,
        pCoMix, pCoMode, pCoBias, pCoCrush, pCoFold, pMnVoices, pMnUnrest, pMnSpread,
        pMnLag, pMnMix, pMnHarm, pMnKey, pMnScale, pMnDetune, pDsDepth, pDsMass,
        pDsPull, pDsFeedback, pDsMix, pDsSync, pPhStages, pPhRate, pPhPlanes, pPhDepth,
        pPhMix, pPhSync, pVlAperture, pVlHide, pVlColour, pVlFocus, pVlMix, pFgSource,
        pFgSize, pFgDensity, pFgScatter, pFgPitch, pFgMix, pFgReverse, pFgFreeze, pFgScramble,
        pSpThresh, pSpRatio, pSpAttack, pSpRelease, pSpRestraint, pSpTarget, pHtSpeed, pHtStop,
        pHtMode, pHtWow, pHtFlutter, pHtMix, pHtSwitch, pHtWind, pHtUseSeq, pHtSeq,
        pStDiv, pStSlice, pStPitch, pStGate, pStTrig, pStMix, pStSwitch, pStSwing,
        pStUseSeq, pStLen, pStSeq0, pStSeq1, pStSeq2, pStSeq3, pRdZone, pRdMode,
        pRdTear, pRdScratch, pRdRate, pRdMix, pRdBits, pRdSmear, pRdSync, pSlStretch,
        pSlFreeze, pSlGrain, pSlSmear, pSlPitch, pSlMix, pSlSync, pSlPos, pSlWidth,
        pClTune, pClPartials, pClColour, pClFollow, pClDecay, pClMix, pClFine, pClSpread,
        pClStrike, pAeRise, pAeShine, pAeDecay, pAeSize, pAeDark, pAeMix, pAeInterval,
        pAePre, pAeWidth, pOrRate, pOrSync, pOrWidth, pOrShape, pOrPhase, pOrMix,
        pOrSmooth, pOrOffset, pTrRate, pTrSync, pTrDepth, pTrShape, pTrOffset, pTrMix,
        pTrSmooth, pTrUseSeq, pTrSeq, pRsBody, pRsKey, pRsScale, pRsRing, pRsDamp,
        pRsMix, pRsSpread, pRsDetune, pRsExcite, pGtThresh, pGtHold, pGtRelease, pGtRange,
        pGtLook, pGtMix, pGtFilter, pGtFlip, pBind0, pBind1, pBind2, pBind3,
        pBind4, pBind5, pBind6, pBind7, pBind8, pBind9, pBind10, pBind11,
        pBind12, pBind13, pBind14, pBind15, pBind16, pBind17, pBind18, pBind19,
        pBind20, pBind21, pSg0T1, pSg0D1, pSg0T2, pSg0D2, pSg0T3, pSg0D3,
        pSg0Rate, pSg0Shape, pSg0Sync, pSg1T1, pSg1D1, pSg1T2, pSg1D2, pSg1T3,
        pSg1D3, pSg1Rate, pSg1Shape, pSg1Sync, pSg2T1, pSg2D1, pSg2T2, pSg2D2,
        pSg2T3, pSg2D3, pSg2Rate, pSg2Shape, pSg2Sync, pSg3T1, pSg3D1, pSg3T2,
        pSg3D2, pSg3T3, pSg3D3, pSg3Rate, pSg3Shape, pSg3Sync, pSg4T1, pSg4D1,
        pSg4T2, pSg4D2, pSg4T3, pSg4D3, pSg4Rate, pSg4Shape, pSg4Sync, pSg5T1,
        pSg5D1, pSg5T2, pSg5D2, pSg5T3, pSg5D3, pSg5Rate, pSg5Shape, pSg5Sync,
        pSg6T1, pSg6D1, pSg6T2, pSg6D2, pSg6T3, pSg6D3, pSg6Rate, pSg6Shape,
        pSg6Sync, pSg7T1, pSg7D1, pSg7T2, pSg7D2, pSg7T3, pSg7D3, pSg7Rate,
        pSg7Shape, pSg7Sync, pSgOmenSrc, pSgCurve0, pSgCurve1, pSgCurve2, pSgCurve3, pSgCurve4,
        pSgCurve5, pSgCurve6, pSgCurve7, pMacro0, pMc0T1, pMc0D1, pMc0T2, pMc0D2,
        pMacro1, pMc1T1, pMc1D1, pMc1T2, pMc1D2, pMacro2, pMc2T1, pMc2D1,
        pMc2T2, pMc2D2, pMacro3, pMc3T1, pMc3D1, pMc3T2, pMc3D2, pPadX,
        pPadY, pPd0T, pPd0D, pPd0Axis, pPd1T, pPd1D, pPd1Axis, pPd2T,
        pPd2D, pPd2Axis, pPd3T, pPd3D, pPd3Axis, pPd4T, pPd4D, pPd4Axis,
        pMasLow, pMasMid, pMasHigh, pMasMidFreq, pMasPan, pMasWidth, pLink, pSyncHost,
        pBpm, pLaneLevel, pBleed, pEclGate, pMix, pOutput, pCeiling,
        // 1.7: three step Patterns, independent of any Invocation
        pPt0Mask, pPt0Drive, pPt0Target, pPt0Depth, pPt0Div, pPt0Smooth,
        pPt1Mask, pPt1Drive, pPt1Target, pPt1Depth, pPt1Div, pPt1Smooth,
        pPt2Mask, pPt2Drive, pPt2Target, pPt2Depth, pPt2Div, pPt2Smooth,
        // 1.11: each Pattern gets a Length, a Rotation, a Chance and a Shape (four each; defaults leave the old Patterns as they were)
        pPx0Len, pPx0Rot, pPx0Chance, pPx0Shape,
        pPx1Len, pPx1Rot, pPx1Chance, pPx1Shape,
        pPx2Len, pPx2Rot, pPx2Chance, pPx2Shape,
        // 1.13: Match Loudness
        pMatch,
        kNumParams
    };

    inline const int kTargetParam[kNumTargets] = {
        pVdDepth, pVdHunger, pVdHold, pVdBloom, pVdDark, pEcTime,
        pEcSpawn, pEcLife, pEcDrift, pEcDecay, pCoDrive, pCoRot,
        pCoPurify, pCoTone, pMnVoices, pMnUnrest, pMnSpread, pMnLag,
        pDsDepth, pDsMass, pDsPull, pDsFeedback, pPhStages, pPhRate,
        pPhPlanes, pPhDepth, pVlAperture, pVlHide, pVlColour, pVlFocus,
        pFgSource, pFgSize, pFgDensity, pFgScatter, pFgPitch, pSpThresh,
        pSpRatio, pSpAttack, pSpRelease, pSpRestraint, pHtSpeed, pHtStop,
        pHtWow, pHtFlutter, pStSlice, pStPitch, pStGate, pRdTear,
        pRdScratch, pRdRate, pSlStretch, pSlGrain, pSlSmear, pSlPitch,
        pClTune, pClPartials, pClColour, pClFollow, pClDecay, pAeRise,
        pAeShine, pAeDecay, pAeSize, pAeDark, pOrRate, pOrWidth,
        pOrPhase, pTrRate, pTrDepth, pTrOffset, pRsRing, pRsDamp,
        pGtThresh, pGtHold, pGtRelease, pGtRange, pGtLook, pSg0Rate,
        pSg1Rate, pSg2Rate, pSg3Rate, pSg4Rate, pSg5Rate, pSg6Rate,
        pSg7Rate, pMasLow, pMasMid, pMasHigh, pMasPan, pMasWidth };
    // (the value of a target choice for a parameter, usable for the defaults below; 0 = none)
    inline int defaultTarget (int param)
    {
        for (int i = 0; i < kNumTargets; ++i) if (kTargetParam[i] == param) return i + 1;
        return 0;
    }

    enum Command { cmdPurify = 0 };

    // the controls of each Invocation as the drawer shows them: main (up to 6, the last is usually Mix) and extra (the MORE page)
    struct InvControls { int n; int p[6]; int nx; int x[4]; };
    inline const InvControls kControls[kNumInv] = {
        { 6, { pVdDepth, pVdHunger, pVdHold, pVdBloom, pVdDark, pVdMix }, 0, { 0, 0, 0, 0 } },   // The Void
        { 6, { pEcTime, pEcSpawn, pEcLife, pEcDrift, pEcDecay, pEcMix }, 1, { pEcSync, 0, 0, 0 } },   // The Echo
        { 5, { pCoDrive, pCoRot, pCoPurify, pCoTone, pCoMix, 0 }, 4, { pCoMode, pCoBias, pCoCrush, pCoFold } },   // Decay
        { 5, { pMnVoices, pMnUnrest, pMnSpread, pMnLag, pMnMix, 0 }, 4, { pMnHarm, pMnKey, pMnScale, pMnDetune } },   // The Many
        { 5, { pDsDepth, pDsMass, pDsPull, pDsFeedback, pDsMix, 0 }, 1, { pDsSync, 0, 0, 0 } },   // Disturbance
        { 5, { pPhStages, pPhRate, pPhPlanes, pPhDepth, pPhMix, 0 }, 1, { pPhSync, 0, 0, 0 } },   // Displacement
        { 5, { pVlAperture, pVlHide, pVlColour, pVlFocus, pVlMix, 0 }, 0, { 0, 0, 0, 0 } },   // The Veil
        { 6, { pFgSource, pFgSize, pFgDensity, pFgScatter, pFgPitch, pFgMix }, 3, { pFgReverse, pFgFreeze, pFgScramble, 0 } },   // Fragmentation
        { 6, { pSpThresh, pSpRatio, pSpAttack, pSpRelease, pSpRestraint, pSpTarget }, 0, { 0, 0, 0, 0 } },   // Suppression
        { 6, { pHtSpeed, pHtStop, pHtMode, pHtWow, pHtFlutter, pHtMix }, 3, { pHtSwitch, pHtWind, pHtUseSeq, 0 } },   // The Halt
        { 6, { pStDiv, pStSlice, pStPitch, pStGate, pStTrig, pStMix }, 3, { pStSwitch, pStSwing, pStUseSeq, 0 } },   // The Stammer
        { 6, { pRdZone, pRdMode, pRdTear, pRdScratch, pRdRate, pRdMix }, 3, { pRdBits, pRdSmear, pRdSync, 0 } },   // Rend
        { 6, { pSlStretch, pSlFreeze, pSlGrain, pSlSmear, pSlPitch, pSlMix }, 3, { pSlSync, pSlPos, pSlWidth, 0 } },   // Stillness
        { 6, { pClTune, pClPartials, pClColour, pClFollow, pClDecay, pClMix }, 3, { pClFine, pClSpread, pClStrike, 0 } },   // Clang
        { 6, { pAeRise, pAeShine, pAeDecay, pAeSize, pAeDark, pAeMix }, 3, { pAeInterval, pAePre, pAeWidth, 0 } },   // Aether
        { 6, { pOrRate, pOrSync, pOrWidth, pOrShape, pOrPhase, pOrMix }, 2, { pOrSmooth, pOrOffset, 0, 0 } },   // Orbit
        { 6, { pTrRate, pTrSync, pTrDepth, pTrShape, pTrOffset, pTrMix }, 2, { pTrSmooth, pTrUseSeq, 0, 0 } },   // Tremor
        { 6, { pRsBody, pRsKey, pRsScale, pRsRing, pRsDamp, pRsMix }, 3, { pRsSpread, pRsDetune, pRsExcite, 0 } },   // Resonators
        { 6, { pGtThresh, pGtHold, pGtRelease, pGtRange, pGtLook, pGtMix }, 2, { pGtFilter, pGtFlip, 0, 0 } },   // Gate
    };
    inline int mixParam (int inv)
    {
        static const int m[kNumInv] = { pVdMix, pEcMix, pCoMix, pMnMix, pDsMix, pPhMix, pVlMix, pFgMix, -1, pHtMix, pStMix, pRdMix, pSlMix, pClMix, pAeMix, pOrMix, pTrMix, pRsMix, pGtMix };
        return m[inv];
    }
    // the control a neighbour's Omen nudges (never a Mix, never a delay time)
    inline int bleedParam (int inv)
    {
        static const int b[kNumInv] = { pVdDepth, pEcDrift, pCoDrive, pMnUnrest, pDsDepth, pPhDepth, pVlHide, pFgDensity, pSpRestraint, pHtWow, pStGate, pRdTear, pSlSmear, pClColour, pAeShine, pOrWidth, pTrDepth, pRsRing, pGtRange };
        return b[inv];
    }

    struct BindDef { int from, to; const char* name; const char* text; };
    inline const BindDef kBindDefs[kBinds] = {
        { iEcho, iVoid, "Echo to Void", "Each repeat falls deeper into the Void as it ages." },
        { iCorr, iVeil, "Decay to Veil", "Rot eats the Veil's top end over time." },
        { iFrag, iMany, "Fragmentation to The Many", "Every grain stirs another voice and adds to the unrest." },
        { iSupp, iVoid, "Suppression to Void", "The Void inhales whenever the restrained sound is loud." },
        { iEcho, iFrag, "Echo to Fragmentation", "Grains are taken from the live ghosts." },
        { iVoid, iDist, "Void to Disturbance", "Hollow pulls the comb." },
        { iCorr, iEcho, "Decay to Echo", "Ghosts inherit the damage and rot faster." },
        { iMany, iDisp, "The Many to Displacement", "The choir spreads across the planes." },
        { iVeil, iSupp, "Veil to Suppression", "What the Veil conceals, Suppression restrains harder." },
        { iDisp, iVoid, "Displacement to Void", "The plane the sound sits in sets the Void's width." },
        { iHalt, iVoid, "The Halt to Void", "The slowing sound pulls the Void tight." },
        { iStammer, iFrag, "The Stammer to Fragmentation", "Each repeat feeds a grain." },
        { iRend, iCorr, "Rend to Decay", "A tear adds rot." },
        { iEcho, iClang, "Echo to Clang", "The ghosts set the bell's pitch." },
        { iVoid, iAether, "Void to Aether", "Hollow feeds the rise." },
        { iClang, iReson, "Clang to Resonators", "The bell rings the chamber." },
        { iDisp, iOrbit, "Displacement to Orbit", "The plane sets the angle." },
        { iSupp, iGate, "Suppression to Gate", "What Suppression holds back, the Gate closes on." },
        { iEcho, iStill, "Echo to Stillness", "The ghosts are what it holds." },
        { iMany, iOrbit, "The Many to Orbit", "The choir spreads around you." },
        { iStill, iAether, "Stillness to Aether", "The held sound feeds the rise." },
        { iOrbit, iTremor, "Orbit to Tremor", "The angle sets the tremor phase." },
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("slot1", "Slot 1", kSlotNames, 2),   // pSlot0
        sk::choice ("slot2", "Slot 2", kSlotNames, 1),   // pSlot1
        sk::choice ("slot3", "Slot 3", kSlotNames, 7),   // pSlot2
        sk::choice ("slot4", "Slot 4", kSlotNames, 4),   // pSlot3
        sk::choice ("slot5", "Slot 5", kSlotNames, 9),   // pSlot4
        sk::choice ("slot6", "Slot 6", kSlotNames, 0),   // pSlot5
        sk::choice ("slot7", "Slot 7", kSlotNames, 0),   // pSlot6
        sk::choice ("slot8", "Slot 8", kSlotNames, 0),   // pSlot7
        sk::choice ("lane1", "Lane 1", kSlotNames, 0),   // pLane0
        sk::choice ("lane2", "Lane 2", kSlotNames, 0),   // pLane1
        sk::choice ("lane3", "Lane 3", kSlotNames, 0),   // pLane2
        sk::cont ("voidDepth",  "Void Depth",   0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pVdDepth
        sk::cont ("voidHunger", "Void Hunger",  0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pVdHunger
        sk::cont ("voidHold",   "Void Hold",    0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),   // pVdHold
        sk::cont ("voidBloom",  "Void Bloom",   0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),   // pVdBloom
        sk::cont ("voidDark",   "Void Dark",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pVdDark
        sk::cont ("voidMix",    "Void Mix",     0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),   // pVdMix
        sk::cont ("echoTime",   "Echo Time",    40.0f, 1500.0f, 1.0f, 320.0f, 0, "ms", 300.0f),   // pEcTime
        sk::cont ("echoSpawn",  "Echo Spawn",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),   // pEcSpawn
        sk::cont ("echoLife",   "Echo Lifespan", 0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),   // pEcLife
        sk::cont ("echoDrift",  "Echo Drift",   0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),   // pEcDrift
        sk::cont ("echoDecay",  "Echo Wither",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),   // pEcDecay
        sk::cont ("echoMix",    "Echo Mix",     0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pEcMix
        sk::choice ("echoSync", "Echo Sync", kSyncNames, 0),   // pEcSync
        sk::cont ("corrDrive",  "Decay Drive",  0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),   // pCoDrive
        sk::cont ("corrRot",    "Decay Rot",    0.0f, 100.0f, 1.0f, 12.0f, 0, "%"),   // pCoRot
        sk::cont ("corrPurify", "Decay Purify", 0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),   // pCoPurify
        sk::cont ("corrTone",   "Decay Tone",   0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pCoTone
        sk::cont ("corrMix",    "Decay Mix",    0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),   // pCoMix
        sk::choice ("corrMode", "Decay Mode", kDecayModes, 0),   // pCoMode
        sk::cont ("corrBias", "Decay Bias", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pCoBias
        sk::cont ("corrCrush", "Decay Crush", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),   // pCoCrush
        sk::cont ("corrFold", "Decay Fold", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),   // pCoFold
        sk::cont ("manyVoices", "Many Voices", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pMnVoices
        sk::cont ("manyUnrest", "Many Unrest", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pMnUnrest
        sk::cont ("manySpread", "Many Spread", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),   // pMnSpread
        sk::cont ("manyLag",    "Many Lag",    0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),   // pMnLag
        sk::cont ("manyMix",    "Many Mix",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pMnMix
        sk::cont ("manyHarm", "Many Harmonise", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pMnHarm
        sk::choice ("manyKey", "Many Key", kNoteNames, 0),   // pMnKey
        sk::choice ("manyScale", "Many Scale", kScaleNames, 0),   // pMnScale
        sk::cont ("manyDetune", "Many Detune", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),   // pMnDetune
        sk::cont ("distDepth",    "Disturbance Depth",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pDsDepth
        sk::cont ("distMass",     "Disturbance Mass",     0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),   // pDsMass
        sk::cont ("distPull",     "Disturbance Pull",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pDsPull
        sk::cont ("distFeedback", "Disturbance Feedback", -100.0f, 100.0f, 1.0f, 30.0f, 0, "%"),   // pDsFeedback
        sk::cont ("distMix",      "Disturbance Mix",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pDsMix
        sk::choice ("distSync", "Disturbance Sync", kSyncNames, 0),   // pDsSync
        sk::cont ("dispStages", "Displacement Stages", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pPhStages
        sk::cont ("dispRate",   "Displacement Rate",   0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),   // pPhRate
        sk::cont ("dispPlanes", "Displacement Planes", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pPhPlanes
        sk::cont ("dispDepth",  "Displacement Depth",  0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pPhDepth
        sk::cont ("dispMix",    "Displacement Mix",    0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pPhMix
        sk::choice ("dispSync", "Displacement Sync", kSyncNames, 0),   // pPhSync
        sk::cont ("veilAperture", "Veil Aperture", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),   // pVlAperture
        sk::cont ("veilHide",     "Veil Hide",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pVlHide
        sk::cont ("veilColour",   "Veil Colour",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pVlColour
        sk::cont ("veilFocus",    "Veil Focus",    0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pVlFocus
        sk::cont ("veilMix",      "Veil Mix",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),   // pVlMix
        sk::cont ("fragSource",  "Fragmentation Source",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pFgSource
        sk::cont ("fragSize",    "Fragmentation Size",    0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),   // pFgSize
        sk::cont ("fragDensity", "Fragmentation Density", 0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),   // pFgDensity
        sk::cont ("fragScatter", "Fragmentation Scatter", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pFgScatter
        sk::cont ("fragPitch",   "Fragmentation Pitch",   -12.0f, 12.0f, 0.1f, 0.0f, 1, "st"),   // pFgPitch
        sk::cont ("fragMix",     "Fragmentation Mix",     0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),   // pFgMix
        sk::cont ("fragReverse", "Fragmentation Reverse", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pFgReverse
        sk::toggle ("fragFreeze", "Fragmentation Freeze", false),   // pFgFreeze
        sk::cont ("fragScramble", "Fragmentation Scramble", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pFgScramble
        sk::cont   ("suppThresh",    "Suppression Threshold", -40.0f, 0.0f, 0.1f, -18.0f, 1, "dB"),   // pSpThresh
        sk::cont   ("suppRatio",     "Suppression Ratio",     1.0f, 20.0f, 0.1f, 4.0f, 1, ":1", 4.0f),   // pSpRatio
        sk::cont   ("suppAttack",    "Suppression Attack",    0.1f, 100.0f, 0.1f, 8.0f, 1, "ms", 10.0f),   // pSpAttack
        sk::cont   ("suppRelease",   "Suppression Release",   20.0f, 1000.0f, 1.0f, 180.0f, 0, "ms", 200.0f),   // pSpRelease
        sk::cont   ("suppRestraint", "Suppression Restraint", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),   // pSpRestraint
        sk::choice ("suppTarget",    "Suppression Target",    kSuppTargets, 0),   // pSpTarget
        sk::cont ("haltSpeed", "Halt Speed", -100.0f, 100.0f, 1.0f, 100.0f, 0, "%"),   // pHtSpeed
        sk::cont ("haltStop", "Halt Stop Time", 0.05f, 4.0f, 0.01f, 0.8f, 2, "s", 0.7f),   // pHtStop
        sk::choice ("haltMode", "Halt Mode", kHaltModes, 1),   // pHtMode
        sk::cont ("haltWow", "Halt Wow", 0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),   // pHtWow
        sk::cont ("haltFlutter", "Halt Flutter", 0.0f, 100.0f, 1.0f, 10.0f, 0, "%"),   // pHtFlutter
        sk::cont ("haltMix", "Halt Mix", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),   // pHtMix
        sk::toggle ("haltSwitch", "Halt Stop Switch", false),   // pHtSwitch
        sk::cont ("haltWind", "Halt Wind-up Time", 0.05f, 4.0f, 0.01f, 0.6f, 2, "s", 0.7f),   // pHtWind
        sk::toggle ("haltUseSeq", "Halt Use Sequence", false),   // pHtUseSeq
        hidden (sk::cont ("haltSeq", "Halt Sequence", 0.0f, 65535.0f, 1.0f, 0.0f, 0, "")),   // pHtSeq
        sk::choice ("stamDiv", "Stammer Division", kStamDivs, 1),   // pStDiv
        sk::cont ("stamSlice", "Stammer Slice", 10.0f, 100.0f, 1.0f, 100.0f, 0, "%"),   // pStSlice
        sk::cont ("stamPitch", "Stammer Pitch Step", -12.0f, 12.0f, 0.1f, 0.0f, 1, "st"),   // pStPitch
        sk::cont ("stamGate", "Stammer Gate", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pStGate
        sk::choice ("stamTrig", "Stammer Trigger", kStamTrigs, 1),   // pStTrig
        sk::cont ("stamMix", "Stammer Mix", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pStMix
        sk::toggle ("stamSwitch", "Stammer Switch", false),   // pStSwitch
        sk::cont ("stamSwing", "Stammer Swing", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pStSwing
        sk::toggle ("stamUseSeq", "Stammer Use Sequence", false),   // pStUseSeq
        sk::choice ("stamLen", "Stammer Steps", kStamLens, 3),   // pStLen
        hidden (sk::cont ("stamSeq1", "Stammer Sequence 1", 0.0f, 65535.0f, 1.0f, 0.0f, 0, "")),   // pStSeq0
        hidden (sk::cont ("stamSeq2", "Stammer Sequence 2", 0.0f, 65535.0f, 1.0f, 0.0f, 0, "")),   // pStSeq1
        hidden (sk::cont ("stamSeq3", "Stammer Sequence 3", 0.0f, 65535.0f, 1.0f, 0.0f, 0, "")),   // pStSeq2
        hidden (sk::cont ("stamSeq4", "Stammer Sequence 4", 0.0f, 65535.0f, 1.0f, 0.0f, 0, "")),   // pStSeq3
        sk::choice ("rendZone", "Rend Zone", kRendZones, 0),   // pRdZone
        sk::choice ("rendMode", "Rend Mode", kRendModes, 0),   // pRdMode
        sk::cont ("rendTear", "Rend Tear", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pRdTear
        sk::cont ("rendScratch", "Rend Scratch", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pRdScratch
        sk::cont ("rendRate", "Rend Rate", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pRdRate
        sk::cont ("rendMix", "Rend Mix", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pRdMix
        sk::cont ("rendBits", "Rend Bit Shift", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),   // pRdBits
        sk::cont ("rendSmear", "Rend Smear", 0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),   // pRdSmear
        sk::choice ("rendSync", "Rend Sync", kSyncNames, 3),   // pRdSync
        sk::cont ("stillStretch", "Stillness Stretch", 0.25f, 8.0f, 0.01f, 1.0f, 2, "x", 1.0f),   // pSlStretch
        sk::toggle ("stillFreeze", "Stillness Freeze", false),   // pSlFreeze
        sk::cont ("stillGrain", "Stillness Grain", 10.0f, 400.0f, 1.0f, 90.0f, 0, "ms", 80.0f),   // pSlGrain
        sk::cont ("stillSmear", "Stillness Smear", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pSlSmear
        sk::cont ("stillPitch", "Stillness Pitch", -12.0f, 12.0f, 0.1f, 0.0f, 1, "st"),   // pSlPitch
        sk::cont ("stillMix", "Stillness Mix", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),   // pSlMix
        sk::choice ("stillSync", "Stillness Sync", kSyncNames, 0),   // pSlSync
        sk::cont ("stillPos", "Stillness Position", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSlPos
        sk::cont ("stillWidth", "Stillness Width", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pSlWidth
        sk::cont ("clangTune", "Clang Tune", 0.0f, 127.0f, 0.1f, 60.0f, 1, "note"),   // pClTune
        sk::cont ("clangPartials", "Clang Partials", 1.0f, 8.0f, 1.0f, 4.0f, 0, ""),   // pClPartials
        sk::cont ("clangColour", "Clang Colour", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pClColour
        sk::cont ("clangFollow", "Clang Follow", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pClFollow
        sk::cont ("clangDecay", "Clang Decay", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pClDecay
        sk::cont ("clangMix", "Clang Mix", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pClMix
        sk::cont ("clangFine", "Clang Fine", -50.0f, 50.0f, 1.0f, 0.0f, 0, "ct"),   // pClFine
        sk::cont ("clangSpread", "Clang Spread", 0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),   // pClSpread
        sk::cont ("clangStrike", "Clang Strike", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pClStrike
        sk::cont ("aethRise", "Aether Rise", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pAeRise
        sk::cont ("aethShine", "Aether Shine", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pAeShine
        sk::cont ("aethDecay", "Aether Decay", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pAeDecay
        sk::cont ("aethSize", "Aether Size", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pAeSize
        sk::cont ("aethDark", "Aether Dark", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pAeDark
        sk::cont ("aethMix", "Aether Mix", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pAeMix
        sk::choice ("aethInterval", "Aether Interval", kAetherIntervals, 0),   // pAeInterval
        sk::cont ("aethPre", "Aether Pre-delay", 0.0f, 200.0f, 1.0f, 20.0f, 0, "ms"),   // pAePre
        sk::cont ("aethWidth", "Aether Width", 0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),   // pAeWidth
        sk::cont ("orbitRate", "Orbit Rate", 0.05f, 10.0f, 0.01f, 0.5f, 2, "Hz", 1.0f),   // pOrRate
        sk::choice ("orbitSync", "Orbit Sync", kSyncNames, 0),   // pOrSync
        sk::cont ("orbitWidth", "Orbit Width", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),   // pOrWidth
        sk::choice ("orbitShape", "Orbit Shape", kOrbitShapes, 0),   // pOrShape
        sk::cont ("orbitPhase", "Orbit Phase", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pOrPhase
        sk::cont ("orbitMix", "Orbit Mix", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),   // pOrMix
        sk::cont ("orbitSmooth", "Orbit Smooth", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),   // pOrSmooth
        sk::cont ("orbitOffset", "Orbit Offset", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pOrOffset
        sk::cont ("tremRate", "Tremor Rate", 0.1f, 20.0f, 0.01f, 4.0f, 2, "Hz", 3.0f),   // pTrRate
        sk::choice ("tremSync", "Tremor Sync", kSyncNames, 0),   // pTrSync
        sk::cont ("tremDepth", "Tremor Depth", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pTrDepth
        sk::choice ("tremShape", "Tremor Shape", kTremShapes, 0),   // pTrShape
        sk::cont ("tremOffset", "Tremor Offset", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pTrOffset
        sk::cont ("tremMix", "Tremor Mix", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),   // pTrMix
        sk::cont ("tremSmooth", "Tremor Smooth", 0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),   // pTrSmooth
        sk::toggle ("tremUseSeq", "Tremor Use Sequence", false),   // pTrUseSeq
        hidden (sk::cont ("tremSeq", "Tremor Sequence", 0.0f, 65535.0f, 1.0f, 0.0f, 0, "")),   // pTrSeq
        sk::choice ("resBody", "Resonators Body", kResBodies, 0),   // pRsBody
        sk::choice ("resKey", "Resonators Key", kNoteNames, 0),   // pRsKey
        sk::choice ("resScale", "Resonators Scale", kScaleNames, 0),   // pRsScale
        sk::cont ("resRing", "Resonators Ring", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pRsRing
        sk::cont ("resDamp", "Resonators Damp", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pRsDamp
        sk::cont ("resMix", "Resonators Mix", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pRsMix
        sk::cont ("resSpread", "Resonators Spread", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pRsSpread
        sk::cont ("resDetune", "Resonators Detune", 0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),   // pRsDetune
        sk::cont ("resExcite", "Resonators Excite", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pRsExcite
        sk::cont ("gateThresh", "Gate Threshold", -60.0f, 0.0f, 0.1f, -35.0f, 1, "dB"),   // pGtThresh
        sk::cont ("gateHold", "Gate Hold", 0.0f, 500.0f, 1.0f, 40.0f, 0, "ms", 80.0f),   // pGtHold
        sk::cont ("gateRelease", "Gate Release", 5.0f, 1000.0f, 1.0f, 120.0f, 0, "ms", 150.0f),   // pGtRelease
        sk::cont ("gateRange", "Gate Range", -60.0f, 0.0f, 0.1f, -40.0f, 1, "dB"),   // pGtRange
        sk::cont ("gateLook", "Gate Look", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),   // pGtLook
        sk::cont ("gateMix", "Gate Mix", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),   // pGtMix
        sk::cont ("gateFilter", "Gate Filter", 20.0f, 2000.0f, 1.0f, 80.0f, 0, "Hz", 200.0f),   // pGtFilter
        sk::toggle ("gateFlip", "Gate Flip", false),   // pGtFlip
        sk::toggle ("bindEchoVoid", "Bind Echo to Void", true),   // pBind0
        sk::toggle ("bindCorrVeil", "Bind Decay to Veil", true),   // pBind1
        sk::toggle ("bindFragMany", "Bind Fragmentation to The Many", true),   // pBind2
        sk::toggle ("bindSuppVoid", "Bind Suppression to Void", true),   // pBind3
        sk::toggle ("bindEchoFrag", "Bind Echo to Fragmentation", true),   // pBind4
        sk::toggle ("bindVoidDist", "Bind Void to Disturbance", true),   // pBind5
        sk::toggle ("bindCorrEcho", "Bind Decay to Echo", true),   // pBind6
        sk::toggle ("bindManyDisp", "Bind The Many to Displacement", true),   // pBind7
        sk::toggle ("bindVeilSupp", "Bind Veil to Suppression", true),   // pBind8
        sk::toggle ("bindDispVoid", "Bind Displacement to Void", true),   // pBind9
        sk::toggle ("bindHaltVoid", "Bind The Halt to Void", true),   // pBind10
        sk::toggle ("bindStamFrag", "Bind The Stammer to Fragmentation", true),   // pBind11
        sk::toggle ("bindRendCorr", "Bind Rend to Decay", true),   // pBind12
        sk::toggle ("bindEchoClang", "Bind Echo to Clang", true),   // pBind13
        sk::toggle ("bindVoidAether", "Bind Void to Aether", true),   // pBind14
        sk::toggle ("bindClangReson", "Bind Clang to Resonators", true),   // pBind15
        sk::toggle ("bindDispOrbit", "Bind Displacement to Orbit", true),   // pBind16
        sk::toggle ("bindSuppGate", "Bind Suppression to Gate", true),   // pBind17
        sk::toggle ("bindEchoStill", "Bind Echo to Stillness", true),   // pBind18
        sk::toggle ("bindManyOrbit", "Bind The Many to Orbit", true),   // pBind19
        sk::toggle ("bindStillAether", "Bind Stillness to Aether", true),   // pBind20
        sk::toggle ("bindOrbitTrem", "Bind Orbit to Tremor", true),   // pBind21
        sk::choice ("sig1T1", "Heartbeat Target 1", kTargets, 0),   // pSg0T1
        sk::cont ("sig1D1", "Heartbeat Depth 1", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg0D1
        sk::choice ("sig1T2", "Heartbeat Target 2", kTargets, 0),   // pSg0T2
        sk::cont ("sig1D2", "Heartbeat Depth 2", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg0D2
        sk::choice ("sig1T3", "Heartbeat Target 3", kTargets, 0),   // pSg0T3
        sk::cont ("sig1D3", "Heartbeat Depth 3", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg0D3
        sk::cont ("sig1Rate", "Heartbeat Rate", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pSg0Rate
        sk::choice ("sig1Shape", "Heartbeat Shape", kSigilShapes, 0),   // pSg0Shape
        sk::choice ("sig1Sync", "Heartbeat Sync", kSyncNames, 0),   // pSg0Sync
        sk::choice ("sig2T1", "Famine Target 1", kTargets, 0),   // pSg1T1
        sk::cont ("sig2D1", "Famine Depth 1", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg1D1
        sk::choice ("sig2T2", "Famine Target 2", kTargets, 0),   // pSg1T2
        sk::cont ("sig2D2", "Famine Depth 2", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg1D2
        sk::choice ("sig2T3", "Famine Target 3", kTargets, 0),   // pSg1T3
        sk::cont ("sig2D3", "Famine Depth 3", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg1D3
        sk::cont ("sig2Rate", "Famine Rate", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pSg1Rate
        sk::choice ("sig2Shape", "Famine Shape", kSigilShapes, 0),   // pSg1Shape
        sk::choice ("sig2Sync", "Famine Sync", kSyncNames, 0),   // pSg1Sync
        sk::choice ("sig3T1", "Whisper Target 1", kTargets, 0),   // pSg2T1
        sk::cont ("sig3D1", "Whisper Depth 1", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg2D1
        sk::choice ("sig3T2", "Whisper Target 2", kTargets, 0),   // pSg2T2
        sk::cont ("sig3D2", "Whisper Depth 2", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg2D2
        sk::choice ("sig3T3", "Whisper Target 3", kTargets, 0),   // pSg2T3
        sk::cont ("sig3D3", "Whisper Depth 3", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg2D3
        sk::cont ("sig3Rate", "Whisper Rate", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pSg2Rate
        sk::choice ("sig3Shape", "Whisper Shape", kSigilShapes, 0),   // pSg2Shape
        sk::choice ("sig3Sync", "Whisper Sync", kSyncNames, 0),   // pSg2Sync
        sk::choice ("sig4T1", "Eclipse Target 1", kTargets, 0),   // pSg3T1
        sk::cont ("sig4D1", "Eclipse Depth 1", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg3D1
        sk::choice ("sig4T2", "Eclipse Target 2", kTargets, 0),   // pSg3T2
        sk::cont ("sig4D2", "Eclipse Depth 2", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg3D2
        sk::choice ("sig4T3", "Eclipse Target 3", kTargets, 0),   // pSg3T3
        sk::cont ("sig4D3", "Eclipse Depth 3", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg3D3
        sk::cont ("sig4Rate", "Eclipse Rate", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pSg3Rate
        sk::choice ("sig4Shape", "Eclipse Shape", kSigilShapes, 0),   // pSg3Shape
        sk::choice ("sig4Sync", "Eclipse Sync", kSyncNames, 0),   // pSg3Sync
        sk::choice ("sig5T1", "Pact Target 1", kTargets, 0),   // pSg4T1
        sk::cont ("sig5D1", "Pact Depth 1", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg4D1
        sk::choice ("sig5T2", "Pact Target 2", kTargets, 0),   // pSg4T2
        sk::cont ("sig5D2", "Pact Depth 2", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg4D2
        sk::choice ("sig5T3", "Pact Target 3", kTargets, 0),   // pSg4T3
        sk::cont ("sig5D3", "Pact Depth 3", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg4D3
        sk::cont ("sig5Rate", "Pact Rate", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pSg4Rate
        sk::choice ("sig5Shape", "Pact Shape", kSigilShapes, 0),   // pSg4Shape
        sk::choice ("sig5Sync", "Pact Sync", kSyncNames, 0),   // pSg4Sync
        sk::choice ("sig6T1", "Tide Target 1", kTargets, 0),   // pSg5T1
        sk::cont ("sig6D1", "Tide Depth 1", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg5D1
        sk::choice ("sig6T2", "Tide Target 2", kTargets, 0),   // pSg5T2
        sk::cont ("sig6D2", "Tide Depth 2", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg5D2
        sk::choice ("sig6T3", "Tide Target 3", kTargets, 0),   // pSg5T3
        sk::cont ("sig6D3", "Tide Depth 3", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg5D3
        sk::cont ("sig6Rate", "Tide Rate", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pSg5Rate
        sk::choice ("sig6Shape", "Tide Shape", kSigilShapes, 0),   // pSg5Shape
        sk::choice ("sig6Sync", "Tide Sync", kSyncNames, 5),   // pSg5Sync
        sk::choice ("sig7T1", "Augur Target 1", kTargets, 0),   // pSg6T1
        sk::cont ("sig7D1", "Augur Depth 1", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg6D1
        sk::choice ("sig7T2", "Augur Target 2", kTargets, 0),   // pSg6T2
        sk::cont ("sig7D2", "Augur Depth 2", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg6D2
        sk::choice ("sig7T3", "Augur Target 3", kTargets, 0),   // pSg6T3
        sk::cont ("sig7D3", "Augur Depth 3", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg6D3
        sk::cont ("sig7Rate", "Augur Rate", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pSg6Rate
        sk::choice ("sig7Shape", "Augur Shape", kSigilShapes, 0),   // pSg6Shape
        sk::choice ("sig7Sync", "Augur Sync", kSyncNames, 0),   // pSg6Sync
        sk::choice ("sig8T1", "Scribe Target 1", kTargets, 0),   // pSg7T1
        sk::cont ("sig8D1", "Scribe Depth 1", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg7D1
        sk::choice ("sig8T2", "Scribe Target 2", kTargets, 0),   // pSg7T2
        sk::cont ("sig8D2", "Scribe Depth 2", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg7D2
        sk::choice ("sig8T3", "Scribe Target 3", kTargets, 0),   // pSg7T3
        sk::cont ("sig8D3", "Scribe Depth 3", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pSg7D3
        sk::cont ("sig8Rate", "Scribe Rate", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pSg7Rate
        sk::choice ("sig8Shape", "Scribe Shape", kSigilShapes, 3),   // pSg7Shape
        sk::choice ("sig8Sync", "Scribe Sync", kSyncNames, 0),   // pSg7Sync
        sk::choice ("sigOmenSrc", "Augur Sigil Source", kOmenSources, 0),   // pSgOmenSrc
        hidden (sk::cont ("sigCurve1", "Scribe Curve 1", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%")),   // pSgCurve0
        hidden (sk::cont ("sigCurve2", "Scribe Curve 2", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%")),   // pSgCurve1
        hidden (sk::cont ("sigCurve3", "Scribe Curve 3", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%")),   // pSgCurve2
        hidden (sk::cont ("sigCurve4", "Scribe Curve 4", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%")),   // pSgCurve3
        hidden (sk::cont ("sigCurve5", "Scribe Curve 5", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%")),   // pSgCurve4
        hidden (sk::cont ("sigCurve6", "Scribe Curve 6", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%")),   // pSgCurve5
        hidden (sk::cont ("sigCurve7", "Scribe Curve 7", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%")),   // pSgCurve6
        hidden (sk::cont ("sigCurve8", "Scribe Curve 8", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%")),   // pSgCurve7
        sk::cont ("macro1", "Macro Wreck", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pMacro0
        sk::choice ("macro1T1", "Wreck Target 1", kTargets, defaultTarget (pCoDrive)),   // pMc0T1
        sk::cont ("macro1D1", "Wreck Depth 1", -100.0f, 100.0f, 1.0f, 70.0f, 0, "%"),   // pMc0D1
        sk::choice ("macro1T2", "Wreck Target 2", kTargets, defaultTarget (pCoRot)),   // pMc0T2
        sk::cont ("macro1D2", "Wreck Depth 2", -100.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pMc0D2
        sk::cont ("macro2", "Macro Morph", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pMacro1
        sk::choice ("macro2T1", "Morph Target 1", kTargets, defaultTarget (pDsDepth)),   // pMc1T1
        sk::cont ("macro2D1", "Morph Depth 1", -100.0f, 100.0f, 1.0f, 70.0f, 0, "%"),   // pMc1D1
        sk::choice ("macro2T2", "Morph Target 2", kTargets, defaultTarget (pVlHide)),   // pMc1T2
        sk::cont ("macro2D2", "Morph Depth 2", -100.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pMc1D2
        sk::cont ("macro3", "Macro Mangle", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pMacro2
        sk::choice ("macro3T1", "Mangle Target 1", kTargets, defaultTarget (pFgDensity)),   // pMc2T1
        sk::cont ("macro3D1", "Mangle Depth 1", -100.0f, 100.0f, 1.0f, 70.0f, 0, "%"),   // pMc2D1
        sk::choice ("macro3T2", "Mangle Target 2", kTargets, defaultTarget (pRdTear)),   // pMc2T2
        sk::cont ("macro3D2", "Mangle Depth 2", -100.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pMc2D2
        sk::cont ("macro4", "Macro Drown", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pMacro3
        sk::choice ("macro4T1", "Drown Target 1", kTargets, defaultTarget (pVdMix)),   // pMc3T1
        sk::cont ("macro4D1", "Drown Depth 1", -100.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pMc3D1
        sk::choice ("macro4T2", "Drown Target 2", kTargets, defaultTarget (pVdDepth)),   // pMc3T2
        sk::cont ("macro4D2", "Drown Depth 2", -100.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pMc3D2
        sk::cont ("padX", "Pad X", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pPadX
        sk::cont ("padY", "Pad Y", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pPadY
        sk::choice ("pad1T", "Pad Target 1", kTargets, defaultTarget (pVdMix)),   // pPd0T
        sk::cont ("pad1D", "Pad Depth 1", -100.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pPd0D
        sk::choice ("pad1Axis", "Pad Axis 1", kPadAxes, 0),   // pPd0Axis
        sk::choice ("pad2T", "Pad Target 2", kTargets, defaultTarget (pEcMix)),   // pPd1T
        sk::cont ("pad2D", "Pad Depth 2", -100.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pPd1D
        sk::choice ("pad2Axis", "Pad Axis 2", kPadAxes, 1),   // pPd1Axis
        sk::choice ("pad3T", "Pad Target 3", kTargets, defaultTarget (pMnMix)),   // pPd2T
        sk::cont ("pad3D", "Pad Depth 3", -100.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pPd2D
        sk::choice ("pad3Axis", "Pad Axis 3", kPadAxes, 0),   // pPd2Axis
        sk::choice ("pad4T", "Pad Target 4", kTargets, defaultTarget (pDsDepth)),   // pPd3T
        sk::cont ("pad4D", "Pad Depth 4", -100.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pPd3D
        sk::choice ("pad4Axis", "Pad Axis 4", kPadAxes, 1),   // pPd3Axis
        sk::choice ("pad5T", "Pad Target 5", kTargets, defaultTarget (pVlHide)),   // pPd4T
        sk::cont ("pad5D", "Pad Depth 5", -100.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pPd4D
        sk::choice ("pad5Axis", "Pad Axis 5", kPadAxes, 0),   // pPd4Axis
        sk::cont ("masLow", "Master Low", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),   // pMasLow
        sk::cont ("masMid", "Master Mid", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),   // pMasMid
        sk::cont ("masHigh", "Master High", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),   // pMasHigh
        sk::cont ("masMidFreq", "Master Mid Frequency", 200.0f, 5000.0f, 1.0f, 1000.0f, 0, "Hz", 1000.0f),   // pMasMidFreq
        sk::cont ("masPan", "Master Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pMasPan
        sk::cont ("masWidth", "Master Width", 0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),   // pMasWidth
        sk::toggle ("link", "L/R Link", true),   // pLink
        sk::toggle ("syncHost", "Sync To Host", true),   // pSyncHost
        sk::cont ("bpm", "Free Tempo", 40.0f, 240.0f, 0.1f, 120.0f, 1, "BPM"),   // pBpm
        sk::cont   ("laneLevel", "Lane Level", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),   // pLaneLevel
        sk::cont   ("bleed",     "Neighbour Bleed", 0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),   // pBleed
        sk::cont   ("eclGate",   "Eclipse Gate",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pEclGate
        sk::cont ("mix",     "Master Mix", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),   // pMix
        sk::cont ("output",  "Output",     -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),   // pOutput
        sk::cont ("ceiling", "Ceiling",    -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),   // pCeiling
        // the three step Patterns: a 16-step mask, what it drives, the target and depth when it drives a control, the step length, and a smoothing of the edges
        hidden (sk::cont ("pat1Mask", "Pattern 1 Steps", 0.0f, 65535.0f, 1.0f, 0.0f, 0, "")),   // pPt0Mask
        sk::choice ("pat1Drive", "Pattern 1 Drives", kPatDrives, 0),   // pPt0Drive
        sk::choice ("pat1Target", "Pattern 1 Target", kTargets, 0),   // pPt0Target
        sk::cont ("pat1Depth", "Pattern 1 Depth", -100.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pPt0Depth
        sk::choice ("pat1Div", "Pattern 1 Step", kStamDivs, 2),   // pPt0Div
        sk::cont ("pat1Smooth", "Pattern 1 Smooth", 0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),   // pPt0Smooth
        hidden (sk::cont ("pat2Mask", "Pattern 2 Steps", 0.0f, 65535.0f, 1.0f, 0.0f, 0, "")),   // pPt1Mask
        sk::choice ("pat2Drive", "Pattern 2 Drives", kPatDrives, 0),   // pPt1Drive
        sk::choice ("pat2Target", "Pattern 2 Target", kTargets, 0),   // pPt1Target
        sk::cont ("pat2Depth", "Pattern 2 Depth", -100.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pPt1Depth
        sk::choice ("pat2Div", "Pattern 2 Step", kStamDivs, 2),   // pPt1Div
        sk::cont ("pat2Smooth", "Pattern 2 Smooth", 0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),   // pPt1Smooth
        hidden (sk::cont ("pat3Mask", "Pattern 3 Steps", 0.0f, 65535.0f, 1.0f, 0.0f, 0, "")),   // pPt2Mask
        sk::choice ("pat3Drive", "Pattern 3 Drives", kPatDrives, 0),   // pPt2Drive
        sk::choice ("pat3Target", "Pattern 3 Target", kTargets, 0),   // pPt2Target
        sk::cont ("pat3Depth", "Pattern 3 Depth", -100.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pPt2Depth
        sk::choice ("pat3Div", "Pattern 3 Step", kStamDivs, 2),   // pPt2Div
        sk::cont ("pat3Smooth", "Pattern 3 Smooth", 0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),   // pPt2Smooth
        sk::cont ("pat1Len", "Pattern 1 Length", 1.0f, 16.0f, 1.0f, 16.0f, 0, "steps"),   // pPx0Len
        sk::cont ("pat1Rot", "Pattern 1 Rotate", 0.0f, 15.0f, 1.0f, 0.0f, 0, "steps"),   // pPx0Rot
        sk::cont ("pat1Chance", "Pattern 1 Chance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),   // pPx0Chance
        sk::choice ("pat1Shape", "Pattern 1 Shape", kPatShapes, 0),   // pPx0Shape
        sk::cont ("pat2Len", "Pattern 2 Length", 1.0f, 16.0f, 1.0f, 16.0f, 0, "steps"),   // pPx1Len
        sk::cont ("pat2Rot", "Pattern 2 Rotate", 0.0f, 15.0f, 1.0f, 0.0f, 0, "steps"),   // pPx1Rot
        sk::cont ("pat2Chance", "Pattern 2 Chance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),   // pPx1Chance
        sk::choice ("pat2Shape", "Pattern 2 Shape", kPatShapes, 0),   // pPx1Shape
        sk::cont ("pat3Len", "Pattern 3 Length", 1.0f, 16.0f, 1.0f, 16.0f, 0, "steps"),   // pPx2Len
        sk::cont ("pat3Rot", "Pattern 3 Rotate", 0.0f, 15.0f, 1.0f, 0.0f, 0, "steps"),   // pPx2Rot
        sk::cont ("pat3Chance", "Pattern 3 Chance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),   // pPx2Chance
        sk::choice ("pat3Shape", "Pattern 3 Shape", kPatShapes, 0),   // pPx2Shape
        sk::toggle ("match", "Match Loudness", true),   // pMatch
    };

    // ---- accessors ----
    inline int patParam (int pattern, int field) { return pPt0Mask + pattern * kPatFields + field; }   // fields: 0 mask, 1 drive, 2 target, 3 depth, 4 step, 5 smooth
    inline int patExtraParam (int pattern, int field) { return pPx0Len + pattern * 4 + field; }   // fields: 0 length, 1 rotate, 2 chance, 3 shape
    inline int sigTargetParam (int sigil, int k = 0) { return pSg0T1 + sigil * (pSg1T1 - pSg0T1) + k * 2; }
    inline int sigDepthParam  (int sigil, int k = 0) { return pSg0D1 + sigil * (pSg1T1 - pSg0T1) + k * 2; }
    inline int sigRateParam   (int sigil) { return pSg0Rate + sigil * (pSg1T1 - pSg0T1); }
    inline int sigShapeParam  (int sigil) { return pSg0Shape + sigil * (pSg1T1 - pSg0T1); }
    inline int sigSyncParam   (int sigil) { return pSg0Sync + sigil * (pSg1T1 - pSg0T1); }
    inline int macroParam     (int m) { return pMacro0 + m * (pMacro1 - pMacro0); }
    inline int macroTargetParam (int m, int k) { return pMc0T1 + m * (pMacro1 - pMacro0) + k * 2; }
    inline int macroDepthParam  (int m, int k) { return pMc0D1 + m * (pMacro1 - pMacro0) + k * 2; }
    inline int padTargetParam (int j) { return pPd0T + j * 3; }
    inline int padDepthParam  (int j) { return pPd0D + j * 3; }
    inline int padAxisParam   (int j) { return pPd0Axis + j * 3; }

    inline int targetIndex (int param)   // value of a Sigil / macro / pad target for a parameter (0 = none)
    {
        for (int i = 0; i < kNumTargets; ++i) if (kTargetParam[i] == param) return i + 1;
        return 0;
    }
    // which Invocation a target belongs to (-1: a Sigil rate or a master control)
    inline int targetInv (int idx)
    {
        const int p = kTargetParam[idx];
        for (int inv = 0; inv < kNumInv; ++inv)
        {
            for (int i = 0; i < kControls[inv].n; ++i) if (kControls[inv].p[i] == p) return inv;
        }
        return -1;
    }
}
