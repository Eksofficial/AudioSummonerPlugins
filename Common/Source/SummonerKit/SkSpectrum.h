#pragma once

// A live spectrum for a window (plain C++, no JUCE): the way Matterize draws it. A 2048-point Hann FFT every 512 samples; 192 columns spaced
// evenly on a log axis from 25 Hz to 20 kHz, each the loudest bin in its range; dB with 0 for a full-scale sine and a +3 dB per octave tilt
// (so pink noise is level); the shown value rises fast (about 0.55 per 30 Hz frame) and falls slowly (0.14 per frame).

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace sk
{
    class SpecAnalyser
    {
    public:
        static constexpr int kN = 2048, kHop = 512, kCols = 192;
        static constexpr double kFLo = 25.0, kFHi = 20000.0;

        static double colEdge (int c) { return kFLo * std::pow (kFHi / kFLo, (double) c / (double) kCols); }
        static double colHz (int c) { return std::sqrt (colEdge (c) * colEdge (c + 1)); }

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            win.resize ((size_t) kN); for (int i = 0; i < kN; ++i) win[(size_t) i] = 0.5 - 0.5 * std::cos (6.283185307179586 * (double) i / (double) kN);
            re.assign ((size_t) kN, 0.0); im.assign ((size_t) kN, 0.0); mag.assign ((size_t) kN / 2 + 2, 0.0); ring.assign ((size_t) kN, 0.0f);
            cosT.resize ((size_t) kN / 2); sinT.resize ((size_t) kN / 2);
            for (int i = 0; i < kN / 2; ++i) { cosT[(size_t) i] = std::cos (6.283185307179586 * (double) i / (double) kN); sinT[(size_t) i] = -std::sin (6.283185307179586 * (double) i / (double) kN); }
            rev.resize ((size_t) kN); int bits = 0; while ((1 << bits) < kN) ++bits;
            for (int i = 0; i < kN; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; }
            for (int c = 0; c < kCols; ++c)
            {
                const int k0 = (int) std::floor (colEdge (c) * kN / sr), k1 = (int) std::ceil (colEdge (c + 1) * kN / sr);
                lo[(size_t) c] = std::clamp (k0, 1, kN / 2 - 1); hi[(size_t) c] = std::clamp (std::max (k1, k0), lo[(size_t) c], kN / 2 - 1);
                tilt[(size_t) c] = (float) (3.0 * std::log2 (colHz (c) / 1000.0));
            }
            reset();
        }
        void reset() { std::fill (ring.begin(), ring.end(), 0.0f); pos = 0; count = 0; shown.fill (-100.0f); }

        inline void push (double x)
        {
            const float v = (float) x; ring[(size_t) pos] = std::isfinite (v) ? v : 0.0f; pos = (pos + 1) & (kN - 1);
            if (++count >= kHop) { count = 0; analyse(); }
        }
        const std::array<float, kCols>& cols() const { return shown; }

    private:
        void analyse()
        {
            for (int i = 0; i < kN; ++i) { re[(size_t) rev[(size_t) i]] = (double) ring[(size_t) ((pos + i) & (kN - 1))] * win[(size_t) i]; im[(size_t) rev[(size_t) i]] = 0.0; }
            for (int len = 2; len <= kN; len <<= 1)
            {
                const int half = len / 2, step = kN / len;
                for (int i = 0; i < kN; i += len)
                    for (int j = 0; j < half; ++j)
                    {
                        const double wr = cosT[(size_t) (j * step)], wi = sinT[(size_t) (j * step)];
                        const size_t a = (size_t) (i + j), b = (size_t) (i + j + half);
                        const double tr = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr;
                        re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
                    }
            }
            for (int k = 0; k <= kN / 2; ++k) mag[(size_t) k] = std::sqrt (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]);
            for (int c = 0; c < kCols; ++c)
            {
                double m = 0.0;
                if (hi[(size_t) c] - lo[(size_t) c] < 2)                   // narrower than a bin or two (the lows): read between the bins, so the line is smooth
                {
                    const double p = colHz (c) * kN / sr; const int k = std::clamp ((int) p, 1, kN / 2 - 1); const double f = std::clamp (p - k, 0.0, 1.0);
                    m = mag[(size_t) k] * (1.0 - f) + mag[(size_t) k + 1] * f;
                }
                else for (int k = lo[(size_t) c]; k <= hi[(size_t) c]; ++k) m = std::max (m, mag[(size_t) k]);
                const float db = (float) (20.0 * std::log10 (m / (0.25 * (double) kN) + 1.0e-9)) + tilt[(size_t) c];
                float& s = shown[(size_t) c]; s += (db - s) * (db > s ? 0.226f : 0.047f);
            }
        }
        double sr = 48000.0; int pos = 0, count = 0;
        std::vector<double> win, re, im, mag, cosT, sinT; std::vector<float> ring; std::vector<int> rev;
        std::array<int, kCols> lo {}, hi {}; std::array<float, kCols> tilt {}, shown {};
    };
}
