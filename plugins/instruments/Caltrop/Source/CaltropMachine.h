#pragma once

// Caltrop's sound model (plain C++, no JUCE): something struck (Under), loose things lying on it (Loose) and a lid on a press
// above them. The lid's height is the whole of open and closed: shut, it pins the loose things and stills the plate; open, both ring.
//  - Under is a bank of ringing modes; the lid is a second bank hung on a spring, free to be knocked and to rattle on the first.
//  - Every loose thing is a real particle: it falls, is thrown up by the skin or the plate, hits the lid, and rings when it lands.
//  - A roll is a timing of the sticks (or of the shaking), so its hits land on a machine that is still ringing.
// Same model as the browser preview (reference/engine.js): tests/reference.sh compares the two sample by sample.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>
#include "CaltropVolts.h"

namespace clt
{
    constexpr double kPi = 3.14159265358979323846, kTau = 2.0 * kPi;
    enum Under { skin = 0, bronze, iron, glass, bone, sixIrons, voltFirst, kNumUnder = voltFirst + kNumVolts };   // after the irons: the circuits of CaltropVolts.h
    enum Loose { none = 0, gut, caltrops, teeth, coins, sand, kNumLoose };
    enum Roll { rollOff = 0, flam, drag, bounce, ratchet, shake, kNumRolls };
    enum How { shut = 0, half, open, foot, rim, asItIs };           // which pad was struck
    enum EventKind { evLand = 0, evLid };                           // for the window

    struct Rng
    {
        std::uint32_t x = 1;
        explicit Rng (std::uint32_t s = 1) : x (s ? s : 1u) {}
        inline double operator()() { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x / 4294967296.0; }
    };

    struct Mode { double f, g, t; int edge = -1; };                 // edge: 1 a mode the middle moves, 0 one the edge moves, -1 neither
    struct UnderDef { double f, hp; std::vector<Mode> m, lid; double shut, casc, wob, out; bool irons; int volt = -1; };
    struct LooseDef { int k; double e; std::vector<Mode> m; double h, lo, hi, w; };

    // a dense plate: modes evenly spread in frequency, each pushed off its place, so that no chord can be heard in them
    inline std::vector<Mode> plate (int n, double f0, double f1, std::uint32_t seed, double t0, double t1, double tilt, double pow)
    {
        Rng r (seed); std::vector<Mode> o;
        for (int i = 0; i < n; ++i)
        {
            const double u = (i + 0.15 + 0.7 * r()) / n, f = f0 + (f1 - f0) * std::pow (u, pow), q = std::log (f / f0) / std::log (f1 / f0);
            const double g = (0.55 + 0.45 * r()) * std::pow (f / 1000.0, tilt), t = t0 * std::pow (t1 / t0, q) * (0.75 + 0.5 * r());
            o.push_back ({ f, g, t, -1 });
        }
        return o;
    }

    inline const UnderDef& underDef (int i)
    {
        static const std::vector<UnderDef> all = []
        {
            static const double S[20][4] = { { 1, 1, .42, 1 }, { 1.594, .75, .3, 0 }, { 1.83, .5, .22, 1 }, { 2.136, .55, .22, 0 }, { 2.296, .5, .2, 1 }, { 2.653, .42, .17, 0 }, { 2.918, .4, .16, 0 }, { 3.156, .32, .14, 0 }, { 3.5, .34, .13, 0 }, { 3.6, .3, .12, 1 },
                                             { 4.06, .28, .11, 0 }, { 4.23, .24, .1, 0 }, { 4.6, .22, .09, 0 }, { 4.9, .2, .085, 1 }, { 5.13, .2, .08, 0 }, { 5.55, .18, .07, 0 }, { 6.15, .16, .06, 0 }, { 6.75, .14, .055, 0 }, { 7.4, .12, .05, 1 }, { 8.3, .1, .045, 0 } };
            std::vector<Mode> sk; for (const auto& q : S) sk.push_back ({ 182.0 * q[0], q[1], q[2], (int) q[3] });
            const std::vector<Mode> bn = { { 620, 1, .07 }, { 985, .8, .06 }, { 1480, .75, .05 }, { 2210, .6, .036 }, { 2890, .5, .03 }, { 3760, .42, .024 }, { 4920, .34, .018 }, { 6400, .26, .014 } };
            std::vector<UnderDef> all_ {
                { 182, 95, sk, plate (9, 190, 1500, 5, .09, .03, -.4, 1.4), .11, 0, 0, 1.0, false },
                { 420, 330, plate (84, 330, 16500, 11, 1.7, .5, .42, 1.12), plate (56, 365, 16200, 23, 1.5, .45, .42, 1.12), .055, 1, .85, .15, false },
                { 510, 260, plate (34, 390, 11500, 31, 1.5, .28, -.12, 1.55), plate (22, 440, 10800, 47, 1.1, .24, -.1, 1.5), .06, .45, .7, .27, false },
                { 1150, 420, plate (15, 1150, 12500, 71, .7, .16, -.05, 1.35), plate (10, 1420, 11800, 83, .5, .13, -.05, 1.35), .05, .1, .6, .36, false },
                { 620, 240, bn, plate (6, 520, 2600, 5, .05, .02, -.3, 1.3), .035, 0, 0, .75, false },
                { 263, 420, plate (10, 2600, 12800, 91, .35, .16, 0, 1.2), plate (8, 3100, 11200, 97, .3, .12, 0, 1.2), .05, .2, .3, .5, true } };
            // the circuits: no modes of their own, a dry little lid, and how fast the lid chokes each
            static const double V[kNumVolts][4] = { { 184, 95, .10, 1.0 }, { 300, 300, .07, 1.0 }, { 214, 120, .07, 1.0 }, { 260, 90, .11, 1.0 }, { 420, 1500, .13, 1.0 }, { 236, 160, .10, 1.0 }, { 300, 180, .12, 1.0 } };
            for (int i = 0; i < kNumVolts; ++i) all_.push_back ({ V[i][0], V[i][1], {}, plate (6, 520, 2600, 5, .05, .02, -.3, 1.3), V[i][2], 0, 0, V[i][3], false, i });
            return all_;
        }();
        return all[(size_t) std::clamp (i, 0, kNumUnder - 1)];
    }

    inline const LooseDef& looseDef (int i)
    {
        static const std::vector<LooseDef> all = {
            { 0, 0, {}, 0, 1000, 8000, 1 },
            { 16, .22, { { 1750, .5, .02 }, { 2900, .55, .018 }, { 4300, .5, .016 }, { 6100, .4, .012 }, { 8200, .3, .01 } }, 1, 1500, 9500, 1 },
            { 9, .5, { { 2350, .4, .026 }, { 3670, .6, .034 }, { 5120, .6, .03 }, { 6890, .6, .026 }, { 9150, .55, .022 }, { 11900, .4, .018 } }, .22, 3000, 13000, .7 },
            { 12, .42, { { 1190, .7, .016 }, { 1830, .9, .014 }, { 2740, .8, .011 }, { 4080, .5, .008 } }, .16, 1200, 6000, .8 },
            { 7, .55, { { 2870, .35, .09 }, { 4390, .5, .11 }, { 6130, .6, .1 }, { 7720, .55, .09 }, { 10350, .5, .07 }, { 12600, .35, .05 } }, .1, 4000, 14000, .55 },
            { 16, .06, { { 5200, .15, .006 }, { 8700, .15, .004 } }, 1.25, 4200, 14500, 1.15 } };
        return all[(size_t) std::clamp (i, 0, kNumLoose - 1)];
    }

    struct Pars
    {
        int under = skin, loose = gut, roll = rollOff;
        double tip = .5, spot = .4, tune = 0, bend = 3, ring = .5, amount = .6, gap = .6, smooth = .4, drive = .2, rate = 8, bpm = 104;
        double wash = .5, noise = 1, shut = .5, low = .6, vary = 0;
    };

    // a set of ringing modes
    struct Bank
    {
        static constexpr int kMax = 88;
        int n = 0, edge[kMax] {};
        double f[kMax] {}, w[kMax] {}, c[kMax] {}, r[kMax] {}, r2[kMax] {}, g[kMax] {}, y1[kMax] {}, y2[kMax] {};
        void clear() { for (int i = 0; i < kMax; ++i) y1[i] = y2[i] = 0.0; }
        // sounding = keep what is ringing
        void set (const std::vector<Mode>& l, double sr, double tune, double ring, bool sounding, const double* spread = nullptr, int copies = 1)
        {
            const int was = n; n = 0;
            for (int k = 0; k < copies; ++k)
                for (size_t i = 0; i < l.size() && n < kMax; ++i)
                {
                    const double ff = l[i].f * (copies > 1 ? spread[k] * (1.0 + 0.021 * std::sin (7.3 * (double) i + 5.0 * k)) : 1.0), t = l[i].t * (copies > 1 ? 1.0 - 0.12 * k : 1.0), at = ff * tune;
                    if (copies == 1 && at >= sr * 0.46) continue;
                    const double wt = kTau * std::min (at, sr * 0.46) / sr;
                    f[n] = at; w[n] = wt; r[n] = std::pow (10.0, -3.0 / (t * ring * sr)); r2[n] = r[n] * r[n]; c[n] = 2.0 * std::cos (wt) * r[n]; g[n] = at < sr * 0.46 ? l[i].g * std::sin (wt) : 0.0; edge[n] = l[i].edge; ++n;
                }
            if (! sounding) clear(); else for (int i = std::min (was, n); i < kMax; ++i) y1[i] = y2[i] = 0.0;
        }
        void bend (double m) { for (int i = 0; i < n; ++i) c[i] = 2.0 * std::cos (std::min (3.0, w[i] * m)) * r[i]; }
    };

    struct Frame { double mid = 0, side = 0, rear = 0; };           // side: left minus right; rear: what comes from behind

    class Machine
    {
    public:
        struct Ev { int kind; double value; int stick; };
        Ev ev[8] {}; int nEv = 0, resets = 0;                       // what happened during the last process() (the caller clears nEv)

        void prepare (double sampleRate)
        {
            sr = sampleRate > 1000.0 ? sampleRate : 48000.0; per48 = 48000.0 / sr;
            kEnvUp = k48 (.02); kWob = k48 (.022); kUp = k48 (.03); kDown = k48 (.002); kIron = k48 (.55); nz = std::sqrt (1.0 / per48); cz = std::sqrt (per48); volts.prepare (sr);
            reset();
        }
        void reset()
        {
            seed (1u); key = -1; dirty = true; k = 0; tick = 0; nQ = nP = 0; ratOn = false; hand = false; how = open; roll = 0; p = Pars(); gapT = target (open); lF = 1; awake = false; shA = 0;
            still(); build();
        }
        // the numbers behind every rattle: the same seed gives the same hit
        void seed (std::uint32_t s)
        {
            U = Rng (s * 7919u + 13u); V = Rng (s * 104729u + 71u); for (auto& q : grav) q = std::pow (3.4, 2.0 * U() - 1.0); for (auto& q : where) q = .55 + .5 * U();
        }
        // ready for a hit that has to fall like an earlier one: the loose things lie still again (you cannot hear that) and the clocks start over
        void settle() { for (int i = 0; i < kThings; ++i) z[i] = v[i] = 0; tick = 0; s0 = s1 = s2 = s16 = s17 = 0; if (ienv < .01) for (auto& f : ph) f = 0; for (int i = 0; i < 3; ++i) n1[i] = n2[i] = 0; volts.settle(); }
        void reseed (std::uint32_t s) { volts.reseed (s); U = Rng (s * 7919u + 13u); V = Rng (s * 104729u + 71u); }

        void setPars (const Pars& q)
        {
            const bool b = q.under != p.under || q.loose != p.loose || q.tune != p.tune || q.ring != p.ring, l = q.gap != p.gap || q.shut != p.shut;
            p = q; if (b) dirty = true; if (l && ! hand) { gapT = target (how); if (! awake) zl = std::max (0.0, gapT); } derived();
        }

        // how: which pad. single: one stick, whatever the roll says
        void play (int h, double vel, bool single = false)
        {
            if (dirty) build();
            awake = true; quiet = 0; hand = false; stickRim = h == rim;
            if (h == asItIs) h = how == foot ? (int) shut : how; else gapT = target (h);
            how = h == rim ? (int) open : h;
            lF = h == foot ? 3.2 : h == shut ? 1.4 : 1.0;
            if (h == foot) { if (zl < .7) zl = .7; note (evLid, vel, 0); shA = 0; ratOn = false; return; }
            const std::int64_t t = k; int m = 0; for (int i = 0; i < nQ; ++i) if (q[i].k <= t) q[m++] = q[i]; nQ = m;
            ratOn = false; shA = 0; roll = single ? 0 : p.roll;
            switch (roll)
            {
                case flam:    add (0, vel * .32, 1); add (.024, vel, 0); break;
                case drag:    add (0, vel * .28, 1); add (.034, vel * .36, 1); add (.07, vel, 0); break;
                case bounce:  { double d = .02 + .9 / p.rate, a = 0, v = vel; for (int i = 0; i < 26 && d > .009; ++i) { add (a, v, i & 1); a += d; d *= .84; v *= .86; } break; }
                case ratchet: ratOn = true; ratK = (double) t; ratI = 0; ratV = vel; break;
                case shake:   shA = vel; shk = 0; break;
                default:      side ^= 1; add (0, vel, side); break;
            }
        }
        // the ground shakes: the loose things are thrown up and rattle as they fall back; nothing is struck
        void nudge (double s) { if (dirty) build(); awake = true; quiet = 0; for (int i = 0; i < K; ++i) v[i] += wr * kShaken * s * s * (.35 + .5 * U()); }
        double kShaken = .1;
        void release() { ratOn = false; shA = 0; }                  // the key is up: a roll that runs on stops
        void lidTo (double g) { gapT = std::clamp (g, -1.4, 2.15); lF = 1.4; how = g > 0 ? open : shut; hand = true; awake = true; quiet = 0; }   // the press held in the hand
        void letLidGo() { hand = false; gapT = target (how); awake = true; quiet = 0; }

        inline Frame process()
        {
            if (! awake) return {};
            if (dirty) build();
            const auto& B = *ub; const auto& L = *lb;
            if (ratOn && (double) k >= ratK)
            {
                const double st = 60.0 / p.bpm; if (nQ < kQ) q[nQ++] = { (std::int64_t) ratK, ratV * (ratI % 4 ? .62 + (ratI % 2 == 0 ? .2 : 0.0) : 1.0), ratI & 1 };
                ratK += (double) std::llround (st / (p.rate / 4.0) * sr); ++ratI;
            }
            for (int i = 0; i < nQ; ++i) if (q[i].k <= k) { const Due e = q[i]; for (int j = i; j + 1 < nQ; ++j) q[j] = q[j + 1]; --nQ; --i; land (e.v, e.s); }
            // the stick
            double fs = 0;
            for (int i = 0; i < nP; ++i) { auto& u = pulse[i]; if (u.i >= u.T) { for (int j = i; j + 1 < nP; ++j) pulse[j] = pulse[j + 1]; --nP; --i; continue; } fs += std::sin (kPi * (u.i + .5) / u.T) * u.v * kPi / 2.0 / u.T; u.i += 1.0; }
            // the lid: hung on the press, free to be knocked, pushed down by the lever
            const double yy = y, vy = yy - yo, zWas = zl; yo = yy;
            const double wl = wr * (gapT < 0 ? .16 : .06) * lF, sp = std::max (std::min (wl, kTau * 160.0 / sr), kTau * (lF > 3 ? 34.0 : gapT < 0 ? 50.0 : 17.0) / sr);
            vl += sp * sp * (gapT - zl) - 1.1 * sp * vl; zl += vl; double jl = 0;
            if (zl < yy) { const double r = vl - vy; if (r < 0) { jl = std::max (0.0, -r / wr - 1.7 * sp * sp * std::abs (gapT - zl) / wr); vl = vy - .18 * r; } zl = yy + 1e-9; }
            const double touch = zl - yy < .3 && gapT < 0 ? 1.0 : 0.0; con += (touch - con) * (touch > 0 ? 260.0 : 700.0) / sr;
            const double C = con, D = 1.0 - (1.0 - dk) * C, D2 = D * D;
            pin += ((gapT < 0 ? 1.0 : how == half ? .12 : 0.0) - pin) * 300.0 / sr;
            // the loose things
            const double G = g0 * (1.0 + 11.0 * pin * p.shut * 1.6), rest = 1.6 * G / wr; double J = 0, Jn = 0, Js[3] = { 0, 0, 0 };
            if (shA > .001)
            {
                shk += kTau * p.rate / 2.0 * (p.bpm / 60.0) / 4.0 / sr; const double c = std::sin (shk), a0 = std::max (0.0, std::abs (c) - .35), F = a0 * a0 * 2.2 * shA;
                if (U() < F * 900.0 / sr * (.4 + p.amount)) { const double a = F * (.2 + U()) * .22; J += a; Js[tick % 3] += a; Jn += a * 1.6; }
                Jn += F * .010 * (L.h > .5 ? 1.8 : .5);
            }
            const double top = zl;
            for (int i = 0; i < K; ++i)
            {
                double zi = z[i], vi = v[i] - G * grav[i]; zi += vi; const double yi = yy * where[i], vyi = vy * where[i];
                if (zi < yi)
                {
                    const double r = vi - vyi;
                    if (r < 0) { const double j = -r / wr - rest * grav[i]; if (j > .003) { const double a = j * (U() < .5 ? -1.0 : 1.0); J += a; Js[i % 3] += a; Jn += j; } vi = vyi - L.e * r * (.7 + .6 * U()); }
                    zi = yi;
                }
                else if (zi > top && top > yi)
                {
                    if (vi > vl) { const double j = (vi - vl) / wr * .35; if (j > .004) { const double a = j * (U() < .5 ? -1.0 : 1.0); J += a; Js[i % 3] += a; Jn += j * .6; } vi = vl - .3 * (vi - vl); }
                    zi = top;
                }
                z[i] = zi; v[i] = vi;
            }
            if (K > 0) { J *= perK; Jn *= perK; Js[0] *= perK; Js[1] *= perK; Js[2] *= perK; }
            hE += Jn > hE ? (Jn - hE) * .5 : (Jn - hE) * (1.0 / (.0035 * sr)); if (hE < 1e-12) hE = 0;
            const double white = U() * 2.0 - 1.0, w1 = white * nz;
            s0 += nhi * (w1 - s0); s1 += nhi * (s0 - s1); s2 += nlo * (s1 - s2); const double hs = hE * L.h * 17.0 * p.noise * (.35 + .65 * p.amount), hiss = (s1 - s2) * hs;
            // what is struck (back: what rattles on the irons may not keep them ringing once they have died down)
            const double cas = B.casc * p.wash * env * env * white * .10 * cz, back = B.irons ? std::min (1.0, ienv * 50.0) : 1.0, inb = fs * .95 + (jl * .5 + J * .25) * back * kb * 30.0 * (U() * 2.0 - 1.0);
            if (p.bend > 0 && ! B.irons) { if ((tick & 15) == 0) { be *= std::exp (-16.0 / (sr * .028)); if (be > .0005 || bw) { b.bend (std::pow (2.0, p.bend / 12.0 * be)); bw = be > .0005; } } }
            else if (bw) { b.bend (1.0); bw = false; }
            double ylow = 0, hi = 0, hiS = 0, hiR = 0;
            for (int i = 0; i < nlow; ++i) { const double a = b.g[i] * inb * push[i] + b.c[i] * D * b.y1[i] - b.r2[i] * D2 * b.y2[i]; b.y2[i] = b.y1[i]; b.y1[i] = a; ylow += a; }
            for (int i = nlow; i < b.n; ++i) { const double a = b.g[i] * (inb * push[i] + cas) + b.c[i] * D * b.y1[i] - b.r2[i] * D2 * b.y2[i]; b.y2[i] = b.y1[i]; b.y1[i] = a; hi += a; hiS += a * pan[i]; hiR += a * pan[i + 7]; }
            double lo = 0, loS = 0, loR = 0;
            { const double x = jl * (p.under == skin || p.under == bone ? .5 : .16) * (lF > 3 ? 1.6 : 1.0) + fs * (B.casc > 0 ? .28 : 0.0) * (.3 + .7 * C) + cas * .6;
              for (int i = 0; i < l.n; ++i) { const double a = l.g[i] * x + l.c[i] * D * l.y1[i] - l.r2[i] * D2 * l.y2[i]; l.y2[i] = l.y1[i]; l.y1[i] = a; lo += a; loS += a * pan[i + 3]; loR += a * pan[i + 11]; } }
            double lk[3] = { 0, 0, 0 };
            for (int c = 0, i = 0; c < 3; ++c) for (int e = 0; e < on3; ++e, ++i) { const double a = o.g[i] * Js[c] * (.4 + 1.2 * U()) + o.c[i] * o.y1[i] - o.r2[i] * o.y2[i]; o.y2[i] = o.y1[i]; o.y1[i] = a; lk[c] += a; }
            double ir = 0;
            if (B.irons)
            {
                ienv = std::max (ienv * ironR * D, 0.0) + fs; if (ienv > 1.4) ienv = 1.4;
                static constexpr double R[7] = { 1, 1.342, 1.483, 1.823, 2.247, 2.734, 3.51 };
                for (int i = 0; i < 7; ++i)
                {
                    const double d = R[i] * wr / kTau * (1.0 + s17 * (i & 1 ? .22 : -.22)); double f = ph[i] + d; if (f >= 1.0) f -= std::floor (f); ph[i] = f;
                    auto bl = [d] (double t) { if (t < d) { t /= d; return t + t - t * t - 1.0; } if (t > 1.0 - d) { t = (t - 1.0) / d; return t * t + t + t + 1.0; } return 0.0; };
                    double g = f + .5; if (g >= 1.0) g -= 1.0; ir += (f < .5 ? 1.0 : -1.0) + bl (f) - bl (g);
                }
                s3 += kIron * (ir - s3); const double h1 = ir - s3; s4 += kIron * (h1 - s4); ir = (h1 - s4) * ienv * 1.9; ylow += std::sin (kTau * ph[0]) * ienv * .5;
            }
            Volts::Out vo;
            if (B.volt >= 0) { if ((tick & 15) == 0) voltBend = std::pow (2.0, p.bend / 12.0 * be); vo = volts.tick (D, voltBend, wide); jolt += std::min (.4, B.f * tnow * .5 / sr); if (jolt >= 1.0) jolt -= 1.0; ylow = std::sin (kTau * jolt) * volts.motion() * .5; }
            s16 += kWob * (w1 - s16); s17 += kWob * (s16 - s17); const double shimmer = .7 + s17 * 7.0; double lz = (lk[0] + lk[1] + lk[2]) * shimmer;
            if (B.wob > 0) { const double a = 1.0 - .55 * B.wob, m = B.wob * s17 * 13.0; hi *= a + m; lo *= a - m; hiS *= a - m; loS *= a + m; hiR *= a - m; loR *= a + m; }
            y = ylow * yn; const double ay = std::abs (y); env += (ay - env) * (ay > env ? kEnvUp : 1.0 / (.02 * sr)); if (env > 1.2) env = 1.2; else if (env < 1e-12) env = 0;
            const double lg = 2.5 * p.amount * p.noise * (p.under == bronze ? .55 : 1.0);
            double x = B.volt >= 0 ? (vo.low * (.3 + p.low) + vo.hi) * B.out + lo * .5 + lz * lg + hiss : (ylow * p.low * (B.irons ? .15 : p.under != skin ? .7 : 1.0) + hi) * B.out + ir * B.out + lo * B.out * .8 + lz * lg + hiss + fs * .8 * tipNow * tipNow / per48;
            // everything after this line is the sound's way out: high-pass, Smooth, Drive
            const double cut0 = shape[0].filter (x, hp, bp); // (x is high-passed in place; cut0 is what lies in the band where the ear is sorest)
            const double e1 = std::abs (cut0), e2 = std::abs (x); f1 += (e1 - f1) * (e1 > f1 ? kUp : kDown); f2 += (e2 - f2) * (e2 > f2 ? kUp : kDown);
            const double sm = p.smooth, cut = std::min (.85, sm * (.25 + std::max (0.0, f1 / (f2 + 1e-6) - .28) * 2.4)); x -= cut0 * cut; shape[0].lp += air * (x - shape[0].lp); x = shape[0].lp;
            Frame out; double u;
            { u = x * dr * 1.3; const double d = u - lx, a = std::abs (u), F = a - .6931471805599453 + std::log1p (std::exp (-2.0 * a)); x = std::abs (d) < 1e-5 ? std::tanh ((u + lx) * .5) : (F - lF2) / d; lx = u; lF2 = F; x *= dg / 1.3 * 1.25; }
            out.mid = x;
            if (wide > 0)
            {   // what spreads: the rattle and the high modes (the strike itself stays in the middle)
                const double gain = dr * dg * 1.25 / (1.0 + .8 * std::abs (u));
                auto rough = [this] (double* s) { const double n = (V() * 2.0 - 1.0) * nz; s[0] += nhi * (n - s[0]); s[1] += nhi * (s[0] - s[1]); s[2] += nlo * (s[1] - s[2]); return s[1] - s[2]; };
                double a = vo.side * .8 + (.7 * hiS + .7 * .8 * loS) * B.out + (lk[0] - lk[2]) * shimmer * lg * .8 + rough (n1) * hs * .7; const double c1 = shape[1].filter (a, hp, bp); a -= c1 * cut; shape[1].lp += air * (a - shape[1].lp); out.side = shape[1].lp * gain;
                if (wide > 1) { double r = vo.rear + (.9 * hiR + .7 * loR) * B.out + (lk[1] - .5 * lk[0]) * shimmer * lg + rough (n2) * hs; const double c2 = shape[2].filter (r, hp, bp); r -= c2 * cut; shape[2].lp += air * (r - shape[2].lp); out.rear = shape[2].lp * gain; }
            }
            if (ghost != 0.0) { out.mid += ghost; ghost *= ghostR; if (std::abs (ghost) < 1e-7) ghost = 0.0; }
            lastMid = out.mid; ++k; ++tick;
            if (! std::isfinite (out.mid + y + zl + out.side + out.rear)) { ++resets; still(); build(); return {}; }
            if (std::abs (out.mid) + std::abs (out.side) > 2.0e-6 || nQ > 0 || nP > 0 || ratOn || shA > .001 || std::abs (zl - zWas) > 1e-7) quiet = 0;
            else if (++quiet > (int) (sr * .4)) { const double zz = zl; still(); zl = zz; awake = false; }
            return out;
        }

        bool isAwake() const { return awake; }
        bool pending() const { return nQ > 0 || ratOn || shA > .001; }
        bool rolling() const { return ratOn; }
        int  pad() const { return how; }
        double lid() const { return std::max (0.0, gapT + std::clamp ((zl - gapT) * .1, -.12, .12)); }   // (as the window shows it)
        double lidTrue() const { return zl; }
        double height (int i) const { return z[i]; }
        double struck() const { return env; }
        double rattle() const { return hE; }
        double shaking() const { return shA > 0 ? std::sin (shk) : 0.0; }
        const Pars& pars() const { return p; }
        void startLid (double at) { zl = at; vl = 0; }              // (tests)
        void setWidth (int channelsApart) { wide = channelsApart; } // 0 middle only, 1 with the sides, 2 with what comes from behind

    private:
        static constexpr int kQ = 64, kThings = 18;
        struct Due { std::int64_t k; double v; int s; };
        struct Pulse { double i, T, v; };
        struct Shape
        {
            double a[4] {}, c[4] {}, lp = 0;
            inline double filter (double& x, const double* h, const double* q)
            {
                const double y = h[0] * x + h[1] * a[0] + h[2] * a[1] - h[3] * a[2] - h[4] * a[3]; a[1] = a[0]; a[0] = x; a[3] = a[2]; a[2] = y; x = y;
                const double b = q[0] * x + q[2] * c[1] - q[3] * c[2] - q[4] * c[3]; c[1] = c[0]; c[0] = x; c[3] = c[2]; c[2] = b; return b;
            }
        };

        double k48 (double c) const { return per48 == 1.0 ? c : 1.0 - std::pow (1.0 - c, per48); }   // a per-sample step of the 48 kHz model at this rate
        double target (int h) const { return h == shut ? -.5 - .9 * p.shut : h == half ? .05 + .12 * p.gap : h == foot ? -.9 : .25 + 1.9 * p.gap; }
        void note (int kind, double value, int stick) { if (nEv < 8) ev[nEv++] = { kind, value, stick }; }
        void add (double dt, double vel, int stick)
        {
            if (nQ >= kQ) return;
            if (p.vary > 0 && dt > 0) dt = std::max (.002, dt + p.vary * .012 * (V() - .5));
            q[nQ++] = { k + (std::int64_t) std::llround (dt * sr), vel, stick };
        }
        // one stick landing: a short push, shorter for a hard tip and a hard blow
        void land (double vel, int stick)
        {
            double tip = p.tip, spot = p.spot;
            if (p.vary > 0) { vel = std::min (1.0, vel * (1.0 + p.vary * .5 * (V() - .6))); tip = std::clamp (tip + p.vary * .4 * (V() - .5), 0.0, 1.0); spot = std::clamp (spot + p.vary * .5 * (V() - .5), 0.0, 1.0); }
            if (stickRim) { tip = std::min (1.0, tip + .3); spot = 1.0; vel *= 1.1; }
            tipNow = tip; const double T = std::max (3.0, sr * .0026 * std::pow (.02, tip) * std::pow (std::max (.1, vel), -.2)), v0 = vel * (.94 + .12 * U()); U();
            if (nP >= 6) { for (int j = 0; j + 1 < nP; ++j) pulse[j] = pulse[j + 1]; --nP; }
            pulse[nP++] = { 0, T, v0 };
            note (evLand, vel, stick); be = std::max (be, vel); spotNow = spot * (.94 + .12 * U()); pushes(); if (ub->volt >= 0) volts.strike (v0, tip, spot);
        }
        void pushes()
        {
            const double ctr = std::max (0.0, 1.0 - spotNow * 1.15), edg = .25 + spotNow;
            for (int i = 0; i < b.n; ++i) { const int e = b.edge[i]; push[i] = e < 0 ? (i < nlow ? ctr * .9 + .35 : edg * .9 + .1) : e ? ctr + .12 : edg * .95; }
        }
        void derived()
        {
            const auto& B = underDef (p.under); const auto& L = looseDef (p.loose); ub = &B; lb = &L;
            const double am = p.loose == none ? .6 : p.amount;   // (with nothing thrown in, one speck of grit is left)
            K = am > .01 ? std::max (1, (int) std::floor (L.k * (.35 + .65 * am) + .5)) : 0; perK = K > 0 ? 1.0 / std::sqrt ((double) K) : 0.0;
            dk = std::pow (10.0, -3.0 / (B.shut * std::pow (3.0, .5 - p.shut) * sr)); g0 = wr * wr * L.w * .009 * std::pow (6.0, 1.0 - am);
            dr = 1.0 + 7.0 * p.drive * p.drive; dg = 1.0 / std::pow (dr, .62); kb = p.under == skin ? .0016 : .0011;
            const double rg = std::pow (8.0, p.ring * 2.0 - 1.0); ironR = std::pow (10.0, -3.0 / (.5 * rg * sr)); air = k48 (1.0 - .45 * p.smooth * p.smooth);
        }
        void build()
        {
            const auto& B = underDef (p.under); const auto& L = looseDef (p.loose); dirty = false; const int now = p.under * 16 + p.loose; const bool same = now == key;
            const double tn = std::pow (2.0, p.tune / 12.0), rg = std::pow (8.0, p.ring * 2.0 - 1.0); wr = kTau * B.f * tn / sr; ghostR = std::exp (-1.0 / (.002 * sr));
            static const double apart[3] = { .905, 1.0, 1.113 };
            const bool sound = same || key < 0;
            if (! same && key >= 0) { ghost += lastMid; zl = std::max (zl, 0.0); env = ienv = 0; y = yo = 0; for (auto& s : shape) s = {}; lx = lF2 = 0; }   // something else is under the sticks: the old ring fades in 2 ms
            b.set (B.m, sr, tn, rg, sound); l.set (B.lid, sr, tn, rg, sound); o.set (L.m, sr, std::pow (tn, .35), 1.0, sound, apart, 3); on3 = (int) L.m.size(); key = now;
            nlow = 0; for (int i = 0; i < b.n; ++i) if (b.f[i] < 1500.0 * std::max (1.0, tn) || i < 3) nlow = i + 1;
            double s = 0; for (int i = 0; i < nlow; ++i) s += b.g[i] / std::sin (b.w[i]); yn = B.irons || B.volt >= 0 ? 1.0 : (p.under == skin ? 1.25 : p.under == bronze ? 3.0 : 1.8) / std::max (1e-6, s);
            auto F = [this] (double f, double qq, double& a, double& c) { const double w = kTau * std::min (f, sr * .45) / sr; a = std::sin (w) / 2.0 / qq; c = std::cos (w); };
            double a, c; F (B.hp * std::pow (tn, .6), .707, a, c); hp[0] = (1 + c) / 2 / (1 + a); hp[1] = -(1 + c) / (1 + a); hp[2] = hp[0]; hp[3] = -2 * c / (1 + a); hp[4] = (1 - a) / (1 + a);
            F (4100, .75, a, c); bp[0] = a / (1 + a); bp[1] = 0; bp[2] = -bp[0]; bp[3] = -2 * c / (1 + a); bp[4] = (1 - a) / (1 + a);
            nlo = 1.0 - std::exp (-kTau * L.lo / sr); nhi = 1.0 - std::exp (-kTau * std::min (L.hi, sr * .4) / sr);
            Rng r (4021u); for (auto& q2 : pan) q2 = 0; for (int i = 0; i < Bank::kMax + 12; ++i) pan[i] = (i & 1 ? -1.0 : 1.0) * (.45 + .55 * r());
            derived(); pushes(); tnow = tn; if (B.volt >= 0) { volts.set (B.volt, tn, rg); } else volts.clear();
        }
        void still()
        {
            b.clear(); l.clear(); o.clear(); volts.clear(); for (int i = 0; i < kThings; ++i) z[i] = v[i] = 0; for (auto& s : shape) s = {}; for (auto& q2 : ph) q2 = 0; for (int i = 0; i < 3; ++i) n1[i] = n2[i] = 0;
            y = yo = env = hE = 0; zl = std::max (0.0, gapT); vl = con = pin = 0; s0 = s1 = s2 = s3 = s4 = s16 = s17 = f1 = f2 = lx = lF2 = ienv = be = ghost = lastMid = 0; nP = nQ = 0; quiet = 0; bw = false;
        }

        double sr = 48000, per48 = 1, nz = 1, cz = 1, kEnvUp = .02, kWob = .022, kUp = .03, kDown = .002, kIron = .55; Pars p; Rng U { 7932u }, V { 104800u };
        const UnderDef* ub = &underDef (0); const LooseDef* lb = &looseDef (0); int key = -1; bool dirty = true, awake = false, hand = false, ratOn = false, stickRim = false, bw = false; int quiet = 0;
        std::int64_t k = 0, tick = 0; Due q[kQ] {}; int nQ = 0; Pulse pulse[6] {}; int nP = 0; double ratK = 0, ratV = 0; int ratI = 0, side = 0, how = open, roll = 0;
        double z[kThings] {}, v[kThings] {}, grav[kThings] {}, where[kThings] {}; int K = 0, on3 = 0, nlow = 0; double perK = 0;
        double zl = 1, vl = 0, gapT = 1, lF = 1, con = 0, pin = 0, y = 0, yo = 0, env = 0, hE = 0, shA = 0, shk = 0, ienv = 0, ph[7] {}, be = 0;
        double wr = .02, dk = 1, g0 = 0, dr = 1, dg = 1, kb = .0016, ironR = 1, air = 1, yn = 1, nlo = 0, nhi = 0, hp[5] {}, bp[5] {}, tipNow = .5, spotNow = .4;
        double s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s16 = 0, s17 = 0, f1 = 0, f2 = 0, lx = 0, lF2 = 0, n1[3] {}, n2[3] {}, ghost = 0, ghostR = 0, lastMid = 0; Shape shape[3];
        double push[Bank::kMax] {}, pan[Bank::kMax + 12] {}; Bank b, l, o; int wide = 1; Volts volts; double voltBend = 1, jolt = 0, tnow = 1;
    };

    // a small open-air tail: eight damped feedback lines, read with four sign patterns so that every speaker hears its own (the first is the preview's)
    struct Yard
    {
        struct Line { std::vector<double> b; int i = 0; double lp = 0, g = 0; };
        Line ln[8]; double in = 0, energy = 0, len = -1, rate = 48000, k1 = .5, k2 = .6;
        void prepare (double sr)
        {
            static const double L[8] = { .0113, .0167, .0211, .0263, .0319, .0397, .0451, .0523 };
            rate = sr; for (int i = 0; i < 8; ++i) ln[i].b.assign ((size_t) std::lround (L[i] * sr * 1.2), 0.0);
            k1 = 1.0 - std::pow (.5, 48000.0 / sr); k2 = 1.0 - std::pow (.4, 48000.0 / sr); len = -1; reset();
        }
        void reset() { for (auto& q : ln) { std::fill (q.b.begin(), q.b.end(), 0.0); q.i = 0; q.lp = 0; } in = energy = 0; }
        void setLength (double t60) { if (t60 == len) return; len = t60; for (auto& q : ln) q.g = std::pow (10.0, -3.0 * (double) q.b.size() / (t60 * rate)); }
        inline void process (double x, double* o4)
        {
            static constexpr double sg[4][8] = { { 1, 1, -1, -1, 1, 1, -1, -1 }, { 1, -1, -1, 1, 1, -1, -1, 1 }, { 1, -1, 1, -1, -1, 1, -1, 1 }, { -1, 1, 1, -1, 1, -1, -1, 1 } };
            in += (x - in) * k1; double o[8], sum = 0; for (int i = 0; i < 8; ++i) { o[i] = ln[i].b[(size_t) ln[i].i]; sum += o[i]; } sum *= .25;
            for (int i = 0; i < 8; ++i) { auto& q = ln[i]; q.lp += ((o[i] - sum) * q.g - q.lp) * k2; if (std::abs (q.lp) < 1e-18) q.lp = 0; q.b[(size_t) q.i] = in * (i & 1 ? -.4 : .4) + q.lp; if (++q.i >= (int) q.b.size()) q.i = 0; }
            for (int c = 0; c < 4; ++c) { double w = 0; for (int i = 0; i < 8; ++i) w += o[i] * sg[c][i]; o4[c] = w * .42; }
            energy = energy * .9999 + o4[0] * o4[0] * .0001;
        }
    };
}
