#pragma once

// Farcall parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace fcl
{
    enum ParamIndex
    {
        pDistance,      // 0..100 % of the range: right here to as far as it goes
        pRange,         // metres at 100 %
        pAir,           // how much the air eats the highs
        pRoom,          // how much of the place you hear
        pSpace,         // what kind of place
        pBarrier,       // what stands between
        pAmount,        // how thick the wall / how tight the corner / how deep the water
        pMatch,         // renders: bring every take to the loudness of the clean sound
        pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdPlay = 0, cmdArm = 1, cmdStop = 2 };

    inline constexpr int kTakes = 6;
    inline const char* const kTakeNames[kTakes] = { "1 Near", "2 Mid", "3 Far", "4 Wall", "5 Corner", "6 Water" };

    inline const char* const kSpaces[]   = { "Open Field", "Forest", "Canyon", "Hall", "Cave" };
    inline const char* const kBarriers[] = { "Open", "Wall", "Corner", "Water", "Glass", "Pipe" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("distance", "Distance", 0.0f, 100.0f, 0.5f, 30.0f, 0, "%"),
        sk::cont ("range",    "Range",    5.0f, 1000.0f, 1.0f, 150.0f, 0, "m", 120.0f),
        sk::cont ("air",      "Air",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("room",     "Room",     0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::choice ("space",  "Space",    kSpaces, 0),
        sk::choice ("barrier","Barrier",  kBarriers, 0),
        sk::cont ("amount",   "Amount",   0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::toggle ("match",  "Match levels", true),
        sk::cont ("output",   "Output",  -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling",  "Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Across the Field",    {} },
            { "Just Over There",     { { pDistance, 12 }, { pRoom, 20 }, { pAir, 30 } } },
            { "Far Horn",            { { pDistance, 90 }, { pRange, 600 }, { pAir, 55 }, { pRoom, 45 }, { pSpace, 2 } } },
            { "Forest Edge",         { { pDistance, 45 }, { pRange, 200 }, { pSpace, 1 }, { pRoom, 55 }, { pAir, 60 } } },
            { "Canyon Call",         { { pDistance, 70 }, { pRange, 500 }, { pSpace, 2 }, { pRoom, 75 }, { pAir, 40 } } },
            { "Next Room",           { { pDistance, 15 }, { pRange, 40 }, { pSpace, 3 }, { pBarrier, 1 }, { pAmount, 70 }, { pRoom, 40 } } },
            { "Behind the Door",     { { pDistance, 8 }, { pRange, 30 }, { pSpace, 3 }, { pBarrier, 1 }, { pAmount, 90 }, { pRoom, 30 } } },
            { "Around the Corner",   { { pDistance, 25 }, { pRange, 60 }, { pSpace, 3 }, { pBarrier, 2 }, { pAmount, 65 }, { pRoom, 50 } } },
            { "Cave Passage",        { { pDistance, 35 }, { pRange, 80 }, { pSpace, 4 }, { pBarrier, 2 }, { pAmount, 50 }, { pRoom, 80 } } },
            { "Under the Lake",      { { pDistance, 20 }, { pRange, 60 }, { pSpace, 0 }, { pBarrier, 3 }, { pAmount, 75 }, { pRoom, 30 } } },
            { "Deep Water",          { { pDistance, 40 }, { pRange, 100 }, { pBarrier, 3 }, { pAmount, 100 }, { pRoom, 45 } } },
            { "Whisper of Distance", { { pDistance, 100 }, { pRange, 1000 }, { pAir, 80 }, { pRoom, 60 }, { pSpace, 1 } } },
            { "Right Beside You",    { { pDistance, 0 }, { pRoom, 10 }, { pAir, 0 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pDistance: return "How far away it is, as a share of the Range. Drag the sound out on the stage, or the ring.";
            case pRange:    return "How many metres Distance 100% is. The same sound at 40 m or at 800 m.";
            case pAir:      return "How much the air eats the highs on the way (more with distance). 0 is perfectly clear air; at the top, anything far away is a dull thud.";
            case pRoom:     return "How much of the place you hear. Near, the sound is dry; far, the place takes over.";
            case pSpace:    return "What kind of place: Open Field, Forest, Canyon (echoes), Hall, Cave.";
            case pBarrier:  return "What stands between: nothing, a Wall, a Corner (only the bent sound arrives), Water, Glass (a window: the lows are lost, the thin highs ring) or a Pipe (hollow, tinny, with a metallic ring).";
            case pAmount:   return "How thick the wall or glass is, how tight the corner is, how deep the water is or how long and narrow the pipe is. It builds slowly at first and bites at the top.";
            case pMatch:    return "Renders only: bring every take to the loudness of the clean sound, so your game engine does the fading with its own distance curve.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            default:        return "";
        }
    }
}
