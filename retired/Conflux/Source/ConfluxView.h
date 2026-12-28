#pragma once

// What the Conflux engine tells the editor (a plain struct, copied about 30 times a second).

#include "ConfluxParamTable.h"

namespace cfx
{
    struct View
    {
        int slot[kSlots] {};                 // Inv at each used ring place, in signal order (compact: empty places skipped); -1 after the last
        float omen[kSlots][2] {};            // the two Omens (0..1) of each
        int lane[kLanes] {};                 // Inv in the parallel lane, or -1
        float laneOmen[kLanes][2] {};
        float sig[kSigils] {};               // each Sigil's value 0..1
        int sigTarget[kSigils][3] {};        // Inv each of its three targets belongs to, or -1 (not set, or a Sigil / master control)
        bool bindOn[kBinds] {};              // switched on and both Invocations standing in the ring or lane
        float bands[8] {};                   // input level in 8 bands (low to high), 0..1, for visuals
        float inLevel = 0.0f, outLevel = 0.0f;   // 0..1
        float outL = 0.0f, outR = 0.0f;      // 0..1 peaks since the last copy
        float rot = 0.0f, gr = 0.0f;         // Decay's rot, Suppression's gain reduction (0..1)
        int suppTarget = -1;
        float beat = 0.0f;                   // 0..1 phase of the current beat (for pulsing visuals)
        float bpm = 120.0f;
        bool playing = false;
        float macro[kMacros] {};             // macro values 0..1 as the engine sees them
        float padX = 0.5f, padY = 0.5f;
        long long ticks = 0;                 // increments every control update; the editor can detect new data
    };
}
