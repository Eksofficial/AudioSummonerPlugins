#pragma once

#include "SkDsp.h"
#include "SkParams.h"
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

    inline const char* const kModes[] = { "Ironclad", "Mycelium", "Crucible" };
    inline const char* const kMaterials[] = { "Lead", "Mercury", "Gold", "Vitriol" };

    inline const sk::ParamInfo specs[kNumParams] =
    {
        sk::choice ("mode",     "Mode",     kModes, 0),
        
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
        sk::choice ("material", "Material", kMaterials, 0),
        sk::cont ("melt",       "Melt",     -24.0f, 24.0f,  0.1f, 0.0f,   1, "st"),
        sk::cont ("shift",      "Shift",    0.0f,  100.0f,  1.0f,    50.0f,  0, "%"),
        sk::cont ("corrode",    "Corrode",  0.0f,  100.0f,  1.0f,    10.0f,  0, "%"),
        
        sk::cont ("mix",        "Mix",      0.0f,  100.0f,  1.0f,   100.0f,  0, "%"),
        sk::cont ("output",     "Output",   -24.0f, 12.0f,  0.1f, 0.0f,   1, "dB"),
        sk::cont ("ceiling",    "Ceiling",  -12.0f, 0.0f,   0.1f, -1.0f,  1, "dB")
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p = {
            // Ironclad
            { "Steam Engine",          { { pMode, 0.0f }, { pOil, 45.0f }, { pHeat, 35.0f }, { pPressure, 60.0f }, { pClunks, 40.0f }, { pMix, 100.0f } } },
            { "Hydraulic Press",        { { pMode, 0.0f }, { pOil, 65.0f }, { pHeat, 55.0f }, { pPressure, 90.0f }, { pClunks, 80.0f }, { pMix, 100.0f } } },
            { "Clockwork Foundry",     { { pMode, 0.0f }, { pOil, 20.0f }, { pHeat, 25.0f }, { pPressure, 40.0f }, { pClunks, 70.0f }, { pMix, 90.0f } } },
            { "Boiler Room",           { { pMode, 0.0f }, { pOil, 80.0f }, { pHeat, 85.0f }, { pPressure, 75.0f }, { pClunks, 30.0f }, { pMix, 95.0f } } },
            // Mycelium
            { "Deep Spores",           { { pMode, 1.0f }, { pSpores, 60.0f }, { pGrowth, 70.0f }, { pDecay, 20.0f }, { pParasite, 50.0f }, { pMix, 80.0f } } },
            { "Parasitic Bloom",       { { pMode, 1.0f }, { pSpores, 80.0f }, { pGrowth, 45.0f }, { pDecay, 35.0f }, { pParasite, 85.0f }, { pMix, 85.0f } } },
            { "Fungal Decomposition",   { { pMode, 1.0f }, { pSpores, 20.0f }, { pGrowth, 30.0f }, { pDecay, 85.0f }, { pParasite, 15.0f }, { pMix, 100.0f } } },
            { "Subterranean Rhizome",   { { pMode, 1.0f }, { pSpores, 45.0f }, { pGrowth, 90.0f }, { pDecay, 40.0f }, { pParasite, 40.0f }, { pMix, 90.0f } } },
            // Crucible
            { "Crucible: Lead Weight", { { pMode, 2.0f }, { pMaterial, 0.0f }, { pMelt, -24.0f }, { pShift, 25.0f }, { pCorrode, 40.0f }, { pMix, 100.0f } } },
            { "Crucible: Mercury Bath",{ { pMode, 2.0f }, { pMaterial, 1.0f }, { pMelt, -12.0f }, { pShift, 80.0f }, { pCorrode, 15.0f }, { pMix, 90.0f } } },
            { "Crucible: Molten Gold", { { pMode, 2.0f }, { pMaterial, 2.0f }, { pMelt, 12.0f },  { pShift, 70.0f }, { pCorrode, 5.0f },  { pMix, 85.0f } } },
            { "Crucible: Vitriol Acid",{ { pMode, 2.0f }, { pMaterial, 3.0f }, { pMelt, -5.0f },  { pShift, 40.0f }, { pCorrode, 85.0f }, { pMix, 95.0f } } }
        };
        return p;
    }

    inline const char* name() { return "Forge"; }
    inline double tailSeconds() { return 2.0; }

    inline const char* help (int index)
    {
        switch (index)
        {
            case pMode:     return "Engine: Ironclad (steel and steam), Mycelium (spores and rot) or Crucible (alchemy). Clicking a tab chooses it.";
            case pOil:      return "Viscosity: darkens the sound and damps the steel plates, so they ring shorter.";
            case pHeat:     return "The furnace: asymmetric drive that grows from warmth to roar, level-compensated.";
            case pPressure: return "Steam pressure: gears chug in time with your sound, the steel plates ring harder, and steam hisses while you play.";
            case pClunks:   return "Hydraulic hammer: every hit of your sound drops a thud and two ringing plates.";
            case pSpores:   return "Shimmering spores: an octave and a fifth above, drifting and feeding back.";
            case pGrowth:   return "Mycelial growth: smears your sound through diffusers and widens it (it works on mono too).";
            case pDecay:    return "Earthy muffle: a low-pass that closes with rot, and a warm low end.";
            case pParasite: return "Parasite: crackles and rustles that feed on your sound, and are silent when you are.";
            case pMaterial: return "What it is melted into: Lead (dark, heavy), Mercury (a drifting flanged liquid), Gold (warm tape) or Vitriol (acid bit and rate crush).";
            case pMelt:     return "Pitch shift in semitones, down to molten lead or up to gold.";
            case pShift:    return "How much of the melted sound you hear against your own.";
            case pCorrode:  return "Pushes the chosen material: more drive in Lead and Gold, deeper flange in Mercury, harsher crush in Vitriol.";
            case pMix:      return "Balance between your sound and the transmutation.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Look-ahead limiter ceiling.";
            default:        return "";
        }
    }
}
