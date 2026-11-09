#pragma once

// Corruption parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace cor
{
    enum ParamIndex
    {
        pCorruption,                                   // 0..100: clean to cursed, through five stages
        pWither, pWhisper, pRot, pHunger, pVoid,       // how hard each stage hits when the dial reaches it
        pBleed,                                        // how much of the clean sound stays at full corruption
        pOutput, pCeiling,
        pDelta,                                        // hear only what the plugin changes
        kNumParams
    };

    enum Command { cmdPlay = 0, cmdArm = 1, cmdStop = 2 };

    inline constexpr int kStages = 5;
    inline const char* const kStageNames[kStages + 1] = { "Clean", "Wither", "Whisper", "Rot", "Hunger", "Void" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("corruption", "Corruption", 0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont ("wither",     "Wither",     0.0f, 100.0f, 1.0f, 85.0f, 0, "%"),
        sk::cont ("whisper",    "Whisper",    0.0f, 100.0f, 1.0f, 85.0f, 0, "%"),
        sk::cont ("rot",        "Rot",        0.0f, 100.0f, 1.0f, 85.0f, 0, "%"),
        sk::cont ("hunger",     "Hunger",     0.0f, 100.0f, 1.0f, 85.0f, 0, "%"),
        sk::cont ("void",       "Void",       0.0f, 100.0f, 1.0f, 85.0f, 0, "%"),
        sk::cont ("bleed",      "Clean Bleed",0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("output",     "Output",    -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling",    "Ceiling",   -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::toggle ("delta",    "Delta Solo", false),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Cursed Relic",        {} },
            { "First Whisper",       { { pCorruption, 40 }, { pWhisper, 100 }, { pWither, 35 }, { pRot, 30 }, { pBleed, 55 } } },
            { "Dying Light",         { { pCorruption, 20 }, { pWither, 100 }, { pBleed, 40 } } },
            { "Rotting Shrine",      { { pCorruption, 60 }, { pRot, 100 }, { pWhisper, 60 }, { pWither, 70 }, { pBleed, 30 } } },
            { "The Hunger Below",    { { pCorruption, 78 }, { pHunger, 100 }, { pVoid, 55 }, { pBleed, 22 } } },
            { "Void Choir",          { { pCorruption, 100 }, { pVoid, 100 }, { pWhisper, 95 }, { pBleed, 12 } } },
            { "Plague Bell",         { { pCorruption, 55 }, { pRot, 100 }, { pWither, 80 }, { pHunger, 40 }, { pBleed, 45 } } },
            { "Eclipse",             { { pCorruption, 92 }, { pBleed, 15 } } },
            { "Whisper Network",     { { pCorruption, 36 }, { pWhisper, 100 }, { pRot, 20 }, { pBleed, 60 } } },
            { "Hollow King",         { { pCorruption, 82 }, { pHunger, 100 }, { pWither, 85 }, { pVoid, 30 }, { pBleed, 30 } } },
            { "Slow Decay",          { { pCorruption, 48 }, { pWither, 100 }, { pRot, 100 }, { pWhisper, 25 }, { pHunger, 20 } } },
            { "Total Corruption",    { { pCorruption, 100 }, { pWither, 100 }, { pWhisper, 100 }, { pRot, 100 }, { pHunger, 100 }, { pVoid, 100 }, { pBleed, 0 } } },
            { "Barely Touched",      { { pCorruption, 14 }, { pWhisper, 100 }, { pBleed, 70 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pCorruption: return "Clean to cursed. The dial passes five stages in order: Wither, Whisper, Rot, Hunger, Void. Drag the eclipse, or the ring.";
            case pWither:     return "Stage 1: the sound ages: tape wow, a sagging pitch, the highs dying.";
            case pWhisper:    return "Stage 2: a ghost voice made of your sound's own spectrum, whispered in breath, wide around you.";
            case pRot:        return "Stage 3: it crumbles: bit and sample decay, dropouts, a crackle that only comes with sound.";
            case pHunger:     return "Stage 4: something vast answers from below: your sound dragged two octaves down into a many-throated, growling, breathing voice, in a black room, while the clean sound turns dull and far.";
            case pVoid:       return "Stage 5: the sound is eaten: the eclipse gates it, it swells backwards, and a huge cavern swallows the rest.";
            case pBleed:      return "How much of your clean sound is left at full corruption (it is always the sound, never silence).";
            case pOutput:     return "Output level.";
            case pCeiling:    return "Maximum output level (look-ahead limiter).";
            case pDelta:      return "Plays only what the plugin is changing: the corrupted sound minus the original, lined up in time. Whatever it leaves alone is silent.";
            default:          return "";
        }
    }
}
