#pragma once

// What drives the fire besides the Fire dial and the struck match: an LFO in time with the song, or a follower of the track's loudness.
// Both move the fire between the Fire dial (where it rests) and Reach (where it goes); Reach below the dial turns the motion round.

#include <algorithm>
#include <cmath>

namespace cfl
{
    class Motion
    {
    public:
        enum Mode { sequencer = 0, gate, lfo, follower, macro };
        static bool triggered (int m) { return m == sequencer || m == gate; }
        static constexpr int kRates = 8, kShapes = 5;
        // the LFO's cycle in quarter notes: 8, 4, 2, 1 bars, then a half, quarter, eighth and sixteenth note
        static double period (int rate, double barLength) { static const double n[4] = { 2.0, 1.0, 0.5, 0.25 }; return rate < 4 ? (double) (8 >> std::clamp (rate, 0, 3)) * barLength : n[std::min (rate, 7) - 4]; }
        static double shape (int s, double ph)
        {
            switch (s)
            {
                case 1:  return 1.0 - std::abs (2.0 * ph - 1.0);          // triangle
                case 2:  return ph;                                       // rise
                case 3:  return 1.0 - ph;                                 // fall
                case 4:  return ph < 0.5 ? 1.0 : 0.0;                     // square
                default: return 0.5 - 0.5 * std::cos (6.283185307179586 * ph);
            }
        }

        void prepare (double sampleRate) { sr = sampleRate; smoothK = 1.0 - std::exp (-1.0 / (0.004 * sr)); reset(); }
        void reset() { free = 0.0; env = 0.0; out = -1.0; }
        void set (int rate_, int shape_, double reach_, double sens_, double attackMs, double releaseMs)
        {
            rate = rate_; wave = shape_; reach = reach_; sens = sens_;
            up = 1.0 - std::exp (-1.0 / (0.001 * std::max (0.1, attackMs) * sr)); down = 1.0 - std::exp (-1.0 / (0.001 * std::max (1.0, releaseMs) * sr));
        }

        // the fire's place for this sample; `rest` is the Fire dial
        double tick (int mode, double rest, double inL, double inR, double bpm, bool playing, double ppq, double barLength)
        {
            double x = 0.0;
            if (mode == lfo)
            {
                const double per = period (rate, barLength);
                if (playing) { const double c = ppq / per; free = c - std::floor (c); }
                else { free += bpm / 60.0 / sr / per; free -= std::floor (free); }
                x = shape (wave, free);
            }
            else if (mode == follower)
            {
                const double in = std::max (std::abs (inL), std::abs (inR));
                env += (in - env) * (in > env ? up : down);
                const double db = 20.0 * std::log10 (std::max (env, 1.0e-6)), low = -18.0 - 36.0 * sens;   // 18 dB of travel; more Sensitivity, lower down
                x = std::clamp ((db - low) / 18.0, 0.0, 1.0);
            }
            else { out = -1.0; return rest; }
            const double aim = rest + (reach - rest) * x;
            out = out < 0.0 ? aim : out + (aim - out) * smoothK;
            return std::clamp (out, 0.0, 1.0);
        }

    private:
        double sr = 48000.0, free = 0.0, env = 0.0, out = -1.0, smoothK = 0.01, reach = 1.0, sens = 0.5, up = 1.0, down = 0.01;
        int rate = 3, wave = 0;
    };
}
