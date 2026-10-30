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
        sk::cont ("sub",        "Sub",          -24.0f,  12.0f,   0.1f,  0.0f,    1, "dB"),
        sk::cont ("dirt",       "Dirt",           0.0f, 100.0f,   1.0f, 30.0f,    0, "%"),
        sk::cont ("grit",       "Grit",           0.0f, 100.0f,   1.0f, 20.0f,    0, "%"),
        sk::cont ("rumble",     "Rumble",       30.0f, 250.0f,   1.0f, 80.0f,    0, "Hz", 0.5f),
        sk::cont ("density",    "Density",        0.0f, 100.0f,   1.0f, 50.0f,    0, "%"),
        sk::cont ("formant",    "Formant",     -12.0f,  12.0f,   0.1f,  0.0f,    1, "st"),
        sk::cont ("sens",       "Sens",           0.0f, 100.0f,   1.0f, 50.0f,    0, "%"),
        sk::toggle ("bark",     "Bark",         false),
        sk::cont ("output",     "Output",      -24.0f,  12.0f,   0.1f,  0.0f,    1, "dB"),
        sk::cont ("ceiling",    "Ceiling",     -24.0f,   0.0f,   0.1f,  0.0f,    1, "dB"),
        sk::cont ("dry",        "Dry",            0.0f, 100.0f,   1.0f,  0.0f,    0, "%")
    };

    static const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p = {
            { "Deep Dig",   { { pSub, 0.0f }, { pDirt, 25.0f }, { pGrit, 15.0f }, { pRumbleFreq, 80.0f }, { pFormant, 0.0f }, { pBarkSens, 50.0f }, { pDry, 0.0f } } },
            { "Gravel Pit", { { pSub, -6.0f }, { pDirt, 60.0f }, { pGrit, 40.0f }, { pRumbleFreq, 120.0f }, { pFormant, 4.0f }, { pBarkSens, 70.0f }, { pDry, 20.0f } } },
            { "Hellhound",  { { pSub, 6.0f }, { pDirt, 10.0f }, { pGrit, 80.0f }, { pRumbleFreq, 60.0f }, { pFormant, -8.0f }, { pBarkSens, 30.0f }, { pDry, 0.0f } } }
        };
        return p;
    }

    static const char* name() { return "SubBurrow"; }
    static double tailSeconds() { return 1.0; }

    enum { cmdBark = 1 };
}
