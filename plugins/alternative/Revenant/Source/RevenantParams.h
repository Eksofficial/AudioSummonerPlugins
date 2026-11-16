#pragma once

// Revenant parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace rev
{
    enum ParamIndex
    {
        pLook,                       // look-ahead = the latency the host compensates
        pSwell, pSource,             // how long the swell is; how much of the phrase's start feeds it
        pSize, pPitch, pShimmer, pDark, pCurve, pWidth,
        pGap,
        pSens, pPause,
        pVoice, pLevel, pSolo,
        pOutput,
        pMode,                       // Render (arm, play, drag out the render) or Live (the look-ahead on the track)
        kNumParams
    };

    enum Command { cmdNone = 0, cmdArm = 1, cmdPlay = 2 };
    enum Mode { mRender = 0, mLive = 1 };

    inline const char* const kModeNames[2] = { "Render", "Live" };
    inline const char* const kLookNames[4] = { "1.5 s", "2.5 s", "3.5 s", "5 s" };
    inline constexpr double kLookSecs[4] = { 1.5, 2.5, 3.5, 5.0 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("look",    "Look-ahead",     kLookNames, 1),
        sk::cont ("swell",     "Swell Length",   0.3f, 3.5f, 0.01f, 1.6f, 2, "s", 1.5f),
        sk::cont ("source",    "Source Length",  0.15f, 1.5f, 0.01f, 0.6f, 2, "s", 0.6f),
        sk::cont ("size",      "Size",           0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("pitch",     "Swell Pitch",   -24.0f, 12.0f, 0.1f, -12.0f, 1, "st"),
        sk::cont ("shimmer",   "Shimmer",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("dark",      "Tone",           1000.0f, 18000.0f, 10.0f, 6000.0f, 0, "Hz", 5000.0f),
        sk::cont ("curve",     "Curve",          0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("width",     "Width",          0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont ("gap",       "Gap",            0.0f, 200.0f, 1.0f, 40.0f, 0, "ms"),
        sk::cont ("sens",      "Sensitivity",    0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont ("pause",     "Pause",          100.0f, 3000.0f, 1.0f, 500.0f, 0, "ms", 600.0f),
        sk::cont ("voice",     "Voice",         -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("level",     "Swell Level",   -24.0f, 12.0f, 0.1f, -3.0f, 1, "dB"),
        sk::toggle ("solo",    "Swell Only", false),
        sk::cont ("output",    "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::choice ("mode",    "Mode",           kModeNames, 0),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "The Lich King",      {} },
            { "Frozen Throne",      { { pSwell, 2.4f }, { pSize, 90 }, { pPitch, -12 }, { pShimmer, 25 }, { pDark, 4500 }, { pLook, 2 } } },
            { "Whispered Dread",    { { pSwell, 1.2f }, { pSource, 0.8f }, { pPitch, -5 }, { pDark, 3500 }, { pLevel, -6 }, { pWidth, 100 } } },
            { "Crypt Announcement", { { pSwell, 1.8f }, { pSize, 100 }, { pPitch, -7 }, { pDark, 2800 }, { pCurve, 70 } } },
            { "Spell Gathering",    { { pSwell, 1.4f }, { pSource, 0.4f }, { pPitch, 0 }, { pShimmer, 55 }, { pDark, 12000 }, { pCurve, 80 } } },
            { "Angelic Rise",       { { pSwell, 2.0f }, { pPitch, 12 }, { pShimmer, 40 }, { pDark, 14000 }, { pSize, 85 } } },
            { "Short Suck-in",      { { pSwell, 0.5f }, { pSource, 0.25f }, { pPitch, 0 }, { pGap, 20 }, { pCurve, 90 }, { pLook, 0 } } },
            { "Long Suck-in",       { { pSwell, 3.0f }, { pSource, 0.8f }, { pPitch, -3 }, { pSize, 100 }, { pLook, 3 } } },
            { "Dark Choir Behind",  { { pPitch, -12 }, { pShimmer, 100 }, { pWidth, 100 }, { pLevel, -8 }, { pDark, 5000 } } },
            { "Gap For The Hit",    { { pGap, 120 }, { pCurve, 70 }, { pSwell, 1.0f } } },
            { "Swell Only (Layer)", { { pSolo, 1 }, { pSwell, 2.0f } } },
            { "Gentle Reverse Verb", { { pPitch, 0 }, { pLevel, -9 }, { pDark, 8000 }, { pSwell, 1.4f }, { pCurve, 30 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pLook:    return "How far ahead the plugin hears. It must be longer than the swell plus the source (the swell is shortened if not). In Live mode it is also the delay your host makes up for, every other track being moved to match; it is not for monitoring while you record.";
            case pSwell:   return "How long the backwards swell is, building up to the start of each phrase. Too long for the look-ahead is shortened for you.";
            case pSource:  return "How much of the start of each phrase feeds the swell. A short piece gives a tight swell of the first word; a longer one carries more of the phrase.";
            case pSize:    return "The size of the space the swell is made in (and so how thick and slow it builds).";
            case pPitch:   return "Moves the swell's pitch, in semitones. Down an octave is the dark, huge voice of a lich; up is a rising choir.";
            case pShimmer: return "Mixes a second swell an octave above the first: a ghostly choir that builds behind the voice.";
            case pDark:    return "Where the swell's highs stop. Low is dull and distant, high is airy.";
            case pCurve:   return "The shape of the build. Low is steady, high stays quiet then rushes in at the end, like a breath drawn in.";
            case pWidth:   return "How wide the swell is. 0 is in the middle, 100 is as wide as the space.";
            case pGap:     return "A short silence between the end of the swell and the start of the phrase, so the first word lands clean and loud.";
            case pSens:    return "How easily a phrase is noticed. Higher finds quiet speech; lower ignores breath and room noise.";
            case pPause:   return "The quiet that has to come before a phrase for it to count as a new one.";
            case pVoice:   return "Level of the original sound in the output (delayed by the look-ahead).";
            case pLevel:   return "Level of the swell against the voice.";
            case pSolo:    return "Plays only the swells: a bed to layer under your own recording of the line.";
            case pOutput:  return "Output level.";
            case pMode:    return "Render: arm the plugin, play your sound once, and it is recorded, made into a version with its swells, and ready to drag out (and to audition on the track). The track passes straight through, no delay. Live: the look-ahead works on the track itself (it delays the track and tells the host), for playback and bounce.";
            default:       return "";
        }
    }
}
