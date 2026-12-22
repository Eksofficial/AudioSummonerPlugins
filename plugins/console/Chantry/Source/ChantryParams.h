#pragma once

// Chantry parameter table and presets: chorus, flanger, comb filter, choir and reverb on one axis. A bank of 1 to 16 modulated delay lines whose count,
// lengths and feedback change smoothly along Density (Flange, Chorus, Comb, Choir, Room), optionally tuned to the notes of a scale.

#include "SkParams.h"
#include <vector>

namespace chn
{
    inline const char* const kRootNames[12]  = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    inline const char* const kScaleNames[10] = { "Major", "Minor", "Fifths", "Octaves", "Pentatonic", "Whole Tone", "Diminished", "Major 7", "Minor 7", "Custom" };
    inline const char* const kJourneyNames[3] = { "Manual", "On Play", "On a Note" };
    inline const char* const kPlaceNames[4] = { "Spread", "Pairs", "Rear Odd", "Rings" };
    inline const char* const kSendNames[2] = { "Channel", "Pan" };      // Channel: each line is sent whole to one channel (one speaker); Pan: the older cosine-law pan
    inline const char* const kCrowdNames[4] = { "Whispers", "Chant", "Horde", "Swarm" };
    inline const char* const kFrzNames[2] = { "Hold", "Slow Decay" };
    inline const char* const kNoteNames[10]  = { "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/8.", "1/4T", "1/4", "1/4.", "1/2" };
    inline constexpr double kNoteBeats[10]   = { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0 };
    inline const char* const kModNames[6]    = { "1/4", "1/2", "1 Bar", "2 Bars", "4 Bars", "8 Bars" };      // one turn of the wave that moves the lines
    inline constexpr double kModBeats[6]     = { 1.0, 2.0, 4.0, 8.0, 16.0, 32.0 };
    inline const char* const kRegionNames[5] = { "Flange", "Chorus", "Comb", "Choir", "Room" };
    constexpr int kLines = 16;

    enum ParamIndex
    {
        pDensity, pSize, pFeedback, pDecay, pDamping, pModRate, pModDepth, pSpread,
        pRoot, pScale, pTune, pFreeze,
        pSync, pSizeNote, pModNote, pPreDelay, pLowCut, pHighCut, pDuck,
        pMix, pOutput, pCeiling,
        pLvl0,                                    // each line's own level (dB) and pan (added to where it sits): drag its bar
        pPan0 = pLvl0 + kLines,
        pNote0 = pPan0 + kLines,                  // page 2: your own scale (twelve notes), then glide, fine tune, octave spread, follow the input's pitch
        pGlide = pNote0 + 12, pFine, pOctSpread, pFollowRoot,
        pJMode, pJFrom, pJTo, pJBars, pJCurve,    // the journey: Density that moves by itself
        pPlace, pRotate, pRearLvl,                // where the lines sit
        pRtLow, pRtMid, pRtHigh, pEarly, pDiffuse, // the room's tone
        pLoopHp, pLoopLp, pFrzIn, pFrzOut, pFrzMode, pDuckRel,
        pCrowd, pCrowdType, pCrowdLvl, pCrowdScatter, pCrowdDetune, pMenace,                  // page 3: Crowd and Menace
        pSend,                                    // how a line is placed: sent to a channel, or panned
        pGDist,                                                                     // the game Distance, shared by every console (SkDistance.h)
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("density",  "Density",    0.0f, 100.0f, 0.1f, 25.0f, 0, "%"),
        sk::cont   ("size",     "Size",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("feedback", "Feedback",   -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("decay",    "Decay",      0.1f, 20.0f, 0.01f, 2.5f, 2, "s", 2.0f),
        sk::cont   ("damping",  "Damping",    0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("modrate",  "Mod Rate",   0.05f, 8.0f, 0.01f, 0.6f, 2, "Hz", 1.0f),
        sk::cont   ("moddepth", "Mod Depth",  0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("spread",   "Spread",     0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::choice ("root",     "Root",       kRootNames, 0),
        sk::choice ("scale",    "Scale",      kScaleNames, 0),
        sk::cont   ("tune",     "Tune",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("freeze",   "Freeze",     false),
        sk::toggle ("sync",     "Tempo Sync", false),
        sk::choice ("sizenote", "Size Note",  kNoteNames, 4),
        sk::choice ("modnote",  "Mod Note",   kModNames, 2),
        sk::cont   ("predelay", "Pre-Delay",  0.0f, 250.0f, 0.5f, 0.0f, 1, "ms", 40.0f),
        sk::cont   ("lowcut",   "Low Cut",    20.0f, 2000.0f, 1.0f, 20.0f, 0, "Hz", 150.0f),
        sk::cont   ("highcut",  "High Cut",   1000.0f, 20000.0f, 1.0f, 20000.0f, 0, "Hz", 6000.0f),
        sk::cont   ("duck",     "Duck",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("mix",      "Mix",        0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("output",   "Output",     -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",    -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("lvl1", "Line 1 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl2", "Line 2 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl3", "Line 3 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl4", "Line 4 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl5", "Line 5 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl6", "Line 6 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl7", "Line 7 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl8", "Line 8 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl9", "Line 9 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl10", "Line 10 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl11", "Line 11 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl12", "Line 12 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl13", "Line 13 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl14", "Line 14 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl15", "Line 15 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl16", "Line 16 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("pan1", "Line 1 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pan2", "Line 2 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pan3", "Line 3 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pan4", "Line 4 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pan5", "Line 5 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pan6", "Line 6 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pan7", "Line 7 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pan8", "Line 8 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pan9", "Line 9 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pan10", "Line 10 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pan11", "Line 11 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pan12", "Line 12 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pan13", "Line 13 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pan14", "Line 14 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pan15", "Line 15 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pan16", "Line 16 Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("noteC", "Note C", true), sk::toggle ("noteCs", "Note C#", false), sk::toggle ("noteD", "Note D", true), sk::toggle ("noteDs", "Note D#", false),
        sk::toggle ("noteE", "Note E", true), sk::toggle ("noteF", "Note F", true), sk::toggle ("noteFs", "Note F#", false), sk::toggle ("noteG", "Note G", true),
        sk::toggle ("noteGs", "Note G#", false), sk::toggle ("noteA", "Note A", true), sk::toggle ("noteAs", "Note A#", false), sk::toggle ("noteB", "Note B", true),
        sk::cont   ("glide",    "Glide",        5.0f, 1000.0f, 1.0f, 30.0f, 0, "ms", 100.0f),
        sk::cont   ("fine",     "Fine Tune",    -50.0f, 50.0f, 1.0f, 0.0f, 0, "ct"),
        sk::cont   ("octspread", "Octave Spread", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("followroot", "Follow Pitch", false),
        sk::choice ("jmode",    "Journey",      kJourneyNames, 0),
        sk::cont   ("jfrom",    "Journey From", 0.0f, 100.0f, 0.1f, 5.0f, 1, "%"),
        sk::cont   ("jto",      "Journey To",   0.0f, 100.0f, 0.1f, 95.0f, 1, "%"),
        sk::cont   ("jbars",    "Journey Time", 1.0f, 32.0f, 1.0f, 8.0f, 0, "bars"),
        sk::cont   ("jcurve",   "Journey Curve", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("place",    "Placement",    kPlaceNames, 0),
        sk::cont   ("rotate",   "Rotate",       0.0f, 360.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont   ("rearlvl",  "Rear Level",   -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("rtlow",    "Decay Lows",   0.25f, 4.0f, 0.01f, 1.0f, 2, "x", 1.0f),
        sk::cont   ("rtmid",    "Decay Mids",   0.25f, 4.0f, 0.01f, 1.0f, 2, "x", 1.0f),
        sk::cont   ("rthigh",   "Decay Highs",  0.25f, 4.0f, 0.01f, 1.0f, 2, "x", 1.0f),
        sk::cont   ("early",    "Early Reflections", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("diffuse",  "Diffusion",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("looplow",  "Loop High-pass", 20.0f, 2000.0f, 1.0f, 20.0f, 0, "Hz", 150.0f),
        sk::cont   ("loophigh", "Loop Low-pass", 1000.0f, 20000.0f, 1.0f, 20000.0f, 0, "Hz", 6000.0f),
        sk::cont   ("frzin",    "Freeze In",    0.01f, 10.0f, 0.01f, 0.05f, 2, "s", 1.0f),
        sk::cont   ("frzout",   "Freeze Out",   0.01f, 20.0f, 0.01f, 0.05f, 2, "s", 2.0f),
        sk::choice ("frzmode",  "Freeze Mode",  kFrzNames, 0),
        sk::cont   ("duckrel",  "Duck Release", 20.0f, 2000.0f, 1.0f, 20.0f, 0, "ms", 300.0f),
        sk::cont   ("crowd",    "Crowd",        0.0f, 16.0f, 1.0f, 0.0f, 0, "voices"),
        sk::choice ("crowdtype", "Crowd Type",  kCrowdNames, 1),
        sk::cont   ("crowdlvl", "Crowd Level",  -24.0f, 6.0f, 0.1f, -6.0f, 1, "dB"),
        sk::cont   ("crowdscat", "Scatter",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("crowddet", "Detune",       0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("menace",   "Menace",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("send",     "Send",         kSendNames, 0),
        sk::cont   ("gdist", "Distance", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Chorus",             { { pDensity, 25 }, { pModDepth, 40 }, { pMix, 45 } } },
            { "Wide Ensemble",      { { pDensity, 32 }, { pSize, 65 }, { pModDepth, 55 }, { pModRate, 0.35f }, { pSpread, 100 }, { pMix, 50 }, { pLoopHp, 120 }, { pLoopLp, 12000 } } },
            { "Shallow Chorus",     { { pDensity, 22 }, { pSize, 25 }, { pModDepth, 25 }, { pModRate, 0.9f }, { pMix, 35 }, { pLoopLp, 14000 } } },
            { "Jet Flanger",        { { pDensity, 3 }, { pFeedback, 70 }, { pModRate, 0.18f }, { pModDepth, 75 }, { pMix, 50 }, { pLoopHp, 150 }, { pLoopLp, 9000 } } },
            { "Negative Flange",    { { pDensity, 3 }, { pFeedback, -75 }, { pModRate, 0.3f }, { pModDepth, 60 }, { pMix, 50 }, { pLoopHp, 200 } } },
            { "Slow Flange",        { { pDensity, 6 }, { pFeedback, 55 }, { pModRate, 0.07f }, { pModDepth, 90 }, { pMix, 45 }, { pLoopLp, 8000 } } },
            { "Comb Pipe",          { { pDensity, 50 }, { pSize, 20 }, { pFeedback, 85 }, { pModDepth, 0 }, { pMix, 50 }, { pLoopLp, 6000 }, { pGlide, 200 }, { pMenace, 20 } } },
            { "Odd Harmonics",      { { pDensity, 50 }, { pSize, 20 }, { pFeedback, -85 }, { pModDepth, 0 }, { pMix, 50 }, { pLoopLp, 7000 }, { pOutput, -2 } } },
            { "Tuned Pipes (C)",    { { pDensity, 50 }, { pFeedback, 88 }, { pTune, 100 }, { pScale, 2 }, { pModDepth, 8 }, { pMix, 55 }, { pGlide, 120 }, { pOctSpread, 60 } } },
            { "Plucked Strings",    { { pDensity, 48 }, { pSize, 15 }, { pFeedback, 92 }, { pTune, 100 }, { pScale, 4 }, { pDamping, 60 }, { pModDepth, 0 }, { pMix, 60 }, { pOctSpread, 50 }, { pGlide, 10 }, { pOutput, -6 } } },
            { "Choir of Fifths",    { { pDensity, 72 }, { pDecay, 4 }, { pTune, 100 }, { pScale, 2 }, { pSpread, 90 }, { pModDepth, 25 }, { pMix, 45 }, { pGlide, 200 }, { pOctSpread, 70 }, { pRtHigh, 0.7 } } },
            { "Choir (Minor)",      { { pDensity, 75 }, { pDecay, 5 }, { pTune, 100 }, { pScale, 1 }, { pSpread, 85 }, { pModDepth, 30 }, { pMix, 50 }, { pGlide, 250 }, { pRtHigh, 0.7 } } },
            { "Major Seventh Hall", { { pDensity, 80 }, { pDecay, 6 }, { pTune, 100 }, { pScale, 7 }, { pDamping, 50 }, { pSpread, 90 }, { pMix, 45 }, { pRtLow, 1.2 }, { pRtHigh, 0.8 }, { pEarly, 30 } } },
            { "Drone Chord",        { { pDensity, 78 }, { pDecay, 12 }, { pTune, 100 }, { pScale, 8 }, { pMix, 70 }, { pFrzIn, 2 }, { pFrzOut, 4 }, { pFrzMode, 1 }, { pGlide, 400 } } },
            { "Small Room",         { { pDensity, 100 }, { pSize, 20 }, { pDecay, 0.5f }, { pDamping, 55 }, { pModDepth, 10 }, { pMix, 25 }, { pEarly, 60 }, { pDiffuse, 40 }, { pRtHigh, 0.8 } } },
            { "Dialogue Room",      { { pDensity, 100 }, { pSize, 30 }, { pDecay, 0.9f }, { pDamping, 60 }, { pModDepth, 15 }, { pSpread, 50 }, { pMix, 18 }, { pEarly, 50 }, { pRtLow, 0.8 }, { pDiffuse, 30 } } },
            { "Hall",               { { pDensity, 100 }, { pSize, 55 }, { pDecay, 2.4f }, { pDamping, 45 }, { pModDepth, 25 }, { pMix, 30 }, { pEarly, 30 }, { pDiffuse, 60 }, { pRtLow, 1.2 }, { pRtHigh, 0.8 } } },
            { "Cathedral",          { { pDensity, 100 }, { pSize, 85 }, { pDecay, 7.5f }, { pDamping, 55 }, { pModDepth, 30 }, { pMix, 35 }, { pEarly, 20 }, { pDiffuse, 80 }, { pRtLow, 1.3 }, { pRtHigh, 0.7 } } },
            { "Tuned Cathedral",    { { pDensity, 100 }, { pSize, 80 }, { pDecay, 8 }, { pTune, 75 }, { pScale, 0 }, { pDamping, 50 }, { pMix, 38 }, { pRtHigh, 0.8 }, { pGlide, 300 }, { pOctSpread, 60 } } },
            { "Freeze-Ready Hall",      { { pDensity, 100 }, { pSize, 70 }, { pDecay, 10 }, { pMix, 60 }, { pFrzIn, 1.5 }, { pFrzOut, 3 }, { pDiffuse, 70 } } },
            { "Haunted Corridor",   { { pDensity, 88 }, { pSize, 60 }, { pDecay, 4.5f }, { pTune, 60 }, { pScale, 6 }, { pModDepth, 60 }, { pModRate, 0.2f }, { pFeedback, 0 }, { pMix, 42 }, { pRtHigh, 0.6 }, { pEarly, 40 }, { pCrowd, 4 }, { pCrowdType, 0 }, { pCrowdLvl, -14 }, { pMenace, 30 } } },
            { "Whisper Room",       { { pDensity, 94 }, { pSize, 35 }, { pDecay, 1.6f }, { pDamping, 75 }, { pMix, 28 }, { pEarly, 70 }, { pRtHigh, 0.6 }, { pCrowd, 6 }, { pCrowdType, 0 }, { pCrowdLvl, -12 } } },
            { "From Chorus to Room", { { pDensity, 62 }, { pSize, 45 }, { pDecay, 1.8f }, { pFeedback, 40 }, { pTune, 40 }, { pMix, 40 }, { pJMode, 1 }, { pJFrom, 20 }, { pJTo, 80 }, { pJBars, 16 } } },
            { "Metal Room",         { { pDensity, 90 }, { pSize, 25 }, { pDecay, 3.0f }, { pTune, 100 }, { pScale, 3 }, { pDamping, 20 }, { pMix, 40 }, { pRtHigh, 1.6 }, { pDiffuse, 10 }, { pEarly, 60 }, { pMenace, 25 } } },
            { "Pentatonic Hall", { { pDensity, 62 }, { pScale, 9 }, { pTune, 80 }, { pNote0, 1 }, { pNote0 + 5, 0 }, { pNote0 + 11, 0 }, { pNote0 + 2, 1 }, { pNote0 + 4, 1 }, { pNote0 + 7, 1 }, { pNote0 + 9, 1 }, { pMix, 45 }, { pGlide, 150 }, { pOctSpread, 50 } } },
            { "Drone Fifths", { { pDensity, 40 }, { pScale, 9 }, { pTune, 100 }, { pNote0, 1 }, { pNote0 + 2, 0 }, { pNote0 + 4, 0 }, { pNote0 + 5, 0 }, { pNote0 + 9, 0 }, { pNote0 + 11, 0 }, { pNote0 + 7, 1 }, { pDecay, 5 }, { pMix, 50 }, { pGlide, 500 }, { pRtLow, 1.4 } } },
            { "Journey Rise", { { pJMode, 1 }, { pJFrom, 5 }, { pJTo, 90 }, { pJBars, 8 }, { pMix, 50 }, { pJCurve, 70 } } },
            { "Journey on a Note", { { pJMode, 2 }, { pJFrom, 90 }, { pJTo, 10 }, { pJBars, 4 }, { pMix, 50 } } },
            { "Glide Choir", { { pDensity, 70 }, { pScale, 4 }, { pTune, 70 }, { pGlide, 250 }, { pMix, 50 } } },
            { "Rear Rings", { { pDensity, 50 }, { pPlace, 3 }, { pSpread, 100 }, { pRearLvl, 3 }, { pMix, 50 } } },
            { "Pairs Surround Chorus", { { pDensity, 30 }, { pPlace, 1 }, { pSpread, 100 }, { pMix, 50 } } },
            { "Long Low Tail", { { pDensity, 92 }, { pDecay, 6 }, { pRtLow, 2.0f }, { pRtHigh, 0.6f }, { pMix, 40 } } },
            { "Bright Short Hall", { { pDensity, 90 }, { pDecay, 1.5f }, { pRtLow, 0.6f }, { pRtHigh, 1.5f }, { pMix, 35 } } },
            { "Early Reflections Room", { { pDensity, 85 }, { pEarly, 50 }, { pDiffuse, 40 }, { pDecay, 1.8f }, { pMix, 35 } } },
            { "Dark Loop", { { pDensity, 55 }, { pFeedback, 35 }, { pLoopLp, 3000 }, { pLoopHp, 120 }, { pMix, 45 }, { pMenace, 40 } } },
            { "Freeze-Ready Pad", { { pDensity, 70 }, { pFrzIn, 0.3f }, { pFrzOut, 2.0f }, { pFrzMode, 1 }, { pMix, 60 } } },
            { "Ducking Choir", { { pDensity, 60 }, { pScale, 4 }, { pTune, 60 }, { pDuck, 60 }, { pDuckRel, 400 }, { pMix, 55 } } },
            { "Follow the Singer", { { pDensity, 55 }, { pFollowRoot, 1 }, { pTune, 80 }, { pScale, 0 }, { pMix, 50 } } },
            { "Whispering Crowd", { { pDensity, 80 }, { pDecay, 2.5f }, { pCrowd, 10 }, { pCrowdType, 0 }, { pCrowdLvl, -8 }, { pCrowdScatter, 70 }, { pMenace, 15 }, { pMix, 45 } } },
            { "Horde Closing In", { { pDensity, 88 }, { pDecay, 3.0f }, { pCrowd, 14 }, { pCrowdType, 2 }, { pCrowdLvl, -6 }, { pCrowdScatter, 55 }, { pCrowdDetune, 60 }, { pMenace, 70 }, { pMix, 50 } } },
            // 1.16.0: presets that use Tempo Sync, a custom scale, the line levels and pans, the room filters, Fine Tune, Octaves, Rotate and the journey's curve
            { "Tempo Chorus 1/8.", { { pSync, 1 }, { pSizeNote, 5 }, { pModNote, 3 }, { pDensity, 25 }, { pModDepth, 50 }, { pMix, 40 }, { pLoopHp, 100 } } },
            { "Desert Choir (Custom Scale)", { { pDensity, 70 }, { pDecay, 3.0f }, { pTune, 100 }, { pScale, 9 }, { pNote0 + 1, 1 }, { pNote0 + 2, 0 }, { pNote0 + 8, 1 }, { pNote0 + 9, 0 }, { pNote0 + 10, 1 }, { pNote0 + 11, 0 }, { pMix, 45 }, { pGlide, 180 }, { pOctSpread, 60 } } },
            { "Fanned Lines", { { pDensity, 75 }, { pSpread, 50 }, { pMix, 40 },
                                { pLvl0 + 2, -4 }, { pLvl0 + 3, -4 }, { pLvl0 + 4, -8 }, { pLvl0 + 5, -8 }, { pLvl0 + 6, -12 }, { pLvl0 + 7, -12 },
                                { pPan0, -80 }, { pPan0 + 1, 80 }, { pPan0 + 2, -60 }, { pPan0 + 3, 60 }, { pPan0 + 4, -40 }, { pPan0 + 5, 40 }, { pPan0 + 6, -20 }, { pPan0 + 7, 20 }, { pLoopHp, 80 }, { pLoopLp, 15000 } } },
            { "Dark Distant Cathedral", { { pDensity, 100 }, { pDecay, 5.0f }, { pPreDelay, 60 }, { pLowCut, 150 }, { pHighCut, 5000 }, { pRoot, 2 }, { pScale, 1 }, { pTune, 60 }, { pFine, -12 }, { pOctSpread, 40 }, { pRtMid, 1.4f }, { pRotate, 180 }, { pMix, 35 }, { pMenace, 25 } } },
            { "Slow-Start Journey", { { pJMode, 1 }, { pJFrom, 5 }, { pJTo, 95 }, { pJBars, 16 }, { pJCurve, 80 }, { pMix, 40 } } },
            { "Rotated Rings", { { pDensity, 45 }, { pPlace, 3 }, { pRotate, 180 }, { pDecay, 3.0f }, { pMix, 40 } } },
            // 1.20.0: more for post and mix, and for games (Freeze is never on in a preset)
            { "Vocal Doubler",         { { pDensity, 20 }, { pSize, 30 }, { pModDepth, 35 }, { pModRate, 0.35f }, { pSpread, 85 }, { pMix, 35 }, { pLowCut, 150 } } },
            { "Dialogue Small Booth",  { { pDensity, 92 }, { pSize, 12 }, { pDecay, 0.35f }, { pDamping, 60 }, { pEarly, 50 }, { pMix, 22 }, { pLowCut, 120 }, { pHighCut, 9000 } } },
            { "Phone Line Comb",       { { pDensity, 48 }, { pSize, 20 }, { pFeedback, 55 }, { pMix, 45 }, { pLowCut, 400 }, { pHighCut, 3400 } } },
            { "Wide Pad Chorus",       { { pDensity, 28 }, { pSize, 60 }, { pModDepth, 70 }, { pModRate, 0.25f }, { pSpread, 100 }, { pMix, 60 }, { pHighCut, 12000 } } },
            { "Short Plate Glue",      { { pDensity, 96 }, { pSize, 35 }, { pDecay, 1.1f }, { pDamping, 30 }, { pDiffuse, 60 }, { pMix, 18 }, { pLowCut, 200 }, { pDuck, 30 } } },
            { "Mix Bus Air Room",      { { pDensity, 100 }, { pSize, 45 }, { pDecay, 0.8f }, { pDamping, 20 }, { pEarly, 30 }, { pMix, 12 }, { pLowCut, 300 } } },
            { "Strong Chorus",         { { pDensity, 22 }, { pSize, 50 }, { pModDepth, 90 }, { pModRate, 0.8f }, { pSpread, 100 }, { pMix, 70 } } },
            { "Big Choir Wall",        { { pDensity, 75 }, { pSize, 70 }, { pDecay, 5.0f }, { pTune, 70 }, { pScale, 2 }, { pModDepth, 60 }, { pMix, 75 }, { pCrowd, 6 }, { pCrowdType, 1 }, { pCrowdLvl, -8 } } },
            { "Cultist Chant",         { { pDensity, 70 }, { pSize, 55 }, { pDecay, 4.0f }, { pTune, 80 }, { pScale, 1 }, { pMix, 55 }, { pCrowd, 10 }, { pCrowdType, 1 }, { pCrowdLvl, -6 }, { pCrowdScatter, 60 }, { pMenace, 35 }, { pOutput, -3 } } },
            { "Ghost Whispers",        { { pDensity, 90 }, { pSize, 50 }, { pDecay, 3.0f }, { pDamping, 50 }, { pMix, 45 }, { pCrowd, 8 }, { pCrowdType, 0 }, { pCrowdLvl, -6 }, { pCrowdScatter, 80 }, { pMenace, 20 } } },
            { "Rioting Mob",           { { pDensity, 95 }, { pSize, 60 }, { pDecay, 2.0f }, { pMix, 40 }, { pCrowd, 16 }, { pCrowdType, 2 }, { pCrowdLvl, -4 }, { pCrowdScatter, 90 }, { pCrowdDetune, 70 }, { pMenace, 50 }, { pOutput, -3 } } },
            { "Insect Swarm",          { { pDensity, 40 }, { pSize, 25 }, { pFeedback, 30 }, { pMix, 45 }, { pCrowd, 12 }, { pCrowdType, 3 }, { pCrowdLvl, -6 }, { pCrowdDetune, 80 }, { pMenace, 40 } } },
            { "Boss Arena Hall",       { { pDensity, 100 }, { pSize, 85 }, { pDecay, 7.0f }, { pDamping, 35 }, { pMix, 45 }, { pCrowd, 6 }, { pCrowdType, 2 }, { pCrowdLvl, -12 }, { pMenace, 60 }, { pDuck, 40 } } },
            { "Spirit Voice",          { { pDensity, 55 }, { pSize, 40 }, { pFeedback, -40 }, { pModDepth, 80 }, { pModRate, 0.15f }, { pTune, 60 }, { pScale, 3 }, { pMix, 65 }, { pCrowd, 3 }, { pCrowdType, 0 }, { pCrowdLvl, -10 } } },
            // 1.26: presets that mix all sixteen lines (levels, pans), use the notes Eb, F and F#, Ceiling, Freeze and the game Distance
            { "Sixteen Lines, Fanned", { { pDensity, 75 }, { pSize, 65 }, { pDecay, 4 }, { pMix, 45 }, { pSpread, 100 }, { pCeiling, -2 },
                { pLvl0 + 8, -4 }, { pLvl0 + 9, -4 }, { pLvl0 + 10, -6 }, { pLvl0 + 11, -6 }, { pLvl0 + 12, -8 }, { pLvl0 + 13, -8 }, { pLvl0 + 14, -10 }, { pLvl0 + 15, -10 },
                { pPan0 + 8, -80 }, { pPan0 + 9, 80 }, { pPan0 + 10, -55 }, { pPan0 + 11, 55 }, { pPan0 + 12, -30 }, { pPan0 + 13, 30 }, { pPan0 + 14, -100 }, { pPan0 + 15, 100 } } },
            { "Blues Scale Choir",   { { pDensity, 58 }, { pScale, 9 }, { pTune, 90 }, { pNote0, 1 }, { pNote0 + 2, 0 }, { pNote0 + 4, 0 }, { pNote0 + 9, 0 }, { pNote0 + 11, 0 }, { pNote0 + 3, 1 }, { pNote0 + 5, 1 }, { pNote0 + 6, 1 }, { pNote0 + 7, 1 }, { pNote0 + 10, 1 }, { pMix, 48 }, { pGlide, 120 }, { pOctSpread, 40 }, { pDecay, 3.5f } } },
            { "Eb Lydian Cloud",     { { pDensity, 66 }, { pScale, 9 }, { pTune, 100 }, { pNote0, 1 }, { pNote0 + 4, 0 }, { pNote0 + 11, 0 }, { pNote0 + 2, 1 }, { pNote0 + 3, 1 }, { pNote0 + 5, 1 }, { pNote0 + 7, 1 }, { pNote0 + 9, 1 }, { pNote0 + 10, 1 }, { pMix, 50 }, { pSize, 75 }, { pDecay, 6 } } },
            { "Long Held Hall",      { { pDensity, 70 }, { pSize, 80 }, { pDecay, 16 }, { pDamping, 55 }, { pMix, 55 }, { pSpread, 70 }, { pFrzOut, 4 } } },
            { "Game: Far Chapel",    { { pDensity, 50 }, { pSize, 85 }, { pDecay, 5.5f }, { pDamping, 60 }, { pMix, 40 }, { pGDist, 70 }, { pPreDelay, 35 }, { pCeiling, -3 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        if (i == pGDist) return "How far the sound is from the listener, the same on every console: 0 is untouched, 20 is 2 m, 40 is 4 m, 60 is 8 m, 80 is 16 m, 100 is 32 m. Farther is quieter (-2.5 dB a doubling), duller (air takes the top) and has a little more room and echo; a change glides over about half a second.";
        if (i >= pNote0 && i < pNote0 + 12) return "Ticks this note into your own scale. These keys are in the tuning panel when Scale is Custom: the lines ring at the ticked notes.";
        if (i >= pLvl0 && i < pPan0) return "This line's own level. Drag its bar up or down on the main screen. Double-click the bar to reset.";
        if (i >= pPan0 && i < pNote0) return "Moves this line left or right of where it sits. Drag its bar sideways on the main screen. Double-click the bar to reset.";
        switch (i)
        {
            case pDensity:  return "The axis of the plugin. 0 is a flanger (one short line), around 25 a chorus (a few voices), 50 a comb filter (a pair of resonant lines), 75 a choir (six lines that sing), 100 a reverb (sixteen lines mixed together). Everything in between is a smooth morph.";
            case pSize:     return "How long the lines are: a flanger's sweep, a chorus's spread of voices, a comb's pitch, a room's size.";
            case pFeedback: return "How much of each line goes round again, for the flanger, chorus, comb and choir ranges. Negative feeds back upside down: a comb with only the odd harmonics. Fades out towards the Room, where Decay takes over.";
            case pDecay:    return "How long the room rings, in seconds (the time to fall by 60 dB). Takes over from Feedback as Density goes up to the Room.";
            case pDamping:  return "How fast the highs die in the loop. 0 is bright, 100 is dark.";
            case pModRate:  return "The speed of the wave that moves the lines' lengths.";
            case pModDepth: return "How far the lines move: a flanger sweep, a chorus shimmer, or a room that breathes.";
            case pSpread:   return "How far the lines are placed apart, left and right (and, on a surround track, all the way round you).";
            case pRoot:     return "The key note of the Tune. Each line's length can be snapped so it rings at a note of the Scale starting here.";
            case pScale:    return "Which notes the lines ring at. Each line takes the next note of the scale, climbing up.";
            case pTune:     return "How far the lines snap to their notes. 0 leaves them free; 100 makes every line ring exactly at a note, so a comb becomes a tuned pipe, a choir a chord and a room a reverb that rings in a key.";
            case pFreeze:   return "Holds what is going round in the lines as a pad: nothing new goes in and nothing dies away.";
            case pSync:     return "The lines follow the song's tempo: Size becomes a note length (the longest line is that long) and Mod Rate becomes the length of one turn of the wave.";
            case pSizeNote: return "Only used with Tempo Sync on: the length of the longest line.";
            case pModNote:  return "Only used with Tempo Sync on: how long one turn of the wave that moves the lines takes.";
            case pPreDelay: return "Holds the sound back before it reaches the lines, in milliseconds (the dry sound is not delayed).";
            case pLowCut:   return "A high-pass on the lines' sound only (the dry sound is not touched): keeps the mud out of a big room.";
            case pHighCut:  return "A low-pass on the lines' sound only: darker, further away.";
            case pDuck:     return "The lines stay low while the sound is playing and swell up in the gaps.";
            case pMix:      return "The dry sound against the lines.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            case pGlide:    return "How fast a line's length slides when it changes (a note, Density, Tune): short is a jump, long is a glide between notes.";
            case pFine:     return "Detunes every line from the scale, in cents.";
            case pOctSpread: return "How far the lines climb over the octaves as they go up the scale. 100 is the full climb, 0 keeps every line in one octave.";
            case pFollowRoot: return "Listens to the pitch of the input and uses its note as the Root, so the lines ring in key with a melody.";
            case pJMode:    return "Density that moves by itself: Manual leaves it to the Density dial; On Play starts a journey when the song starts; On a Note starts one at each new note or hit in the input.";
            case pJFrom: case pJTo: return "Where the journey starts and ends on the Density axis (0 is Flange, 100 is Room).";
            case pJBars:    return "How long the journey takes, in bars at the song's tempo.";
            case pJCurve:   return "The shape of the journey: below 50 it hurries at the start, above 50 it lingers.";
            case pPlace:    return "How the lines are laid out in the room: Spread evenly, in Pairs, odd lines Rear (behind you), or Rings that turn in opposite directions. Only on 5.1 and 7.1 (or with the monitor key on): a stereo track has just its two sides.";
            case pSend:     return "Channel sends each line whole to one channel (one speaker on 5.1 and 7.1), left and right in turn, so the wet sound weighs the same on both sides. Pan places a line between channels as before.";
            case pRotate:   return "Turns the whole layout round the room. On a stereo track it turns the pair's picture: 90 moves every line to one side, 180 swaps left and right (with BIN on, you hear the 7.1 room turn).";
            case pRearLvl:  return "The level of the rear speakers (on 5.1 and 7.1).";
            case pRtLow: case pRtMid: case pRtHigh: return "How long the lows, mids and highs of the room ring, as a multiple of Decay.";
            case pEarly:    return "Adds the first reflections of a room (a few taps in the first 60 ms) to the lines.";
            case pDiffuse:  return "Smears the sound before it enters the lines, for a denser, smoother wash.";
            case pLoopHp:   return "A high-pass inside the loop: the lows do not build up as the sound goes round.";
            case pLoopLp:   return "A low-pass inside the loop: every pass gets darker.";
            case pFrzIn:    return "How long the input takes to fade out once Freeze is on (the sound already going round is held at once).";
            case pFrzOut:   return "How long the frozen sound takes to let go.";
            case pFrzMode:  return "Hold keeps the frozen sound as it is; Slow Decay lets it fade over a long time.";
            case pCrowd:    return "A crowd made from the sound: this many voices (0 is off), each a copy that is a little late, a little out of tune and sits at its own place round you. They fade in one by one as you turn it up.";
            case pCrowdType: return "What the crowd is: Whispers (thin, breathy, trembling), Chant (a warm unison that drifts in pitch), Horde (many low, rough, detuned voices) or Swarm (fast, high, insect-like).";
            case pCrowdLvl: return "The level of the crowd in the wet sound.";
            case pCrowdScatter: return "How far apart in time the voices are: low makes one thick unison, high a crowd that has not started together.";
            case pCrowdDetune: return "How far each voice drifts in pitch (a slow vibrato at its own speed).";
            case pMenace:   return "One value that turns the crowd from friendly to threatening: the voices drift wider, go darker and grittier, and tremble. A game can drive this as an enemy closes in.";
            case pDuckRel:  return "How fast the lines come back after the sound that ducked them.";
            default:        return "";
        }
    }
    // The preset menu's groups, one letter per preset above, in order: '-' at the top (Init), M Music, P Post and mix, G Game and design
    // (SkPresetMenu.h). Add a letter when a preset is added: a string of the wrong length leaves the menu flat.
    inline const char* presetGroups() { return "-MMMMMGMMMMMMMPPPPMGGGMGMMGMMPPPPPGMMMGGMMMGMP" "PPPMPPMGGGGGGG" "MMMMG"; }
}
