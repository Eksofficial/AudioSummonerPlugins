#pragma once

// Sporedom parameter table, presets and help.

#include "SkParams.h"

namespace spdm
{
    enum ParamIndex
    {
        pMix, pGrowth, pSeason, pPause, pFolk, pLean, pGuard,
        pOutput, pCeiling,
        kNumParams
    };
    enum Command { cmdCalm = 0 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("mix",     "Mix",           0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("growth",  "Growth",        25.0f, 400.0f, 5.0f, 100.0f, 0, "%", 100.0f),
        sk::cont   ("season",  "Season Length", 1.0f, 30.0f, 0.5f, 8.0f, 1, "min", 8.0f),
        sk::toggle ("pause",   "Pause Village", false),
        sk::cont   ("folk",    "Folk",          0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("lean",    "Mood Lean",     -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("guard",   "Level Guard",   true),
        sk::cont   ("output",  "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling", "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Sporedom",        {} },
            { "Cosy Hollow",     { { pLean, 60 }, { pMix, 55 }, { pFolk, 30 } } },
            { "Gloomy Marsh",    { { pLean, -70 }, { pMix, 65 }, { pFolk, 15 } } },
            { "Quick Village",   { { pGrowth, 400 }, { pSeason, 2 } } },
            { "Slow Burn",       { { pGrowth, 25 }, { pSeason, 20 }, { pMix, 50 } } },
            { "Busy Market",     { { pMix, 75 }, { pFolk, 60 }, { pLean, 30 } } },
            { "Folk Choir",      { { pFolk, 80 }, { pMix, 50 } } },
            { "Just A Hint",     { { pMix, 30 }, { pFolk, 0 } } },
            { "Long Winters",    { { pSeason, 14 }, { pLean, -20 }, { pMix, 70 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pMix: return "How much of the village's sound is in the mix. The village starts as nothing and slowly adds to your sound as it grows. At 100% your own sound is muted and you hear only what the village adds.";
            case pGrowth: return "How fast the village grows while audio plays. 100% builds the whole village in about an hour of audio. It never grows in silence.";
            case pSeason: return "How long one season lasts, in minutes of playing audio. A year is four seasons: spring is bright, summer dry, autumn warm and wide, winter dark and long-tailed.";
            case pPause: return "Freezes the village: no growth, no new season, no change of mood, so the sound stops changing. The folk keep strolling about.";
            case pFolk: return "How loud the villagers themselves are: farmers play slow grains of your sound, builders tap away. They only play when the village is busy.";
            case pLean: return "Pushes the village toward cosy (wide and bright) or gloomy (narrow, dark and gritty).";
            case pGuard: return "Keeps the village's changes to your sound within a few dB of its loudness.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
