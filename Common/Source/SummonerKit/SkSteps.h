#pragma once

// Opt-in step sequencer for a kit instrument (plain C++, no JUCE): one row of up to 32 steps, a velocity for each. The window's
// strip is SkStepsUI.h. Deadfall is the example to copy.
//
// In the engine (the Dsp):
//   sk::steps::Pattern steps;  sk::steps::Player player;
//   prepare (sr)                player.prepare (sr);
//   reset()                     player.reset();                          (the pattern stays: never copy or clear it in reset or operator=)
//   setTransport (bpm, ppq, p)  player.begin (steps, bpm, ppq, p);       (once per block, SkProcessor calls it)
//   process(), first thing      player.tick (steps, [&] (const sk::steps::Hit& h) { noteOn (h.note, h.velocity / 127.0); }, [&] (int note) { noteOff (note); });
//   std::string saveExtra() const              { return steps.save(); }  (SkProcessor saves it with the session; presets leave it alone)
//   bool loadExtra (const std::string& s)      { steps.load (s); return true; }
//   sk::steps::Pattern& pattern() const        { return steps; }         (steps is mutable: the window writes it, every value is one atomic)
//
// The pattern follows the host (bar 1 is step 1, to the sample) while the host plays, and runs by itself from its Play button. An
// empty pattern plays nothing, so an older session sounds as it did.
// Two extras a plugin may use: `mark`, a second state for a step (a hat that is left open), and `lead`, for a sound that lands some
// time after its note: Player::lead is that time in quarter notes, and each hit then comes early by Hit::early so that it lands on its step.
// Opt-in, a note for each step (Springald): set `pattern.tuned = true` once in the engine's constructor. Every step then has a `row`, counted up a scale
// from the key (row 0 is the key itself, seven rows an octave), Hit::note is that step's note, and the strip shows the scale and the notes.
// Without it nothing changes: the same sound, the same saved text, the same strip.
// Opt-in, a voice for each step (Testudo): with `tuned`, also set `pattern.voices` to how many sounds the engine has. A row is then a voice, not a note of
// a scale: Hit::note is the key plus the row, and the strip writes the voice's number. `pattern.markAlone` lets a marked step play without being on
// (Hit::on is false then): something that happens on a step by itself.
// Rows (Testudo, Caltrop): `voices` is also the number of rows a pattern has, so several can play on one step. Cell c = lane * kMax + step; a plain pattern is row 0.
// Every step also has a chance, repeats (1 to 8 inside the step) and a slide: the note before is held until this one and Hit::slide says to glide there; a slide to the
// same note is a tie and plays no hit. There are four patterns, A to D: `want (slot)` changes at the next bar. The dice of a chance come from the place in the song, so
// every machine that plays together rolls the same, and a render repeats.
// Opt-in, strokes (Palisade): with `voices`, set `pattern.strokes` to how many ways a voice can be struck. A step's `row` is then its stroke (Hit::stroke).
// `midiFile (pattern)` is one round of it as a MIDI file.
// Test: tests/steps_test.cpp.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace sk { namespace steps
{
    constexpr int kMax = 32, kRates = 6, kDefaultVelocity = 100, kLanes = 8, kCells = kLanes * kMax, kSlots = 4, kRepeats = 8;
    constexpr double kBar = 4.0;                                                       // quarter notes: where a waiting pattern comes in
    inline const char* rateName (int r) { static const char* const n[kRates] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }; return n[std::clamp (r, 0, kRates - 1)]; }
    inline double rateQuarters (int r) { static const double q[kRates] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 }; return q[std::clamp (r, 0, kRates - 1)]; }

    // (tuned patterns) seven notes an octave
    constexpr int kScales = 5, kRows = 15;                                             // two octaves and the key above them
    struct Scale { const char* name; int note[7]; };
    inline const Scale& scaleAt (int i)
    {
        static const Scale s[kScales] = { { "Minor", { 0, 2, 3, 5, 7, 8, 10 } }, { "Dorian", { 0, 2, 3, 5, 7, 9, 10 } }, { "Phrygian", { 0, 1, 3, 5, 7, 8, 10 } }, { "Major", { 0, 2, 4, 5, 7, 9, 11 } }, { "Harmonic", { 0, 2, 3, 5, 7, 8, 11 } } };
        return s[std::clamp (i, 0, kScales - 1)];
    }
    inline int rowSemitones (int scale, int row) { row = std::clamp (row, 0, kRows - 1); return scaleAt (scale).note[row % 7] + 12 * (row / 7); }

    // One pattern's steps. Every value is written whole, from the message thread (or by the audio thread when the patterns change over).
    struct Page
    {
        std::atomic<std::uint8_t> on[kCells] {}, velocity[kCells], mark[kCells] {}, row[kCells] {}, chance[kCells], repeats[kCells], slide[kCells] {};
        std::atomic<int> length { 16 }, rate { 3 }, swing { 0 };                       // swing 0..100: 100 puts every second step half a step late, 67 is a triplet
        Page() { wipe(); }
        Page (const Page&) = delete; Page& operator= (const Page&) = delete;
        void clearCell (int c) { on[c].store (0); mark[c].store (0); velocity[c].store (kDefaultVelocity); row[c].store (0); chance[c].store (100); repeats[c].store (1); slide[c].store (0); }
        void wipe() { for (int c = 0; c < kCells; ++c) clearCell (c); }
        void copyCell (int c, const Page& o, int from) { on[c].store (o.on[from].load()); velocity[c].store (o.velocity[from].load()); mark[c].store (o.mark[from].load()); row[c].store (o.row[from].load()); chance[c].store (o.chance[from].load()); repeats[c].store (o.repeats[from].load()); slide[c].store (o.slide[from].load()); }
        void copy (const Page& o) { for (int c = 0; c < kCells; ++c) copyCell (c, o, c); length.store (o.length.load()); rate.store (o.rate.load()); swing.store (o.swing.load()); }
        bool plainCell (int c) const { return on[c].load() == 0 && mark[c].load() == 0 && velocity[c].load() == kDefaultVelocity && row[c].load() == 0 && chance[c].load() == 100 && repeats[c].load() == 1 && slide[c].load() == 0; }
        bool untouched() const { if (length.load() != 16 || rate.load() != 3 || swing.load() != 0) return false; for (int c = 0; c < kCells; ++c) if (! plainCell (c)) return false; return true; }
    };

    // What the window edits and the engine reads: the pattern that plays, and the other three.
    struct Pattern : Page
    {
        std::atomic<int> note { 36 };
        std::atomic<bool> withHost { true }, keyChosen { false };                      // keyChosen: the player picked the note (otherwise it follows the preset)
        std::atomic<int> scale { 0 }; bool tuned = false;                              // a note for each step; `tuned` is set once, before the pattern is used
        int voices = 0, strokes = 0; bool markAlone = false;                                        // (see the top; set once too)
        std::atomic<bool> play { false };                                              // the strip's own Play button; not saved
        std::atomic<int> now { -1 };                                                   // the step that is playing, for the window; -1 at rest
        std::atomic<int> slot { 0 }, next { -1 }; std::atomic<double> nextAt { -1.0 }; // which of the four plays, which one waits, and for which quarter note (-1: the next bar)
        std::atomic<double> from { kNowhere };                                         // where Play begins (SkMuster.h sets it just before begin(), once or for a few blocks; before 0 it counts down)
        static constexpr double kNowhere = -1.0e9;
        std::atomic<int> laneKey[kLanes];                                              // a row's own key instead of `note` and the row's number (-1: none)
        Page kept[kSlots];                                                             // (the one that plays is out of its place)

        Pattern() { for (auto& k : laneKey) k.store (-1); }
        int lanes() const { return std::clamp (voices, 1, kLanes); }
        static int cell (int lane, int step) { return std::clamp (lane, 0, kLanes - 1) * kMax + std::clamp (step, 0, kMax - 1); }
        bool empty() const { for (int l = 0; l < lanes(); ++l) for (int i = 0; i < std::min (kMax, length.load()); ++i) if (plays (cell (l, i))) return false; return true; }
        bool plays (int c) const { return on[c].load() != 0 || (markAlone && mark[c].load() != 0); }
        int rows() const { return voices > 0 ? std::max (1, strokes) : kRows; }
        void clear() { wipe(); }
        int noteOf (int c) const { if (const int k = laneKey[c / kMax].load(); k >= 0) return std::min (k, 127); return voices > 0 ? std::clamp (note.load() + c / kMax, 0, 127) : tuned ? std::clamp (note.load() + rowSemitones (scale.load(), row[c].load()), 0, 127) : note.load(); }

        void want (int s, double at = -1.0) { nextAt.store (at); next.store (std::clamp (s, 0, kSlots - 1)); }
        void change (int s) { s = std::clamp (s, 0, kSlots - 1); const int was = slot.load(); if (s != was) { kept[was].copy (*this); copy (kept[s]); slot.store (s); } next.store (-1); nextAt.store (-1.0); }
        void copyTo (int s) { if (s != slot.load()) kept[std::clamp (s, 0, kSlots - 1)].copy (*this); }
        bool slotEmpty (int s) const { if (s == slot.load()) return empty(); const auto& p = kept[std::clamp (s, 0, kSlots - 1)]; for (int c = 0; c < lanes() * kMax; ++c) if (p.on[c].load() || p.mark[c].load()) return false; return true; }

        // The first part is the text of 2026-12-23, so that a pattern without anything newer is saved as it always was; the rest comes after ";bank1;"
        std::string save() const
        {
            std::string s = "steps1;" + std::to_string (length.load()) + ";" + std::to_string (rate.load()) + ";" + std::to_string (swing.load()) + ";" + std::to_string (note.load())
                          + ";" + (withHost.load() ? "1" : "0") + ";" + (keyChosen.load() ? "1" : "0") + ";";
            for (int i = 0; i < kMax; ++i) s += (i ? "," : "") + std::to_string ((on[i].load() ? 1 : 0) + (mark[i].load() ? 2 : 0)) + ":" + std::to_string ((int) velocity[i].load());
            if (tuned) { s += ";tune1;" + std::to_string (scale.load()) + ";"; for (int i = 0; i < kMax; ++i) s += (i ? "," : "") + std::to_string ((int) row[i].load()); }
            bool more = voices > 0 || slot.load() != 0; for (int c = 0; c < kCells && ! more; ++c) more = chance[c].load() != 100 || repeats[c].load() != 1 || slide[c].load() != 0; for (int i = 0; i < kSlots && ! more; ++i) more = i != slot.load() && ! kept[i].untouched();
            if (more)
            {
                s += ";bank1;" + std::to_string (slot.load());
                for (int i = 0; i < kSlots; ++i)
                {
                    const Page& p = i == slot.load() ? static_cast<const Page&> (*this) : kept[i]; s += ";" + std::to_string (p.length.load()) + "," + std::to_string (p.rate.load()) + "," + std::to_string (p.swing.load());
                    for (int c = 0; c < kCells; ++c) if (! p.plainCell (c))
                        s += "," + std::to_string (c) + ":" + std::to_string ((p.on[c].load() ? 1 : 0) + (p.mark[c].load() ? 2 : 0) + (p.slide[c].load() ? 4 : 0)) + ":" + std::to_string ((int) p.velocity[c].load()) + ":" + std::to_string ((int) p.row[c].load()) + ":" + std::to_string ((int) p.chance[c].load()) + ":" + std::to_string ((int) p.repeats[c].load());
                }
            }
            bool keys = false; for (const auto& k : laneKey) keys = keys || k.load() >= 0; if (keys) { s += ";keys1"; for (const auto& k : laneKey) s += ";" + std::to_string (k.load()); }
            return s;
        }
        // text that is not a pattern (a session from before there was one) gives an empty one
        bool load (const std::string& s)
        {
            clear(); for (auto& k : kept) { k.wipe(); k.length.store (16); k.rate.store (3); k.swing.store (0); } slot.store (0); next.store (-1); nextAt.store (-1.0);
            length.store (16); rate.store (3); swing.store (0); withHost.store (true); keyChosen.store (false); scale.store (0);
            if (s.rfind ("steps1;", 0) != 0) return false;
            const char* p = s.c_str() + 7;
            auto num = [&p] (int lo, int hi, int other) { char* e = nullptr; const long v = std::strtol (p, &e, 10); if (e == p) return other; p = e; if (*p != 0) ++p; return (int) std::clamp<long> (v, lo, hi); };
            length.store (num (1, kMax, 16)); rate.store (num (0, kRates - 1, 3)); swing.store (num (0, 100, 0)); note.store (num (0, 127, 36)); withHost.store (num (0, 1, 1) != 0); keyChosen.store (num (0, 1, 0) != 0);
            for (int i = 0; i < kMax && *p != 0; ++i) { const int f = num (0, 3, 0); on[i].store ((std::uint8_t) (f & 1)); mark[i].store ((std::uint8_t) (f >> 1)); velocity[i].store ((std::uint8_t) num (1, 127, kDefaultVelocity)); }
            if (tuned && std::string (p).rfind ("tune1;", 0) == 0)
            {
                p += 6; scale.store (num (0, kScales - 1, 0)); const int top = (voices > 0 ? strokes > 0 ? strokes : lanes() : kRows) - 1; for (int i = 0; i < kMax && *p != 0; ++i) row[i].store ((std::uint8_t) num (0, top, 0));
                if (voices > 0 && strokes == 0) for (int i = 0; i < kMax; ++i) if (const int l = row[i].load(); l > 0) { row[i].store (0); copyCell (cell (l, i), *this, i); clearCell (i); }   // (a voice for each step, as it was before there were rows)
            }
            if (const auto q = s.find (";keys1;"); q != std::string::npos) { const char* was = p; p = s.c_str() + q + 7; for (auto& k : laneKey) k.store (num (-1, 127, -1)); p = was; }
            const auto at = s.find (";bank1;"); if (at == std::string::npos) return true;
            p = s.c_str() + at + 7; const int which = num (0, kSlots - 1, 0); clear();
            for (int i = 0; i < kSlots && *p != 0; ++i)
            {
                Page& q = i == which ? static_cast<Page&> (*this) : kept[i]; q.wipe();
                auto value = [&] (int lo, int hi, int other, bool& ended) { if (ended) return other; char* e = nullptr; const long v = std::strtol (p, &e, 10); if (e == p) { ended = true; return other; } p = e; if (*p == ',' || *p == ':') ++p; else ended = true; return (int) std::clamp<long> (v, lo, hi); };
                bool ended = false; q.length.store (value (1, kMax, 16, ended)); q.rate.store (value (0, kRates - 1, 3, ended)); q.swing.store (value (0, 100, 0, ended));
                while (! ended)
                {
                    const int c = value (0, kCells - 1, 0, ended); if (ended) break; const int f = value (0, 7, 0, ended); q.on[c].store ((std::uint8_t) (f & 1)); q.mark[c].store ((std::uint8_t) ((f >> 1) & 1)); q.slide[c].store ((std::uint8_t) (f >> 2));
                    q.velocity[c].store ((std::uint8_t) value (1, 127, kDefaultVelocity, ended)); q.row[c].store ((std::uint8_t) value (0, rows() - 1, 0, ended)); q.chance[c].store ((std::uint8_t) value (0, 100, 100, ended)); q.repeats[c].store ((std::uint8_t) value (1, kRepeats, 1, ended));
                }
                while (*p != 0 && *p != ';') ++p; if (*p == ';') ++p;
            }
            slot.store (which); return true;
        }
    };

    struct Hit { int note = 36, velocity = 100, step = 0; bool mark = false; double early = 0.0; bool on = true, slide = false; int lane = 0, repeat = 0, stroke = 0; };   // early: seconds until the step itself (0 without lead)

    // The clock, on the audio thread.
    struct Player
    {
        double lead = 0.0;           // quarter notes; see the top
        double gate = 0.9;           // how much of a step the note is held
        bool dice = true;            // off: every step plays, whatever its chance

        void prepare (double sr) { rate = sr > 0.0 ? sr : 48000.0; reset(); }
        void reset() { running = false; wasPlay = false; wake = -kNever; swapAt = kNever; round = 0; for (auto& l : lane) l = {}; }      // (a sounding note is the engine's to silence)

        // shared: where the machines that were started together are now (SkMuster.h), instead of this one's own count from Play
        void begin (Pattern& p, double bpm, double ppq, bool hostPlaying, const double* shared = nullptr)
        {
            const bool host = hostPlaying && p.withHost.load();
            if (host && p.play.load()) p.play.store (false);                             // the host takes over
            const bool play = p.play.load();
            stopping = false; wake = -kNever;
            if (! host && ! play)
            {
                if (p.next.load() >= 0) p.change (p.next.load());
                stopping = running; running = false; swapAt = kNever; round = 0; p.now.store (-1); wasPlay = false; for (auto& l : lane) { l.nextAt = kNever; l.reps = 0; if (! stopping) l.holding = false; } return;
            }
            const double step = rateQuarters (p.rate.load()), perSample = std::clamp (bpm, 5.0, 2000.0) / 60.0 / rate;
            const double set = p.from.exchange (Pattern::kNowhere); if (! host && set > Pattern::kNowhere) shared = &set;
            const bool follow = host || shared != nullptr; const double there = host ? ppq : shared != nullptr ? *shared : 0.0;

            bool jump = ! running || host != wasHost || step != stepLen || (play && ! wasPlay);
            if (follow) { const bool moved = std::abs (there - pos) > 0.02; if (moved && running && there < pos - 0.02) { if (host) ++round; if (p.nextAt.load() >= 0.0) p.nextAt.store (-1.0); } jump = jump || moved; pos = there; }         // (smaller differences are the host's rounding)
            else if (jump) pos = running && ! host && play && wasPlay ? pos : -lead;
            if (! running) { round = 0; if (p.next.load() >= 0 && p.nextAt.load() < 0.0) p.change (p.next.load()); }
            if (p.nextAt.load() > there + 4.0 * kBar && follow) p.nextAt.store (-1.0);       // (the host jumped back: the next bar from here)
            first = host ? -kNever : 0.0;                                                 // (Play begins with step 1, not with the end of the pattern before it)
            running = true; wasHost = host; wasPlay = play; stepLen = rateQuarters (p.rate.load()); inc = perSample; swing = 0.005 * std::clamp (p.swing.load(), 0, 100);
            if (jump) { swapAt = kNever; for (auto& l : lane) { l.last = firstFrom (pos - 1.5 * inc) - 1; l.reps = 0; if (l.holding) l.offWant = -kNever; } }
            if (p.next.load() < 0) swapAt = kNever; else if (const double at = p.nextAt.load(); at >= 0.0) swapAt = at; else if (swapAt == kNever) swapAt = (std::floor (pos / kBar + 1.0e-9) + 1.0) * kBar;
            look (p);
            const std::int64_t k = firstFrom (pos + 1.0e-9) - 1; p.now.store (pos < 0.0 && ! host ? -1 : wrap (k, p.length.load()));
        }

        template <class On, class Off>
        void tick (Pattern& p, On&& onHit, Off&& onOff)
        {
            if (! running) { if (stopping) { stopping = false; for (auto& l : lane) if (l.holding) { l.holding = false; onOff (l.held); } } return; }
            const double at = pos + 0.01 * inc;                                          // (a step that falls on a sample stays on it, whatever the last digits say)
            if (at < wake) { pos += inc; return; }
            if (at >= swapAt - lead) change (p, at);
            for (int i = 0; i < p.lanes(); ++i)
            {
                auto& l = lane[i];
                if (l.holding && at >= l.offAt) { l.holding = false; onOff (l.held); }
                if (at < l.nextAt) continue;
                const int c = Pattern::cell (i, wrap (l.nextK, p.length.load()));
                Hit h; h.note = p.noteOf (c); h.velocity = std::clamp ((int) p.velocity[c].load(), 1, 127); h.step = c % kMax; h.mark = p.mark[c].load() != 0; h.on = p.on[c].load() != 0; h.early = std::max (0.0, (place (l.nextK, l.nextJ, l.nextReps) - pos) / inc / rate);
                h.lane = i; h.stroke = p.strokes > 0 ? std::clamp ((int) p.row[c].load(), 0, p.strokes - 1) : 0; h.repeat = l.nextJ; h.slide = l.nextJ == 0 && p.slide[c].load() != 0 && l.holding;
                const bool was = l.holding; const int before = l.held;
                l.last = l.nextK; l.j = l.nextJ; l.reps = l.nextReps; l.offWant = place (l.nextK, l.nextJ, l.nextReps) + gate * stepLen / l.reps; l.held = h.note; l.holding = true;
                if (h.slide) { if (before != h.note) { onHit (h); onOff (before); } }
                else { if (was) onOff (before); onHit (h); }
                seek (p, i);
            }
            pos += inc; setWake();
        }
        bool isRunning() const { return running; }
        double position() const { return pos; }
        double swapPoint() const { return swapAt; }

        // does a step with this chance play at this place in the song?
        static bool falls (double quarter, int lane, int chance, std::uint32_t round)
        {
            if (chance >= 100) return true;
            if (chance <= 0) return false;
            std::uint32_t h = (std::uint32_t) (std::int64_t) std::llround (quarter * 96.0) * 0x9E3779B1u + (std::uint32_t) lane * 0x85EBCA77u + round * 0xC2B2AE3Du; h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
            return (int) (h % 100u) < chance;
        }

    private:
        static constexpr double kNever = 1.0e18;
        struct Lane { double nextAt = kNever, offAt = kNever, offWant = kNever; std::int64_t last = -1, nextK = 0; int j = 0, reps = 0, nextJ = 0, nextReps = 1, held = 36; bool holding = false; };
        static int wrap (std::int64_t k, int n) { n = std::clamp (n, 1, kMax); return (int) (((k % n) + n) % n); }
        double timeOf (std::int64_t k) const { return ((double) k + ((k & 1) ? swing : 0.0)) * stepLen; }
        double place (std::int64_t k, int j, int reps) const { return j == 0 ? timeOf (k) : timeOf (k) + (timeOf (k + 1) - timeOf (k)) * j / std::max (1, reps); }
        std::int64_t firstFrom (double q) const { q = std::max (q, first); auto k = (std::int64_t) std::floor (q / stepLen) - 1; while (timeOf (k) < q) ++k; return k; }
        bool sounds (const Pattern& p, int i, std::int64_t k) const { const int c = Pattern::cell (i, wrap (k, p.length.load())); return p.plays (c) && (! dice || falls ((double) k * stepLen, i, p.chance[c].load(), round)); }
        void look (const Pattern& p) { for (int i = 0; i < p.lanes(); ++i) seek (p, i); setWake(); }
        void setWake() { wake = swapAt - lead; for (const auto& l : lane) { wake = std::min (wake, l.nextAt); if (l.holding) wake = std::min (wake, l.offAt); } }

        // the waiting pattern comes in on its bar. With a lead its first hit has to start before the bar, so it changes as soon as nothing of the old one is left before it
        void change (Pattern& p, double at)
        {
            const double bar = swapAt; if (p.next.load() < 0) { swapAt = kNever; return; }
            if (at < bar) for (int i = 0; i < p.lanes(); ++i) if (lane[i].nextAt < kNever && place (lane[i].nextK, lane[i].nextJ, lane[i].nextReps) < bar - 1.0e-6) return;
            p.change (p.next.load()); swapAt = kNever; stepLen = rateQuarters (p.rate.load()); swing = 0.005 * std::clamp (p.swing.load(), 0, 100);
            for (auto& l : lane) { l.last = firstFrom (bar - 1.0e-6) - 1; l.reps = 0; }
            look (p);
        }

        // the next step that is on, and when its hit has to start
        void seek (const Pattern& p, int i)
        {
            auto& l = lane[i]; l.nextAt = kNever; bool found = false;
            if (l.reps > 0 && l.j + 1 < l.reps && place (l.last, l.j + 1, l.reps) > pos - 0.02) { l.nextK = l.last; l.nextJ = l.j + 1; l.nextReps = l.reps; found = true; }
            const int n = std::clamp (p.length.load(), 1, kMax);
            const auto from = std::max (l.last + 1, firstFrom (pos - 0.02));             // (a step switched on just behind the clock waits for the next round)
            if (! found) for (auto k = from; k < from + n; ++k)
                if (sounds (p, i, k)) { l.nextK = k; l.nextJ = 0; l.nextReps = std::clamp ((int) p.repeats[Pattern::cell (i, wrap (k, n))].load(), 1, kRepeats); found = true; break; }
            if (found)
            {
                const double t = place (l.nextK, l.nextJ, l.nextReps); double e = lead;
                if (e > 0.0)                                                             // (what lands before it keeps time to be heard)
                {
                    double before; if (l.nextJ > 0) before = place (l.nextK, l.nextJ - 1, l.nextReps);
                    else { auto q = l.nextK - 1; while (q > l.nextK - n && ! p.plays (Pattern::cell (i, wrap (q, n)))) --q; const int r = std::clamp ((int) p.repeats[Pattern::cell (i, wrap (q, n))].load(), 1, kRepeats); before = place (q, r - 1, r); }
                    e = std::min (e, 0.6 * (t - before));
                }
                l.nextAt = t - e;
            }
            const bool tied = found && l.nextJ == 0 && p.slide[Pattern::cell (i, wrap (l.nextK, n))].load() != 0; l.offAt = tied && l.offWant > -kNever ? kNever : l.offWant;
        }

        double rate = 48000.0, pos = 0.0, inc = 0.0, stepLen = 0.25, swing = 0.0, wake = -kNever, swapAt = kNever, first = -kNever;
        std::uint32_t round = 0; Lane lane[kLanes]; bool running = false, stopping = false, wasHost = false, wasPlay = false;
    };

    // One round of the pattern as a MIDI file (960 to the quarter note). Row n goes to channel n + 1 when `byChannel`, otherwise every row to channel 1. Every step plays, whatever its chance.
    // `edit` may change the note and the velocity of a hit (what a mark means to the plugin)
    inline std::string midiFile (const Pattern& from, double bpm, bool byChannel, int markNote = -1, const std::function<void (Hit&)>& edit = {})
    {
        const auto mine = std::make_unique<Pattern>(); auto& p = *mine; p.copy (from); p.note.store (from.note.load()); p.scale.store (from.scale.load()); p.tuned = from.tuned; p.voices = from.voices; p.strokes = from.strokes; p.markAlone = from.markAlone; for (int i = 0; i < kLanes; ++i) p.laneKey[i].store (from.laneKey[i].load());   // (never the one that plays)
        struct Ev { long at; int order; std::uint8_t a, b, c; }; std::vector<Ev> ev; Player q; q.dice = false; q.prepare (960.0);
        const long len = std::lround (rateQuarters (p.rate.load()) * p.length.load() * 960.0); long t = 0; int lane = 0;
        auto off = [&] (int n) { ev.push_back ({ t, 0, (std::uint8_t) (0x80 | (byChannel ? lane : 0)), (std::uint8_t) n, 0 }); };
        int laneOf[128] {}, sent[128] {}; q.begin (p, 60.0, 0.0, true);
        for (; t < len; ++t)
            q.tick (p, [&] (const Hit& was) { Hit h = was; if (edit) edit (h); if (h.mark && markNote >= 0) { ev.push_back ({ t, 1, 0x90, (std::uint8_t) markNote, 100 }); ev.push_back ({ t + 60, 0, 0x80, (std::uint8_t) markNote, 0 }); }
                                            if (h.on) { laneOf[was.note & 127] = h.lane; sent[was.note & 127] = h.note & 127; ev.push_back ({ t, h.slide ? -1 : 2, (std::uint8_t) (0x90 | (byChannel ? h.lane : 0)), (std::uint8_t) h.note, (std::uint8_t) h.velocity }); } },
                         [&] (int n) { lane = laneOf[n & 127]; off (sent[n & 127]); });
        q.begin (p, 60.0, 0.0, false); q.tick (p, [] (const Hit&) {}, [&] (int n) { lane = laneOf[n & 127]; off (sent[n & 127]); });
        std::stable_sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.at != b.at ? a.at < b.at : a.order < b.order; });
        std::string tr; auto var = [&tr] (long v) { char b[5]; int n = 0; do { b[n++] = (char) (v & 127); v >>= 7; } while (v > 0 && n < 5);
                                            for (; n > 0;) { --n; tr += (char) ((std::uint8_t) b[n] | (n ? 0x80 : 0)); } };
        const long us = std::lround (60.0e6 / std::clamp (bpm, 5.0, 999.0)); tr += std::string ("\0\xff\x51\x03", 4); tr += (char) (us >> 16); tr += (char) (us >> 8); tr += (char) us;
        long last = 0; for (const auto& e : ev) { const long at = std::min (e.at, len); var (at - last); last = at; tr += (char) e.a; tr += (char) e.b; tr += (char) e.c; }
        var (len - last); tr += std::string ("\xff\x2f\0", 3);
        auto be = [] (std::size_t v) { std::string s; for (int i = 3; i >= 0; --i) s += (char) (v >> (8 * i)); return s; };
        return "MThd" + be (6) + std::string ("\0\0\0\1\x03\xc0", 6) + "MTrk" + be (tr.size()) + tr;
    }
}}
