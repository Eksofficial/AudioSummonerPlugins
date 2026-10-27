#pragma once

// Beastiary parameter table and presets.

#include "SkParams.h"

namespace bst
{
    enum ParamIndex
    {
        pPack, pSize, pThroat, pHunger, pBreath, pWet, pGutter, pVariety, pWobble, pReaction,
        pFormation, pDistance, pDepth, pProwl, pFollow, pWidth,
        pReverb, pDecay, pAir, pLevel, pDry, pCeiling,
        pGlide, pHowl,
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
        sk::cont ("breath",    "Breath",          0.0f,  100.0f, 1.0f,  30.0f, 0, "%"),
        sk::cont ("wet",       "Wet Mouth",       0.0f,  100.0f, 1.0f,  25.0f, 0, "%"),
        sk::cont ("gutter",    "Gutter",          0.0f,  100.0f, 1.0f,  20.0f, 0, "%"),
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
        sk::cont ("howl",      "Howl Back",       0.0f,  100.0f, 1.0f,  30.0f, 0, "%"),
        sk::choice ("harmony", "Harmony",         kHarmonies, 0),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Wolves Circling",     { { pPack, 7 }, { pSize, -2 }, { pHunger, 45 }, { pBreath, 35 }, { pWet, 30 }, { pVariety, 300 },
                                       { pFormation, 0 }, { pDistance, 9 }, { pDepth, 8 }, { pProwl, 45 }, { pFollow, 60 }, { pReverb, 22 }, { pDecay, 1.8f }, { pGutter, 25 }, { pHowl, 70 }, { pHarmony, 2 } } },
            { "Hyena Laughter",      { { pPack, 9 }, { pSize, 3 }, { pThroat, 3 }, { pHunger, 20 }, { pBreath, 25 }, { pVariety, 700 }, { pWobble, 30 },
                                       { pReaction, 500 }, { pFormation, 5 }, { pDistance, 14 }, { pDepth, 20 }, { pProwl, 60 }, { pGutter, 5 }, { pHowl, 20 } } },
            { "Stalking Pack",       { { pPack, 5 }, { pSize, -4 }, { pHunger, 60 }, { pBreath, 55 }, { pWet, 45 }, { pFormation, 1 }, { pDistance, 18 },
                                       { pDepth, 10 }, { pProwl, 20 }, { pFollow, 85 }, { pReaction, 350 }, { pGutter, 45 }, { pHowl, 10 } } },
            { "Bear Den",            { { pPack, 3 }, { pSize, -9 }, { pThroat, -4 }, { pHunger, 55 }, { pBreath, 60 }, { pWet, 40 }, { pVariety, 250 },
                                       { pFormation, 3 }, { pDistance, 6 }, { pDepth, 6 }, { pProwl, 15 }, { pReverb, 28 }, { pDecay, 1.0f }, { pGutter, 70 }, { pHowl, 0 } } },
            { "Dragon Brood",        { { pPack, 5 }, { pSize, -14 }, { pThroat, -5 }, { pHunger, 70 }, { pBreath, 70 }, { pWet, 15 },
                                       { pVariety, 500 }, { pFormation, 4 }, { pDistance, 28 }, { pDepth, 22 }, { pProwl, 60 }, { pReverb, 35 },
                                       { pDecay, 3.2f }, { pAir, 60 }, { pLevel, 3.0f }, { pGutter, 80 }, { pHowl, 40 }, { pHarmony, 1 } } },
            { "Wyvern Flight",       { { pPack, 3 }, { pSize, -7 }, { pHunger, 50 }, { pBreath, 40 }, { pVariety, 400 }, { pFormation, 4 },
                                       { pDistance, 18 }, { pDepth, 12 }, { pProwl, 80 }, { pReverb, 25 }, { pDecay, 2.2f }, { pGutter, 40 }, { pHowl, 50 }, { pHarmony, 2 } } },
            { "Rat Swarm",           { { pPack, 32 }, { pSize, 9 }, { pThroat, 6 }, { pHunger, 25 }, { pBreath, 10 }, { pWet, 55 }, { pVariety, 900 },
                                       { pWobble, 40 }, { pReaction, 900 }, { pFormation, 5 }, { pDistance, 4 }, { pDepth, 10 }, { pProwl, 90 }, { pReverb, 10 }, { pGutter, 0 }, { pHowl, 0 } } },
            { "Bat Cloud",           { { pPack, 28 }, { pSize, 12 }, { pThroat, 8 }, { pHunger, 10 }, { pBreath, 5 }, { pWet, 10 }, { pVariety, 1000 },
                                       { pWobble, 50 }, { pReaction, 1200 }, { pFormation, 4 }, { pDistance, 8 }, { pDepth, 20 }, { pProwl, 100 }, { pReverb, 30 }, { pDecay, 2.6f }, { pGutter, 0 }, { pHowl, 15 }, { pHarmony, 4 } } },
            { "Hellhounds",          { { pPack, 4 }, { pSize, -8 }, { pThroat, -6 }, { pHunger, 90 }, { pBreath, 65 }, { pWet, 50 }, { pVariety, 200 },
                                       { pFormation, 2 }, { pDistance, 7 }, { pDepth, 5 }, { pProwl, 55 }, { pFollow, 75 }, { pReverb, 20 }, { pGutter, 85 }, { pHowl, 45 }, { pHarmony, 4 } } },
            { "Kraken Below",        { { pPack, 2 }, { pSize, -22 }, { pThroat, -10 }, { pHunger, 40 }, { pBreath, 80 }, { pWet, 80 }, { pVariety, 150 },
                                       { pWobble, 25 }, { pFormation, 3 }, { pDistance, 26 }, { pDepth, 14 }, { pProwl, 10 }, { pReverb, 45 }, { pDecay, 4.5f },
                                       { pAir, 70 }, { pLevel, 3.0f }, { pGutter, 90 }, { pHowl, 35 }, { pHarmony, 1 } } },
            { "Distant Howls",       { { pPack, 6 }, { pSize, -1 }, { pHunger, 15 }, { pBreath, 20 }, { pWet, 0 }, { pVariety, 400 }, { pReaction, 1100 },
                                       { pFormation, 5 }, { pDistance, 55 }, { pDepth, 30 }, { pProwl, 10 }, { pFollow, 10 }, { pReverb, 40 }, { pDecay, 4.0f },
                                       { pAir, 70 }, { pLevel, 6.0f }, { pGutter, 0 }, { pHowl, 100 }, { pHarmony, 3 } } },
            { "Goblin Mob",          { { pPack, 14 }, { pSize, 5 }, { pThroat, 4 }, { pHunger, 65 }, { pBreath, 30 }, { pWet, 60 }, { pVariety, 600 }, { pWobble, 25 },
                                       { pReaction, 450 }, { pFormation, 1 }, { pDistance, 10 }, { pDepth, 12 }, { pProwl, 50 }, { pGutter, 20 }, { pHowl, 15 } } },
            { "Behemoth",            { { pPack, 1 }, { pSize, -20 }, { pThroat, -8 }, { pHunger, 80 }, { pBreath, 75 }, { pWet, 35 }, { pVariety, 0 },
                                       { pReaction, 0 }, { pFormation, 1 }, { pDistance, 18 }, { pDepth, 0 }, { pProwl, 8 }, { pFollow, 40 }, { pReverb, 30 },
                                       { pDecay, 3.0f }, { pLevel, 4.0f }, { pGutter, 100 }, { pHowl, 30 } } },
            { "Wargs at the Gate", { { pPack, 8 }, { pSize, -6 }, { pThroat, -3 }, { pHunger, 75 }, { pBreath, 55 }, { pWet, 35 }, { pVariety, 250 }, { pFormation, 2 }, { pDistance, 10 }, { pDepth, 8 }, { pProwl, 50 }, { pFollow, 70 }, { pReverb, 22 }, { pGutter, 60 }, { pHowl, 60 }, { pHarmony, 3 } } },
            { "Swamp Trolls", { { pPack, 3 }, { pSize, -14 }, { pThroat, -7 }, { pHunger, 55 }, { pBreath, 70 }, { pWet, 70 }, { pVariety, 300 }, { pWobble, 20 }, { pFormation, 1 }, { pDistance, 14 }, { pDepth, 10 }, { pProwl, 20 }, { pReverb, 30 }, { pDecay, 2 }, { pAir, 65 }, { pGutter, 75 }, { pHowl, 20 } } },
            { "Spider Nest", { { pPack, 24 }, { pSize, 10 }, { pThroat, 7 }, { pHunger, 30 }, { pBreath, 5 }, { pWet, 80 }, { pVariety, 900 }, { pWobble, 35 }, { pReaction, 900 }, { pFormation, 5 }, { pDistance, 3 }, { pDepth, 6 }, { pProwl, 95 }, { pReverb, 12 }, { pGutter, 0 }, { pHowl, 0 }, { pHarmony, 4 } } },
            { "Griffin Pair", { { pPack, 2 }, { pSize, -4 }, { pThroat, 2 }, { pHunger, 45 }, { pBreath, 35 }, { pWet, 10 }, { pVariety, 200 }, { pFormation, 4 }, { pDistance, 20 }, { pDepth, 10 }, { pProwl, 70 }, { pReverb, 25 }, { pDecay, 2.4f }, { pLevel, 5 }, { pGutter, 15 }, { pHowl, 55 }, { pHarmony, 2 } } },
            { "Cave Bear Wakes", { { pPack, 1 }, { pSize, -11 }, { pThroat, -5 }, { pHunger, 40 }, { pBreath, 85 }, { pWet, 30 }, { pVariety, 0 }, { pReaction, 0 }, { pFormation, 1 }, { pDistance, 5 }, { pDepth, 0 }, { pProwl, 10 }, { pFollow, 60 }, { pReverb, 40 }, { pDecay, 1.6f }, { pGutter, 85 }, { pHowl, 25 } } },
            { "Jackals in the Dunes", { { pPack, 10 }, { pSize, 4 }, { pThroat, 3 }, { pHunger, 50 }, { pBreath, 25 }, { pWet, 20 }, { pVariety, 650 }, { pWobble, 30 }, { pReaction, 700 }, { pFormation, 0 }, { pDistance, 35 }, { pDepth, 30 }, { pProwl, 75 }, { pFollow, 20 }, { pReverb, 8 }, { pAir, 70 }, { pLevel, 8 }, { pGutter, 10 }, { pHowl, 75 }, { pHarmony, 3 } } },
            { "Lizardfolk Ambush", { { pPack, 6 }, { pSize, -2 }, { pThroat, -2 }, { pHunger, 70 }, { pBreath, 60 }, { pWet, 55 }, { pVariety, 350 }, { pWobble, 10 }, { pFormation, 2 }, { pDistance, 7 }, { pDepth, 6 }, { pProwl, 60 }, { pFollow, 80 }, { pReverb, 15 }, { pGutter, 50 }, { pHowl, 10 } } },
            { "Phantom Hounds", { { pPack, 5 }, { pSize, -5 }, { pHunger, 35 }, { pBreath, 40 }, { pWet, 0 }, { pVariety, 300 }, { pWobble, 45 }, { pReaction, 1300 }, { pFormation, 3 }, { pDistance, 30 }, { pDepth, 25 }, { pProwl, 35 }, { pFollow, 15 }, { pReverb, 60 }, { pDecay, 5 }, { pAir, 80 }, { pLevel, 11 }, { pGutter, 20 }, { pHowl, 90 }, { pHarmony, 3 } } },
            { "Hatchling Dragons", { { pPack, 6 }, { pSize, 5 }, { pThroat, -2 }, { pHunger, 40 }, { pBreath, 45 }, { pWet, 25 }, { pVariety, 500 }, { pWobble, 25 }, { pFormation, 4 }, { pDistance, 6 }, { pDepth, 6 }, { pProwl, 85 }, { pReverb, 20 }, { pGutter, 20 }, { pHowl, 40 }, { pHarmony, 1 } } },
            { "Choir of Wolves",     { { pPack, 9 }, { pSize, -3 }, { pHunger, 25 }, { pBreath, 25 }, { pWet, 10 }, { pVariety, 0 }, { pFormation, 0 }, { pDistance, 22 },
                                       { pDepth, 14 }, { pProwl, 25 }, { pFollow, 30 }, { pReverb, 40 }, { pDecay, 3.5f }, { pGutter, 10 }, { pHowl, 100 }, { pHarmony, 3 } } },
            { "Death Growl Legion",  { { pPack, 6 }, { pSize, -9 }, { pThroat, -6 }, { pHunger, 85 }, { pBreath, 40 }, { pWet, 55 }, { pVariety, 120 }, { pFormation, 2 },
                                       { pDistance, 6 }, { pDepth, 5 }, { pProwl, 40 }, { pFollow, 70 }, { pGutter, 100 }, { pHowl, 0 }, { pHarmony, 1 } } },
            { "Ogre Tramp", { { pPack, 2 }, { pSize, -18 }, { pThroat, -9 }, { pHunger, 60 }, { pBreath, 65 }, { pWet, 40 }, { pVariety, 150 }, { pFormation, 1 }, { pDistance, 16 }, { pDepth, 4 }, { pProwl, 30 }, { pFollow, 50 }, { pReverb, 25 }, { pDecay, 2 }, { pLevel, 3 }, { pGutter, 90 }, { pHowl, 15 } } },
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
            case pBreath: return "A breathy rasp inside each call, plus real breathing between calls.";
            case pWet: return "Wet clicks and smacks of the mouth, more the louder each creature calls.";
            case pGutter: return "A growl an octave below each creature, made of its own voice (a false-cord death growl): it follows your words.";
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
            case pHowl: return "When you stop, each creature holds your last note and howls it back, gliding down at its own pitch.";
            case pHarmony: return "How the creatures' sizes relate: Random, or locked to Octaves, Fifths, a Minor chord or Dissonant intervals (a choir of beasts).";
            default: return "";
        }
    }
}
