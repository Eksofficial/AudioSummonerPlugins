#pragma once
// Cabal effects: what all ten share. Everything moves on one grid of kBlock samples counted from reset(), never on the host's blocks:
// dials are read there and glide in straight lines to the next grid point.
#include "CabalState.h"
#include "CabalView.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <type_traits>
#include <vector>

namespace cnc { namespace fx
{
    constexpr double kPi = 3.14159265358979323846;
    inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
    inline float dbToGainOff (float db, float off = -59.95f) { return db <= off ? 0.0f : dbToGain (db); }
    inline float gainToDb (float g) { return 20.0f * std::log10 (std::max (g, 1.0e-6f)); }
    inline float dbTo01 (float db, float floorDb) { return std::clamp (1.0f - db / floorDb, 0.0f, 1.0f); }   // floor..0 dB as 0..1
    inline float tiny (float x) { return std::abs (x) < 1.0e-15f ? 0.0f : x; }
    inline double tiny (double x) { return std::abs (x) < 1.0e-18 ? 0.0 : x; }
    // tanh in shape, exact +-1 from |x| = 3 on, no branch
    inline float softT (float x) { x = std::min (3.0f, std::max (-3.0f, x)); const float s = x * x; return x * (27.0f + s) / (27.0f + 9.0f * s); }
    // straight up to `knee`, then bends to at most `top`
    inline float softLimit (float x, float knee, float top) { const float a = std::abs (x); if (a <= knee) return x; const float r = top - knee, y = knee + r * softT ((a - knee) / r); return x < 0 ? -y : y; }
    // sine of a phase in turns
    inline float sinTurn (float t) { t -= std::floor (t); const float u = t < 0.25f ? t : t < 0.75f ? 0.5f - t : t - 1.0f; const float x = u * 6.2831853f, s = x * x; return x * (1.0f + s * (-0.16666667f + s * (0.0083333333f + s * (-0.00019841270f + s * 2.7557319e-6f)))); }

    struct Rng { std::uint32_t s = 1; void seed (std::uint32_t v) { s = v * 2654435769u + 0x6D2B79F5u; if (! s) s = 1; for (int i = 0; i < 4; ++i) next(); } std::uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; } float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); } float bip() { return uni() * 2.0f - 1.0f; } };

    // a dial that glides: aimed on the grid, stepped per sample
    struct Glide
    {
        float v = 0, t = 0, d = 0;
        void aim (float x, float k, bool snap) { v = snap ? x : t; const float e = x - v; if (std::abs (e) <= 1.0e-5f * (std::abs (x) + 1.0e-3f)) k = 1; t = snap || k == 1 ? x : v + e * k; d = (t - v) / (float) kBlock; }
        float next() { v += d; return v; }
        void skip (int n) { v += d * (float) n; }
        bool still() const { return d == 0; }
    };

    // a long delay buffer: its memory is only taken by the system once it is written, and reset() costs nothing (what was written before `start` reads as 0)
    struct Ring
    {
        struct Free { void operator() (float* p) const { std::free (p); } };
        std::unique_ptr<float[], Free> p; std::int64_t mask = 0, w = 0, start = 0;     // w: the next place to write
        void alloc (double samples) { std::int64_t n = 64; while (n < (std::int64_t) samples + 48) n <<= 1; p.reset (static_cast<float*> (std::calloc ((size_t) n, sizeof (float)))); if (! p) throw std::bad_alloc(); mask = n - 1; w = start = 0; }
        void reset() { w = start = 0; }      // counting from 0 again, so that a reset machine repeats to the last bit
        double room() const { return (double) mask - 40.0; }
        void push (float x) { p[(size_t) (w & mask)] = tiny (x); ++w; }
        float at (std::int64_t i) const { return i < start || i >= w ? 0.0f : p[(size_t) (i & mask)]; }
        // the sound at place q (in samples, counted like w); cubic, exact on whole samples
        float readAt (double q) const
        {
            const double fl = std::floor (q); const std::int64_t i = (std::int64_t) fl; const float f = (float) (q - fl);
            if (f == 0.0f) return at (i);
            float a, b, c, e;
            if (i - 1 >= start && i + 2 < w) { a = p[(size_t) ((i - 1) & mask)]; b = p[(size_t) (i & mask)]; c = p[(size_t) ((i + 1) & mask)]; e = p[(size_t) ((i + 2) & mask)]; }
            else { if (i + 2 >= w) { const float u = at (i); return u + (at (i + 1) - u) * f; } a = at (i - 1); b = at (i); c = at (i + 1); e = at (i + 2); }
            const float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2.0f * c - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (b - c);
            return ((c3 * f + c2) * f + c1) * f + b;
        }
    };

    // state variable filter (trapezoidal), 2 poles
    struct SvfC { double g = 0, k = 1.4142, a1 = 1, a2 = 0, a3 = 0; void set (double sr, double hz, double q = 0.70710678) { g = std::tan (kPi * std::clamp (hz, 1.0, sr * 0.49) / sr); k = 1.0 / q; a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2; } };
    struct Svf
    {
        double s1 = 0, s2 = 0;
        void clear() { s1 = s2 = 0; } void flush() { s1 = tiny (s1); s2 = tiny (s2); }
        double lp (const SvfC& c, double x) { const double v3 = x - s2, v1 = c.a1 * s1 + c.a2 * v3, v2 = s2 + c.a2 * s1 + c.a3 * v3; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; return v2; }
        double hp (const SvfC& c, double x) { const double v3 = x - s2, v1 = c.a1 * s1 + c.a2 * v3, v2 = s2 + c.a2 * s1 + c.a3 * v3; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; return x - c.k * v1 - v2; }
        double bp (const SvfC& c, double x) { const double v3 = x - s2, v1 = c.a1 * s1 + c.a2 * v3, v2 = s2 + c.a2 * s1 + c.a3 * v3; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; return c.k * v1; }      // unity at the centre
    };
    inline double poleK (double hz, double sr) { return 1.0 - std::exp (-2.0 * kPi * hz / sr); }
    inline double timeK (double sec, double sr) { return 1.0 - std::exp (-1.0 / (std::max (sec, 1.0e-5) * sr)); }

    // ---- the band split round an effect: what lies under `low` Hz and over `high` Hz goes past it clean. Linkwitz-Riley, 24 dB an octave, so the
    // three bands add up to the input with only its phase turned. 20 and 20000 are off.
    struct BandSplit
    {
        static constexpr int kCh = 8;
        struct Ch { Svf lo[2], up[2], mid[2], top[2], turn; void flush() { for (auto* s : { lo, up, mid, top }) { s[0].flush(); s[1].flush(); } turn.flush(); } };
        SvfC cLow, cHigh; Ch ch[kCh]; float low = 20, high = 20000; bool lowOn = false, highOn = false;
        void clear() { for (auto& c : ch) c = Ch(); }
        void set (double sr, float lowHz, float highHz)
        {
            lowOn = lowHz > 20.5f; highOn = highHz < 19999.0f; low = lowHz; high = highHz; if (lowOn) cLow.set (sr, lowHz); if (highOn) cHigh.set (sr, highHz);
        }
        bool on() const { return lowOn || highOn; }
        // x in: the whole sound of channel k; x out: the part for the effect; clean: the rest, in time with it
        void run (int k, float* x, float* clean, int n)
        {
            Ch& s = ch[k];
            for (int i = 0; i < n; ++i)
            {
                double mid = x[i], lo = 0, hi = 0;
                if (lowOn) { lo = s.lo[1].lp (cLow, s.lo[0].lp (cLow, mid)); mid = s.up[1].hp (cLow, s.up[0].hp (cLow, mid)); }
                if (highOn)
                {
                    hi = s.top[1].hp (cHigh, s.top[0].hp (cHigh, mid)); mid = s.mid[1].lp (cHigh, s.mid[0].lp (cHigh, mid));
                    // the low band takes the same turn of phase as the two others together: x - 2 k v1 is the all-pass of the same filter
                    if (lowOn) { const double v3 = lo - s.turn.s2, v1 = cHigh.a1 * s.turn.s1 + cHigh.a2 * v3, v2 = s.turn.s2 + cHigh.a2 * s.turn.s1 + cHigh.a3 * v3; s.turn.s1 = 2 * v1 - s.turn.s1; s.turn.s2 = 2 * v2 - s.turn.s2; lo -= 2 * cHigh.k * v1; }
                }
                x[i] = (float) mid; clean[i] = (float) (lo + hi);
            }
        }
        void flush() { for (auto& c : ch) c.flush(); }
    };
    // the same split as three parts of their own: low (turned in phase like the other two), middle, high. They add up to the input with its phase turned.
    inline void split3 (BandSplit::Ch& s, const SvfC& c1, const SvfC& c2, const float* in, float* lo, float* mid, float* hi, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            double l = s.lo[1].lp (c1, s.lo[0].lp (c1, in[i])); const double rest = s.up[1].hp (c1, s.up[0].hp (c1, in[i]));
            hi[i] = (float) s.top[1].hp (c2, s.top[0].hp (c2, rest)); mid[i] = (float) s.mid[1].lp (c2, s.mid[0].lp (c2, rest));
            const double v3 = l - s.turn.s2, v1 = c2.a1 * s.turn.s1 + c2.a2 * v3, v2 = s.turn.s2 + c2.a2 * s.turn.s1 + c2.a3 * v3; s.turn.s1 = 2 * v1 - s.turn.s1; s.turn.s2 = 2 * v2 - s.turn.s2; lo[i] = (float) (l - 2 * c2.k * v1);
        }
    }

    // ---- 2x up and down: two all-pass chains (polyphase half band, elliptic)
    struct Half
    {
        static constexpr int kMax = 10; int n = 0; float c[kMax] = {};
        void design (int coefs, double transition)
        {
            n = coefs; double k = std::tan ((1.0 - transition * 2.0) * kPi / 4.0); k *= k; const double kk = std::pow (1.0 - k * k, 0.25), e = 0.5 * (1.0 - kk) / (1.0 + kk), e4 = e * e * e * e, q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
            const int order = n * 2 + 1;
            for (int i = 0; i < n; ++i)
            {
                double num = 0, den = 0; int j = 1;
                for (int m = 0; m < 30; ++m) { num += std::pow (q, m * (m + 1)) * std::sin ((m * 2 + 1) * (i + 1) * kPi / order) * j; j = -j; }
                j = -1; for (int m = 1; m < 30; ++m) { den += std::pow (q, m * m) * std::cos (m * 2 * (i + 1) * kPi / order) * j; j = -j; }
                const double ww = num * std::pow (q, 0.25) / (den + 0.5), w2 = ww * ww, x = std::sqrt ((1.0 - w2 * k) * (1.0 - w2 / k)) / (1.0 + w2); c[i] = (float) ((1.0 - x) / (1.0 + x));
            }
        }
    };
    struct HalfState
    {
        float x[Half::kMax] = {}, y[Half::kMax] = {};
        void clear() { *this = HalfState(); } void flush() { for (auto& v : x) v = tiny (v); for (auto& v : y) v = tiny (v); }
        void step (const Half& h, float& a, float& b) { for (int i = 0; i < h.n; ++i) { float& s = (i & 1) ? b : a; const float o = (s - y[i]) * h.c[i] + x[i]; x[i] = s; y[i] = o; s = o; } }
        void up (const Half& h, const float* in, float* out, int n) { for (int i = 0; i < n; ++i) { float a = in[i], b = in[i]; step (h, a, b); out[i * 2] = a; out[i * 2 + 1] = b; } }
        void down (const Half& h, const float* in, float* out, int n) { for (int i = 0; i < n; ++i) { float a = in[i * 2 + 1], b = in[i * 2]; step (h, a, b); out[i] = 0.5f * (a + b); } }
    };
    struct OsDesign { Half h[3]; OsDesign() { h[0].design (10, 0.03); h[1].design (5, 0.12); h[2].design (3, 0.2); } };
    struct Over           // one channel, 1x to 8x
    {
        HalfState u[3], d[3];
        void clear() { for (auto& s : u) s.clear(); for (auto& s : d) s.clear(); } void flush() { for (auto& s : u) s.flush(); for (auto& s : d) s.flush(); }
        void up (const OsDesign& o, int stages, const float* in, float* out, int n) { float t[2][kBlock * 8]; const float* p = in; for (int s = 0; s < stages; ++s) { float* q = s == stages - 1 ? out : t[s & 1]; u[s].up (o.h[s], p, q, n << s); p = q; } if (! stages) std::copy (in, in + n, out); }
        void down (const OsDesign& o, int stages, const float* in, float* out, int n) { float t[2][kBlock * 8]; const float* p = in; for (int s = stages - 1; s >= 0; --s) { float* q = s == 0 ? out : t[s & 1]; d[s].down (o.h[s], p, q, n << s); p = q; } if (! stages) std::copy (in, in + n, out); }
    };

    // ---- FFT, complex, in place
    struct Fft
    {
        int n = 0; std::vector<float> c, s; std::vector<int> rev;
        void prepare (int size) { n = size; c.resize ((size_t) n / 2); s.resize ((size_t) n / 2); rev.resize ((size_t) n); for (int i = 0; i < n / 2; ++i) { c[(size_t) i] = (float) std::cos (2 * kPi * i / n); s[(size_t) i] = (float) -std::sin (2 * kPi * i / n); } int lg = 0; while ((1 << lg) < n) ++lg; for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < lg; ++b) r |= ((i >> b) & 1) << (lg - 1 - b); rev[(size_t) i] = r; } }
        void run (float* re, float* im) const
        {
            for (int i = 0; i < n; ++i) { const int j = rev[(size_t) i]; if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); } }
            for (int len = 1; len < n; len <<= 1)
            {
                const int st = n / (2 * len);
                for (int a = 0; a < n; a += 2 * len) for (int k = 0; k < len; ++k)
                {
                    const float wr = c[(size_t) (k * st)], wi = s[(size_t) (k * st)]; const int u = a + k, v = u + len;
                    const float tr = re[v] * wr - im[v] * wi, ti = re[v] * wi + im[v] * wr; re[v] = re[u] - tr; im[v] = im[u] - ti; re[u] += tr; im[u] += ti;
                }
            }
        }
    };
    // two real sounds went in as re and im: the power of each in bin k
    inline void splitPower (const float* re, const float* im, int n, int k, float& pa, float& pb) { const int m = (n - k) & (n - 1); const float ar = 0.5f * (re[k] + re[m]), ai = 0.5f * (im[k] - im[m]), br = 0.5f * (im[k] + im[m]), bi = 0.5f * (re[m] - re[k]); pa = ar * ar + ai * ai; pb = br * br + bi * bi; }

    // the live spectrum for a display: 256 steps from 20 Hz to 20 kHz, -90..0 dB as 0..1, 24 a second; two sounds in one transform
    struct Spectrum
    {
        int n = 2048, every = 2000, count = 0, w = 0; Fft fft; std::vector<float> win, ra, rb, re, im; float map[257] = {}; float a[256] = {}, b[256] = {};
        void prepare (double sr)
        {
            n = sr > 120000 ? 8192 : sr > 60000 ? 4096 : 2048; every = (int) (sr / 24.0); fft.prepare (n); win.resize ((size_t) n); for (int i = 0; i < n; ++i) win[(size_t) i] = (float) ((0.5 - 0.5 * std::cos (2 * kPi * i / n)) * 4.0 / n);
            for (auto* v : { &ra, &rb, &re, &im }) v->assign ((size_t) n, 0.0f);
            for (int i = 0; i <= 256; ++i) map[i] = (float) (20.0 * std::pow (1000.0, i / 256.0) * n / sr);
            reset();
        }
        void reset() { std::fill (ra.begin(), ra.end(), 0.0f); std::fill (rb.begin(), rb.end(), 0.0f); std::fill (a, a + 256, 0.0f); std::fill (b, b + 256, 0.0f); count = w = 0; }
        void push (float x, float y) { ra[(size_t) w] = x; rb[(size_t) w] = y; if (++w >= n) w = 0; ++count; }
        void tick()
        {
            if (count < every) return;
            count = 0;
            for (int i = 0; i < n; ++i) { int j = w + i; if (j >= n) j -= n; re[(size_t) i] = ra[(size_t) j] * win[(size_t) i]; im[(size_t) i] = rb[(size_t) j] * win[(size_t) i]; }
            fft.run (re.data(), im.data());
            auto put = [] (float& d, float p) { const float t = std::clamp ((10.0f * std::log10 (p + 1.0e-12f) + 90.0f) / 90.0f, 0.0f, 1.0f); d = t > d ? t : d + (t - d) * 0.35f; };
            for (int j = 0; j < 256; ++j)
            {
                float pa = 0, pb = 0, x0, y0, x1, y1; const float lo = map[j], hi = map[j + 1];
                if (hi - lo < 1.0f) { const float c = 0.5f * (lo + hi); const int k = std::min (n / 2 - 2, (int) c); const float f = std::min (1.0f, c - (float) k); splitPower (re.data(), im.data(), n, k, x0, y0); splitPower (re.data(), im.data(), n, k + 1, x1, y1); pa = x0 + (x1 - x0) * f; pb = y0 + (y1 - y0) * f; }
                else for (int k = (int) lo; k <= std::min (n / 2 - 1, (int) hi); ++k) { splitPower (re.data(), im.data(), n, k, x0, y0); pa = std::max (pa, x0); pb = std::max (pb, y0); }
                put (a[j], pa); put (b[j], pb);
            }
        }
    };

    // 256 values over the last 4 seconds, oldest first when copied
    struct History
    {
        float v[256] = {}; int w = 0; double step = 0, acc = 0; float held = 0;
        void prepare (double sr) { step = kBlock / (4.0 * sr / 256.0); } void reset() { std::fill (v, v + 256, 0.0f); w = 0; acc = 0; held = 0; }
        void tick (float x) { held = std::max (held, x); acc += step; if (acc >= 1.0) { acc -= 1.0; v[w] = held; w = (w + 1) & 255; held = 0; } }
        void copy (float* o) const { for (int i = 0; i < 256; ++i) o[i] = v[(w + i) & 255]; }
    };

    // the values one effect reads
    struct Ctx
    {
        double sr = 48000, bpm = 120, ppq = 0; bool moving = false, send = false; const float* host = nullptr; const State* st = nullptr; const float* const* keyL = nullptr; const float* const* keyR = nullptr; int off = 0, at = 0; bool key = false, tapeKey = false; float k10 = 0.1f;   // k10: 10 ms glide per grid step; off: where in the key buffers this stretch starts; at: samples since the grid point
        float raw (int c) const { const auto& i = control (c); const float x = c < kNumParams ? host[c] : st->get (c); return std::isfinite (x) ? std::clamp (x, i.lo, i.hi) : i.def; }
        float p (int f, int d) const { return raw (fxP (f, d)); }
        float m (int f, int d) const { return raw (fxM (f, d)); }      // a later dial
        int opt (int f, int k, int top) const { return std::clamp ((int) (raw (fxS (f, vA + k)) + 0.5f), 0, top); }
    };
    struct Unit { int l, r; };                                      // a speaker pair; r = -1: the centre alone
    inline int units (int nch, Unit* u) { u[0] = { 0, 1 }; if (nch < 6) return 1; u[1] = { 2, -1 }; u[2] = { 4, 5 }; if (nch < 8) return 3; u[3] = { 6, 7 }; return 4; }

    struct Module
    {
        virtual ~Module() = default;
        virtual void prepare (double sr, std::uint32_t seed) = 0;
        virtual void reseed (std::uint32_t) {}                      // no allocation; reset() follows
        virtual void reset() = 0;                                   // cheap: it runs on the audio thread when the effect is switched on
        virtual int hard (const Ctx&) const { return 0; }           // choices that cannot glide: a change fades the effect out, calls apply, fades it in
        virtual void apply (const Ctx&) {}
        virtual void tick (const Ctx&, bool snap) = 0;              // every kBlock samples
        virtual void run (const Ctx&, float* const* x, int nch, int n) = 0;   // in place, fully wet
        virtual int hold() const = 0;                               // samples of silence in and out before it may sleep
        virtual bool ownMix() const { return false; }               // mixes inside (its filters turn the phase of both sides alike)
        virtual bool fadesIn() const { return adds(); }             // its input fades in and out with it: a module that is late would start with a step
        virtual bool adds() const { return false; }                 // Mix: dry full up to 50 %, wet full from 50 %; else a plain cross-fade
        virtual bool lfe() const { return false; }                  // also works on the LFE; else that passes dry
        virtual void view (float* a, float* b, float& pos) const = 0;
    };
} }
