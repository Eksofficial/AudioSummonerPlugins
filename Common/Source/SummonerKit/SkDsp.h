#pragma once

// Summoner Kit DSP (plain C++, no JUCE).
//
// The building blocks behind Warband, pulled out so the newer plugins
// (Beastiary, Siegecraft, Haunt, Incant, Hearth, Weathercaller) can share them:
// the grain pitch shifter that gives every voice its own pitch, the 8-line
// feedback-delay-network reverb, the distance/occlusion filters, the look-ahead
// limiter, plus small helpers (noise, resonators, envelope followers).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace sk
{
    constexpr double pi    = 3.14159265358979323846;
    constexpr double twoPi = 2.0 * pi;

    inline int nextPow2 (int n) { int p = 1; while (p < n) p <<= 1; return p; }
    inline double frac (double x) { return x - std::floor (x); }
    inline double clampd (double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }
    inline double dbToLin (double db) { return std::pow (10.0, db / 20.0); }
    inline double lpCoef (double hz, double sr) { return std::exp (-twoPi * clampd (hz, 1.0, sr * 0.49) / sr); }
    inline double timeCoef (double seconds, double sr) { return std::exp (-1.0 / (std::max (seconds, 1.0e-5) * sr)); }

    // Fast sine of a 0..1 phase from a table.
    inline double sin01 (double phase)
    {
        static const std::array<double, 4097> table = []
        {
            std::array<double, 4097> t {};
            for (int i = 0; i <= 4096; ++i) t[(size_t) i] = std::sin (twoPi * i / 4096.0);
            return t;
        }();
        const double x = (phase - std::floor (phase)) * 4096.0;
        const int i = x < 4096.0 ? (int) x : 4095;   // (a phase a hair under a whole number rounds to 4096, one past the last step)
        const double f = x - i;
        return table[(size_t) i] + (table[(size_t) (i + 1)] - table[(size_t) i]) * f;
    }

    inline double hann01 (double phase) { return 0.5 - 0.5 * sin01 (phase + 0.25); }

    // Soft clipper (Warband's).
    inline double sat (double x)
    {
        return x > 3.0 ? 1.0 : (x < -3.0 ? -1.0 : x * (27.0 + x * x) / (27.0 + 9.0 * x * x));
    }

    // Equal-power pan, -1 (left) .. +1 (right), unity at centre.
    inline void panGains (double pan, double& gl, double& gr)
    {
        pan = clampd (pan, -1.0, 1.0);
        gl = std::cos ((pan + 1.0) * pi * 0.25) * 1.41421356;
        gr = std::sin ((pan + 1.0) * pi * 0.25) * 1.41421356;
    }

    //==========================================================================
    // xorshift random numbers (cheap, deterministic, audio-thread safe)
    struct Rng
    {
        uint32_t s = 0x9e3779b9u;
        void seed (uint32_t v) { s = v ? v : 0x9e3779b9u; for (int i = 0; i < 4; ++i) next(); }
        inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
        inline double uni() { return (next() >> 8) * (1.0 / 16777216.0); }           // 0..1
        inline double bip() { return uni() * 2.0 - 1.0; }                              // -1..1
        inline double range (double lo, double hi) { return lo + (hi - lo) * uni(); }
        inline int below (int n) { return n <= 1 ? 0 : (int) (uni() * n) % n; }
        inline bool chance (double p) { return uni() < p; }
    };

    //==========================================================================
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

        inline double process (double x)
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void reset() { z1 = z2 = 0; }
        void bypass() { b0 = 1; b1 = b2 = a1 = a2 = 0; }

        void lowpass (double sr, double f, double q = 0.7071)
        {
            const double w0 = twoPi * clampd (f, 10.0, sr * 0.47) / sr, al = std::sin (w0) / (2.0 * q), cs = std::cos (w0);
            const double a0 = 1.0 + al;
            b0 = (1.0 - cs) * 0.5 / a0; b1 = (1.0 - cs) / a0; b2 = b0;
            a1 = -2.0 * cs / a0; a2 = (1.0 - al) / a0;
        }
        void highpass (double sr, double f, double q = 0.7071)
        {
            const double w0 = twoPi * clampd (f, 10.0, sr * 0.47) / sr, al = std::sin (w0) / (2.0 * q), cs = std::cos (w0);
            const double a0 = 1.0 + al;
            b0 = (1.0 + cs) * 0.5 / a0; b1 = -(1.0 + cs) / a0; b2 = b0;
            a1 = -2.0 * cs / a0; a2 = (1.0 - al) / a0;
        }
        // Constant 0 dB peak gain band-pass.
        void bandpass (double sr, double f, double q)
        {
            const double w0 = twoPi * clampd (f, 10.0, sr * 0.47) / sr, al = std::sin (w0) / (2.0 * q), cs = std::cos (w0);
            const double a0 = 1.0 + al;
            b0 = al / a0; b1 = 0.0; b2 = -al / a0;
            a1 = -2.0 * cs / a0; a2 = (1.0 - al) / a0;
        }
        void peaking (double sr, double f, double q, double db)
        {
            const double A = std::pow (10.0, db / 40.0), w0 = twoPi * clampd (f, 10.0, sr * 0.47) / sr;
            const double al = std::sin (w0) / (2.0 * q), cs = std::cos (w0);
            const double a0 = 1.0 + al / A;
            b0 = (1.0 + al * A) / a0; b1 = -2.0 * cs / a0; b2 = (1.0 - al * A) / a0;
            a1 = -2.0 * cs / a0;      a2 = (1.0 - al / A) / a0;
        }
        // (opt-in) a bell that keeps its analog shape up to the top of the range (after Vicanek, "Matched Second Order Digital Filters",
        // 2016): poles by impulse invariance, zeros matching the analog magnitude at 0 Hz, the centre and Nyquist. A cut is the exact
        // inverse of the boost of the same size. Falls back to peaking() where the match is not possible. Same arguments as peaking().
        void peakingMatched (double sr, double f, double q, double db)
        {
            if (db == 0.0) { bypass(); return; }
            const double g = std::abs (db), A = std::pow (10.0, g / 40.0), w0 = twoPi * clampd (f, 10.0, sr * 0.47) / sr, qp = A * q;
            auto T = [&] (double w) { const double W = w / w0, u = 1.0 - W * W, n = A * W / q, d = W / (A * q); return (u * u + n * n) / (u * u + d * d); };
            const double zt = 1.0 / (2.0 * qp), e = std::exp (-zt * w0);
            const double pa1 = zt <= 1.0 ? -2.0 * e * std::cos (std::sqrt (1.0 - zt * zt) * w0) : -2.0 * e * std::cosh (std::sqrt (zt * zt - 1.0) * w0), pa2 = e * e;
            const double A0 = (1.0 + pa1 + pa2) * (1.0 + pa1 + pa2), A1 = (1.0 - pa1 + pa2) * (1.0 - pa1 + pa2), A2 = -4.0 * pa2;
            const double p1 = std::sin (0.5 * w0) * std::sin (0.5 * w0), p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
            const double B0 = T (0.0) * A0, B1 = T (pi) * A1;
            const double B2 = p2 > 1.0e-12 ? (T (w0) * (A0 * p0 + A1 * p1 + A2 * p2) - B0 * p0 - B1 * p1) / p2 : 0.0;
            const double r0 = std::sqrt (std::max (0.0, B0)), r1 = std::sqrt (std::max (0.0, B1)), W = 0.5 * (r0 + r1), disc = W * W + B2;
            const double nb0 = disc >= 0.0 ? 0.5 * (W + std::sqrt (disc)) : 0.0, nb1 = 0.5 * (r0 - r1), nb2 = nb0 > 1.0e-15 ? -B2 / (4.0 * nb0) : 0.0;
            if (p2 <= 1.0e-12 || disc < 0.0 || ! (nb0 > 1.0e-15) || ! std::isfinite (nb2) || w0 > 0.9 * pi) { peaking (sr, f, q, db); return; }
            if (db > 0.0) { b0 = nb0; b1 = nb1; b2 = nb2; a1 = pa1; a2 = pa2; }
            else { b0 = 1.0 / nb0; b1 = pa1 / nb0; b2 = pa2 / nb0; a1 = nb1 / nb0; a2 = nb2 / nb0; }   // the inverse of the boost
        }
        void highShelf (double sr, double f, double db)
        {
            const double A = std::pow (10.0, db / 40.0), w0 = twoPi * clampd (f, 10.0, sr * 0.47) / sr, cs = std::cos (w0);
            const double al = std::sin (w0) / 2.0 * std::sqrt (2.0);
            const double sq = 2.0 * std::sqrt (A) * al;
            const double a0 = (A + 1) - (A - 1) * cs + sq;
            b0 = A * ((A + 1) + (A - 1) * cs + sq) / a0;
            b1 = -2 * A * ((A - 1) + (A + 1) * cs) / a0;
            b2 = A * ((A + 1) + (A - 1) * cs - sq) / a0;
            a1 = 2 * ((A - 1) - (A + 1) * cs) / a0;
            a2 = ((A + 1) - (A - 1) * cs - sq) / a0;
        }
        void lowShelf (double sr, double f, double db)
        {
            const double A = std::pow (10.0, db / 40.0), w0 = twoPi * clampd (f, 10.0, sr * 0.47) / sr, cs = std::cos (w0);
            const double al = std::sin (w0) / 2.0 * std::sqrt (2.0);
            const double sq = 2.0 * std::sqrt (A) * al;
            const double a0 = (A + 1) + (A - 1) * cs + sq;
            b0 = A * ((A + 1) - (A - 1) * cs + sq) / a0;
            b1 = 2 * A * ((A - 1) - (A + 1) * cs) / a0;
            b2 = A * ((A + 1) - (A - 1) * cs - sq) / a0;
            a1 = -2 * ((A - 1) + (A + 1) * cs) / a0;
            a2 = ((A + 1) + (A - 1) * cs - sq) / a0;
        }
    };

    // One-pole low-pass (c = lpCoef).
    struct Lp1
    {
        double c = 0.0, s = 0.0;
        inline double process (double x) { s = c * s + (1.0 - c) * x; return s; }
    };

    // Attack/release envelope follower on |x|.
    struct Env
    {
        double a = 0.0, r = 0.0, v = 0.0;
        void set (double sr, double attackS, double releaseS) { a = timeCoef (attackS, sr); r = timeCoef (releaseS, sr); }
        inline double process (double x)
        {
            const double l = std::abs (x);
            v = l > v ? a * v + (1.0 - a) * l : r * v + (1.0 - r) * l;
            return v;
        }
    };

    //==========================================================================
    // Power-of-two ring buffer with fractional reads. read(0) = newest sample.
    struct Ring
    {
        std::vector<float> buf;
        int size = 0, mask = 0, pos = 0;

        void init (int minLength) { size = nextPow2 (std::max (minLength, 16)); mask = size - 1; buf.assign ((size_t) size, 0.0f); pos = 0; }
        void clear() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
        inline void push (double x) { buf[(size_t) pos] = (float) x; pos = (pos + 1) & mask; }

        inline double read (double d) const
        {
            double rp = (double) (pos - 1) - d;
            while (rp < 0.0) rp += size;
            const int ri = (int) rp;
            const double fr = rp - ri;
            return buf[(size_t) (ri & mask)] * (1.0 - fr) + buf[(size_t) ((ri + 1) & mask)] * fr;
        }
        inline double readInt (int d) const { return buf[(size_t) ((pos - 1 - d) & mask)]; }
        // a four-point (Hermite) read: keeps the highs at a fractional delay (opt-in; read() stays linear for the plugins that use it)
        inline double readCubic (double d) const
        {
            double rp = (double) (pos - 1) - d;
            while (rp < 0.0) rp += size;
            const int i = (int) rp; const double f = rp - i;
            const double y0 = buf[(size_t) ((i - 1) & mask)], y1 = buf[(size_t) (i & mask)], y2 = buf[(size_t) ((i + 1) & mask)], y3 = buf[(size_t) ((i + 2) & mask)];
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }
    };

    struct Allpass
    {
        std::vector<float> buf;
        int len = 16, pos = 0;
        void init (int length) { len = std::max (2, length); buf.assign ((size_t) len, 0.0f); pos = 0; }
        void clear() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
        inline double process (double x, double g)
        {
            const double bo = buf[(size_t) pos];
            const double v = x - g * bo;
            buf[(size_t) pos] = (float) v;
            if (++pos >= len) pos = 0;
            return bo + g * v;
        }
    };

    //==========================================================================
    // Warband's grain pitch shifter: three Hann-windowed taps sweep through a
    // delay window, so each voice can have its own pitch and reaction time.
    // Pitch moves formants with it (that's what makes big creatures sound big).
    struct Shifter
    {
        double phi = 0.0, inc = 0.0, win = 2000.0;

        void setWindow (double samples) { win = std::max (64.0, samples); }
        void setCents (double cents) { inc = (1.0 - std::pow (2.0, cents / 1200.0)) / win; }
        void setRatio (double ratio) { inc = (1.0 - ratio) / win; }

        inline double process (const Ring& r, double baseDelay)
        {
            double p = phi + inc;
            if (p >= 1.0) p -= 1.0;
            if (p < 0.0) p += 1.0;
            phi = p;
            double p2 = p + 0.33333333; if (p2 >= 1.0) p2 -= 1.0;
            double p3 = p + 0.66666667; if (p3 >= 1.0) p3 -= 1.0;
            return (r.read (baseDelay + p * win) * hann01 (p)
                  + r.read (baseDelay + p2 * win) * hann01 (p2)
                  + r.read (baseDelay + p3 * win) * hann01 (p3)) * 0.66666667;
        }
        // the same with four-point reads (opt-in): a shifter inside a feedback loop does not dull the sound on every pass
        inline double processHq (const Ring& r, double baseDelay)
        {
            double p = phi + inc;
            if (p >= 1.0) p -= 1.0;
            if (p < 0.0) p += 1.0;
            phi = p;
            double p2 = p + 0.33333333; if (p2 >= 1.0) p2 -= 1.0;
            double p3 = p + 0.66666667; if (p3 >= 1.0) p3 -= 1.0;
            return (r.readCubic (baseDelay + p * win) * hann01 (p)
                  + r.readCubic (baseDelay + p2 * win) * hann01 (p2)
                  + r.readCubic (baseDelay + p3 * win) * hann01 (p3)) * 0.66666667;
        }
    };

    //==========================================================================
    // Pitch tracker (YIN on a ~12 kHz decimated copy): f0 in Hz, voiced when sure.
    // Feed push() every sample; it analyses itself every ~320 decimated samples.
    struct Yin
    {
        static constexpr int N = 1024, W = 512;

        void prepare (double sr)
        {
            dec = std::max (1, (int) std::lround (sr / 12000.0));
            dsr = sr / dec;
            minLag = std::max (2, (int) (dsr / 650.0));
            maxLag = std::min (N - W - 2, (int) (dsr / 35.0));
            reset();
        }
        void reset()
        {
            buf.fill (0.0f); pos = 0; acc = 0; accSum = 0.0; hop = 0;
            f0 = 0.0; conf = 0.0; voiced = false;
        }
        inline void push (double in)
        {
            accSum += in;
            if (++acc >= dec)
            {
                buf[(size_t) pos] = (float) (accSum / dec);
                pos = (pos + 1) & (N - 1);
                acc = 0; accSum = 0.0;
                if (++hop >= 320) { hop = 0; analyse(); }
            }
        }

        double f0 = 0.0, conf = 0.0;
        bool voiced = false;

    private:
        void analyse()
        {
            const int len = W + maxLag;
            double e = 0.0;
            for (int j = 0; j < len; ++j)
            {
                x[(size_t) j] = buf[(size_t) ((pos - len + j) & (N - 1))];
                if (j < W) e += x[(size_t) j] * x[(size_t) j];
            }
            if (e / W < 2.0e-6) { voiced = false; return; }

            double running = 0.0;
            cmnd[0] = 1.0;
            for (int t = 1; t <= maxLag; ++t)
            {
                double d = 0.0;
                for (int j = 0; j < W; ++j) { const double df = x[(size_t) j] - x[(size_t) (j + t)]; d += df * df; }
                running += d;
                cmnd[(size_t) t] = running > 1.0e-12 ? d * t / running : 1.0;
            }
            int best = -1;
            for (int t = minLag; t < maxLag; ++t)
                if (cmnd[(size_t) t] < 0.18)
                {
                    best = t;
                    while (best + 1 < maxLag && cmnd[(size_t) (best + 1)] < cmnd[(size_t) best]) ++best;
                    break;
                }
            if (best < 0) { voiced = false; return; }

            double tau = best;
            if (best > 1 && best < maxLag)
            {
                const double a = cmnd[(size_t) (best - 1)], b = cmnd[(size_t) best], c = cmnd[(size_t) (best + 1)];
                const double den = a - 2.0 * b + c;
                if (std::abs (den) > 1.0e-9) tau += sk::clampd (0.5 * (a - c) / den, -1.0, 1.0);
            }
            const double f = dsr / tau;
            conf = 1.0 - cmnd[(size_t) best];
            if (f >= 35.0 && f <= 650.0 && conf > 0.8)
            {
                f0 = voiced && f0 > 0.0 ? f0 + (f - f0) * 0.5 : f;
                voiced = true;
            }
            else voiced = false;
        }

        std::array<float, N> buf {};
        std::array<float, N> x {};
        std::array<double, N> cmnd {};
        int pos = 0, acc = 0, hop = 0, dec = 4, minLag = 18, maxLag = 340;
        double accSum = 0.0, dsr = 12000.0;
    };

    //==========================================================================
    // Two-pole resonator for modal sounds (cups, steel, raindrops).
    struct Resonator
    {
        double c1 = 0, c2 = 0, g = 0, y1 = 0, y2 = 0;
        void set (double sr, double hz, double decayS, double gain = 1.0)
        {
            hz = clampd (hz, 20.0, sr * 0.45);
            const double r = std::exp (-6.9078 / (std::max (decayS, 0.001) * sr));
            c1 = 2.0 * r * std::cos (twoPi * hz / sr);
            c2 = -r * r;
            g = (1.0 - r) * gain * 2.0;
        }
        void reset() { y1 = y2 = 0; }
        inline double process (double x)
        {
            const double y = g * x + c1 * y1 + c2 * y2;
            y2 = y1; y1 = y;
            return y;
        }
        bool quiet() const { return std::abs (y1) + std::abs (y2) < 1.0e-6; }
    };

    // Pink-ish noise (Paul Kellet's economy filter).
    struct Pink
    {
        double b0 = 0, b1 = 0, b2 = 0;
        inline double process (double white)
        {
            b0 = 0.99765 * b0 + white * 0.0990460;
            b1 = 0.96300 * b1 + white * 0.2965164;
            b2 = 0.57000 * b2 + white * 1.0526913;
            return (b0 + b1 + b2 + white * 0.1848) * 0.18;
        }
    };

    // Brown noise (leaky integrator).
    struct Brown
    {
        double s = 0;
        inline double process (double white) { s = 0.995 * s + white * 0.06; return s * 2.2; }
    };

    // Slow smooth random walk 0..1 (for surges, gusts, presences).
    struct Drift
    {
        double v = 0.5, target = 0.5, coef = 0.999, timer = 0.0;
        void set (double sr, double secondsPerStep) { coef = timeCoef (secondsPerStep * 0.4, sr); stepS = secondsPerStep * sr; }
        inline double process (Rng& rng, int samples = 1)
        {
            timer -= samples;
            if (timer <= 0.0) { target = rng.uni(); timer = stepS * (0.5 + rng.uni()); }
            const double c = samples == 1 ? coef : std::pow (coef, (double) samples);
            v = c * v + (1.0 - c) * target;
            return v;
        }
        double stepS = 44100.0;
    };

    //==========================================================================
    // Warband's outdoor tail: an 8-line feedback delay network with a
    // Householder mix and slowly moving line lengths. Size scales every line.
    class Fdn8
    {
    public:
        static constexpr int NF = 8;

        void prepare (double sampleRate, double maxSize = 2.5, uint32_t seed = 1234567u)
        {
            sr = sampleRate;
            Rng r; r.seed (seed);
            const double ms[NF] = { 37.1, 43.7, 51.3, 59.9, 68.3, 77.9, 89.3, 101.9 };
            for (int i = 0; i < NF; ++i)
            {
                baseLen[i] = ms[i] * 0.001 * sr;
                ph[i] = ph0[i] = r.uni();
                phInc[i] = (0.07 + 0.25 * r.uni()) / sr;
                line[(size_t) i].init ((int) (baseLen[i] * maxSize + 0.004 * sr + 64));
            }
            const double dms[4] = { 4.7, 7.1, 11.3, 16.9 };
            for (int i = 0; i < 4; ++i) diff[(size_t) i].init ((int) (dms[i] * 0.001 * sr * std::min (maxSize, 2.0)));
            maxScale = maxSize;
            set (1.0, 1.5, 7000.0, 1.0);
            reset();
        }

        void reset()
        {
            for (auto& l : line) l.clear();
            for (auto& d : diff) d.clear();
            lp.fill (0.0);
        }
        // reset(), and the wobble starts over too: for an engine that must repeat itself exactly (reset() leaves the wobble where it is)
        void restart() { reset(); for (int i = 0; i < NF; ++i) ph[i] = ph0[i]; }

        // size: line-length scale, rt60: seconds, dampHz: per-pass air absorption,
        // mod: line wobble (1 = Warband's amount; Haunt pushes it further).
        void set (double size, double rt60, double dampHz, double mod)
        {
            size = clampd (size, 0.2, maxScale);
            for (int i = 0; i < NF; ++i)
            {
                len[i] = baseLen[i] * size;
                g[i] = std::pow (10.0, -3.0 * (len[i] / sr) / std::max (rt60, 0.05));
            }
            dampC = lpCoef (dampHz, sr);
            modDepth = 0.0007 * sr * mod;
        }

        void setDiffusion (double amount) { diffG = clampd (amount, 0.0, 0.75); }

        inline void process (double in, double& outL, double& outR)
        {
            double o[NF];
            processMulti (in, o, outL, outR);
        }

        // Also gives the 8 decorrelated line outputs (for surround / binaural).
        inline void processMulti (double in, double* o, double& outL, double& outR)
        {
            if (diffG > 0.0)
                for (auto& d : diff) in = d.process (in, diffG);

            double sum = 0.0;
            for (int i = 0; i < NF; ++i)
            {
                double p = ph[i] + phInc[i];
                if (p >= 1.0) p -= 1.0;
                ph[i] = p;
                const double d = len[i] + modDepth * (1.0 + sin01 (p));
                const double x = line[(size_t) i].read (d);
                lp[(size_t) i] = dampC * lp[(size_t) i] + (1.0 - dampC) * x;
                o[i] = lp[(size_t) i] * g[i];
                sum += o[i];
            }
            const double hh = sum * (2.0 / NF);
            for (int i = 0; i < NF; ++i)
                line[(size_t) i].push ((o[i] - hh) + in * ((i & 1) ? -0.5 : 0.5));

            outL = (o[0] - o[2] + o[4] - o[6] + 0.5 * (o[1] - o[7])) * 0.55;
            outR = (o[1] - o[3] + o[5] - o[7] + 0.5 * (o[2] - o[4])) * 0.55;
        }

    private:
        double sr = 44100.0, maxScale = 2.5;
        std::array<Ring, NF> line;
        std::array<Allpass, 4> diff;
        double baseLen[NF] = {}, len[NF] = {}, g[NF] = {}, ph[NF] = {}, ph0[NF] {}, phInc[NF] = {};
        std::array<double, NF> lp {};
        double dampC = 0.5, modDepth = 10.0, diffG = 0.6;
    };

    //==========================================================================
    // Warband's distance occlusion: a presence dip, a high shelf and a little
    // low-mid loss, scaled 0..1. Used for distance, shelter and walls.
    struct Occluder
    {
        Biquad pk, sh, gr;
        void set (double sr, double amount, double shelfHz = 3500.0)
        {
            amount = clampd (amount, 0.0, 1.5);
            pk.peaking (sr, 2600.0, 0.8, -8.0 * amount);
            sh.highShelf (sr, shelfHz, -10.0 * amount);
            gr.peaking (sr, 450.0, 1.0, -3.5 * amount);
        }
        inline double process (double x) { return gr.process (sh.process (pk.process (x))); }
        void reset() { pk.reset(); sh.reset(); gr.reset(); }
    };

    //==========================================================================
    // Warband's look-ahead limiter at the ceiling, linked across up to 8 channels.
    class Limiter
    {
    public:
        static constexpr int MaxCh = 8;

        // Opt-in, for sound with a lot of bass: 8 ms of look-ahead (the gain ramps are slower than a bass cycle, so they do not
        // modulate it into distortion or pops), a 220 ms release, and a true-peak estimate (the peak between samples is found
        // too, so an export or an MP3 does not clip at the ceiling). Latency is the look-ahead (8 ms).
        void prepareBassSafe (double sr, double lookMs = 8.0, double releaseMs = 220.0)
        {
            prepare (sr, lookMs, releaseMs, true);
        }

        void prepare (double sr, double lookMs = 1.5, double releaseMs = 80.0, bool truePeak = false)
        {
            tp = truePeak;
            delay = std::max (1, (int) std::round (lookMs * 0.001 * sr));
            buf.assign ((size_t) (MaxCh * (delay + 1)), 0.0);
            req.assign ((size_t) (delay + 1), 1.0);
            held.assign ((size_t) (delay + 1), 1.0);
            relC = timeCoef (releaseMs * 0.001, sr);
            reset();
        }
        void reset()
        {
            std::fill (buf.begin(), buf.end(), 0.0);
            std::fill (req.begin(), req.end(), 1.0);
            std::fill (held.begin(), held.end(), 1.0);
            pos = 0; rel = 1.0; minReq = 1.0; sum = (double) (delay + 1);
            for (auto& h : hist) h = { 0.0, 0.0, 0.0 };
            for (auto& h : ring) h.fill (0.0);
            at = 0;
        }
        // Opt-in, after prepareBassSafe(): the peak between samples is read through an 8x, 32-tap interpolator instead of the cubic, which misses up to
        // 2 dB on sharp high material. The sound waits kFirWait samples more, so that the gain is down when the peak arrives (latency() says so).
        void preciseTruePeak()
        {
            fine = true; const double pi = 3.14159265358979323846;
            for (int p = 0; p < kFirPhases; ++p)
            {
                double sum = 0.0; const double frac = (double) (p + 1) / (double) (kFirPhases + 1);
                for (int k = 0; k < kFirTaps; ++k)
                {
                    const double x = (double) (k - kFirWait + 1) - frac, sinc = std::sin (pi * x) / (pi * x), w = 0.42 + 0.5 * std::cos (pi * x / kFirWait) + 0.08 * std::cos (2.0 * pi * x / kFirWait);
                    fir[p][k] = sinc * w; sum += fir[p][k];
                }
                for (int k = 0; k < kFirTaps; ++k) fir[p][k] /= sum;
            }
            reset();
        }
        int latency() const { return delay + (fine ? kFirWait : 0); }
        void setCeiling (double lin) { ceiling = lin; }
        double gainReduction() const { return rel; }

        // n channels in place (n <= 8)
        inline void process (double* io, int n)
        {
            const int len = delay + 1;
            double pk = 0.0;
            for (int c = 0; c < n; ++c) pk = std::max (pk, std::abs (io[c]));
            if (fine)
            {
                pk = 0.0;
                for (int c = 0; c < n; ++c)
                {
                    auto& h = ring[(size_t) c];
                    h[(size_t) at] = h[(size_t) (at + kFirTaps)] = io[c];                       // written twice: the newest 32 always lie in a row
                    const double* x = h.data() + at + 1;                                        // oldest first
                    const double out = x[kFirWait - 1];                                         // the sample that leaves the detector, kFirWait behind
                    double m = std::abs (out);
                    const double near = std::max ({ m, std::abs (x[kFirWait]), std::abs (x[kFirWait - 2]), std::abs (x[kFirWait + 1]) });
                    if (near * 3.0 > ceiling)                                                   // quiet stretches cannot reach the ceiling between samples
                        for (int p = 0; p < kFirPhases; ++p)
                        {
                            double y = 0.0;
                            for (int k = 0; k < kFirTaps; ++k) y += fir[p][k] * x[k];
                            m = std::max (m, std::abs (y));
                        }
                    pk = std::max (pk, m);
                    io[c] = out;
                }
                at = (at + 1) % kFirTaps;
            }
            else if (tp)
            {
                // the peak between samples: a cubic through the last four samples, at a quarter, a half and three quarters of the way between the middle two
                for (int c = 0; c < n; ++c)
                {
                    auto& h = hist[(size_t) c];
                    const double p0 = h[2], p1 = h[1], p2 = h[0], p3 = io[c];
                    for (int q = 1; q <= 3; ++q)
                    {
                        const double f = 0.25 * q;
                        const double y = p1 + 0.5 * f * (p2 - p0 + f * (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3 + f * (3.0 * (p1 - p2) + p3 - p0)));
                        pk = std::max (pk, std::abs (y));
                    }
                    h[2] = h[1]; h[1] = h[0]; h[0] = io[c];
                }
            }
            // window minimum, exact: only rescan when the sample that leaves was the minimum
            const double oldReq = req[(size_t) pos];
            const double newReq = pk > ceiling ? ceiling / pk : 1.0;
            req[(size_t) pos] = newReq;
            if (newReq <= minReq) minReq = newReq;
            else if (oldReq <= minReq)
            {
                minReq = 1.0;
                for (int i = 0; i < len; ++i) minReq = std::min (minReq, req[(size_t) i]);
            }
            const double h = minReq;
            rel = h < rel ? h : relC * rel + (1.0 - relC) * h;
            sum += rel - held[(size_t) pos];
            held[(size_t) pos] = rel;
            const double gg = std::min (sum / len, 1.0);
            const int rd = (pos + 1) % len;
            for (int c = 0; c < n; ++c)
            {
                buf[(size_t) (MaxCh * pos + c)] = io[c];
                io[c] = clampd (buf[(size_t) (MaxCh * rd + c)] * gg, -ceiling, ceiling);
            }
            if (++pos >= len) pos = 0;
        }

        inline void process (double inL, double inR, double& outL, double& outR)
        {
            double io[2] = { inL, inR };
            process (io, 2);
            outL = io[0]; outR = io[1];
        }

    private:
        int delay = 64, pos = 0;
        std::vector<double> buf, req, held;
        double minReq = 1.0, rel = 1.0, sum = 65.0, relC = 0.99, ceiling = 0.89;
        bool tp = false;                                   // true-peak detection (prepareBassSafe)
        std::array<std::array<double, 3>, MaxCh> hist {};  // the last three input samples per channel
        static constexpr int kFirTaps = 32, kFirWait = 16, kFirPhases = 7;
        bool fine = false;                                 // preciseTruePeak()
        double fir[kFirPhases][kFirTaps] {};
        std::array<std::array<double, 2 * kFirTaps>, MaxCh> ring {};
        int at = 0;
    };

    //==========================================================================
    // Distance model shared by the map-based plugins: level, air absorption
    // (low-pass) and time of flight.
    inline double distanceGain (double metres, double ref = 10.0, double exponent = 0.8)
    {
        return std::pow (1.0 + std::max (0.0, metres) / ref, -exponent);
    }
    inline double airCutoff (double metres, double damping = 1.0)
    {
        return clampd (18000.0 * std::exp (-std::max (0.0, metres) * damping / 70.0), 400.0, 20000.0);
    }

    //==========================================================================
    // Windowed-sinc resampling for loaded / saved sounds (not for real time).
    // ratio = source rate / destination rate. Going down in rate, the kernel is
    // widened so everything above the new Nyquist is filtered out (no
    // aliasing); going up, the original highs are kept intact. 16 zero
    // crossings each side, Blackman window, read from a fine table.
    inline void resampleSinc (const float* src, int srcLen, double ratio, float* dst, int dstLen)
    {
        if (dstLen <= 0) return;
        if (srcLen <= 0) { std::fill (dst, dst + dstLen, 0.0f); return; }
        if (std::abs (ratio - 1.0) < 1.0e-9)
        {
            for (int i = 0; i < dstLen; ++i) dst[i] = i < srcLen ? src[i] : 0.0f;
            return;
        }
        static constexpr int zeros = 16, res = 512;   // static: MSVC won't let the lambda below use plain locals uncaptured
        static const std::vector<float> table = []
        {
            std::vector<float> t ((size_t) (zeros * res + 2), 0.0f);
            for (int i = 0; i <= zeros * res; ++i)
            {
                const double u = (double) i / res;                       // in zero crossings
                const double sinc = i == 0 ? 1.0 : std::sin (pi * u) / (pi * u);
                const double w = 0.42 + 0.5 * std::cos (pi * u / zeros) + 0.08 * std::cos (twoPi * u / zeros);
                t[(size_t) i] = (float) (sinc * w);
            }
            return t;
        }();
        const double fc = std::min (1.0, 1.0 / ratio) * 0.97;           // a little under Nyquist
        const double half = zeros / fc;                                  // kernel half-width in source samples
        for (int i = 0; i < dstLen; ++i)
        {
            const double t = i * ratio;
            const int k0 = std::max (0, (int) std::ceil (t - half));
            const int k1 = std::min (srcLen - 1, (int) std::floor (t + half));
            double acc = 0.0;
            for (int k = k0; k <= k1; ++k)
            {
                const double u = std::abs (t - k) * fc * res;
                const int j = (int) u;
                if (j >= zeros * res) continue;
                const double fr = u - j;
                acc += src[k] * (table[(size_t) j] + (table[(size_t) j + 1] - table[(size_t) j]) * fr);
            }
            dst[i] = (float) (acc * fc);
        }
    }
}
