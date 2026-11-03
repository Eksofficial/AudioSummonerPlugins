#pragma once

// Tongues parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace tng
{
    inline constexpr int kLanguages = 7, kMaxTakes = 8;

    enum ParamIndex
    {
        pLanguage, pTakes,
        pSize, pPitch, pLilt, pMumble, pRasp, pChirp, pVariety,
        pOutput, pCeiling,
        kNumParams
    };

    // commands (bits): stop, arm, then audition take 1..8
    enum Command { cmdStop = 0, cmdArm = 1, cmdTake0 = 2 };

    inline const char* const kLanguageNames[kLanguages] = { "Elvish", "Dwarvish", "Orcish", "Goblin", "Draconic", "Spirit", "Critter" };
    inline const char* const kLanguageBlurb[kLanguages] =
    {
        "soft, open and flowing", "low, round and guttural", "harsh, flat and barked",
        "high, nasal and quick", "slow, vast and hissing", "whispered, hollow, half-heard", "tiny, bright and bubbly",
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("language", "Language",   kLanguageNames, 0),
        sk::cont   ("takes",    "Takes",      1.0f, 8.0f, 1.0f, 6.0f, 0, ""),
        sk::cont   ("size",     "Size",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("pitch",    "Pitch",     -12.0f, 12.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont   ("lilt",     "Lilt",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("mumble",   "Mumble",     0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("rasp",     "Rasp",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("chirp",    "Chirp",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("variety",  "Variety",    0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("output",   "Output",    -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",   -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Elven Courtier",     {} },
            { "Elven Whisper",      { { pLanguage, 0 }, { pRasp, 10 }, { pLilt, 65 }, { pMumble, 20 } } },
            { "Dwarf Foreman",      { { pLanguage, 1 }, { pSize, 60 }, { pRasp, 60 }, { pLilt, 35 }, { pMumble, 35 } } },
            { "Dwarf Tavern Song",  { { pLanguage, 1 }, { pLilt, 85 }, { pMumble, 45 }, { pVariety, 50 } } },
            { "Orc Warchief",       { { pLanguage, 2 }, { pSize, 75 }, { pRasp, 85 }, { pLilt, 30 }, { pMumble, 15 } } },
            { "Orc Grunt Chatter",  { { pLanguage, 2 }, { pSize, 55 }, { pRasp, 70 }, { pLilt, 45 }, { pMumble, 55 }, { pVariety, 90 } } },
            { "Goblin Haggler",     { { pLanguage, 3 }, { pSize, 25 }, { pLilt, 80 }, { pMumble, 25 }, { pVariety, 85 } } },
            { "Goblin Gossip",      { { pLanguage, 3 }, { pSize, 20 }, { pPitch, 2 }, { pLilt, 70 }, { pMumble, 65 } } },
            { "Dragon Speech",      { { pLanguage, 4 }, { pSize, 95 }, { pRasp, 65 }, { pLilt, 25 }, { pMumble, 10 } } },
            { "Elder Wyrm",         { { pLanguage, 4 }, { pSize, 100 }, { pPitch, -3 }, { pRasp, 75 }, { pLilt, 15 }, { pMumble, 30 } } },
            { "Ghost Murmur",       { { pLanguage, 5 }, { pMumble, 70 }, { pLilt, 55 }, { pVariety, 80 } } },
            { "Voices in the Wall", { { pLanguage, 5 }, { pSize, 70 }, { pPitch, -2 }, { pMumble, 85 }, { pLilt, 35 } } },
            { "Crowd Babble",       { { pLanguage, 0 }, { pMumble, 90 }, { pVariety, 100 }, { pLilt, 60 }, { pRasp, 25 } } },
            { "Critter Chatter",    { { pLanguage, 6 }, { pChirp, 100 }, { pMumble, 20 }, { pVariety, 85 }, { pRasp, 5 } } },
            { "Village Gossip",     { { pLanguage, 6 }, { pChirp, 85 }, { pSize, 40 }, { pLilt, 70 }, { pMumble, 35 }, { pVariety, 90 } } },
            { "Tiny Elder",         { { pLanguage, 6 }, { pChirp, 90 }, { pSize, 65 }, { pPitch, -3 }, { pLilt, 40 } } },
            { "Goblin Blips",       { { pLanguage, 3 }, { pChirp, 80 }, { pSize, 30 }, { pLilt, 80 }, { pVariety, 90 } } },
            { "Orc Barks",          { { pLanguage, 2 }, { pChirp, 70 }, { pSize, 70 }, { pRasp, 70 }, { pLilt, 25 } } },
            { "Monotone Cultist",   { { pLanguage, 5 }, { pLilt, 0 }, { pMumble, 40 }, { pSize, 60 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pLanguage: return "Which invented language your voice is re-spoken in: Elvish, Dwarvish, Orcish, Goblin, Draconic, Spirit or Critter (a tiny, bubbly voice that talks in blips, like the villagers of a cosy game).";
            case pTakes:    return "How many different takes to make (1 to 8). Each says it differently.";
            case pSize:     return "Size of the speaker: a longer throat and a lower voice, or a smaller, higher one.";
            case pPitch:    return "Shifts the whole voice up or down, in semitones.";
            case pLilt:     return "How much the melody of your speech is kept. 50% is as you said it, 0% is flat, 100% is sing-song.";
            case pMumble:   return "From crisp syllables to mumbling and slurring them together.";
            case pRasp:     return "Grit in the voice: jitter, rough edges, saturation.";
            case pChirp:    return "Turns every syllable into a short, pitched blip with a gap after it, each on its own note, the way characters in cosy games babble. 0% is speech as it is; 100% is all blips.";
            case pVariety:  return "How different the takes are from each other. 0 = the same words every time, 100 = every take says something else.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            default:        return "";
        }
    }
}
