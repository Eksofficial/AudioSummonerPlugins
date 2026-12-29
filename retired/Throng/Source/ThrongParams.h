#pragma once

// Throng parameter table and presets: one voice becomes a group of people.

#include "SkParams.h"
#include <vector>

namespace thr
{
    enum ParamIndex
    {
        pGroup,                        // how many people: 0 is your voice alone, 100 is a crowd of sixteen
        pStyle,                        // Choir (tight, sustained), Chant (rhythmic, looser), Crowd (speech, loose, a murmur)
        pVariety,                      // how different the people are from each other (timing, tuning, size of voice, breath)
        pHarmony,                      // which intervals the harmonising people sing
        pHarmAmt,                      // how many of them sing a harmony
        pSpread,                       // how far round the listener they stand
        pRoom,                         // the space they stand in
        pSpace,                        // Hall, Chapel, Open Air
        pDeEss,                        // the de-esser and plosive softener before the copies are made
        pLead,                         // how much of your own voice stays in, in the centre
        pSeed,                         // who the people are (a new number is a new crowd)
        pOutput,
        kNumParams
    };

    enum Style { sChoir = 0, sChant = 1, sCrowd = 2 };
    enum Harmony { hOff = 0, hOctaves, hFifths, hMajor, hMinor };

    inline const char* const kStyleNames[3]   = { "Choir", "Chant", "Crowd" };
    inline const char* const kHarmonyNames[5] = { "Off", "Octaves", "Fifths", "Major", "Minor" };
    inline const char* const kSpaceNames[3]   = { "Hall", "Chapel", "Open Air" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("group",   "Group",         0.0f, 100.0f, 0.1f, 45.0f, 0, "%"),
        sk::choice ("style",   "Style",         kStyleNames, 0),
        sk::cont   ("variety", "Variety",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("harmony", "Harmony",       kHarmonyNames, 0),
        sk::cont   ("harmamt", "Harmony Amount", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("spread",  "Spread",        0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("room",    "Room",          0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::choice ("space",   "Space",         kSpaceNames, 0),
        sk::cont   ("deess",   "De-ess",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("lead",    "Lead Voice",    0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("seed",    "Crowd Seed",    1.0f, 999.0f, 1.0f, 1.0f, 0, ""),
        sk::cont   ("output",  "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Throng",           {} },
            { "Two Friends",      { { pGroup, 12 }, { pVariety, 40 }, { pSpread, 40 }, { pRoom, 20 }, { pLead, 40 } } },
            { "Small Choir",      { { pGroup, 35 }, { pStyle, sChoir }, { pVariety, 35 }, { pSpread, 55 }, { pRoom, 45 } } },
            { "Cathedral Choir",  { { pGroup, 75 }, { pStyle, sChoir }, { pVariety, 45 }, { pHarmony, hFifths }, { pHarmAmt, 45 }, { pSpread, 70 }, { pRoom, 70 }, { pSpace, 1 }, { pLead, 15 } } },
            { "Major Voices",     { { pGroup, 60 }, { pStyle, sChoir }, { pHarmony, hMajor }, { pHarmAmt, 70 }, { pRoom, 50 }, { pLead, 20 } } },
            { "Minor Voices",     { { pGroup, 60 }, { pStyle, sChoir }, { pHarmony, hMinor }, { pHarmAmt, 70 }, { pRoom, 55 }, { pSpace, 1 }, { pLead, 20 } } },
            { "Monastery Chant",  { { pGroup, 50 }, { pStyle, sChant }, { pVariety, 40 }, { pHarmony, hOctaves }, { pHarmAmt, 50 }, { pRoom, 60 }, { pSpace, 1 }, { pLead, 20 } } },
            { "Battle Chant",     { { pGroup, 80 }, { pStyle, sChant }, { pVariety, 40 }, { pHarmony, hOctaves }, { pHarmAmt, 30 }, { pSpread, 80 }, { pRoom, 25 }, { pSpace, 2 }, { pLead, 15 } } },
            { "Town Square",      { { pGroup, 70 }, { pStyle, sCrowd }, { pVariety, 70 }, { pSpread, 80 }, { pRoom, 40 }, { pSpace, 2 }, { pLead, 20 } } },
            { "Murmuring Hall",   { { pGroup, 55 }, { pStyle, sCrowd }, { pVariety, 90 }, { pSpread, 70 }, { pRoom, 55 }, { pLead, 10 } } },
            { "Angry Mob",        { { pGroup, 100 }, { pStyle, sCrowd }, { pVariety, 85 }, { pSpread, 100 }, { pRoom, 20 }, { pSpace, 2 }, { pDeEss, 60 }, { pLead, 10 } } },
            { "Stadium",          { { pGroup, 100 }, { pStyle, sCrowd }, { pVariety, 75 }, { pSpread, 100 }, { pRoom, 60 }, { pSpace, 2 }, { pLead, 5 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pGroup:    return "How many people. 0 is your voice alone; turning it up adds one person after another, up to sixteen. The group stays as loud as your voice however many there are, and it follows the voice's own dynamics.";
            case pStyle:    return "Choir: the same words, tight and sustained, with a little vibrato. Chant: rhythmic and a little looser. Crowd: speech, loose in time, with a murmur of people a beat behind.";
            case pVariety:  return "How different the people are from each other: when they speak (a few ms to a few tens of ms), how they are tuned (a slow drift), the size of their voices, their breath and their level. Low is a tight section, high is a group of strangers.";
            case pHarmony:  return "The intervals the harmonising people sing: octaves, fifths, a major or a minor chord. They are fixed steps from your voice (nothing tracks your pitch), so they work on speech.";
            case pHarmAmt:  return "How many of the people sing a harmony instead of your pitch. 0 is all of them on your pitch; 100 is every person but the first.";
            case pSpread:   return "How far they stand apart. 0 is all in front, in the middle. Turned up, they stand along the front of a stereo field, or all round you on a 5.1 or 7.1 track.";
            case pRoom:     return "How much of the room you hear: the group's reverb.";
            case pSpace:    return "The room: a hall, a chapel (long and dark) or open air (short, with the sound dying away).";
            case pDeEss:    return "Softens sibilants (s, sh) and plosives (p, b) in your voice before it is copied, so sixteen people do not hiss and pop sixteen times. 0 is off.";
            case pLead:     return "How much of your own voice stays in, in the centre, over the group. At 0 you hear only the people; the group's level is matched to your voice.";
            case pSeed:     return "Who the people are. A new number is a new crowd: other timings, tunings, voices and places.";
            case pOutput:   return "Output level.";
            default:        return "";
        }
    }
}
