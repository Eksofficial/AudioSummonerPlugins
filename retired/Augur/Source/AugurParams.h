#pragma once

// Augur parameter table and presets: a room-tone filler. It learns the quiet sound of a room and, where a dialogue
// edit leaves a gap, tops the floor back up to it.

#include "SkParams.h"

namespace aug
{
    enum ParamIndex
    {
        pLevel, pFill, pDuck, pReturn, pLook, pTilt, pWidth, pGrain, pAuto, pSolo, pNatural, pRoom,
        kNumParams
    };

    enum Command { cmdLearn = 0, cmdForget = 1 };

    inline const char* const kLookNames[4] = { "Off", "10 ms", "20 ms", "40 ms" };
    inline constexpr double kLookSeconds[4] = { 0.0, 0.010, 0.020, 0.040 };
    constexpr int kMaxLookIndex = 3;

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("level",  "Level",       -12.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("fill",   "Fill",        0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("duck",   "Duck",        1.0f, 100.0f, 1.0f, 15.0f, 0, "ms", 15.0f),
        sk::cont ("return", "Return",      20.0f, 2000.0f, 10.0f, 250.0f, 0, "ms", 250.0f),
        sk::choice ("look", "Look-ahead",  kLookNames, 2),
        sk::cont ("tilt",   "Tilt",        -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("width",  "Width",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("grain",  "Grain",       1.0f, 12.0f, 0.5f, 3.0f, 1, "s", 3.0f),
        sk::toggle ("auto", "Auto Learn",  false),
        sk::toggle ("solo", "Tone Only",   false),
        sk::toggle ("natural", "Natural Level", true),
        sk::cont ("room",   "Room Level",  -80.0f, -30.0f, 0.5f, -58.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Augur",          { } },
            { "Gentle Fill",    { { pFill, 70 }, { pLevel, -2.0f } } },
            { "Hold the Floor", { { pReturn, 120.0f }, { pDuck, 8.0f } } },
            { "Slow Return",    { { pReturn, 900.0f } } },
            { "Tight Edits",    { { pLook, 3 }, { pDuck, 8.0f }, { pReturn, 150.0f } } },
            { "Dark Room",      { { pTilt, -50 } } },
            { "Airy Room",      { { pTilt, 50 } } },
            { "Mono Room",      { { pWidth, 0 } } },
            { "Wide Room",      { { pWidth, 100 }, { pGrain, 6.0f } } },
            { "Learn As You Go", { { pAuto, 1 } } },
            { "Hear the Fill",  { { pSolo, 1 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pLevel: return "How loud the room tone is, against its natural level (the Room Level, or the level you taught it when Natural Level is off). 0 dB fills the floor back up to exactly that level. Raise it to make the room noisier, lower to make it quieter.";
            case pFill: return "How much of the missing floor is filled. 100 tops it up completely. Lower leaves the gaps a little emptier.";
            case pDuck: return "How fast the room tone steps out of the way when sound arrives. With Look-ahead it is already gone before the word starts.";
            case pReturn: return "How long the room tone waits after a sound ends before it comes back. Short is tight and obvious, long is smooth.";
            case pLook: return "Delays the sound on the track a little so the room tone can leave before it arrives. This adds that delay as latency; the host lines the tracks up.";
            case pTilt: return "Makes the room tone darker (negative) or brighter (positive) than what was learned.";
            case pWidth: return "How wide the room tone is. 0 is the same on both sides, 100 is a separate stretch on each side.";
            case pGrain: return "How long the room tone plays one stretch of the recording before it moves to another place in it. Longer sounds steadier, shorter hides a recording with only a few seconds in it.";
            case pAuto: return "Learns the room tone by itself from the quiet moments in the sound passing through (the first 20 seconds of it). Turning it on starts a fresh lesson. A learned or dropped recording is better when you have one.";
            case pSolo: return "Plays only the room tone being added, so you can hear exactly what is filling the gaps.";
            case pNatural: return "On: whatever level the recording had, the room tone is played at a normal room-tone level, the Room Level, so a hot file or a loud capture does not come out as loud as it was recorded. Off: it is played at the level it was recorded at. A room learned by Auto Learn from the track itself always keeps the level it had there.";
            case pRoom: return "The level of a normal room tone, in dBFS (RMS): about -60 for a quiet studio, -55 for a room with some air conditioning, -50 for a noisy location. Used when Natural Level is on.";
            default: return "";
        }
    }
}
