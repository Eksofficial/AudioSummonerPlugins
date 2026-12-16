#pragma once

// Forged's four physical models, one voice per layer hit:
//  - Strike: a striker (mass, speed, hardness) meets a body made of dozens of resonances. The contact is a Hunt-Crossley
//    nonlinear spring solved every sample, so harder and faster hits are shorter and brighter by themselves. Loose parts
//    rattle against the body through a gap, the striker can fall back and strike again, and brittle bodies crack and throw
//    fragments that bounce with a restitution of their own.
//  - Swing: aeroacoustics. Every part along the object sheds vortices (Aeolian tone, Strouhal number from the Reynolds
//    number) with a turbulent wake behind it; loudness follows the cube of the speed. The path sets each part's speed,
//    the sound reaches the ear through a moving delay line (Doppler) with air absorption, and the turbulence shakes the
//    object itself (blade ring, chain links striking each other, cloth snapping).
//  - Brass: lip-reed waveguide players (lip resonator, Bernoulli flow, bore delay with bell losses), the wave steepening
//    inside the bore at loud playing (the brassy blare), growl, a section spread over octaves and a fifth.
//  - Rise: a bowed metal plate (banded waveguides with a friction curve), a rotor spinning up or down inside a resonant
//    casing, or air drawn through a pipe.
// Each voice has four emitters: main, wide left, wide right and sub (the sub goes to the LFE in 5.1 and 7.1).

#include <cmath>
#include <new>
#include "ForgedBank.h"

namespace fgd
{
    // Bessel function of the first kind, integer order, for the membrane's mode shapes. The power series, which is
    // exact enough for the arguments used here (x up to about 8); std::cyl_bessel_j is missing from Apple's libc++.
    inline double besselJ (double order, double x)
    {
        const int m = (int) (order + 0.5);
        const double h = 0.5 * x, h2 = h * h;
        double term = 1.0;
        for (int i = 1; i <= m; ++i) term *= h / (double) i;      // (x/2)^m / m!
        double sum = term;
        for (int k = 1; k < 60; ++k)
        {
            term *= -h2 / ((double) k * (double) (k + m));
            sum += term;
            if (std::fabs (term) < 1.0e-17 * (1.0 + std::fabs (sum))) break;
        }
        return sum;
    }

    struct Hit   // one layer, as triggered (knobs already jittered by the pad's variation)
    {
        int type = 0, mode = 0, move = 0, pad = -1;
        double p[kMaxKnobs] {};
        double vel = 0.85, lvl = 0.8, dly = 0.0, pitch = 0.0, az = 0.0, spread = 0.1, send = 0.25, grit = 1.0;
    };

    // a small re-strikable object: a debris fragment, a chain link, a crack in the material (three modes)
    struct Grain
    {
        bool live = false;
        double cr[3] {}, ci[3] {}, u[3] {}, v[3] {}, w[3] {};
        double side = 0.0, amp = 0.0, e = 0.0;
        long next = 0, interval = 0; int left = 0;
        void set (double sr, double f, double ratio2, double ratio3, double t60, double sd)
        {
            const double fr[3] = { f, f * ratio2, f * ratio3 };
            for (int k = 0; k < 3; ++k)
            {
                const double ff = std::min (fr[k], sr * 0.45), om = kTau * ff / sr, r = std::exp (-6.9078 / (std::max (0.003, t60 / (1.0 + k * 0.6)) * sr));
                cr[k] = r * std::cos (om); ci[k] = r * std::sin (om); u[k] = v[k] = 0.0; w[k] = k == 0 ? 1.0 : (k == 1 ? 0.7 : 0.45);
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
        bool quiet() const { return std::abs (u[0]) + std::abs (v[0]) + std::abs (u[1]) + std::abs (u[2]) < 1e-5; }
    };

    template <int N>
    struct GrainPool
    {
        Grain g[N];
        void clear() { for (auto& x : g) x.live = false; }
        Grain* get() { for (auto& x : g) if (! x.live) return &x; return nullptr; }
        // returns left and right
        long minGap = 30;   // re-strikes closer than this (0.6 ms) stop the bouncing
        void setRate (double sr) { minGap = std::max (2L, (long) std::lround (0.000625 * sr)); }
        inline void tick (long t, double& L, double& R)
        {
            L = R = 0.0;
            for (auto& x : g)
            {
                if (! x.live) continue;
                if (x.left > 0 && t >= x.next)
                {
                    x.strike (x.amp); x.amp *= x.e; --x.left;
                    x.interval = (long) (x.interval * x.e); x.next = t + std::max (1L, x.interval);
                    if (x.interval < minGap) x.left = 0;
                }
                const double o = x.tick();
                L += o * (0.5 - 0.5 * x.side); R += o * (0.5 + 0.5 * x.side);
                if (x.left == 0 && (t & 255) == 0 && x.quiet()) x.live = false;
            }
        }
    };

    // ======================================================================================================
    // STRIKE
    // ======================================================================================================
    struct Material
    {
        int shape; double fref, eta0, eta1, mass; int modes; double brittle, rest, soft, rough, radFc, outG, fragF, fragT60, fragE;
    };
    enum Shape { shPlate, shShell, shBeam, shSlab, shBody, shPane, shMembrane };
    inline const Material& material (int m)
    {
        static const Material M[7] = {
            //  shape       fref  eta0    eta1   mass modes brittle rest soft rough radFc outG fragF fragT60 fragE
            { shPlate,     260, 3.0e-4, 4.0e-4, 3.0, 40, 0.05, 0.85, 1.0, 0.05, 2500, 1.0, 2600, 0.45, 0.55 },   // Steel
            { shShell,     330, 2.5e-3, 1.0e-3, 2.5, 34, 0.30, 0.70, 1.1, 0.25, 2200, 1.0, 2200, 0.25, 0.50 },   // Armor
            { shBeam,      200, 1.2e-2, 4.0e-3, 4.0, 28, 0.50, 0.50, 1.6, 0.15, 1800, 1.0, 1300, 0.05, 0.40 },   // Wood
            { shSlab,      150, 6.0e-3, 1.2e-2, 40., 30, 0.80, 0.45, 1.0, 0.50, 1500, 1.0, 1900, 0.06, 0.35 },   // Stone
            { shBody,       75, 1.8e-1, 5.0e-2, 25., 10, 0.30, 0.20, 6.0, 0.10,  600, 2.2, 1000, 0.03, 0.20 },   // Body (bone cracks)
            { shPane,      700, 1.0e-3, 8.0e-4, 1.5, 36, 1.00, 0.70, 1.0, 0.02, 3000, 1.0, 3800, 0.60, 0.45 },   // Glass
            { shMembrane,   62, 2.0e-2, 2.0e-2, 0.3, 24, 0.00, 0.40, 2.0, 0.00,  300, 1.0, 1500, 0.10, 0.30 },   // Drum
        };
        return M[clampv (m, 0, 6)];
    }

    struct ModeSpec { double ratio, shape, obs; int m; };

    inline int buildModes (int shape, Rng& rng, int want, ModeSpec* out)
    {
        int n = 0;
        auto sortTrim = [&] (ModeSpec* a, int cnt)
        {
            std::sort (a, a + cnt, [] (const ModeSpec& x, const ModeSpec& y) { return x.ratio < y.ratio; });
            const double r0 = a[0].ratio;
            for (int i = 0; i < cnt; ++i) a[i].ratio /= r0;
            return std::min (cnt, want);
        };
        ModeSpec tmp[160];
        if (shape == shPlate || shape == shShell || shape == shSlab || shape == shPane)
        {
            const double asp = shape == shPane ? rng.range (1.2, 1.8) : rng.range (1.05, 1.6);
            const double x0 = rng.range (0.12, 0.45), y0 = rng.range (0.12, 0.45), xo = rng.range (0.2, 0.8), yo = rng.range (0.2, 0.8);
            for (int m = 1; m <= 12; ++m)
                for (int k = 1; k <= 12; ++k)
                {
                    if (n >= 144) break;
                    const double r = m * m + (k / asp) * (k / asp);
                    tmp[n++] = { r * (1.0 + 0.012 * rng.sym()), std::sin (m * kPi * x0) * std::sin (k * kPi * y0), std::sin (m * kPi * xo) * std::sin (k * kPi * yo), m };
                }
            n = sortTrim (tmp, n);
            if (shape == shShell)   // curvature lifts the low modes toward the ring frequency: a clang, not a wobble
            {
                const double R = rng.range (1.8, 2.6);
                for (int i = 0; i < n; ++i) tmp[i].ratio = std::sqrt (tmp[i].ratio * tmp[i].ratio + R * R / (1.0 + 0.25 * i));
            }
            if (shape == shSlab)    // a thick slab: shear stiffens it less at high frequencies (Mindlin)
                for (int i = 0; i < n; ++i) tmp[i].ratio = tmp[i].ratio / std::sqrt (1.0 + tmp[i].ratio / 14.0);
        }
        else if (shape == shBeam)
        {
            static const double beta[] = { 4.730, 7.853, 10.996, 14.137, 17.279, 20.420, 23.562, 26.704, 29.845, 32.987, 36.128, 39.270 };
            const double u0 = rng.range (0.1, 0.4), uo = rng.range (0.3, 0.9), tors = rng.range (1.5, 2.4), lat = rng.range (2.8, 4.5);
            for (int i = 0; i < 12; ++i)
            {
                const double r = (beta[i] / 4.730) * (beta[i] / 4.730);
                tmp[n++] = { r, std::cos (beta[i] * u0) + 0.3, std::cos (beta[i] * uo + 0.4), 0 };
                tmp[n++] = { r * lat * (1.0 + 0.02 * rng.sym()), 0.5 * std::sin (beta[i] * u0 + 1.0), 0.6 * std::sin (beta[i] * uo), 1 };
            }
            for (int i = 1; i <= 12; ++i) tmp[n++] = { tors * i * (1.0 + 0.01 * rng.sym()), 0.4 * std::cos (i * kPi * u0), 0.5 * std::cos (i * kPi * uo + 0.3), 2 };
            n = sortTrim (tmp, n);
        }
        else if (shape == shBody)
        {
            static const double r[] = { 1.0, 1.62, 2.3, 2.95, 3.7, 4.6, 5.8, 7.1, 8.9, 11.0 };
            for (int i = 0; i < 10; ++i) tmp[n++] = { r[i] * (1.0 + 0.08 * rng.sym()), 1.0 / (1.0 + 0.2 * i), rng.sym() > 0 ? 1.0 : -0.8, 0 };
            n = sortTrim (tmp, n);
        }
        else   // membrane: Bessel zeros j_mn / j_01, mode shapes J_m (j_mn r) at the strike radius
        {
            struct B { double j; int m; };
            static const B tb[] = { { 2.4048, 0 }, { 3.8317, 1 }, { 5.1356, 2 }, { 5.5201, 0 }, { 6.3802, 3 }, { 7.0156, 1 }, { 7.5883, 4 }, { 8.4172, 2 },
                                    { 8.6537, 0 }, { 8.7715, 5 }, { 9.7610, 3 }, { 9.9361, 6 }, { 10.1735, 1 }, { 11.0647, 4 }, { 11.0864, 7 }, { 11.6198, 2 },
                                    { 11.7915, 0 }, { 12.2251, 8 }, { 12.3386, 5 }, { 13.0152, 3 }, { 13.3237, 1 }, { 13.3543, 9 }, { 13.5893, 6 }, { 14.3725, 4 } };
            const double r0 = rng.range (0.18, 0.5), ro = rng.range (0.0, 0.3);
            for (const auto& x : tb)
            {
                const double sh = besselJ ((double) x.m, x.j * r0);
                const double ob = (x.m == 0 ? 1.0 : 0.3 / x.m) * besselJ ((double) x.m, x.j * ro) + (x.m == 0 ? 0.0 : 0.15);
                // air loading pulls the low modes together (timpani and taiko are nearer harmonic than an ideal membrane)
                tmp[n++] = { std::pow (x.j / 2.4048, 0.9), sh, ob, x.m };
            }
            n = sortTrim (tmp, n);
        }
        for (int i = 0; i < n; ++i) out[i] = tmp[i];
        return n;
    }

    struct Strike
    {
        static constexpr int kBody = 40, kStk = 8, kRat = 10;
        Modes<kBody> body; Modes<kStk> stk; Modes<kRat> rat;
        GrainPool<48> grains;
        const Material* M = nullptr;
        double sr = 48000.0, dt = 1.0 / 48000.0;
        // striker
        double m = 1, k = 1e7, lam = 0, xs = 0, vs = 0, dprev = 0, gEff = 0, e = 0.7, v0 = 3, rough = 0;
        bool contact = false; int contacts = 0; double Fpk = 0, Fprev = 0; bool broke = false, peakSeen = false;
        // rattle (a loose part on a spring, striking the body through a gap)
        bool rattleOn = false; double rm = 0.01, rk = 1e5, rx = 0, rv = 0, rw2 = 0, rz = 0, gapFrac = 0.5, xpk = 0, rprev = 0;
        // drum tension glide
        bool drum = false; double glide = 0, E0 = 0;
        // fracture
        double crushAmt = 0, crack = 0, crackEnv = 0; SVF crackF; double crackleRate = 0, crackleDecay = 0;
        double norm = 1, stkMix = 0.5; Biq subLP; double grit = 0;
        // bounce: each rebound leaves with at least this share of the speed it came in with; the striker gone for good stops the solve
        double kick = 0.0, vIn = 0.0; long leftAt = -1;
        // punch: the low thump of the blow, a damped sine falling in pitch, started at the first force peak
        double punch = 0.0, thF0 = 100, thF1 = 60, thPh = 0, thA = 0, thE = 0, thD = 0.999, thGlide = 0.99, thFr = 0, outPk = 0; bool thOn = false;
        double crackK = 0.9985;
        long t = 0;

        void init (const Hit& h, double rate, Rng& rng, Noise& nz, double& lenSec)
        {
            sr = rate; dt = 1.0 / sr; t = 0;
            M = &material (h.mode);
            const double force = h.p[0], size = h.p[1], hard = h.p[2], weight = h.p[3], ring = h.p[4], bounce = h.p[5], rattle = h.p[6], crush = h.p[7];
            punch = h.p[8]; grit = h.p[9] * h.grit;
            grains.setRate (sr);
            drum = M->shape == shMembrane;
            const double pm = std::pow (2.0, h.pitch / 12.0);
            const double f1 = M->fref * std::pow (2.0, (0.5 - size) * 4.0) * pm;
            const double Mb = M->mass * std::pow (4.0, (size - 0.5) * 2.0);
            const double ringK = std::pow (2.0, (0.5 - ring) * 5.0);

            // the body
            ModeSpec ms[64]; const int nm = buildModes (M->shape, rng, M->modes, ms);
            body.clear(); rat.clear(); stk.clear();
            double maxT = 0.0;
            for (int i = 0; i < nm; ++i)
            {
                const double f = f1 * ms[i].ratio;
                const double eta = (M->eta0 + M->eta1 * f / 1000.0) * ringK * (drum && i == 0 ? 1.0 : 1.0);
                double t60 = clampv (6.9078 / (kPi * f * eta), 0.004, 25.0);
                if (M->shape == shSlab && f > 3000.0) t60 *= 3000.0 / f;   // grain boundaries eat the highs
                const double sigma = std::pow (std::min (1.0, f / M->radFc), 0.7);   // radiation efficiency
                const double modal = Mb * 0.25;
                if (body.add (sr, f, t60, modal, ms[i].shape, ms[i].obs * sigma * (kTau * f)))
                    maxT = std::max (maxT, t60 * std::min (1.0, std::abs (ms[i].shape) + 0.2));
            }
            lenSec = clampv (maxT * 0.6, 0.25, 6.0);

            // the striker
            m = 0.04 * std::pow (750.0, weight);
            v0 = (0.4 + 9.6 * std::pow (force, 1.4)) * (0.35 + 0.65 * h.vel);
            const double Tc = std::max (std::max (1.15e-4, 4.0 / sr), 6.0e-3 * std::pow (1.0 / 60.0, hard) * M->soft);   // a floor in time, not samples
            const double vr = 3.0, dmax = Tc * vr / 2.94;
            k = 5.0 * m * vr * vr / (4.0 * std::pow (dmax, 2.5));
            e = clampv (M->rest * (0.55 + 0.45 * hard), 0.05, 0.95);
            rough = M->rough;
            xs = -v0 * dt * 1.5; vs = v0; dprev = 0.0; contact = false; contacts = 0; Fpk = Fprev = 0.0; broke = false; peakSeen = false;
            const double tb = lerp (0.25, 0.05, bounce);
            kick = bounce > 0.01 ? 0.65 * bounce : 0.0; vIn = v0; leftAt = -1;
            gEff = bounce > 0.01 ? 2.0 * v0 * std::max (e, kick) / tb : 0.0;
            // the striker's own ring: steel for hard strikers, wood in the middle, nothing for a fist or a felt mallet
            stkMix = 0.0;
            if (hard > 0.35)
            {
                const bool steel = hard > 0.7;
                const double sf = (steel ? 900.0 : 520.0) * std::pow (2.0, (0.5 - weight) * 2.0);
                static const double br[] = { 1.0, 2.756, 5.404, 8.933, 13.34, 18.64, 24.81, 31.87 };
                for (int i = 0; i < kStk; ++i)
                {
                    const double f = sf * br[i] * (1.0 + 0.01 * rng.sym());
                    const double eta = steel ? 6e-4 + 3e-4 * f / 1000.0 : 1.4e-2;
                    stk.add (sr, f, clampv (6.9078 / (kPi * f * eta), 0.004, 8.0), m * 0.3, std::cos (i * 1.3 + 0.4), std::cos (i * 2.1 + 1.0) * kTau * f);
                }
                stkMix = steel ? 0.45 : 0.25;
            }

            // loose parts: a smaller body on a spring, striking through a gap that the main body's swing has to close
            rattleOn = rattle > 0.02;
            if (rattleOn)
            {
                ModeSpec rs[64]; const int nr = buildModes (M->shape == shMembrane ? shPlate : M->shape, rng, kRat, rs);
                const double rf = f1 * rng.range (2.5, 5.0);
                rm = Mb * 0.25 * 0.04;
                for (int i = 0; i < nr; ++i)
                {
                    const double f = rf * rs[i].ratio;
                    const double eta = (M->eta0 + M->eta1 * f / 1000.0) * 1.5;
                    rat.add (sr, f, clampv (6.9078 / (kPi * f * eta), 0.004, 3.0), rm, rs[i].shape, rs[i].obs * kTau * f);
                }
                for (int i = 0; i < body.n; ++i) body.setSecond (i, std::sin (i * 2.399 + 0.7));
                const double wn = kTau * rng.range (12.0, 35.0); rw2 = wn * wn; rz = 2.0 * 0.08 * wn;
                const double rT = 0.25e-3, rvr = 1.0, rd = rT * rvr / 2.94; rk = 5.0 * rm * rvr * rvr / (4.0 * std::pow (rd, 2.5));
                gapFrac = lerp (0.92, 0.12, rattle);
                rx = rv = 0.0; xpk = 0.0; rprev = 0.0;
            }

            // drum heads go flat as they ring down (tension modulation)
            glide = drum ? (0.03 + 0.12 * force * h.vel) : 0.0; E0 = 0.0;

            // brittleness: how much the hit breaks the body
            crushAmt = crush * M->brittle * (0.35 + 0.65 * force * h.vel);
            crackF.set (sr, 2500.0, 0.8); crack = 0.0; crackEnv = 0.0; crackleRate = 0.0;
            grains.clear();

            // level: body velocity scales with momentum shared between striker and body; squeeze the range a little
            const double share = m / (m + Mb * 0.25);
            norm = 0.06 * M->outG / std::pow (share, 0.45) / (1.0 + 0.0 * share);
            if (drum) norm *= 0.5;
            subLP.lp (sr, 90.0, 0.707);
            // punch: 50 to 160 Hz by size, from three times that down in 35 ms, ringing 0.1 to 0.3 s
            thF1 = 160.0 * std::pow (2.0, (0.5 - size) * 1.4) * pm * (drum ? 0.7 : 1.0) * 0.6; thF0 = thF1 * 3.0;
            thD = std::exp (-1.0 / ((0.1 + size * 0.2) * sr)); thGlide = std::exp (-1.0 / (0.035 * sr / 3.0));
            thPh = 0.0; thA = 0.0; thE = 0.0; thFr = thF0; thOn = false; outPk = 0.0;
            crackK = std::exp (-1.0 / (0.0139 * sr));
            (void) nz;
        }

        void fracture (Rng& rng, double vel)
        {
            broke = true;
            const double c = clampv ((crushAmt - 0.06) / 0.6, 0.0, 1.0);
            if (c <= 0.0) return;
            crack = 0.5 * c * (0.4 + 0.6 * vel); crackEnv = 1.0;
            crackleRate = (400.0 + 2600.0 * c) / sr; crackleDecay = std::exp (-1.0 / (rng.range (0.04, 0.12) * sr));
            body.damp (1.0 + 6.0 * c); body.retune (1.0 - 0.03 * c);
            const int nf = 3 + (int) (c * 40.0);
            for (int i = 0; i < nf; ++i)
            {
                Grain* g = grains.get(); if (! g) break;
                const double s = std::exp (0.6 * (rng.next() + rng.next() + rng.next() - 1.5) * 1.6);
                g->set (sr, M->fragF / s * rng.range (0.8, 1.25), rng.range (1.55, 2.3), rng.range (2.7, 3.9), M->fragT60 * std::min (2.0, s), rng.sym());
                g->amp = rng.range (0.25, 1.0) * std::sqrt (c) * std::min (1.5, s) * 0.012 * (0.5 + vel);
                g->e = M->fragE * rng.range (0.8, 1.15);
                g->interval = (long) (rng.range (0.08, 0.35) * sr * g->e);
                g->next = t + (long) (rng.range (0.03, 0.4) * sr);
                g->left = 4 + (int) (rng.next() * 8);
            }
        }

        void ctl()
        {
            // once the striker has gone, modes that have rung down to -160 dB are dropped (they cost and are never heard)
            if (contacts > 0 && ! contact && t - leftAt > (long) (0.05 * sr) && ! drum) body.prune (1.0e-8 / std::max (1.0e-9, norm));
            if (drum && contacts > 0 && ! contact)
            {
                const double E = body.energy();
                if (E > E0) E0 = E;
                if (E0 > 0) body.retune (1.0 + glide * (E / E0));
            }
        }

        // y: main, wide left, wide right, sub
        inline void tick (Rng& rng, Noise& nz, double vel, double* y)
        {
            // loose part first (explicit: it is light and soft), then the striker's contact, solved implicitly
            // against where the striker and the body will be after this step (Hunt-Crossley, Newton with bisection)
            double Fr = 0.0;
            if (rattleOn)
            {
                const double xa = body.disp2();
                const double ax = std::abs (xa); if (ax > xpk) xpk = ax;
                const double dr = xa - rx, over = std::abs (dr) - gapFrac * xpk;
                if (over > 0.0 && xpk > 0.0) { Fr = rk * over * std::sqrt (over) * (dr > 0 ? 1.0 : -1.0); }
                rv += (Fr / rm - rw2 * rx - rz * rv) * dt; rx += rv * dt;
                if (! std::isfinite (rx)) { rx = rv = 0.0; Fr = 0.0; }
            }
            // the striker has gone for good (no bounce, moving away for 30 ms): nothing more to solve
            const bool gone = contacts > 0 && ! contact && gEff == 0.0 && vs <= 0.0 && leftAt >= 0 && t - leftAt > (long) (0.03 * sr);
            double F = 0.0;
            const double xsP = gone ? 0.0 : xs + (vs + gEff * dt) * dt;
            const double xbP = gone ? 0.0 : body.dispNext (-Fr);
            const double alpha = gone ? 1.0 : dt * dt / m + body.compliance();
            const double D0 = gone ? -1.0 : xsP - xbP;
            if (D0 > 0.0)
            {
                if (! contact) { contact = true; dprev = 0.0; ++contacts; vIn = std::max (0.0, vs); lam = 1.5 * (1.0 - e) / std::max (0.05, vs); }
                auto force = [&] (double d) { const double f = k * d * std::sqrt (d) * (1.0 + lam * (d - dprev) * sr); return f > 0.0 ? f : 0.0; };
                double lo = 0.0, hi = D0, d = D0 * 0.5;
                for (int it = 0; it < 14; ++it)
                {
                    const double gd = d - D0 + alpha * force (d);
                    if (gd > 0.0) hi = d; else lo = d;
                    const double sq = std::sqrt (d), fd = k * (1.5 * sq * (1.0 + lam * (d - dprev) * sr) + d * sq * lam * sr);
                    double dn = d - gd / (1.0 + alpha * std::max (0.0, fd));
                    if (! (dn > lo && dn < hi)) dn = 0.5 * (lo + hi);
                    if (std::abs (dn - d) < 1e-13) { d = dn; break; }
                    d = dn;
                }
                F = force (d) * std::max (0.0, 1.0 + rough * 0.6 * nz() / nz.k);
                dprev = d;
                if (F > Fpk) Fpk = F;
                if (! peakSeen && F < Fprev && contacts == 1)
                {
                    peakSeen = true; if (crushAmt > 0.06 && ! broke) fracture (rng, vel);
                    if (punch > 0.005) { thOn = true; thE = 1.0; }
                }
                Fprev = F;
            }
            else if (contact)
            {
                contact = false; leftAt = t;
                if (kick > 0.0 && vs > -kick * vIn) vs = -kick * vIn;   // Bounce: thrown back hard enough to come again
                if (vs < 0.0 && -vs < 0.05 * v0) gEff = 0.0;   // too slow to come back: it settles away
                if (contacts >= 8) gEff = 0.0;
            }
            if (! gone) { vs += (-F / m + gEff) * dt; xs += vs * dt; }   // gEff pulls the striker back down onto the body (Bounce)
            if (! std::isfinite (xs) || ! std::isfinite (vs)) { xs = -1.0; vs = 0.0; gEff = 0.0; }

            const double ob = body.tickI (F, -Fr);
            const double os = stkMix > 0.0 ? stk.tickI (-F, 0.0) * stkMix : 0.0;
            const double orat = rattleOn ? rat.tick (Fr) * 0.6 : 0.0;

            // fracture: the crack itself, then a crackle of smaller cracks running through the material
            double ocr = 0.0;
            if (crackEnv > 1e-4) { ocr = crackF.hp (nz()) * crack * crackEnv; crackEnv *= crackK; }
            if (crackleRate > 1e-6)
            {
                if (rng.next() < crackleRate)
                    if (Grain* g = grains.get())
                    {
                        g->set (sr, M->fragF * rng.range (0.6, 2.6), rng.range (1.4, 2.2), rng.range (2.5, 3.6), rng.range (0.004, 0.03), rng.sym() * 0.6);
                        g->amp = rng.range (0.2, 1.0) * 0.01; g->e = 0.0; g->left = 1; g->next = t; g->interval = 0;
                    }
                crackleRate *= crackleDecay;
            }
            double gl = 0.0, gr = 0.0; grains.tick (t, gl, gr);

            double main = (ob + os) * norm;
            if (t < (long) (0.004 * sr)) outPk = std::max (outPk, std::abs (main));   // the punch follows the blow's own level
            if (thOn)
            {
                if (thA == 0.0) thA = punch * (0.25 + 0.75 * outPk) * 0.9;
                thFr = thF1 + (thFr - thF1) * thGlide;
                thPh += thFr / sr; if (thPh >= 1.0) thPh -= 1.0;
                main += std::sin (kTau * thPh) * thA * thE * std::min (1.0, (double) (t + 1) / (0.0015 * sr));
                thE *= thD; if (thE < 1e-5) thOn = false;
            }
            const double sub = subLP.run (main);
            const double side = (orat * norm);
            y[0] = sat (main - sub + ocr + side * 0.3, grit);
            y[1] = sat (side * 0.6 + gl, grit * 0.6);
            y[2] = sat (side * 0.6 + gr, grit * 0.6);
            y[3] = sub;
            ++t;
        }
    };

    // ======================================================================================================
    // SWING
    // ======================================================================================================
    struct SwingMode { double armR, len, d, tipBias, wake, Qb, vmax, ringF, ringEta, outG; int twoEnded; int translate; int links; int cloth; };
    inline const SwingMode& swingMode (int m)
    {
        static const SwingMode S[6] = {
            // arm   len   d      tipBias wake  Qb   vmax ringF  ringEta  outG twoEnd transl links cloth
            { 0.60, 0.90, 0.005, 0.6,    0.30, 26,  55,  420,   1.0e-3,  1.0, 0, 0, 0, 0 },   // Blade
            { 0.00, 0.90, 0.030, 0.5,    0.55, 14,  34,  250,   1.8e-2,  1.0, 1, 0, 0, 0 },   // Staff (both ends)
            { 0.50, 1.20, 0.012, 0.7,    0.80,  6,  45, 2600,   2.0e-3,  1.0, 0, 0, 1, 0 },   // Chain
            { 0.00, 0.75, 0.008, 0.5,    0.45, 18,  65,   80,   6.0e-3,  1.0, 0, 1, 0, 0 },   // Arrow
            { 0.40, 1.00, 0.300, 0.5,    1.00,  2,  22,  900,   5.0e-2,  1.0, 0, 0, 0, 1 },   // Cloth
            { 0.60, 0.90, 0.060, 1.0,    0.70, 10,  38,  620,   2.0e-3,  1.0, 0, 0, 0, 0 },   // Heavy (club, axe)
        };
        return S[clampv (m, 0, 5)];
    }

    struct Swing
    {
        static constexpr int kSrc = 6;
        struct Src { double r = 0, d = 0, w = 1, amp = 0, dAmp = 0, wamp = 0, dW = 0; SVF tone, wk; OnePole whp; };
        Src src[kSrc];
        const SwingMode* S = nullptr;
        double sr = 48000.0, dur = 1.0, wmax = 1.0, vtrans = 0.0, spin = 0.0, pass = 0.0, whistle = 0.5, ringAmt = 0.0, grit = 0.0;
        double phiRot = 0.0, dir = 1.0, dDir = 0.0, vref = 30.0, outG = 1.0, size = 0.5;
        // the ear: a delay line moving with the distance (Doppler), air absorption, distance gain
        DelayLine dop; double dly = 10.0, dDly = 0.0, distG = 1.0, dDistG = 0.0, azOff = 0.0; OnePole air;
        Modes<10> ringB; double ringIn = 0.0, dRingIn = 0.0;
        GrainPool<24> links; double linkRate = 0.0; bool burst = false;
        double flapPh = 0.0, flapRate = 0.0, snapEnv = 0.0, snapAmp = 0.0; SVF snapF;
        double flutPh = 0.0, flutRate = 80.0, flutDepth = 0.0, speedComp = 1.0;
        long t = 0;
        static constexpr double kRingDrive = 0.02, kRingOut = 100.0;   // how hard the turbulence shakes the object, and how loud its ring is (Ring)

        void init (const Hit& h, double rate, Rng& rng, Arena& arena, double& lenSamples)
        {
            sr = rate; t = 0; S = &swingMode (h.mode);
            const double speed = h.p[0], length = h.p[1]; size = h.p[2]; whistle = h.p[3]; pass = h.p[4]; spin = h.p[5]; ringAmt = h.p[6]; grit = h.p[7] * h.grit;
            const double sz = std::pow (2.0, (size - 0.5) * 1.6);
            dur = std::max (0.05, (0.08 + std::pow (length, 1.5) * 1.6) * (S->translate ? 1.4 : 1.0)) * sr;
            const double vtip = (14.0 + 0.85 * S->vmax * speed) * (0.55 + 0.45 * h.vel) * std::pow (2.0, h.pitch / 24.0);
            vref = 0.6 * S->vmax;
            // the air's loudness climbs with the cube of the speed (about 60 dB over the knob); half of that is taken back
            // here so a slow swing is quiet but there (velocity keeps its full effect)
            speedComp = std::pow ((14.0 + 0.85 * S->vmax * 0.65) / (14.0 + 0.85 * S->vmax * speed), 1.5);
            const double R = S->armR + S->len * sz;
            wmax = vtip / R; vtrans = S->translate ? vtip : 0.0;
            // sources along the object
            for (int i = 0; i < kSrc; ++i)
            {
                auto& s = src[i];
                const double u = (i + 0.5) / kSrc;
                if (S->twoEnded) { const double side = i % 2 == 0 ? 1.0 : -1.0; s.r = side * S->len * sz * (0.25 + 0.75 * (i / 2 + 0.5) / 3.0); }
                else s.r = S->armR + S->len * sz * u;
                s.d = S->d * sz * (S->tipBias >= 1.0 && i >= kSrc - 2 ? 1.0 : (S->tipBias >= 1.0 ? 0.35 : 1.0)) * rng.range (0.9, 1.1);
                s.w = S->tipBias >= 1.0 ? (i >= kSrc - 2 ? 1.0 : 0.25) : 1.0;
                s.amp = s.wamp = s.dAmp = s.dW = 0.0; s.tone.clear(); s.wk.clear(); s.whp.y = 0.0;
            }
            phiRot = rng.range (0.0, 0.3); dir = 0.0;
            // the ear: the line holds the longest distance the path reaches (a long, fast fly-by is well over 100 m)
            vtrans = S->translate ? vtip : 0.0;
            double far = S->translate ? std::sqrt (std::pow (vtrans * 0.5 * dur / sr, 2.0) + 2.2 * 2.2) : 1.3 + S->len * 0.5 * sz;
            far = std::min (far, 0.9 * 343.0);   // under a second of travel
            const double maxDly = far / 343.0 * sr + 8.0;
            dop.init (arena, maxDly + 8.0);
            lenSamples = dur + maxDly;   // the last of it is still on its way to the ear when the swing ends
            dly = distance (0.0) / 343.0 * sr; dDly = 0.0; distG = 0.0; air.y = 0.0;
            // the object's own ring, shaken by the turbulence
            ringB.clear();
            static const double br[] = { 1.0, 2.756, 5.404, 8.933, 13.34, 18.64, 24.81, 31.87, 40.0, 49.0 };
            const double rf = S->ringF / sz;
            for (int i = 0; i < 10; ++i)
            {
                const double f = rf * (S->links ? (1.0 + 0.35 * i) : br[i]) * (1.0 + 0.01 * rng.sym());
                ringB.add (sr, f, clampv (6.9078 / (kPi * f * S->ringEta), 0.004, 6.0), 0.05, std::cos (i * 1.7 + 0.3), std::cos (i * 2.3) * kTau * f);
            }
            links.clear(); linkRate = 0.0; burst = false;
            flapPh = rng.next(); snapEnv = 0.0; snapF.set (sr, 1400.0 * rng.range (0.8, 1.3), 0.9); snapK = std::exp (-1.0 / (0.00594 * sr));
            // an arrow's fletching: Spin sets how fast it spins and flutters, Ring adds a little to the flutter
            flutRate = (30.0 + 120.0 * spin) * rng.range (0.9, 1.1);
            flutDepth = clampv (0.25 * ringAmt + 0.75 * spin, 0.0, 0.95);
            outG = S->outG * 0.2 * speedComp;
            // Ring: how hard the turbulence shakes the object. A blade, a staff, an arrow and an axe ring far less than a
            // chain or cloth flaps, so their Ring is boosted (measured offline: at 1 the ring sits about level with the air)
            static const double rGain[6] = { 5.0, 4.5, 1.0, 8.0, 1.0, 2.8 };
            const int sm = clampv (h.mode, 0, 5);
            ringK = (S->links || S->cloth) ? ringAmt : rGain[sm] * std::pow (ringAmt, 1.3);
        }

        double distance (double ph) const
        {
            if (S->translate)
            {
                const double x = vtrans * (ph - 0.5) * dur / sr, d0 = lerp (2.2, 0.35, pass);
                return std::sqrt (x * x + d0 * d0);
            }
            const double bell = std::sin (kPi * clampv (ph, 0.0, 1.0));
            return lerp (1.3, 0.35, pass * bell);
        }

        void ctl (Rng& rng)
        {
            const double ph = clampv ((double) t / dur, 0.0, 1.0);
            const double bell = std::pow (std::sin (kPi * ph), 1.6);
            const double plate = sstep (ph / 0.12) * sstep ((1.0 - ph) / 0.18);
            const double s = S->translate ? sstep (ph / 0.04) * sstep ((1.0 - ph) / 0.04) : lerp (bell, plate, clampv (spin * 1.5, 0.0, 1.0));
            const double om = wmax * s;
            phiRot += om * kCR / sr;
            const double dirT = S->translate ? 1.0 : 0.35 + 0.65 * std::abs (std::sin (phiRot + (spin < 0.05 ? kPi * 0.5 * ph : 0.0)));
            dDir = (dirT - dir) / kCR;
            double vt = 0.0;
            for (int i = 0; i < kSrc; ++i)
            {
                auto& x = src[i];
                const double v = S->translate ? vtrans * s : std::abs (om * x.r);
                if (i == kSrc - 1) vt = v;
                const double Re = std::max (100.0, v * x.d / 1.5e-5);
                const double St = 0.198 * (1.0 - 19.7 / Re);
                const double f = clampv (St * v / x.d, 25.0, sr * 0.42);
                const double Q = 1.5 + whistle * S->Qb * clampv (1.5 - std::log10 (Re) / 4.0, 0.15, 1.2);
                x.tone.set (sr, f, Q);
                x.wk.set (sr, clampv (2.5 * f + 120.0, 60.0, sr * 0.45), 0.7); x.whp.setHz (sr, std::max (20.0, f / 4.0));
                const double lv = (v / vref) * (v / vref) * (v / vref);
                const double ta = lv * std::sqrt (x.d / S->d) * x.w * (0.25 + 0.75 * whistle) * std::sqrt (Q) * 0.5;
                const double wa = lv * S->wake * x.w * (1.0 - 0.45 * whistle);
                x.dAmp = (ta - x.amp) / kCR; x.dW = (wa - x.wamp) / kCR;
            }
            // the ear
            const double dist = distance (ph);
            double dl = dist / 343.0 * sr;
            if (spin > 0.05 && ! S->translate) dl += (S->len * 0.5) * std::sin (phiRot) / 343.0 * sr * spin;
            dDly = (dl - dly) / kCR;
            const double dmin = S->translate ? lerp (2.2, 0.35, pass) : 0.35;
            const double gT = std::min (1.4, std::pow (dmin / dist, S->translate ? 1.0 : 0.6) * (S->translate ? 1.0 : 1.0));
            dDistG = (gT - distG) / kCR;
            air.setHz (sr, 18000.0 / (1.0 + dist / 12.0));
            azOff = S->translate ? std::atan2 (vtrans * (ph - 0.5) * dur / sr, lerp (2.2, 0.35, pass)) / kDeg * (0.3 + 0.7 * pass)
                                 : pass * 70.0 * (ph - 0.5) * 2.0 * (spin < 0.05 ? 1.0 : 0.3);
            // turbulence shaking the object
            const double ra = ringK * (vt / vref) * (vt / vref) * kRingDrive * speedComp;
            dRingIn = (ra - ringIn) / kCR;
            // chain links striking each other, and the snap of the whole chain as the swing stops
            if (S->links)
            {
                linkRate = ringAmt * 140.0 * s * s / sr;
                if (! burst && ph > 0.8) { burst = true; const int nb = 5 + (int) (ringAmt * 16.0); for (int i = 0; i < nb; ++i) spawnLink (rng, 0.6 + 0.4 * rng.next(), (long) (rng.next() * 0.05 * sr)); }
            }
            if (S->cloth) flapRate = 0.55 * vt / (0.45 * std::pow (2.0, (size - 0.5))) / sr;
            curS = s;
        }
        double curS = 0.0, snapK = 0.9965, ringK = 0.0;

        void spawnLink (Rng& rng, double a, long delay)
        {
            if (Grain* g = links.get())
            {
                g->set (sr, rng.range (1800.0, 4800.0), rng.range (1.3, 1.9), rng.range (2.4, 3.4), rng.range (0.05, 0.18), rng.sym());
                g->amp = a * rng.range (0.4, 1.0) * 0.015; g->e = rng.range (0.2, 0.45); g->left = 1 + (int) (rng.next() * 2.0);
                g->interval = (long) (rng.range (0.01, 0.03) * sr); g->next = t + delay;
            }
        }

        inline void tick (Rng& rng, Noise& nz, double* y)
        {
            double x = 0.0;
            for (int i = 0; i < kSrc; ++i)
            {
                auto& s = src[i];
                s.amp += s.dAmp; s.wamp += s.dW;
                x += s.tone.bp (nz()) * s.amp + s.whp.hp (s.wk.lp (nz())) * s.wamp;
            }
            if (S->translate)
            {
                // the vanes pass the air in pulses (sin^4 has a mean of 3/8, so the level stays about the same)
                flutPh += flutRate / sr; if (flutPh >= 1.0) flutPh -= 1.0;
                const double sn = std::sin (kPi * flutPh), s4 = sn * sn * sn * sn / 0.375;
                x *= (1.0 - flutDepth) + flutDepth * s4;
            }
            dir += dDir; x *= dir;
            ringIn += dRingIn;
            x += ringB.tick (nz() * ringIn) * kRingOut;
            double sl = 0.0, sr2 = 0.0;
            if (S->links)
            {
                if (rng.next() < linkRate) spawnLink (rng, curS, 0);
                links.tick (t, sl, sr2);
            }
            if (S->cloth)
            {
                flapPh += flapRate;
                if (flapPh >= 1.0) { flapPh -= 1.0; snapEnv = 1.0; snapAmp = std::pow (curS, 2.5) * (0.3 + 1.2 * ringAmt) * rng.range (0.6, 1.0); }
                if (snapEnv > 1e-4) { const double sn = snapF.bp (nz()) * snapEnv * snapAmp * 2.0; snapEnv *= snapK; x += sn; sl += sn * 0.3; sr2 += sn * 0.3; }
            }
            dop.write (x);
            dly += dDly; distG += dDistG;
            const double heard = air.lp (dop.read (std::max (1.0, dly))) * distG;
            y[0] = sat (heard * outG, grit);
            y[1] = sat (sl * speedComp, grit * 0.5); y[2] = sat (sr2 * speedComp, grit * 0.5); y[3] = 0.0;
            ++t;
        }
    };

    // ======================================================================================================
    // BRASS
    // ======================================================================================================
    struct Brass
    {
        static constexpr int kPlayers = 8, kSteep = 3, kSteepLen = 256;   // the steepener holds up to 80 samples at 192 kHz
        struct Player
        {
            DelayLine bore; double len = 100, lenT = 100, lipF = 100;
            double x = 0.02, xv = 0.0, om = 100.0;      // the lips: opening and its speed, resonance
            double lpy = 0, lpa = 0.5, last = 0;
            float sbuf[kSteep][kSteepLen] {}; int sw = 0;
            double f0 = 100, gain = 1, side = 0, growlF = 30, growlPh = 0; long onset = 0; bool sub = false; double fall = 0;
            OnePole breath; OnePole bellHP;
        };
        Player pl[kPlayers]; int np = 0;
        double sr = 48000.0, maxP = 0.8, steepK = 0.0, growl = 0.0, grit = 0.0, bell = 0.5, dropSemis = 0.0, steepS = 1.0, boreA = 0.01;
        long att = 1, hold = 1, rel = 1; long t = 0; double outG = 1.0; bool machine = false, horns = false;
        Modes<28> tank; Biq subLP;
        static constexpr double kTankOut = 2.5e-3 * 200.0;   // the tank rings about as loud as the section (it was 48 dB under)

        void init (const Hit& h, double rate, Rng& rng, Arena& arena, double& lenSec)
        {
            sr = rate; t = 0; machine = h.mode == 2; horns = h.mode == 1;
            const double root = h.p[0], swell = h.p[1], length = h.p[2], blow = h.p[3], section = h.p[5], drop = h.p[6];
            growl = h.p[4]; bell = h.p[7]; grit = h.p[8] * h.grit;
            att = (long) ((0.03 + std::pow (swell, 1.5) * 1.5) * sr);
            hold = (long) ((0.25 + std::pow (length, 1.4) * 4.0) * sr);
            rel = (long) ((0.25 + drop * 1.2) * sr);   // a fall needs time to be heard
            dropSemis = drop * 12.0;
            lenSec = (double) (att + hold + rel) / sr;
            maxP = 0.4 + 0.6 * blow;
            steepK = blow * blow * 8.0;
            steepS = sr / 48000.0;                              // the steepener's delays are times (set at 48 kHz), not samples
            boreA = 1.0 - std::exp (-1.0 / (0.00208 * sr));     // the bore follows a new length over about 2 ms
            const double rootM = std::round (28.0 + root * 20.0) + h.pitch + (horns ? 12.0 : 0.0);
            static const double offs[kPlayers] = { 0, 0, -12, 12, 7, 0, 12, -12 };
            static const double gains[kPlayers] = { 1.0, 0.9, 0.85, 0.65, 0.5, 0.8, 0.55, 0.6 };
            static const double sides[kPlayers] = { -0.25, 0.25, 0.0, -0.6, 0.6, -0.85, 0.85, 0.0 };
            np = clampv (2 + (int) std::round (section * 6.0), 2, kPlayers);
            for (int i = 0; i < np; ++i)
            {
                Player& p = pl[i];
                const double cents = rng.sym() * 7.0;
                // under 27.5 Hz a player would only buzz: it folds up an octave (and again if it must), so it stays in tune
                p.f0 = mtof (rootM + offs[i] + cents / 100.0);
                while (p.f0 < 27.5) p.f0 *= 2.0;
                p.gain = gains[i]; p.side = sides[i]; p.sub = offs[i] < 0;
                p.onset = (long) (rng.next() * 0.035 * sr);
                p.growlF = rng.range (24.0, 38.0); p.growlPh = rng.next();
                const double fmin = std::max (13.0, p.f0 * std::pow (2.0, -dropSemis / 12.0));
                p.bore.init (arena, 1.05 * sr / fmin + 16.0);
                p.x = kX0; p.xv = 0.0; p.lpy = p.last = 0.0;
                for (auto& row : p.sbuf) for (auto& v : row) v = 0.0;
                p.sw = 0; p.fall = 0.0;
                p.breath.setHz (sr, 2000.0); p.breath.y = 0.0;
                p.bellHP.setHz (sr, horns ? 90.0 : 140.0); p.bellHP.y = 0.0;
                tunePlayer (p, 1.0); p.len = p.lenT;
            }
            tank.clear();
            if (machine)
            {
                ModeSpec ms[64]; const int nm = buildModes (shShell, rng, 28, ms);
                const double f1 = rng.range (34.0, 46.0);
                for (int i = 0; i < nm; ++i)
                {
                    const double f = f1 * ms[i].ratio, eta = 6e-3 + 2e-3 * f / 1000.0;
                    tank.add (sr, f, clampv (6.9078 / (kPi * f * eta), 0.01, 6.0), 0.5, ms[i].shape, ms[i].obs * kTau * f);
                }
            }
            subLP.lp (sr, 110.0, 0.707);
            outG = 0.45 / std::sqrt ((double) np);
        }

        // lips: a mass on a spring blown open by the mouth pressure (outward striking), Bernoulli flow through the
        // opening, into a bore with a lossy bell reflection. Calibrated offline: the note sits 16 cents above the bore,
        // so the bore is tuned 16 cents low; it stays within a few cents over every Blow and root
        static constexpr double kX0 = 0.02, kQ = 8.0, kK = 2.0, kZ = 0.3, kRefl = 0.97, kLip = 0.85, kComp = 0.99080;   // 2^(-16/1200)
        void tunePlayer (Player& p, double ratio)
        {
            const double f = p.f0 * ratio * kComp;
            const double fc = clampv (f * (horns ? 5.0 : 8.0) * std::pow (3.0, bell * 2.0 - 1.0), 200.0, sr * 0.4);
            p.lpa = 1.0 - std::exp (-kTau * fc / sr);
            const double w = kTau * f / sr, b = 1.0 - p.lpa;
            const double phase = std::atan2 (b * std::sin (w), 1.0 - b * std::cos (w));
            p.lenT = std::max (4.0, sr / f - phase / w - 2.0);
            p.lipF = p.f0 * ratio; p.om = kTau * p.lipF * kLip;
        }

        void ctl()
        {
            // the fall at the end: lips and slide drop together
            if (dropSemis > 0.0 && t > att + hold)
            {
                const double ph = clampv ((double) (t - att - hold) / (double) rel, 0.0, 1.0);
                const double ratio = std::pow (2.0, -dropSemis * (1.0 - (1.0 - ph) * (1.0 - ph)) / 12.0);   // falls fast, then settles
                for (int i = 0; i < np; ++i) tunePlayer (pl[i], ratio);
            }
        }

        double envelope (long tt) const
        {
            if (tt < att) { const double x = (double) tt / att; return x * x * (3.0 - 2.0 * x) * (1.0 + 0.2 * x * maxP); }
            if (tt < att + hold) { const double x = (double) (tt - att) / (0.2 * sr); return 1.0 + 0.2 * maxP * std::exp (-x * 3.0); }
            const double x = (double) (tt - att - hold) / rel; return x >= 1.0 ? 0.0 : (dropSemis > 0.0 ? (1.0 - x) * (1.0 - 0.5 * x) : (1.0 - x) * (1.0 - x));
        }

        inline void tick (Noise& nz, double* y)
        {
            double c = 0.0, l = 0.0, r = 0.0, sb = 0.0;
            for (int i = 0; i < np; ++i)
            {
                Player& p = pl[i];
                const long tt = t - p.onset;
                if (tt < 0) continue;
                p.len += (p.lenT - p.len) * boreA;
                p.growlPh += p.growlF / sr; if (p.growlPh >= 1.0) p.growlPh -= 1.0;
                const double br = p.breath.lp (nz());
                const double g = 1.0 + growl * (0.3 * std::sin (kTau * p.growlPh) + 0.12 * br);
                const double ev = envelope (tt), pm = maxP * ev * g + 0.015 * br * std::min (1.0, ev * 8.0);
                const double pmin = p.lpy * kRefl;                                   // wave returning from the bell
                const double h = p.x > 0.0 ? p.x : 0.0, a2 = h * h, D = pm - 2.0 * pmin;
                const double U = (D >= 0.0 ? 1.0 : -1.0) * 0.5 * (-a2 * kZ + std::sqrt (a2 * a2 * kZ * kZ + 4.0 * a2 * std::abs (D)));
                const double pin = 2.0 * pmin + kZ * U, pplus = pmin + kZ * U;
                p.bore.write (pplus);
                p.lpy += p.lpa * (p.bore.read (p.len) - p.lpy);
                const double acc = -p.om / kQ * p.xv - p.om * p.om * (p.x - kX0) + p.om * p.om * kK * (pm - pin);
                p.xv += acc / sr; p.x += p.xv / sr;
                if (! std::isfinite (p.x)) { p.x = kX0; p.xv = 0.0; }
                p.last = (pplus - pmin) * 40.0;
                // the wave steepens as it travels at loud pressures: peaks run ahead (brassiness)
                double s = p.last;
                for (int k = 0; k < kSteep; ++k)
                {
                    float* b = p.sbuf[k];
                    b[p.sw] = (float) s;
                    const double d = clampv ((20.0 - steepK * s * 4.0) * steepS, std::max (1.0, steepS), kSteepLen - 3.0);
                    const double pos = (double) p.sw - d + kSteepLen;
                    const int i0 = (int) pos; const double fr = pos - i0;
                    const double a0 = b[i0 & (kSteepLen - 1)];
                    s = a0 + (b[(i0 + 1) & (kSteepLen - 1)] - a0) * fr;
                }
                p.sw = (p.sw + 1) & (kSteepLen - 1);
                const double o = p.bellHP.hp (s) * p.gain;
                if (p.sub) sb += o;
                if (p.side < -0.3) l += o; else if (p.side > 0.3) r += o; else c += o;
            }
            double tk = 0.0;
            if (machine) tk = tank.tick ((c + l + r) * 40.0) * kTankOut;
            const double sub = subLP.run (sb);
            y[0] = sat ((c - sub * 0.5 + tk) * outG, grit);
            y[1] = sat ((l + tk * 0.5) * outG, grit);
            y[2] = sat ((r + tk * 0.5) * outG, grit);
            y[3] = sub * outG * 0.7;
            ++t;
        }
    };

    // ======================================================================================================
    // RISE
    // ======================================================================================================
    struct Rise
    {
        static constexpr int kBands = 10;
        int mode = 0; double sr = 48000.0, dur = 1.0, pm = 1.0, range = 0.5, airK = 0.5, pulse = 0.35, tension = 0.5, tone = 0.5, grit = 0.0;
        long t = 0; double env = 0.0, dEnv = 0.0;
        // bowed plate: banded waveguides
        struct Band { DelayLine d; double len = 100, f = 100, b0 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0, g = 0.999, out = 0; };
        Band bd[kBands]; int nb = 0; double fBase = 100, vBow = 0, dvBow = 0, slope = 5, strokePh = 0, strokeRate = 1, loopG = 1;
        double ratios[kBands] {};
        // rotor
        double rps = 0, nBlades = 5, phB = 0, phS = 0, rpsMax = 60, bladeAmp = 0, dBladeAmp = 0, flowAmp = 0, dFlow = 0, hAmp[8] {};
        Modes<24> casing; SVF flowBP, flowLP;
        // suck
        DelayLine pipe; double pipeLen = 100, pipeFb = 0, pipeLp = 0, jetAmp = 0, dJet = 0, edgeAmp = 0, dEdge = 0, u = 0; SVF jetLP, edgeBP;
        Modes<8> thud; bool thudDone = false;
        Biq subLP; double airAmp = 0, dAir = 0; SVF airBP;
        Allpass wA[2], wB[2];                    // two different diffusers feed the wide pair, so left and right are not one signal
        double pumpPh = 0, pumpRate = 0, pumpDepth = 0, casingOut = 0.004;

        void init (const Hit& h, double rate, Rng& rng, Arena& arena, double& lenSamples)
        {
            sr = rate; t = 0; mode = h.mode;
            const double length = h.p[0]; range = h.p[1]; airK = h.p[2]; pulse = h.p[3]; tension = h.p[4]; tone = h.p[5]; grit = h.p[6] * h.grit;
            pm = std::pow (2.0, h.pitch / 12.0);
            dur = (0.4 + std::pow (length, 1.4) * 7.6) * sr;
            lenSamples = dur;
            env = 0.0;
            subLP.lp (sr, 100.0, 0.707);
            wA[0].init (arena, (int) std::lround (0.0071 * sr)); wA[1].init (arena, (int) std::lround (0.0113 * sr));
            wB[0].init (arena, (int) std::lround (0.0083 * sr)); wB[1].init (arena, (int) std::lround (0.0137 * sr));
            pumpPh = 0.0; pumpRate = 0.0; pumpDepth = 0.0;
            airBP.set (sr, 1200.0, 0.8);
            if (mode == 0)
            {
                // a bowl-like metal plate: degenerate mode pairs split slightly, so they beat
                static const double bowl[kBands] = { 0.9961, 1.0039, 2.9792, 2.9933, 5.7045, 5.7215, 8.9982, 9.0155, 12.833, 12.807 };
                nb = kBands;
                fBase = 82.0 * std::pow (2.0, (tone - 0.5) * 1.5) * pm * rng.range (0.97, 1.03);
                for (int k = 0; k < nb; ++k)
                {
                    ratios[k] = bowl[k] * (1.0 + 0.004 * rng.sym());
                    Band& b = bd[k];
                    b.d.init (arena, sr / (fBase * ratios[k]) * 1.0 + 8.0);
                    b.g = std::pow (0.9993, k + 1) * (0.97 + 0.03 * tone);
                    b.x1 = b.x2 = b.y1 = b.y2 = b.out = 0.0;
                }
                tuneBands (1.0);
                vBow = 0.0; strokePh = 0.0; loopG = 1.0;
            }
            else if (mode == 1 || mode == 2)
            {
                nBlades = 3.0 + std::round (pulse * 9.0);
                rpsMax = (20.0 + range * 140.0) * pm / std::sqrt (nBlades / 6.0);
                // Tone: how sharp the blades' edges are (dark rolloff to bright buzz), and how big and loud the casing is
                for (int k = 0; k < 8; ++k) hAmp[k] = std::pow (k + 1.0, -(1.2 + (0.5 - tone) * 1.8)) * rng.range (0.7, 1.2);
                casing.clear();
                ModeSpec ms[64]; const int nm = buildModes (shShell, rng, 24, ms);
                const double f1 = 170.0 * std::pow (2.0, (tone - 0.5) * 2.0);
                for (int i = 0; i < nm; ++i) { const double f = f1 * ms[i].ratio, eta = 1.5e-3 + 6e-4 * f / 1000.0; casing.add (sr, f, clampv (6.9078 / (kPi * f * eta), 0.01, 5.0), 0.2, ms[i].shape, ms[i].obs * kTau * f); }
                phB = phS = 0.0; rps = mode == 2 ? rpsMax : 0.0;
                casingOut = 0.004 * 100.0 * std::pow (4.0, (tone - 0.5) * 2.0);   // Tone: a bigger, louder casing
                bladeAmp = flowAmp = 0.0;
            }
            else
            {
                const double L = 0.45 + (1.0 - tone) * 1.4;
                pipeLen = sr / (343.0 / (2.0 * L)) ; pipe.init (arena, pipeLen + 8.0); pipeFb = 0.0; pipeLp = 0.0;
                thud.clear(); thudDone = false;
                static const double r[] = { 1.0, 1.7, 2.6, 3.4, 4.5, 5.9, 7.3, 9.0 };
                const double f1 = rng.range (55.0, 80.0);
                for (int i = 0; i < 8; ++i) { const double f = f1 * r[i]; thud.add (sr, f, clampv (6.9 / (kPi * f * 0.08), 0.01, 1.0), 0.3, 1.0 / (1 + i), (i % 2 ? -1.0 : 1.0) * kTau * f); }
                jetAmp = edgeAmp = 0.0;
            }
        }

        void tuneBands (double ratio)
        {
            const double R = 1.0 - kPi * 32.0 / sr;
            for (int k = 0; k < nb; ++k)
            {
                Band& b = bd[k];
                b.f = std::min (fBase * ratios[k] * ratio, sr * 0.45);
                b.len = std::max (2.0, sr / b.f);
                b.b0 = 0.5 - 0.5 * R * R; b.a1 = -2.0 * R * std::cos (kTau * b.f / sr); b.a2 = R * R;
            }
        }

        double shapeUp (double ph) const { return std::pow (ph, 0.4 + tension * 3.0); }

        void ctl()
        {
            const double ph = clampv ((double) t / dur, 0.0, 1.0);
            const double tail = ph >= 1.0 ? 0.0 : std::min (1.0, (1.0 - ph) * dur / (0.008 * sr));
            if (mode == 0)
            {
                const double c = shapeUp (ph);
                // bow speed and pressure climb together; at the end the hand chokes the plate
                const double vT = (0.02 + 0.2 * c) * (ph >= 1.0 ? 0.0 : 1.0) * std::min (1.0, (double) t / (0.05 * sr));
                dvBow = (vT - vBow) / kCR;
                slope = 9.0 - 7.0 * (0.15 + 0.85 * c);
                strokeRate = (1.2 + pulse * 14.0 * c) / sr;
                loopG = ph >= 1.0 ? 0.92 : 1.0;
                if (range > 0.01) tuneBands (std::pow (2.0, range * c));
                const double aT = airK * 0.05 * c * tail; dAir = (aT - airAmp) / kCR; airBP.set (sr, 900.0 + 5000.0 * c * (0.5 + tone), 0.9);
                const double eT = tail * std::min (1.0, (double) t / (0.02 * sr)); dEnv = (eT - env) / kCR;
            }
            else if (mode == 1 || mode == 2)
            {
                double s;
                if (mode == 1) s = 0.03 + 0.97 * shapeUp (ph);
                else { const double k = 2.5 + tension * 3.0, e = std::exp (-k); s = (std::exp (-k * ph) - e) / (1.0 - e); }
                rps = rpsMax * s;
                const double fbp = rps * nBlades;
                const double bA = s * s; dBladeAmp = (bA - bladeAmp) / kCR;
                const double fA = s * s * s * airK; dFlow = (fA - flowAmp) / kCR;
                flowBP.set (sr, clampv (fbp * 1.6, 150.0, 12000.0), 1.1); flowLP.set (sr, clampv ((200.0 + 3000.0 * s) * (0.5 + tone), 100.0, 12000.0), 0.7);
                const double eT = (mode == 1 ? tail : 1.0) * std::min (1.0, (double) t / (0.01 * sr)); dEnv = (eT - env) / kCR;
            }
            else
            {
                // the draw grows all the way through (it used to stay 20 dB down for most of a long one)
                const double k = 1.5 + tension * 4.0;
                const double a = (std::exp (k * ph) - 1.0) / (std::exp (k) - 1.0);
                u = (6.0 + range * 60.0) * a;
                const double lv = std::pow (std::max (a, 0.0), 1.5) * std::min (1.0, (double) t / (0.03 * sr));
                // Pulse: the air pumps, faster as the draw grows
                pumpRate = (1.5 + 10.0 * pulse) * (0.5 + a) / sr; pumpDepth = std::min (0.85, pulse * 1.2);
                dJet = (lv * airK - jetAmp) / kCR;
                dEdge = (lv * (1.0 - 0.6 * airK) - edgeAmp) / kCR;
                jetLP.set (sr, clampv (300.0 + u * 140.0 * (0.5 + tone), 100.0, 16000.0), 0.7);
                edgeBP.set (sr, clampv (0.3 * u / 0.005 * 0.5, 120.0, 12000.0), 6.0);
                const double eT = tail; dEnv = (eT - env) / kCR;
                if (! thudDone && ph >= 1.0) { thudDone = true; thud.strike (0.08 * (0.5 + range)); }
            }
        }

        inline void tick (Noise& nz, double* y)
        {
            env += dEnv;
            double o = 0.0, sub = 0.0;
            if (mode == 0)
            {
                vBow += dvBow;
                strokePh += strokeRate; if (strokePh >= 1.0) strokePh -= 1.0;
                const double stroke = pulse > 0.02 ? std::sin (kTau * strokePh) : 1.0;
                double vin = 0.0; for (int k = 0; k < nb; ++k) vin += 0.999 * bd[k].out;
                double in = vBow * stroke - vin;
                double bt = std::abs (in * slope) + 0.75; bt = std::pow (bt, -4.0); if (bt > 1.0) bt = 1.0;
                in = in * bt / nb + 0.02 * airK * nz() * std::abs (vBow);
                for (int k = 0; k < nb; ++k)
                {
                    Band& b = bd[k];
                    const double x = in + b.g * loopG * b.d.read (b.len);
                    const double yb = b.b0 * (x - b.x2) - b.a1 * b.y1 - b.a2 * b.y2;
                    b.x2 = b.x1; b.x1 = x; b.y2 = b.y1; b.y1 = yb;
                    b.d.write (yb); b.out = yb;
                    o += yb;
                }
                o *= 4.0;
                airAmp += dAir; o += airBP.bp (nz()) * airAmp;
                // Pulse: the bow eases off as it turns at each end of a stroke, so the strokes are heard
                o *= 0.9 * (1.0 - 0.75 * pulse * (1.0 - std::abs (stroke)));
            }
            else if (mode == 1 || mode == 2)
            {
                bladeAmp += dBladeAmp; flowAmp += dFlow;
                phB += rps * nBlades / sr; if (phB >= 1.0) phB -= 1.0;
                phS += rps / sr; if (phS >= 1.0) phS -= 1.0;
                // blade-pass harmonics by recursion
                const double th = kTau * phB, c2 = 2.0 * std::cos (th);
                double s0 = 0.0, s1 = std::sin (th), bp = 0.0; double sPrev = 0.0;
                for (int k = 0; k < 8; ++k) { bp += hAmp[k] * s1 * (1.0 - pulse * 0.3 * k / 8.0); const double s2 = c2 * s1 - sPrev; sPrev = s1; s1 = s2; }
                (void) s0;
                bp *= bladeAmp;
                const double shaft = std::sin (kTau * phS) * bladeAmp * 0.35;
                const double flow = flowBP.bp (nz()) * flowAmp * 1.4 + flowLP.lp (nz()) * flowAmp * 0.6;
                const double cs = casing.tick ((bp * 0.6 + flow) * 1.0) * casingOut;
                o = (bp * 0.5 + flow + cs) * 0.5;
                sub = shaft + (mode == 2 ? subLP.run (bp) * 0.6 : 0.0);
            }
            else
            {
                jetAmp += dJet; edgeAmp += dEdge;
                const double jet = jetLP.lp (nz()) * jetAmp;
                const double edge = edgeBP.bp (nz()) * edgeAmp * 2.0;
                const double in = jet + edge;
                const double fbv = pipe.read (pipeLen);
                pipeLp += 0.35 * (fbv - pipeLp);
                pipe.write (in + pipeLp * 0.88);
                o = (in * 0.6 + pipeLp * 0.6) * 0.6;
                if (pumpDepth > 0.0) { pumpPh += pumpRate; if (pumpPh >= 1.0) pumpPh -= 1.0; o *= 1.0 - pumpDepth * (0.5 - 0.5 * std::cos (kTau * pumpPh)); }
                o += thud.tick (0.0) * 0.02;
            }
            const double main = o * env;
            y[0] = sat (main, grit);
            const double wl = wA[1].run (wA[0].run (main, 0.6), 0.55), wr = wB[1].run (wB[0].run (main, 0.6), 0.55);
            y[1] = sat (wl * 0.35, grit * 0.5); y[2] = sat (wr * 0.35, grit * 0.5);
            y[3] = sub * env * 0.6 + (mode == 3 ? 0.0 : 0.0);
            ++t;
        }
    };

    // ======================================================================================================
    // VOICE: one layer hit, four emitters panned on the speaker ring with a motion path
    // ======================================================================================================
    struct Voice
    {
        bool live = false; int type = 0; unsigned age = 0; int pad = -1;
        Hit h; double sr = 48000.0; Rng rng; Noise nz; Arena arena;
        long wait = 0, t = 0; int cr = 0; double len = 1.0; long minT = 1, maxT = 1; double pk = 0.0, g = 1.0, send = 0.25;
        bool wide = false, sub = false, first = true; double azOff = 0.0;
        double pkK = 0.9995;
        double fade = 1.0, fadeStep = 0.0;   // a voice being stolen or choked fades out over a few milliseconds
        double G[4][kMaxCh] {}, D[4][kMaxCh] {};
        Strike st; Swing sw; Brass br; Rise rs;

        bool fading() const { return fadeStep > 0.0; }
        void fadeOut (double ms) { if (! live) return; if (wait > 0) { live = false; return; } fadeStep = std::max (fadeStep, 1.0 / std::max (1.0, ms * 0.001 * sr)); }
        // how long it has been sounding (0 while it still waits for its delay)
        double ageSec() const { return wait > 0 ? 0.0 : (double) t / sr; }

        // Above 60 kHz every model plays at the host rate divided by a whole number (44.1 or 48 kHz) and is interpolated up
        // (Catmull-Rom, two model samples late): the objects, the air and the lips then sound the same at every rate, a voice
        // costs about as much at 192 kHz as at 48, and a hit still starts on its own output sample.
        static int overFor (double hostRate) { return std::max (1, (int) std::lround (hostRate / 48000.0)); }
        int over = 1, oph = 0, mcr = 0; double oh[4][4] {};

        void start (const Hit& hit, double rate, std::uint32_t seed, int fmt)
        {
            h = hit; sr = rate; type = hit.type; pad = hit.pad; rng.seed (seed); nz.seed ((seed ^ 0x9E3779B9u) | 1u);
            over = overFor (sr); oph = 0; mcr = 0; for (auto& r : oh) for (auto& v : r) v = 0.0;
            const double ir = sr / over;   // the models' rate
            nz.setRate (ir);
            arena.reset(); live = true; t = 0; cr = 0; pk = 0.0; pkK = std::exp (-1.0 / (0.0417 * sr)); first = true; azOff = 0.0; fade = 1.0; fadeStep = 0.0;
            wait = (long) std::round (hit.dly * 0.001 * sr);
            g = hit.lvl * std::pow (10.0, modeGainDb (hit.type, hit.mode) / 20.0); send = hit.send;
            minT = (long) (0.1 * sr); maxT = (long) (20.0 * sr);
            double lenSec = 1.0, lenS = ir;
            switch (type)
            {
                case tStrike: st.~Strike(); new (&st) Strike(); st.init (hit, ir, rng, nz, lenSec); len = lenSec * sr; wide = true; sub = true; break;
                case tSwing:  sw.~Swing(); new (&sw) Swing(); sw.init (hit, ir, rng, arena, lenS); len = lenS * over; minT = (long) len; wide = true; sub = false; break;
                case tBrass:  br.~Brass(); new (&br) Brass(); br.init (hit, ir, rng, arena, lenSec); len = lenSec * sr; minT = (long) len; wide = true; sub = true; break;
                default:      rs.~Rise(); new (&rs) Rise(); rs.init (hit, ir, rng, arena, lenS); len = lenS * over; minT = (long) len; wide = true; sub = rs.mode == 1 || rs.mode == 2; break;
            }
            (void) fmt;
        }

        inline void modelCtl()
        {
            switch (type) { case tStrike: st.ctl(); break; case tSwing: sw.ctl (rng); azOff = sw.azOff; break; case tBrass: br.ctl(); break; default: rs.ctl(); break; }
        }
        inline void modelTick (double* y)
        {
            switch (type) { case tStrike: st.tick (rng, nz, h.vel, y); break; case tSwing: sw.tick (rng, nz, y); break; case tBrass: br.tick (nz, y); break; default: rs.tick (nz, y); break; }
        }
        // the model's next output sample at the host rate
        inline void next (double* y)
        {
            if (over <= 1) { modelTick (y); return; }
            if (oph == 0)
            {
                for (int k = 0; k < 3; ++k) for (int c = 0; c < 4; ++c) oh[k][c] = oh[k + 1][c];
                if (mcr <= 0) { modelCtl(); mcr = kCR; }
                modelTick (oh[3]); --mcr;
            }
            const double u = (double) oph / over;
            for (int c = 0; c < 4; ++c)
            {
                const double a = oh[0][c], b = oh[1][c], d = oh[2][c], e = oh[3][c];
                y[c] = b + 0.5 * u * (d - a + u * (2.0 * a - 5.0 * b + 4.0 * d - e + u * (3.0 * (b - d) + e - a)));
            }
            if (++oph >= over) oph = 0;
        }

        void gains (int fmt)
        {
            const Layout& Lay = layout (fmt);
            double mo, dg; motion (h.move, (double) t / std::max (1.0, len), mo, dg);
            const double az = h.az + mo + azOff, sp = h.spread, w = 35.0 + sp * 70.0;
            double tg[kMaxCh];
            auto put = [&] (int k, double a, double s, double gain)
            {
                panTo (fmt, a, s, tg);
                for (int c = 0; c < kMaxCh; ++c) { const double v = tg[c] * gain; if (first) G[k][c] = v; D[k][c] = (v - G[k][c]) / kCR; }
            };
            put (0, az, sp * 0.7, dg);
            if (wide) { put (1, az - w, sp * 0.5, dg); put (2, az + w, sp * 0.5, dg); }
            if (sub)
            {
                if (Lay.lfe >= 0) { for (int c = 0; c < kMaxCh; ++c) { const double v = c == Lay.lfe ? 1.0 : 0.0; if (first) G[3][c] = v; D[3][c] = (v - G[3][c]) / kCR; } }
                else put (3, az, 0.6, 1.0);
            }
            first = false;
        }

        // add n samples into B (dry bus) and S (reverb send bus), nc channels; the pad's level ramps from pg0 to pg1 over the block
        void render (float B[][32], float Sd[][32], int n, int fmt, double pg0 = 1.0, double pg1 = 1.0)
        {
            int i = 0;
            if (wait > 0) { if (wait >= n) { wait -= n; return; } i = (int) wait; wait = 0; }
            const int nc = layout (fmt).n;
            const double pgStep = (pg1 - pg0) / std::max (1, n);
            double y[4];
            while (i < n)
            {
                if (cr <= 0)
                {
                    if (over <= 1) modelCtl();   // above 60 kHz the model keeps its own control clock (next())
                    gains (fmt); cr = kCR;
                }
                const int m = std::min (n - i, cr);
                for (int j = 0; j < m; ++j, ++i)
                {
                    next (y);
                    // a model that blew up is dropped before it touches the mix (one bad voice must never silence the rest)
                    if (! (std::isfinite (y[0]) && std::isfinite (y[1]) && std::isfinite (y[2]) && std::isfinite (y[3]))) { live = false; return; }
                    if (fadeStep > 0.0) { fade -= fadeStep; if (fade <= 0.0) { live = false; return; } }
                    const double gg = g * fade * (pg0 + pgStep * i);
                    const double y0 = y[0] * gg, y1 = y[1] * gg, y2 = y[2] * gg, y3 = y[3] * gg;
                    for (int c = 0; c < nc; ++c)
                    {
                        G[0][c] += D[0][c]; double v = y0 * G[0][c];
                        if (wide) { G[1][c] += D[1][c]; G[2][c] += D[2][c]; v += y1 * G[1][c] + y2 * G[2][c]; }
                        B[c][i] += (float) v; Sd[c][i] += (float) (v * send);
                        if (sub) { G[3][c] += D[3][c]; B[c][i] += (float) (y3 * G[3][c]); }
                    }
                    const double a = std::abs (y0) + std::abs (y1) + std::abs (y2) + std::abs (y3);
                    pk = a > pk ? a : pk * pkK;
                    ++t;
                }
                cr -= m;
            }
            if ((t > minT && pk < 2e-5) || t > maxT) live = false;
        }
    };
}
