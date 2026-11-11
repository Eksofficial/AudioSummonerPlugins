#pragma once

// The four Conflux time Invocations (plain C++, no JUCE, no allocation in process()):
// The Halt, The Stammer, Rend, Stillness.  SKELETON: pass-through, to be filled in (Conflux 1.3.0).
//
// Contract (every Invocation): prepare (sr) allocates; reset() clears state; seed (s) sets random choices
// (same seed, same sound); control (e, clk) runs every kCtl samples with e = the effective parameter
// values (double[kNumParams], Sigil and macro modulation already added, in the parameter's own units),
// reading with nrm (e, p) for 0..1; process (l, r) works in place and includes the Invocation's own Mix.
// om[0], om[1] are its two Omens (0..1, smooth), named in kOmenNames[inv]. Hook fields are set by the
// engine from other Invocations' Omens before control() and are 0 when the Binding is off.
// Time: use clk.hz (sync, freeHz), clk.seconds (sync, freeSec), clk.phase (sync), clk.bpm, clk.beat.
// Latency: none (these must not delay the dry path).

#include "ConfluxCommon.h"

namespace cfx
{
    // The Halt (tape stop): varispeed on a 2 s ring buffer.
    //  pHtMode: Manual (Speed sets the playback speed ratio directly, negative plays backwards) | Tape Stop (while
    //  pHtSwitch is on the speed glides to 0 over pHtStop seconds, when off it winds back to 100% over pHtWind) |
    //  Reverse (plays backwards at |Speed|) | Fwd-Rev (alternates forward and backward each time the speed passes 0).
    //  Wow (slow pitch drift, ~0.5 Hz) and Flutter (fast, ~7 Hz) modulate the speed. pHtUseSeq: pHtSeq is a 16-bit mask,
    //  step n on = stopped, one step per 1/16 of the shared beat.  The dry path is the buffer read position, so at speed
    //  1 it is the input (a short fixed delay is not allowed: keep zero latency by crossfading to the live input at speed 1).
    //  Omens: om[0] = Slowing (1 - |speed|), om[1] = Wow (wow + flutter depth in use).
    struct HaltInv
    {
        double om[2] {};
        void prepare (double) {}
        void reset() {}
        void seed (uint32_t) {}
        void control (const double*, const Clock&) {}
        inline void process (double&, double&) {}
    };

    // The Stammer (stutter): captures the last slice and repeats it.
    //  pStDiv: repeat length (kStamDivs, in beats via the clock, 1/4 .. 1/16T). pStSlice: portion of the division actually
    //  played (10..100%). pStPitch: pitch step per repeat in semitones (each repeat is one step higher or lower, wraps after 8).
    //  pStGate: depth of a gate across the slice. pStTrig: Always (stutters constantly) | On Hits (a hit starts a burst
    //  of repeats that lasts a few divisions) | Switch (pStSwitch on = stuttering). pStSwing swings every second repeat.
    //  pStUseSeq: the sequence decides which repeats sound: pStLen steps (16/32/48/64), bits of pStSeq0..3 (16 each),
    //  one step per division. Captures from a rolling 2 s buffer.
    //  Omens: om[0] = Repeat (phase within the current repeat 0..1, 0 when idle), om[1] = Stack (how many repeats in this burst / 8).
    struct StammerInv
    {
        double om[2] {};
        void prepare (double) {}
        void reset() {}
        void seed (uint32_t) {}
        void control (const double*, const Clock&) {}
        inline void process (double&, double&) {}
    };

    // Rend (circuit-bent buffer mangler): rolling 2 s buffer, seven zones (pRdZone: which seventh of the last 2 s is read),
    //  six modes (pRdMode): Reverse chunk | Skip (jump the read position) | Tear (random-length stutters/gaps) |
    //  Bit Shift (bit-reduce and xor the samples, pRdBits) | Pitch Drop (read speed falls then recovers) | Freeze.
    //  pRdTear: how often it happens, pRdRate/pRdSync: how fast events come (sync: on beat divisions), pRdSmear: crossfade length.
    //  pRdScratch: DJ scratch, bipolar speed of a read head dragged across the zone (a Sigil or the pad moves it).
    //  hookTear: from a Binding (0): none used by others. Omens: om[0] = Tear (activity 0..1), om[1] = Scratch (|scratch| 0..1).
    //  Seeded: the same seed and settings repeat the same pattern.
    struct RendInv
    {
        double om[2] {};
        void prepare (double) {}
        void reset() {}
        void seed (uint32_t) {}
        void control (const double*, const Clock&) {}
        inline void process (double&, double&) {}
    };

    // Stillness (stretch and freeze): granular time-stretch of a rolling buffer, pitch independent.
    //  pSlStretch 0.25..8x (1 = plays the live input through unchanged, crossfading to the stretched grain cloud as it moves
    //  away from 1 so there is no latency at 1), pSlFreeze holds the buffer, pSlGrain size in ms (pSlSync: when not Free the
    //  grain size is one beat division from the clock), pSlSmear: randomised grain position/density, pSlPitch semitones,
    //  pSlPos: how far back in the buffer the cloud sits (0 = just now), pSlWidth: stereo spread of the grains.
    //  Hook: holdIn (0..1, from the Echo's Ghosts Omen): blends the freeze in even when pSlFreeze is off.
    //  Omens: om[0] = Hold (freeze amount in use), om[1] = Smear (grain activity).
    struct StillInv
    {
        double om[2] {};
        double holdIn = 0.0;
        void prepare (double) {}
        void reset() {}
        void seed (uint32_t) {}
        void control (const double*, const Clock&) {}
        inline void process (double&, double&) {}
    };
}
