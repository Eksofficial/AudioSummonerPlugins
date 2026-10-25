#pragma once

// Haunt parameter table and presets.

#include "SkParams.h"

namespace hnt
{
    enum ParamIndex
    {
        pSpace, pSize, pDecay, pDarkness, pUnrest,
        pEchoes, pEchoTime, pDrift, pEchoFb,
        pWhispers, pWhisperDelay,
        pPresence, pPresenceSpeed, pApproach,
        pDrips, pSrcDist, pSrcAngle, pDirect, pRoom, pCeiling,
        pReverse, pWail, pPresPitch,
        kNumParams
    };

    inline const char* const kSpaces[] = { "Crypt", "Cathedral", "Cave", "Flooded Tunnel", "Catacombs", "Abyss" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("space", "Space", kSpaces, 0),
        sk::cont ("size",          "Room Size",       50.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("decay",         "Decay",          200.0f, 20000.0f, 10.0f, 1500.0f, 0, "ms", 2500.0f),
        sk::cont ("darkness",      "Darkness",         0.0f, 100.0f, 1.0f,  40.0f, 0, "%"),
        sk::cont ("unrest",        "Unrest",           0.0f, 100.0f, 1.0f,  35.0f, 0, "%"),
        sk::cont ("echoes",        "Echoes",           0.0f, 100.0f, 1.0f,  35.0f, 0, "%"),
        sk::cont ("echoTime",      "Echo Time",        0.15f,  2.5f, 0.01f,  0.9f, 2, "s", 0.8f),
        sk::cont ("drift",         "Drift",            0.0f, 100.0f, 1.0f,  45.0f, 0, "%"),
        sk::cont ("echoFb",        "Echo Feedback",    0.0f,  90.0f, 1.0f,  40.0f, 0, "%"),
        sk::cont ("whispers",      "Whispers",         0.0f, 100.0f, 1.0f,  25.0f, 0, "%"),
        sk::cont ("whisperDelay",  "Whisper Delay",    0.1f,   4.0f, 0.01f,  1.2f, 2, "s", 1.0f),
        sk::cont ("presence",      "Presence",         0.0f, 100.0f, 1.0f,  35.0f, 0, "%"),
        sk::cont ("presenceSpeed", "Presence Speed",   0.0f, 100.0f, 1.0f,  25.0f, 0, "%"),
        sk::cont ("approach",      "Approach",         0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("drips",         "Drips",            0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("srcDist",       "Source Distance",  0.5f,  30.0f, 0.1f,   4.0f, 1, "m", 5.0f),
        sk::cont ("srcAngle",      "Source Angle",  -180.0f, 180.0f, 1.0f,   0.0f, 0, "deg"),
        sk::cont ("direct",        "Direct",           0.0f, 100.0f, 1.0f,  70.0f, 0, "%"),
        sk::cont ("room",          "Room",             0.0f, 100.0f, 1.0f,  70.0f, 0, "%"),
        sk::cont ("ceiling",       "Ceiling",        -12.0f,   0.0f, 0.1f,  -1.0f, 1, "dB"),
        sk::cont ("reverse",       "Reverse Ghosts",   0.0f, 100.0f, 1.0f,  30.0f, 0, "%"),
        sk::cont ("wail",          "Wail",             0.0f, 100.0f, 1.0f,  20.0f, 0, "%"),
        sk::cont ("presPitch",     "Presence Pitch", -24.0f,   0.0f, 0.5f, -12.0f, 1, "st"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Crypt Door",          { { pSpace, 0 }, { pSize, 90 }, { pDecay, 1450 }, { pEchoes, 20 }, { pWhispers, 30 }, { pPresence, 30 }, { pSrcDist, 3 }, { pDrips, 60 } } },
            { "Cathedral of Ash",    { { pSpace, 1 }, { pSize, 130 }, { pDecay, 7200 }, { pDarkness, 30 }, { pUnrest, 25 }, { pEchoes, 30 }, { pEchoTime, 1.6f },
                                       { pDrift, 30 }, { pWhispers, 20 }, { pWhisperDelay, 2.2f }, { pPresence, 25 }, { pSrcDist, 12 }, { pRoom, 80 } } },
            { "Something in the Cave", { { pSpace, 2 }, { pDecay, 3400 }, { pReverse, 45 }, { pEchoes, 45 }, { pEchoTime, 1.1f }, { pDrift, 55 }, { pWhispers, 25 }, { pPresence, 70 },
                                       { pPresenceSpeed, 30 }, { pApproach, 75 }, { pDrips, 140 }, { pSrcDist, 6 } } },
            { "Flooded Tunnel",      { { pSpace, 3 }, { pDecay, 2800 }, { pEchoes, 40 }, { pEchoTime, 0.55f }, { pDrift, 40 }, { pEchoFb, 55 }, { pWhispers, 15 }, { pPresence, 30 },
                                       { pDrips, 160 }, { pSrcDist, 5 }, { pSrcAngle, -40 } } },
            { "Catacomb Voices",     { { pSpace, 4 }, { pDecay, 2300 }, { pWail, 35 }, { pEchoes, 55 }, { pEchoTime, 0.7f }, { pDrift, 70 }, { pEchoFb, 50 }, { pWhispers, 70 }, { pWhisperDelay, 0.8f },
                                       { pPresence, 40 }, { pApproach, 60 }, { pSrcDist, 3 } } },
            { "The Abyss Answers",   { { pSpace, 5 }, { pDecay, 15400 }, { pReverse, 60 }, { pWail, 40 }, { pPresPitch, -19 }, { pDarkness, 60 }, { pUnrest, 70 }, { pEchoes, 60 }, { pEchoTime, 2.2f }, { pDrift, 85 },
                                       { pEchoFb, 65 }, { pWhispers, 35 }, { pWhisperDelay, 3.0f }, { pPresence, 55 }, { pPresenceSpeed, 15 }, { pRoom, 85 } } },
            { "Whispering Walls",    { { pSpace, 0 }, { pSize, 70 }, { pDecay, 1350 }, { pWail, 0 }, { pEchoes, 10 }, { pWhispers, 95 }, { pWhisperDelay, 0.45f }, { pPresence, 20 }, { pSrcDist, 1.5f } } },
            { "It Circles You",      { { pSpace, 2 }, { pSize, 80 }, { pDecay, 3200 }, { pEchoes, 20 }, { pWhispers, 20 }, { pPresence, 100 }, { pPresenceSpeed, 70 }, { pApproach, 90 },
                                       { pUnrest, 55 } } },
            { "Haunted Chapel",      { { pSpace, 1 }, { pSize, 70 }, { pDecay, 4000 }, { pWail, 45 }, { pEchoes, 35 }, { pEchoTime, 1.3f }, { pDrift, 60 }, { pWhispers, 40 },
                                       { pPresence, 45 }, { pSrcDist, 8 }, { pSrcAngle, 25 } } },
            { "Behind the Wall",     { { pSpace, 4 }, { pSize, 60 }, { pDecay, 2000 }, { pDarkness, 75 }, { pEchoes, 25 }, { pWhispers, 50 }, { pPresence, 35 }, { pSrcDist, 9 },
                                       { pSrcAngle, 170 }, { pDirect, 45 } } },
            { "Restless Dead",       { { pSpace, 0 }, { pDecay, 1500 }, { pReverse, 70 }, { pWail, 50 }, { pUnrest, 100 }, { pEchoes, 70 }, { pEchoTime, 0.6f }, { pDrift, 100 }, { pEchoFb, 70 }, { pWhispers, 60 },
                                       { pWhisperDelay, 1.5f }, { pPresence, 60 }, { pPresenceSpeed, 50 } } },
        };
        return p;
    }
}
