#pragma once

// Ouroboros parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace our
{
    enum ParamIndex
    {
        pEnd,           // where in the sound the loop returns to its start (100% = the end of the sound)
        pStart,         // where in the sound the loop is taken from (when it is shorter than the sound)
        pSeam,          // how long the join is, as a share of the loop
        pMatch,         // how widely it hunts for the best join
        pSmear,         // blur the join in time so it can't be heard as a join
        pClimb,         // octaves the loop climbs (negative: falls) over its length, as an endless Shepard rise; 0 = off
        pReach,         // how many octaves tall the Shepard stack is
        pPass,          // the track passes through while you audition
        pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdPlay = 0, cmdArm = 1, cmdStop = 2 };


    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("end",      "End",     5.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("start",    "Start",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("seam",     "Seam",    4.0f, 50.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("match",    "Match",   0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("smear",    "Smear",   0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("climb",    "Climb",  -8.0f, 8.0f, 1.0f, 0.0f, 0, "oct"),
        sk::cont ("reach",    "Reach",   3.0f, 8.0f, 1.0f, 6.0f, 0, "oct"),
        sk::toggle ("pass",   "Pass input", false),
        sk::cont ("output",   "Output", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling",  "Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Whole, Joined",     {} },
            { "Ambience Bed",      { { pEnd, 60 }, { pSeam, 40 }, { pMatch, 80 }, { pSmear, 45 } } },
            { "Engine Hum",        { { pEnd, 30 }, { pSeam, 18 }, { pMatch, 90 }, { pSmear, 10 } } },
            { "Wind Loop",         { { pEnd, 75 }, { pSeam, 45 }, { pMatch, 70 }, { pSmear, 70 } } },
            { "Machine Pulse",     { { pEnd, 30 }, { pSeam, 8 }, { pMatch, 100 }, { pSmear, 0 } } },
            { "Choir Sustain",     { { pEnd, 45 }, { pSeam, 35 }, { pMatch, 95 }, { pSmear, 30 } } },
            { "Crowd Murmur",      { { pEnd, 75 }, { pSeam, 48 }, { pMatch, 60 }, { pSmear, 85 } } },
            { "Rain Bed",          { { pEnd, 60 }, { pSeam, 40 }, { pMatch, 50 }, { pSmear, 60 } } },
            { "Quick Hit Loop",    { { pEnd, 20 }, { pSeam, 12 }, { pMatch, 85 }, { pSmear, 5 } } },
            { "Long Drone",        { { pEnd, 90 }, { pSeam, 50 }, { pMatch, 85 }, { pSmear, 55 } } },
            { "Tight Seam",        { { pSeam, 6 }, { pMatch, 100 }, { pSmear, 0 } } },
            { "Invisible Seam",    { { pSeam, 50 }, { pMatch, 100 }, { pSmear, 100 } } },
            { "From the Middle",   { { pEnd, 85 }, { pStart, 45 }, { pSeam, 30 }, { pMatch, 80 } } },
            { "Endless Riser",     { { pEnd, 45 }, { pSeam, 30 }, { pMatch, 90 }, { pSmear, 30 }, { pClimb, 2 }, { pReach, 6 } } },
            { "Falling Forever",   { { pEnd, 45 }, { pSeam, 30 }, { pMatch, 90 }, { pSmear, 30 }, { pClimb, -2 }, { pReach, 6 } } },
            { "Slow Ascent",       { { pEnd, 90 }, { pSeam, 45 }, { pMatch, 85 }, { pSmear, 55 }, { pClimb, 3 }, { pReach, 7 } } },
            { "Tight Spiral",      { { pEnd, 30 }, { pSeam, 20 }, { pMatch, 95 }, { pSmear, 15 }, { pClimb, 1 }, { pReach, 5 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pEnd: return "Where in your sound the loop ends and goes back to its start (Start). 100% is the end of the sound.";
            case pStart:  return "Where in the sound a shorter loop is taken from (0% = the start, 100% = as late as it fits).";
            case pSeam:   return "How long the join is, as a share of the loop. Longer joins hide better but blend more of the sound.";
            case pMatch:  return "How widely it hunts for the best place to join. More is a better join, and a loop whose length is a little different from the one you asked for.";
            case pSmear:  return "Blurs the join in time, so a hit or a word at the seam melts instead of repeating.";
            case pClimb:  return "Makes the loop an endless rise (a Shepard tone): a stack of copies an octave apart that climb this many octaves over one pass of the loop, with the top ones fading out as new ones fade in at the bottom. It is built so the end runs straight into the start: a loop that seems to rise forever. Negative falls. 0 = off.";
            case pReach:  return "How tall the Shepard stack is, in octaves (one voice per octave). Only used when Climb is not 0.";
            case pPass:   return "The track passes through while you audition the loop.";
            case pOutput: return "Output level of the loop (and the file).";
            case pCeiling:return "Maximum output level (look-ahead limiter).";
            default:      return "";
        }
    }
}
