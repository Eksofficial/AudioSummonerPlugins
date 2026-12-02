#pragma once

// Nimbus parameter table and presets: a real-time granular processor with a built-in reverb, after Mutable Instruments' Clouds and Beads.
// A buffer of the last seconds of sound (or a frozen piece of it) is played back as a cloud of small grains (Granular), as an overlapped time
// stretcher and pitch shifter (Stretch), as a looping delay (Looping Delay) or through a phase vocoder (Spectral).

#include "SkParams.h"
#include <vector>

namespace nmb
{
    inline const char* const kModeNames[4]    = { "Granular", "Stretch", "Looping Delay", "Spectral" };
    inline const char* const kQualityNames[4] = { "Stereo 1 s", "Mono 2 s", "Lo-Fi Stereo 4 s", "Lo-Fi Mono 8 s" };
    inline const char* const kQuantNames[7]   = { "Off", "Semitones", "Octaves", "Fifths", "Pentatonic", "Major", "Minor" };
    inline constexpr double kQualitySeconds[4] = { 1.0, 2.0, 4.0, 8.0 };

    enum ParamIndex
    {
        pMode, pPosition, pSize, pPitch, pDensity, pTexture, pScatter, pJitter, pReverse, pQuant,
        pSpread, pGain, pFeedback, pMix, pFreeze, pQuality,
        pReverb, pRevTime, pRevDamp, pRevSize, pRevPre, pRevMod,
        pOutput, pCeiling,
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("mode",     "Mode",         kModeNames, 0),
        sk::cont   ("position", "Position",     0.0f, 100.0f, 0.1f, 40.0f, 1, "%"),
        sk::cont   ("size",     "Size",         0.0f, 100.0f, 0.1f, 45.0f, 1, "%"),
        sk::cont   ("pitch",    "Pitch",        -24.0f, 24.0f, 0.01f, 0.0f, 2, "st"),
        sk::cont   ("density",  "Density",      0.0f, 100.0f, 0.1f, 55.0f, 1, "%"),
        sk::cont   ("texture",  "Texture",      0.0f, 100.0f, 0.1f, 30.0f, 1, "%"),
        sk::cont   ("scatter",  "Scatter",      0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont   ("jitter",   "Pitch Jitter", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("reverse",  "Reverse",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("quant",    "Quantize",     kQuantNames, 0),
        sk::cont   ("spread",   "Spread",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("gain",     "In Gain",      -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("feedback", "Feedback",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("mix",      "Blend",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("freeze",   "Freeze",       false),
        sk::choice ("quality",  "Quality",      kQualityNames, 0),
        sk::cont   ("reverb",   "Reverb",       0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("revtime",  "Reverb Time",  0.2f, 20.0f, 0.01f, 3.0f, 2, "s", 2.0f),
        sk::cont   ("revdamp",  "Damping",      0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("revsize",  "Room Size",    20.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("revpre",   "Pre-Delay",    0.0f, 200.0f, 0.5f, 18.0f, 1, "ms", 40.0f),
        sk::cont   ("revmod",   "Shimmer Mod",  0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("output",   "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init Cloud",        { { pMix, 50 }, { pReverb, 20 } } },
            { "Soft Dust",         { { pPosition, 55 }, { pSize, 28 }, { pDensity, 38 }, { pTexture, 20 }, { pScatter, 40 }, { pSpread, 80 }, { pMix, 55 }, { pReverb, 35 } } },
            { "Swarm",             { { pPosition, 30 }, { pSize, 12 }, { pDensity, 88 }, { pTexture, 42 }, { pScatter, 55 }, { pSpread, 100 }, { pMix, 70 }, { pReverb, 20 } } },
            { "Glitch Rain",       { { pPosition, 62 }, { pSize, 6 }, { pDensity, 30 }, { pTexture, 85 }, { pScatter, 75 }, { pJitter, 25 }, { pSpread, 90 }, { pMix, 65 }, { pReverb, 28 } } },
            { "Freeze Pad",        { { pPosition, 50 }, { pSize, 70 }, { pDensity, 90 }, { pTexture, 10 }, { pScatter, 20 }, { pSpread, 100 }, { pFreeze, 1 }, { pMix, 85 }, { pReverb, 55 }, { pRevTime, 8 } } },
            { "Octave Cloud",      { { pPosition, 40 }, { pSize, 50 }, { pPitch, 12 }, { pDensity, 75 }, { pTexture, 18 }, { pSpread, 70 }, { pMix, 55 }, { pReverb, 40 } } },
            { "Sub Cloud",         { { pPosition, 40 }, { pSize, 60 }, { pPitch, -12 }, { pDensity, 78 }, { pTexture, 12 }, { pScatter, 10 }, { pMix, 60 }, { pReverb, 30 } } },
            { "Fifths Choir",      { { pPosition, 45 }, { pSize, 65 }, { pDensity, 85 }, { pJitter, 55 }, { pQuant, 3 }, { pTexture, 8 }, { pSpread, 100 }, { pMix, 65 }, { pReverb, 55 }, { pRevTime, 6 } } },
            { "Pentatonic Bells",  { { pPosition, 35 }, { pSize, 22 }, { pDensity, 42 }, { pJitter, 80 }, { pQuant, 4 }, { pTexture, 55 }, { pSpread, 90 }, { pMix, 60 }, { pReverb, 50 }, { pRevTime, 5 } } },
            { "Backwards Wash",    { { pPosition, 70 }, { pSize, 60 }, { pDensity, 70 }, { pReverse, 100 }, { pTexture, 15 }, { pSpread, 80 }, { pMix, 65 }, { pReverb, 50 }, { pRevTime, 6 } } },
            { "Half Reverse",      { { pPosition, 55 }, { pSize, 45 }, { pDensity, 60 }, { pReverse, 50 }, { pScatter, 30 }, { pSpread, 70 }, { pMix, 60 }, { pReverb, 35 } } },
            { "Stretch Slow",      { { pMode, 1 }, { pPosition, 20 }, { pSize, 55 }, { pDensity, 78 }, { pTexture, 0 }, { pMix, 100 }, { pReverb, 20 } } },
            { "Stretch Up Fifth",  { { pMode, 1 }, { pPosition, 20 }, { pSize, 45 }, { pPitch, 7 }, { pDensity, 50 }, { pTexture, 0 }, { pMix, 70 }, { pReverb, 30 } } },
            { "Voice Harmoniser",  { { pMode, 1 }, { pPosition, 8 }, { pSize, 35 }, { pPitch, 4 }, { pDensity, 50 }, { pTexture, 0 }, { pSpread, 60 }, { pMix, 50 }, { pReverb, 22 } } },
            { "Tape Echo",         { { pMode, 2 }, { pPosition, 36 }, { pSize, 40 }, { pTexture, 5 }, { pFeedback, 45 }, { pSpread, 40 }, { pMix, 40 }, { pReverb, 20 } } },
            { "Rising Echoes",     { { pMode, 2 }, { pPosition, 42 }, { pSize, 45 }, { pPitch, 5 }, { pFeedback, 62 }, { pSpread, 70 }, { pMix, 45 }, { pReverb, 35 }, { pRevTime, 5 } } },
            { "Falling Echoes",    { { pMode, 2 }, { pPosition, 42 }, { pSize, 45 }, { pPitch, -5 }, { pFeedback, 62 }, { pSpread, 70 }, { pMix, 45 }, { pReverb, 35 }, { pRevTime, 5 } } },
            { "Looper",            { { pMode, 2 }, { pPosition, 35 }, { pSize, 60 }, { pTexture, 0 }, { pFreeze, 1 }, { pSpread, 30 }, { pMix, 100 }, { pReverb, 10 } } },
            { "Spectral Smear",    { { pMode, 3 }, { pPosition, 15 }, { pSize, 70 }, { pDensity, 100 }, { pTexture, 0 }, { pSpread, 70 }, { pMix, 70 }, { pReverb, 35 } } },
            { "Spectral Freeze",   { { pMode, 3 }, { pPosition, 30 }, { pSize, 50 }, { pDensity, 100 }, { pTexture, 0 }, { pFreeze, 1 }, { pSpread, 100 }, { pMix, 85 }, { pReverb, 45 } } },
            { "Whisper Robot",     { { pMode, 3 }, { pPosition, 12 }, { pSize, 25 }, { pDensity, 100 }, { pTexture, 48 }, { pMix, 80 }, { pReverb, 25 } } },
            { "Glass Ghosts",      { { pMode, 3 }, { pPosition, 20 }, { pSize, 60 }, { pPitch, 12 }, { pDensity, 35 }, { pTexture, 20 }, { pSpread, 100 }, { pMix, 65 }, { pReverb, 60 }, { pRevTime, 9 } } },
            { "Endless Hall",      { { pPosition, 45 }, { pSize, 40 }, { pDensity, 70 }, { pSpread, 100 }, { pMix, 50 }, { pReverb, 85 }, { pRevTime, 14 }, { pRevSize, 150 }, { pRevDamp, 55 }, { pRevMod, 55 } } },
            { "Shimmer Wash",      { { pPosition, 40 }, { pSize, 55 }, { pPitch, 12 }, { pDensity, 85 }, { pFeedback, 40 }, { pSpread, 100 }, { pMix, 55 }, { pReverb, 75 }, { pRevTime, 10 }, { pRevMod, 70 } } },
            { "Broken Tape",       { { pQuality, 3 }, { pPosition, 60 }, { pSize, 20 }, { pDensity, 45 }, { pTexture, 50 }, { pScatter, 60 }, { pJitter, 20 }, { pFeedback, 30 }, { pMix, 60 }, { pReverb, 30 } } },
            { "Lo-Fi Memory",      { { pQuality, 2 }, { pPosition, 70 }, { pSize, 55 }, { pDensity, 65 }, { pTexture, 12 }, { pSpread, 60 }, { pMix, 55 }, { pReverb, 45 }, { pRevTime, 5 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pMode:     return "How the buffer is played: Granular (a cloud of small grains), Stretch (overlapped grains that stretch time and shift pitch separately: Density becomes the speed), Looping Delay (a delay with its own pitch shift, which loops the buffer when frozen) and Spectral (a phase vocoder that smears, thins and freezes the spectrum).";
            case pPosition: return "Where in the buffer the grains are taken from. 0 is the sound that just played; 100 is the oldest sound the buffer holds. In Looping Delay it is the delay time. Drag across the main screen to move it.";
            case pSize:     return "The length of each grain, from a few milliseconds (dust, a buzz) to a second (whole phrases). In Spectral it is the blur: how long the spectrum smears. In Looping Delay it is the crossfade, or the loop length when frozen. Drag up and down on the main screen.";
            case pPitch:    return "Transposes the grains, up to two octaves either way.";
            case pDensity:  return "How many grains play at once. Left of the middle they come at random moments, sparse; to the right they come at an even beat and overlap more and more. In Stretch it is the speed the buffer is read at (left faster, middle normal, right slower to a stop); in Spectral it is how much of the spectrum is kept (a low setting keeps only the strongest partials).";
            case pTexture:  return "The shape of each grain. Low is a soft smooth window, the middle a flat-topped one, higher a sharp pluck that dies away; past about 60 % each grain is also filtered at a random frequency. In Spectral it scrambles the phases (the sound turns to a whisper) and then punches holes in the spectrum.";
            case pScatter:  return "How far each grain's start point wanders away from Position, so the cloud is wider than a single place in the buffer.";
            case pJitter:   return "A random pitch for every grain, up to an octave either way. With Quantize on, each grain lands on a note of the scale.";
            case pReverse:  return "The chance that a grain plays backwards. 100 plays them all in reverse.";
            case pQuant:    return "Snaps every grain's pitch (Pitch plus Jitter) to the notes of a scale, counted up from the unshifted sound.";
            case pSpread:   return "How far the grains are scattered across the stereo field. In Spectral it decorrelates left and right.";
            case pGain:     return "The level of the sound that goes into the buffer.";
            case pFeedback: return "Sends the output of the grains back into the buffer, filtered so the lows do not build up: echoes that smear, rising and falling repeats with Pitch, runaway clouds. Soft-clipped, so it cannot blow up.";
            case pMix:      return "The dry sound against the cloud and its reverb (equal power).";
            case pFreeze:   return "Stops recording, so the grains keep playing from what the buffer holds now. Position then moves through the frozen sound. In Looping Delay the frozen sound becomes a loop.";
            case pQuality:  return "The buffer's memory and quality: stereo for 1 second, mono for 2 seconds, then two lo-fi settings that store 8 bits at a lower rate (a grainy, aliased sound) for 4 seconds in stereo and 8 seconds in mono.";
            case pReverb:   return "How much of the lush reverb is mixed with the cloud (before Blend). It hears the grains, so a frozen cloud becomes a wash.";
            case pRevTime:  return "How long the reverb rings, in seconds.";
            case pRevDamp:  return "How fast the highs die in the reverb. 0 is bright, 100 is dark.";
            case pRevSize:  return "The size of the room: the length of the reverb's delay lines.";
            case pRevPre:   return "Holds the sound back before it reaches the reverb.";
            case pRevMod:   return "How much the reverb's lines drift. More makes it lusher and more shimmering; less is a clean, still room.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            default:        return "";
        }
    }
}
