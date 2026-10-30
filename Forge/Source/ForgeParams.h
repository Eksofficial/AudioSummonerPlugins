#pragma once

#include "SkDsp.h"
#include <array>
#include <utility>

namespace frg
{
    enum ParamIndex
    {
        pMode = 0,      // Engine Mode (Ironclad, Mycelium, Crucible)
        
        // Ironclad (Machine)
        pOil,           // Filter Viscosity
        pHeat,          // Industrial Drive
        pPressure,      // Mechanical Intensity
        pClunks,        // Hydraulic Clunks
        
        // Mycelium (Organic)
        pSpores,        // Shimmering Particles
        pGrowth,        // Transient Expansion
        pDecay,         // Earthy Muffle
        pParasite,      // Reactive Rustle
        
        // Crucible (Alchemical)
        pMaterial,      // Lead, Mercury, Gold, Vitriol
        pMelt,          // Pitch Melting
        pShift,         // Formant Shifting
        pCorrode,       // Corrosive Crush
        
        pMix,
        pOutput,
        pCeiling,
        kNumParams
    };

    inline const sk::Param specs[] =
    {
        { "Mode",       "",       0,     2,   0,   1   }, // 0: Ironclad, 1: Mycelium, 2: Crucible
        
        // Ironclad
        { "Oil",        "%",      0,   100,  40,   1   },
        { "Heat",       "%",      0,   100,  30,   1   },
        { "Pressure",   "%",      0,   100,  50,   1   },
        { "Clunks",     "%",      0,   100,  20,   1   },
        
        // Mycelium
        { "Spores",     "%",      0,   100,  25,   1   },
        { "Growth",     "%",      0,   100,  40,   1   },
        { "Decay",      "%",      0,   100,  30,   1   },
        { "Parasite",   "%",      0,   100,  20,   1   },
        
        // Crucible
        { "Material",   "",       0,     3,   0,   1   }, // 0: Lead, 1: Mercury, 2: Gold, 3: Vitriol
        { "Melt",       "st",   -24,    24,   0,   0.1 },
        { "Shift",      "%",      0,   100,  50,   1   },
        { "Corrode",    "%",      0,   100,  10,   1   },
        
        { "Mix",        "%",      0,   100, 100,   1   },
        { "Output",     "dB",   -24,    12,   0,   0.1 },
        { "Ceiling",    "dB",   -24,     0,   0,   0.1 }
    };

    static const std::pair<ParamIndex, float> presets[][10] =
    {
        { { pMode, 0 }, { pOil, 45 }, { pHeat, 35 }, { pPressure, 60 }, { pClunks, 40 }, { pMix, 100 }, { (ParamIndex)-1, 0 } }, // Steam Engine
        { { pMode, 1 }, { pSpores, 60 }, { pGrowth, 70 }, { pDecay, 20 }, { pParasite, 50 }, { pMix, 80 }, { (ParamIndex)-1, 0 } }, // Deep Spores
        { { pMode, 2 }, { pMaterial, 1 }, { pMelt, -12 }, { pShift, 80 }, { pCorrode, 15 }, { pMix, 90 }, { (ParamIndex)-1, 0 } }  // Mercury Bath
    };

    static const char* presetNames[] = { "Steam Engine", "Deep Spores", "Mercury Bath" };
    static const int numPresets = 3;
}
