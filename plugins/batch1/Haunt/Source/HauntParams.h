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
        // 1.3: the weather (Weathercaller's engine, folded in), a bed that hides the reverb's seams
        pWeather, pWeatherWind, pWeatherRain, pWeatherThunder,
        kNumParams
    };

    enum Command { cmdStrike = 0 };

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
        sk::cont ("drips",         "Drips",            0.0f, 200.0f, 1.0f,   0.0f, 0, "%"),
        sk::cont ("srcDist",       "Source Distance",  0.5f,  30.0f, 0.1f,   4.0f, 1, "m", 5.0f),
        sk::cont ("srcAngle",      "Source Angle",  -180.0f, 180.0f, 1.0f,   0.0f, 0, "deg"),
        sk::cont ("direct",        "Direct",           0.0f, 100.0f, 1.0f,  70.0f, 0, "%"),
        sk::cont ("room",          "Room",             0.0f, 100.0f, 1.0f,  70.0f, 0, "%"),
        sk::cont ("ceiling",       "Ceiling",        -12.0f,   0.0f, 0.1f,  -1.0f, 1, "dB"),
        sk::cont ("reverse",       "Reverse Ghosts",   0.0f, 100.0f, 1.0f,  30.0f, 0, "%"),
        sk::cont ("wail",          "Wail",             0.0f, 100.0f, 1.0f,  20.0f, 0, "%"),
        sk::cont ("presPitch",     "Presence Pitch", -24.0f,   0.0f, 0.5f, -12.0f, 1, "st"),
        sk::cont ("weather",       "Weather",          0.0f, 100.0f, 1.0f,   0.0f, 0, "%"),
        sk::cont ("weatherWind",   "Wind",             0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("weatherRain",   "Rain",             0.0f, 100.0f, 1.0f,  30.0f, 0, "%"),
        sk::cont ("weatherThunder", "Thunder",         0.0f, 100.0f, 1.0f,  15.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Crypt Door",          { { pSpace, 0 }, { pSize, 90 }, { pDecay, 1450 }, { pEchoes, 20 }, { pWhispers, 30 }, { pPresence, 30 }, { pSrcDist, 3 } } },
            { "Cathedral of Ash",    { { pSpace, 1 }, { pSize, 130 }, { pDecay, 7200 }, { pDarkness, 30 }, { pUnrest, 25 }, { pEchoes, 30 }, { pEchoTime, 1.6f },
                                       { pDrift, 30 }, { pWhispers, 20 }, { pWhisperDelay, 2.2f }, { pPresence, 25 }, { pSrcDist, 12 }, { pRoom, 80 } } },
            { "Something in the Cave", { { pSpace, 2 }, { pDecay, 3400 }, { pReverse, 45 }, { pEchoes, 45 }, { pEchoTime, 1.1f }, { pDrift, 55 }, { pWhispers, 25 }, { pPresence, 70 },
                                       { pPresenceSpeed, 30 }, { pApproach, 75 }, { pSrcDist, 6 } } },
            { "Flooded Tunnel",      { { pSpace, 3 }, { pDecay, 2800 }, { pEchoes, 40 }, { pEchoTime, 0.55f }, { pDrift, 40 }, { pEchoFb, 55 }, { pWhispers, 15 }, { pPresence, 30 },
                                       { pSrcDist, 5 }, { pSrcAngle, -40 } } },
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
            { "Banshee's Lament", { { pSpace, 2 }, { pDecay, 4200 }, { pDarkness, 35 }, { pUnrest, 50 }, { pEchoes, 25 }, { pWhispers, 15 }, { pPresence, 20 }, { pWail, 90 }, { pReverse, 20 }, { pSrcDist, 6 } } },
            { "Backwards Prayer", { { pSpace, 1 }, { pSize, 110 }, { pDecay, 6500 }, { pEchoes, 20 }, { pWhispers, 25 }, { pPresence, 15 }, { pReverse, 95 }, { pWail, 15 }, { pSrcDist, 10 }, { pRoom, 100 }, { pDirect, 85 } } },
            { "Drowned Choir", { { pSpace, 3 }, { pDecay, 3600 }, { pDarkness, 55 }, { pUnrest, 60 }, { pEchoes, 45 }, { pEchoTime, 0.6f }, { pDrift, 60 }, { pWhispers, 20 }, { pPresence, 30 }, { pWail, 70 }, { pPresPitch, -12 } } },
            { "Ossuary", { { pSpace, 4 }, { pSize, 80 }, { pDecay, 2100 }, { pDarkness, 60 }, { pEchoes, 40 }, { pEchoTime, 0.5f }, { pDrift, 50 }, { pWhispers, 85 }, { pWhisperDelay, 0.6f }, { pPresence, 35 }, { pReverse, 35 }, { pSrcDist, 3 } } },
            { "Poltergeist", { { pSpace, 0 }, { pSize, 95 }, { pDecay, 1600 }, { pUnrest, 100 }, { pEchoes, 55 }, { pEchoTime, 0.35f }, { pDrift, 90 }, { pEchoFb, 60 }, { pWhispers, 40 }, { pPresence, 80 }, { pPresenceSpeed, 90 }, { pApproach, 100 }, { pReverse, 50 } } },
            { "Voice From the Well", { { pSpace, 3 }, { pSize, 70 }, { pDecay, 2600 }, { pDarkness, 70 }, { pEchoes, 60 }, { pEchoTime, 0.25f }, { pEchoFb, 70 }, { pDrift, 20 }, { pWhispers, 10 }, { pPresence, 15 }, { pSrcDist, 18 }, { pSrcAngle, 180 }, { pDirect, 60 }, { pRoom, 90 } } },
            { "Empty Cathedral Night", { { pSpace, 1 }, { pSize, 150 }, { pDecay, 9500 }, { pDarkness, 40 }, { pUnrest, 20 }, { pEchoes, 25 }, { pEchoTime, 1.9f }, { pDrift, 20 }, { pWhispers, 10 }, { pPresence, 15 }, { pReverse, 15 }, { pWail, 10 }, { pSrcDist, 8 }, { pRoom, 100 }, { pDirect, 80 } } },
            { "The Thing Behind You", { { pSpace, 0 }, { pSize, 75 }, { pDecay, 1400 }, { pDarkness, 55 }, { pEchoes, 10 }, { pWhispers, 50 }, { pWhisperDelay, 0.4f }, { pPresence, 100 }, { pPresenceSpeed, 10 }, { pApproach, 100 }, { pPresPitch, -19 }, { pSrcDist, 2 } } },
            { "Endless Descent", { { pSpace, 5 }, { pSize, 180 }, { pDecay, 18000 }, { pDarkness, 75 }, { pUnrest, 80 }, { pEchoes, 55 }, { pEchoTime, 2.4f }, { pDrift, 95 }, { pEchoFb, 70 }, { pWhispers, 30 }, { pWhisperDelay, 3.5f }, { pPresence, 60 }, { pReverse, 70 }, { pWail, 35 }, { pPresPitch, -24 }, { pRoom, 90 } } },
            { "Haunted Nursery", { { pSpace, 0 }, { pSize, 60 }, { pDecay, 1200 }, { pDarkness, 20 }, { pUnrest, 45 }, { pEchoes, 30 }, { pEchoTime, 0.45f }, { pDrift, 70 }, { pWhispers, 60 }, { pWhisperDelay, 0.9f }, { pPresence, 25 }, { pReverse, 40 }, { pWail, 50 }, { pPresPitch, -5 }, { pSrcDist, 4 } } },
            { "Storm Over the Crypt", { { pSpace, 0 }, { pDecay, 1800 }, { pEchoes, 20 }, { pWhispers, 10 }, { pPresence, 25 }, { pWeather, 55 }, { pWeatherWind, 70 }, { pWeatherRain, 55 }, { pWeatherThunder, 40 } } },
            { "Wind in the Abyss",    { { pSpace, 5 }, { pDecay, 12000 }, { pDarkness, 55 }, { pWhispers, 10 }, { pWeather, 45 }, { pWeatherWind, 90 }, { pWeatherRain, 0 }, { pWeatherThunder, 0 } } },
            { "Rain on the Cathedral", { { pSpace, 1 }, { pDecay, 4200 }, { pEchoes, 20 }, { pWhispers, 10 }, { pWeather, 40 }, { pWeatherWind, 20 }, { pWeatherRain, 85 }, { pWeatherThunder, 15 } } },
        };
        return p;
    }

    // One line of help per parameter (hover tooltips).
    inline const char* help (int p)
    {
        switch (p)
        {
            case pSpace: return "The kind of place: crypt, cathedral, cave, flooded tunnel, catacombs or abyss.";
            case pSize: return "Scales the place: reflection spacing and pre-delay.";
            case pDecay: return "Length of the reverb tail, in milliseconds.";
            case pDarkness: return "Dulls the room: fewer highs, more low weight.";
            case pUnrest: return "Makes the tail drift and breathe, and the echoes waver.";
            case pEchoes: return "Level of the four echoes answering from the walls.";
            case pEchoTime: return "Base time before the echoes answer; each wall uses a different multiple.";
            case pDrift: return "How far each echo is re-pitched away from the original.";
            case pEchoFb: return "How much the echoes feed each other, drifting further each time.";
            case pWhispers: return "Level of a soft whispered copy of your sound, behind you.";
            case pWhisperDelay: return "How long after your sound the whispers come.";
            case pPresence: return "Level of the dark, pitched-down shadow of your sound that circles you.";
            case pPresenceSpeed: return "How fast the presence moves around you.";
            case pApproach: return "How close the presence dares to come.";
            case pDrips: return "How often water drips somewhere in the dark.";
            case pSrcDist: return "How far your sound is. Closer is louder and drier.";
            case pSrcAngle: return "Where your sound is around you (0 = in front).";
            case pDirect: return "Level of your placed sound.";
            case pRoom: return "Level of everything the place adds: reverb, echoes, whispers, presence, ghosts, drips.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pReverse: return "Your phrases come back backwards, swelling out of the dark.";
            case pWail: return "A wavering \"oooo\" an octave above your sound, high above the room.";
            case pWeather: return "An optional bed of weather (wind, rain, far thunder) under everything: it sits in the same place as the reverb and covers its seams. 0 is off.";
            case pWeatherWind: return "How much wind is in the weather bed.";
            case pWeatherRain: return "How much rain is in the weather bed.";
            case pWeatherThunder: return "How much far-off thunder is in the weather bed (the STRIKE button calls one).";
            case pPresPitch: return "How far below your sound the presence sings.";
            default: return "";
        }
    }
}
