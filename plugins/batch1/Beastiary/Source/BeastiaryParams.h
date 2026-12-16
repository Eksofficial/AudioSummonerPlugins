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
        pAnswer, pCharge, pFlyTime, pFlyPath, pRush, pFly,   // 1.10: all off by default
        kNumParams
    };

    enum Command { cmdRush = 0, cmdFly };

    inline const char* const kFormations[] = { "Circle", "Stalk", "Flank", "Behind", "Brood", "Scatter" };
    inline const char* const kHarmonies[]  = { "Random", "Octaves", "Fifths", "Minor", "Dissonant" };
    inline const char* const kFlyPaths[]   = { "L to R", "R to L", "Over you" };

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
        sk::cont   ("answer",  "Answer Each Other", 0.0f, 100.0f, 1.0f,   0.0f, 0, "%"),
        sk::cont   ("charge",  "Charge / Flee", -100.0f,  100.0f, 1.0f,   0.0f, 0, "%"),
        sk::cont   ("flyTime", "Fly-by Time",       0.5f,    8.0f, 0.1f,   2.5f, 1, "s", 2.5f),
        sk::choice ("flyPath", "Fly-by Path",     kFlyPaths, 0),
        sk::toggle ("rush",    "Charge Cue",      false),
        sk::toggle ("fly",     "Fly-by",          false),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Wolves Circling",    { { pPack, 7 }, { pSize, -2 }, { pHunger, 45 }, { pVariety, 300 }, { pFormation, 0 }, { pDistance, 9 }, { pDepth, 8 },
                                      { pProwl, 45 }, { pFollow, 60 }, { pReverb, 22 }, { pDecay, 1.8f }, { pHarmony, 2 }, { pWobble, 25 }, { pAir, 25 }, { pWidth, 100 }, { pGlide, 1.1f }, { pReaction, 330 }, { pAnswer, 10 } } },
            { "Slow Circle",        { { pPack, 5 }, { pSize, -3 }, { pHunger, 30 }, { pFormation, 0 }, { pDistance, 12 }, { pDepth, 6 }, { pProwl, 20 },
                                      { pFollow, 40 }, { pGlide, 2.5f }, { pReverb, 25 }, { pDecay, 2.2f }, { pThroat, -1.2f }, { pWobble, 20 }, { pVariety, 300 }, { pAir, 30 }, { pWidth, 100 }, { pReaction, 420 }, { pAnswer, 10 }, { pHarmony, 0 } } },
            { "Tightening Ring",    { { pPack, 8 }, { pSize, -2 }, { pHunger, 60 }, { pFormation, 0 }, { pDistance, 5 }, { pDepth, 3 }, { pProwl, 60 },
                                      { pFollow, 85 }, { pReaction, 300 }, { pReverb, 15 }, { pWobble, 30 }, { pVariety, 300 }, { pAir, 25 }, { pDecay, 1.5f }, { pWidth, 100 }, { pGlide, 0.85f }, { pAnswer, 15 }, { pHarmony, 0 } } },
            { "Fast Circle",        { { pPack, 6 }, { pSize, -1 }, { pHunger, 55 }, { pFormation, 0 }, { pDistance, 8 }, { pDepth, 4 }, { pProwl, 100 },
                                      { pFollow, 70 }, { pGlide, 0.3f }, { pReverb, 15 }, { pWobble, 25 }, { pVariety, 300 }, { pAir, 25 }, { pDecay, 1.5f }, { pWidth, 100 }, { pReaction, 280 }, { pAnswer, 15 }, { pHarmony, 0 } } },
            { "Lone Wolf",          { { pPack, 1 }, { pSize, -4 }, { pHunger, 35 }, { pVariety, 0 }, { pFormation, 0 }, { pDistance, 7 }, { pDepth, 0 },
                                      { pProwl, 35 }, { pFollow, 50 }, { pReverb, 20 }, { pThroat, -1.6f }, { pWobble, 20 }, { pAir, 25 }, { pDecay, 1.7f }, { pWidth, 70 }, { pGlide, 1.25f }, { pReaction, 380 } } },
            { "Stalking Pack",      { { pPack, 5 }, { pSize, -4 }, { pHunger, 60 }, { pFormation, 1 }, { pDistance, 18 }, { pDepth, 10 }, { pProwl, 20 },
                                      { pFollow, 85 }, { pReaction, 350 }, { pThroat, -1.6f }, { pWobble, 30 }, { pVariety, 300 }, { pAir, 35 }, { pDecay, 1.6f }, { pWidth, 100 }, { pGlide, 1.5f }, { pAnswer, 15 }, { pHarmony, 0 } } },
            { "Flanking Wolves",    { { pPack, 6 }, { pSize, -3 }, { pHunger, 55 }, { pFormation, 2 }, { pDistance, 8 }, { pDepth, 6 }, { pProwl, 45 }, { pFollow, 75 }, { pThroat, -1.2f }, { pWobble, 25 }, { pVariety, 300 }, { pAir, 25 }, { pDecay, 1.6f }, { pWidth, 100 }, { pGlide, 1.1f }, { pReaction, 260 }, { pAnswer, 15 }, { pHarmony, 0 } } },
            { "Behind You",         { { pPack, 4 }, { pSize, -5 }, { pHunger, 50 }, { pFormation, 3 }, { pDistance, 6 }, { pDepth, 4 }, { pProwl, 25 }, { pFollow, 60 }, { pReverb, 28 }, { pThroat, -2 }, { pWobble, 25 }, { pVariety, 250 }, { pAir, 25 }, { pDecay, 2.1f }, { pWidth, 100 }, { pGlide, 1.4f }, { pReaction, 330 }, { pHarmony, 0 } } },
            { "Scattered Pack",     { { pPack, 9 }, { pSize, 0 }, { pHunger, 35 }, { pVariety, 600 }, { pReaction, 700 }, { pFormation, 5 }, { pDistance, 14 }, { pDepth, 20 }, { pProwl, 70 }, { pWobble, 20 }, { pAir, 30 }, { pDecay, 1.6f }, { pWidth, 100 }, { pGlide, 0.7f }, { pAnswer, 10 }, { pHarmony, 0 } } },
            { "Dire Wolves",        { { pPack, 4 }, { pSize, -9 }, { pThroat, -4 }, { pHunger, 70 }, { pVariety, 200 }, { pFormation, 0 }, { pDistance, 9 }, { pDepth, 5 }, { pProwl, 40 }, { pFollow, 70 }, { pWobble, 30 }, { pAir, 25 }, { pDecay, 1.6f }, { pWidth, 100 }, { pGlide, 1.15f }, { pReaction, 280 }, { pHarmony, 0 } } },
            { "Pups",               { { pPack, 10 }, { pSize, 5 }, { pThroat, 3 }, { pHunger, 15 }, { pVariety, 500 }, { pFormation, 0 }, { pDistance, 6 }, { pDepth, 5 }, { pProwl, 60 }, { pWobble, 15 }, { pAir, 25 }, { pDecay, 1.6f }, { pWidth, 100 }, { pGlide, 0.85f }, { pReaction, 380 }, { pAnswer, 5 }, { pHarmony, 0 } } },
            { "Distant Pack",       { { pPack, 6 }, { pSize, -1 }, { pHunger, 20 }, { pReaction, 1000 }, { pFormation, 5 }, { pDistance, 55 }, { pDepth, 30 },
                                      { pProwl, 10 }, { pFollow, 10 }, { pReverb, 40 }, { pDecay, 4.0f }, { pAir, 70 }, { pLevel, 6.0f }, { pWobble, 15 }, { pVariety, 300 }, { pWidth, 100 }, { pGlide, 1.65f }, { pAnswer, 5 }, { pHarmony, 0 } } },
            { "Wolf Choir",         { { pPack, 9 }, { pSize, -3 }, { pHunger, 25 }, { pVariety, 0 }, { pFormation, 0 }, { pDistance, 22 }, { pDepth, 14 }, { pProwl, 25 },
                                      { pFollow, 30 }, { pReverb, 40 }, { pDecay, 3.5f }, { pHarmony, 3 }, { pThroat, -1.2f }, { pWobble, 20 }, { pAir, 40 }, { pWidth, 100 }, { pGlide, 1.4f }, { pReaction, 460 }, { pAnswer, 5 } } },
            { "Hellhounds",         { { pPack, 4 }, { pSize, -8 }, { pThroat, -6 }, { pHunger, 90 }, { pVariety, 200 }, { pFormation, 0 }, { pDistance, 7 }, { pDepth, 5 },
                                      { pProwl, 55 }, { pFollow, 75 }, { pHarmony, 4 }, { pWobble, 35 }, { pAir, 25 }, { pDecay, 1.6f }, { pWidth, 100 }, { pGlide, 0.9f }, { pReaction, 260 } } },
            { "Rat Swarm",          { { pPack, 32 }, { pSize, 10 }, { pThroat, 5 }, { pHunger, 70 }, { pVariety, 900 }, { pWobble, 90 }, { pReaction, 1200 },
                                      { pFormation, 5 }, { pDistance, 4 }, { pDepth, 12 }, { pProwl, 90 }, { pFollow, 40 }, { pReverb, 10 }, { pAir, 30 }, { pDecay, 1.2f }, { pWidth, 100 }, { pGlide, 0.35f }, { pAnswer, 20 }, { pHarmony, 0 } } },
            { "Titan of the Deep",  { { pPack, 1 }, { pSize, -24 }, { pThroat, -10 }, { pHunger, 80 }, { pVariety, 0 }, { pWobble, 10 }, { pFormation, 3 },
                                      { pDistance, 15 }, { pDepth, 0 }, { pProwl, 5 }, { pFollow, 90 }, { pReverb, 55 }, { pDecay, 5.5f }, { pAir, 80 }, { pLevel, -3.0f }, { pWidth, 70 }, { pGlide, 1.7f }, { pReaction, 200 } } },
            { "Behemoth Herd",      { { pPack, 3 }, { pSize, -18 }, { pThroat, -6 }, { pHunger, 65 }, { pVariety, 400 }, { pReaction, 600 }, { pFormation, 1 },
                                      { pDistance, 25 }, { pDepth, 15 }, { pProwl, 10 }, { pFollow, 80 }, { pGlide, 4.0f }, { pReverb, 35 }, { pDecay, 3.0f }, { pWobble, 30 }, { pAir, 40 }, { pWidth, 100 } } },
            { "Choir of Beasts",    { { pPack, 12 }, { pSize, -6 }, { pHunger, 20 }, { pVariety, 0 }, { pWobble, 60 }, { pReaction, 100 }, { pFormation, 4 },
                                      { pDistance, 20 }, { pDepth, 10 }, { pProwl, 8 }, { pFollow, 20 }, { pReverb, 60 }, { pDecay, 4.5f }, { pHarmony, 1 }, { pThroat, -2.4f }, { pAir, 35 }, { pWidth, 100 }, { pGlide, 1.65f }, { pAnswer, 5 } } },
            { "Fifths of the Fen",  { { pPack, 8 }, { pSize, -4 }, { pHunger, 30 }, { pVariety, 150 }, { pFormation, 4 }, { pDistance, 30 }, { pDepth, 20 },
                                      { pProwl, 15 }, { pFollow, 35 }, { pReverb, 50 }, { pDecay, 3.8f }, { pAir, 65 }, { pHarmony, 2 }, { pThroat, -1.6f }, { pWobble, 20 }, { pWidth, 100 }, { pGlide, 1.55f }, { pReaction, 440 }, { pAnswer, 10 } } },
            { "Dissonant Horde",    { { pPack, 20 }, { pSize, -10 }, { pThroat, -3 }, { pHunger, 85 }, { pVariety, 800 }, { pWobble, 100 }, { pReaction, 400 },
                                      { pFormation, 5 }, { pDistance, 10 }, { pDepth, 25 }, { pProwl, 65 }, { pFollow, 60 }, { pReverb, 30 }, { pHarmony, 4 }, { pAir, 30 }, { pDecay, 2.1f }, { pWidth, 100 }, { pGlide, 0.75f }, { pAnswer, 20 } } },
            { "Rooftop Watchers",   { { pPack, 5 }, { pSize, 2 }, { pThroat, 2 }, { pHunger, 40 }, { pVariety, 250 }, { pFormation, 4 }, { pDistance, 12 },
                                      { pDepth, 6 }, { pProwl, 30 }, { pFollow, 55 }, { pWidth, 60 }, { pReverb, 20 }, { pAir, 40 }, { pWobble, 20 }, { pDecay, 1.7f }, { pGlide, 1.3f }, { pReaction, 350 }, { pAnswer, 10 }, { pHarmony, 0 } } },
            { "Pack at the Gate",   { { pPack, 10 }, { pSize, -5 }, { pHunger, 75 }, { pVariety, 350 }, { pReaction, 250 }, { pFormation, 2 }, { pDistance, 14 },
                                      { pDepth, 5 }, { pProwl, 35 }, { pFollow, 90 }, { pDry, 40 }, { pReverb, 12 }, { pDecay, 1.0f }, { pLevel, -4.0f }, { pThroat, -2 }, { pWobble, 30 }, { pAir, 30 }, { pWidth, 100 }, { pGlide, 1.25f }, { pAnswer, 20 }, { pHarmony, 0 } } },
            { "Whispering Dens",    { { pPack, 14 }, { pSize, 4 }, { pThroat, 4 }, { pHunger, 10 }, { pVariety, 700 }, { pWobble, 70 }, { pReaction, 900 },
                                      { pFormation, 4 }, { pDistance, 35 }, { pDepth, 18 }, { pProwl, 12 }, { pFollow, 15 }, { pReverb, 70 }, { pDecay, 5.0f }, { pAir, 75 }, { pWidth, 100 }, { pGlide, 1.6f }, { pAnswer, 0 }, { pHarmony, 0 } } },
            { "Night Hunt",         { { pPack, 7 }, { pSize, -7 }, { pHunger, 80 }, { pVariety, 300 }, { pFormation, 1 }, { pDistance, 10 }, { pDepth, 12 },
                                      { pProwl, 85 }, { pFollow, 80 }, { pGlide, 0.5f }, { pReverb, 25 }, { pDecay, 2.4f }, { pHarmony, 3 }, { pThroat, -2.8f }, { pWobble, 35 }, { pAir, 30 }, { pWidth, 100 }, { pReaction, 240 }, { pAnswer, 20 } } },
            { "Howling Cliffs",     { { pPack, 6 }, { pSize, -2 }, { pHunger, 25 }, { pVariety, 450 }, { pReaction, 1400 }, { pFormation, 5 }, { pDistance, 90 },
                                      { pDepth, 40 }, { pProwl, 5 }, { pFollow, 5 }, { pReverb, 80 }, { pDecay, 6.0f }, { pAir, 85 }, { pLevel, 8.0f }, { pWobble, 20 }, { pWidth, 100 }, { pGlide, 1.7f }, { pAnswer, 5 }, { pHarmony, 0 } } },
            { "Gnashing Legion",    { { pPack, 32 }, { pSize, -12 }, { pThroat, -5 }, { pHunger, 95 }, { pVariety, 1000 }, { pWobble, 120 }, { pReaction, 200 },
                                      { pFormation, 0 }, { pDistance, 18 }, { pDepth, 40 }, { pProwl, 70 }, { pFollow, 85 }, { pReverb, 20 }, { pLevel, -6.0f }, { pHarmony, 1 }, { pAir, 35 }, { pDecay, 1.7f }, { pWidth, 100 }, { pGlide, 0.7f }, { pAnswer, 25 } } },
            { "Kennel of Imps",     { { pPack, 16 }, { pSize, 12 }, { pThroat, 6 }, { pHunger, 50 }, { pVariety, 1200 }, { pWobble, 150 }, { pReaction, 500 },
                                      { pFormation, 2 }, { pDistance, 3 }, { pDepth, 8 }, { pProwl, 100 }, { pFollow, 30 }, { pGlide, 0.1f }, { pReverb, 8 }, { pHarmony, 4 }, { pAir, 20 }, { pDecay, 1.2f }, { pWidth, 100 }, { pAnswer, 10 } } },
            { "Wolf Under the Moon",{ { pPack, 2 }, { pSize, -6 }, { pHunger, 15 }, { pVariety, 100 }, { pFormation, 3 }, { pDistance, 40 }, { pDepth, 6 },
                                      { pProwl, 10 }, { pFollow, 25 }, { pDry, 25 }, { pReverb, 65 }, { pDecay, 4.8f }, { pAir, 60 }, { pHarmony, 1 }, { pThroat, -2.4f }, { pWobble, 15 }, { pWidth, 70 }, { pGlide, 1.65f }, { pReaction, 490 } } },
            { "Ghost Pack Overhead",{ { pPack, 11 }, { pSize, -3 }, { pHunger, 35 }, { pVariety, 500 }, { pWobble, 80 }, { pReaction, 800 }, { pFormation, 4 },
                                      { pDistance, 2 }, { pDepth, 30 }, { pProwl, 40 }, { pFollow, 45 }, { pWidth, 100 }, { pReverb, 45 }, { pDecay, 3.2f }, { pAir, 20 }, { pThroat, -1.2f }, { pGlide, 1.15f }, { pAnswer, 10 }, { pHarmony, 0 } } },
            // 1.27: presets that use Answer Each Other, Charge / Flee, the Fly-by (Time, Path, Rush) and the Fly-by key
            { "Wolves Answer Back",   { { pPack, 7 }, { pHunger, 40 }, { pProwl, 40 }, { pFollow, 55 }, { pAnswer, 70 }, { pReverb, 25 }, { pDecay, 2.2f }, { pWobble, 20 }, { pVariety, 300 }, { pAir, 30 }, { pWidth, 100 }, { pGlide, 1.15f }, { pReaction, 350 }, { pHarmony, 0 } } },
            { "Pack Charges You",     { { pPack, 7 }, { pHunger, 70 }, { pCharge, 75 }, { pFollow, 70 }, { pDistance, 14 }, { pFly, 1 }, { pFlyTime, 3.5f }, { pFlyPath, 0 }, { pRush, 1 }, { pReverb, 18 }, { pWobble, 30 }, { pVariety, 300 }, { pAir, 30 }, { pDecay, 1.6f }, { pWidth, 100 }, { pGlide, 1.25f }, { pReaction, 280 }, { pAnswer, 20 }, { pHarmony, 0 } } },
            { "Herd Flees, Left",     { { pPack, 3 }, { pHunger, 20 }, { pCharge, -80 }, { pFollow, 80 }, { pDistance, 10 }, { pReverb, 30 }, { pWobble, 15 }, { pVariety, 250 }, { pAir, 30 }, { pDecay, 2.1f }, { pWidth, 100 }, { pGlide, 1.25f }, { pReaction, 240 } } },
            { "Fly-by Over You",      { { pPack, 7 }, { pHunger, 55 }, { pFly, 1 }, { pFlyTime, 5 }, { pFlyPath, 2 }, { pDepth, 10 }, { pReverb, 28 }, { pDecay, 2.4f }, { pWobble, 25 }, { pVariety, 300 }, { pAir, 30 }, { pWidth, 100 }, { pGlide, 1.25f }, { pReaction, 380 }, { pAnswer, 15 }, { pHarmony, 0 } } },
            // 1.34.0: narrow Width, a Dry layer, Ceiling, Vibrato 0 and Size Variety 0 in lockstep, slower and reversed Fly-bys, a full Charge / Flee
            { "Close Mono Pack",      { { pPack, 6 }, { pSize, -3 }, { pHunger, 45 }, { pDistance, 4 }, { pDepth, 3 }, { pWidth, 20 }, { pProwl, 30 }, { pFollow, 60 }, { pReverb, 12 }, { pDecay, 1.2f }, { pWobble, 25 }, { pVariety, 250 }, { pAir, 30 }, { pGlide, 1.0f }, { pReaction, 300 } } },
            { "Voice Under the Pack", { { pPack, 3 }, { pSize, -4 }, { pHunger, 50 }, { pDry, 70 }, { pLevel, -3.0f }, { pDistance, 8 }, { pDepth, 5 }, { pFollow, 75 }, { pReverb, 15 }, { pWobble, 25 }, { pVariety, 300 }, { pAir, 30 }, { pWidth, 100 }, { pGlide, 1.0f }, { pReaction, 280 } } },
            { "Machine Wolves",       { { pPack, 8 }, { pSize, -3 }, { pHunger, 60 }, { pVariety, 0 }, { pWobble, 0 }, { pReaction, 0 }, { pFormation, 0 }, { pDistance, 10 }, { pDepth, 6 }, { pProwl, 0 }, { pFollow, 50 }, { pReverb, 12 }, { pAir, 30 }, { pWidth, 100 }, { pGlide, 0.5f } } },
            { "Crowd Roar, Capped",   { { pPack, 24 }, { pSize, -6 }, { pThroat, -2 }, { pHunger, 90 }, { pVariety, 600 }, { pWobble, 60 }, { pReaction, 300 }, { pFormation, 5 }, { pDistance, 12 }, { pDepth, 20 }, { pProwl, 55 }, { pFollow, 80 }, { pLevel, 4.0f }, { pCeiling, -4.0f }, { pReverb, 20 }, { pDecay, 1.8f }, { pAir, 30 }, { pWidth, 100 }, { pGlide, 0.9f }, { pAnswer, 30 } } },
            { "Slow Charge",          { { pPack, 5 }, { pSize, -8 }, { pThroat, -3 }, { pHunger, 65 }, { pCharge, 40 }, { pFollow, 80 }, { pDistance, 20 }, { pDepth, 8 }, { pFly, 1 }, { pFlyTime, 8 }, { pFlyPath, 1 }, { pReverb, 22 }, { pDecay, 2.2f }, { pWobble, 25 }, { pVariety, 250 }, { pAir, 35 }, { pWidth, 100 }, { pGlide, 2.0f }, { pReaction, 400 } } },
            { "Quick Fly-by, Right to Left", { { pPack, 4 }, { pSize, -2 }, { pHunger, 60 }, { pFly, 1 }, { pFlyTime, 0.8f }, { pFlyPath, 1 }, { pDistance, 6 }, { pDepth, 4 }, { pReverb, 10 }, { pWobble, 30 }, { pVariety, 300 }, { pAir, 25 }, { pWidth, 100 }, { pGlide, 0.5f }, { pReaction, 200 } } },
            { "Panicked Herd",        { { pPack, 14 }, { pSize, 4 }, { pThroat, 2 }, { pHunger, 85 }, { pCharge, -100 }, { pFollow, 90 }, { pVariety, 700 }, { pWobble, 70 }, { pReaction, 150 }, { pFormation, 5 }, { pDistance, 8 }, { pDepth, 12 }, { pProwl, 90 }, { pReverb, 18 }, { pAir, 30 }, { pWidth, 100 }, { pGlide, 0.4f }, { pAnswer, 40 } } },
            { "Octave Pack",          { { pPack, 6 }, { pSize, -5 }, { pHunger, 35 }, { pHarmony, 1 }, { pVariety, 100 }, { pWobble, 15 }, { pDistance, 14 }, { pDepth, 8 }, { pReverb, 28 }, { pDecay, 2.6f }, { pAir, 40 }, { pWidth, 100 }, { pGlide, 1.4f }, { pReaction, 420 } } },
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
            case pAnswer: return "After you stop, the creatures answer your last note one after another, each starting a little after the one before. 0 is off.";
            case pCharge: return "What a loud sound does to the pack: right, they charge in and speed up; left, they flee away. 0 is off, and Follow Input still works as before.";
            case pFlyTime: return "How long the pack takes to run past you for a Fly-by.";
            case pFlyPath: return "Which way the pack runs past: left to right, right to left, or from in front to behind you.";
            case pRush: return "Automate this to send the pack rushing at you (or away, if Charge / Flee is below 0) on cue. It fires when the switch turns on.";
            case pFly: return "Automate this to send the pack running past you on cue. It fires when the switch turns on.";
            default: return "";
        }
    }
}
