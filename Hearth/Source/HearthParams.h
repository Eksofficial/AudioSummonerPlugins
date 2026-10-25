#pragma once

// Hearth parameter table and presets.

#include "SkParams.h"

namespace hth
{
    enum ParamIndex
    {
        pSetting, pCrowd, pDayNight, pMurmur, pChatter, pBabble,
        pFire, pCups, pSteps, pWildlife,
        pYouX, pYouY, pRoom,
        pLearn, pGate,
        pLevel, pDry, pCeiling,
        kNumParams
    };

    enum Command { cmdForget = 0 };

    inline const char* const kSettings[] = { "Tavern", "Village", "Camp" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("setting", "Setting", kSettings, 0),
        sk::cont ("crowd",    "Crowd Size",     0.0f,  40.0f, 1.0f,  14.0f, 0, ""),
        sk::cont ("dayNight", "Day / Night",    0.0f, 100.0f, 1.0f,  70.0f, 0, "%"),
        sk::cont ("murmur",   "Voices",         0.0f, 100.0f, 1.0f,  70.0f, 0, "%"),
        sk::cont ("chatter",  "Liveliness",     0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("babble",   "Murmur Bed",     0.0f, 100.0f, 1.0f,  30.0f, 0, "%"),
        sk::cont ("fire",     "Fire",           0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("cups",     "Cups & Clatter", 0.0f, 100.0f, 1.0f,  40.0f, 0, "%"),
        sk::cont ("steps",    "Footsteps",      0.0f, 100.0f, 1.0f,  35.0f, 0, "%"),
        sk::cont ("wildlife", "Wildlife",       0.0f, 100.0f, 1.0f,  40.0f, 0, "%"),
        sk::cont ("youX",     "You (Across)",  -1.0f,   1.0f, 0.01f,  0.0f, 2, ""),
        sk::cont ("youY",     "You (Along)",   -1.0f,   1.0f, 0.01f, -0.3f, 2, ""),
        sk::cont ("room",     "Room",           0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::toggle ("learn",  "Learn Voices",   true),
        sk::cont ("gate",     "Voice Gate",   -70.0f, -20.0f, 1.0f, -45.0f, 0, "dB"),
        sk::cont ("level",    "Level",        -24.0f,  12.0f, 0.1f,   0.0f, 1, "dB"),
        sk::cont ("dry",      "Dry",            0.0f, 100.0f, 1.0f,   0.0f, 0, "%"),
        sk::cont ("ceiling",  "Ceiling",      -12.0f,   0.0f, 0.1f,  -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Quiet Inn, Afternoon", { { pSetting, 0 }, { pCrowd, 6 }, { pDayNight, 30 }, { pChatter, 30 }, { pBabble, 15 }, { pFire, 35 }, { pCups, 25 },
                                        { pSteps, 25 }, { pWildlife, 30 } } },
            { "Packed Tavern Night",  { { pSetting, 0 }, { pCrowd, 36 }, { pDayNight, 85 }, { pMurmur, 80 }, { pChatter, 85 }, { pBabble, 60 }, { pFire, 55 },
                                        { pCups, 80 }, { pSteps, 50 }, { pWildlife, 10 }, { pRoom, 60 } } },
            { "By the Hearth",        { { pSetting, 0 }, { pCrowd, 12 }, { pDayNight, 75 }, { pFire, 85 }, { pCups, 35 }, { pYouX, 0.6f }, { pYouY, 0.15f } } },
            { "Market Morning",       { { pSetting, 1 }, { pCrowd, 30 }, { pDayNight, 15 }, { pMurmur, 75 }, { pChatter, 70 }, { pBabble, 40 }, { pFire, 25 },
                                        { pCups, 30 }, { pSteps, 80 }, { pWildlife, 60 } } },
            { "Village at Dusk",      { { pSetting, 1 }, { pCrowd, 10 }, { pDayNight, 60 }, { pChatter, 35 }, { pFire, 40 }, { pCups, 15 }, { pSteps, 35 },
                                        { pWildlife, 70 } } },
            { "Sleeping Village",     { { pSetting, 1 }, { pCrowd, 3 }, { pDayNight, 95 }, { pChatter, 15 }, { pBabble, 0 }, { pFire, 20 }, { pCups, 0 }, { pSteps, 10 },
                                        { pWildlife, 90 } } },
            { "Campfire Tales",       { { pSetting, 2 }, { pCrowd, 8 }, { pDayNight, 85 }, { pChatter, 40 }, { pBabble, 10 }, { pFire, 75 }, { pCups, 20 }, { pSteps, 15 },
                                        { pWildlife, 70 }, { pYouY, -0.1f } } },
            { "War Camp",             { { pSetting, 2 }, { pCrowd, 30 }, { pDayNight, 70 }, { pMurmur, 75 }, { pChatter, 65 }, { pBabble, 50 }, { pFire, 60 },
                                        { pCups, 45 }, { pSteps, 70 }, { pWildlife, 30 } } },
            { "Lonely Camp",          { { pSetting, 2 }, { pCrowd, 0 }, { pDayNight, 90 }, { pFire, 65 }, { pSteps, 0 }, { pWildlife, 85 }, { pCups, 0 } } },
            { "Bard's Corner",        { { pSetting, 0 }, { pCrowd, 18 }, { pDayNight, 80 }, { pMurmur, 55 }, { pChatter, 40 }, { pBabble, 30 }, { pFire, 45 }, { pCups, 50 },
                                        { pDry, 70 }, { pYouX, -0.2f }, { pYouY, 0.3f } } },
        };
        return p;
    }
}
