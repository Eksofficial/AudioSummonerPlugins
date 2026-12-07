#pragma once

// Vault parameter table and presets: a 16-line feedback reverb with a four-band decay, a room that changes with the Seed, a Bloom (the tail swells in),
// a Cut (a gated tail), a Freeze, a Shimmer, a Place (distance) and a ducker. Mono through 7.1: every speaker gets its own decorrelated tail.

#include "SkParams.h"
#include <vector>

namespace vlt
{
    inline const char* const kPitchNames[3] = { "Octave Up", "Fifth Up", "Octave Down" };
    inline const double kPitchRatio[3] = { 2.0, 1.4983070768766815, 0.5 };

    enum ParamIndex
    {
        pSize, pDecay, pPre, pDiff, pDamp, pBass, pMod, pWidth, pMix, pOutput, pPlace, pEarly, pShim, pBloom, pFreeze, pDuck,
        pModRate, pLowCut, pHighCut, pGateLen, pShimPitch, pWetOnly, pSeed, pLfe,          // page 2
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("size",    "Size",         0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("decay",   "Decay",        0.2f, 30.0f, 0.01f, 2.5f, 2, "s", 2.5f),
        sk::cont   ("pre",     "Pre-delay",    0.0f, 250.0f, 0.5f, 15.0f, 1, "ms"),
        sk::cont   ("diff",    "Diffusion",    0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("damp",    "Damping",      0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("bass",    "Bass Decay",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("mod",     "Modulation",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("width",   "Width",        0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("mix",     "Mix",          0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("output",  "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("place",   "Place",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("early",   "Early",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("shim",    "Shimmer",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("bloom",   "Bloom",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("freeze",  "Freeze",       false),
        sk::cont   ("duck",    "Duck",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("modrate", "Mod Rate",     0.05f, 3.0f, 0.01f, 0.4f, 2, "Hz"),
        sk::cont   ("lowcut",  "Low Cut",      20.0f, 600.0f, 1.0f, 20.0f, 0, "Hz", 120.0f),
        sk::cont   ("highcut", "High Cut",     1000.0f, 20000.0f, 10.0f, 20000.0f, 0, "Hz", 6000.0f),
        sk::cont   ("gatelen", "Cut Length",   0.0f, 2000.0f, 10.0f, 0.0f, 0, "ms"),
        sk::choice ("shimpitch", "Shimmer Pitch", kPitchNames, 0),
        sk::toggle ("wetonly", "Wet Only",     false),
        sk::cont   ("seed",    "Room Seed",    1.0f, 999.0f, 1.0f, 1.0f, 0, ""),
        sk::toggle ("lfe",     "Reverb the LFE", false),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init",             { } },
            { "Small Room",       { { pSize, 12 }, { pDecay, 0.6f }, { pPre, 4 }, { pDamp, 55 }, { pEarly, 65 } } },
            { "Wooden Hall",      { { pSize, 55 }, { pDecay, 1.9f }, { pDamp, 50 }, { pBass, 55 } } },
            { "Big Hall",         { { pSize, 75 }, { pDecay, 3.6f }, { pPre, 28 }, { pDamp, 45 } } },
            { "Cathedral",        { { pSize, 92 }, { pDecay, 8.0f }, { pPre, 40 }, { pDamp, 55 }, { pBass, 62 }, { pMod, 40 } } },
            { "Bright Plate",     { { pSize, 30 }, { pDecay, 1.6f }, { pDamp, 10 }, { pDiff, 95 }, { pEarly, 10 }, { pBass, 40 } } },
            { "Dark Chamber",     { { pSize, 40 }, { pDecay, 2.2f }, { pDamp, 85 }, { pBass, 65 }, { pHighCut, 4200 } } },
            { "Cave",             { { pSize, 80 }, { pDecay, 6.0f }, { pPre, 55 }, { pDiff, 40 }, { pDamp, 60 }, { pEarly, 80 }, { pMod, 15 } } },
            { "Stone Tunnel",     { { pSize, 70 }, { pDecay, 4.5f }, { pDiff, 25 }, { pMod, 10 }, { pBass, 35 }, { pEarly, 90 } } },
            { "Metal Tank",       { { pSize, 25 }, { pDecay, 5.0f }, { pDiff, 15 }, { pDamp, 5 }, { pMod, 0 }, { pBass, 25 }, { pEarly, 30 } } },
            { "Shimmer Hall",     { { pSize, 78 }, { pDecay, 7.0f }, { pShim, 45 }, { pMix, 38 }, { pDamp, 35 }, { pMod, 45 } } },
            { "Falling Shimmer",  { { pSize, 78 }, { pDecay, 8.0f }, { pShim, 50 }, { pShimPitch, 2 }, { pMix, 38 }, { pMod, 50 } } },
            { "Fifth Shimmer",    { { pSize, 70 }, { pDecay, 6.0f }, { pShim, 40 }, { pShimPitch, 1 }, { pMix, 35 } } },
            { "Bloom Swell",      { { pSize, 70 }, { pDecay, 5.0f }, { pBloom, 70 }, { pMix, 55 }, { pPre, 0 } } },
            { "Gated Burst",      { { pSize, 55 }, { pDecay, 3.0f }, { pGateLen, 250 }, { pMix, 45 }, { pDiff, 90 } } },
            { "Frozen Pad",       { { pSize, 80 }, { pDecay, 12.0f }, { pFreeze, 1 }, { pMix, 100 }, { pMod, 55 } } },
            { "Ducked Wash",      { { pSize, 70 }, { pDecay, 5.0f }, { pDuck, 80 }, { pMix, 50 } } },
            { "Distant Hall",     { { pSize, 72 }, { pDecay, 4.0f }, { pPlace, 75 }, { pMix, 40 } } },
            { "Underwater",       { { pSize, 50 }, { pDecay, 4.5f }, { pDamp, 92 }, { pMod, 85 }, { pModRate, 0.9f }, { pDiff, 100 }, { pHighCut, 2500 } } },
            { "Vast Void",        { { pSize, 100 }, { pDecay, 24.0f }, { pPre, 90 }, { pDamp, 70 }, { pMix, 45 }, { pEarly, 0 }, { pBass, 70 } } },
            { "Whisper Corridor", { { pSize, 35 }, { pDecay, 1.4f }, { pPre, 8 }, { pDiff, 35 }, { pEarly, 75 }, { pLowCut, 250 }, { pMix, 40 } } },
            { "Haunted Room",     { { pSize, 60 }, { pDecay, 9.0f }, { pShim, 20 }, { pShimPitch, 2 }, { pMod, 70 }, { pModRate, 0.15f }, { pDamp, 65 }, { pMix, 45 } } },
            { "Wide Surround",    { { pSize, 70 }, { pDecay, 3.5f }, { pEarly, 70 }, { pWidth, 160 }, { pMix, 40 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pSize:     return "The size of the room: scales every delay inside it, and the reflections. Moving it while sound plays bends the tail (a morph).";
            case pDecay:    return "How long the tail takes to fall by 60 dB in the middle of the spectrum, in seconds. Bass Decay and Damping set the lows and highs from this.";
            case pPre:      return "A gap between the dry sound and the start of the reverb.";
            case pDiff:     return "How smeared the start of the tail is. Low: you hear separate echoes (a hard, metallic room). High: a smooth wash.";
            case pDamp:     return "How much faster the highs die than the mids: the walls' softness. 0 keeps a bright tail, 100 is a dark, quick-fading top.";
            case pBass:     return "How long the lows last compared with the mids: 50 is the same, lower tightens the bass tail, higher lets it boom.";
            case pMod:      return "How much the delays wobble (a chorus-like movement that keeps the tail from ringing).";
            case pWidth:    return "Narrows or widens the tail: 0 is mono, 100 is natural, 200 is extra wide. On a surround track it applies to each left / right pair.";
            case pMix:      return "Dry to reverb. At the middle both are at full level.";
            case pOutput:   return "Output level.";
            case pPlace:    return "Moves the sound away from you: the dry sound gets quieter, the early reflections fade, the reverb comes later and duller. A way to put one voice far and another near with the same room.";
            case pEarly:    return "The level of the first reflections off the walls, spread round the speakers. They tell the ear the shape of the room.";
            case pShim:     return "Feeds a pitch-shifted copy of the tail back into the reverb, so it climbs (or falls) in pitch as it fades. Choose the interval on page 2.";
            case pBloom:    return "The tail swells in: the reverb fades up after a sound starts instead of at once. High values take a second or more to open.";
            case pFreeze:   return "Holds the tail where it is, forever, and stops new sound from entering: a pad made from whatever was playing.";
            case pDuck:     return "Turns the reverb down while the dry sound is playing, so the tail blooms in the gaps.";
            case pModRate:  return "How fast the delays wobble.";
            case pLowCut:   return "Takes the lows out of the reverb only, so it does not muddy the bass.";
            case pHighCut:  return "Takes the highs out of the reverb only.";
            case pGateLen:  return "A gated reverb: the tail is cut this many milliseconds after the sound stops. 0 turns it off.";
            case pShimPitch: return "The interval of the Shimmer: an octave or a fifth up, or an octave down.";
            case pWetOnly:  return "Mutes the dry sound, for using Vault on a bus or a send.";
            case pSeed:     return "The room: the lengths of the delays and where the reflections come from. Another number is another room, the same number the same room every time.";
            case pLfe:      return "Also send the LFE into the reverb. Off passes it dry.";
            default: return "";
        }
    }
}
