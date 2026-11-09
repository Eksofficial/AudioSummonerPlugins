#pragma once

// Opt-in "delta solo": listen to only what the plugin is changing. Output = wet - dry, with the dry input
// delayed by the engine's latency so the two line up (a sound the plugin leaves alone cancels to silence).
// Plain C++ (no JUCE). An engine owns one `sk::Delta`, calls `prepare (sr)` / `reset()`, `set (on)` from its
// parameters, and `process (dryL, dryR, latency, gain, wetL, wetR)` once per sample on its final stereo output
// (after limiter and output gain), passing its output gain so that a plain level change is not counted as
// something the plugin did. The dry is recorded even while Delta is off, so switching it on is aligned
// at once; the switch is a 10 ms crossfade, so it does not click. Test: tests/delta_test.cpp.

#include <algorithm>
#include <cmath>
#include <vector>

namespace sk
{
    class Delta
    {
    public:
        static constexpr int Cap = 1 << 16;   // up to 65535 samples of latency (1.4 s at 48 kHz)

        void prepare (double sampleRate)
        {
            k = 1.0 - std::exp (-1.0 / (0.010 * sampleRate));
            ringL.assign ((size_t) Cap, 0.0);
            ringR.assign ((size_t) Cap, 0.0);
            pos = 0; c = target;
        }

        void reset()
        {
            std::fill (ringL.begin(), ringL.end(), 0.0);
            std::fill (ringR.begin(), ringR.end(), 0.0);
            pos = 0; c = target;
        }

        void set (bool on) { target = on ? 1.0 : 0.0; }
        bool isOn() const { return target > 0.5; }

        // wet is changed in place: wet - c * gain * dry(delayed), c gliding 0 -> 1
        inline void process (double dryL, double dryR, int latency, double gain, double& wetL, double& wetR)
        {
            ringL[(size_t) pos] = dryL; ringR[(size_t) pos] = dryR;
            if (c != target)
            {
                c += (target - c) * k;
                if (std::abs (target - c) < 1.0e-5) c = target;
            }
            if (c > 0.0)
            {
                const int rd = (pos - std::min (std::max (latency, 0), Cap - 1)) & (Cap - 1);
                wetL -= c * gain * ringL[(size_t) rd];
                wetR -= c * gain * ringR[(size_t) rd];
            }
            pos = (pos + 1) & (Cap - 1);
        }

    private:
        std::vector<double> ringL, ringR;
        int pos = 0;
        double c = 0.0, target = 0.0, k = 0.002;
    };
}
