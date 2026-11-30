#pragma once

// Oversampling for Vessel's Heat: 2x or 4x with polyphase allpass half-band filters (plain C++, no allocation, no latency to report:
// IIR, a little over one sample of group delay at low frequencies, more near the top of the band). Coefficients were designed by
// least squares (tools: see VERSIONS.md "Vessel 1.20.0"):
//   stage A (48 -> 96 kHz): 6 coefficients, pass to 20 kHz (flat to 1e-8 dB), stop from 28 kHz at -86 dB
//   stage B (96 -> 192 kHz): 3 coefficients, pass to 20 kHz, stop from 76 kHz at -94 dB
// H(z) = 0.5 * (A0(z^2) + z^-1 A1(z^2)), A_i = product of (c + z^-2) / (1 + c z^-2); the even coefficients go to A0, the odd to A1.
// The design is for 48 kHz; at other rates the stop band starts at the same fraction of the rate, so 44.1 and 96 kHz also work.

#include <cmath>

namespace vsl
{
    // one first-order allpass section: y[n] = c (x[n] - y[n-1]) + x[n-1]
    struct Allpass1
    {
        double x1 = 0.0, y1 = 0.0;
        inline double process (double x, double c) { const double y = c * (x - y1) + x1; x1 = x; y1 = y; return y; }
        void reset() { x1 = y1 = 0.0; }
    };

    // a half-band filter of N coefficients: interpolate (one in, two out) or decimate (two in, one out)
    template <int N>
    class Halfband
    {
    public:
        explicit Halfband (const double* coefs) : c (coefs) {}
        void reset() { for (auto& s : sec) s.reset(); prevOdd = 0.0; }

        // u at the low rate -> the two samples at twice the rate (even first)
        inline void up (double u, double& even, double& odd)
        {
            double a = u, b = u;
            for (int i = 0; i < N; i += 2) a = sec[i].process (a, c[i]);
            for (int i = 1; i < N; i += 2) b = sec[i].process (b, c[i]);
            even = a; odd = b;
        }
        // two samples at the high rate (the earlier first) -> one at the low rate
        inline double down (double earlier, double later)
        {
            double a = earlier, b = prevOdd;
            for (int i = 0; i < N; i += 2) a = sec[i].process (a, c[i]);
            for (int i = 1; i < N; i += 2) b = sec[i].process (b, c[i]);
            prevOdd = later;
            return 0.5 * (a + b);
        }
    private:
        const double* c;
        Allpass1 sec[N];
        double prevOdd = 0.0;
    };

    inline const double* halfbandA() { static const double a[6] = { 0.0416672158159903, 0.15620261389831225, 0.31843044425530814, 0.5021544144576294, 0.6922050139098543, 0.8909040590535148 }; return a; }
    inline const double* halfbandB() { static const double b[3] = { 0.06279089889501963, 0.26394377639112626, 0.6660431691892674 }; return b; }

    // one channel: K = 2 or 4. `shape` is called once per sample at the high rate.
    template <int K>
    class Oversampler
    {
        static_assert (K == 2 || K == 4, "2x or 4x");
    public:
        Oversampler() : upA (halfbandA()), dnA (halfbandA()), upB (halfbandB()), dnB (halfbandB()) {}
        void reset() { upA.reset(); dnA.reset(); upB.reset(); dnB.reset(); }

        template <class F>
        inline double process (double x, F&& shape)
        {
            double e0, e1;
            upA.up (x, e0, e1);
            if constexpr (K == 2)
            {
                return dnA.down (shape (e0), shape (e1));
            }
            else
            {
                double f0, f1, f2, f3;
                upB.up (e0, f0, f1); upB.up (e1, f2, f3);
                const double g0 = dnB.down (shape (f0), shape (f1)), g1 = dnB.down (shape (f2), shape (f3));
                return dnA.down (g0, g1);
            }
        }
    private:
        Halfband<6> upA, dnA;
        Halfband<3> upB, dnB;
    };
}
