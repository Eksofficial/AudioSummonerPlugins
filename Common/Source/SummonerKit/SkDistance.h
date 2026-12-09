#pragma once
// One Distance for every console (opt-in, Traits kGameDistance = <param index>): 0 to 100 is 1 m to 32 m from the listener.
//   metres = 2^(5 u)                  (u = Distance / 100; 20 = 2 m, 40 = 4 m, 60 = 8 m, 80 = 16 m, 100 = 32 m)
//   level  = -4.5 dB for each doubling of the metres (0 to -22.5 dB; between the -6 dB of a point source in the open and a room's
//            reverberant field, which does not fall)
//   air    = a gentle low-pass at 20 kHz * 2^(-3 u) (20 kHz near, 2.5 kHz at 32 m: air and the things in the way take the top first)
// Applied to every output channel after the engine, the LFE included. Distance 0 is the sound untouched (bit for bit). The kit processor
// smooths it (no zipper when a game drives it). The value can be shared by every console on the same track (SkTrackLink.h).
#include <cmath>

namespace sk::dist
{
    inline double metres (double u) { return std::pow (2.0, 5.0 * u); }
    inline double gainDb (double u) { return -4.5 * 5.0 * u; }
    inline double airHz (double u) { return 20000.0 * std::pow (2.0, -3.0 * u); }

    // the stage: a smoothed Distance, a level and a one-pole low-pass per channel
    class Stage
    {
    public:
        static constexpr int kCh = 8;
        void prepare (double sampleRate) { sr = sampleRate; smooth = 1.0 - std::exp (-1.0 / (0.03 * sr)); reset(); }
        void reset() { u = 0.0; for (auto& s : lp) s = 0.0; }
        // call once per sample; target 0..1; x: kCh samples, changed in place
        void process (double* x, double target)
        {
            if (u <= 1.0e-6 && target <= 0.0) { u = 0.0; for (int k = 0; k < kCh; ++k) lp[k] = x[k]; return; }   // off: the filters follow the sound, ready to start
            u += (target - u) * smooth;
            g = std::exp (0.11512925464970229 * gainDb (u)); const double fc = airHz (u); c = fc >= 0.45 * sr ? 1.0 : 1.0 - std::exp (-6.283185307179586 * fc / sr);   // every sample: no zipper
            const double b = u >= 0.05 ? 1.0 : u / 0.05;                                       // the filter fades in over the first metres, so leaving 0 is seamless
            for (int k = 0; k < kCh; ++k) { lp[k] += (x[k] - lp[k]) * c; x[k] = (x[k] + (lp[k] - x[k]) * b) * g; }
        }
        double current() const { return u; }
    private:
        double sr = 48000.0, smooth = 0.001, u = 0.0, g = 1.0, c = 1.0, lp[kCh] = {};
    };
}
