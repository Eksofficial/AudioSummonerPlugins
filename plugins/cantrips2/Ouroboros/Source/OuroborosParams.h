#pragma once

// Ouroboros parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace our
{
    enum ParamIndex
    {
        pLength,        // the loop's length: the whole sound, or 1 to 30 s
        pStart,         // where in the sound the loop is taken from (when it is shorter than the sound)
        pSeam,          // how long the join is, as a share of the loop
        pMatch,         // how widely it hunts for the best join
        pSmear,         // blur the join in time so it can't be heard as a join
        pPass,          // the track passes through while you audition
        pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdPlay = 0, cmdArm = 1, cmdStop = 2 };

    inline const char* const kLengths[] = { "Whole", "1 s", "2 s", "4 s", "8 s", "16 s", "30 s" };
    inline const double kLengthSec[] = { 0.0, 1.0, 2.0, 4.0, 8.0, 16.0, 30.0 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("length", "Length", kLengths, 0),
        sk::cont ("start",    "Start",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("seam",     "Seam",    4.0f, 50.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("match",    "Match",   0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("smear",    "Smear",   0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::toggle ("pass",   "Pass input", false),
        sk::cont ("output",   "Output", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling",  "Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Whole, Joined",     {} },
            { "Ambience Bed",      { { pLength, 4 }, { pSeam, 40 }, { pMatch, 80 }, { pSmear, 45 } } },
            { "Engine Hum",        { { pLength, 2 }, { pSeam, 18 }, { pMatch, 90 }, { pSmear, 10 } } },
            { "Wind Loop",         { { pLength, 5 }, { pSeam, 45 }, { pMatch, 70 }, { pSmear, 70 } } },
            { "Machine Pulse",     { { pLength, 2 }, { pSeam, 8 }, { pMatch, 100 }, { pSmear, 0 } } },
            { "Choir Sustain",     { { pLength, 3 }, { pSeam, 35 }, { pMatch, 95 }, { pSmear, 30 } } },
            { "Crowd Murmur",      { { pLength, 5 }, { pSeam, 48 }, { pMatch, 60 }, { pSmear, 85 } } },
            { "Rain Bed",          { { pLength, 4 }, { pSeam, 40 }, { pMatch, 50 }, { pSmear, 60 } } },
            { "Quick Hit Loop",    { { pLength, 1 }, { pSeam, 12 }, { pMatch, 85 }, { pSmear, 5 } } },
            { "Long Drone",        { { pLength, 6 }, { pSeam, 50 }, { pMatch, 85 }, { pSmear, 55 } } },
            { "Tight Seam",        { { pSeam, 6 }, { pMatch, 100 }, { pSmear, 0 } } },
            { "Invisible Seam",    { { pSeam, 50 }, { pMatch, 100 }, { pSmear, 100 } } },
            { "From the Middle",   { { pLength, 3 }, { pStart, 45 }, { pSeam, 30 }, { pMatch, 80 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pLength: return "How long the loop is: the whole sound, or 1 to 30 s taken from it.";
            case pStart:  return "Where in the sound a shorter loop is taken from (0% = the start, 100% = as late as it fits).";
            case pSeam:   return "How long the join is, as a share of the loop. Longer joins hide better but blend more of the sound.";
            case pMatch:  return "How widely it hunts for the best place to join. More is a better join, and a loop whose length is a little different from the one you asked for.";
            case pSmear:  return "Blurs the join in time, so a hit or a word at the seam melts instead of repeating.";
            case pPass:   return "The track passes through while you audition the loop.";
            case pOutput: return "Output level of the loop (and the file).";
            case pCeiling:return "Maximum output level (look-ahead limiter).";
            default:      return "";
        }
    }
}
