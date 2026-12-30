#pragma once

// Cabal: the contract every engine ("spirit") fulfils. Plain C++, no JUCE. No allocation and no locks in render().
// One Spirit object = one layer of one voice. Objects live in arenas made in prepare(); start() must fully reinitialise them.

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace cnc
{
    constexpr int kBlock = 32;          // samples: the block of ties, at every sample rate
#ifndef CABAL_FX
 #define CABAL_FX 0       // 1 = the effect: plugins/instruments/CabalFX, built from these same files
#endif
    constexpr bool kFxBuild = CABAL_FX != 0;
#ifndef CABAL_BENCH
 #define CABAL_BENCH 0   // 1 = Cabal Bench: one source, filter or effect at a time (plugins/instruments/CabalBench, CabalBenchFX)
#endif
    constexpr int kLayers = 8, kInput = kLayers, kNodes = kLayers + (kFxBuild ? 1 : 0);     // what a tie can join: the layers, and in the effect the track's input
    constexpr int kTies = 16, kMaxVoices = 32, kDials = 12, kOpts = 10, kRows = 64;
    constexpr int kBands = 24;          // the Vocode fallback's bands, 80 Hz to 12 kHz, log spaced

    enum Engine { eRelic, eCodex, eDust, eIron, eStrings, eBreath, eChoir, eFlame, eIdol, eWitness, eLegion, eGeiger, eNoise, kEngines, eEmpty = kEngines };
    enum TieKind { tStrike, tExcite, tVocode, tFM, tRing, tDuck, kTieKinds };
    enum Accepts { acStrike = 1, acExcite = 2, acFM = 4, acBody = 8 };   // what an engine takes itself; the rest uses the fallback

    // A recording, read off the audio thread. Immutable once published; owned by the processor's store.
    struct Recording
    {
        std::string name;               // file name, shown to the player
        double sr = 48000.0, rootHz = 0.0;   // rootHz 0 = unknown
        std::vector<float> L, R;        // R empty = mono
        std::uint64_t id = 0;           // content hash
        std::shared_ptr<const void> analysis;   // Relic: partials; Codex: tables; built off thread, type private to the engine (Relic's own)
        std::shared_ptr<const void> codexTable, witnessAux, dustAux;   // Codex: the table cut from it; Witness: its helper data; Dust: its slower copies (so Relic and Dust can share a sound)
    };

    struct CurvePt { float x = 0, y = 0, bend = 0; };   // x, y 0..1; bend -1..1 shapes the segment that starts here
    template <int N> struct Curve { int n = 0; std::array<CurvePt, N> p {}; };

    // one slice's own setting (Witness): level in dB, pitch in semitones, fades in % of the slice, played backwards. All zero: as before there were any.
    struct SliceFx
    {
        float gain = 0, tune = 0, attack = 0, release = 0; bool reverse = false;
        bool flat() const { return gain == 0 && tune == 0 && attack == 0 && release == 0 && ! reverse; }
        bool operator== (const SliceFx& o) const { return gain == o.gain && tune == o.tune && attack == o.attack && release == o.release && reverse == o.reverse; }
        bool operator!= (const SliceFx& o) const { return ! (*this == o); }
    };

    // Shared by all voices of a layer, swapped whole; held const during a note.
    struct LayerData
    {
        std::shared_ptr<const Recording> sound;                 // Relic, Codex, Dust
        struct Zone { std::shared_ptr<const Recording> sound; int keyLo = 0, keyHi = 127, velLo = 1, velHi = 127, root = 60, robin = 0; };
        std::vector<Zone> zones;                                // Witness
        Curve<16> curve;                                        // Relic: over the partials; Flame: see the engine
        std::array<Curve<8>, 4> opEnv {};                       // Flame: an envelope per operator
        std::array<std::array<float, 64>, 8> drawn {};          // Codex: 8 key frames
        std::vector<SliceFx> sliceFx;                           // beside slices; shorter or empty: the rest are flat
        std::vector<float> slices;                              // Witness: 0..1 positions
    };

    struct NoteInfo { int note = 60; float velocity = 1, hz = 261.63f; float random = 0; bool legato = false; int unison = 0, unisonCount = 1; int turn = 0; bool ownHit = true; };   // turn: how many notes this layer has started since restart (round robin); ownHit false: a tie strikes, do not strike at note-on

    struct SpiritBlock                  // one layer, one voice, kBlock samples
    {
        const float* pitchHz = nullptr; // per sample, after bend, glide, tune and unison
        const float* fm = nullptr;      // tie FM: signed, 1 = the tie's full depth; null when unused
        const float* excite = nullptr;  // tie Excite: a force into the body, about -1..1; null when unused
        int strikeAt = -1; float strikeVel = 0;   // tie Strike: sample 0..31, or -1
        float bpm = 120;                 // the song's tempo
        float dial[kDials] = {};        // smoothed, modulated, in the dial's own unit (dialInfo)
        float opt[kOpts] = {};          // option values (whole numbers for choices)
        float* outL = nullptr; float* outR = nullptr;   // write, never add
    };

    // What the display shows: copied out for the newest note, about 30 times a second. Every number is the engine's own state.
    //          a[]                             b[]                            pt[] (x, y, size, tag)          pos
    // Relic    partial levels, dB scaled 0..1  partial tracks' ratios         -                               read position 0..1
    // Codex    the cycle after the warp        the frame before it            -                               frame 0..127
    // Dust     -                               -                              grains: position, pan, env, pitch st   scan position
    // Iron     mode levels now                 mode decay left                mode Hz, level, t60, -          -
    // Strings  shape of the string             its envelope                   pickup, pluck or bow points     bow phase
    // Breath   pressure along the bore         flow along the bore            holes                           reed opening
    // Choir    formant curve 80 Hz to 5 kHz    harmonic levels                singers: cents, ms, level, -    vowel 0..1
    // Flame    spectrum                        -                              operators: level, ratio, -, -   -
    // Idol     the sum, 4 cycles               osc 2 without sync             -                               -
    // Witness  -                               -                              playheads: position, level, zone, -    position
    // Legion   the wave, up to 4 cycles        its spectrum, 20 Hz to 20 kHz  -                               model
    // Geiger   the last two seconds of clicks             -                               the rate (x of the first)     the rate, log scale
    // Noise    spectrum, 20 Hz to 20 kHz                  -                               crackles and sparkles          family
    struct SpiritView { std::array<float, 256> a {}, b {}; int na = 0, nb = 0, np = 0; struct P { float x = 0, y = 0, s = 0, t = 0; }; std::array<P, 64> pt {}; float pos = 0, level = 0; };

    struct Spirit
    {
        virtual ~Spirit() = default;
        virtual void prepare (double sr, int oversample) = 0;               // may allocate; called off the audio thread
        virtual void start (const NoteInfo&, const LayerData*, std::uint32_t seed) = 0;
        virtual void release() = 0;
        virtual void render (SpiritBlock&) = 0;
        virtual bool silent() const = 0;                                     // under -90 dB for 50 ms
        virtual void view (SpiritView&) const = 0;
        virtual unsigned accepts() const = 0;                                // Accepts bits
        virtual void bodyFilter (const float* in, float* out, int n) { for (int i = 0; i < n; ++i) out[i] = in[i]; }   // tie Vocode, when acBody
        virtual void bands (float out[kBands]) const { for (int i = 0; i < kBands; ++i) out[i] = 0; }                 // its spectrum now, for the fallback
        virtual void choke() = 0;                                            // tie Strike with a negative amount: a fast damp, not a hard cut
    };

    std::unique_ptr<Spirit> makeSpirit (int engine);   // CabalEngines.h
}
