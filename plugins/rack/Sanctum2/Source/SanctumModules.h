#pragma once

// Sanctum's module engines (plain C++, no JUCE). Each module is one 500-series card: prepare (rate), set (its own
// parameter values), process (one frame of up to 8 channels, in place), reset(), and a meter value or two.
// The kit's planned SkModule.h (retired/Sanctum/SANCTUM.md) will wrap these; they live here until a second plugin needs them.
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
#include <array>
#include <vector>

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

    // One slow random walk in -1..1: a new target every so often, smoothed twice so it never steps.
    struct Walk
    {
        Rng rng;
        double target = 0.0, a = 0.0, b = 0.0, c1 = 0.0;
        int count = 0, period = 32768;
        void prepare (double rate, uint32_t seed, double hz)
        {
            rng.seed (seed);
            period = std::max (64, (int) (rate / std::max (0.005, hz) * 0.25));
            c1 = onePoleCoef (1.0 / (2.0 * kPi * hz), rate);
            target = rng.next(); a = b = target * 0.5;
            count = (int) (rng.next() * 0.5 * period + 0.5 * period);
        }
        double tick()
        {
            if (++count >= period) { count = 0; target = rng.next(); }
            a += c1 * (target - a);
            b += c1 * (a - b);
            return b;
        }
    };

    // Thermal drift in -1..1: four walks an octave or two apart, summed, so the wander has as much in the slow
    // octaves as in the quick ones (about 1/f, like the drift of a warm circuit) and never comes round the same way.
    struct Drift
    {
        Walk w[4];
        double v = 0.0;
        void prepare (double rate, uint32_t seed, double hz = 0.35)
        {
            static const double mul[4] = { 0.12, 0.35, 1.0, 2.6 };
            for (int i = 0; i < 4; ++i) w[i].prepare (rate, seed * 2654435761u + (uint32_t) i * 40503u + 1u, hz * mul[i]);
            v = 0.0;
        }
        double tick()
        {
            const double s = 0.62 * (w[0].tick() + w[1].tick() + w[2].tick() + w[3].tick());
            v = s / (1.0 + std::abs (s) * 0.25);
            return v;
        }
        // advance n samples at once (for values read every few samples)
        double tick (int n) { double r = v; for (int i = 0; i < n; ++i) r = tick(); return r; }
    };

    //==========================================================================
    // tanh with a bias (even harmonics) and first-order antiderivative anti-aliasing. DC from the bias is taken off.
    // First-order antiderivative anti-aliasing averages the curve over the last two samples, so for a small signal it is
    // the two-sample mean (1 + z^-1) / 2: -1.2 dB at 8 kHz, -3 at 12, -6 at 16, -10 at 19 (at 48 kHz), in every stage that
    // uses it. Until 0.15 nothing made up for it, and a chain of cards lost 15 dB at 12 kHz before any control was turned.
    // FLAT: a one-pole lift after the stage, (1 + r) / (1 + r z^-1), with r = 0.65: together with the mean, within 0.6 dB
    // to 16 kHz and 1.5 dB at 19 kHz, unity at DC, and never above unity for a small signal (so a loop stays stable).
    constexpr double kFlatR = 0.65;
    struct Flat
    {
        double y1 = 0.0;
        void reset() { y1 = 0.0; }
        double run (double y) { y1 = (1.0 + kFlatR) * y - kFlatR * y1; return y1; }
    };

    struct Sat
    {
        double x1 = 0.0, bias = 0.0, dc = 0.0;
        Flat flat;
        static double logCosh (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.69314718055994531; }
        void reset() { x1 = 0.0; flat.reset(); }
        double shape (double x)   // x already scaled; returns tanh (x + bias) - tanh (bias), anti-aliased
        {
            const double u = x + bias, u1 = x1 + bias;
            const double d = u - u1;
            double y;
            if (std::abs (d) < 1.0e-6) y = std::tanh (0.5 * (u + u1));
            else y = (logCosh (u) - logCosh (u1)) / d;
            x1 = x;
            return flat.run (y - std::tanh (bias));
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
        enum Type { lowpass, highpass, bell, lowShelf, highShelf, bandpass };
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
                case bandpass:  m0 = 0.0; m1 = k; m2 = 0.0; break;   // unity at the centre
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
    // First-order antiderivative anti-aliasing for any curve f with antiderivative F (both zero at 0).
    // 0.15: with FLAT after it (see Sat), unless flat is false (a stage that only ever sees the lows).
    struct Adaa
    {
        double x1 = 0.0;
        bool flat = true;
        Flat lift;
        void reset() { x1 = 0.0; lift.reset(); }
        template <typename Fn, typename Fi>
        double run (double x, Fn f, Fi F)
        {
            const double d = x - x1;
            const double y = std::abs (d) < 1.0e-6 ? f (0.5 * (x + x1)) : (F (x) - F (x1)) / d;
            x1 = x;
            return flat ? lift.run (y) : y;
        }
    };

    //==========================================================================
    // A delay line with a cubic (Hermite) read, sized once in prepare.
    struct Line
    {
        std::vector<double> b;
        int mask = 0, pos = 0;
        void init (int minLen) { int n = 16; while (n < minLen + 4) n <<= 1; b.assign ((size_t) n, 0.0); mask = n - 1; pos = 0; }
        void clear() { std::fill (b.begin(), b.end(), 0.0); pos = 0; }
        void push (double x) { b[(size_t) pos] = x; pos = (pos + 1) & mask; }
        double readInt (int d) const { return b[(size_t) ((pos - 1 - d) & mask)]; }
        double read (double d) const   // d samples ago (d >= 1)
        {
            const int i = (int) d; const double t = d - i;
            const double y0 = readInt (i - 1), y1 = readInt (i), y2 = readInt (i + 1), y3 = readInt (i + 2);
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * t + c2) * t + c1) * t + y1;
        }
    };

    //==========================================================================
    // THE ANALOG ENGINE (0.4). What every card shares with the rack it sits in, the way real 500-series cards share a
    // frame, a power supply and a past:
    //  - Birth: every plugin instance is born with its own parts. Each card asks for the tolerance of a part (a cutoff
    //    capacitor, a time-constant resistor, the left channel's trim) and gets a fixed error, its own for this instance
    //    (the kit's seed, saved with the session), this card and this part: +-0.5 % when the rack is Mint, up to +-4 %
    //    when it is a Relic. Moon turns the seed, so the same session can be reborn. Over a long session the parts creep
    //    further from spec (Wear), as real ones do once they are warm.
    //  - Bench: what a card's slot in the frame gives it: the birth, and the power rail. The rail sags while a card (or
    //    its neighbours) works hard and recovers at its own pace, so a card blooms after a heavy one and slot order
    //    changes the sound. A trace of the rail's ripple rides on it.
    //  - Analog: the mix-in every card inherits: tol (), mul (), sag (), dr () (how much it drifts: more when aged, more
    //    when hot).
    //  - Iron: a transformer. The lows carry the flux, so they saturate first; the core remembers (its own output fed
    //    back into the curve), so the way up is not the way down (hysteresis). Unity for small signals.
    //  - Os2: 2x oversampling (a polyphase all-pass half-band pair, no latency to report) for the hardest curves.

    inline uint32_t hash32 (uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }

    struct Birth
    {
        uint32_t seed = 0x5a17u;
        double spread = 0.01;   // the tolerance band (Clean: +-1 %)
        double drift = 1.0;     // how far drift wanders (1 Clean, up to 2.2 Relic)
        double wear = 0.0;      // 0..1, how far a long session has pushed the parts on
        double tol (uint32_t who, uint32_t part) const
        {
            const uint32_t h = hash32 (seed ^ hash32 (who * 0x9e3779b9u + part * 0x85ebca6bu + 0x165667b1u));
            return ((double) h / 4294967295.0 * 2.0 - 1.0) * spread * (1.0 + 0.6 * wear);
        }
    };

    struct Bench
    {
        Birth birth;
        double sag = 0.0;      // 0..about 1: how far the rail has dipped
        double ripple = 0.0;   // -1..1 at twice the mains, times how loaded the supply is
        static const Bench& none() { static const Bench b; return b; }
    };

    struct Analog
    {
        const Bench* bench = &Bench::none();
        uint32_t who = 0;
        void attach (const Bench* b) { bench = b != nullptr ? b : &Bench::none(); }
        double tol (uint32_t part) const { return bench->birth.tol (who, part); }
        double mul (uint32_t part) const { return 1.0 + tol (part); }
        double sag() const { return bench->sag; }
        double dr() const { return bench->birth.drift * (1.0 + 0.6 * bench->sag); }
    };

    struct Iron
    {
        double lp = 0.0, c = 0.01, fb = 0.0, beta = 0.3;
        Adaa a;
        void prepare (double rate, double hz = 120.0, double memory = 0.3) { c = onePoleCoef (1.0 / (2.0 * kPi * hz), rate); beta = memory; a.flat = false; reset(); }   // the core only hears the lows
        void reset() { lp = fb = 0.0; a.reset(); }
        // drive >= 1: how hard the core is pushed (1: it only starts to round on very hot lows)
        double process (double x, double drive, double sag = 0.0)
        {
            lp += c * (x - lp);
            const double k = drive * (1.0 + 0.35 * sag) * 0.25;
            const double u = lp * k + beta * fb;
            const double s = a.run (u, [] (double v) { return std::tanh (v); }, [] (double v) { return Sat::logCosh (v); });
            fb = s;
            return (x - lp) + s * (1.0 - beta) / k;
        }
    };

    // 2x up and down with two chains of first-order all-passes (Laurent de Soras' polyphase IIR half-band design),
    // 8 coefficients: about 90 dB of image rejection, no latency, a little phase shift at the very top.
    struct Os2
    {
        static constexpr int NC = 8;
        double c[NC] {};
        struct Pair { double m[NC + 2] {}; };   // the state of both paths (inputs and outputs of every stage)
        Pair up[kMaxCh], dn[kMaxCh];
        Os2() { design (0.04); }
        void reset() { for (auto& p : up) p = {}; for (auto& p : dn) p = {}; }
        void design (double transition)
        {
            double k = std::tan ((1.0 - transition * 2.0) * kPi / 4.0); k *= k;
            const double kk = std::pow (1.0 - k * k, 0.25), e = 0.5 * (1.0 - kk) / (1.0 + kk), e2 = e * e, e4 = e2 * e2;
            const double q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
            const int order = NC * 2 + 1;
            for (int i = 0; i < NC; ++i)
            {
                const int cc = i + 1;
                double num = 0.0, den = 0.0, t;
                int j = 1, n = 0;
                do { t = std::pow (q, n * (n + 1)) * std::sin ((n * 2 + 1) * cc * kPi / order) * j; num += t; j = -j; ++n; } while (std::abs (t) > 1.0e-100 && n < 64);
                j = -1; n = 1;
                do { t = std::pow (q, n * n) * std::cos (n * 2 * cc * kPi / order) * j; den += t; j = -j; ++n; } while (std::abs (t) > 1.0e-100 && n < 64);
                const double ww = num * std::pow (q, 0.25) / (den + 0.5), w2 = ww * ww;
                const double x = std::sqrt ((1.0 - w2 * k) * (1.0 - w2 / k)) / (1.0 + w2);
                c[i] = (1.0 - x) / (1.0 + x);
            }
        }
        // both paths: stage i works on path (i & 1); m[i] holds stage i's input, m[i + 2] (fed by the next stage) its output
        void stages (Pair& p, double& s0, double& s1) const
        {
            for (int i = 0; i < NC; i += 2)
            {
                const double t0 = (s0 - p.m[i + 2]) * c[i] + p.m[i];
                const double t1 = (s1 - p.m[i + 3]) * c[i + 1] + p.m[i + 1];
                p.m[i] = s0; p.m[i + 1] = s1;
                s0 = t0; s1 = t1;
            }
            p.m[NC] = s0; p.m[NC + 1] = s1;
        }
        template <typename Fn>
        double run (int ch, double x, Fn&& f)
        {
            double a = x, b = x;
            stages (up[ch], a, b);
            double s0 = f (b), s1 = f (a);   // the second sample of the pair goes first into the down path
            stages (dn[ch], s0, s1);
            return 0.5 * (s0 + s1);
        }
    };

    //==========================================================================
    // I VEIL: the filter. A high pass and a low pass with a soft corner (a touch below Butterworth, as a passive
    // network sags into its slope), and Drive: a biased tanh between them, so the low pass smooths what the drive adds.
    // Analog: every channel's corners are born a little off (their own capacitors) and wander (1/f); the drive stage
    // runs hotter when the rail sags.
    // HAUNT: the corners follow the sound's ghost. A fast follower against a slow one: when the sound swells the low pass
    // opens (up to two octaves) and the high pass eases down; as it fades, the veil closes in, darker and thinner, like a
    // sound walking away down a corridor.
    class Veil : public Analog
    {
    public:
        struct Params { bool in = true; double hp = 90.0, lp = 16000.0; int slope = 1; double drive = 0.0, haunt = 0.0; };

        Veil() { who = 1; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            for (int c = 0; c < kMaxCh; ++c)
            {
                drift[c][0].prepare (r, 0x1001u + (uint32_t) c * 7919u, 0.3);
                drift[c][1].prepare (r, 0x1301u + (uint32_t) c * 6271u, 0.27);
                col[c].prepare (r); col[c].sat.bias = 0.08;
            }
            gHp.prepare (r, 0.03); gLp.prepare (r, 0.03); gDrive.prepare (r, 0.03); gK.prepare (r, 0.01); gAmt.prepare (r, 0.01);
            gHaunt.prepare (r * (1.0 / kCtl), 0.05);
            for (int s = 0; s < 4; ++s) { secW[s].prepare (r, 0.025); secQ[s].prepare (r * (1.0 / kCtl), 0.025); }
            fastA = onePoleCoef (0.005, r); fastR = onePoleCoef (0.08, r); slowC = onePoleCoef (1.5, r);
            ghostC = onePoleCoef (0.12, r * (1.0 / kCtl));
            reset();
        }
        void reset()
        {
            for (auto& ch : hp) for (auto& s : ch) s.reset();
            for (auto& ch : lp) for (auto& s : ch) s.reset();
            for (auto& c : col) { c.reset(); c.sat.bias = 0.08; }
            ctl = 0; heat = 0.0; fastE = slowE = 0.0; ghost = 0.0;
        }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            gHp.t = std::log (p.hp); gLp.t = std::log (p.lp); gDrive.t = p.drive; gHaunt.t = p.haunt / 100.0;
            const int secs = p.slope == 0 ? 1 : (p.slope == 1 ? 2 : 4);
            // soft-cornered Q per section (Butterworth would be 0.707 / 0.54 1.31 / 0.51 0.60 0.90 2.56)
            static const double q1[4] = { 0.62, 0.62, 0.62, 0.62 }, q2[4] = { 0.52, 1.06, 1.06, 1.06 }, q4[4] = { 0.50, 0.58, 0.80, 1.55 };
            const double* q = secs == 1 ? q1 : (secs == 2 ? q2 : q4);
            for (int s = 0; s < 4; ++s) { secW[s].t = s < secs ? 1.0 : 0.0; secQ[s].t = q[s] * mul (40u + (uint32_t) s); }
            if (snapNow)
            {
                gHp.snap (gHp.t); gLp.snap (gLp.t); gDrive.snap (gDrive.t); gHaunt.snap (gHaunt.t); fade.snap();
                for (int s = 0; s < 4; ++s) { secW[s].snap (secW[s].t); secQ[s].snap (secQ[s].t); }
                update (true);
                gK.snap (driveK); gAmt.snap (gAmt.t);
            }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            nUsed = f.n;
            // the ghost: how far the sound now sits above (or below) its own recent past
            double a = 0.0;
            for (int c = 0; c < f.n; ++c) if (f.use (c)) a = std::max (a, std::abs (f.x[c]));
            fastE += (a > fastE ? fastA : fastR) * (a - fastE);
            slowE += slowC * (fastE - slowE);
            if (ctl-- <= 0) { ctl = kCtl - 1; for (int i = 0; i < kCtl; ++i) { gHp.next(); gLp.next(); gDrive.next(); } update (false); }
            for (int s = 0; s < 4; ++s) secW[s].next();
            gK.next(); gAmt.next();
            for (int c = 0; c < nUsed; ++c) for (int s = 0; s < 4; ++s) { hp[c][s].step(); lp[c][s].step(); }
            if (mix <= 0.0) return;
            double hsum = 0.0, xsum = 0.0;
            const double k = gK.v * (1.0 + 0.25 * sag());
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                double y = x;
                // all four sections always run (their state stays warm); a slope change fades sections in and out
                for (int s = 0; s < 4; ++s) { const double z = hp[c][s].process (y, c); y += secW[s].v * (z - y); }
                const double pre = y;
                y = pre + gAmt.v * (col[c].process (y, k * mul (60u + (uint32_t) c)) - pre);   // a trace at Drive 0, the whole stage by 25
                hsum += (y - pre) * (y - pre); xsum += pre * pre;
                for (int s = 0; s < 4; ++s) { const double z = lp[c][s].process (y, c); y += secW[s].v * (z - y); }
                f.x[c] = x + mix * (y - x);
            }
            const double h = xsum > 1.0e-12 ? std::sqrt (hsum / xsum) : 0.0;
            heat += 0.002 * (h - heat);
        }
        double meterHeat() const { return heat; }   // how much the drive adds, 0..about 0.3
        double meterGhost() const { return ghost; } // -1 (receding) .. 1 (swelling)
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, heat * 3.0); }

    private:
        void update (bool)
        {
            for (auto& q : secQ) q.next();
            gHaunt.next();
            // the ghost, in dB of the fast follower over the slow one, smoothed; nothing to follow in silence
            const double g = slowE > 1.0e-6 ? std::clamp ((linToDb (fastE + 1.0e-9) - linToDb (slowE + 1.0e-9)) / 9.0, -1.0, 1.0) : 0.0;
            ghost += ghostC * (g - ghost);
            const double hz = 2.0 * gHaunt.v * ghost;   // up to two octaves (0.10: one)
            const double lpMul = std::pow (2.0, hz), hpMul = std::pow (2.0, -0.5 * hz);
            const double d = 0.006 * dr();
            // every channel's two corners are born apart and wander on their own (two channels of a real unit never agree)
            for (int c = 0; c < nUsed; ++c)
            {
                const double fh = std::exp (gHp.v) * hpMul * mul (10u + (uint32_t) c) * (1.0 + d * drift[c][0].tick (kCtl));
                const double fl = std::exp (gLp.v) * lpMul * mul (20u + (uint32_t) c) * (1.0 + d * drift[c][1].tick (kCtl));
                for (int s = 0; s < 4; ++s)
                {
                    hp[c][s].set (Svf::highpass, fh, secQ[s].v, 0.0, rate);
                    lp[c][s].set (Svf::lowpass, std::min (fl, rate * 0.45), secQ[s].v, 0.0, rate);
                }
            }
            driveK = dbToLin (20.0 * std::pow (gDrive.v / 100.0, 0.8));   // 0..20 dB into the stage, more of it early on the knob (0.10: 0..12 dB, too subtle)
            gK.t = driveK;
            gAmt.t = 0.15 + 0.85 * std::min (1.0, gDrive.v / 25.0);
        }

        double rate = 48000.0;
        Params prm;
        InFade fade;
        Svf hp[kMaxCh][4], lp[kMaxCh][4];
        Colour col[kMaxCh];
        Drift drift[kMaxCh][2];
        Glide gHp, gLp, gDrive, gK, gAmt, gHaunt, secW[4], secQ[4];
        int ctl = 0, nUsed = 2;
        double driveK = 1.0, heat = 0.0, fastE = 0.0, slowE = 0.0, ghost = 0.0, fastA = 0.1, fastR = 0.01, slowC = 0.0001, ghostC = 0.01;
    };

    //==========================================================================
    // II LITANY: the console EQ. Four bands; the outer two are shelves (or bells). Its colour:
    //  - bells widen when gentle and narrow when pushed (a proportional Q, as on the classic American consoles);
    //  - the low shelf has a little overshoot: a boost brings a slight dip above it, a cut a slight lift;
    //  - an output transformer (Iron, with its hysteresis) that saturates the lows first;
    //  - every band is born a little off its marking, per channel, and drifts (1/f).
    // SWING: the low band's coil is an inductor, and an inductor swings: its value falls as the current through it rises,
    // so on a hard low hit the low band slides up in frequency for a moment and settles back as the note decays.
    class Litany : public Analog
    {
    public:
        struct Params { bool in = true; double hg = 0, hf = 10000, pg = 0, pf = 3200, bg = 0, bf = 220, lg = 0, lf = 80; bool shelf = true; double swing = 20.0; };

        Litany() { who = 2; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            for (int c = 0; c < kMaxCh; ++c) iron[c].prepare (r, 140.0, 0.3);
            for (int c = 0; c < kMaxCh; ++c)
                for (int i = 0; i < 4; ++i) drift[c][i].prepare (r, 0x2203u + (uint32_t) i * 104729u + (uint32_t) c * 15485863u, 0.25 + 0.05 * i);
            for (auto& g : gl) g.prepare (r, 0.04);
            swA = onePoleCoef (0.003, r); swR = onePoleCoef (0.18, r);
            lowC = onePoleCoef (1.0 / (2.0 * kPi * 150.0), r);
            reset();
        }
        void reset()
        {
            for (auto& ch : band) for (auto& s : ch) s.reset();
            for (auto& s : lowDip) s.reset();
            for (auto& c : iron) c.reset();
            std::fill (lowSt, lowSt + kMaxCh, 0.0);
            swEnv = 0.0; ctl = 0;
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
            // the current through the coil: the lows' envelope
            double lo = 0.0;
            for (int c = 0; c < f.n; ++c) { if (! f.use (c)) continue; lowSt[c] += lowC * (f.x[c] - lowSt[c]); lo = std::max (lo, std::abs (lowSt[c])); }
            swEnv += (lo > swEnv ? swA : swR) * (lo - swEnv);
            if (ctl-- <= 0) { ctl = kCtl - 1; for (int k = 0; k < kCtl; ++k) for (auto& g : gl) g.next(); update(); }
            for (int c = 0; c < nUsed; ++c) { for (auto& b : band[c]) b.step(); lowDip[c].step(); }
            if (mix <= 0.0) return;
            const double s = sag();
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                double y = band[c][3].process (x, c);
                y = lowDip[c].process (y, c);
                y = band[c][2].process (y, c);
                y = band[c][1].process (y, c);
                y = band[c][0].process (y, c);
                y = iron[c].process (y, ironK * mul (70u + (uint32_t) c), s);   // the transformer: the lows round first
                f.x[c] = x + mix * (y - x);
            }
        }
        double meterSwing() const { return swingNow; }   // 0..1: how far the coil has swung
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, swEnv * 2.0); }

    private:
        void update()
        {
            auto propQ = [] (double g) { return 0.55 + 0.11 * std::abs (g); };   // wide when gentle, narrow when pushed
            const double hg = gl[0].v, pg = gl[2].v, bg = gl[4].v, lg = gl[6].v;
            ironK = dbToLin (0.7 * std::max (0.0, lg));   // the iron works a little harder when the lows are pushed
            swingNow = std::clamp (linToDb (swEnv + 1.0e-9) / 18.0 + 1.0, 0.0, 1.0);   // from -18 dBFS of lows, full at 0
            const double sw = 1.0 + 0.6 * prm.swing / 100.0 * swingNow * swingNow;
            const double d = 0.005 * dr();
            for (int c = 0; c < nUsed; ++c)
            {
                double m[4];
                for (int i = 0; i < 4; ++i) m[i] = mul (10u + (uint32_t) (c * 4 + i)) * (1.0 + d * drift[c][i].tick (kCtl));
                const double hf = std::exp (gl[1].v) * m[0], pf = std::exp (gl[3].v) * m[1], bf = std::exp (gl[5].v) * m[2], lf = std::exp (gl[7].v) * m[3] * sw;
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
        Iron iron[kMaxCh];
        double lowSt[kMaxCh] {}, lowC = 0.01, ironK = 1.0, swEnv = 0.0, swA = 0.1, swR = 0.001, swingNow = 0.0;
        Drift drift[kMaxCh][4];
        Glide gl[8];
        int ctl = 0, nUsed = 2;
    };

    //==========================================================================
    // IV BINDING: the clean compressor (0.9.0, Kristoff: colour is Shackle's, character Flagellant's, the bus Covenant's).
    // One gain computer, four detector circuits (Character), all of them clean; they differ in how they move, not in tone:
    //  Opto  soft 12 dB knee, slow attack, a release that lengthens the longer it has been held
    //  VCA   feed-forward RMS, 4 dB knee, the times as set
    //  FET   peak, fast, hard knee, the ratio pushed harder
    //  Glue  RMS, wide knee, release that speeds up on transients
    // The output stage is only just there (a trace of the rail, no tube, transformer or odd-harmonic bite); the sag still
    // dips the gain a touch, so a heavy passage blooms as it recovers.
    // Analog: its timing parts, threshold and ratio are born off their markings; each channel's output stage its own.
    // TREMBLE: the control voltage is not clean. The lamp (or the cell) flickers with the supply's ripple and a quicker
    // nervous wander, more the harder it works: at a touch a faint shimmer, all the way up a stuttering, unsteady hold.
    class Binding : public Analog
    {
    public:
        struct Params { bool in = true; int character = 1; double thr = -18, ratio = 4, att = 8, rel = 90, make = 0; bool autoMake = true, scHp = false; double tremble = 0.0; };

        Binding() { who = 4; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            for (int c = 0; c < kMaxCh; ++c) out[c].prepare (r);
            drift.prepare (r, 0x4007u, 0.4);
            nerve.prepare (r, 0x4077u, 7.0);
            gThr.prepare (r, 0.03); gRatio.prepare (r, 0.03); gMake.prepare (r, 0.05);
            gColour.prepare (r, 0.03); gBias.prepare (r, 0.03); gFet.prepare (r, 0.05); gTrem.prepare (r, 0.05);
            autoC = onePoleCoef (1.5, r);
            rmsC = onePoleCoef (0.012, r);
            ripW = 2.0 * kPi * 120.0 / r;
            reset();
        }
        void reset()
        {
            sc.reset();
            for (auto& o : out) o.reset();
            env = 0.0; ms = 0.0; held = 0.0; grDb = 0.0; avgGr = 0.0; meterGr = 0.0; crest = 0.0; fastEnv = 0.0; ctl = 0; ripPh = 0.0;
        }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            gThr.t = p.thr; gRatio.t = p.ratio; gMake.t = p.make; gTrem.t = p.tremble / 100.0;
            if (snapNow) { gThr.snap (p.thr); gRatio.snap (p.ratio); gMake.snap (p.make); gTrem.snap (gTrem.t); fade.snap(); }
            sc.set (Svf::highpass, 120.0, 0.6, 0.0, rate, false);
            const double colours[4] = { 0.02, 0.02, 0.02, 0.02 }, biases[4] = { 0.005, 0.005, 0.0, 0.005 };   // clean (was 0.25 / 0.04 / 0.35 / 0.1)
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
                wob = 1.0 + 0.04 * dr() * drift.tick (kCtl);   // the time constants breathe a few percent
                times();
            }
            gTrem.next();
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
            double ratio = gRatio.v * gFet.v * mul (4);
            if (ch == 0) ratio = std::min (ratio, 10.0);
            const double over = levDb - (gThr.v + 20.0 * tol (3));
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
            // the tremble: the supply's ripple and a nervous wander ride on the control voltage, more the harder it works
            ripPh += ripW; if (ripPh > 2.0 * kPi) ripPh -= 2.0 * kPi;
            const double tr = gTrem.v * std::min (1.0, env / 9.0);
            grDb = std::max (0.0, env * (1.0 + tr * (0.9 * std::sin (ripPh) + 1.2 * nerve.tick())));   // 0.15: about 2.5 times (was 0.35 and 0.5)
            avgGr += autoC * (grDb - avgGr);
            meterGr = std::max (grDb, meterGr * 0.9997);

            const double s = sag();
            const double makeDb = gMake.v + (prm.autoMake ? 0.75 * avgGr : 0.0) - 0.35 * s;
            const double gain = dbToLin (makeDb - grDb);
            // the output stage: harder the more it works, and when the rail sags
            const double k = dbToLin (gColour.v * (2.0 + 0.6 * std::min (grDb, 15.0))) * (1.0 + 0.3 * s);
            const double grit = 1.0;   // no FET grit past 12:1 any more: Binding is the clean one
            if (mix <= 0.0) return;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                const double y = out[c].process (x * gain, k * grit * mul (60u + (uint32_t) c), 3.0);
                f.x[c] = x + mix * (y - x);
            }
        }
        double meterGrDb() const { return meterGr; }
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, grDb / 12.0); }

    private:
        void times()
        {
            const int ch = prm.character;
            double att = prm.att * mul (1), rel = prm.rel * mul (2);
            if (ch == 0) { att = std::max (5.0, att * 1.6); rel *= 1.3; }
            if (ch == 2) { att = std::max (0.05, att * 0.25); rel *= 0.8; }
            if (ch == 3) { att = std::max (3.0, att); }
            aC = onePoleCoef (att * 0.001 * wob, rate);
            rC = onePoleCoef (rel * 0.001 * wob * (1.0 + 0.15 * sag()), rate);
            rSlowC = onePoleCoef ((rel * 0.001 + 1.2) * wob, rate);
            holdUp = 1.0 / (0.5 * rate);    // held for half a second: the opto's long release fully in
            holdDown = 1.0 / (2.0 * rate);
        }

        double rate = 48000.0;
        Params prm;
        InFade fade;
        Svf sc;
        Colour out[kMaxCh];
        Drift drift, nerve;
        Glide gThr, gRatio, gMake, gColour, gBias, gFet, gTrem;
        double env = 0.0, ms = 0.0, held = 0.0, grDb = 0.0, avgGr = 0.0, meterGr = 0.0, crest = 0.0, fastEnv = 0.0;
        double aC = 0.01, rC = 0.001, rSlowC = 0.0001, autoC = 0.0001, rmsC = 0.001, holdUp = 0.0, holdDown = 0.0;
        double wob = 1.0, ripPh = 0.0, ripW = 0.01;
        int ctl = 0;
    };

    //==========================================================================
    // VI UNDERTOW: the low end. The lows (below Tune x 1.6) are watched against the whole sound, and worked on:
    //  Weight below 0 (Tighten): a low shelf at Tune x 1.6 that pulls down when the lows climb above a set balance
    //    with the whole, more the further they go, up to 14 dB at -100, on top of a gentle fixed cut.
    //  Weight above 0 (Weight): a resonant lift at Tune and harmonics of the lows from a driven iron stage.
    //  Make Room: a dip in the low mids (Tune x 3.5) that deepens while the lows play.
    //  PULL: the old sub-harmonic trick. A flip-flop counts the low notes' cycles and turns every second one over, so a
    //    new voice an octave below follows the bass (shaped by the bass's own envelope, kept below Tune): the floor
    //    under a thin kick, a ghost under the bassline. It rises from nothing, so silence stays silent.
    // Analog: Tune is born off its marking; the iron runs hotter when the rail sags. At 0 / 0 / 0 the card is flat.
    class Undertow : public Analog
    {
    public:
        struct Params { bool in = true; double weight = 0.0, tune = 70.0, room = 0.0, pull = 0.0; };

        Undertow() { who = 6; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            for (int c = 0; c < kMaxCh; ++c) iron[c].prepare (r);
            drift.prepare (r, 0x6113u, 0.3);
            gW.prepare (r, 0.04); gTune.prepare (r, 0.05); gRoom.prepare (r, 0.04); gPull.prepare (r, 0.05);
            lowMsC = onePoleCoef (0.03, r);
            allMsC = onePoleCoef (0.35, r);
            attC = onePoleCoef (0.012, r);
            relC = onePoleCoef (0.14, r);
            pullEnvA = onePoleCoef (0.004, r); pullEnvR = onePoleCoef (0.09, r);
            ffGlide = onePoleCoef (0.0012, r);
            reset();
        }
        void reset()
        {
            split.reset(); lift.reset(); shelf.reset(); mud.reset(); subLp.reset(); trig.reset();
            for (auto& c : iron) { c.reset(); c.sat.bias = 0.25; }
            lowMs = allMs = 0.0; cutDb = 0.0; act = 0.0; meter = 0.0; ctl = 0;
            ff = 1.0; ffS = 0.0; armed = true; pullEnv = 0.0; subLevel = 0.0;
        }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            gW.t = p.weight; gTune.t = std::log (p.tune); gRoom.t = p.room; gPull.t = p.pull / 100.0;
            if (snapNow) { gW.snap (gW.t); gTune.snap (gTune.t); gRoom.snap (gRoom.t); gPull.snap (gPull.t); fade.snap(); update(); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            gPull.next();
            if (ctl-- <= 0) { ctl = kCtl - 1; for (int k = 0; k < kCtl; ++k) { gW.next(); gTune.next(); gRoom.next(); } update(); }
            split.step(); shelf.step(); lift.step(); mud.step(); subLp.step(); trig.step();

            // the detector: the low band against the whole
            double lo2 = 0.0, all2 = 0.0, mono = 0.0;
            double lows[kMaxCh];
            int nm = 0;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) { lows[c] = 0.0; continue; }
                lows[c] = split.process (f.x[c], c);
                lo2 += lows[c] * lows[c]; all2 += f.x[c] * f.x[c];
                if (c < 3) { mono += f.x[c]; ++nm; }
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
            meter = w < 0.0 ? -cutDb + 4.0 * w : 10.0 * w;   // what the card does to the lows, dB, for the window

            // the pull: a flip-flop on the low band's zero crossings (with a little hysteresis), its square wave glided and
            // filtered into a soft sub an octave down, at the low band's own level
            double sub = 0.0;
            const double pl = gPull.v;
            if (pl > 0.0 || subLevel > 1.0e-7)
            {
                const double t = trig.process (nm > 0 ? mono / nm : f.x[0], 0);
                const double e = std::abs (t);
                pullEnv += (e > pullEnv ? pullEnvA : pullEnvR) * (e - pullEnv);
                const double hy = 0.1 * pullEnv;
                if (armed && t > hy) { armed = false; ff = -ff; }
                else if (! armed && t < -hy) armed = true;
                ffS += ffGlide * (ff - ffS);
                sub = subLp.process (ffS * pullEnv * 2.0, 0) * pl;
                subLevel += 0.001 * (std::abs (sub) - subLevel);
            }

            const double drive = (w > 0.0 ? dbToLin (w * 20.0) : 1.0) * (1.0 + 0.3 * sag());
            const double harm = w > 0.0 ? 2.0 * w : 0.0;
            if (mix <= 0.0) return;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                double y = x;
                if (harm > 0.0) y += harm * (iron[c].process (lows[c], drive * mul (60u + (uint32_t) c), 1.0) - lows[c]);   // the iron: only what it adds
                if (c < 3) y += (f.n >= 3 && c == 2) ? 0.5 * sub : sub;
                y = shelf.process (y, c);
                y = lift.process (y, c);
                y = mud.process (y, c);
                f.x[c] = x + mix * (y - x);
            }
        }
        double meterDb() const { return meter; }
        double meterSub() const { return subLevel; }
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, std::max (cutDb / 10.0, act * std::max (0.0, gW.v) / 100.0)); }

    private:
        void update()
        {
            tuneHz = std::exp (gTune.v) * mul (1) * (1.0 + 0.006 * dr() * drift.tick (kCtl));
            const double w = gW.v / 100.0;
            split.set (Svf::lowpass, tuneHz * 1.6, 0.707, 0.0, rate);
            shelf.set (Svf::lowShelf, tuneHz * 1.6, 0.62, (w < 0.0 ? 4.0 * w : 0.0) - cutDb, rate);
            lift.set (Svf::bell, tuneHz, 1.3, w > 0.0 ? 10.0 * w : 0.0, rate);
            mud.set (Svf::bell, tuneHz * 3.5, 1.0, -12.0 * gRoom.v / 100.0 * (0.35 + 0.65 * act), rate);
            trig.set (Svf::lowpass, tuneHz * 1.8, 0.6, 0.0, rate);
            subLp.set (Svf::lowpass, tuneHz * 0.8, 0.6, 0.0, rate);
        }

        double rate = 48000.0;
        Params prm;
        InFade fade;
        Svf split, lift, shelf, mud, subLp, trig;
        Colour iron[kMaxCh];
        Drift drift;
        Glide gW, gTune, gRoom, gPull;
        double lowMs = 0.0, allMs = 0.0, cutDb = 0.0, act = 0.0, meter = 0.0, tuneHz = 70.0;
        double lowMsC = 0.001, allMsC = 0.0001, attC = 0.001, relC = 0.0001;
        double ff = 1.0, ffS = 0.0, pullEnv = 0.0, pullEnvA = 0.01, pullEnvR = 0.001, ffGlide = 0.01, subLevel = 0.0;
        bool armed = true;
        int ctl = 0;
    };

    //==========================================================================
    // III HUSH: the de-esser. A band around Freq is watched (a band pass on the detector); when it peaks, only the top
    // of the sound is turned down (a high shelf a little below Freq that dips for as long as the "s" lasts), so the
    // sibilance softens and the rest of the voice stays. At rest the shelf is flat: with nothing to catch, Hush passes
    // the sound untouched.
    //  AUTO  the threshold follows the voice (set against the whole sound's level, about 300 ms). Off: Amount sets it.
    //  Amount  how low the threshold sits, how hard it presses and how deep it may cut (up to 28 dB).
    //  LISTEN  hear only the band Hush watches.
    //  MERCY  what Hush takes away is not thrown out: it comes back softened (rounded and darkened an octave lower, as a
    //         breath), so a hard de-ess keeps the air of the voice instead of leaving it lisping.
    // Analog: its band is born off its marking and drifts; its timing parts have their tolerances.
    class Hush : public Analog
    {
    public:
        struct Params { bool in = true; double freq = 6800.0, amount = 45.0; bool autoThr = true, listen = false; double mercy = 0.0; };

        Hush() { who = 3; }
        void prepare (double r)
        {
            rate = r; fade.prepare (r); listenFade.prepare (r);
            drift.prepare (r, 0x3301u, 0.3);
            gFreq.prepare (r, 0.04); gAmt.prepare (r, 0.04); gMercy.prepare (r, 0.05);
            fullC = onePoleCoef (0.3, r); cutC = onePoleCoef (0.0008, r);
            meterFall = 12.0 / r;   // the meter falls 12 dB a second
            reset();
        }
        void reset()
        {
            shelf.reset(); detHp.reset(); detLp.reset(); breath.reset();
            for (auto& t : tn) t.reset();
            env = 0.0; fullMs = 0.0; cut = 0.0; meter = 0.0; ctl = 0;
        }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in); listenFade.set (p.listen);
            gFreq.t = std::log (p.freq); gAmt.t = p.amount; gMercy.t = p.mercy / 100.0;
            if (snapNow) { gFreq.snap (gFreq.t); gAmt.snap (gAmt.t); gMercy.snap (gMercy.t); fade.snap(); listenFade.snap(); update (false); }
        }
        void process (Frame& f)
        {
            const double mix = fade.next(), lis = listenFade.next();
            gMercy.next();
            if (ctl-- <= 0) { ctl = kCtl - 1; for (int k = 0; k < kCtl; ++k) { gFreq.next(); gAmt.next(); } update (true); }
            shelf.step(); detHp.step(); detLp.step(); breath.step();
            double band[kMaxCh] {}, det = 0.0, all2 = 0.0;
            int used = 0;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                band[c] = detLp.process (detHp.process (f.x[c], c), c);
                det = std::max (det, std::abs (band[c]));
                all2 += f.x[c] * f.x[c]; ++used;
            }
            env += (det > env ? attC : relC) * (det - env);
            fullMs += fullC * (all2 / std::max (1, used) - fullMs);

            const double a = gAmt.v / 100.0;
            const double thr = prm.autoThr ? std::max (-49.0 - 20.0 * a, 10.0 * std::log10 (fullMs + 1.0e-12) - 4.0 - 28.0 * a)   // against the voice
                                           : -6.0 - 36.0 * a;                                         // fixed: -6 .. -42 dBFS
            const double ratio = 2.0 + 14.0 * a, knee = 6.0, maxCut = a * 28.0;
            const double over = linToDb (env + 1.0e-9) - thr;
            double want;
            if (2.0 * over < -knee) want = 0.0;
            else if (2.0 * over > knee) want = over * (1.0 - 1.0 / ratio);
            else { const double t = over + knee * 0.5; want = (1.0 - 1.0 / ratio) * t * t / (2.0 * knee); }
            if (fullMs < 1.0e-10) want = 0.0;   // silence: nothing to de-ess
            want = std::min (want, maxCut);
            cut += cutC * (want - cut);
            meter = std::max (cut, meter - meterFall);
            if (ctl == kCtl - 1) shelf.set (Svf::highShelf, fcNow * 0.75, 0.6, -cut, rate);   // just updated: the shelf follows the cut
            if (mix <= 0.0) return;
            const double m = gMercy.v;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                double y = shelf.process (x, c);
                if (m > 0.0)
                {
                    // the mercy: what was taken, rounded and darkened, given back as breath
                    const double taken = x - y;
                    const double b = breath.process (tn[c].run (taken * 4.0) * 0.25, c);
                    y += m * 1.0 * b;
                }
                if (lis > 0.0) y += lis * (band[c] - y);
                f.x[c] = x + mix * (y - x);
            }
        }
        double meterCutDb() const { return meter; }   // positive dB taken off the top
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, cut / 10.0); }

    private:
        void update (bool ramp)
        {
            const double fc = std::exp (gFreq.v) * mul (10) * (1.0 + 0.006 * dr() * drift.tick (kCtl));
            fcNow = fc;
            attC = onePoleCoef (0.0004 * mul (1), rate); relC = onePoleCoef (0.07 * mul (2), rate);
            if (! ramp) shelf.set (Svf::highShelf, fc * 0.75, 0.6, -cut, rate, false);
            detHp.set (Svf::highpass, fc * 0.8, 0.7, 0.0, rate, ramp);
            detLp.set (Svf::lowpass, std::min (fc * 1.8, rate * 0.45), 0.7, 0.0, rate, ramp);
            breath.set (Svf::lowpass, fc * 0.4, 0.6, 0.0, rate, ramp);
        }

        // tanh with first-order ADAA (the breath's rounding)
        struct Round { Adaa a; void reset() { a.reset(); } double run (double x) { return a.run (x, [] (double v) { return std::tanh (v); }, [] (double v) { return Sat::logCosh (v); }); } };

        double rate = 48000.0;
        Params prm;
        InFade fade, listenFade;
        Svf shelf, detHp, detLp, breath;
        Round tn[kMaxCh];
        Drift drift;
        Glide gFreq, gAmt, gMercy;
        double env = 0.0, fullMs = 0.0, cut = 0.0, meter = 0.0, fcNow = 6800.0;
        double attC = 0.1, relC = 0.001, fullC = 0.0001, cutC = 0.02, meterFall = 0.9999;
        int ctl = 0;
    };

    //==========================================================================
    // V BRAND: the saturator. Six circuits; every one is unity for small signals (Drive moves the point where it starts
    // to round, it does not turn the sound up), so it adds harmonics to the peaks and leaves the body alone. Since 0.10
    // Drive reaches 24 dB into the stage, more of it early on the knob (it was 10 dB, and too subtle), and Mix starts at 100 %.
    //  Tape   the highs are pushed in before the stage and taken back after it (pre- and de-emphasis), so the top
    //         rounds first; a soft tanh, nearly symmetric
    //  Tube   a biased tanh: mostly the second harmonic, warm
    //  Iron   only the lows (below about 200 Hz) go through the stage: a transformer's weight
    //  Diode  an asymmetric clipper: one half rounds sooner than the other
    //  Fold   a sine folder: past the fold the peaks turn back on themselves (bright, buzzy); the strongest here
    //  Rust   a tanh whose bias wanders quickly, with a little grit that follows the level: worn, unstable
    //  Tone   a tilt after the stage (darker / brighter), on the saturated sound only
    //  Mix    the saturated sound against the clean (parallel)
    //  AUTO   holds the saturated sound at the clean sound's level, so Drive is judged at the same loudness
    //  HUNGER the circuit feeds on silence: through a quiet passage it grows hungry (up to 12 dB more drive, over a few
    //         seconds), so the first notes after a gap bite hard, and it settles as it is fed. What a real tube stage
    //         does as its bias recovers, made into a ritual.
    // Analog: Diode, Fold and Rust run at twice the rate (Os2) on top of their anti-aliasing; each channel's drive is born
    // a little apart; the rail's sag pushes the curves on sooner.
    class Brand : public Analog
    {
    public:
        struct Params { bool in = true; int type = 0; double drive = 35.0, tone = 0.0, mix = 100.0; bool autoGain = true; double hunger = 0.0; };

        Brand() { who = 5; }

        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            drift.prepare (r, 0x5501u, 0.3);
            rust.prepare (r, 0x5577u, 3.0);
            gK.prepare (r, 0.03); gMix.prepare (r, 0.03); gTone.prepare (r, 0.04); gAuto.prepare (r, 0.08);
            for (auto& w : typeW) w.prepare (r, 0.03);
            msC = onePoleCoef (0.3, r);
            ironLp = onePoleCoef (1.0 / (2.0 * kPi * 200.0), r);
            dcR = 1.0 - 2.0 * kPi * 8.0 / r;
            hungerUp = onePoleCoef (3.0, r); hungerDown = onePoleCoef (0.35, r); hungerLev = onePoleCoef (0.05, r);
            pre.set (Svf::highShelf, 3000.0, 0.7, 5.0, r, false);
            post.set (Svf::highShelf, 3000.0, 0.7, -5.0, r, false);
            reset();
        }
        void reset()
        {
            for (auto& ch : adaa) for (auto& a : ch) a.reset();
            pre.reset(); post.reset(); tiltLo.reset(); tiltHi.reset();
            std::fill (lowSt, lowSt + kMaxCh, 0.0); std::fill (dcX, dcX + kMaxCh, 0.0); std::fill (dcY, dcY + kMaxCh, 0.0);
            msIn = msOut = 0.0; heat = 0.0; ctl = 0; hunger = 0.0; hLev = 0.0;
            for (auto& o : os) o.reset();
            osRef.reset(); refLive = false;
        }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            gK.t = dbToLin (24.0 * std::pow (p.drive / 100.0, 0.8));   // 0..24 dB, more of it early on the knob (0.10: 0..10 dB, too subtle)
            gMix.t = p.mix / 100.0; gTone.t = p.tone / 100.0;
            for (int i = 0; i < kTypes; ++i) typeW[i].t = i == std::clamp (p.type, 0, kTypes - 1) ? 1.0 : 0.0;
            if (! p.autoGain) gAuto.t = 1.0;
            if (snapNow)
            {
                gK.snap (gK.t); gMix.snap (gMix.t); gTone.snap (gTone.t); gAuto.snap (1.0); fade.snap();
                for (auto& w : typeW) w.snap (w.t);
                update (false);
            }
        }
        void process (Frame& f)
        {
            const double mix = fade.next();
            if (ctl-- <= 0) { ctl = kCtl - 1; for (int k = 0; k < kCtl; ++k) gTone.next(); update (true); }
            for (auto& w : typeW) w.next();
            gK.next(); gMix.next();   // every sample: a stepped drive would tick
            tiltLo.step(); tiltHi.step();
            // the hunger: grows through quiet, eaten by sound
            double lv = 0.0;
            for (int c = 0; c < f.n; ++c) if (f.use (c)) lv = std::max (lv, std::abs (f.x[c]));
            hLev += hungerLev * (lv - hLev);
            const double fed = std::clamp ((linToDb (hLev + 1.0e-9) + 42.0) / 18.0, 0.0, 1.0);   // -42 dBFS starving, -24 fed
            const double hw = 1.0 - fed;
            hunger += (hw > hunger ? hungerUp : hungerDown) * (hw - hunger);
            const double k = gK.v * (1.0 + 0.01 * dr() * drift.tick()) * (1.0 + 0.25 * sag()) * dbToLin (12.0 * prm.hunger / 100.0 * hunger);
            const double rb = 0.18 * rust.tick();                     // Rust's wandering bias
            double in2 = 0.0, out2 = 0.0, hsum = 0.0, xsum = 0.0;
            double wet[kMaxCh] {}, ref[kMaxCh] {};
            // Diode, Fold and Rust run through the half-band oversampler, which delays the sound about 3 samples; the clean side of
            // Mix goes through the same filters (linear, no curve) so the two line up (before 0.14.2 Mix under 100 % combed the highs: 8 kHz down 11 dB at 50 %)
            const double wOs = typeW[3].v + typeW[4].v + typeW[5].v;
            const bool useRef = wOs > 1.0e-4 && gMix.v < 1.0;
            if (! useRef && refLive) { osRef.reset(); refLive = false; }
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                if (useRef) { ref[c] = x + wOs * (osRef.run (c, x, [] (double u) { return u; }) - x); refLive = true; }
                double y = 0.0;
                for (int t = 0; t < kTypes; ++t)
                {
                    const double w = typeW[t].v;
                    if (w <= 1.0e-4) continue;
                    y += w * shape (t, c, x, k * mul (60u + (uint32_t) c), rb);
                }
                // a DC blocker: the biased curves leave an offset
                const double o = y - dcX[c] + dcR * dcY[c];
                dcX[c] = y; dcY[c] = o;
                y = tiltHi.process (tiltLo.process (o, c), c);
                wet[c] = y;
                in2 += x * x; out2 += y * y;
            }
            msIn += msC * (in2 - msIn);
            msOut += msC * (out2 - msOut);
            if (prm.autoGain && msIn > 1.0e-10 && msOut > 1.0e-12) gAuto.t = std::clamp (std::sqrt (msIn / msOut), 0.5, 2.0);
            gAuto.next();
            const double m = gMix.v;
            if (mix <= 0.0) return;
            for (int c = 0; c < f.n; ++c)
            {
                if (! f.use (c)) continue;
                const double x = f.x[c];
                const double d = useRef ? ref[c] : x;   // the clean side, lined up with the wet
                const double y = d + m * (wet[c] * gAuto.v - d);
                hsum += (y - d) * (y - d); xsum += x * x;
                f.x[c] = x + mix * (y - x);
            }
            const double h = xsum > 1.0e-12 ? std::sqrt (hsum / xsum) : 0.0;
            heat += 0.002 * (h - heat);
        }
        double meterHeat() const { return heat; }   // how far the sound moved, 0..about 0.3
        double meterHunger() const { return hunger * prm.hunger / 100.0; }
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, heat * 3.0); }

    private:
        static constexpr int kTypes = 6;

        // (tanh (u + b) - tanh (b)) / sech^2 (b), anti-aliased: zero at zero (a silent input stays silent), slope 1 there
        static double biasedTanh (Adaa& a, double u, double b)
        {
            const double tb = std::tanh (b), lb = Sat::logCosh (b), n = 1.0 / (1.0 - tb * tb);
            return n * a.run (u, [b, tb] (double v) { return std::tanh (v + b) - tb; },
                                 [b, tb, lb] (double v) { return Sat::logCosh (v + b) - lb - tb * v; });
        }

        // unity for small signals: h * f (x k / h) / k
        double shape (int t, int c, double x, double k, double rb)
        {
            Adaa& a = adaa[c][t];
            switch (t)
            {
                case 0:   // Tape
                {
                    const double h = 2.2, b = 0.03;
                    const double e = pre.process (x, c);
                    const double s = h * biasedTanh (a, e * k / h, b) / k;
                    return post.process (s, c);
                }
                case 1:   // Tube
                {
                    const double h = 1.8, b = 0.28;
                    return h * biasedTanh (a, x * k / h, b) / k;
                }
                case 2:   // Iron: the lows only
                {
                    lowSt[c] += ironLp * (x - lowSt[c]);
                    const double lo = lowSt[c], h = 1.2, b = 0.12, ki = k * 1.4;
                    return (x - lo) + h * biasedTanh (a, lo * ki / h, b) / ki;
                }
                case 3:   // Diode
                {
                    const double h = 1.6;
                    auto fd = [] (double u) { return u >= 0.0 ? u / (1.0 + u) : u / (1.0 - 2.0 * u); };
                    auto Fd = [] (double u) { return u >= 0.0 ? u - std::log1p (u) : (-2.0 * u - std::log1p (-2.0 * u)) * 0.25; };
                    return h * os[0].run (c, x * k / h, [&] (double u) { return a.run (u, fd, Fd); }) / k;
                }
                case 4:   // Fold
                {
                    const double h = 1.3;
                    auto fs = [] (double u) { return std::sin (u); };
                    auto Fs = [] (double u) { return 1.0 - std::cos (u); };
                    return h * os[1].run (c, x * k / h, [&] (double u) { return a.run (u, fs, Fs); }) / k;
                }
                default:  // Rust
                {
                    const double h = 1.5, b = 0.06 + rb;
                    const double s = h * os[2].run (c, x * k / h, [&] (double u) { return biasedTanh (a, u, b); }) / k;
                    return s + 0.004 * (k - 1.0) * std::abs (x) * noise.next();   // grit, only while the sound plays
                }
            }
        }
        void update (bool ramp)
        {
            const double t = gTone.v * 6.0;   // +-6 dB tilt about 700 Hz
            tiltLo.set (Svf::lowShelf, 700.0, 0.5, -t, rate, ramp);
            tiltHi.set (Svf::highShelf, 700.0, 0.5, t, rate, ramp);
        }

        double rate = 48000.0;
        Params prm;
        InFade fade;
        Adaa adaa[kMaxCh][kTypes];
        Svf pre, post, tiltLo, tiltHi;
        Drift drift, rust;
        Rng noise;
        Glide gK, gMix, gTone, gAuto, typeW[kTypes];
        double lowSt[kMaxCh] {}, dcX[kMaxCh] {}, dcY[kMaxCh] {};
        double msIn = 0.0, msOut = 0.0, msC = 0.0001, ironLp = 0.02, dcR = 0.999, heat = 0.0;
        double hunger = 0.0, hLev = 0.0, hungerUp = 0.0001, hungerDown = 0.001, hungerLev = 0.001;
        Os2 os[3], osRef;
        bool refLive = false;
        int ctl = 0;
    };

    //==========================================================================
    // VII APSE: the reverb, in the Side Chapel (a parallel lane: it hears the chain after Hush, and Blend sets how
    // much comes back before Measure). Eight delay lines in a feedback network (a Householder mix: every line feeds every other), fed
    // through four diffusers, with air absorption in the loop. Every line's length wobbles slowly on its own (a fraction
    // of a millisecond), so the tail shimmers like a real room or plate rather than ringing like a machine.
    //  Room   Chamber (small, bright), Small Hall, Cathedral (long, dark), Plate (dense, bright, no room), Crypt (stone,
    //         very dark), Forest (sparse and open: few walls, the highs lost to the leaves)
    //  Size   the room's dimensions (line lengths); Decay  RT60, seconds; Pre-delay  before the first reflection
    //  Mix    the room against the dry sound inside the chapel (100 %: only the room comes back)
    //  Duck   the room steps back while the sound plays and blooms in the gaps (keeps dialogue clear)
    //  Freeze the tail holds for as long as it is on, and nothing new goes in
    // The lows below 90 Hz are kept out of the room, so it never muddies the low end Undertow just fixed.
    //  SEANCE the room is driven by the sound's ghost: it remembers how loud the sound was a moment ago, and when the
    //         sound falls quiet while that memory is still loud, the room swells and its tail stretches (up to twice
    //         as long), so the gaps fill with what just passed and the ghost lingers.
    // Analog: every line is born a slightly different length (each instance's room is its own); the tail drifts.
    class Apse : public Analog
    {
    public:
        struct Params { bool in = true; int room = 1; double size = 50.0, decay = 1.2, pre = 15.0, mix = 100.0; bool duck = false, freeze = false; double seance = 0.0; };
        static constexpr int N = 8;

        Apse() { who = 7; }

        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            const double maxScale = 2.6 * 1.4 * 1.1;
            for (int i = 0; i < N; ++i)
            {
                line[i].init ((int) (kMs[i] * 0.001 * r * maxScale + 0.003 * r + 8));
                drift[i].prepare (r, 0x7001u + (uint32_t) i * 2654435761u, 0.12 + 0.03 * i);
            }
            rtDrift.prepare (r, 0x7a01u, 0.2);
            for (int i = 0; i < 4; ++i) for (int s = 0; s < 2; ++s) diff[s][i].init ((int) (kDiffMs[i] * 0.001 * r * 2.0 * 1.07) + 8);   // the right side runs 7 % longer (it overran the buffer at 44.1 and 88.2 kHz)
            preL.init ((int) (0.21 * r) + 8); preR.init ((int) (0.21 * r) + 8);
            gScale.prepare (r, 0.25); gPre.prepare (r, 0.1); gDamp.prepare (r, 0.05); gRt.prepare (r, 0.05);
            gDiff.prepare (r, 0.05); gMod.prepare (r, 0.1); gMix.prepare (r, 0.03); gFeed.prepare (r, 0.05); gIn.prepare (r, 0.03);
            gDuck.prepare (r, 0.05);
            envA = onePoleCoef (0.002, r); envR = onePoleCoef (0.03, r);
            duckA = onePoleCoef (0.02, r); duckR = onePoleCoef (0.15, r);
            loCut.set (Svf::highpass, 90.0, 0.6, 0.0, r, false);
            ghostLen = std::max (4, (int) (0.35 * r / kCtl));
            ghostBuf.assign ((size_t) ghostLen, 0.0);
            ghostC = onePoleCoef (0.4, r / kCtl);
            gSeance.prepare (r / kCtl, 0.1);
            reset();
        }
        void reset()
        {
            for (auto& l : line) l.clear();
            for (auto& s : diff) for (auto& d : s) d.clear();
            preL.clear(); preR.clear();
            std::fill (lp, lp + N, 0.0); std::fill (dpos[0], dpos[0] + 4, 0); std::fill (dpos[1], dpos[1] + 4, 0); for (auto& q : dlen) std::fill (q, q + 4, 0.0);
            loCut.reset(); env = 0.0; level = 0.0; duckAmt = 0.0; ctl = 0;
            std::fill (ghostBuf.begin(), ghostBuf.end(), 0.0); ghostPos = 0; ghost = 0.0;
        }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            const int rm = std::clamp (p.room, 0, 5);
            const Room& R = kRooms[rm];
            gScale.t = R.scale * (0.6 + 0.8 * p.size / 100.0);
            gPre.t = p.pre * 0.001 * rate;
            gDamp.t = p.freeze ? 1.0 : onePoleCoef (1.0 / (2.0 * kPi * R.dampHz), rate);
            gRt.t = p.decay * R.rtMul;
            gDiff.t = R.diffusion; gMod.t = R.mod;
            gMix.t = p.mix / 100.0;
            gFeed.t = p.freeze ? 1.0 : 0.0;
            gIn.t = p.freeze ? 0.0 : 1.0;
            gSeance.t = p.seance / 100.0;
            if (snapNow)
            {
                for (auto* g : { &gScale, &gPre, &gDamp, &gRt, &gDiff, &gMod, &gMix, &gFeed, &gIn, &gSeance }) g->snap (g->t);
                fade.snap();
                update();
            }
        }
        // in: the tap (a frame of the chain after Undertow); out: what the chapel returns (before Blend)
        void process (const Frame& in, Frame& out)
        {
            const double mix = fade.next();
            out.n = in.n;
            if (ctl-- <= 0) { ctl = kCtl - 1; for (int k = 0; k < kCtl; ++k) for (auto* g : { &gScale, &gPre, &gDamp, &gRt, &gDiff, &gMod, &gFeed, &gIn }) g->next(); update(); }
            gMix.next(); loCut.step();
            if (mix <= 0.0 && level < 1.0e-9) { for (int c = 0; c < kMaxCh; ++c) out.x[c] = 0.0; return; }

            // the two sides of the room: left channels and right channels (the centre into both, the LFE never)
            double sl = 0.0, sr = 0.0, a2 = 0.0;
            for (int c = 0; c < in.n; ++c)
            {
                if (! in.use (c)) continue;
                const double x = in.x[c];
                a2 = std::max (a2, std::abs (x));
                if (in.n == 1) { sl += x; sr += x; }
                else if (c == 2) { sl += 0.7 * x; sr += 0.7 * x; }
                else if (c == 0 || c == 4 || c == 6) sl += x;
                else sr += x;
            }
            env += (a2 > env ? envA : envR) * (a2 - env);
            const double feedIn = gIn.v * mix;
            sl = loCut.process (sl * feedIn, 0); sr = loCut.process (sr * feedIn, 1);
            preL.push (sl); preR.push (sr);
            const double pd = std::max (2.0, gPre.v), pl = preL.read (pd), pr = preR.read (pd);
            const double dl = diffuse (0, pl), dr = diffuse (1, pr);

            double o[N], sum = 0.0;
            for (int i = 0; i < N; ++i)
            {
                const double d = len[i] + modDepth * (1.0 + drift[i].tick());
                const double x = line[i].read (std::max (2.0, d));
                lp[i] += dampC * (x - lp[i]);   // air: a one-pole low pass per pass (1: no loss)
                o[i] = lp[i] * g[i];
                sum += o[i];
            }
            const double hh = sum * (2.0 / N);
            for (int i = 0; i < N; ++i)
            {
                double v = (o[i] - hh) + ((i & 1) ? dr : dl) * 0.5;
                v = 4.0 * std::tanh (v * 0.25);   // a safety, not a colour: holds a frozen tail that is fed hot
                line[i].push (v);
            }
            // ducking
            double duck = 1.0;
            if (prm.duck)
            {
                // down 9 dB while the sound is above -40 dBFS (in 20 ms), back in about 150 ms once it stops
                const double want = linToDb (env + 1.0e-9) > -40.0 ? 1.0 : 0.0;
                duckAmt += (want > duckAmt ? duckA : duckR) * (want - duckAmt);
                duck = dbToLin (-9.0 * duckAmt);
            }
            else duckAmt = 0.0;
            gDuck.t = duck; gDuck.next();

            const double wl = (o[0] - o[2] + o[4] - o[6] + 0.5 * (o[1] - o[7])) * 0.6;
            const double wr = (o[1] - o[3] + o[5] - o[7] + 0.5 * (o[2] - o[4])) * 0.6;
            const double ws[6] = { wl, wr, 0.5 * (o[2] + o[5]) * 0.6, 0.0, (o[3] - o[6] + 0.5 * o[0]) * 0.6, (o[2] - o[7] + 0.5 * o[5]) * 0.6 };
            double l2 = 0.0;
            const double m = gMix.v, dg = gDuck.v * (1.0 + 0.6 * ghost);
            for (int c = 0; c < kMaxCh; ++c)
            {
                if (c >= in.n || ! in.use (c)) { out.x[c] = 0.0; continue; }
                double w;
                if (in.n == 1) w = 0.5 * (wl + wr);
                else if (c < 6) w = ws[c];
                else w = c == 6 ? (o[5] - o[0] + 0.5 * o[3]) * 0.6 : (o[4] - o[1] + 0.5 * o[6]) * 0.6;
                w *= dg;
                l2 = std::max (l2, std::abs (w));
                out.x[c] = mix * ((1.0 - m) * in.x[c] + m * w);
            }
            level += 0.001 * (l2 - level);
        }
        double meterLevel() const { return level; }   // how much the room rings now, linear
        double meterGhost() const { return ghost; }   // 0..1: how far the seance has swelled the room
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, level * 2.0); }

    private:
        struct Room { double scale, dampHz, diffusion, mod, rtMul; };
        static constexpr double kMs[N] = { 29.7, 37.1, 41.9, 47.3, 53.9, 61.1, 67.7, 79.3 };
        static constexpr double kDiffMs[4] = { 3.1, 4.7, 7.3, 11.3 };
        static constexpr Room kRooms[6] = {
            { 0.55, 7500.0, 0.70, 0.6, 1.0 },   // Chamber
            { 0.95, 6000.0, 0.65, 1.0, 1.0 },   // Small Hall
            { 1.90, 4200.0, 0.60, 0.8, 1.0 },   // Cathedral
            { 0.42, 9500.0, 0.74, 1.3, 1.0 },   // Plate
            { 1.25, 2400.0, 0.55, 0.4, 1.0 },   // Crypt
            { 1.50, 4800.0, 0.30, 1.6, 0.8 } }; // Forest

        double diffuse (int s, double x)
        {
            for (int i = 0; i < 4; ++i)
            {
                auto& b = diff[s][i];
                const int n = std::clamp ((int) (kDiffMs[i] * 0.001 * rate * std::min (2.0, gScale.v) * (s ? 1.07 : 1.0)), 2, (int) b.b.size() - 2);
                // (Sanctum 2: the length glides, so a room that is made bigger while it plays does not crackle; at rest it is the whole number it always was)
                double& L = dlen[s][i];
                L = L <= 0.0 || std::abs (n - L) < 1.0e-3 ? (double) n : L + 0.004 * (n - L);
                const int cap = (int) b.b.size();
                int& p = dpos[s][i];
                const int whole = (int) L; const double part = L - whole;
                int r0 = p - whole; if (r0 < 0) r0 += cap;
                double bo = b.b[(size_t) r0];
                if (part > 0.0) { const int r1 = r0 > 0 ? r0 - 1 : cap - 1; bo += part * (b.b[(size_t) r1] - bo); }
                const double v = x - gDiff.v * bo;
                b.b[(size_t) p] = v;
                if (++p >= cap) p = 0;
                x = bo + gDiff.v * v;
            }
            return x;
        }
        void update()
        {
            // the ghost: the level a moment ago against the level now
            gSeance.next();
            const double nowDb = linToDb (env + 1.0e-9);
            const double thenDb = ghostBuf[(size_t) ghostPos];
            ghostBuf[(size_t) ghostPos] = nowDb;
            if (++ghostPos >= ghostLen) ghostPos = 0;
            const double gw = thenDb > -50.0 ? std::clamp ((thenDb - nowDb) / 15.0, 0.0, 1.0) : 0.0;
            ghost += ghostC * (gw * gSeance.v - ghost);
            const double rt = std::max (0.1, gRt.v) * (1.0 + 1.0 * ghost) * (1.0 + 0.03 * dr() * rtDrift.tick (kCtl));
            for (int i = 0; i < N; ++i)
            {
                len[i] = kMs[i] * 0.001 * rate * gScale.v * mul (10u + (uint32_t) i);
                const double gi = std::pow (10.0, -3.0 * (len[i] / rate) / rt);
                g[i] = gi + gFeed.v * (1.0 - gi);
            }
            dampC = gDamp.v;   // the coefficient of the one-pole (0: no loss)
            modDepth = 0.0006 * rate * gMod.v * (1.0 + 0.8 * ghost);
        }

        double rate = 48000.0;
        Params prm;
        InFade fade;
        Line line[N], diff[2][4], preL, preR;
        Drift drift[N];
        Svf loCut;
        Glide gScale, gPre, gDamp, gRt, gDiff, gMod, gMix, gFeed, gIn, gDuck, gSeance;
        Drift rtDrift;
        std::vector<double> ghostBuf;
        int ghostLen = 4, ghostPos = 0;
        double ghost = 0.0, ghostC = 0.01;
        double lp[N] {}, len[N] {}, g[N] {}, dampC = 1.0, modDepth = 20.0, env = 0.0, envA = 0.1, envR = 0.001, level = 0.0, duckAmt = 0.0, duckA = 0.01, duckR = 0.001;
        int dpos[2][4] {};
        double dlen[2][4] {};
        int ctl = 0;
    };

    //==========================================================================
    // VIII MEASURE: the last card. A look-ahead limiter at Ceiling, with Gain into it, and a loudness reading against
    // Target (short-term LUFS, the kit's BS.1770 meter on the output, over 3 s; the screen shows how far the sound sits from Target).
    //  Gain        level into the limiter
    //  Ceiling     the peak the output never passes
    //  Release     how quickly the limiter lets go
    //  Look-ahead  the limiter sees peaks this early, so it turns down before them instead of clipping them; this is
    //              the chain's latency (0 with LOW LATENCY, when the limiter can only catch a peak as it arrives)
    //  True Peak   the peaks between samples are found too (a cubic through four samples, at quarter steps), so a render
    //              or an MP3 does not clip at the ceiling
    // Clean on purpose: the only change it makes is level, unless
    //  IRON   an output transformer before the limiter (with its hysteresis), so the lows thicken and round before the
    //         limiter has to catch them: 0 is out of circuit.
    class Measure : public Analog
    {
    public:
        struct Params { bool in = true; int target = 2; double gain = 4.0, ceil = -1.0, rel = 60.0, look = 1.5; bool truePeak = true, lowLat = false; double iron = 0.0; };

        Measure() { who = 8; }

        void prepare (double r)
        {
            rate = r; fade.prepare (r);
            maxLook = (int) std::ceil (0.0051 * r) + 2;
            for (auto& d : dl) d.init (maxLook + 4);
            req.assign ((size_t) maxLook + 2, 1.0);
            held.assign ((size_t) maxLook + 2, 1.0);
            gGain.prepare (r, 0.05); gCeil.prepare (r, 0.05); gIron.prepare (r, 0.05);
            for (auto& i : iron) i.prepare (r, 110.0, 0.35);
            xfStep = 1.0 / (0.02 * r);
            meterFall = 6.0 / r;
            reset();
        }
        void reset()
        {
            for (auto& d : dl) d.clear();
            std::fill (req.begin(), req.end(), 1.0); std::fill (held.begin(), held.end(), 1.0);
            pos = 0; rel = 1.0; minReq = 1.0; sum = (double) len; xf = 1.0; oldDelay = delay;
            for (auto& h : hist) h = { 0.0, 0.0, 0.0 };
            grMeter = 0.0; tpHold = 0.0;
            for (auto& i : iron) i.reset();
        }
        void set (const Params& p, bool snapNow = false)
        {
            prm = p; fade.set (p.in);
            gGain.t = dbToLin (p.gain); gCeil.t = dbToLin (p.ceil); gIron.t = p.iron / 100.0;
            if (snapNow) gIron.snap (gIron.t);
            relC = std::exp (-1.0 / (std::max (1.0, p.rel) * 0.001 * rate));
            const int want = (! p.in || p.lowLat) ? 0 : std::clamp ((int) std::lround (p.look * 0.001 * rate), 0, maxLook);
            if (snapNow) { gGain.snap (gGain.t); gCeil.snap (gCeil.t); fade.snap(); setDelay (want, true); }
            else if (want != delay) setDelay (want, false);
        }
        int latency() const { return delay; }

        void process (Frame& f)
        {
            const double mix = fade.next();
            gGain.next(); gCeil.next(); gIron.next();
            const double gain = 1.0 + mix * (gGain.v - 1.0);
            const double ceil = gCeil.v;
            const double ir = gIron.v * mix;
            double io[kMaxCh];
            double pk = 0.0;
            for (int c = 0; c < f.n; ++c)
            {
                io[c] = f.use (c) ? f.x[c] * gain : f.x[c];   // the LFE is only delayed, to stay in time
                if (ir > 1.0e-4 && f.use (c)) io[c] += ir * (iron[c].process (io[c], (1.0 + 9.0 * ir) * mul (60u + (uint32_t) c), sag()) - io[c]);
                if (f.use (c)) pk = std::max (pk, std::abs (io[c]));
            }
            if (prm.truePeak)
                for (int c = 0; c < f.n; ++c)
                {
                    if (! f.use (c)) continue;
                    auto& h = hist[(size_t) c];
                    const double p0 = h[2], p1 = h[1], p2 = h[0], p3 = io[c];
                    for (int q = 1; q <= 3; ++q)
                    {
                        const double t = 0.25 * q;
                        const double y = p1 + 0.5 * t * (p2 - p0 + t * (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3 + t * (3.0 * (p1 - p2) + p3 - p0)));
                        pk = std::max (pk, std::abs (y));
                    }
                    h[2] = h[1]; h[1] = h[0]; h[0] = io[c];
                }
            tpHold = std::max (pk, tpHold * 0.99995);
            // the gain the window needs: the smallest over the look-ahead (exact; rescan only when the minimum leaves)
            const double lim = mix > 0.0 ? ceil : 1.0e9;
            const double newReq = pk > lim ? lim / pk : 1.0;
            const double oldReq = req[(size_t) pos];
            req[(size_t) pos] = newReq;
            if (newReq <= minReq) minReq = newReq;
            else if (oldReq <= minReq) { minReq = 1.0; for (int i = 0; i < len; ++i) minReq = std::min (minReq, req[(size_t) i]); }
            rel = minReq < rel ? minReq : relC * rel + (1.0 - relC) * minReq;
            sum += rel - held[(size_t) pos];
            held[(size_t) pos] = rel;
            const double gg = std::min (sum / len, 1.0);
            if (++pos >= len) pos = 0;
            grMeter = std::max (-linToDb (gg), grMeter - meterFall);

            // the delayed sound (a crossfade while the look-ahead changes), turned down
            if (xf < 1.0) xf = std::min (1.0, xf + xfStep);
            for (int c = 0; c < f.n; ++c)
            {
                dl[c].push (io[c]);
                double d = dl[c].readInt (delay);
                if (xf < 1.0) d = dl[c].readInt (oldDelay) + xf * (d - dl[c].readInt (oldDelay));
                double y = d;
                if (f.use (c)) { y *= gg; if (mix > 0.0) y = std::clamp (y, -ceil, ceil); }
                f.x[c] = y;
            }
        }
        double grDb() const { return grMeter; }
        double peakDb() const { return linToDb (tpHold + 1.0e-9); }
        double inMix() const { return fade.mix; }
        double work() const { return std::min (1.0, grMeter / 6.0); }

    private:
        void setDelay (int d, bool now)
        {
            oldDelay = now ? d : delay;
            delay = d;
            xf = now ? 1.0 : 0.0;
            len = delay + 1;
            // restart the window on the new length (the gain held where it is)
            for (int i = 0; i < (int) req.size(); ++i) { req[(size_t) i] = 1.0; held[(size_t) i] = rel; }
            pos = 0; minReq = 1.0; sum = rel * len;
        }

        double rate = 48000.0;
        Params prm;
        InFade fade;
        Line dl[kMaxCh];
        std::vector<double> req, held;
        std::array<std::array<double, 3>, kMaxCh> hist {};
        Glide gGain, gCeil, gIron;
        Iron iron[kMaxCh];
        int maxLook = 256, delay = 0, oldDelay = 0, len = 1, pos = 0;
        double rel = 1.0, minReq = 1.0, sum = 1.0, relC = 0.99, xf = 1.0, xfStep = 0.001;
        double grMeter = 0.0, tpHold = 0.0, meterFall = 0.0001;
    };

    //==========================================================================
    // MATCH: the output held at the input's loudness (K-weighted, about 400 ms), both ways (0.15; it was down only).
    class Match
    {
    public:
        void prepare (double r)
        {
            rate = r;
            msC = onePoleCoef (0.4, r);
            gC = onePoleCoef (0.25, r);
            gDownC = onePoleCoef (0.06, r);   // 0.15: it pulls a sudden jump down quickly, and lifts slowly
            pkRel = std::exp (-1.0 / (1.0 * r));
            capDown = onePoleCoef (0.0005, r); capUp = onePoleCoef (0.25, r);
            // K-weighting: a high shelf (+4 dB from about 1.7 kHz) and a high pass at 38 Hz
            for (auto* k : { &kin, &kout })
            {
                k->shelf.set (Svf::highShelf, 1681.0, 0.71, 4.0, r);
                k->hp.set (Svf::highpass, 38.0, 0.5, 0.0, r);
            }
            reset();
        }
        void reset() { kin.reset(); kout.reset(); msIn = msOut = 0.0; gain = 1.0; pkIn = pkOut = 0.0; cap = 1.0; }
        double weigh (bool input, const double* x, int n)
        {
            auto& k = input ? kin : kout;
            double s = 0.0;
            for (int c = 0; c < std::min (n, 2); ++c) { const double y = k.hp.process (k.shelf.process (x[c], c), c); s += y * y; }
            return s;
        }
        // call once a frame with the dry input and the chain's output; returns the gain to apply
        // (0.15: both ways, up to +12 dB, so a chain that cuts is not simply heard as quieter; it was down only)
        double next (const double* in, const double* outp, int n)
        {
            msIn += msC * (weigh (true, in, n) - msIn);
            msOut += msC * (weigh (false, outp, n) - msOut);
            double want = 1.0;
            if (msIn > 1.0e-9 && msOut > 1.0e-12) want = std::min (kUp, std::sqrt (msIn / msOut));
            else if (msIn <= 1.0e-9) want = gain;   // silence in: hold
            gain += (want < gain ? gDownC : gC) * (want - gain);
            // a lift never takes the peaks past the input's own (held for a second): a quiet chain comes back up, a
            // limited one stays under its ceiling
            double ai = 0.0, ao = 0.0;
            for (int c = 0; c < std::min (n, 8); ++c) { ai = std::max (ai, std::abs (in[c])); ao = std::max (ao, std::abs (outp[c])); }
            pkIn = ai > pkIn ? ai : pkIn * pkRel;
            pkOut = ao > pkOut ? ao : pkOut * pkRel;
            const double capT = pkOut > 1.0e-9 ? std::max (1.0, pkIn / pkOut) : kUp;
            cap += (capT < cap ? capDown : capUp) * (capT - cap);
            double g = std::min (gain, cap);
            if (g > 1.0 && ao * g > pkIn) g = std::max (1.0, pkIn / ao);   // and at once, should a peak come faster than the cap
            return g;
        }
    private:
        static constexpr double kUp = 3.981071705534972;   // +12 dB at most
        struct K { Svf shelf, hp; void reset() { shelf.reset(); hp.reset(); } };
        double rate = 48000.0, msC = 0.0001, gC = 0.0001, gDownC = 0.001, msIn = 0.0, msOut = 0.0, gain = 1.0;
        double pkIn = 0.0, pkOut = 0.0, pkRel = 0.9999, cap = 1.0, capDown = 0.01, capUp = 0.0001;
        K kin, kout;
    };
}
