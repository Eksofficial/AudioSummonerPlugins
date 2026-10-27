#pragma once

// Leviathan parameter table and presets.

#include "SkParams.h"

namespace lvt
{
    enum ParamIndex
    {
        pSubmerge, pDepth, pMuffle, pPressure, pWobble,
        pSpace, pTail, pSpaceSounds,
        pWhale, pUndertow, pSiren,
        pSonar, pSonarRate, pSonarRange,
        pCreature, pCreatureLevel, pCreatureDist, pCreatureFeed, pCurrent,
        pWidth, pDry, pCeiling,
        kNumParams
    };

    enum Command { cmdWhale = 0, cmdPing, cmdCall };

    inline const char* const kSpaces[]    = { "The Abyss", "Kelp Forest", "Trench", "Sunken Ship", "Ice Cave" };
    inline const char* const kCreatures[] = { "None", "Drowned Choir", "Leviathan", "Whispers", "Deep One" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("submerge",    "Submerge",        0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("depth",       "Depth",           0.0f, 200.0f, 0.1f, 20.0f, 1, "m", 30.0f),
        sk::cont   ("muffle",      "Muffle",          0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("pressure",    "Pressure Pump",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("wobble",      "Refraction",      0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::choice ("space",       "Space",           kSpaces, 0),
        sk::cont   ("tail",        "Tail",            0.4f, 14.0f, 0.01f, 3.0f, 2, "s", 3.0f),
        sk::cont   ("spaceSounds", "Space Sounds",    0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("whale",       "Whale Song",      0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("undertow",    "Undertow",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("siren",       "Siren",           0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("sonar",       "Sonar",           0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("sonarRate",   "Sonar Every",     1.0f, 12.0f, 0.01f, 4.0f, 2, "s", 4.0f),
        sk::cont   ("sonarRange",  "Sonar Range",     20.0f, 600.0f, 1.0f, 150.0f, 0, "m", 150.0f),
        sk::choice ("creature",    "Creature",        kCreatures, 1),
        sk::cont   ("creatureLvl", "Creature Level",  0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("creatureDist","Creature Distance", 5.0f, 500.0f, 1.0f, 120.0f, 0, "m", 100.0f),
        sk::toggle ("creatureFeed","Creature Answers", true),
        sk::cont   ("current",     "Current",         0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("width",       "Width",           0.0f, 150.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont   ("dry",         "Dry (Above Water)", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("ceiling",     "Ceiling",         -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Just Under",        { { pDepth, 2 }, { pMuffle, 45 }, { pWobble, 45 }, { pCreature, 0 }, { pTail, 1.5f }, { pWhale, 10 }, { pUndertow, 20 } } },
            { "The Abyss",        { { pDepth, 35 }, { pCreature, 1 }, { pCreatureLevel, 45 }, { pCreatureDist, 220 }, { pTail, 4.0f }, { pWhale, 60 }, { pSiren, 15 } } },
            { "Kelp Forest",       { { pSpace, 1 }, { pDepth, 12 }, { pSpaceSounds, 65 }, { pCreature, 3 }, { pCreatureLevel, 35 },
                                     { pCreatureDist, 60 }, { pTail, 2.2f }, { pWhale, 20 }, { pUndertow, 15 } } },
            { "The Trench",        { { pSpace, 2 }, { pDepth, 190 }, { pMuffle, 85 }, { pPressure, 60 }, { pTail, 10.0f }, { pCreature, 2 },
                                     { pCreatureLevel, 60 }, { pCreatureDist, 300 }, { pSonar, 35 }, { pSonarRange, 400 }, { pWhale, 45 }, { pUndertow, 30 } } },
            { "Sunken Galleon",    { { pSpace, 3 }, { pDepth, 45 }, { pSpaceSounds, 70 }, { pTail, 3.5f }, { pCreature, 0 }, { pWhale, 25 }, { pSiren, 35 } } },
            { "Under the Ice",     { { pSpace, 4 }, { pDepth, 8 }, { pMuffle, 50 }, { pSpaceSounds, 60 }, { pTail, 5.0f }, { pCreature, 1 }, { pCreatureDist, 350 }, { pWhale, 70 }, { pSiren, 20 } } },
            { "Dead Sonar",   { { pDepth, 80 }, { pSonar, 70 }, { pSonarRate, 5 }, { pSonarRange, 300 }, { pCreature, 4 }, { pCreatureLevel, 50 },
                                     { pTail, 4.5f }, { pWhale, 15 } } },
            { "It Rises Below",    { { pSpace, 2 }, { pDepth, 120 }, { pMuffle, 75 }, { pCreature, 2 }, { pCreatureLevel, 80 }, { pCreatureDist, 60 },
                                     { pCreatureFeed, 1 }, { pPressure, 50 }, { pTail, 7.0f }, { pUndertow, 45 } } },
            { "Whispers Below", { { pDepth, 18 }, { pCreature, 4 }, { pCreatureLevel, 70 }, { pCreatureDist, 40 }, { pCurrent, 50 }, { pSiren, 50 } } },
            { "Drowning",          { { pDepth, 6 }, { pMuffle, 80 }, { pPressure, 85 }, { pWobble, 70 },
                                     { pCreature, 0 }, { pTail, 2.0f }, { pUndertow, 80 }, { pWhale, 0 } } },
            { "Whale Road",        { { pDepth, 60 }, { pMuffle, 55 }, { pWhale, 100 }, { pCreature, 0 }, { pTail, 8.0f }, { pSpaceSounds, 20 } } },
            { "Pulled Under",      { { pDepth, 25 }, { pMuffle, 65 }, { pUndertow, 100 }, { pWobble, 55 }, { pCreature, 0 }, { pTail, 3.0f } } },
            { "Siren's Call",      { { pDepth, 10 }, { pMuffle, 45 }, { pSiren, 90 }, { pCreature, 3 }, { pCreatureLevel, 25 }, { pTail, 5.0f } } },
            { "Half Submerged",    { { pSubmerge, 55 }, { pDepth, 1 }, { pMuffle, 40 }, { pWobble, 50 }, { pCreature, 0 }, { pTail, 1.2f }, { pUndertow, 25 }, { pWhale, 0 } } },
        };
        return p;
    }

    // One line of help per parameter (hover tooltips).
    inline const char* help (int p)
    {
        switch (p)
        {
            case pSubmerge: return "Above the water to fully below it. Automate it for dives.";
            case pDepth: return "How deep you are: deeper is darker and more muffled.";
            case pMuffle: return "How much the water dulls the sound.";
            case pPressure: return "A slow squeeze of level and tone, like pressure on your ears.";
            case pWobble: return "Watery wobble from light bending through the water.";
            case pSpace: return "The place, rung by your sound: the abyss, kelp forest, trench, sunken ship or ice cave.";
            case pTail: return "Length of the underwater reverb.";
            case pSpaceSounds: return "How loud the place answers your sound.";
            case pWhale: return "Whales sing your sound back from far away: stretched slow, an octave down, rising and falling, and another answers. CALL A WHALE calls one now.";
            case pUndertow: return "The current drags your sound: its pitch sags as it pulls, and the whole sound swirls slowly around you.";
            case pSiren: return "A ghostly lure an octave above you, shimmering and drifting around you.";
            case pSonar: return "Your sound rings a sonar ping, and it echoes back.";
            case pSonarRate: return "Time between pings.";
            case pSonarRange: return "How far away the echo comes back from.";
            case pCreature: return "What lives down here, voiced by your sound: the Drowned Choir, the Leviathan, Whispers or the Deep One.";
            case pCreatureLevel: return "How loud the creature is.";
            case pCreatureDist: return "How far away the creature is.";
            case pCreatureFeed: return "On: it repeats what you played a moment later. Off: it shadows you as you play.";
            case pCurrent: return "How fast things drift around you.";
            case pWidth: return "Stereo width of the water.";
            case pDry: return "The plain input, as if above the water.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
