#pragma once

#include "SkDsp.h"
#include <array>
#include <utility>

namespace sbr
{
    enum ParamIndex
    {
        pSub = 0,       // Sub Weight (Face)
        pDirt,          // Dirt Mix (Face)
        pGrit,          // Grittiness (Face)
        pRumbleFreq,    // Rumble Freq (Drawer)
        pDirtDensity,   // Dirt Density (Drawer)
        pFormant,       // Chest Formant (Drawer)
        pBarkSens,      // Bark Sensitivity (Drawer)
        pBark,          // Bark Trigger (Big Button)
        pOutput,
        pCeiling,
        pDry,
        kNumParams
    };

    inline const sk::ParamInfo specs[] =
    {
        sk::cont ("sub",        "Sub",          -24,   12,   0.1f,  0,    1, "dB"),
        sk::cont ("dirt",       "Dirt",           0,  100,   1,    30,    0, "%"),
        sk::cont ("grit",       "Grit",           0,  100,   1,    20,    0, "%"),
        sk::cont ("rumble",     "Rumble",        30,  250,   1,    80,    0, "Hz", 0.5f),
        sk::cont ("density",    "Density",        0,  100,   1,    50,    0, "%"),
        sk::cont ("formant",    "Formant",      -12,   12,   0.1f,  0,    1, "st"),
        sk::cont ("sens",       "Sens",           0,  100,   1,    50,    0, "%"),
        sk::toggle ("bark",     "Bark",         false),
        sk::cont ("output",     "Output",       -24,   12,   0.1f,  0,    1, "dB"),
        sk::cont ("ceiling",    "Ceiling",      -24,    0,   0.1f,  0,    1, "dB"),
        sk::cont ("dry",        "Dry",            0,  100,   1,     0,    0, "%")
    };

    static const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p = {
            { "Deep Dig",   { { pSub, 0 }, { pDirt, 25 }, { pGrit, 15 }, { pRumbleFreq, 80 }, { pFormant, 0 }, { pBarkSens, 50 }, { pDry, 0 } } },
            { "Gravel Pit", { { pSub, -6 }, { pDirt, 60 }, { pGrit, 40 }, { pRumbleFreq, 120 }, { pFormant, 4 }, { pBarkSens, 70 }, { pDry, 20 } } },
            { "Hellhound",  { { pSub, 6 }, { pDirt, 10 }, { pGrit, 80 }, { pRumbleFreq, 60 }, { pFormant, -8 }, { pBarkSens, 30 }, { pDry, 0 } } }
        };
        return p;
    }

    static const char* name() { return "SubBurrow"; }
    static double tailSeconds() { return 1.0; }

    enum { cmdBark = 1 };
}
