// GENERATED from Warband.jsfx by wb_genparams.py - parameter table and presets
#pragma once

namespace wb
{
    enum ParamIndex
    {
        pSize, pDistance, pDepth, pPitch, pTiming, pTone, pWobble, pWidth, pGrit, pReverb, pDecay, pEcho, pEchoTime, pLevel, pDry, pCeiling, pMass, pVoiceSize, pChant, pChantLock, pChantGroups, pDeep, pSwarm, pSwarmDepth, pSquash, pSmear, pGiants, pOctUp, pForest, pAir, pEchoFb, pShape, pMurmur, pMurmurLen, kNumParams
    };

    // kind: 0 = continuous, 1 = on/off, 2 = choice (see kShapeNames)
    struct ParamInfo { const char* id; const char* name; float lo, hi, step, def; int decimals; const char* unit; int kind; };

    inline const ParamInfo kParams[kNumParams] =
    {
        { "size", "Army Size", 1.0f, 128.0f, 1.0f, 24.0f, 0, "", 0 },
        { "distance", "Distance", 0.0f, 200.0f, 1.0f, 30.0f, 0, "m", 0 },
        { "depth", "Depth of Ranks", 0.0f, 120.0f, 1.0f, 45.0f, 0, "m", 0 },
        { "pitch", "Pitch Spread", 0.0f, 120.0f, 1.0f, 40.0f, 0, "cents", 0 },
        { "timing", "Timing Spread", 0.0f, 1500.0f, 1.0f, 90.0f, 0, "ms", 0 },
        { "tone", "Tone Variation", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%", 0 },
        { "wobble", "Wobble", 0.0f, 50.0f, 0.5f, 15.0f, 1, "cents", 0 },
        { "width", "Width", 0.0f, 100.0f, 1.0f, 85.0f, 0, "%", 0 },
        { "grit", "Grit", 0.0f, 100.0f, 1.0f, 15.0f, 0, "%", 0 },
        { "reverb", "Reverb", 0.0f, 100.0f, 1.0f, 20.0f, 0, "%", 0 },
        { "decay", "Reverb Decay", 0.3f, 6.0f, 0.1f, 1.0f, 1, "s", 0 },
        { "echo", "Echo", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%", 0 },
        { "echoTime", "Echo Time", 100.0f, 500.0f, 1.0f, 280.0f, 0, "ms", 0 },
        { "level", "Army Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB", 0 },
        { "dry", "Dry", 0.0f, 100.0f, 1.0f, 10.0f, 0, "%", 0 },
        { "ceiling", "Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB", 0 },
        { "mass", "Mass", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%", 0 },
        { "voiceSize", "Voice Size", -12.0f, 12.0f, 0.5f, 0.0f, 1, "st", 0 },
        { "chant", "Chant Timing", 0.0f, 1.0f, 1.0f, 0.0f, 0, "", 1 },
        { "chantLock", "Chant Lock", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%", 0 },
        { "chantGroups", "Chant Groups", 1.0f, 6.0f, 1.0f, 3.0f, 0, "", 0 },
        { "deep", "Deep Voices", 0.0f, 100.0f, 1.0f, 25.0f, 0, "%", 0 },
        { "swarm", "Swarm", 0.0f, 120.0f, 1.0f, 0.0f, 0, "%", 0 },
        { "swarmDepth", "Swarm Depth", 1.0f, 15.0f, 0.5f, 6.0f, 1, "ms", 0 },
        { "squash", "Crowd Squash", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%", 0 },
        { "smear", "Smear", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%", 0 },
        { "giants", "Giants", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%", 0 },
        { "octUp", "Octave Up", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%", 0 },
        { "forest", "Forest Density", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%", 0 },
        { "air", "Air Damping", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%", 0 },
        { "echoFb", "Echo Feedback", 0.0f, 80.0f, 1.0f, 35.0f, 0, "%", 0 },
        { "shape", "Timing Shape", 0.0f, 5.0f, 1.0f, 0.0f, 0, "", 2 },
        { "murmur", "Murmur", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%", 0 },
        { "murmurLen", "Murmur Length", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%", 0 },
    };

    inline const char* const kShapeNames[6] = { "Even", "Stragglers", "Ranks", "Sweep", "Waves", "Scatter" };

    struct Preset { const char* name; float v[kNumParams]; };

    // Picking a preset sets everything except Ceiling.
    inline const Preset kPresets[] =
    {
        { "Init", { 24.0f, 30.0f, 45.0f, 40.0f, 90.0f, 70.0f, 15.0f, 85.0f, 15.0f, 20.0f, 1.0f, 0.0f, 280.0f, 0.0f, 10.0f, -1.0f, 0.0f, 0.0f, 0.0f, 70.0f, 3.0f, 25.0f, 0.0f, 6.0f, 0.0f, 0.0f, 0.0f, 0.0f, 40.0f, 60.0f, 35.0f, 0.0f, 0.0f, 50.0f } },
        { "Skirmish Band", { 12.0f, 12.0f, 15.0f, 30.0f, 60.0f, 70.0f, 15.0f, 85.0f, 15.0f, 15.0f, 0.8f, 0.0f, 280.0f, 0.0f, 25.0f, -1.0f, 0.0f, 0.0f, 0.0f, 70.0f, 3.0f, 15.0f, 0.0f, 6.0f, 0.0f, 0.0f, 0.0f, 0.0f, 20.0f, 60.0f, 35.0f, 0.0f, 0.0f, 50.0f } },
        { "War Party", { 32.0f, 35.0f, 50.0f, 40.0f, 240.0f, 70.0f, 15.0f, 85.0f, 15.0f, 28.0f, 1.4f, 15.0f, 320.0f, 0.0f, 12.0f, -1.0f, 0.0f, 0.0f, 0.0f, 70.0f, 3.0f, 25.0f, 0.0f, 6.0f, 0.0f, 0.0f, 0.0f, 0.0f, 25.0f, 65.0f, 35.0f, 1.0f, 0.0f, 50.0f } },
        { "Horizon Battle Line", { 64.0f, 120.0f, 90.0f, 55.0f, 450.0f, 70.0f, 15.0f, 85.0f, 15.0f, 40.0f, 2.2f, 30.0f, 380.0f, 0.0f, 4.0f, -1.0f, 20.0f, 0.0f, 0.0f, 70.0f, 3.0f, 30.0f, 0.0f, 6.0f, 25.0f, 0.0f, 0.0f, 0.0f, 20.0f, 80.0f, 35.0f, 2.0f, 25.0f, 50.0f } },
        { "Forest March", { 48.0f, 55.0f, 70.0f, 40.0f, 380.0f, 70.0f, 20.0f, 85.0f, 15.0f, 45.0f, 2.6f, 25.0f, 220.0f, 0.0f, 8.0f, -1.0f, 15.0f, 0.0f, 0.0f, 70.0f, 3.0f, 30.0f, 0.0f, 6.0f, 0.0f, 0.0f, 0.0f, 0.0f, 85.0f, 75.0f, 40.0f, 5.0f, 20.0f, 50.0f } },
        { "Chanting Host", { 64.0f, 40.0f, 60.0f, 25.0f, 120.0f, 70.0f, 10.0f, 85.0f, 15.0f, 30.0f, 1.6f, 20.0f, 280.0f, 0.0f, 5.0f, -1.0f, 30.0f, 0.0f, 1.0f, 85.0f, 3.0f, 40.0f, 0.0f, 6.0f, 35.0f, 10.0f, 0.0f, 0.0f, 30.0f, 60.0f, 35.0f, 0.0f, 0.0f, 50.0f } },
        { "War Cry Charge", { 96.0f, 25.0f, 80.0f, 70.0f, 300.0f, 85.0f, 25.0f, 85.0f, 55.0f, 25.0f, 1.2f, 12.0f, 280.0f, 0.0f, 5.0f, -1.0f, 35.0f, 0.0f, 0.0f, 70.0f, 3.0f, 30.0f, 35.0f, 6.0f, 40.0f, 0.0f, 0.0f, 0.0f, 25.0f, 60.0f, 35.0f, 3.0f, 0.0f, 50.0f } },
        { "Thousand Strong", { 128.0f, 60.0f, 110.0f, 80.0f, 650.0f, 70.0f, 15.0f, 85.0f, 30.0f, 50.0f, 3.2f, 35.0f, 420.0f, -3.0f, 0.0f, -1.0f, 80.0f, -3.0f, 0.0f, 70.0f, 3.0f, 45.0f, 70.0f, 6.0f, 55.0f, 30.0f, 25.0f, 15.0f, 35.0f, 70.0f, 35.0f, 2.0f, 45.0f, 65.0f } },
        { "Giants of the Mountain", { 48.0f, 80.0f, 100.0f, 40.0f, 90.0f, 70.0f, 15.0f, 85.0f, 35.0f, 45.0f, 3.8f, 40.0f, 460.0f, 0.0f, 3.0f, -1.0f, 50.0f, -6.0f, 0.0f, 70.0f, 3.0f, 55.0f, 0.0f, 6.0f, 40.0f, 25.0f, 70.0f, 0.0f, 15.0f, 85.0f, 50.0f, 0.0f, 0.0f, 50.0f } },
        { "Ghost Army", { 40.0f, 160.0f, 120.0f, 60.0f, 800.0f, 85.0f, 30.0f, 85.0f, 0.0f, 70.0f, 4.5f, 40.0f, 480.0f, 0.0f, 0.0f, -1.0f, 40.0f, 0.0f, 0.0f, 70.0f, 3.0f, 25.0f, 60.0f, 6.0f, 0.0f, 55.0f, 0.0f, 40.0f, 50.0f, 90.0f, 35.0f, 5.0f, 60.0f, 80.0f } },
        { "Valley Echoes", { 56.0f, 100.0f, 80.0f, 40.0f, 500.0f, 70.0f, 15.0f, 85.0f, 15.0f, 50.0f, 3.0f, 70.0f, 500.0f, 0.0f, 6.0f, -1.0f, 30.0f, 0.0f, 0.0f, 70.0f, 3.0f, 25.0f, 0.0f, 6.0f, 30.0f, 0.0f, 0.0f, 0.0f, 10.0f, 55.0f, 55.0f, 4.0f, 0.0f, 50.0f } },
    };

    inline constexpr int kNumPresets = (int) (sizeof (kPresets) / sizeof (kPresets[0]));
}
