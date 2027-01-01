#pragma once

// Nimbus's simple main page (1.27.0): five dials. What they stand for follows the mode, Tempo Sync and Freeze, so that none of them is a dead knob
// (in the Looping Delay, Density does nothing and Position is the time; with Sync on, the song's beats set the length). The window and
// tests/t_simple.cpp read the same table.

#include "NimbusParams.h"

namespace nmb
{
    inline constexpr int kSimpleDials = 5;
    struct SimpleDial { int param; const char* name; const char* says; bool held = false; };   // held: greyed, it can change nothing just now

    inline SimpleDial simpleDial (int slot, int mode, bool sync, bool frozen)
    {
        const bool delay = mode == 2, spectral = mode == 3;
        switch (slot)
        {
            case 0:
                if (spectral && frozen) return { pSize, "Blur", "HELD WHILE FROZEN", true };   // the frozen spectrum no longer smears
                if (sync)  return { pNote, delay ? "Time" : spectral ? "Blur" : "Size", "IN STEPS WITH THE SONG" };
                if (delay) return frozen ? SimpleDial { pSize, "Loop", "SHORT OR LONG LOOP" } : SimpleDial { pPosition, "Time", "SHORT OR LONG DELAY" };
                return spectral ? SimpleDial { pSize, "Blur", "HOW LONG IT SMEARS" } : SimpleDial { pSize, "Size", "SHORT OR LONG PIECES" };
            case 1:
                if (delay)     return { pFeedback, "Feedback", "HOW MANY REPEATS" };
                if (mode == 1) return { pDensity, "Speed", "FAST, NORMAL OR SLOW" };
                return spectral ? SimpleDial { pDensity, "Detail", "THIN OR FULL SOUND" } : SimpleDial { pDensity, "Density", "FEW OR MANY AT ONCE" };
            case 2:  return { pPitch, "Pitch", "LOWER OR HIGHER" };
            case 3:  return { pTexture, "Texture", spectral ? "CLEAR TO WHISPERY" : "SOFT OR SHARP EDGES" };
            default: return { pReverb, "Reverb", "HOW MUCH SPACE" };
        }
    }
}
