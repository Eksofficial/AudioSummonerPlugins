#pragma once

// Canopy parameter table and presets: a live stereo / quad to 5.1 / 7.1 upmixer for film and games.

#include "SkParams.h"
#include <vector>

namespace cny
{
    enum ParamIndex
    {
        pCentre, pFront, pSurround, pDepth, pRoom, pPunch, pBass, pLevel,   // the eight dials on the ring
        pSource, pCross, pSurHp, pRearDark, pRoomSize, pRoomDecay, pDecorr, pMovement, pFrontTake,
        kNumParams
    };

    enum Source { sAuto = 0, sStereo = 1, sQuad = 2, sMono = 3 };
    inline const char* const kSourceNames[4] = { "Auto", "Stereo", "Quad", "Mono (left)" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("centre",   "Centre",       0.0f, 100.0f, 1.0f, 65.0f, 0, "%"),
        sk::cont ("front",    "Front",        0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("surround", "Surround",     0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("depth",    "Depth",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("room",     "Room",         0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("punch",    "Punch",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("bass",     "Bass",         0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("level",    "Level",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::choice ("source", "Source",       kSourceNames, 0),
        sk::cont ("cross",    "Bass Crossover", 40.0f, 140.0f, 1.0f, 80.0f, 0, "Hz"),
        sk::cont ("surhp",    "Surround Low-cut", 60.0f, 400.0f, 1.0f, 150.0f, 0, "Hz", 150.0f),
        sk::cont ("reardark", "Rear Darkness", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("roomsize", "Room Size",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("roomdecay","Room Decay",   0.3f, 4.0f, 0.01f, 1.4f, 2, "s", 1.2f),
        sk::cont ("decorr",   "Decorrelation", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("movement", "Movement",     0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("fronttake","Take From Front", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Film Score",       { { pCentre, 45 }, { pSurround, 110 }, { pDepth, 60 }, { pRoom, 45 }, { pPunch, 40 }, { pBass, 55 }, { pRoomSize, 65 }, { pRoomDecay, 1.8f } } },
            { "Dialogue Scene",   { { pCentre, 90 }, { pFront, 90 }, { pSurround, 60 }, { pDepth, 40 }, { pRoom, 22 }, { pPunch, 65 }, { pBass, 35 }, { pRoomSize, 40 }, { pMovement, 10 } } },
            { "Action Trailer",   { { pCentre, 60 }, { pSurround, 130 }, { pDepth, 35 }, { pRoom, 30 }, { pPunch, 85 }, { pBass, 80 }, { pDecorr, 75 }, { pMovement, 40 } } },
            { "Game Ambience",    { { pCentre, 25 }, { pSurround, 150 }, { pDepth, 70 }, { pRoom, 55 }, { pPunch, 20 }, { pBass, 40 }, { pRoomSize, 70 }, { pMovement, 55 }, { pDecorr, 80 } } },
            { "Game Music",       { { pCentre, 40 }, { pSurround, 115 }, { pDepth, 50 }, { pRoom, 35 }, { pPunch, 45 }, { pBass, 60 }, { pMovement, 30 } } },
            { "Cave",             { { pCentre, 55 }, { pSurround, 120 }, { pDepth, 85 }, { pRoom, 80 }, { pPunch, 55 }, { pBass, 55 }, { pRoomSize, 90 }, { pRoomDecay, 3.2f }, { pRearDark, 70 } } },
            { "Open Air",         { { pCentre, 50 }, { pSurround, 95 }, { pDepth, 80 }, { pRoom, 12 }, { pPunch, 50 }, { pBass, 35 }, { pRoomSize, 80 }, { pRoomDecay, 0.7f }, { pRearDark, 30 }, { pMovement, 45 } } },
            { "Subtle Safe",      { { pCentre, 55 }, { pSurround, 60 }, { pDepth, 45 }, { pRoom, 18 }, { pPunch, 60 }, { pBass, 40 }, { pDecorr, 40 }, { pMovement, 5 } } },
            { "Concert Hall",     { { pCentre, 35 }, { pSurround, 105 }, { pDepth, 75 }, { pRoom, 70 }, { pPunch, 30 }, { pBass, 40 }, { pRoomSize, 85 }, { pRoomDecay, 2.6f }, { pRearDark, 60 } } },
            { "Horror Bed",       { { pCentre, 30 }, { pSurround, 140 }, { pDepth, 90 }, { pRoom, 65 }, { pPunch, 25 }, { pBass, 70 }, { pRoomSize, 80 }, { pRoomDecay, 3.5f }, { pRearDark, 85 }, { pMovement, 70 } } },
            { "Narration",        { { pCentre, 95 }, { pFront, 80 }, { pSurround, 40 }, { pDepth, 30 }, { pRoom, 15 }, { pPunch, 70 }, { pBass, 25 }, { pDecorr, 35 }, { pMovement, 0 } } },
            { "Wide Front, Calm", { { pCentre, 30 }, { pFront, 115 }, { pSurround, 70 }, { pDepth, 40 }, { pRoom, 25 }, { pPunch, 55 }, { pBass, 45 }, { pMovement, 15 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pCentre:   return "How much of what both front speakers share (voices, a centred lead, a kick) moves to the centre speaker. 0 leaves the front pair as it was; 100 puts all of the middle in the centre.";
            case pFront:    return "Level of the front left and right speakers.";
            case pSurround: return "How much of the ambience (reverb, room, wide pads, whatever is not in one place) is sent behind you. 0 is nothing.";
            case pDepth:    return "How far back the ambience sits: later, darker and more of it in the rears (7.1) the higher it goes.";
            case pRoom:     return "A room built for the surrounds from the ambience and a little of the direct sound, so every scene has air behind it.";
            case pPunch:    return "Keeps hits, steps and attacks in the front: the surround send ducks for a moment on every transient. 0 lets everything through.";
            case pBass:     return "Level of the LFE (sub) channel, from the low end of the front pair. The front speakers keep their bass.";
            case pLevel:    return "Output level of every channel.";
            case pSource:   return "What is on the track. Auto notices a quad file (channels 3 and 4 carry the rears); Stereo and Quad force it; Mono uses the left channel only. Put Canopy on a 5.1 or 7.1 track with the stereo or quad file on it.";
            case pCross:    return "The LFE takes everything below this.";
            case pSurHp:    return "The surrounds do not play below this, so they never rumble or smear the bass.";
            case pRearDark: return "How much darker the rear speakers are than the sides (7.1), for a sense of distance.";
            case pRoomSize: return "Size of the room behind you.";
            case pRoomDecay: return "How long the room rings.";
            case pDecorr:   return "How different the surround channels are from each other and from the front. More is wider and less like a copy; less is safer when folded to stereo.";
            case pMovement: return "A very slow drift in the level of each surround speaker, so the ambience breathes and never sits still.";
            case pFrontTake: return "How much of what goes to the centre and behind you is also taken out of the front left and right. At 0 (the default) the front pair is exactly the input, with no change in level or tone: the centre and the surrounds are only added. Raise it to clear the middle and the ambience out of the front; the stereo fold-down then stays near the input.";
            default:        return "";
        }
    }
}
