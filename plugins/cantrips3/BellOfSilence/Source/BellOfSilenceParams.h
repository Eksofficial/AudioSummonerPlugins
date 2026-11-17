#pragma once

// Bell of Silence parameter table and presets.

#include "SkParams.h"

namespace bos
{
    enum ParamIndex
    {
        pHush, pWearer, pRadius, pMuffle, pAbsorb,
        pSilence, pClose,
        pBell, pToll,
        pOutput, pCeiling,
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("hush",    "Hush",      0.0f, 100.0f, 1.0f, 85.0f, 0, "%"),
        sk::cont   ("wearer",  "Wearer",    0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("radius",  "Radius",    0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont   ("muffle",  "Muffle",    0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("absorb",  "Absorb",    20.0f, 400.0f, 1.0f, 120.0f, 0, "ms", 120.0f),
        sk::toggle ("silence", "Silence",   false),
        sk::cont   ("close",   "Close Time", 0.05f, 6.0f, 0.01f, 1.2f, 2, "s", 1.0f),
        sk::cont   ("bell",    "Bell",      0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("toll",    "Toll",      90.0f, 700.0f, 1.0f, 196.0f, 0, "Hz", 250.0f),
        sk::cont   ("output",  "Output",    -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling", "Ceiling",   -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Bell of Silence",     { } },
            { "Soft Footfalls",      { { pHush, 70 }, { pWearer, 75 }, { pRadius, 60 }, { pMuffle, 45 }, { pAbsorb, 140 }, { pBell, 25 } } },
            { "Thief in the Hall",   { { pHush, 95 }, { pWearer, 90 }, { pRadius, 75 }, { pMuffle, 25 }, { pAbsorb, 200 }, { pBell, 30 } } },
            { "Chain and Cloth",     { { pHush, 85 }, { pWearer, 80 }, { pRadius, 25 }, { pMuffle, 20 }, { pAbsorb, 90 }, { pBell, 20 } } },
            { "Armour Hushed",       { { pHush, 90 }, { pWearer, 85 }, { pRadius, 40 }, { pMuffle, 50 }, { pAbsorb, 160 }, { pBell, 25 } } },
            { "Held Breath",         { { pHush, 100 }, { pWearer, 100 }, { pRadius, 80 }, { pMuffle, 10 }, { pAbsorb, 260 }, { pBell, 15 } } },
            { "The Bell Is Rung",    { { pSilence, 1 }, { pHush, 100 }, { pClose, 0.6f }, { pBell, 80 }, { pMuffle, 55 } } },
            { "A Slow Hush",         { { pSilence, 1 }, { pHush, 90 }, { pClose, 4.0f }, { pBell, 45 }, { pMuffle, 70 }, { pToll, 147 } } },
            { "Gone Dead",           { { pSilence, 1 }, { pHush, 100 }, { pClose, 0.15f }, { pBell, 60 }, { pMuffle, 0 }, { pRadius, 100 } } },
            { "Felt and Wool",       { { pHush, 80 }, { pWearer, 60 }, { pRadius, 90 }, { pMuffle, 90 }, { pAbsorb, 220 }, { pBell, 10 } } },
            { "Sleeping Cathedral",  { { pSilence, 1 }, { pHush, 85 }, { pClose, 2.5f }, { pMuffle, 80 }, { pBell, 55 }, { pToll, 110 } } },
            { "Midnight Sneak",      { { pHush, 100 }, { pWearer, 95 }, { pRadius, 85 }, { pMuffle, 35 }, { pAbsorb, 240 }, { pBell, 10 } } },
            { "Silent Rooftops",     { { pHush, 90 }, { pWearer, 70 }, { pRadius, 50 }, { pMuffle, 60 }, { pAbsorb, 180 }, { pBell, 20 } } },
            { "Monastery Vow",       { { pSilence, 1 }, { pHush, 95 }, { pClose, 3.0f }, { pBell, 70 }, { pMuffle, 75 }, { pToll, 98 } } },
            { "Snowfall",            { { pHush, 75 }, { pWearer, 55 }, { pRadius, 95 }, { pMuffle, 85 }, { pAbsorb, 280 }, { pBell, 5 } } },
            { "Struck Dumb",         { { pSilence, 1 }, { pHush, 100 }, { pClose, 0.08f }, { pBell, 90 }, { pMuffle, 20 }, { pToll, 330 }, { pRadius, 100 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pHush: return "How deep the silence is. At 100 % what the Bell swallows is gone; lower leaves a trace of it.";
            case pWearer: return "How readily the Bell notices the wearer's own noise: footsteps, clinks, cloth and anything else that comes in sharply. Low: only the hardest hits. High: even soft knocks. At 0 the Bell leaves the sound alone (unless Silence is on). Long notes and steady sound pass through.";
            case pRadius: return "How wide the silence reaches. Low: only the sharp highs go, above about 3 kHz (cloth, buckles, steel). High: the thuds under them too. At 100 % the whole sound.";
            case pMuffle: return "What is left of the swallowed sound: 0 is dead air, higher leaves a dull, felted remnant of it, as if heard through a wall of wool.";
            case pAbsorb: return "How long the silence holds after a sharp sound, so its body and ring are swallowed with it.";
            case pSilence: return "Ring the Bell: the silence closes over everything, not only the sharp sounds, with a toll. Switch it off and it opens again, with a softer one. Automate it for a scene.";
            case pClose: return "How long the silence takes to close and to open.";
            case pBell: return "How loud the muffled toll is when the silence closes and opens. 0 is a silent bell.";
            case pToll: return "The pitch of the bell.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
