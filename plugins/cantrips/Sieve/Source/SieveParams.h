#pragma once

// Sieve parameter table, presets and help.

#include "SkParams.h"

namespace siv
{
    enum ParamIndex
    {
        pClean, pPunch, pPresence, pHeat,
        pMonoBelow, pNarrow, pMaxCut, pSens, pSpeed,
        pMatch, pListen,
        pOutput, pCeiling,
        pDelta,
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("clean",    "Clean",        0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont   ("punch",    "Punch",        0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("presence", "Presence",     0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("heat",     "Heat",         0.0f, 100.0f, 1.0f, 0.0f,  0, "%"),
        sk::cont   ("monoBelow","Mono Below",   0.0f, 200.0f, 1.0f, 90.0f, 0, "Hz"),
        sk::cont   ("narrow",   "Narrow",       0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("maxCut",   "Max Cut",      3.0f, 18.0f, 0.5f, 6.0f, 1, "dB"),
        sk::cont   ("sens",     "Sensitivity",  0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("speed",    "Speed",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("match",    "Match Loudness", true),
        sk::toggle ("listen",   "Hear Removed", false),
        sk::cont   ("output",   "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::toggle ("delta",    "Delta Solo",   false),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Sieve",           {} },
            { "Light Polish",    { { pClean, 30 }, { pPunch, 15 }, { pPresence, 20 }, { pMaxCut, 4 }, { pNarrow, 10 } } },
            { "Unmuddy Bass",    { { pClean, 75 }, { pPunch, 25 }, { pPresence, 10 }, { pMonoBelow, 130 }, { pNarrow, 45 }, { pMaxCut, 8 } } },
            { "Tame Harshness",  { { pClean, 75 }, { pPunch, 10 }, { pPresence, 20 }, { pSens, 72 }, { pMaxCut, 9 } } },
            { "Vocal Forward",   { { pClean, 60 }, { pPunch, 20 }, { pPresence, 65 }, { pMonoBelow, 110 }, { pNarrow, 15 }, { pSens, 60 } } },
            { "Drum Punch",      { { pClean, 45 }, { pPunch, 85 }, { pPresence, 30 }, { pSpeed, 75 }, { pMonoBelow, 100 } } },
            { "Smaller, Closer", { { pClean, 70 }, { pPunch, 40 }, { pPresence, 50 }, { pMonoBelow, 160 }, { pNarrow, 70 }, { pMaxCut, 8 } } },
            { "Tight Mix Bus",   { { pClean, 40 }, { pPunch, 30 }, { pPresence, 25 }, { pMonoBelow, 110 }, { pNarrow, 25 }, { pSpeed, 35 }, { pMaxCut, 4.5f } } },
            { "Heat Wave",       { { pClean, 85 }, { pPunch, 55 }, { pPresence, 40 }, { pHeat, 70 }, { pMaxCut, 12 }, { pSens, 65 } } },
            { "Extreme Debris",  { { pClean, 100 }, { pPunch, 100 }, { pPresence, 60 }, { pHeat, 100 }, { pMaxCut, 18 }, { pSens, 85 }, { pNarrow, 60 } } },
            { "Show Me The Mud", { { pClean, 85 }, { pListen, 1 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pClean: return "How much mud and harshness is taken out. It looks at 24 bands and thousands of narrow spots, and only moves what stands out from its surroundings.";
            case pPunch: return "Sharper attacks: each band is lifted when it suddenly gets louder and eased as it dies away.";
            case pPresence: return "Lifts the 1-4 kHz region, more the more it has cleaned, so the sound comes forward without getting louder overall.";
            case pHeat: return "Takes what was removed, saturates it and adds it back as clean harmonics (between 150 Hz and 7 kHz). Turn it up for a thick, aggressive version of the cleanup.";
            case pMonoBelow: return "Everything below this pitch is made mono, which tightens the low end and leaves room at the sides. 0 is off.";
            case pNarrow: return "Narrows the stereo width of the muddy low-mids, so the sound takes less room in the mix.";
            case pMaxCut: return "The most any one band or spot can be turned down. Low values stay natural; high values are for effect (try them with Heat).";
            case pSens: return "How easily it decides something is a problem. Low values touch only obvious bumps and spikes.";
            case pSpeed: return "How fast it reacts. Slow is smooth and transparent; fast follows every change.";
            case pMatch: return "Keeps the loudness the same as the input (weighted like the ear), so a better sound is not just a louder one.";
            case pListen: return "Plays only what is being taken out. The best way to tune Clean and Sensitivity.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pDelta: return "Plays only what the plugin is changing: the processed sound minus the original, lined up in time. Whatever it leaves alone is silent. A way to hear exactly what it does.";
            default: return "";
        }
    }
}
