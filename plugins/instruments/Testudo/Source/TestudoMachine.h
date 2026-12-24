#pragma once

// Testudo's sound model (plain C++, no JUCE): five shields in a wall, struck by one to twelve hands that land together, as a crowd
// or in order. Palms clap, hide makes toms, bronze makes cymbals, and oak, iron and shell go further. A roof over the wall can fall
// shut and cut it all off.
//  - A clap is a short burst of filtered noise for every hand; the rest is a bank of ringing modes pushed by a short contact pulse.
//  - Bronze and iron also have bands of noise above their modes, fed from below, and a hard hit spreads upwards (Wash).
//  - The roof is a gate and a hand on the metal at once: under it nothing goes on ringing.
// Same model as the browser preview (reference/engine.js): tests/reference.sh compares the two.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace tst
{
    constexpr double kPi = 3.14159265358979323846, kTau = 2.0 * kPi;
    constexpr int kShields = 5, kTick = 16;                         // slow things are worked out every 16 samples
    enum Wall { palms = 0, hide, bronze, oak, iron, shell, kNumWalls };
    enum With { palm = 0, fist, stick, felt, blade, kNumWith };
    enum EventKind { evStruck = 0, evLand, evRoof };                // for the window

    struct Rng
    {
        std::uint32_t x = 1;
        explicit Rng (std::uint32_t s = 1) : x (s ? s : 1u) {}
        inline double operator()() { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x / 4294967296.0; }
    };

    struct One { int wall = palms, by = palm, hands = 5; double spread = .3, tune = 0, bend = .3, ring = .5; };   // what one shield holds
    struct Pars { One s[kShields]; double spot = .3, smooth = .4, drive = .15, shut = 0, yard = .15, yardT = .9, wide = .7, vary = 0; };

    // to the right a crowd: everyone lands inside this window. To the left in order: this far apart
    struct Spread { bool crowd; double ms; };
    inline Spread spreadOf (double s) { return s >= 0 ? Spread { true, 140.0 * std::pow (s, 1.5) } : Spread { false, 110.0 * std::pow (-s, 1.5) }; }
    // how long after a hit the roof falls by itself (0: never)
    inline double shutSec (double u) { return u < .02 ? 0.0 : 1.8 * std::pow (.045 / 1.8, (u - .02) / .98); }

    struct ByDef { double t, n, hi; };                              // contact time in ms, slap, how much of the top it wakes
    inline const ByDef& byDef (int i) { static const ByDef d[kNumWith] = { { 1.5, .55, .5 }, { 3.4, .16, .22 }, { .55, .32, .85 }, { 5.2, .03, .1 }, { .2, .22, 1.25 } }; return d[std::clamp (i, 0, kNumWith - 1)]; }

    // five sizes, small to large: the first mode in Hz and how long it rings in seconds
    struct SizeDef { double f[kShields], t[kShields]; };
    inline const SizeDef& sizeDef (int wall)
    {
        static const SizeDef d[kNumWalls] = { { { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 } }, { { 208, 164, 128, 98, 73 }, { .55, .7, .9, 1.15, 1.5 } }, { { 505, 392, 306, 236, 178 }, { .75, 1.25, 1.9, 2.7, 3.2 } },
                                              { { 840, 590, 420, 300, 212 }, { .09, .12, .16, .22, .3 } }, { { 640, 486, 372, 288, 224 }, { .22, .34, .5, .75, 1.1 } }, { { 345, 262, 198, 150, 112 }, { .2, .26, .34, .45, .6 } } };
        return d[std::clamp (wall, 0, kNumWalls - 1)];
    }

    struct Band3 { double b = 0, a1 = 0, a2 = 0; };                 // a band-pass that is fed the difference of its input two samples apart
    inline Band3 bandPass (double f, double q, double sr) { const double w = kTau * std::min (f, sr * .45) / sr, a = std::sin (w) / 2.0 / q; return { a / (1 + a), 2 * std::cos (w) / (1 + a), -(1 - a) / (1 + a) }; }
    struct Two { double a = 0, b = 0; };
    inline double run (const Band3& c, Two& z, double x) { const double y = c.b * x + c.a1 * z.a + c.a2 * z.b; z.b = z.a; z.a = y; return y; }

    // the clock, the roof and the rates every shield shares
    struct Shared { double sr = 48000, per48 = 1, nz = 1, damp = 1; std::int64_t k = 0; double k48 (double c) const { return per48 == 1.0 ? c : 1.0 - std::pow (1.0 - c, per48); } };

    struct Mode { double f, mid, edge, t, pan, sign; };

    class Shield
    {
    public:
        static constexpr int kMax = 404, kGrains = 30, kPulses = 15, kQueue = 96, kBands = 12;
        One p; double env = 0, lo = 0; bool idle = true, dirty = true;
        struct Due { std::int64_t k; double v; int h; };
        Due q[kQueue] {}; int nQ = 0;

        void init (int index) { i = index; seed (1); }
        void seed (std::uint32_t s) { U = Rng (s * 7919u + 13u + 977u * (std::uint32_t) i); }
        void rate (const Shared& e) { kUp = e.k48 (.02); kDown = e.k48 (.00025); }

        // the same numbers behind every hit: nothing it was doing with chance goes on
        void settle() { w1 = w2 = v1 = v2 = 0; }

        void set (const Shared& e, const One& o, double wide)
        {
            if (o.wall != p.wall || o.by != p.by || o.tune != p.tune || o.ring != p.ring || wide != width) dirty = true;
            const bool other = o.wall != p.wall; if (other) { ghostL += lastL; ghostR += lastR; nG = nP = 0; tail = sl = env = lo = y = 0; lastL = lastR = 0; }   // something else hangs here now: the old ring fades in 2 ms
            p = o; width = wide; if (other) build (e);
        }

        void build (const Shared& e)
        {
            dirty = false; const double sr = e.sr, tn = std::pow (2.0, p.tune / 12.0), rg = std::pow (8.0, p.ring * 2.0 - 1.0); Rng R ((std::uint32_t) (97 + 31 * i + 7 * p.wall));
            Mode m[kMax]; int n = 0; const auto& Z = sizeDef (p.wall); const double f0 = Z.f[i] * tn, t0 = Z.t[i] * rg, top = std::min (sr * .45, 19000.0);
            auto add = [&] (const Mode& q2) { if (q2.f < top && n < kMax) m[n++] = q2; };
            if (p.wall == hide || p.wall == oak || p.wall == shell)
            {   // ratio, level at the middle, level at the edge, how fast it dies beside the first
                static const double skin[16][4] = { { 1, 1, .45, 1 }, { 1.013, .5, .2, .7 }, { 1.594, .28, .8, .8 }, { 1.612, .12, .35, .6 }, { 2.136, .16, .6, .55 }, { 2.296, .42, .25, .5 }, { 2.653, .1, .5, .42 }, { 2.918, .12, .42, .38 }, { 3.156, .08, .36, .34 }, { 3.5, .16, .34, .3 }, { 3.6, .2, .16, .28 }, { 4.06, .06, .28, .25 }, { 4.6, .08, .24, .21 }, { 4.9, .1, .14, .2 }, { 5.55, .05, .18, .16 }, { 6.75, .04, .13, .13 } };
                static const double wood[7][4] = { { 1, 1, .6, 1 }, { 1.52, .5, .7, .8 }, { 2.41, .3, .7, .55 }, { 3.18, .28, .5, .42 }, { 4.62, .2, .45, .3 }, { 6.2, .12, .3, .22 }, { 8.4, .08, .2, .16 } };
                static const double tort[6][4] = { { 1, 1, .7, 1 }, { 2.72, .22, .5, .45 }, { 3.9, .16, .45, .3 }, { 6.3, .1, .4, .2 }, { 9.1, .06, .3, .15 }, { 13, .04, .2, .1 } };
                const auto* T = p.wall == hide ? skin : p.wall == oak ? wood : tort; const int N = p.wall == hide ? 16 : p.wall == oak ? 7 : 6;
                for (int k = 0; k < N; ++k) { const double* q2 = T[k]; add ({ f0 * q2[0], q2[1], q2[2], t0 * q2[3], (R() - .5) * .5 * std::min (1.0, q2[0] - 1.0), 1.0 }); }
            }
            else if (isPlate())
            {   // a plate: modes as even as a real one, pushed off their places so that no chord can be heard in them, and closer together than one ear can count
                const bool fe = p.wall == iron; const int N = fe ? 120 : 400; const double f1 = fe ? 9500.0 : 15500.0;
                for (int k = 0; k < N; ++k)
                {
                    const double u = (k + .1 + .8 * R()) / N, f = k ? f0 + (f1 - f0) * std::pow (u, fe ? 1.4 : 1.15) : f0, x = f / 1000.0, hp = k ? f / (f + 420.0) : .3, near = std::exp (-std::pow (std::log2 (f / (f0 * 2.6)) / 1.5, 2.0));
                    Mode q2; q2.f = f; q2.mid = hp * (.6 + .4 * R()) * (.5 + .7 * near); q2.edge = hp * (.6 + .4 * R()) * (.6 + .15 * near) * std::pow (x, .25); q2.t = t0 * std::pow (std::max (1.0, f / f0), fe ? -.45 : -.33) * (.8 + .4 * R());
                    q2.pan = (R() - .5) * 1.7; q2.sign = k && R() < .5 ? -1.0 : 1.0; add (q2);
                }
                if (! fe) for (const auto& b : { std::pair<double, double> { 2.9, .8 }, { 4.35, .7 }, { 6.1, .5 }, { 8.2, .35 } }) add ({ f0 * b.first, b.second, 0.0, t0 * .8, .1 * (R() - .5), 1.0 });
                std::sort (m, m + n, [] (const Mode& a, const Mode& b) { return a.f < b.f; });
            }
            if (wallNow != p.wall) for (int k = 0; k < kMax; ++k) ya[k] = yb[k] = 0; else for (int k = n; k < kMax; ++k) ya[k] = yb[k] = 0;
            wallNow = p.wall; nm = na = n; kb = 0; bw = false;
            for (int k = 0; k < n; ++k)
            {
                const auto& q2 = m[k]; if (q2.f < 1800.0 && q2.edge > 0) kb = k;
                f_[k] = q2.f; am[k] = q2.mid; ae[k] = q2.edge; w[k] = kTau * q2.f / sr; sg[k] = q2.sign; r[k] = std::pow (10.0, -3.0 / (q2.t * sr)); r2[k] = r[k] * r[k]; sn[k] = std::sin (w[k]); cr[k] = 2.0 * std::cos (w[k]) * r[k];
                const double a = (q2.pan * width + 1.0) * kPi / 4.0; gl[k] = std::cos (a) * 1.414; gr[k] = std::sin (a) * 1.414;
            }
            // above what single modes can carry, a plate is a cloud: bands of noise, each fed from below and each dying at its own speed
            nB = 0;
            if (isPlate())
                for (int k = 0; k < kBands; ++k)
                {
                    const bool fe = p.wall == iron; const double f = 1500.0 * std::pow (fe ? 8.0 : 11.0, k / (double) (kBands - 1)) * std::pow (tn, .4) * (1.0 + .035 * (2 - i)); if (f > sr * .43) break;
                    const double T = Z.t[i] * rg * std::pow (f / 700.0, -.5) * (fe ? .5 : .3); auto& b = B[nB++]; b = {};
                    b.f = f; b.k = std::pow (10.0, -6.0 / (T * sr / 16.0)); b.c = bandPass (f, 3.1, sr); b.up = 1.0 - std::exp (-16.0 / (sr * (fe ? .003 : .002 + .009 * k / kBands) / (.3 + byDef (p.by).hi))); b.t = std::pow (f / 4000.0, fe ? -.35 : -.18);
                }
            // the hands' own shape when they meet each other
            static const double cups[kShields] = { 1720, 1450, 1210, 1010, 830 }; cup = cups[i] * tn; tc = bandPass (cup * 1.05, 1.1, sr); tk = std::pow (10.0, -3.0 / ((.05 + .16 * rg) * sr));
            static const double slap[kNumWith][2] = { { 3400, .8 }, { 1500, .8 }, { 5200, .9 }, { 700, .8 }, { 7600, 1.2 } }; const auto* s = slap[std::clamp (p.by, 0, kNumWith - 1)]; sc = bandPass (s[0], s[1], sr); slk = std::exp (-1.0 / (sr * .0045));
            static const double ting[4] = { 2870, 4310, 6150, 8240 }, tl[4] = { .5, .8, .6, .4 };
            for (int k = 0; k < 4; ++k) { const double wt = kTau * ting[k] * (1.0 + .02 * i) / sr, rt = std::pow (10.0, -3.0 / ((.16 - .025 * k) * sr)); tb[k][0] = 2.0 * std::cos (wt) * rt; tb[k][1] = -rt * rt; tb[k][2] = std::sin (wt) * tl[k]; }
            static const double lev[kNumWalls] = { 1.05, .34, .16, .55, .16, .5 }, small2[kShields] = { 1.05, 1, .95, .85, .62 }, small4[kShields] = { 1.15, 1.05, .95, .85, .72 };
            const double L = lev[p.wall] * (p.wall == bronze ? small2[i] : p.wall == iron ? small4[i] : 1.0), a = (pan() * width * .62 + 1.0) * kPi / 4.0; pl = std::cos (a) * 1.414 * L; pr = std::sin (a) * 1.414 * L; ghR = std::exp (-1.0 / (.002 * sr));
        }

        // n hands: a crowd piles in behind the first one, hands in order come one by one and grow
        void strike (const Shared& e, double v, int n)
        {
            if (dirty) build (e);
            const auto s = spreadOf (p.spread); const double norm = std::pow ((double) n, -.42);
            for (int h = 0; h < n && nQ < kQueue; ++h)
            {
                double dt = 0, a;
                if (n > 1) dt = s.crowd ? (h ? s.ms * std::pow (U(), 1.5) : 0.0) : h * s.ms;
                if (n == 1) a = .96 + .08 * U(); else if (s.crowd) a = norm * (.6 + .75 * U()) * (h ? 1.0 : 1.1); else a = std::pow ((h + 1.0) / n, 1.1) * (.92 + .16 * U()) * .95;
                q[nQ++] = { e.k + (std::int64_t) std::floor (dt * e.sr / 1000.0 + .5), v * a, h };
            }
            many = n > 1; idle = false;
        }

        void land (const Shared& e, const Due& o, double spot)
        {
            const double S = e.sr, v = o.v, vh = std::pow (std::clamp (v, .05, 1.2), .5); const auto& b = byDef (p.by); const int W = p.wall;
            const double hp = many ? (U() * 2.0 - 1.0) * .75 : 0.0, pn = std::clamp ((pan() * .6 + hp * .6) * width, -1.0, 1.0), gL = std::cos ((pn + 1.0) * kPi / 4.0) * 1.414, gR = std::sin ((pn + 1.0) * kPi / 4.0) * 1.414;
            if (W == palms)
            {
                static const double hard[kNumWith] = { 1, .62, 1.5, .5, 1.9 }; const double f = cup * std::pow (2.0, (U() - .5) * .95) * (p.by == fist || p.by == felt ? .72 : p.by > 1 ? 1.35 : 1.0);
                if (nG > 28) { for (int k = 1; k < nG; ++k) G[k - 1] = G[k]; --nG; }
                auto& u = G[nG++]; u = {}; u.a = v; u.d = std::exp (-1.0 / (S * (.0032 + .0035 * U()) * (p.by == felt ? 1.8 : 1.0))); u.at = S * (p.by == felt ? .0016 : .00035); u.e = 1; u.c = bandPass (f, 1.3 + 1.4 * U(), S); u.d2 = bandPass (f * (2.15 + .5 * U()), 1.6, S);
                u.th = bandPass (330.0 + f * .18, 2.2, S); u.h = hard[std::clamp (p.by, 0, kNumWith - 1)]; u.gl = gL; u.gr = gR; tail = std::max (tail, v * .5); tg = .3 + .1 * U(); env = std::max (env, v); return;
            }
            const double T = std::max (2.0, S * .001 * b.t * std::pow (vh, -.5) * (W == hide ? 1.0 : isPlate() ? .22 : .8));
            if (nP >= kPulses) { for (int k = 1; k < nP; ++k) P[k - 1] = P[k]; --nP; }
            P[nP++] = { 0, T, v * (isPlate() ? .8 + .2 * vh : 1.0) }; sl = std::max (sl, v * b.n * (W == hide ? 2.6 : W == bronze ? .5 : 1.6)); be = std::max (be, v);
            const double sp = std::clamp (spot + (U() - .5) * (many ? .5 : .08), 0.0, 1.0); na = nm;
            for (int k = 0; k < nm; ++k) g[k] = sg[k] * sn[k] * (am[k] * (1.0 - sp) + ae[k] * sp) * (.88 + .24 * U());
            if (many) { sgl = gL; sgr = gR; } else sgl = sgr = 1.0;
            for (int j = 0; j < nB; ++j) { auto& c = B[j]; const double x = std::log2 (c.f / 1500.0) / 3.5, h = std::pow (b.hi * (.45 + .55 * vh), .4 + 2.1 * x); c.R += v * v * h * (.1 + 1.15 * sp) * c.t * c.t; }
        }

        // what changes slowly, once every kTick samples
        void control (const Shared& e)
        {
            const double S = e.sr; const int W = p.wall; D = e.damp; DD = D * D;
            if (p.bend > .01 && (W == hide || W == oak || W == shell))
            {
                be *= std::exp (-kTick / (S * (W == hide ? .045 : .03))); const double x = be > .001 ? be : 0.0;
                if (x > 0 || bw) { const double m = W == shell ? std::pow (2.0, -p.bend * x) : std::pow (2.0, p.bend * (W == oak ? .5 : 1.25) * x * x); for (int k = 0; k < nm; ++k) cr[k] = 2.0 * std::cos (std::min (3.0, w[k] * m)) * r[k]; bw = x > 0; }
            }
            else if (bw) { for (int k = 0; k < nm; ++k) cr[k] = 2.0 * std::cos (w[k]) * r[k]; bw = false; }
            if (nB > 0)
            {
                const double a2 = std::min (1.0, lo * lo) * (W == bronze ? .3 : .35) * (.12 + 1.5 * p.bend * p.bend) * e.per48;
                for (int j = 0; j < nB; ++j) { auto& b = B[j]; const double f = b.R * b.up; b.R -= f; b.E = (b.E + f + a2 * b.t * b.t * .02) * b.k * DD; b.d = (std::sqrt (b.E) - b.a) / kTick; }
                cloud = (W == bronze ? .7 : .8) * (.35 + 1.3 * p.bend) * e.nz; bloom = (W == bronze ? .008 : .014) * p.bend * p.bend * std::min (1.0, lo * lo) / e.nz;
            }
            else cloud = bloom = 0;
            pk = 0;
        }

        inline void process (const Shared& e, double& outL, double& outR)
        {
            const int W = p.wall; double f = 0, l = 0, rr = 0;
            for (int j = 0; j < nP; ++j) { auto& u = P[j]; if (u.i >= u.T) { for (int k = j; k + 1 < nP; ++k) P[k] = P[k + 1]; --nP; --j; continue; } f += std::sin (kPi * (u.i + .5) / u.T) * u.v * kPi / 2.0 / u.T; u.i += 1.0; }
            const double w0 = U() * 2.0 - 1.0, wn = w0 - w2, wd = wn * e.nz; w2 = w1; w1 = w0; double low = 0;
            if (nm > 0)
            {
                const double x = f + (W == iron && y > .12 ? w0 / e.nz * (y - .12) * .01 : 0.0); double* const n2 = y2; const double* const n1 = y1; const int split = std::min (na, kb + 1);
                if (x != 0.0) { for (int k = 0; k < split; ++k) n2[k] = g[k] * x + cr[k] * D * n1[k] - r2[k] * DD * n2[k]; } else for (int k = 0; k < split; ++k) n2[k] = cr[k] * D * n1[k] - r2[k] * DD * n2[k];
                const double xh = x + bloom * w0;
                if (xh != 0.0) { for (int k = split; k < na; ++k) n2[k] = g[k] * xh + cr[k] * D * n1[k] - r2[k] * DD * n2[k]; } else for (int k = split; k < na; ++k) n2[k] = cr[k] * D * n1[k] - r2[k] * DD * n2[k];
                double a[4] = { 0, 0, 0, 0 }, b[4] = { 0, 0, 0, 0 }; int k = 0; for (; k + 4 <= na; k += 4) for (int c = 0; c < 4; ++c) { a[c] += n2[k + c] * gl[k + c]; b[c] += n2[k + c] * gr[k + c]; }
                for (; k < na; ++k) { a[0] += n2[k] * gl[k]; b[0] += n2[k] * gr[k]; }
                l = a[0] + a[1] + a[2] + a[3]; rr = b[0] + b[1] + b[2] + b[3]; for (int c = 0; c < std::min (6, na); ++c) low += n2[c]; std::swap (y1, y2);
                y = low; const double al = std::abs (low); lo += (al - lo) * (al > lo ? kUp : kDown);
            }
            if (sl > .0002) { sl *= slk; const double s = run (sc, sz, wd * sl * 2.6); l += s * sgl; rr += s * sgr; }
            if (nB > 0)
            {
                const double v0 = U() * 2.0 - 1.0, vd = v0 - v2; v2 = v1; v1 = v0; double a = 0, b = 0;
                for (int j = 0; j < nB; ++j) { auto& q2 = B[j]; q2.a += q2.d; a += run (q2.c, q2.x, wn) * q2.a; b += run (q2.c, q2.y, vd) * q2.a; }
                const double ra = (W == iron ? .35 + std::min (2.2, std::max (0.0, low) * 5.0) : 1.0) * cloud; l += (a * .85 + b * .15) * ra; rr += (b * .85 + a * .15) * ra;
            }
            if (p.by == blade) for (int k = 0; k < 4; ++k) { const double s = tb[k][2] * f * .16 + tb[k][0] * tz4[k].a + tb[k][1] * tz4[k].b; tz4[k].b = tz4[k].a; tz4[k].a = s; l += s; rr += s; }
            if (W == palms)
            {
                for (int j = 0; j < nG; ++j)
                {
                    auto& u = G[j]; u.t += 1.0; if (u.t > u.at) u.e *= u.d; if (u.e < .0004) { for (int k = j; k + 1 < nG; ++k) G[k] = G[k + 1]; --nG; --j; continue; }
                    const double n0 = U() * 2.0 - 1.0, x = (n0 - u.n2) * e.nz * u.a * u.e * std::min (1.0, u.t / u.at); u.n2 = u.n1; u.n1 = n0;
                    const double s = run (u.c, u.z1, x) * 2.5 + run (u.d2, u.z2, x) * .9 * u.h + run (u.th, u.z3, x) * 1.1 + x * .035 * u.h; l += s * u.gl; rr += s * u.gr;
                }
                if (tail > .0002) { tail *= tk * D; const double v0 = U() * 2.0 - 1.0, vd = (v0 - v2) * e.nz, t = tail * tg * 6.0; v2 = v1; v1 = v0; l += run (tc, tz1, wd * t); rr += run (tc, tz2, vd * t); }
            }
            pk = std::max (pk, std::abs (l) + std::abs (rr)); lastL = l * pl; lastR = rr * pr;
            if (ghostL != 0.0 || ghostR != 0.0) { outL += ghostL; outR += ghostR; ghostL *= ghR; ghostR *= ghR; if (std::abs (ghostL) + std::abs (ghostR) < 1e-7) ghostL = ghostR = 0; }
            outL += lastL; outR += lastR;
        }

        void after (const Shared& e)
        {
            if (bloom < 1e-7 && nP == 0) while (na > 8 && std::abs (y1[na - 1]) + std::abs (y2[na - 1]) < 2e-7) { --na; y1[na] = y2[na] = 0; } else na = nm;
            env += (std::min (1.5, pk * .5) - env) * (pk * .5 > env ? .6 : 1.0 - std::exp (-kTick / (e.sr * .06)));
            if (pk < 2e-5 && nP == 0 && nQ == 0 && nG == 0 && tail < .0003 && ! (sl > .0002)) { bool quiet = true; for (int j = 0; j < nB; ++j) if (B[j].E + B[j].R >= 1e-10) quiet = false; if (quiet) sleep(); }
        }
        void sleep() { idle = true; env = lo = y = sl = tail = 0; for (int k = 0; k < kMax; ++k) ya[k] = yb[k] = 0; for (int j = 0; j < nB; ++j) { auto& b = B[j]; b.E = b.R = b.a = b.d = 0; b.x = {}; b.y = {}; } ghostL = ghostR = lastL = lastR = 0; na = nm; }
        void clear() { nQ = nP = nG = 0; be = 0; bw = false; settle(); sz = {}; tz1 = {}; tz2 = {}; for (auto& t : tz4) t = {}; sleep(); dirty = true; }
        bool isPlate() const { return p.wall == bronze || p.wall == iron; }
        double firstMode() const { return f_[0]; }
        int modes() const { return nm; }

    private:
        struct Grain { double t = 0, n1 = 0, n2 = 0, a = 0, d = 0, at = 1, e = 0, h = 1, gl = 1, gr = 1; Band3 c, d2, th; Two z1, z2, z3; };
        struct Pulse { double i, T, v; };
        struct Cloud { double f = 0, k = 0, E = 0, R = 0, a = 0, d = 0, up = 0, t = 1; Band3 c; Two x, y; };
        double pan() const { static const double p5[kShields] = { -.8, -.42, 0, .42, .8 }; return p5[i]; }

        int i = 0, nm = 0, na = 0, kb = 0, nG = 0, nP = 0, nB = 0, wallNow = -1; bool many = false, bw = false; Rng U { 7932u };
        Grain G[kGrains] {}; Pulse P[kPulses] {}; Cloud B[kBands] {}; Band3 tc, sc; Two tz1, tz2, sz, tz4[4] {}; double tb[4][3] {};
        double width = .7, cup = 1200, tk = 1, slk = 1, tail = 0, tg = .3, sl = 0, sgl = 1, sgr = 1, be = 0, w1 = 0, w2 = 0, v1 = 0, v2 = 0, y = 0, D = 1, DD = 1, cloud = 0, bloom = 0, pk = 0, pl = 1, pr = 1, kUp = .02, kDown = .00025, ghostL = 0, ghostR = 0, ghR = 0, lastL = 0, lastR = 0;
        alignas (32) double f_[kMax] {}, am[kMax] {}, ae[kMax] {}, w[kMax] {}, sg[kMax] {}, sn[kMax] {}, r[kMax] {}, r2[kMax] {}, cr[kMax] {}, g[kMax] {}, gl[kMax] {}, gr[kMax] {}, ya[kMax] {}, yb[kMax] {};
        double *y1 = ya, *y2 = yb;
    };

    struct Frame { double l = 0, r = 0, back[4] = { 0, 0, 0, 0 }; };     // back: what comes from behind and from the sides, for a surround track

    class Machine
    {
    public:
        struct Ev { int kind; double value; int shield, hand; };
        Ev ev[24] {}; int nEv = 0, resets = 0;                      // what happened during the last process() (the caller clears nEv)

        Machine() { for (int i = 0; i < kShields; ++i) s[i].init (i); }
        Machine (const Machine&) = delete;

        void prepare (double sampleRate)
        {
            e.sr = sampleRate > 1000.0 ? sampleRate : 48000.0; e.per48 = 48000.0 / e.sr; e.nz = std::sqrt (e.sr / 48000.0);
            static const double L[8] = { .0109, .0163, .0207, .0259, .0311, .0379, .0437, .0509 }, A[4] = { .0041, .0067, .0046, .0073 };
            for (int i = 0; i < 8; ++i) line[i].b.assign ((size_t) std::lround (L[i] * e.sr), 0.0);
            for (int i = 0; i < 4; ++i) ap[i].b.assign ((size_t) std::lround (A[i] * e.sr), 0.0);
            kE1 = e.k48 (.03); kE2 = e.k48 (.002); kLp = e.k48 (.62); kWet = e.k48 (.0002); bp = bandPass (4100, .75, e.sr); for (auto& q : s) q.rate (e); reset();
        }
        void reset()
        {
            p = Pars(); e.k = 0; e.damp = 1; roof = 1; held = -1; open = true; shutAt = kNever; tick = 0; quiet = 0; awake = false; g0 = g1 = 1; seed (1); V = Rng (71u);
            for (int i = 0; i < kShields; ++i) { s[i].set (e, p.s[i], p.wide); s[i].clear(); s[i].build (e); } still();
        }
        void seed (std::uint32_t n) { for (auto& q : s) q.seed (n); }
        void reseed (int shield, std::uint32_t n) { s[std::clamp (shield, 0, kShields - 1)].seed (n); V = Rng (n * 104729u + 71u); }
        void settle (int shield) { s[std::clamp (shield, 0, kShields - 1)].settle(); }

        void setPars (const Pars& q) { p = q; for (int i = 0; i < kShields; ++i) s[i].set (e, p.s[i], p.wide); }

        // one shield struck: by its hands, or by one hand only
        void strike (int i, double v, bool single = false)
        {
            i = std::clamp (i, 0, kShields - 1); spotNow[i] = p.spot; if (p.vary > 0) { v = std::min (1.0, v * (1.0 + p.vary * .5 * (V() - .6))); spotNow[i] = std::clamp (p.spot + p.vary * .5 * (V() - .5), 0.0, 1.0); }
            const int n = single ? 1 : std::clamp (p.s[i].hands, 1, 12); note (evStruck, v, i, n); s[i].strike (e, v, n); wake();
            if (held < 0) { open = true; const double t = shutSec (p.shut); shutAt = t > 0 ? e.k + (std::int64_t) std::llround (t * e.sr) : kNever; }
        }
        void drop (double after = 0) { shutAt = e.k + (std::int64_t) std::llround (after * e.sr); wake(); }       // the roof falls
        void hold (double v) { held = std::clamp (v, 0.0, 1.0); wake(); }                                          // the roof in the hand: 1 open, 0 shut
        void letGo() { if (held >= 0) { held = -1; open = true; shutAt = kNever; wake(); } }

        inline Frame process()
        {
            Frame o; if (! awake) return o;
            for (int i = 0; i < kShields; ++i)
            {
                auto& q = s[i];
                for (int j = 0; j < q.nQ; ++j) if (q.q[j].k <= e.k) { const auto d = q.q[j]; for (int k = j; k + 1 < q.nQ; ++k) q.q[k] = q.q[k + 1]; --q.nQ; --j; note (evLand, d.v, i, d.h); q.land (e, d, spotNow[i]); }
            }
            if (tick == 0)
            {
                if (held < 0 && e.k >= shutAt) { if (open && roof > .5) note (evRoof, 1.0, 0, 0); open = false; shutAt = kNever; }
                const double to = held >= 0 ? held : open ? 1.0 : 0.0, r0 = roof; roof += (to - r0) * (1.0 - std::exp (-kTick / (e.sr * (to > r0 ? .0009 : .0085)))); if (std::abs (to - roof) < 1e-5) roof = to;
                g0 = gate (r0); g1 = gate (roof); e.damp = roof < .5 ? std::pow (10.0, -3.0 / (.09 * e.sr)) : 1.0; const double dead = roof < .2 ? .55 : 1.0;
                for (auto& d : line) d.g = std::pow (10.0, -3.0 * (double) d.b.size() / (p.yardT * e.sr)) * dead;
                dr = 1.0 + 7.0 * p.drive * p.drive; dg = 1.0 / std::pow (dr, .62); kAir = 1.0 - .5 * p.smooth * p.smooth; if (e.per48 != 1.0) kAir = e.k48 (kAir);
                for (auto& q : s) if (q.dirty) { q.build (e); break; }                                            // (one a time: turning a dial stays cheap)
                for (auto& q : s) if (! q.idle) q.control (e);
            }
            double x[2] = { 0, 0 };
            for (auto& q : s) if (! q.idle) q.process (e, x[0], x[1]);
            // Smooth: listens to the band where the ear is sorest and turns down what sticks out of it
            double b[2]; for (int c = 0; c < 2; ++c) { b[c] = bp.b * (x[c] - xz[c].b) + bp.a1 * bz[c].a + bp.a2 * bz[c].b; xz[c].b = xz[c].a; xz[c].a = x[c]; bz[c].b = bz[c].a; bz[c].a = b[c]; }
            const double e1 = std::max (std::abs (b[0]), std::abs (b[1])), e2 = std::max (std::abs (x[0]), std::abs (x[1])); f1 += (e1 - f1) * (e1 > f1 ? kE1 : kE2); f2 += (e2 - f2) * (e2 > f2 ? kE1 : kE2);
            const double cut = std::min (.85, p.smooth * (.2 + std::max (0.0, f1 / (f2 + 1e-6) - .28) * 1.6));
            for (int c = 0; c < 2; ++c)
            {
                lp[c] += kAir * (x[c] - b[c] * cut - lp[c]); const double u = lp[c] * dr * 1.2, d = u - lx[c], a = std::abs (u), F = a - .6931471805599453 + std::log1p (std::exp (-2.0 * a));
                x[c] = (std::abs (d) < 1e-5 ? std::tanh ((u + lx[c]) * .5) : (F - lF[c]) / d) * dg; lx[c] = u; lF[c] = F;
            }
            const double gt = g0 + (g1 - g0) * tick / kTick; o.l = x[0]; o.r = x[1];
            if (p.yard > 0 || wet > 1e-9) yard (x[0], x[1], o); else wet = 0;
            o.l *= gt; o.r *= gt; for (auto& q : o.back) q *= gt;
            const double level = std::abs (o.l) + std::abs (o.r); ++e.k;
            if (++tick == kTick)
            {
                tick = 0; for (auto& q : s) if (! q.idle) q.after (e);
                if (! std::isfinite (level + wet)) { ++resets; for (auto& q : s) { q.clear(); q.build (e); } still(); return {}; }
                bool busy = shutAt != kNever || (held >= 0 ? held : open ? 1.0 : 0.0) != roof; for (auto& q : s) busy = busy || ! q.idle || q.dirty;
                if (busy || level > 2e-6 || wet > 1e-11) quiet = 0; else if (++quiet > (int) (e.sr * .2) / kTick) { still(); awake = false; }
            }
            return o;
        }

        bool isAwake() const { return awake; }
        bool pending() const { for (const auto& q : s) if (q.nQ > 0) return true; return false; }
        double roofNow() const { return roof; }
        bool roofHeld() const { return held >= 0; }
        double wetNow() const { return std::sqrt (std::max (0.0, wet)); }
        double envOf (int i) const { return s[i].env; }
        const Shield& shieldAt (int i) const { return s[i]; }
        const Pars& pars() const { return p; }
        void setSurround (bool on) { surround = on; }

    private:
        static constexpr std::int64_t kNever = INT64_MAX / 4;
        struct Line { std::vector<double> b; size_t i = 0; double lp = 0, g = 0; };
        static double gate (double r) { return r <= .02 ? 0.0 : r * r * (3.0 - 2.0 * r); }
        void note (int kind, double v, int i, int h) { if (nEv < 24) ev[nEv++] = { kind, v, i, h }; }
        void wake() { awake = true; quiet = 0; }
        void still() { for (auto& q : line) { std::fill (q.b.begin(), q.b.end(), 0.0); q.i = 0; q.lp = 0; } for (auto& q : ap) { std::fill (q.b.begin(), q.b.end(), 0.0); q.i = 0; } wet = f1 = f2 = 0; for (int c = 0; c < 2; ++c) { xz[c] = {}; bz[c] = {}; lp[c] = lx[c] = lF[c] = 0; } }

        // the yard under the roof: two short scatterers a side, then eight crossed delays
        inline void yard (double l, double r, Frame& o)
        {
            auto pass = [] (Line& d, double x) { const double v = d.b[d.i], w = x + .62 * v; d.b[d.i] = w; if (++d.i == d.b.size()) d.i = 0; return v - .62 * w; };
            l = pass (ap[1], pass (ap[0], l)); r = pass (ap[3], pass (ap[2], r)); double y[8], sum = 0; for (int n = 0; n < 8; ++n) sum += y[n] = line[n].b[line[n].i]; sum *= .25; double a = 0, b = 0;
            for (int n = 0; n < 8; ++n) { auto& q = line[n]; q.lp += ((y[n] - sum) * q.g - q.lp) * kLp; q.b[q.i] = (n & 1 ? r : l) * (n & 2 ? -.4 : .4) + q.lp; if (++q.i == q.b.size()) q.i = 0; if (n & 1) a += y[n] * (n & 2 ? -1 : 1); else b += y[n] * (n & 4 ? -1 : 1); }
            wet += (a * a + b * b - wet) * kWet; const double g = .75 * p.yard; o.l += a * g; o.r += b * g;
            if (surround)
            {   // from behind: the yard read with other signs, and a little of the hands scattered by the walls
                const double c = y[0] - y[3] + y[4] - y[7], d = y[1] - y[2] + y[5] - y[6], q = y[0] + y[3] - y[5] - y[6], h = y[1] + y[2] - y[4] - y[7]; o.back[0] = c * g + l * .22; o.back[1] = d * g + r * .22; o.back[2] = q * g - l * .16; o.back[3] = h * g - r * .16;
            }
        }

        Shared e; Pars p; Shield s[kShields]; Rng V { 71u }; double spotNow[kShields] { .3, .3, .3, .3, .3 };
        double roof = 1, held = -1, g0 = 1, g1 = 1, dr = 1, dg = 1, kAir = 1, f1 = 0, f2 = 0, lp[2] {}, lx[2] {}, lF[2] {}, wet = 0, kE1 = .03, kE2 = .002, kLp = .62, kWet = .0002;
        std::int64_t shutAt = kNever; bool open = true, awake = false, surround = false; int tick = 0, quiet = 0; Band3 bp; Two xz[2] {}, bz[2] {}; Line line[8], ap[4];
    };
}
