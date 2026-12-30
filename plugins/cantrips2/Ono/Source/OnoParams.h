#pragma once

// ONO parameter table and presets.

#include "SkParams.h"
#include "OnoVoice.h"
#include <vector>

namespace ono
{
    enum ParamIndex
    {
        pCreature, pSound, pSource, pTakes,
        pSize, pPitch, pSpread, pLength, pRasp, pBreath, pBody, pVariation,
        pOutput, pCeiling, pRetro,
        pTongue, pLilt, pMumble, pChirp,
        kNumParams
    };

    // commands (bits): stop, arm, then audition take 1..8
    enum Command { cmdStop = 0, cmdArm = 1, cmdTake0 = 2 };

    inline const char* const kCreatureNames[kCreatures] = { "Undead", "Troll", "Goblin", "Orc", "Ogre", "Demon", "Wraith", "Beast", "Dragon", "Gargoyle", "Elf", "Dwarf", "Critter" };
    inline constexpr int kDoes = kSounds + 1, kTalk = kSounds;   // the six sounds, and TALK
    inline constexpr int kTongues = 7;
    inline const char* const kTongueNames[kTongues + 1] = { "Its Own", "Elvish", "Dwarvish", "Orcish", "Goblin", "Draconic", "Spirit", "Critter" };
    // the tongue each creature speaks by itself (0 Elvish .. 6 Critter)
    inline constexpr int kOwnTongue[kCreatures] = { 5, 2, 3, 2, 1, 4, 5, 2, 4, 1, 0, 1, 6 };
    inline const char* const kSoundNames[kDoes] = { "Spawn", "Hit", "Death", "Attack Light", "Attack Strong", "Idle", "Talk" };
    inline const char* const kSoundBlurb[kDoes] =
    {
        "it rises into the world",
        "a grunt of pain",
        "its last breath",
        "a quick snarl",
        "a wound-up roar",
        "breathing, waiting",
        "a language that never was",
    };
    inline const char* const kSourceNames[2] = { "Auto Voice", "Your Performance" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choiceGrown ("creature",  "Creature",   kCreatureNames, 1, 10),
        sk::choiceGrown ("sound",     "Sound",      kSoundNames, 0, 6),
        sk::choice ("source",    "Source",     kSourceNames, 0),
        sk::cont   ("takes",     "Takes",      1.0f, 8.0f, 1.0f, 8.0f, 0, ""),
        sk::cont   ("size",      "Size",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("pitch",     "Pitch",     -12.0f, 12.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont   ("spread",    "Pitch Spread", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("length",    "Length",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("rasp",      "Rasp",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("breath",    "Breath",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("body",      "Body",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("variation", "Variation",  0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("output",    "Output",    -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",   "Ceiling",   -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::toggle ("retro",     "Retro",      false),   // the voice of Ono 1; a session or preset saved before 2.0.0 opens with it on (OnoProcessor.h)
        sk::choice ("tongue",    "Tongue",     kTongueNames, 0),
        sk::cont   ("lilt",      "Lilt",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("mumble",    "Mumble",     0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("chirp",     "Chirp",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Cave Troll",        {} },
            { "Hill Troll, Small", { { pCreature, 1 }, { pSize, 25 }, { pPitch, 2 }, { pRasp, 60 } } },
            { "Bridge Troll",      { { pCreature, 1 }, { pSize, 70 }, { pRasp, 45 }, { pBody, 70 }, { pSound, 5 } } },
            { "Goblin Scout",      { { pCreature, 2 }, { pSound, 3 }, { pSize, 40 }, { pSpread, 70 } } },
            { "Goblin Mob",        { { pCreature, 2 }, { pSound, 4 }, { pSize, 55 }, { pRasp, 70 }, { pSpread, 80 } } },
            { "Grave Walker",      { { pCreature, 0 }, { pSound, 0 }, { pBreath, 70 }, { pRasp, 60 } } },
            { "Rotting Husk",      { { pCreature, 0 }, { pSound, 5 }, { pBreath, 75 }, { pRasp, 70 }, { pSize, 45 } } },
            { "Warchief",          { { pCreature, 3 }, { pSound, 4 }, { pSize, 65 }, { pBody, 65 }, { pRasp, 60 } } },
            { "Ogre Slam",         { { pCreature, 4 }, { pSound, 3 }, { pSize, 75 }, { pBody, 75 }, { pLength, 40 } } },
            { "Pit Demon",         { { pCreature, 5 }, { pSound, 4 }, { pSize, 70 }, { pRasp, 80 }, { pBody, 70 } } },
            { "Banshee Ghost",     { { pCreature, 6 }, { pSound, 2 }, { pBreath, 80 }, { pPitch, 3 }, { pLength, 65 } } },
            { "Dire Wolf",         { { pCreature, 7 }, { pSound, 3 }, { pSize, 55 }, { pRasp, 65 } } },
            { "Elder Wyrm",        { { pCreature, 8 }, { pSound, 4 }, { pSize, 90 }, { pBody, 85 }, { pLength, 70 } } },
            { "Wyrmling",          { { pCreature, 8 }, { pSound, 1 }, { pSize, 15 }, { pPitch, 3 }, { pBody, 30 } } },
            { "Stone Gargoyle",    { { pCreature, 9 }, { pSound, 0 }, { pRasp, 75 }, { pSize, 60 } } },
            { "Quiet Lair",        { { pCreature, 8 }, { pSound, 5 }, { pSize, 80 }, { pBody, 70 }, { pVariation, 80 } } },
            { "Death Throes",      { { pCreature, 4 }, { pSound, 2 }, { pSize, 70 }, { pLength, 70 }, { pBreath, 60 } } },
            // Talk (from Tongues)
            { "Elven Courtier",     { { pCreature, 10 }, { pSound, kTalk }, { pVariation, 70 } } },
            { "Dwarf Foreman",      { { pCreature, 11 }, { pSound, kTalk }, { pSize, 60 }, { pRasp, 60 }, { pLilt, 35 }, { pMumble, 35 }, { pVariation, 70 } } },
            { "Dwarf Tavern Song",  { { pCreature, 11 }, { pSound, kTalk }, { pLilt, 85 }, { pMumble, 45 }, { pVariation, 50 } } },
            { "Orc Warchief",       { { pCreature, 3 }, { pSound, kTalk }, { pSize, 75 }, { pRasp, 85 }, { pLilt, 30 }, { pMumble, 15 }, { pVariation, 70 } } },
            { "Orc Grunt Chatter",  { { pCreature, 3 }, { pSound, kTalk }, { pSize, 55 }, { pRasp, 70 }, { pLilt, 45 }, { pMumble, 55 }, { pVariation, 90 } } },
            { "Goblin Haggler",     { { pCreature, 2 }, { pSound, kTalk }, { pSize, 25 }, { pLilt, 80 }, { pMumble, 25 }, { pVariation, 85 } } },
            { "Goblin Gossip",      { { pCreature, 2 }, { pSound, kTalk }, { pSize, 20 }, { pPitch, 2 }, { pLilt, 70 }, { pMumble, 65 }, { pVariation, 70 } } },
            { "Dragon Speech",      { { pCreature, 8 }, { pSound, kTalk }, { pSize, 95 }, { pRasp, 65 }, { pLilt, 25 }, { pMumble, 10 }, { pVariation, 70 } } },
            { "Ghost Murmur",       { { pCreature, 6 }, { pSound, kTalk }, { pMumble, 70 }, { pLilt, 55 }, { pVariation, 80 } } },
            { "Voices in the Wall", { { pCreature, 6 }, { pSound, kTalk }, { pSize, 70 }, { pPitch, -2 }, { pMumble, 85 }, { pLilt, 35 }, { pVariation, 70 } } },
            { "Crowd Babble",       { { pCreature, 10 }, { pSound, kTalk }, { pMumble, 90 }, { pVariation, 100 }, { pLilt, 60 }, { pRasp, 25 } } },
            { "Critter Chatter",    { { pCreature, 12 }, { pSound, kTalk }, { pChirp, 100 }, { pMumble, 20 }, { pVariation, 85 }, { pRasp, 5 } } },
            { "Tiny Elder",         { { pCreature, 12 }, { pSound, kTalk }, { pChirp, 90 }, { pSize, 65 }, { pPitch, -3 }, { pLilt, 40 }, { pVariation, 70 } } },
            { "Goblin Blips",       { { pCreature, 2 }, { pSound, kTalk }, { pChirp, 80 }, { pSize, 30 }, { pLilt, 80 }, { pVariation, 90 } } },
            { "Orc Barks",          { { pCreature, 3 }, { pSound, kTalk }, { pChirp, 70 }, { pSize, 70 }, { pRasp, 70 }, { pLilt, 25 }, { pVariation, 70 } } },
            { "Monotone Cultist",   { { pCreature, 6 }, { pSound, kTalk }, { pLilt, 0 }, { pMumble, 40 }, { pSize, 60 }, { pVariation, 70 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pCreature:  return "Who is speaking: its throat size, pitch range, grit and breath.";
            case pSound:     return "What it does: Spawn, Hit, Death, Attack Light, Attack Strong or Idle, each a drawn gesture of pitch, loudness and effort. Talk: it speaks a language that never was.";
            case pSource:    return "Auto Voice: the plugin performs the sound itself, with no recording. Your Voice: every take is built from one of your own grunts (ARM INPUT or drop files, up to eight), which sounds the most real. For Talk: one line of your speech, its syllables shuffled and spoken by the creature.";
            case pTakes:     return "How many different takes to render (1 to 8), each with its own length and pitch.";
            case pSize:      return "Bigger is a longer throat and a lower voice; smaller is higher and tighter.";
            case pPitch:     return "Moves every take up or down, in semitones.";
            case pSpread:    return "How far apart the takes' pitches are.";
            case pLength:    return "Shorter or longer takes overall.";
            case pRasp:      return "Grit: how hard the growl flaps in the throat, how uneven the voice is, and a little heat.";
            case pBreath:    return "Air in the voice: the breath before, under and after it.";
            case pBody:      return "The chest, and the bigger voice underneath.";
            case pVariation: return "How different every take is from the next (timing, vowel, throat, effort).";
            case pRetro:     return "The voice of Ono 1, for low-poly and retro games. Sessions from before Ono 2 open with it on, so they sound the same. For Talk it is the voice of Tongues, which has a speaker for each language.";
            case pTongue:    return "Which language it talks: its own, or Elvish, Dwarvish, Orcish, Goblin, Draconic, Spirit or Critter.";
            case pLilt:      return "Talk: how much the melody of the line is kept. 50% is as spoken, 0% is flat, 100% is sing-song.";
            case pMumble:    return "Talk: from crisp syllables to mumbling and slurring them together.";
            case pChirp:     return "Talk: turns every syllable into a short blip on its own note, the way characters in cosy games babble. 100% is all blips.";
            case pOutput:    return "Output level.";
            case pCeiling:   return "Maximum output level (look-ahead limiter).";
            default:         return "";
        }
    }
}
