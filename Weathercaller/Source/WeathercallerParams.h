#pragma once

// Weathercaller parameter table and presets.

#include "SkParams.h"

namespace wth
{
    enum ParamIndex
    {
        pSource, pWind, pGust, pGustDir, pHowl, pWidth,
        pRain, pDrop,
        pThunder, pStormDist, pStormBearing, pTrueDelay,
        pShelter, pSpace, pDry, pLevel, pCeiling,
        pRainType,
        kNumParams
    };

    enum Command { cmdStrike = 0 };

    inline const char* const kRainTypes[] = { "Classic", "Soft Patter", "Downpour", "Puddles", "Drizzle" };
    inline const char* const kShelters[] = { "Open Field", "Forest", "Tent", "Cave Mouth", "Deep Cave", "Stone Hall" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("source",       "Synth / Input",     0.0f, 100.0f, 1.0f,   0.0f, 0, "%"),
        sk::cont ("wind",         "Wind",              0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("gust",         "Gustiness",         0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("gustDir",      "Gust Direction", -180.0f, 180.0f, 1.0f, -60.0f, 0, "deg"),
        sk::cont ("howl",         "Howl",              0.0f, 100.0f, 1.0f,  25.0f, 0, "%"),
        sk::cont ("width",        "Width",             0.0f, 100.0f, 1.0f,  90.0f, 0, "%"),
        sk::cont ("rain",         "Rain",              0.0f, 100.0f, 1.0f,  40.0f, 0, "%"),
        sk::cont ("drop",         "Drop Size",         0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("thunder",      "Thunder",           0.0f, 100.0f, 1.0f,  30.0f, 0, "%"),
        sk::cont ("stormDist",    "Storm Distance",    0.2f,  20.0f, 0.1f,   4.0f, 1, "km", 3.0f),
        sk::cont ("stormBearing", "Storm Bearing",  -180.0f, 180.0f, 1.0f,  40.0f, 0, "deg"),
        sk::toggle ("trueDelay",  "Speed of Sound",    true),
        sk::choice ("shelter",    "Shelter", kShelters, 0),
        sk::cont ("space",        "Shelter Reverb",    0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("dry",          "Dry",               0.0f, 100.0f, 1.0f,   0.0f, 0, "%"),
        sk::cont ("level",        "Level",           -24.0f,  12.0f, 0.1f,   0.0f, 1, "dB"),
        sk::cont ("ceiling",      "Ceiling",         -12.0f,   0.0f, 0.1f,  -1.0f, 1, "dB"),
        sk::choice ("rainType",   "Rain Type", kRainTypes, 0),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Gentle Rain",        { { pRainType, 1 }, { pWind, 15 }, { pGust, 20 }, { pHowl, 0 }, { pRain, 35 }, { pDrop, 35 }, { pThunder, 0 } } },
            { "Gale on the Moor",   { { pWind, 90 }, { pGust, 80 }, { pHowl, 45 }, { pRain, 15 }, { pThunder, 0 }, { pGustDir, 120 } } },
            { "Storm Approaching",  { { pWind, 55 }, { pGust, 65 }, { pRain, 45 }, { pThunder, 55 }, { pStormDist, 9 }, { pStormBearing, -50 } } },
            { "Storm Overhead",     { { pRainType, 2 }, { pWind, 70 }, { pGust, 70 }, { pHowl, 30 }, { pRain, 85 }, { pDrop, 70 }, { pThunder, 85 }, { pStormDist, 0.6f } } },
            { "Rain on the Tent",   { { pShelter, 2 }, { pWind, 40 }, { pGust, 55 }, { pRain, 65 }, { pDrop, 60 }, { pThunder, 25 }, { pStormDist, 6 } } },
            { "Forest Downpour",    { { pRainType, 2 }, { pShelter, 1 }, { pWind, 35 }, { pGust, 45 }, { pRain, 75 }, { pDrop, 55 }, { pThunder, 20 }, { pStormDist, 5 } } },
            { "Sheltered in a Cave", { { pRainType, 3 }, { pShelter, 3 }, { pWind, 50 }, { pGust, 60 }, { pHowl, 35 }, { pRain, 70 }, { pThunder, 40 }, { pStormDist, 3 }, { pSpace, 70 }, { pLevel, 5.0f } } },
            { "Deep Below",         { { pShelter, 4 }, { pWind, 60 }, { pRain, 60 }, { pThunder, 70 }, { pStormDist, 2 }, { pSpace, 80 }, { pLevel, 10.0f } } },
            { "Castle Hall, Storm Outside", { { pShelter, 5 }, { pWind, 75 }, { pGust, 70 }, { pHowl, 60 }, { pRain, 70 }, { pThunder, 60 }, { pStormDist, 2.5f }, { pSpace, 60 } } },
            { "Whistling Gaps",     { { pShelter, 5 }, { pWind, 85 }, { pGust, 90 }, { pHowl, 100 }, { pRain, 0 }, { pThunder, 0 }, { pLevel, 10.0f } } },
            { "Sculpted Squall",    { { pSource, 100 }, { pWind, 70 }, { pGust, 70 }, { pHowl, 20 }, { pRain, 60 }, { pThunder, 40 }, { pStormDist, 3 } } },
            { "Misty Drizzle",      { { pRainType, 4 }, { pWind, 20 }, { pGust, 25 }, { pHowl, 0 }, { pRain, 55 }, { pDrop, 20 }, { pThunder, 0 } } },
            { "Puddles in the Yard", { { pRainType, 3 }, { pWind, 10 }, { pGust, 15 }, { pHowl, 0 }, { pRain, 45 }, { pDrop, 55 }, { pThunder, 10 }, { pStormDist, 8 } } },
        };
        return p;
    }
}
