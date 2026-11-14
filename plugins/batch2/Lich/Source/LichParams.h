#pragma once

// Lich parameter table and presets.

#include "SkParams.h"

namespace lch
{
    enum ParamIndex
    {
        pCreature, pPitch, pThroat, pRibcage,
        pRasp, pDead,
        pRot, pDecay,
        pWidth, pMix, pOutput, pCeiling,
        // voices
        pSub, pSubOct, pDoubles, pDoubleCount, pLoose, pHarmony, pInterval, pSpirit,
        // spells
        pChorus, pChorusRate, pTremble, pTrembleRate, pHex, pHexFreq, pEcho, pEchoTime, pEchoFb,
        // 1.2: growl, clean input, the second voice, pre-whisper, possession
        pGrowl, pGrowlType, pGate, pDeEss, pAutoLevel, pSecond, pSecondPitch, pSecondLevel, pPreWhisper, pPossess,
        // 1.4: what you feed it
        pInput,
        // 1.5: for games
        pVary, pSize, pTier, pDistance, pEnv, pIdle, pIdleLevel,
        // 1.13: the creature can be switched out, clarity, and the Matterize-style slam stage
        pCreatureAmt, pClarity, pSquash, pPunch, pCrunch, pSlam,
        // 1.14: pitch tracking can be switched off
        pTracking,
        kNumParams
    };

    enum Command { cmdRestore = 0 };

    inline constexpr int kNumCreatures = 12;
    inline const char* const kCreatures[]  = { "Ghoul", "Wraith", "Lich", "Banshee", "Revenant", "Demon",
                                               "Dragon", "Orc", "Goblin", "Insectoid", "Eldritch", "Construct" };
    inline const char* const kSeconds[]    = { "Off", "Ghoul", "Wraith", "Lich", "Banshee", "Revenant", "Demon",
                                               "Dragon", "Orc", "Goblin", "Insectoid", "Eldritch", "Construct" };
    inline const char* const kDecays[]     = { "Off", "Slow", "Fast" };
    inline const char* const kSubOcts[]    = { "-1 Oct", "-2 Oct" };
    inline const char* const kIntervals[]  = { "-Octave", "-Fifth", "Tritone", "Minor 3rd", "Fifth", "Octave" };
    inline constexpr double kIntervalCents[] = { -1200.0, -700.0, -600.0, 300.0, 700.0, 1200.0 };
    inline const char* const kSizes[]      = { "Small", "Medium", "Large", "Colossal" };
    inline const char* const kTiers[]      = { "Minion", "Elite", "Boss" };
    inline const char* const kEnvs[]       = { "Tomb", "Cave", "Hall", "Forest", "Open" };
    inline const char* const kIdles[]      = { "Off", "Breath", "Wheeze", "Purr", "Snore" };
    inline const char* const kInputs[]     = { "Voice", "Instrument" };
    inline const char* const kGrowlTypes[] = { "Vocal Fry", "Death Growl", "Roar", "Gargle", "Hiss" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("creature", "Creature",    kCreatures, 2),
        sk::cont   ("pitch",    "Pitch",       -24.0f, 12.0f, 0.1f, -5.0f, 1, "st"),
        sk::cont   ("throat",   "Throat",      -12.0f, 12.0f, 0.1f, -3.0f, 1, "st"),
        sk::cont   ("ribcage",  "Ribcage",     0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("rasp",     "Rasp",        0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont   ("dead",     "The Dead",    0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("rot",      "Rot",         0.0f, 100.0f, 1.0f, 6.0f, 0, "%"),
        sk::choice ("decay",    "Rot Over Time", kDecays, 0),
        sk::cont   ("width",    "Width",       0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("mix",      "Mix",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",   "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",     -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),

        sk::cont   ("sub",      "Sub",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("subOct",   "Sub Octave",  kSubOcts, 0),
        sk::cont   ("doubles",  "Doubles",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("dblCount", "Double Count", 1.0f, 8.0f, 1.0f, 4.0f, 0, ""),
        sk::cont   ("loose",    "Looseness",   0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("harmony",  "Harmony",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("interval", "Interval",    kIntervals, 1),
        sk::cont   ("spirit",   "Spirit",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::cont   ("chorus",   "Chorus",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("chorusHz", "Chorus Rate", 0.05f, 6.0f, 0.01f, 0.6f, 2, "Hz", 0.8f),
        sk::cont   ("tremble",  "Tremble",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("trembleHz","Tremble Rate", 1.0f, 12.0f, 0.01f, 5.0f, 2, "Hz", 5.0f),
        sk::cont   ("hex",      "Hex",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("hexHz",    "Hex Tone",    20.0f, 1200.0f, 1.0f, 90.0f, 0, "Hz", 150.0f),
        sk::cont   ("echo",     "Grave Echo",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("echoTime", "Echo Time",   40.0f, 1200.0f, 1.0f, 380.0f, 0, "ms", 300.0f),
        sk::cont   ("echoFb",   "Echo Repeats", 0.0f, 90.0f, 1.0f, 40.0f, 0, "%"),

        sk::cont   ("growl",    "Growl",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("growlType","Growl Type",  kGrowlTypes, 1),
        sk::cont   ("gate",     "Gate",        -90.0f, -20.0f, 0.5f, -60.0f, 1, "dB"),
        sk::cont   ("deess",    "De-Ess",      0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::toggle ("autoLevel","Auto Level",  true),
        sk::choice ("second",   "Second Voice", kSeconds, 0),
        sk::cont   ("secPitch", "Second Pitch", -24.0f, 12.0f, 0.1f, -12.0f, 1, "st"),
        sk::cont   ("secLevel", "Second Level", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("preWhisper","Pre-Whisper", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("possess",  "Possession",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("input",    "Input",       kInputs, 0),
        sk::cont   ("vary",     "Variation",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("size",     "Size",        kSizes, 1),
        sk::choice ("tier",     "Tier",        kTiers, 0),
        sk::cont   ("distance", "Distance",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("env",      "Environment", kEnvs, 0),
        sk::choice ("idle",     "Idle",        kIdles, 0),
        sk::cont   ("idleLvl",  "Idle Level",  0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("creatureAmt", "Creature", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("clarity",  "Clarity",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("squash",   "Squash",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("punch",    "Punch",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("crunch",   "Crunch",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("slam",     "Slam",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("tracking", "Pitch Tracking", true),
    };

    // Voices that sound right on a plain dry voice, by family.
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            // ---- Undead & Tomb
            { "Undead: The Demilich Crown",   { { pCreature, 2 }, { pPitch, -7 }, { pThroat, -6 }, { pRibcage, 65 }, { pRasp, 16 }, { pDead, 45 },
                                                { pSub, 40 }, { pHarmony, 25 }, { pInterval, 1 }, { pGrowl, 21 }, { pGrowlType, 1 }, { pEcho, 25 }, { pEchoTime, 340 } } },
            { "Undead: Ancient Tomb Lich",    { { pCreature, 2 }, { pPitch, -10 }, { pThroat, -7 }, { pRibcage, 75 }, { pRasp, 18 }, { pDead, 50 },
                                                { pSub, 50 }, { pGrowl, 27 }, { pGrowlType, 1 }, { pEcho, 30 }, { pEchoTime, 440 } } },
            { "Undead: Ghoul in the Crypt",   { { pCreature, 0 }, { pPitch, -4 }, { pThroat, 1 }, { pRasp, 25 }, { pDead, 15 }, { pRot, 10 },
                                                { pGrowl, 33 }, { pGrowlType, 3 }, { pTremble, 25 }, { pTrembleRate, 7.5f } } },
            { "Undead: Phantom Wraith",       { { pCreature, 1 }, { pPitch, 0 }, { pThroat, 4 }, { pRasp, 0 }, { pDead, 60 }, { pRibcage, 20 },
                                                { pSpirit, 55 }, { pChorus, 45 }, { pChorusRate, 0.35f }, { pEcho, 30 }, { pEchoTime, 540 }, { pEchoFb, 55 },
                                                { pGrowl, 39 }, { pGrowlType, 4 }, { pPreWhisper, 65 } } },
            { "Undead: Banshee Death Wail",   { { pCreature, 3 }, { pPitch, 8 }, { pThroat, 6 }, { pRasp, 4 }, { pDead, 50 }, { pSpirit, 75 },
                                                { pTremble, 50 }, { pTrembleRate, 6.5f }, { pHarmony, 35 }, { pInterval, 2 }, { pGrowl, 27 }, { pGrowlType, 0 } } },
            { "Undead: Choir of the Damned",  { { pCreature, 2 }, { pPitch, 0 }, { pThroat, 0 }, { pRasp, 0 }, { pDead, 90 }, { pRibcage, 30 },
                                                { pDoubles, 75 }, { pDoubleCount, 8 }, { pLoose, 70 }, { pChorus, 35 }, { pHarmony, 35 }, { pInterval, 4 } } },
            { "Undead: Revenant Radio",       { { pCreature, 4 }, { pPitch, -3 }, { pRasp, 18 }, { pDead, 20 }, { pRot, 35 }, { pHex, 35 }, { pHexFreq, 420 },
                                                { pEcho, 25 }, { pEchoTime, 90 }, { pEchoFb, 35 } } },
            { "Undead: Whisper in the Dark",  { { pCreature, 1 }, { pPitch, 0 }, { pThroat, 3 }, { pDead, 40 }, { pGrowl, 48 }, { pGrowlType, 4 },
                                                { pPreWhisper, 95 }, { pMix, 85 }, { pEcho, 25 }, { pEchoTime, 620 }, { pEchoFb, 45 } } },
            // ---- Demonic & Pit
            { "Demonic: Archdemon of the Pit", { { pCreature, 5 }, { pPitch, -14 }, { pThroat, -10 }, { pRibcage, 85 }, { pRasp, 27 }, { pDead, 35 },
                                                { pSub, 75 }, { pSubOct, 1 }, { pGrowl, 39 }, { pGrowlType, 2 }, { pSecond, 8 }, { pSecondPitch, -12 }, { pSecondLevel, 35 } } },
            { "Demonic: Possessed Exorcism",  { { pCreature, 5 }, { pPitch, -5 }, { pThroat, -3 }, { pRasp, 20 }, { pDead, 40 }, { pMix, 80 },
                                                { pSecond, 4 }, { pSecondPitch, 8 }, { pSecondLevel, 45 }, { pPossess, 85 }, { pGrowl, 24 }, { pGrowlType, 1 } } },
            { "Demonic: Hellmouth Legions",   { { pCreature, 5 }, { pPitch, -12 }, { pThroat, -8 }, { pRibcage, 70 }, { pRasp, 25 },
                                                { pDoubles, 85 }, { pDoubleCount, 8 }, { pLoose, 85 }, { pSub, 60 }, { pGrowl, 33 }, { pGrowlType, 2 }, { pEcho, 20 }, { pEchoTime, 240 } } },
            { "Demonic: Dual Possession",     { { pCreature, 3 }, { pPitch, 4 }, { pThroat, 4 }, { pRasp, 7 }, { pDead, 25 },
                                                { pSecond, 6 }, { pSecondPitch, -16 }, { pSecondLevel, 85 }, { pGrowl, 18 }, { pGrowlType, 0 } } },
            // ---- Primordial Beasts
            { "Beast: Abyssal Dragon",        { { pCreature, 6 }, { pPitch, -12 }, { pThroat, -10 }, { pRibcage, 85 }, { pRasp, 45 }, { pSub, 65 },
                                                { pGrowl, 70 }, { pGrowlType, 2 }, { pEcho, 25 }, { pEchoTime, 380 }, { pEchoFb, 35 } } },
            { "Beast: Blood Orc Warlord",     { { pCreature, 7 }, { pPitch, -6 }, { pThroat, -5 }, { pRibcage, 50 }, { pRasp, 55 }, { pDead, 15 },
                                                { pGrowl, 60 }, { pGrowlType, 1 }, { pSub, 35 }, { pDoubles, 25 } } },
            { "Beast: Troll Cavern",          { { pCreature, 7 }, { pPitch, -10 }, { pThroat, -8 }, { pRibcage, 70 }, { pRasp, 40 }, { pGrowl, 65 }, { pGrowlType, 3 },
                                                { pSub, 55 }, { pSubOct, 0 } } },
            { "Beast: Goblin Blood Shaman",   { { pCreature, 8 }, { pPitch, 5 }, { pThroat, 7 }, { pRibcage, 10 }, { pRasp, 50 }, { pGrowl, 45 }, { pGrowlType, 0 },
                                                { pDoubles, 40 }, { pDoubleCount, 4 }, { pEcho, 20 }, { pEchoTime, 120 } } },
            { "Beast: Swarm of Gremlins",     { { pCreature, 8 }, { pPitch, 6 }, { pThroat, 8 }, { pRasp, 45 }, { pDead, 40 }, { pDoubles, 90 }, { pDoubleCount, 8 },
                                                { pLoose, 95 }, { pGrowl, 30 }, { pGrowlType, 0 } } },
            // ---- Cosmic & Eldritch
            { "Eldritch: Cosmic Maw",         { { pCreature, 10 }, { pPitch, -9 }, { pThroat, -8 }, { pRibcage, 65 }, { pDead, 60 }, { pSub, 55 }, { pSubOct, 1 },
                                                { pGrowl, 50 }, { pGrowlType, 3 }, { pPreWhisper, 65 }, { pPossess, 40 } } },
            { "Eldritch: Thing in the Walls", { { pCreature, 10 }, { pPitch, -2 }, { pThroat, 4 }, { pRasp, 25 }, { pDead, 65 }, { pGrowl, 70 }, { pGrowlType, 4 },
                                                { pPreWhisper, 85 }, { pPossess, 60 }, { pMix, 85 } } },
            { "Eldritch: Alien Hive Swarm",   { { pCreature, 9 }, { pPitch, 2 }, { pThroat, 4 }, { pRasp, 35 }, { pDoubles, 80 }, { pDoubleCount, 8 }, { pLoose, 40 },
                                                { pGrowl, 45 }, { pGrowlType, 0 }, { pHex, 25 }, { pHexFreq, 180 } } },
            // ---- Golems & Constructs
            { "Machine: Iron War Golem",      { { pCreature, 11 }, { pPitch, -9 }, { pThroat, -6 }, { pRibcage, 55 }, { pSub, 50 }, { pHex, 40 }, { pHexFreq, 85 },
                                                { pGrowl, 40 }, { pGrowlType, 2 }, { pEcho, 25 }, { pEchoTime, 180 }, { pEchoFb, 25 } } },
            { "Machine: Broken Automaton",    { { pCreature, 11 }, { pPitch, 0 }, { pRot, 65 }, { pPossess, 65 }, { pRasp, 30 }, { pHex, 30 }, { pHexFreq, 320 } } },
            // ---- Clean voices (little or no grit: the creature is the pitch, the throat and the room)
            { "Clean: Deep Lich Voice",       { { pCreature, 2 }, { pPitch, -8 }, { pThroat, -5 }, { pRibcage, 55 }, { pRasp, 0 }, { pDead, 25 }, { pSub, 30 }, { pEcho, 18 }, { pEchoTime, 380 } } },
            { "Clean: Calm Wraith",           { { pCreature, 1 }, { pPitch, -2 }, { pThroat, 2 }, { pRasp, 0 }, { pDead, 35 }, { pSpirit, 30 }, { pChorus, 20 }, { pChorusRate, 0.3f } } },
            { "Clean: Regal Revenant",        { { pCreature, 4 }, { pPitch, -4 }, { pThroat, -2 }, { pRibcage, 40 }, { pRasp, 5 }, { pDead, 20 }, { pHarmony, 20 }, { pInterval, 4 } } },
            { "Clean: Tomb Whisperer",        { { pCreature, 1 }, { pPitch, 0 }, { pThroat, 3 }, { pRasp, 0 }, { pDead, 45 }, { pMix, 70 }, { pEcho, 25 }, { pEchoTime, 520 }, { pEchoFb, 40 } } },
            { "Clean: Gentle Ghoul",          { { pCreature, 0 }, { pPitch, -3 }, { pThroat, 0 }, { pRasp, 5 }, { pDead, 15 }, { pRibcage, 30 } } },
            { "Clean: Sorrowful Banshee",     { { pCreature, 3 }, { pPitch, 5 }, { pThroat, 4 }, { pRasp, 0 }, { pDead, 40 }, { pSpirit, 55 }, { pTremble, 25 }, { pTrembleRate, 5.5f } } },
            { "Clean: Demon Lord, Spoken",    { { pCreature, 5 }, { pPitch, -9 }, { pThroat, -6 }, { pRibcage, 60 }, { pRasp, 8 }, { pSub, 45 }, { pSubOct, 0 }, { pDead, 15 } } },
            { "Clean: Whispering Pit",        { { pCreature, 5 }, { pPitch, -4 }, { pThroat, -2 }, { pRasp, 0 }, { pDead, 35 }, { pMix, 75 }, { pEcho, 22 }, { pEchoTime, 450 } } },
            { "Clean: Orc Chieftain",         { { pCreature, 7 }, { pPitch, -5 }, { pThroat, -4 }, { pRibcage, 45 }, { pRasp, 8 }, { pDead, 10 } } },
            { "Clean: Goblin Merchant",       { { pCreature, 8 }, { pPitch, 4 }, { pThroat, 5 }, { pRasp, 5 }, { pDead, 0 } } },
            { "Clean: Elder Dragon, Speaking", { { pCreature, 6 }, { pPitch, -10 }, { pThroat, -8 }, { pRibcage, 65 }, { pRasp, 5 }, { pSub, 35 }, { pDead, 20 }, { pEcho, 15 }, { pEchoTime, 420 } } },
            { "Clean: Eldritch Murmur",       { { pCreature, 10 }, { pPitch, -3 }, { pThroat, 2 }, { pRasp, 0 }, { pDead, 50 }, { pSpirit, 35 }, { pChorus, 30 } } },
            { "Clean: Ghostly Duet",          { { pCreature, 1 }, { pPitch, 0 }, { pRasp, 0 }, { pDead, 30 }, { pSecond, 3 }, { pSecondPitch, 7 }, { pSecondLevel, 40 } } },
            { "Clean: Crypt Council",         { { pCreature, 2 }, { pPitch, -3 }, { pRasp, 0 }, { pDoubles, 55 }, { pDoubleCount, 4 }, { pLoose, 35 }, { pDead, 30 } } },
            { "Clean: Sentinel Construct",    { { pCreature, 11 }, { pPitch, -5 }, { pThroat, -3 }, { pRasp, 0 }, { pRot, 0 }, { pRibcage, 40 } } },
            { "Clean: Possessed Child",       { { pCreature, 1 }, { pPitch, 6 }, { pThroat, 5 }, { pRasp, 0 }, { pDead, 30 }, { pSecond, 5 }, { pSecondPitch, -7 }, { pSecondLevel, 30 } } },
            // ---- Game: reactions, tiers, places
            { "Game: Minion Attack",          { { pCreature, 7 }, { pPitch, -3 }, { pThroat, -3 }, { pRasp, 45 }, { pGrowl, 45 }, { pGrowlType, 1 },
                                                { pVary, 55 }, { pEnv, 2 } } },
            { "Game: Elite Pain",             { { pCreature, 4 }, { pPitch, -2 }, { pRasp, 40 }, { pTier, 1 }, { pVary, 45 }, { pEnv, 0 } } },
            { "Game: Boss Death",             { { pCreature, 5 }, { pSize, 3 }, { pTier, 2 }, { pGrowl, 55 }, { pGrowlType, 2 },
                                                { pEnv, 1 }, { pEcho, 20 }, { pEchoTime, 420 } } },
            { "Game: Colossal Roar",          { { pCreature, 6 }, { pSize, 3 }, { pGrowl, 65 }, { pGrowlType, 2 }, { pVary, 35 }, { pEnv, 1 } } },
            { "Game: Cave Troll Snoring",     { { pCreature, 7 }, { pSize, 2 }, { pIdle, 4 }, { pIdleLevel, 65 }, { pEnv, 1 }, { pGrowl, 30 }, { pGrowlType, 3 } } },
            { "Game: Crypt Breather",         { { pCreature, 0 }, { pIdle, 2 }, { pIdleLevel, 55 }, { pEnv, 0 }, { pDistance, 25 }, { pRot, 30 } } },
            { "Game: Distant Banshee Alert",  { { pCreature, 3 }, { pDistance, 70 }, { pEnv, 3 }, { pSpirit, 40 } } },
            { "Game: Gremlin Taunt",          { { pCreature, 8 }, { pSize, 0 }, { pVary, 70 }, { pEnv, 2 }, { pDoubles, 30 }, { pDoubleCount, 3 } } },
            { "Game: Cat-Thing Purr",         { { pCreature, 0 }, { pSize, 0 }, { pIdle, 3 }, { pIdleLevel, 60 }, { pEnv, 4 }, { pDistance, 10 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pCreature: return "What you become. Each one has its own throat, growl, voices of the dead and decay; the new ones have their own tricks (a dragon's roar, an insect's buzz, the Eldritch's many mouths, the Construct's dead monotone).";
            case pPitch: return "Transposes the voice (the throat moves with it). The pitch is tracked, so the shift stays clean.";
            case pThroat: return "Size of the throat on its own: down for a bigger creature, up for a smaller one. The voice's own shape is moved (not just filtered), so big creatures sound big without sounding slowed down.";
            case pRibcage: return "A hollow chest the voice rings inside.";
            case pRasp: return "Grit and drive in the throat.";
            case pDead: return "The voices of the dead, echoing you around the room.";
            case pRot: return "Decay: wow and flutter, dropouts, lost bits, a darker, broken voice.";
            case pDecay: return "Rot creeps in by itself while you play (Restore brings it back). Off: Rot stays where you set it.";
            case pWidth: return "How wide the dead, the doubles and the chorus are spread.";
            case pMix: return "Dry voice against the creature.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pSub: return "A sub voice under you, one or two octaves down, following your pitch.";
            case pSubOct: return "How far down the sub voice sits.";
            case pDoubles: return "Copies of the creature's voice, each a little late, a little off pitch and in its own place: one voice becomes many.";
            case pDoubleCount: return "How many doubles (1 to 8).";
            case pLoose: return "How loosely the doubles follow you: tight like a double-tracked take, or a ragged crowd.";
            case pHarmony: return "A second creature voice singing with you at the chosen interval.";
            case pInterval: return "The interval the harmony voice sings at.";
            case pSpirit: return "A thin, airy ghost of the voice an octave above.";
            case pChorus: return "A slow, wide chorus on the creature's voice.";
            case pChorusRate: return "How fast the chorus moves.";
            case pTremble: return "A trembling pitch on the voice (vibrato), on top of the creature's own.";
            case pTrembleRate: return "How fast the voice trembles.";
            case pHex: return "Ring modulation: a metallic, inhuman edge.";
            case pHexFreq: return "The tone of the ring modulator: low is a buzzing rattle, high is cold metal.";
            case pEcho: return "Echoes of the creature, darkening as they repeat.";
            case pEchoTime: return "Time between echoes.";
            case pEchoFb: return "How many times the echo repeats.";
            case pGrowl: return "A growl inside your words (it follows your pitch and loudness).";
            case pGrowlType: return "Vocal Fry (a creaking rattle), Death Growl (the false-cord rattle an octave down), Roar (driven, with breath), Gargle (wet and bubbling) or Hiss (a breathy, snake-like voice).";
            case pGate: return "Below this level the input is silenced, so room noise and breaths don't become monsters.";
            case pDeEss: return "Softens harsh S and SH sounds before they're turned into a creature.";
            case pAutoLevel: return "Keeps the creature about as loud as your voice, whatever the settings.";
            case pSecond: return "A second creature underneath the first, with its own pitch: the possessed double voice.";
            case pSecondPitch: return "The second voice's pitch.";
            case pSecondLevel: return "The second voice's level.";
            case pPreWhisper: return "Your words whispered backwards just before you say them. Needs a short look-ahead: while it's on, the plugin adds about 0.4 s of latency (your DAW compensates).";
            case pPossess: return "Possession: sudden pitch jumps, octave drops and stuttering syllables, more and wilder the higher it is.";
            case pInput: return "Voice: your pitch is tracked and every pulse of your voice is re-spoken (the cleanest shifts). Instrument: for anything that is not a single voice (drums, chords, effects); plain overlapping grains, and Throat uses its spectral shifter.";
            case pVary: return "Every new phrase (after a short silence) is a slightly different take: pitch, throat and growl are re-rolled. Re-seed to change the sequence. Off: every take is the same.";
            case pSize: return "How big the creature is: moves pitch and throat together and adds weight. Medium leaves your settings alone.";
            case pTier: return "How dangerous: Elite adds weight and the dead; Boss also layers doubles, a harmony and a second, lower voice.";
            case pDistance: return "How far away it is: quieter and duller, and more of what you hear is the room.";
            case pEnv: return "The room: Tomb (cold stone), Cave (huge, dark), Hall (short and tight), Forest (soft and diffuse), Open (almost no room).";
            case pIdle: return "Breath, Wheeze, Purr or Snore while you are silent, so the creature is alive when it is not speaking. It goes through the same throat and chest. Needs no input.";
            case pIdleLevel: return "How loud the idle sound is.";
            case pCreatureAmt: return "How much of the creature voice you hear, against your own voice. 100% is the creature; 0% bypasses the creature voice completely (your own voice goes through) while the layers around it (Sub, Doubles, The Dead, Spells and the rest) keep working. A way to A/B it, or to keep your own words and add only the creature's layers.";
            case pClarity: return "Keeps your words understandable: brings your own consonants (the s, t, k and f sounds, everything above about 2.4 kHz) back over the creature. The creature voice alone can swallow speech; this puts the edges of the words back. 0 is off.";
            case pSquash: return "Squashes the low, middle and high of the creature separately (a three-band compressor, after Matterize), so it gets dense and heavy instead of just louder. 0 is off. Slam raises it too.";
            case pPunch: return "Pushes the front of every word forward so the squash does not flatten the attacks. 0 is off. Slam raises it too.";
            case pCrunch: return "Adds a crunchy, aggressive edge to the middle of the voice, like Matterize's Crunch. 0 is off. Slam raises it too.";
            case pTracking: return "On: your pitch is tracked, so every shift stays clean and the voices follow you. Off: no pitch detection at all (saves CPU). The pitch and the voices become fixed shifts from your input as it is (Input behaves as Instrument), the sub is shifted not sung, and the Construct stops locking to its monotone. Same result whatever you play.";
            case pSlam: return "One control for intensity: it raises Squash, Punch and Crunch together and pushes the sound into the ceiling, so the creature hits like a wall. 0 is off. The ceiling still holds the top.";
            default: return "";
        }
    }
}
