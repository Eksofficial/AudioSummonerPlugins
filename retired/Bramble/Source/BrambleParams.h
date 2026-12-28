#pragma once

// Bramble parameter table and presets.

#include "SkParams.h"

namespace brm
{
    enum ParamIndex
    {
        pBush, pMode,
        pAmount, pLeafSize, pDryness,
        pCreak, pSnap,
        pWind, pAir,
        pSpeed, pForce, pImpact,
        pTrigger, pSensitivity, pGo,
        pRecording, pWidth, pDistance,
        pSeed, pVariations, pLoopLength,
        pDry, pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdGo = 0 };
    enum Mode { modeSway = 0, modeBrush, modeImpact };
    enum Impact { impSmall = 0, impThrown, impBody };

    inline const char* const kBushes[]  = { "Shrub", "Hedge", "Tall Grass", "Dry Bramble", "Pine Bush", "Reeds" };
    inline const char* const kModes[]   = { "Sway", "Brush Through", "Impact" };
    inline const char* const kImpacts[] = { "Small Rustle", "Thrown Object", "Body Fall" };
    inline const char* const kTriggers[] = { "Button", "Input Hits" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("bush",        "Bush",          kBushes, 0),
        sk::choice ("mode",        "Mode",          kModes, 0),
        sk::cont   ("amount",      "Amount",        -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("leafSize",    "Leaf Size",     -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("dryness",     "Dryness",       -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("creak",       "Creak",         0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("snap",        "Snap",          0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("wind",        "Wind",          0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("air",         "Air",           0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("speed",       "Speed",         0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("force",       "Force",         0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::choice ("impact",      "Impact",        kImpacts, 1),
        sk::choice ("trigger",     "Trigger",       kTriggers, 0),
        sk::cont   ("sensitivity", "Sensitivity",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("go",          "Rustle", false),
        sk::cont   ("recording",   "Recording",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("width",       "Width",         0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("distance",    "Distance",      0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont   ("seed",        "Seed",          1.0f, 9999.0f, 1.0f, 1.0f, 0, ""),
        sk::cont   ("variations",  "Variations",    1.0f, 10.0f, 1.0f, 5.0f, 0, ""),
        sk::cont   ("loopLength",  "Loop Length",   2.0f, 30.0f, 1.0f, 8.0f, 0, "s"),
        sk::cont   ("dry",         "Dry",           0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",      "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",     "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Garden Shrub",        { { pLeafSize, 0 }, { pWidth, 60 }, { pDistance, 10 }, { pDryness, -10 } } },
            { "Gentle Breeze",       { { pWind, 22 }, { pCreak, 20 }, { pSnap, 0 }, { pAir, 15 }, { pLeafSize, -30 }, { pWidth, 80 }, { pDistance, 20 }, { pSpeed, 30 } } },
            { "Hedge in a Gale",     { { pBush, 1 }, { pWind, 90 }, { pAir, 45 }, { pCreak, 60 }, { pAmount, 20 }, { pLeafSize, 20 }, { pWidth, 85 }, { pDistance, 15 }, { pDryness, 10 } } },
            { "Meadow Grass",        { { pBush, 2 }, { pWind, 40 }, { pAir, 30 }, { pCreak, 0 }, { pSnap, 0 }, { pLeafSize, -40 }, { pWidth, 90 }, { pDistance, 30 }, { pDryness, -20 } } },
            { "Autumn Bramble",      { { pBush, 3 }, { pWind, 50 }, { pDryness, 40 }, { pCreak, 60 }, { pSnap, 35 }, { pLeafSize, -10 }, { pWidth, 75 }, { pDistance, 20 } } },
            { "Pine in a Storm",     { { pBush, 4 }, { pWind, 95 }, { pAir, 55 }, { pCreak, 75 }, { pSnap, 40 }, { pLeafSize, -60 }, { pWidth, 90 }, { pDistance, 25 }, { pDryness, 20 } } },
            { "Reed Bed",            { { pBush, 5 }, { pWind, 55 }, { pAir, 30 }, { pCreak, 30 }, { pSnap, 0 }, { pLeafSize, 40 }, { pWidth, 95 }, { pDistance, 35 }, { pDryness, -30 } } },
            { "Sneaking Through",    { { pMode, 1 }, { pSpeed, 15 }, { pForce, 25 }, { pSnap, 10 }, { pCreak, 30 }, { pLeafSize, -20 }, { pWidth, 55 }, { pDistance, 8 }, { pDryness, 10 } } },
            { "Running Through",     { { pMode, 1 }, { pBush, 1 }, { pSpeed, 90 }, { pForce, 85 }, { pSnap, 45 }, { pLeafSize, 25 }, { pWidth, 70 }, { pDistance, 5 }, { pDryness, 20 } } },
            { "Wading the Grass",    { { pMode, 1 }, { pBush, 2 }, { pSpeed, 45 }, { pForce, 55 }, { pSnap, 0 }, { pLeafSize, -30 }, { pWidth, 65 }, { pDistance, 10 }, { pDryness, -25 } } },
            { "Crunching Dead Brush", { { pMode, 1 }, { pBush, 3 }, { pDryness, 80 }, { pSpeed, 55 }, { pForce, 75 }, { pSnap, 70 }, { pLeafSize, -15 }, { pWidth, 60 }, { pDistance, 6 }, { pRecording, 100 } } },
            { "Footsteps in Leaves", { { pMode, 1 }, { pTrigger, 1 }, { pForce, 55 }, { pSnap, 15 }, { pLeafSize, -5 }, { pWidth, 50 }, { pDistance, 8 }, { pSensitivity, 45 }, { pDryness, 50 }, { pRecording, 100 } } },
            { "Pinecone Drop",       { { pMode, 2 }, { pBush, 4 }, { pImpact, 0 }, { pForce, 45 }, { pLeafSize, -50 }, { pWidth, 60 }, { pDistance, 12 }, { pDryness, 15 } } },
            { "Rock Thrown In",      { { pMode, 2 }, { pImpact, 1 }, { pForce, 65 }, { pSnap, 40 }, { pLeafSize, 10 }, { pWidth, 65 }, { pDistance, 18 }, { pDryness, 0 } } },
            { "Body in the Bushes",  { { pMode, 2 }, { pImpact, 2 }, { pForce, 85 }, { pSnap, 65 }, { pCreak, 70 }, { pLeafSize, 45 }, { pWidth, 75 }, { pDistance, 10 }, { pDryness, -10 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pBush: return "The kind of bush. Each has its own leaves, stiffness, wood and density; the sliders fine-tune from there.";
            case pMode: return "Sway: the bush in the wind (exports seamless loops). Brush Through: someone pushing through it. Impact: something lands in it.";
            case pAmount: return "Sparse to dense: how many leaves touch, compared with this bush's own.";
            case pLeafSize: return "Small and crisp to big and floppy, compared with this bush's own leaves.";
            case pDryness: return "Green and soft to dry and crunchy, like autumn leaves.";
            case pCreak: return "Branches bending: woody creaks that stretch under pressure.";
            case pSnap: return "Twigs breaking. High values let a big branch go now and then.";
            case pWind: return "Sway mode: how hard the wind gusts. The leaves and creaks follow the gusts.";
            case pAir: return "Sway mode: the sound of the air itself moving through the bush.";
            case pSpeed: return "Brush Through: how fast the character moves through the bush.";
            case pForce: return "Brush Through and Impact: how hard they push, or how big the thing that lands is.";
            case pImpact: return "What lands in the bush: a small rustle, a thrown object falling through, or a body.";
            case pTrigger: return "Button: the big button (or the Rustle switch) sets it off. Input Hits: every hit on the track does, e.g. a footstep track.";
            case pSensitivity: return "Input Hits: how quiet a hit on the track can be and still trigger.";
            case pGo: return "Automate this to rustle at a set point in your song (it goes when it turns on).";
            case pRecording: return "With a leaf recording loaded: how many leaf contacts come from your recording instead of the synthesised leaves.";
            case pWidth: return "How wide the bush sounds.";
            case pDistance: return "Right next to you, or across the clearing.";
            case pSeed: return "The random seed. The same seed and settings always give the same sound; export variation N uses seed + N - 1.";
            case pVariations: return "How many variations the export renders, each with its own seed.";
            case pLoopLength: return "Sway: the length of each exported loop. Loops wrap seamlessly.";
            case pDry: return "Level of your own track.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
