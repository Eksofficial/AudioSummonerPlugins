#pragma once

// Reach parameter table and presets: a voice reaches for a machine.

#include "SkParams.h"
#include <vector>

namespace rch
{
    enum ParamIndex
    {
        pReach,                        // the gap: 0 is the plain voice, 100 is the machine, between them the two reach for each other
        pPitch,                        // the machine's own pitch (its buzz)
        pBands,                        // how many bands the machine hears the voice in (fewer: bigger pixels in height)
        pHold,                         // how many frames it holds each picture (more: bigger pixels in time)
        pColours,                      // how many levels it sees each pixel in
        pGrit,                         // the machine's own sample rate and bits
        pSpark,                        // the spark in the gap
        pMachineLvl,                   // the machine's level
        pOutput,
        kNumParams
    };

    enum Command { cmdNone = 0, cmdArm = 1, cmdPlay = 2 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("reach",    "Reach",         0.0f, 100.0f, 0.1f, 50.0f, 0, "%"),
        sk::cont ("pitch",    "Machine Pitch", 60.0f, 400.0f, 1.0f, 130.0f, 0, "Hz", 150.0f),
        sk::cont ("bands",    "Bands",         4.0f, 64.0f, 1.0f, 20.0f, 0, "", 20.0f),
        sk::cont ("hold",     "Frame Hold",    1.0f, 16.0f, 1.0f, 3.0f, 0, ""),
        sk::cont ("colours",  "Colours",       2.0f, 32.0f, 1.0f, 10.0f, 0, "", 10.0f),
        sk::cont ("grit",     "Grit",          0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont ("spark",    "Spark",         0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("machlvl",  "Machine Level", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("output",   "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Reach",              {} },
            { "Almost Human",       { { pReach, 18 }, { pBands, 48 }, { pHold, 1 }, { pColours, 28 }, { pGrit, 0 }, { pSpark, 25 } } },
            { "Android Dawn",       { { pReach, 50 }, { pPitch, 140 }, { pBands, 24 }, { pHold, 2 }, { pColours, 14 }, { pSpark, 60 } } },
            { "Fully Synthetic",    { { pReach, 100 }, { pPitch, 120 }, { pBands, 14 }, { pHold, 3 }, { pColours, 8 }, { pGrit, 20 }, { pSpark, 0 } } },
            { "Cold Contact",       { { pReach, 50 }, { pPitch, 110 }, { pBands, 18 }, { pHold, 3 }, { pColours, 10 }, { pSpark, 100 } } },
            { "Tin Voice",          { { pReach, 100 }, { pPitch, 190 }, { pBands, 28 }, { pHold, 1 }, { pColours, 20 }, { pGrit, 10 }, { pSpark, 0 } } },
            { "Old Terminal",       { { pReach, 100 }, { pPitch, 90 }, { pBands, 10 }, { pHold, 4 }, { pColours, 6 }, { pGrit, 55 }, { pSpark, 0 } } },
            { "Pixel Ghost",        { { pReach, 82 }, { pPitch, 150 }, { pBands, 8 }, { pHold, 8 }, { pColours, 4 }, { pGrit, 60 }, { pSpark, 40 } } },
            { "Gentle Glitch",      { { pReach, 30 }, { pPitch, 160 }, { pBands, 40 }, { pHold, 2 }, { pColours, 24 }, { pGrit, 8 }, { pSpark, 70 } } },
            { "Deep Machine",       { { pReach, 100 }, { pPitch, 70 }, { pBands, 16 }, { pHold, 4 }, { pColours, 9 }, { pGrit, 30 }, { pMachineLvl, -2 }, { pSpark, 0 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pReach:     return "The gap between the voice and the machine. 0 is your voice as it is. 100 is the machine speaking in its place. In between the two reach for each other, and where the gap is smallest a spark jumps.";
            case pPitch:     return "The machine's own pitch: the buzz it speaks on, whatever pitch the voice had. Low is a deep drone, high is a thin tin voice.";
            case pBands:     return "How many bands the machine hears the voice in. Fewer is coarser: bigger pixels in height, the voice reduced to a few broad colours.";
            case pHold:      return "How long the machine holds each picture of the voice, in frames. More is bigger pixels in time: the voice moves in steps.";
            case pColours:   return "How many levels the machine sees each pixel in. Few is flat and posterised, many is smooth.";
            case pGrit:      return "The machine's own rough edge: its sample rate and bit depth fall as this rises.";
            case pSpark:     return "How much spark jumps where the gap is smallest (around Reach 50), when the voice is speaking. 0 is off.";
            case pMachineLvl: return "The level of the machine voice against the voice.";
            case pOutput:    return "Output level.";
            default:         return "";
        }
    }
}
