#pragma once

// Goblin Gate parameter table and presets.

#include "SkParams.h"

namespace ggt
{
    enum ParamIndex
    {
        pSpeed, pWow, pRamp,
        pRampTime, pStumble, pSilence, pLevel, pDry, pCeiling, pLoop,
        kNumParams
    };

    enum Command { cmdArm = 0, cmdPlay, cmdStop };

    inline const char* const kRamps[] = { "None", "Tape Start", "Tape Stop", "Start + Stop" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("speed",    "Speed",          -36.0f, 36.0f, 0.01f, -12.0f, 1, "st"),
        sk::cont   ("wow",      "Wow & Flutter",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("ramp",     "Ramp",           kRamps, 0),
        sk::cont   ("rampTime", "Ramp Time",      0.05f, 4.0f, 0.01f, 0.8f, 2, "s", 0.8f),
        sk::cont   ("stumble",  "Stumbles",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("silence",  "Stop After Silence", 0.3f, 5.0f, 0.01f, 1.5f, 2, "s", 1.5f),
        sk::cont   ("level",    "Level",          -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("dry",      "Track",          0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("ceiling",  "Ceiling",        -12.0f, 0.0f, 0.1f, -0.3f, 1, "dB"),
        sk::toggle ("loop",     "Loop",           false),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Half Speed (-12)",       { { pSpeed, -12 }, { pWow, 6 } } },
            { "Quarter Speed (-24)",    { { pSpeed, -24 }, { pWow, 10 }, { pLevel, 1 } } },
            { "Eighth Speed (-36)",     { { pSpeed, -36 }, { pWow, 14 }, { pLevel, 2 }, { pCeiling, -1 } } },
            { "Fifth Down (-7)",        { { pSpeed, -7 }, { pWow, 5 } } },
            { "Fourth Down (-5)",       { { pSpeed, -5 }, { pWow, 4 } } },
            { "Minor Third Down (-3)",  { { pSpeed, -3 }, { pWow, 3 } } },
            { "Whole Tone Down (-2)",   { { pSpeed, -2 }, { pWow, 2 } } },
            { "Double Speed (+12)",     { { pSpeed, 12 }, { pLevel, -1 } } },
            { "Goblin Chatter (+19)",   { { pSpeed, 19 }, { pDry, 70 }, { pWow, 12 }, { pLoop, 1 } } },
            { "Warped Cassette",        { { pSpeed, -2 }, { pWow, 55 }, { pDry, 70 }, { pStumble, 8 } } },
            { "Old Reel",               { { pSpeed, -1 }, { pWow, 25 }, { pStumble, 20 }, { pDry, 75 }, { pRamp, 2 }, { pRampTime, 1.2f } } },
            { "Broken Walkman",         { { pSpeed, 0.5f }, { pWow, 80 }, { pStumble, 60 }, { pDry, 60 }, { pRamp, 3 }, { pRampTime, 0.9f } } },
            { "Tape Stop",              { { pSpeed, 0 }, { pRamp, 2 }, { pRampTime, 1.5f }, { pSilence, 2.5f }, { pDry, 80 } } },
            { "Tape Start",             { { pSpeed, 0 }, { pRamp, 1 }, { pRampTime, 1.0f }, { pSilence, 2.5f }, { pDry, 80 } } },
            { "Power Cut",              { { pSpeed, -12 }, { pRamp, 2 }, { pRampTime, 2.5f }, { pSilence, 3 }, { pWow, 30 }, { pStumble, 15 }, { pDry, 70 } } },
            { "Spin Up, Spin Down",     { { pSpeed, -5 }, { pRamp, 3 }, { pRampTime, 0.6f }, { pSilence, 2.5f }, { pWow, 20 }, { pDry, 80 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pSpeed: return "The wheel: tape speed. Pitch and speed move together, like a tape or record (-12 st = half speed, an octave down). Drag the wheel (Shift: fine), or scroll over the scene.";
            case pWow: return "A worn tape's slow wobble (wow) and fast shimmer (flutter). 0 = perfectly clean.";
            case pRamp: return "Tape Start: it spins up to speed. Tape Stop: it slows to a halt at the end. Or both.";
            case pRampTime: return "How long the tape takes to spin up or stop.";
            case pStumble: return "The tape catches: short drags in speed (and, higher up, dropouts). Click a goblin to trip it (more stumbles); right-click one to steady it (fewer).";
            case pSilence: return "When recording from the track (ARM INPUT), it stops after this much silence (or at 30 seconds, or when you press it again). The silence before and after the sound is cut off by itself.";
            case pLevel: return "Level of the sound (also in the dragged file).";
            case pDry: return "Your track passing through, under the sound when you listen.";
            case pCeiling: return "Maximum output level (look-ahead limiter, also in the dragged file).";
            case pLoop: return "When turned on, the tape loops continuously instead of stopping at the end.";
            default: return "";
        }
    }
}
