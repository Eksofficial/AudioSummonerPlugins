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
// Test: tests/steps_test.cpp.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>

namespace sk { namespace steps
{
    constexpr int kMax = 32, kRates = 6, kDefaultVelocity = 100;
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

    // What the window edits and the engine reads. Every value is written whole, from the message thread.
    struct Pattern
    {
        std::atomic<std::uint8_t> on[kMax] {}, velocity[kMax], mark[kMax] {};
        std::atomic<int> length { 16 }, rate { 3 }, swing { 0 }, note { 36 };          // swing 0..100: 100 puts every second step half a step late, 67 is a triplet
        std::atomic<bool> withHost { true }, keyChosen { false };                      // keyChosen: the player picked the note (otherwise it follows the preset)
        std::atomic<std::uint8_t> row[kMax] {}; std::atomic<int> scale { 0 }; bool tuned = false;   // a note for each step; `tuned` is set once, before the pattern is used
        int voices = 0; bool markAlone = false;                                        // (see the top; set once too)
        std::atomic<bool> play { false };                                              // the strip's own Play button; not saved
        std::atomic<int> now { -1 };                                                   // the step that is playing, for the window; -1 at rest

        Pattern() { for (auto& v : velocity) v.store (kDefaultVelocity); }
        Pattern (const Pattern&) = delete; Pattern& operator= (const Pattern&) = delete;

        bool empty() const { for (int i = 0; i < std::min (kMax, length.load()); ++i) if (plays (i)) return false; return true; }
        bool plays (int i) const { return on[i].load() != 0 || (markAlone && mark[i].load() != 0); }
        int rows() const { return voices > 0 ? std::min (voices, kRows) : kRows; }
        void clear() { for (int i = 0; i < kMax; ++i) { on[i].store (0); mark[i].store (0); velocity[i].store (kDefaultVelocity); row[i].store (0); } }
        int noteOf (int i) const { return tuned ? std::clamp (note.load() + (voices > 0 ? (int) row[i].load() : rowSemitones (scale.load(), row[i].load())), 0, 127) : note.load(); }

        std::string save() const
        {
            std::string s = "steps1;" + std::to_string (length.load()) + ";" + std::to_string (rate.load()) + ";" + std::to_string (swing.load()) + ";" + std::to_string (note.load())
                          + ";" + (withHost.load() ? "1" : "0") + ";" + (keyChosen.load() ? "1" : "0") + ";";
            for (int i = 0; i < kMax; ++i) s += (i ? "," : "") + std::to_string ((on[i].load() ? 1 : 0) + (mark[i].load() ? 2 : 0)) + ":" + std::to_string ((int) velocity[i].load());
            if (tuned) { s += ";tune1;" + std::to_string (scale.load()) + ";"; for (int i = 0; i < kMax; ++i) s += (i ? "," : "") + std::to_string ((int) row[i].load()); }
            return s;
        }
        // text that is not a pattern (a session from before there was one) gives an empty one
        bool load (const std::string& s)
        {
            clear(); length.store (16); rate.store (3); swing.store (0); withHost.store (true); keyChosen.store (false); scale.store (0);
            if (s.rfind ("steps1;", 0) != 0) return false;
            const char* p = s.c_str() + 7;
            auto num = [&p] (int lo, int hi, int other) { char* e = nullptr; const long v = std::strtol (p, &e, 10); if (e == p) return other; p = e; if (*p != 0) ++p; return (int) std::clamp<long> (v, lo, hi); };
            length.store (num (1, kMax, 16)); rate.store (num (0, kRates - 1, 3)); swing.store (num (0, 100, 0)); note.store (num (0, 127, 36)); withHost.store (num (0, 1, 1) != 0); keyChosen.store (num (0, 1, 0) != 0);
            for (int i = 0; i < kMax && *p != 0; ++i) { const int f = num (0, 3, 0); on[i].store ((std::uint8_t) (f & 1)); mark[i].store ((std::uint8_t) (f >> 1)); velocity[i].store ((std::uint8_t) num (1, 127, kDefaultVelocity)); }
            if (tuned && std::string (p).rfind ("tune1;", 0) == 0) { p += 6; scale.store (num (0, kScales - 1, 0)); for (int i = 0; i < kMax && *p != 0; ++i) row[i].store ((std::uint8_t) num (0, rows() - 1, 0)); }
            return true;
        }
    };

    struct Hit { int note = 36, velocity = 100, step = 0; bool mark = false; double early = 0.0; bool on = true; };   // early: seconds until the step itself (0 without lead)

    // The clock, on the audio thread.
    struct Player
    {
        double lead = 0.0;           // quarter notes; see the top
        double gate = 0.9;           // how much of a step the note is held

        void prepare (double sr) { rate = sr > 0.0 ? sr : 48000.0; reset(); }
        void reset() { running = false; wasPlay = false; nextAt = offAt = kNever; }      // (a sounding note is the engine's to silence)

        void begin (Pattern& p, double bpm, double ppq, bool hostPlaying)
        {
            const double step = rateQuarters (p.rate.load()), perSample = std::clamp (bpm, 5.0, 2000.0) / 60.0 / rate;
            const bool host = hostPlaying && p.withHost.load();
            if (host && p.play.load()) p.play.store (false);                             // the host takes over
            const bool play = p.play.load();
            stopping = false;
            if (! host && ! play) { stopping = running; running = false; nextAt = kNever; p.now.store (-1); wasPlay = false; if (! stopping) offAt = kNever; return; }

            bool jump = ! running || host != wasHost || step != stepLen || (play && ! wasPlay);
            if (host) { jump = jump || std::abs (ppq - pos) > 0.02; pos = ppq; }         // (smaller differences are the host's rounding)
            else if (jump) pos = running && ! host && play && wasPlay ? pos : -lead;
            running = true; wasHost = host; wasPlay = play; stepLen = step; inc = perSample; swing = 0.005 * std::clamp (p.swing.load(), 0, 100);
            if (jump) { last = firstFrom (pos - 1.5 * inc) - 1; if (offAt != kNever) offAt = -kNever; }
            seek (p);
            const std::int64_t k = firstFrom (pos + 1.0e-9) - 1; p.now.store (pos < 0.0 && ! host ? -1 : wrap (k, p.length.load()));
        }

        template <class On, class Off>
        void tick (Pattern& p, On&& onHit, Off&& onOff)
        {
            if (! running) { if (stopping) { stopping = false; if (offAt != kNever) { offAt = kNever; onOff (held); } } return; }
            const double at = pos + 0.01 * inc;                                          // (a step that falls on a sample stays on it, whatever the last digits say)
            if (at >= offAt) { offAt = kNever; onOff (held); }
            if (at >= nextAt)
            {
                const int i = wrap (nextK, p.length.load());
                if (offAt != kNever) { offAt = kNever; onOff (held); }
                Hit h; h.note = p.noteOf (i); h.velocity = std::clamp ((int) p.velocity[i].load(), 1, 127); h.step = i; h.mark = p.mark[i].load() != 0; h.on = p.on[i].load() != 0; h.early = std::max (0.0, (timeOf (nextK) - pos) / inc / rate);
                held = h.note; offAt = timeOf (nextK) + gate * stepLen; last = nextK;
                onHit (h);
                seek (p);
            }
            pos += inc;
        }
        bool isRunning() const { return running; }

    private:
        static constexpr double kNever = 1.0e18;
        static int wrap (std::int64_t k, int n) { n = std::clamp (n, 1, kMax); return (int) (((k % n) + n) % n); }
        double timeOf (std::int64_t k) const { return ((double) k + ((k & 1) ? swing : 0.0)) * stepLen; }
        std::int64_t firstFrom (double q) const { auto k = (std::int64_t) std::floor (q / stepLen) - 1; while (timeOf (k) < q) ++k; return k; }

        // the next step that is on, and when its hit has to start
        void seek (const Pattern& p)
        {
            const int n = std::clamp (p.length.load(), 1, kMax); nextAt = kNever;
            const auto from = std::max (last + 1, firstFrom (pos - 0.02));               // (a step switched on just behind the clock waits for the next round)
            for (auto k = from; k < from + n; ++k)
                if (p.plays (wrap (k, n)))
                {
                    nextK = k; double e = lead;
                    if (e > 0.0) { auto q = k - 1; while (q > k - n && ! p.plays (wrap (q, n))) --q; e = std::min (e, 0.6 * (timeOf (k) - timeOf (q))); }   // (what lands before it keeps time to be heard)
                    nextAt = timeOf (k) - e; return;
                }
        }

        double rate = 48000.0, pos = 0.0, inc = 0.0, stepLen = 0.25, swing = 0.0, nextAt = kNever, offAt = kNever;
        std::int64_t last = -1, nextK = 0; int held = 36; bool running = false, stopping = false, wasHost = false, wasPlay = false;
    };
}}
