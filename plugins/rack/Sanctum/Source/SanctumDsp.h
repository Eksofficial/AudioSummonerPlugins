#pragma once

// Sanctum 0.1: no processing yet. The sound passes through unchanged (every input channel to the same output
// channel, silence on the rest), and the engine only measures it for the window's meters. The modules come
// one by one (docs/SANCTUM.md, "Build order").

#include <cmath>
#include <algorithm>
#include "SkSpatial.h"
#include "SanctumParams.h"

namespace snc
{
    class Dsp
    {
    public:
        struct View
        {
            float peak[8] {};       // per output channel, 0..1, falls 20 dB a second
            float rmsDb = -120.0f;  // the front pair, about 300 ms (a stand-in for loudness until Measure exists)
            float peakDb = -120.0f; // the front pair's held peak
            int channels = 2;
        };

        void prepare (double sr)
        {
            rate = sr > 0.0 ? sr : 48000.0;
            fall = std::pow (10.0, -20.0 / 20.0 / rate);       // 20 dB a second
            rmsC = 1.0 - std::exp (-1.0 / (0.3 * rate));
            reset();
        }
        void reset() { for (auto& p : pk) p = 0.0; ms = 0.0; hold = 0.0; }
        void regenerate (unsigned int) {}
        void setParams (const float*) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        int getLatencySamples() const { return 0; }

        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int n = std::min (numIn, 8);
            for (int c = 0; c < 8; ++c)
            {
                const double x = c < n ? in[c] : 0.0;
                out[c] = x;
                const double a = std::abs (x);
                pk[c] = a > pk[c] ? a : pk[c] * fall;
            }
            chans = n;
            const double l = n > 0 ? in[0] : 0.0, r = n > 1 ? in[1] : l;
            ms += rmsC * (0.5 * (l * l + r * r) - ms);
            const double a = std::max (std::abs (l), std::abs (r));
            hold = a > hold ? a : hold * fall;
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

        void fillView (View& v) const
        {
            for (int c = 0; c < 8; ++c) v.peak[c] = (float) std::min (1.0, pk[c]);
            v.rmsDb = ms > 1.0e-12 ? (float) (10.0 * std::log10 (ms)) : -120.0f;
            v.peakDb = hold > 1.0e-6 ? (float) (20.0 * std::log10 (hold)) : -120.0f;
            v.channels = chans;
        }

    private:
        double rate = 48000.0, fall = 0.9995, rmsC = 0.0001;
        double pk[8] {}, ms = 0.0, hold = 0.0;
        int chans = 2;
    };
}
