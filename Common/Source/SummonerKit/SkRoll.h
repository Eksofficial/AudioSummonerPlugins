#pragma once

// Roll: the dice of the five machines (plain C++, no JUCE). One seed gives every machine the same key, scale, rhythm style and length;
// each machine's XxxRoll.h (beside its engine) turns that into its own pattern and sound. Opt-in: Traits::roll in SkProcessor.h.
// Volume and output settings are never rolled.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>
#include "SkParams.h"
#include "SkSteps.h"

namespace sk { namespace roll
{
    enum What { kPatterns = 1, kPitch = 2, kSounds = 4, kFeel = 8, kAll = 15 };
    enum Strength { kNudge = 0, kVary, kNew };
    struct Choice { int what = kAll, strength = kVary; std::uint32_t seed = 1; };

    struct Rng   // (the same names as juce::Random, so that a machine's lots read the same)
    {
        std::uint64_t s;
        explicit Rng (std::uint64_t seed) : s (seed * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull) {}
        std::uint64_t next() { std::uint64_t z = (s += 0x9E3779B97F4A7C15ull); z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return z ^ (z >> 31); }
        float nextFloat() { return (float) (next() >> 40) / 16777216.0f; }
        int nextInt (int n) { return n > 1 ? (int) ((next() >> 33) % (std::uint64_t) n) : 0; }
        bool chance (float p) { return nextFloat() < p; }
    };
    inline Rng rngOf (const Choice& c, int machine, int aspect) { return Rng ((std::uint64_t) c.seed * 1000003ull + (std::uint64_t) (machine * 16 + aspect)); }

    // ---------- what every machine agrees on
    constexpr int kModes = 5, kStyles = 8;
    inline const char* modeName (int m) { static const char* const n[kModes] = { "minor", "phrygian", "harmonic minor", "dorian", "pentatonic minor" }; return n[std::clamp (m, 0, kModes - 1)]; }
    inline const char* styleName (int s) { static const char* const n[kStyles] = { "four on the floor", "trap", "march", "halftime", "broken", "tribal", "industrial", "sparse" }; return n[std::clamp (s, 0, kStyles - 1)]; }
    struct Band
    {
        int key = 0, mode = 0, style = 0, length = 16, swing = 0;
        int scale() const { static constexpr int s[kModes] = { 0, 2, 4, 1, 0 }; return s[mode]; }                  // the pattern's scale (SkSteps.h)
        bool allows (int row) const { return mode != 4 || (row % 7 != 1 && row % 7 != 5); }
        int offset() const { return key > 6 ? key - 12 : key; }                                                    // semitones from C, the short way
        int degree (int i) const                                                                                    // semitones of the i-th note of the scale
        {
            static constexpr int penta[5] = { 0, 3, 5, 7, 10 };
            return mode == 4 ? 12 * (i / 5) + penta[i % 5] : 12 * (i / 7) + steps::scaleAt (scale()).note[i % 7];
        }
    };
    inline Band band (std::uint32_t seed)
    {
        Rng r ((std::uint64_t) seed * 7919ull + 5ull); Band b;
        b.key = r.nextInt (12); b.mode = r.nextInt (kModes); b.style = r.nextInt (kStyles); b.length = r.chance (0.4f) ? 32 : 16;
        b.swing = r.chance (0.7f) ? 0 : 20 + r.nextInt (30); return b;
    }
    struct Groove { const char* kick; const char* back; const char* hat; };                                          // 16 sixteenths
    inline const Groove& groove (int style)
    {
        static const Groove g[kStyles] = { { "x...x...x...x...", "....x.......x...", "..x...x...x...x." }, { "x......x..x.....", "........x.......", "x.x.x.x.x.x.x.x." },
            { "x.......x.......", "....x..x....x.xx", "x...x...x...x..." }, { "x.........x.....", "........x.......", "x...x...x...x..." }, { "x.........x..x..", "....x.......x...", "x.x.x.x.x.x.x.x." },
            { "x.....x...x.....", "....x......x....", "..x..x..x..x..x." }, { "x...x...x...x..x", "....x.......x...", "xx.xxx.xxx.xxx.x" }, { "x...............", "........x.......", "....x.......x..." } };
        return g[std::clamp (style, 0, kStyles - 1)];
    }
    inline bool at (const char* mask, int step) { return mask[step % 16] == 'x'; }

    // ---------- patterns
    struct Step { bool on = false; int vel = 100, row = 0, chance = 100, repeats = 1; bool slide = false; };
    using Lane = std::array<Step, steps::kMax>;
    inline int accent (int step) { return step % 8 == 0 ? 120 : step % 4 == 0 ? 112 : step % 2 == 0 ? 96 : 82; }
    inline void put (Lane& l, int i, int vel, int chance = 100, int repeats = 1) { auto& s = l[(std::size_t) i]; s.on = true; s.vel = vel; s.chance = chance; s.repeats = repeats; }

    // one lane: Nudge moves two or three steps towards the new one, Vary about half, All new all of them. strokes: a step's row is a stroke, part of the pattern
    inline void lay (steps::Pattern& p, int lane, const Lane& fresh, const Choice& c, Rng& r, bool strokes)
    {
        const int len = std::clamp (p.length.load(), 1, steps::kMax);
        auto take = [&] (int i)
        {
            const int k = steps::Pattern::cell (lane, i); const auto& s = fresh[(std::size_t) i];
            if (! s.on) { p.clearCell (k); return; }
            const bool was = p.on[k].load() != 0;
            p.on[k].store (1); p.velocity[k].store ((std::uint8_t) std::clamp (s.vel, 1, 127)); p.chance[k].store ((std::uint8_t) s.chance); p.repeats[k].store ((std::uint8_t) s.repeats); p.slide[k].store (s.slide ? 1 : 0);
            if (strokes) p.row[k].store ((std::uint8_t) s.row); else if (! was) p.row[k].store (0);
        };
        if (c.strength == kNudge)
        {
            std::vector<int> differ; for (int i = 1; i < len; ++i) if ((p.on[steps::Pattern::cell (lane, i)].load() != 0) != fresh[(std::size_t) i].on) differ.push_back (i);
            for (int n = 0; n < (len > 16 ? 3 : 2) && ! differ.empty(); ++n) { const int q = r.nextInt ((int) differ.size()); take (differ[(std::size_t) q]); differ.erase (differ.begin() + q); }
        }
        else for (int i = 0; i < len; ++i) if (c.strength == kNew || r.chance (0.5f)) take (i);
        // never wall to wall
        std::vector<int> lit; for (int i = 0; i < len; ++i) if (p.on[steps::Pattern::cell (lane, i)].load() != 0) lit.push_back (i);
        while ((int) lit.size() > (len * 3) / 4) { const int q = 1 + r.nextInt ((int) lit.size() - 1); p.clearCell (steps::Pattern::cell (lane, lit[(std::size_t) q])); lit.erase (lit.begin() + q); }
    }
    // the length (not on a Nudge), before the lanes are laid
    inline void shape (steps::Pattern& p, const Choice& c, const Band& b) { if (c.strength != kNudge) { p.length.store (b.length); p.rate.store (3); } }
    // never empty
    inline void guard (steps::Pattern& p, int row = 0) { if (p.empty()) { p.on[0].store (1); p.velocity[0].store (120); p.row[0].store ((std::uint8_t) row); p.chance[0].store (100); } }

    // tuned patterns: the key, the scale and the note of each step. rows: the notes a new line would play, one for each step
    inline void tune (steps::Pattern& p, const Choice& c, const Band& b, Rng& r, int octaveNote, const std::array<int, steps::kMax>& rows)
    {
        p.note.store (std::clamp (octaveNote - octaveNote % 12 + b.key, 0, 115)); p.scale.store (b.scale()); p.keyChosen.store (true);
        const int len = std::clamp (p.length.load(), 1, steps::kMax);
        int left = c.strength == kNudge ? 2 : 0;
        for (int i = 0; i < len; ++i)
        {
            const bool take = c.strength == kNew || (c.strength == kVary && r.chance (0.5f)) || (left > 0 && p.on[i].load() != 0 && r.chance (0.2f));
            if (take) { p.row[i].store ((std::uint8_t) rows[(std::size_t) i]); --left; }
            int row = p.row[i].load(); while (row > 0 && ! b.allows (row)) --row; p.row[i].store ((std::uint8_t) row);
        }
    }

    // swing and strengths
    inline void feel (steps::Pattern& p, const Choice& c, const Band& b, Rng& r)
    {
        if (c.strength == kNew) p.swing.store (b.swing); else if (c.strength == kVary) p.swing.store ((p.swing.load() + b.swing + 1) / 2); else p.swing.store (std::clamp (p.swing.load() + r.nextInt (9) - 4, 0, 100));
        const int spread = c.strength == kNudge ? 6 : 14;
        for (int l = 0; l < p.lanes(); ++l) for (int i = 0; i < std::clamp (p.length.load(), 1, steps::kMax); ++i)
        {
            const int k = steps::Pattern::cell (l, i); if (p.on[k].load() == 0) continue;
            const int v = c.strength == kNew ? accent (i) + r.nextInt (13) - 6 : (int) p.velocity[k].load() + r.nextInt (2 * spread + 1) - spread;
            p.velocity[k].store ((std::uint8_t) std::clamp (v, 40, 127));
        }
    }

    // ---------- controls
    using Lots = std::vector<std::pair<int, float>>;
    inline bool among (int id, std::initializer_list<int> list) { return std::find (list.begin(), list.end(), id) != list.end(); }
    inline void set (float* v, const ParamInfo* info, int id, float to) { v[id] = std::clamp (to, info[id].lo, info[id].hi); }
    // one control: Nudge moves it a few percent (a switch or a source stays, and so does a control that is at nothing), Vary takes the new value half the time
    inline void turn (float* v, const ParamInfo* info, int id, float fresh, const Choice& c, Rng& r, bool source)
    {
        if (c.strength == kNew) set (v, info, id, fresh);
        else if (c.strength == kVary) { if (r.chance (0.5f)) set (v, info, id, fresh); }
        else if (! source && v[id] > info[id].lo) set (v, info, id, v[id] + (r.nextFloat() - 0.5f) * 0.08f * (info[id].hi - info[id].lo));
    }
    // how far an untuned machine is moved into the key, in semitones: the short way from where its sound is tuned, so that a low gong stays low and
    // a high hat high. stayNear: what would end more than an octave from the middle, and further out than it was, goes the other way
    inline float intoKey (float now, const Band& b, bool stayNear = false)
    {
        float d = std::fmod ((float) b.offset() - std::round (now), 12.0f); if (d > 6.0f) d -= 12.0f; else if (d < -5.0f) d += 12.0f;
        const float to = std::round (now) + d; if (stayNear && std::abs (to) > 12.0f && std::abs (to) > std::abs (now)) d += to > 0.0f ? -12.0f : 12.0f;
        return std::round (now) + d - now;
    }
    // the same for a roll's strength: all of it, half of it, or one semitone
    inline float keyStep (float now, const Choice& c, const Band& b) { const float d = intoKey (now, b, true); return c.strength == kNew ? d : c.strength == kVary ? std::round (0.5f * d) : d > 0.5f ? 1.0f : d < -0.5f ? -1.0f : 0.0f; }
    // the random amounts and Vary
    inline void loose (float* v, const ParamInfo* info, const Choice& c, Rng& r, int vary, int first, int count)
    {
        turn (v, info, vary, 5.0f + 30.0f * r.nextFloat(), c, r, false);
        for (int i = first; i < first + count; ++i) { const float fresh = r.chance (0.25f) ? 5.0f + 30.0f * r.nextFloat() : 0.0f; turn (v, info, i, fresh, c, r, false); }
    }
}}
