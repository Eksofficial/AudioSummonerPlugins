#pragma once

// Grindstone parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace grn
{
    enum ParamIndex
    {
        pPos,           // the playhead: where in the sound you are, 0..100 %
        pWindow,        // how big the slice is that keeps playing
        pPitch,         // pitch shift of the slice, semitones
        pMoths,         // how many moths, and how much they turn the slice into a drone
        pWander,        // how far the moths wander through the sound from the playhead
        pGlide,         // how smoothly the playhead follows (and how much it carries)
        pSpeed,         // the motor: how fast Run moves the playhead (100 % = the sound at its own speed)
        pRun,           // the motor on: the playhead moves by itself from where you left it
        pPass,          // the track passes through
        pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdArm = 1 };

    inline constexpr int kMoths = 12;

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("pos",     "Position", 0.0f, 100.0f, 0.01f, 0.0f, 2, "%"),
        sk::cont ("window",  "Slice",    10.0f, 400.0f, 1.0f, 60.0f, 0, "ms", 80.0f),
        sk::cont ("pitch",   "Pitch",   -24.0f, 24.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont ("moths",   "Moths",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("wander",  "Wander",   0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("glide",   "Glide",    0.0f, 500.0f, 1.0f, 40.0f, 0, "ms", 80.0f),
        sk::cont ("speed",   "Speed",   -200.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("run",   "Run", false),
        sk::toggle ("pass",  "Pass input", false),
        sk::cont ("output",  "Output",  -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling", "Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Scrub",             {} },
            { "Tape Head",         { { pWindow, 40 }, { pGlide, 20 } } },
            { "Frozen Moment",     { { pWindow, 120 }, { pGlide, 80 }, { pMoths, 12 }, { pWander, 8 } } },
            { "Slow Reading",      { { pRun, 1 }, { pSpeed, 12 }, { pWindow, 90 }, { pGlide, 60 }, { pMoths, 20 } } },
            { "Backwards Walk",    { { pRun, 1 }, { pSpeed, -100 }, { pWindow, 50 } } },
            { "Moth Drone",        { { pWindow, 140 }, { pMoths, 70 }, { pWander, 45 }, { pGlide, 150 } } },
            { "Candle Swarm",      { { pWindow, 200 }, { pMoths, 100 }, { pWander, 80 }, { pGlide, 260 } } },
            { "Low Hive",          { { pPitch, -12 }, { pWindow, 180 }, { pMoths, 85 }, { pWander, 40 }, { pGlide, 200 } } },
            { "Choir of Wings",    { { pPitch, 7 }, { pWindow, 220 }, { pMoths, 90 }, { pWander, 55 }, { pGlide, 220 } } },
            { "Octave Down Scrub", { { pPitch, -12 }, { pWindow, 70 } } },
            { "Chipmunk Reader",   { { pPitch, 12 }, { pRun, 1 }, { pSpeed, 100 }, { pWindow, 45 } } },
            { "Drift Through",     { { pRun, 1 }, { pSpeed, 4 }, { pWindow, 160 }, { pMoths, 55 }, { pWander, 30 }, { pGlide, 300 } } },
            { "Grit Stutter",      { { pWindow, 18 }, { pGlide, 5 } } },
            { "Endless Tone",      { { pWindow, 300 }, { pMoths, 60 }, { pWander, 12 }, { pGlide, 400 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pPos:    return "The playhead: where in your sound you are. Drag round the ring to move through the sound; the slice under the playhead keeps playing. Moving at exactly the sound's own speed plays it as it was recorded.";
            case pWindow: return "How big the slice is that keeps playing (10 to 400 ms). Small is gritty and exact, big is smooth and soft.";
            case pPitch:  return "Pitch shift of the slice, in semitones, independent of how fast you move through the sound.";
            case pMoths:  return "Moths gather round the flame: each plays its own long, soft slice of the sound near the playhead, drifting, until the slice becomes an evolving drone. 0 = none.";
            case pWander: return "How far the moths wander through the sound away from the playhead (up to 1.5 s each way).";
            case pGlide:  return "How smoothly the playhead follows your movements and automation (0 to 500 ms).";
            case pSpeed:  return "The motor's speed with Run on: 100% = the sound at its own speed, 0 = frozen, negative = backwards.";
            case pRun:    return "The motor: the playhead moves by itself from Position at Speed. Turning it off returns to Position.";
            case pPass:   return "The track passes through while Grindstone plays.";
            case pOutput: return "Output level.";
            case pCeiling:return "Maximum output level (look-ahead limiter).";
            default:      return "";
        }
    }
}
