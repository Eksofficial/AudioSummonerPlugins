#pragma once

// Cabal, Idol: the other bodies (option 4). The oscillators are replaced by one voice of Springald's or Deadfall's machine, driven by the
// note's pitch and Idol's twelve dials. Their yard and echo are left out. Plain C++, no JUCE.
//
// A machine is big (Springald about 320 KB at 48 kHz), so an Idol object has none until Dsp::service() sees a sound that asks for it and calls
// SpiritIdol::equip() off the audio thread. A layer whose machine is not there yet plays the oscillators.

#include "CabalSpirit.h"
#include "../../Springald/Source/SpringaldMachine.h"
#include "../../Deadfall/Source/DeadfallMachine.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace cnc::body
{
    enum Body { oscillators = 0, strings, deadfall, supersaw, hardsync, fm, tables, kBodies };
    inline constexpr const char* kName[kBodies] = { "Oscillators", "Springald strings", "Deadfall", "Springald supersaw", "Springald sync", "Springald FM", "Springald tables" };
    enum { needSpringald = 1, needDeadfall = 2 };
    inline unsigned needs (int b) { return b <= oscillators || b >= kBodies ? 0u : b == deadfall ? (unsigned) needDeadfall : (unsigned) needSpringald; }

    // what each dial is called with that body, in Idol's dial order
    inline const char* dialName (int b, int d)
    {
        static constexpr const char* dead[12] = { "Hang", "Level", "Magnet", "Growl", "Drop", "Knock", "Hammer", "Tune", "Ring", "Floor", "Colour", "Drift" };
        static constexpr const char* spr[12]  = { "String", "Level", "Chord", "Buzz", "Low note", "Knock", "Spot", "Tune", "Draw", "Twist", "Bright", "Drift" };
        if (d < 0 || d >= 12) return "";
        if (b == deadfall) return dead[d];
        if (d == 0) return b == supersaw || b == hardsync ? "Swoop" : b == fm ? "Circuit" : b == tables ? "Wave" : "String";
        return spr[d];
    }
    inline const char* dialTip (int b, int d)
    {
        static constexpr const char* dead[12] = { "What hangs, from the left: bell, glass, iron, bone.", "How loud.", "Which magnet: below, between two, switched, torn in two.", "How much the magnet growls. At 0 there is none.",
            "How far the pitch falls after the hit.", "The hammer's click.", "How hard the hammer's face is.", "Semitones up or down.", "How long it rings. Past the middle the magnet keeps it swinging while the key is down.",
            "Up: a floor it lands and rattles on. Down: a stiffer spring, which bends the pitch.", "Drive, then folding, then cut flat.", "Wander in pitch, and how much one hit differs from the next." };
        static constexpr const char* spr[12] = { "", "How loud.", "From the left: doubled, fifths, one string, octave.", "The strings rattle.", "A sine an octave under.", "The knock of the trigger.",
            "Where it is picked, how far the saws spread, the sync or FM ratio, or the place in the table.", "Semitones up or down.", "How far the string is drawn: harder and brighter.",
            "Up: the pitch is twisted from cycle to cycle. Down: the shot flies less far and dies sooner.", "The filter, and past two thirds the drive.", "Wander in pitch, and how far a chord's strings are apart." };
        if (d < 0 || d >= 12) return "";
        if (b == deadfall) return dead[d];
        if (d == 0) return b == supersaw || b == hardsync ? "How far the filter opens at the start of a note." : b == fm ? "From the left: two sines, one that hears itself, three in a row, two uneven pairs."
                         : b == tables ? "Which of the six wavetables." : "From the left: sinew, throat, wire, gut, glass.";
        return spr[d];
    }

    // Tie FM for a machine, which takes none itself: the output through a delay that swings with the input (1.0 = about 8 radians at the note).
    struct PhaseLine
    {
        static constexpr int N = 4096;
        float l[N] {}, r[N] {}; int w = 0; bool on = false;
        void reset() { if (on) { std::memset (l, 0, sizeof l); std::memset (r, 0, sizeof r); } w = 0; on = false; }
        void run (const float* fmIn, float* L, float* R, int n, float hz, double sr)
        {
            if (fmIn == nullptr && ! on) return;
            on = true; const float deep = std::min (2000.0f, (float) (8.0 * sr / (6.283185307 * std::max (20.0f, hz))));
            for (int i = 0; i < n; ++i)
            {
                l[w] = L[i]; r[w] = R[i];
                const float x = fmIn ? fmIn[i] : 0.0f, q = x > -1.0f ? (x < 1.0f ? x : 1.0f) : -1.0f, d = deep * (1.0f - q);
                const int a = (int) d; const float u = d - (float) a; const int i0 = (w - a) & (N - 1), i1 = (w - a - 1) & (N - 1);
                L[i] = l[i0] + u * (l[i1] - l[i0]); R[i] = r[i0] + u * (r[i1] - r[i0]); w = (w + 1) & (N - 1);
            }
        }
    };

    struct SpringaldVoice
    {
        spr::Machine m; PhaseLine line; spr::Pars p;
        float shotSpot = 0.5f, shotDraw = 0.5f; int note = 60; float noteHz = 261.63f; std::uint32_t seed = 1, shots = 0;
        void prepare (double sr) { m.prepare (sr); line.on = true; line.reset(); }
        static float unit (float width) { return std::max (0.0f, std::min (1.0f, (width - 5.0f) / 90.0f)); }

        // the dials, as the machine reads them; called every block. Spot and Draw are fixed at the shot, so what they move later goes in by the machine's own envelope sends.
        void dials (int b, const float* d)
        {
            const float colour = std::max (0.0f, std::min (3.0f, d[10])), t2 = std::max (-36.0f, std::min (36.0f, d[9])), drift = std::max (0.0f, std::min (20.0f, d[11]));
            p.buzz = 0.01 * std::max (0.0f, std::min (100.0f, d[3])); p.sub = 0.01 * std::max (0.0f, std::min (100.0f, d[4])); p.knock = 0.01 * std::max (0.0f, std::min (100.0f, d[5]));
            p.twist = std::max (0.0f, t2) / 36.0f; p.range = t2 < -0.5f ? 0.98 * (1.0 + t2 / 36.0) + 0.02 : 1.0;
            p.bright = 0.35 + 0.2 * colour; p.drive = 0.2 + 0.5 * std::max (0.0f, colour - 2.0f); p.bite = 0.15;
            p.swoop = b == supersaw || b == hardsync ? std::max (0.0f, std::min (3.0f, d[0])) / 3.0 : 0.35;
            p.drift = std::sqrt (drift / 20.0f); p.vary = 0.15; p.wide = 0.5; p.yard = 0; p.lands = spr::never; p.glide = 0;
            p.envTo[0] = spr::toSpot; p.envAmt[0] = unit (d[6]) - shotSpot; p.envTo[1] = spr::toDraw; p.envAmt[1] = unit (d[8]) - shotDraw; p.rise = 0; p.fall = 1.0e9;
        }
        // what is chosen when the string is let go: which string or circuit, and the chord
        void choose (int b, const float* d)
        {
            const float s = std::max (0.0f, std::min (3.0f, d[0]));
            static constexpr int string_[5] = { spr::sinew, spr::throat, spr::wire, spr::gut, spr::glass }, circuit[4] = { spr::skein, spr::fmSelf, spr::fmRow, spr::fmBell }, chord[4] = { 1, 3, 0, 2 };
            p.kind = b == supersaw ? (int) spr::supersaw : b == hardsync ? (int) spr::hardsync : b == fm ? circuit[(int) (s + 0.5f)] : b == tables ? (int) spr::table : string_[(int) (s * 4.0f / 3.0f + 0.5f)];
            p.wave = b == tables ? (int) (s * 5.0f / 3.0f + 0.5f) : 0;
            p.chord = chord[(int) (std::max (0.0f, std::min (3.0f, d[2])) + 0.5f)];
        }
        void begin (int b, const float* d, float hz, std::uint32_t sd)
        {
            m.reset(); line.reset(); p = spr::Pars(); seed = sd; shots = 0; choose (b, d);
            note = std::max (0, std::min (127, (int) std::lround (69.0 + 12.0 * std::log2 ((double) std::max (1.0f, hz) / 440.0)))); noteHz = 440.0f * (float) std::pow (2.0, (note - 69) / 12.0);
        }
        void shoot (int b, const float* d, float hz, float vel)
        {
            choose (b, d); shotSpot = unit (d[6]); shotDraw = unit (d[8]); dials (b, d); p.spot = shotSpot; p.draw = shotDraw; p.bend = hz / noteHz;
            m.shoot (p, note, std::max (0.02f, std::min (1.0f, vel)), spr::seedOf (seed, shots++));
        }
        void sample (float hz, float& L, float& R)
        {
            L = R = 0; if (! m.awake()) return;
            p.bend = hz / noteHz; double l = 0, r = 0, yard[4]; m.process (p, l, r, yard); m.nEv = 0; L = (float) l; R = (float) r;
        }
    };

    struct DeadfallVoice
    {
        dfl::Machine m; PhaseLine line; dfl::Pars p; std::uint32_t seed = 1, shots = 0; float at = 0; double sharp = 1;
        void prepare (double sr) { m.prepare (sr); line.on = true; line.reset(); }
        // above about F6 the same note an octave lower, as in Deadfall
        static double cap (double hz) { while (hz > 1400.0) hz *= 0.5; return std::max (8.0, hz); }

        void dials (const float* d)
        {
            const float colour = std::max (0.0f, std::min (3.0f, d[10])), t2 = std::max (-36.0f, std::min (36.0f, d[9])), ring = SpringaldVoice::unit (d[8]);
            p.growl = 0.01 * std::max (0.0f, std::min (100.0f, d[3])); p.drop = 0.36 * std::max (0.0f, std::min (100.0f, d[4])); p.settle = 0.05;
            p.click = 0.01 * std::max (0.0f, std::min (100.0f, d[5])); p.hard = SpringaldVoice::unit (d[6]);
            p.decay = 0.1 * std::pow (60.0, (double) ring); p.hold = std::max (0.0f, ring - 0.5f) * 1.6;
            p.floorAt = t2 > 0.5f ? 1.74 * (1.0 - t2 / 36.0) : dfl::kFar; p.stiff = 0.6 * std::max (0.0f, -t2) / 36.0;     // a straight spring stays in tune; a stiff one is sharp while it swings wide
            sharp = std::pow (2.0, p.hold * (6.0 / 0.53) / 1200.0);             // the magnet that keeps it swinging pulls it this much flat
            p.drive = 1.2 + 0.8 * std::min (1.0f, colour); p.fold = 0.8 * std::max (0.0f, std::min (1.0f, colour - 1.0f)); p.clip = std::max (0.0f, colour - 2.0f);
            p.vary = 0.025 * std::max (0.0f, std::min (20.0f, d[11]));
        }
        void begin (std::uint32_t sd) { m.reset(); line.reset(); p = dfl::Pars(); seed = sd; shots = 0; at = 0; }
        void shoot (const float* d, float hz, float vel)
        {
            static constexpr int hang[4] = { dfl::bell, dfl::glass, dfl::iron, dfl::bone };
            p.body = hang[(int) (std::max (0.0f, std::min (3.0f, d[0])) + 0.5f)]; p.growlKind = (int) (std::max (0.0f, std::min (3.0f, d[2])) + 0.5f); dials (d);
            at = hz; m.strike (p, cap (hz * sharp), std::max (0.02f, std::min (1.0f, vel)), seed + 0x9E3779B1u * shots++);
        }
        void sample (float hz, float& L, float& R)
        {
            if (std::fabs (hz - at) > 1.0e-4f * at) { at = hz; m.bendTo (cap (hz * sharp)); }
            const dfl::Frame f = m.process (p); m.nEv = 0; L = (float) (f.mid + f.side); R = (float) (f.mid - f.side);
        }
    };
}
