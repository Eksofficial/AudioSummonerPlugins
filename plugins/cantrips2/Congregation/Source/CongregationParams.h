#pragma once

// Congregation parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace cng
{
    enum ParamIndex
    {
        pFaithful, pFervour, pDistance, pDiscord,
        pKey, pScale, pVowel,
        pCadence, pSwell, pReact,
        pDry, pLevel, pCeiling,
        pLoop, pFollow,
        pVoice,
        kNumParams
    };

    enum Command { cmdReroll = 0 };

    inline const char* const kKeys[]   = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    inline const char* const kScales[] = { "Open Fifths", "Minor", "Phrygian", "Dirge", "Cluster" };
    inline const char* const kLoops[]  = { "8 s", "16 s", "32 s", "64 s" };
    inline constexpr double kLoopSeconds[] = { 8.0, 16.0, 32.0, 64.0 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("faithful", "Faithful",   1.0f, 32.0f, 1.0f, 12.0f, 0, ""),
        sk::cont   ("fervour",  "Fervour",    0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont   ("distance", "Distance",   0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("discord",  "Discord",    0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::choice ("key",      "Key",        kKeys, 2),
        sk::choice ("scale",    "Scale",      kScales, 0),
        sk::cont   ("vowel",    "Vowel",      0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("cadence",  "Cadence",    4.0f, 40.0f, 0.5f, 14.0f, 1, "s", 12.0f),
        sk::cont   ("swell",    "Swell",      0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont   ("react",    "Hush",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("dry",      "Dry",        0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("level",    "Level",     -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",   -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("loop",     "Loop Length",kLoops, 1),
        sk::cont   ("follow",   "Follow",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("voice",    "Your Voice", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Midnight Mass",       {} },
            { "Vigil",               { { pFaithful, 8 }, { pFervour, 6 }, { pDistance, 25 }, { pCadence, 18 }, { pSwell, 40 }, { pReact, 30 }, { pKey, 2 }, { pScale, 0 }, { pVowel, 20 }, { pLoop, 2 } } },
            { "Cellar Murmur",       { { pFaithful, 20 }, { pFervour, 45 }, { pDistance, 55 }, { pDiscord, 15 }, { pSwell, 30 }, { pCadence, 10 }, { pReact, 20 }, { pScale, 1 }, { pVowel, 35 }, { pLoop, 1 } } },
            { "Whispered Oath",      { { pFaithful, 14 }, { pFervour, 14 }, { pDistance, 15 }, { pSwell, 60 }, { pCadence, 8 }, { pReact, 25 }, { pScale, 0 }, { pVowel, 15 }, { pLoop, 0 } } },
            { "The Congregation Wakes", { { pFaithful, 26 }, { pFervour, 85 }, { pDistance, 40 }, { pSwell, 85 }, { pCadence, 24 }, { pScale, 1 }, { pKey, 2 }, { pVowel, 30 }, { pReact, 0 }, { pLoop, 2 } } },
            { "Distant Chant",       { { pFaithful, 24 }, { pFervour, 92 }, { pDistance, 88 }, { pSwell, 45 }, { pCadence, 20 }, { pKey, 7 }, { pScale, 0 }, { pVowel, 40 }, { pDiscord, 20 }, { pReact, 10 }, { pLoop, 2 } } },
            { "Dirge of the Hollow", { { pFaithful, 16 }, { pFervour, 80 }, { pDistance, 45 }, { pScale, 3 }, { pKey, 9 }, { pVowel, 55 }, { pCadence, 28 }, { pDiscord, 30 }, { pReact, 15 }, { pLoop, 3 } } },
            { "Cluster Dread",       { { pFaithful, 18 }, { pFervour, 88 }, { pDiscord, 80 }, { pScale, 4 }, { pDistance, 30 }, { pSwell, 70 }, { pKey, 1 }, { pVowel, 35 }, { pReact, 10 }, { pLoop, 2 } } },
            { "Crowd at the Gate",   { { pFaithful, 32 }, { pFervour, 50 }, { pDistance, 22 }, { pSwell, 20 }, { pCadence, 6 }, { pDiscord, 40 }, { pScale, 1 }, { pKey, 4 }, { pVowel, 20 }, { pReact, 0 }, { pLoop, 1 } } },
            { "Choir in the Walls",  { { pFaithful, 12 }, { pFervour, 96 }, { pDistance, 72 }, { pScale, 2 }, { pVowel, 70 }, { pCadence, 32 }, { pSwell, 65 }, { pKey, 6 }, { pDiscord, 20 }, { pReact, 10 }, { pLoop, 3 } } },
            { "Fervent Hymn",        { { pFaithful, 30 }, { pFervour, 100 }, { pDistance, 18 }, { pScale, 0 }, { pVowel, 10 }, { pSwell, 90 }, { pCadence, 16 }, { pKey, 7 }, { pDiscord, 10 }, { pReact, 0 }, { pLoop, 2 } } },
            { "The Last Few",        { { pFaithful, 3 }, { pFervour, 70 }, { pDistance, 20 }, { pSwell, 50 }, { pDiscord, 35 }, { pCadence, 22 }, { pScale, 1 }, { pKey, 9 }, { pVowel, 25 }, { pReact, 20 }, { pLoop, 2 } } },
            { "Behind the Door",     { { pFaithful, 10 }, { pFervour, 30 }, { pDistance, 85 }, { pSwell, 35 }, { pCadence, 12 }, { pDiscord, 30 }, { pScale, 1 }, { pKey, 3 }, { pVowel, 30 }, { pReact, 35 }, { pLoop, 1 } } },
            { "Your Voice, Choir",  { { pFaithful, 16 }, { pFervour, 100 }, { pDistance, 25 }, { pDiscord, 15 }, { pSwell, 35 }, { pCadence, 16 }, { pVoice, 100 }, { pScale, 0 }, { pKey, 7 }, { pVowel, 30 }, { pFollow, 30 }, { pLoop, 1 } } },
            { "Your Voice, Hushed", { { pFaithful, 10 }, { pFervour, 72 }, { pDistance, 55 }, { pDiscord, 25 }, { pSwell, 60 }, { pCadence, 12 }, { pVoice, 100 }, { pScale, 1 }, { pVowel, 20 }, { pReact, 40 }, { pFollow, 60 }, { pLoop, 1 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pFaithful: return "How many are in the congregation (1 to 32). Each has their own voice, place and breath.";
            case pFervour:  return "From a whisper, through a murmur, to a full chant. The voices change one by one, so it never snaps.";
            case pDistance: return "How far away they are: near is bright, dry and all around you; far is dull, quiet and drowned in the room.";
            case pDiscord:  return "How out of tune they are, and how far they stray from the scale. Low is a drilled choir, high is a bad omen.";
            case pKey:      return "The key they chant in. Set it to your score's key.";
            case pScale:    return "The notes they pick from, and wander between: open fifths, minor, phrygian, a dirge, or a cluster.";
            case pVowel:    return "What they chant: A, O, U, E, I, from open to closed.";
            case pCadence:  return "How long one swell of the rite takes, in seconds. Everyone breathes in time, and a little out of it.";
            case pSwell:    return "How deep the swells are: 0 is a steady drone, 100 a tide that nearly falls silent between.";
            case pReact:    return "The congregation falls quiet when your track is loud and returns when it stops.";
            case pDry:      return "Your own sound passing through.";
            case pLevel:    return "Level of the congregation.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            case pLoop:     return "How long a loop BIND LOOP renders. Loops are seamless: the end is faded into the start.";
            case pFollow:   return "The congregation's volume follows your track: at 100% they are silent until your sound plays, and swell and fall with it. The opposite of Hush.";
            case pVoice:    return "With a voice loaded (drop a recording on the circle, or LOAD VOICE in the settings): how much of the congregation's chant is your voice. Congregation finds the steadiest stretch of it, loops it seamlessly, and every person sings it on their own note of the key, a little detuned, from a breath of their own. 0 is the invented voices alone. Vowel does not apply to your voice, it brings its own.";
            default:        return "";
        }
    }
}
