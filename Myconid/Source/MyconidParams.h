#pragma once

// Myconid parameter table and presets.
// The Myconid Sovereign & the Underdark fungal spore network.

#include "SkParams.h"
#include <cstdint>
#include <vector>

namespace myc
{
    enum ParamIndex
    {
        // 4 headline sigil knobs
        pSpores, pMelding, pRot, pBloom,

        // Page 0: COLONY (the spore cloud)
        pSporeType, pPuffRate, pCapSize, pSporeSize, pScatter, pColonySpread, pDecayFlutter, pCloud,

        // Page 1: DANCE (the Fairy Ring pattern and the Animating echo)
        pPuffSync, pSwing, pSteps, pResurrect, pResurrectSync,
        pStep0, pStep1, pStep2, pStep3, pStep4, pStep5, pStep6, pStep7,
        pStep8, pStep9, pStep10, pStep11, pStep12, pStep13, pStep14, pStep15,

        // Page 2: RAPPORT (the hyphae network and the Fairy Vortex)
        pRapport, pCrossBleed, pNetworkNodes, pHyphaeDelay, pCavityTune, pCavity, pVortex, pVortexRate,

        // Page 3: MIND (Pacify, Phantasm, Zuggtmoy's Taint)
        pPacify, pSloth, pMossCutoff, pMeltTone, pHallucinate, pPhantasmRate, pTaint,

        // Page 4: OUTPUT
        pWidth, pMix, pOutput, pCeiling, pCavern, pCavernSize,

        kNumParams
    };

    inline constexpr int kMaxSteps = 16;
    inline constexpr int kNumSporeTypes = 4;
    inline const char* const kSporeTypes[]      = { "Rapport", "Pacifying", "Hallucinogen", "Animating" };
    inline const char* const kPuffRates[]       = { "Transient", "Pattern", "Swarm", "Drone" };
    inline const char* const kPuffSyncs[]       = { "1/4", "1/8", "Dotted 1/8", "1/16", "1/8 Triplet", "1/16 Triplet" };
    inline const char* const kCavityTunes[]     = { "Root", "Sub Octave", "Fifth", "Minor 3rd" };
    inline const char* const kMeltTones[]       = { "Velvet", "Lichen", "Peat Moss" };
    inline const char* const kResurrectSyncs[]  = { "1/16", "1/8", "Dotted 1/8", "1/4" };

    // Step length in quarter notes for each Circle Dance choice.
    inline constexpr double kSyncQuarters[] = { 1.0, 0.5, 0.75, 0.25, 1.0 / 3.0, 1.0 / 6.0 };
    // Sprout Time in quarter notes.
    inline constexpr double kResurrectQuarters[] = { 0.25, 0.5, 0.75, 1.0 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        // 4 headline sigil knobs
        sk::cont   ("spores",      "Spores",          0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("melding",     "Melding",         0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("rot",         "Rot",             0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("bloom",       "Bioluminescence", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),

        // Page 0: COLONY
        sk::choice ("sporeType",   "Spore Type",      kSporeTypes, 0),
        sk::choice ("puffRate",    "Puff Ejection",   kPuffRates, 0),
        sk::cont   ("capSize",     "Cap Size",       -12.0f, 12.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont   ("sporeSize",   "Spore Size",      20.0f, 800.0f, 1.0f, 160.0f, 0, "ms", 160.0f),
        sk::cont   ("scatter",     "Scatter",         0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("colonySpread","Colony Spread",   0.0f, 100.0f, 1.0f, 65.0f, 0, "%"),
        sk::cont   ("decayFlutter","Grain Jitter",    0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont   ("cloud",       "Cloud Level",     0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),

        // Page 1: DANCE
        sk::choice ("puffSync",    "Circle Dance",    kPuffSyncs, 3),
        sk::cont   ("swing",       "Swing",           0.0f, 60.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("steps",       "Ring Length",     4.0f, 16.0f, 1.0f, 16.0f, 0, ""),
        sk::cont   ("resurrect",   "Animating Echo",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("resurrectSync","Sprout Time",    kResurrectSyncs, 1),
        sk::toggle ("step1",  "Step 1",  true),  sk::toggle ("step2",  "Step 2",  false),
        sk::toggle ("step3",  "Step 3",  false), sk::toggle ("step4",  "Step 4",  false),
        sk::toggle ("step5",  "Step 5",  true),  sk::toggle ("step6",  "Step 6",  false),
        sk::toggle ("step7",  "Step 7",  false), sk::toggle ("step8",  "Step 8",  false),
        sk::toggle ("step9",  "Step 9",  true),  sk::toggle ("step10", "Step 10", false),
        sk::toggle ("step11", "Step 11", false), sk::toggle ("step12", "Step 12", false),
        sk::toggle ("step13", "Step 13", true),  sk::toggle ("step14", "Step 14", false),
        sk::toggle ("step15", "Step 15", false), sk::toggle ("step16", "Step 16", false),

        // Page 2: RAPPORT
        sk::cont   ("rapport",     "Rapport Level",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("crossBleed",  "Telepathic Bleed",0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("netNodes",    "Hyphae Nodes",    3.0f, 8.0f, 1.0f, 6.0f, 0, ""),
        sk::cont   ("hyphaeDelay", "Hyphae Conduction", 1.0f, 120.0f, 0.5f, 28.0f, 1, "ms"),
        sk::choice ("cavityTune",  "Cavity Tuning",   kCavityTunes, 0),
        sk::cont   ("cavity",      "Cavity Resonance",0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("vortex",      "Fairy Vortex",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("vortexRate",  "Orbit Rate",      0.05f, 3.0f, 0.05f, 0.35f, 2, "Hz"),

        // Page 3: MIND
        sk::cont   ("pacify",      "Pacify Soften",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("sloth",       "Euphoric Inertia",0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("mossCutoff",  "Moss Damping",    400.0f, 18000.0f, 10.0f, 9000.0f, 0, "Hz", 3000.0f),
        sk::choice ("meltTone",    "Damp Character",  kMeltTones, 0),
        sk::cont   ("hallucinate", "Phantasm Flutter",0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("phantasmRate","Flutter Rate",    0.1f, 6.0f, 0.1f, 0.8f, 1, "Hz"),
        sk::cont   ("taint",       "Zuggtmoy's Taint",0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        // Page 4: OUTPUT
        sk::cont   ("width",       "Width",           0.0f, 100.0f, 1.0f, 75.0f, 0, "%"),
        sk::cont   ("mix",         "Mix",             0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",      "Output",         -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",     "Ceiling",        -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("cavern",      "Cavern Level",    0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("cavernSize",  "Cavern Size",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
    };

    // A Fairy Ring pattern as a bit mask (bit 0 = step 1): one preset line per rhythm.
    inline void pattern (std::vector<std::pair<int, float>>& v, std::uint16_t mask)
    {
        for (int i = 0; i < kMaxSteps; ++i)
            v.push_back ({ pStep0 + i, (mask >> i) & 1 ? 1.0f : 0.0f });
    }

    inline std::vector<sk::Preset> makePresets()
    {
        struct Row { const char* name; std::uint16_t mask; std::vector<std::pair<int, float>> v; };
        const std::vector<Row> rows =
        {
            { "The Sovereign's Trance", 0x1111, {
                { pSpores, 50.0f }, { pMelding, 45.0f }, { pRot, 18.0f }, { pBloom, 50.0f },
                { pSporeType, 0.0f }, { pPuffRate, 0.0f }, { pRapport, 60.0f }, { pCrossBleed, 45.0f },
                { pPacify, 35.0f }, { pMossCutoff, 6500.0f }, { pHallucinate, 25.0f }, { pCavern, 40.0f } } },

            { "Underdark Spore Cloud", 0x1111, {
                { pSpores, 85.0f }, { pMelding, 20.0f }, { pRot, 25.0f }, { pBloom, 65.0f },
                { pSporeType, 2.0f }, { pPuffRate, 2.0f }, { pColonySpread, 95.0f }, { pSporeSize, 280.0f },
                { pScatter, 80.0f }, { pHallucinate, 60.0f }, { pPhantasmRate, 1.4f }, { pWidth, 90.0f },
                { pCavern, 45.0f }, { pCavernSize, 70.0f } } },

            { "Circle Dance of the Myconids", 0x8888 | 0x0820, {
                { pSpores, 70.0f }, { pMelding, 50.0f }, { pRot, 15.0f }, { pBloom, 60.0f },
                { pSporeType, 0.0f }, { pPuffRate, 1.0f }, { pPuffSync, 3.0f }, { pSporeSize, 140.0f },
                { pRapport, 75.0f }, { pVortex, 45.0f }, { pVortexRate, 0.5f }, { pPacify, 40.0f } } },

            { "Zuggtmoy's Corrupted Hive", 0x5B5B, {
                { pSpores, 80.0f }, { pMelding, 30.0f }, { pRot, 85.0f }, { pBloom, 25.0f },
                { pSporeType, 3.0f }, { pPuffRate, 1.0f }, { pPuffSync, 3.0f }, { pSwing, 30.0f },
                { pTaint, 85.0f }, { pHallucinate, 70.0f }, { pDecayFlutter, 65.0f }, { pCapSize, -4.0f },
                { pMossCutoff, 6000.0f } } },

            { "Fairy Ring Orbital Vortex", 0x0249, {
                { pSpores, 60.0f }, { pMelding, 40.0f }, { pRot, 12.0f }, { pBloom, 80.0f },
                { pSporeType, 0.0f }, { pPuffRate, 1.0f }, { pPuffSync, 4.0f }, { pSteps, 12.0f },
                { pVortex, 100.0f }, { pVortexRate, 0.3f }, { pRapport, 80.0f }, { pNetworkNodes, 8.0f },
                { pWidth, 100.0f }, { pColonySpread, 100.0f } } },

            { "Pacifying Velvet", 0x0101, {
                { pSpores, 40.0f }, { pMelding, 50.0f }, { pRot, 10.0f }, { pBloom, 25.0f },
                { pSporeType, 1.0f }, { pPuffRate, 3.0f }, { pSporeSize, 420.0f }, { pPacify, 75.0f },
                { pMossCutoff, 3200.0f }, { pSloth, 60.0f }, { pMeltTone, 2.0f }, { pCapSize, -3.0f },
                { pCavernSize, 65.0f } } },

            { "Rapport Hive-Mind", 0x4444, {
                { pSpores, 45.0f }, { pMelding, 30.0f }, { pRot, 15.0f }, { pBloom, 35.0f },
                { pSporeType, 0.0f }, { pPuffRate, 0.0f }, { pRapport, 90.0f }, { pNetworkNodes, 8.0f },
                { pHyphaeDelay, 45.0f }, { pCrossBleed, 75.0f }, { pCavity, 55.0f }, { pCavityTune, 2.0f },
                { pWidth, 100.0f } } },

            { "Hallucinogen Haze", 0x2492, {
                { pSpores, 65.0f }, { pMelding, 25.0f }, { pRot, 30.0f }, { pBloom, 55.0f },
                { pSporeType, 2.0f }, { pPuffRate, 2.0f }, { pSporeSize, 90.0f }, { pHallucinate, 80.0f },
                { pPhantasmRate, 2.2f }, { pDecayFlutter, 55.0f }, { pCapSize, 4.0f }, { pScatter, 70.0f } } },

            { "Sprouting Zombie", 0x1249, {
                { pSpores, 50.0f }, { pMelding, 40.0f }, { pRot, 65.0f }, { pBloom, 25.0f },
                { pSporeType, 3.0f }, { pPuffRate, 1.0f }, { pPuffSync, 1.0f }, { pResurrect, 75.0f },
                { pResurrectSync, 1.0f }, { pDecayFlutter, 55.0f }, { pCapSize, -5.0f } } },

            { "Bioluminescent Grotto", 0x0101, {
                { pSpores, 50.0f }, { pMelding, 35.0f }, { pRot, 8.0f }, { pBloom, 90.0f },
                { pSporeType, 0.0f }, { pPuffRate, 2.0f }, { pRapport, 50.0f }, { pMossCutoff, 12000.0f },
                { pHallucinate, 15.0f }, { pWidth, 85.0f }, { pCavern, 50.0f }, { pCavernSize, 80.0f } } },

            { "Deep Melding", 0x0001, {
                { pSpores, 25.0f }, { pMelding, 90.0f }, { pRot, 20.0f }, { pBloom, 30.0f },
                { pSporeType, 1.0f }, { pPuffRate, 3.0f }, { pCapSize, -8.0f }, { pCavityTune, 1.0f },
                { pCavity, 50.0f }, { pPacify, 45.0f }, { pSloth, 50.0f } } },

            { "Puffball Burst", 0xA5A5, {
                { pSpores, 95.0f }, { pMelding, 15.0f }, { pRot, 35.0f }, { pBloom, 45.0f },
                { pSporeType, 3.0f }, { pPuffRate, 0.0f }, { pSporeSize, 70.0f }, { pColonySpread, 85.0f },
                { pRapport, 65.0f }, { pDecayFlutter, 70.0f } } },

            { "Tidal Ghost Echo", 0x0111, {
                { pSpores, 35.0f }, { pMelding, 30.0f }, { pRot, 20.0f }, { pBloom, 55.0f },
                { pSporeType, 3.0f }, { pPuffRate, 1.0f }, { pPuffSync, 1.0f }, { pResurrect, 85.0f },
                { pResurrectSync, 2.0f }, { pRapport, 55.0f }, { pCavern, 50.0f } } },

            { "Mould and Flutter", 0x0000, {
                { pSpores, 30.0f }, { pMelding, 25.0f }, { pRot, 90.0f }, { pBloom, 15.0f },
                { pSporeType, 1.0f }, { pPuffRate, 2.0f }, { pPacify, 55.0f }, { pMossCutoff, 4800.0f },
                { pHallucinate, 45.0f }, { pPhantasmRate, 0.4f } } },

            { "Cathedral of Caps", 0x0001, {
                { pSpores, 55.0f }, { pMelding, 60.0f }, { pRot, 12.0f }, { pBloom, 85.0f },
                { pSporeType, 0.0f }, { pPuffRate, 3.0f }, { pSporeSize, 360.0f }, { pCavern, 70.0f },
                { pCavernSize, 95.0f }, { pRapport, 65.0f }, { pCavity, 45.0f }, { pCavityTune, 3.0f },
                { pWidth, 100.0f } } },

            { "Heartbeat in the Roots", 0x0011, {
                { pSpores, 60.0f }, { pMelding, 75.0f }, { pRot, 40.0f }, { pBloom, 20.0f },
                { pSporeType, 1.0f }, { pPuffRate, 1.0f }, { pPuffSync, 0.0f }, { pSporeSize, 230.0f },
                { pCapSize, -9.0f }, { pPacify, 60.0f }, { pMossCutoff, 2400.0f }, { pMeltTone, 2.0f } } },
        };

        std::vector<sk::Preset> ps;
        for (auto& r : rows)
        {
            sk::Preset p { r.name, r.v };
            pattern (p.values, r.mask);
            ps.push_back (std::move (p));
        }
        return ps;
    }

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> ps = makePresets();
        return ps;
    }

    inline const char* help (int index)
    {
        switch (index)
        {
            case pSpores:       return "How many spores the colony sheds: the density of the grain cloud and how readily it blooms.";
            case pMelding:      return "Communal trance: a pitch-tracked drone choir sung under your track, only while you play.";
            case pRot:          return "Mycelial decay: warm uneven saturation, tape-mould wow and flutter, and now and then a crumbling dropout.";
            case pBloom:        return "Bioluminescence: a rising shimmer of octave-up light feeding back through the cavern.";
            case pSporeType:    return "The caste decides how spores sound. Rapport: clean echoes of you. Pacifying: slow, dark, an octave down. Hallucinogen: detuned, drifting. Animating: backwards, bright and rhythmic.";
            case pPuffRate:     return "What releases spores: Transient (your hits), Pattern (the Fairy Ring steps, in time with the host), Swarm (a random drizzle) or Drone (a steady cloud).";
            case pCapSize:      return "The Sovereign's cap: lower values make it smaller and bright, higher bigger and deep. Moves the body resonance and the pitch of the spores.";
            case pSporeSize:    return "How long each spore (grain) lives.";
            case pScatter:      return "How far back in time spores are picked up, and how much their timing wanders.";
            case pColonySpread: return "How far across the room (or around you in surround) the spores are scattered.";
            case pDecayFlutter: return "Grain jitter: random timing and pitch flutter in every spore as it disintegrates.";
            case pCloud:        return "Level of the spore cloud.";
            case pPuffSync:     return "Circle Dance: the length of one Fairy Ring step, locked to the host tempo.";
            case pSwing:        return "Pushes every second step later, for a limping dance.";
            case pSteps:        return "How many steps the Fairy Ring has.";
            case pResurrect:    return "Animating Echo: ghosts of what you just played return backwards and pitched, three times, fading.";
            case pResurrectSync:return "Length of each ghost, in note values at the host tempo.";
            case pRapport:      return "Telepathic hive-mind: the level of the hyphae network that carries your sound between channels.";
            case pCrossBleed:   return "How much each hypha passes on to its neighbour, bleeding thoughts across the network.";
            case pNetworkNodes: return "Number of fungal conduits in the network.";
            case pHyphaeDelay:  return "Conduction time along the mycelial cords.";
            case pCavityTune:   return "Tuning of the hollow fungal cavities, relative to the pitch of your sound.";
            case pCavity:       return "How strongly the hyphae ring like hollow caps at the tuned pitch.";
            case pVortex:       return "Fairy Ring Orbit: sweeps hyphae and spores 360 degrees around the listener.";
            case pVortexRate:   return "Speed of the orbital rotation.";
            case pPacify:       return "Velvet transient melter: dissolves sharp attacks into pillowy moss.";
            case pSloth:        return "Euphoric inertia: slows Pacify's reaction, blooming into a warm, lingering decay.";
            case pMossCutoff:   return "High-frequency absorption of the moss beds, applied to everything.";
            case pMeltTone:     return "Moss character: Velvet (gentle), Lichen (steeper), Peat Moss (steep and warm).";
            case pHallucinate:  return "Psychedelic phantasm: slow micro-pitch detuning that widens each side differently.";
            case pPhantasmRate: return "Speed of the phantasm drift.";
            case pTaint:        return "Zuggtmoy's Taint: demonic wavefolding, a snarling sub-octave ring mod and stumbling tape stutters.";
            case pWidth:        return "Stereo / surround width of the colony.";
            case pMix:          return "Balance between your track and the fungal network.";
            case pOutput:       return "Overall output gain.";
            case pCeiling:      return "Peak limiter ceiling (look-ahead limiter).";
            case pCavern:       return "Level of the cavern's reverb.";
            case pCavernSize:   return "Size and decay time of the cavern.";
            default:
                if (index >= pStep0 && index <= pStep15) return "A step of the Fairy Ring. Click the glowing stones on the map or this strip to toggle.";
                return "";
        }
    }
}
