#pragma once
// Cabal: everything saved that is not a host parameter. Plain data, no heap: copied whole from the window to the engine
// through a triple buffer. Sounds are held apart (processor's store) and named here by content hash. Text form: CabalStateText.h.
#include "CabalParams.h"
#include "CabalTable.h"

namespace cnc
{
    constexpr int kStateVersion = 1;
    struct Tie { std::int8_t from = -1, to = -1, kind = tExcite; bool used() const { return from >= 0 && to >= 0 && from != to; } };
    struct Row { std::int16_t source = mNone, via = mNone, dest = -1; bool on = false, both = false; float rise = 0, fall = 0, viaDepth = 100, low = 0, high = 100, offset = 0, bend = 0; bool drawn = false, shared = false; std::int8_t engine = -1; Curve<16> curve, viaCurve; bool used() const { return source > 0 && dest >= 0; } };
    // Row: low, high, offset, viaDepth in %; bend -1..1; rise, fall in s; shared = one smoothing for all notes; engine = the engine a dial or option row was made for (-1 = any)
    struct SeqStep { float value = 0, chance = 100, length = 100; bool slide = false; };
    struct ArpStep { std::int8_t note = -1, octave = 0, layer = 0; std::uint8_t velocity = 100, chance = 100, length = 100; bool slide = false, rest = false; };   // note -1 = follows the order
    struct Pattern { std::array<ArpStep, 64> step {}; std::array<std::uint8_t, 7> laneLen { 64,64,64,64,64,64,64 }; std::uint8_t locks = 0; };
    struct Block { std::int8_t lane = 0; std::int16_t start = 0, len = 0; std::int8_t arg = 0; };   // stutter, in grid steps
    enum { kPath = 16, kPatterns = 8, kChain = 16, kStutters = 64, kZones = 64, kSlices = 64 };
    enum LockGroup { gEngines, gSounds, gFilters, gEnvelopes, gModulators, gMatrix, gTies, gEffects, gPlayers, gGesture, gMacros, gMixPad, gFlight, kLockGroups };
    struct ZoneRef { std::uint64_t sound = 0; std::uint8_t keyLo = 0, keyHi = 127, velLo = 1, velHi = 127, root = 60, robin = 0; };

    // A sound played over a set time, with or without a key: rules in docs/CABAL.md, "Sound design". An empty curve does nothing.
    struct Gesture
    {
        bool on = false, keys = true, follow = false, exact = true;   // keys: MIDI notes start it at their pitch; follow: starts with the host's transport; exact: the sound ends at `seconds`, tails included
        std::int8_t ends = 0, note = 60;                              // ends: 0 once, 1 loop, 2 hold at the end until released; note: what the Play button plays
        float seconds = 2, pitchRange = 12;                           // 0.05..60 s; semitones either way
        Curve<32> pitch, level; std::array<Curve<32>, 4> lane {};     // x and y 0..1, x over the whole time; pitch 0.5 = no change; lanes are the sources mGest1..
    };
    // Flight: how the sound passes the listener (CabalFlight.h). Metres, the listener at 0,0, front +y, right +x. t is 0..1 of the path's time, rising.
    struct FlightPt { float x = 0, y = 0, t = 0; };
    enum { kFlightPts = 64, kFlightOwn = 16 };
    struct FlightLayer { float time = 0, angle = 0, distance = 0; int n = 0; std::array<FlightPt, kFlightOwn> p {}; };   // offsets in s, degrees (right is plus), metres; n > 0: a path of its own
    struct Flight
    {
        bool on = false, keys = true, follow = false, reverse = false, loop = false;   // keys, follow: as Gesture's
        std::uint8_t layers = 15, hitLayers = 0;                                      // bits: which layers move, which the hit strikes
        float hit = 1, seconds = 3, speed = 1, distance = 1, size = 0.3f, wild = 0, tone = 0;   // hit: strike strength 0..1; speed, distance: multipliers; size, wild 0..1; tone -1..1
        int n = 0; std::array<FlightPt, kFlightPts> p {};
        std::array<FlightLayer, kLayers> layer {};
        bool input = false;                                                           // Cabal FX: the track's input travels too, on the main path
    };

    // A set of variations (CabalVary.h): the same sound, seed and numbers always make the same files. Belongs to the session, not to a preset.
    struct VarySet { std::uint32_t seed = 1; float reach = 30, hold = 1; std::int16_t count = 16, note = 60; bool time = true, pitch = true, gesture = true; std::array<std::uint8_t, 64> turn {}; bool hitFrame = true; };   // reach in %; hold in s, for a sound without a gesture; turn: how often each was rolled again
    struct State
    {
        std::array<float, kNumSoft> soft {};
        std::array<Tie, kTies> tie {};
        std::array<Row, kRows> row {};
        std::array<Curve<8>, 4> env {};                 // drawn, used when n > 0 (0 = ENV 1, per layer amp shares it)
        std::array<Curve<32>, 6> lfo {};
        std::array<std::array<SeqStep, 64>, 2> seq {};
        std::array<Pattern, kPatterns> pattern {};
        std::array<std::int8_t, kChain> chain {}; int chainLen = 0;
        int nPath = 0; std::array<CurvePt, kPath> path {};       // mix pad, x and y -1..1
        std::array<std::uint8_t, kFx> fxOrder { 0,1,2,3,4,5,6,7,8,9 };
        std::array<std::uint8_t, 2> fxSendAt { 10, 10 }, fxReturnAt { 10, 10 };   // Send A, B leave / return after this many entries of fxOrder; a return before its send moves up to it
        std::int8_t fxSolo = -1;                        // the effect heard alone, -1 = none
        bool fxBypass = false;                          // the whole chain
        int nStutter = 0; std::array<Block, kStutters> stutter {};
        std::array<std::array<std::int8_t, 7>, 7> customChord {};
        std::array<double, 128> tuning {}; int tuningNotes = 12; bool tuned = false;   // cents from 12 equal, per key
        std::array<std::uint64_t, kLayers> sound {};
        std::uint64_t swellSound = 0;                                 // the swell before the hit (CabalSwell.h); 0 = none
        std::array<std::array<ZoneRef, kZones>, kLayers> zone {}; std::array<int, kLayers> nZones {};
        std::array<Curve<16>, kLayers> layerCurve {};
        std::array<std::array<Curve<8>, 4>, kLayers> opEnv {};
        std::array<std::array<std::array<float, 64>, 8>, kLayers> drawn {};
        std::array<Curve<4>, 3> mpeCurve {};            // bend, slide, press
        struct Learn { std::int16_t cc = -1, channel = 0, dest = -1; float lo = 0, hi = 1; }; std::array<Learn, 32> learn {};
        std::array<std::array<char, 16>, 8> macroName {};
        Gesture gesture {};
        Flight flight {};
        std::array<std::array<SliceFx, kSlices>, kLayers> sliceFx {};
        std::array<std::array<float, kSlices>, kLayers> slice {}; std::array<int, kLayers> nSlices {};   // Witness: where each slice starts, 0..1 of the sound, rising; none = the engine's 16 equal ones
        std::uint32_t lockGroups = 0; std::array<std::uint32_t, (kNumControls + 31) / 32> lockControl {};   // Randomise leaves these alone: enum LockGroup, and single controls. Belongs to the session, not to a preset
        VarySet vary {};
        float settle = -1;                             // MAIN's SETTLE flag, s; -1 = where the hit has died down by itself
        std::int8_t presetType = -1; std::array<char, 96> tags {}; std::array<char, 48> author {};           // GRIMOIRE's type (-1 = none), words with commas between them; UTF-8

        bool locked (int c) const { return (lockControl[(size_t) (c >> 5)] >> (c & 31)) & 1u; }
        void lock (int c, bool on) { auto& w = lockControl[(size_t) (c >> 5)]; const std::uint32_t b = 1u << (c & 31); w = on ? w | b : w & ~b; }
        bool lockedGroup (int g) const { return (lockGroups >> g) & 1u; }

        State() { reset(); }
        void reset() { for (int i = 0; i < kNumSoft; ++i) soft[(size_t) i] = control (kNumParams + i).def; }
        float get (int c) const { return soft[(size_t) (c - kNumParams)]; }
        void set (int c, float v) { soft[(size_t) (c - kNumParams)] = v; }
    };
}
