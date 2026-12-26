#pragma once
// Cabal: the floor, just before the clipper and the limiter. Plain C++, no allocation, no JUCE.
//   Subsonic filter   48 dB an octave at 23 Hz (-10 dB at 20 Hz, nothing lost at 30 Hz): what no speaker plays stops eating the headroom.
//   Mono bass         the sides are taken out under 120 Hz (front pair), so the low end stays put in mono.
// Both off is bit-identical to no stage.
#include <cmath>

namespace cnc
{
    struct Floor
    {
        struct Hp      // one Butterworth biquad, high-pass
        {
            double b = 1, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
            void set (double sr, double hz, double q) { const double w = 6.283185307179586 * hz / sr, al = std::sin (w) / (2 * q), c = std::cos (w), a0 = 1 + al; b = (1 + c) / 2 / a0; a1 = -2 * c / a0; a2 = (1 - al) / a0; }
            double run (double x) { const double y = b * x + z1; z1 = -2 * b * x - a1 * y + z2; z2 = b * x - a2 * y; return y; }
            void reset() { z1 = z2 = 0; }
        };
        void prepare (double sr)
        {
            for (auto& c : sub) { c[0].set (sr, 23.0, 0.5097956); c[1].set (sr, 23.0, 0.6013449); c[2].set (sr, 23.0, 0.8999762); c[3].set (sr, 23.0, 2.5629154); }
            for (auto& s : side) s.set (sr, 120.0, 0.7071068);
            reset();
        }
        void reset() { for (auto& c : sub) for (auto& s : c) s.reset(); for (auto& s : side) s.reset(); }
        // one frame in place
        void process (double* io, int nch, bool subsonic, bool monoLow)
        {
            if (subsonic) for (int c = 0; c < nch && c < 8; ++c) for (auto& s : sub[c]) io[c] = s.run (io[c]);
            if (monoLow && nch >= 2) { const double m = 0.5 * (io[0] + io[1]), s = side[1].run (side[0].run (0.5 * (io[0] - io[1]))); io[0] = m + s; io[1] = m - s; }
        }
        Hp sub[8][4], side[2];
    };
}
