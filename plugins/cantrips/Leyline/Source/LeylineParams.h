#pragma once

// Leyline parameter table, presets and help.

#include "SkParams.h"

namespace lyl
{
    enum ParamIndex
    {
        pLevel, pStrength, pRange, pSpeed,
        pOutput, pCeiling,
        // left alone by presets (kKeepFirst .. kKeepLast)
        pLook, pOriginal,
        kNumParams
    };

    inline const char* const kLookNames[] = { "150 ms", "300 ms", "600 ms" };
    constexpr double kLookSeconds[3] = { 0.15, 0.30, 0.60 };
    constexpr int kMaxLookIndex = 2;

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("level",    "Level",        -40.0f, -6.0f, 0.5f, -20.0f, 1, "LUFS"),
        sk::cont   ("strength", "Strength",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("range",    "Range",        0.0f, 24.0f, 0.5f, 12.0f, 1, "dB"),
        sk::cont   ("speed",    "Speed",        0.0f, 100.0f, 1.0f, 75.0f, 0, "%"),
        sk::cont   ("output",   "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("look",     "Look-ahead",   kLookNames, 1),
        sk::toggle ("original", "Hear Original", false),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Leyline",             {} },
            { "Game Dialogue -24", { { pLevel, -24 }, { pCeiling, -1 }, { pRange, 15 }, { pSpeed, 65 }, { pStrength, 100 } } },
            { "Streaming -16",     { { pLevel, -16 }, { pCeiling, -1 }, { pRange, 12 }, { pSpeed, 55 }, { pStrength, 100 } } },
            { "Broadcast -23",     { { pLevel, -23 }, { pCeiling, -2 }, { pRange, 10 }, { pSpeed, 40 }, { pStrength, 100 } } },
            { "Gentle",            { { pStrength, 60 }, { pRange, 8 }, { pSpeed, 25 }, { pLevel, -20 } } },
            { "Tight Lines",       { { pRange, 18 }, { pSpeed, 80 }, { pLevel, -18 }, { pStrength, 100 }, { pCeiling, -1.5f } } },
            { "Rescue Quiet Take", { { pLevel, -22 }, { pRange, 24 }, { pSpeed, 35 }, { pStrength, 100 }, { pCeiling, -1.5f } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pLevel: return "The loudness every voice is brought to, in LUFS (how loud it reads on a loudness meter, speech only). Games and film dialogue sit around -24, streaming around -16. A mono file reads 3 dB lower than the same voice from two speakers, so set it 3 dB higher for mono files.";
            case pStrength: return "How much of the way to Level it goes. 100% brings every voice to Level, usually within 1 dB; 50% closes half the gap and keeps some of the difference between takes.";
            case pRange: return "The most it will turn anything up or down. Keeps a whisper or a shout from being dragged all the way, and stops a noise-only take being lifted. When it holds a take away from Level, the line at the bottom says so.";
            case pSpeed: return "How closely it follows the voice. Slow holds one level across a whole phrase and moves between phrases; fast also follows individual words.";
            case pOutput: return "Output level, after the leveling.";
            case pCeiling: return "Maximum output level (look-ahead limiter), so a lifted take cannot clip.";
            case pLook: return "How far ahead it listens. Longer is steadier and sets the level before a phrase starts; shorter delays the sound less. Your DAW compensates the delay.";
            case pOriginal: return "Plays the voice as it came in (same delay), to compare with the leveled sound.";
            default: return "";
        }
    }
}
