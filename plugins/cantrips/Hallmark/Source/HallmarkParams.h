#pragma once

// Hallmark parameter table, presets and help.

#include "SkParams.h"

namespace hlm
{
    enum ParamIndex
    {
        pMix, pPush,
        // left alone by presets (kKeepFirst .. kKeepLast)
        pCeiling, pMinPsr, pOriginal, pAuto,
        kNumParams
    };

    // The studio's standard (see docs/CANTRIPS.md): render peak, and the two loudness floors.
    constexpr double kMinOverMix = 3.0;     // never quieter than the mix target + 3 LU
    constexpr double kAbsFloor   = -16.0;   // ... and never quieter than -16 Momentary Max

    inline const char* const kAutoNames[4] = { "Off", "3 s", "6 s", "12 s" };
    inline constexpr double kAutoSecs[4] = { 0.0, 3.0, 6.0, 12.0 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("mix",      "Mix Target",   -30.0f, -6.0f, 0.5f, -12.0f, 1, "MM"),
        sk::cont   ("push",     "Push",         0.0f, 9.0f, 0.5f, 0.0f, 1, "LU"),
        sk::cont   ("ceiling",  "Peak",         -6.0f, -0.1f, 0.1f, -1.0f, 1, "dBFS"),
        sk::cont   ("minpsr",   "Squash Alarm", 3.0f, 12.0f, 0.5f, 6.0f, 1, "LU"),
        sk::toggle ("original", "Hear Original", false),
        sk::choice ("auto",     "Auto Export",  kAutoNames, 2),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Hallmark",           {} },
            { "Mix -9 (loud)",      { { pMix, -9 }, { pPush, 0 } } },
            { "Mix -12",            { { pMix, -12 }, { pPush, 0 } } },
            { "Mix -15",            { { pMix, -15 }, { pPush, 0 } } },
            { "Mix -18",            { { pMix, -18 }, { pPush, 0 } } },
            { "Mix -21 (quiet)",    { { pMix, -21 }, { pPush, 0 } } },
            { "Mix -12, Push 3",    { { pMix, -12 }, { pPush, 3 } } },
            { "Mix -21, Push 6",    { { pMix, -21 }, { pPush, 6 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pMix: return "How loud this sound is meant to be in the game mix, as its Momentary Max (MM) from the loudness targets table. The render is never quieter than this +3 LU, and never quieter than -16 MM.";
            case pPush: return "Extra loudness above that minimum, for sounds that can take it. Everything above the minimum is your call by ear: stop where it starts to sound squashed or distorted. The Squash Alarm tells you if the peak-to-loudness ratio gets too small.";
            case pCeiling: return "The peak the export must not pass (sample peak). The standard is -1 dBFS: it leaves headroom. A limiter holds it, and a sound that is already inside it is only turned up to it, never limited.";
            case pMinPsr: return "Warns SQUASHED when the peak to Momentary Max ratio (PSR) falls under this. The standard asks for 8 LU, with 2 LU of give.";
            case pAuto: return "Auto Export: no measuring. The sound is held back for this long (reported as latency, which a render compensates) while the plugin listens to it ahead of its own output, and the gain is set from everything heard so far: a sound shorter than this is known whole before its first sample leaves, so every file in a render is set by itself. Longer sounds settle as they play. It starts afresh when the transport starts, or after two seconds of silence. Off: the manual MEASURE passes, with no delay. While you mix, turn it Off, or leave it on and let the host compensate.";
            case pOriginal: return "Plays the sound as it came in (same delay), to compare with the exported sound.";
            default: return "";
        }
    }
}
