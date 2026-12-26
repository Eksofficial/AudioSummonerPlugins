#pragma once

// Cabal, Idol: two plain oscillators with a continuous shape (sine, triangle, saw, square), sub, coloured noise, hard sync, ring and FM.
// The top of this file (namespace cnc::osc) holds what Idol, Codex, Flame and Witness share. Plain C++, no JUCE.
//
// How Idol stays clean: every jump and every corner of the wave is placed between samples and replaced by a 32-point windowed-sinc step or ramp
// (pass band 20 kHz, nothing left above 38 kHz at 48 kHz x 2), so ring and FM get band-limited input too. Runs at 2x or 4x and comes down through a
// 63-tap half-band filter. A new shape or width is taken when the wave starts its next cycle, inside that same corrected jump, so it cannot click.
//
// Options: 0 sync (osc 1 restarts osc 2), 1 ring (osc 1 becomes osc 1 x osc 2), 2 FM 2 to 1 % (100 % = 4 radians), 3 start phase % of a cycle,
// 4 body: 0 these oscillators, 1 and up a machine of Springald's or Deadfall's (SpiritIdolBody.h), which uses none of options 0 to 3. Taken at the note's first block.
// 5 wavefold % on the two oscillators' mix (not on a machine's).

#include "CabalSimd.h"
#include "CabalSpirit.h"
#include "SpiritIdolBody.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <memory>

namespace cnc
{
    namespace osc
    {
        constexpr double kPi = 3.14159265358979323846;
        constexpr float kFmCycles = 8.0f / 6.28318530718f;     // tie FM: 1.0 = an index of 8 radians, here in cycles
        constexpr int kMaxOs = 8;

        inline float clampf (float x, float lo, float hi) { return x > lo ? (x < hi ? x : hi) : lo; }     // a NaN becomes lo
        inline float flush (float x) { return x > -1.0e-15f && x < 1.0e-15f ? 0.0f : x; }
        inline float smooth01 (float t) { t = clampf (t, 0, 1); return t * t * (3 - 2 * t); }

        // sin (2 pi x), error under 1e-6, for |x| up to about 1e6
        inline float sin1 (float x)
        {
            x -= (float) (int) x; x += x < 0 ? 1.0f : 0.0f;                     // 0..1
            const float a = x < 0.5f ? x : x - 0.5f;                            // half a turn, then the sign
            const float z = a < 0.25f ? a : 0.5f - a, y = z * 6.28318530718f, q = y * y;
            const float s = y * (1 + q * (-1.6666667e-1f + q * (8.3333333e-3f + q * (-1.9841270e-4f + q * (2.7557319e-6f - q * 2.5052108e-8f)))));
            return x < 0.5f ? s : -s;
        }
        inline float exp2f_ (float x)                                           // 2^x, error about 2e-7 relative; x clamped to +-40
        {
            x = clampf (x, -40.0f, 40.0f); int i = (int) x; if ((float) i > x) --i;
            const float f = (x - (float) i) * 0.69314718056f;
            const float m = 1 + f * (1 + f * (0.5f + f * (1.6666667e-1f + f * (4.1666667e-2f + f * (8.3333333e-3f + f * (1.3888889e-3f + f * 1.984127e-4f))))));
            std::int32_t b = (i + 127) << 23; float e; std::memcpy (&e, &b, 4); return m * e;
        }

        struct Rng
        {
            std::uint32_t s = 1;
            void seed (std::uint32_t x) { x += 0x9e3779b9u; x = (x ^ (x >> 16)) * 0x85ebca6bu; x = (x ^ (x >> 13)) * 0xc2b2ae35u; s = (x ^ (x >> 16)) | 1u; }
            std::uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
            float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }        // 0..1
            float bi() { return uni() * 2 - 1; }
        };

        // A slow random line between -1 and 1, never outside it. step() once per block.
        struct Wander
        {
            float a = 0, b = 0, t = 0;
            void start (Rng& r) { a = r.bi(); b = r.bi(); t = r.uni(); }
            float step (Rng& r, float cyclesPerBlock) { t += cyclesPerBlock; if (t >= 1) { t -= (float) (int) t; a = b; b = r.bi(); } return a + (b - a) * smooth01 (t); }
        };

        // ---- FFT: Stockham radix 4, split arrays, n a power of two up to 8192. Work arrays belong to the caller (stack).
        struct Twiddle
        {
            static constexpr int N = 16384;
            std::vector<float> c, s;
            Twiddle() : c (N), s (N) { for (int i = 0; i < N; ++i) { c[(size_t) i] = (float) std::cos (2 * kPi * i / N); s[(size_t) i] = (float) std::sin (2 * kPi * i / N); } }
        };
        inline const Twiddle& twiddle() { static const Twiddle t; return t; }

        // forward (e^-i). For the inverse, hand re and im over swapped. The result is in re, im.
        inline void fft (float* re, float* im, float* tr, float* ti, int n)
        {
            const auto& tw = twiddle(); const float* C = tw.c.data(); const float* S = tw.s.data();
            float *xr = re, *xi = im, *yr = tr, *yi = ti; int s = 1, m4 = n;
            for (; m4 >= 4; m4 >>= 2, s <<= 2)
            {
                const int m = m4 >> 2, k = Twiddle::N / m4;
                for (int p = 0; p < m; ++p)
                {
                    const float c1 = C[p * k], s1 = -S[p * k], c2 = C[2 * p * k], s2 = -S[2 * p * k], c3 = C[3 * p * k], s3 = -S[3 * p * k];
                    const float *ar = xr + s * p, *ai = xi + s * p, *br = ar + s * m, *bi = ai + s * m, *cr = br + s * m, *ci = bi + s * m, *dr = cr + s * m, *di = ci + s * m;
                    float *y0r = yr + s * 4 * p, *y0i = yi + s * 4 * p, *y1r = y0r + s, *y1i = y0i + s, *y2r = y1r + s, *y2i = y1i + s, *y3r = y2r + s, *y3i = y2i + s;
                    for (int q = 0; q < s; ++q)
                    {
                        const float apr = ar[q] + cr[q], api = ai[q] + ci[q], amr = ar[q] - cr[q], ami = ai[q] - ci[q];
                        const float bpr = br[q] + dr[q], bpi = bi[q] + di[q], jr = -(bi[q] - di[q]), ji = br[q] - dr[q];
                        y0r[q] = apr + bpr; y0i[q] = api + bpi;
                        const float ur = amr - jr, ui = ami - ji, vr = apr - bpr, vi = api - bpi, wr = amr + jr, wi = ami + ji;
                        y1r[q] = ur * c1 - ui * s1; y1i[q] = ur * s1 + ui * c1;
                        y2r[q] = vr * c2 - vi * s2; y2i[q] = vr * s2 + vi * c2;
                        y3r[q] = wr * c3 - wi * s3; y3i[q] = wr * s3 + wi * c3;
                    }
                }
                std::swap (xr, yr); std::swap (xi, yi);
            }
            if (m4 == 2)
            {
                for (int q = 0; q < s; ++q) { const float ar = xr[q], ai = xi[q], br = xr[q + s], bi = xi[q + s]; yr[q] = ar + br; yi[q] = ai + bi; yr[q + s] = ar - br; yi[q + s] = ai - bi; }
                std::swap (xr, yr); std::swap (xi, yi);
            }
            if (xr != re) { std::memcpy (re, xr, sizeof (float) * (size_t) n); std::memcpy (im, xi, sizeof (float) * (size_t) n); }
        }

        // Partials to one cycle: x[i] = sum over h of A cos (2 pi h i / n) + B sin (..), h = 1..H < n/2. n <= 2 HALF; the work arrays (16 HALF bytes) are on the stack.
        template <int HALF = 4096> inline void toWave (const float* A, const float* B, int H, float* x, int n)
        {
            const int m = n / 2, k0 = Twiddle::N / n; const auto& tw = twiddle();
            float zr[HALF], zi[HALF], tr[HALF], ti[HALF];
            H = std::min (H, m - 1);
            auto X = [&] (int h, float& r, float& i) { if (h >= 1 && h <= H) { r = 0.5f * A[h]; i = -0.5f * B[h]; } else r = i = 0; };
            for (int k = 0; k < m; ++k)
            {
                if (k > H && m - k > H) { zr[k] = zi[k] = 0; continue; }
                float ar, ai, br, bi; X (k, ar, ai); X (k == 0 ? 0 : m - k, br, bi); bi = -bi;
                const float sr = ar + br, si = ai + bi, dr = ar - br, di = ai - bi, c = tw.c[(size_t) (k * k0)], s = tw.s[(size_t) (k * k0)];
                zr[k] = sr - (dr * s + di * c); zi[k] = si + (dr * c - di * s);           // + i e^(i w) (difference)
            }
            fft (zi, zr, ti, tr, m);
            for (int i = 0; i < m; ++i) { x[2 * i] = zr[i]; x[2 * i + 1] = zi[i]; }
        }
        // One cycle to partials 1..H (A[0] and B[0] get the mean and 0).
        template <int HALF = 4096> inline void toPartials (const float* x, int n, float* A, float* B, int H)
        {
            const int m = n / 2, k0 = Twiddle::N / n; const auto& tw = twiddle();
            float zr[HALF], zi[HALF], tr[HALF], ti[HALF];
            for (int i = 0; i < m; ++i) { zr[i] = x[2 * i]; zi[i] = x[2 * i + 1]; }
            fft (zr, zi, tr, ti, m);
            const float g = 2.0f / (float) n; A[0] = (zr[0] + zi[0]) / (float) n; B[0] = 0;
            for (int h = 1; h <= H; ++h)
            {
                if (h >= m) { A[h] = B[h] = 0; continue; }
                const float ar = zr[h], ai = zi[h], br = zr[m - h], bi = -zi[m - h];
                const float er = 0.5f * (ar + br), ei = 0.5f * (ai + bi), dr = 0.5f * (ar - br), di = 0.5f * (ai - bi);    // odd part = (d) / i
                const float orr = di, oi = -dr, c = tw.c[(size_t) (h * k0)], s = tw.s[(size_t) (h * k0)];
                A[h] = g * (er + orr * c + oi * s); B[h] = -g * (ei + oi * c - orr * s);
            }
        }

        // ---- half-band filters, 2 to 1: 63 taps for the last step (pass 0.208, stop 0.292 of the input rate, 85 dB), 23 for those before it
        template <int PAIRS> struct HalfTaps
        {
            float c[PAIRS];
            explicit HalfTaps (double beta)
            {
                auto i0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
                const double half = 2 * PAIRS; double sum = 0;
                for (int j = 0; j < PAIRS; ++j) { const double x = 2 * j + 1, r = x / half; const double w = i0 (beta * std::sqrt (1 - r * r)) / i0 (beta); c[j] = (float) (std::sin (kPi * x / 2) / (kPi * x) * w); sum += 2 * c[j]; }
                for (auto& v : c) v = (float) (v * 0.5 / sum);
            }
        };
        inline const HalfTaps<16>& tapsLast() { static const HalfTaps<16> t (8.6); return t; }
        inline const HalfTaps<6>& tapsFirst() { static const HalfTaps<6> t (8.6); return t; }

        template <int PAIRS> struct HalfDown
        {
            static constexpr int T = 4 * PAIRS - 1, H = T - 1, C = 2 * PAIRS - 1;
            float h[H] {};
            void reset() { std::memset (h, 0, sizeof h); }
            void run (const HalfTaps<PAIRS>& t, const float* in, float* out, int nOut)          // in: 2 nOut samples; out may be in
            {
                float b[H + 2 * kBlock * kMaxOs]; std::memcpy (b, h, sizeof h); std::memcpy (b + H, in, sizeof (float) * (size_t) (2 * nOut));
                float ev[kBlock * kMaxOs / 2], od[2 * PAIRS + kBlock * kMaxOs / 2]; const int nOd = nOut + 2 * PAIRS - 1;
                for (int i = 0; i < nOut; ++i) ev[i] = 0.5f * b[2 * i + 1 + C];
                for (int i = 0; i < nOd; ++i) od[i] = b[2 * i + 1];                             // the taps an odd distance from the centre
                for (int j = 0; j < PAIRS; ++j) { const float c = t.c[j]; const float* p = od + PAIRS - 1 - j; const float* q = od + PAIRS + j; int i = 0; for (const auto cc = spec::V4::all (c); i + 4 <= nOut; i += 4) (spec::V4::at (ev + i) + cc * (spec::V4::at (p + i) + spec::V4::at (q + i))).to (ev + i); for (; i < nOut; ++i) ev[i] += c * (p[i] + q[i]); }
                std::memcpy (h, b + 2 * nOut, sizeof h);
                for (int i = 0; i < nOut; ++i) out[i] = flush (ev[i]);
            }
        };
        struct Down                                                                             // os = 2, 4 or 8 to 1
        {
            HalfDown<16> last; HalfDown<6> mid[2];
            void reset() { last.reset(); mid[0].reset(); mid[1].reset(); }
            void run (float* x, float* out, int n, int os)                                      // x: n * os samples, overwritten
            {
                if (os >= 8) mid[1].run (tapsFirst(), x, x, n * 4);
                if (os >= 4) mid[0].run (tapsFirst(), x, x, n * 2);
                last.run (tapsLast(), x, out, n);
            }
            static double delay (int os) { return 15.0 + (os >= 4 ? 2.5 : 0) + (os >= 8 ? 1.25 : 0); }      // samples at the output rate (centre of the taps)
        };

        // Tie FM to the higher rate: a 24-point windowed sinc, twelve samples late (images 85 dB down up to 18 kHz). A wild input is held to +-4 (an index of 32).
        struct UpTaps
        {
            float c[kMaxOs][24];                                                                // row j: j eighths of a sample on
            UpTaps()
            {
                auto i0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
                for (int j = 0; j < kMaxOs; ++j) { double sum = 0, w[24]; for (int k = 0; k < 24; ++k) { const double x = k - 11 - j / 8.0, r = x / 12; w[k] = (std::fabs (x) < 1e-9 ? 1 : std::sin (kPi * x) / (kPi * x)) * i0 (8.4 * std::sqrt (std::max (0.0, 1 - r * r))); sum += w[k]; } for (int k = 0; k < 24; ++k) c[j][k] = (float) (w[k] / sum); }
            }
        };
        inline const UpTaps& upTaps() { static const UpTaps t; return t; }
        struct UpFm
        {
            float h[23] {};
            void reset() { std::memset (h, 0, sizeof h); }
            void run (const float* in, float* out, int n, int os)
            {
                float b[kBlock + 23], t[kBlock]; std::memcpy (b, h, sizeof h); for (int i = 0; i < n; ++i) b[i + 23] = clampf (in[i], -4.0f, 4.0f); const auto& tp = upTaps();
                for (int j = 0; j < os; ++j)
                {
                    if (j == 0) { for (int i = 0; i < n; ++i) out[i * os] = b[i + 11]; continue; }
                    std::memset (t, 0, sizeof t); const float* c = tp.c[j * (kMaxOs / os)]; for (int k = 0; k < 24; ++k) { const float g = c[k]; int i = 0; for (const auto gg = spec::V4::all (g); i + 4 <= n; i += 4) (spec::V4::at (t + i) + gg * spec::V4::at (b + i + k)).to (t + i); for (; i < n; ++i) t[i] += g * b[i + k]; }
                    for (int i = 0; i < n; ++i) out[i * os + j] = t[i];
                }
                std::memcpy (h, b + n, sizeof h);
            }
        };

        // Phase modulation with index b puts lines at n times the modulator either side; this is the largest b that keeps line n under -70 dB.
        inline float indexRoom (float n) { if (! (n > 2)) return 0; const float c = std::cbrt (n); return std::max (0.0f, n - (1.25f + 0.6f * std::log (n)) * c); }

        // Reads how deep and how fast a tie's FM moves, and holds its depth to what the higher rate can carry without folding back into the band.
        struct FmGuard
        {
            static constexpr float kSkew = 0.07f; float amp = 0, slope = 0, old = 0, gain = 1;
            void reset() { amp = slope = old = 0; gain = 1; }
            void read (const float* fm, int n) { float a = 0, s = 0; if (fm) for (int i = 0; i < n; ++i) { const float v = clampf (fm[i], -4, 4); a = std::max (a, std::fabs (v)); s = std::max (s, std::fabs (v - old)); old = v; } else old = 0; amp = std::max (a, amp * 0.997f); slope = std::max (s, slope * 0.997f); if (amp < 1.0e-6f) amp = slope = 0; }
            float index() const { return amp * kFmCycles * 6.2831853f; }                                    // radians, before the limit
            float speed() const { return amp > 0 ? std::max (1.0e-5f, std::asin (std::min (1.0f, slope / (2 * amp))) * 0.318309886f) : 0.0f; }    // cycles per sample
            // top: the highest partial of the carrier that has to stay clean, cycles per sample; scales up[] in place
            // steep (Idol): how much faster than its phase the wave's quickest smooth stretch turns. With it the limit keeps a margin, and a fast FM is held to what the
            // bends of Idol's Path can follow: 3 radians at a 13th of the higher rate, falling with its cube to 1.
            // skew: how lopsided a sine or triangle is; its corners then bend in ways the step kernels do not cover, so the peak speed is held down too.
            void hold (float* up, int n, int os, float top, float steep = 0, float skew = 0)
            {
                float g = 1; const float b = index(); if (b > 0.01f) g = std::min (1.0f, indexRoom (((float) os - 0.46f - top) / speed()) / b);
                if (steep > 0 && b > 0.01f) { const float q = speed() * 13.1f / (float) os; g = std::min (1.0f, std::min (0.8f * indexRoom (((float) os - 0.46f - top) / speed()) / steep, std::max (1.0f, 3.0f / (q * q * q))) / b); if (skew > 0.01f) g = std::min (g, kSkew * (float) os / (speed() * skew * b)); }
                if (g > gain) g = g < gain * 1.03f ? gain : gain + (g - gain) * 0.01f;                     // down at once, up slowly, and not at all for a small change: a trembling limit would itself be heard
                if (g < 1 || gain < 1) { const float d = (g - gain) / (float) n; for (int i = 0; i < n; ++i) up[i] *= gain + d * (float) (i + 1); } gain = g;
            }
        };

        // The last 2048 samples of the output, and their spectrum for the window and for the Vocode fallback.
        struct Tap
        {
            static constexpr int N = 2048;
            std::array<float, N> r {}; int w = 0; double sr = 48000;
            mutable std::array<float, kBands> cache {}; mutable int age = 1 << 20;
            void reset() { r.fill (0); w = 0; cache.fill (0); age = 1 << 20; }
            void write (const float* x, int n) { for (int i = 0; i < n; ++i) { r[(size_t) w] = x[i]; w = (w + 1) & (N - 1); } age = std::min (age + n, 1 << 20); }
            void power (float* p) const                                                         // p[0..1023]: power of each bin; a sine of level 1 sums to 0.5
            {
                float x[N], A[N / 2], B[N / 2]; const auto& tw = twiddle(); const int k = Twiddle::N / N;
                for (int i = 0; i < N; ++i) x[i] = r[(size_t) ((w + i) & (N - 1))] * (1.0f - tw.c[(size_t) (i * k)]);
                toPartials<N / 2> (x, N, A, B, N / 2 - 1); p[0] = 0;
                for (int h = 1; h < N / 2; ++h) p[h] = 0.5f * (A[h] * A[h] + B[h] * B[h]) * (1.0f / 1.5f);
            }
            void bands (float out[kBands]) const                                                // RMS level per band; worked out again every 512 samples
            {
                if (age >= 512)
                {
                    age = 0; float p[N / 2]; power (p); const float hz = (float) sr / N; const float step = std::pow (150.0f, 1.0f / kBands); float lo = 80.0f;
                    for (int b = 0; b < kBands; ++b, lo *= step)
                    {
                        const float a = lo / hz, e = lo * step / hz; float s = 0;
                        for (int h = (int) (a + 0.5f); h <= (int) (e + 0.5f) && h < N / 2; ++h) s += p[h] * clampf (std::min ((float) h + 0.5f, e) - std::max ((float) h - 0.5f, a), 0, 1);
                        cache[(size_t) b] = std::sqrt (s);
                    }
                }
                for (int b = 0; b < kBands; ++b) out[b] = cache[(size_t) b];
            }
            void spectrum (float* out, int n) const                                             // 20 Hz to 20 kHz, log spaced; -80..0 dB as 0..1
            {
                float p[N / 2]; power (p); const float hz = (float) sr / N, step = std::pow (1000.0f, 1.0f / (float) n); float lo = 20.0f;
                for (int i = 0; i < n; ++i, lo *= step)
                {
                    const int a = std::max (1, (int) (lo / hz + 0.5f)), e = std::max (a, (int) (lo * step / hz)); float m = 0;
                    for (int h = a; h <= e && h < N / 2; ++h) m = std::max (m, 3.0f * p[h]);
                    out[i] = clampf (1.0f + 10.0f * std::log10 (m + 1.0e-12f) / 80.0f, 0, 1);
                }
            }
        };

        // What the outside does to a sounding voice: the accent of a Strike, a choke (shut in 8 ms, open again after 70 ms, unless it stays), the end of the note, and the check for silence.
        // These engines keep sounding after release(), because the layer's own amp envelope closes them; as a safety net they fade 60 s later.
        struct Life
        {
            double sr = 48000; float accent = 0, rise = 0, accentMul = 0.999f, shut = 1; int shutFor = 0; bool closing = false, forGood = false;
            bool released = false; double since = 0; int quiet = 0; float peak = 0, dcX = 0, dcY = 0, dcA = 0.999f;
            void prepare (double s) { sr = s; accentMul = (float) std::exp (-1.0 / (0.09 * s)); dcA = (float) std::exp (-2 * kPi * 4.0 / s); }
            void start() { accent = rise = 0; shut = 1; shutFor = 0; closing = forGood = false; released = false; since = 0; quiet = 0; peak = dcX = dcY = 0; }
            void strike (float vel) { accent = std::max (accent, 0.8f * clampf (vel, 0, 1)); shutFor = 0; closing = forGood = false; }
            void choke (bool stay) { closing = true; forGood = stay; shutFor = (int) (0.07 * sr); }
            void gains (float* g, int n, int strikeAt, float strikeVel)                         // multiplies g by accent, choke and the safety fade
            {
                const float down = (float) (1.0 / (0.008 * sr)), up = (float) (1.0 / (0.15 * sr)), soft = (float) (1.0 / (0.0007 * sr)); if (released) since += n / sr;
                const float tail = since > 60 ? clampf ((float) (1 - (since - 60) / 2), 0, 1) : 1.0f;
                for (int i = 0; i < n; ++i)
                {
                    if (i == strikeAt) strike (strikeVel);
                    if (closing) { shut -= down; if (shut <= 0) { shut = 0; if (! forGood && ! released && --shutFor <= 0) closing = false; } } else if (shut < 1) shut = std::min (1.0f, shut + up);
                    rise += (accent - rise) * soft; if (rise < 1.0e-5f) rise = 0;
                    g[i] *= tail * (1 + rise) * shut * shut; accent *= accentMul; if (accent < 1.0e-4f) accent = 0;
                }
            }
            void meter (float p, int n) { peak = std::max (p, peak * 0.93f); if (peak < 1.0e-9f) peak = 0; quiet = p < 3.2e-5f ? std::min (quiet + n, 1 << 28) : 0; }
            void run (float* x, int n, int strikeAt, float strikeVel)                           // mono, in place: removes DC, then the gains
            {
                float g[kBlock], p = 0; for (int i = 0; i < n; ++i) g[i] = 1; gains (g, n, strikeAt, strikeVel);
                for (int i = 0; i < n; ++i) { dcY = flush (dcA * (dcY + x[i] - dcX)); dcX = x[i]; x[i] = clampf (dcY * g[i], -4.0f, 4.0f); p = std::max (p, std::fabs (x[i])); }
                meter (p, n);
            }
            bool still() const { return quiet > (int) (0.05 * sr); }
        };

        // ---- band-limited step, ramp and parabola, as the difference from the plain ones. Row u: the event lies u samples before the newest sample.
        struct Blep
        {
            static constexpr int W = 32, S = 128;
            float step[S + 1][W], ramp[S + 1][W], bend[S + 1][W];
            Blep()
            {
                constexpr int R = S * 8, L = W * R; std::vector<double> h ((size_t) L + 1), I ((size_t) L + 1), J ((size_t) L + 1), K ((size_t) L + 1);
                auto i0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
                const double fc = 0.302; double sum = 0;
                for (int i = 0; i <= L; ++i) { const double x = (double) (i - L / 2) / R, r = x / (W / 2); h[(size_t) i] = (x == 0 ? 2 * fc : std::sin (2 * kPi * fc * x) / (kPi * x)) * i0 (9.0 * std::sqrt (std::max (0.0, 1 - r * r))); }
                I[0] = 0; for (int i = 1; i <= L; ++i) I[(size_t) i] = I[(size_t) i - 1] + 0.5 * (h[(size_t) i] + h[(size_t) i - 1]); sum = I[(size_t) L]; for (auto& v : I) v /= sum;
                J[0] = 0; for (int i = 1; i <= L; ++i) { const double a = I[(size_t) i - 1] - (i - 1 >= L / 2 ? 1 : 0), b = I[(size_t) i] - (i > L / 2 ? 1 : 0); J[(size_t) i] = J[(size_t) i - 1] + 0.5 * (a + b) / R; }
                K[0] = 0; for (int i = 1; i <= L; ++i) K[(size_t) i] = K[(size_t) i - 1] + 0.5 * (J[(size_t) i] + J[(size_t) i - 1]) / R;
                { const double end = K[(size_t) L]; for (int i = 0; i <= L; ++i) K[(size_t) i] -= end * I[(size_t) i]; }                      // ends at exactly nothing
                for (int u = 0; u <= S; ++u) for (int k = 0; k < W; ++k)
                {
                    const int i = std::min (L, k * R + u * 8);
                    step[u][k] = (float) (I[(size_t) i] - (k >= W / 2 ? 1 : 0)); ramp[u][k] = (float) J[(size_t) i]; bend[u][k] = (float) K[(size_t) i];
                }
            }
            void add (float* out, float u, float jump, float slope, float curve = 0) const       // jumps of the value, of its slope per sample, and of its curvature per sample squared
            {
                u = clampf (u, 0, 1) * S; int i = (int) u; if (i >= S) i = S - 1; const float f = u - (float) i, g = 1 - f;
                if (jump != 0) { const float *a = step[i], *b = step[i + 1]; const float ja = jump * g, jb = jump * f; for (int k = 0; k < W; ++k) out[k] += ja * a[k] + jb * b[k]; }
                if (slope != 0) { const float *a = ramp[i], *b = ramp[i + 1]; const float sa = slope * g, sb = slope * f; for (int k = 0; k < W; ++k) out[k] += sa * a[k] + sb * b[k]; }
                if (curve != 0) { const float *a = bend[i], *b = bend[i + 1]; const float ca = curve * g, cb = curve * f; for (int k = 0; k < W; ++k) out[k] += ca * a[k] + cb * b[k]; }
            }
        };
        inline const Blep& blep() { static const Blep b; return b; }

        inline float fadeHigh (float hz, double sr) { return clampf (1.0f - (hz - 0.40f * (float) sr) / (0.06f * (float) sr), 0, 1); }     // a partial about to pass the top of the band
    }

    // ------------------------------------------------------------------------------------------------------------------ Idol
    // Every plain value that belongs to one note. start() replaces it whole, so a used object cannot differ from a fresh one.
    struct IdolNote { int fading = 0; bool first = true, fmSeen = false, lastSync = false; float startPhase = 0, phaseRandom = 0, pendVel = -1, pk[7] {}, brown = 0, lastWhite = 0;
        int body = -1; float gainNow = -1; body::SpringaldVoice* sp = nullptr; body::DeadfallVoice* df = nullptr; };

    class SpiritIdol : public Spirit, private IdolNote
    {
    public:
        void prepare (double sampleRate, int oversample) override
        {
            sr = sampleRate > 1000 ? sampleRate : 48000; os = oversample >= 4 ? 4 : 2; table = &osc::blep(); osc::tapsLast(); osc::tapsFirst(); osc::twiddle(); osc::upTaps();
            life.prepare (sr); tap.sr = sr; fadeLen = std::max (8, (int) (0.0025 * sr));
            brownA = (float) std::exp (-2 * osc::kPi * 40.0 / sr);
            if (springald) springald->prepare (sr);
            if (dead) dead->prepare (sr);
            start ({}, nullptr, 1);
        }
        // Off the audio thread: makes the machines a sound asks for (body::needs). Once made they stay; the audio thread sees one only when it is ready.
        void equip (unsigned need)
        {
            if ((need & body::needSpringald) && ! springald) { springald = std::make_unique<body::SpringaldVoice>(); springald->prepare (sr); springaldReady.store (springald.get(), std::memory_order_release); }
            if ((need & body::needDeadfall) && ! dead) { dead = std::make_unique<body::DeadfallVoice>(); dead->prepare (sr); deadReady.store (dead.get(), std::memory_order_release); }
        }
        void start (const NoteInfo& ni, const LayerData*, std::uint32_t seed) override
        {
            static_cast<IdolNote&> (*this) = IdolNote(); cur = Set(); info = ni; noteSeed = seed; rng.seed (seed); main = Core(); ghost = Core(); up.reset(); life.start(); tap.reset(); guard.reset();
            driftA.start (rng); driftB.start (rng);
            phaseRandom = ni.unisonCount > 1 && ni.unison > 0 ? rng.uni() : 0.0f;
        }
        void release() override { life.released = true; if (df != nullptr) df->m.release(); }
        void choke() override { life.choke (false); }
        bool silent() const override { return life.released && life.still(); }
        unsigned accepts() const override { return acStrike | acFM; }
        void bands (float out[kBands]) const override { tap.bands (out); }

        void render (SpiritBlock& b) override
        {
            using namespace osc;
            if (body < 0) latch (b);
            if (body > 0) { renderBody (b); return; }
            // targets of this block
            Set t; const float cps = (float) (0.7 * kBlock / sr), dr = clampf (b.dial[11], 0, 20) / 1200.0f;
            const float da = driftA.step (rng, cps) * dr, db = driftB.step (rng, cps * 1.13f) * dr;
            t.ra = exp2f_ (clampf (b.dial[7], -36, 36) / 12 + da); t.rb = exp2f_ (clampf (b.dial[9], -36, 36) / 12 + db);
            auto lev = [] (float pct) { const float v = clampf (pct, 0, 100) * 0.01f; return v * v; };
            const float hz = clampf (b.pitchHz[kBlock - 1], 1.0f, (float) (0.45 * sr));
            t.la = lev (b.dial[1]) * fadeHigh (hz * t.ra, sr); t.lb = lev (b.dial[3]) * fadeHigh (hz * t.rb, sr); t.ls = lev (b.dial[4]) * fadeHigh (hz * t.ra * 0.5f, sr); t.ln = lev (b.dial[5]);
            t.ring = clampf (b.opt[1] > 1 ? b.opt[1] * 0.01f : b.opt[1], 0, 1) * fadeHigh (hz * t.rb, sr); t.fm = clampf (b.opt[2], 0, 100) * 0.01f * (4.0f / 6.2831853f); t.colour = clampf (b.dial[10], 0, 3);
            const float hzOs = hz / (float) (os * sr);
            main.a.next.set (b.dial[0], b.dial[6], hzOs * t.ra); main.b.next.set (b.dial[2], b.dial[8], hzOs * t.rb);
            // a mod index that would throw partials past what the higher rate can hold is held back
            { const float room = (float) (os * sr - 0.5 * sr) * 0.5f, dev = t.fm * 6.2831853f * hz * t.rb * 9.0f * main.a.next.steep(); if (dev > room) t.fm *= room / dev; }
            t.fold = clampf (b.opt[5], 0, 100) * 0.01f;
            const bool sync = b.opt[0] >= 0.5f; startPhase = clampf (b.opt[3], 0, 100) * 0.01f;
            if (first) { cur = t; first = false; main.begin (startPhase + phaseRandom); }
            ghost.a.next = main.a.next; ghost.b.next = main.b.next;

            float fmOs[kBlock * 8]; const float* fm = nullptr; if (b.fm) fmSeen = true;
            if (fmSeen) { static const float zero[kBlock] {}; up.run (b.fm ? b.fm : zero, fmOs, kBlock, 2 * os); guard.read (b.fm, kBlock); guard.hold (fmOs, kBlock * os * 2, os, (float) (3 * hz * std::max (t.ra, t.rb) / sr), std::max (main.a.next.steep(), main.b.next.steep()), std::max (main.a.next.skew(), main.b.next.skew())); for (int i = 0; i < kBlock * os * 2; ++i) fmOs[i] *= kFmCycles; fm = fmOs; }

            float x[kBlock], g[kBlock]; int at = b.strikeAt >= 0 && b.strikeAt < kBlock ? b.strikeAt : -1; if (at >= 0) pendVel = b.strikeVel;
            int hitAt = -1; float hitVel = 0;
            for (int i = 0; i < kBlock;)
            {
                if (pendVel >= 0 && (at < 0 || i >= at) && fading <= 0) { ghost = main; main.restart (startPhase + phaseRandom); fading = fadeLen; hitAt = i; hitVel = pendVel; pendVel = -1; at = -1; }
                int e = kBlock; if (at > i) e = at; if (fading > 0) e = std::min (e, i + fading);
                run (main, b, t, fm, sync, i, e, x);
                if (fading > 0) { run (ghost, b, t, fm, sync, i, e, g); for (int k = i; k < e; ++k) { const float w = smooth01 (1.0f - (float) fading / (float) fadeLen); x[k] = x[k] * w + g[k] * (1 - w); --fading; } }
                i = e;
            }
            noise (x, t); cur = t; lastSync = sync; life.run (x, kBlock, hitAt, hitVel); tap.write (x, kBlock);
            for (int i = 0; i < kBlock; ++i) b.outL[i] = b.outR[i] = x[i];
        }

        void view (SpiritView& v) const override        // four cycles worked out from the live phases, levels, shapes and tuning
        {
            v = SpiritView(); v.na = v.nb = 256; v.level = life.peak;
            if (body > 0)       // the last four cycles that were heard
            {
                const float len = std::min ((float) osc::Tap::N - 1, (float) (4.0 * sr) / std::max (10.0f, heardHz));
                for (int i = 0; i < 256; ++i) v.a[(size_t) i] = v.b[(size_t) i] = tap.r[(size_t) ((tap.w - 1 - (int) (len * (float) (255 - i) / 256.0f)) & (osc::Tap::N - 1))];
                return;
            }
            osc::Rng r; r.s = rng.s | 1u;
            const double pa0 = main.a.phi, pb0 = main.b.phi, ratio = cur.ra > 0 ? cur.rb / cur.ra : 1; const Shape &sa = main.a.sh, &sb = main.b.sh;
            for (int i = 0; i < 256; ++i)
            {
                const double c = i / 64.0, start = lastSync ? 0.0 : pb0 - pa0 * ratio; double pb = lastSync ? (c - std::floor (c)) * ratio : start + c * ratio, fb = start + c * ratio;
                pb -= std::floor (pb); fb -= std::floor (fb); const float o2 = sb.value (pb); double pa = c + cur.fm * o2; pa -= std::floor (pa);
                float o1 = sa.value (pa); o1 += (o1 * o2 * kRing - o1) * cur.ring;
                float y = kGain * (cur.la * o1 + cur.lb * o2 + cur.ls * subWave ((float) (c * 0.5))); if (cur.fold > 0) { float z = y / kGain; fold (&y, 1, cur.fold, cur.fold, z); }
                v.a[(size_t) i] = y + kNoise * cur.ln * r.bi(); v.b[(size_t) i] = kGain * sb.value (fb);
            }
        }

    private:
        static constexpr float kGain = 0.40f, kNoise = 0.30f, kRing = 1.3f;
        struct Set { float ra = 1, rb = 1, la = 0, lb = 0, ls = 0, ln = 0, ring = 0, fm = 0, colour = 1, fold = 0; };
        // Fold: the oscillators' sum through a sine that turns back on itself; read through its integral, so that it folds little back into the band
        static void fold (float* x, int n, float from, float to, float& last)
        {
            for (int i = 0; i < n; ++i)
            {
                const float a = from + (to - from) * (float) (i + 1) / (float) n, u = x[i] / kGain, k = 1.5707963f * (1 + 4 * a), d = u - last, m = 0.5f * (u + last);
                const float y = std::fabs (d) > 1.0e-3f ? (std::cos (k * last) - std::cos (k * u)) / (k * d) : std::sin (k * m);
                last = u; x[i] = kGain * (u + (y - u) * std::min (1.0f, a * 6));
            }
        }

        // The body is taken once a note. A machine that has not been made yet leaves the oscillators in place.
        void latch (const SpiritBlock& b)
        {
            const float o = b.opt[4]; body = o > 0.5f ? std::min ((int) body::kBodies - 1, (int) (o + 0.5f)) : 0;
            if (body == body::deadfall) { df = deadReady.load (std::memory_order_acquire); if (df == nullptr) body = 0; }
            else if (body > 0) { sp = springaldReady.load (std::memory_order_acquire); if (sp == nullptr) body = 0; }
        }
        // one voice of a machine: Level 1 is its level (80 = as calibrated), Tune 1 and Drift work on its pitch, a Strike shoots or strikes it again
        void renderBody (SpiritBlock& b)
        {
            using namespace osc;
            const float cps = (float) (0.7 * kBlock / sr), dr = clampf (b.dial[11], 0, 20) / 1200.0f, tune = exp2f_ (clampf (b.dial[7], -36, 36) / 12 + driftA.step (rng, cps) * dr);
            float hz[kBlock]; for (int i = 0; i < kBlock; ++i) hz[i] = clampf (b.pitchHz[i] * tune, 8.0f, (float) (0.45 * sr));
            heardHz = hz[kBlock - 1];
            const bool start_ = first; first = false;
            int at = b.strikeAt >= 0 && b.strikeAt < kBlock ? b.strikeAt : -1;
            float l[kBlock], r[kBlock];
            // a tie that gives the first hit itself (ownHit false) finds the machine at rest
            if (df != nullptr)
            {
                if (start_) { df->begin (noteSeed); if (info.ownHit) { df->shoot (b.dial, hz[0], info.velocity); if (life.released) df->m.release(); } } else df->dials (b.dial);
                for (int i = 0; i < kBlock; ++i) { if (i == at) { df->shoot (b.dial, hz[i], b.strikeVel); if (life.released) df->m.release(); } df->sample (hz[i], l[i], r[i]); }
                df->line.run (b.fm, l, r, kBlock, heardHz, sr);
            }
            else
            {
                if (start_) { sp->begin (body, b.dial, hz[0], noteSeed); if (info.ownHit) sp->shoot (body, b.dial, hz[0], info.velocity); }
                sp->dials (body, b.dial);
                for (int i = 0; i < kBlock; ++i) { if (i == at) sp->shoot (body, b.dial, hz[i], b.strikeVel); sp->sample (hz[i], l[i], r[i]); }
                sp->line.run (b.fm, l, r, kBlock, heardHz, sr);
            }
            // trims that bring one note at velocity 100 to the level of the oscillators
            static constexpr float kTrim[body::kBodies] = { 1, 0.48f, 0.32f, 0.50f, 0.61f, 0.74f, 0.48f };
            const float lv = clampf (b.dial[1], 0, 100) / 80.0f, to = lv * lv * kTrim[body];
            if (gainNow < 0) gainNow = to;
            float g[kBlock], x[kBlock], p = 0; for (int i = 0; i < kBlock; ++i) g[i] = gainNow + (to - gainNow) * (float) (i + 1) / kBlock;
            gainNow = to; life.gains (g, kBlock, at, 0.0f);         // (the hit itself is the accent here)
            for (int i = 0; i < kBlock; ++i) { b.outL[i] = clampf (l[i] * g[i], -4, 4); b.outR[i] = clampf (r[i] * g[i], -4, 4); x[i] = 0.5f * (b.outL[i] + b.outR[i]); p = std::max (p, std::max (std::fabs (b.outL[i]), std::fabs (b.outR[i]))); }
            life.meter (p, kBlock); tap.write (x, kBlock);
        }

        // One cycle, phase 0..1, all four shapes in phase with each other; `w` is where the first half ends.
        struct Shape
        {
            float w = 0.5f, s = 0, t = 0, r = 1, q = 0, ka = 1, kb = 1, dc = 0;        // weights of sine, triangle, saw, square; slopes of the two halves
            int n = 0; float at[4] {}, jump[4] {}, slope[4] {};                         // the corners inside the cycle (0 itself is handled where the cycle starts)
            void set (float shape, float width, float inc)
            {
                shape = osc::clampf (shape, 0, 3); const int i = std::min (2, (int) shape); const float f = shape - (float) i;
                float wt[4] = { 0, 0, 0, 0 }; wt[i] = 1 - f; wt[i + 1] = f; s = wt[0]; t = wt[1] * 1.15f; r = wt[2]; q = wt[3] * 0.72f;
                const float edge = osc::clampf (2.5f * inc, 0.0f, 0.45f);               // a half never gets shorter than 2.5 samples
                w = osc::clampf (osc::clampf (width, 5, 95) * 0.01f, edge, 1 - edge); ka = 0.5f / w; kb = 0.5f / (1 - w);
                dc = (2 * w - 1) * (s * 0.63661977f + t * 0.5f + r * 0.5f + q); n = 0;
                auto put = [this] (float p, float j, float sl) { at[n] = p; jump[n] = j; slope[n] = sl; ++n; };
                if (t > 0) { put (0.5f * w, 0, -8 * ka * t); put (0.5f + 0.5f * w, 0, 8 * kb * t); }
                if (q > 0 || std::fabs (ka - kb) > 1.0e-4f) put (w, -2 * q, (ka - kb) * (6.2831853f * s + 4 * t + 2 * r));
            }
            float value (double p) const      // the side of a jump is chosen in double, so rounding never lands on the wrong one
            {
                const float u = p < w ? (float) p * ka : 0.5f + (float) (p - w) * kb; float v = -dc;
                if (s > 0) v += s * osc::sin1 (u);
                if (t > 0) v += t * (u < 0.25f ? 4 * u : u < 0.75f ? 2 - 4 * u : 4 * u - 4);
                return v + r * (1 - 2 * u) + (p < w ? q : -q);
            }
            float tangent (double p) const
            {
                const float k = p < w ? ka : kb, u = p < w ? (float) p * ka : 0.5f + (float) (p - w) * kb;
                return k * ((s > 0 ? s * 6.2831853f * osc::sin1 (u + 0.25f) : 0) + t * (u < 0.25f || u >= 0.75f ? 4.0f : -4.0f) - 2 * r);
            }
            float steep() const { return 1 + (std::max (ka, kb) - 1) * std::min (1.0f, 4 * s); }      // only the sine is curved between its corners
            float skew() const { return (std::max (ka, kb) - 1) * std::min (1.0f, 4 * s + 0.35f * t); }
            float valueEnd() const { return -dc - r - q; }          // just before the cycle ends; s and t are 0 there
            float tangentEnd() const { return kb * (6.2831853f * s + 4 * t - 2 * r); }
        };

        struct Osc
        {
            Shape sh, next; double phi = 0; float pm = 0, pmNext = 0, dp = 0, tie[3] {}; float tail[osc::Blep::W] {};
            // Moves the phase along d t + c t (t - 1), t from t0 to t1 inside this sample: d is the sample's whole step, c how much it bends (FM).
            // out[k] is the sample k later. Every corner on the way is placed exactly, and gets its band-limited step or ramp.
            // off and len place that stretch in the sample: (0, 1) all of it, (0, 0.5) and (1, 0.5) its halves.
            void walk (const osc::Blep& bl, double d, double c, double t0, double t1, float* out, double off, double len)
            {
                if (c != 0) { const double turn = 0.5 - 0.5 * d / c; if (turn > t0 + 1.0e-6 && turn < t1 - 1.0e-6) { walk (bl, d, c, t0, turn, out, off, len); walk (bl, d, c, turn, t1, out, off, len); return; } }     // it turns round inside the sample: there, then back
                const double p0 = t0 * (d + c * (t0 - 1)), full = t1 * (d + c * (t1 - 1)) - p0; double left = full; if (left == 0) return;
                if (left > 4 || left < -4) { phi += left; phi -= std::floor (phi); return; }             // noise far past the band: nothing to correct
                double when = t0; float v = 0; const float acc = (float) (2 * c / (len * len));
                auto place = [&] (double gone)          // the time of a corner: the root of the quadratic that lies in this stretch
                {
                    double t = t0 + (t1 - t0) * gone / full;
                    if (c != 0)
                    {
                        const double q = d - c, e = -(p0 + gone), r = q * q - 4 * c * e, w = -0.5 * (q + (q < 0 ? -1 : 1) * std::sqrt (r > 0 ? r : 0)), x = w / c, y = w != 0 ? e / w : t;
                        const double ex = x < t0 ? t0 - x : x > t1 ? x - t1 : 0, ey = y < t0 ? t0 - y : y > t1 ? y - t1 : 0; t = ey <= ex ? y : x;
                    }
                    when = t > t0 ? (t < t1 ? t : t1) : t0; v = (float) (std::fabs (d + c * (2 * when - 1)) / len); return (float) (1 - (when + off) * len);
                };
                int guard = 0;
                while (left > 0 && ++guard < 24)
                {
                    int k = -1; double best = 1 - phi;
                    for (int j = 0; j < sh.n; ++j) { const double q = (double) sh.at[j] - phi; if (q > 0 && q < best) { best = q; k = j; } }
                    if (best > left) { phi += left; return; }
                    left -= best; const float u = place (full - left);
                    if (k >= 0) { phi = sh.at[k]; bl.add (out, u, sh.jump[k], sh.slope[k] * v, sh.slope[k] * acc); }
                    else { const float a = sh.valueEnd(), s = sh.tangentEnd(); sh = next; phi = 0; const float ds = sh.tangent (0) - s; bl.add (out, u, sh.value (0) - a, ds * v, ds * acc); }
                }
                while (left < 0 && ++guard < 24)
                {
                    int k = -1; double best = phi;
                    for (int j = 0; j < sh.n; ++j) { const double q = phi - (double) sh.at[j]; if (q > 1.0e-12 && q < best) { best = q; k = j; } }
                    if (best >= -left) { phi += left; return; }
                    left += best; const float u = place (full - left);
                    if (k >= 0) { phi = (double) sh.at[k] - 1.0e-9; bl.add (out, u, -sh.jump[k], sh.slope[k] * v, -sh.slope[k] * acc); }
                    else { const float a = sh.value (0), s = sh.tangent (0); sh = next; phi = 1.0 - 1.0e-9; const float ds = s - sh.tangentEnd(); bl.add (out, u, sh.valueEnd() - a, ds * v, -ds * acc); }
                }
            }
        };
        // How the phase moves through one sample: one bend without a tie, two with one, whose FM is read twice per sample so that every corner falls in its true place.
        struct Path
        {
            int n = 1; double d[2] {}, c[2] {};
            Path (Osc& o, double inc, float inner, const float* tie)                // inc: the oscillator's own step; inner: the other oscillator's FM; tie: the next two readings
            {
                const float p = o.pmNext, dp = p - o.pm; const double di = dp, ci = 0.25 * (double) ((inner - p) - o.dp); o.pm = p; o.dp = dp; o.pmNext = inner;
                if (! tie) { d[0] = inc + di; c[0] = ci; return; }
                const double e0 = o.tie[1] - o.tie[0], e1 = o.tie[2] - o.tie[1], e2 = tie[0] - o.tie[2], e3 = tie[1] - tie[0]; n = 2;
                d[0] = 0.5 * (inc + di) - 0.25 * ci + e1; c[0] = 0.25 * ci + 0.25 * (e2 - e0); d[1] = 0.5 * (inc + di) + 0.25 * ci + e2; c[1] = 0.25 * ci + 0.25 * (e3 - e1);
                o.tie[0] = o.tie[2]; o.tie[1] = tie[0]; o.tie[2] = tie[1];
            }
            void whole (Osc& o, const osc::Blep& bl, float* out) const          // the sample in one go; most samples hold no corner
            {
                if (n == 1 && c[0] == 0 && d[0] > 0 && d[0] <= 4) { double best = 1 - o.phi; for (int j = 0; j < o.sh.n; ++j) { const double q = (double) o.sh.at[j] - o.phi; if (q > 0 && q < best) best = q; } if (best > d[0]) { o.phi += d[0]; return; } }
                go (o, bl, 0, 1, out);
            }
            void go (Osc& o, const osc::Blep& bl, double from, double to, float* out) const { for (int k = 0; k < n; ++k) { const double a = std::max (0.0, from * n - k), b = std::min (1.0, to * n - k); if (b > a) o.walk (bl, d[k], c[k], a, b, out, k, 1.0 / n); } }
            double gone (double f) const { double p = 0; for (int k = 0; k < n; ++k) { const double t = std::min (1.0, std::max (0.0, f * n - k)); p += t * (d[k] + c[k] * (t - 1)); } return p; }
            double speed (double f) const { const int k = f * n >= 1 && n == 2 ? 1 : 0; return (d[k] + c[k] * (2 * (f * n - k) - 1)) * n; }
            double bend (double f) const { return 2 * c[f * n >= 1 && n == 2 ? 1 : 0] * n * n; }
        };
        struct Core
        {
            Osc a, b; double base = 0, sub = 0; float m1 = 0, m2 = 0, m3 = 0, folded = 0; osc::Down down;           // base: osc 1 without FM, the clock of the sync
            void begin (float p) { p -= std::floor (p); a.phi = b.phi = base = p; sub = p * 0.5; a.sh = a.next; b.sh = b.next; }
            void restart (float p) { const Shape x = a.next, y = b.next; const Osc oa = a, ob = b; const float k1 = m1, k2 = m2, k3 = m3; *this = Core(); a.next = x; b.next = y; a.pm = oa.pm; a.pmNext = oa.pmNext; a.dp = oa.dp; b.pm = ob.pm; b.pmNext = ob.pmNext; b.dp = ob.dp; for (int i = 0; i < 3; ++i) { a.tie[i] = oa.tie[i]; b.tie[i] = ob.tie[i]; } m1 = k1; m2 = k2; m3 = k3; begin (p); }
        };
        static float subWave (float p) { return osc::sin1 (p) - 0.111f * osc::sin1 (3 * p); }

        void run (Core& c, const SpiritBlock& b, const Set& t, const float* fm, bool sync, int i0, int i1, float* out)
        {
            static constexpr int W = osc::Blep::W; const auto& bl = *table;
            float ba[kBlock * 4 + W] {}, bb[kBlock * 4 + W] {}, mix[kBlock * 4]; std::memcpy (ba, c.a.tail, sizeof c.a.tail); std::memcpy (bb, c.b.tail, sizeof c.b.tail);
            const double k = 1.0 / (sr * os); const float n1 = 1.0f / kBlock; int n = 0; const bool fm2 = cur.fm > 0 || t.fm > 0;
            const bool second = fm2 || cur.lb > 0 || t.lb > 0 || cur.ring > 0 || t.ring > 0; const int tailFrom = (i1 - i0) * os - W;        // osc 2 is not heard: only what reaches into the next block is worked out
            const float lp = (float) (1 - std::exp (-2 * osc::kPi * 4000.0 / (sr * os)));         // the FM input is rounded: a bare jump of the phase would be all aliasing
            auto calm = [] (const Osc& o) { return o.pm == 0 && o.pmNext == 0 && o.dp == 0 && o.tie[0] == 0 && o.tie[1] == 0 && o.tie[2] == 0; };
            if (fm == nullptr && ! fm2 && ! sync && calm (c.a) && calm (c.b))
            {   // nothing bends or restarts a phase: each oscillator runs on its own, and only its corners need care
                double inc[2][kBlock]; float g[4][kBlock];
                for (int i = i0; i < i1; ++i)
                {
                    const float f = (float) (i + 1) * n1; const double hz = osc::clampf (b.pitchHz[i], 1.0f, (float) (0.45 * sr)) * k; inc[0][i] = std::min (0.4, hz * (cur.ra + (t.ra - cur.ra) * f)); inc[1][i] = std::min (0.4, hz * (cur.rb + (t.rb - cur.rb) * f));
                    g[0][i] = cur.la + (t.la - cur.la) * f; g[1][i] = cur.lb + (t.lb - cur.lb) * f; g[2][i] = cur.ls + (t.ls - cur.ls) * f; g[3][i] = cur.ring + (t.ring - cur.ring) * f;
                }
                const int all = (i1 - i0) * os;
                auto line = [&] (Osc& o, const double* step, float* to, int heardFrom)
                {
                    auto next = [&] { double at = 1; for (int j = 0; j < o.sh.n; ++j) { const double q = (double) o.sh.at[j]; if (q > o.phi && q < at) at = q; } return at; };
                    double at = next(); int m = 0;
                    for (int i = i0; i < i1; ++i) for (int s = 0; s < os; ++s, ++m) { if (at - o.phi > step[i]) o.phi += step[i]; else { o.walk (bl, step[i], 0, 0, 1, to + m, 0, 1); at = next(); } if (m >= heardFrom) to[m + W / 2] += o.sh.value (o.phi); }
                };
                line (c.b, inc[1], bb, second ? 0 : tailFrom); line (c.a, inc[0], ba, 0); const bool under = cur.ls > 0 || t.ls > 0;
                for (int i = i0; i < i1; ++i) for (int s = 0; s < os; ++s, ++n)
                {
                    c.base += inc[0][i]; if (c.base >= 1) c.base -= 1; float o1 = ba[n]; const float o2 = second ? bb[n] : 0; if (g[3][i] > 0) o1 += (o1 * o2 * kRing - o1) * g[3][i];
                    float y = g[0][i] * o1 + g[1][i] * o2; c.sub += inc[0][i] * 0.5; if (c.sub >= 1) c.sub -= 1; if (under) y += g[2][i] * subWave ((float) c.sub); mix[n] = kGain * y;
                }
                std::memcpy (c.a.tail, ba + all, sizeof c.a.tail); std::memcpy (c.b.tail, bb + all, sizeof c.b.tail); if (cur.fold > 0 || t.fold > 0) fold (mix, all, cur.fold, t.fold, c.folded); c.down.run (mix, out + i0, i1 - i0, os); return;
            }
            for (int i = i0; i < i1; ++i)
            {
                const float f = (float) (i + 1) * n1; const double hz = osc::clampf (b.pitchHz[i], 1.0f, (float) (0.45 * sr)) * k;
                const double ia = std::min (0.4, hz * (cur.ra + (t.ra - cur.ra) * f)), ib = std::min (0.4, hz * (cur.rb + (t.rb - cur.rb) * f));
                const float la = cur.la + (t.la - cur.la) * f, lb = cur.lb + (t.lb - cur.lb) * f, ls = cur.ls + (t.ls - cur.ls) * f, rg = cur.ring + (t.ring - cur.ring) * f, mf = cur.fm + (t.fm - cur.fm) * f;
                for (int o = 0; o < os; ++o, ++n)
                {
                    const float* tie = fm ? fm + 2 * (i * os + o) : nullptr;
                    // osc 2, restarted by osc 1 where asked
                    const float pm0 = c.b.pmNext + c.b.tie[1]; const Path pb (c.b, ib, 0.0f, tie); double nb = c.base + ia;
                    if (nb >= 1)
                    {
                        nb -= 1;
                        if (sync)
                        {
                            const double f1 = std::min (1.0, std::max (0.0, 1 - nb / ia)); pb.go (c.b, bl, 0, f1, bb + n);
                            const float v0 = c.b.sh.value (c.b.phi), s0 = c.b.sh.tangent (c.b.phi); c.b.sh = c.b.next; const double p = pm0 + pb.gone (f1) - ib * f1; c.b.phi = p - std::floor (p);
                            const float ds = c.b.sh.tangent (c.b.phi) - s0; bl.add (bb + n, (float) (1 - f1), c.b.sh.value (c.b.phi) - v0, ds * (float) pb.speed (f1), ds * (float) pb.bend (f1));
                            pb.go (c.b, bl, f1, 1, bb + n);
                        }
                        else pb.whole (c.b, bl, bb + n);
                    }
                    else pb.whole (c.b, bl, bb + n);
                    c.base = nb; if (second || n >= tailFrom) bb[n + W / 2] += c.b.sh.value (c.b.phi); const float o2 = bb[n];
                    // osc 1
                    if (fm2) { c.m1 += lp * (o2 - c.m1); c.m2 += lp * (c.m1 - c.m2); c.m3 += lp * (c.m2 - c.m3); c.m1 = osc::flush (c.m1); }
                    const Path pa (c.a, ia, fm2 ? mf * c.m3 : 0.0f, tie); pa.whole (c.a, bl, ba + n);
                    ba[n + W / 2] += c.a.sh.value (c.a.phi); float o1 = ba[n]; if (rg > 0) o1 += (o1 * o2 * kRing - o1) * rg;
                    float y = la * o1 + lb * o2;
                    c.sub += ia * 0.5; if (c.sub >= 1) c.sub -= 1; if (ls > 0) y += ls * subWave ((float) c.sub);
                    mix[n] = kGain * y;
                }
            }
            std::memcpy (c.a.tail, ba + n, sizeof c.a.tail); std::memcpy (c.b.tail, bb + n, sizeof c.b.tail); if (cur.fold > 0 || t.fold > 0) fold (mix, n, cur.fold, t.fold, c.folded); c.down.run (mix, out + i0, i1 - i0, os);
        }

        void noise (float* x, const Set& t)              // brown, pink, white, blue: each at the same loudness, neighbours mixed at equal power
        {
            if (t.ln <= 0 && cur.ln <= 0) return;
            const float c0 = cur.colour, dc = (t.colour - c0) / kBlock, up48 = (float) std::sqrt (sr / 48000.0), bg = (float) std::sqrt (std::max (0.0f, 1 - brownA * brownA));
            for (int i = 0; i < kBlock; ++i)
            {
                const float w = rng.bi(), f = (float) (i + 1) / kBlock, c = c0 + dc * (float) (i + 1);
                pk[0] = 0.99886f * pk[0] + w * 0.0555179f; pk[1] = 0.99332f * pk[1] + w * 0.0750759f; pk[2] = 0.96900f * pk[2] + w * 0.1538520f; pk[3] = 0.86650f * pk[3] + w * 0.3104856f; pk[4] = 0.55000f * pk[4] + w * 0.5329522f; pk[5] = -0.7616f * pk[5] - w * 0.0168980f;
                const float pink = (pk[0] + pk[1] + pk[2] + pk[3] + pk[4] + pk[5] + pk[6] + w * 0.5362f) * 0.33f; pk[6] = w * 0.115926f;
                brown = brownA * brown + w * bg; const float blue = (w - lastWhite) * 0.5f; lastWhite = w;
                const float v[4] = { brown * 1.5f, pink, w * 0.6f * up48, blue * 0.75f * up48 }; const int k = std::min (2, (int) c); const float m = c - (float) k;
                x[i] += kNoise * (cur.ln + (t.ln - cur.ln) * f) * (v[k] * std::sqrt (1 - m) + v[k + 1] * std::sqrt (m));
            }
        }

        double sr = 48000; int os = 2, fadeLen = 120; const osc::Blep* table = nullptr; NoteInfo info; osc::Rng rng; osc::Life life; osc::Tap tap; osc::UpFm up; osc::FmGuard guard; osc::Wander driftA, driftB;
        Core main, ghost; Set cur; float brownA = 0.99f;
        std::uint32_t noteSeed = 1; float heardHz = 261.63f;
        std::unique_ptr<body::SpringaldVoice> springald; std::unique_ptr<body::DeadfallVoice> dead;          // written off the audio thread only
        std::atomic<body::SpringaldVoice*> springaldReady { nullptr }; std::atomic<body::DeadfallVoice*> deadReady { nullptr };
    };
}
