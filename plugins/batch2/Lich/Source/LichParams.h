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
        // 1.18: mix-ready (appended; sessions that never had them get these defaults)
        pLeveler, pPolish, pGlue, pWeight,
        // 2.0.0: how alive the creature is (appended)
        pOrganic,
        // 3.2.0: the Beast (your own animal recordings under the voice) and vowels that move the creature's resonances (appended)
        pBeast, pBeastSound, pBeastFollow, pBeastShape, pBeastPitch, pMouth,
        // 3.4.0: which modules' Tier / Size share is switched off by their power button (bits: Growl, Sub, Doubles, Harmony, Second Voice; appended, hidden)
        pMacroMute,
        kNumParams
    };

    enum Command { cmdRestore = 0, cmdArm = 1 };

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
    inline const char* const kBeastSounds[] = { "Sound 1", "Sound 2", "Sound 3", "Sound 4", "Cycle" };
    inline const char* const kGrowlTypes[] = { "Vocal Fry", "Death Growl", "Roar", "Gargle", "Hiss" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("creature", "Creature",    kCreatures, 2),
        sk::cont   ("pitch",    "Pitch",       -24.0f, 12.0f, 0.1f, -5.0f, 1, "st"),
        sk::cont   ("throat",   "Throat",      -12.0f, 12.0f, 0.1f, -3.0f, 1, "st"),
        sk::cont   ("ribcage",  "Ribcage",     0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("rasp",     "Rasp",        0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont   ("dead",     "The Dead",    0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("rot",      "Rot",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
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
        sk::cont   ("leveler",  "Leveler",     0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("polish",   "Polish",      0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont   ("glue",     "Glue",        0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("weight",   "Weight",      0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("organic",  "Organic",     0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("beast",    "Beast",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("beastsnd", "Beast Sound", kBeastSounds, 4),
        sk::cont   ("beastfol", "Beast Follow", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("beastshp", "Beast Shape", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("beastpit", "Beast Pitch", -24.0f, 12.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont   ("mouth",    "Mouth",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        { "macroMute", "Tier Mute", 0.0f, 31.0f, 1.0f, 0.0f, 0, "", 0, nullptr, 0, 0.0f, false, false },   // saved, hidden from automation
    };

    // 1.18: remade for mix-ready use. Creature voices as games make them: a pitch and throat shift, a chest, a little grit, a sub under
    // it, weight, glue and a limiter; layers (Dead, Doubles, Second, Harmony) only where the creature needs a crowd or a second mouth.
    // Every preset starts from the clean base below (no Rot, no Dead unless named), then lists what it changes. Levels are matched by
    // Auto Level; the few Output trims are for the presets that are meant to be a little smaller or bigger.
    inline const std::vector<sk::Preset>& presets()
    {
        using V = std::vector<std::pair<int, float>>;
        auto mk = [] (const char* name, V v)
        {
            V all { { pRot, 0 }, { pDead, 0 }, { pRasp, 0 }, { pRibcage, 35 } };
            all.insert (all.end(), v.begin(), v.end());
            return sk::Preset { name, all };
        };
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            // ---- Small and quick: goblins, imps
            mk ("Goblin: Scrapper",        { { pCreature, 8 }, { pPitch, 5 }, { pThroat, 4 }, { pRibcage, 10 }, { pRasp, 30 }, { pGrowl, 20 }, { pGrowlType, 0 }, { pMouth, 70 }, { pDeEss, 55 }, { pLeveler, 70 } }),
            mk ("Goblin: Chieftain",       { { pCreature, 8 }, { pPitch, -2 }, { pThroat, -1 }, { pRibcage, 42 }, { pRasp, 28 }, { pSub, 22 }, { pWeight, 40 }, { pGrowl, 28 }, { pGrowlType, 3 }, { pMouth, 90 }, { pGlue, 50 }, { pGate, -58 } }),
            mk ("Imp: Cackler",            { { pCreature, 8 }, { pPitch, 10 }, { pThroat, 10 }, { pRibcage, 5 }, { pRasp, 25 }, { pDoubles, 35 }, { pDoubleCount, 3 }, { pLoose, 30 }, { pTremble, 20 }, { pTrembleRate, 7.5f }, { pMouth, 80 }, { pDeEss, 60 } }),
            mk ("Gremlin: Swarm",          { { pCreature, 8 }, { pPitch, 2 }, { pThroat, 2 }, { pRibcage, 20 }, { pRasp, 18 }, { pDoubles, 80 }, { pDoubleCount, 8 }, { pLoose, 90 }, { pWidth, 100 }, { pChorus, 25 }, { pMouth, 65 }, { pLeveler, 70 }, { pDeEss, 55 } }),
            // ---- Orcs, trolls, ogres, giants
            mk ("Orc: Raw",                { { pCreature, 7 }, { pPitch, -1 }, { pThroat, 3 }, { pRibcage, 35 }, { pRasp, 55 }, { pGrowl, 55 }, { pGrowlType, 2 }, { pSub, 18 }, { pWeight, 35 }, { pOrganic, 100 }, { pMouth, 60 }, { pGlue, 50 } }),
            mk ("Orc: Brute Chief",        { { pCreature, 7 }, { pPitch, -11 }, { pThroat, -11 }, { pRibcage, 75 }, { pRasp, 45 }, { pGrowl, 65 }, { pGrowlType, 1 }, { pSub, 25 }, { pWeight, 55 }, { pOrganic, 85 }, { pTier, 1 }, { pMouth, 50 }, { pGlue, 55 } }),
            mk ("Orc: Shaman Chant",       { { pCreature, 7 }, { pPitch, -2 }, { pRibcage, 80 }, { pPolish, 35 }, { pRasp, 30 }, { pGrowl, 25 }, { pGrowlType, 3 }, { pSub, 8 }, { pDead, 18 }, { pOrganic, 90 }, { pHarmony, 25 }, { pInterval, 1 }, { pEnv, 2 }, { pThroat, 7 }, { pDoubles, 35 }, { pDoubleCount, 2 }, { pMouth, 55 }, { pLeveler, 75 }, { pDeEss, 50 }, { pGate, -62 } }),
            mk ("Orc: Grunt",              { { pCreature, 7 }, { pPitch, -4 }, { pThroat, -5 }, { pRibcage, 45 }, { pRasp, 70 }, { pGrowl, 20 }, { pGrowlType, 1 }, { pSub, 25 }, { pWeight, 45 }, { pMouth, 85 }, { pDeEss, 15 }, { pTremble, 30 }, { pTrembleRate, 6 } }),
            mk ("Orc: Warlord",            { { pCreature, 7 }, { pPitch, -6 }, { pThroat, -6 }, { pRibcage, 60 }, { pRasp, 30 }, { pGrowl, 38 }, { pGrowlType, 1 }, { pSub, 32 }, { pWeight, 40 }, { pTier, 1 }, { pPolish, 30 }, { pClarity, 40 }, { pMouth, 25 }, { pEcho, 14 }, { pEchoTime, 300 }, { pLeveler, 70 }, { pGlue, 50 } }),
            mk ("Troll: Cave Dweller",     { { pCreature, 7 }, { pPitch, -13 }, { pThroat, -11 }, { pRibcage, 70 }, { pRasp, 30 }, { pGrowl, 55 }, { pGrowlType, 3 }, { pSub, 60 }, { pWeight, 65 }, { pEnv, 1 }, { pSize, 2 }, { pBeast, 25 }, { pBeastSound, 0 }, { pBeastPitch, -6 }, { pMouth, 40 } }),
            mk ("Giant: Mountain",         { { pCreature, 7 }, { pPitch, -4 }, { pThroat, -3 }, { pRibcage, 60 }, { pRasp, 8 }, { pSub, 45 }, { pWeight, 55 }, { pSize, 3 }, { pEnv, 4 }, { pEcho, 18 }, { pEchoTime, 520 }, { pEchoFb, 35 }, { pMouth, 35 }, { pGlue, 55 }, { pGate, -62 } }),
            // ---- Demons
            mk ("Demon: Lesser",           { { pCreature, 5 }, { pPitch, -2 }, { pThroat, 6 }, { pRibcage, 32 }, { pRasp, 38 }, { pGrowl, 22 }, { pGrowlType, 0 }, { pHarmony, 40 }, { pInterval, 0 }, { pWeight, 30 }, { pMouth, 55 }, { pDeEss, 45 } }),
            mk ("Demon: Pit Lord",         { { pCreature, 5 }, { pPitch, -9 }, { pThroat, -3 }, { pHex, 25 }, { pHexFreq, 70 }, { pRibcage, 70 }, { pRasp, 38 }, { pGrowl, 35 }, { pGrowlType, 2 }, { pSub, 30 }, { pWeight, 40 }, { pSecond, 11 }, { pSecondPitch, -12 }, { pSecondLevel, 55 }, { pDead, 20 }, { pOrganic, 85 }, { pMouth, 45 }, { pBeast, 20 }, { pBeastSound, 1 }, { pBeastPitch, -8 } }),
            mk ("Demon: Archdemon",        { { pCreature, 5 }, { pPitch, -4 }, { pThroat, 0 }, { pRibcage, 65 }, { pRasp, 30 }, { pGrowl, 30 }, { pGrowlType, 1 }, { pSub, 35 }, { pWeight, 50 }, { pSize, 3 }, { pTier, 2 }, { pDead, 25 }, { pEnv, 1 }, { pMouth, 40 }, { pGlue, 55 } }),
            mk ("Demon: Whispering Tempter", { { pCreature, 5 }, { pPitch, -3 }, { pThroat, -1 }, { pRibcage, 40 }, { pRasp, 5 }, { pDead, 40 }, { pMix, 85 }, { pEcho, 20 }, { pEchoTime, 450 }, { pEchoFb, 40 }, { pMouth, 70 }, { pDeEss, 70 }, { pLeveler, 80 }, { pGate, -66 } }),
            mk ("Demon: Possessed Host",   { { pCreature, 5 }, { pPitch, 2 }, { pThroat, 1 }, { pRibcage, 30 }, { pRasp, 15 }, { pSecond, 6 }, { pSecondPitch, -12 }, { pSecondLevel, 55 }, { pPossess, 40 }, { pMouth, 55 }, { pLeveler, 70 }, { pGate, -60 } }),
            // ---- Dragons
            mk ("Dragon: Young Wyrm",      { { pCreature, 6 }, { pPitch, -5 }, { pThroat, -3 }, { pRibcage, 55 }, { pRasp, 25 }, { pGrowl, 35 }, { pGrowlType, 2 }, { pSub, 25 }, { pWeight, 40 }, { pBeast, 30 }, { pBeastSound, 2 }, { pBeastPitch, -5 }, { pMouth, 45 }, { pGlue, 50 } }),
            mk ("Dragon: Ancient",         { { pCreature, 6 }, { pPitch, -12 }, { pThroat, -9 }, { pRibcage, 78 }, { pRasp, 20 }, { pGrowl, 42 }, { pGrowlType, 2 }, { pSub, 50 }, { pWeight, 55 }, { pSize, 3 }, { pEnv, 1 }, { pBeast, 40 }, { pBeastSound, 3 }, { pBeastPitch, -12 }, { pMouth, 40 }, { pGlue, 55 } }),
            mk ("Dragon: Speaking",        { { pCreature, 6 }, { pPitch, -9 }, { pThroat, -7 }, { pRibcage, 62 }, { pRasp, 4 }, { pSub, 30 }, { pWeight, 40 }, { pDead, 18 }, { pEcho, 15 }, { pEchoTime, 420 }, { pBeast, 20 }, { pBeastSound, 3 }, { pBeastFollow, 80 }, { pMouth, 60 }, { pLeveler, 75 }, { pDeEss, 50 } }),
            // ---- The undead
            mk ("Lich: Archlich",          { { pCreature, 2 }, { pPitch, -7 }, { pThroat, -9 }, { pRibcage, 65 }, { pRasp, 10 }, { pDead, 32 }, { pSub, 30 }, { pWeight, 35 }, { pEcho, 22 }, { pEchoTime, 380 }, { pEchoFb, 35 }, { pMouth, 55 }, { pDecay, 1 }, { pLeveler, 70 }, { pGlue, 45 }, { pGate, -62 } }),
            mk ("Lich: Tomb King",         { { pCreature, 2 }, { pPitch, -8 }, { pThroat, -4 }, { pRibcage, 70 }, { pRasp, 0 }, { pDead, 62 }, { pSub, 35 }, { pWeight, 40 }, { pTier, 2 }, { pEnv, 0 }, { pMouth, 50 }, { pDecay, 1 }, { pGlue, 50 } }),
            mk ("Ghoul: Crypt Feeder",     { { pCreature, 0 }, { pPitch, -4 }, { pThroat, 1 }, { pRibcage, 30 }, { pRasp, 28 }, { pGrowl, 32 }, { pGrowlType, 3 }, { pTremble, 18 }, { pTrembleRate, 7.5f }, { pMouth, 75 }, { pDeEss, 50 }, { pGate, -56 } }),
            mk ("Zombie: Shambler",        { { pCreature, 4 }, { pPitch, -4 }, { pThroat, 0 }, { pRibcage, 38 }, { pRasp, 20 }, { pRot, 14 }, { pGrowl, 25 }, { pGrowlType, 3 }, { pMouth, 70 }, { pDecay, 1 }, { pLeveler, 55 } }),
            mk ("Revenant: Fallen Knight", { { pCreature, 4 }, { pPitch, -5 }, { pThroat, 0 }, { pRibcage, 45 }, { pRasp, 6 }, { pDead, 22 }, { pHarmony, 22 }, { pInterval, 4 }, { pSub, 15 }, { pWeight, 30 }, { pEnv, 2 }, { pMouth, 50 }, { pLeveler, 70 }, { pGlue, 45 } }),
            mk ("Wraith: Haunting",        { { pCreature, 1 }, { pPitch, -1 }, { pThroat, 3 }, { pRibcage, 18 }, { pDead, 55 }, { pSpirit, 28 }, { pChorus, 30 }, { pChorusRate, 0.35f }, { pEcho, 28 }, { pEchoTime, 540 }, { pEchoFb, 40 }, { pOutput, 2 }, { pMouth, 40 }, { pDeEss, 55 }, { pLeveler, 75 }, { pGate, -64 } }),
            mk ("Ghost: Whisper",          { { pCreature, 1 }, { pPitch, 2 }, { pThroat, 5 }, { pRibcage, 10 }, { pDead, 35 }, { pGrowl, 55 }, { pGrowlType, 4 }, { pMix, 85 }, { pEcho, 20 }, { pEchoTime, 620 }, { pEchoFb, 40 }, { pOutput, 3 }, { pMouth, 55 }, { pDeEss, 65 }, { pLeveler, 80 }, { pGate, -68 } }),
            mk ("Banshee: Wail",           { { pCreature, 3 }, { pPitch, 7 }, { pThroat, 3 }, { pRibcage, 8 }, { pDead, 30 }, { pSpirit, 40 }, { pTremble, 35 }, { pTrembleRate, 6.0f }, { pHarmony, 25 }, { pInterval, 2 }, { pMouth, 45 }, { pDeEss, 60 }, { pLeveler, 70 } }),
            // ---- Machines, insects, things from outside
            mk ("Golem: Stone Guardian",   { { pCreature, 11 }, { pPitch, -9 }, { pThroat, -6 }, { pRibcage, 55 }, { pSub, 35 }, { pWeight, 45 }, { pHex, 18 }, { pHexFreq, 85 }, { pEcho, 15 }, { pEchoTime, 180 }, { pEchoFb, 25 }, { pMouth, 25 } }),
            mk ("Construct: Sentinel",     { { pCreature, 11 }, { pPitch, -5 }, { pThroat, -3 }, { pRibcage, 40 }, { pWeight, 25 }, { pMouth, 20 }, { pTracking, 0 } }),
            mk ("Insectoid: Hive Drone",   { { pCreature, 9 }, { pPitch, 0 }, { pThroat, 3 }, { pRibcage, 6 }, { pRasp, 20 }, { pDoubles, 40 }, { pDoubleCount, 4 }, { pLoose, 35 }, { pMouth, 65 }, { pBeast, 25 }, { pBeastSound, 4 }, { pBeastPitch, 4 } }),
            mk ("Insectoid: Hive Queen",   { { pCreature, 9 }, { pPitch, -5 }, { pThroat, -2 }, { pRibcage, 20 }, { pSub, 25 }, { pWeight, 30 }, { pSecond, 10 }, { pSecondPitch, -12 }, { pSecondLevel, 35 }, { pSize, 2 }, { pMouth, 70 }, { pBeast, 35 }, { pBeastSound, 4 }, { pBeastPitch, 0 }, { pLeveler, 70 } }),
            mk ("Eldritch: Elder Thing",   { { pCreature, 10 }, { pPitch, -5 }, { pThroat, -2 }, { pRibcage, 40 }, { pDead, 62 }, { pSub, 30 }, { pWeight, 35 }, { pHex, 35 }, { pHexFreq, 150 }, { pSecond, 11 }, { pSecondPitch, -12 }, { pSecondLevel, 40 }, { pEnv, 2 }, { pMouth, 40 }, { pDecay, 2 }, { pGlue, 50 }, { pGate, -62 } }),
            mk ("Eldritch: Murmuring Voices", { { pCreature, 10 }, { pPitch, -2 }, { pThroat, 2 }, { pRibcage, 25 }, { pDead, 50 }, { pSpirit, 25 }, { pChorus, 30 }, { pPreWhisper, 25 }, { pMouth, 55 }, { pDeEss, 55 }, { pLeveler, 75 }, { pGate, -66 } }),
            // ---- Game: tiers, places, idles
            mk ("Game: Minion Attack",     { { pCreature, 0 }, { pPitch, 3 }, { pThroat, 1 }, { pRibcage, 20 }, { pRasp, 45 }, { pGrowl, 38 }, { pGrowlType, 1 }, { pVary, 55 }, { pEnv, 2 }, { pMouth, 60 }, { pLeveler, 65 }, { pDeEss, 50 } }),
            mk ("Game: Elite Pain",        { { pCreature, 4 }, { pPitch, 1 }, { pThroat, 2 }, { pRibcage, 30 }, { pRasp, 32 }, { pTier, 1 }, { pVary, 45 }, { pEnv, 0 }, { pMouth, 55 }, { pLeveler, 65 }, { pGlue, 45 } }),
            mk ("Game: Distant Warning",   { { pCreature, 3 }, { pPitch, 3 }, { pThroat, 3 }, { pRibcage, 12 }, { pSpirit, 25 }, { pDistance, 40 }, { pEnv, 3 }, { pOutput, 7 }, { pMouth, 45 }, { pLeveler, 70 }, { pDeEss, 55 } }),
            mk ("Game: Sleeping Troll",    { { pCreature, 7 }, { pPitch, -8 }, { pThroat, -6 }, { pRibcage, 55 }, { pSize, 2 }, { pIdle, 4 }, { pIdleLevel, 60 }, { pEnv, 1 }, { pGrowl, 25 }, { pGrowlType, 3 }, { pMouth, 40 }, { pBeast, 25 }, { pBeastSound, 0 }, { pBeastPitch, -8 }, { pGate, -66 } }),
            mk ("Game: Crypt Breather",    { { pCreature, 3 }, { pPitch, -3 }, { pThroat, 0 }, { pRibcage, 20 }, { pRasp, 8 }, { pIdle, 2 }, { pIdleLevel, 18 }, { pEnv, 0 }, { pDistance, 15 }, { pOutput, 3 }, { pMouth, 45 }, { pGate, -64 }, { pLeveler, 50 }, { pDeEss, 30 } }),
            // ---- 3.5: the controls the older presets never touched (Beast, Mouth, the dynamics stages, Rot Over Time, Sub Octave)
            mk ("Beast: Wolf Under The Voice", { { pCreature, 7 }, { pPitch, -3 }, { pThroat, -2 }, { pRibcage, 50 }, { pBeast, 55 }, { pBeastSound, 0 }, { pBeastFollow, 80 }, { pBeastShape, 70 }, { pBeastPitch, -4 }, { pMouth, 65 }, { pGrowl, 30 }, { pGrowlType, 1 } }),
            mk ("Beast: Cycling Hounds",       { { pCreature, 8 }, { pPitch, -6 }, { pRibcage, 55 }, { pBeast, 70 }, { pBeastSound, 4 }, { pBeastFollow, 60 }, { pBeastShape, 50 }, { pBeastPitch, -8 }, { pMouth, 40 }, { pDoubles, 30 }, { pDoubleCount, 3 }, { pSub, 20 } }),
            mk ("Crypt: Rotting Lich",         { { pCreature, 3 }, { pPitch, -4 }, { pThroat, -2 }, { pDead, 45 }, { pRot, 40 }, { pDecay, 1 }, { pSub, 30 }, { pSubOct, 1 }, { pWeight, 40 }, { pEcho, 15 }, { pEchoTime, 460 }, { pEchoFb, 40 }, { pGate, -55 } }),
            mk ("Crypt: Fast Decay",           { { pCreature, 3 }, { pPitch, 4 }, { pThroat, 3 }, { pDead, 35 }, { pRot, 60 }, { pDecay, 2 }, { pRasp, 20 }, { pDeEss, 60 }, { pGate, -50 }, { pMouth, 15 } }),
            mk ("Game: Boss Scream, Hot",      { { pCreature, 4 }, { pPitch, -7 }, { pThroat, -5 }, { pRibcage, 65 }, { pRasp, 45 }, { pGrowl, 55 }, { pGrowlType, 2 }, { pSquash, 25 }, { pPunch, 25 }, { pCrunch, 12 }, { pSlam, 12 }, { pLeveler, 75 }, { pGlue, 55 }, { pSub, 30 }, { pSubOct, 0 }, { pTier, 1 }, { pOutput, -11 } }),
            mk ("Game: Dialogue Creature, Clear", { { pCreature, 2 }, { pPitch, -2 }, { pThroat, -1 }, { pRibcage, 30 }, { pClarity, 60 }, { pCreatureAmt, 70 }, { pDeEss, 65 }, { pLeveler, 80 }, { pGlue, 30 }, { pGate, -65 }, { pMouth, 70 } }),
            mk ("Instrument: Cello As A Beast", { { pInput, 1 }, { pCreature, 6 }, { pPitch, -10 }, { pThroat, -6 }, { pRibcage, 75 }, { pOutput, -5 }, { pTracking, 0 }, { pBeast, 40 }, { pBeastSound, 2 }, { pBeastFollow, 40 }, { pBeastShape, 60 }, { pSub, 25 }, { pSubOct, 1 }, { pSquash, 25 }, { pGlue, 50 } }),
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
            case pGate: return "Below this level the input is silenced. Polish also closes the gaps by itself, following your room's noise.";
            case pDeEss: return "Softens harsh S and SH sounds before they're turned into a creature.";
            case pAutoLevel: return "Keeps the creature as loud as your voice (a little above it, measured the way the ear hears loudness, so a deep creature is not quieter than a thin one), whatever the settings.";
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
            case pLeveler: return "Rides your level before the creature hears it, so a quiet take and a loud one give the same creature (it also keeps the growl and the chest steady). Slow, so words keep their shape. 0 is off.";
            case pPolish: return "Clean-up: closes the gaps so room noise and breaths do not become monsters (it learns how noisy your room is), takes the hiss and fizz off the airy layers (Spirit, whispers, Hiss, Idle), softens Rot's bit crushing and the top of the wet voice. 0 is the old, noisier sound.";
            case pGlue: return "Glue compression on the creature, after the layers: pulls the loud syllables toward the quiet ones so the voice sits steady in a mix. 0 is off.";
            case pBeast: return "Your own animal recordings under the voice (load up to four on the BEAST stage: pigs, lions, seals, walrus, your own snarls). They play only while you speak, as loud as you are, bend with your pitch and take on the shape of your words.";
            case pBeastSound: return "Which loaded recording the Beast plays. Cycle takes the next one at every new phrase.";
            case pBeastFollow: return "How far the Beast bends with the rises and falls of your pitch (0: it keeps its own pitch).";
            case pBeastShape: return "How much the Beast takes on the shape of your words (0: the raw animal, following only your loudness; 100: it says your vowels).";
            case pBeastPitch: return "Moves the Beast's recordings up or down.";
            case pMouth: return "The creature's resonances move with your vowels (ah, ee, oo), the way a real mouth moves, instead of staying fixed. 0 is the old, fixed tone.";
            case pOrganic: return "How alive the creature is. Every re-spoken pulse gets the small unevenness a real throat has (a fraction of a percent in its timing, a few percent in its level), the pitch wanders a little, and the sub is made mostly of your own voice dropped an octave instead of a clean sine. 0 is the old, steadier sound; 100 is rough and living.";
            case pWeight: return "Bass weight: a little body low down and harmonics on the bass, so the low voice is heard on small speakers too (it follows your level). 0 is off.";
            case pSlam: return "One control for intensity: it raises Squash, Punch and Crunch together and pushes the sound into the ceiling, so the creature hits like a wall. 0 is off. The ceiling still holds the top.";
            default: return "";
        }
    }
}
