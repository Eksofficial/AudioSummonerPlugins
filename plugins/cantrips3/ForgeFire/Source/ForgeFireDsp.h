#pragma once

// Forge-fire DSP: split a sound into the parts of a hit, then into bands, and put an effect on each.
//
//   Delay   - 2.5 ms; the detector listens to the undelayed input, so the layers are already
//             set when a hit arrives (as in Bell of Silence).
//   Layers  - a fast follower over a slow one finds hits (Sense = how readily). Each hit starts
//             a timer: Attack for Attack Length, then Pump for Pump Length, then Sustain.
//             Steady sound is all Sustain. The three weights always sum to 1 (smoothed over
//             0.3 ms), so Attack + Pump + Sustain is the input, exactly.
//   Slots   - each of the three layers: out = Level x ((1 - Mix) x part + Mix x effect (part)).
//   Bands   - the sum goes through a 3-way Linkwitz-Riley split (the low band is run through
//             the high crossover's all-pass so the three add back flat), and each band has a
//             slot of its own. Two ways back: with every band Level at 0 dB the sound itself is
//             never filtered and only what each effect ADDS (its output minus its own dry band)
//             is summed in (no crossover phase shift, hits keep their punch; with no effect on, the
//             sound is untouched, bit for bit); when a band Level moves, the three processed bands
//             are summed instead (a band gain needs that), crossfaded over 20 ms.
//   Effects - Off, and:
//     Modal Bank  ten resonators per channel at the partials of a metal (Anvil, Blade, Bell, Plate,
//                 Pipe, Coins), driven by the part, so a hit rings like struck metal. Gain laws:
//                 Attack and Pump are fed short hits, so the ring is about as loud as the hit
//                 whatever Ring is; Sustain and the bands are fed steady sound, so the metal is
//                 level-matched to it.
//     Saturate    seven flavors, each its own shape, 2x oversampled (a 31-tap half-band FIR, 15
//                 samples of latency, which every slot shares): Ember (warm, biased tanh: even
//                 harmonics), Slag (a wavefolder: sine folds), Cinder (rectifier: octave-up grit),
//                 Quench (sticky: the drive backs off while it is loud and returns after), Rust
//                 (Chebyshev: made-up 3rd and 5th harmonics), Hammerhead (hard asymmetric clip),
//                 Molten (a slew limiter: edges smeared into triangles). Drive, Tone, Edge. A fixed
//                 compensation keeps the level near where it started. Nothing noisy is added.
//     Squash      an over-the-top compressor: Squash sets threshold (-3 to -60 dB) and ratio (2:1 to
//                 infinity) together, with automatic make-up; Attack 0.02 to 50 ms, Release 10 ms to
//                 2 s. Modes: Brickwall, Pump (the detector hears only below 150 Hz, so the bass
//                 ducks the whole sound, with a longer release), Upward (lifts what is quiet, up
//                 to +30 dB), Crush (attack and release shortened to distort).
//     Pitch Drop  the part is read back through a delay whose length grows while the pitch falls
//                 (up to 36 semitones over 30 ms to 2 s); every hit restarts it, and the old and
//                 new reads cross over in 4 ms. Curves: Drop, Dive, Snap, Tumble. Wobble adds a
//                 6.5 Hz waver. It reads from the slot's own delay line, so Mix 0 and a drop that
//                 has not started are the dry part, exactly.
//   Mix     - every slot: out = Level x (...). Modal Bank is additive (the part stays and Mix scales the ring that is
//             added to it, up to 300 %); Saturate, Squash and Pitch Drop are inserts (Mix crosses from the part to the effect).
//   (There is no dry path: the old Wet parameter is ignored and the output is always the processed sound.)
//   Output  - Output, then a look-ahead limiter at the Ceiling.
// With every Mix at 0 and every Level at 0 dB the output is the input delayed, exactly.
// Latency = 2.5 ms + 2 x 15 samples (every slot is aligned) + the limiter's 1.5 ms.
//
// Export (stems): setStemMode (true) forces the band split on and the stem () outputs hold the
// three layer outputs (0..2) and the three band outputs (3..5) of the last sample, before the limiter.
// Capture: ARM INPUT (command 0) records the next sound into memory slot 0, which the editor
// renders stems from.

#include "SkDsp.h"
#include "SkCapture.h"
#include "SkSpatial.h"
#include "ForgeFireParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ffr
{
    constexpr int kPartials = 10;
    constexpr int kFixLat = 15;                              // the oversampler's latency, in samples: every slot has it
    constexpr double kModalHit = 0.5, kModalSteady = 0.28;    // set from tests/t_ffr.cpp: hit law (Attack, Pump) and steady law (Sustain, bands)

    inline int clampi (int v, int lo, int hi) { return std::max (lo, std::min (hi, v)); }

    //==========================================================================
    // Modal Bank
    struct MatTable { double ratio[kPartials]; double amp[kPartials]; double decay; };
    inline const MatTable& material (int m)
    {
        static const MatTable t[kNumMats] = {
            { { 1, 2.756, 5.404, 8.933, 13.34, 18.64, 24.81, 31.87, 39.8, 48.6 },  { 1.0, 0.9, 0.7, 0.55, 0.4, 0.3, 0.22, 0.16, 0.12, 0.09 }, 0.5 },   // Anvil: a free bar, short and heavy
            { { 1, 2.4, 4.3, 6.6, 9.3, 12.5, 16.1, 20.2, 24.7, 29.7 },            { 1.0, 0.85, 0.7, 0.55, 0.45, 0.35, 0.28, 0.2, 0.15, 0.1 }, 1.3 },     // Blade: a long thin beam
            { { 0.5, 1, 1.19, 1.56, 2.0, 2.51, 2.66, 3.3, 4.1, 5.0 },             { 0.5, 1.0, 0.55, 0.4, 0.45, 0.2, 0.18, 0.1, 0.08, 0.05 }, 1.6 },      // Bell: a hum under a ring
            { { 1, 1.59, 2.14, 2.30, 2.65, 2.92, 3.50, 3.65, 4.06, 4.28 },        { 1.0, 0.8, 0.75, 0.7, 0.6, 0.55, 0.45, 0.4, 0.3, 0.25 }, 0.8 },       // Plate: a shield, armour
            { { 1, 2.0, 3.01, 4.03, 5.06, 6.1, 7.15, 8.2, 9.3, 10.4 },            { 1.0, 0.7, 0.55, 0.45, 0.35, 0.28, 0.22, 0.17, 0.13, 0.1 }, 1.0 },    // Pipe: a hollow tube
            { { 1, 1.83, 2.59, 3.77, 4.36, 5.62, 7.1, 8.4, 10.1, 12.3 },          { 1.0, 0.9, 0.8, 0.7, 0.6, 0.5, 0.4, 0.3, 0.22, 0.15 }, 0.35 },        // Coins: quick clinks
        };
        return t[clampi (m, 0, kNumMats - 1)];
    }

    // ten resonators per channel at the partials of a metal
    struct Modal
    {
        std::array<std::array<sk::Biquad, kPartials>, 2> f;
        std::array<double, kPartials> g {};
        int count = 0;

        void reset() { for (auto& c : f) for (auto& b : c) b.reset(); }

        void tune (double sr, int mat, double f0, double ring, double bright01, bool hitLaw)
        {
            const auto& m = material (mat);
            const double tilt = 1.3 - 1.1 * bright01, slope = 1.2 - 1.1 * bright01;
            const double tau0 = std::max (0.01, ring * m.decay);
            double norm = 0.0; count = 0;
            for (int k = 0; k < kPartials; ++k)
            {
                const double fk = f0 * m.ratio[k];
                if (fk >= sr * 0.45 || fk < 20.0) { g[(size_t) k] = 0.0; continue; }
                const double tau = std::min (8.0, std::max (0.004, tau0 * std::pow (f0 / fk, tilt)));
                const double q = std::max (1.5, sk::pi * fk * tau);
                for (auto& c : f) c[(size_t) k].bandpass (sr, fk, q);
                const double a = m.amp[k] * std::pow (std::max (0.05, m.ratio[k]), -slope * 0.5);
                g[(size_t) k] = a * (hitLaw ? (tau / 0.002) * kModalHit : std::sqrt (tau * sr) * kModalSteady);
                norm += a * a;
                count = k + 1;
            }
            const double nrm = norm > 0.0 ? 1.0 / std::sqrt (norm) : 0.0;
            for (auto& v : g) v *= nrm;
        }

        inline void process (double l, double r, double& ol, double& orr)
        {
            double a = 0.0, b = 0.0;
            for (int k = 0; k < count; ++k)
            {
                a += g[(size_t) k] * f[0][(size_t) k].process (l);
                b += g[(size_t) k] * f[1][(size_t) k].process (r);
            }
            ol = a; orr = b;
        }
    };

    //==========================================================================
    // 2x oversampling: a 31-tap Blackman-windowed half-band FIR up and down (15 samples of latency in all)
    struct Os2
    {
        static const std::array<double, 31>& kern()   // causal: h[n] = sinc ((n - 15) / 2) x Blackman, DC gain 2 (for the up side)
        {
            static const std::array<double, 31> k = []
            {
                std::array<double, 31> h {};
                for (int n = 0; n < 31; ++n)
                {
                    const double j = n - 15.0;
                    const double sinc = j == 0.0 ? 1.0 : std::sin (sk::pi * j * 0.5) / (sk::pi * j * 0.5);
                    const double w = 0.42 + 0.5 * std::cos (sk::pi * j / 15.0) + 0.08 * std::cos (2.0 * sk::pi * j / 15.0);
                    h[(size_t) n] = sinc * w;
                }
                return h;
            }();
            return k;
        }

        std::array<double, 32> hx {}, hs {};   // base-rate input history; 2x-rate output history
        int px = 0, ps = 0;

        void reset() { hx.fill (0.0); hs.fill (0.0); px = ps = 0; }

        inline void up (double x, double& y0, double& y1)
        {
            const auto& h = kern();
            hx[(size_t) (px & 31)] = x; ++px;
            double a = 0.0;
            for (int i = 0; i < 16; ++i) a += h[(size_t) (2 * i)] * hx[(size_t) ((px - 1 - i) & 31)];
            y0 = a;                                                        // 2x sample 2k
            y1 = hx[(size_t) ((px - 1 - 7) & 31)] * h[15];                   // 2x sample 2k + 1 (the half-band's pure delay)
        }

        // two 2x samples in, one base-rate sample out (the first of the pair is the one kept)
        inline double down (double s0, double s1)
        {
            const auto& h = kern();
            hs[(size_t) (ps & 31)] = s0; ++ps;
            double a = 0.0;
            for (int i = 0; i < 16; ++i) a += h[(size_t) (2 * i)] * hs[(size_t) ((ps - 1 - 2 * i) & 31)];
            a += h[15] * hs[(size_t) ((ps - 1 - 15) & 31)];
            hs[(size_t) (ps & 31)] = s1; ++ps;
            return 0.5 * a;
        }
    };

    //==========================================================================
    // Saturate: seven flavors
    struct Sat
    {
        struct Ch { Os2 os; double dcx = 0, dcy = 0, lp = 0, hs = 0, env = 0, slew = 0; };
        std::array<Ch, 2> ch;
        int flavor = 0;
        double drive = 1.0, comp = 1.0, edge = 0.5, tone = 0.0;
        double dcR = 0.999, toneC = 0.0, shelfC = 0.0, envA = 0.9, envR = 0.999, slewMax = 0.1;

        void reset() { for (auto& c : ch) c = Ch(); }

        void setup (double sr, int fl, double driveDb, double tone01, double edge01)
        {
            flavor = clampi (fl, 0, kNumFlavors - 1);
            drive = sk::dbToLin (driveDb);
            comp = 0.3 / std::tanh (0.3 * drive);
            edge = edge01; tone = tone01;
            dcR = 1.0 - sk::twoPi * 20.0 / sr;
            toneC = std::exp (-sk::twoPi * (20000.0 * std::pow (0.06, std::max (0.0, -tone01))) / sr);
            shelfC = std::exp (-sk::twoPi * 3000.0 / sr);
            envA = sk::timeCoef (0.001, sr * 2.0);
            envR = sk::timeCoef (0.03 + 0.3 * edge01, sr * 2.0);
            slewMax = 0.015 + 0.6 * (1.0 - edge01) * (1.0 - edge01);
        }

        inline double shape (Ch& c, double x) const
        {
            switch (flavor)
            {
                case vEmber: { const double b = edge * 0.9; return std::tanh (x + b) - std::tanh (b); }
                case vSlag:  { const double b = edge * 1.2; return 0.55 * (std::sin (1.8 * x + b) - std::sin (b)); }   // folds earlier than the sine of x would
                case vCinder: { const double t = std::tanh (x), e = edge * 0.8; return t * (1.0 - e) + e * 1.4 * std::abs (t); }
                case vQuench:
                {
                    const double a = std::abs (x);
                    c.env += (a - c.env) * (a > c.env ? (1.0 - envA) : (1.0 - envR));
                    return std::tanh (x / (1.0 + edge * 0.5 * c.env));
                }
                case vRust:  { const double t = std::tanh (x), t3 = t * t * t, t5 = t3 * t * t; return 0.7 * (t + edge * (0.55 * (4.0 * t3 - 3.0 * t) + 0.35 * (16.0 * t5 - 20.0 * t3 + 5.0 * t))); }
                case vHammerhead: { const double lo = -(1.0 - 0.7 * edge); return 0.85 * std::max (lo, std::min (1.0, x)) + 0.15 * std::tanh (x); }
                default:     // Molten
                {
                    const double t = std::tanh (x);
                    c.slew += std::max (-slewMax, std::min (slewMax, t - c.slew));
                    return c.slew * (1.0 + 0.4 * edge);
                }
            }
        }

        inline double one (Ch& c, double x)
        {
            double u0, u1;
            c.os.up (x, u0, u1);
            const double y = c.os.down (shape (c, u0 * drive), shape (c, u1 * drive)) * comp;
            // dc blocker, then tone: dark = a low-pass, bright = a shelf above 3 kHz
            const double d = y - c.dcx + dcR * c.dcy; c.dcx = y; c.dcy = d;
            if (tone < 0.0) { c.lp = toneC * c.lp + (1.0 - toneC) * d; return c.lp; }
            c.hs = shelfC * c.hs + (1.0 - shelfC) * d;
            return d + tone * 1.5 * (d - c.hs);
        }

        inline void process (double l, double r, double& ol, double& orr) { ol = one (ch[0], l); orr = one (ch[1], r); }
    };

    //==========================================================================
    // Squash: an over-the-top compressor
    struct Squash
    {
        int mode = 0;
        double thr = -40.0, ratio = 10.0, makeup = 0.0, knee = 6.0, aC = 0.5, rC = 0.001, g = 0.0, thrU = -30.0, ratioU = 3.0, scDet = 0.0;
        sk::Biquad lp;

        void reset() { g = 0.0; lp.reset(); }

        void setup (double sr, double amount, double atkMs, double relMs, int md)
        {
            mode = clampi (md, 0, kNumSquash - 1);
            thr = -(3.0 + 57.0 * amount);
            ratio = amount >= 0.97 ? 100.0 : 2.0 + 20.0 * amount;
            thrU = -10.0 - 40.0 * amount;
            ratioU = 1.0 + 5.0 * amount;
            makeup = mode == qUpward ? 0.0 : std::min (30.0, 0.6 * std::abs (thr) * (1.0 - 1.0 / ratio));
            double a = atkMs, r = relMs;
            if (mode == qPump) r *= 2.5;
            if (mode == qCrush) { a *= 0.2; r *= 0.25; }
            aC = 1.0 - std::exp (-1.0 / (std::max (0.00002, a * 0.001) * sr));
            rC = 1.0 - std::exp (-1.0 / (std::max (0.001, r * 0.001) * sr));
            lp.lowpass (sr, 150.0, 0.7071);
        }

        inline void process (double l, double r, double& ol, double& orr)
        {
            double det = std::max (std::abs (l), std::abs (r));
            if (mode == qPump) det = std::abs (lp.process (0.5 * (l + r))) * 2.5;   // only the bass is heard
            const double lvl = 20.0 * std::log10 (std::max (det, 1.0e-6));
            double target;
            if (mode == qUpward)
            {
                target = lvl < thrU ? std::min (30.0, (thrU - lvl) * (1.0 - 1.0 / ratioU)) : 0.0;
            }
            else
            {
                const double over = lvl - thr, slope = 1.0 - 1.0 / ratio;
                double gr;
                if (over <= -0.5 * knee) gr = 0.0;
                else if (over < 0.5 * knee) { const double t = over + 0.5 * knee; gr = slope * t * t / (2.0 * knee); }
                else gr = slope * over;
                target = -gr;
            }
            g += (target - g) * (target < g ? aC : rC);
            const double lin = std::exp (0.1151292546497 * (g + makeup));
            ol = l * lin; orr = r * lin;
        }
    };

    //==========================================================================
    // Pitch Drop: the part read back through a delay that grows while the pitch falls
    struct Pitch
    {
        std::array<std::vector<float>, 2> buf;
        unsigned mask = 0, w = 0;
        double sr = 48000.0, depth = 12.0, T = 0.3, wob = 0.0;
        int curve = 0;
        double d = 0.0, tau = -1.0, od = 0.0, ow = 0.0, owStep = 0.0, maxD = 100000.0;

        void prepare (double rate)
        {
            sr = rate;
            unsigned n = 1024; while (n < (unsigned) (3.2 * rate)) n <<= 1;
            for (auto& b : buf) b.assign (n, 0.0f);
            mask = n - 1; maxD = 0.9 * n;
            reset();
        }
        void reset() { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f); w = 0; d = od = ow = 0.0; tau = -1.0; }

        void setup (double dp, double timeS, double wobble01, int cv) { depth = dp; T = timeS; wob = wobble01; curve = clampi (cv, 0, kNumCurves - 1); }

        // a hit: the old read fades out over 4 ms while a new sweep starts from no delay
        void trigger()
        {
            if (d > 0.5) { od = d; ow = 1.0; owStep = 1.0 / (0.004 * sr); }
            d = 0.0; tau = 0.0;
        }

        static inline double hermite (double y0, double y1, double y2, double y3, double t)
        {
            const double c0 = y1, c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * t + c2) * t + c1) * t + c0;
        }
        // read ch at 'delay' samples behind the newest (delay >= 2)
        inline double read (int ch, double delay) const
        {
            const double pos = (double) (w - 1) - delay;
            const double fl = std::floor (pos);
            const unsigned i = (unsigned) (long long) fl;
            const double t = pos - fl;
            const auto& b = buf[(size_t) ch];
            return hermite (b[(i - 1) & mask], b[i & mask], b[(i + 1) & mask], b[(i + 2) & mask], t);
        }

        // dry = the input delayed by kFixLat exactly; wet = the dropping read
        inline void process (double l, double r, double& dl, double& dr, double& wl, double& wr)
        {
            buf[0][w & mask] = (float) l; buf[1][w & mask] = (float) r; ++w;
            double rr = 1.0;
            if (tau >= 0.0)
            {
                const double u = tau / (T * sr);
                double sh;
                switch (curve)
                {
                    case dDrop: sh = u < 1.0 ? (1.0 - std::exp (-5.0 * u)) / (1.0 - std::exp (-5.0)) : 1.0; break;
                    case dDive: sh = std::min (u, 1.0) * std::min (u, 1.0); break;
                    case dSnap: sh = u < 1.0 ? std::pow (std::sin (sk::pi * u), 0.6) : 0.0; break;
                    default:    sh = u < 1.0 ? (1.0 - std::exp (-4.0 * u)) / (1.0 - std::exp (-4.0)) : 1.0; break;
                }
                double semis = -depth * sh;
                if (wob > 0.0 && u < 1.5) semis += wob * std::sin (sk::twoPi * 6.5 * tau / sr) * (1.0 - std::min (1.0, u / 1.5));
                rr = std::exp2 (semis / 12.0);
                tau += 1.0;
                if (u >= (curve == dSnap ? 1.0 : 1.5)) { od = d; ow = 1.0; owStep = 1.0 / (0.03 * sr); d = 0.0; tau = -1.0; rr = 1.0; }
            }
            d = std::min (maxD, std::max (0.0, d + (1.0 - rr)));
            const double base = (double) kFixLat;
            dl = read (0, base); dr = read (1, base);
            wl = read (0, base + d); wr = read (1, base + d);
            if (ow > 0.0)
            {
                const double a = read (0, base + od), b = read (1, base + od);
                wl = (1.0 - ow) * wl + ow * a; wr = (1.0 - ow) * wr + ow * b;
                ow = std::max (0.0, ow - owStep);
            }
        }
    };

    // a short fixed delay (the alignment every slot has)
    struct Dly
    {
        std::array<std::array<double, 32>, 2> b {};
        int p = 0;
        void reset() { for (auto& c : b) c.fill (0.0); p = 0; }
        inline void process (double l, double r, double& ol, double& orr)
        {
            b[0][(size_t) (p & 31)] = l; b[1][(size_t) (p & 31)] = r; ++p;
            ol = b[0][(size_t) ((p - 1 - kFixLat) & 31)]; orr = b[1][(size_t) ((p - 1 - kFixLat) & 31)];
        }
    };

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 10.0;

        struct View
        {
            std::array<float, 3> layer {};          // the weights of Attack, Pump, Sustain now
            std::array<float, kSlots> slot {};      // 0..1: how loudly each slot's effect is working
            float level = 0;                        // 0..1: input level
            int   hits = 0;                         // counts every hit (the sparks fly on a change)
            float hitStrength = 0;                  // 0..1
            bool  armed = false, recording = false;
            int   captures = 0, memVersion = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, 6.0);
            la = std::max (1, (int) std::lround (0.0025 * sr));
            dl.assign ((size_t) la, 0.0); dr.assign ((size_t) la, 0.0);
            fast.set (sr, 0.00005, 0.008);
            slow.set (sr, 0.015, 0.15);
            cW = sk::timeCoef (0.0003, sr);
            cBw = sk::timeCoef (0.020, sr);
            cOut = sk::timeCoef (0.010, sr);
            limiter.prepare (sr);
            for (auto& p : pit) p.prepare (sr);
            last.fill (-1.0e9f);
            dirty = true;
            reset();
        }

        void reset()
        {
            std::fill (dl.begin(), dl.end(), 0.0); std::fill (dr.begin(), dr.end(), 0.0);
            wp = 0;
            fast.v = slow.v = 0.0;
            for (auto& m : modal) m.reset();
            for (auto& m : sat) m.reset();
            for (auto& m : sq) m.reset();
            for (auto& m : pit) m.reset();
            for (auto& m : dly) m.reset();
            bypassDly.reset(); dryDly1.reset(); dryDly2.reset();
            for (auto& x : xo) for (auto& c : x) for (auto& b : c) b.reset();
            bw = 0.0;
            tSince = 1000000000LL; strength = 0.0; wA = wP = 0.0; wS = 1.0;
            limiter.reset(); capture.reset();
            outG = tOut;
            slotView.fill (0.0);
            seenHits = hitCount;
        }

        int getLatencySamples() const { return la + 2 * kFixLat + limiter.latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }
        // the latency of the stems (before the limiter): the layers have one stage, the bands two
        int stemLatency (bool bands) const { return la + (bands ? 2 : 1) * kFixLat; }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int c) { if (c == 0) capture.toggle(); }
        void setStemMode (bool on) { stemMode = on; }
        double stem (int i, int ch) const { return stemV[(size_t) i][(size_t) ch]; }
        double outputGain() const { return tOut; }

        // ---- the sound the stems are rendered from (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
                mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            }
            ++memVersion;
        }

        //======================================================================
        void setParams (const float* v)
        {
            std::array<bool, kSlots> changedSlot {};
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i])
                {
                    changed = true; last[(size_t) i] = v[i];
                    if (i < kSlots * kFields) changedSlot[(size_t) (i / kFields)] = true;
                }
            if (! changed && ! dirty) return;

            thLo = 1.15 + (1.0 - v[pSense] * 0.01) * 3.0;
            sense = v[pSense] * 0.01;
            aLen = std::max (1.0, v[pAtkLen] * 0.001 * sr);
            pLen = std::max (1.0, v[pPumpLen] * 0.001 * sr);
            // Wet is gone: nothing of the original is ever blended back in parallel (the parameter stays only so older projects load)
            tOut = sk::dbToLin (v[pOutput]);
            solo = clampi ((int) std::lround (v[pSolo]), 0, 6);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            const double x1 = v[pXLow], x2 = std::max ((double) v[pXHigh], x1 * 1.5);
            for (int ch = 0; ch < 2; ++ch)
                for (int st = 0; st < 2; ++st)
                {
                    xo[0][(size_t) ch][(size_t) st].lowpass (sr, x1, 0.7071);  xo[1][(size_t) ch][(size_t) st].highpass (sr, x1, 0.7071);
                    xo[2][(size_t) ch][(size_t) st].lowpass (sr, x2, 0.7071);  xo[3][(size_t) ch][(size_t) st].highpass (sr, x2, 0.7071);
                    xo[4][(size_t) ch][(size_t) st].lowpass (sr, x2, 0.7071);  xo[5][(size_t) ch][(size_t) st].highpass (sr, x2, 0.7071);
                }

            for (int s = 0; s < kSlots; ++s)
            {
                fx[(size_t) s] = clampi ((int) std::lround (v[slotParam (s, fFx)]), 0, kNumFx - 1);
                mix[(size_t) s] = v[slotParam (s, fMix)] * 0.01;
                lev[(size_t) s] = sk::dbToLin (v[slotParam (s, fLevel)]);
                if (! (changedSlot[(size_t) s] || dirty)) continue;
                const float a = v[slotParam (s, fA)], b = v[slotParam (s, fB)], c = v[slotParam (s, fC)];
                const int t = (int) std::lround (v[slotParam (s, fType)]);
                switch (fx[(size_t) s])
                {
                    case xModal:    modal[(size_t) s].tune (sr, t, tuneHz (a), ringS (b), c * 0.01, s < 2); break;
                    case xSaturate: sat[(size_t) s].setup (sr, t, driveDb (a), (b - 50.0) / 50.0, c * 0.01); break;
                    case xSquash:   sq[(size_t) s].setup (sr, squashAmt (a), sqAttackMs (b), sqReleaseMs (c), t); break;
                    case xPitch:    pit[(size_t) s].setup (depthSt (a), dropS (b), c * 0.01, t); break;
                    default: break;
                }
            }
            gainMode = fxActive = false;
            for (int s = 3; s < kSlots; ++s)
            {
                if (fx[(size_t) s] != xOff && mix[(size_t) s] > 0.0) fxActive = true;
                if (std::abs (lev[(size_t) s] - 1.0) > 1.0e-6) gainMode = true;
            }
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // ARM INPUT
            if ((capture.armed || capture.recording) && capture.process (0.5 * (inL + inR), captureAllowed, mAudio.data(), mMeta.data(), cap))
                ++memVersion;

            // listen (undelayed)
            const double mid = 0.5 * (inL + inR);
            const double f = fast.process (mid), sl = slow.process (mid);
            double t = 0.0;
            if (sense > 0.0 && f >= 0.0004) t = std::min (1.0, std::max (0.0, (f / (sl + 0.0008) - thLo) / 0.8));
            if (tSince < (long long) (0.001 * sr)) strength = std::max (strength, t);
            if (t > 0.25 && tSince > (long long) (0.012 * sr)) { tSince = 0; strength = t; ++hitCount; hitStr = t; }
            else if (tSince < 1000000000LL) ++tSince;
            if (hitCount != seenHits)
            {
                seenHits = hitCount;
                for (int s = 0; s < kSlots; ++s) if (fx[(size_t) s] == xPitch) pit[(size_t) s].trigger();
            }

            // the layer weights for this moment
            double aT = 0.0, pT = 0.0;
            if (tSince < 1000000000LL)
            {
                const double ts = (double) tSince;
                aT = 1.0 - smooth ((ts / aLen - 0.7) / 0.6);
                const double sT = std::min (1.0 - aT, smooth (((ts - aLen) / pLen - 0.7) / 0.6));
                pT = std::max (0.0, 1.0 - aT - sT);
            }
            const double tA = strength * aT, tP = strength * pT;
            wA += (tA - wA) * (1.0 - cW); wP += (tP - wP) * (1.0 - cW);
            wS = 1.0 - wA - wP;

            // the delayed sound
            const double xl = dl[(size_t) wp], xr = dr[(size_t) wp];
            dl[(size_t) wp] = inL; dr[(size_t) wp] = inR;
            if (++wp >= la) wp = 0;

            const int sol = stemMode ? 0 : solo;   // (the stem export always renders every part)
            // layers, each through its slot
            const double w[3] = { wA, wP, wS };
            double yl = 0.0, yr = 0.0;
            for (int s = 0; s < 3; ++s)
            {
                double ol, orr; slotProcess (s, xl * w[s], xr * w[s], ol, orr);
                stemV[(size_t) s] = { ol, orr };
                if (sol >= 1 && sol <= 3 && s != sol - 1) continue;   // Solo: the other layers are not heard
                yl += ol; yr += orr;
            }

            // bands, each through its slot. Two ways to put them back together:
            //  - effects only (every Level 0 dB): the sound itself is untouched and only what the effects ADD is summed in
            //    (each slot's output minus its own dry band), so there is no crossover phase shift on the sound and hits keep their punch;
            //  - a band Level moved: the three processed bands are summed (the low band all-passed, so they add back flat), which
            //    is what a band gain needs; the two are crossfaded over 20 ms when you cross between them.
            const bool soloBand = sol >= 4;   // Solo: only one band is heard
            const bool doBands = fxActive || gainMode || stemMode || soloBand || bw > 0.0;
            bw += (((gainMode || soloBand) ? 1.0 : 0.0) - bw) * (1.0 - cBw);
            if (! gainMode && ! soloBand && bw < 1.0e-9) bw = 0.0;
            if (stemMode || soloBand) bw = 1.0;
            double byl, byr; bypassDly.process (yl, yr, byl, byr);
            double zl = byl, zr = byr;
            if (doBands)
            {
                double bl[3], br[3];
                split (0, yl, bl); split (1, yr, br);
                double sumL = 0.0, sumR = 0.0, addL = 0.0, addR = 0.0;
                for (int b = 0; b < 3; ++b)
                {
                    double ol, orr, dry[2]; slotProcess (sLow + b, bl[b], br[b], ol, orr, dry);
                    stemV[(size_t) (3 + b)] = { ol, orr };
                    if (soloBand && 3 + b != sol - 1) continue;   // Solo: the other bands are not heard
                    sumL += ol; sumR += orr; addL += ol - dry[0]; addR += orr - dry[1];
                }
                zl = (1.0 - bw) * (byl + addL) + bw * sumL; zr = (1.0 - bw) * (byr + addR) + bw * sumR;
            }

            {   // Wet: the dry sound at the plugin's own latency (the sound delayed, then through two slot-sized delays), for parallel use
                double a, b, c, e; dryDly1.process (xl, xr, a, b); dryDly2.process (a, b, c, e);
                zl = (1.0 - wet) * c + wet * zl; zr = (1.0 - wet) * e + wet * zr;
            }
            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { zl * outG, zr * outG };
            limiter.process (io, 2);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
            const double in2 = std::max (std::abs (inL), std::abs (inR)) * 2.0;
            levelV += (std::min (1.0, in2) - levelV) * (in2 > levelV ? 0.05 : 0.001);
        }

        void fillView (View& vw) const
        {
            vw.layer = { (float) wA, (float) wP, (float) wS };
            for (int s = 0; s < kSlots; ++s) vw.slot[(size_t) s] = (float) slotView[(size_t) s];
            vw.level = (float) levelV;
            vw.hits = hitCount;
            vw.hitStrength = (float) hitStr;
            vw.armed = capture.armed; vw.recording = capture.recording;
            vw.captures = capture.captures; vw.memVersion = memVersion;
        }

    private:
        static double smooth (double x) { x = std::min (1.0, std::max (0.0, x)); return x * x * (3.0 - 2.0 * x); }

        // one channel: low (all-passed to match), mid, high; 4th-order Linkwitz-Riley
        inline void split (int ch, double x, double* b)
        {
            auto run2 = [&] (int i, double v) { return xo[(size_t) i][(size_t) ch][1].process (xo[(size_t) i][(size_t) ch][0].process (v)); };
            const double low = run2 (0, x), rest = run2 (1, x);
            b[0] = run2 (4, low) + run2 (5, low);   // the low band through the high crossover's all-pass
            b[1] = run2 (2, rest);
            b[2] = run2 (3, rest);
        }

        // out = Level x ((1 - Mix) x part + Mix x effect (part)); every slot's output is kFixLat late
        inline void slotProcess (int s, double l, double r, double& ol, double& orr, double* dryOut = nullptr)
        {
            const int f = fx[(size_t) s];
            const double m = f == xOff ? 0.0 : mix[(size_t) s];   // 0..3 (above 1 only means more ring, for the additive Modal Bank)
            const double mi = std::min (1.0, m);
            double dlv, drv, wl = 0.0, wr = 0.0;
            if (m > 0.0 && f == xPitch) pit[(size_t) s].process (l, r, dlv, drv, wl, wr);
            else
            {
                dly[(size_t) s].process (l, r, dlv, drv);
                if (m > 0.0)
                    switch (f)
                    {
                        case xModal:    modal[(size_t) s].process (dlv, drv, wl, wr); break;
                        case xSaturate: sat[(size_t) s].process (l, r, wl, wr); break;     // its own latency is the same kFixLat
                        case xSquash:   sq[(size_t) s].process (dlv, drv, wl, wr); break;
                        default: break;
                    }
            }
            if (dryOut) { dryOut[0] = dlv; dryOut[1] = drv; }
            if (m > 0.0) slotView[(size_t) s] += (std::min (1.0, std::sqrt (0.5 * (wl * wl + wr * wr)) * 4.0) - slotView[(size_t) s]) * 0.0007;
            else slotView[(size_t) s] *= 0.999;
            if (f == xModal)   // additive: the part stays, the ring is added to it (Mix = how much ring)
            {
                ol = lev[(size_t) s] * (dlv + m * wl);
                orr = lev[(size_t) s] * (drv + m * wr);
            }
            else               // an insert: Mix crosses from the part to the effect
            {
                ol = lev[(size_t) s] * ((1.0 - mi) * dlv + mi * wl);
                orr = lev[(size_t) s] * ((1.0 - mi) * drv + mi * wr);
            }
        }

        double sr = 48000.0;
        int la = 120, wp = 0, cap = 480000;
        std::vector<double> dl, dr;
        sk::Env fast, slow;
        long long tSince = 1000000000LL;
        double strength = 0.0, thLo = 2.05, sense = 0.7, aLen = 384.0, pLen = 2880.0, wA = 0.0, wP = 0.0, wS = 1.0, cW = 0.99;
        int hitCount = 0, seenHits = 0; double hitStr = 0.0, levelV = 0.0;
        std::array<std::array<std::array<sk::Biquad, 2>, 2>, 6> xo;   // [filter][channel][stage]: LR4 low and high at the low crossover, then at the high crossover, then the low band's all-pass pair
        int solo = 0; bool gainMode = false, fxActive = false, stemMode = false; double bw = 0.0, cBw = 0.999;
        std::array<Modal, kSlots> modal;
        std::array<Sat, kSlots> sat;
        std::array<Squash, kSlots> sq;
        std::array<Pitch, kSlots> pit;
        std::array<Dly, kSlots> dly;
        Dly bypassDly, dryDly1, dryDly2;
        double wet = 1.0;
        std::array<std::array<double, 2>, 6> stemV {};
        std::array<int, kSlots> fx {};
        std::array<double, kSlots> mix {}, lev {}, slotView {};
        sk::Limiter limiter;
        sk::Capture capture;
        bool captureAllowed = true;
        std::vector<float> mAudio, mMeta;
        int memVersion = 0;
        double tOut = 1.0, outG = 1.0, cOut = 0.99;
        std::array<float, kNumParams> last {};
        bool dirty = true;
    };
}
