#pragma once

// Nimbus parameter table and presets: a real-time granular processor with a built-in reverb, after Mutable Instruments' Clouds and Beads.
// A buffer of the last seconds of sound (or a frozen piece of it) is played back as a cloud of small grains (Granular), as an overlapped time
// stretcher and pitch shifter (Stretch), as a looping delay (Looping Delay) or through a phase vocoder (Spectral).

#include "SkParams.h"
#include <vector>

namespace nmb
{
    inline const char* const kModeNames[4]    = { "Granular", "Stretch", "Looping Delay", "Spectral" };
    inline constexpr int kQualities = 9;
    inline const char* const kQualityNames[kQualities] = { "Stereo 1 s", "Mono 2 s", "Lo-Fi Stereo 4 s", "Lo-Fi Mono 8 s", "Stereo 2 s", "Stereo 4 s", "Stereo 8 s", "Crushed Stereo 4 s", "Crushed Mono 8 s" };
    inline const char* const kQuantNames[13]   = { "Off", "Semitones", "Octaves", "Fifths", "Pentatonic", "Major Scale", "Minor Scale", "Major Chord", "Minor Chord", "Sus4 Chord", "Maj 7 Chord", "Min 7 Chord", "Dim Chord" };
    inline constexpr double kQualitySeconds[kQualities] = { 1.0, 2.0, 4.0, 8.0, 2.0, 4.0, 8.0, 4.0, 8.0 };
    inline constexpr bool kQualityStereo[kQualities] = { true, false, true, false, true, true, true, true, false };
    inline constexpr int kQualityLofi[kQualities] = { 0, 0, 1, 1, 0, 0, 0, 2, 2 };       // 0 clean, 1 lo-fi (8-bit mu-law at half rate), 2 crushed (5-bit at a quarter rate)
    // page 2
    inline const char* const kMotionNames[3]  = { "Still", "Orbit", "Sweep" };
    inline const char* const kTgtNames[4]     = { "Position", "Size", "Pitch", "Density" };
    inline const char* const kShapeNames[5]   = { "Sine", "Triangle", "Saw", "Square", "Random" };
    inline const char* const kRhModeNames[4]  = { "Off", "Sync", "Free", "On Play" };
    inline const char* const kRhRateNames[7]  = { "1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2", "1 Bar" };
    inline constexpr double kRhBeats[7]       = { 0.25, 1.0 / 3.0, 0.5, 2.0 / 3.0, 1.0, 2.0, 4.0 };
    inline const char* const kFolTgtNames[3]  = { "Density", "Size", "Position" };
    inline const char* const kTrigNames[3]    = { "Off", "On a Hit", "Gate" };
    inline const char* const kChordNames[8]   = { "Off", "Major", "Minor", "Fifths", "Sus4", "Maj7", "Min7", "Diminished" };
    inline const char* const kRootNames[12]   = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    inline const char* const kPlaceNames[3]   = { "Front", "Around", "Rear" };
    inline const char* const kNoteNames[8]    = { "1/16", "1/8", "1/8D", "1/4", "1/4D", "1/2", "1 Bar", "2 Bars" };
    inline constexpr double kNoteBeats[8]     = { 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 4.0, 8.0 };
    inline const char* const kFreezeQNames[3] = { "Now", "On Beat", "On Bar" };

    enum ParamIndex
    {
        pMode, pPosition, pSize, pPitch, pDensity, pTexture, pScatter, pJitter, pReverse, pQuant,
        pSpread, pGain, pFeedback, pMix, pFreeze, pQuality,
        pReverb, pRevTime, pRevDamp, pRevSize, pRevPre, pRevMod,
        pOutput, pCeiling,
        // page 2: the room
        pMotion, pMotionRate, pDistance, pRearLvl,
        // modulation: two LFOs and a random walk, each aimed at a target
        pL1Tgt, pL1Shape, pL1Rate, pL1Depth, pL2Tgt, pL2Shape, pL2Rate, pL2Depth, pWkTgt, pWkSpeed, pWkDepth,
        // rhythm: grains on a beat
        pRhMode, pRhSteps, pRhPulses, pRhRotate, pRhRate, pRhSwing, pRhSkip,
        // follow: the input drives it
        pFolAmt, pFolAtk, pFolRel, pFolThr, pFolTgt, pTrig,
        // pitch from a chord
        pChord, pRoot, pChordSpread, pFollowPitch,
        // the reverb in the room
        pRvWidth, pRvRear, pRvDuck, pRvPlace,
        // tempo: the song's beats set the time, and Freeze can wait for the beat
        pSync, pNote, pFreezeQ, pFold,
        // page 3 (GAME): a steady bed, and a charge that discharges in a burst
        pStability, pChargeTime, pDischarge, pDischargeAuto,
        pGDist,                                                                     // the game Distance, shared by every console (SkDistance.h)
        // 1.19.0: Clouds Texture (the filter and diffuser on Texture and Density) and the Looping Delay's time glide; appended so older sessions keep their slots
        pCloudsTex, pDelGlide,
        pRhLen, pFolAuto, pRhDry,                                                   // 1.26.0: how long a pulse opens the cloud (0: one grain), Follow's own range, the dry sound in the rests
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("mode",     "Mode",         kModeNames, 0),
        sk::cont   ("position", "Position",     0.0f, 100.0f, 0.1f, 40.0f, 1, "%"),
        sk::cont   ("size",     "Size",         0.0f, 100.0f, 0.1f, 45.0f, 1, "%"),
        sk::cont   ("pitch",    "Pitch",        -24.0f, 24.0f, 0.01f, 0.0f, 2, "st"),
        sk::cont   ("density",  "Density",      0.0f, 100.0f, 0.1f, 55.0f, 1, "%"),
        sk::cont   ("texture",  "Texture",      0.0f, 100.0f, 0.1f, 30.0f, 1, "%"),
        sk::cont   ("scatter",  "Scatter",      0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont   ("jitter",   "Pitch Jitter", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("reverse",  "Reverse",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choiceGrown ("quant", "Notes", kQuantNames, 0, 7),
        sk::cont   ("spread",   "Spread",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("gain",     "In Gain",      -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("feedback", "Feedback",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("mix",      "Blend",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("freeze",   "Freeze",       false),
        sk::choice ("quality",  "Quality",      kQualityNames, 0),
        sk::cont   ("reverb",   "Reverb",       0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("revtime",  "Reverb Time",  0.2f, 20.0f, 0.01f, 3.0f, 2, "s", 2.0f),
        sk::cont   ("revdamp",  "Damping",      0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("revsize",  "Room Size",    20.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("revpre",   "Pre-Delay",    0.0f, 200.0f, 0.5f, 18.0f, 1, "ms", 40.0f),
        sk::cont   ("revmod",   "Shimmer Mod",  0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("output",   "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("motion",   "Motion",       kMotionNames, 0),
        sk::cont   ("motionrate", "Motion Rate", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("distance", "Radius",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("rearlvl",  "Rear Level",   -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::choice ("l1tgt",    "LFO 1 Target", kTgtNames, 0),
        sk::choice ("l1shape",  "LFO 1 Shape",  kShapeNames, 0),
        sk::cont   ("l1rate",   "LFO 1 Rate",   0.02f, 12.0f, 0.01f, 0.3f, 2, "Hz", 1.0f),
        sk::cont   ("l1depth",  "LFO 1 Depth",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("l2tgt",    "LFO 2 Target", kTgtNames, 1),
        sk::choice ("l2shape",  "LFO 2 Shape",  kShapeNames, 1),
        sk::cont   ("l2rate",   "LFO 2 Rate",   0.02f, 12.0f, 0.01f, 0.5f, 2, "Hz", 1.0f),
        sk::cont   ("l2depth",  "LFO 2 Depth",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("wktgt",    "Walk Target",  kTgtNames, 2),
        sk::cont   ("wkspeed",  "Walk Speed",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("wkdepth",  "Walk Depth",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("rhmode",   "Rhythm",       kRhModeNames, 0),
        sk::cont   ("rhsteps",  "Steps",        1.0f, 32.0f, 1.0f, 16.0f, 0, ""),
        sk::cont   ("rhpulses", "Pulses",       0.0f, 32.0f, 1.0f, 5.0f, 0, ""),
        sk::cont   ("rhrotate", "Rotate Steps", 0.0f, 31.0f, 1.0f, 0.0f, 0, ""),
        sk::choice ("rhrate",   "Step Length",  kRhRateNames, 0),
        sk::cont   ("rhswing",  "Swing",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("rhskip",   "Skip",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("folamt",   "Follow Amount", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("folatk",   "Follow Attack", 1.0f, 500.0f, 1.0f, 15.0f, 0, "ms", 60.0f),
        sk::cont   ("folrel",   "Follow Release", 5.0f, 2000.0f, 1.0f, 250.0f, 0, "ms", 300.0f),
        sk::cont   ("folthr",   "Hit Level", -60.0f, 0.0f, 0.5f, -24.0f, 1, "dB"),
        sk::choice ("foltgt",   "Follow Drives", kFolTgtNames, 0),
        sk::choice ("trig",     "Transient Trigger", kTrigNames, 0),
        sk::choice ("chord",    "Chord (old sessions)",        kChordNames, 0),
        sk::choice ("root",     "Root",   kRootNames, 0),
        sk::cont   ("chordspread", "Note Octaves", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("followpitch", "In a Key", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("rvwidth",  "Reverb Width", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("rvrear",   "Reverb Rear",  -24.0f, 6.0f, 0.1f, -3.0f, 1, "dB"),
        sk::cont   ("rvduck",   "Reverb Duck",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("rvplace",  "Reverb Placement", kPlaceNames, 1),
        sk::toggle ("sync",     "Tempo Sync",   false),
        sk::choice ("note",     "Sync Note",    kNoteNames, 1),
        sk::choice ("freezeq",  "Freeze On",    kFreezeQNames, 0),
        sk::toggle ("fold",     "Fold the Room In", false),
        sk::cont   ("stability", "Stability",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("chargetime", "Charge Time", 0.0f, 20.0f, 0.1f, 0.0f, 1, "s"),
        sk::cont   ("discharge", "Discharge",   0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::toggle ("dischargeauto", "Auto Discharge", true),
        sk::cont   ("gdist", "Distance", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("cloudstex", "Clouds Texture", false),
        sk::cont   ("delglide", "Delay Glide", 0.0f, 2000.0f, 1.0f, 0.0f, 0, "ms", 250.0f),
        sk::cont ("rhlen", "Rhythm Length", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::toggle ("folauto", "Follow Auto Range", true),
        sk::toggle ("rhdry", "Rhythm Pulses the Dry", true),
    };

    // A session or user preset from before 1.26.0: it plays as it did. (The old chord control stays in the engine for them; it has no control of its own any more.)
    inline void upgradeOld (float* v)
    {
        v[pRhLen] = v[pFolAuto] = v[pRhDry] = 0.0f;
        const int mode = (int) (v[pMode] + 0.5f);
        if (mode != 0) v[pRhMode] = 0.0f;                                           // Rhythm did nothing outside Granular
        if (v[pChord] > 0.5f) { if (mode == 3) v[pChord] = 0.0f; else v[pQuant] = 0.0f; }     // a chord switched Quantize off, except in Spectral, which had no chord
        if (v[pChord] < 0.5f) v[pFollowPitch] = 0.0f;                               // Follow Pitch only served the chord
    }

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init Cloud",        { { pMix, 50 } } },                                          // (what a new Nimbus opens with)
            { "Soft Dust",         { { pPosition, 55 }, { pSize, 28 }, { pDensity, 38 }, { pTexture, 20 }, { pScatter, 40 }, { pSpread, 80 }, { pMix, 55 }, { pReverb, 35 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 30 }, { pFolAmt, 30 }, { pFolTgt, 0 }, { pRevTime, 3.94f }, { pRevDamp, 53 }, { pRevPre, 15 }, { pRevMod, 39 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 5 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.13f }, { pL1Depth, 12 }, { pStability, 13 } } },
            { "Swarm",             { { pPosition, 30 }, { pSize, 12 }, { pDensity, 88 }, { pTexture, 42 }, { pScatter, 55 }, { pSpread, 100 }, { pMix, 70 }, { pReverb, 20 }, { pL1Tgt, 3 }, { pL1Shape, 4 }, { pL1Rate, 1.5 }, { pL1Depth, 40 }, { pMotion, 1 }, { pMotionRate, 55 }, { pJitter, 6 }, { pFeedback, 8 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 14 }, { pDistance, 90 }, { pStability, 16 } } },
            { "Glitch Rain",       { { pPosition, 62 }, { pSize, 6 }, { pDensity, 30 }, { pTexture, 85 }, { pScatter, 75 }, { pJitter, 25 }, { pSpread, 90 }, { pMix, 65 }, { pReverb, 28 }, { pWkTgt, 0 }, { pWkSpeed, 70 }, { pWkDepth, 50 }, { pTrig, 1 }, { pFolThr, -30 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.13f }, { pL1Depth, 12 }, { pStability, 13 } } },
            { "Freeze Pad",        { { pPosition, 50 }, { pSize, 70 }, { pDensity, 90 }, { pTexture, 10 }, { pScatter, 20 }, { pSpread, 100 }, { pMix, 85 }, { pReverb, 55 }, { pRevTime, 8 }, { pL1Tgt, 1 }, { pL1Shape, 0 }, { pL1Rate, 0.08 }, { pL1Depth, 25 }, { pFreezeQ, 2 }, { pRevDamp, 59 }, { pRevPre, 21 }, { pRevMod, 47 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 7 }, { pFeedback, 8 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pStability, 19 }, { pRvPlace, 1 }, { pRvRear, -4 } } },
            { "Octave Cloud",      { { pPosition, 40 }, { pSize, 50 }, { pPitch, 12 }, { pDensity, 75 }, { pTexture, 18 }, { pSpread, 70 }, { pMix, 55 }, { pReverb, 40 }, { pWkTgt, 0 }, { pWkSpeed, 15 }, { pWkDepth, 25 }, { pRvDuck, 30 }, { pRevTime, 4.22f }, { pRevDamp, 53 }, { pRevPre, 15 }, { pRevMod, 39 }, { pRvWidth, 85 }, { pJitter, 5 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.13f }, { pL1Depth, 12 }, { pStability, 13 } } },
            { "Sub Cloud",         { { pPosition, 40 }, { pSize, 60 }, { pPitch, -12 }, { pDensity, 78 }, { pTexture, 12 }, { pScatter, 10 }, { pMix, 60 }, { pReverb, 30 }, { pL1Tgt, 1 }, { pL1Shape, 1 }, { pL1Rate, 0.15 }, { pL1Depth, 20 }, { pRvWidth, 60 }, { pRevTime, 3.67f }, { pRevDamp, 59 }, { pRevPre, 21 }, { pRevMod, 47 }, { pRvDuck, 15 }, { pJitter, 7 }, { pFeedback, 8 }, { pSpread, 75 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pStability, 19 } } },
            { "Fifths Choir",      { { pPosition, 45 }, { pSize, 65 }, { pDensity, 85 }, { pJitter, 55 }, { pQuant, 3 }, { pTexture, 8 }, { pSpread, 100 }, { pMix, 65 }, { pReverb, 55 }, { pRevTime, 6 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.1 }, { pL1Depth, 20 }, { pRevDamp, 59 }, { pRevPre, 21 }, { pRevMod, 47 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pFeedback, 8 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pStability, 19 }, { pRvPlace, 1 }, { pRvRear, -4 } } },
            { "Pentatonic Bells",  { { pPosition, 35 }, { pSize, 22 }, { pDensity, 42 }, { pJitter, 80 }, { pQuant, 4 }, { pTexture, 55 }, { pSpread, 90 }, { pMix, 60 }, { pReverb, 50 }, { pRevTime, 5 }, { pRhMode, 2 }, { pRhSteps, 16 }, { pRhPulses, 7 }, { pRhRate, 2 }, { pRhSwing, 20 }, { pRevDamp, 56 }, { pRevPre, 18 }, { pRevMod, 43 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pScatter, 38 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.16f }, { pL1Depth, 14 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 14 }, { pStability, 16 }, { pRvPlace, 1 }, { pRvRear, -4 }, { pOutput, 3 } } },
            { "Backwards Wash",    { { pPosition, 70 }, { pSize, 60 }, { pDensity, 70 }, { pReverse, 100 }, { pTexture, 15 }, { pSpread, 80 }, { pMix, 65 }, { pReverb, 50 }, { pRevTime, 6 }, { pWkTgt, 0 }, { pWkSpeed, 10 }, { pWkDepth, 35 }, { pRvDuck, 40 }, { pRevDamp, 59 }, { pRevPre, 21 }, { pRevMod, 47 }, { pRvWidth, 85 }, { pJitter, 7 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.19f }, { pL1Depth, 16 }, { pStability, 19 }, { pRvPlace, 1 }, { pRvRear, -4 } } },
            { "Half Reverse",      { { pPosition, 55 }, { pSize, 45 }, { pDensity, 60 }, { pReverse, 50 }, { pScatter, 30 }, { pSpread, 70 }, { pMix, 60 }, { pReverb, 35 }, { pL2Tgt, 1 }, { pL2Shape, 1 }, { pL2Rate, 0.4 }, { pL2Depth, 30 }, { pFolAmt, 40 }, { pFolTgt, 1 }, { pRevTime, 3.94f }, { pRevDamp, 59 }, { pRevPre, 21 }, { pRevMod, 47 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 7 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.19f }, { pL1Depth, 16 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pStability, 19 } } },
            { "Stretch Slow",      { { pMode, 1 }, { pPosition, 20 }, { pSize, 55 }, { pDensity, 78 }, { pTexture, 0 }, { pMix, 100 }, { pReverb, 20 }, { pWkTgt, 0 }, { pWkSpeed, 8 }, { pWkDepth, 20 }, { pStability, 40 }, { pSpread, 75 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.19f }, { pL1Depth, 16 } } },
            { "Stretch Up Fifth",  { { pMode, 1 }, { pPosition, 20 }, { pSize, 45 }, { pPitch, 7 }, { pDensity, 50 }, { pTexture, 0 }, { pMix, 70 }, { pReverb, 30 }, { pL1Tgt, 1 }, { pL1Rate, 0.2 }, { pL1Depth, 15 }, { pRevTime, 3.67f }, { pRevDamp, 56 }, { pRevPre, 18 }, { pRevMod, 43 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pSpread, 70 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 14 }, { pStability, 16 } } },
            { "Voice Harmoniser",  { { pMode, 1 }, { pPosition, 8 }, { pSize, 35 }, { pPitch, 4 }, { pDensity, 50 }, { pTexture, 0 }, { pSpread, 60 }, { pMix, 50 }, { pReverb, 22 }, { pRvDuck, 30 }, { pRvWidth, 70 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.19f }, { pL1Depth, 16 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pStability, 19 } } },
            { "Tape Echo",         { { pMode, 2 }, { pPosition, 36 }, { pSize, 40 }, { pTexture, 5 }, { pFeedback, 45 }, { pSpread, 40 }, { pMix, 40 }, { pReverb, 20 }, { pL1Tgt, 2 }, { pL1Shape, 0 }, { pL1Rate, 0.6 }, { pL1Depth, 6 }, { pRvDuck, 20 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 13 }, { pStability, 13 } } },
            { "Rising Echoes",     { { pMode, 2 }, { pPosition, 42 }, { pSize, 45 }, { pPitch, 5 }, { pFeedback, 62 }, { pSpread, 70 }, { pMix, 45 }, { pReverb, 35 }, { pRevTime, 5 }, { pRvDuck, 40 }, { pRevDamp, 56 }, { pRevPre, 18 }, { pRevMod, 43 }, { pRvWidth, 85 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.16f }, { pL1Depth, 14 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 14 }, { pStability, 16 } } },
            { "Falling Echoes",    { { pMode, 2 }, { pPosition, 42 }, { pSize, 45 }, { pPitch, -5 }, { pFeedback, 62 }, { pSpread, 70 }, { pMix, 45 }, { pReverb, 35 }, { pRevTime, 5 }, { pRvDuck, 40 }, { pRevDamp, 62 }, { pRevPre, 24 }, { pRevMod, 51 }, { pRvWidth, 85 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.22f }, { pL1Depth, 18 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 16 }, { pStability, 22 } } },
            { "Looper",            { { pMode, 2 }, { pPosition, 35 }, { pSize, 60 }, { pTexture, 0 }, { pSpread, 30 }, { pMix, 100 }, { pReverb, 10 }, { pFreezeQ, 2 }, { pRvWidth, 70 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.22f }, { pL1Depth, 18 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 16 }, { pStability, 22 } } },
            { "Spectral Smear",    { { pMode, 3 }, { pPosition, 15 }, { pSize, 70 }, { pDensity, 100 }, { pTexture, 0 }, { pSpread, 70 }, { pMix, 70 }, { pReverb, 35 }, { pWkTgt, 0 }, { pWkSpeed, 15 }, { pWkDepth, 30 }, { pRvPlace, 1 }, { pChargeTime, 4 }, { pDischarge, 50 }, { pRevTime, 3.94f }, { pRevDamp, 53 }, { pRevPre, 15 }, { pRevMod, 39 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.13f }, { pL1Depth, 12 } } },
            { "Spectral Freeze",   { { pMode, 3 }, { pPosition, 30 }, { pSize, 50 }, { pDensity, 100 }, { pTexture, 0 }, { pSpread, 100 }, { pMix, 85 }, { pReverb, 45 }, { pL1Tgt, 1 }, { pL1Shape, 4 }, { pL1Rate, 0.1 }, { pL1Depth, 25 }, { pStability, 60 }, { pRevTime, 4.5f }, { pRevDamp, 53 }, { pRevPre, 15 }, { pRevMod, 39 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 13 } } },
            { "Whisper Robot",     { { pMode, 3 }, { pPosition, 12 }, { pSize, 25 }, { pDensity, 100 }, { pTexture, 48 }, { pMix, 80 }, { pReverb, 25 }, { pFolAmt, 50 }, { pFolTgt, 0 }, { pFolThr, -30 }, { pTrig, 2 }, { pScatter, 34 }, { pSpread, 65 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.13f }, { pL1Depth, 12 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 13 } } },
            { "Glass Ghosts",      { { pMode, 3 }, { pPosition, 20 }, { pSize, 60 }, { pPitch, 12 }, { pDensity, 35 }, { pTexture, 20 }, { pSpread, 100 }, { pMix, 65 }, { pReverb, 60 }, { pRevTime, 9 }, { pL2Tgt, 2 }, { pL2Shape, 4 }, { pL2Rate, 0.2 }, { pL2Depth, 10 }, { pMotion, 1 }, { pMotionRate, 20 }, { pChargeTime, 5 }, { pDischarge, 40 }, { pRevDamp, 59 }, { pRevPre, 21 }, { pRevMod, 47 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.19f }, { pL1Depth, 16 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pDistance, 90 } } },
            { "Endless Hall",      { { pPosition, 45 }, { pSize, 40 }, { pDensity, 70 }, { pSpread, 100 }, { pMix, 50 }, { pReverb, 85 }, { pRevTime, 14 }, { pRevSize, 150 }, { pRevDamp, 55 }, { pRevMod, 55 }, { pWkTgt, 1 }, { pWkSpeed, 10 }, { pWkDepth, 20 }, { pRvDuck, 20 }, { pRvPlace, 1 }, { pRevPre, 24 }, { pRvWidth, 85 }, { pJitter, 8 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.22f }, { pL1Depth, 18 }, { pStability, 22 }, { pRvRear, -4 } } },
            { "Shimmer Wash",      { { pPosition, 40 }, { pSize, 55 }, { pPitch, 12 }, { pDensity, 85 }, { pFeedback, 40 }, { pSpread, 100 }, { pMix, 55 }, { pReverb, 75 }, { pRevTime, 10 }, { pRevMod, 70 }, { pL1Tgt, 0 }, { pL1Rate, 0.07 }, { pL1Depth, 20 }, { pRvDuck, 25 }, { pRevDamp, 62 }, { pRevPre, 24 }, { pRvWidth, 85 }, { pJitter, 8 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 16 }, { pStability, 22 }, { pRvPlace, 1 }, { pRvRear, -4 } } },
            { "Broken Tape",       { { pQuality, 3 }, { pPosition, 60 }, { pSize, 20 }, { pDensity, 45 }, { pTexture, 50 }, { pScatter, 60 }, { pJitter, 20 }, { pFeedback, 30 }, { pMix, 60 }, { pReverb, 30 }, { pL1Tgt, 2 }, { pL1Shape, 4 }, { pL1Rate, 3 }, { pL1Depth, 12 }, { pRhSkip, 30 }, { pRhMode, 2 }, { pRhPulses, 9 }, { pRhRate, 0 }, { pChargeTime, 2 }, { pDischarge, 90 }, { pRevTime, 3.67f }, { pRevDamp, 59 }, { pRevPre, 21 }, { pRevMod, 47 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pSpread, 75 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pStability, 19 }, { pOutput, 3.8f } } },
            { "Lo-Fi Memory",      { { pQuality, 2 }, { pPosition, 70 }, { pSize, 55 }, { pDensity, 65 }, { pTexture, 12 }, { pSpread, 60 }, { pMix, 55 }, { pReverb, 45 }, { pRevTime, 5 }, { pWkTgt, 2 }, { pWkSpeed, 10 }, { pWkDepth, 8 }, { pL1Tgt, 0 }, { pL1Rate, 0.05 }, { pL1Depth, 25 }, { pRevDamp, 50 }, { pRevPre, 12 }, { pRevMod, 35 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 4 }, { pFeedback, 8 }, { pStability, 10 } } },
            { "Orbiting Swarm", { { pDensity, 70 }, { pSize, 15 }, { pSpread, 100 }, { pMotion, 1 }, { pMotionRate, 35 }, { pDistance, 90 }, { pMix, 60 }, { pReverb, 30 }, { pL1Tgt, 3 }, { pL1Shape, 4 }, { pL1Rate, 0.8 }, { pL1Depth, 30 }, { pStability, 20 }, { pChargeTime, 3 }, { pDischarge, 70 }, { pRevTime, 3.67f }, { pRevDamp, 59 }, { pRevPre, 21 }, { pRevMod, 47 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pScatter, 42 }, { pJitter, 7 }, { pFeedback, 8 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 } } },
            { "Sweep the Room", { { pDensity, 55 }, { pSize, 25 }, { pSpread, 100 }, { pMotion, 2 }, { pMotionRate, 25 }, { pMix, 55 }, { pReverb, 35 }, { pRevTime, 3.94f }, { pRevDamp, 50 }, { pRevPre, 12 }, { pRevMod, 35 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pScatter, 30 }, { pJitter, 4 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.1f }, { pL1Depth, 10 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 12 }, { pDistance, 90 }, { pStability, 10 } } },
            { "Euclid Grains", { { pDensity, 30 }, { pSize, 14 }, { pRhMode, 1 }, { pRhSteps, 16 }, { pRhPulses, 7 }, { pRhRate, 0 }, { pMix, 60 }, { pReverb, 25 }, { pScatter, 34 }, { pJitter, 5 }, { pFeedback, 8 }, { pSpread, 65 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.13f }, { pL1Depth, 12 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 13 }, { pStability, 13 }, { pOutput, 3 } } },
            { "Pulse in Fives", { { pDensity, 30 }, { pSize, 18 }, { pRhMode, 1 }, { pRhSteps, 10 }, { pRhPulses, 5 }, { pRhRate, 2 }, { pRhSwing, 30 }, { pMix, 60 }, { pReverb, 30 }, { pRevTime, 3.67f }, { pRevDamp, 50 }, { pRevPre, 12 }, { pRevMod, 35 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pScatter, 30 }, { pJitter, 4 }, { pFeedback, 8 }, { pSpread, 60 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.1f }, { pL1Depth, 10 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 12 }, { pStability, 10 }, { pOutput, 2.4f } } },
            { "Slow Wobble Cloud", { { pDensity, 50 }, { pSize, 40 }, { pL1Tgt, 2 }, { pL1Shape, 0 }, { pL1Rate, 0.2f }, { pL1Depth, 15 }, { pL2Tgt, 0 }, { pL2Rate, 0.1f }, { pL2Depth, 30 }, { pWkTgt, 1 }, { pWkDepth, 25 }, { pMix, 55 }, { pReverb, 40 }, { pRevTime, 4.22f }, { pRevDamp, 62 }, { pRevPre, 24 }, { pRevMod, 51 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 8 }, { pFeedback, 8 }, { pSpread, 80 }, { pStability, 22 } } },
            { "Drums Trigger the Cloud", { { pDensity, 20 }, { pSize, 20 }, { pFolAmt, 60 }, { pFolTgt, 0 }, { pFolThr, -30 }, { pTrig, 1 }, { pMix, 50 }, { pReverb, 25 }, { pScatter, 30 }, { pJitter, 4 }, { pFeedback, 8 }, { pSpread, 60 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.1f }, { pL1Depth, 10 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 12 }, { pStability, 10 } } },
            { "Envelope Swell", { { pDensity, 45 }, { pSize, 30 }, { pFolAmt, 80 }, { pFolTgt, 1 }, { pFolAtk, 80 }, { pFolRel, 600 }, { pMix, 55 }, { pReverb, 45 }, { pRevTime, 4.5f }, { pRevDamp, 62 }, { pRevPre, 24 }, { pRevMod, 51 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 8 }, { pFeedback, 8 }, { pSpread, 80 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.22f }, { pL1Depth, 18 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 16 }, { pStability, 22 } } },
            { "Major Chord Cloud", { { pDensity, 55 }, { pSize, 40 }, { pQuant, 7 }, { pChordSpread, 70 }, { pMix, 55 }, { pReverb, 40 }, { pRevTime, 4.22f }, { pRevDamp, 53 }, { pRevPre, 15 }, { pRevMod, 39 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 5 }, { pFeedback, 8 }, { pSpread, 65 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.13f }, { pL1Depth, 12 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 13 }, { pStability, 13 } } },
            { "Minor Seventh Haze", { { pDensity, 60 }, { pSize, 45 }, { pQuant, 11 }, { pChordSpread, 60 }, { pMix, 60 }, { pReverb, 55 }, { pRevTime, 5.06f }, { pRevDamp, 59 }, { pRevPre, 21 }, { pRevMod, 47 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 7 }, { pFeedback, 8 }, { pSpread, 75 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.19f }, { pL1Depth, 16 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pStability, 19 }, { pRvPlace, 1 }, { pRvRear, -4 } } },
            { "Pitch Follow Choir", { { pDensity, 65 }, { pSize, 35 }, { pQuant, 7 }, { pFollowPitch, 100 }, { pChordSpread, 50 }, { pMix, 55 }, { pReverb, 45 }, { pRevTime, 4.5f }, { pRevDamp, 50 }, { pRevPre, 12 }, { pRevMod, 35 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 4 }, { pFeedback, 8 }, { pSpread, 60 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.1f }, { pL1Depth, 10 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 12 }, { pStability, 10 } } },
            { "Reverb Behind You", { { pDensity, 40 }, { pSize, 30 }, { pRvPlace, 2 }, { pRvRear, 3 }, { pRvWidth, 100 }, { pMotion, 1 }, { pMotionRate, 15 }, { pMix, 55 }, { pReverb, 60 }, { pRevTime, 5.33f }, { pRevDamp, 56 }, { pRevPre, 18 }, { pRevMod, 43 }, { pRvDuck, 15 }, { pJitter, 6 }, { pFeedback, 8 }, { pSpread, 70 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.16f }, { pL1Depth, 14 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 14 }, { pDistance, 90 }, { pStability, 16 } } },
            { "Ducked Reverb Cloud", { { pDensity, 50 }, { pSize, 35 }, { pRvDuck, 60 }, { pMix, 55 }, { pReverb, 55 }, { pRevTime, 5.06f }, { pRevDamp, 50 }, { pRevPre, 12 }, { pRevMod, 35 }, { pRvWidth, 85 }, { pJitter, 4 }, { pFeedback, 8 }, { pSpread, 60 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.1f }, { pL1Depth, 10 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 12 }, { pStability, 10 }, { pRvPlace, 1 }, { pRvRear, -4 } } },
            { "Surround Rain", { { pDensity, 85 }, { pSize, 8 }, { pScatter, 70 }, { pSpread, 100 }, { pMotion, 1 }, { pMotionRate, 15 }, { pDistance, 100 }, { pMix, 60 }, { pReverb, 35 }, { pFolAmt, 40 }, { pFolTgt, 0 }, { pStability, 30 }, { pRevTime, 3.94f }, { pRevDamp, 62 }, { pRevPre, 24 }, { pRevMod, 51 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 8 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.22f }, { pL1Depth, 18 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 16 } } },
            { "Synced Echo",       { { pMode, 2 }, { pSync, 1 }, { pNote, 2 }, { pSize, 50 }, { pTexture, 10 }, { pFeedback, 45 }, { pMix, 45 }, { pReverb, 25 }, { pSpread, 65 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.13f }, { pL1Depth, 12 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 13 }, { pStability, 13 } } },
            { "Bar Freeze",        { { pMode, 0 }, { pFreezeQ, 2 }, { pSize, 60 }, { pDensity, 85 }, { pSpread, 100 }, { pMix, 80 }, { pReverb, 45 }, { pRevTime, 4.5f }, { pRevDamp, 53 }, { pRevPre, 15 }, { pRevMod, 39 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 5 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.13f }, { pL1Depth, 12 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 13 }, { pStability, 13 } } },
            { "Beat Loop Cloud",   { { pMode, 2 }, { pSync, 1 }, { pNote, 3 }, { pFreezeQ, 1 }, { pSpread, 60 }, { pMix, 100 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.16f }, { pL1Depth, 14 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 14 }, { pStability, 16 } } },
            { "Whole Room Cloud",  { { pFold, 1 }, { pSize, 50 }, { pDensity, 75 }, { pSpread, 100 }, { pMotion, 1 }, { pMotionRate, 20 }, { pMix, 60 }, { pReverb, 40 }, { pRevTime, 4.22f }, { pRevDamp, 59 }, { pRevPre, 21 }, { pRevMod, 47 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 7 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.19f }, { pL1Depth, 16 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pDistance, 90 }, { pStability, 19 } } },
            { "Steady Bed",        { { pStability, 100 }, { pDensity, 60 }, { pSize, 55 }, { pTexture, 10 }, { pScatter, 35 }, { pSpread, 100 }, { pMix, 70 }, { pReverb, 45 }, { pRevTime, 4.5f }, { pRevDamp, 56 }, { pRevPre, 18 }, { pRevMod, 43 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 6 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.16f }, { pL1Depth, 14 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 14 } } },
            { "Charged Cloud",     { { pChargeTime, 3 }, { pDischarge, 80 }, { pDensity, 45 }, { pSize, 25 }, { pSpread, 100 }, { pMix, 60 }, { pReverb, 35 }, { pRevTime, 3.94f }, { pRevDamp, 62 }, { pRevPre, 24 }, { pRevMod, 51 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pScatter, 46 }, { pJitter, 8 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.22f }, { pL1Depth, 18 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 16 }, { pStability, 22 } } },
            { "Hit Burst",         { { pChargeTime, 1.5f }, { pDischarge, 100 }, { pDischargeAuto, 0 }, { pDensity, 25 }, { pSize, 12 }, { pScatter, 60 }, { pJitter, 40 }, { pSpread, 100 }, { pMix, 65 }, { pReverb, 30 }, { pRevTime, 3.67f }, { pRevDamp, 56 }, { pRevPre, 18 }, { pRevMod, 43 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.16f }, { pL1Depth, 14 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 14 }, { pStability, 16 } } },
            // 1.10.0: presets that use the LFO shapes, the Walk's speed, Rotate and Skip, the chord's root, In Gain, the reverb's pre-delay and width and the rear level
            { "Square Gate Cloud", { { pDensity, 60 }, { pSize, 20 }, { pL1Tgt, 3 }, { pL1Shape, 3 }, { pL1Rate, 2.0f }, { pL1Depth, 70 }, { pL2Tgt, 2 }, { pL2Shape, 2 }, { pL2Rate, 0.25f }, { pL2Depth, 30 }, { pMix, 50 }, { pTrig, 2 }, { pFolThr, -36 }, { pChargeTime, 2 }, { pDischarge, 60 }, { pScatter, 34 }, { pJitter, 5 }, { pFeedback, 8 }, { pSpread, 65 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 13 }, { pStability, 13 } } },
            { "Wandering Size", { { pWkTgt, 1 }, { pWkSpeed, 70 }, { pWkDepth, 60 }, { pDensity, 50 }, { pMix, 50 }, { pJitter, 6 }, { pFeedback, 8 }, { pSpread, 70 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.16f }, { pL1Depth, 14 }, { pStability, 16 } } },
            { "Skipping Euclid", { { pRhMode, 1 }, { pRhSteps, 16 }, { pRhPulses, 7 }, { pRhRotate, 3 }, { pRhSkip, 25 }, { pSize, 15 }, { pMix, 50 }, { pScatter, 30 }, { pJitter, 4 }, { pFeedback, 8 }, { pSpread, 60 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.1f }, { pL1Depth, 10 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 12 }, { pStability, 10 }, { pOutput, 3.5f } } },
            { "A Minor Cloud", { { pQuant, 8 }, { pFollowPitch, 100 }, { pRoot, 9 }, { pChordSpread, 50 }, { pDensity, 60 }, { pSize, 60 }, { pReverb, 35 }, { pMix, 55 }, { pRevTime, 3.94f }, { pRevDamp, 62 }, { pRevPre, 24 }, { pRevMod, 51 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 8 }, { pFeedback, 8 }, { pSpread, 80 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.22f }, { pL1Depth, 18 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 16 }, { pStability, 22 } } },
            { "Hot Narrow Grit", { { pGain, 6 }, { pQuality, 2 }, { pTexture, 60 }, { pRevPre, 60 }, { pRvWidth, 30 }, { pRearLvl, -6 }, { pReverb, 30 }, { pMix, 50 }, { pTrig, 1 }, { pFolThr, -20 }, { pChargeTime, 1 }, { pDischarge, 100 }, { pDischargeAuto, 1 }, { pRevTime, 3.67f }, { pRevDamp, 59 }, { pRevMod, 47 }, { pRvDuck, 15 }, { pJitter, 7 }, { pFeedback, 8 }, { pSpread, 75 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.19f }, { pL1Depth, 16 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pStability, 19 } } },
            // 1.14.0: the new Quality modes, more for post and mix, and for games (Freeze is never on in a preset)
            { "Clean Long Cloud",     { { pQuality, 6 }, { pPosition, 70 }, { pSize, 60 }, { pDensity, 55 }, { pTexture, 20 }, { pSpread, 70 }, { pMix, 45 }, { pReverb, 35 }, { pRevTime, 3.94f }, { pRevDamp, 62 }, { pRevPre, 24 }, { pRevMod, 51 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 8 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.22f }, { pL1Depth, 18 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 16 }, { pStability, 22 } } },
            { "Crushed Grains",       { { pQuality, 7 }, { pPosition, 40 }, { pSize, 30 }, { pDensity, 70 }, { pTexture, 50 }, { pScatter, 40 }, { pMix, 55 }, { pReverb, 20 }, { pJitter, 7 }, { pFeedback, 8 }, { pSpread, 75 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.19f }, { pL1Depth, 16 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pStability, 19 } } },
            { "Crushed Mono Loop",    { { pQuality, 8 }, { pMode, 2 }, { pPosition, 45 }, { pSize, 50 }, { pFeedback, 40 }, { pMix, 50 }, { pOutput, -2 }, { pSpread, 60 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.1f }, { pL1Depth, 10 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 12 }, { pStability, 10 } } },
            { "Dialogue Air Bed",     { { pQuality, 5 }, { pPosition, 80 }, { pSize, 80 }, { pDensity, 35 }, { pTexture, 0 }, { pSpread, 50 }, { pMix, 15 }, { pReverb, 50 }, { pRevTime, 2.0f }, { pRevDamp, 53 }, { pRevPre, 15 }, { pRevMod, 39 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 5 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.13f }, { pL1Depth, 12 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 13 }, { pStability, 13 }, { pRvPlace, 1 }, { pRvRear, -4 } } },
            { "Subtle Width Cloud",   { { pQuality, 4 }, { pPosition, 10 }, { pSize, 25 }, { pDensity, 60 }, { pSpread, 100 }, { pMix, 20 }, { pReverb, 15 }, { pScatter, 38 }, { pJitter, 6 }, { pFeedback, 8 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.16f }, { pL1Depth, 14 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 14 }, { pStability, 16 } } },
            { "Foley Sweetener",      { { pQuality, 4 }, { pPosition, 15 }, { pSize, 15 }, { pDensity, 40 }, { pPitch, 12 }, { pMix, 15 }, { pReverb, 10 }, { pScatter, 42 }, { pJitter, 7 }, { pFeedback, 8 }, { pSpread, 75 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.19f }, { pL1Depth, 16 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pStability, 19 } } },
            { "Ambience Extender",    { { pQuality, 6 }, { pMode, 1 }, { pPosition, 60 }, { pSize, 90 }, { pDensity, 70 }, { pTexture, 30 }, { pSpread, 90 }, { pMix, 35 }, { pReverb, 40 }, { pRevTime, 4.0f }, { pRevDamp, 50 }, { pRevPre, 12 }, { pRevMod, 35 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.1f }, { pL1Depth, 10 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 12 }, { pStability, 10 } } },
            { "Bus Shimmer Tail",     { { pQuality, 5 }, { pPitch, 12 }, { pPosition, 50 }, { pSize, 50 }, { pDensity, 50 }, { pMix, 18 }, { pReverb, 45 }, { pRevTime, 3.5f }, { pRevDamp, 59 }, { pRevPre, 21 }, { pRevMod, 47 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 7 }, { pFeedback, 8 }, { pSpread, 75 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.19f }, { pL1Depth, 16 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pStability, 19 } } },
            { "Magic Portal",         { { pQuality, 5 }, { pPitch, 7 }, { pPosition, 60 }, { pSize, 40 }, { pDensity, 85 }, { pTexture, 40 }, { pMotion, 1 }, { pMotionRate, 30 }, { pMix, 55 }, { pReverb, 40 }, { pStability, 60 }, { pRevTime, 4.22f }, { pRevDamp, 59 }, { pRevPre, 21 }, { pRevMod, 47 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 7 }, { pFeedback, 8 }, { pSpread, 75 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.19f }, { pL1Depth, 16 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pDistance, 90 } } },
            { "Unstable Rift",        { { pQuality, 7 }, { pPosition, 50 }, { pSize, 35 }, { pDensity, 80 }, { pScatter, 70 }, { pJitter, 50 }, { pMix, 60 }, { pStability, 20 }, { pChargeTime, 3 }, { pDischarge, 80 }, { pDischargeAuto, 1 }, { pFeedback, 8 }, { pSpread, 65 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.13f }, { pL1Depth, 12 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 13 } } },
            { "Memory Flashback",     { { pQuality, 3 }, { pMode, 1 }, { pPosition, 85 }, { pSize, 70 }, { pDensity, 60 }, { pTexture, 30 }, { pReverse, 40 }, { pMix, 60 }, { pReverb, 50 }, { pRevTime, 4.78f }, { pRevDamp, 50 }, { pRevPre, 12 }, { pRevMod, 35 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pSpread, 60 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.1f }, { pL1Depth, 10 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 12 }, { pStability, 10 }, { pRvPlace, 1 }, { pRvRear, -4 } } },
            { "Spell Charge-Up",      { { pQuality, 5 }, { pPitch, 12 }, { pDensity, 70 }, { pSize, 30 }, { pMix, 55 }, { pReverb, 30 }, { pChargeTime, 2 }, { pDischarge, 100 }, { pStability, 50 }, { pRevTime, 3.67f }, { pRevDamp, 56 }, { pRevPre, 18 }, { pRevMod, 43 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 6 }, { pFeedback, 8 }, { pSpread, 70 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.16f }, { pL1Depth, 14 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 14 } } },
            { "Ghost Echoes",         { { pQuality, 6 }, { pMode, 2 }, { pPosition, 55 }, { pSize, 60 }, { pFeedback, 55 }, { pReverse, 50 }, { pMix, 45 }, { pReverb, 45 }, { pRevTime, 4.5f }, { pRevDamp, 59 }, { pRevPre, 21 }, { pRevMod, 47 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pSpread, 75 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.19f }, { pL1Depth, 16 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pStability, 19 } } },
            { "Radio From Afar",      { { pQuality, 8 }, { pPosition, 30 }, { pSize, 40 }, { pDensity, 50 }, { pTexture, 40 }, { pMix, 70 }, { pReverb, 25 }, { pOutput, 2 }, { pJitter, 8 }, { pFeedback, 8 }, { pSpread, 80 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.22f }, { pL1Depth, 18 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 16 }, { pStability, 22 } } },
            // 1.20: Clouds Texture, Delay Glide and Freeze
            { "Clouds Reverse Wash",  { { pMode, 1 }, { pCloudsTex, 1 }, { pSize, 70 }, { pDensity, 65 }, { pTexture, 35 }, { pFeedback, 35 }, { pReverb, 45 }, { pMix, 55 }, { pRevTime, 4.5f }, { pRevDamp, 50 }, { pRevPre, 12 }, { pRevMod, 35 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pSpread, 60 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.1f }, { pL1Depth, 10 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 12 }, { pStability, 10 } } },
            { "Tape Slide Delay",     { { pMode, 2 }, { pDelGlide, 900 }, { pPosition, 45 }, { pFeedback, 55 }, { pTexture, 60 }, { pCloudsTex, 1 }, { pMix, 50 }, { pSpread, 65 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.13f }, { pL1Depth, 12 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 13 }, { pStability, 13 } } },
            { "Frozen Grain Pad",     { { pMode, 0 }, { pFreeze, 1 }, { pSize, 60 }, { pDensity, 70 }, { pSpread, 80 }, { pReverb, 55 }, { pFeedback, 30 }, { pMix, 100 }, { pRevTime, 5.06f }, { pRevDamp, 59 }, { pRevPre, 21 }, { pRevMod, 47 }, { pRvWidth, 85 }, { pRvDuck, 15 }, { pJitter, 7 }, { pL1Tgt, 0 }, { pL1Shape, 0 }, { pL1Rate, 0.19f }, { pL1Depth, 16 }, { pWkTgt, 0 }, { pWkSpeed, 20 }, { pWkDepth, 15 }, { pStability, 19 }, { pRvPlace, 1 }, { pRvRear, -4 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        if (i == pGDist) return "How far the sound is from the listener, the same on every console: 0 is untouched, 20 is 2 m, 40 is 4 m, 60 is 8 m, 80 is 16 m, 100 is 32 m. Farther is quieter (-2.5 dB a doubling), duller (air takes the top) and has a little more room and echo; a change glides over about half a second.";
        switch (i)
        {
            case pMode:     return "How the buffer is played: Granular (a cloud of small grains), Stretch (overlapped grains that stretch time and shift pitch separately: Density becomes the speed), Looping Delay (a delay with its own pitch shift, which loops the buffer when frozen) and Spectral (a phase vocoder that smears, thins and freezes the spectrum).";
            case pPosition: return "Where in the buffer the grains are taken from. 0 is the sound that just played; 100 is the oldest sound the buffer holds. In Looping Delay it is the delay time. Drag across the main screen to move it.";
            case pSize:     return "The length of each grain, from a few milliseconds (dust, a buzz) to a second (whole phrases). In Spectral it is the blur: how long the spectrum smears. In Looping Delay it is the crossfade, or the loop length when frozen. Drag up and down on the main screen.";
            case pPitch:    return "Transposes the grains, up to two octaves either way.";
            case pDensity:  return "How many grains play at once. Left of the middle they come at random moments, sparse; to the right they come at an even beat and overlap more and more. In Stretch it is the speed the buffer is read at (left faster, middle normal, right slower to a stop); in Spectral it is how much of the spectrum is kept (a low setting keeps only the strongest partials).";
            case pTexture:  return "The shape of each grain. Low is a soft smooth window, the middle a flat-topped one, higher a sharp pluck that dies away; past about 60 % each grain is also filtered at a random frequency. In Spectral it scrambles the phases (the sound turns to a whisper) and then punches holes in the spectrum.";
            case pScatter:  return "How far each grain's start point wanders away from Position, so the cloud is wider than a single place in the buffer.";
            case pJitter:   return "A random pitch for every grain, up to an octave either way. With Notes on, each grain lands on one of those notes.";
            case pReverse:  return "The chance that a grain plays backwards. 100 plays them all in reverse.";
            case pQuant:    return "The notes the grains may play. A scale moves each grain (Pitch plus Jitter) to its nearest note; a chord gives each grain one of the chord's notes, and in Stretch, Looping Delay and Spectral you hear the whole chord. They are built on every note you play, or, with In a Key on (EXTRAS), all land in the key you pick.";
            case pSpread:   return "How far the grains are scattered across the stereo field. In Spectral it decorrelates left and right.";
            case pGain:     return "The level of the sound that goes into the buffer.";
            case pFeedback: return "Sends the output of the grains back into the buffer, filtered so the lows do not build up: echoes that smear, rising and falling repeats with Pitch, runaway clouds. Soft-clipped, so it cannot blow up.";
            case pMix:      return "The dry sound against the cloud and its reverb (equal power).";
            case pFreeze:   return "Stops recording, so the grains keep playing from what the buffer holds now. Position then moves through the frozen sound. In Looping Delay the frozen sound becomes a loop.";
            case pQuality:  return "The buffer's memory and quality: clean stereo for 1, 2, 4 or 8 seconds, clean mono for 2, lo-fi (8 bits at half the rate, grainy and aliased) for 4 s stereo or 8 s mono, and crushed (5 bits at a quarter of the rate, broken and buzzy) for 4 s stereo or 8 s mono. Changing it keeps what is recorded and the grains play on.";
            case pReverb:   return "How much of the lush reverb is mixed with the cloud (before Blend). It hears the grains, so a frozen cloud becomes a wash.";
            case pRevTime:  return "How long the reverb rings, in seconds.";
            case pRevDamp:  return "How fast the highs die in the reverb. 0 is bright, 100 is dark.";
            case pRevSize:  return "The size of the room: the length of the reverb's delay lines.";
            case pRevPre:   return "Holds the sound back before it reaches the reverb.";
            case pRevMod:   return "How much the reverb's lines drift. More makes it lusher and more shimmering; less is a clean, still room.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            case pMotion:    return "How the cloud moves round the room on a surround track: still (in front), orbiting you, or sweeping from side to side. On a stereo track it only moves the pan.";
            case pMotionRate: return "How fast the cloud orbits or sweeps.";
            case pDistance:  return "How far from the middle of the room the grains sit. 0 spreads them over every speaker; 100 puts each on the ring of speakers.";
            case pRearLvl:   return "The level of the rear speakers (on 5.1 and 7.1).";
            case pL1Tgt: case pL2Tgt: case pWkTgt: return "What this modulator moves: Position, Size, Pitch (up to a whole octave) or Density.";
            case pL1Shape: case pL2Shape: return "The wave of the LFO: sine, triangle, saw, square or a smooth random.";
            case pL1Rate: case pL2Rate: return "How fast the LFO runs.";
            case pL1Depth: case pL2Depth: case pWkDepth: return "How far the modulator moves its target.";
            case pWkSpeed:   return "How fast the random walk wanders.";
            case pRhMode:    return "Opens and closes the cloud on a beat, in every mode. Sync follows the song's tempo and position; Free runs at the song's tempo from the moment it starts; On Play restarts the pattern when the song starts. With the song stopped, the pattern runs on by itself.";
            case pRhSteps:   return "The length of the pattern, in steps.";
            case pRhPulses:  return "How many of the steps play, spread as evenly as possible (a Euclidean pattern).";
            case pRhRotate:  return "Shifts the pattern along by this many steps.";
            case pRhRate:    return "The length of one step.";
            case pRhSwing:   return "Delays every second step, for a shuffle.";
            case pRhSkip:    return "The chance that a step that should play is left out.";
            case pFolAmt:    return "How far the level of the input moves the target. The amber dot shows where it is now, here and on MAIN.";
            case pFolAtk: case pFolRel: return "How fast the follower rises and falls with the input.";
            case pFolThr:    return "The level that counts as a hit for the Transient Trigger.";
            case pFolTgt:    return "What the input level drives: Density, Size or Position.";
            case pTrig:      return "Off; On a Hit fires a burst of grains each time the input crosses the threshold; Gate lets grains play only while the input is above it.";
            case pChord:     return "The chord of a session made before 1.26.0. Choose the chord in Notes instead.";
            case pRoot:      return "The key: the root of the scale or chord. It counts while In a Key is on.";
            case pChordSpread: return "Lets the notes of a chord fall in other octaves, up to two either way.";
            case pFollowPitch: return "On: Nimbus listens to the note you play, and the grains land in the key you pick, so a melody turns into one scale or chord. It follows one note at a time, so it suits a voice or a lead. Off: the scale or chord is built on every note you play.";
            case pRvWidth:   return "How wide the reverb is: 0 is mono, 100 full stereo.";
            case pRvRear:    return "The level of the reverb in the rear speakers.";
            case pRvDuck:    return "The reverb stays low while the sound is playing and swells in the gaps.";
            case pRvPlace:   return "Where the reverb sits in the room: in front, around you, or only behind you.";
            case pSync:      return "Sets the time from the song's tempo: in Looping Delay the delay time (and the loop when frozen) is the note value; in the other modes the grain Size is the note value. Position and Size then do not set that time. A synced time may be longer than the Quality: the delay reaches back up to 8 s, a grain up to 4 s.";
            case pNote:      return "The note value for Tempo Sync.";
            case pFreezeQ:   return "When Freeze (and its release) takes hold: Now, or waiting for the next beat or bar of the song, so a frozen loop starts in time.";
            case pStability: return "Turns the cloud into a steady bed: the grains arrive evenly, scatter and pitch jitter calm down and the overlap thickens, so it hums without lumps. In Stretch it thickens the overlap, in Looping Delay it calms the wobble and the pitch jitter, in Spectral it holds the spectrum steadier and calms the phase scramble. 0 is the normal cloud.";
            case pChargeTime: return "Turns Charge on: how many seconds of sound it takes to fill the charge (0 is off). The cloud thickens as it fills. Quiet lets it leak away slowly.";
            case pDischarge: return "How big the burst is when the charge is released: more grains, thrown wider in pitch and place, scaled by how full the charge was.";
            case pDischargeAuto: return "Releases the charge by itself when it is full. Off: only the FIRE key (or a game) releases it. With Charge Time 0, FIRE still throws a small burst.";
            case pCloudsTex: return "Texture and Density work as on Clouds. Stretch and Looping Delay: Texture sweeps a low-pass (below the middle) and a high-pass (above it) over the cloud, and Density smears it through a diffuser. Granular: Texture above 75 % smears the cloud through the diffuser instead of filtering single grains. Off: the old Texture.";
            case pRhLen:     return "How long each pulse keeps the cloud open, as a share of a step. At 0, Granular plays one single grain on each pulse.";
            case pRhDry:     return "Lowers the dry sound by 12 dB between the pulses, so the beat is heard at any Mix. Off leaves the dry sound alone.";
            case pFolAuto:   return "On: quiet parts pull the target below its setting and loud parts push it above, whatever your level. Off: the level only pushes it up, as before 1.26.0.";
            case pDelGlide:  return "Looping Delay: how long the delay time takes to follow Position (and Sync). While it moves, the pitch bends like a tape delay: longer time falls, shorter time rises. 0 jumps at once, as before.";
            case pFold:      return "On a 5.1 or 7.1 track, also feeds the centre and the surround channels into the cloud (the front pair only, when off).";
            default:        return "";
        }
    }
    // The preset menu's groups, one letter per preset above, in order: '-' at the top (Init), M Music, P Post and mix, G Game and design
    // (SkPresetMenu.h). Add a letter when a preset is added: a string of the wrong length leaves the menu flat.
    inline const char* presetGroups() { return "-GGGMMMMMGGGMMMMMMGGGGPMGMGPMMMMMMMMPPGMMMPGGGGMMMG" "MMMPPPPPGGGGGG" "MMG"; }
}
