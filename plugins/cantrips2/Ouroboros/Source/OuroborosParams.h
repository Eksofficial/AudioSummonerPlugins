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
        pBreathe,       // 1.7 (replaces Climb): the loop breathes: a slow pitch and time swell with exactly one cycle per pass, so it still joins
        pGhost,         // 1.7 (replaces Reach): a second copy half a loop away, mixed in, so the join is never alone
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
        sk::cont ("breathe",  "Breathe", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("ghost",    "Ghost",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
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
            { "Breathing Bed",     { { pEnd, 60 }, { pSeam, 40 }, { pMatch, 85 }, { pSmear, 40 }, { pBreathe, 55 } } },
            { "Seasick Drone",     { { pEnd, 45 }, { pSeam, 30 }, { pMatch, 90 }, { pSmear, 30 }, { pBreathe, 100 }, { pGhost, 30 } } },
            { "Ghost Loop",        { { pEnd, 50 }, { pSeam, 35 }, { pMatch, 90 }, { pSmear, 30 }, { pGhost, 70 } } },
            { "Slow Tide",         { { pEnd, 90 }, { pSeam, 45 }, { pMatch, 85 }, { pSmear, 55 }, { pBreathe, 35 }, { pGhost, 40 } } },
            // 1.18.0: more of the controls: a late Start, short grabs, a free length (Match 0), gentle and full Breathe / Ghost, a quiet Output and Ceiling, Pass
            { "Late Take",         { { pEnd, 100 }, { pStart, 70 }, { pSeam, 30 }, { pMatch, 80 }, { pSmear, 30 } } },
            { "Short Grab",        { { pEnd, 12 }, { pStart, 30 }, { pSeam, 20 }, { pMatch, 90 }, { pSmear, 10 } } },
            { "Micro Loop",        { { pEnd, 6 }, { pSeam, 30 }, { pMatch, 100 }, { pSmear, 0 } } },
            { "Free Length",       { { pEnd, 50 }, { pSeam, 25 }, { pMatch, 0 }, { pSmear, 20 } } },
            { "Fog Loop",          { { pEnd, 80 }, { pSeam, 50 }, { pMatch, 70 }, { pSmear, 100 }, { pBreathe, 25 }, { pGhost, 55 } } },
            { "Gentle Sway",       { { pEnd, 70 }, { pSeam, 40 }, { pMatch, 85 }, { pSmear, 40 }, { pBreathe, 20 } } },
            { "Ghost Choir",       { { pEnd, 55 }, { pSeam, 40 }, { pMatch, 90 }, { pSmear, 50 }, { pGhost, 100 } } },
            { "Heartbeat Pulse",   { { pEnd, 22 }, { pSeam, 10 }, { pMatch, 100 }, { pSmear, 0 }, { pGhost, 20 } } },
            { "Quiet Bed",         { { pEnd, 60 }, { pSeam, 40 }, { pMatch, 80 }, { pSmear, 50 }, { pOutput, -6 }, { pCeiling, -3 } } },
            { "Audition With Track", { { pEnd, 50 }, { pSeam, 30 }, { pMatch, 85 }, { pSmear, 30 }, { pPass, 1 } } },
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
            case pBreathe: return "The loop breathes: a slow swell of pitch and time, exactly one breath per pass of the loop, so it still joins perfectly. More makes the sound waver and sway like something alive. 0 is off, and then the loop is exactly as before.";
            case pGhost:  return "Mixes in a second copy of the loop half a loop away, so the join is never alone and a hit or a word at the seam is doubled. 0 is off.";
            case pPass:   return "The track passes through while you audition the loop.";
            case pOutput: return "Output level of the loop (and the file).";
            case pCeiling:return "Maximum output level (look-ahead limiter).";
            default:      return "";
        }
    }
}
