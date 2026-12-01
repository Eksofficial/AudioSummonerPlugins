#pragma once

// Chantry parameter table and presets: chorus, flanger, comb filter, choir and reverb on one axis. A bank of 1 to 16 modulated delay lines whose count,
// lengths and feedback change smoothly along Density (Flange, Chorus, Comb, Choir, Room), optionally tuned to the notes of a scale.

#include "SkParams.h"
#include <vector>

namespace chn
{
    inline const char* const kRootNames[12]  = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    inline const char* const kScaleNames[9]  = { "Major", "Minor", "Fifths", "Octaves", "Pentatonic", "Whole Tone", "Diminished", "Major 7", "Minor 7" };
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
        kNumParams = pPan0 + kLines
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
        if (i >= pLvl0 && i < pPan0) return "This line's own level. Drag its bar up or down on the main screen. Double-click the bar to reset.";
        if (i >= pPan0) return "Moves this line left or right of where it sits. Drag its bar sideways on the main screen. Double-click the bar to reset.";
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
            default:        return "";
        }
    }
}
