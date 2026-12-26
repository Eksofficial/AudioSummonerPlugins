#pragma once
// Cabal: the filters of one voice. Two in stereo, 25 types in the order of names::filter (brief, section 6).
//
// Set: reso, own and mix 0..1, pan -1..1 (a balance: at -1 only the left is left). balance 0..1, 0.5 = both in full. oversample: the FACTOR 1, 2, 4 or 8, not
// the index of the menu (Ladder, OTA, Crushed ladder and Growl never run under 2). in2 is what the layers send to filter 2:
//   Series      in1 > F1 > F2, in2 joins before F2. Balance under 0.5 fades to the sound after F1 alone, over 0.5 to F2 alone.
//   Parallel    in1 > F1, in2 > F2, added. Balance turns one of them down.
//   Left, right the left of in1 + in2 > F1, its right > F2.
// A filter that is off lets its sound through. In the Formant family the cutoff is the vowel: 20 Hz to 20 kHz (log) = 0 to 100 %, see vowelOf().
// "own" is always 0..1 here; ownInfo() has its name, range and unit for the window. NOTE Size: 0 = -12 st, 0.5 = 0 st, so the window should set ownStart() when a type is picked.
// The frequency shifter has no response to draw (draws() is false); its cutoff is the Shift in Hz, see shiftHz(). keyOct moves that shift with the key, which a cutoff in octaves cannot.
// A change of type, on, routing or quality cross-fades over 10 ms; everything else is ramped over the samples of one process() call.
// matchLevel: gains worked out from the response, so that pink noise is equally loud through every type at cutoff 1 kHz, at any resonance and own.
// Inside: all loops are zero-delay (or a delay line) with a limiter in the loop, so no cutoff movement can make them grow.
#include "CabalParams.h"
#include "CabalSimd.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>
#include <vector>

namespace cnc
{
    namespace flt
    {
        enum Type { ladLP4, ladLP2, ladBP, ladHP, otaLP4, otaLP2, otaBP, otaHP, stLP, stHP, stNotch, stMorph, cbPlus, cbMinus, cbBody, cbPipe, fmAhOh, fmEeOo, fmWhisper, fmGrowl, spPh4, spPh8, spCrush, spPhone, spShift, stWide, kTypes };
        using cd = std::complex<double>;
        constexpr float kPi = 3.14159265358979f, kOctLo = 4.32192809f /* log2 20 */, kOctSpan = 9.96578428f /* log2 1000 */, kWMax = 0.46f * kPi;
        constexpr int kMaxOver = 8, kMaxN = 64 * kMaxOver;

        // ---- small, fast, vectorisable maths; response() uses the very same functions
        inline float exp2f_ (float x)
        {
            const int i = (int) (x + 64.0f) - 64; const float f = x - (float) i;
            const float p = 1.0f + f * (0.693147180f + f * (0.240226507f + f * (0.0555041087f + f * (0.00961812911f + f * (0.00133335581f + f * 0.000154035304f)))));
            const std::int32_t b = (i + 127) << 23; float s; std::memcpy (&s, &b, 4); return p * s;
        }
        inline float tan_ (float x) { const float q = x * x; return x * (945.0f + q * (q - 105.0f)) / (945.0f + q * (15.0f * q - 420.0f)); }   // to 1.45: under 0.1 % off
        inline float sat (float x) { x = std::min (3.0f, std::max (-3.0f, x)); const float q = x * x; return x * (27.0f + q) / (27.0f + 9.0f * q); }   // tanh's shape, reaches 1 at 3
        inline float lim (float x) { const float a = std::fabs (x); if (a <= 4.0f) return x; const float y = 4.0f + 4.0f * sat ((a - 4.0f) * 0.25f); return x < 0 ? -y : y; }   // straight to +12 dBFS, never over +18
        inline float clip01 (float x) { return x < 0 ? 0.0f : x > 1 ? 1.0f : x; }
        inline void flush (float& x) { if (std::fabs (x) < 1.0e-15f || ! (std::fabs (x) < 1.0e6f)) x = 0.0f; }

        inline bool isLoopSat (int t) { return t <= otaHP || t == spCrush || t == fmGrowl || t == spShift; }       // never under twice the rate
        inline bool draws (int t) { return t != spShift; }                       // has a response that a curve can show
        inline float shiftHz (float cutoffHz, float keyOct = 0) { const float x = std::min (1.0f, std::max (0.0f, (std::log2 (std::max (1.0f, cutoffHz)) - 4.32192809f) / 9.96578428f)); return std::min (20000.0f, 5000.0f * x * x * x * std::exp2 (keyOct)); }     // what the window shows for the shifter's cutoff
        inline float ownStart (int t) { return t == fmAhOh || t == fmEeOo ? 0.5f : t == spShift ? 1.0f : 0.0f; }            // where the fourth dial begins
        inline bool isDelay (int t) { return t == cbPlus || t == cbMinus || t == cbPipe; }
        inline bool isFormant (int t) { return t >= fmAhOh && t <= fmGrowl; }
        inline float vowelOf (float hz) { return clip01 ((std::log2 (std::max (1.0f, hz)) - kOctLo) / kOctSpan); }

        // ---- half-band filters for the oversampling: polyphase all-pass pairs, after the public design by L. de Soras and Valenzuela & Constantinides
        // Four lanes run side by side: left even, left odd, right even, right odd.
        template <int N> struct HalfBand   // N coefficients, even
        {
            static constexpr int M = N / 2; float c[M][4] = {}, ux[M][4] = {}, uy[M][4] = {}, dx[M][4] = {}, dy[M][4] = {};
            void design (double transition)
            {
                double k = std::tan ((1 - transition * 2) * 3.14159265358979323846 / 4); k *= k;
                const double kk = std::pow (1 - k * k, 0.25), e = 0.5 * (1 - kk) / (1 + kk), e4 = e * e * e * e, q = e * (1 + e4 * (2 + e4 * (15 + 150 * e4)));
                const int order = N * 2 + 1;
                for (int i = 0; i < N; ++i)
                {
                    const double ph = (i + 1) * 3.14159265358979323846 / order; double num = 0, den = 0;
                    for (int j = 0; j < 24; ++j) num += std::pow (q, j * (j + 1)) * std::sin ((2 * j + 1) * ph) * (j & 1 ? -1 : 1);
                    for (int j = 1; j < 24; ++j) den += std::pow (q, j * j) * std::cos (2 * j * ph) * (j & 1 ? -1 : 1);
                    const double ww = num * std::pow (q, 0.25) / (den + 0.5), w2 = ww * ww, x = std::sqrt ((1 - w2 * k) * (1 - w2 / k)) / (1 + w2);
                    c[i / 2][i & 1] = c[i / 2][2 + (i & 1)] = (float) ((1 - x) / (1 + x));
                }
            }
            void clear() { std::memset (ux, 0, sizeof ux); std::memset (uy, 0, sizeof uy); std::memset (dx, 0, sizeof dx); std::memset (dy, 0, sizeof dy); }
            struct Chain { spec::V4 c[M], x[M], y[M];
                Chain (const float (*k)[4], const float (*px)[4], const float (*py)[4]) { for (int j = 0; j < M; ++j) { c[j] = spec::V4::at (k[j]); x[j] = spec::V4::at (px[j]); y[j] = spec::V4::at (py[j]); } }
                inline spec::V4 run (spec::V4 v) { for (int j = 0; j < M; ++j) { const spec::V4 t = (v - y[j]) * c[j] + x[j]; x[j] = v; y[j] = v = t; } return v; }
                void keep (float (*px)[4], float (*py)[4]) const { for (int j = 0; j < M; ++j) { x[j].to (px[j]); y[j].to (py[j]); } } };
            void up (const float* L, const float* R, float* oL, float* oR, int n)
            { Chain h (c, ux, uy); for (int i = 0; i < n; ++i) { const spec::V4 v = h.run (spec::twice (L[i], R[i])); spec::split (v, oL[2 * i], oL[2 * i + 1]); spec::split (spec::upper (v), oR[2 * i], oR[2 * i + 1]); } h.keep (ux, uy); }
            void down (const float* L, const float* R, float* oL, float* oR, int n)
            { Chain h (c, dx, dy); for (int i = 0; i < n; ++i) { const spec::V4 v = h.run (spec::join (spec::pair (L[2 * i + 1], L[2 * i]), spec::pair (R[2 * i + 1], R[2 * i]))); float t[4]; v.to (t); oL[i] = 0.5f * (t[0] + t[1]); oR[i] = 0.5f * (t[2] + t[3]); } h.keep (dx, dy); }
            void flushAll() { for (auto* p : { ux, uy, dx, dy }) spec::tidy (p[0], M * 4, 1.0e-15f, 1.0e6f); }
        };
        struct Over
        {
            HalfBand<10> a; HalfBand<4> b, c;
            void prepare() { a.design (0.04); b.design (0.23); c.design (0.33); }
            void clear() { a.clear(); b.clear(); c.clear(); }
            void flushAll (int fac) { if (fac > 1) a.flushAll(); if (fac > 2) b.flushAll(); if (fac > 4) c.flushAll(); }      // only what this rate uses: the rest is 0
            void up (const float* L, const float* R, float* oL, float* oR, int n, int fac)
            {
                float t[4][kMaxN / 2];
                if (fac == 2) { a.up (L, R, oL, oR, n); return; }
                a.up (L, R, t[0], t[1], n); if (fac == 4) { b.up (t[0], t[1], oL, oR, 2 * n); return; }
                b.up (t[0], t[1], t[2], t[3], 2 * n); c.up (t[2], t[3], oL, oR, 4 * n);
            }
            void down (const float* L, const float* R, float* oL, float* oR, int n, int fac)
            {
                float t[4][kMaxN / 2];
                if (fac == 2) { a.down (L, R, oL, oR, n); return; }
                if (fac == 4) { b.down (L, R, t[0], t[1], 2 * n); a.down (t[0], t[1], oL, oR, n); return; }
                c.down (L, R, t[2], t[3], 4 * n); b.down (t[2], t[3], t[0], t[1], 2 * n); a.down (t[0], t[1], oL, oR, n);
            }
        };

        // ---- the vowels: 5 formants, log2 Hz, and their levels
        struct Vowel { float hz[5], amp[5]; };
        inline const Vowel kV[7] = {   // Ah, Aw, Oh, Ee, Ue, Oo, Eh
            { { 730,1090,2440,3400,4500 }, { 1,.70f,.30f,.20f,.12f } }, { { 570,840,2410,3300,4400 }, { 1,.70f,.15f,.10f,.06f } }, { { 450,800,2400,3250,4300 }, { 1,.60f,.12f,.08f,.05f } },
            { { 270,2290,3010,3600,4600 }, { 1,.35f,.40f,.25f,.12f } }, { { 270,1800,2200,3300,4400 }, { 1,.40f,.25f,.15f,.08f } }, { { 300,870,2240,3200,4300 }, { 1,.30f,.06f,.05f,.03f } }, { { 530,1840,2480,3500,4500 }, { 1,.50f,.35f,.20f,.12f } } };
        inline const int kPathN[4] = { 3, 3, 5, 3 }, kPathV[4][5] = { { 0,1,2,0,0 }, { 3,4,5,0,0 }, { 0,6,3,2,5 }, { 0,2,5,0,0 } };
        struct LogVowels { float v[7][5]; LogVowels() { for (int i = 0; i < 7; ++i) for (int m = 0; m < 5; ++m) v[i][m] = std::log2 (kV[i].hz[m]); } };
        inline const LogVowels kLV;
        inline void vowelAt (int type, float oct, int& a, int& b, float& f)
        {
            const int p = type - fmAhOh, n = kPathN[p]; const float x = clip01 ((oct - kOctLo) / kOctSpan) * (float) (n - 1); const int i = std::min (n - 2, (int) x); a = kPathV[p][i]; b = kPathV[p][i + 1]; f = x - (float) i;
        }

        // ---- everything a kernel needs that does not change per sample; made for a run of samples from the smoothed dials
        struct Coef { float k = 0, a = 0, b = 0, c = 0, gain = 1, tune = 0; float R[8] = {}, w[8] = {}, rat[8] = {}; };
        inline void bodyRatios (float mat, float* r)
        {
            static const float wood[8] = { 1, 1.47f, 2.09f, 2.56f, 3.21f, 4.07f, 5.03f, 6.17f }, metal[8] = { 1, 2.756f, 3.52f, 5.404f, 6.83f, 8.933f, 11.1f, 13.34f };
            for (int m = 0; m < 8; ++m) r[m] = wood[m] * std::pow (metal[m] / wood[m], mat);
        }
        inline Coef makeCoef (int t, float reso, float own, float oct, float fs)   // oct: log2 of the cutoff the run is centred on
        {
            Coef c; const float r = clip01 (reso), o = clip01 (own), fc = exp2f_ (oct), pif = kPi / fs;
            if (t == stWide) { c.k = 1.41421356f * exp2f_ (-2.7f * r); c.b = o; c.gain = 1.0f / (1.0f + r); return c; }      // the wide morph: two equal state variable stages
            if (t <= otaHP || t == spCrush) { c.k = 4.0f * r / 0.9f; c.a = t == spCrush ? 0.0f : o; if (t == spCrush) c.b = std::exp2 (-(15.0f - 14.0f * o)) * 0.5f; const float g = pif * fc; c.tune = (t >= otaLP4 && t <= otaHP ? 0.065f * std::max (0.0f, 1 - 2.8f * g) : 0.032f * std::max (0.0f, 1 - 1.06f * g)) * std::max (0.0f, c.k - 4.0f) / 0.444f; }   // tune: the bent loop sings flat, put right
            else if (t <= stMorph) { c.k = 1.41421356f * exp2f_ (-2.7f * r); c.a = t == stMorph ? 0.0f : 1.5f * o; c.b = o; c.gain = 1.0f / (1.0f + r); if (t == stNotch) { c.k = 2.0f * exp2f_ (-4.0f * r); c.gain = 1; } }
            else if (isDelay (t))
            {
                const float g = t == cbPipe ? 0.6f + 0.39f * r : 0.5f + 0.49f * r; c.k = g; c.b = o;
                const float cut = t == cbPipe ? 7000.0f : 16000.0f * std::pow (0.025f, o); c.a = std::exp (-2 * pif * cut) * (t == cbPipe ? 1.0f : std::min (1.0f, 10 * o));
                const float w = std::min (2 * pif * fc, kPi * 0.98f); c.c = std::atan2 (c.a * std::sin (w), 1 - c.a * std::cos (w)) / w;   // the damper's own delay, taken off the line
                c.gain = std::sqrt (1 - g * g);
            }
            else if (t == cbBody)
            {
                bodyRatios (o, c.rat); const float t60 = 0.05f * std::pow (60.0f, r) * std::pow (std::max (20.0f, fc) / 1000.0f, -0.5f), beta = 1.4f - 1.0f * o;
                for (int m = 0; m < 8; ++m)
                {
                    const float f = fc * c.rat[m]; c.R[m] = std::min (1.0f, 13.8f / (2 * kPi * f * t60 * std::pow (c.rat[m], -beta)));
                    const float edge = clip01 ((0.44f - f / fs) / 0.06f); c.w[m] = (m & 1 ? -1.0f : 1.0f) * std::pow (c.rat[m], -0.35f) * std::min (8.0f, 1.0f / std::sqrt (c.R[m])) * edge;
                }
            }
            else if (isFormant (t))
            {
                int a, b; float f; vowelAt (t, oct, a, b, f); static const float bw[5] = { 80, 95, 130, 160, 220 };
                const float size = t == fmAhOh || t == fmEeOo ? 2.0f * o - 1.0f : 0.0f, sharp = exp2f_ (1.2f - 3.2f * r);   // the size in octaves; how wide the formants are
                for (int m = 0; m < 5; ++m)
                {
                    const float hz = std::exp2 (kLV.v[a][m] + (kLV.v[b][m] - kLV.v[a][m]) * f + size);
                    c.R[m] = bw[m] * sharp * exp2f_ (size) / hz; c.rat[m] = size;
                    c.w[m] = (m & 1 ? -1.0f : 1.0f) * (kV[a].amp[m] + (kV[b].amp[m] - kV[a].amp[m]) * f) * clip01 ((0.45f - hz / fs) / 0.05f);
                }
                if (t == fmWhisper) { c.a = 0.35f + 0.65f * o; c.gain = 1; }
                if (t == fmGrowl) { c.a = 0.9f * o; c.b = 1 + 4 * o; }
            }
            else if (t == spPh4 || t == spPh8) { const int n = t == spPh4 ? 4 : 8; c.k = 0.93f * r; for (int m = 0; m < n; ++m) c.rat[m] = o * ((float) m - 0.5f * (float) (n - 1)) * (n == 4 ? 1.5f : 0.75f); c.gain = 1.0f - 0.5f * r; }
            else if (t == spShift) { c.k = 0.95f * r; c.a = o; c.gain = std::sqrt (1 - c.k * c.k); }
            else if (t == spPhone) { c.k = 1.41421356f * exp2f_ (-2.4f * r); c.a = 0.5f * o; c.gain = 1.0f / (1.0f + 0.7f * r); }
            return c;
        }

        // ---- the frequency shifter: a pair of all-pass chains 90 degrees apart (20 Hz up to the last 20 Hz of its rate, to 68 dB) turned by a sine and a cosine
        // the wide morph's three weights (low, band, high) along its one dial: low-pass, band-pass at a third, high-pass at two thirds, notch at the end
        inline void wideWeights (float m, float& lp, float& bp, float& hp)
        {
            const float t = 3 * clip01 (m);
            if (t <= 1) { lp = 1 - t; bp = t; hp = 0; } else if (t <= 2) { lp = 0; bp = 2 - t; hp = t - 1; } else { lp = t - 2; bp = 0; hp = 1; }
        }
        struct Shifter
        {
            static constexpr int M = 8; float x[2][M][4] = {}, y[2][M][4] = {}, was[2] = {}, back[2] = {}; double ph = 0; int side = 0; float key0 = 1, key1 = 1;
            struct Table { float c[M][4]; Table() { HalfBand<2 * M> h; h.design (16.0 / 96000.0); std::memcpy (c, h.c, sizeof c); } };
            static const Table& taps() { static const Table t; return t; }              // worked out in prepare(), not at the first note
            void clear() { std::memset (x, 0, sizeof x); std::memset (y, 0, sizeof y); was[0] = was[1] = back[0] = back[1] = 0; ph = 0; side = 0; }
            void flushAll() { spec::tidy (x[0][0], 8 * M, 1.0e-15f, 1.0e6f); spec::tidy (y[0][0], 8 * M, 1.0e-15f, 1.0e6f); for (int c = 0; c < 2; ++c) { flush (was[c]); flush (back[c]); } }
            void run (const Coef& cf, const float* oct, float fs, float* L, float* R, int n, float keyAt, float keyStep)
            {
                using namespace spec; const Table& table = taps(); V4 c[M], X[2][M], Y[2][M]; for (int m = 0; m < M; ++m) { c[m] = V4::at (table.c[m]); for (int h = 0; h < 2; ++h) { X[h][m] = V4::at (x[h][m]); Y[h][m] = V4::at (y[h][m]); } }
                const float k = cf.k, up = cf.a, down = 1 - up, g = cf.gain; const double inv = 1.0 / fs;
                for (int i = 0; i < n; ++i)
                {
                    const float d = std::min (1.0f, std::max (0.0f, (oct[i] - kOctLo) * (1.0f / kOctSpan))), hz = std::min (20000.0f, 5000.0f * d * d * d * (keyAt + keyStep * (float) (i + 1))); ph += hz * inv; if (ph >= 1) ph -= 1;
                    const float l = L[i] + k * back[0], r = R[i] + k * back[1]; const float in[4] = { l, was[0], r, was[1] }; was[0] = l; was[1] = r;
                    V4 v = V4::at (in); V4 *px = X[side], *py = Y[side]; side ^= 1;
                    for (int m = 0; m < M; ++m) { const V4 t = (v + py[m]) * c[m] - px[m]; px[m] = v; py[m] = v = t; }
                    float q[4]; v.to (q); const float a = (float) ph, co = wave (a + 0.25f), si = wave (a), cu = (up + down) * co, su = (down - up) * si;
                    back[0] = lim (q[0] * cu + q[1] * su); back[1] = lim (q[2] * cu + q[3] * su); L[i] = back[0] * g; R[i] = back[1] * g;
                }
                for (int m = 0; m < M; ++m) for (int h = 0; h < 2; ++h) { X[h][m].to (x[h][m]); Y[h][m].to (y[h][m]); }
            }
            static float wave (float p)         // sin of 2 pi p, p from 0 to 1.25, to 1e-6
            {
                if (p >= 1) p -= 1; if (p > 0.5f) p -= 1; if (p > 0.25f) p = 0.5f - p; else if (p < -0.25f) p = -0.5f - p;
                const float z = p * 6.28318531f, q = z * z; return z * (1.0f + q * (-0.166666667f + q * (0.00833333333f + q * (-0.000198412698f + q * (2.75573192e-6f - q * 2.50521084e-8f)))));
            }
        };

        // ---- one filter
        struct Line { std::vector<float> d; int mask = 0, w = 0; bool dirty = false;
            void prepare (double sr) { int n = 64; while (n < (int) (sr / 18.0) + 16) n *= 2; d.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; dirty = false; }
            void clear() { if (dirty) { std::fill (d.begin(), d.end(), 0.0f); dirty = false; } w = 0; }
            float read (float del) const
            {
                del = std::min ((float) (mask - 3), std::max (2.0f, del)); const int i = (int) del; const float f = del - (float) i; const int p = w - i;
                const float a = d[(size_t) ((p + 1) & mask)], b = d[(size_t) (p & mask)], c = d[(size_t) ((p - 1) & mask)], e = d[(size_t) ((p - 2) & mask)], f1 = f - 1, f2 = f - 2, f3 = f + 1;
                return -f * f1 * f2 * (1.0f / 6.0f) * a + f3 * f1 * f2 * 0.5f * b - f3 * f * f2 * 0.5f * c + f3 * f * f1 * (1.0f / 6.0f) * e;
            }
            void push (float v) { d[(size_t) w] = v; w = (w + 1) & mask; } };   // read (1) would be the newest

        struct Unit
        {
            Line line[2]; float s[2][8] = {}, q[2][8] = {}, z[2][3] = {}, env[2] = {}; std::uint32_t rng[2] = { 1, 2 }; float gph = 0, gjit = 0; Over over; Shifter shifter; bool shifted = false; float keyAt = 1, keyStep = 0, wide = 0;      // wide: octaves the wide morph's left and right cutoffs stand apart, each way

            void prepare (double sr) { for (auto& l : line) l.prepare (sr); over.prepare(); clear(); }
            void clear()
            {
                for (auto& l : line) l.clear();
                std::memset (s, 0, sizeof s); std::memset (q, 0, sizeof q); std::memset (z, 0, sizeof z); env[0] = env[1] = 0; rng[0] = 0x9e3779b9u; rng[1] = 0x7f4a7c15u; gph = 0; gjit = 0; over.clear(); if (shifted) shifter.clear(); shifted = false;
            }
            void flushAll (int fac) { spec::tidy (s[0], 16, 1.0e-15f, 1.0e6f); spec::tidy (q[0], 16, 1.0e-15f, 1.0e6f); for (int c = 0; c < 2; ++c) { for (auto& v : z[c]) flush (v); flush (env[c]); } over.flushAll (fac); if (shifted) shifter.flushAll(); }
            float noise (int c) { auto& x = rng[c]; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return (float) (std::int32_t) x * (1.0f / 2147483648.0f); }

            static void fillG (const float* oct, float add, float pif, float wmax, float* g, int n, bool still)
            {
                if (still) { const float v = tan_ (std::min (wmax, pif * exp2f_ (oct[0] + add))); spec::fill (g, n, v); return; }
                for (int i = 0; i < n; ++i) { const float o = std::min (20.0f, std::max (0.0f, oct[i] + add)); g[i] = tan_ (std::min (wmax, pif * exp2f_ (o))); }
            }
            struct Svf { float a1, a2, a3; Svf (float g, float R) { a1 = 1 / (1 + g * (g + R)); a2 = g * a1; a3 = g * a2; } };
            static inline void svf (const Svf& f, float x, float& i1, float& i2, float& bp, float& lp)
            { const float v3 = x - i2; bp = f.a1 * i1 + f.a2 * v3; lp = i2 + f.a2 * i1 + f.a3 * v3; i1 = lim (2 * bp - i1); i2 = lim (2 * lp - i2); }

            // ladder: every stage bends (the transistor pair), solved with each stage's slope from its last state; the sum at the input is bent as a whole
            void ladder (int t, const Coef& c, const float* g, float* L, float* R, int n)
            {
                const float k = c.k, in = 1 + c.a * k * ((t == ladBP || t == ladHP) ? 0.0f : 1.0f), back = (t == ladBP || t == ladHP) ? 0.5f * c.a * (1 + k) : 0.0f;
                if (c.b > 0) for (float* io : { L, R }) for (int i = 0; i < n; ++i) io[i] = (float) (int) (io[i] / c.b + (io[i] < 0 ? -0.5f : 0.5f)) * c.b;
                using namespace spec; const V4 k27 = V4::all (27), k9 = V4::all (9), one = V4::all (1), kk = V4::all (k), three = V4::all (3), zero = V4::all (0), eight = V4::all (8), low8 = V4::all (-8);
                float st[8]; for (int m = 0; m < 4; ++m) for (int h = 0; h < 2; ++h) st[2 * m + h] = s[h][m];
                V4 A = V4::at (st), B = V4::at (st + 4);        // stages 1 and 2, 3 and 4, left and right each
                for (int i = 0; i < n; ++i)
                {
                    const V4 gg = V4::all (g[i]);
                    const V4 xA = least (k9, A * A), pA = k27 + xA, wA = k27 + k9 * xA, iA = one / (wA + gg * pA), aA = pA * iA, vA = wA * iA;      // the stage's slope over 1 + g slope; 1 over it
                    const V4 xB = least (k9, B * B), pB = k27 + xB, wB = k27 + k9 * xB, iB = one / (wB + gg * pB), aB = pB * iB, vB = wB * iB;
                    const V4 a1 = upper (aA), v1 = upper (vA), v3 = upper (vB), S1 = upper (A), S3 = upper (B);                    // from here on lanes 0 and 1 count
                    // every stage is e + G y0, worked out before y0 is known: waiting for one stage after the other is what costs time here
                    const V4 gA = gg * aA, g1 = gg * a1, gB = gg * aB, e1 = S1 + gA * A, gM = gB * g1, e2 = B + g1 * e1, e3 = (S3 + gB * B) + gM * e1, G1 = gA * gg, G2 = g1 * G1, G3 = gM * G1, kv = kk * v3;
                    const V4 x = pair (L[i] * in, R[i] * in), den = one + kv * G3, top = three * den, u = most (least (x - kv * e3, top), zero - top), u2 = u * u, d2 = k27 * (den * den), y0 = u * (d2 + u2) / (den * (d2 + k9 * u2));     // u is held to 3 den, so one division does for both
                    const V4 i0 = A + gg * y0, i1 = e1 + G1 * y0, i2 = e2 + G2 * y0, i3 = e3 + G3 * y0, yA = vA * i0, yB = v1 * i1, yC = vB * i2, yD = v3 * i3;
                    const V4 pq = join (yA, yB), rs = join (yC, yD); A = most (least (pq + pq - A, eight), low8); B = most (least (rs + rs - B, eight), low8);
                    if (t == ladLP4) split (yD, L[i], R[i]); else if (t == ladLP2) split (yB, L[i], R[i]);
                    else { const V4 four = V4::all (4), y = (t == ladBP ? four * (yB - (yC + yC) + yD) : y0 - four * yA + V4::all (6) * yB - four * yC + yD) + V4::all (back) * yD; split (y, L[i], R[i]); }
                }
                A.to (st); B.to (st + 4); for (int m = 0; m < 4; ++m) for (int h = 0; h < 2; ++h) s[h][m] = st[2 * m + h];
            }
            // OTA: each stage bends the difference it follows, so it slews; the fourth dial clips the way back
            void ota (int t, const Coef& c, const float* g, float* L, float* R, int n)
            {
                using namespace spec; const float k = c.k, in = 1 + 0.5f * k, m = 1 + 7 * c.a; const V4 k27 = V4::all (27), k9 = V4::all (9), one = V4::all (1), kk = V4::all (k), three = V4::all (3), low3 = V4::all (-3), bend = V4::all (2.25f), mm = V4::all (m * m);
                float st[8], ds[8]; for (int j = 0; j < 4; ++j) for (int h = 0; h < 2; ++h) { st[2 * j + h] = s[h][j]; ds[2 * j + h] = q[h][j]; }
                V4 A = V4::at (st), B = V4::at (st + 4), dA = V4::at (ds), dB = V4::at (ds + 4), last = pair (z[0][0], z[1][0]);        // stages 1 and 2, 3 and 4, left and right each
                for (int i = 0; i < n; ++i)
                {
                    const V4 gg = V4::all (g[i]);
                    const V4 xA = least (k9, bend * (dA * dA)), pA = gg * (k27 + xA), qA = k27 + k9 * xA, iA = one / (qA + pA), aA = pA * iA, vA = qA * iA * A;       // a = g / (1 + g), v = the state over 1 + g
                    const V4 xB = least (k9, bend * (dB * dB)), pB = gg * (k27 + xB), qB = k27 + k9 * xB, iB = one / (qB + pB), aB = pB * iB, vB = qB * iB * B;
                    const V4 a2 = upper (aA), a4 = upper (aB), aM = a4 * aB, e2 = a2 * vA + upper (vA), e3 = aB * e2 + vB, e4 = (a4 * vB + upper (vB)) + aM * e2, G2 = a2 * aA, G3 = aB * G2, G4 = aM * G2;     // every stage is e + G y0
                    const V4 b2 = least (k9, mm * (last * last)), kf = kk * (k27 + b2) / (k27 + k9 * b2);
                    const V4 u = most (least ((pair (L[i] * in, R[i] * in) - kf * e4) / (one + kf * G4), three), low3), u2 = u * u, y0 = u * (k27 + u2) / (k27 + k9 * u2);
                    const V4 y1 = vA + aA * y0, y2 = e2 + G2 * y0, y3 = e3 + G3 * y0, y4 = e4 + G4 * y0, o = join (y1, y2), w = join (y3, y4);
                    A = o + o - A; B = w + w - B; dA = join (y0 - y1, y1 - y2); dB = join (y2 - y3, y3 - y4); last = y4;
                    if (t == otaLP4) split (y4, L[i], R[i]); else if (t == otaLP2) split (y2, L[i], R[i]);
                    else { const V4 four = V4::all (4); split (t == otaBP ? four * (y2 - (y3 + y3) + y4) : y0 - four * y1 + V4::all (6) * y2 - four * y3 + y4, L[i], R[i]); }
                }
                A.to (st); B.to (st + 4); dA.to (ds); dB.to (ds + 4); split (last, z[0][0], z[1][0]); for (int j = 0; j < 4; ++j) for (int h = 0; h < 2; ++h) { s[h][j] = st[2 * j + h]; q[h][j] = ds[2 * j + h]; }
            }
            void state (int t, const Coef& c, const float* g1, const float* g2, float* L, float* R, int n)
            {
                const float k = c.k, m = c.b, wl = t == stLP ? 1.0f : t == stHP ? 0.0f : t == stNotch ? 1.0f : m <= 0.5f ? 1.0f : 2 - 2 * m, wh = t == stLP ? 0.0f : t == stHP ? 1.0f : t == stNotch ? 1.0f : m >= 0.5f ? 1.0f : 2 * m;
                float* io[2] = { L, R };
                for (int i = 0; i < n; ++i)
                {
                    const Svf f1 (g1[i], k), f2 (g2[i], k);
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        float b, l, x = io[ch][i] * c.gain; svf (f1, x, s[ch][0], s[ch][1], b, l); x = wl * l + wh * (x - k * b - l);
                        svf (f2, x, s[ch][2], s[ch][3], b, l); io[ch][i] = wl * l + wh * (x - k * b - l);
                    }
                }
            }
            void comb (int t, const Coef& c, const float* oct, float fs, float* L, float* R, int n, bool still)
            {
                float* io[2] = { L, R }; float del[kMaxN]; const float mul = t == cbPlus ? fs : 0.5f * fs, dc = 1 - std::exp (-2 * kPi * 5.0f / fs), g = t == cbPlus ? c.k : -c.k;
                if (still) { const float v = mul * exp2f_ (-oct[0]) - c.c; for (int i = 0; i < n; ++i) del[i] = v; } else for (int i = 0; i < n; ++i) del[i] = mul * exp2f_ (-std::min (20.0f, std::max (4.0f, oct[i]))) - c.c;
                for (int ch = 0; ch < 2; ++ch)
                {
                    auto& ln = line[ch]; ln.dirty = true; float lp = z[ch][0], h = z[ch][1];
                    for (int i = 0; i < n; ++i)
                    {
                        float x = io[ch][i]; h += dc * (x - h); x -= h;
                        float w = ln.read (del[i]); if (t == cbPipe) w = (1 - c.b) * w - c.b * ln.read (2 * del[i] + c.c);
                        lp = w + c.a * (lp - w); const float y = lim (x + g * lp); ln.push (std::fabs (y) < 1.0e-15f ? 0.0f : y); io[ch][i] = y * c.gain;
                    }
                    z[ch][0] = lp; z[ch][1] = h;
                }
            }
            // a set of band-passes side by side: body modes, formants
            template <class Freq> void bank (int modes, const Coef& c, Freq&& freq, float* L, float* R, int n, bool still, int every)
            {
                float a1[8] = {}, a2[8] = {}, a3[8] = {}, g[8] = {}; float* io[2] = { L, R };
                for (int i = 0; i < n; ++i)
                {
                    if (i == 0 || (! still && i % every == 0))
                    {
                        freq (i, g); for (int m = modes; m < 8; ++m) g[m] = 0;
                        for (int m = 0; m < 8; ++m) { a1[m] = 1 / (1 + g[m] * (g[m] + c.R[m])); a2[m] = g[m] * a1[m]; a3[m] = g[m] * a2[m]; }
                    }
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        float v[8]; const float x = io[ch][i]; float* i1 = s[ch]; float* i2 = q[ch];
                        for (int m = 0; m < 8; ++m)
                        {
                            const float v3 = x * c.R[m] - i2[m], b = a1[m] * i1[m] + a2[m] * v3, l = i2[m] + a2[m] * i1[m] + a3[m] * v3;
                            i1[m] = std::min (8.0f, std::max (-8.0f, 2 * b - i1[m])); i2[m] = std::min (8.0f, std::max (-8.0f, 2 * l - i2[m])); v[m] = b * c.w[m];
                        }
                        io[ch][i] = lim (((v[0] + v[1]) + (v[2] + v[3])) + ((v[4] + v[5]) + (v[6] + v[7]))) * c.gain;
                    }
                }
            }
            void phaser (int stages, const Coef& c, const float* oct, float pif, float* L, float* R, int n, bool still, int every)
            {
                float al[8] = {}, be[8] = {}, g[8] = {}; float* io[2] = { L, R };
                for (int i = 0; i < n; ++i)
                {
                    if (i == 0 || (! still && i % every == 0))
                    {
                        for (int m = 0; m < 8; ++m) g[m] = tan_ (std::min (kWMax, pif * exp2f_ (std::min (20.0f, std::max (0.0f, oct[i] + c.rat[m])))));
                        for (int m = 0; m < 8; ++m) { const float d = 1 / (1 + g[m]); al[m] = (g[m] - 1) * d; be[m] = 2 * d; }
                    }
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        float A = 1, B = 0; float* ss = s[ch]; for (int m = 0; m < stages; ++m) { B = al[m] * B + be[m] * ss[m]; A *= al[m]; }
                        const float x = io[ch][i]; float y = lim ((x + c.k * B) / (1 - c.k * A));
                        for (int m = 0; m < stages; ++m) { const float o = al[m] * y + be[m] * ss[m]; ss[m] = o + y - ss[m]; y = o; }   // lp = (o + y)/2, s = 2 lp - s
                        io[ch][i] = 0.5f * (x + y) * c.gain;
                    }
                }
            }
            void follow (int ch, float x, float up, float dn) { const float a = std::fabs (x); env[ch] += (a > env[ch] ? up : dn) * (a - env[ch]); }

            // n samples at the rate fs, in place. oct: log2 of the cutoff, per sample
            void run (int t, const Coef& c, const float* oct, bool still, float fs, float* L, float* R, int n, int every)   // every: how often banks work out their cutoffs
            {
                if (t == spShift) { shifted = true; shifter.run (c, oct, fs, L, R, n, keyAt, keyStep); keyAt += keyStep * (float) n; return; }
                const float pif = kPi / fs; float g[kMaxN], g2[kMaxN];
                switch (t)
                {
                    case stWide:
                    {
                        fillG (oct, wide, pif, kWMax, g, n, still); fillG (oct, -wide, pif, kWMax, g2, n, still); float wl, wb, wh; wideWeights (c.b, wl, wb, wh); float* io[2] = { L, R };
                        for (int ch = 0; ch < 2; ++ch)
                        {
                            const float* gc = ch == 0 ? g : g2; float* st = s[ch]; float* x = io[ch];
                            for (int i = 0; i < n; ++i)
                            {
                                const Svf f (gc[i], c.k); float v = x[i] * c.gain;
                                for (int a = 0; a < 4; a += 2) { float b, l; svf (f, v, st[a], st[a + 1], b, l); v = wl * l + wb * c.k * b + wh * (v - c.k * b - l); }
                                x[i] = v;
                            }
                        }
                        break;
                    }
                    case ladLP4: case ladLP2: case ladBP: case ladHP: fillG (oct, c.tune, pif, kPi * 0.25f, g, n, still); ladder (t, c, g, L, R, n); break;
                    case spCrush: fillG (oct, c.tune, pif, kPi * 0.25f, g, n, still); ladder (ladLP4, c, g, L, R, n); break;
                    case otaLP4: case otaLP2: case otaBP: case otaHP: fillG (oct, c.tune, pif, kPi * 0.25f, g, n, still); ota (t, c, g, L, R, n); break;
                    case stLP: case stHP: case stNotch: case stMorph: fillG (oct, -c.a, pif, kWMax, g, n, still); fillG (oct, c.a, pif, kWMax, g2, n, still); state (t, c, g, g2, L, R, n); break;
                    case cbPlus: case cbMinus: case cbPipe: comb (t, c, oct, fs, L, R, n, still); break;
                    case cbBody: bank (8, c, [&] (int i, float* gm) { const float w = pif * exp2f_ (std::min (20.0f, std::max (0.0f, oct[i]))); for (int m = 0; m < 8; ++m) gm[m] = tan_ (std::min (kWMax, w * c.rat[m])); }, L, R, n, still, every); break;
                    case spPh4: phaser (4, c, oct, pif, L, R, n, still, every); break;
                    case spPh8: phaser (8, c, oct, pif, L, R, n, still, every); break;
                    case spPhone:
                    {
                        fillG (oct, -1.5145732f, pif, kWMax, g, n, still); fillG (oct, 1.6780719f, pif, kWMax, g2, n, still); float* io[2] = { L, R }; const float up = 1 - std::exp (-1 / (0.005f * fs)), dn = 1 - std::exp (-1 / (0.05f * fs));
                        for (int i = 0; i < n; ++i) { const Svf f1 (g[i], c.k), f2 (g2[i], c.k); for (int ch = 0; ch < 2; ++ch) { float b, l, x = io[ch][i]; follow (ch, x, up, dn); x = (x + c.a * env[ch] * noise (ch)) * c.gain; svf (f1, x, s[ch][0], s[ch][1], b, l); x = x - c.k * b - l; svf (f2, x, s[ch][2], s[ch][3], b, l); io[ch][i] = l; } }
                        break;
                    }
                    default:   // the vowels
                    {
                        float* io[2] = { L, R };
                        if (t == fmWhisper) { const float up = 1 - std::exp (-1 / (0.003f * fs)), dn = 1 - std::exp (-1 / (0.03f * fs)); for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < n; ++i) { const float x = io[ch][i]; follow (ch, x, up, dn); io[ch][i] = (1 - c.a) * x + c.a * 2.2f * env[ch] * noise (ch); } }
                        if (t == fmGrowl) for (int i = 0; i < n; ++i)   // a slow, uneven beat, as when the false folds join in; and a rougher edge
                        {
                            gph += (28.0f + 9.0f * gjit) / fs; if (gph >= 1) { gph -= 1; gjit = noise (0); }
                            const float w = gph * (1 - gph) * 4, am = 1 - c.a * w * w; for (int ch = 0; ch < 2; ++ch) io[ch][i] = sat (io[ch][i] * c.b) * am / c.b;
                        }
                        const float lo = 1 / kOctSpan; const int p = t - fmAhOh, np = kPathN[p]; const float size = c.rat[0];
                        bank (5, c, [&] (int i, float* gm)
                        {
                            const float x = clip01 ((oct[i] - kOctLo) * lo) * (float) (np - 1); const int j = std::min (np - 2, (int) x); const float f = x - (float) j; const float* a = kLV.v[kPathV[p][j]]; const float* b = kLV.v[kPathV[p][j + 1]];
                            for (int m = 0; m < 5; ++m) gm[m] = tan_ (std::min (kWMax, pif * exp2f_ (a[m] + (b[m] - a[m]) * f + size)));
                        }, L, R, n, still, every);
                    }
                }
            }
        };

        // ---- the same filters as formulas
        inline cd transfer (int t, float reso, float own, float hzCut, double fs, double f)
        {
            const float oct = std::log2 (std::min (22000.0f, std::max (20.0f, hzCut))); const Coef c = makeCoef (t, reso, own, oct, (float) fs); const float pif = kPi / (float) fs;
            const cd zi = std::exp (cd (0, -2 * 3.14159265358979323846 * f / fs)), bil = (1.0 - zi) / (1.0 + zi);   // TPT: s = bil / g
            auto G = [&] (float add, float wmax) { return (double) tan_ (std::min (wmax, pif * exp2f_ (oct + add))); };
            auto lpN = [&] (double g) { return 1.0 / (1.0 + bil / g); };
            struct S3 { cd lp, bp, hp; }; auto sv = [&] (double g, double R) { const cd s = bil / g, d = s * s + R * s + 1.0; return S3 { 1.0 / d, s / d, s * s / d }; };
            if (t <= otaHP || t == spCrush)
            {
                const cd l = lpN (G (c.tune, kPi * 0.25f)), l2 = l * l, l3 = l2 * l, l4 = l2 * l2; const bool lad = t < otaLP4 || t == spCrush; const int m = t == spCrush ? 0 : t & 3; const double k = c.k;
                const double in = lad ? (m >= 2 ? 1.0 : 1 + c.a * k) : 1 + 0.5 * k, back = lad && m >= 2 ? 0.5 * c.a * (1 + k) : 0.0; const cd y0 = in / (1.0 + k * l4);
                return y0 * (m == 0 ? l4 : m == 1 ? l2 : m == 2 ? 4.0 * (l2 - 2.0 * l3 + l4) + back * l4 : 1.0 - 4.0 * l + 6.0 * l2 - 4.0 * l3 + l4 + back * l4);
            }
            if (t == stWide)
            {
                const auto a = sv (G (0.0f, kWMax), c.k); float wl, wb, wh; wideWeights (c.b, wl, wb, wh); const auto one = (double) wl * a.lp + (double) wb * c.k * a.bp + (double) wh * a.hp;
                return (double) c.gain * one * one;
            }
            if (t <= stMorph)
            {
                const auto a = sv (G (-c.a, kWMax), c.k), b = sv (G (c.a, kWMax), c.k); const double m = c.b, wl = t == stHP ? 0.0 : t == stMorph && m > 0.5 ? 2 - 2 * m : 1.0, wh = t == stLP ? 0.0 : t == stMorph && m < 0.5 ? 2 * m : 1.0;
                return (double) c.gain * (wl * a.lp + wh * a.hp) * (wl * b.lp + wh * b.hp);
            }
            if (isDelay (t))
            {
                auto rd = [&] (double del) { del = std::max (2.0, del); const int i = (int) del; const double x = del - i, a = -x * (x - 1) * (x - 2) / 6, b = (x + 1) * (x - 1) * (x - 2) / 2, d = -(x + 1) * x * (x - 2) / 2, e = (x + 1) * x * (x - 1) / 6; return std::pow (zi, i - 1) * (a + zi * (b + zi * (d + zi * e))); };
                const double del = (t == cbPlus ? fs : 0.5 * fs) * exp2f_ (-oct) - c.c, dc = 1 - std::exp (-2 * 3.14159265358979 * 5.0 / fs), g = t == cbPlus ? c.k : -c.k;
                cd w = rd (del); if (t == cbPipe) w = (1.0 - c.b) * w - (double) c.b * rd (2 * del + c.c);
                const cd lp = (1.0 - c.a) / (1.0 - (double) c.a * zi), hp = 1.0 - dc / (1.0 - (1 - dc) * zi); return hp * (double) c.gain / (1.0 - g * w * lp);
            }
            if (t == cbBody) { cd y = 0; for (int m = 0; m < 8; ++m) y += (double) (c.w[m] * c.R[m]) * sv (tan_ (std::min (kWMax, pif * exp2f_ (oct) * c.rat[m])), c.R[m]).bp; return y; }
            if (isFormant (t))
            {
                int a, b; float x; vowelAt (t, oct, a, b, x); cd y = 0; for (int m = 0; m < 5; ++m) y += (double) (c.w[m] * c.R[m]) * sv (tan_ (std::min (kWMax, pif * exp2f_ (kLV.v[a][m] + (kLV.v[b][m] - kLV.v[a][m]) * x + c.rat[m]))), c.R[m]).bp;
                return y * (t == fmWhisper ? 1.0 - c.a : t == fmGrowl ? 1.0 - c.a * 8.0 / 15.0 : 1.0);
            }
            if (t == spShift) { const double a = c.a, p = a * a + (1 - a) * (1 - a); return (double) c.gain * std::sqrt (p / (1 - (double) c.k * c.k * p)); }      // every partial moves, so only the loudness has a meaning; no two turns of the feedback meet at one pitch
            if (t == spPhone) return (double) c.gain * sv (G (-1.5145732f, kWMax), c.k).hp * sv (G (1.6780719f, kWMax), c.k).lp;
            const int n = t == spPh4 ? 4 : 8; cd a = 1; for (int m = 0; m < n; ++m) a *= 2.0 * lpN (tan_ (std::min (kWMax, pif * exp2f_ (oct + c.rat[m])))) - 1.0;
            return 0.5 * (double) c.gain * (1.0 + a / (1.0 - (double) c.k * a));
        }

        // Match level: worked out once from the formulas, at 1 kHz, for pink noise from 20 Hz to 20 kHz; what noise and roughness add is counted in
        struct Match
        {
            float g[kTypes][9][5];
            Match()
            {
                const double ref = power (ladLP4, 0, 0);
                for (int t = 0; t < kTypes; ++t) for (int r = 0; r < 9; ++r) for (int o = 0; o < 5; ++o) g[t][r][o] = (float) std::log2 (std::min (8.0, std::max (0.125, std::sqrt (ref / std::max (1.0e-9, power (t, r / 8.0f, o / 4.0f))))));
            }
            static double power (int t, float r, float o)
            {
                const bool loop = isLoopSat (t) && t != fmGrowl && t != spShift; const float r1 = r; const bool isOta = t >= otaLP4 && t <= otaHP; if (loop) r = std::min (r, isOta ? 0.76f - 0.1f * o : 0.8f - 0.05f * o);   // past this the loop's own bend sets the level, not the formula
                double s = 0; const int n = isDelay (t) ? 1000 : t == spPh4 || t == spPh8 ? 500 : 128;
                if (t == cbBody && r > 0.2f) { const Coef c = makeCoef (t, r, o, std::log2 (1000.0f), 96000.0f); for (int m = 0; m < 8; ++m) s += c.w[m] * c.w[m] * 0.5 * kPi * c.R[m] / (1 + 0.2 * c.R[m]); s /= std::log (1000.0); }   // modes too narrow for a grid: each one's own area
                else { for (int i = 0; i < n; ++i) s += std::norm (transfer (t, r, o, 1000.0f, 96000.0, 20.0 * std::pow (1000.0, (i + 0.5) / n))); s /= n; }
                if (t == fmWhisper) { const double b = 0.35 + 0.65 * o; s *= 1 + 0.45 * b * b / std::max (1.0e-4, (1 - b) * (1 - b)); if (b > 0.985) s = 0.45 * power0 (r); }
                if (t == fmGrowl) { const double d = 0.9 * o, m = 1 - d * 8 / 15; s *= (1 - 2 * d * 8 / 15 + d * d * 128 / 315) / (m * m) * (1 - 0.2 * o); }
                if (t == spPhone) s *= 1 + 0.25 * o * o;
                if (t == spCrush) s *= 1 - 0.58 * o * o * o * (1 - r1 * r1);
                if (t == spPh4 || t == spPh8) s *= 1 + 0.35 * r1;
                if (t < otaLP4) s *= 1 + ((t & 3) < 2 ? -0.22 : (t & 3) == 3 ? 0.3 : 0.0) * o * r1;   // what the bend itself takes or adds, measured
                if (loop && r1 > 0.95f) { const int m = t == spCrush ? 0 : t & 3; const double fat = isOta || t == spCrush ? 0.0 : 0.68 * o, a = isOta ? 1 - 0.5 * o : 1.7; s += a * ( m == 0 ? 1.3 : m == 1 ? 5.0 : m == 2 ? 20.0 * (1 - fat) * (1 - fat) : 20.0 * (0.25 + fat) * (0.25 + fat)); }   // the note it sings, against a sound at -20 dB RMS
                return s;
            }
            static double power0 (float r) { double s = 0; for (int i = 0; i < 160; ++i) { const double k = 1 - 0.35; s += std::norm (transfer (fmWhisper, r, 0, 1000.0f, 96000.0, 20.0 * std::pow (1000.0, (i + 0.5) / 160)) / k); } return s / 160; }
            float at (int t, float r, float o) const
            {
                const float x = clip01 (r) * 8, y = clip01 (o) * 4; const int i = std::min (7, (int) x), j = std::min (3, (int) y); const float u = x - (float) i, v = y - (float) j; const auto& q = g[t];
                return exp2f_ ((q[i][j] * (1 - u) + q[i + 1][j] * u) * (1 - v) + (q[i][j + 1] * (1 - u) + q[i + 1][j + 1] * u) * v);
            }
        };
        inline const Match& match() { static const Match m; return m; }

        struct OwnInfo { const char* name; float lo, hi; const char* unit; int decimals; };
        inline OwnInfo ownInfo (int t)
        {
            if (t <= ladHP) return { "Fat", 0, 100, "%", 0 };
            if (t <= otaHP) return { "Clip", 0, 100, "%", 0 };
            if (t < stMorph) return { "Split", 0, 3, "oct", 2 };
            switch (t)
            {
                case stMorph: case stWide: return { "Morph", 0, 100, "%", 0 };     case cbPlus: case cbMinus: return { "Damp", 0, 100, "%", 0 };
                case cbBody: return { "Material", 0, 100, "%", 0 };   case cbPipe: return { "Open end", 0, 100, "%", 0 };
                case fmAhOh: case fmEeOo: return { "Size", -12, 12, "st", 1 }; case fmWhisper: return { "Breath", 0, 100, "%", 0 }; case fmGrowl: return { "Rough", 0, 100, "%", 0 };
                case spPh4: case spPh8: return { "Spread", 0, 100, "%", 0 }; case spCrush: return { "Bits", 16, 2, "", 1 }; case spShift: return { "Direction", 0, 100, "%", 0 };      // 0 down, 50 both, 100 up
                default: return { "Noise", 0, 100, "%", 0 };
            }
        }
    }

    struct Filters
    {
        struct Set { int type = 0; bool on = false; float cutoffHz = 20000, reso = 0, driveDb = 0, own = 0, mix = 1, pan = 0, levelDb = 0, keyOct = 0, spread = 0; };   // reso, own, mix 0..1; pan -1..1; keyOct: octaves the shifter's shift moves by with the key (nothing else reads it)

        void prepare (double sampleRate) { sr = sampleRate; (void) flt::match(); (void) flt::Shifter::taps(); for (auto& s : sec) for (auto& u : s.u) u.prepare (sr); reset(); }
        void reset() { for (auto& s : sec) s.clear(); cur = 0; fade = 0; fresh = true; have = false; }

        void set (const Set& f1, const Set& f2, int routing, float balance, int oversample, bool matchLevel)
        {
            const Set* f[2] = { &f1, &f2 }; want.route = std::min (2, std::max (0, routing));
            int fac = oversample >= 8 ? 8 : oversample >= 4 ? 4 : oversample >= 2 ? 2 : 1; while (fac > 2 && sr * fac > 400000.0) fac /= 2;
            for (int i = 0; i < 2; ++i)
            {
                const Set& s = *f[i]; auto& t = tgt[i]; const int ty = std::min (flt::kTypes - 1, std::max (0, s.type));
                const bool bend = s.driveDb > 0.01f || (have && want.type[i] == ty && want.over[i] > 1 && ! flt::isLoopSat (ty));   // once a drive has been used the note stays oversampled
                want.type[i] = ty; want.on[i] = s.on; want.over[i] = ! s.on ? 1 : flt::isLoopSat (ty) ? std::max (2, fac) : bend ? fac : 1;
                if (! s.on) continue;       // off: nothing to work out, and nothing to run
                t.oct = std::log2 (std::min (20000.0f, std::max (20.0f, fin (s.cutoffHz, 20000)))); t.reso = flt::clip01 (fin (s.reso, 0)); t.drive = std::min (24.0f, std::max (0.0f, fin (s.driveDb, 0))); t.own = flt::clip01 (fin (s.own, 0));
                t.spread = ty == flt::stWide ? flt::clip01 (fin (s.spread, 0)) : 0.0f;      // full: an octave up on the left, an octave down on the right
                t.key = ty == flt::spShift && s.keyOct != 0 ? std::exp2 (std::min (6.0f, std::max (-8.0f, fin (s.keyOct, 0)))) : 1.0f;
                const float m = flt::clip01 (fin (s.mix, 1)), lv = std::exp2 (std::min (12.0f, std::max (-60.0f, fin (s.levelDb, 0))) * 0.16609640f), p = std::min (1.0f, std::max (-1.0f, fin (s.pan, 0)));
                t.dry = 1 - m; t.wet = m * (matchLevel ? flt::match().at (ty, t.reso, t.own) : 1.0f); t.gL = lv * std::min (1.0f, 1 - p); t.gR = lv * std::min (1.0f, 1 + p);
            }
            bal = flt::clip01 (fin (balance, 0.5f)); have = true;
        }

        // in2 may be null (nothing is sent to filter 2). cutMod: octaves per sample, may be null. Any n.
        void process (const float* in1L, const float* in1R, const float* in2L, const float* in2R, const float* cutMod1, const float* cutMod2, float* outL, float* outR, int n)
        {
            for (int a = 0; a < n; a += 64)
            {
                const int m = std::min (64, n - a);
                chunk (in1L + a, in1R + a, in2L ? in2L + a : nullptr, in2R ? in2R + a : nullptr, cutMod1 ? cutMod1 + a : nullptr, cutMod2 ? cutMod2 + a : nullptr, outL + a, outR + a, m);
            }
        }

        // What the window draws: dB at each frequency, with Mix and Level, without Drive, pan and Match level. oversample as in set()
        static void response (const Set& s, double sampleRate, const float* hz, float* db, int n, int oversample = 2)
        {
            const int t = std::min (flt::kTypes - 1, std::max (0, s.type)); const double fs = sampleRate * (flt::isLoopSat (t) ? std::max (2, oversample) : s.driveDb > 0.01f ? oversample : 1);
            for (int i = 0; i < n; ++i)
            {
                const auto h = (double) (1 - s.mix) + (double) s.mix * flt::transfer (t, s.reso, s.own, t == flt::stWide ? s.cutoffHz * std::pow (2.0f, s.spread) : s.cutoffHz, fs, std::min ((double) hz[i], sampleRate * 0.499));
                db[i] = std::max (-120.0f, (float) (10 * std::log10 (std::norm (h) + 1.0e-14)) + s.levelDb);
            }
        }

    private:
        struct Shape { int type[2] = { 0, 0 }, over[2] = { 1, 1 }, route = 0; bool on[2] = { false, false };
            bool operator== (const Shape& o) const { return route == o.route && same (o, 0) && same (o, 1); }
            bool same (const Shape& o, int i) const { return on[i] == o.on[i] && (! on[i] || (type[i] == o.type[i] && over[i] == o.over[i])); } };
        struct Dials { float oct = 14, reso = 0, drive = 0, own = 0, dry = 0, wet = 1, gL = 1, gR = 1, key = 1, spread = 0; };
        struct Section
        {
            Shape sh; flt::Unit u[2]; Dials now[2]; float lastOct[2] = { 14, 14 }, bal = 0.5f;
            void clear() { for (auto& x : u) x.clear(); }

            void unit (int i, const Dials& t, const float* cm, double rate, bool align, float* L, float* R, int n)
            {
                using namespace flt; auto& un = u[i]; Dials& p = now[i]; const int fac = sh.on[i] ? sh.over[i] : 1;
                if (! sh.on[i]) { if (align) roundTrip (un, sh.over[1 - i], L, R, n); p = t; lastOct[i] = t.oct; return; }
                float oL[kMaxN], oR[kMaxN], oc[kMaxN], dL[kMaxN], dR[kMaxN]; float *pL = L, *pR = R; const int N = n * fac; const float fs = (float) rate * (float) fac;
                if (fac > 1) { un.over.up (L, R, oL, oR, n, fac); pL = oL; pR = oR; }
                const float inv = 1.0f / (float) n, invN = 1.0f / (float) N; const bool still = cm == nullptr && p.oct == t.oct && lastOct[i] == t.oct;
                if (still) spec::fill (oc, N, t.oct);
                else { float prev = lastOct[i]; const float fi = 1.0f / (float) fac; for (int j = 0; j < n; ++j) { float o = p.oct + (t.oct - p.oct) * (float) (j + 1) * inv + (cm ? cm[j] : 0.0f); if (! (std::fabs (o) < 40.0f)) o = t.oct; o = std::min (14.43f, std::max (kOctLo, o)); for (int k = 0; k < fac; ++k) oc[j * fac + k] = prev + (o - prev) * (float) (k + 1) * fi; prev = o; } lastOct[i] = prev; }
                const bool dry = p.dry > 0 || t.dry > 0; if (dry) { std::memcpy (dL, pL, sizeof (float) * (size_t) N); std::memcpy (dR, pR, sizeof (float) * (size_t) N); }
                const bool moving = p.reso != t.reso || p.own != t.own || p.drive != t.drive || p.spread != t.spread || (! still && (sh.type[i] == cbBody || isFormant (sh.type[i]) || isDelay (sh.type[i]))); const int step = moving ? 8 * fac : N;
                un.keyAt = p.key; un.keyStep = (t.key - p.key) * invN;
                for (int a = 0; a < N; a += step)
                {
                    const int m = std::min (step, N - a); const float x = (float) (a + m) * invN, dr = p.drive + (t.drive - p.drive) * x;
                    if (p.drive > 0 || t.drive > 0)
                    {
                        const float d0 = p.drive + (t.drive - p.drive) * (float) a * invN; const float g0 = std::exp2 (d0 * 0.16609640f), g1 = std::exp2 (dr * 0.16609640f), im = 1.0f / (float) m;
                        for (int j = 0; j < m; ++j) { const float f = (float) (j + 1) * im, g = g0 + (g1 - g0) * f, w = std::min (1.0f, (d0 + (dr - d0) * f) * (1.0f / 3.0f)), c = 0.25f / sat (0.25f * g); pL[a + j] += w * (c * sat (g * pL[a + j]) - pL[a + j]); pR[a + j] += w * (c * sat (g * pR[a + j]) - pR[a + j]); }
                    }
                    un.wide = p.spread + (t.spread - p.spread) * x;
                    const Coef c = makeCoef (sh.type[i], p.reso + (t.reso - p.reso) * x, p.own + (t.own - p.own) * x, oc[a + m / 2], fs);
                    un.run (sh.type[i], c, oc + a, still, fs, pL + a, pR + a, m, cm ? 1 : 4);
                }
                if (p.wet == t.wet && ! dry) { if (t.wet != 1) { spec::scale (pL, N, t.wet, t.wet); spec::scale (pR, N, t.wet, t.wet); } }
                else for (int j = 0; j < N; ++j) { const float x = (float) (j + 1) * invN, w = p.wet + (t.wet - p.wet) * x, d = p.dry + (t.dry - p.dry) * x; pL[j] = pL[j] * w + (dry ? dL[j] * d : 0.0f); pR[j] = pR[j] * w + (dry ? dR[j] * d : 0.0f); }
                if (fac > 1) { un.over.down (oL, oR, L, R, n, fac); } else if (align) roundTrip (un, sh.over[1 - i], L, R, n);
                spec::scale (L, n, p.gL, t.gL); spec::scale (R, n, p.gR, t.gR);
                p = t; un.flushAll (fac > 1 ? fac : align ? sh.over[1 - i] : 1);
            }
            static void roundTrip (flt::Unit& un, int fac, float* L, float* R, int n) { float a[flt::kMaxN], b[flt::kMaxN]; un.over.up (L, R, a, b, n, fac); un.over.down (a, b, L, R, n, fac); }   // the same delay as the oversampled neighbour, so that the two add up in phase

            void run (const Dials* t, float bal1, const float* cm1, const float* cm2, double rate, const float* aL, const float* aR, const float* bL, const float* bR, float* oL, float* oR, int n)
            {
                float xL[64], xR[64], yL[64], yR[64]; const float b0 = bal, inv = 1.0f / (float) n; bal = bal1;
                if (! sh.on[0] && ! sh.on[1] && b0 == 0.5f && bal1 == 0.5f && sh.route != 2) { for (int j = 0; j < n; ++j) { oL[j] = aL[j] + (bL ? bL[j] : 0.0f); oR[j] = aR[j] + (bR ? bR[j] : 0.0f); } for (int i = 0; i < 2; ++i) { now[i] = t[i]; lastOct[i] = t[i].oct; } return; }
                const int f0 = sh.on[0] ? sh.over[0] : 1, f1 = sh.on[1] ? sh.over[1] : 1; const bool al0 = f1 > 1 && f0 == 1, al1 = f0 > 1 && f1 == 1;
                if (sh.route == 0)
                {
                    std::memcpy (xL, aL, sizeof (float) * (size_t) n); std::memcpy (xR, aR, sizeof (float) * (size_t) n); unit (0, t[0], cm1, rate, false, xL, xR, n);
                    const bool middle = b0 == 0.5f && bal1 == 0.5f;           // both filters whole: nothing to weigh
                    if (middle && ! bL && ! bR) { std::memcpy (yL, xL, sizeof (float) * (size_t) n); std::memcpy (yR, xR, sizeof (float) * (size_t) n); }
                    else if (middle) { spec::sum (xL, bL, yL, n); spec::sum (xR, bR, yR, n); }
                    else for (int j = 0; j < n; ++j) { const float b = b0 + (bal1 - b0) * (float) (j + 1) * inv, h = b > 0.5f ? 2 - 2 * b : 1.0f; yL[j] = aL[j] + h * (xL[j] - aL[j]) + (bL ? bL[j] : 0.0f); yR[j] = aR[j] + h * (xR[j] - aR[j]) + (bR ? bR[j] : 0.0f); }
                    unit (1, t[1], cm2, rate, false, yL, yR, n);
                    if (middle) { std::memcpy (oL, yL, sizeof (float) * (size_t) n); std::memcpy (oR, yR, sizeof (float) * (size_t) n); return; }
                    for (int j = 0; j < n; ++j) { const float b = b0 + (bal1 - b0) * (float) (j + 1) * inv, h = b < 0.5f ? 2 * b : 1.0f; oL[j] = xL[j] + h * (yL[j] - xL[j]); oR[j] = xR[j] + h * (yR[j] - xR[j]); }
                    return;
                }
                const bool lr = sh.route == 2;
                for (int j = 0; j < n; ++j) { const float l = bL ? bL[j] : 0.0f, r = bR ? bR[j] : 0.0f; if (lr) { xL[j] = aL[j] + l; xR[j] = 0; yL[j] = 0; yR[j] = aR[j] + r; } else { xL[j] = aL[j]; xR[j] = aR[j]; yL[j] = l; yR[j] = r; } }
                unit (0, t[0], cm1, rate, al0, xL, xR, n); unit (1, t[1], cm2, rate, al1, yL, yR, n);
                for (int j = 0; j < n; ++j) { const float b = b0 + (bal1 - b0) * (float) (j + 1) * inv, ga = std::min (1.0f, 2 - 2 * b), gb = std::min (1.0f, 2 * b); oL[j] = ga * xL[j] + gb * yL[j]; oR[j] = ga * xR[j] + gb * yR[j]; }
            }
        };
        static float fin (float x, float d) { return std::fabs (x) < 1.0e9f ? x : d; }

        void chunk (const float* aL, const float* aR, const float* bL, const float* bR, const float* cm1, const float* cm2, float* oL, float* oR, int n)
        {
            if (fresh) { fresh = false; auto& s = sec[cur]; s.sh = want; for (int i = 0; i < 2; ++i) { s.now[i] = tgt[i]; s.lastOct[i] = tgt[i].oct + firstMod (i ? cm2 : cm1); } s.bal = bal; }
            else if (fade <= 0 && ! (want == sec[cur].sh))
            {
                for (int i = 0; i < 2; ++i) held[i] = sec[cur].now[i];
                heldBal = sec[cur].bal; cur ^= 1; auto& s = sec[cur]; s.clear(); s.sh = want; for (int i = 0; i < 2; ++i) { s.now[i] = tgt[i]; s.lastOct[i] = tgt[i].oct + firstMod (i ? cm2 : cm1); } s.bal = bal; fade = fadeLen = (int) (0.010 * sr);
            }
            if (fade <= 0) { sec[cur].run (tgt, bal, cm1, cm2, sr, aL, aR, bL, bR, oL, oR, n); return; }
            float nL[64], nR[64], pL[64], pR[64]; sec[cur].run (tgt, bal, cm1, cm2, sr, aL, aR, bL, bR, nL, nR, n); sec[cur ^ 1].run (held, heldBal, cm1, cm2, sr, aL, aR, bL, bR, pL, pR, n);
            for (int j = 0; j < n; ++j) { const float x = 1.0f - (float) std::max (0, fade - j) / (float) fadeLen; oL[j] = pL[j] + x * (nL[j] - pL[j]); oR[j] = pR[j] + x * (nR[j] - pR[j]); }
            fade -= n;
        }
        static float firstMod (const float* m) { return m && std::fabs (m[0]) < 20.0f ? m[0] : 0.0f; }

        double sr = 48000; Section sec[2]; Dials tgt[2], held[2]; Shape want; float bal = 0.5f, heldBal = 0.5f; int cur = 0, fade = 0, fadeLen = 1; bool fresh = true, have = false;
    };
}
