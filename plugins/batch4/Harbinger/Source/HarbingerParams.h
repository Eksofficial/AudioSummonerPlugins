#pragma once

// Harbinger parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace hrb
{
    enum ParamIndex
    {
        pCharacter,     // which kind of rise and impact
        pLenMode,       // Length in seconds, or in bars of the host tempo
        pSeconds,       // time from the start to the hit
        pBars,          // the same, in bars (4/4) of the host tempo
        pIntensity,     // how big and dense
        pBright,        // dark to bright
        pWeight,        // how deep and long the boom is
        pTail,          // how long the tail rings after the hit
        pGap,           // the silent inhale just before the hit
        pSpread,        // how wide and active the surround is
        pOwn,           // level of your own sound layered into the hit
        pFormat,        // channel layout of the rendered file
        pFollow,        // start with the host transport
        pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdPlay = 0, cmdArm = 1, cmdStop = 2 };

    inline const char* const kCharacters[] = { "Cinematic", "Horror", "Fantasy", "Sci-fi", "Epic Drums", "Bass Drop" };
    inline const char* const kLenModes[]   = { "Seconds", "Bars" };
    inline const char* const kFormats[]    = { "Auto (track)", "Stereo", "Binaural", "5.1", "7.1" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("character", "Character", kCharacters, 0),
        sk::choice ("lenmode",   "Length unit", kLenModes, 0),
        sk::cont ("seconds",   "Length",     0.5f, 30.0f, 0.1f, 8.0f, 1, "s", 6.0f),
        sk::cont ("bars",      "Bars",       1.0f, 16.0f, 1.0f, 4.0f, 0, ""),
        sk::cont ("intensity", "Intensity",  0.0f, 100.0f, 1.0f, 75.0f, 0, "%"),
        sk::cont ("bright",    "Brightness", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("weight",    "Weight",     0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("tail",      "Tail",       0.5f, 12.0f, 0.1f, 4.0f, 1, "s", 3.0f),
        sk::cont ("gap",       "Pre-hit gap", 0.0f, 1.5f, 0.01f, 0.35f, 2, "s", 0.35f),
        sk::cont ("spread",    "Spread",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("own",       "Own sound",  0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::choice ("format",  "File format", kFormats, 0),
        sk::toggle ("follow",  "Start with host", false),
        sk::cont ("output",    "Output", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling",   "Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Cinematic Hit",    {} },
            { "Horror Stinger",   { { pCharacter, 1 }, { pSeconds, 3.0f }, { pIntensity, 85 }, { pBright, -20 }, { pWeight, 50 }, { pTail, 5.0f }, { pGap, 0.25f } } },
            { "Epic Drum Rise",   { { pCharacter, 4 }, { pSeconds, 12.0f }, { pIntensity, 85 }, { pWeight, 70 }, { pTail, 5.0f }, { pGap, 0.4f } } },
            { "Bass Drop",        { { pCharacter, 5 }, { pSeconds, 4.0f }, { pIntensity, 80 }, { pBright, -30 }, { pWeight, 90 }, { pTail, 3.0f }, { pGap, 0.5f } } },
            { "Sci-fi Charge",    { { pCharacter, 3 }, { pSeconds, 5.0f }, { pIntensity, 80 }, { pBright, 30 }, { pWeight, 45 }, { pTail, 2.5f }, { pGap, 0.2f } } },
            { "Fantasy Doom",     { { pCharacter, 2 }, { pSeconds, 10.0f }, { pIntensity, 70 }, { pBright, 10 }, { pWeight, 70 }, { pTail, 7.0f }, { pGap, 0.4f } } },
            { "Slow Dread",       { { pCharacter, 1 }, { pSeconds, 20.0f }, { pIntensity, 60 }, { pBright, -25 }, { pWeight, 70 }, { pTail, 9.0f }, { pGap, 0.9f } } },
            { "Short Impact",     { { pSeconds, 1.0f }, { pIntensity, 90 }, { pTail, 2.0f }, { pGap, 0.08f } } },
            { "Orbit Rise",       { { pCharacter, 3 }, { pSeconds, 6.0f }, { pIntensity, 65 }, { pBright, 10 }, { pTail, 3.5f }, { pGap, 0.3f }, { pSpread, 100 } } },
            { "Trailer Slam",     { { pSeconds, 6.0f }, { pIntensity, 100 }, { pWeight, 85 }, { pTail, 6.0f }, { pGap, 0.5f } } },
            { "Wide Hall Hit",    { { pCharacter, 4 }, { pSeconds, 4.0f }, { pIntensity, 70 }, { pWeight, 55 }, { pTail, 12.0f }, { pGap, 0.3f } } },
            { "Front Punch",      { { pSeconds, 2.0f }, { pIntensity, 85 }, { pWeight, 60 }, { pTail, 1.5f }, { pGap, 0.12f }, { pSpread, 20 } } },
            { "Rise on the Bar",  { { pLenMode, 1 }, { pBars, 4 }, { pIntensity, 75 }, { pTail, 4.0f }, { pGap, 0.3f } } },
            { "Two Bars Epic",    { { pCharacter, 4 }, { pLenMode, 1 }, { pBars, 2 }, { pIntensity, 85 }, { pWeight, 70 }, { pTail, 4.0f }, { pGap, 0.2f } } },
            { "Glass Cathedral",  { { pCharacter, 2 }, { pSeconds, 7.0f }, { pIntensity, 60 }, { pBright, 50 }, { pWeight, 35 }, { pTail, 11.0f }, { pGap, 0.45f } } },
            { "Subterranean",     { { pCharacter, 5 }, { pSeconds, 15.0f }, { pIntensity, 75 }, { pBright, -60 }, { pWeight, 100 }, { pTail, 8.0f }, { pGap, 0.6f } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pCharacter: return "The kind of rise and impact: Cinematic, Horror, Fantasy, Sci-fi, Epic Drums or Bass Drop. It sets which layers carry the build and what the hit is made of.";
            case pLenMode:   return "Length in seconds, or in bars of the host tempo (4/4).";
            case pSeconds:   return "Time from the start to the hit (0.5 to 30 s). The hit lands exactly here.";
            case pBars:      return "Time from the start to the hit in bars of the host tempo (4/4). Used when Length unit is Bars.";
            case pIntensity: return "How big, dense and loud: the build gets thicker and the hit harder.";
            case pBright:    return "Dark to bright: the colour of the noise, the crack, the metal and the tail.";
            case pWeight:    return "How deep and long the boom is, and how much body the hit has.";
            case pTail:      return "How long the hit rings after it lands. The file ends at the end of the tail.";
            case pGap:       return "The silent inhale just before the hit: the build cuts, a short reverse wash pulls in, then silence, then the hit. 0 runs the build straight into the hit.";
            case pSpread:    return "How wide and active the surround is: the orbits, the rise from the rears, the wide reverse swell and the opening tail. Low is a front-focused hit; stereo and 5.1 / 7.1 all follow it.";
            case pOwn:       return "Level of your own sound (ARM INPUT, or drop a file) layered into the hit. Nothing happens without a sound.";
            case pFormat:    return "Channel layout of the file you drag out: Stereo, Binaural, 5.1 or 7.1. Auto follows the track's layout (or Headphones).";
            case pFollow:    return "Start the sound when the host starts playing, and stop it when the host stops.";
            case pOutput:    return "Output level of the sound (and the file).";
            case pCeiling:   return "Maximum output level (look-ahead limiter).";
            default:         return "";
        }
    }
}
