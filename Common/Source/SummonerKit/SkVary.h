#pragma once

// SkVary.h (opt-in): make every play of a sampled sound its own. In the spirit of
// ONO's takes (evenly spread pitches plus a little random, a different length each
// time, a slow wobble) for sounds you loaded yourself: each time one is played,
// roll a Vary and apply it. Plain C++.
//   pitchSt   semitones: stratified (a golden-ratio walk over `seq`, so neighbours
//             differ evenly instead of by luck) times the pitch spread, plus a little random
//   skip      the fraction of the sound to start in (not for strikes: they keep their attack)
//   keep      the fraction of what is left to play before it is cut
//   attack    fade-in, release: fade-out, in seconds
//   gain      a few dB either way
//   brightHz  a low-pass (0 = none): duller takes;  thinHz: a high-pass (0 = none): thinner takes
//   wobSt, wobHz   a slow pitch wobble: depth in semitones and rate

#include "SkDsp.h"

namespace sk
{
    struct Vary
    {
        enum Kind { Strike = 0, Sustain = 1, Sweep = 2 };

        double pitchSt = 0, skip = 0, keep = 1, attack = 0.0008, release = 0.012, gain = 1;
        double brightHz = 0, thinHz = 0, wobSt = 0, wobHz = 0, wobPh = 0;

        // var: 0..1 how much (the Variation dial); spreadSt: the widest pitch swing the
        // caller wants at full spread; seq: a number that walks 0..1 (see nextSeq)
        static Vary roll (Rng& r, int kind, double var, double spreadSt, double seq)
        {
            Vary v;
            var = clampd (var, 0.0, 1.0);
            v.pitchSt = (seq - 0.5) * 2.0 * spreadSt + r.bip() * (0.15 + 0.5 * var) * (spreadSt > 0.0 ? 1.0 : 0.0);
            v.gain = dbToLin (r.bip() * 4.0 * var);
            switch (kind)
            {
                case Strike:   // clashes, hooves, drums, steps: the attack is kept, the tail and the tone change
                    v.skip = 0.04 * var * r.uni();
                    v.keep = 1.0 - 0.6 * var * std::pow (r.uni(), 1.5);
                    v.attack = 0.0006 + 0.002 * var * r.uni();
                    v.release = 0.006 + 0.08 * var * r.uni();
                    break;
                case Sustain:  // voices, horns, crowds: where it starts, how long it lasts, how it swells and dies
                    v.skip = 0.35 * var * r.uni();
                    v.keep = 1.0 - 0.65 * var * r.uni();
                    v.attack = 0.004 + 0.12 * var * r.uni();
                    v.release = 0.05 + 0.35 * var * r.uni();
                    v.wobSt = (0.04 + 0.3 * var) * r.uni();
                    v.wobHz = 3.5 + 3.0 * r.uni();
                    break;
                default:       // flight sounds: they come in and go out gently
                    v.keep = 1.0 - 0.3 * var * r.uni();
                    v.attack = 0.01 + 0.05 * var * r.uni();
                    v.release = 0.03 + 0.15 * var * r.uni();
                    v.wobSt = 0.12 * var * r.uni();
                    v.wobHz = 1.0 + 2.0 * r.uni();
                    break;
            }
            v.wobPh = r.uni();
            if (r.uni() < 0.5 * var) v.brightHz = 18000.0 * std::pow(0.1, r.uni() * var);   // down to ~1.8 kHz
            if (r.uni() < 0.3 * var) v.thinHz = 60.0 + 340.0 * r.uni();
            return v;
        }

        // the next number of a golden-ratio walk (keeps successive plays evenly apart)
        static double nextSeq (double& phase) { phase += 0.6180339887; phase -= std::floor (phase); return phase; }
    };
}
