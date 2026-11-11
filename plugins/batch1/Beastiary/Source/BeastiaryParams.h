#pragma once

// Beastiary parameter table and presets.

#include "SkParams.h"

namespace bst
{
    enum ParamIndex
    {
        pPack, pSize, pThroat, pHunger, pVariety, pWobble, pReaction,
        pFormation, pDistance, pDepth, pProwl, pFollow, pWidth,
        pReverb, pDecay, pAir, pLevel, pDry, pCeiling,
        pGlide,
        pHarmony,
        kNumParams
    };

    inline const char* const kFormations[] = { "Circle", "Stalk", "Flank", "Behind", "Brood", "Scatter" };
    inline const char* const kHarmonies[]  = { "Random", "Octaves", "Fifths", "Minor", "Dissonant" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("pack",      "Pack Size",       1.0f,   32.0f, 1.0f,   6.0f, 0, ""),
        sk::cont ("size",      "Size",          -24.0f,   12.0f, 0.1f,  -5.0f, 1, "st"),
        sk::cont ("throat",    "Throat",        -12.0f,   12.0f, 0.1f,   0.0f, 1, "st"),
        sk::cont ("hunger",    "Hunger",          0.0f,  100.0f, 1.0f,  35.0f, 0, "%"),
        sk::cont ("variety",   "Size Variety",    0.0f, 1200.0f, 1.0f, 350.0f, 0, "cents", 300.0f),
        sk::cont ("wobble",    "Vibrato",         0.0f,  150.0f, 1.0f,  25.0f, 0, "cents", 50.0f),
        sk::cont ("reaction",  "Reaction Spread", 0.0f, 1500.0f, 1.0f, 220.0f, 0, "ms", 300.0f),
        sk::choice ("formation", "Formation", kFormations, 0),
        sk::cont ("distance",  "Distance",        1.0f,  120.0f, 0.5f,  12.0f, 1, "m", 30.0f),
        sk::cont ("depth",     "Pack Depth",      0.0f,   60.0f, 0.5f,  14.0f, 1, "m"),
        sk::cont ("prowl",     "Prowl",           0.0f,  100.0f, 1.0f,  35.0f, 0, "%"),
        sk::cont ("follow",    "Follow Input",    0.0f,  100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("width",     "Width",           0.0f,  100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("reverb",    "Reverb",          0.0f,  100.0f, 1.0f,  18.0f, 0, "%"),
        sk::cont ("decay",     "Reverb Decay",    0.3f,    6.0f, 0.1f,   1.4f, 1, "s", 1.6f),
        sk::cont ("air",       "Air Damping",     0.0f,  100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("level",     "Pack Level",    -24.0f,   12.0f, 0.1f,   0.0f, 1, "dB"),
        sk::cont ("dry",       "Dry",             0.0f,  100.0f, 1.0f,   0.0f, 0, "%"),
        sk::cont ("ceiling",   "Ceiling",       -12.0f,    0.0f, 0.1f,  -1.0f, 1, "dB"),
        sk::cont ("glide",     "Move Time",       0.0f,   10.0f, 0.05f,  1.0f, 2, "s", 2.0f),
        sk::choice ("harmony", "Harmony",         kHarmonies, 0),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Wolves Circling",    { { pPack, 7 }, { pSize, -2 }, { pHunger, 45 }, { pVariety, 300 }, { pFormation, 0 }, { pDistance, 9 }, { pDepth, 8 },
                                      { pProwl, 45 }, { pFollow, 60 }, { pReverb, 22 }, { pDecay, 1.8f }, { pHarmony, 2 } } },
            { "Slow Circle",        { { pPack, 5 }, { pSize, -3 }, { pHunger, 30 }, { pFormation, 0 }, { pDistance, 12 }, { pDepth, 6 }, { pProwl, 20 },
                                      { pFollow, 40 }, { pGlide, 2.5f }, { pReverb, 25 }, { pDecay, 2.2f } } },
            { "Tightening Ring",    { { pPack, 8 }, { pSize, -2 }, { pHunger, 60 }, { pFormation, 0 }, { pDistance, 5 }, { pDepth, 3 }, { pProwl, 60 },
                                      { pFollow, 85 }, { pReaction, 300 }, { pReverb, 15 } } },
            { "Fast Circle",        { { pPack, 6 }, { pSize, -1 }, { pHunger, 55 }, { pFormation, 0 }, { pDistance, 8 }, { pDepth, 4 }, { pProwl, 100 },
                                      { pFollow, 70 }, { pGlide, 0.3f }, { pReverb, 15 } } },
            { "Lone Wolf",          { { pPack, 1 }, { pSize, -4 }, { pHunger, 35 }, { pVariety, 0 }, { pFormation, 0 }, { pDistance, 7 }, { pDepth, 0 },
                                      { pProwl, 35 }, { pFollow, 50 }, { pReverb, 20 } } },
            { "Stalking Pack",      { { pPack, 5 }, { pSize, -4 }, { pHunger, 60 }, { pFormation, 1 }, { pDistance, 18 }, { pDepth, 10 }, { pProwl, 20 },
                                      { pFollow, 85 }, { pReaction, 350 } } },
            { "Flanking Wolves",    { { pPack, 6 }, { pSize, -3 }, { pHunger, 55 }, { pFormation, 2 }, { pDistance, 8 }, { pDepth, 6 }, { pProwl, 45 }, { pFollow, 75 } } },
            { "Behind You",         { { pPack, 4 }, { pSize, -5 }, { pHunger, 50 }, { pFormation, 3 }, { pDistance, 6 }, { pDepth, 4 }, { pProwl, 25 }, { pFollow, 60 }, { pReverb, 28 } } },
            { "Scattered Pack",     { { pPack, 9 }, { pSize, 0 }, { pHunger, 35 }, { pVariety, 600 }, { pReaction, 700 }, { pFormation, 5 }, { pDistance, 14 }, { pDepth, 20 }, { pProwl, 70 } } },
            { "Dire Wolves",        { { pPack, 4 }, { pSize, -9 }, { pThroat, -4 }, { pHunger, 70 }, { pVariety, 200 }, { pFormation, 0 }, { pDistance, 9 }, { pDepth, 5 }, { pProwl, 40 }, { pFollow, 70 } } },
            { "Pups",               { { pPack, 10 }, { pSize, 5 }, { pThroat, 3 }, { pHunger, 15 }, { pVariety, 500 }, { pFormation, 0 }, { pDistance, 6 }, { pDepth, 5 }, { pProwl, 60 } } },
            { "Distant Pack",       { { pPack, 6 }, { pSize, -1 }, { pHunger, 20 }, { pReaction, 1000 }, { pFormation, 5 }, { pDistance, 55 }, { pDepth, 30 },
                                      { pProwl, 10 }, { pFollow, 10 }, { pReverb, 40 }, { pDecay, 4.0f }, { pAir, 70 }, { pLevel, 6.0f } } },
            { "Wolf Choir",         { { pPack, 9 }, { pSize, -3 }, { pHunger, 25 }, { pVariety, 0 }, { pFormation, 0 }, { pDistance, 22 }, { pDepth, 14 }, { pProwl, 25 },
                                      { pFollow, 30 }, { pReverb, 40 }, { pDecay, 3.5f }, { pHarmony, 3 } } },
            { "Hellhounds",         { { pPack, 4 }, { pSize, -8 }, { pThroat, -6 }, { pHunger, 90 }, { pVariety, 200 }, { pFormation, 0 }, { pDistance, 7 }, { pDepth, 5 },
                                      { pProwl, 55 }, { pFollow, 75 }, { pHarmony, 4 } } },
        };
        return p;
    }

    // One line of help per parameter (hover tooltips).
    inline const char* help (int p)
    {
        switch (p)
        {
            case pPack: return "How many creatures are in the pack (1 to 32).";
            case pSize: return "Pitch and body of every creature together: down for huge beasts, up for small ones.";
            case pThroat: return "Throat resonance, independent of pitch: down is a bigger chest, up is a narrower snout.";
            case pHunger: return "Aggression: snarl flutter, grit and a biting presence peak.";
            case pVariety: return "How different the creatures are in size from one another.";
            case pWobble: return "Pitch vibrato on every creature, each at its own rate.";
            case pReaction: return "How long the creatures take to answer you; each has its own delay.";
            case pFormation: return "How the pack arranges itself around you: circling, stalking ahead, flanking, behind, flying overhead or scattered.";
            case pDistance: return "How far the pack is. Far away is much quieter and duller.";
            case pDepth: return "How spread out the pack is in distance, from a tight group to a long line.";
            case pProwl: return "How restlessly the creatures move around.";
            case pFollow: return "How much your loudness draws them in and speeds them up.";
            case pWidth: return "How wide the pack spreads left and right.";
            case pReverb: return "Amount of the lair reverb.";
            case pDecay: return "Length of the lair reverb.";
            case pAir: return "How much distance dulls the highs (air absorption).";
            case pLevel: return "Level of the pack.";
            case pDry: return "Your original sound mixed in.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pGlide: return "How long Distance and Pack Depth take to reach a new value; the pack moves with them.";
            case pHarmony: return "How the creatures' sizes relate: Random, or locked to Octaves, Fifths, a Minor chord or Dissonant intervals (a choir of beasts).";
            default: return "";
        }
    }
}
