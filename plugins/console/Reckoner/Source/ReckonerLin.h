#pragma once

// Reckoner's linear-phase EQ (plain C++, no JUCE). The EQ's response (every filter of the chain, the dynamic nodes as they are now) is read as a
// magnitude at the bins of an FFT and applied to the sound frame by frame (sqrt-Hann windows, a frame every quarter of its length, overlap-added), so the
// sound is delayed as a whole and no frequency is delayed more than another. The two channels of a pair share one complex FFT (L real, R imaginary), each with
// its own magnitude (a channel the EQ does not touch gets 1, and so comes out exactly as it went in, only later).
//
//   latency   = frame length - 1 (Linear 2048, Linear HQ 4096 at 44.1 / 48 kHz; both double above 70 kHz and again above 150 kHz)
//   dynamic   nodes act on the sound that comes in now, so they work on audio that is about half the latency old: they arrive early, like a look-ahead.
//   accuracy  the filter is a circular convolution inside each frame: a feature narrower than a few bins (23 Hz at 2048, 12 Hz at 4096) is smeared,
//             so a 20 Hz high-pass or a very narrow bell at the bottom does less than it does in minimum-phase mode.

#include <algorithm>
#include <cmath>
#include <vector>

namespace rkn
{
    class LinEq
    {
    public:
        // 0 = off, 1 = Linear, 2 = Linear HQ
        static int frameFor (int mode, double sr)
        {
            if (mode <= 0) return 0;
            const int base = mode == 1 ? 2048 : 4096;
            return base * (sr >= 150000.0 ? 4 : (sr >= 70000.0 ? 2 : 1));
        }
        static int latencyFor (int mode, double sr) { const int n = frameFor (mode, sr); return n > 0 ? n - 1 : 0; }

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            maxN = frameFor (2, sr);
            const int tab = 2 * maxN;
            cosF.resize ((size_t) tab); sinF.resize ((size_t) tab);
            for (int m = 0; m < tab; ++m) { cosF[(size_t) m] = std::cos (6.283185307179586 * (double) m / (double) tab); sinF[(size_t) m] = std::sin (6.283185307179586 * (double) m / (double) tab); }
            inA.assign ((size_t) maxN, 0.0); inB.assign ((size_t) maxN, 0.0); accA.assign ((size_t) maxN, 0.0); accB.assign ((size_t) maxN, 0.0);
            re.assign ((size_t) maxN, 0.0); im.assign ((size_t) maxN, 0.0);
            sq.assign ((size_t) maxN / 2 + 1, 1.0);
            mode = 0; N = 0; H = 1;
            reset();
        }

        // changes the frame length (clears what is inside, so the sound restarts through the new length)
        void setMode (int m)
        {
            m = std::clamp (m, 0, 2);
            if (m == mode) return;
            mode = m; N = frameFor (m, sr); H = std::max (1, N / 4);
            reset();
        }
        int getMode() const { return mode; }
        bool on() const { return N > 0; }
        int latency() const { return N > 0 ? N - 1 : 0; }
        int size() const { return N; }

        void reset()
        {
            std::fill (inA.begin(), inA.end(), 0.0); std::fill (inB.begin(), inB.end(), 0.0);
            std::fill (accA.begin(), accA.end(), 0.0); std::fill (accB.begin(), accB.end(), 0.0);
            pos = 0; fill = 0;
        }

        // ---- the magnitude (squared) of the two channels, built by the caller when a frame is due
        double* magSqA() { return sq.data(); }
        int bins() const { return N / 2 + 1; }
        void beginMag() { std::fill (sq.begin(), sq.begin() + bins(), 1.0); }
        // multiplies the magnitude by that of a biquad (b0 + b1 z^-1 + b2 z^-2) / (1 + a1 z^-1 + a2 z^-2)
        void addBiquad (double b0, double b1, double b2, double a1, double a2)
        {
            if (b0 == 1.0 && b1 == 0.0 && b2 == 0.0 && a1 == 0.0 && a2 == 0.0) return;
            const int step = 2 * maxN / N;                                  // table index per bin: 2 pi k / N
            for (int k = 0, nb = bins(); k < nb; ++k)
            {
                const int i1 = (k * step) % (2 * maxN), i2 = (2 * k * step) % (2 * maxN);
                const double c1 = cosF[(size_t) i1], s1 = sinF[(size_t) i1], c2 = cosF[(size_t) i2], s2 = sinF[(size_t) i2];
                const double nr = b0 + b1 * c1 + b2 * c2, ni = b1 * s1 + b2 * s2;
                const double dr = 1.0 + a1 * c1 + a2 * c2, di = a1 * s1 + a2 * s2;
                sq[(size_t) k] *= (nr * nr + ni * ni) / std::max (1.0e-18, dr * dr + di * di);
            }
        }

        // ---- the sound
        // true when the sample just pushed completes a frame: build the magnitude, then call frame()
        inline void push (double a, double b)
        {
            inA[(size_t) pos] = a; inB[(size_t) pos] = b;
            ++fill;
        }
        inline bool due() const { return fill >= H; }

        // filterA / filterB: whether the magnitude is applied to the channel (false = it passes with 1)
        void frame (bool filterA, bool filterB)
        {
            fill = 0;
            const int mask = N - 1;
            const int step = maxN / N;                                      // sin (pi i / N) = sinF[i * maxN / N]
            // gather the frame (oldest sample first) with the sqrt-Hann window
            const int start = (pos + 1) & mask;
            for (int n = 0; n < N; ++n)
            {
                const double w = sinF[(size_t) (n * step)];
                const int idx = (start + n) & mask;
                re[(size_t) n] = inA[(size_t) idx] * w; im[(size_t) n] = inB[(size_t) idx] * w;
            }
            transform (false);
            // split the two channels, scale each by its magnitude, join again
            const int half = N / 2;
            for (int k = 0; k <= half; ++k)
            {
                const int k2 = (N - k) & mask;
                const double zr = re[(size_t) k], zi = im[(size_t) k], yr = re[(size_t) k2], yi = im[(size_t) k2];
                double ar = 0.5 * (zr + yr), ai = 0.5 * (zi - yi);          // A = (Z[k] + conj Z[N-k]) / 2
                double br = 0.5 * (zi + yi), bi = -0.5 * (zr - yr);         // B = (Z[k] - conj Z[N-k]) / 2j
                const double m = std::sqrt (sq[(size_t) k]);
                if (filterA) { ar *= m; ai *= m; }
                if (filterB) { br *= m; bi *= m; }
                // Z'[k] = A + jB, Z'[N-k] = conj A + j conj B
                re[(size_t) k] = ar - bi; im[(size_t) k] = ai + br;
                if (k2 != k) { re[(size_t) k2] = ar + bi; im[(size_t) k2] = -ai + br; }
            }
            transform (true);
            // overlap-add: the window again, 1 / N for the inverse, 1 / 2 for the overlap of four sqrt-Hann squares
            const double g = 0.5 / (double) N;
            for (int n = 0; n < N; ++n)
            {
                const double w = sinF[(size_t) (n * step)] * g;
                const int idx = (start + n) & mask;
                accA[(size_t) idx] += re[(size_t) n] * w; accB[(size_t) idx] += im[(size_t) n] * w;
            }
        }

        // the sample that is final now (N - 1 samples old), then the slot is cleared for the time N ahead; call once per sample, after push (and frame if due)
        inline void pull (double& a, double& b)
        {
            const int idx = (pos + 1) & (N - 1);                            // the oldest slot: time (now - (N - 1))
            a = accA[(size_t) idx]; b = accB[(size_t) idx];
            accA[(size_t) idx] = 0.0; accB[(size_t) idx] = 0.0;
            pos = (pos + 1) & (N - 1);
        }

    private:
        // in place, radix 2; inverse = the conjugate trick is not needed: the sign of the twiddle flips
        void transform (bool inverse)
        {
            const int n = N;
            for (int i = 1, j = 0; i < n; ++i)
            {
                int bit = n >> 1;
                for (; j & bit; bit >>= 1) j ^= bit;
                j ^= bit;
                if (i < j) { std::swap (re[(size_t) i], re[(size_t) j]); std::swap (im[(size_t) i], im[(size_t) j]); }
            }
            for (int len = 2; len <= n; len <<= 1)
            {
                const int halfLen = len / 2, tstep = 2 * maxN / len;
                for (int i = 0; i < n; i += len)
                    for (int j = 0; j < halfLen; ++j)
                    {
                        const double wr = cosF[(size_t) (j * tstep)], wi = inverse ? sinF[(size_t) (j * tstep)] : -sinF[(size_t) (j * tstep)];
                        const size_t a = (size_t) (i + j), b = (size_t) (i + j + halfLen);
                        const double xr = re[b] * wr - im[b] * wi, xi = re[b] * wi + im[b] * wr;
                        re[b] = re[a] - xr; im[b] = im[a] - xi; re[a] += xr; im[a] += xi;
                    }
            }
        }

        double sr = 48000.0;
        int maxN = 4096, N = 0, H = 1, mode = 0, pos = 0, fill = 0;
        std::vector<double> cosF, sinF, inA, inB, accA, accB, re, im, sq;
    };
}
