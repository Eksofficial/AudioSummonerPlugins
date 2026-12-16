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
        pStairs,        // an endless-rise stack of the slice (Shepard): how much of it replaces the plain slice
        pClimb,         // how fast the stack climbs (negative: falls), semitones per second
        pReach,         // how many octaves tall the stack is (one voice per octave)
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
        sk::cont ("stairs",  "Stairs",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("climb",   "Climb",   -24.0f, 24.0f, 0.1f, 6.0f, 1, "st/s"),
        sk::cont ("reach",   "Reach",    3.0f, 8.0f, 1.0f, 6.0f, 0, "oct"),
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
            { "Endless Rise",      { { pStairs, 100 }, { pClimb, 6 }, { pReach, 6 }, { pWindow, 110 }, { pGlide, 80 } } },
            { "Falling Forever",   { { pStairs, 100 }, { pClimb, -6 }, { pReach, 6 }, { pWindow, 110 }, { pGlide, 80 } } },
            { "Stairwell Drone",   { { pStairs, 100 }, { pClimb, 2.5f }, { pReach, 7 }, { pWindow, 170 }, { pGlide, 300 }, { pMoths, 40 }, { pWander, 25 } } },
            { "Half a Staircase",  { { pStairs, 50 }, { pClimb, 9 }, { pReach, 5 }, { pWindow, 90 }, { pGlide, 60 } } },
            // 1.16.0: the ends of Speed, Pitch, Slice, Climb and Reach, a start from the middle, a quieter Output and Ceiling
            { "Reverse Crawl",     { { pRun, 1 }, { pSpeed, -25 }, { pWindow, 120 }, { pMoths, 20 }, { pGlide, 100 } } },
            { "Double Speed Scan", { { pRun, 1 }, { pSpeed, 200 }, { pWindow, 30 }, { pGlide, 10 } } },
            { "Rewind",            { { pRun, 1 }, { pSpeed, -200 }, { pWindow, 25 }, { pPitch, 5 }, { pGlide, 5 } } },
            { "Deep Cave Drone",   { { pPitch, -24 }, { pWindow, 400 }, { pMoths, 80 }, { pWander, 70 }, { pGlide, 500 }, { pOutput, -3 } } },
            { "Glass Rain",        { { pPitch, 19 }, { pWindow, 12 }, { pMoths, 30 }, { pWander, 60 }, { pGlide, 0 }, { pOutput, -4 } } },
            { "Middle Freeze",     { { pPos, 50 }, { pWindow, 250 }, { pMoths, 35 }, { pWander, 15 }, { pGlide, 300 } } },
            { "Low Fifth Swarm",   { { pPitch, -5 }, { pWindow, 160 }, { pMoths, 80 }, { pWander, 50 }, { pGlide, 240 } } },
            { "Slow Stairs Down",  { { pStairs, 70 }, { pClimb, -0.8f }, { pReach, 8 }, { pWindow, 250 }, { pGlide, 400 }, { pMoths, 25 } } },
            { "Stair Siren",       { { pStairs, 100 }, { pClimb, 24 }, { pReach, 3 }, { pWindow, 40 }, { pGlide, 10 }, { pOutput, -3 } } },
            { "Quiet Tide",        { { pRun, 1 }, { pSpeed, 30 }, { pWindow, 200 }, { pMoths, 50 }, { pGlide, 350 }, { pOutput, -6 }, { pCeiling, -3 } } },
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
            case pStairs: return "Turns the slice into an endless rise (a Shepard tone): a stack of copies an octave apart, all climbing, the ones at the top fading out as new ones fade in at the bottom, so it seems to go up forever. 0 = off (the plain slice), 100 = only the stack.";
            case pClimb:  return "How fast the stack climbs, in semitones per second (12 = an octave every second). Negative falls forever.";
            case pReach:  return "How tall the stack is, in octaves (one voice per octave). Taller is smoother and harder to place; shorter is more obvious.";
            case pPass:   return "The track passes through while Grindstone plays.";
            case pOutput: return "Output level.";
            case pCeiling:return "Maximum output level (look-ahead limiter).";
            default:      return "";
        }
    }
}
