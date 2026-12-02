#pragma once

// Penrose parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace pen
{
    enum ParamIndex
    {
        // on the ring
        pClimb,         // how fast it rises, semitones per second (free-running)
        pReach,         // how tall the stair is: octaves, one voice each
        pWeave,         // 0 = the stack of shifted copies, 100 = the sweeping filters
        pBell,          // how few octaves are heard at once: wide and smooth to narrow and obvious
        pCentre,        // where the stair is centred: pitch of the stack / frequency of the sweep, semitones
        pFeed,          // how much of the climbing sound goes round again (each repeat climbs further)
        pEcho,          // time of each repeat
        pSpread,        // left and right climb out of step with each other
        pMix,
        // in the drawer
        pDir,           // up, down, or up-and-down
        pSync,          // follow the host's tempo: the climb is locked to the song position
        pBars,          // with Sync: bars for each octave of climb
        pGrain,         // size of the grains of the shifted stack: tight or smooth
        pSharp,         // how narrow the sweeping filters are
        pNotch,         // the sweep cuts rising notches instead of lifting rising peaks
        pTone,          // softens the climbing sound (and what goes round again)
        pFreeze,        // hold the last moment of the input and climb it forever
        pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdReset = 0 };

    inline const char* const kDirs[] = { "Up", "Down", "Up and down" };
    inline const char* const kBarNames[] = { "1/2 bar", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" };
    inline const double kBarValues[] = { 0.5, 1.0, 2.0, 4.0, 8.0, 16.0 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("climb",   "Climb",   0.0f, 48.0f, 0.1f, 12.0f, 1, "st/s", 10.0f),
        sk::cont ("reach",   "Reach",   3.0f, 8.0f, 1.0f, 8.0f, 0, "oct"),
        sk::cont ("weave",   "Weave",   0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("bell",    "Bell",    0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("centre",  "Centre", -12.0f, 12.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont ("feed",    "Feedback", 0.0f, 90.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("echo",    "Echo",    60.0f, 1000.0f, 1.0f, 300.0f, 0, "ms", 250.0f),
        sk::cont ("spread",  "Spread",  0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("mix",     "Mix",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("dir",   "Direction", kDirs, 0),
        sk::toggle ("sync",  "Sync to tempo", false),
        sk::choice ("bars",  "Bars per octave", kBarNames, 1),
        sk::cont ("grain",   "Grain",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("sharp",   "Sharpness", 0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::toggle ("notch", "Notches", false),
        sk::cont ("tone",    "Tone",    1000.0f, 20000.0f, 10.0f, 12000.0f, 0, "Hz", 4000.0f),
        sk::toggle ("freeze", "Freeze", false),
        sk::cont ("output",  "Output", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling", "Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Barber Pole",       {} },
            { "Endless Riser",     { { pClimb, 9 }, { pReach, 7 }, { pBell, 30 }, { pSpread, 40 } } },
            { "Sinking Feeling",   { { pDir, 1 }, { pClimb, 5 }, { pReach, 7 }, { pBell, 30 } } },
            { "Cathedral Stair",   { { pClimb, 3 }, { pReach, 7 }, { pFeed, 55 }, { pEcho, 420 }, { pTone, 8000 }, { pGrain, 80 }, { pSpread, 55 } } },
            { "Sweep the Noise",   { { pWeave, 100 }, { pClimb, 8 }, { pSharp, 70 }, { pBell, 40 } } },
            { "Notch Ladder",      { { pWeave, 100 }, { pNotch, 1 }, { pClimb, 6 }, { pSharp, 55 }, { pBell, 25 } } },
            { "Hybrid Spire",      { { pWeave, 45 }, { pClimb, 7 }, { pSharp, 50 }, { pSpread, 60 }, { pReach, 7 } } },
            { "Locked to the Bar", { { pSync, 1 }, { pBars, 1 }, { pReach, 6 }, { pBell, 30 } } },
            { "Slow Vertigo",      { { pClimb, 1.5f }, { pReach, 8 }, { pBell, 20 }, { pSpread, 50 }, { pGrain, 90 } } },
            { "Ghost Stair",       { { pFeed, 45 }, { pEcho, 600 }, { pGrain, 85 }, { pTone, 6000 }, { pClimb, 2.5f }, { pSpread, 70 }, { pMix, 70 }, { pReach, 7 } } },
            { "Up and Down",       { { pDir, 2 }, { pClimb, 10 }, { pReach, 6 } } },
            { "Rising Echoes",     { { pFeed, 70 }, { pEcho, 250 }, { pClimb, 12 }, { pReach, 5 }, { pMix, 60 }, { pTone, 7000 } } },
            { "A Hint of Climb",   { { pMix, 35 }, { pClimb, 6 }, { pReach, 6 } } },
            { "Siren Tower",       { { pClimb, 24 }, { pReach, 5 }, { pBell, 55 }, { pGrain, 15 } } },
            { "Dark Descent",      { { pDir, 1 }, { pClimb, 4 }, { pCentre, -7 }, { pTone, 5000 }, { pFeed, 40 }, { pEcho, 380 } } },
            { "Glass Staircase",   { { pWeave, 70 }, { pClimb, 10 }, { pCentre, 5 }, { pSharp, 80 }, { pBell, 50 }, { pReach, 5 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pClimb:  return "How fast it rises, in semitones per second (12 = an octave every second). With Sync on, the song position sets the speed instead.";
            case pReach:  return "How tall the stair is, in octaves (one voice per octave). Taller is smoother and harder to place; shorter is more obvious.";
            case pWeave:  return "0 = a stack of pitch-shifted copies of your sound, all climbing (best on pads, voices, tones). 100 = a stack of sweeping filters that climb through your sound (best on noise, drums, cymbals). In between uses both.";
            case pBell:   return "How few octaves are heard at once. Low = wide and smooth, the climb is hard to follow. High = narrow, and each rising line stands out.";
            case pCentre: return "Where the stair is centred: moves the whole stack up or down in pitch, or the sweep up or down in frequency.";
            case pFeed:   return "How much of the climbing sound goes round again. Each repeat climbs further, so echoes rise forever. Keep it under about 80%.";
            case pEcho:   return "Time between repeats. With Sync on it snaps to a note length at the host's tempo.";
            case pSpread: return "Moves the left and right sides of the climb out of step with each other, for a wide, shimmering stereo image.";
            case pMix:    return "Dry (your sound, delayed to line up) to wet (the climb).";
            case pDir:    return "Up, Down, or Up and down (it climbs a few octaves, then comes back).";
            case pSync:   return "Locks the climb to the song position, so it repeats exactly every time the song loops or you start from the same place. Climb is then set by Bars per octave.";
            case pBars:   return "With Sync on: how many bars each octave of climb takes (assumes 4/4).";
            case pGrain:  return "Size of the grains of the shifted stack. Tight is sharper and more percussive; smooth is softer and better on sustained sounds.";
            case pSharp:  return "How narrow the sweeping filters are. Low = broad colour; high = clear rising lines.";
            case pNotch:  return "The sweep cuts rising notches in your sound instead of lifting rising peaks.";
            case pTone:   return "Softens the climbing sound, and what goes round again, so repeats stay smooth.";
            case pFreeze: return "Holds the last moment of the input and climbs it forever, until you let go.";
            case pOutput: return "Output level.";
            case pCeiling:return "Maximum output level (look-ahead limiter).";
            default:      return "";
        }
    }
}
