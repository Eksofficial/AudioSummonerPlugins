#pragma once

// Forged: shared building blocks (no JUCE). Random numbers, filters, resonator banks, delay lines carved from a
// preallocated arena, the speaker layouts, the panner and the motion paths.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace fgd
{
    constexpr double kPi = 3.14159265358979323846, kTau = 2.0 * kPi, kDeg = kPi / 180.0;
    constexpr int kCR = 16;        // control rate: filters, gains and models update every 16 samples
    constexpr int kMaxCh = 8;      // kit slots: L R C LFE Ls Rs Lsr Rsr

    template <class T> inline T clampv (T x, T a, T b) { return x < a ? a : (x > b ? b : x); }
    inline double sstep (double x) { x = clampv (x, 0.0, 1.0); return x * x * (3.0 - 2.0 * x); }
    inline double mtof (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }
    inline double lerp (double a, double b, double t) { return a + (b - a) * t; }

    // mulberry32: construction-time randomness, seeded per trigger
    struct Rng
    {
        std::uint32_t s = 1;
        Rng() = default;
        explicit Rng (std::uint32_t seed) : s (seed) {}
        void seed (std::uint32_t v) { s = v; }
        double next()
        {
            s += 0x6D2B79F5u; std::uint32_t t = s;
            t = (t ^ (t >> 15)) * (t | 1u);
            t ^= t + (t ^ (t >> 7)) * (t | 61u);
            return (double) (t ^ (t >> 14)) / 4294967296.0;
        }
        double sym() { return next() * 2.0 - 1.0; }
        double range (double a, double b) { return a + (b - a) * next(); }
        std::uint32_t u32() { return (std::uint32_t) (next() * 4294967296.0); }
    };

    // audio-rate noise: a fast LCG, -k..k. k = sqrt (sr / 48000) keeps the noise's spectral density (its level per hertz) the
    // same at every sample rate, so a filtered or modal-driven noise sounds as loud at 192 kHz as at 44.1 kHz
    struct Noise
    {
        std::uint32_t s = 1; double k = 1.0;
        void seed (std::uint32_t v) { s = v ? v : 1u; }
        void setRate (double sr) { k = std::sqrt (std::max (1000.0, sr) / 48000.0); }
        inline double operator()() { s = s * 1664525u + 1013904223u; return ((double) s / 2147483648.0 - 1.0) * k; }
    };

    // a lock-free triple buffer: one writer thread publishes whole values, one reader thread takes the newest
    template <class T>
    struct TripleBuffer
    {
        T buf[3];
        std::atomic<int> mid { 1 };   // index of the middle slot; bit 4 = fresh
        int back = 0, front = 2;
        T& writeSlot() { return buf[back]; }
        void publish() { back = mid.exchange (back | 4) & 3; }
        bool take()    // reader: true when a newer value is in front()
        {
            if ((mid.load (std::memory_order_relaxed) & 4) == 0) return false;
            front = mid.exchange (front) & 3; return true;
        }
        const T& frontSlot() const { return buf[front]; }
    };

    // asymmetric saturation that turns into odd-harmonic folding when pushed (the prototype's "Grit"). Since 0.4.0 it is
    // blended in with the amount (a quiet signal passes at unity, a low Grit only rounds the loudest peaks) and drives
    // less hard: 0.3.0's curve put every layer with Grit 0.2 or more well into clipping
    inline double sat (double x, double a)
    {
        if (a < 0.005) return x;
        const double g = 1.0 + a * a * 10.0, b = 0.3 * a, tb = std::tanh (b);
        double y = (std::tanh (g * x + b) - tb) / (g * (1.0 - tb * tb));
        if (a > 0.6) { const double f = (a - 0.6) * 2.5; y += f * 0.3 * std::sin (3.1 * y); }
        const double mix = std::min (1.0, a * 2.0);
        return x + (y - x) * mix;
    }

    struct SVF   // trapezoidal state-variable filter
    {
        double ic1 = 0, ic2 = 0, a1 = 1, a2 = 0, a3 = 0, k = 1, v1 = 0, v2 = 0;
        void set (double sr, double f, double q)
        {
            const double g = std::tan (kPi * clampv (f, 10.0, sr * 0.48) / sr);
            k = 1.0 / q; a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        void clear() { ic1 = ic2 = v1 = v2 = 0.0; }
        inline void tick (double v0)
        {
            const double v3 = v0 - ic2;
            v1 = a1 * ic1 + a2 * v3; v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
        }
        inline double bp (double x) { tick (x); return k * v1; }
        inline double lp (double x) { tick (x); return v2; }
        inline double hp (double x) { tick (x); return x - k * v1 - v2; }
    };

    struct Biq
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void hp (double sr, double f, double q)
        {
            const double w = kTau * clampv (f, 10.0, sr * 0.45) / sr, c = std::cos (w), a = std::sin (w) / (2.0 * q), n = 1.0 / (1.0 + a);
            b0 = (1.0 + c) / 2.0 * n; b1 = -(1.0 + c) * n; b2 = b0; a1 = -2.0 * c * n; a2 = (1.0 - a) * n;
        }
        void lp (double sr, double f, double q)
        {
            const double w = kTau * clampv (f, 10.0, sr * 0.45) / sr, c = std::cos (w), a = std::sin (w) / (2.0 * q), n = 1.0 / (1.0 + a);
            b0 = (1.0 - c) / 2.0 * n; b1 = (1.0 - c) * n; b2 = b0; a1 = -2.0 * c * n; a2 = (1.0 - a) * n;
        }
        void clear() { z1 = z2 = 0.0; }
        inline double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    };

    struct OnePole   // y += a (x - y)
    {
        double a = 1, y = 0;
        void setHz (double sr, double f) { a = 1.0 - std::exp (-kTau * clampv (f, 1.0, sr * 0.49) / sr); }
        inline double lp (double x) { y += a * (x - y); return y; }
        inline double hp (double x) { y += a * (x - y); return x - y; }
    };

    // ---------- memory: every delay line comes from a per-voice (or per-engine) arena sized at prepare ----------
    struct Arena
    {
        std::vector<float> mem;
        size_t used = 0;
        void reserve (size_t n) { mem.assign (n, 0.0f); used = 0; }
        void reset() { used = 0; }
        float* take (size_t n)
        {
            if (used + n > mem.size()) return nullptr;
            float* p = mem.data() + used; used += n;
            std::memset (p, 0, n * sizeof (float));
            return p;
        }
    };

    struct DelayLine   // power-of-two fractional delay (linear interpolation); silent if the arena ran out
    {
        float* b = nullptr; unsigned m = 0, w = 0;
        bool init (Arena& a, double maxLen)
        {
            unsigned n = 2; while (n < (unsigned) maxLen + 4) n <<= 1;
            b = a.take (n); m = n - 1; w = 0; return b != nullptr;
        }
        inline void write (double x) { if (b) b[w & m] = (float) x; ++w; }
        inline double read (double d) const
        {
            if (! b) return 0.0;
            const double p = (double) w - 1.0 - d; const double fl = std::floor (p);
            const unsigned i = (unsigned) (long long) fl; const double f = p - fl;
            const double a = b[i & m]; return a + ((double) b[(i + 1) & m] - a) * f;
        }
    };

    struct Allpass   // fixed-length Schroeder allpass
    {
        float* b = nullptr; int n = 0, i = 0;
        bool init (Arena& a, int len) { n = std::max (2, len); b = a.take ((size_t) n); i = 0; return b != nullptr; }
        inline double run (double x, double g)
        {
            if (! b) return x;
            const double d = b[i], y = d - g * x; b[i] = (float) (x + g * y);
            if (++i >= n) i = 0;
            return y;
        }
    };

    // ---------- modal bank: complex (rotation) resonators driven by a force ----------
    // Each mode is a mass-spring: a force F (newtons, per sample) moves it; v is its displacement (metres) and u its
    // velocity divided by its angular frequency, so retuning (drum pitch glide) keeps amplitudes steady.
    template <int N>
    struct Modes
    {
        int n = 0;
        double f0[N] {}, sig[N] {}, cr[N] {}, ci[N] {}, b[N] {}, w[N] {}, phi[N] {}, u[N] {}, v[N] {};
        double psi[N] {}, b2[N] {}, mass[N] {};   // a second drive point (loose parts rattling against the body)
        double sr = 48000.0;
        void clear() { n = 0; comp = -1.0; }
        void zero() { for (int k = 0; k < n; ++k) u[k] = v[k] = 0.0; }
        // f: Hz, t60: seconds, mass: modal mass (kg), shape: mode shape at the drive point, out: output weight
        bool add (double rate, double f, double t60, double mass, double shape, double out)
        {
            sr = rate;
            if (n >= N || f < 15.0 || f > std::min (sr * 0.45, 20000.0)) return false;   // nothing above 20 kHz: inaudible, and it costs
            const double om = kTau * f;
            f0[n] = f; sig[n] = 6.9078 / std::max (0.003, t60);
            phi[n] = shape; w[n] = out; b[n] = shape / (sr * mass * om); this->mass[n] = mass;
            psi[n] = b2[n] = 0.0; u[n] = v[n] = 0.0;
            ++n; tune (n - 1, 1.0);
            return true;
        }
        void tune (int k, double ratio)
        {
            const double om = kTau * f0[k] * ratio / sr, r = std::exp (-sig[k] / sr);
            cr[k] = r * std::cos (om); ci[k] = r * std::sin (om);
            comp = -1.0;
        }
        void retune (double ratio) { for (int k = 0; k < n; ++k) tune (k, ratio); }
        void damp (double mul) { for (int k = 0; k < n; ++k) { sig[k] *= mul; } }
        double comp = -1.0;   // the compliance, cached (it changes only when the modes are retuned)
        void setSecond (int k, double shape) { psi[k] = shape; b2[k] = shape / (sr * mass[k] * kTau * f0[k]); }
        inline double disp2() const { double s = 0.0; for (int k = 0; k < n; ++k) s += psi[k] * v[k]; return s; }
        inline double tick2 (double F, double F2)
        {
            double out = 0.0;
            for (int k = 0; k < n; ++k)
            {
                const double nu = cr[k] * u[k] - ci[k] * v[k] + b[k] * F + b2[k] * F2;
                const double nv = ci[k] * u[k] + cr[k] * v[k];
                u[k] = nu; v[k] = nv; out += w[k] * nu;
            }
            return out;
        }
        // displacement at the drive point (before this sample's force)
        inline double disp() const { double s = 0.0; for (int k = 0; k < n; ++k) s += phi[k] * v[k]; return s; }
        // one step with force F; returns the radiated output
        inline double tick (double F)
        {
            double out = 0.0;
            for (int k = 0; k < n; ++k)
            {
                const double nu = cr[k] * u[k] - ci[k] * v[k] + b[k] * F;
                const double nv = ci[k] * u[k] + cr[k] * v[k];
                u[k] = nu; v[k] = nv; out += w[k] * nu;
            }
            return out;
        }
        // implicit contact helpers: the forces enter as impulses at the start of the step, so the displacement after
        // the step is dispNext (F2) + compliance() * F, which lets the contact force be solved against it
        inline double dispNext (double F2) const { double s = 0.0; for (int k = 0; k < n; ++k) s += phi[k] * (ci[k] * (u[k] + b2[k] * F2) + cr[k] * v[k]); return s; }
        inline double compliance() { if (comp < -0.5) { double s = 0.0; for (int k = 0; k < n; ++k) s += phi[k] * ci[k] * b[k]; comp = std::max (0.0, s); } return comp; }
        inline double tickI (double F, double F2)
        {
            double out = 0.0;
            for (int k = 0; k < n; ++k)
            {
                const double uu = u[k] + b[k] * F + b2[k] * F2;
                const double nu = cr[k] * uu - ci[k] * v[k], nv = ci[k] * uu + cr[k] * v[k];
                u[k] = nu; v[k] = nv; out += w[k] * nu;
            }
            return out;
        }
        // drops the modes that have died away (their output under thr): a ringing body costs less as its high modes fade
        void prune (double thr)
        {
            const double t2 = thr * thr;
            for (int k = 0; k < n;)
            {
                if (w[k] * w[k] * (u[k] * u[k] + v[k] * v[k]) < t2)
                {
                    const int j = --n;
                    if (k != j)
                    {
                        f0[k] = f0[j]; sig[k] = sig[j]; cr[k] = cr[j]; ci[k] = ci[j]; b[k] = b[j]; w[k] = w[j]; phi[k] = phi[j];
                        u[k] = u[j]; v[k] = v[j]; psi[k] = psi[j]; b2[k] = b2[j]; mass[k] = mass[j];
                    }
                    comp = -1.0;
                }
                else ++k;
            }
        }
        // an impulse straight into the velocities (debris bounces): every mode gets imp * its gain
        void strike (double imp) { for (int k = 0; k < n; ++k) u[k] += b[k] * imp; }
        double energy() const { double e = 0.0; for (int k = 0; k < n; ++k) e += u[k] * u[k] + v[k] * v[k]; return e; }
    };

    // ---------- speaker layouts (kit slot order: L R C LFE Ls Rs Lsr Rsr) ----------
    enum Format { fmtStereo = 0, fmt51 = 1, fmt71 = 2 };
    struct Layout { int n; int lfe; int nring; int ringIdx[7]; double ringAz[7]; };
    inline const Layout& layout (int fmt)
    {
        // rings sorted by azimuth
        static const Layout L[3] = {
            { 2, -1, 2, { 0, 1 },                { -30, 30 } },
            { 6,  3, 5, { 4, 0, 2, 1, 5 },       { -110, -30, 0, 30, 110 } },
            { 8,  3, 7, { 6, 4, 0, 2, 1, 5, 7 }, { -150, -90, -30, 0, 30, 90, 150 } },
        };
        return L[clampv (fmt, 0, 2)];
    }
    inline double wrapDeg (double a) { a = std::fmod (a + 180.0, 360.0); if (a < 0) a += 360.0; return a - 180.0; }

    // constant-power pairwise panning on the speaker ring, spread blending toward equal power on every speaker;
    // stereo uses a sine-law pan so a surround pad still makes sense on two speakers
    inline void panTo (int fmt, double az, double spread, double* out)
    {
        const Layout& L = layout (fmt);
        for (int c = 0; c < kMaxCh; ++c) out[c] = 0.0;
        az = wrapDeg (az);
        if (L.n == 2)
        {
            const double p = clampv (std::sin (az * kDeg) / 0.6, -1.0, 1.0), a = (p + 1.0) * kPi / 4.0;
            out[0] = std::cos (a); out[1] = std::sin (a);
            if (std::abs (az) > 90.0) { out[0] *= 0.85; out[1] *= 0.85; }
        }
        else
        {
            const int n = L.nring;
            for (int k = 0; k < n; ++k)
            {
                const double a1 = L.ringAz[k], a2 = k == n - 1 ? L.ringAz[0] + 360.0 : L.ringAz[k + 1];
                double x = az; if (x < a1) x += 360.0;
                if (x >= a1 && x <= a2)
                {
                    const double t = (x - a1) / (a2 - a1);
                    out[L.ringIdx[k]] = std::cos (t * kPi / 2.0); out[L.ringIdx[(k + 1) % n]] = std::sin (t * kPi / 2.0);
                    break;
                }
            }
        }
        if (spread > 0.001)
        {
            const double u = 1.0 / L.nring;
            for (int k = 0; k < L.nring; ++k) { const int i = L.ringIdx[k]; out[i] = std::sqrt ((1.0 - spread) * out[i] * out[i] + spread * u); }
        }
    }

    inline const char* const kMoves[] = { "Static", "Fly-by left to right", "Fly-by right to left", "Front to back", "Back to front", "Orbit", "Orbit reverse" };
    constexpr int kNumMoves = 7;
    // motion path: azimuth offset (degrees) and distance gain at progress ph (0..1)
    inline void motion (int m, double ph, double& az, double& gain)
    {
        ph = clampv (ph, 0.0, 1.0); az = 0.0; gain = 1.0;
        if (m == 1 || m == 2) { const double x = (2.0 * ph - 1.0) * 3.0, r = std::sqrt (x * x + 1.0); az = (m == 1 ? 1.0 : -1.0) * std::atan2 (x, 1.0) / kDeg; gain = 0.55 + 0.45 / r; }
        else if (m == 3 || m == 4) { const double y = (m == 3 ? 1.0 - 2.0 * ph : 2.0 * ph - 1.0) * 3.0, r = std::sqrt (y * y + 0.5); az = std::atan2 (0.7, y) / kDeg; gain = 0.55 + 0.45 * 0.7 / r; }
        else if (m == 5) az = 360.0 * ph;
        else if (m == 6) az = -360.0 * ph;
    }
}
