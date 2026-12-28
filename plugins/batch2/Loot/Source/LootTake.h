#pragma once

// Loot takes (3.2.0): what makes one take of a loot differ from the next, so that you hear it at once and it is still the same
// loot. A take keeps the Kind, the key, the number of notes, the last note and the closing chord. What changes:
//   melody  one of eight ways to the last note (kClimb is the run every loot had before 3.2.0)
//   rhythm  even, a rush to the last note, a rush away from the first, or a gallop
//   colour  the chime leads, your sound leads, short notes, long notes, or an octave on top
//   sparkle spread out, all on the first note, or all on the last
// A seed with its top bit set is a take of this kind. Every seed made before 3.2.0 has that bit clear and plays exactly as it
// always did, so old sessions and presets keep their sound until ANOTHER TAKE. Plain C++ (no JUCE).

#include "SkDsp.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace lot::take
{
    constexpr unsigned int kNew = 0x80000000u;
    inline bool isNew (unsigned int seed) { return (seed & kNew) != 0; }

    constexpr int kMelodies = 8, kClimb = 7, kMaxNotes = 12;
    enum Rhythm { even, rushIn, rushOut, gallop, kRhythms };
    enum Colour { chimeLeads, yoursLeads, plucked, ringing, octave, kColours };
    enum Glitter { spread, onFirst, onLast, kGlitters };

    struct Take { bool isNew = false; int melody = kClimb, rhythm = even, colour = plucked, glitter = spread; };

    inline Take draw (sk::Rng& r, int notMelody)
    {
        Take t; t.isNew = true;
        do t.melody = r.below (kMelodies); while (t.melody == notMelody);
        t.rhythm = r.below (kRhythms); t.colour = r.below (kColours); t.glitter = r.below (kGlitters);
        return t;
    }
    // the stream a seed's variations come from (PLAY starts it again every time)
    inline void seedVary (sk::Rng& r, unsigned int seed) { r.seed (seed * 2654435761u + 77u); }
    // what PLAY gives for this seed
    inline Take of (unsigned int seed)
    {
        if (! isNew (seed)) return {};
        sk::Rng r; seedVary (r, seed);
        return draw (r, -1);
    }
    // A new seed, made from `from`, whose melody is none of `avoid` (one bit each) and whose colour and rhythm are not both `last`'s.
    inline unsigned int next (unsigned int from, unsigned int avoid, const Take& last)
    {
        sk::Rng r; r.seed (from);
        if ((avoid & 0xffu) == 0xffu) avoid = 1u << last.melody;
        for (;;)
        {
            const unsigned int s = r.next() | kNew;
            const Take t = of (s);
            if ((avoid >> t.melody & 1u) != 0 || (last.isNew && t.colour == last.colour)) continue;
            return s;
        }
    }
    // Eight takes with eight melodies: the first is `seed` itself, so it is the one PLAY gives.
    inline std::array<unsigned int, 8> eight (unsigned int seed)
    {
        std::array<unsigned int, 8> s { seed };
        Take last = of (seed);
        unsigned int used = 1u << last.melody;
        for (int k = 1; k < 8; ++k)
        {
            s[(size_t) k] = next (seed ^ ((unsigned int) k * 0x9e3779b9u), used, last);
            last = of (s[(size_t) k]);
            used |= 1u << last.melody;
        }
        return s;
    }

    //======================================================================
    // The melodies. A way over a run of four notes or more: which step of the Kind's own run note i of n plays.
    enum Way { zig, knock, top, fall, echo, settle, pedal, skip, pairs, pickup, arpeggio, wholeTones };
    inline int stepOf (int way, int i, int n)
    {
        const int last = n - 1;
        if (i >= last) return last;
        switch (way)
        {
            case zig:    { const int j = (i & 1) ? i - 1 : i + 1; return j >= last ? i : j; }                                       // 1 0 3 2 ...
            case knock:  { const int h = (n + 1) / 2; return i < h ? 0 : (int) std::lround ((double) (i - h + 1) * last / (n - h)); }   // 0 0 0 and up
            case top:    return i == 0 ? last : i - 1;                                                                              // the last note first
            case fall:   return last - 1 - i;                                                                                       // down, then a leap
            case echo:   return std::min (last - 1, (i / 4) * 2 + (i & 1));                                                         // 0 1 0 1 2 3 2 3
            case settle: return i == last - 2 ? last : i;                                                                           // touches the last note early
            case pedal:  return (i & 1) ? last : std::min (last - 1, i / 2);                                                        // against the last note
            case skip:   return i == 0 ? 0 : std::min (last - 1, (i & 1) ? i + 1 : i - 1);                                          // 0 2 1 4 3
            case pairs:  return i / 2;                                                                                              // 0 0 1 1 2 2
            default:     return i;
        }
    }

    // notes: the Kind's own run of n notes (semitones above the root), changed in place
    inline void melody (int kind, int which, int n, std::array<float, kMaxNotes>& notes)
    {
        if (which == kClimb || n < 1) return;
        const auto run = notes;
        if (n == 1)
        {   // one blip: another note of the chord
            static const float a[kClimb] = { 4, 7, -5, -8, 12, -3, -12 };
            notes[0] = a[which];
            return;
        }
        if (n == 2)
        {   // where the last note comes from, in semitones from it (Level Up and Power-Up never have two notes)
            static const float from[8][kClimb] =
            {
                { -12, -8, -3, -7, -10, 0, -1 },      // Coin
                { -12, -5, -3, 0, -8, -10, -1 },      // Gem
                { -12, -5, -3, 0, -8, -10, -7 },      // (Level Up)
                { -12, -3, 0, -5, -8, -10, -15 },     // Menu: never falls
                { -12, -5, -3, 0, -8, -10, -7 },      // (Power-Up)
                { -12, -5, -9, -2, -16, -21, -7 },    // Heal: never knocks
                { -12, -5, 0, -3, -8, -10, -19 },     // Unlock
                { 1, 11, 3, 0, 2, 13, 10 },           // Error: never rises
            };
            notes[0] = run[1] + from[kind][which];
            return;
        }
        if (n == 3)
        {
            static const float level[kClimb][2] = { { 4, 0 }, { 0, 0 }, { -5, 0 }, { 4, 4 }, { 0, 7 }, { -5, 4 }, { -5, -5 } };        // to 7, from below
            static const float menu[kClimb][2]  = { { 0, 0 }, { 0, 4 }, { 4, 7 }, { 7, 7 }, { -5, 0 }, { -5, 7 }, { 0, 12 } };         // to 12, never falls
            static const float heal[kClimb][2]  = { { 4, 0 }, { 7, 0 }, { 7, 4 }, { -5, 0 }, { -5, 4 }, { 2, 4 }, { 4, 2 } };          // to 7, never knocks
            static const float error[kClimb][2] = { { 0, 0 }, { 6, 6 }, { 0, -5 }, { 6, -5 }, { -5, -5 }, { -6, -6 }, { 5, -1 } };     // to -6, never rises
            static const int any[kClimb][2]     = { { 1, 0 }, { 0, 0 }, { 2, 0 }, { 1, 1 }, { 0, 2 }, { 2, 1 }, { 2, 2 } };
            const float (*t)[2] = kind == 2 ? level : kind == 3 ? menu : kind == 5 ? heal : kind == 7 ? error : nullptr;
            for (int i = 0; i < 2; ++i) notes[(size_t) i] = t != nullptr ? t[which][i] : run[(size_t) any[which][i]];
            return;
        }
        static const int free[kClimb]  = { zig, knock, top, fall, echo, settle, pedal };           // Coin, Gem, Unlock
        static const int climbs[kClimb] = { zig, knock, pickup, skip, echo, settle, pairs };       // Level Up, Menu (and Error, whose run falls)
        static const int runs[kClimb]  = { zig, knock, arpeggio, wholeTones, echo, skip, pairs };  // Power-Up
        static const int soft[kClimb]  = { zig, skip, top, fall, echo, settle, pickup };           // Heal
        const int way = (kind == 2 || kind == 3 || kind == 7 ? climbs : kind == 4 ? runs : kind == 5 ? soft : free)[which];
        const float end = run[(size_t) (n - 1)];
        if (way == wholeTones || way == arpeggio)
        {   // the run in another scale, up to the same last note
            static const float chord[] = { 0, 4, 7 };
            for (int i = 0; i < n; ++i)
            {
                const int k = n - 1 - i, c = k % 6;   // steps under the last note (a long chord run climbs twice)
                notes[(size_t) i] = way == wholeTones ? end - 2.0f * (float) k : end + chord[(3 - c % 3) % 3] - 12.0f * (float) ((c + 2) / 3);
            }
            return;
        }
        if (way == pickup)
        {   // from outside the run, then up it
            notes[0] = kind == 7 ? 7.0f : -5.0f;
            for (int i = 1; i < n - 1; ++i) notes[(size_t) i] = run[(size_t) (i - 1)];
            return;
        }
        for (int i = 0; i < n; ++i) notes[(size_t) i] = run[(size_t) stepOf (way, i, n)];
    }

    // When note k of n falls, in steps. The first and the last keep their places (of two notes, the gap changes); steps under 40 ms
    // stay even, or the notes would run together.
    inline double when (int rhythm, int k, int n, double stepSeconds)
    {
        if (k <= 0 || stepSeconds < 0.04) return k;
        if (n == 2) { static const double gap[kRhythms] = { 1.0, 1.45, 0.65, 1.2 }; return gap[rhythm]; }
        const int last = n - 1;
        if (k >= last) return k;
        switch (rhythm)
        {
            case rushIn:  return k * 0.62;
            case rushOut: return last - (last - k) * 0.68;
            case gallop:  return (k & 1) ? k + 0.38 : k;
            default:      return k;
        }
    }

    // What a colour does: levels, how long the notes ring, brightness, an octave on top.
    struct Look { double chime = 1, yours = 1, length = 1, bright = 1, gain = 1; bool octave = false; };
}
