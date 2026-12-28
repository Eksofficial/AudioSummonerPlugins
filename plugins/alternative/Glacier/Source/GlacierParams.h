#pragma once

// Glacier: parameters and help. Plain C++.
#include "SkParams.h"

namespace glacier
{
    enum Param
    {
        pIce = 0, pStart, pLength, pStretch, pReverse, pMelt,
        pFreeze, pMoment, pDrift,
        pMode, pShift, pRange, pSplit,
        pCurrent, pTide, pTone, pLowCut,
        pWidth, pMix, pDuck, pDistance, pOutput, pCeiling,
        kNumParams
    };

    enum IceKind { iceYours = 0, iceCrack, iceDrip, iceGlass, iceSlab, iceFrost, kIceKinds };

    inline const sk::ParamInfo* params()
    {
        static const char* const ice[] = { "Your sound", "Crack", "Drip", "Glass", "Slab", "Frost" };
        static const char* const mode[] = { "Shift", "Ring" };
        static const char* const range[] = { "20 Hz", "200 Hz", "2000 Hz" };
        static const sk::ParamInfo p[kNumParams] =
        {
            sk::choice ("ice", "Ice", ice, iceGlass),
            sk::cont ("start", "Start", 0, 95, 0.1f, 0, 1, "%"),
            sk::cont ("length", "Length", 1, 100, 0.1f, 100, 1, "%", 25),
            sk::cont ("stretch", "Stretch", 25, 400, 0.1f, 100, 0, "%", 100),
            sk::toggle ("reverse", "Reverse", false),
            sk::cont ("melt", "Melt", 0, 100, 0.1f, 0, 0, "%"),
            sk::toggle ("freeze", "Freeze", false),
            sk::cont ("moment", "Moment", 0, 100, 0.1f, 20, 1, "%"),
            sk::cont ("drift", "Drift", 0, 100, 0.1f, 15, 0, "%"),
            sk::choice ("mode", "Mode", mode, 0),
            sk::cont ("shift", "Shift", -100, 100, 0.1f, 0, 1, "%"),
            sk::choice ("range", "Range", range, 1),
            sk::cont ("split", "Split", 0, 200, 0.1f, 0, 0, "%"),
            sk::cont ("current", "Current", 0, 95, 0.1f, 0, 0, "%"),
            sk::cont ("tide", "Tide", 10, 1000, 0.1f, 160, 0, "ms", 150),
            sk::cont ("tone", "Tone", 200, 18000, 1, 7000, 0, "Hz", 2500),
            sk::cont ("lowcut", "Low cut", 20, 1000, 1, 30, 0, "Hz", 150),
            sk::cont ("width", "Width", 0, 100, 0.1f, 60, 0, "%"),
            sk::cont ("mix", "Mix", 0, 100, 0.1f, 40, 0, "%"),
            sk::cont ("duck", "Duck", 0, 24, 0.1f, 0, 1, "dB"),
            sk::cont ("distance", "Distance", 0, 100, 0.1f, 0, 1, "m", 20),
            sk::cont ("output", "Output", -24, 12, 0.1f, 0, 1, "dB"),
            sk::cont ("ceiling", "Ceiling", -12, 0, 0.1f, -0.3f, 1, "dB"),
        };
        return p;
    }

    inline const char* help (int i)
    {
        static const char* const h[kNumParams] =
        {
            "The sound your input rings inside. Your sound is what you dropped or armed; the others are built in.",
            "Where in the sound the ice begins.",
            "How much of the sound is used, up to eight seconds.",
            "Slows the ice down (longer and lower) or speeds it up.",
            "Plays the ice backwards: the ring swells up to the hit.",
            "Melts the tail away, so long sounds die sooner.",
            "Holds one moment of the ice as an endless ring. It sounds on its own and at least as loud as the ring was.",
            "Which moment Freeze holds.",
            "Lets the frozen moment wander through the ice.",
            "Shift moves every frequency up or down by the same amount. Ring mixes the sound with a tone: bell-like and metallic.",
            "How far to shift, as a share of Range. In Ring this is the tone's pitch.",
            "What full Shift means: a slow shimmer, a clear bend, or far out.",
            "Shifts the right (and the rear speakers) by another amount than the left.",
            "Sends the shifted ring back to be shifted again: the endless rise or fall. It always dies away.",
            "The time of one trip round the Current.",
            "Darkens what goes round the Current.",
            "Keeps rumble out of the ring and the Current.",
            "Spreads the ring to the sides.",
            "Dry against ring.",
            "Turns the ring down while you play.",
            "How far away the ring is, for game distance: quieter and duller.",
            "Level of everything.",
            "The most the output may reach.",
        };
        return i >= 0 && i < kNumParams ? h[i] : "";
    }
}
