#pragma once

// Vault parameter table and presets: a 16-line feedback reverb with a four-band decay, a room that changes with the Seed, a Bloom (the tail swells in),
// a Cut (a gated tail), a Freeze, a Shimmer, a Place (distance) and a ducker. Mono through 7.1: every speaker gets its own decorrelated tail.

#include "SkParams.h"
#include <vector>

namespace vlt
{
    inline const char* const kPitchNames[3] = { "Octave Up", "Fifth Up", "Octave Down" };
    inline const double kPitchRatio[3] = { 2.0, 1.4983070768766815, 0.5 };
    // the four shimmer voices, all playable at once (Shimmer Up / Down mixes): +12, +7, -12, -7 semitones. The first three are the three old Shimmer Pitch choices.
    inline const double kVoiceRatio[4] = { 2.0, 1.4983070768766815, 0.5, 0.6674199270850172 };
    inline const char* const kVoiceNames[4] = { "Octave Up", "Fifth Up", "Octave Down", "Fifth Down" };

    enum ParamIndex
    {
        pSize, pDecay, pPre, pDiff, pDamp, pBass, pMod, pWidth, pMix, pOutput, pPlace, pEarly, pShim, pBloom, pFreeze, pDuck,
        pModRate, pLowCut, pHighCut, pGateLen, pShimPitch, pWetOnly, pSeed, pLfe,          // page 2
        pMorph, pTravel, pDoor, pBSize, pBDecay, pBPre, pBDamp, pBBass, pBEarly, pBDiff, pBPlace,          // page 3: Scene A / B
        pVoiceUp12, pVoiceUp7, pVoiceDn12, pVoiceDn7, pDuckAtk, pDuckRel,                                     // 1.1.0: four shimmer voices at once, the ducker's times
        pOcc, pOccSide, pOccWidth, pOccLeak,                                                // page 3: the wall (1.7.0)
        pGDist, pAlgo,                                                              // the game Distance; 1.9.0: the algorithm, shared by every console (SkDistance.h)
        kNumParams
    };

    inline const char* const kAlgoNames[3] = { "Hall", "Plate", "Chamber" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("size",    "Size",         0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("decay",   "Decay",        0.2f, 30.0f, 0.01f, 2.5f, 2, "s", 2.5f),
        sk::cont   ("pre",     "Pre-delay",    0.0f, 250.0f, 0.5f, 15.0f, 1, "ms"),
        sk::cont   ("diff",    "Diffusion",    0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("damp",    "Damping",      0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("bass",    "Bass Decay",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("mod",     "Modulation",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("width",   "Width",        0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("mix",     "Mix",          0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("output",  "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("place",   "Place",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("early",   "Early",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("shim",    "Shimmer",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("bloom",   "Bloom",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("freeze",  "Freeze",       false),
        sk::cont   ("duck",    "Duck",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("modrate", "Mod Rate",     0.05f, 3.0f, 0.01f, 0.4f, 2, "Hz"),
        sk::cont   ("lowcut",  "Low Cut",      20.0f, 600.0f, 1.0f, 20.0f, 0, "Hz", 120.0f),
        sk::cont   ("highcut", "High Cut",     1000.0f, 20000.0f, 10.0f, 20000.0f, 0, "Hz", 6000.0f),
        sk::cont   ("gatelen", "Cut Length",   0.0f, 2000.0f, 10.0f, 0.0f, 0, "ms"),
        sk::choice ("shimpitch", "Shimmer Pitch", kPitchNames, 0),
        sk::toggle ("wetonly", "Wet Only",     false),
        sk::cont   ("seed",    "Room Seed",    1.0f, 999.0f, 1.0f, 1.0f, 0, ""),
        sk::toggle ("lfeOn",     "Reverb the LFE", false),
        sk::cont   ("morph",   "Morph A to B", 0.0f, 100.0f, 0.1f, 0.0f, 1, "%"),
        sk::cont   ("travel",  "Travel Time",  0.2f, 30.0f, 0.01f, 3.0f, 2, "s", 3.0f),
        sk::cont   ("door",    "Door Muffle",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("bsize",   "B Size",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("bdecay",  "B Decay",      0.2f, 30.0f, 0.01f, 2.5f, 2, "s", 2.5f),
        sk::cont   ("bpre",    "B Pre-delay",  0.0f, 250.0f, 0.5f, 15.0f, 1, "ms"),
        sk::cont   ("bdamp",   "B Damping",    0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("bbass",   "B Bass Decay", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("bearly",  "B Early",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("bdiff",   "B Diffusion",  0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("bplace",  "B Place",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("voiceup12", "Octave Up Mix",   0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("voiceup7",  "Fifth Up Mix",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("voicedn12", "Octave Down Mix", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("voicedn7",  "Fifth Down Mix",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("duckatk",   "Duck Attack",     0.5f, 300.0f, 0.1f, 6.9444f, 1, "ms", 30.0f),
        sk::cont   ("duckrel",   "Duck Release",    10.0f, 3000.0f, 1.0f, 69.4444f, 0, "ms", 300.0f),
        sk::cont   ("occ",     "Occlusion",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("occside", "Wall Side",    -180.0f, 180.0f, 1.0f, 90.0f, 0, "deg"),
        sk::cont   ("occwidth", "Wall Width",  30.0f, 360.0f, 1.0f, 140.0f, 0, "deg"),
        sk::cont   ("occleak", "Leak",         0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont   ("gdist", "Distance", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("algo", "Algorithm", kAlgoNames, 0),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init",             { } },
            { "Small Room",       { { pSize, 12 }, { pDecay, 0.6f }, { pPre, 4 }, { pDamp, 55 }, { pEarly, 65 }, { pLowCut, 80 }, { pHighCut, 12000 }, { pDiff, 58 }, { pBass, 48 }, { pMod, 16 }, { pModRate, 0.35f } } },
            { "Wooden Hall",      { { pSize, 55 }, { pDecay, 1.9f }, { pDamp, 50 }, { pBass, 55 }, { pLowCut, 60 }, { pHighCut, 10000 }, { pModRate, 0.3 }, { pPre, 22 }, { pDiff, 71 }, { pMod, 20 }, { pEarly, 48 } } },
            { "Big Hall",         { { pSize, 75 }, { pDecay, 3.6f }, { pPre, 28 }, { pDamp, 45 }, { pLowCut, 50 }, { pModRate, 0.25 }, { pDiff, 77 }, { pBass, 45 }, { pMod, 25 }, { pEarly, 40 }, { pWidth, 115 }, { pHighCut, 14000 }, { pPlace, 15 } } },
            { "Cathedral",        { { pSize, 92 }, { pDecay, 8.0f }, { pPre, 40 }, { pDamp, 55 }, { pBass, 62 }, { pMod, 40 }, { pLowCut, 40 }, { pHighCut, 9000 }, { pModRate, 0.2 }, { pDiff, 82 }, { pEarly, 33 }, { pWidth, 115 }, { pPlace, 15 }, { pBloom, 25 } } },
            { "Bright Plate",     { { pSize, 30 }, { pDecay, 1.6f }, { pDamp, 10 }, { pDiff, 95 }, { pEarly, 10 }, { pBass, 40 }, { pLowCut, 150 }, { pModRate, 0.8 }, { pPre, 13.5f }, { pMod, 19 }, { pHighCut, 13500 } } },
            { "Dark Chamber",     { { pSize, 40 }, { pDecay, 2.2f }, { pDamp, 85 }, { pBass, 65 }, { pHighCut, 4200 }, { pPre, 17 }, { pDiff, 67 }, { pMod, 21 }, { pModRate, 0.5f }, { pEarly, 54 }, { pLowCut, 90 } } },
            { "Cave",             { { pSize, 80 }, { pDecay, 6.0f }, { pPre, 55 }, { pDiff, 40 }, { pDamp, 60 }, { pEarly, 80 }, { pMod, 15 }, { pLowCut, 40 }, { pHighCut, 7000 }, { pModRate, 0.15 }, { pBSize, 40 }, { pBDecay, 1.2 }, { pBDamp, 30 }, { pBPre, 5 }, { pTravel, 4 }, { pBass, 54 }, { pWidth, 115 }, { pPlace, 15 }, { pBEarly, 40 }, { pBDiff, 60 }, { pBBass, 50 }, { pBPlace, 20 }, { pDoor, 40 } } },
            { "Stone Tunnel",     { { pSize, 70 }, { pDecay, 4.5f }, { pDiff, 25 }, { pMod, 10 }, { pBass, 35 }, { pEarly, 90 }, { pLowCut, 70 }, { pHighCut, 8000 }, { pBSize, 90 }, { pBDecay, 6 }, { pBDamp, 60 }, { pBEarly, 30 }, { pTravel, 5 }, { pPre, 27.5f }, { pDamp, 48 }, { pModRate, 0.4f }, { pWidth, 115 }, { pPlace, 15 }, { pBDiff, 60 }, { pBBass, 50 }, { pBPre, 10 }, { pBPlace, 20 }, { pDoor, 40 } } },
            { "Metal Tank",       { { pSize, 25 }, { pDecay, 5.0f }, { pDiff, 15 }, { pDamp, 5 }, { pMod, 0 }, { pBass, 25 }, { pEarly, 30 }, { pLowCut, 100 }, { pModRate, 0.1 }, { pBSize, 20 }, { pBDecay, 1 }, { pBDamp, 60 }, { pTravel, 1.5 }, { pPre, 12 }, { pHighCut, 13000 }, { pBEarly, 40 }, { pBDiff, 60 }, { pBBass, 50 }, { pBPre, 10 }, { pBPlace, 20 }, { pDoor, 40 } } },
            { "Shimmer Hall",     { { pSize, 78 }, { pDecay, 7.0f }, { pShim, 45 }, { pMix, 38 }, { pDamp, 35 }, { pMod, 45 }, { pModRate, 0.3 }, { pHighCut, 14000 }, { pPre, 30.5f }, { pDiff, 78 }, { pBass, 54 }, { pEarly, 38 }, { pWidth, 115 }, { pLowCut, 90 }, { pPlace, 15 }, { pShimPitch, 0 } } },
            { "Falling Shimmer",  { { pSize, 78 }, { pDecay, 8.0f }, { pShim, 50 }, { pVoiceUp12, 0 }, { pVoiceDn12, 100 }, { pMix, 38 }, { pMod, 50 }, { pPre, 30.5f }, { pDiff, 78 }, { pDamp, 47 }, { pBass, 48 }, { pModRate, 0.35f }, { pEarly, 38 }, { pWidth, 115 }, { pLowCut, 90 }, { pHighCut, 13500 }, { pPlace, 15 }, { pShimPitch, 2 } } },
            { "Fifth Shimmer",    { { pSize, 70 }, { pDecay, 6.0f }, { pShim, 40 }, { pVoiceUp12, 0 }, { pVoiceUp7, 100 }, { pMix, 35 }, { pPre, 27.5f }, { pDiff, 76 }, { pDamp, 48 }, { pBass, 51 }, { pMod, 33 }, { pModRate, 0.4f }, { pEarly, 42 }, { pWidth, 115 }, { pLowCut, 90 }, { pHighCut, 13000 }, { pPlace, 15 }, { pShimPitch, 0 } } },
            { "Bloom Swell",      { { pSize, 70 }, { pDecay, 5.0f }, { pBloom, 70 }, { pMix, 55 }, { pPre, 0 }, { pLowCut, 120 }, { pModRate, 0.5 }, { pDiff, 76 }, { pDamp, 48 }, { pBass, 48 }, { pMod, 30 }, { pEarly, 42 }, { pWidth, 115 }, { pHighCut, 13500 }, { pPlace, 15 } } },
            { "Gated Burst",      { { pSize, 55 }, { pDecay, 3.0f }, { pGateLen, 250 }, { pMix, 45 }, { pDiff, 90 }, { pPre, 22 }, { pDamp, 49 }, { pBass, 54 }, { pMod, 24 }, { pModRate, 0.45f }, { pEarly, 48 }, { pLowCut, 90 }, { pHighCut, 12500 } } },
            { "Freeze-Ready Pad",       { { pSize, 80 }, { pDecay, 12.0f }, { pMix, 100 }, { pMod, 55 }, { pLowCut, 150 }, { pHighCut, 12000 }, { pPre, 31 }, { pDiff, 79 }, { pDamp, 47 }, { pBass, 48 }, { pModRate, 0.35f }, { pEarly, 38 }, { pWidth, 115 }, { pPlace, 15 }, { pBloom, 25 } } },
            { "Ducked Wash",      { { pSize, 70 }, { pDecay, 5.0f }, { pDuck, 80 }, { pMix, 50 }, { pLowCut, 120 }, { pHighCut, 10000 }, { pPre, 27.5f }, { pDiff, 76 }, { pDamp, 48 }, { pBass, 48 }, { pMod, 30 }, { pModRate, 0.35f }, { pEarly, 42 }, { pWidth, 115 }, { pPlace, 15 }, { pBloom, 25 }, { pDuckAtk, 8 }, { pDuckRel, 280 } } },
            { "Distant Hall",     { { pSize, 72 }, { pDecay, 4.0f }, { pPlace, 75 }, { pMix, 40 }, { pLowCut, 100 }, { pHighCut, 7000 }, { pPre, 28 }, { pDiff, 76 }, { pDamp, 47 }, { pBass, 51 }, { pMod, 27 }, { pModRate, 0.4f }, { pEarly, 41 }, { pWidth, 115 } } },
            { "Underwater",       { { pSize, 50 }, { pDecay, 4.5f }, { pDamp, 92 }, { pMod, 85 }, { pModRate, 0.9f }, { pDiff, 100 }, { pHighCut, 2500 }, { pBSize, 40 }, { pBDecay, 1.5 }, { pBDamp, 30 }, { pBDiff, 60 }, { pTravel, 1.5 }, { pPre, 20.5f }, { pBass, 45 }, { pEarly, 50 }, { pLowCut, 90 }, { pBEarly, 40 }, { pBBass, 50 }, { pBPre, 10 }, { pBPlace, 20 }, { pDoor, 40 } } },
            { "Vast Void",        { { pSize, 100 }, { pDecay, 24.0f }, { pPre, 90 }, { pDamp, 70 }, { pMix, 45 }, { pEarly, 0 }, { pBass, 70 }, { pLowCut, 40 }, { pModRate, 0.1 }, { pBSize, 20 }, { pBDecay, 1 }, { pBDamp, 50 }, { pTravel, 8 }, { pDiff, 85 }, { pMod, 40 }, { pWidth, 115 }, { pHighCut, 13500 }, { pPlace, 15 }, { pBloom, 25 }, { pBEarly, 40 }, { pBDiff, 60 }, { pBBass, 50 }, { pBPre, 10 }, { pBPlace, 20 }, { pDoor, 40 } } },
            { "Whisper Corridor", { { pSize, 35 }, { pDecay, 1.4f }, { pPre, 8 }, { pDiff, 35 }, { pEarly, 75 }, { pLowCut, 250 }, { pMix, 40 }, { pBSize, 80 }, { pBDecay, 4 }, { pBPre, 25 }, { pTravel, 4 }, { pDamp, 51 }, { pBass, 45 }, { pMod, 19 }, { pModRate, 0.3f }, { pHighCut, 14000 }, { pBEarly, 40 }, { pBDiff, 60 }, { pBBass, 50 }, { pBDamp, 45 }, { pBPlace, 20 }, { pDoor, 40 } } },
            { "Haunted Room",     { { pSize, 60 }, { pDecay, 9.0f }, { pShim, 20 }, { pVoiceUp12, 0 }, { pVoiceDn12, 100 }, { pMod, 70 }, { pModRate, 0.15f }, { pDamp, 65 }, { pMix, 45 }, { pBSize, 20 }, { pBDecay, 0.8 }, { pBDamp, 70 }, { pBPlace, 40 }, { pTravel, 6 }, { pPre, 24 }, { pDiff, 73 }, { pBass, 45 }, { pEarly, 46 }, { pWidth, 115 }, { pLowCut, 90 }, { pHighCut, 14000 }, { pBloom, 25 }, { pBEarly, 40 }, { pBDiff, 60 }, { pBBass, 50 }, { pBPre, 10 }, { pDoor, 40 }, { pShimPitch, 0 } } },
            { "Wide Surround",    { { pSize, 70 }, { pDecay, 3.5f }, { pEarly, 70 }, { pWidth, 160 }, { pMix, 40 }, { pLowCut, 60 }, { pSeed, 11 }, { pPre, 27.5f }, { pDiff, 76 }, { pDamp, 48 }, { pBass, 54 }, { pMod, 25 }, { pModRate, 0.45f }, { pHighCut, 12500 }, { pPlace, 15 } } },
            { "Room to Hall",     { { pSize, 14 }, { pDecay, 0.7f }, { pDamp, 55 }, { pEarly, 65 }, { pBSize, 82 }, { pBDecay, 5.5f }, { pBPre, 30 }, { pBDamp, 45 }, { pTravel, 4 }, { pPre, 8 }, { pDiff, 59 }, { pBass, 48 }, { pMod, 17 }, { pModRate, 0.35f }, { pLowCut, 90 }, { pHighCut, 13500 }, { pBEarly, 40 }, { pBDiff, 60 }, { pBBass, 50 }, { pBPlace, 20 }, { pDoor, 40 } } },
            { "Step Outside",     { { pSize, 45 }, { pDecay, 1.6f }, { pDamp, 40 }, { pBSize, 100 }, { pBDecay, 3.0f }, { pBDamp, 70 }, { pBPlace, 55 }, { pBEarly, 5 }, { pBDiff, 40 }, { pTravel, 3 }, { pDoor, 70 }, { pPre, 19 }, { pDiff, 68 }, { pBass, 45 }, { pMod, 19 }, { pModRate, 0.3f }, { pEarly, 52 }, { pLowCut, 90 }, { pHighCut, 14000 }, { pBBass, 50 }, { pBPre, 10 } } },
            { "Through the Door", { { pSize, 30 }, { pDecay, 1.2f }, { pDamp, 35 }, { pEarly, 70 }, { pBSize, 85 }, { pBDecay, 6.0f }, { pBDamp, 65 }, { pBBass, 65 }, { pBPre, 40 }, { pTravel, 2 }, { pDoor, 100 }, { pPre, 13.5f }, { pDiff, 64 }, { pBass, 54 }, { pMod, 18 }, { pModRate, 0.45f }, { pLowCut, 90 }, { pHighCut, 12500 }, { pBEarly, 40 }, { pBDiff, 60 }, { pBPlace, 20 } } },
            { "Cellar Stairs",    { { pSize, 20 }, { pDecay, 0.9f }, { pDamp, 60 }, { pBSize, 75 }, { pBDecay, 7.0f }, { pBDamp, 55 }, { pBDiff, 30 }, { pBEarly, 85 }, { pBBass, 62 }, { pTravel, 6 }, { pDoor, 50 }, { pPre, 10 }, { pDiff, 61 }, { pBass, 54 }, { pMod, 17 }, { pModRate, 0.45f }, { pEarly, 62 }, { pLowCut, 90 }, { pHighCut, 12500 }, { pBPre, 10 }, { pBPlace, 20 } } },
            { "Cave Mouth",       { { pSize, 85 }, { pDecay, 6.0f }, { pDamp, 60 }, { pDiff, 40 }, { pBSize, 40 }, { pBDecay, 1.4f }, { pBDamp, 25 }, { pBPre, 6 }, { pBDiff, 80 }, { pTravel, 5 }, { pDoor, 40 }, { pPre, 33 }, { pBass, 54 }, { pMod, 33 }, { pModRate, 0.45f }, { pEarly, 36 }, { pWidth, 115 }, { pLowCut, 90 }, { pHighCut, 12500 }, { pPlace, 15 }, { pBEarly, 40 }, { pBBass, 50 }, { pBPlace, 20 } } },
            { "Cathedral to Street", { { pSize, 95 }, { pDecay, 9.0f }, { pDamp, 50 }, { pBSize, 30 }, { pBDecay, 1.0f }, { pBDamp, 70 }, { pBPlace, 40 }, { pTravel, 6 }, { pDoor, 60 }, { pPre, 36 }, { pDiff, 83 }, { pBass, 57 }, { pMod, 40 }, { pModRate, 0.5f }, { pEarly, 32 }, { pWidth, 115 }, { pLowCut, 90 }, { pHighCut, 12000 }, { pPlace, 15 }, { pBloom, 25 }, { pBEarly, 40 }, { pBDiff, 60 }, { pBBass, 50 }, { pBPre, 10 } } },
            { "Closet Door",         { { pSize, 10 }, { pDecay, 0.4f }, { pDamp, 70 }, { pBSize, 60 }, { pBDecay, 2.5f }, { pBDamp, 40 }, { pTravel, 2 }, { pDoor, 100 }, { pPre, 6.5f }, { pDiff, 58 }, { pBass, 57 }, { pMod, 16 }, { pModRate, 0.5f }, { pEarly, 66 }, { pLowCut, 90 }, { pHighCut, 12000 }, { pBEarly, 40 }, { pBDiff, 60 }, { pBBass, 50 }, { pBPre, 10 }, { pBPlace, 20 } } },
            { "Into the Sewer",      { { pSize, 40 }, { pDecay, 1.5f }, { pDamp, 45 }, { pBSize, 70 }, { pBDecay, 8.0f }, { pBDamp, 80 }, { pBBass, 70 }, { pBDiff, 90 }, { pTravel, 5 }, { pDoor, 45 }, { pPre, 17 }, { pDiff, 67 }, { pBass, 45 }, { pMod, 19 }, { pModRate, 0.3f }, { pEarly, 54 }, { pLowCut, 90 }, { pHighCut, 14000 }, { pBEarly, 40 }, { pBPre, 10 }, { pBPlace, 20 } } },
            { "Hall to Hallway",     { { pSize, 80 }, { pDecay, 4.0f }, { pDamp, 40 }, { pBSize, 15 }, { pBDecay, 0.8f }, { pBDamp, 55 }, { pBEarly, 80 }, { pTravel, 3 }, { pDoor, 30 }, { pPre, 31 }, { pDiff, 79 }, { pBass, 54 }, { pMod, 27 }, { pModRate, 0.45f }, { pEarly, 38 }, { pWidth, 115 }, { pLowCut, 90 }, { pHighCut, 12500 }, { pPlace, 15 }, { pBDiff, 60 }, { pBBass, 50 }, { pBPre, 10 }, { pBPlace, 20 } } },
            // 1.5.0: presets that use Wet Only, the Room Seed and the LFE
            { "Send Hall (Wet Only)", { { pWetOnly, 1 }, { pMix, 100 }, { pSize, 70 }, { pDecay, 3.5f }, { pPre, 27.5f }, { pDiff, 76 }, { pDamp, 48 }, { pBass, 48 }, { pMod, 25 }, { pModRate, 0.35f }, { pEarly, 42 }, { pWidth, 115 }, { pHighCut, 13500 }, { pPlace, 15 } } },
            { "Another Room (Seed 37)", { { pSeed, 37 }, { pSize, 40 }, { pDecay, 1.4f }, { pEarly, 60 }, { pBSize, 60 }, { pBDecay, 2.5 }, { pTravel, 3 }, { pPre, 17 }, { pDiff, 67 }, { pDamp, 51 }, { pBass, 54 }, { pMod, 19 }, { pModRate, 0.45f }, { pLowCut, 90 }, { pHighCut, 12500 }, { pBEarly, 40 }, { pBDiff, 60 }, { pBBass, 50 }, { pBPre, 10 }, { pBDamp, 45 }, { pBPlace, 20 }, { pDoor, 40 } } },
            { "Surround Rumble Hall", { { pLfe, 1 }, { pSize, 85 }, { pDecay, 5.0f }, { pBass, 70 }, { pWidth, 100 }, { pPre, 33 }, { pDiff, 80 }, { pDamp, 46 }, { pMod, 30 }, { pModRate, 0.3f }, { pEarly, 36 }, { pLowCut, 90 }, { pHighCut, 14000 }, { pPlace, 15 } } },
            { "Choir of Fifths",     { { pSize, 78 }, { pDecay, 7.0f }, { pShim, 60 }, { pVoiceUp12, 70 }, { pVoiceUp7, 60 }, { pVoiceDn12, 40 }, { pVoiceDn7, 40 }, { pMix, 40 }, { pMod, 45 }, { pPre, 30.5f }, { pDiff, 78 }, { pDamp, 47 }, { pBass, 54 }, { pModRate, 0.45f }, { pEarly, 38 }, { pWidth, 115 }, { pLowCut, 90 }, { pHighCut, 12500 }, { pPlace, 15 }, { pShimPitch, 0 } } },
            { "Octave Cloud",        { { pSize, 80 }, { pDecay, 8.0f }, { pShim, 65 }, { pVoiceUp12, 100 }, { pVoiceDn12, 55 }, { pMix, 40 }, { pDamp, 35 }, { pMod, 50 }, { pPre, 31 }, { pDiff, 79 }, { pBass, 48 }, { pModRate, 0.35f }, { pEarly, 38 }, { pWidth, 115 }, { pLowCut, 90 }, { pHighCut, 13500 }, { pPlace, 15 }, { pShimPitch, 0 } } },
            { "Sinking Fifths",      { { pSize, 75 }, { pDecay, 7.0f }, { pShim, 55 }, { pVoiceUp12, 0 }, { pVoiceDn7, 100 }, { pVoiceDn12, 60 }, { pMix, 40 }, { pDamp, 45 }, { pPre, 29 }, { pDiff, 77 }, { pBass, 48 }, { pMod, 36 }, { pModRate, 0.35f }, { pEarly, 40 }, { pWidth, 115 }, { pLowCut, 90 }, { pHighCut, 13500 }, { pPlace, 15 }, { pShimPitch, 2 } } },
            { "Pumping Shimmer",     { { pSize, 78 }, { pDecay, 6.0f }, { pShim, 50 }, { pVoiceUp12, 90 }, { pVoiceUp7, 50 }, { pDuck, 85 }, { pDuckRel, 450 }, { pMix, 50 }, { pPre, 30.5f }, { pDiff, 78 }, { pDamp, 47 }, { pBass, 48 }, { pMod, 33 }, { pModRate, 0.35f }, { pEarly, 38 }, { pWidth, 115 }, { pLowCut, 90 }, { pHighCut, 13500 }, { pPlace, 15 }, { pDuckAtk, 8 }, { pShimPitch, 0 } } },
            // 1.9.0: Plate and Chamber, a louder shimmer, more for music and mixing
            { "Vocal Plate",         { { pAlgo, 1 }, { pSize, 45 }, { pDecay, 1.8f }, { pPre, 25 }, { pDamp, 30 }, { pMix, 22 }, { pLowCut, 200 }, { pHighCut, 12000 }, { pDiff, 90 }, { pBass, 51 }, { pMod, 20 }, { pModRate, 0.4f }, { pEarly, 52 } } },
            { "Snare Plate",         { { pAlgo, 1 }, { pSize, 35 }, { pDecay, 1.2f }, { pPre, 5 }, { pDamp, 25 }, { pMix, 25 }, { pLowCut, 250 }, { pDiff, 90 }, { pBass, 57 }, { pMod, 18 }, { pModRate, 0.5f }, { pEarly, 56 }, { pHighCut, 12000 } } },
            { "Bright Long Plate",   { { pAlgo, 1 }, { pSize, 60 }, { pDecay, 4.0f }, { pPre, 20 }, { pDamp, 15 }, { pMod, 40 }, { pMix, 28 }, { pLowCut, 150 }, { pDiff, 90 }, { pBass, 51 }, { pModRate, 0.4f }, { pEarly, 46 }, { pHighCut, 12000 } } },
            { "Dark Plate",          { { pAlgo, 1 }, { pSize, 50 }, { pDecay, 2.5f }, { pDamp, 70 }, { pMix, 25 }, { pHighCut, 6000 }, { pPre, 6 }, { pDiff, 90 }, { pBass, 51 }, { pMod, 22 }, { pModRate, 0.4f }, { pEarly, 50 }, { pLowCut, 90 } } },
            { "Drum Chamber",        { { pAlgo, 2 }, { pSize, 35 }, { pDecay, 0.9f }, { pEarly, 70 }, { pDamp, 45 }, { pMix, 20 }, { pLowCut, 120 }, { pPre, 15 }, { pDiff, 60 }, { pBass, 48 }, { pMod, 17 }, { pModRate, 0.35f }, { pHighCut, 13500 } } },
            { "Stone Chamber",       { { pAlgo, 2 }, { pSize, 55 }, { pDecay, 2.2f }, { pEarly, 80 }, { pDamp, 30 }, { pDiff, 60 }, { pMix, 30 }, { pPre, 22 }, { pBass, 54 }, { pMod, 21 }, { pModRate, 0.45f }, { pLowCut, 90 }, { pHighCut, 12500 } } },
            { "Voice Booth Chamber", { { pAlgo, 2 }, { pSize, 15 }, { pDecay, 0.4f }, { pEarly, 60 }, { pDamp, 55 }, { pMix, 15 }, { pPre, 8 }, { pDiff, 60 }, { pBass, 45 }, { pMod, 16 }, { pModRate, 0.3f }, { pLowCut, 90 }, { pHighCut, 14000 } } },
            { "Shimmer Plate",       { { pAlgo, 1 }, { pSize, 60 }, { pDecay, 5.0f }, { pShim, 40 }, { pDamp, 25 }, { pMod, 40 }, { pMix, 35 }, { pLowCut, 150 }, { pOutput, -3 }, { pPre, 6 }, { pDiff, 90 }, { pBass, 48 }, { pModRate, 0.35f }, { pEarly, 46 }, { pHighCut, 12000 }, { pShimPitch, 0 } } },
            { "Ethereal Pad",        { { pSize, 85 }, { pDecay, 10.0f }, { pShim, 50 }, { pVoiceUp12, 80 }, { pVoiceUp7, 40 }, { pBloom, 50 }, { pMod, 55 }, { pMix, 45 }, { pLowCut, 200 }, { pPre, 33 }, { pDiff, 80 }, { pDamp, 46 }, { pBass, 57 }, { pModRate, 0.5f }, { pEarly, 36 }, { pWidth, 115 }, { pHighCut, 12000 }, { pPlace, 15 }, { pShimPitch, 0 } } },
            { "Low Shimmer Drone",   { { pSize, 80 }, { pDecay, 9.0f }, { pShim, 45 }, { pVoiceUp12, 0 }, { pVoiceDn12, 90 }, { pVoiceDn7, 30 }, { pDamp, 50 }, { pMix, 40 }, { pOutput, -2 }, { pPre, 31 }, { pDiff, 79 }, { pBass, 54 }, { pMod, 40 }, { pModRate, 0.45f }, { pEarly, 38 }, { pWidth, 115 }, { pLowCut, 90 }, { pHighCut, 12500 }, { pPlace, 15 }, { pBloom, 25 }, { pShimPitch, 2 } } },
            { "Mix: Short Glue",     { { pAlgo, 2 }, { pSize, 25 }, { pDecay, 0.7f }, { pEarly, 50 }, { pMix, 12 }, { pLowCut, 200 }, { pHighCut, 10000 }, { pPre, 12 }, { pDiff, 60 }, { pDamp, 52 }, { pBass, 51 }, { pMod, 17 }, { pModRate, 0.4f } } },
            { "Mix: Dialogue Room",  { { pAlgo, 2 }, { pSize, 30 }, { pDecay, 0.6f }, { pEarly, 65 }, { pDamp, 50 }, { pMix, 14 }, { pLowCut, 180 }, { pHighCut, 9000 }, { pPre, 13.5f }, { pDiff, 60 }, { pBass, 48 }, { pMod, 16 }, { pModRate, 0.35f } } },
            { "Mix: Ducked Vocal Hall", { { pSize, 65 }, { pDecay, 2.6f }, { pPre, 40 }, { pDuck, 70 }, { pMix, 25 }, { pLowCut, 220 }, { pDiff, 74 }, { pDamp, 48 }, { pBass, 51 }, { pMod, 22 }, { pModRate, 0.4f }, { pEarly, 44 }, { pWidth, 115 }, { pHighCut, 13000 }, { pDuckAtk, 8 }, { pDuckRel, 280 } } },
            { "Mix: Ambient Send",   { { pSize, 75 }, { pDecay, 4.5f }, { pMix, 100 }, { pWetOnly, 1 }, { pLowCut, 250 }, { pHighCut, 9000 }, { pMod, 40 }, { pPre, 29 }, { pDiff, 77 }, { pDamp, 47 }, { pBass, 45 }, { pModRate, 0.3f }, { pEarly, 40 }, { pWidth, 115 }, { pPlace, 15 } } },
            // 1.12: presets that use Freeze, the Scene A / B Morph, the ducker's attack, the occlusion wall and the game Distance
            { "Frozen Pad Hall",     { { pFreeze, 1 }, { pSize, 80 }, { pDecay, 8 }, { pShim, 30 }, { pBloom, 40 }, { pMix, 60 }, { pLowCut, 200 }, { pHighCut, 9000 }, { pPre, 31 }, { pDiff, 79 }, { pDamp, 47 }, { pBass, 51 }, { pMod, 39 }, { pModRate, 0.4f }, { pEarly, 38 }, { pWidth, 115 }, { pPlace, 15 }, { pShimPitch, 0 } } },
            { "Two Rooms, Morphing", { { pSize, 40 }, { pDecay, 1.2f }, { pMorph, 50 }, { pBSize, 85 }, { pBDecay, 5 }, { pBPre, 30 }, { pBDamp, 55 }, { pBEarly, 30 }, { pMix, 30 }, { pDoor, 40 }, { pPre, 17 }, { pDiff, 67 }, { pDamp, 51 }, { pBass, 51 }, { pMod, 18 }, { pModRate, 0.4f }, { pEarly, 54 }, { pLowCut, 90 }, { pHighCut, 13000 }, { pBDiff, 60 }, { pBBass, 50 }, { pBPlace, 20 }, { pTravel, 3 } } },
            { "Ducked, Slow Attack", { { pSize, 65 }, { pDecay, 3 }, { pDuck, 75 }, { pDuckAtk, 40 }, { pDuckRel, 600 }, { pMix, 28 }, { pLowCut, 200 }, { pPre, 26 }, { pDiff, 74 }, { pDamp, 48 }, { pBass, 51 }, { pMod, 24 }, { pModRate, 0.4f }, { pEarly, 44 }, { pWidth, 115 }, { pHighCut, 13000 } } },
            { "Behind A Wall, Far",  { { pSize, 55 }, { pDecay, 2.2f }, { pOcc, 65 }, { pOccSide, 90 }, { pOccWidth, 160 }, { pOccLeak, 20 }, { pGDist, 60 }, { pMix, 30 }, { pPre, 22 }, { pDiff, 71 }, { pDamp, 49 }, { pBass, 54 }, { pMod, 21 }, { pModRate, 0.45f }, { pEarly, 48 }, { pLowCut, 90 }, { pHighCut, 12500 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        if (i == pAlgo) return "The kind of reverb. Hall: long lines, a slow, smooth build and early reflections (the sound of 1.8 and before). Plate: short lines, dense from the first moment, bright, no early reflections (a metal plate). Chamber: lines in between, a quick build and strong early reflections (a small hard room).";
        if (i == pGDist) return "How far the sound is from the listener, the same on every console: 0 is untouched, 20 is 2 m, 40 is 4 m, 60 is 8 m, 80 is 16 m, 100 is 32 m. Farther is quieter (-2.5 dB a doubling), duller (air takes the top) and has a little more room and echo; a change glides over about half a second.";
        switch (i)
        {
            case pSize:     return "The size of the room: scales every delay inside it, and the reflections. Moving it while sound plays bends the tail (a morph).";
            case pDecay:    return "How long the tail takes to fall by 60 dB in the middle of the spectrum, in seconds. Bass Decay and Damping set the lows and highs from this.";
            case pPre:      return "A gap between the dry sound and the start of the reverb.";
            case pDiff:     return "How smeared the start of the tail is. Low: you hear separate echoes (a hard, metallic room). High: a smooth wash.";
            case pDamp:     return "How much faster the highs die than the mids: the walls' softness. 0 keeps a bright tail, 100 is a dark, quick-fading top.";
            case pBass:     return "How long the lows last compared with the mids: 50 is the same, lower tightens the bass tail, higher lets it boom.";
            case pMod:      return "How much the delays wobble (a chorus-like movement that keeps the tail from ringing).";
            case pWidth:    return "Narrows or widens the tail: 0 is mono, 100 is natural, 200 is extra wide. On a surround track it applies to each left / right pair.";
            case pMix:      return "Dry to reverb. At the middle both are at full level.";
            case pOutput:   return "Output level.";
            case pPlace:    return "Moves the sound away from you: the dry sound gets quieter, the early reflections fade, the reverb comes later and duller. A way to put one voice far and another near with the same room.";
            case pEarly:    return "The level of the first reflections off the walls, spread round the speakers. They tell the ear the shape of the room.";
            case pShim:     return "The overall level of the Shimmer: pitch-shifted copies of the tail, heard directly and fed back into the reverb so it climbs (or falls) in pitch as it fades. The four voice faders beside it (octave up, fifth up, octave down, fifth down) set the mix of each; a voice at 0 is silent.";
            case pBloom:    return "The tail swells in: the reverb fades up after a sound starts instead of at once. High values take a second or more to open.";
            case pFreeze:   return "Holds the tail where it is, forever, and stops new sound from entering: a pad made from whatever was playing.";
            case pDuck:     return "The ducker: turns the reverb down while the dry sound is playing, so the tail blooms in the gaps. This is how far it ducks; Duck Attack and Duck Release on page 2 set how fast.";
            case pModRate:  return "How fast the delays wobble.";
            case pLowCut:   return "Takes the lows out of the reverb only, so it does not muddy the bass.";
            case pHighCut:  return "Takes the highs out of the reverb only.";
            case pGateLen:  return "A gated reverb: the tail is cut this many milliseconds after the sound stops. 0 turns it off. (Not on the window since 1.1.0, which has a ducker instead; old sessions and presets still use it.)";
            case pShimPitch: return "Not used since 1.9.0 (the four voice faders set the intervals); kept so old sessions load.";
            case pVoiceUp12: return "Shimmer voice: the tail an octave higher (+12 semitones), at its own level (0 is silent). All four voices play together; the Shimmer dial is their overall level, and together they are kept from adding up to a runaway.";
            case pVoiceUp7:  return "Shimmer voice: the tail a fifth higher (+7 semitones), at its own level.";
            case pVoiceDn12: return "Shimmer voice: the tail an octave lower (-12 semitones), at its own level.";
            case pVoiceDn7:  return "Shimmer voice: the tail a fifth lower (-7 semitones), at its own level.";
            case pDuckAtk:   return "How fast the ducker turns the reverb down when the dry sound starts.";
            case pDuckRel:   return "How fast the reverb comes back after the dry sound stops (long: a slow pump).";
            case pWetOnly:  return "Mutes the dry sound, for using Vault on a bus or a send.";
            case pSeed:     return "The room: the lengths of the delays and where the reflections come from. Another number is another room, the same number the same room every time.";
            case pLfe:      return "Also send the LFE into the reverb. Off passes it dry.";
            case pMorph:    return "Moves from room A (the main controls) to room B (the B dials on the GAME page). A game can drive this as the player walks from one room to the next. It travels at the Travel Time, so a jump does not click.";
            case pTravel:   return "How long Morph takes to go all the way from A to B.";
            case pDoor:     return "A door in between: while the morph is part-way the reverb is muffled and a little quieter, as if heard through a door. 0 is no door.";
            case pBSize:    return "Room B: the size.";
            case pBDecay:   return "Room B: the decay time.";
            case pBPre:     return "Room B: the pre-delay.";
            case pBDamp:    return "Room B: the damping.";
            case pBBass:    return "Room B: the bass decay.";
            case pBEarly:   return "Room B: the level of the first reflections.";
            case pBDiff:    return "Room B: the diffusion.";
            case pBPlace:   return "Room B: the distance (a far room).";
            case pOcc:      return "A wall between the source and the speakers on one side, as in Vane: how much it blocks. The speakers behind the wall go dull and quieter, the reverb with them. A game can drive this one value as a door shuts or a wall comes between.";
            case pOccSide:  return "Which side the wall is on, as an angle from the front (0 front, 90 right, 180 behind, -90 left). The speakers round this angle are the ones it covers.";
            case pOccWidth: return "How much of the room the wall covers, in degrees round the listener (360: every speaker, a closed door).";
            case pOccLeak:  return "How much of the sound still gets through the wall unmuffled (a thin wall, a crack under the door).";
            default: return "";
        }
    }
    // The preset menu's groups, one letter per preset above, in order: '-' at the top (Init), M Music, P Post and mix, G Game and design
    // (SkPresetMenu.h). Add a letter when a preset is added: a string of the wrong length leaves the menu flat.
    inline const char* presetGroups() { return "-PPMPMMGGGMMMMMMMPGGGGPGGGGGGGGGPGPMMGM" "MMMMPPPMMMPPPP" "GMPG"; }
}
