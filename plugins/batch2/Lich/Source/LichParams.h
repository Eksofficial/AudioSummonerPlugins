#pragma once

// Lich 4 parameter table, presets and help.
//
// 4.0.0: 34 parameters in place of 67. Parameters that still mean the same keep their id, so automation of them still works; the ids of the
// ones that went are not used again. A session or a user preset of 3.x is translated by upgrade() below (it has no "clean").

#include "SkParams.h"
#include <functional>

namespace lch
{
    enum ParamIndex
    {
        pCreature,
        // voice
        pPitch, pSize, pChest, pAlive,
        // throat
        pGrowl, pGrowlType, pBreath,
        // others
        pUnder, pUnderDepth, pPack, pPackCount, pPackPitch, pLoose, pWidth,
        // place
        pRoom, pRoomAmount, pDistance, pEcho, pEchoTime, pEchoRepeats,
        // out
        pMix, pOutput, pCeiling,
        // what you feed it, takes, and the creature between words
        pInput, pClean, pVary, pIdle, pIdleLevel,
        // the Beast (your own recordings)
        pBeast, pBeastSound, pBeastFollow, pBeastShape, pBeastPitch,
        kNumParams
    };

    enum Command { cmdArm = 1 };

    inline constexpr int kNumCreatures = 12;
    inline const char* const kCreatures[]  = { "Ghoul", "Wraith", "Lich", "Banshee", "Revenant", "Demon",
                                               "Dragon", "Orc", "Goblin", "Insectoid", "Eldritch", "Construct" };
    inline const char* const kGrowlTypes[] = { "Growl", "Snarl", "Rattle", "Wet" };
    inline const char* const kDepths[]     = { "1 Oct", "Wide", "2 Oct" };
    inline const char* const kPackPitches[] = { "Unison", "Octave", "Low Fourths", "Scatter" };
    inline const char* const kRooms[]      = { "Tomb", "Cave", "Hall", "Forest", "Open" };
    inline const char* const kIdles[]      = { "Off", "Breath", "Wheeze", "Purr", "Snore" };
    inline const char* const kInputs[]     = { "Voice", "Anything Else" };
    inline const char* const kBeastSounds[] = { "Sound 1", "Sound 2", "Sound 3", "Sound 4", "Cycle" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("creature", "Creature",    kCreatures, 2),
        sk::cont   ("pitch",    "Pitch",       -24.0f, 12.0f, 0.1f, -5.0f, 1, "st"),
        sk::cont   ("throat",   "Size",        -12.0f, 12.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont   ("ribcage",  "Chest",       0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("organic",  "Alive",       0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("growl",    "Growl",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("growlKind", "Growl Kind", kGrowlTypes, 0),
        sk::cont   ("breath",   "Breath",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("sub",      "Under",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("underDepth", "Under Depth", kDepths, 0),
        sk::cont   ("doubles",  "Pack",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("packCount", "How Many",   1.0f, 6.0f, 1.0f, 3.0f, 0, ""),
        sk::choice ("packPitch", "Pack Pitch", kPackPitches, 0),
        sk::cont   ("loose",    "Loose",       0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("width",    "Spread",      0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::choice ("env",      "Room Kind",   kRooms, 0),
        sk::cont   ("roomAmt",  "Room",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("distance", "Distance",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("echo",     "Echo",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("echoTime", "Echo Time",   40.0f, 1200.0f, 1.0f, 380.0f, 0, "ms", 300.0f),
        sk::cont   ("echoFb",   "Echo Repeats", 0.0f, 90.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("mix",      "Mix",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",   "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",     -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("input",    "Input",       kInputs, 0),
        sk::cont   ("clean",    "Clean",       0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("vary",     "Variation",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("idle",     "Idle",        kIdles, 0),
        sk::cont   ("idleLvl",  "Idle Level",  0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("beast",    "Beast",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("beastsnd", "Beast Sound", kBeastSounds, 4),
        sk::cont   ("beastfol", "Beast Follow", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("beastshp", "Beast Shape", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("beastpit", "Beast Pitch", -24.0f, 12.0f, 0.1f, 0.0f, 1, "st"),
    };

    //==========================================================================
    // 4.1.0: each creature's own voice. Picking a creature in the window sets these 13 controls (the tone alone was hard to hear); Room,
    // Distance, Echo, the Beast, Mix and the rest stay where you have them. Presets, sessions and host automation of Creature set nothing extra.
    inline constexpr int kNumVoiceParams = 13;
    inline const int kVoiceParams[kNumVoiceParams] = { pPitch, pSize, pChest, pAlive, pGrowl, pGrowlType, pBreath,
                                                       pUnder, pUnderDepth, pPack, pPackCount, pPackPitch, pLoose };
    inline const float* creatureVoice (int c)
    {
        static const float v[kNumCreatures][kNumVoiceParams] =
        {   // pitch  size chest alive growl kind breath under depth pack count packPitch loose
            {  -1.0f,  3.0f, 10.0f,  90.0f, 75.0f, 3.0f, 25.0f,  0.0f, 0.0f,  0.0f, 3.0f, 0.0f, 40.0f },   // Ghoul: small, wet, rasping
            {   0.0f,  1.5f,  0.0f,  50.0f,  0.0f, 0.0f, 75.0f,  0.0f, 0.0f, 55.0f, 4.0f, 0.0f, 85.0f },   // Wraith: mostly air, scattered
            {  -6.0f, -1.0f, 35.0f,  15.0f,  0.0f, 0.0f, 25.0f, 45.0f, 0.0f, 22.0f, 2.0f, 0.0f, 60.0f },   // Lich: low, dry, a second throat
            {  10.0f,  1.0f,  0.0f, 100.0f,  0.0f, 0.0f, 25.0f,  0.0f, 0.0f, 60.0f, 3.0f, 0.0f, 70.0f },   // Banshee: high, wavering, several
            {  -3.0f, -0.5f, 55.0f,  10.0f, 40.0f, 2.0f, 10.0f,  0.0f, 0.0f, 20.0f, 1.0f, 0.0f,  0.0f },   // Revenant: hollow, creaking
            {  -5.0f, -3.0f, 65.0f,  45.0f, 45.0f, 1.0f,  0.0f, 85.0f, 0.0f,  0.0f, 3.0f, 0.0f, 40.0f },   // Demon: snarl over an octave below
            {  -9.0f, -6.0f,100.0f,  60.0f, 60.0f, 2.0f, 50.0f, 30.0f, 1.0f,  0.0f, 3.0f, 0.0f, 40.0f },   // Dragon: huge, breathy rattle
            {  -4.0f, -3.0f, 70.0f,  55.0f, 80.0f, 0.0f,  8.0f,  0.0f, 0.0f,  0.0f, 3.0f, 0.0f, 40.0f },   // Orc: deep chest growl
            {   5.0f,  4.0f,  0.0f,  65.0f, 45.0f, 1.0f,  0.0f,  0.0f, 0.0f,  0.0f, 3.0f, 0.0f, 40.0f },   // Goblin: high, small, snarling
            {   0.0f, 11.0f,  0.0f,  10.0f, 95.0f, 2.0f, 40.0f,  0.0f, 0.0f, 35.0f, 4.0f, 1.0f, 60.0f },   // Insectoid: tiny, clicking
            {   2.0f,-10.0f, 20.0f, 100.0f,  0.0f, 0.0f, 45.0f, 30.0f, 2.0f, 80.0f, 6.0f, 3.0f, 80.0f },   // Eldritch: many mouths
            {  -4.0f, -1.0f, 20.0f,   0.0f,  0.0f, 0.0f,  0.0f,  0.0f, 0.0f,  0.0f, 3.0f, 0.0f, 40.0f },   // Construct: flat, one note
        };
        return v[c < 0 ? 0 : c >= kNumCreatures ? kNumCreatures - 1 : c];
    }

    // Every preset plays in full with nothing loaded: none of them sets the Beast.
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Goblin: Scrapper", { { pCreature, 8 }, { pPitch, 5 }, { pSize, 2 }, { pGrowl, 35 }, { pGrowlType, 1 }, { pChest, 5 }, { pAlive, 60 } } },
            { "Goblin: Chieftain", { { pCreature, 8 }, { pPitch, -4 }, { pSize, 1 }, { pGrowl, 75 }, { pGrowlType, 3 }, { pBreath, 12 }, { pChest, 60 }, { pAlive, 60 } } },
            { "Imp: Cackler", { { pCreature, 8 }, { pPitch, 9 }, { pSize, 2 }, { pGrowl, 12 }, { pGrowlType, 1 }, { pPack, 38 }, { pPackCount, 2 }, { pLoose, 55 }, { pChest, 0 }, { pAlive, 80 } } },
            { "Gremlin: Swarm", { { pCreature, 8 }, { pPitch, 4 }, { pSize, 1 }, { pGrowl, 15 }, { pGrowlType, 1 }, { pPack, 95 }, { pPackCount, 6 }, { pLoose, 95 }, { pWidth, 100 }, { pChest, 5 }, { pAlive, 70 } } },
            { "Orc: Raw", { { pCreature, 7 }, { pPitch, -2 }, { pSize, -2.5f }, { pGrowl, 75 }, { pChest, 50 }, { pBreath, 10 }, { pAlive, 60 } } },
            { "Orc: Brute Chief", { { pCreature, 7 }, { pPitch, -7 }, { pSize, -3 }, { pGrowl, 60 }, { pUnder, 28 }, { pChest, 70 }, { pAlive, 50 } } },
            { "Orc: Shaman Chant", { { pCreature, 7 }, { pPitch, -1 }, { pSize, -2 }, { pGrowl, 25 }, { pGrowlType, 2 }, { pPack, 75 }, { pPackCount, 2 }, { pPackPitch, 2 }, { pLoose, 10 }, { pWidth, 60 }, { pRoomAmount, 45 }, { pRoom, 2 }, { pChest, 55 }, { pAlive, 20 } } },
            { "Troll: Cave Dweller", { { pCreature, 7 }, { pPitch, -9 }, { pSize, -3 }, { pGrowl, 85 }, { pGrowlType, 3 }, { pUnder, 20 }, { pChest, 60 }, { pRoomAmount, 30 }, { pRoom, 1 }, { pAlive, 80 } } },
            { "Giant: Mountain", { { pCreature, 7 }, { pPitch, -8 }, { pSize, -4 }, { pUnder, 40 }, { pUnderDepth, 1 }, { pChest, 95 }, { pRoomAmount, 12 }, { pRoom, 4 }, { pEcho, 18 }, { pEchoTime, 520 }, { pAlive, 35 } } },
            { "Demon: Lesser", { { pCreature, 5 }, { pPitch, -1 }, { pSize, 1.5f }, { pGrowl, 30 }, { pGrowlType, 1 }, { pUnder, 85 }, { pChest, 20 }, { pAlive, 45 } } },
            { "Demon: Archdemon", { { pCreature, 5 }, { pPitch, -6 }, { pSize, -4 }, { pGrowl, 45 }, { pUnder, 55 }, { pUnderDepth, 1 }, { pPack, 25 }, { pPackCount, 2 }, { pPackPitch, 1 }, { pLoose, 30 }, { pChest, 75 }, { pRoomAmount, 25 }, { pAlive, 45 } } },
            { "Demon: Tempter", { { pCreature, 5 }, { pPitch, -4 }, { pSize, -1 }, { pBreath, 45 }, { pUnder, 25 }, { pChest, 35 }, { pRoomAmount, 12 }, { pRoom, 2 }, { pAlive, 50 } } },
            { "Dragon: Young", { { pCreature, 6 }, { pPitch, -4 }, { pSize, -4 }, { pGrowl, 65 }, { pGrowlType, 2 }, { pBreath, 50 }, { pChest, 45 }, { pAlive, 60 } } },
            { "Dragon: Ancient", { { pCreature, 6 }, { pPitch, -10 }, { pSize, -4 }, { pGrowl, 45 }, { pGrowlType, 2 }, { pBreath, 42 }, { pUnder, 30 }, { pUnderDepth, 1 }, { pChest, 100 }, { pRoomAmount, 22 }, { pRoom, 1 }, { pAlive, 60 } } },
            { "Lich: Archlich", { { pCreature, 2 }, { pPitch, -6 }, { pSize, -1 }, { pBreath, 30 }, { pUnder, 38 }, { pPack, 22 }, { pPackCount, 2 }, { pLoose, 60 }, { pRoomAmount, 35 }, { pAlive, 25 } } },
            { "Lich: Tomb King", { { pPitch, -5 }, { pSize, -4 }, { pUnder, 45 }, { pUnderDepth, 2 }, { pPack, 90 }, { pPackCount, 5 }, { pPackPitch, 1 }, { pLoose, 30 }, { pWidth, 90 }, { pBreath, 25 }, { pChest, 40 }, { pRoomAmount, 30 }, { pAlive, 20 } } },
            { "Ghoul: Crypt Feeder", { { pCreature, 0 }, { pPitch, -1 }, { pSize, 2 }, { pGrowl, 70 }, { pGrowlType, 3 }, { pBreath, 22 }, { pChest, 15 }, { pAlive, 90 } } },
            { "Zombie: Shambler", { { pCreature, 4 }, { pPitch, -4 }, { pSize, 0.5f }, { pGrowl, 80 }, { pGrowlType, 2 }, { pBreath, 50 }, { pChest, 15 }, { pAlive, 100 } } },
            { "Revenant: Fallen Knight", { { pCreature, 4 }, { pPitch, -4 }, { pSize, -0.5f }, { pBreath, 8 }, { pPack, 20 }, { pPackCount, 1 }, { pLoose, 0 }, { pChest, 45 }, { pRoomAmount, 18 }, { pRoom, 2 }, { pAlive, 15 } } },
            { "Wraith: Haunting", { { pCreature, 1 }, { pPitch, 0 }, { pSize, 1.5f }, { pBreath, 65 }, { pPack, 55 }, { pPackCount, 4 }, { pLoose, 85 }, { pWidth, 100 }, { pChest, 0 }, { pRoomAmount, 60 }, { pRoom, 1 }, { pAlive, 50 } } },
            { "Ghost: Whisper", { { pCreature, 1 }, { pPitch, 0 }, { pSize, 1 }, { pBreath, 100 }, { pChest, 0 }, { pRoomAmount, 12 }, { pRoom, 2 }, { pAlive, 0 } } },
            { "Banshee: Wail", { { pCreature, 3 }, { pPitch, 7 }, { pSize, 1 }, { pBreath, 22 }, { pPack, 60 }, { pLoose, 70 }, { pWidth, 100 }, { pChest, 0 }, { pRoomAmount, 50 }, { pRoom, 1 }, { pAlive, 100 } } },
            { "Golem: Stone", { { pCreature, 4 }, { pPitch, -9 }, { pSize, -2 }, { pGrowl, 45 }, { pGrowlType, 2 }, { pUnder, 20 }, { pChest, 85 }, { pAlive, 0 }, { pEcho, 12 }, { pEchoTime, 95 }, { pEchoRepeats, 10 } } },
            { "Construct: Sentinel", { { pCreature, 11 }, { pPitch, -4 }, { pSize, -1 }, { pChest, 20 }, { pAlive, 0 } } },
            { "Insectoid: Drone", { { pCreature, 9 }, { pPitch, 2 }, { pSize, 4 }, { pGrowl, 95 }, { pGrowlType, 2 }, { pBreath, 25 }, { pChest, 0 } } },
            { "Insectoid: Hive Queen", { { pCreature, 9 }, { pPitch, -3 }, { pSize, 2 }, { pGrowl, 60 }, { pGrowlType, 2 }, { pPack, 65 }, { pPackCount, 4 }, { pPackPitch, 1 }, { pLoose, 60 }, { pWidth, 100 }, { pChest, 15 } } },
            { "Eldritch: Many Mouths", { { pCreature, 10 }, { pPitch, 2 }, { pSize, -7 }, { pUnder, 20 }, { pPack, 80 }, { pPackCount, 6 }, { pPackPitch, 3 }, { pLoose, 80 }, { pWidth, 100 }, { pBreath, 25 }, { pChest, 20 }, { pRoomAmount, 40 }, { pRoom, 1 }, { pAlive, 100 } } },
            { "Game: Attack Bark", { { pCreature, 0 }, { pPitch, 1 }, { pSize, -1 }, { pGrowl, 90 }, { pGrowlType, 1 }, { pVary, 60 }, { pAlive, 60 } } },
            { "Game: Clear Dialogue", { { pCreature, 2 }, { pPitch, -3 }, { pSize, -2 }, { pGrowl, 12 }, { pAlive, 35 } } },
            { "Game: Distant Warning", { { pCreature, 7 }, { pPitch, 1 }, { pSize, -1 }, { pGrowl, 25 }, { pGrowlType, 1 }, { pPack, 35 }, { pPackCount, 2 }, { pLoose, 60 }, { pDistance, 45 }, { pRoom, 3 }, { pAlive, 50 } } },
        };
        return p;
    }

    //==========================================================================
    // 3.x to 4: the nearest new setting for every old one. get (id, fallback) reads a value of the old session (the fallback is 3.x's own
    // default); v is filled with all of the new values. The new Lich has another voice, so an old session does not sound the same.
    inline void upgrade (const std::function<double (const char*, double)>& get, float* v)
    {
        for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        auto to = [v] (int p, double x) { v[p] = (float) std::max ((double) kParams[p].lo, std::min ((double) kParams[p].hi, x)); };
        for (int p : { (int) pCreature, (int) pWidth, (int) pMix, (int) pOutput, (int) pCeiling, (int) pLoose, (int) pRoom, (int) pDistance, (int) pEcho, (int) pEchoTime,
                       (int) pInput, (int) pVary, (int) pIdle, (int) pIdleLevel, (int) pBeast, (int) pBeastSound, (int) pBeastFollow, (int) pBeastShape, (int) pBeastPitch })
            to (p, get (kParams[p].id, kParams[p].def));
        to (pEchoRepeats, get ("echoFb", 40.0));
        const int size = std::max (0, std::min (3, (int) std::lround (get ("size", 1.0)))), tier = std::max (0, std::min (2, (int) std::lround (get ("tier", 0.0))));
        static const double sp[4] = { 4.0, 0.0, -4.0, -9.0 }, st[4] = { 4.0, 0.0, -4.0, -8.0 }, sr[4] = { -15.0, 0.0, 10.0, 25.0 }, ss[4] = { 0.0, 0.0, 10.0, 30.0 };
        static const double tg[3] = { 0.0, 10.0, 20.0 }, ts[3] = { 0.0, 25.0, 45.0 }, td[3] = { 0.0, 15.0, 35.0 };
        to (pPitch, get ("pitch", -5.0) + sp[size]);
        to (pSize, get ("throat", -3.0) + st[size]);
        to (pChest, get ("ribcage", 35.0) + sr[size]);
        to (pAlive, get ("organic", 60.0) * 0.7);
        // Growl and Rasp are one now. Old kinds: Vocal Fry, Death Growl, Roar, Gargle, Hiss
        const double growl = get ("growl", 0.0) + tg[tier], rasp = get ("rasp", 15.0);
        const int kind = std::max (0, std::min (4, (int) std::lround (get ("growlType", 1.0))));
        static const int kinds[5] = { 2, 0, 1, 3, 0 };
        const bool hiss = kind == 4 && growl > 0.5;
        to (pGrowl, std::max (hiss ? 0.0 : growl, rasp * 0.6));
        to (pGrowlType, growl > 0.5 ? kinds[kind] : 0);
        to (pBreath, std::max (hiss ? growl : 0.0, get ("spirit", 0.0) * 0.6));
        // Under: the Sub, or the second voice
        const bool second = get ("second", 0.0) > 0.5;
        const double secSt = get ("secPitch", -12.0), secLvl = second && secSt < -5.0 ? get ("secLevel", 60.0) : 0.0;
        to (pUnder, std::max (get ("sub", 0.0) + ts[tier] + ss[size], secLvl));
        to (pUnderDepth, get ("subOct", 0.0) > 0.5 ? 2 : (secLvl > 0.5 ? 1 : 0));
        // Pack: the doubles, the dead, the harmony
        const double dbl = get ("doubles", 0.0) + td[tier], dead = get ("dead", 30.0) + td[tier] * 0.5, harm = get ("harmony", 0.0);
        to (pPack, std::max (dbl, std::max (dead * 0.6, harm)));
        to (pPackCount, dbl > 0.5 ? std::min (6.0, get ("dblCount", 4.0)) : (harm > dead * 0.6 ? 2.0 : 4.0));
        const int iv = (int) std::lround (get ("interval", 1.0));
        to (pPackPitch, harm > 0.5 && harm >= dbl ? (iv == 0 || iv == 5 ? 1 : iv == 1 || iv == 4 ? 2 : 3) : 0);
        static const double rooms[5] = { 0.0, 30.0, 20.0, 14.0, 5.0 };
        to (pRoomAmount, rooms[std::max (0, std::min (4, (int) std::lround (get ("env", 0.0))))] + dead * 0.3);
        if (get ("tracking", 1.0) < 0.5) to (pInput, 1.0);
        to (pClean, get ("leveler", 60.0));
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pCreature: return "What you become. Picking one sets its pitch, size, growl, breath, lower voice and pack; change any of them after. The Construct speaks on one note.";
            case pPitch: return "Moves your voice up or down, and most of the throat with it.";
            case pSize: return "The size of the throat on its own: down for a bigger creature, up for a smaller one.";
            case pChest: return "The body under the throat: more low end that rises and falls with the voice.";
            case pAlive: return "The small unevenness of a real throat: the pitch wanders and no two pulses are quite the same. 0 is perfectly even.";
            case pGrowl: return "Makes the throat rough. Some pulses are weaker than others, as in a real growl, while the note stays steady. It grows when you push and eases when you speak softly.";
            case pGrowlType: return "Growl: every other pulse is weak, a deep even roughness. Snarl: uneven and harder. Rattle: a slow creak, a few strong pulses at a time. Wet: bubbling.";
            case pBreath: return "Air in the voice, shaped by your words. At 100 only the whisper is left.";
            case pUnder: return "A second, larger throat below yours, speaking with you.";
            case pUnderDepth: return "How deep the lower voice sits. 1 Oct: an octave down. Wide: an octave down in a much larger throat. 2 Oct: two octaves down.";
            case pPack: return "Other creatures speaking with you, each with its own throat, timing and place.";
            case pPackCount: return "How many of them, 1 to 6.";
            case pPackPitch: return "Where the pack sings. Unison: round your pitch. Octave: an octave under it. Low Fourths: a fourth and an octave under. Scatter: below and above, at different distances.";
            case pLoose: return "How far apart the pack is: tight, like one voice doubled, or a ragged crowd.";
            case pWidth: return "How far the pack and the echoes spread to the sides.";
            case pRoom: return "The room: Tomb (cold stone), Cave (huge and dark), Hall (short and tight), Forest (soft) or Open (almost none).";
            case pRoomAmount: return "How much of the room you hear.";
            case pDistance: return "How far away it is: quieter, duller, and more of what you hear is the room.";
            case pEcho: return "Echoes that darken as they repeat.";
            case pEchoTime: return "Time between echoes.";
            case pEchoRepeats: return "How long the echo goes on.";
            case pMix: return "Your own voice against the creature.";
            case pOutput: return "Output level. The creature is kept about as loud as you are, whatever the settings.";
            case pCeiling: return "The loudest it can get (look-ahead limiter).";
            case pInput: return "Voice: one voice at a time, followed pulse by pulse (the cleanest). Anything Else: chords, drums, effects and several voices, moved without looking for a voice.";
            case pClean: return "Gets the voice ready: evens out quiet and loud takes, softens room noise between words, and eases sharp S sounds. 0 leaves it as it is.";
            case pVary: return "Every new phrase is a slightly different take: pitch, size and growl are drawn again. 0: every take is the same.";
            case pIdle: return "Breath, Wheeze, Purr or Snore while you are silent, through the same throat.";
            case pIdleLevel: return "How loud the idle sound is.";
            case pBeast: return "Your own animal recordings under the voice (load up to four). They play only while you speak, as loud as you are, and take on the shape of your words. Silent until you load one.";
            case pBeastSound: return "Which recording plays. Cycle takes the next one at every new phrase.";
            case pBeastFollow: return "How far the recording bends with your pitch.";
            case pBeastShape: return "How much the recording takes on the shape of your words. 0 is the raw animal.";
            case pBeastPitch: return "Moves the recordings up or down.";
            default: return "";
        }
    }
}
