#pragma once

// Myconid parameter table and presets.
// The Myconid Sovereign & Underdark Fungal Spore Network.

#include "SkParams.h"
#include <vector>

namespace myc
{
    enum ParamIndex
    {
        // 4 headline sigil knobs
        pSpores, pMelding, pRot, pBloom,

        // Page 0: Colony & Sovereign
        pSporeType, pCapSize, pPuffRate, pPuffSync, pColonySpread, pSporeDrift,

        // Page 1: Rapport Network & Fairy Ring Vortex
        pRapport, pNetworkNodes, pHyphaeDelay, pCavityTune, pCrossBleed, pVortex, pVortexRate,

        // Page 2: Pacify & Moss
        pPacify, pMossCutoff, pSloth, pMeltTone,

        // Page 3: Trance, Zuggtmoy's Taint & Resurrect
        pHallucinate, pPhantasmRate, pTaint, pResurrect, pResurrectSync, pDecayFlutter,

        // Page 4: Output
        pWidth, pMix, pOutput, pCeiling,

        kNumParams
    };

    inline constexpr int kNumSporeTypes = 4;
    inline const char* const kSporeTypes[]      = { "Rapport", "Pacifying", "Hallucinogen", "Animating" };
    inline const char* const kPuffRates[]       = { "Transient", "Pulsing", "Swarm", "Continuous" };
    inline const char* const kPuffSyncs[]       = { "Free", "1/4", "1/8", "Dotted 1/8", "1/16", "1/8 Triplet" };
    inline const char* const kCavityTunes[]     = { "Root", "Sub Octave", "Fifth", "Minor 3rd" };
    inline const char* const kMeltTones[]       = { "Velvet", "Lichen", "Peat Moss" };
    inline const char* const kResurrectSyncs[]  = { "1/16", "1/8", "Dotted 1/8", "1/4" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        // 4 headline sigil knobs
        sk::cont   ("spores",      "Spores",          0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("melding",     "Melding",         0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("rot",         "Rot",             0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("bloom",       "Bioluminescence", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),

        // Page 0: Colony & Sovereign
        sk::choice ("sporeType",   "Spore Type",      kSporeTypes, 0),
        sk::cont   ("capSize",     "Cap Size",       -12.0f, 12.0f, 0.1f, 0.0f, 1, "st"),
        sk::choice ("puffRate",    "Puff Ejection",   kPuffRates, 0),
        sk::choice ("puffSync",    "Circle Dance",    kPuffSyncs, 0),
        sk::cont   ("colonySpread","Colony Spread",   0.0f, 100.0f, 1.0f, 65.0f, 0, "%"),
        sk::cont   ("sporeDrift",  "Spore Drift",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),

        // Page 1: Rapport Network & Fairy Ring Vortex
        sk::cont   ("rapport",     "Rapport Level",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("netNodes",    "Hyphae Nodes",    3.0f, 8.0f, 1.0f, 6.0f, 0, ""),
        sk::cont   ("hyphaeDelay", "Hyphae Conduction", 1.0f, 120.0f, 0.5f, 28.0f, 1, "ms"),
        sk::choice ("cavityTune",  "Cavity Resonance", kCavityTunes, 0),
        sk::cont   ("crossBleed",  "Telepathic Bleed", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("vortex",      "Fairy Vortex",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("vortexRate",  "Orbit Rate",      0.05f, 3.0f, 0.05f, 0.35f, 2, "Hz"),

        // Page 2: Pacify & Moss
        sk::cont   ("pacify",      "Pacify Soften",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("mossCutoff",  "Moss Damping",    400.0f, 18000.0f, 10.0f, 7200.0f, 0, "Hz", 3000.0f),
        sk::cont   ("sloth",       "Euphoric Inertia",0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::choice ("meltTone",    "Damp Character",  kMeltTones, 0),

        // Page 3: Trance, Zuggtmoy's Taint & Resurrect
        sk::cont   ("hallucinate", "Phantasm Flutter",0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("phantasmRate","Flutter Rate",    0.1f, 6.0f, 0.1f, 0.8f, 1, "Hz"),
        sk::cont   ("taint",       "Zuggtmoy's Taint",0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("resurrect",   "Animating Echo",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("resurrectSync","Sprout Time",    kResurrectSyncs, 1),
        sk::cont   ("decayFlutter","Grain Jitter",    0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),

        // Page 4: Output
        sk::cont   ("width",       "Width",           0.0f, 100.0f, 1.0f, 75.0f, 0, "%"),
        sk::cont   ("mix",         "Mix",             0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",      "Output",         -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",     "Ceiling",        -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> ps =
        {
            { "The Sovereign's Trance", {
                { pSpores, 55.0f }, { pMelding, 45.0f }, { pRot, 18.0f }, { pBloom, 50.0f },
                { pSporeType, 0.0f }, { pCapSize, 0.0f }, { pRapport, 60.0f }, { pCrossBleed, 45.0f },
                { pPacify, 35.0f }, { pMossCutoff, 6500.0f }, { pHallucinate, 25.0f }
            }},
            { "Underdark Spore Cloud", {
                { pSpores, 85.0f }, { pMelding, 20.0f }, { pRot, 25.0f }, { pBloom, 65.0f },
                { pSporeType, 2.0f }, { pColonySpread, 90.0f }, { pSporeDrift, 70.0f },
                { pHallucinate, 60.0f }, { pPhantasmRate, 1.4f }, { pWidth, 90.0f }
            }},
            { "Circle Dance of the Myconids", {
                { pSpores, 70.0f }, { pMelding, 50.0f }, { pRot, 15.0f }, { pBloom, 60.0f },
                { pSporeType, 0.0f }, { pPuffSync, 2.0f }, { pRapport, 75.0f }, { pVortex, 45.0f },
                { pVortexRate, 0.5f }, { pPacify, 40.0f }
            }},
            { "Zuggtmoy's Corrupted Hive", {
                { pSpores, 80.0f }, { pMelding, 30.0f }, { pRot, 85.0f }, { pBloom, 25.0f },
                { pSporeType, 2.0f }, { pTaint, 85.0f }, { pHallucinate, 70.0f },
                { pDecayFlutter, 65.0f }, { pCapSize, -4.0f }
            }},
            { "Fairy Ring Orbital Vortex", {
                { pSpores, 60.0f }, { pMelding, 40.0f }, { pRot, 12.0f }, { pBloom, 80.0f },
                { pSporeType, 0.0f }, { pVortex, 90.0f }, { pVortexRate, 0.3f },
                { pRapport, 80.0f }, { pNetworkNodes, 8.0f }, { pWidth, 100.0f }
            }},
            { "Pacifying Velvet", {
                { pSpores, 30.0f }, { pMelding, 50.0f }, { pRot, 10.0f }, { pBloom, 20.0f },
                { pSporeType, 1.0f }, { pPacify, 75.0f }, { pMossCutoff, 3200.0f }, { pSloth, 60.0f },
                { pMeltTone, 0.0f }, { pCapSize, -3.0f }
            }},
            { "Rapport Hive-Mind", {
                { pSpores, 40.0f }, { pMelding, 30.0f }, { pRot, 15.0f }, { pBloom, 35.0f },
                { pSporeType, 0.0f }, { pRapport, 85.0f }, { pNetworkNodes, 8.0f }, { pHyphaeDelay, 45.0f },
                { pCrossBleed, 75.0f }, { pWidth, 100.0f }
            }},
            { "Hallucinogen Haze", {
                { pSpores, 60.0f }, { pMelding, 25.0f }, { pRot, 30.0f }, { pBloom, 55.0f },
                { pSporeType, 2.0f }, { pHallucinate, 80.0f }, { pPhantasmRate, 2.2f },
                { pDecayFlutter, 45.0f }, { pCapSize, 4.0f }
            }},
            { "Sprouting Zombie", {
                { pSpores, 50.0f }, { pMelding, 40.0f }, { pRot, 65.0f }, { pBloom, 25.0f },
                { pSporeType, 3.0f }, { pResurrect, 70.0f }, { pResurrectSync, 1.0f },
                { pDecayFlutter, 55.0f }, { pCapSize, -5.0f }
            }},
            { "Bioluminescent Grotto", {
                { pSpores, 45.0f }, { pMelding, 35.0f }, { pRot, 8.0f }, { pBloom, 90.0f },
                { pSporeType, 0.0f }, { pRapport, 50.0f }, { pMossCutoff, 11000.0f },
                { pHallucinate, 15.0f }, { pWidth, 85.0f }
            }},
            { "Deep Melding", {
                { pSpores, 25.0f }, { pMelding, 90.0f }, { pRot, 20.0f }, { pBloom, 30.0f },
                { pSporeType, 0.0f }, { pCapSize, -8.0f }, { pCavityTune, 1.0f },
                { pPacify, 45.0f }, { pSloth, 50.0f }
            }},
            { "Puffball Burst", {
                { pSpores, 95.0f }, { pMelding, 15.0f }, { pRot, 35.0f }, { pBloom, 45.0f },
                { pPuffRate, 0.0f }, { pColonySpread, 80.0f }, { pRapport, 65.0f },
                { pDecayFlutter, 70.0f }
            }}
        };
        return ps;
    }

    inline const char* help (int index)
    {
        switch (index)
        {
            case pSpores:       return "The density of microscopic fungal spores drifting in the cavern atmosphere.";
            case pMelding:      return "Communal trance: a pitch-tracked subterranean harmonic drone grounding your track.";
            case pRot:          return "Mycelial decay: warm organic saturation, tape-mould flutter, and crumbly break-up.";
            case pBloom:        return "Bioluminescence: crystalline phosphorescent overtone shimmer diffusing through the cavern.";
            case pSporeType:    return "Selects the active spore caste: Rapport, Pacifying, Hallucinogen, or Animating.";
            case pCapSize:      return "Shifts the acoustic body resonance and formant envelope of the Sovereign's cap.";
            case pPuffRate:     return "Spore ejection triggers: on input transients, rhythmic pulses, or continuous haze.";
            case pPuffSync:     return "Circle Dance: locks spore bursts and cavern breathing directly to the host DAW tempo grid.";
            case pColonySpread: return "How widely the mycelial network and satellite fungi branch across the stereo/surround field.";
            case pSporeDrift:   return "Subterranean draft speed circulating the floating spore cloud.";
            case pRapport:      return "Telepathic hive-mind: cross-feeds audio channels through interconnected hyphae threads.";
            case pNetworkNodes: return "Number of active fungal conduits routing reflections across the cavern floor.";
            case pHyphaeDelay:  return "Acoustic conduction time along the subterranean mycelial cords.";
            case pCavityTune:   return "Harmonic tuning of the hollow fungal cavities echoing underneath the colony.";
            case pCrossBleed:   return "Amount of telepathic channel cross-talk bleeding thoughts and overtones across channels.";
            case pVortex:       return "Fairy Ring Orbit: sweeps the spore clouds and hyphae reflections 360 degrees around the listener.";
            case pVortexRate:   return "Speed of the 360-degree spatial orbital rotation.";
            case pPacify:       return "Velvet transient melter: dissolves aggressive peaks into pillowy fungal moss.";
            case pMossCutoff:   return "High-frequency absorption cutoff from the thick cavern moss beds.";
            case pSloth:        return "Euphoric inertia: slows reaction times, blooming into a warm, lingering decay.";
            case pMeltTone:     return "Acoustic absorption character: Silky, Lichen, or Deep Peat.";
            case pHallucinate:  return "Psychedelic phantasm: micro-pitch detuning and undulating phase flutter.";
            case pPhantasmRate: return "Modulation speed of the phantasm phase drift.";
            case pTaint:        return "Zuggtmoy's Taint: infuses the colony with demonic fungal madness, chaotic wavefolding, and snarling ring modulation.";
            case pResurrect:    return "Animating spores: captures transient moments and sprouts them into decaying rhythmic echoes.";
            case pResurrectSync:return "Rhythmic interval for animating spore sprouts.";
            case pDecayFlutter: return "Micro-grain particle jitter and pitch flutter from spore disintegration.";
            case pWidth:        return "Stereo / surround width of the fungal cavern.";
            case pMix:          return "Balance between dry track and the fungal spore network.";
            case pOutput:       return "Overall output gain.";
            case pCeiling:      return "Peak limiter ceiling (look-ahead true peak limiter).";
            default:            return "";
        }
    }
}
