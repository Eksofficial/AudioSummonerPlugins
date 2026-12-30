#pragma once

// Pestilence: small building blocks (no JUCE). Random numbers, noise, filters, a four-mode surface body, decaying
// exciters, chirps and a harmonic wing oscillator. Everything is preallocated or plain state, so nothing here
// allocates while the audio runs.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace pst
{
    constexpr double kPi = 3.14159265358979323846, kTau = 2.0 * kPi;
    constexpr int kMaxCh = 8;   // kit slots: L R C LFE Ls Rs Lsr Rsr

    template <class T> inline T clampv (T x, T a, T b) { return x < a ? a : (x > b ? b : x); }
    inline double sstep (double x) { x = clampv (x, 0.0, 1.0); return x * x * (3.0 - 2.0 * x); }
    inline double lerp (double a, double b, double t) { return a + (b - a) * t; }
    inline double coefFor (double seconds, double rate) { return 1.0 - std::exp (-1.0 / std::max (1.0e-6, seconds * rate)); }

    // fast audio-rate noise and uniform numbers (an LCG); deterministic from its seed
    // audio noise (operator()) is scaled by sqrt (rate / 48 kHz): its density per hertz, and so the level of every filtered
    // noise, is then the same at any sample rate (white noise spreads the same power over a wider band at 96 kHz)
    struct Noise
    {
        std::uint32_t s = 1; double amp = 1.0 / 2147483648.0;
        void seed (std::uint32_t v) { s = v ? v : 0x2545f491u; for (int i = 0; i < 3; ++i) next(); }
        void rate (double sr) { amp = std::sqrt (std::max (1000.0, sr) / 48000.0) / 2147483648.0; }
        inline std::uint32_t next() { s = s * 1664525u + 1013904223u; return s; }
        inline double operator()() { return (double) (std::int32_t) next() * amp; }   // -1..1 at 48 kHz
        inline double uni() { return (double) (next() >> 8) * (1.0 / 16777216.0); }                      // 0..1
        inline double range (double a, double b) { return a + (b - a) * uni(); }
        inline double logRange (double a, double b) { return a * std::pow (b / a, uni()); }
        // seconds to the next event of a Poisson stream with rate r per second (large when r is 0)
        inline double expWait (double r) { return r > 1.0e-6 ? -std::log (std::max (1.0e-9, uni())) / r : 1.0e9; }
    };

    // a hash of two numbers into 0..1, for stable per-agent traits
    inline double hash01 (std::uint32_t a, std::uint32_t b)
    {
        std::uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
        h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
        return (double) (h >> 8) * (1.0 / 16777216.0);
    }

    // trapezoidal state-variable filter
    struct Svf
    {
        double ic1 = 0, ic2 = 0, a1 = 1, a2 = 0, a3 = 0, k = 1, v1 = 0, v2 = 0;
        void set (double sr, double f, double q)
        {
            const double g = std::tan (kPi * clampv (f, 10.0, sr * 0.45) / sr);
            k = 1.0 / std::max (0.05, q); a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        void clear() { ic1 = ic2 = v1 = v2 = 0.0; }
        inline void tick (double v0)
        {
            const double v3 = v0 - ic2;
            v1 = a1 * ic1 + a2 * v3; v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
        }
        inline double bp (double x) { tick (x); return k * v1; }   // unity gain at the centre
        inline double lp (double x) { tick (x); return v2; }
        inline double hp (double x) { tick (x); return x - k * v1 - v2; }
    };

    struct OnePole
    {
        double a = 1, y = 0;
        void setHz (double sr, double f) { a = 1.0 - std::exp (-kTau * clampv (f, 1.0, sr * 0.49) / sr); }
        inline double lp (double x) { y += a * (x - y); return y; }
        inline double hp (double x) { y += a * (x - y); return x - y; }
    };

    // ---------- surfaces: the small bodies that claws, legs and wings strike ----------
    enum Surface { sfStone = 0, sfWood, sfEarth, sfLeaves, sfMetal, sfBone, kNumSurfaces };
    struct SurfaceInfo { const char* name; double f[4], t60[4], w[4]; double click, clickHz, crunch; };
    inline const SurfaceInfo& surfaceInfo (int s)
    {
        // modes from small plates and chips of each material (frequency Hz, ring time s, weight); click: how much of the
        // bare contact noise is heard and how bright it is; crunch: extra noise per contact (dry leaves)
        static const SurfaceInfo S[kNumSurfaces] =
        {
            { "Stone",  { 1850, 3150, 4720, 7350 }, { 0.016, 0.012, 0.009, 0.006 }, { 1.0, 0.8, 0.6, 0.45 }, 0.55, 5200, 0.0 },
            { "Wood",   {  640, 1420, 2330, 3720 }, { 0.040, 0.028, 0.020, 0.014 }, { 1.0, 0.75, 0.5, 0.35 }, 0.30, 3600, 0.0 },
            { "Earth",  {  190,  430,  910, 1760 }, { 0.008, 0.006, 0.005, 0.004 }, { 1.0, 0.7, 0.45, 0.3 },  0.25, 1700, 0.10 },
            { "Leaves", { 2450, 4150, 6080, 8850 }, { 0.006, 0.005, 0.004, 0.003 }, { 0.6, 0.6, 0.5, 0.4 },   0.45, 6000, 0.85 },
            { "Metal",  { 1240, 3470, 6110, 9280 }, { 0.300, 0.220, 0.160, 0.110 }, { 1.0, 0.7, 0.5, 0.35 },  0.20, 7000, 0.0 },
            { "Bone",   { 1130, 2530, 4310, 6720 }, { 0.045, 0.030, 0.020, 0.012 }, { 1.0, 0.8, 0.55, 0.4 },  0.35, 4800, 0.0 },
        };
        return S[clampv (s, 0, kNumSurfaces - 1)];
    }
    inline const char* const* surfaceNames() { static const char* const n[] = { "Stone", "Wood", "Earth", "Leaves", "Metal", "Bone" }; return n; }

    // four two-pole resonators struck by a force; set() takes the surface, a contact-place jitter and the sample rate
    struct Modes4
    {
        double c1[4] {}, c2[4] {}, g[4] {}, y1[4] {}, y2[4] {};
        void clear() { for (int k = 0; k < 4; ++k) y1[k] = y2[k] = 0.0; }
        void set (const SurfaceInfo& s, double jitter, double sr)
        {
            for (int k = 0; k < 4; ++k)
            {
                const double f = clampv (s.f[k] * jitter * (1.0 + 0.04 * k * (jitter - 1.0)), 30.0, sr * 0.45);
                const double r = std::exp (-6.9078 / (s.t60[k] * sr));
                c1[k] = 2.0 * r * std::cos (kTau * f / sr); c2[k] = -r * r;
                g[k] = s.w[k] * (1.0 - r) * 2.0;   // roughly equal peak for every ring time
            }
        }
        inline double run (double x)
        {
            double out = 0.0;
            for (int k = 0; k < 4; ++k)
            {
                const double y = c1[k] * y1[k] + c2[k] * y2[k] + x * g[k];
                y2[k] = y1[k]; y1[k] = y; out += y;
            }
            return out;
        }
    };

    // a decaying exciter: kick() adds energy, the output is noise (or the bare envelope) times it, falling each sample
    struct Burst
    {
        double e = 0.0, k = 0.99;
        inline void kick (double amp, double decaySamples) { e += amp; k = std::exp (-1.0 / std::max (1.0, decaySamples)); }
        inline double noise (Noise& n) { const double y = e * n(); e *= k; return y; }
        inline double env() { const double y = e; e *= k; return y; }
        void clear() { e = 0.0; }
    };

    // a swept sine (exponential sweep) under a Hann window, with optional FM: squeaks, bat calls, bubbles
    struct Chirp
    {
        double ph = 0, mph = 0, f = 0, fmul = 1, amp = 0, pos = 1, step = 0, ratio = 0, index = 0, sr = 48000;
        bool busy() const { return pos < 1.0; }
        void start (double rate, double f0, double f1, double seconds, double a, double modRatio = 0.0, double modIndex = 0.0)
        {
            sr = rate; const double n = std::max (8.0, seconds * sr);
            f = f0; fmul = std::pow (std::max (1.0, f1) / std::max (1.0, f0), 1.0 / n);
            amp = a; pos = 0.0; step = 1.0 / n; ratio = modRatio; index = modIndex; ph = 0; mph = 0;
        }
        inline double run()
        {
            if (pos >= 1.0) return 0.0;
            const double w = 0.5 - 0.5 * std::cos (kTau * pos);
            double y;
            if (index > 0.0) { mph += f * ratio / sr; mph -= std::floor (mph); y = std::sin (kTau * ph + index * std::sin (kTau * mph)); }
            else y = std::sin (kTau * ph);
            ph += f / sr; ph -= std::floor (ph);
            f *= fmul; pos += step;
            if (f > sr * 0.45) pos = 1.0;
            return y * w * amp;
        }
    };

    // a wingbeat: a rotating phasor (cos, sin) with its rate set once a block; harmonics come from Chebyshev
    // polynomials of the cosine, so they are band-limited and cost a few multiplies
    struct Wing
    {
        double c = 1, s = 0, rc = 1, rs = 0, hz = 0;
        void setHz (double f, double sr)
        {
            hz = f; const double w = kTau * clampv (f, 0.0, sr * 0.08) / sr;
            rc = std::cos (w); rs = std::sin (w);
            const double m = 1.0 / std::sqrt (c * c + s * s); c *= m; s *= m;   // keep the radius at 1
        }
        void phase (double p) { c = std::cos (kTau * p); s = std::sin (kTau * p); }
        inline void tick() { const double nc = c * rc - s * rs; s = c * rs + s * rc; c = nc; }
        // sum of a1 cos(t) + a2 cos(2t) + ... + a6 cos(6t)
        inline double harm (const double* a) const
        {
            const double x = c; double t0 = 1.0, t1 = x, y = a[0] * x;
            for (int k = 1; k < 6; ++k) { const double t2 = 2.0 * x * t1 - t0; y += a[k] * t2; t0 = t1; t1 = t2; }
            return y;
        }
    };

    // a fractional delay line (power of two, linear interpolation) for the Doppler path of a voice
    struct Delay
    {
        std::vector<float> b; unsigned m = 0, w = 0;
        void init (int maxLen) { unsigned n = 16; while (n < (unsigned) maxLen + 4) n <<= 1; b.assign (n, 0.0f); m = n - 1; w = 0; }
        void clear() { std::fill (b.begin(), b.end(), 0.0f); w = 0; }
        inline void write (double x) { b[w & m] = (float) x; ++w; }
        inline double read (double d) const
        {
            const double p = (double) w - 1.0 - d, fl = std::floor (p);
            const unsigned i = (unsigned) (long long) fl; const double f = p - fl;
            const double a = b[i & m]; return a + ((double) b[(i + 1) & m] - a) * f;
        }
        double maxDelay() const { return (double) m - 4.0; }
    };
}
