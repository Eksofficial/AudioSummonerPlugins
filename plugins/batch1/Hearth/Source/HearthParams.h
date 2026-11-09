#pragma once

// Hearth parameter table and presets.

#include "SkParams.h"

namespace hth
{
    enum ParamIndex
    {
        pSetting, pCrowd, pDayNight, pMurmur, pChatter, pBabble,
        pFire, pCups, pSteps, pWildlife,
        pYouX, pYouY, pRoom,
        pLearn, pGate,
        pLevel, pDry, pCeiling,
        pFireType,
        pFollow, pDuck, pClear, pVoiceMix, pVariety, pDistance,
        kNumParams
    };

    enum Command { cmdForget = 0 };

    inline const char* const kSettings[] = { "Tavern", "Village", "Camp", "Hall", "Street" };
    inline const char* const kFireTypes[] = { "Hearth", "Campfire", "Torches", "Bonfire", "Brazier" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("setting", "Setting", kSettings, 0),
        sk::cont ("crowd",    "Crowd Size",     0.0f,  64.0f, 1.0f,  14.0f, 0, ""),
        sk::cont ("dayNight", "Day / Night",    0.0f, 100.0f, 1.0f,  70.0f, 0, "%"),
        sk::cont ("murmur",   "Voices",         0.0f, 100.0f, 1.0f,  70.0f, 0, "%"),
        sk::cont ("chatter",  "Liveliness",     0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("babble",   "Murmur Bed",     0.0f, 100.0f, 1.0f,  30.0f, 0, "%"),
        sk::cont ("fire",     "Fire",           0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("cups",     "Cups & Clatter", 0.0f, 100.0f, 1.0f,  40.0f, 0, "%"),
        sk::cont ("steps",    "Footsteps",      0.0f, 100.0f, 1.0f,  35.0f, 0, "%"),
        sk::cont ("wildlife", "Wildlife",       0.0f, 100.0f, 1.0f,  40.0f, 0, "%"),
        sk::cont ("youX",     "You (Across)",  -1.0f,   1.0f, 0.01f,  0.0f, 2, ""),
        sk::cont ("youY",     "You (Along)",   -1.0f,   1.0f, 0.01f, -0.3f, 2, ""),
        sk::cont ("room",     "Room",           0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::toggle ("learn",  "Learn Voices",   true),
        sk::cont ("gate",     "Voice Gate",   -70.0f, -20.0f, 1.0f, -45.0f, 0, "dB"),
        sk::cont ("level",    "Level",        -24.0f,  12.0f, 0.1f,   0.0f, 1, "dB"),
        sk::cont ("dry",      "Dry",            0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("ceiling",  "Ceiling",      -12.0f,   0.0f, 0.1f,  -1.0f, 1, "dB"),
        sk::choice ("fireType", "Fire Type", kFireTypes, 0),
        sk::cont ("follow",   "Follow Input",   0.0f, 100.0f, 1.0f,  60.0f, 0, "%"),
        sk::cont ("duck",     "Duck",           0.0f, 100.0f, 1.0f,  45.0f, 0, "%"),
        sk::cont ("clear",    "Speech Clear",   0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("voiceMix", "Voice Mix",      0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("variety",  "Voice Variety",  0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("distance", "Crowd Distance", 0.0f, 100.0f, 1.0f,   0.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Dialogue Bed: Tavern", { { pSetting, 0 }, { pCrowd, 16 }, { pDayNight, 80 }, { pMurmur, 60 }, { pChatter, 55 }, { pBabble, 40 }, { pFire, 40 },
                                        { pCups, 35 }, { pSteps, 25 }, { pWildlife, 10 }, { pRoom, 55 }, { pFollow, 80 }, { pDuck, 55 }, { pClear, 70 }, { pDry, 100 } } },
            { "Dialogue Bed: Street", { { pSetting, 4 }, { pCrowd, 22 }, { pDayNight, 25 }, { pMurmur, 60 }, { pChatter, 60 }, { pBabble, 40 }, { pFire, 0 },
                                        { pCups, 5 }, { pSteps, 60 }, { pWildlife, 40 }, { pRoom, 45 }, { pFollow, 75 }, { pDuck, 55 }, { pClear, 70 }, { pDry, 100 } } },
            { "Dialogue Bed: Hall",   { { pSetting, 3 }, { pCrowd, 20 }, { pDayNight, 60 }, { pMurmur, 60 }, { pChatter, 50 }, { pBabble, 50 }, { pFire, 30 },
                                        { pCups, 20 }, { pSteps, 45 }, { pWildlife, 0 }, { pRoom, 70 }, { pFollow, 80 }, { pDuck, 60 }, { pClear, 75 }, { pDry, 100 } } },
            { "Dialogue Bed: Camp",   { { pSetting, 2 }, { pCrowd, 6 }, { pDayNight, 90 }, { pMurmur, 50 }, { pChatter, 35 }, { pBabble, 15 }, { pFire, 60 },
                                        { pCups, 10 }, { pSteps, 10 }, { pWildlife, 60 }, { pFollow, 70 }, { pDuck, 45 }, { pClear, 60 }, { pDry, 100 } } },
            { "Under Music: Campfire", { { pSetting, 2 }, { pCrowd, 0 }, { pDayNight, 90 }, { pFire, 70 }, { pWildlife, 60 }, { pFollow, 20 }, { pDuck, 20 }, { pClear, 0 },
                                         { pDry, 100 } } },
            { "Crowd: Walla, Mixed",   { { pSetting, 1 }, { pCrowd, 56 }, { pDayNight, 30 }, { pMurmur, 85 }, { pChatter, 80 }, { pBabble, 55 }, { pFire, 0 },
                                         { pCups, 0 }, { pSteps, 0 }, { pWildlife, 0 }, { pVoiceMix, 50 }, { pVariety, 80 }, { pDistance, 35 }, { pDuck, 0 },
                                         { pFollow, 0 }, { pClear, 0 }, { pDry, 0 } } },
            { "Crowd: Men's Hall",     { { pSetting, 3 }, { pCrowd, 40 }, { pMurmur, 85 }, { pChatter, 65 }, { pBabble, 45 }, { pFire, 0 }, { pCups, 15 }, { pSteps, 0 },
                                         { pWildlife, 0 }, { pVoiceMix, 8 }, { pVariety, 40 }, { pDistance, 20 }, { pDuck, 0 }, { pFollow, 0 }, { pClear, 0 }, { pDry, 0 } } },
            { "Crowd: Schoolyard",     { { pSetting, 4 }, { pCrowd, 60 }, { pDayNight, 15 }, { pMurmur, 85 }, { pChatter, 100 }, { pBabble, 60 }, { pFire, 0 },
                                         { pCups, 0 }, { pSteps, 30 }, { pWildlife, 0 }, { pVoiceMix, 95 }, { pVariety, 60 }, { pDistance, 25 }, { pDuck, 0 },
                                         { pFollow, 0 }, { pClear, 0 }, { pDry, 0 } } },
            { "Crowd: Distant Market", { { pSetting, 1 }, { pCrowd, 50 }, { pDayNight, 20 }, { pMurmur, 80 }, { pChatter, 70 }, { pBabble, 70 }, { pFire, 0 },
                                         { pCups, 10 }, { pSteps, 20 }, { pWildlife, 10 }, { pVoiceMix, 55 }, { pVariety, 70 }, { pDistance, 85 }, { pDuck, 0 },
                                         { pFollow, 0 }, { pClear, 0 }, { pDry, 0 } } },
            { "Silence Filler: Low Crowd", { { pSetting, 0 }, { pCrowd, 10 }, { pDayNight, 70 }, { pMurmur, 55 }, { pChatter, 45 }, { pBabble, 35 }, { pFire, 30 },
                                             { pFollow, 100 }, { pDuck, 70 }, { pClear, 60 }, { pDry, 100 } } },
            { "Quiet Inn, Afternoon", { { pSetting, 0 }, { pCrowd, 6 }, { pDayNight, 30 }, { pChatter, 30 }, { pBabble, 15 }, { pFire, 35 }, { pCups, 25 },
                                        { pSteps, 25 }, { pWildlife, 30 } } },
            { "Packed Tavern Night",  { { pSetting, 0 }, { pCrowd, 36 }, { pDayNight, 85 }, { pMurmur, 80 }, { pChatter, 85 }, { pBabble, 60 }, { pFire, 55 },
                                        { pCups, 80 }, { pSteps, 50 }, { pWildlife, 10 }, { pRoom, 60 } } },
            { "By the Hearth",        { { pSetting, 0 }, { pCrowd, 12 }, { pDayNight, 75 }, { pFire, 85 }, { pCups, 35 }, { pYouX, 0.6f }, { pYouY, 0.15f } } },
            { "Market Morning",       { { pSetting, 1 }, { pCrowd, 30 }, { pDayNight, 15 }, { pMurmur, 75 }, { pChatter, 70 }, { pBabble, 40 }, { pFire, 25 },
                                        { pCups, 30 }, { pSteps, 80 }, { pWildlife, 60 } } },
            { "Village at Dusk",      { { pSetting, 1 }, { pCrowd, 10 }, { pDayNight, 60 }, { pChatter, 35 }, { pFire, 40 }, { pCups, 15 }, { pSteps, 35 },
                                        { pWildlife, 70 } } },
            { "Sleeping Village",     { { pSetting, 1 }, { pCrowd, 3 }, { pDayNight, 95 }, { pChatter, 15 }, { pBabble, 0 }, { pFire, 20 }, { pCups, 0 }, { pSteps, 10 },
                                        { pWildlife, 90 } } },
            { "Campfire Tales",       { { pSetting, 2 }, { pCrowd, 8 }, { pDayNight, 85 }, { pChatter, 40 }, { pBabble, 10 }, { pFire, 75 }, { pCups, 20 }, { pSteps, 15 },
                                        { pWildlife, 70 }, { pYouY, -0.1f } } },
            { "War Camp",             { { pSetting, 2 }, { pCrowd, 30 }, { pDayNight, 70 }, { pMurmur, 75 }, { pChatter, 65 }, { pBabble, 50 }, { pFire, 60 },
                                        { pCups, 45 }, { pSteps, 70 }, { pWildlife, 30 } } },
            { "Lonely Camp",          { { pSetting, 2 }, { pCrowd, 0 }, { pDayNight, 90 }, { pFire, 65 }, { pSteps, 0 }, { pWildlife, 85 }, { pCups, 0 } } },
            { "Bard's Corner",        { { pSetting, 0 }, { pCrowd, 18 }, { pDayNight, 80 }, { pMurmur, 55 }, { pChatter, 40 }, { pBabble, 30 }, { pFire, 45 }, { pCups, 50 },
                                        { pDry, 70 }, { pYouX, -0.2f }, { pYouY, 0.3f } } },
            { "Rowdy Brawl Brewing",  { { pSetting, 0 }, { pCrowd, 40 }, { pDayNight, 95 }, { pMurmur, 90 }, { pChatter, 100 }, { pBabble, 70 }, { pFire, 50 },
                                        { pCups, 100 }, { pSteps, 75 }, { pWildlife, 0 }, { pRoom, 55 } } },
            { "Back Booth Secrets",   { { pSetting, 0 }, { pCrowd, 20 }, { pDayNight, 80 }, { pMurmur, 60 }, { pChatter, 45 }, { pBabble, 35 }, { pFire, 30 },
                                        { pCups, 30 }, { pYouX, -0.85f }, { pYouY, 0.8f }, { pRoom, 40 } } },
            { "Cellar Below",         { { pSetting, 0 }, { pCrowd, 24 }, { pDayNight, 85 }, { pMurmur, 45 }, { pChatter, 60 }, { pBabble, 55 }, { pFire, 15 },
                                        { pCups, 20 }, { pSteps, 60 }, { pRoom, 85 }, { pYouY, -0.95f } } },
            { "Innkeeper's Bar",      { { pSetting, 0 }, { pCrowd, 16 }, { pDayNight, 65 }, { pChatter, 50 }, { pFire, 40 }, { pCups, 90 }, { pSteps, 45 },
                                        { pYouX, 0.0f }, { pYouY, -0.8f } } },
            { "Festival Square",      { { pSetting, 1 }, { pCrowd, 40 }, { pDayNight, 45 }, { pMurmur, 85 }, { pChatter, 90 }, { pBabble, 65 }, { pFire, 45 },
                                        { pCups, 55 }, { pSteps, 90 }, { pWildlife, 25 }, { pRoom, 35 } } },
            { "Rainy Lane Doorway",   { { pSetting, 1 }, { pCrowd, 5 }, { pDayNight, 55 }, { pChatter, 25 }, { pBabble, 10 }, { pFire, 15 }, { pCups, 10 },
                                        { pSteps, 55 }, { pWildlife, 20 }, { pYouX, 0.9f }, { pYouY, 0.0f } } },
            { "Well-Side Gossip",     { { pSetting, 1 }, { pCrowd, 7 }, { pDayNight, 25 }, { pMurmur, 85 }, { pChatter, 55 }, { pBabble, 5 }, { pFire, 0 },
                                        { pCups, 15 }, { pSteps, 30 }, { pWildlife, 55 }, { pYouY, 0.1f } } },
            { "Sentry at the Edge",   { { pSetting, 2 }, { pCrowd, 14 }, { pDayNight, 90 }, { pMurmur, 50 }, { pChatter, 30 }, { pBabble, 25 }, { pFire, 40 },
                                        { pSteps, 25 }, { pWildlife, 80 }, { pYouX, 0.0f }, { pYouY, 0.95f } } },
            { "Hunters' Return",      { { pSetting, 2 }, { pCrowd, 12 }, { pDayNight, 65 }, { pChatter, 75 }, { pBabble, 20 }, { pFire, 70 }, { pCups, 40 },
                                        { pSteps, 85 }, { pWildlife, 50 } } },
            { "Dawn Embers",          { { pSetting, 2 }, { pCrowd, 2 }, { pDayNight, 5 }, { pChatter, 10 }, { pBabble, 0 }, { pFire, 25 }, { pCups, 10 },
                                        { pSteps, 10 }, { pWildlife, 100 }, { pRoom, 30 } } },
        };
        return p;
    }

    // Hover help, one line per control.
    inline const char* help (int p)
    {
        switch (p)
        {
            case pSetting:  return "Where you are: a tavern room, a village square, an open camp, a stone hall or a town street. Sets the space, floor and who is about.";
            case pCrowd:    return "How many people are around. More people means a busier, denser crowd.";
            case pDayNight: return "Time of day. Changes who is out (taverns fill at night, villages at day) and which creatures call.";
            case pMurmur:   return "Loudness of the individual voices around you, made from the audio you feed in.";
            case pChatter:  return "How lively people are: how often they talk, laugh and interrupt each other.";
            case pBabble:   return "A soft, distant murmur bed underneath the voices, built from what the crowd just said.";
            case pFire:     return "The fire: crackles, hiss and roar from its spot in the scene. Load your own fire sound on the HEARTH page.";
            case pFireType: return "What kind of fire: a hearth, a campfire (sparse pops, hissing wood), torches (flutter and wind), a bonfire (roar, collapsing logs, sparks) or an iron brazier (ticks as it heats).";
            case pCups:     return "Tankards, glasses, plates and knocks on wood around the tables.";
            case pSteps:    return "People walking about. The floor type follows the setting.";
            case pWildlife: return "Crickets, birds and owls at the edges of the scene. Heard muffled when you are indoors.";
            case pYouX:     return "Your position left to right in the scene. Drag the dot on the map, too.";
            case pYouY:     return "Your position front to back in the scene. Drag the dot on the map, too.";
            case pRoom:     return "How much of the space you hear: reflections and reverb of the room or the open air.";
            case pFollow:   return "The scene listens. While your input is active the crowd talks and clatters less, and in the pauses it fills back in, like a real room.";
            case pDuck:     return "How far the whole scene dips (up to about 14 dB) while your input is active, so it sits behind your sound. Your own sound is never touched.";
            case pClear:    return "Carves the speech range (about 1-4 kHz) out of the crowd while your input is active, so voices on the track stay clear over the bed.";
            case pVoiceMix: return "Who is in the crowd: low voices (men) at 0%, high voices (women and children) at 100%, an even mix in the middle. Voices are your input, re-pitched.";
            case pVariety:  return "How different the voices are from each other: a few similar people at 0%, everyone from deep to shrill at 100%.";
            case pDistance: return "How far the crowd is from you: further means quieter, duller and more of the room. Move yourself on the map for a precise position.";
            case pLearn:    return "When on, Hearth keeps recording your input to build new voices. Turn off to freeze the crowd.";
            case pGate:     return "Only input louder than this is learned as voice, and counts as active for Follow, Duck and Speech Clear. Raise it if noise or room tone triggers them.";
            case pLevel:    return "Output level of the whole scene.";
            case pDry:      return "How much of your original input passes through untouched. 100% leaves your sound as it is and puts the scene under it.";
            case pCeiling:  return "The limiter's ceiling: the output never goes above this.";
            default:        return "";
        }
    }
}
