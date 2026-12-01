#pragma once

// Prism parameter table and presets: a delay that can also be a crystallizer (reversed grains, a pitch that steps with every repeat).

#include "SkParams.h"
#include <vector>

namespace prm
{
    inline const char* const kDivNames[9] = { "1/16", "1/8T", "1/8", "1/8.", "1/4T", "1/4", "1/4.", "1/2", "1 Bar" };
    inline constexpr double kDivBeats[9] = { 0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0, 4.0 };

    enum ParamIndex
    {
        pTime, pSync, pDiv,
        pFeedback, pPitch,
        pCrystal, pGrain,
        pTone, pSpread, pWobble,
        pDuck, pFreeze,
        pMix, pOutput, pCeiling,
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("time",     "Time",       10.0f, 2000.0f, 1.0f, 380.0f, 0, "ms", 400.0f),
        sk::toggle ("sync",     "Tempo Sync", false),
        sk::choice ("div",      "Note",       kDivNames, 5),
        sk::cont   ("feedback", "Feedback",   0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("pitch",    "Pitch",      -24.0f, 24.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont   ("crystal",  "Crystal",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("grain",    "Grain",      20.0f, 500.0f, 1.0f, 150.0f, 0, "ms", 150.0f),
        sk::cont   ("tone",     "Tone",       -100.0f, 100.0f, 1.0f, -15.0f, 0, "%"),
        sk::cont   ("spread",   "Spread",     0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("wobble",   "Wobble",     0.0f, 100.0f, 1.0f, 10.0f, 0, "%"),
        sk::cont   ("duck",     "Duck",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("freeze",   "Freeze",     false),
        sk::cont   ("mix",      "Mix",        0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("output",   "Output",     -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",    -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Clean Echo",        { { pTone, 0 }, { pSpread, 0 }, { pWobble, 0 }, { pFeedback, 40 } } },
            { "Ping Pong 1/8",     { { pSync, 1 }, { pDiv, 2 }, { pSpread, 100 }, { pFeedback, 50 }, { pTone, -20 }, { pWobble, 0 } } },
            { "Tape Slap",         { { pTime, 95 }, { pFeedback, 12 }, { pWobble, 30 }, { pTone, -45 }, { pSpread, 20 }, { pMix, 30 } } },
            { "Dotted Dream",      { { pSync, 1 }, { pDiv, 3 }, { pFeedback, 55 }, { pTone, -35 }, { pSpread, 70 }, { pWobble, 15 }, { pMix, 38 } } },
            { "Crystallizer",      { { pTime, 420 }, { pPitch, 12 }, { pCrystal, 100 }, { pGrain, 160 }, { pFeedback, 62 }, { pTone, -25 }, { pSpread, 60 }, { pMix, 45 } } },
            { "Crystal Fifths",    { { pSync, 1 }, { pDiv, 5 }, { pPitch, 7 }, { pCrystal, 100 }, { pGrain, 120 }, { pFeedback, 58 }, { pSpread, 80 }, { pTone, -30 }, { pMix, 42 } } },
            { "Crystal Fall",      { { pTime, 520 }, { pPitch, -5 }, { pCrystal, 100 }, { pGrain, 200 }, { pFeedback, 65 }, { pTone, -40 }, { pSpread, 60 }, { pMix, 42 } } },
            { "Shimmer",           { { pTime, 620 }, { pPitch, 12 }, { pCrystal, 0 }, { pFeedback, 62 }, { pTone, -20 }, { pSpread, 75 }, { pWobble, 25 }, { pMix, 40 } } },
            { "Abyss",             { { pTime, 780 }, { pPitch, -12 }, { pFeedback, 66 }, { pTone, -62 }, { pWobble, 35 }, { pSpread, 60 }, { pMix, 45 } } },
            { "Reverse Echo",      { { pTime, 500 }, { pCrystal, 100 }, { pGrain, 250 }, { pFeedback, 35 }, { pTone, -15 }, { pMix, 40 } } },
            { "Frozen Pad",        { { pTime, 700 }, { pFreeze, 1 }, { pCrystal, 55 }, { pGrain, 300 }, { pSpread, 100 }, { pTone, -25 }, { pWobble, 40 }, { pMix, 60 } } },
            { "Rising Spiral",     { { pTime, 360 }, { pPitch, 3 }, { pCrystal, 30 }, { pFeedback, 76 }, { pTone, -35 }, { pSpread, 60 }, { pMix, 45 } } },
            { "Falling Spiral",    { { pTime, 360 }, { pPitch, -3 }, { pCrystal, 30 }, { pFeedback, 76 }, { pTone, -45 }, { pSpread, 60 }, { pMix, 45 } } },
            { "Dialogue Bloom",    { { pSync, 1 }, { pDiv, 5 }, { pFeedback, 55 }, { pDuck, 90 }, { pTone, -30 }, { pSpread, 60 }, { pMix, 48 } } },
            { "Whisper Ghost",     { { pTime, 460 }, { pPitch, -7 }, { pCrystal, 100 }, { pGrain, 90 }, { pFeedback, 55 }, { pTone, -55 }, { pDuck, 60 }, { pSpread, 90 }, { pMix, 50 } } },
            { "Glass Rain",        { { pTime, 240 }, { pPitch, 19 }, { pCrystal, 80 }, { pGrain, 40 }, { pFeedback, 70 }, { pSpread, 100 }, { pTone, -10 }, { pMix, 40 } } },
            { "Long Cathedral",    { { pTime, 920 }, { pFeedback, 72 }, { pTone, -42 }, { pWobble, 22 }, { pSpread, 80 }, { pMix, 38 } } },
            { "Octave Cascade",    { { pTime, 300 }, { pPitch, 12 }, { pFeedback, 80 }, { pTone, -50 }, { pSpread, 70 }, { pMix, 40 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pTime:     return "The time between repeats, in milliseconds. Turning it glides the pitch like a tape delay. Not used while Tempo Sync is on.";
            case pSync:     return "The time follows the song's tempo (Note sets the length).";
            case pDiv:      return "Only used with Tempo Sync on: the length of one repeat (T is a triplet, a dot makes it half as long again).";
            case pFeedback: return "How much of each repeat goes round again. 100 never dies away (the loop is soft-limited, so it will not run away).";
            case pPitch:    return "How far the pitch steps with every repeat, in semitones: +12 shimmers up an octave each time, -12 sinks. The first repeat is already shifted by this much.";
            case pCrystal:  return "0 is a plain echo. Raising it cuts every repeat into short grains and plays each one backwards, so the echoes swirl and reverse (and reverse again on the way round, so repeats alternate).";
            case pGrain:    return "The length of the reversed grains. Short is glassy and rippling, long is a clear reversed phrase.";
            case pTone:     return "Tilts the repeats as they go round: to the left each repeat gets darker, to the right it gets thinner and brighter.";
            case pSpread:   return "0 is the same echo on both sides. 100 is a full ping-pong: the repeats jump from side to side.";
            case pWobble:   return "A slow random waver in the delay time (a worn tape or a spring): it also hides the grain of the pitch shift.";
            case pDuck:     return "The repeats stay low while the sound is playing and swell up in the gaps. Good for dialogue.";
            case pFreeze:   return "Holds what is going round in the loop as a pad: nothing new goes in, nothing dies away (Tone still shapes it).";
            case pMix:      return "The dry sound is full up to 50 %; above that it fades out. The repeats are full at 50 % and above.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            default:        return "";
        }
    }
}
