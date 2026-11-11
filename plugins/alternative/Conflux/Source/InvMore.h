#pragma once

// The six Conflux 1.4.0 Invocations (plain C++, no JUCE, no allocation in process()):
// Clang, Aether, Orbit, Tremor, Resonators, Gate.  SKELETON: pass-through, to be filled in.
// Same contract as InvTime.h (prepare, reset, seed, control (e, clk), process in place with own Mix, om[2]).

#include "ConfluxCommon.h"

namespace cfx
{
    // Clang (ring modulator): the carrier is a bell: pClPartials sine partials (1..8) tuned from pClTune (a note number,
    //  60 = middle C, plus pClFine cents), pClColour 0 = harmonic .. 100 = inharmonic (bell ratios), pClSpread detunes the
    //  left and right carriers. The bell is struck: each hit in the input (envelope jump) rings the carrier at full level
    //  (pClStrike = how much a hit counts) and it decays over pClDecay (50 ms .. 4 s); between hits the carrier sits at a quiet
    //  floor so it still colours sustained sound. pClFollow: how much the input's envelope also bends the carrier pitch.
    //  Hook: pitchIn (0..1, the Echo's Ghosts Omen): raises the carrier up to +12 semitones.
    //  Omens: om[0] = Ring (carrier level 0..1), om[1] = Pitch (carrier pitch, 0..1 over the 0..127 note range).
    struct ClangInv
    {
        double om[2] {};
        double pitchIn = 0.0;
        double ringOut = 0.0;     // = om[0]; read by the Resonators Binding
        void prepare (double) {}
        void reset() {}
        void seed (uint32_t) {}
        void control (const double*, const Clock&) {}
        inline void process (double&, double&) {}
    };

    // Aether (shimmer reverb): an Fdn8 tail with a pitch shifter (sk::Shifter, +interval) in its feedback, so each pass climbs.
    //  pAeInterval: Octave, Fifth, Octave + Fifth, Two Octaves. pAeRise: shifted feedback amount. pAeShine: level of the shifted
    //  tail in the output. pAeDecay, pAeSize, pAeDark: the usual reverb controls. pAePre: pre-delay ms. pAeWidth: stereo width.
    //  Must stay stable at Rise 100, Decay 100 (cap the loop gain below 1). Hooks: riseAdd (0..1) adds to Rise (the Void's
    //  Hollow Omen and the Stillness Hold Omen are added by the engine).
    //  Omens: om[0] = Rise (shifted energy), om[1] = Glow (tail level).
    struct AetherInv
    {
        double om[2] {};
        double riseAdd = 0.0;
        void prepare (double) {}
        void reset() {}
        void seed (uint32_t) {}
        void control (const double*, const Clock&) {}
        inline void process (double&, double&) {}
    };

    // Orbit (auto-pan): circles the sound: pOrRate/pOrSync (free Hz or beat division), pOrWidth, pOrShape (Sine/Triangle/
    //  Square/Random), pOrPhase (starting phase), pOrSmooth (smooths square and random), pOrOffset (-100..100, shifts the
    //  centre of the pan). Constant-power. Hooks: angleIn (0..1, the Displacement Plane Omen) adds up to a quarter turn of
    //  phase; widthAdd (0..1, the Many Crowd Omen) widens up to +30%.
    //  Omens: om[0] = Angle (pan position 0..1, left to right), om[1] = Sweep (|movement| 0..1).
    struct OrbitInv
    {
        double om[2] {};
        double angleIn = 0.0, widthAdd = 0.0;
        void prepare (double) {}
        void reset() {}
        void seed (uint32_t) {}
        void control (const double*, const Clock&) {}
        inline void process (double&, double&) {}
    };

    // Tremor (tremolo): pTrRate/pTrSync, pTrDepth, pTrShape (Sine/Square/Saw/Random), pTrOffset (stereo phase offset, 0..100 = 0..180 deg),
    //  pTrSmooth (smooths edges). pTrUseSeq: pTrSeq is a 16-bit mask, one step per 1/16 of the beat: step on = level 1, off = reduced
    //  by depth. Hook: phaseIn (0..1, the Orbit Angle Omen) shifts the LFO phase by up to one cycle.
    //  Omens: om[0] = Pulse (the LFO value 0..1), om[1] = Depth (depth in use).
    struct TremorInv
    {
        double om[2] {};
        double phaseIn = 0.0;
        void prepare (double) {}
        void reset() {}
        void seed (uint32_t) {}
        void control (const double*, const Clock&) {}
        inline void process (double&, double&) {}
    };

    // Resonators: eight tuned resonators (sk::Resonator or equivalent) in a key (pRsKey) and scale (pRsScale), spread over
    //  octaves by pRsSpread, detuned by pRsDetune. pRsBody: Bell (inharmonic partial ratios), Chamber (harmonic series, long),
    //  Strings (octaves and fifths, plucked-string damping). pRsRing: decay time, pRsDamp: high-frequency loss. pRsExcite: how
    //  strongly hits in the input excite them (an envelope jump injects an impulse). Hook: exciteIn (0..1, the Clang Ring Omen)
    //  injects excitation. Must be stable at maximum Ring.
    //  Omens: om[0] = Ring (resonator energy), om[1] = Glow (a slow average of it).
    struct ResonInv
    {
        double om[2] {};
        double exciteIn = 0.0;
        void prepare (double) {}
        void reset() {}
        void seed (uint32_t) {}
        void control (const double*, const Clock&) {}
        inline void process (double&, double&) {}
    };

    // Gate: pGtThresh dB, pGtHold ms, pGtRelease ms, pGtRange dB (how far it closes), pGtLook (0..100 = 0..2 ms look-ahead, the dry
    //  path is delayed by the same amount so only Gate has this latency: report it as maxLookSamples()), pGtFilter (high-pass on the
    //  detector, Hz), pGtFlip (duck instead of gate: opens when quiet). Detector linking: pLink on = the larger of left and right.
    //  Hook: threshAdd dB (0..12, from the Suppression Weight Omen) raises the threshold so it closes harder.
    //  Omens: om[0] = Open (gate opening 0..1), om[1] = Chatter (how often it opened and closed recently, 0..1).
    struct GateInv
    {
        double om[2] {};
        double threshAdd = 0.0;
        void prepare (double) {}
        void reset() {}
        void seed (uint32_t) {}
        void control (const double*, const Clock&) {}
        inline void process (double&, double&) {}
        int lookSamples() const { return 0; }
    };
}
