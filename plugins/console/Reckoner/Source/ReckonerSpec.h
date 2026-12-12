#pragma once

// Reckoner's own spectrum for LEARN and the Dynamic (following) nodes (plain C++, no JUCE). The kit's SpecAnalyser (SkSpectrum.h) is made for the
// display: 2048 points whatever the rate (94 Hz a bin at 192 kHz), a +3 dB per octave tilt and a smoothing counted in FFT frames. This one keeps
// the same 192 log columns (25 Hz to 20 kHz, so SpecAnalyser::colHz still names them) but:
//   - the FFT grows with the rate (4096 points up to 48 kHz, 8192 at 96, 16384 at 192): about 12 Hz a bin at every rate;
//   - no tilt: 0 dB is a full-scale sine in every column;
//   - the rise and fall are set in time (about 42 ms up, 220 ms down, what the display has at 48 kHz), so they are the same at every rate.

#include "SkSpectrum.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace rkn
{
    class LearnSpec
    {
    public:
        static constexpr int kCols = sk::SpecAnalyser::kCols;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            n = 4096; while ((double) n < 4096.0 * sr / 48000.0 - 1.0) n <<= 1;
            hop = n / 4;
            win.resize ((size_t) n); for (int i = 0; i < n; ++i) win[(size_t) i] = 0.5 - 0.5 * std::cos (6.283185307179586 * (double) i / (double) n);
            re.assign ((size_t) n, 0.0); im.assign ((size_t) n, 0.0); mag.assign ((size_t) n / 2 + 2, 0.0); ring.assign ((size_t) n, 0.0f);
            cosT.resize ((size_t) n / 2); sinT.resize ((size_t) n / 2);
            for (int i = 0; i < n / 2; ++i) { cosT[(size_t) i] = std::cos (6.283185307179586 * (double) i / (double) n); sinT[(size_t) i] = -std::sin (6.283185307179586 * (double) i / (double) n); }
            rev.resize ((size_t) n); int bits = 0; while ((1 << bits) < n) ++bits;
            for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; }
            for (int c = 0; c < kCols; ++c)
            {
                const int k0 = (int) std::floor (sk::SpecAnalyser::colEdge (c) * n / sr), k1 = (int) std::ceil (sk::SpecAnalyser::colEdge (c + 1) * n / sr);
                lo[(size_t) c] = std::clamp (k0, 1, n / 2 - 1); hi[(size_t) c] = std::clamp (std::max (k1, k0), lo[(size_t) c], n / 2 - 1);
            }
            const double dt = (double) hop / sr;
            kUp = (float) (1.0 - std::exp (-dt / 0.0417)); kDown = (float) (1.0 - std::exp (-dt / 0.222));
            reset();
        }
        void reset() { std::fill (ring.begin(), ring.end(), 0.0f); pos = 0; count = 0; shown.fill (-100.0f); }

        inline void push (double x)
        {
            ring[(size_t) pos] = (float) x; pos = (pos + 1) & (n - 1);
            if (++count >= hop) { count = 0; analyse(); }
        }
        const std::array<float, kCols>& cols() const { return shown; }

    private:
        void analyse()
        {
            for (int i = 0; i < n; ++i) { re[(size_t) rev[(size_t) i]] = (double) ring[(size_t) ((pos + i) & (n - 1))] * win[(size_t) i]; im[(size_t) rev[(size_t) i]] = 0.0; }
            for (int len = 2; len <= n; len <<= 1)
            {
                const int half = len / 2, step = n / len;
                for (int i = 0; i < n; i += len)
                    for (int j = 0; j < half; ++j)
                    {
                        const double wr = cosT[(size_t) (j * step)], wi = sinT[(size_t) (j * step)];
                        const size_t a = (size_t) (i + j), b = (size_t) (i + j + half);
                        const double tr = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr;
                        re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
                    }
            }
            for (int k = 0; k <= n / 2; ++k) mag[(size_t) k] = std::sqrt (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]);
            for (int c = 0; c < kCols; ++c)
            {
                double m = 0.0;
                if (hi[(size_t) c] - lo[(size_t) c] < 2)                   // narrower than a bin or two: read between the bins
                {
                    const double p = sk::SpecAnalyser::colHz (c) * n / sr; const int k = std::clamp ((int) p, 1, n / 2 - 1); const double f = std::clamp (p - k, 0.0, 1.0);
                    m = mag[(size_t) k] * (1.0 - f) + mag[(size_t) k + 1] * f;
                }
                else for (int k = lo[(size_t) c]; k <= hi[(size_t) c]; ++k) m = std::max (m, mag[(size_t) k]);
                const float db = (float) (20.0 * std::log10 (m / (0.25 * (double) n) + 1.0e-9));
                float& s = shown[(size_t) c]; s += (db - s) * (db > s ? kUp : kDown);
            }
        }
        double sr = 48000.0; int n = 4096, hop = 1024, pos = 0, count = 0; float kUp = 0.2f, kDown = 0.05f;
        std::vector<double> win, re, im, mag, cosT, sinT; std::vector<float> ring; std::vector<int> rev;
        std::array<int, kCols> lo {}, hi {}; std::array<float, kCols> shown {};
    };
}
