#pragma once

// Opt-in Shepard helpers (plain C++): the maths of an endless rise, shared by
// Penrose (live), Grindstone (Stairs) and Ouroboros (Climb).
//
// A Shepard stack is V voices one octave apart. A single climb phase U (in
// octaves climbed) moves them all up together: voice k sits at
// u = frac((U + k) / V) on the stair, V octaves tall, and its level is a bell
// over u that is zero at both ends. A voice that reaches the top fades out
// as it wraps to the bottom, where it fades back in, so the ear never finds an
// end. Levels are normalised to constant power (the voices are uncorrelated).
//
//   layout()      voices (u, octave offset, amplitude) for a phase
//   phaseOf()     climb phase from accumulated cycles, with Up / Down / Ping
//   LoopRender    offline, circular: renders a looping sound with an exactly
//                 periodic Shepard climb (Ouroboros). Steps in hops, no allocation
//                 after begin().
//   Svf           a state-variable band-pass, for the sweeping filter version
//
// Nothing here changes any existing plugin; it is only used where named.

#include "SkDsp.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace sk
{
namespace shep
{
    constexpr int kMaxVoices = 8;

    // bell exponent: narrow 0..1 -> 1..4 (higher = fewer octaves audible at once)
    inline double bellPower (double narrow) { return 1.0 + 3.0 * clampd (narrow, 0.0, 1.0); }

    struct Voice { double u = 0.0, oct = 0.0, amp = 0.0; };

    // U = climb phase in octaves. oct is the voice's pitch offset in octaves from the centre
    inline void layout (double U, int V, double narrow, double centreOct, Voice* out)
    {
        V = std::max (2, std::min (kMaxVoices, V));
        const double p = bellPower (narrow);
        double norm = 0.0;
        for (int k = 0; k < V; ++k)
        {
            const double u = frac ((U + (double) k) / (double) V);
            const double w = std::pow (hann01 (u), p);
            out[k].u = u; out[k].oct = (u - 0.5) * V + centreOct; out[k].amp = w;
            norm += w * w;
        }
        const double g = norm > 1.0e-12 ? 1.0 / std::sqrt (norm) : 0.0;
        for (int k = 0; k < V; ++k) out[k].amp *= g;
    }

    // acc = octaves climbed so far. dir: 0 up, 1 down, 2 ping-pong (up 'span' octaves, then down, and so on)
    inline double phaseOf (double acc, int dir, double span = 4.0)
    {
        if (dir == 0) return acc;
        if (dir == 1) return -acc;
        const double x = frac (acc / (2.0 * span));
        return span * (1.0 - std::abs (2.0 * x - 1.0));
    }

    //==========================================================================
    // Offline circular render of a Shepard climb over a looping sound.
    // 'cycles' is whole octaves climbed per loop (negative = falling), so the
    // end of the render runs straight into its start (the set of voices a loop
    // later is the same set, only renamed). Grains are Hann windows a
    // quarter-window apart (they add to 2), read circularly from the source at
    // the voice's own, gliding, ratio, each centred on where the playhead is.
    class LoopRender
    {
    public:
        struct Spec { int cycles = 1; int reach = 6; double narrow = 0.35, grainMs = 90.0, centreSt = 0.0; };

        void begin (const float* source, int length, double sampleRate, const Spec& s, float* output)
        {
            src = source; n = std::max (16, length); out = output; sp = s;
            V = std::max (2, std::min (kMaxVoices, sp.reach));
            std::fill (out, out + n, 0.0f);
            const double hop0 = std::max (64.0, sampleRate * sp.grainMs * 0.001 * 0.25);
            M = std::max (4, (int) std::lround ((double) n / hop0));
            hop = (double) n / (double) M;
            Wg = std::max (32, (int) std::lround (hop * 4.0));
            centre = sp.centreSt / 12.0;
            const double p = bellPower (sp.narrow);
            for (int i = 0; i <= kTab + 1; ++i) wt[(size_t) i] = std::pow (hann01 (std::min (1.0, (double) i / (double) kTab)), p);
            for (int i = 0; i <= kTab + 1; ++i)
            {
                const double psi = std::min (1.0, (double) i / (double) kTab);
                double nrm = 0.0;
                for (int k = 0; k < V; ++k)
                {
                    const double w = std::pow (hann01 (frac ((psi + k) / (double) V)), p);
                    nrm += w * w;
                }
                gt[(size_t) i] = nrm > 1.0e-12 ? 1.0 / std::sqrt (nrm) : 0.0;
            }
            double e = 0.0;
            for (int i = 0; i < n; ++i) e += (double) src[i] * src[i];
            srcRms = std::sqrt (e / n);
            m = 0; finished = false;
        }

        // renders up to maxHops hops; true when the whole loop is done
        bool step (int maxHops)
        {
            for (; maxHops > 0 && m < M; --maxHops, ++m) renderHop (m);
            if (m >= M && ! finished) finish();
            return m >= M;
        }

        float progress() const { return M > 0 ? (float) m / (float) M : 1.0f; }
        long long workPerHop() const { return (long long) V * Wg * 10; }   // about, in multiply-adds

    private:
        static constexpr int kTab = 2048;

        inline double tab (const std::array<double, kTab + 2>& t, double x) const
        {
            const double f = x * kTab;
            const int i = std::min (kTab, (int) f);
            const double a = f - i;
            return t[(size_t) i] + a * (t[(size_t) i + 1] - t[(size_t) i]);
        }

        inline double readCirc (double p) const
        {
            const double fl = std::floor (p);
            const double f = p - fl;
            int i = (int) (((long long) fl % n + n) % n);
            const int i0 = i - 1 < 0 ? i - 1 + n : i - 1;
            const int i2 = i + 1 >= n ? i + 1 - n : i + 1;
            const int i3 = i + 2 >= n ? i + 2 - n : i + 2;
            const double y0 = src[i0], y1 = src[i], y2 = src[i2], y3 = src[i3];
            return y1 + 0.5 * f * (y2 - y0 + f * (2.0 * y0 - 5.0 * y1 + 4.0 * y2 - y3 + f * (3.0 * (y1 - y2) + y3 - y0)));
        }

        void renderHop (int mi)
        {
            const double s0 = mi * hop;
            const long long base = (long long) std::floor (s0 + 0.5);
            const double slope = (double) sp.cycles / (double) n;           // octaves climbed per sample
            const double stepR = std::exp2 (slope);                          // the ratio's change per sample
            for (int k = 0; k < V; ++k)
            {
                const double U0 = (double) sp.cycles * (s0 / (double) n) + (double) k;
                const double uc = frac ((U0 + slope * 0.5 * Wg) / V);
                const double rc = std::exp2 ((uc - 0.5) * V + centre);
                double pos = s0 + 0.5 * Wg - rc * 0.5 * Wg;
                double U = U0, u = frac (U / V);
                double r = std::exp2 ((u - 0.5) * V + centre);
                for (int j = 0; j < Wg; ++j)
                {
                    const double amp = tab (wt, u) * tab (gt, frac (U));
                    if (amp > 1.0e-5)
                    {
                        const double gw = hann01 (((double) j + 0.5) / (double) Wg);
                        long long oi = (base + j) % n;
                        out[oi] += (float) (readCirc (pos) * gw * amp * 0.5);
                    }
                    pos += r;
                    U += slope;
                    const double un = frac (U / V);
                    if (std::abs (un - u) > 0.5) r = std::exp2 ((un - 0.5) * V + centre);
                    else r *= stepR;
                    u = un;
                }
            }
        }

        // match the loudness of the source
        void finish()
        {
            finished = true;
            double e = 0.0;
            for (int i = 0; i < n; ++i) e += (double) out[i] * out[i];
            const double rms = std::sqrt (e / n);
            const double g = rms > 1.0e-9 ? std::max (0.25, std::min (4.0, srcRms / rms)) : 1.0;
            for (int i = 0; i < n; ++i) out[i] = (float) (out[i] * g);
        }

        const float* src = nullptr;
        float* out = nullptr;
        int n = 16, V = 6, M = 4, m = 0, Wg = 64;
        double hop = 16.0, centre = 0.0, srcRms = 0.0;
        bool finished = true;
        Spec sp;
        std::array<double, kTab + 2> wt {}, gt {};
    };

    //==========================================================================
    // Trapezoidal state-variable filter, band-pass with a peak gain of 1.
    // g = tan(pi f / sr), k = 1 / Q. Stable while f and Q move.
    struct Svf
    {
        double ic1 = 0.0, ic2 = 0.0;
        void reset() { ic1 = ic2 = 0.0; }
        static inline double gOf (double f, double sr) { return std::tan (pi * clampd (f, 15.0, sr * 0.45) / sr); }
        inline double bp (double x, double g, double k)
        {
            const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const double v3 = x - ic2;
            const double v1 = a1 * ic1 + a2 * v3;
            const double v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0 * v1 - ic1;
            ic2 = 2.0 * v2 - ic2;
            return k * v1;
        }
    };
}
}
