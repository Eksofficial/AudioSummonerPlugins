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

    inline const sk::ParamInfo specs[] =
    {
        sk::choice ("mode",     "Mode",     { "Ironclad", "Mycelium", "Crucible" }, 0),
        
        // Ironclad
        sk::cont ("oil",        "Oil",      0,  100,  1,    40,  0, "%"),
        sk::cont ("heat",       "Heat",     0,  100,  1,    30,  0, "%"),
        sk::cont ("pressure",   "Pressure", 0,  100,  1,    50,  0, "%"),
        sk::cont ("clunks",     "Clunks",   0,  100,  1,    20,  0, "%"),
        
        // Mycelium
        sk::cont ("spores",     "Spores",   0,  100,  1,    25,  0, "%"),
        sk::cont ("growth",     "Growth",   0,  100,  1,    40,  0, "%"),
        sk::cont ("decay",      "Decay",    0,  100,  1,    30,  0, "%"),
        sk::cont ("parasite",   "Parasite", 0,  100,  1,    20,  0, "%"),
        
        // Crucible
        sk::choice ("material", "Material", { "Lead", "Mercury", "Gold", "Vitriol" }, 0),
        sk::cont ("melt",       "Melt",     -24, 24,  0.1f, 0,   1, "st"),
        sk::cont ("shift",      "Shift",    0,  100,  1,    50,  0, "%"),
        sk::cont ("corrode",    "Corrode",  0,  100,  1,    10,  0, "%"),
        
        sk::cont ("mix",        "Mix",      0,  100,  1,   100,  0, "%"),
        sk::cont ("output",     "Output",   -24, 12,  0.1f, 0,   1, "dB"),
        sk::cont ("ceiling",    "Ceiling",  -24, 0,   0.1f, 0,   1, "dB")
    };

    static const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p = {
            { "Steam Engine", { { pMode, 0 }, { pOil, 45 }, { pHeat, 35 }, { pPressure, 60 }, { pClunks, 40 }, { pMix, 100 } } },
            { "Deep Spores",  { { pMode, 1 }, { pSpores, 60 }, { pGrowth, 70 }, { pDecay, 20 }, { pParasite, 50 }, { pMix, 80 } } },
            { "Mercury Bath", { { pMode, 2 }, { pMaterial, 1 }, { pMelt, -12 }, { pShift, 80 }, { pCorrode, 15 }, { pMix, 90 } } }
        };
        return p;
    }

    static const char* name() { return "Forge"; }
    static double tailSeconds() { return 2.0; }
}
