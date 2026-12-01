#pragma once

// Prism parameter table and presets: a four-line delay that can also be a crystallizer (reversed grains, a pitch that steps with every repeat),
// with an effect section (high pass, low pass, saturation, distortion, bit crush) that works only on the echoes.

#include "SkParams.h"
#include <vector>

namespace prm
{
    inline const char* const kDivNames[9]      = { "1/16", "1/8T", "1/8", "1/8.", "1/4T", "1/4", "1/4.", "1/2", "1 Bar" };
    inline constexpr double kDivBeats[9]       = { 0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0, 4.0 };
    inline const char* const kModeNames[4]     = { "Fade", "Doppler", "Shimmer", "De-Shimmer" };
    inline const char* const kTopologyNames[4] = { "Single", "Ping Pong", "Cascade", "Adrift" };

    enum Mode { mFade = 0, mDoppler, mShimmer, mDeShimmer };
    enum Topology { tSingle = 0, tPingPong, tCascade, tAdrift };
    constexpr int kLines = 4;

    enum ParamIndex
    {
        pMode, pTopology,
        pTime, pSync, pDiv, pLines, pSpacing,
        pFeedback, pPitch, pReverse, pGrain,
        pSpread, pWobble, pDuck, pFreeze,
        pHighPass, pLowPass, pSat, pDist, pBits, pRate,
        pMix, pOutput, pCeiling,
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("mode",     "Delay Mode", kModeNames, 0),
        sk::choice ("topology", "Topology",   kTopologyNames, 0),
        sk::cont   ("time",     "Time",       10.0f, 2000.0f, 1.0f, 380.0f, 0, "ms", 400.0f),
        sk::toggle ("sync",     "Tempo Sync", false),
        sk::choice ("div",      "Note",       kDivNames, 5),
        sk::cont   ("lines",    "Lines",      1.0f, 4.0f, 1.0f, 1.0f, 0, ""),
        sk::cont   ("spacing",  "Spacing",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("feedback", "Feedback",   0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("pitch",    "Pitch",      -24.0f, 24.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont   ("reverse",  "Reverse",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("grain",    "Grain",      20.0f, 500.0f, 1.0f, 150.0f, 0, "ms", 150.0f),
        sk::cont   ("spread",   "Spread",     0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("wobble",   "Wobble",     0.0f, 100.0f, 1.0f, 10.0f, 0, "%"),
        sk::cont   ("duck",     "Duck",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("freeze",   "Freeze",     false),
        sk::cont   ("highpass", "High Pass",  20.0f, 4000.0f, 1.0f, 20.0f, 0, "Hz", 300.0f),
        sk::cont   ("lowpass",  "Low Pass",   200.0f, 20000.0f, 1.0f, 12000.0f, 0, "Hz", 2500.0f),
        sk::cont   ("sat",      "Saturation", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("dist",     "Distortion", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("bits",     "Bit Depth",  1.0f, 16.0f, 0.1f, 16.0f, 1, "bit"),
        sk::cont   ("rate",     "Crush Rate", 1.0f, 40.0f, 0.1f, 1.0f, 1, "x", 4.0f),
        sk::cont   ("mix",      "Mix",        0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("output",   "Output",     -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",    -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Clean Echo",        { { pLowPass, 20000 }, { pSpread, 0 }, { pWobble, 0 }, { pFeedback, 40 } } },
            { "Ping Pong 1/8",     { { pTopology, tPingPong }, { pSync, 1 }, { pDiv, 2 }, { pFeedback, 50 }, { pLowPass, 8000 }, { pWobble, 0 } } },
            { "Tape Slap",         { { pMode, mDoppler }, { pTime, 95 }, { pFeedback, 12 }, { pWobble, 30 }, { pLowPass, 4500 }, { pHighPass, 90 }, { pSat, 30 }, { pMix, 30 } } },
            { "Dotted Dream",      { { pSync, 1 }, { pDiv, 3 }, { pLines, 2 }, { pSpacing, 33 }, { pFeedback, 55 }, { pLowPass, 6000 }, { pSpread, 70 }, { pWobble, 15 }, { pMix, 38 } } },
            { "Crystallizer",      { { pTime, 420 }, { pPitch, 12 }, { pReverse, 100 }, { pGrain, 160 }, { pFeedback, 62 }, { pLowPass, 9000 }, { pSpread, 60 }, { pMix, 45 } } },
            { "Crystal Fifths",    { { pSync, 1 }, { pDiv, 5 }, { pLines, 2 }, { pPitch, 7 }, { pReverse, 100 }, { pGrain, 120 }, { pFeedback, 58 }, { pSpread, 80 }, { pLowPass, 8000 }, { pMix, 42 } } },
            { "Crystal Fall",      { { pTime, 520 }, { pPitch, -5 }, { pReverse, 100 }, { pGrain, 200 }, { pFeedback, 65 }, { pLowPass, 5000 }, { pSpread, 60 }, { pMix, 42 } } },
            { "Shimmer",           { { pMode, mShimmer }, { pTime, 620 }, { pFeedback, 62 }, { pLowPass, 9000 }, { pSpread, 75 }, { pWobble, 25 }, { pMix, 40 } } },
            { "Abyss",             { { pMode, mDeShimmer }, { pTime, 780 }, { pFeedback, 66 }, { pLowPass, 2200 }, { pWobble, 35 }, { pSpread, 60 }, { pMix, 45 } } },
            { "Reverse Echo",      { { pTime, 500 }, { pReverse, 100 }, { pGrain, 250 }, { pFeedback, 35 }, { pLowPass, 10000 }, { pMix, 40 } } },
            { "Frozen Pad",        { { pTime, 700 }, { pFreeze, 1 }, { pLines, 3 }, { pReverse, 55 }, { pGrain, 300 }, { pSpread, 100 }, { pLowPass, 7000 }, { pWobble, 40 }, { pMix, 60 } } },
            { "Rising Spiral",     { { pTime, 360 }, { pPitch, 3 }, { pReverse, 30 }, { pFeedback, 76 }, { pLowPass, 6000 }, { pSpread, 60 }, { pMix, 45 } } },
            { "Falling Spiral",    { { pTime, 360 }, { pPitch, -3 }, { pReverse, 30 }, { pFeedback, 76 }, { pLowPass, 4000 }, { pSpread, 60 }, { pMix, 45 } } },
            { "Dialogue Bloom",    { { pSync, 1 }, { pDiv, 5 }, { pFeedback, 55 }, { pDuck, 90 }, { pLowPass, 7000 }, { pHighPass, 150 }, { pSpread, 60 }, { pMix, 48 } } },
            { "Whisper Ghost",     { { pTime, 460 }, { pPitch, -7 }, { pReverse, 100 }, { pGrain, 90 }, { pFeedback, 55 }, { pLowPass, 3000 }, { pDuck, 60 }, { pSpread, 90 }, { pMix, 50 } } },
            { "Glass Rain",        { { pTime, 240 }, { pPitch, 19 }, { pReverse, 80 }, { pGrain, 40 }, { pFeedback, 70 }, { pSpread, 100 }, { pLowPass, 14000 }, { pMix, 40 } } },
            { "Long Cathedral",    { { pTime, 920 }, { pLines, 2 }, { pSpacing, 25 }, { pFeedback, 72 }, { pLowPass, 4500 }, { pWobble, 22 }, { pSpread, 80 }, { pMix, 38 } } },
            { "Octave Cascade",    { { pTime, 300 }, { pPitch, 12 }, { pFeedback, 80 }, { pLowPass, 3500 }, { pSpread, 70 }, { pMix, 40 } } },
            { "Cascade Staircase", { { pTopology, tCascade }, { pSync, 1 }, { pDiv, 2 }, { pLines, 4 }, { pSpacing, 0 }, { pFeedback, 50 }, { pLowPass, 7000 }, { pSpread, 70 }, { pMix, 42 } } },
            { "Adrift Stars",      { { pTopology, tAdrift }, { pTime, 340 }, { pLines, 4 }, { pSpacing, 70 }, { pFeedback, 55 }, { pLowPass, 9000 }, { pSpread, 90 }, { pWobble, 30 }, { pMix, 45 } } },
            { "Four Lines Reverse", { { pTime, 330 }, { pLines, 4 }, { pSpacing, 45 }, { pReverse, 50 }, { pGrain, 180 }, { pFeedback, 52 }, { pSpread, 85 }, { pMix, 42 } } },
            { "Lo-Fi Tape",        { { pMode, mDoppler }, { pTime, 310 }, { pFeedback, 48 }, { pHighPass, 120 }, { pLowPass, 3800 }, { pSat, 45 }, { pBits, 10 }, { pRate, 3 }, { pWobble, 45 }, { pMix, 35 } } },
            { "Broken Radio",      { { pTime, 260 }, { pFeedback, 58 }, { pHighPass, 800 }, { pLowPass, 3500 }, { pDist, 55 }, { pBits, 8 }, { pRate, 6 }, { pWobble, 20 }, { pMix, 42 } } },
            { "Warm Saturated Echo", { { pTime, 430 }, { pFeedback, 52 }, { pSat, 65 }, { pLowPass, 6500 }, { pHighPass, 80 }, { pMix, 35 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pMode:     return "How the delay behaves. Fade: turning Time crossfades to the new time (no pitch bend). Doppler: turning Time glides, so the pitch bends like a tape or a moving source. Shimmer: every repeat is joined by an octave-up copy (or the Pitch you set), so the echo builds a chord of octaves. De-Shimmer: the same, going down.";
            case pTopology: return "How the lines are joined. Single: every line echoes on its own. Ping Pong: the repeats jump between left and right. Cascade: each line feeds the next, so one echo walks through all the lines. Adrift: Single, but each line's time and place slowly wander.";
            case pTime:     return "The time of the first line, in milliseconds. Not used while Tempo Sync is on.";
            case pSync:     return "The time follows the song's tempo (Note sets the length).";
            case pDiv:      return "Only used with Tempo Sync on: the length of one repeat (T is a triplet, a dot makes it half as long again).";
            case pLines:    return "How many delay lines run, 1 to 4. With one line it is a plain delay; more lines make a pattern of echoes.";
            case pSpacing:  return "How far apart the lines' times are: 0 puts every line at Time; 100 puts them at 1, 2, 3 and 4 times Time.";
            case pFeedback: return "How much of each repeat goes round again. 100 never dies away (the loop is soft-limited, so it will not run away).";
            case pPitch:    return "How far the pitch steps with every repeat, in semitones: +12 shimmers up an octave each time, -12 sinks. In Shimmer and De-Shimmer, 0 means an octave.";
            case pReverse:  return "How much of the delay is played backwards, in grains. 100 reverses every line; in between the lines are reversed one after another (with four lines, 25 reverses the first line only). Reversed grains reverse again on the way round, so the repeats alternate.";
            case pGrain:    return "The length of the reversed grains. Short is glassy and rippling, long is a clear reversed phrase.";
            case pSpread:   return "How far the lines are placed to the left and right of the centre.";
            case pWobble:   return "A slow random waver in the delay time (a worn tape or a spring): it also hides the grain of the pitch shift.";
            case pDuck:     return "The repeats stay low while the sound is playing and swell up in the gaps. Good for dialogue.";
            case pFreeze:   return "Holds what is going round in the loop as a pad: nothing new goes in, nothing dies away.";
            case pHighPass: return "Effects on the echoes only (not the dry sound), applied again on every repeat: a high-pass filter. Everything below this goes thin.";
            case pLowPass:  return "A low-pass filter on the echoes, applied again on every repeat, so they get darker as they go. 20000 is open.";
            case pSat:      return "Soft saturation of the echoes: they warm up and compress, a little more on every repeat.";
            case pDist:     return "Hard distortion of the echoes: harsh and loud, clipping on every pass.";
            case pBits:     return "Bit crush on the echoes: 16 is clean, lower grits them up, 1 is a square wave.";
            case pRate:     return "Sample-rate crush on the echoes: 1 is clean, higher holds each sample longer for aliasing and a metallic fizz.";
            case pMix:      return "The dry sound is full up to 50 %; above that it fades out. The repeats are full at 50 % and above.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            default:        return "";
        }
    }
}
