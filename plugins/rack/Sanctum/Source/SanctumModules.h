#pragma once

// Sanctum's module engines (plain C++, no JUCE). Each module is one 500-series card: prepare (rate), set (its own
// parameter values), process (one frame of up to 8 channels, in place), reset(), and a meter value or two.
// The kit's planned SkModule.h (docs/SANCTUM.md) will wrap these; they live here until a second plugin needs them.
//
// The analog part, the same in every module: nothing is perfectly still and nothing is perfectly clean.
//  - Drift: a slow random walk (a few tenths of a hertz), its own for every channel and every module, nudges cutoffs,
//    gains and time constants by a fraction of a percent, the way two channels of a real unit never quite agree.
//    The walk starts from a fixed seed, so a render repeats exactly.
//  - Saturation: a tanh stage with a little bias (even harmonics, as from a tube or a transformer), computed with
//    first-order antiderivative anti-aliasing so a hot signal does not fold back as a harsh edge.
//  - Each module has its own character on top (below): the high pass's soft corner, the console EQ's interacting
//    shelves and transformer, the compressor's four detector circuits, the low-end card's iron.

#include <cmath>
#include <cstdint>
#include <algorithm>

namespace snc::an
{
    constexpr double kPi = 3.14159265358979323846;
    constexpr int kMaxCh = 8;
    constexpr int kLfe = 3;   // L R C LFE Ls Rs Lsr Rsr: the new modules leave the LFE alone

    inline double dbToLin (double db) { return std::pow (10.0, db / 20.0); }
    inline double linToDb (double g)  { return 20.0 * std::log10 (std::max (1.0e-9, g)); }
    inline double onePoleCoef (double seconds, double rate) { return 1.0 - std::exp (-1.0 / (std::max (1.0e-5, seconds) * rate)); }

    //==========================================================================
    struct Rng
    {
        uint32_t s = 0x9e3779b9u;
        void seed (uint32_t v) { s = v ? v : 0x9e3779b9u; }
        double next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (double) s / 4294967295.0 * 2.0 - 1.0; }   // -1..1
    };

    // A slow random walk in -1..1: a new target every ~0.7 s, smoothed twice so it never steps.
    struct Drift
    {
        Rng rng;
        double target = 0.0, a = 0.0, b = 0.0, c1 = 0.0;
        int count = 0, period = 32768;
        void prepare (double rate, uint32_t seed, double hz = 0.35)
        {
            rng.seed (seed);
            period = std::max (64, (int) (rate / std::max (0.05, hz) * 0.25));
            c1 = onePoleCoef (1.0 / (2.0 * kPi * hz), rate);
            target = rng.next(); a = b = target * 0.5;
            count = 0;
        }
        double tick()
        {
            if (++count >= period) { count = 0; target = rng.next(); }
            a += c1 * (target - a);
            b += c1 * (a - b);
            return b;
        }
        // advance n samples at once (for values read every few samples)
        double tick (int n) { double v = b; for (int i = 0; i < n; ++i) v = tick(); return v; }
    };

    //==========================================================================
    // tanh with a bias (even harmonics) and first-order antiderivative anti-aliasing. DC from the bias is taken off.
    struct Sat
    {
        double x1 = 0.0, bias = 0.0, dc = 0.0;
        static double logCosh (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.69314718055994531; }
        void reset() { x1 = 0.0; }
        double shape (double x)   // x already scaled; returns tanh (x + bias) - tanh (bias), anti-aliased
        {
            const double u = x + bias, u1 = x1 + bias;
            const double d = u - u1;
            double y;
            if (std::abs (d) < 1.0e-6) y = std::tanh (0.5 * (u + u1));
            else y = (logCosh (u) - logCosh (u1)) / d;
            x1 = x;
            return y - std::tanh (bias);
        }
    };

    // The common colour stage: unity for small signals, rounding peaks above 1 / (k * headroom).
    struct Colour
    {
        Sat sat;
        double dcX = 0.0, dcY = 0.0, dcR = 0.9995;
        void prepare (double rate) { dcR = 1.0 - 2.0 * kPi * 6.0 / rate; reset(); }
        void reset() { sat.reset(); dcX = dcY = 0.0; }
        double process (double x, double k, double headroom = 2.5)
        {
            const double h = headroom;
            const double y = h * sat.shape (x * k / h) / k;
            // a DC blocker: the bias leaves a level-dependent offset
            const double o = y - dcX + dcR * dcY;
            dcX = y; dcY = o;
            return o;
        }
    };

    //==========================================================================
    // A state-variable filter (Simper's trapezoidal form): stable when its coefficients move. A new setting is reached
    // over the next kCtl samples (call step() once a sample), so a control sweep never steps at the update rate.
    constexpr int kCtl = 16;   // coefficients are worked out every 16 samples
    struct Svf
    {
        enum Type { lowpass, highpass, bell, lowShelf, highShelf };
        double k_[6] { 1.0, 0.0, 0.0, 1.0, 0.0, 0.0 }, t_[6] {}, d_[6] {};   // a1 a2 a3 m0 m1 m2: now, target, step
        int left = 0;
        bool fresh = true;
        double ic1[kMaxCh] {}, ic2[kMaxCh] {};
        void reset() { std::fill (ic1, ic1 + kMaxCh, 0.0); std::fill (ic2, ic2 + kMaxCh, 0.0); }
        void set (Type t, double fc, double q, double db, double rate, bool ramp = true)
        {
            fc = std::clamp (fc, 5.0, rate * 0.49);
            const double A = std::pow (10.0, db / 40.0);
            double g = std::tan (kPi * fc / rate), k = 1.0 / std::max (0.05, q);
            double m0 = 1.0, m1 = 0.0, m2 = 0.0;
            switch (t)
            {
                case lowpass:   m0 = 0.0; m1 = 0.0; m2 = 1.0; break;
                case highpass:  m0 = 1.0; m1 = -k;  m2 = -1.0; break;
                case bell:      k = 1.0 / (std::max (0.05, q) * A); m0 = 1.0; m1 = k * (A * A - 1.0); m2 = 0.0; break;
                case lowShelf:  g /= std::sqrt (A); m0 = 1.0; m1 = k * (A - 1.0); m2 = A * A - 1.0; break;
                case highShelf: g *= std::sqrt (A); m0 = A * A; m1 = k * (1.0 - A) * A; m2 = 1.0 - A * A; break;
            }
            const double a1 = 1.0 / (1.0 + g * (g + k));
            t_[0] = a1; t_[1] = g * a1; t_[2] = g * g * a1; t_[3] = m0; t_[4] = m1; t_[5] = m2;
            if (fresh || ! ramp) { std::copy (t_, t_ + 6, k_); left = 0; fresh = false; return; }
            for (int i = 0; i < 6; ++i) d_[i] = (t_[i] - k_[i]) / (double) kCtl;
            left = kCtl;
        }
        void step()
        {
            if (left <= 0) return;
            if (--left == 0) std::copy (t_, t_ + 6, k_);
            else for (int i = 0; i < 6; ++i) k_[i] += d_[i];
        }
        double process (double v0, int c)
        {
            const double v3 = v0 - ic2[c];
            const double v1 = k_[0] * ic1[c] + k_[1] * v3;
            const double v2 = ic2[c] + k_[1] * ic1[c] + k_[2] * v3;
            ic1[c] = 2.0 * v1 - ic1[c];
            ic2[c] = 2.0 * v2 - ic2[c];
            return k_[3] * v0 + k_[4] * v1 + k_[5] * v2;
        }
    };

    // A value glided towards its target (parameters change in steps; the sound must not)
    struct Glide
    {
        double v = 0.0, t = 0.0, c = 0.01;
        void prepare (double rate, double seconds) { c = onePoleCoef (seconds, rate); }
        void snap (double x) { v = t = x; }
        double next() { v += c * (t - v); return v; }
    };

    //==========================================================================
    // A module's frame of channels, and which of them it works on
    struct Frame
    {
        double x[kMaxCh] {};
        int n = 2;
        bool use (int c) const { return ! (n >= 6 && c == kLfe); }
    };

    // The IN key: a 20 ms crossfade between the module and the sound around it, so switching never clicks
    struct InFade
    {
        double mix = 1.0, target = 1.0, step = 0.001;
        void prepare (double rate) { step = 1.0 / (0.02 * rate); }
        void set (bool on) { target = on ? 1.0 : 0.0; }
        void snap() { mix = target; }
        bool active() const { return mix > 0.0 || target > 0.0; }
        double next() { if (mix < target) mix = std::min (target, mix + step); else if (mix > target) mix = std::max (target, mix - step); return mix; }
    };

    //==========================================================================
    // I VEIL: the filter. A high pass and a low pass with a soft corner (a touch below Butterworth, as a passive
    // network sags into its slope), the corners drifting a fraction of a percent per channel, and Drive: a
    // biased tanh between them, so the low pass smooths what the drive adds.
    class Veil
    {
    public:
        struct Params { bool in = true; double hp = 90.0, lp = 16000.0; int slope = 1; double drive = 0.0; };

        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            for (int c = 0; c < kMaxCh; ++c)
            {
                drift[c][0].prepare (r, 0x1001u + (uint32_t) c * 7919u, 0.3);
                drift[c][1].prepare (r, 0x1301u + (uint32_t) c * 6271u, 0.27);
                col[c].prepare (r); col[c].sat.bias = 0.08;
            }
            gHp.prepare (r, 0.03); gLp.prepare (r, 0.03); gDrive.prepare (r, 0.03); gK.prepare (r, 0.01);
            for (int s = 0; s < 4; ++s) { secW[s].prepare (r, 0.025); secQ[s].prepare (r * (1.0 / kCtl), 0.025); }
            reset();
        }
        void reset()
        {
            for (auto& ch : hp) for (auto& s : ch) s.reset();
            for (auto& ch : lp) for (auto& s : ch) s.reset();
            for (auto& c : col) { c.reset(); c.sat.bias = 0.08; }
            ctl = 0; heat = 0.0;
        }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            gHp.t = std::log (p.hp); gLp.t = std::log (p.lp); gDrive.t = p.drive;
            const int secs = p.slope == 0 ? 1 : (p.slope == 1 ? 2 : 4);
            // soft-cornered Q per section (Butterworth would be 0.707 / 0.54 1.31 / 0.51 0.60 0.90 2.56)
            static const double q1[4] = { 0.62, 0.62, 0.62, 0.62 }, q2[4] = { 0.52, 1.06, 1.06, 1.06 }, q4[4] = { 0.50, 0.58, 0.80, 1.55 };
            const double* q = secs == 1 ? q1 : (secs == 2 ? q2 : q4);
            for (int s = 0; s < 4; ++s) { secW[s].t = s < secs ? 1.0 : 0.0; secQ[s].t = q[s]; }
            if (snapNow)
            {
                gHp.snap (gHp.t); gLp.snap (gLp.t); gDrive.snap (gDrive.t); fade.snap();
                for (int s = 0; s < 4; ++s) { secW[s].snap (secW[s].t); secQ[s].snap (secQ[s].t); }
                update (true);
                gK.snap (driveK);
            }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            nUsed = f.n;
            if (ctl-- <= 0) { ctl = kCtl - 1; for (int i = 0; i < kCtl; ++i) { gHp.next(); gLp.next(); gDrive.next(); } update (false); }
            for (int s = 0; s < 4; ++s) secW[s].next();
            gK.next();
            for (int c = 0; c < nUsed; ++c) for (int s = 0; s < 4; ++s) { hp[c][s].step(); lp[c][s].step(); }
            if (mix <= 0.0) return;
            double hsum = 0.0, xsum = 0.0;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                double y = x;
                // all four sections always run (their state stays warm); a slope change fades sections in and out
                for (int s = 0; s < 4; ++s) { const double z = hp[c][s].process (y, c); y += secW[s].v * (z - y); }
                const double pre = y;
                y = col[c].process (y, gK.v);
                hsum += (y - pre) * (y - pre); xsum += pre * pre;
                for (int s = 0; s < 4; ++s) { const double z = lp[c][s].process (y, c); y += secW[s].v * (z - y); }
                f.x[c] = x + mix * (y - x);
            }
            const double h = xsum > 1.0e-12 ? std::sqrt (hsum / xsum) : 0.0;
            heat += 0.002 * (h - heat);
        }
        double meterHeat() const { return heat; }   // how much the drive adds, 0..about 0.3

    private:
        void update (bool)
        {
            for (auto& q : secQ) q.next();
            // every channel's two corners wander on their own (two channels of a real unit never quite agree)
            for (int c = 0; c < nUsed; ++c)
            {
                const double fh = std::exp (gHp.v) * (1.0 + 0.006 * drift[c][0].tick (kCtl)), fl = std::exp (gLp.v) * (1.0 + 0.006 * drift[c][1].tick (kCtl));
                for (int s = 0; s < 4; ++s)
                {
                    hp[c][s].set (Svf::highpass, fh, secQ[s].v, 0.0, rate);
                    lp[c][s].set (Svf::lowpass, std::min (fl, rate * 0.45), secQ[s].v, 0.0, rate);
                }
            }
            driveK = dbToLin (gDrive.v * 0.18);   // 0..18 dB into the stage
            gK.t = driveK;
        }

        double rate = 48000.0;
        Params prm;
        InFade fade;
        Svf hp[kMaxCh][4], lp[kMaxCh][4];
        Colour col[kMaxCh];
        Drift drift[kMaxCh][2];
        Glide gHp, gLp, gDrive, gK, secW[4], secQ[4];
        int ctl = 0, nUsed = 2;
        double driveK = 1.0, heat = 0.0;
    };

    //==========================================================================
    // II LITANY: the console EQ. Four bands; the outer two are shelves (or bells). Its colour:
    //  - bells widen when gentle and narrow when pushed (a proportional Q, as on the classic American consoles);
    //  - the low shelf has a little overshoot: a boost brings a slight dip above it, a cut a slight lift
    //    (the passive-EQ interaction engineers use to tighten a kick);
    //  - an output transformer that saturates the lows first (iron), so a heavy low end rounds before it clips;
    //  - every band's frequency drifts a fraction of a percent.
    class Litany
    {
    public:
        struct Params { bool in = true; double hg = 0, hf = 10000, pg = 0, pf = 3200, bg = 0, bf = 220, lg = 0, lf = 80; bool shelf = true; };

        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            for (int c = 0; c < kMaxCh; ++c) iron[c].prepare (r);
            for (int c = 0; c < kMaxCh; ++c)
                for (int i = 0; i < 4; ++i) drift[c][i].prepare (r, 0x2203u + (uint32_t) i * 104729u + (uint32_t) c * 15485863u, 0.25 + 0.05 * i);
            for (auto& g : gl) g.prepare (r, 0.04);
            ironLp = onePoleCoef (1.0 / (2.0 * kPi * 140.0), r);
            reset();
        }
        void reset()
        {
            for (auto& ch : band) for (auto& s : ch) s.reset();
            for (auto& s : lowDip) s.reset();
            for (auto& c : iron) { c.reset(); c.sat.bias = 0.18; }
            std::fill (lowSt, lowSt + kMaxCh, 0.0);
            ctl = 0;
        }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            const double t[8] = { p.hg, std::log (p.hf), p.pg, std::log (p.pf), p.bg, std::log (p.bf), p.lg, std::log (p.lf) };
            for (int i = 0; i < 8; ++i) { gl[i].t = t[i]; if (snapNow) gl[i].snap (t[i]); }
            if (snapNow) { fade.snap(); update(); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            nUsed = f.n;
            if (ctl-- <= 0) { ctl = kCtl - 1; for (int k = 0; k < kCtl; ++k) for (auto& g : gl) g.next(); update(); }
            for (int c = 0; c < nUsed; ++c) { for (auto& b : band[c]) b.step(); lowDip[c].step(); }
            if (mix <= 0.0) return;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                double y = band[c][3].process (x, c);
                y = lowDip[c].process (y, c);
                y = band[c][2].process (y, c);
                y = band[c][1].process (y, c);
                y = band[c][0].process (y, c);
                // the transformer: the lows (below ~140 Hz) go through the iron, the rest passes
                lowSt[c] += ironLp * (y - lowSt[c]);
                const double lo = lowSt[c];
                y = (y - lo) + iron[c].process (lo, 1.25, 1.6);
                f.x[c] = x + mix * (y - x);
            }
        }

    private:
        void update()
        {
            auto propQ = [] (double g) { return 0.55 + 0.11 * std::abs (g); };   // wide when gentle, narrow when pushed
            const double hg = gl[0].v, pg = gl[2].v, bg = gl[4].v, lg = gl[6].v;
            for (int c = 0; c < nUsed; ++c)
            {
                double d[4];
                for (int i = 0; i < 4; ++i) d[i] = 1.0 + 0.005 * drift[c][i].tick (kCtl);
                const double hf = std::exp (gl[1].v) * d[0], pf = std::exp (gl[3].v) * d[1], bf = std::exp (gl[5].v) * d[2], lf = std::exp (gl[7].v) * d[3];
                auto& b = band[c];
                if (prm.shelf)
                {
                    b[0].set (Svf::highShelf, hf, 0.62, hg, rate);           // a wide, sweet top shelf
                    b[3].set (Svf::lowShelf, lf, 0.92, lg, rate);            // overshoot: the bump / dip next to the shelf
                    lowDip[c].set (Svf::bell, lf * 2.6, 0.9, -0.22 * lg, rate);   // the passive-EQ interaction
                }
                else
                {
                    b[0].set (Svf::bell, hf, propQ (hg), hg, rate);
                    b[3].set (Svf::bell, lf, propQ (lg), lg, rate);
                    lowDip[c].set (Svf::bell, lf, 1.0, 0.0, rate);
                }
                b[1].set (Svf::bell, pf, propQ (pg), pg, rate);
                b[2].set (Svf::bell, bf, propQ (bg), bg, rate);
            }
        }

        double rate = 48000.0;
        Params prm;
        InFade fade;
        Svf band[kMaxCh][4], lowDip[kMaxCh];
        Colour iron[kMaxCh];
        double lowSt[kMaxCh] {}, ironLp = 0.01;
        Drift drift[kMaxCh][4];
        Glide gl[8];
        int ctl = 0, nUsed = 2;
    };

    //==========================================================================
    // IV BINDING: the compressor. One gain computer, four detector circuits (Character):
    //  Opto  soft 12 dB knee, slow attack, a release that lengthens the longer it has been held, tube colour
    //  VCA   feed-forward RMS, 4 dB knee, the times as set, almost clean
    //  FET   peak, fast, hard knee, the ratio pushed harder, odd-harmonic bite that grows with the gain taken off
    //  Glue  bus glue: RMS, wide knee, release that speeds up on transients, transformer colour
    // Every character drives its output stage a little harder the more it compresses (as real units do).
    // SC HP keeps the low end from pumping the whole sound. Stereo (and surround) are linked.
    class Binding
    {
    public:
        struct Params { bool in = true; int character = 1; double thr = -18, ratio = 4, att = 8, rel = 90, make = 0; bool autoMake = true, scHp = false; };

        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            for (int c = 0; c < kMaxCh; ++c) out[c].prepare (r);
            drift.prepare (r, 0x4007u, 0.4);
            gThr.prepare (r, 0.03); gRatio.prepare (r, 0.03); gMake.prepare (r, 0.05);
            gColour.prepare (r, 0.03); gBias.prepare (r, 0.03); gFet.prepare (r, 0.05);
            autoC = onePoleCoef (1.5, r);
            rmsC = onePoleCoef (0.012, r);
            reset();
        }
        void reset()
        {
            sc.reset();
            for (auto& o : out) o.reset();
            env = 0.0; ms = 0.0; held = 0.0; grDb = 0.0; avgGr = 0.0; meterGr = 0.0; crest = 0.0; fastEnv = 0.0; ctl = 0;
        }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            gThr.t = p.thr; gRatio.t = p.ratio; gMake.t = p.make;
            if (snapNow) { gThr.snap (p.thr); gRatio.snap (p.ratio); gMake.snap (p.make); fade.snap(); }
            sc.set (Svf::highpass, 120.0, 0.6, 0.0, rate, false);
            const double colours[4] = { 0.55, 0.15, 0.7, 0.35 }, biases[4] = { 0.22, 0.03, 0.0, 0.14 };
            gColour.t = colours[std::clamp (p.character, 0, 3)];
            gBias.t = biases[std::clamp (p.character, 0, 3)];
            gFet.t = p.character == 2 ? 1.25 : 1.0;
            if (snapNow) { gColour.snap (gColour.t); gBias.snap (gBias.t); gFet.snap (gFet.t); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            if (ctl-- <= 0)
            {
                ctl = kCtl - 1;
                for (int k = 0; k < kCtl; ++k) { gThr.next(); gRatio.next(); gMake.next(); }
                wob = 1.0 + 0.04 * drift.tick (kCtl);   // the time constants breathe a few percent
                times();
            }
            // the linked detector
            double det = 0.0;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double s = prm.scHp ? sc.process (f.x[c], c) : f.x[c];
                det = std::max (det, std::abs (s));
            }
            const int ch = prm.character;
            double lev;
            if (ch == 2) lev = det;                                      // FET: peak
            else { ms += rmsC * (det * det - ms); lev = std::sqrt (std::max (0.0, ms)) * 1.41; }   // RMS (scaled to read like peak on a sine)
            const double levDb = linToDb (lev + 1.0e-9);

            // gain computer with a soft knee
            const double knees[4] = { 12.0, 4.0, 2.0, 6.0 };
            const double knee = knees[std::clamp (ch, 0, 3)];
            gColour.next(); gBias.next(); gFet.next();
            for (auto& o : out) o.sat.bias = gBias.v;
            double ratio = gRatio.v * gFet.v;
            if (ch == 0) ratio = std::min (ratio, 10.0);
            const double over = levDb - gThr.v;
            double want;
            if (2.0 * over < -knee) want = 0.0;
            else if (2.0 * over > knee) want = over * (1.0 - 1.0 / ratio);
            else { const double t = over + knee * 0.5; want = (1.0 - 1.0 / ratio) * t * t / (2.0 * knee); }

            // the ballistics
            if (want > env)
            {
                env += aC * (want - env);
                held = std::min (1.0, held + holdUp);
            }
            else
            {
                double rc = rC;
                if (ch == 0) rc = rC + (rSlowC - rC) * held;              // opto: held longer, lets go slower
                if (ch == 3)                                              // glue: transients release faster
                {
                    fastEnv += 0.01 * (lev - fastEnv);
                    crest = lev > 1.0e-6 ? std::min (4.0, fastEnv / (std::sqrt (ms) + 1.0e-9)) : crest;
                    rc *= 1.0 + 0.6 * std::max (0.0, crest - 1.0);
                }
                env += rc * (want - env);
                held = std::max (0.0, held - holdDown);
            }
            grDb = env;
            avgGr += autoC * (grDb - avgGr);
            meterGr = std::max (grDb, meterGr * 0.9997);

            const double makeDb = gMake.v + (prm.autoMake ? 0.75 * avgGr : 0.0);
            const double gain = dbToLin (makeDb - grDb);
            // the output stage: harder the more it works
            const double k = dbToLin (gColour.v * (3.0 + 0.9 * std::min (grDb, 15.0)));
            const double grit = ch == 2 && gRatio.v >= 12.0 ? 1.4 : 1.0;   // FET past 12:1, all buttons in
            if (mix <= 0.0) return;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                const double y = out[c].process (x * gain, k * grit, 2.2);
                f.x[c] = x + mix * (y - x);
            }
        }
        double meterGrDb() const { return meterGr; }

    private:
        void times()
        {
            const int ch = prm.character;
            double att = prm.att, rel = prm.rel;
            if (ch == 0) { att = std::max (5.0, att * 1.6); rel *= 1.3; }
            if (ch == 2) { att = std::max (0.05, att * 0.25); rel *= 0.8; }
            if (ch == 3) { att = std::max (3.0, att); }
            aC = onePoleCoef (att * 0.001 * wob, rate);
            rC = onePoleCoef (rel * 0.001 * wob, rate);
            rSlowC = onePoleCoef ((rel * 0.001 + 1.2) * wob, rate);
            holdUp = 1.0 / (0.5 * rate);    // held for half a second: the opto's long release fully in
            holdDown = 1.0 / (2.0 * rate);
        }

        double rate = 48000.0;
        Params prm;
        InFade fade;
        Svf sc;
        Colour out[kMaxCh];
        Drift drift;
        Glide gThr, gRatio, gMake, gColour, gBias, gFet;
        double env = 0.0, ms = 0.0, held = 0.0, grDb = 0.0, avgGr = 0.0, meterGr = 0.0, crest = 0.0, fastEnv = 0.0;
        double aC = 0.01, rC = 0.001, rSlowC = 0.0001, autoC = 0.0001, rmsC = 0.001, holdUp = 0.0, holdDown = 0.0;
        double wob = 1.0;
        int ctl = 0;
    };

    //==========================================================================
    // VI UNDERTOW: the low end. The lows (below Tune x 1.6) are watched against the whole sound, and worked on:
    //  Weight below 0 (Tighten): a low shelf at Tune x 1.6 that pulls down when the lows climb above a set balance
    //    with the whole (a boomy note, a proximity swell), more the further they go, up to 14 dB at -100, on top
    //    of a gentle fixed cut. Quick on, slower off, so the boom goes and the punch stays.
    //  Weight above 0 (Weight): a resonant lift at Tune and harmonics of the lows from a driven iron stage, so the
    //    low end reads on small speakers without much more sub.
    //  Make Room: a dip in the low mids (Tune x 3.5, about 250 Hz at the default) that deepens while the lows play:
    //    the mud goes so the low end reads.
    // At 0 / 0 every filter is flat and the card passes the sound untouched.
    class Undertow
    {
    public:
        struct Params { bool in = true; double weight = 0.0, tune = 70.0, room = 0.0; };

        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            for (int c = 0; c < kMaxCh; ++c) iron[c].prepare (r);
            drift.prepare (r, 0x6113u, 0.3);
            gW.prepare (r, 0.04); gTune.prepare (r, 0.05); gRoom.prepare (r, 0.04);
            lowMsC = onePoleCoef (0.03, r);
            allMsC = onePoleCoef (0.35, r);
            attC = onePoleCoef (0.012, r);
            relC = onePoleCoef (0.14, r);
            reset();
        }
        void reset()
        {
            split.reset(); lift.reset(); shelf.reset(); mud.reset();
            for (auto& c : iron) { c.reset(); c.sat.bias = 0.25; }
            lowMs = allMs = 0.0; cutDb = 0.0; act = 0.0; meter = 0.0; ctl = 0;
        }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            gW.t = p.weight; gTune.t = std::log (p.tune); gRoom.t = p.room;
            if (snapNow) { gW.snap (gW.t); gTune.snap (gTune.t); gRoom.snap (gRoom.t); fade.snap(); update(); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            if (ctl-- <= 0) { ctl = kCtl - 1; for (int k = 0; k < kCtl; ++k) { gW.next(); gTune.next(); gRoom.next(); } update(); }
            split.step(); shelf.step(); lift.step(); mud.step();

            // the detector: the low band against the whole
            double lo2 = 0.0, all2 = 0.0;
            double lows[kMaxCh];
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) { lows[c] = 0.0; continue; }
                lows[c] = split.process (f.x[c], c);
                lo2 += lows[c] * lows[c]; all2 += f.x[c] * f.x[c];
            }
            lowMs += lowMsC * (lo2 - lowMs);
            allMs += allMsC * (all2 - allMs);
            const double ratioDb = 10.0 * std::log10 ((lowMs + 1.0e-12) / (allMs + 1.0e-12));   // the low band's share, dB
            const double w = gW.v / 100.0;
            const double a = std::clamp ((ratioDb + 18.0) / 15.0, 0.0, 1.0) * (allMs > 1.0e-8 ? 1.0 : 0.0);
            act += (a > act ? attC : relC) * (a - act);   // how present the lows are now, 0..1 (for Make Room)

            double wantCut = 0.0;
            if (w < 0.0)
            {
                const double balance = -6.0 + 4.0 * w;   // the share the lows may have: -6 dB, -10 dB at -100
                wantCut = std::clamp ((ratioDb - balance) * (0.8 + 1.2 * -w), 0.0, 14.0 * -w);
            }
            cutDb += (wantCut > cutDb ? attC : relC) * (wantCut - cutDb);
            meter = w < 0.0 ? -cutDb + 3.0 * w : 6.0 * w;   // what the card does to the lows, dB, for the window

            const double drive = w > 0.0 ? dbToLin (w * 20.0) : 1.0;
            const double harm = w > 0.0 ? 1.2 * w : 0.0;
            if (mix <= 0.0) return;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                double y = x;
                if (harm > 0.0) y += harm * (iron[c].process (lows[c], drive, 1.0) - lows[c]);   // the iron: only what it adds
                y = shelf.process (y, c);
                y = lift.process (y, c);
                y = mud.process (y, c);
                f.x[c] = x + mix * (y - x);
            }
        }
        double meterDb() const { return meter; }

    private:
        void update()
        {
            tuneHz = std::exp (gTune.v) * (1.0 + 0.006 * drift.tick (kCtl));
            const double w = gW.v / 100.0;
            split.set (Svf::lowpass, tuneHz * 1.6, 0.707, 0.0, rate);
            shelf.set (Svf::lowShelf, tuneHz * 1.6, 0.62, (w < 0.0 ? 3.0 * w : 0.0) - cutDb, rate);
            lift.set (Svf::bell, tuneHz, 1.3, w > 0.0 ? 6.0 * w : 0.0, rate);
            mud.set (Svf::bell, tuneHz * 3.5, 1.0, -8.0 * gRoom.v / 100.0 * (0.35 + 0.65 * act), rate);
        }

        double rate = 48000.0;
        Params prm;
        InFade fade;
        Svf split, lift, shelf, mud;
        Colour iron[kMaxCh];
        Drift drift;
        Glide gW, gTune, gRoom;
        double lowMs = 0.0, allMs = 0.0, cutDb = 0.0, act = 0.0, meter = 0.0, tuneHz = 70.0;
        double lowMsC = 0.001, allMsC = 0.0001, attC = 0.001, relC = 0.0001;
        int ctl = 0;
    };

    //==========================================================================
    // MATCH: the output held at the input's loudness (K-weighted, about 400 ms), turned down only.
    class Match
    {
    public:
        void prepare (double r)
        {
            rate = r;
            msC = onePoleCoef (0.4, r);
            gC = onePoleCoef (0.25, r);
            // K-weighting: a high shelf (+4 dB from about 1.7 kHz) and a high pass at 38 Hz
            for (auto* k : { &kin, &kout })
            {
                k->shelf.set (Svf::highShelf, 1681.0, 0.71, 4.0, r);
                k->hp.set (Svf::highpass, 38.0, 0.5, 0.0, r);
            }
            reset();
        }
        void reset() { kin.reset(); kout.reset(); msIn = msOut = 0.0; gain = 1.0; }
        double weigh (bool input, const double* x, int n)
        {
            auto& k = input ? kin : kout;
            double s = 0.0;
            for (int c = 0; c < std::min (n, 2); ++c) { const double y = k.hp.process (k.shelf.process (x[c], c), c); s += y * y; }
            return s;
        }
        // call once a frame with the dry input and the chain's output; returns the gain to apply (<= 1)
        double next (const double* in, const double* outp, int n)
        {
            msIn += msC * (weigh (true, in, n) - msIn);
            msOut += msC * (weigh (false, outp, n) - msOut);
            double want = 1.0;
            if (msIn > 1.0e-9 && msOut > 1.0e-12) want = std::min (1.0, std::sqrt (msIn / msOut));
            else if (msIn <= 1.0e-9) want = gain;   // silence in: hold
            gain += gC * (want - gain);
            return gain;
        }
    private:
        struct K { Svf shelf, hp; void reset() { shelf.reset(); hp.reset(); } };
        double rate = 48000.0, msC = 0.0001, gC = 0.0001, msIn = 0.0, msOut = 0.0, gain = 1.0;
        K kin, kout;
    };
}
