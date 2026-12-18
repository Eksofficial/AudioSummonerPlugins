#pragma once

// Blinkstep parameter table and presets. An effect only: silence in is silence out. A stutter (or, in Gate mode, a
// rhythmic gate) that throws each repeat to a new place round the room, for game and film sound effects.

#include "SkParams.h"
#include <vector>

namespace bks
{
    enum ParamIndex
    {
        pMode,
        // the stutter
        pTrigger, pEvery, pEveryMs, pSens, pChance,
        pSlice, pSliceMs, pRepeats, pRoll, pPitch, pPitchMode, pFade, pReverse, pEdge,
        pColour, pColourAmt, pHold,
        // the gate
        pPattern, pSteps, pGateRate, pGateHz, pDepth, pAttack, pRelease, pGateChance, pStepPan,
        // the shape
        pBuild, pBuildTime, pBuildEnd, pFollow, pFollowTo, pTail,
        // the pan
        pPath, pWidth, pGlide, pApDepth, pApRate, pAir,
        // for games (the takes you drag out)
        pIntensity, pLoopLen, pExport, pKeepLen, pLoudness, pLadder, pTakes,
        // the output
        pMixMode, pDry, pWet, pOutput, pCeiling,
        pBuildCurve,
        pAuto, pAutoAmt, pAutoVar,
        kNumParams
    };

    enum Command { cmdStutter = 0, cmdArm = 1 };
    enum Mode { mStutter = 0, mGate = 1 };
    enum Trigger { tGrid = 0, tFree, tHits, tMidi, tHand, kNumTriggers };
    enum Colour { cClean = 0, cTape, cDigital, cFilter, cRing, kNumColours };
    enum Pattern { gStraight = 0, gOffbeat, gTriplet, gGallop, gMorse, gBroken, gDrawn, kNumPatterns };
    enum Path { aPingPong = 0, aCircle, aJump, aScatter, aSweep, aFlyBy, aSpiral, aDrawn, kNumPaths };
    enum FollowTo { fAmount = 0, fRate, fDepth, fPanSpeed, fOpen };
    enum Export { eStereo = 0, eMono, eBoth };

    inline const char* const kModeNames[2]       = { "Stutter", "Gate" };
    inline const char* const kTriggerNames[5]    = { "Grid", "Free", "Hits", "MIDI", "Hand" };
    inline const char* const kEveryNames[5]      = { "1/4", "1/2", "1 Bar", "2 Bars", "4 Bars" };
    inline constexpr double  kEveryBeats[5]      = { 1.0, 2.0, 4.0, 8.0, 16.0 };
    inline const char* const kSliceNames[9]      = { "1/64", "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4", "1/2", "Free" };
    inline constexpr double  kSliceBeats[8]      = { 1.0 / 16.0, 1.0 / 8.0, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.5, 1.0, 2.0 };
    inline const char* const kPitchModeNames[2]  = { "Step", "Tape" };
    inline const char* const kColourNames[5]     = { "Clean", "Tape", "Digital", "Filter Step", "Ring" };
    inline const char* const kPatternNames[7]    = { "Straight", "Off-beat", "Triplet", "Gallop", "Morse", "Broken", "Drawn" };
    inline const char* const kStepsNames[4]      = { "8", "12", "16", "32" };
    inline constexpr int     kStepsCount[4]      = { 8, 12, 16, 32 };
    inline const char* const kRateNames[8]       = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64", "Free" };
    inline constexpr double  kRateBeats[7]       = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 0.0625 };
    inline const char* const kOffOn[2]           = { "Off", "On" };
    inline const char* const kBuildEndNames[2]   = { "Open", "Choke" };
    inline const char* const kFollowNames[5]     = { "Amount", "Rate", "Depth", "Pan Speed", "Open" };
    inline const char* const kPathNames[8]       = { "Ping-pong", "Circle", "Random Jump", "Scatter", "Sweep", "Fly-by", "Spiral", "Drawn" };
    inline const char* const kExportNames[3]     = { "Stereo", "Mono", "Both" };
    inline const char* const kLoudNames[5]       = { "Off", "-23 LUFS", "-18 LUFS", "-16 LUFS", "-14 LUFS" };
    inline constexpr double  kLoudTarget[5]      = { 0.0, -23.0, -18.0, -16.0, -14.0 };
    inline const char* const kMixModeNames[2]    = { "Replace", "Over" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("mode",      "Mode",           kModeNames, 0),
        sk::choice ("trigger",   "Trigger",        kTriggerNames, 0),
        sk::choice ("every",     "Every",          kEveryNames, 2),
        sk::cont ("everyMs",     "Every (Free)",   50.0f, 4000.0f, 1.0f, 1000.0f, 0, "ms", 800.0f),
        sk::cont ("sens",        "Sensitivity",    0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont ("chance",      "Chance",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("slice",     "Slice",          kSliceNames, 3),
        sk::cont ("sliceMs",     "Slice (Free)",   2.0f, 500.0f, 0.1f, 60.0f, 1, "ms", 60.0f),
        sk::cont ("repeats",     "Repeats",        2.0f, 32.0f, 1.0f, 4.0f, 0, "", 8.0f),
        sk::cont ("roll",        "Roll",           0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("pitch",       "Pitch Step",    -12.0f, 12.0f, 0.1f, 0.0f, 1, "st"),
        sk::choice ("pitchMode", "Pitch Mode",     kPitchModeNames, 0),
        sk::cont ("fade",        "Fade",           0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("reverse",     "Reverse",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("edge",        "Edges",          0.5f, 10.0f, 0.1f, 1.5f, 1, "ms", 2.0f),
        sk::choice ("colour",    "Colour",         kColourNames, 0),
        sk::cont ("colourAmt",   "Colour Amount",  0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("hold",      "Stutter Hold",   false),

        sk::choice ("pattern",   "Pattern",        kPatternNames, 0),
        sk::choice ("steps",     "Steps",          kStepsNames, 2),
        sk::choice ("gateRate",  "Gate Rate",      kRateNames, 3),
        sk::cont ("gateHz",      "Gate Rate (Free)", 0.5f, 60.0f, 0.01f, 8.0f, 2, "Hz", 6.0f),
        sk::cont ("depth",       "Depth",          0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("attack",      "Attack",         0.5f, 50.0f, 0.1f, 1.0f, 1, "ms", 5.0f),
        sk::cont ("release",     "Release",        0.5f, 50.0f, 0.1f, 8.0f, 1, "ms", 8.0f),
        sk::cont ("gateChance",  "Drop and Add",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("stepPan",   "Pan Per Step",   kOffOn, 1),

        sk::cont ("build",       "Build",          0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("buildTime",   "Build Time",     0.25f, 30.0f, 0.01f, 4.0f, 2, "s", 4.0f),
        sk::choice ("buildEnd",  "Build End",      kBuildEndNames, 0),
        sk::cont ("follow",      "Follow",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("followTo",  "Follow Moves",   kFollowNames, 0),
        sk::cont ("tail",        "Tail",           0.0f, 300.0f, 1.0f, 0.0f, 0, "ms", 60.0f),

        sk::choice ("path",      "Path",           kPathNames, 0),
        sk::cont ("width",       "Width",          0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("glide",       "Glide",          0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont ("apDepth",     "Auto-Pan",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("apRate",      "Auto-Pan Rate",  0.05f, 20.0f, 0.01f, 1.0f, 2, "Hz", 1.0f),
        sk::cont ("air",         "Air",            0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::cont ("intensity",   "Intensity",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("loopLen",     "Loop Length",    0.0f, 30.0f, 0.01f, 0.0f, 2, "s", 4.0f),
        sk::choice ("export",    "Export",         kExportNames, 0),
        sk::choice ("keepLen",   "Keep Length",    kOffOn, 1),
        sk::choice ("loudness",  "Loudness",       kLoudNames, 0),
        sk::choice ("ladder",    "Intensity Ladder", kOffOn, 0),
        sk::cont ("takes",       "Takes",          1.0f, 8.0f, 1.0f, 4.0f, 0, ""),

        sk::choice ("mixMode",   "Mix Mode",       kMixModeNames, 0),
        sk::cont ("dry",         "Dry",            0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("wet",         "Wet",            0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("output",      "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling",     "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont ("buildCurve",  "Build Curve",   -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("auto",      "Hands Off",      false),
        sk::cont ("autoAmt",     "Energy",         0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("autoVar",     "Variety",        0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
    };

    // ~30 starting points, in six groups (the preset menu lists them in this order)
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Default",                {} },
            // ---- vehicles
            { "Hover Bike Pass",        { { pTrigger, tFree }, { pEveryMs, 600 }, { pSlice, 8 }, { pSliceMs, 35 }, { pRepeats, 6 }, { pPath, aFlyBy }, { pAir, 70 }, { pWidth, 100 }, { pGlide, 40 }, { pColour, cTape }, { pColourAmt, 30 }, { pMixMode, 1 }, { pDry, 80 } } },
            { "Warp Drive Glitch",      { { pTrigger, tFree }, { pEveryMs, 900 }, { pSlice, 2 }, { pRepeats, 12 }, { pRoll, 70 }, { pPitch, 1.0f }, { pColour, cDigital }, { pColourAmt, 45 }, { pPath, aSpiral }, { pChance, 70 } } },
            { "Turbine Spin-up",        { { pTrigger, tHand }, { pSlice, 8 }, { pSliceMs, 80 }, { pRepeats, 24 }, { pRoll, 85 }, { pPitch, 0.6f }, { pPitchMode, 1 }, { pPath, aCircle }, { pBuild, 80 }, { pBuildTime, 3 } } },
            { "Engine Misfire",         { { pTrigger, tFree }, { pEveryMs, 450 }, { pChance, 40 }, { pSlice, 8 }, { pSliceMs, 25 }, { pRepeats, 3 }, { pColour, cTape }, { pColourAmt, 60 }, { pPath, aJump }, { pWidth, 50 }, { pMixMode, 1 } } },
            { "Mech Servo Stutter",     { { pTrigger, tHits }, { pSens, 60 }, { pSlice, 1 }, { pRepeats, 8 }, { pPitch, -1.0f }, { pColour, cFilter }, { pColourAmt, 60 }, { pPath, aPingPong }, { pWidth, 60 } } },
            { "Ship Fly-by Breakup",    { { pTrigger, tFree }, { pEveryMs, 1200 }, { pSlice, 3 }, { pRepeats, 8 }, { pFade, 60 }, { pPath, aFlyBy }, { pAir, 80 }, { pWidth, 100 }, { pColour, cDigital }, { pColourAmt, 30 } } },
            // ---- risers
            { "Riser Ratchet",          { { pTrigger, tGrid }, { pEvery, 1 }, { pSlice, 3 }, { pRepeats, 8 }, { pBuild, 100 }, { pBuildTime, 6 }, { pPath, aPingPong }, { pWidth, 90 } } },
            { "Riser Into Buzz",        { { pTrigger, tHand }, { pSlice, 5 }, { pRepeats, 32 }, { pRoll, 100 }, { pBuild, 100 }, { pBuildTime, 4 }, { pPath, aSpiral } } },
            { "Trailer Riser Into Hit", { { pTrigger, tHand }, { pSlice, 6 }, { pRepeats, 16 }, { pRoll, 80 }, { pBuild, 100 }, { pBuildTime, 5 }, { pBuildEnd, 1 }, { pPath, aCircle }, { pWidth, 100 } } },
            { "Countdown Roll",         { { pTrigger, tGrid }, { pEvery, 2 }, { pSlice, 5 }, { pRepeats, 8 }, { pRoll, 60 }, { pFade, 30 }, { pPath, aPingPong } } },
            { "Spiral Climb",           { { pTrigger, tHand }, { pSlice, 3 }, { pRepeats, 16 }, { pPitch, 1.0f }, { pPath, aSpiral }, { pWidth, 100 }, { pBuild, 60 } } },
            { "Downer Stutter",         { { pTrigger, tHand }, { pSlice, 3 }, { pRepeats, 12 }, { pPitch, -1.0f }, { pPitchMode, 1 }, { pFade, 50 }, { pColour, cTape }, { pColourAmt, 50 } } },
            // ---- hits
            { "Hit Tail Stutter",       { { pTrigger, tHits }, { pTail, 90 }, { pSlice, 3 }, { pRepeats, 6 }, { pFade, 60 }, { pPath, aScatter }, { pMixMode, 1 } } },
            { "Braam Chop",             { { pTrigger, tHits }, { pTail, 40 }, { pSlice, 5 }, { pRepeats, 4 }, { pColour, cFilter }, { pColourAmt, 40 }, { pPath, aPingPong }, { pWidth, 100 } } },
            { "Impact Scatter",         { { pTrigger, tHits }, { pTail, 60 }, { pSlice, 8 }, { pSliceMs, 45 }, { pRepeats, 10 }, { pRoll, 40 }, { pFade, 70 }, { pReverse, 30 }, { pPath, aScatter }, { pAir, 50 }, { pMixMode, 1 } } },
            // ---- glitch and UI
            { "Shield Flicker",         { { pTrigger, tFree }, { pEveryMs, 300 }, { pChance, 50 }, { pSlice, 8 }, { pSliceMs, 18 }, { pRepeats, 4 }, { pColour, cRing }, { pColourAmt, 30 }, { pPath, aJump } } },
            { "Hologram Fault",         { { pTrigger, tFree }, { pEveryMs, 700 }, { pChance, 60 }, { pSlice, 1 }, { pRepeats, 6 }, { pColour, cDigital }, { pColourAmt, 70 }, { pReverse, 40 }, { pPath, aScatter } } },
            { "Data Burst",             { { pTrigger, tHits }, { pSlice, 0 }, { pRepeats, 16 }, { pRoll, 50 }, { pPitch, 2.0f }, { pColour, cDigital }, { pColourAmt, 50 }, { pPath, aCircle } } },
            { "Teleport",               { { pTrigger, tHand }, { pSlice, 2 }, { pRepeats, 12 }, { pRoll, 90 }, { pPitch, 1.5f }, { pPitchMode, 1 }, { pFade, 70 }, { pColour, cRing }, { pColourAmt, 40 }, { pPath, aSpiral }, { pAir, 40 } } },
            { "Comms Breakup",          { { pTrigger, tFree }, { pEveryMs, 500 }, { pChance, 45 }, { pSlice, 8 }, { pSliceMs, 40 }, { pRepeats, 3 }, { pColour, cFilter }, { pColourAmt, 70 }, { pWidth, 0 }, { pMixMode, 0 } } },
            { "Power Failure",          { { pTrigger, tHand }, { pSlice, 5 }, { pRepeats, 10 }, { pPitch, -2.0f }, { pPitchMode, 1 }, { pFade, 80 }, { pColour, cTape }, { pColourAmt, 70 }, { pWidth, 20 } } },
            // ---- gate
            { "Shield Pulse",           { { pMode, mGate }, { pPattern, gStraight }, { pGateRate, 7 }, { pGateHz, 6 }, { pDepth, 70 }, { pAttack, 4 }, { pRelease, 20 }, { pPath, aCircle }, { pWidth, 50 } } },
            { "Warp Build",             { { pMode, mGate }, { pPattern, gStraight }, { pGateRate, 0 }, { pBuild, 100 }, { pBuildTime, 6 }, { pPath, aPingPong }, { pWidth, 90 } } },
            { "Reactor Throb",          { { pMode, mGate }, { pPattern, gGallop }, { pGateRate, 3 }, { pDepth, 80 }, { pAttack, 6 }, { pRelease, 30 }, { pPath, aSweep }, { pWidth, 60 } } },
            { "Alarm Strobe",           { { pMode, mGate }, { pPattern, gMorse }, { pGateRate, 3 }, { pDepth, 100 }, { pPath, aPingPong }, { pWidth, 100 } } },
            { "Follow the Engine",      { { pMode, mGate }, { pPattern, gStraight }, { pGateRate, 3 }, { pFollow, 80 }, { pFollowTo, fRate }, { pPath, aCircle } } },
            { "Trance Riser",           { { pMode, mGate }, { pPattern, gStraight }, { pGateRate, 1 }, { pBuild, 100 }, { pBuildTime, 8 }, { pPath, aPingPong }, { pWidth, 80 } } },
            // ---- music
            { "1/16 Ping-pong",         { { pTrigger, tGrid }, { pEvery, 0 }, { pSlice, 3 }, { pRepeats, 4 }, { pPath, aPingPong }, { pWidth, 100 }, { pMixMode, 0 } } },
            { "Trance Gate Pan",        { { pMode, mGate }, { pPattern, gOffbeat }, { pGateRate, 3 }, { pDepth, 90 }, { pPath, aPingPong }, { pWidth, 80 } } },
            { "Pinball",                { { pTrigger, tGrid }, { pEvery, 1 }, { pSlice, 1 }, { pRepeats, 12 }, { pRoll, 30 }, { pPath, aJump }, { pWidth, 100 }, { pPitch, 0.5f } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pMode:       return "Stutter: a short slice of your sound repeats, each repeat thrown to a new place. Gate: your sound is chopped in a rhythm, each step in a new place. One at a time (a 10 ms crossfade between them).";
            case pTrigger:    return "When a stutter starts. Grid: on the beat (Every). Free: every so many ms. Hits: when your sound gets loud. MIDI: on a MIDI note (held notes keep it going). Hand: only on STUTTER NOW or while Stutter Hold is on. In Gate mode, Hits and MIDI restart the pattern.";
            case pEvery:      return "Grid: how often a stutter starts, in note lengths of the host tempo.";
            case pEveryMs:    return "Free: how often a stutter starts.";
            case pSens:       return "Hits: how far above its own recent level the sound must jump to start a stutter.";
            case pChance:     return "How likely each trigger is to stutter. The pattern of hits and misses repeats with the seed.";
            case pSlice:      return "How long the repeated slice is, in note lengths of the host tempo. Free: Slice (Free) in ms.";
            case pSliceMs:    return "The slice length when Slice is on Free.";
            case pRepeats:    return "How many times the slice plays (the first time is your sound as it comes in).";
            case pRoll:       return "Each repeat is shorter than the last, all the way down to a buzz at 100 %.";
            case pPitch:      return "Each repeat is this much higher (or lower) than the one before.";
            case pPitchMode:  return "Step: each repeat jumps by the Pitch Step. Tape: the pitch slides smoothly across the stutter, as a tape slowing or speeding.";
            case pFade:       return "Each repeat is quieter than the last (at 100 % the last is 30 dB down).";
            case pReverse:    return "The chance each repeat plays backwards.";
            case pEdge:       return "The fade at both ends of each repeat. Shorter is snappier, longer is smoother.";
            case pColour:     return "What each repeat is coloured with. Clean: nothing. Tape: wobble and warmth. Digital: lower sample rate and fewer bits. Filter Step: a filter that climbs with each repeat. Ring: a ring modulator whose pitch climbs with each repeat.";
            case pColourAmt:  return "How much Colour.";
            case pHold:       return "While on, the stutter keeps repeating (with any trigger). Turn it off and it stops. Automate it to stutter exactly where you want.";
            case pPattern:    return "Gate: which steps open. Straight: every step. Off-beat: the steps between. Triplet: two on, one off. Gallop: on, off, on, on. Morse: a code-like rhythm. Broken: a seeded random rhythm. Drawn: your own, drawn on the room: drag round it to set each step (further out is more open, nothing is shut), right-drag to close steps; the first stroke starts from the pattern you hear.";
            case pSteps:      return "Gate: how many steps the pattern has before it repeats.";
            case pGateRate:   return "Gate: how long each step is, in note lengths of the host tempo. Free: Gate Rate (Free) in Hz.";
            case pGateHz:     return "Gate: steps per second when Gate Rate is on Free.";
            case pDepth:      return "Gate: how far the closed steps go down. 0 leaves your sound as it is.";
            case pAttack:     return "Gate: how fast a step opens.";
            case pRelease:    return "Gate: how fast a step closes.";
            case pGateChance: return "Gate: each pattern drops some steps and adds others, by chance (the same every time with the same seed).";
            case pStepPan:    return "Gate: each open step goes to the next place on the Path.";
            case pBuild:      return "A build over Build Time from each start (play, a hit, STUTTER NOW, a MIDI note): slices get shorter and repeats more (Stutter), the gate rate climbs from 1/4 toward 1/32 and gets deeper (Gate).";
            case pBuildTime:  return "How long a build takes.";
            case pAuto: return "Hands Off: Blinkstep listens and decides the timing, the rate, the repeats, the build and the path itself. Live it follows what is coming in (hits, a rise, how bright and wide it is); on a kept sound the takes read the whole sound first. Energy and Variety are all you set. Turn it off and your own settings come back.";
            case pAutoAmt: return "How much happens: low is sparse and slow, high is busy, with more repeats and a harder roll.";
            case pAutoVar: return "How much it changes its mind: 0 always makes the same choice for the same sound; high varies the rate, the path and the colour, and every take differs.";
            case pBuildCurve: return "The shape of the build. 0 is the old curve. Negative: it jumps in early and eases off. Positive: it creeps, then explodes at the end (a riser that lands on the hit).";
            case pBuildEnd:   return "Open: after the build it stays at the top. Choke: the sound stops dead when the build ends (a gap for the hit).";
            case pFollow:     return "How much the level of your sound moves Follow Moves.";
            case pFollowTo:   return "What the level moves. Amount: louder, more effect. Rate: louder, faster. Depth: louder, deeper gate. Pan Speed: louder, faster panning. Open: below the level set by Follow, your sound passes as it is.";
            case pTail:       return "How long after the trigger the stutter starts, so the attack of a hit stays clean.";
            case pPath:       return "Where each repeat (or gate step) goes. Ping-pong: left, right. Circle: round you. Random Jump: anywhere in front. Scatter: anywhere, near and far. Sweep: left to right. Fly-by: past in front of you, close in the middle. Spiral: round you and closer. Drawn: places you click on the room (up to 8, in the order you put them, then round again); Width does not scale them (Width 0 still keeps the sound ahead).";
            case pWidth:      return "How far from the middle the places are. 0 keeps everything in the middle.";
            case pGlide:      return "How smoothly the sound moves to its next place. 0 jumps.";
            case pApDepth:    return "A slow pan on top of the path, 0 = off.";
            case pApRate:     return "How fast the Auto-Pan moves.";
            case pAir:        return "Far and rear places sound darker and quieter, and a moving sound bends in pitch (Doppler). 0 = off.";
            case pIntensity:  return "One dial from calm (0) to wrecked (100): chance, slice length, roll, repeats, colour and pan speed all move. 50 leaves the settings as they are. The Intensity Ladder exports five steps of it.";
            case pLoopLen:    return "Takes: render a seamless loop this long (the end crossfades into the start). 0 = off.";
            case pExport:     return "Takes: stereo files, mono files for a game's 3D sound (no pan movement, file names end _Mono), or both.";
            case pKeepLen:    return "Takes: each take is exactly as long as your sound (to the sample). Off: the stutter may ring on past the end.";
            case pLoudness:   return "Takes: every take is brought to this loudness, with a limiter at -1 dB.";
            case pLadder:     return "Takes: instead of seeded variations, five takes at Intensity 0, 25, 50, 75 and 100 %, matched in loudness.";
            case pTakes:      return "Takes: how many seeded variations to render.";
            case pMixMode:    return "Replace: while a stutter plays it replaces your sound (in Gate mode the gate is all you hear). Over: your sound carries on under it.";
            case pDry:        return "Your sound, as it is.";
            case pWet:        return "The stutter or the gate.";
            case pOutput:     return "Output level.";
            case pCeiling:    return "A true-peak limiter on the output (1.5 ms look-ahead), so stacked repeats cannot clip.";
            default:          return "";
        }
    }
}
