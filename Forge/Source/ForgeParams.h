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
        sk::cont ("oil",        "Oil",      0.0f,  100.0f,  1.0f,    40.0f,  0, "%"),
        sk::cont ("heat",       "Heat",     0.0f,  100.0f,  1.0f,    30.0f,  0, "%"),
        sk::cont ("pressure",   "Pressure", 0.0f,  100.0f,  1.0f,    50.0f,  0, "%"),
        sk::cont ("clunks",     "Clunks",   0.0f,  100.0f,  1.0f,    20.0f,  0, "%"),
        
        // Mycelium
        sk::cont ("spores",     "Spores",   0.0f,  100.0f,  1.0f,    25.0f,  0, "%"),
        sk::cont ("growth",     "Growth",   0.0f,  100.0f,  1.0f,    40.0f,  0, "%"),
        sk::cont ("decay",      "Decay",    0.0f,  100.0f,  1.0f,    30.0f,  0, "%"),
        sk::cont ("parasite",   "Parasite", 0.0f,  100.0f,  1.0f,    20.0f,  0, "%"),
        
        // Crucible
        sk::choice ("material", "Material", { "Lead", "Mercury", "Gold", "Vitriol" }, 0),
        sk::cont ("melt",       "Melt",     -24.0f, 24.0f,  0.1f, 0.0f,   1, "st"),
        sk::cont ("shift",      "Shift",    0.0f,  100.0f,  1.0f,    50.0f,  0, "%"),
        sk::cont ("corrode",    "Corrode",  0.0f,  100.0f,  1.0f,    10.0f,  0, "%"),
        
        sk::cont ("mix",        "Mix",      0.0f,  100.0f,  1.0f,   100.0f,  0, "%"),
        sk::cont ("output",     "Output",   -24.0f, 12.0f,  0.1f, 0.0f,   1, "dB"),
        sk::cont ("ceiling",    "Ceiling",  -12.0f, 0.0f,   0.1f, -0.3f,  1, "dB")
    };

    static const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p = {
            { "Steam Engine", { { pMode, 0.0f }, { pOil, 45.0f }, { pHeat, 35.0f }, { pPressure, 60.0f }, { pClunks, 40.0f }, { pMix, 100.0f } } },
            { "Deep Spores",  { { pMode, 1.0f }, { pSpores, 60.0f }, { pGrowth, 70.0f }, { pDecay, 20.0f }, { pParasite, 50.0f }, { pMix, 80.0f } } },
            { "Mercury Bath", { { pMode, 2.0f }, { pMaterial, 1.0f }, { pMelt, -12.0f }, { pShift, 80.0f }, { pCorrode, 15.0f }, { pMix, 90.0f } } }
        };
        return p;
    }

    static const char* name() { return "Forge"; }
    static double tailSeconds() { return 2.0; }
}
