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
        pAnswer, pEncounter, pEncTime, pCoil, pSurge,
        pWidth, pDry, pCeiling,
        kNumParams
    };

    enum Command { cmdWhale = 0, cmdPing, cmdCall, cmdRise };

    inline const char* const kSpaces[]    = { "The Abyss", "Kelp Forest", "Trench", "Sunken Ship", "Ice Cave" };
    inline const char* const kAnswers[]   = { "Always", "Often", "Sometimes", "Rarely", "On Command" };
    inline const char* const kEncounters[] = { "Lurking", "Stalking", "World Serpent" };
    inline const char* const kStages[]    = { "DORMANT", "STIRRING", "RISING", "SURFACING", "COILING", "SINKING" };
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
        sk::toggle ("creatureFeed","Replies After You", true),
        sk::cont   ("current",     "Current",         0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::choice ("answer",      "Answer",          kAnswers, 1),
        sk::choice ("encounter",   "Encounter",       kEncounters, 0),
        sk::cont   ("encTime",     "Encounter Length", 10.0f, 120.0f, 0.5f, 40.0f, 0, "s", 40.0f),
        sk::cont   ("coil",        "Coil",            0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("surge",       "Surge",           0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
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
            { "The Abyss",         { { pDepth, 35 }, { pCreature, 1 }, { pCreatureLevel, 55 }, { pCreatureDist, 150 }, { pAnswer, 1 }, { pTail, 4.0f }, { pWhale, 60 }, { pSiren, 15 } } },
            { "Kelp Forest",       { { pSpace, 1 }, { pDepth, 12 }, { pSpaceSounds, 65 }, { pCreature, 3 }, { pCreatureLevel, 55 },
                                     { pCreatureDist, 40 }, { pAnswer, 1 }, { pTail, 2.2f }, { pWhale, 20 }, { pUndertow, 15 } } },
            { "The Trench",        { { pSpace, 2 }, { pDepth, 190 }, { pMuffle, 85 }, { pPressure, 60 }, { pTail, 10.0f }, { pCreature, 2 },
                                     { pCreatureLevel, 65 }, { pCreatureDist, 200 }, { pAnswer, 1 }, { pEncounter, 1 }, { pSonar, 35 }, { pSonarRange, 400 }, { pWhale, 45 }, { pUndertow, 30 } } },
            { "Sunken Galleon",    { { pSpace, 3 }, { pDepth, 45 }, { pSpaceSounds, 70 }, { pTail, 3.5f }, { pCreature, 0 }, { pWhale, 25 }, { pSiren, 35 } } },
            { "Under the Ice",     { { pSpace, 4 }, { pDepth, 8 }, { pMuffle, 50 }, { pSpaceSounds, 60 }, { pTail, 5.0f }, { pCreature, 1 }, { pCreatureLevel, 50 }, { pCreatureDist, 300 }, { pWhale, 70 }, { pSiren, 20 } } },
            { "Dead Sonar",        { { pDepth, 80 }, { pSonar, 70 }, { pSonarRate, 5 }, { pSonarRange, 300 }, { pCreature, 4 }, { pCreatureLevel, 60 }, { pCreatureDist, 160 },
                                     { pAnswer, 2 }, { pTail, 4.5f }, { pWhale, 15 } } },
            { "It Rises Below",    { { pSpace, 2 }, { pDepth, 120 }, { pMuffle, 75 }, { pCreature, 2 }, { pCreatureLevel, 75 }, { pCreatureDist, 220 }, { pAnswer, 0 },
                                     { pEncounter, 2 }, { pEncTime, 30 }, { pCoil, 40 }, { pSurge, 70 }, { pPressure, 50 }, { pTail, 7.0f }, { pUndertow, 35 } } },
            { "Whispers Below",    { { pDepth, 18 }, { pCreature, 3 }, { pCreatureLevel, 75 }, { pCreatureDist, 40 }, { pAnswer, 0 }, { pCoil, 50 }, { pCurrent, 50 }, { pSiren, 50 } } },
            { "Drowning",          { { pDepth, 6 }, { pMuffle, 80 }, { pPressure, 85 }, { pWobble, 70 },
                                     { pCreature, 0 }, { pTail, 2.0f }, { pUndertow, 80 }, { pWhale, 0 } } },
            { "Whale Road",        { { pDepth, 60 }, { pMuffle, 55 }, { pWhale, 100 }, { pCreature, 0 }, { pTail, 8.0f }, { pSpaceSounds, 20 } } },
            { "Pulled Under",      { { pDepth, 25 }, { pMuffle, 65 }, { pUndertow, 100 }, { pWobble, 55 }, { pCreature, 0 }, { pTail, 3.0f } } },
            { "Siren's Call",      { { pDepth, 10 }, { pMuffle, 45 }, { pSiren, 90 }, { pCreature, 3 }, { pCreatureLevel, 35 }, { pTail, 5.0f } } },
            { "Half Submerged",    { { pSubmerge, 55 }, { pDepth, 1 }, { pMuffle, 40 }, { pWobble, 50 }, { pCreature, 0 }, { pTail, 1.2f }, { pUndertow, 25 }, { pWhale, 0 } } },

            // the world serpent
            { "Call and Response", { { pDepth, 25 }, { pCreature, 2 }, { pCreatureLevel, 75 }, { pCreatureDist, 60 }, { pAnswer, 0 }, { pTail, 3.5f }, { pWhale, 0 } } },
            { "Jormungandr Stirs", { { pSpace, 2 }, { pDepth, 150 }, { pMuffle, 80 }, { pPressure, 55 }, { pTail, 9.0f }, { pCreature, 2 }, { pCreatureLevel, 75 },
                                     { pCreatureDist, 320 }, { pAnswer, 0 }, { pEncounter, 2 }, { pEncTime, 60 }, { pCoil, 35 }, { pSurge, 80 }, { pUndertow, 25 }, { pWhale, 25 }, { pCurrent, 40 } } },
            { "The Eye Opens",     { { pDepth, 110 }, { pMuffle, 70 }, { pPressure, 45 }, { pCreature, 2 }, { pCreatureLevel, 85 }, { pCreatureDist, 110 }, { pAnswer, 0 },
                                     { pEncounter, 1 }, { pCoil, 20 }, { pTail, 7.0f }, { pSonar, 30 }, { pSonarRange, 200 } } },
            { "Coil Closing",      { { pDepth, 70 }, { pMuffle, 65 }, { pCreature, 2 }, { pCreatureLevel, 80 }, { pCreatureDist, 80 }, { pAnswer, 0 }, { pEncounter, 2 },
                                     { pEncTime, 24 }, { pCoil, 100 }, { pSurge, 50 }, { pUndertow, 60 }, { pCurrent, 70 }, { pWidth, 110 }, { pTail, 6.0f } } },
            { "World Serpent Surfaces", { { pDepth, 60 }, { pMuffle, 55 }, { pPressure, 70 }, { pCreature, 2 }, { pCreatureLevel, 90 }, { pCreatureDist, 250 }, { pAnswer, 0 },
                                     { pEncounter, 2 }, { pEncTime, 20 }, { pCoil, 60 }, { pSurge, 100 }, { pTail, 8.0f }, { pWhale, 40 } } },
            { "Black Lake Boat",   { { pSpace, 3 }, { pDepth, 4 }, { pMuffle, 35 }, { pSpaceSounds, 80 }, { pCreature, 4 }, { pCreatureLevel, 75 }, { pCreatureDist, 150 },
                                     { pAnswer, 2 }, { pEncounter, 1 }, { pTail, 4.0f }, { pUndertow, 30 }, { pWhale, 0 } } },
            { "Sleeping Giant",    { { pDepth, 160 }, { pMuffle, 85 }, { pPressure, 50 }, { pCreature, 4 }, { pCreatureLevel, 80 }, { pCreatureDist, 400 }, { pAnswer, 3 },
                                     { pEncounter, 1 }, { pTail, 10.0f }, { pWhale, 20 } } },
            { "Choir of the Drowned", { { pDepth, 40 }, { pCreature, 1 }, { pCreatureLevel, 80 }, { pCreatureDist, 90 }, { pAnswer, 0 }, { pCoil, 50 }, { pTail, 6.0f }, { pSiren, 25 } } },
            { "Ragnarok Tide",     { { pDepth, 30 }, { pMuffle, 60 }, { pPressure, 80 }, { pCreature, 2 }, { pCreatureLevel, 90 }, { pCreatureDist, 150 }, { pAnswer, 0 },
                                     { pEncounter, 2 }, { pEncTime, 15 }, { pCoil, 80 }, { pSurge, 100 }, { pUndertow, 70 }, { pCurrent, 90 }, { pTail, 12.0f },
                                     { pWhale, 60 }, { pSiren, 30 }, { pWidth, 130 } } },
            // ---- 1.5: more places to be
            { "Shallow Reef",       { { pSpace, 1 }, { pDepth, 5 }, { pMuffle, 30 }, { pWobble, 55 }, { pSpaceSounds, 50 }, { pCreature, 0 }, { pTail, 1.4f }, { pWhale, 8 } } },
            { "Open Ocean Swell",   { { pDepth, 15 }, { pMuffle, 45 }, { pPressure, 35 }, { pWobble, 40 }, { pCreature, 0 }, { pTail, 4.0f }, { pWhale, 35 }, { pCurrent, 50 } } },
            { "Whale Pod Passing",  { { pDepth, 50 }, { pMuffle, 50 }, { pWhale, 100 }, { pCreature, 0 }, { pTail, 6.0f }, { pSpaceSounds, 15 } } },
            { "Submarine Hull",     { { pSpace, 2 }, { pDepth, 90 }, { pMuffle, 65 }, { pPressure, 55 }, { pSonar, 60 }, { pSonarRate, 3 }, { pSonarRange, 250 }, { pCreature, 0 }, { pTail, 1.8f } } },
            { "Shipwreck Creaks",   { { pSpace, 3 }, { pDepth, 35 }, { pMuffle, 55 }, { pSpaceSounds, 90 }, { pCreature, 0 }, { pTail, 3.0f }, { pWhale, 0 } } },
            { "Frozen Underside",   { { pSpace, 4 }, { pDepth, 6 }, { pMuffle, 55 }, { pSpaceSounds, 75 }, { pTail, 5.5f }, { pCreature, 0 }, { pWhale, 20 } } },
            { "Kelp Whispers",      { { pSpace, 1 }, { pDepth, 10 }, { pMuffle, 40 }, { pCreature, 3 }, { pCreatureLevel, 60 }, { pCreatureDist, 30 }, { pAnswer, 0 }, { pTail, 2.0f } } },
            { "Something Follows",  { { pDepth, 45 }, { pMuffle, 60 }, { pCreature, 4 }, { pCreatureLevel, 70 }, { pCreatureDist, 70 }, { pAnswer, 2 }, { pEncounter, 1 }, { pCoil, 25 }, { pTail, 5.0f } } },
            { "Deep One Chorus",    { { pDepth, 70 }, { pMuffle, 70 }, { pCreature, 4 }, { pCreatureLevel, 80 }, { pCreatureDist, 100 }, { pAnswer, 0 }, { pTail, 6.5f }, { pWhale, 25 } } },
            { "Leviathan Passes",   { { pDepth, 100 }, { pMuffle, 75 }, { pPressure, 50 }, { pCreature, 2 }, { pCreatureLevel, 85 }, { pCreatureDist, 160 }, { pAnswer, 3 }, { pEncounter, 2 }, { pEncTime, 45 }, { pCoil, 30 }, { pTail, 8.0f } } },
            { "Bathysphere",        { { pDepth, 140 }, { pMuffle, 75 }, { pPressure, 70 }, { pSonar, 40 }, { pSonarRate, 6 }, { pCreature, 1 }, { pCreatureLevel, 40 }, { pTail, 3.5f }, { pSpaceSounds, 45 } } },
            { "Calm Surface Below",  { { pSubmerge, 80 }, { pDepth, 3 }, { pMuffle, 35 }, { pWobble, 45 }, { pCreature, 0 }, { pTail, 1.8f }, { pWhale, 12 }, { pDry, 20 } } },
            { "Pressure Dream",     { { pDepth, 55 }, { pMuffle, 70 }, { pPressure, 90 }, { pWobble, 80 }, { pUndertow, 40 }, { pCreature, 0 }, { pTail, 6.0f } } },
            { "Sirens at Dusk",     { { pDepth, 12 }, { pMuffle, 40 }, { pSiren, 100 }, { pCreature, 3 }, { pCreatureLevel, 45 }, { pTail, 6.0f }, { pWhale, 10 } } },
            { "Abyssal Silence",    { { pDepth, 190 }, { pMuffle, 90 }, { pPressure, 40 }, { pCreature, 0 }, { pTail, 12.0f }, { pSpaceSounds, 30 }, { pWhale, 5 } } },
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
            case pWhale: return "Whales sing your last phrase back from far away: drawn out slow, gliding up and down, and another answers. CALL A WHALE sings the last thing you played, even if you have stopped.";
            case pUndertow: return "The current drags your sound: its pitch sags as it pulls, and the whole sound swirls slowly around you.";
            case pSiren: return "A ghostly lure an octave above you, shimmering and drifting around you.";
            case pSonar: return "Your sound rings a sonar ping, and it echoes back.";
            case pSonarRate: return "Time between pings.";
            case pSonarRange: return "How far away the echo comes back from.";
            case pCreature: return "What lives down here, voiced by your sound: the Drowned Choir, the Leviathan, Whispers or the Deep One.";
            case pCreatureLevel: return "How loud the creature is.";
            case pCreatureDist: return "How far away the creature is.";
            case pCreatureFeed: return "On: it waits for you to pause, then answers with your last phrase in its voice. Off: it joins in live while you play.";
            case pAnswer: return "How often it answers a phrase. It never leaves more than a few phrases unanswered. On Command: only when you press CALL IT.";
            case pEncounter: return "Lurking: it stays where you put it. Stalking: it closes in while you play and drifts off when you stop. World Serpent: a whole cycle, from dormant to surfacing and coiling, then it sinks.";
            case pEncTime: return "How long a World Serpent encounter lasts, from stirring to sinking.";
            case pCoil: return "It circles you and its body trails round you, later and darker. Louder and faster the higher it is.";
            case pSurge: return "The surfacing: the water snaps open, the mix ducks, the creature roars louder and the tail blooms.";
            case pCurrent: return "How fast things drift around you.";
            case pWidth: return "Stereo width of the water.";
            case pDry: return "The plain input, as if above the water.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
