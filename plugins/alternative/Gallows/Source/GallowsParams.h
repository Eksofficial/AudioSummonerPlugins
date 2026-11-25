#pragma once

// Gallows parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace gal
{
    enum ParamIndex
    {
        pLength,                       // the whole build, from the first note to the blow
        pShape,                        // how the arc curves (low: early, high: late)
        pHush,                         // the silence just before the blow
        pImpact,                       // the weight of the blow
        pAfter,                        // how long the aftermath rings
        pOpen, pClosed,                // the filter: where the build starts and where it closes to
        pSag,                          // how far the pitch sinks over the build
        pPulse, pPulseDepth,           // the gate: its fastest rate and how deep it cuts
        pSub,                          // the note of the sub drop
        pTone,                         // where the aftermath's highs stop
        pHitSrc,                       // how much of your own sound plays in the blow
        pBuildLvl, pHitLvl,
        pOutput,
        kNumParams
    };

    enum Command { cmdNone = 0, cmdArm = 1, cmdPlay = 2, cmdSnap = 3 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("length",    "Length",         1.0f, 20.0f, 0.01f, 6.0f, 2, "s", 5.0f),
        sk::cont ("shape",     "Shape",          0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("hush",      "Hush",           0.0f, 2000.0f, 1.0f, 400.0f, 0, "ms", 400.0f),
        sk::cont ("impact",    "Impact",         0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("after",     "Aftermath",      0.3f, 10.0f, 0.01f, 3.0f, 2, "s", 2.5f),
        sk::cont ("open",      "Filter Open",    2000.0f, 18000.0f, 10.0f, 14000.0f, 0, "Hz", 8000.0f),
        sk::cont ("closed",    "Filter Closed",  100.0f, 4000.0f, 1.0f, 350.0f, 0, "Hz", 600.0f),
        sk::cont ("sag",       "Pitch Sag",     -12.0f, 0.0f, 0.1f, -5.0f, 1, "st"),
        sk::cont ("pulse",     "Pulse Rate",     1.0f, 24.0f, 0.1f, 10.0f, 1, "Hz", 8.0f),
        sk::cont ("pdepth",    "Pulse Depth",    0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont ("sub",       "Sub Note",       30.0f, 90.0f, 0.1f, 48.0f, 1, "Hz"),
        sk::cont ("tone",      "Aftermath Tone", 800.0f, 16000.0f, 10.0f, 5000.0f, 0, "Hz", 4000.0f),
        sk::cont ("hitsrc",    "Sound In Blow",  0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("buildlvl",  "Build Level",   -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("hitlvl",    "Blow Level",    -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("output",    "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Trailer Hit",       {} },
            { "Boss Reveal",       { { pLength, 12 }, { pShape, 70 }, { pHush, 900 }, { pImpact, 100 }, { pAfter, 6 }, { pSub, 36 }, { pClosed, 200 }, { pSag, -7 } } },
            { "Spell Cast",        { { pLength, 3 }, { pHush, 150 }, { pImpact, 55 }, { pAfter, 2 }, { pOpen, 18000 }, { pClosed, 900 }, { pSag, -3 }, { pPulse, 16 }, { pPulseDepth, 60 }, { pSub, 70 } } },
            { "Horror Sting",      { { pLength, 5 }, { pShape, 80 }, { pHush, 1200 }, { pSag, -10 }, { pClosed, 150 }, { pPulse, 3 }, { pPulseDepth, 70 }, { pImpact, 60 }, { pAfter, 5 }, { pTone, 2800 } } },
            { "Level Transition",  { { pLength, 4 }, { pHush, 300 }, { pImpact, 45 }, { pAfter, 2.5f }, { pPulse, 6 }, { pPulseDepth, 25 }, { pSag, -2 } } },
            { "Quick Drop",        { { pLength, 1.5f }, { pHush, 80 }, { pImpact, 80 }, { pAfter, 1.2f }, { pSag, -4 }, { pPulse, 14 } } },
            { "Held Breath",       { { pLength, 8 }, { pShape, 85 }, { pHush, 1800 }, { pImpact, 40 }, { pAfter, 4 }, { pPulseDepth, 15 }, { pSag, -1 } } },
            { "Heartbeat Rising",  { { pLength, 7 }, { pPulse, 3.5f }, { pPulseDepth, 85 }, { pSag, -2 }, { pClosed, 500 }, { pHush, 700 } } },
            { "Sinking Dread",     { { pLength, 9 }, { pSag, -12 }, { pClosed, 120 }, { pShape, 35 }, { pPulseDepth, 10 }, { pSub, 32 }, { pAfter, 6 }, { pTone, 2200 } } },
            { "Bright Snap",       { { pLength, 2.5f }, { pOpen, 18000 }, { pClosed, 2400 }, { pSag, 0 }, { pPulse, 20 }, { pPulseDepth, 50 }, { pImpact, 50 }, { pSub, 80 }, { pAfter, 1.5f }, { pTone, 12000 } } },
            { "Build Only Feel",   { { pImpact, 0 }, { pHitSrc, 0 }, { pAfter, 0.3f }, { pHush, 0 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pLength:   return "The whole build, from the first note of your sound to the moment of the blow. The sound is looped (without a seam) if it is shorter.";
            case pShape:    return "How the arc curves. 50 is steady. Lower changes early and settles; higher waits, then rushes at the end.";
            case pHush:     return "The silence before the blow. The sound fades away over a moment and the quiet holds until the blow lands. 0 goes straight from the build into the blow.";
            case pImpact:   return "The weight of the blow: the sub drop, the thump and the size of the aftermath.";
            case pAfter:    return "How long the aftermath rings: a dark room response to the blow.";
            case pOpen:     return "Where the filter starts, with the build still open.";
            case pClosed:   return "Where the filter closes to by the end of the build. Lower is darker and tighter.";
            case pSag:      return "How far the pitch sinks over the build, like a tape slowing down. 0 keeps the pitch.";
            case pPulse:    return "The fastest rate of the pulse. It starts slow and accelerates toward this over the build.";
            case pPulseDepth: return "How deeply the pulse cuts the sound at the end of the build. 0 is off.";
            case pSub:      return "The note of the sub drop at the blow. It starts higher and falls to this.";
            case pTone:     return "Where the aftermath's highs stop. Low is dull and distant, high is airy.";
            case pHitSrc:   return "How much of your own sound plays at full brightness in the blow, from its start.";
            case pBuildLvl: return "Level of the build.";
            case pHitLvl:   return "Level of the blow and its aftermath.";
            case pOutput:   return "Output level.";
            default:        return "";
        }
    }
}
