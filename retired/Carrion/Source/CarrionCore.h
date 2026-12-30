#pragma once

// Carrion: shared building blocks (no JUCE). Random numbers, filters, modal banks with an implicit Hertz contact
// solve, small re-strikable grains, Minnaert bubbles, stick-slip friction, delay lines from a preallocated arena,
// the speaker layouts, the panner and the movement paths. The modal bank, the contact helpers, the layouts and the
// panner follow Forged's (plugins/instruments/Forged), copied here so the two plugins never share a header.
//
// Sample-rate rules used everywhere in Carrion:
//  - every rate, time and frequency is in seconds or hertz, never in samples;
//  - white noise that feeds a filter or a mode bank of a fixed bandwidth in hertz is scaled by sqrt (sr / 48000)
//    (its power per hertz then stays the same, so the level and the tone do not change with the sample rate);
//    a random walk (jitter that accumulates) steps by sqrt (48000 / sr);
//  - an impulse is given in newton-seconds, so a strike rings the same at any rate;
//  - modes above 0.45 * sr are dropped, and what a mode or a grain radiates fades out from 14 kHz to 20 kHz (or 0.45 * sr
//    if that is lower), so a sharp hit sounds the same at 44.1 and 96 kHz and carries no harsh energy near the top.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace crn
{
    // a lock-free triple buffer: one writer thread publishes whole values, one reader thread takes the newest
    template <class T>
    struct TripleBuffer
    {
        T buf[3];
        std::atomic<int> mid { 1 };   // index of the middle slot; bit 4 = fresh
        int back = 0, front = 2;
        T& writeSlot() { return buf[back]; }
        void publish() { back = mid.exchange (back | 4) & 3; }
        bool take()    // reader: true when a newer value is in frontSlot()
        {
            if ((mid.load (std::memory_order_relaxed) & 4) == 0) return false;
            front = mid.exchange (front) & 3; return true;
        }
        const T& frontSlot() const { return buf[front]; }
    };

    constexpr double kPi = 3.14159265358979323846, kTau = 2.0 * kPi, kDeg = kPi / 180.0;
    constexpr int kCR = 16;        // control rate: envelopes, filters and gains update every 16 samples
    constexpr int kMaxCh = 8;      // kit slots: L R C LFE Ls Rs Lsr Rsr

    template <class T> inline T clampv (T x, T a, T b) { return x < a ? a : (x > b ? b : x); }
    inline double sstep (double x) { x = clampv (x, 0.0, 1.0); return x * x * (3.0 - 2.0 * x); }
    inline double lerp (double a, double b, double t) { return a + (b - a) * t; }
    inline double lerpLog (double a, double b, double t) { return a * std::pow (b / a, clampv (t, 0.0, 1.0)); }
    inline double fin (double x) { return std::isfinite (x) ? x : 0.0; }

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
        // a time until the next event of a Poisson process of 'rate' events a second
        double expo (double rate) { return -std::log (std::max (1e-12, 1.0 - next())) / std::max (1e-9, rate); }
    };

    // audio-rate noise: a fast LCG, -1..1
    struct Noise
    {
        std::uint32_t s = 1;
        void seed (std::uint32_t v) { s = v ? v : 1u; }
        inline double operator()() { s = s * 1664525u + 1013904223u; return (double) s / 2147483648.0 - 1.0; }
    };

    // soft saturation, unity at small levels
    inline double soft (double x, double a)
    {
        if (a < 0.005) return x;
        const double g = 1.0 + a * 6.0;
        return std::tanh (g * x) / g;
    }

    struct SVF   // trapezoidal state-variable filter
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
        inline double bp (double x) { tick (x); return k * v1; }
        inline double lp (double x) { tick (x); return v2; }
        inline double hp (double x) { tick (x); return x - k * v1 - v2; }
    };

    struct Biq
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void hp (double sr, double f, double q)
        {
            const double w = kTau * clampv (f, 5.0, sr * 0.45) / sr, c = std::cos (w), a = std::sin (w) / (2.0 * q), n = 1.0 / (1.0 + a);
            b0 = (1.0 + c) / 2.0 * n; b1 = -(1.0 + c) * n; b2 = b0; a1 = -2.0 * c * n; a2 = (1.0 - a) * n;
        }
        void lp (double sr, double f, double q)
        {
            const double w = kTau * clampv (f, 5.0, sr * 0.45) / sr, c = std::cos (w), a = std::sin (w) / (2.0 * q), n = 1.0 / (1.0 + a);
            b0 = (1.0 - c) / 2.0 * n; b1 = (1.0 - c) * n; b2 = b0; a1 = -2.0 * c * n; a2 = (1.0 - a) * n;
        }
        void clear() { z1 = z2 = 0.0; }
        inline double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    };

    struct OnePole   // y += a (x - y)
    {
        double a = 1, y = 0;
        void setHz (double sr, double f) { a = 1.0 - std::exp (-kTau * clampv (f, 0.5, sr * 0.49) / sr); }
        inline double lp (double x) { y += a * (x - y); return y; }
        inline double hp (double x) { y += a * (x - y); return x - y; }
    };

    // ---------- memory: delay lines come from a per-voice arena sized at prepare ----------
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
        double maxDelay() const { return b ? (double) m - 2.0 : 0.0; }
        inline void write (double x) { if (b) b[w & m] = (float) x; ++w; }
        inline double read (double d) const
        {
            if (! b) return 0.0;
            const double p = (double) w - 1.0 - d; const double fl = std::floor (p);
            const unsigned i = (unsigned) (long long) fl; const double f = p - fl;
            const double a = b[i & m]; return a + ((double) b[(i + 1) & m] - a) * f;
        }
    };

    // how much of a mode or grain at f is radiated: all of it up to 14 kHz, nothing from 20 kHz (or 0.45 sr) up
    inline double airTaper (double f, double sr)
    {
        const double top = std::min (20000.0, 0.45 * sr), bot = std::min (14000.0, 0.7 * top);
        if (f <= bot) return 1.0;
        if (f >= top) return 0.0;
        return 0.5 + 0.5 * std::cos (kPi * (f - bot) / (top - bot));
    }

    // ---------- modal bank: complex (rotation) resonators driven by a force ----------
    // Each mode is a mass-spring driven by a force F (newtons); v is its displacement and u its velocity divided by its
    // angular frequency. The radiated output is the velocity weighted by 'out', so it does not depend on the rate.
    template <int N>
    struct Modes
    {
        int n = 0;
        double f0[N] {}, sig[N] {}, cr[N] {}, ci[N] {}, b[N] {}, w[N] {}, phi[N] {}, u[N] {}, v[N] {};
        double sr = 48000.0;
        // a bank whose ringing has fallen 120 dB under its own loudest moment, with nothing pushing it, sleeps (is not
        // run) until it is pushed again
        double pkWin = 0.0, pkMax = 0.0; int cntS = 0; bool sleeping = false;
        void clear() { n = 0; pkWin = pkMax = 0.0; cntS = 0; sleeping = false; }
        void zero() { for (int k = 0; k < n; ++k) u[k] = v[k] = 0.0; }
        // f: Hz, t60: seconds, mass: modal mass (kg), shape: mode shape at the drive point, out: output weight
        bool add (double rate, double f, double t60, double mass, double shape, double out)
        {
            sr = rate;
            if (n == 0) { pkWin = pkMax = 0.0; cntS = 0; sleeping = false; }
            if (n >= N || f < 15.0 || f > std::min (sr * 0.45, 21600.0)) return false;   // modes above hearing (or 0.45 sr) are dropped: the same modes at 48 and 96 kHz
            const double om = kTau * f;
            f0[n] = f; sig[n] = 6.9078 / std::max (0.002, t60);
            phi[n] = shape; w[n] = out * airTaper (f, sr); b[n] = shape / (sr * mass * om);
            u[n] = v[n] = 0.0;
            tune (n, 1.0);
            ++n; return true;
        }
        void tune (int k, double ratio)
        {
            const double om = kTau * std::min (f0[k] * ratio, sr * 0.45) / sr, r = std::exp (-sig[k] / sr);
            cr[k] = r * std::cos (om); ci[k] = r * std::sin (om);
        }
        void retune (double ratio) { for (int k = 0; k < n; ++k) tune (k, ratio); }
        void damp (double mul) { for (int k = 0; k < n; ++k) sig[k] *= mul; retune (1.0); }
        // displacement at the drive point (before this sample's force)
        inline double disp() const { double s = 0.0; for (int k = 0; k < n; ++k) s += phi[k] * v[k]; return s; }
        inline double tick (double F)
        {
            if (sleeping) { if (F == 0.0) return 0.0; sleeping = false; }
            // two modes at a time with two sums (the compiler can pair them in one vector register)
            double o0 = 0.0, o1 = 0.0; int k = 0;
            for (; k + 2 <= n; k += 2)
            {
                const double ua = u[k] + b[k] * F, ub = u[k + 1] + b[k + 1] * F;
                const double nua = cr[k] * ua - ci[k] * v[k], nva = ci[k] * ua + cr[k] * v[k];
                const double nub = cr[k + 1] * ub - ci[k + 1] * v[k + 1], nvb = ci[k + 1] * ub + cr[k + 1] * v[k + 1];
                u[k] = nua; v[k] = nva; u[k + 1] = nub; v[k + 1] = nvb;
                o0 += w[k] * nua; o1 += w[k + 1] * nub;
            }
            double out = o0 + o1;
            for (; k < n; ++k)
            {
                const double uu = u[k] + b[k] * F;
                const double nu = cr[k] * uu - ci[k] * v[k], nv = ci[k] * uu + cr[k] * v[k];
                u[k] = nu; v[k] = nv; out += w[k] * nu;
            }
            const double ao = std::abs (out); if (ao > pkWin) pkWin = ao;
            if (++cntS >= 64)
            {
                if (pkWin > pkMax) pkMax = pkWin;
                if (F == 0.0 && pkWin < pkMax * 1e-6) { sleeping = true; zero(); }
                cntS = 0; pkWin = 0.0;
            }
            return out;
        }
        // implicit contact helpers: the force enters as an impulse at the start of the step, so the displacement after
        // the step is dispNext() + compliance() * F, which lets a contact force be solved against it
        inline double dispNext() const { double s = 0.0; for (int k = 0; k < n; ++k) s += phi[k] * (ci[k] * u[k] + cr[k] * v[k]); return s; }
        inline double compliance() const { double s = 0.0; for (int k = 0; k < n; ++k) s += phi[k] * ci[k] * b[k]; return s; }
        // an impulse J (newton-seconds) at the drive point
        void impulse (double J) { const double F = J * sr; for (int k = 0; k < n; ++k) u[k] += b[k] * F; sleeping = false; }
        double energy() const { double e = 0.0; for (int k = 0; k < n; ++k) e += u[k] * u[k] + v[k] * v[k]; return e; }
    };

    // a small re-strikable object: a feather barb, a chitin plate, a bone fragment, a grain of grit (three modes)
    struct Grain
    {
        bool live = false;
        double cr[3] {}, ci[3] {}, u[3] {}, v[3] {}, w[3] {};
        double side = 0.0, pend = 0.0; long born = 0, at = 0;   // pend: a strike waiting for its sample 'at
        void set (double sr, double f, double r2, double r3, double t60, double sd)
        {
            const double fr[3] = { f, f * r2, f * r3 };
            for (int k = 0; k < 3; ++k)
            {
                const double ff = fr[k];
                const double r = std::exp (-6.9078 / (std::max (0.0015, t60 / (1.0 + k * 0.6)) * sr));
                if (ff > sr * 0.45) { cr[k] = ci[k] = 0.0; w[k] = 0.0; }
                else { const double om = kTau * ff / sr; cr[k] = r * std::cos (om); ci[k] = r * std::sin (om); w[k] = (k == 0 ? 1.0 : (k == 1 ? 0.6 : 0.4)) * airTaper (ff, sr); }
                u[k] = v[k] = 0.0;
            }
            side = sd; live = true;
        }
        inline double tick()
        {
            double o = 0.0;
            for (int k = 0; k < 3; ++k) { const double nu = cr[k] * u[k] - ci[k] * v[k], nv = ci[k] * u[k] + cr[k] * v[k]; u[k] = nu; v[k] = nv; o += w[k] * nu; }
            return o;
        }
        void strike (double a) { for (int k = 0; k < 3; ++k) u[k] += a; }
        bool quiet() const { return pend == 0.0 && std::abs (u[0]) + std::abs (v[0]) + std::abs (u[1]) + std::abs (u[2]) < 2e-6; }
    };

    template <int N>
    struct GrainPool
    {
        Grain g[N];
        void clear() { for (auto& x : g) x.live = false; }
        // a free grain, or the oldest one (a grain is a few milliseconds long, so the oldest is the quietest)
        Grain* get (long t)
        {
            Grain* old = nullptr;
            for (auto& x : g) { if (! x.live) { x.born = t; return &x; } if (! old || x.born < old->born) old = &x; }
            if (old) old->born = t;
            return old;
        }
        inline void tick (long t, double& L, double& R)
        {
            L = R = 0.0;
            for (auto& x : g)
            {
                if (! x.live) continue;
                if (x.pend != 0.0) { if (t < x.at) continue; x.strike (x.pend); x.pend = 0.0; }
                const double o = x.tick();
                L += o * (0.5 - 0.5 * x.side); R += o * (0.5 + 0.5 * x.side);
                if ((t & 63) == 0 && x.quiet()) x.live = false;
            }
        }
        // one grain struck at sample t (now or later): f, mode ratios, t60, side, strike amplitude
        void spawn (long t, double sr, double f, double r2, double r3, double t60, double side, double amp)
        {
            if (Grain* x = get (t)) { x->set (sr, f, r2, r3, t60, side); x->at = t; x->pend = amp != 0.0 ? amp : 1e-12; }
        }
    };

    // ---------- Minnaert bubbles: a bubble of radius R rings at about 3.26 / R Hz, its pitch rising as it frees itself ----------
    struct Bubble
    {
        // the ringing is a rotating phasor (no sine per sample); its rate is re-aimed every 16 samples as the pitch rises
        bool live = false; double c = 1, s = 0, cw = 1, sw = 0, f = 500, chirp16 = 1, env = 0, dec = 0, amp = 0, side = 0, sr = 48000.0; int cnt = 0;
        void set (double rate, double radius, double a, double sd, double rise)
        {
            sr = rate; f = clampv (3.26 / std::max (2e-4, radius), 60.0, sr * 0.4);
            const double d = 0.043 * f + 0.0014 * std::pow (f, 1.5);          // damping, 1/s (van den Doel)
            dec = std::exp (-d / sr);
            chirp16 = std::pow (1.0 + rise * d * 0.1 / sr, 16.0);              // f (1 + xi d t), as a growth each 16 samples
            aim();
            c = 1.0; s = 0.0; cnt = 0;
            env = 1.0; amp = a; side = sd; live = true;
        }
        void aim() { const double w = kTau * f / sr; cw = std::cos (w); sw = std::sin (w); }
        inline double tick()
        {
            const double ns = s * cw + c * sw; c = c * cw - s * sw; s = ns;
            if ((++cnt & 15) == 0)
            {
                f = std::min (f * chirp16, sr * 0.42); aim();
                const double r = 1.0 / std::sqrt (c * c + s * s); c *= r; s *= r;
            }
            const double o = s * env * amp;
            env *= dec; if (env < 1e-4) live = false;
            return o;
        }
    };

    template <int N>
    struct BubblePool
    {
        Bubble b[N];
        void clear() { for (auto& x : b) x.live = false; }
        void spawn (double sr, double radius, double amp, double side, double rise)
        {
            Bubble* q = nullptr;
            for (auto& x : b) if (! x.live) { q = &x; break; }
            if (! q) { q = &b[0]; for (auto& x : b) if (x.env < q->env) q = &x; }
            q->set (sr, radius, amp, side, rise);
        }
        inline void tick (double& L, double& R)
        {
            L = R = 0.0;
            for (auto& x : b) if (x.live) { const double o = x.tick(); L += o * (0.5 - 0.5 * x.side); R += o * (0.5 + 0.5 * x.side); }
        }
        bool any() const { for (auto& x : b) if (x.live) return true; return false; }
    };

    // ---------- stick-slip friction: a joint or a rubbing surface loads up and lets go ----------
    // 'drive' is the sliding speed (any unit a second); a slip happens when the stored stress passes a threshold that is
    // re-drawn each time. Returns the slip's impulse size (0 most samples). The slip rate is about k * drive / thr.
    struct StickSlip
    {
        double stress = 0.0, thr = 1.0, k = 100.0, keep = 0.2, sr = 48000.0;
        void init (double rate, double slipsPerUnit, double keepFrac) { sr = rate; k = slipsPerUnit; keep = keepFrac; stress = 0.0; thr = 1.0; }
        inline double tick (double drive, Rng& rng)
        {
            stress += k * std::abs (drive) / sr;
            if (stress < thr) return 0.0;
            const double s = stress;
            stress = s * keep * rng.range (0.5, 1.0);
            thr = rng.range (0.75, 1.25);
            return s;
        }
    };

    // ---------- a raised-cosine force pulse (a soft, heavy contact: a footpad, a body landing) ----------
    struct Pulses
    {
        struct P { long start = 0, len = 1; double amp = 0.0; bool live = false; };
        P p[8];
        void clear() { for (auto& x : p) x.live = false; }
        bool any() const { for (auto& x : p) if (x.live) return true; return false; }
        void add (long start, double lenSec, double amp, double sr)
        {
            for (auto& x : p) if (! x.live) { x.start = start; x.len = std::max (2L, (long) (lenSec * sr)); x.amp = amp; x.live = true; return; }
        }
        inline double tick (long t)
        {
            double F = 0.0;
            for (auto& x : p)
            {
                if (! x.live || t < x.start) continue;
                const long k = t - x.start;
                if (k >= x.len) { x.live = false; continue; }
                const double s = std::sin (kPi * (double) k / (double) x.len);
                F += x.amp * s * s;
            }
            return F;
        }
    };

    // ---------- speaker layouts (kit slot order: L R C LFE Ls Rs Lsr Rsr) ----------
    enum Format { fmtStereo = 0, fmt51 = 1, fmt71 = 2 };
    struct Layout { int n; int lfe; int nring; int ringIdx[7]; double ringAz[7]; };
    inline const Layout& layout (int fmt)
    {
        static const Layout L[3] = {
            { 2, -1, 2, { 0, 1 },                { -30, 30 } },
            { 6,  3, 5, { 4, 0, 2, 1, 5 },       { -110, -30, 0, 30, 110 } },
            { 8,  3, 7, { 6, 4, 0, 2, 1, 5, 7 }, { -150, -90, -30, 0, 30, 90, 150 } },
        };
        return L[clampv (fmt, 0, 2)];
    }
    inline double wrapDeg (double a) { if (! std::isfinite (a)) return 0.0; a = std::fmod (a + 180.0, 360.0); if (a < 0) a += 360.0; return a - 180.0; }

    // constant-power pairwise panning on the speaker ring, spread blending toward equal power on every speaker;
    // stereo uses a sine-law pan so a surround placement still makes sense on two speakers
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

    // ---------- movements: where a layer goes while it sounds ----------
    inline const char* const kMoves[] = { "Static", "Fly-by left to right", "Fly-by right to left", "Front to back", "Back to front", "Overhead", "Orbit", "Orbit reverse" };
    constexpr int kNumMoves = 8;
    inline bool isPass (int m) { return m >= 1 && m <= 5; }

    // a path at time t (seconds) of a pass that lasts T seconds at speed v (m/s), closest distance r0 (m):
    // azimuth offset (degrees) and distance (m)
    inline void path (int m, double t, double T, double v, double r0, double& az, double& r)
    {
        az = 0.0; r = r0;
        const double x = v * (clampv (t, -0.5 * T, 1.5 * T) - 0.5 * T);   // metres from the closest point
        switch (m)
        {
            case 1: case 2: r = std::sqrt (x * x + r0 * r0); az = (m == 1 ? 1.0 : -1.0) * std::atan2 (x, r0) / kDeg; break;
            case 3: case 4:
            {
                const double y = m == 3 ? -x : x, side = 0.35 * r0;
                r = std::sqrt (y * y + side * side + 0.25 * r0 * r0); az = std::atan2 (side, y) / kDeg; break;
            }
            case 5: r = std::sqrt (x * x + r0 * r0); az = std::atan2 (0.05 * r0, -x) / kDeg; break;   // over your head, front to back
            case 6: az = 360.0 * t / std::max (0.1, T); break;
            case 7: az = -360.0 * t / std::max (0.1, T); break;
            default: break;
        }
    }
}
