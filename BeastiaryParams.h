#pragma once

// Beastiary parameter table and presets.

#include "SkParams.h"

namespace bst
{
    enum ParamIndex
    {
        pPack, pSize, pThroat, pHunger, pBreath, pWet, pWings, pVariety, pWobble, pReaction,
        pFormation, pDistance, pDepth, pProwl, pFollow, pWidth,
        pReverb, pDecay, pAir, pLevel, pDry, pCeiling,
        pGlide, pFeet,
        kNumParams
    };

    inline const char* const kFormations[] = { "Circle", "Stalk", "Flank", "Behind", "Brood", "Scatter" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("pack",      "Pack Size",       1.0f,   32.0f, 1.0f,   6.0f, 0, ""),
        sk::cont ("size",      "Size",          -24.0f,   12.0f, 0.1f,  -5.0f, 1, "st"),
        sk::cont ("throat",    "Throat",        -12.0f,   12.0f, 0.1f,   0.0f, 1, "st"),
        sk::cont ("hunger",    "Hunger",          0.0f,  100.0f, 1.0f,  35.0f, 0, "%"),
        sk::cont ("breath",    "Breath",          0.0f,  100.0f, 1.0f,  30.0f, 0, "%"),
        sk::cont ("wet",       "Wet Mouth",       0.0f,  100.0f, 1.0f,  25.0f, 0, "%"),
        sk::cont ("wings",     "Wings",           0.0f,  100.0f, 1.0f,   0.0f, 0, "%"),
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
        sk::cont ("feet",      "Footsteps",       0.0f,  100.0f, 1.0f,  30.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Wolves Circling",     { { pPack, 7 }, { pSize, -2 }, { pHunger, 45 }, { pBreath, 35 }, { pWet, 30 }, { pVariety, 300 },
                                       { pFormation, 0 }, { pDistance, 9 }, { pDepth, 8 }, { pProwl, 45 }, { pFollow, 60 }, { pReverb, 22 }, { pDecay, 1.8f } } },
            { "Hyena Laughter",      { { pPack, 9 }, { pSize, 3 }, { pThroat, 3 }, { pHunger, 20 }, { pBreath, 25 }, { pVariety, 700 }, { pWobble, 30 },
                                       { pReaction, 500 }, { pFormation, 5 }, { pDistance, 14 }, { pDepth, 20 }, { pProwl, 60 } } },
            { "Stalking Pack",       { { pPack, 5 }, { pSize, -4 }, { pHunger, 60 }, { pBreath, 55 }, { pWet, 45 }, { pFormation, 1 }, { pDistance, 18 },
                                       { pDepth, 10 }, { pProwl, 20 }, { pFollow, 85 }, { pReaction, 350 } } },
            { "Bear Den",            { { pPack, 3 }, { pSize, -9 }, { pThroat, -4 }, { pHunger, 55 }, { pBreath, 60 }, { pWet, 40 }, { pVariety, 250 },
                                       { pFormation, 3 }, { pDistance, 6 }, { pDepth, 6 }, { pProwl, 15 }, { pReverb, 28 }, { pDecay, 1.0f }, { pFeet, 55 } } },
            { "Dragon Brood",        { { pPack, 5 }, { pSize, -14 }, { pThroat, -5 }, { pHunger, 70 }, { pBreath, 70 }, { pWet, 15 }, { pWings, 70 },
                                       { pVariety, 500 }, { pFormation, 4 }, { pDistance, 28 }, { pDepth, 22 }, { pProwl, 60 }, { pReverb, 35 },
                                       { pDecay, 3.2f }, { pAir, 60 }, { pLevel, 3.0f }, { pFeet, 0 } } },
            { "Wyvern Flight",       { { pPack, 3 }, { pSize, -7 }, { pHunger, 50 }, { pBreath, 40 }, { pWings, 55 }, { pVariety, 400 }, { pFormation, 4 },
                                       { pDistance, 18 }, { pDepth, 12 }, { pProwl, 80 }, { pReverb, 25 }, { pDecay, 2.2f }, { pFeet, 0 } } },
            { "Rat Swarm",           { { pPack, 32 }, { pSize, 9 }, { pThroat, 6 }, { pHunger, 25 }, { pBreath, 10 }, { pWet, 55 }, { pVariety, 900 },
                                       { pWobble, 40 }, { pReaction, 900 }, { pFormation, 5 }, { pDistance, 4 }, { pDepth, 10 }, { pProwl, 90 }, { pReverb, 10 }, { pFeet, 60 } } },
            { "Bat Cloud",           { { pPack, 28 }, { pSize, 12 }, { pThroat, 8 }, { pHunger, 10 }, { pBreath, 5 }, { pWet, 10 }, { pWings, 45 }, { pVariety, 1000 },
                                       { pWobble, 50 }, { pReaction, 1200 }, { pFormation, 4 }, { pDistance, 8 }, { pDepth, 20 }, { pProwl, 100 }, { pReverb, 30 }, { pDecay, 2.6f }, { pFeet, 0 } } },
            { "Hellhounds",          { { pPack, 4 }, { pSize, -8 }, { pThroat, -6 }, { pHunger, 90 }, { pBreath, 65 }, { pWet, 50 }, { pVariety, 200 },
                                       { pFormation, 2 }, { pDistance, 7 }, { pDepth, 5 }, { pProwl, 55 }, { pFollow, 75 }, { pReverb, 20 } } },
            { "Kraken Below",        { { pPack, 2 }, { pSize, -22 }, { pThroat, -10 }, { pHunger, 40 }, { pBreath, 80 }, { pWet, 80 }, { pVariety, 150 },
                                       { pWobble, 25 }, { pFormation, 3 }, { pDistance, 26 }, { pDepth, 14 }, { pProwl, 10 }, { pReverb, 45 }, { pDecay, 4.5f },
                                       { pAir, 70 }, { pLevel, 3.0f }, { pFeet, 0 } } },
            { "Distant Howls",       { { pPack, 6 }, { pSize, -1 }, { pHunger, 15 }, { pBreath, 20 }, { pWet, 0 }, { pVariety, 400 }, { pReaction, 1100 },
                                       { pFormation, 5 }, { pDistance, 55 }, { pDepth, 30 }, { pProwl, 10 }, { pFollow, 10 }, { pReverb, 40 }, { pDecay, 4.0f },
                                       { pAir, 70 }, { pLevel, 6.0f }, { pFeet, 0 } } },
            { "Goblin Mob",          { { pPack, 14 }, { pSize, 5 }, { pThroat, 4 }, { pHunger, 65 }, { pBreath, 30 }, { pWet, 60 }, { pVariety, 600 }, { pWobble, 25 },
                                       { pReaction, 450 }, { pFormation, 1 }, { pDistance, 10 }, { pDepth, 12 }, { pProwl, 50 } } },
            { "Behemoth",            { { pPack, 1 }, { pSize, -20 }, { pThroat, -8 }, { pHunger, 80 }, { pBreath, 75 }, { pWet, 35 }, { pVariety, 0 },
                                       { pReaction, 0 }, { pFormation, 1 }, { pDistance, 18 }, { pDepth, 0 }, { pProwl, 8 }, { pFollow, 40 }, { pReverb, 30 },
                                       { pDecay, 3.0f }, { pLevel, 4.0f }, { pFeet, 70 } } },
        };
        return p;
    }
}
