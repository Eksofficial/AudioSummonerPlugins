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

    inline const sk::Param specs[] =
    {
        { "Sub",        "dB",   -24,   12,   0,   0.1 },
        { "Dirt",       "%",      0,  100,  30,   1   },
        { "Grit",       "%",      0,  100,  20,   1   },
        { "Rumble",     "Hz",    30,  250,  80,   1   },
        { "Density",    "%",      0,  100,  50,   1   },
        { "Formant",    "st",   -12,   12,   0,   0.1 },
        { "Sens",       "%",      0,  100,  50,   1   },
        { "Bark",       "",       0,    1,   0,   1   },
        { "Output",     "dB",   -24,   12,   0,   0.1 },
        { "Ceiling",    "dB",   -24,    0,   0,   0.1 },
        { "Dry",        "%",      0,  100,   0,   1   }
    };

    static const std::pair<ParamIndex, float> presets[][8] =
    {
        { { pSub, 0 }, { pDirt, 25 }, { pGrit, 15 }, { pRumbleFreq, 80 }, { pFormant, 0 }, { pBarkSens, 50 }, { pDry, 0 }, { (ParamIndex)-1, 0 } }, // Deep Dig
        { { pSub, -6 }, { pDirt, 60 }, { pGrit, 40 }, { pRumbleFreq, 120 }, { pFormant, 4 }, { pBarkSens, 70 }, { pDry, 20 }, { (ParamIndex)-1, 0 } }, // Gravel Pit
        { { pSub, 6 }, { pDirt, 10 }, { pGrit, 80 }, { pRumbleFreq, 60 }, { pFormant, -8 }, { pBarkSens, 30 }, { pDry, 0 }, { (ParamIndex)-1, 0 } }  // Hellhound
    };

    static const char* presetNames[] = { "Deep Dig", "Gravel Pit", "Hellhound" };
    static const int numPresets = 3;

    enum { cmdBark = 1 };
}
