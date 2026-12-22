#pragma once

// Opt-in, plain C++: a small stereo loudness and crest meter for the plugins that show what the sound does to the level.
//   momentary ()  - K-weighted loudness over 400 ms, LUFS (ITU-R BS.1770 weighting; both channels summed; no gating)
//   shortTerm ()  - the same over 3 s
//   peakDb ()     - the sample peak over the last 3 s, dBFS
//   crestDb ()    - that peak minus the RMS over the same 3 s (an unweighted RMS of both channels), dB: a sine is 3.0 dB, a sharp
//                   hit with a long quiet tail is high, a squashed one is low
// process (l, r) per sample; the values are cheap to read (message thread, a copy through the engine's View).
// Test: tests/meter_test.cpp.

#include "SkDsp.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace sk
{
    class LoudMeter
    {
    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cMom = 1.0 - std::exp (-1.0 / (0.4 * sr));
            cShort = 1.0 - std::exp (-1.0 / (3.0 * sr));
            blockLen = std::max (1, (int) std::lround (0.1 * sr));
            for (auto& k : kw) k.prepare (sr);
            reset();
        }

        void reset()
        {
            for (auto& k : kw) k.reset();
            msMom = msShort = msRaw = 0.0; blockMax = 0.0; blockPos = 0; blocks.fill (0.0); blockIdx = 0;
        }

        inline void process (double l, double r)
        {
            if (! std::isfinite (l)) l = 0.0;                                           // a bad sample would stay in the readings
            if (! std::isfinite (r)) r = 0.0;
            const double a = kw[0].process (l), b = kw[1].process (r);
            const double p = a * a + b * b;
            msMom += (p - msMom) * cMom; msShort += (p - msShort) * cShort;
            msRaw += (0.5 * (l * l + r * r) - msRaw) * cShort;
            blockMax = std::max (blockMax, std::max (std::abs (l), std::abs (r)));
            if (++blockPos >= blockLen) { blocks[(size_t) blockIdx] = blockMax; blockIdx = (blockIdx + 1) % (int) blocks.size(); blockMax = 0.0; blockPos = 0; }
        }

        double momentary() const { return lufs (msMom); }
        double shortTerm() const { return lufs (msShort); }
        double peakDb() const { return 20.0 * std::log10 (peakLin() + 1.0e-9); }
        double crestDb() const
        {
            const double rms = std::sqrt (msRaw);
            if (rms < 1.0e-6) return 0.0;
            return std::max (0.0, 20.0 * std::log10 (peakLin() / rms));
        }

    private:
        struct KWeight   // BS.1770 K-weighting for any sample rate: a high shelf, then a high-pass
        {
            Biquad shelf, hp;
            void prepare (double sr)
            {
                {
                    const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
                    const double K = std::tan (pi * f0 / sr), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
                    const double a0 = 1.0 + K / Q + K * K;
                    shelf.b0 = (Vh + Vb * K / Q + K * K) / a0; shelf.b1 = 2.0 * (K * K - Vh) / a0; shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
                    shelf.a1 = 2.0 * (K * K - 1.0) / a0; shelf.a2 = (1.0 - K / Q + K * K) / a0;
                }
                {
                    const double f0 = 38.13547087602444, Q = 0.5003270373238773;
                    const double K = std::tan (pi * f0 / sr), a0 = 1.0 + K / Q + K * K;
                    hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
                    hp.a1 = 2.0 * (K * K - 1.0) / a0; hp.a2 = (1.0 - K / Q + K * K) / a0;
                }
                reset();
            }
            void reset() { shelf.reset(); hp.reset(); }
            inline double process (double x) { return hp.process (shelf.process (x)); }
        };

        static double lufs (double ms) { return -0.691 + 10.0 * std::log10 (ms + 1.0e-12); }
        double peakLin() const { double m = blockMax; for (double v : blocks) m = std::max (m, v); return m; }

        double sr = 48000.0, cMom = 0.001, cShort = 0.0001, msMom = 0.0, msShort = 0.0, msRaw = 0.0, blockMax = 0.0;
        int blockLen = 4800, blockPos = 0, blockIdx = 0;
        std::array<double, 30> blocks {};   // 3 s of 100 ms peaks
        std::array<KWeight, 2> kw;
    };
}
