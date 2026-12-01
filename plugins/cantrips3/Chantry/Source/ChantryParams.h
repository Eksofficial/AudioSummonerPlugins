#pragma once

// Chantry parameter table and presets: chorus, flanger, comb filter, choir and reverb on one axis. A bank of 1 to 16 modulated delay lines whose count,
// lengths and feedback change smoothly along Density (Flange, Chorus, Comb, Choir, Room), optionally tuned to the notes of a scale.

#include "SkParams.h"
#include <vector>

namespace chn
{
    inline const char* const kRootNames[12]  = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    inline const char* const kScaleNames[9]  = { "Major", "Minor", "Fifths", "Octaves", "Pentatonic", "Whole Tone", "Diminished", "Major 7", "Minor 7" };
    inline const char* const kRegionNames[5] = { "Flange", "Chorus", "Comb", "Choir", "Room" };
    constexpr int kLines = 16;

    enum ParamIndex
    {
        pDensity, pSize, pFeedback, pDecay, pDamping, pModRate, pModDepth, pSpread,
        pRoot, pScale, pTune, pFreeze,
        pMix, pOutput, pCeiling,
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
        sk::cont   ("mix",      "Mix",        0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("output",   "Output",     -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",    -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Chorus",             { { pDensity, 25 }, { pModDepth, 40 }, { pMix, 45 } } },
            { "Wide Ensemble",      { { pDensity, 32 }, { pSize, 65 }, { pModDepth, 55 }, { pModRate, 0.35f }, { pSpread, 100 }, { pMix, 50 } } },
            { "Shallow Chorus",     { { pDensity, 22 }, { pSize, 25 }, { pModDepth, 25 }, { pModRate, 0.9f }, { pMix, 35 } } },
            { "Jet Flanger",        { { pDensity, 3 }, { pFeedback, 70 }, { pModRate, 0.18f }, { pModDepth, 75 }, { pMix, 50 } } },
            { "Negative Flange",    { { pDensity, 3 }, { pFeedback, -75 }, { pModRate, 0.3f }, { pModDepth, 60 }, { pMix, 50 } } },
            { "Slow Flange",        { { pDensity, 6 }, { pFeedback, 55 }, { pModRate, 0.07f }, { pModDepth, 90 }, { pMix, 45 } } },
            { "Comb Pipe",          { { pDensity, 50 }, { pSize, 20 }, { pFeedback, 85 }, { pModDepth, 0 }, { pMix, 50 } } },
            { "Odd Harmonics",      { { pDensity, 50 }, { pSize, 20 }, { pFeedback, -85 }, { pModDepth, 0 }, { pMix, 50 } } },
            { "Tuned Pipes (C)",    { { pDensity, 50 }, { pFeedback, 88 }, { pTune, 100 }, { pScale, 2 }, { pModDepth, 8 }, { pMix, 55 } } },
            { "Plucked Strings",    { { pDensity, 48 }, { pSize, 15 }, { pFeedback, 92 }, { pTune, 100 }, { pScale, 4 }, { pDamping, 60 }, { pModDepth, 0 }, { pMix, 60 } } },
            { "Choir of Fifths",    { { pDensity, 72 }, { pDecay, 4 }, { pTune, 100 }, { pScale, 2 }, { pSpread, 90 }, { pModDepth, 25 }, { pMix, 45 } } },
            { "Choir (Minor)",      { { pDensity, 75 }, { pDecay, 5 }, { pTune, 100 }, { pScale, 1 }, { pSpread, 85 }, { pModDepth, 30 }, { pMix, 50 } } },
            { "Major Seventh Hall", { { pDensity, 80 }, { pDecay, 6 }, { pTune, 100 }, { pScale, 7 }, { pDamping, 50 }, { pSpread, 90 }, { pMix, 45 } } },
            { "Drone Chord",        { { pDensity, 78 }, { pDecay, 12 }, { pTune, 100 }, { pScale, 8 }, { pFreeze, 1 }, { pMix, 70 } } },
            { "Small Room",         { { pDensity, 100 }, { pSize, 20 }, { pDecay, 0.5f }, { pDamping, 55 }, { pModDepth, 10 }, { pMix, 25 } } },
            { "Dialogue Room",      { { pDensity, 100 }, { pSize, 30 }, { pDecay, 0.9f }, { pDamping, 60 }, { pModDepth, 15 }, { pSpread, 50 }, { pMix, 18 } } },
            { "Hall",               { { pDensity, 100 }, { pSize, 55 }, { pDecay, 2.4f }, { pDamping, 45 }, { pModDepth, 25 }, { pMix, 30 } } },
            { "Cathedral",          { { pDensity, 100 }, { pSize, 85 }, { pDecay, 7.5f }, { pDamping, 55 }, { pModDepth, 30 }, { pMix, 35 } } },
            { "Tuned Cathedral",    { { pDensity, 100 }, { pSize, 80 }, { pDecay, 8 }, { pTune, 75 }, { pScale, 0 }, { pDamping, 50 }, { pMix, 38 } } },
            { "Frozen Hall",        { { pDensity, 100 }, { pSize, 70 }, { pDecay, 10 }, { pFreeze, 1 }, { pMix, 60 } } },
            { "Haunted Corridor",   { { pDensity, 88 }, { pSize, 60 }, { pDecay, 4.5f }, { pTune, 60 }, { pScale, 6 }, { pModDepth, 60 }, { pModRate, 0.2f }, { pFeedback, 0 }, { pMix, 42 } } },
            { "Whisper Room",       { { pDensity, 94 }, { pSize, 35 }, { pDecay, 1.6f }, { pDamping, 75 }, { pMix, 28 } } },
            { "From Chorus to Room", { { pDensity, 62 }, { pSize, 45 }, { pDecay, 1.8f }, { pFeedback, 40 }, { pTune, 40 }, { pMix, 40 } } },
            { "Metal Room",         { { pDensity, 90 }, { pSize, 25 }, { pDecay, 3.0f }, { pTune, 100 }, { pScale, 3 }, { pDamping, 20 }, { pMix, 40 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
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
            case pMix:      return "The dry sound against the lines.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            default:        return "";
        }
    }
}
