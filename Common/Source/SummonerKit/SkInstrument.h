#pragma once

// Opt-in instrument layer for the Summoner Kit (plain C++, no JUCE).
//
// A plugin becomes an instrument by setting `static constexpr bool isInstrument = true;`
// in its Traits and giving its Dsp `void midiEvent (int type, int channel, int d1, int d2)`.
// SkProcessor then: accepts MIDI, has no audio input by default (an optional "Input" bus the
// host may enable, e.g. for recording), and calls midiEvent at the sample the event falls on.
// Plugins without isInstrument are untouched.
//
//   type          channel   d1               d2
//   noteOn   (1)  1..16     note 0..127      velocity 1..127
//   noteOff  (2)  1..16     note             velocity
//   allOff   (3)  1..16     -                -
//   cc       (4)  1..16     controller       value 0..127
//   bend     (5)  1..16     value 0..16383   -
//
// The CMake side is summoner_add_instrument() in Common/common.cmake.
// Below: helpers an instrument engine can use (voices, kit-mode key map, note maths).
// Test: tests/instrument_test.cpp.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace sk { namespace inst
{
    enum MidiType { noteOn = 1, noteOff = 2, allOff = 3, cc = 4, bend = 5 };

    inline double noteToHz (double note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }

    // velocity 1..127 -> 0..1; curve 1 = linear, <1 = softer hits reach further, >1 = harder
    inline double velToIntensity (int vel, double curve = 1.0)
    {
        const double v = std::min (127, std::max (0, vel)) / 127.0;
        return std::pow (v, std::max (0.05, curve));
    }

    // Kit mode: `count` keys from `low` up each play their own event slot (0..count-1).
    struct KeyMap
    {
        int low = 36, count = 16;
        int slot (int note) const { const int k = note - low; return (k >= 0 && k < count) ? k : -1; }
    };

    // Chromatic mode: semitones above the root key (the engine adds its own base pitch).
    inline double semitonesFrom (int note, int root) { return (double) (note - root); }

    // A fixed pool of N voices. noteOn picks a free voice, else steals the oldest; a non-zero
    // choke group first cuts every voice of that group. The engine owns the sound of each
    // voice: it calls voiceDone (v) when a voice has finished.
    template <int N>
    struct VoicePool
    {
        static_assert (N >= 1 && N <= 32, "VoicePool: 1..32 voices");

        struct Slot { bool active = false, held = false; int note = -1, group = 0; std::uint32_t age = 0; };
        struct Start { int voice = -1; std::uint32_t chokeMask = 0; bool stolen = false; };

        std::array<Slot, N> slot {};
        std::uint32_t clock = 0;

        // chokeMask: other voices to fade out now (same group, or the one stolen). The returned
        // voice is the one to (re)start.
        Start noteOn (int note, int group = 0)
        {
            Start r;
            if (group > 0)
                for (int i = 0; i < N; ++i)
                    if (slot[(size_t) i].active && slot[(size_t) i].group == group)
                        r.chokeMask |= 1u << i;

            int v = -1;
            for (int i = 0; i < N; ++i)
                if (! slot[(size_t) i].active && (r.chokeMask & (1u << i)) == 0) { v = i; break; }
            if (v < 0 && r.chokeMask != 0)   // reuse a choked voice rather than stealing another
                for (int i = 0; i < N; ++i)
                    if (r.chokeMask & (1u << i)) { v = i; break; }
            if (v < 0)
            {
                std::uint32_t oldest = 0xffffffffu;
                for (int i = 0; i < N; ++i)
                    if (slot[(size_t) i].age < oldest) { oldest = slot[(size_t) i].age; v = i; }
                r.stolen = true;
            }
            r.chokeMask &= ~(1u << v);
            slot[(size_t) v] = { true, true, note, group, ++clock };
            r.voice = v;
            return r;
        }

        // voices that were holding `note` (gate mode releases these; one-shots ignore it)
        std::uint32_t noteOff (int note)
        {
            std::uint32_t m = 0;
            for (int i = 0; i < N; ++i)
                if (slot[(size_t) i].active && slot[(size_t) i].held && slot[(size_t) i].note == note)
                {
                    slot[(size_t) i].held = false;
                    m |= 1u << i;
                }
            return m;
        }

        std::uint32_t releaseAll()
        {
            std::uint32_t m = 0;
            for (int i = 0; i < N; ++i)
                if (slot[(size_t) i].active && slot[(size_t) i].held) { slot[(size_t) i].held = false; m |= 1u << i; }
            return m;
        }

        void voiceDone (int v) { if (v >= 0 && v < N) slot[(size_t) v].active = false; }
        void reset() { slot = {}; clock = 0; }

        int activeCount() const
        {
            int c = 0;
            for (const auto& s : slot) c += s.active ? 1 : 0;
            return c;
        }
    };
}}
