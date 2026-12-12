#pragma once

// Carrion's six bodies, every sound a physical model:
//  - Wings: a pressure pulse per downstroke (the whump, low and loud on a big wing), a membrane fluttering as a bank of
//    damped modes with a leathery snap where the stroke turns, feathers rustling as many tiny contact grains, the wing
//    pushing air (rush), and the joint of a big wing creaking by stick and slip. The stroke rate follows the size.
//  - Claws: a keratin striker meets a surface's modes (Hertz contact solved implicitly every sample, as in Forged),
//    a footpad presses the ground, and scrapes are friction: asperities caught and let go, with the claw chattering.
//  - Scales: overlapping plates sliding, friction grains pulsing at the rate the scale ridges pass, the body thumping
//    where its coils press, the ground answering (grit, sand, leaves, a water edge).
//  - Chitin: hard tiny contacts with high, quickly damped modes; legs in a gait, a stab, mandibles.
//  - Bone: brittle fracture bursts into bone modes, stick-slip creak at a joint, loose bones rattling.
//  - Flesh: cavity resonances and Minnaert bubbles, viscous noise, tearing as a crackle of small fractures.
// Each voice gives four emitters: main, wide left, wide right and sub (the LFE in 5.1 and 7.1).

#include <new>
#include "CarrionBank.h"

#ifdef CRN_PROBE
namespace crn { inline double probe[16] {}; }
#define CRN_P(i, x) (crn::probe[i] += (x) * (x))
#else
#define CRN_P(i, x) ((void) 0)
#endif

namespace crn
{
    struct Hit   // one layer as triggered (the controls already moved by the layer's Variation)
    {
        int body = 0, kind = 0, action = 0, move = 0;
        double size = 0.5, effort = 0.5, weight = 0.5, wet = 0.0, dist = 0.2, vel = 1.0, lvl = 0.8, pitch = 0.0, az = 0.0;
    };

    // the level of each body, action and kind (or surface) at its default settings, measured offline (the generator is
    // in tests/carrion_test.cpp, "calibrate"), so that every choice alone at its defaults sits near the same loudness
    // (-23 LUFS momentary maximum at Level 80, Distance 20, full velocity, no Hall, Volume 100), its sample peak held
    // at or under 0 dBFS (a very sharp hit would otherwise be pushed hard into the limiter)
    inline double calGain (int body, int action, int kind)
    {
        static const double C[kNumBodies][kMaxActions][kMaxKinds] = {
            // body, action, kind (an action or kind a body does not have is 1)
            {   // Wings
                { 2.6847, 4.2164, 1.4218, 1.4449, 3.3980 },   // Flap
                { 2.1707, 3.2363, 1.2984, 1.3458, 2.4026 },   // Takeoff
                { 1.9759, 2.9025, 1.1394, 1.2098, 2.1217 },   // Hover
                { 3.7043, 5.5484, 3.6762, 4.1595, 5.4931 },   // Glide
                { 2.6571, 3.6046, 1.4884, 1.5302, 1.9139 },   // Land
                { 2.4648, 3.6133, 1.4393, 1.5567, 2.6145 },   // Fly-by
            },
            {   // Claws
                { 7.6305, 0.4530, 0.2870, 0.7737, 4.3729 },   // Step
                { 1.7836, 1.2651, 0.8296, 1.0827, 2.9028 },   // Scrape
                { 2.9621, 0.4032, 0.2529, 0.9130, 3.7326 },   // Scramble
                { 1.7261, 0.3740, 0.2399, 0.6160, 2.5687 },   // Slash
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
            },
            {   // Scales
                { 1.8238, 0.8623, 1.7219, 1.7981, 1.0000 },   // Slither
                { 1.6311, 0.7792, 1.5571, 1.6243, 1.0000 },   // Coil
                { 1.4743, 0.7221, 1.3778, 1.4390, 1.0000 },   // Strike
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
            },
            {   // Chitin
                { 3.0837, 0.6716, 0.4417, 1.3640, 2.6678 },   // Skitter
                { 4.8651, 3.8842, 3.8842, 4.8651, 4.8651 },   // Click
                { 3.8059, 0.1605, 0.1312, 0.4776, 0.9742 },   // Leg stab
                { 2.8909, 2.5152, 2.5152, 2.8909, 2.8909 },   // Mandible
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
            },
            {   // Bone
                { 0.5723, 0.7882, 1.0445, 1.0000, 1.0000 },   // Crack
                { 0.4184, 0.5994, 0.8772, 1.0000, 1.0000 },   // Snap
                { 2.7558, 4.2934, 5.4759, 1.0000, 1.0000 },   // Joint creak
                { 3.0879, 3.0891, 3.0879, 1.0000, 1.0000 },   // Rattle
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
            },
            {   // Flesh
                { 1.8470, 1.5428, 1.2698, 1.0000, 1.0000 },   // Squelch
                { 2.0418, 2.1978, 1.3329, 1.0000, 1.0000 },   // Tear
                { 3.5080, 2.9969, 3.8375, 1.0000, 1.0000 },   // Gore drip
                { 1.2055, 1.1120, 1.2152, 1.0000, 1.0000 },   // Wet impact
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
            },
        };
        return C[clampv (body, 0, kNumBodies - 1)][clampv (action, 0, kMaxActions - 1)][clampv (kind, 0, kMaxKinds - 1)];
    }

    // how a creature's weight scales with Size: dB across the whole range, 0 dB at the middle. Real creatures span
    // far more (a sparrow to a dragon is about 70 dB of weight), which would leave the small ones inaudible beside
    // the big ones, so every model squeezes it to a range that still keeps the contrast.
    inline double szLaw (double size, double dB) { return std::pow (10.0, dB * (clampv (size, 0.0, 1.0) - 0.5) / 20.0); }

    // ---------- mode patterns ----------
    // plate: m^2 + (k / aspect)^2 sorted, with mode shapes at a random drive point (n modes, ratios from 1)
    // Where a body is struck picks its mode shapes; struck near a node of its low modes, it hardly sounds (14 dB quieter
    // for one seed than the next). The shapes are scaled together so their weighted energy (low modes count most) is
    // the typical one, as if struck at a typical point: the mix of modes still changes from hit to hit, the level does not.
    inline void evenShapes (double* shape, const double* ratio, int n, double typical)
    {
        double e = 0.0, wsum = 0.0;
        for (int i = 0; i < n; ++i) { const double w = 1.0 / std::max (1.0, ratio[i] * ratio[i]), s2 = shape[i] * shape[i]; e += w * s2 * s2; wsum += w; }
        if (wsum <= 0.0) return;
        const double g = clampv (std::pow (typical / std::max (1e-9, e / wsum), 0.25), 0.6, 2.5);
        for (int i = 0; i < n; ++i) shape[i] *= g;
    }
    inline int plateRatios (Rng& rng, int want, double* ratio, double* shape, double aspect)
    {
        double r[64], sh[64]; int n = 0;
        const double x0 = rng.range (0.12, 0.45), y0 = rng.range (0.12, 0.45);
        for (int m = 1; m <= 8; ++m) for (int k = 1; k <= 8; ++k)
        {
            r[n] = (m * m + (k / aspect) * (k / aspect)) * (1.0 + 0.015 * rng.sym());
            sh[n] = std::sin (m * kPi * x0) * std::sin (k * kPi * y0); ++n;
        }
        for (int i = 1; i < n; ++i) for (int j = i; j > 0 && r[j] < r[j - 1]; --j) { std::swap (r[j], r[j - 1]); std::swap (sh[j], sh[j - 1]); }
        const int cnt = std::min (want, n);
        for (int i = 0; i < cnt; ++i) { ratio[i] = r[i] / r[0]; shape[i] = sh[i]; }
        evenShapes (shape, ratio, cnt, 0.14);
        return cnt;
    }
    // a free-free beam (a bone, a plank): bending modes plus a few torsional ones
    inline int beamRatios (Rng& rng, int want, double* ratio, double* shape)
    {
        static const double beta[] = { 4.730, 7.853, 10.996, 14.137, 17.279, 20.420, 23.562, 26.704, 29.845, 32.987 };
        double r[24], sh[24]; int n = 0;
        const double u0 = rng.range (0.08, 0.4), tors = rng.range (1.6, 2.6);
        for (int i = 0; i < 10; ++i) { r[n] = (beta[i] / 4.730) * (beta[i] / 4.730) * (1.0 + 0.01 * rng.sym()); sh[n] = std::cos (beta[i] * u0) + 0.3; ++n; }
        for (int i = 1; i <= 6; ++i) { r[n] = tors * i * (1.0 + 0.02 * rng.sym()); sh[n] = 0.45 * std::cos (i * kPi * u0 + 0.4); ++n; }
        for (int i = 1; i < n; ++i) for (int j = i; j > 0 && r[j] < r[j - 1]; --j) { std::swap (r[j], r[j - 1]); std::swap (sh[j], sh[j - 1]); }
        const int cnt = std::min (want, n);
        for (int i = 0; i < cnt; ++i) { ratio[i] = r[i] / r[0]; shape[i] = sh[i]; }
        evenShapes (shape, ratio, cnt, 0.65);
        return cnt;
    }

    // ======================================================================================================
    // SURFACE: what claws, legs, wings and bodies land on. A patch of the surface (its modes), the ground under it
    // (a few low modes: the thump), a striker solved against it, friction, grit and wet.
    // ======================================================================================================
    struct SurfaceInfo { int beam; double f1, eta0, eta1, mass, aspect, lambda, mu, squeal, gritF, gritT, gritRate, lowF, lowT, outG; };
    inline const SurfaceInfo& surfaceInfo (int s)
    {
        static const SurfaceInfo S[5] = {
            // beam  f1    eta0    eta1    mass  aspect lambda  mu    squeal gritF  gritT  gritR lowF lowT  outG
            { 0,   950, 1.2e-2, 9.0e-3, 30.0, 1.35, 8.0e-4, 0.55, 0.15, 4200, 0.006, 0.6, 70, 0.10, 1.0 },   // Stone
            { 1,   330, 1.2e-2, 4.0e-3,  6.0, 1.0,  1.6e-3, 0.45, 0.6,  2200, 0.010, 0.2, 95, 0.22, 1.1 },   // Wood
            { 1,   720, 8.0e-3, 6.0e-3,  2.0, 1.0,  1.0e-3, 0.40, 0.3,  3200, 0.008, 0.1, 140, 0.08, 1.0 },  // Bone
            { 0,   520, 4.0e-4, 3.0e-4,  5.0, 1.5,  3.0e-4, 0.35, 1.0,  5200, 0.020, 0.05, 110, 0.35, 0.3 }, // Metal
            { 0,   160, 1.4e-1, 6.0e-2, 40.0, 1.2,  2.5e-3, 0.65, 0.0,  1300, 0.012, 1.0, 55, 0.07, 1.6 },  // Earth
        };
        return S[clampv (s, 0, 4)];
    }

    struct Surface
    {
        static constexpr int kN = 24;
        static constexpr double kBody = 28.0, kLow = 0.5, kGrit = 30.0;
        Modes<kN> body; Modes<3> low;
        GrainPool<20> grit; BubblePool<12> bub;
        const SurfaceInfo* I = nullptr;
        double sr = 48000.0, dt = 1.0 / 48000.0, nb = 1.0, wet = 0.0, norm = 1.0, lowNorm = 1.0;
        // the striker (a claw, a leg tip): mass, stiffness, Hunt-Crossley damping
        bool active = false, contact = false; double m = 0.01, k = 1e7, lam = 0.0, xs = 0.0, vs = 0.0, dprev = 0.0, e = 0.5;
        // queued strikes: time, speed, mass, contact time
        struct Q { long at; double v, mass, tc; };
        Q q[12]; int nq = 0;
        Pulses pads;
        // friction (a scrape): speed (m/s) and load (N) set from outside each sample
        double fv = 0.0, fN = 0.0; SVF fricBP; StickSlip squeal; double asp = 0.0;
        double chatter = 0.0, chatF = 5000.0;   // a claw's own tick on each caught asperity
        GrainPool<10> claw;

        void init (double rate, int s, double pm, Rng& rng, double wetness)
        {
            sr = rate; dt = 1.0 / sr; nb = std::sqrt (sr / 48000.0); I = &surfaceInfo (s); wet = wetness;
            body.clear(); low.clear();
            double ratio[32], shape[32];
            const int nm = I->beam ? beamRatios (rng, kN, ratio, shape) : plateRatios (rng, kN, ratio, shape, I->aspect);
            const double f1 = I->f1 * pm * rng.range (0.9, 1.1);
            for (int i = 0; i < nm; ++i)
            {
                const double f = f1 * ratio[i];
                const double t60 = clampv (6.9078 / (kPi * f * (I->eta0 + I->eta1 * f / 1000.0)), 0.004, 3.0);
                body.add (sr, f, t60, I->mass * 0.25, shape[i], shape[i] * kTau * f * std::min (1.0, std::sqrt (f / 600.0)));
            }
            static const double lr[3] = { 1.0, 1.73, 2.61 };
            for (int i = 0; i < 3; ++i) low.add (sr, I->lowF * lr[i] * std::sqrt (pm), I->lowT / (1.0 + i), 1.0, 1.0, kTau * I->lowF * lr[i] / (1.0 + 0.5 * i));
            norm = kBody * I->outG; lowNorm = kLow;
            active = contact = false; nq = 0; pads.clear(); grit.clear(); bub.clear(); claw.clear();
            fv = fN = 0.0; fricBP.clear(); squeal.init (sr, 1.0, 0.25); asp = rng.next(); chatter = 0.0;
        }

        void strike (long at, double v, double mass, double tc) { if (nq < 12) q[nq++] = { at, v, mass, tc }; }

        void launch (const Q& s)
        {
            m = std::max (1e-4, s.mass);
            const double vr = 2.0, dmax = std::max (2.5 * dt, s.tc) * vr / 2.94;
            k = 5.0 * m * vr * vr / (4.0 * std::pow (dmax, 2.5));
            e = 0.45; lam = 1.5 * (1.0 - e) / std::max (0.05, s.v);
            xs = -s.v * dt * 1.5; vs = s.v; dprev = 0.0; contact = false; active = true;
        }

        // returns main output; sub, left and right (grit, bubbles) through the references
        inline double tick (long t, Rng& rng, Noise& nz, double Fext, double& sub, double& L, double& R)
        {
            // the next queued strike, when the striker is free
            if (! contact && nq > 0)
            {
                int best = -1; for (int i = 0; i < nq; ++i) if (q[i].at <= t && (best < 0 || q[i].at < q[best].at)) best = i;
                if (best >= 0) { launch (q[best]); q[best] = q[--nq]; }
            }
            Fext += pads.tick (t);
            // friction: asperities caught and let go at speed / spacing, a noisy drag, and a squeal (stick-slip) on wood and metal
            double Ffr = 0.0;
            if (fv > 1e-4 && fN > 0.0)
            {
                asp += fv / I->lambda / sr;
                if (asp >= 1.0)
                {
                    asp -= std::floor (asp); asp -= 0.35 * rng.next();
                    const double J = fN * I->mu * rng.range (0.2, 1.0) * 1.5e-4;
                    body.impulse (J);
                    if (chatter > 0.0 && rng.next() < 0.5) claw.spawn (t, sr, chatF * rng.range (0.85, 1.2), rng.range (1.5, 2.1), rng.range (2.6, 3.4), rng.range (0.002, 0.005), rng.sym() * 0.5, chatter * kGrit * rng.range (0.3, 1.0));
                    if (rng.next() < I->gritRate * 0.08) grit.spawn (t, sr, I->gritF * rng.range (0.6, 1.6), rng.range (1.4, 2.2), rng.range (2.4, 3.6), I->gritT * rng.range (0.5, 1.5), rng.sym(), 0.004 * kGrit * rng.range (0.2, 1.0) * std::sqrt (fN));
                    if (wet > 0.05 && rng.next() < wet * 0.03) bub.spawn (sr, rng.range (0.6e-3, 2.5e-3), 0.01 * kGrit * wet, rng.sym() * 0.6, 1.0);
                }
                fricBP.set (sr, clampv (fv / I->lambda, 300.0, 7000.0), 0.8);
                Ffr = fN * I->mu * 0.25 * nb * fricBP.bp (nz()) * std::pow (std::min (1.0, fv / 0.6), 0.8);
                if (I->squeal > 0.0) { const double sl = squeal.tick (fv * 900.0, rng); if (sl > 0.0) body.impulse (sl * fN * I->squeal * 4e-5); }
            }
            // the striker's contact, solved implicitly against where the striker and the surface will be (Newton with bisection)
            double F = 0.0;
            if (active)
            {
                const double xsP = xs + vs * dt;
                const double xbP = body.dispNext() + body.compliance() * (Fext + Ffr);
                const double alpha = dt * dt / m + std::max (0.0, body.compliance());
                const double D0 = xsP - xbP;
                if (D0 > 0.0)
                {
                    if (! contact) { contact = true; dprev = 0.0; }
                    auto force = [&] (double d) { const double f = k * d * std::sqrt (d) * (1.0 + lam * (d - dprev) * sr); return f > 0.0 ? f : 0.0; };
                    double lo = 0.0, hi = D0, d = D0 * 0.5;
                    for (int it = 0; it < 12; ++it)
                    {
                        const double gd = d - D0 + alpha * force (d);
                        if (gd > 0.0) hi = d; else lo = d;
                        const double sq = std::sqrt (d), fd = k * (1.5 * sq * (1.0 + lam * (d - dprev) * sr) + d * sq * lam * sr);
                        double dn = d - gd / (1.0 + alpha * std::max (0.0, fd));
                        if (! (dn > lo && dn < hi)) dn = 0.5 * (lo + hi);
                        if (std::abs (dn - d) < 1e-13) { d = dn; break; }
                        d = dn;
                    }
                    F = force (d) * (1.0 + 0.25 * nz());
                    dprev = d;
                }
                else if (contact)
                {
                    contact = false; active = false;
                    // the hit throws grit and, wet, a splash
                    const int ng = (int) (I->gritRate * 4.0 * rng.next());
                    for (int i = 0; i < ng; ++i) grit.spawn (t + i, sr, I->gritF * rng.range (0.6, 1.7), rng.range (1.4, 2.2), rng.range (2.4, 3.6), I->gritT * rng.range (0.5, 1.5), rng.sym(), 0.006 * kGrit * rng.range (0.2, 1.0));
                    if (wet > 0.05) { const int nbub = 1 + (int) (wet * 5.0 * rng.next()); for (int i = 0; i < nbub; ++i) bub.spawn (sr, rng.range (0.8e-3, 3.5e-3), 0.02 * kGrit * wet * rng.range (0.4, 1.0), rng.sym() * 0.7, 1.0); }
                }
                vs += -F / m * dt; xs += vs * dt;
                if (! std::isfinite (xs) || ! std::isfinite (vs)) { xs = -1.0; vs = 0.0; active = contact = false; F = 0.0; }
            }
            const double Ftot = F + Fext + Ffr;
            const double ob = body.tick (Ftot) * norm;
            sub = low.tick (F + Fext) * lowNorm;
            double gl, gr, bl, br, cl, crr; grit.tick (t, gl, gr); bub.tick (bl, br); claw.tick (t, cl, crr);
            L = gl + bl + cl; R = gr + br + crr;
            return ob + (cl + crr) * 0.5;
        }
        bool busy() const { return active || nq > 0; }
    };

    // ======================================================================================================
    // WINGS
    // ======================================================================================================
    struct WingKind { double rateMul, whump, membrane, feather, flutF, flutT60, snap, creak, rush; };
    inline const WingKind& wingKind (int k)
    {
        static const WingKind W[5] = {
            // rate  whump membr feath flutF  flutT  snap  creak rush
            { 1.00, 1.0,  1.0,  0.0,  150,  0.18,  1.0,  1.0,  1.0 },   // Dragon membrane
            { 1.15, 0.55, 1.0,  0.0,  430,  0.07,  0.8,  0.25, 0.7 },   // Bat leather
            { 0.90, 0.9,  0.0,  1.0,  600,  0.05,  0.25, 0.55, 1.0 },   // Great feather (griffin, roc)
            { 0.85, 0.7,  0.0,  1.0,  900,  0.04,  0.2,  0.1,  0.8 },   // Crow feather
            { 1.60, 0.25, 0.35, 0.5, 2200,  0.02,  0.1,  0.0,  0.5 },   // Moth / fae
        };
        return W[clampv (k, 0, 4)];
    }
    // strokes a second: about 13 for a sparrow, 1.3 for the biggest dragon; faster with effort
    inline double strokeRate (int kind, double size, double effort)
    {
        return 13.0 * std::pow (0.1, clampv (size, 0.0, 1.0)) * wingKind (kind).rateMul * (0.88 + 0.24 * clampv (effort, 0.0, 1.0));
    }

    struct Wings
    {
        enum Act { aFlap = 0, aTakeoff, aHover, aGlide, aLand, aFlyby };
        static constexpr double kWhump = 710.0, kRush = 1.4, kMem = 9.0, kSnap = 2.0, kCreak = 1.2, kFea = 30.0, kSwish = 1.0, kTurb = 2.0, kMemHit = 0.2;
        const WingKind* K = nullptr;
        double sr = 48000.0, nb = 1.0, fs = 2.0, A = 1.0, Aj = 1.0, size = 0.5, effort = 0.5, weight = 0.5, wet = 0.0, pm = 1.0;
        double ph = 0.0, rate = 2.0, rateT = 2.0, Acur = 0.0, Atgt = 0.0, dA = 0.0, gSize = 1.0, gDist = 1.0;
        int act = 0, strokes = 0, nStrokes = 1; bool flapping = true, released = false, stopAtTop = false, impactDone = false;
        double distMul = 1.0, distT = 1.0, dDist = 0.0;
        long t = 0, impactAt = -1, endAt = 0, stopT = 0, relT = 0;
        Modes<2> air; Pulses whumpP; double whumpAmp = 1.0, fw = 60.0;
        Modes<20> mem; SVF memBP; double memAmt = 0.0;
        SVF snapBP; double snapEnv = 0.0, snapAmp = 0.0;
        GrainPool<24> fea; double feaRate = 0.0; double feaF = 4000.0;
        SVF rushBP, swishBP; double rushAmt = 1.0;
        Modes<6> bone; StickSlip creak; double creakAmt = 0.0;
        Surface ground; bool useGround = false;
        double glideLfoPh[3] {}, luffRate = 5.0;
        BubblePool<10> drops;
        double outG = 1.0;

        void init (const Hit& h, double rate_, Rng& rng, double& lenSec)
        {
            sr = rate_; nb = std::sqrt (sr / 48000.0); t = 0; K = &wingKind (h.kind); act = h.action;
            memBP.clear(); snapBP.clear(); rushBP.clear(); swishBP.clear();   // a voice slot is reused: no state from the last sound
            size = h.size; effort = h.effort; weight = h.weight; wet = h.wet; pm = std::pow (2.0, h.pitch / 12.0);
            fs = strokeRate (h.kind, size, effort) * std::pow (pm, 0.25);
            A = (0.55 + 0.45 * effort) * (0.45 + 0.55 * h.vel);
            const double fsz = std::pow (2.0, (0.5 - size) * 3.0);
            // air loading on the wing: the whump
            fw = 300.0 * std::pow (25.0 / 300.0, size) * std::pow (2.0, (0.5 - weight) * 0.5) * pm;
            air.clear(); air.add (sr, fw, 3.0 / fw, 1.0, 1.0, kTau * fw); air.add (sr, fw * 2.3, 1.5 / fw, 1.0, 0.4, kTau * fw * 2.3 * 0.3);
            whumpP.clear();
            whumpAmp = K->whump * (0.2 + 0.8 * size) * (0.6 + 0.4 * weight) * 0.35;
            gSize = 0.35 + 0.65 * size;
            // the membrane
            mem.clear(); memAmt = K->membrane;
            if (memAmt > 0.0)
            {
                double ratio[24], shape[24];
                const int nm = plateRatios (rng, 20, ratio, shape, 1.45);
                const double f1 = K->flutF * fsz * pm * rng.range (0.92, 1.08);
                for (int i = 0; i < nm; ++i)
                {
                    const double f = f1 * ratio[i];
                    mem.add (sr, f, K->flutT60 * std::pow (f1 / f, 0.4) * (0.7 + 0.6 * (1.0 - wet)), 0.05, shape[i], shape[i] * kTau * f);
                }
            }
            memBP.set (sr, K->flutF * fsz * pm * 2.0, 0.7);
            snapBP.set (sr, 2300.0 * std::pow (fsz, 0.5) * pm, 1.2); snapEnv = 0.0;
            // feathers
            fea.clear(); feaF = 5200.0 * std::pow (2.0, (0.4 - size) * 1.2) * pm;
            feaRate = K->feather * (120.0 + 380.0 * (1.0 - size));
            // air pushed by the wing
            rushBP.set (sr, 520.0 * std::pow (fsz, 0.7) * pm, 0.6); swishBP.set (sr, 1900.0 * std::pow (fsz, 0.5) * pm, 0.9);
            rushAmt = K->rush;
            // the joint
            bone.clear(); creakAmt = K->creak * sstep ((size - 0.4) / 0.45);
            {
                double ratio[16], shape[16]; const int nm = beamRatios (rng, 6, ratio, shape);
                const double f1 = 330.0 * std::pow (fsz, 0.5) * pm;
                for (int i = 0; i < nm; ++i) bone.add (sr, f1 * ratio[i], 0.05, 0.5, shape[i], shape[i] * kTau * f1 * ratio[i]);
            }
            creak.init (sr, 260.0, 0.35);
            useGround = act == aTakeoff || act == aLand;
            if (useGround) ground.init (sr, 0, pm, rng, wet);
            for (auto& p : glideLfoPh) p = rng.next();
            luffRate = rng.range (4.0, 7.0) * std::pow (fsz, 0.3);
            drops.clear();
            // the action's shape
            flapping = act != aGlide; released = false; stopAtTop = false; impactDone = false; impactAt = -1;
            ph = 0.78; rate = rateT = fs; strokes = 0; distMul = distT = 1.0; dDist = 0.0;
            Acur = 0.0; Atgt = A; Aj = 1.0;
            switch (act)
            {
                case aFlap:    nStrokes = 1; ph = 0.82; Acur = A; lenSec = 1.0 / fs + 0.9; break;
                case aTakeoff: nStrokes = 4 + (int) std::lround (3.0 * effort); Acur = 0.7 * A; rate = fs * 1.15;
                               lenSec = nStrokes / fs + 1.2;
                               ground.pads.add ((long) (0.02 * sr), 0.02 + 0.05 * size, 9.81 * creatureMass() * 2.5, sr);
                               for (int i = 0; i < 3; ++i) ground.strike ((long) ((0.03 + 0.012 * i) * sr), 0.6 + effort, 0.03 * szLaw (size, 24.0), 0.0003);
                               break;
                case aHover:   nStrokes = 1 << 30; Acur = A; lenSec = 3.0; break;
                case aGlide:   nStrokes = 0; Acur = 0.0; lenSec = 3.0; break;
                case aLand:    nStrokes = 3 + (int) std::lround (effort); rate = fs * 1.2; Acur = A; distMul = distT = 2.2;
                               impactAt = (long) ((nStrokes / (fs * 1.2) + 0.12 / fs) * sr); lenSec = (double) impactAt / sr + 1.2; break;
                default:       nStrokes = 4 + (int) std::lround (2.0 * effort); Acur = A; lenSec = nStrokes / fs + 0.6; break;   // fly-by
            }
            endAt = (long) (lenSec * sr);
            outG = calGain (bWings, act, h.kind);
        }
        double creatureMass() const { return 2.0 * szLaw (size, 30.0) * (0.5 + weight); }
        double passSeconds() const { return act == aFlyby ? nStrokes / fs : (act == aHover || act == aGlide ? 3.0 / (0.6 + 0.8 * effort) : (double) endAt / sr); }
        double loopPeriod() const { return act == aHover ? 1.0 / rate : 0.0; }
        void release() { if (released) return; released = true; relT = t; if (act == aHover) stopAtTop = true; else if (act == aGlide) Atgt = 0.0; }
        bool done() const
        {
            if (act == aHover) return released && ! flapping && t > stopT + (long) (0.9 * sr);
            if (act == aGlide) return released && Acur < 1e-3 && t > relT + (long) (0.3 * sr);
            return t > endAt;
        }

        void ctl (Rng& rng)
        {
            const double tau = (double) t / sr;
            if (act == aTakeoff)
            {
                const double p = clampv (strokes / 2.0 + ph * 0.5, 0.0, 1.0);
                Atgt = A * (0.7 + 0.3 * sstep (p));
                rateT = fs * (1.15 - 0.15 * clampv (strokes / 3.0, 0.0, 1.0));
                distT = 1.0 + 2.2 * sstep ((strokes - 1.5) / std::max (1.0, nStrokes - 1.5));
            }
            else if (act == aLand)
            {
                distT = 1.0 + 1.2 * (1.0 - sstep ((double) t / std::max (1.0, (double) impactAt)));
                Atgt = A;
                if (! impactDone && impactAt >= 0 && t >= impactAt)
                {
                    impactDone = true; flapping = false;
                    const double M = creatureMass();
                    ground.pads.add (t, 0.03 + 0.06 * size, 9.81 * M * (3.0 + 3.0 * effort), sr);
                    ground.pads.add (t + (long) (0.12 * sr), 0.04 + 0.05 * size, 9.81 * M * 1.2, sr);
                    for (int i = 0; i < 4; ++i) ground.strike (t + (long) ((0.004 + 0.011 * i) * sr), 0.8 + effort, 0.03 * szLaw (size, 24.0), 0.0003);
                    snapEnv = 1.0; snapAmp = 0.7 * K->snap; mem.impulse (0.002 * kMemHit * A * K->snap * (0.3 + size));
                    for (int i = 0; i < 30; ++i) if (feaRate > 0.0) fea.spawn (t + i, sr, feaF * rng.range (0.6, 1.4), rng.range (1.5, 2.2), rng.range (2.5, 3.4), rng.range (0.002, 0.008), rng.sym(), 0.02 * kFea * rng.range (0.2, 1.0));
                }
            }
            else if (act == aGlide)
            {
                if (! released) Atgt = A * 0.8;
            }
            else if (act == aHover || act == aFlyby) Atgt = A * Aj;
            // envelope and distance glide toward their targets over a control period
            const double aCoef = act == aGlide && released ? 1.0 - std::exp (-kCR / (0.18 * sr)) : 1.0 - std::exp (-kCR / (0.05 * sr));
            dA = (Acur + (Atgt - Acur) * aCoef - Acur) / kCR;
            const double dCoef = 1.0 - std::exp (-kCR / (0.25 * sr));
            dDist = (distMul + (distT - distMul) * dCoef - distMul) / kCR;
            gDist = std::pow (std::max (1.0, distMul), -0.8);
            rate += (rateT - rate) * (1.0 - std::exp (-kCR / (0.3 * sr)));
            (void) tau;
        }

        inline void tick (Rng& rng, Noise& nz, double* y)
        {
            Acur += dA; distMul += dDist;
            double whumpF = 0.0, rush = 0.0, memF = 0.0, sw = 0.0, mainX = 0.0;
            double s = 0.0, w = 0.0;   // stroke position and speed (positive on the downstroke)
            if (flapping)
            {
                const double prev = ph;
                ph += rate / sr;
                if (prev < 0.5 && ph >= 0.5) mem.impulse (0.0006 * kMemHit * Acur * K->snap * (0.3 + size));   // the bottom turn, a softer snap
                if (ph >= 1.0)
                {
                    ph -= 1.0;
                    if (stopAtTop || (act != aHover && strokes >= nStrokes)) { flapping = false; stopT = t; }
                    else
                    {
                        ++strokes;
                        // the top turn: the membrane snaps taut and the downstroke starts with its pressure pulse
                        snapEnv = 1.0; snapAmp = Acur * K->snap;
                        mem.impulse (0.0015 * kMemHit * Acur * K->snap * (0.3 + size));
                        whumpP.add (t, 1.25 / fw, Acur * whumpAmp, sr);
                        if (act == aHover || act == aFlyby) Aj = 1.0 + 0.1 * rng.sym();
                        if (wet > 0.05) for (int i = 0; i < 1 + (int) (wet * 4.0); ++i) drops.spawn (sr, rng.range (0.8e-3, 2.5e-3), 0.015 * wet, rng.sym(), 1.0);
                    }
                }
                if (flapping)
                {
                    s = std::sin (kTau * ph); w = s;   // downstroke for ph in [0, 0.5)
                    const double down = s > 0.0 ? s : 0.25 * s;   // the upstroke moves less air: the wing is folded
                    rush = std::abs (down) * std::sqrt (std::abs (down));
                }
            }
            if (act == aGlide)
            {
                for (int i = 0; i < 3; ++i) { glideLfoPh[i] += (0.13 + 0.21 * i) / sr; if (glideLfoPh[i] >= 1.0) glideLfoPh[i] -= 1.0; }
                const double lfo = 0.6 + 0.25 * std::sin (kTau * glideLfoPh[0]) + 0.15 * std::sin (kTau * glideLfoPh[1]);
                rush = 0.55 * lfo;
                glideLfoPh[2] += luffRate / sr - 0.21 / sr;   // the trailing edge luffing
                const double luff = std::pow (std::max (0.0, std::sin (kTau * glideLfoPh[2] * 7.0)), 4.0);
                memF = (0.2 + 0.8 * luff);
                w = 0.35 * lfo;
            }
            const double nzb = nz() * nb;
            // the wing pushing air: broadband rush, and (feathers) a brighter swish
            const double rushN = rushBP.bp (nzb) * rush * Acur * rushAmt * gSize * kRush;
            mainX += rushN;
            if (K->feather > 0.0) { sw = swishBP.bp (nz() * nb) * w * w * Acur * K->feather * gSize * kSwish; mainX += sw; }
            // the membrane, driven by the turbulent air on it and by the turns
            double om = 0.0;
            if (memAmt > 0.0)
            {
                const double turb = memBP.bp (nz() * nb) * (std::abs (w) + memF) * Acur * memAmt;
                om = mem.tick (turb * kTurb * (0.3 + size)) * kMem;
            }
            // the snap where the stroke turns
            double sn = 0.0;
            if (snapEnv > 1e-4) { sn = snapBP.bp (nz() * nb) * snapEnv * snapAmp * gSize * kSnap; snapEnv *= std::exp (-1.0 / (0.006 * sr)); }
            // feathers: many tiny contacts while the wing moves
            if (feaRate > 0.0 && rng.next() < feaRate * std::abs (w) * Acur / sr)
                fea.spawn (t, sr, feaF * rng.range (0.55, 1.6), rng.range (1.5, 2.2), rng.range (2.5, 3.4), rng.range (0.0015, 0.007) * (0.6 + size), rng.sym(), 0.025 * kFea * gSize * rng.range (0.2, 1.0) * Acur);
            double fl, fr; fea.tick (t, fl, fr);
            // the joint creaking under load
            double ob = 0.0;
            if (creakAmt > 0.0)
            {
                const double sl = creak.tick (std::abs (w) * Acur * creakAmt, rng);
                if (sl > 0.0) bone.impulse (sl * creakAmt * 0.019);
                ob = bone.tick (0.0) * kCreak;
            }
            // the whump
            whumpF = whumpP.tick (t);
            const double wh = air.tick (whumpF) * kWhump;
            double gsub = 0.0, gl = 0.0, gr = 0.0, gm = 0.0;
            if (useGround) gm = ground.tick (t, rng, nz, 0.0, gsub, gl, gr);
            double dl, dr; drops.tick (dl, dr);
            CRN_P (0, rushN); CRN_P (1, sw); CRN_P (2, om); CRN_P (3, sn); CRN_P (4, fl + fr); CRN_P (5, ob); CRN_P (6, wh); CRN_P (7, gm + gsub);
            const double main = mainX + om + sn + ob + gm + (fl + fr) * 0.3;
            const double wg = outG * gDist;
            y[0] = (main - gm) * wg + gm * outG;
            y[1] = (fl * 0.7 + dl + om * 0.3) * wg + gl * outG;
            y[2] = (fr * 0.7 + dr - om * 0.3) * wg + gr * outG;
            y[3] = wh * wg + gsub * outG;
            ++t;
        }
    };

    // ======================================================================================================
    // CLAWS
    // ======================================================================================================
    struct Claws
    {
        enum Act { aStep = 0, aScrape, aScramble, aSlash };
        Surface S;
        double sr = 48000.0, nb = 1.0, size = 0.5, effort = 0.5, weight = 0.5, pm = 1.0, M = 1.0, mc = 0.01, tc = 3e-4, fk = 5000.0;
        int act = 0; long t = 0, endAt = 0; bool released = false;
        // the current scrape: start, length, top speed, load
        long scStart = -1, scLen = 0; double scV = 0.0, scN = 0.0;
        double nextEv = 0.0;   // scramble: seconds to the next footfall
        SVF airBP; double airEnv = 0.0;
        double outG = 1.0;

        void init (const Hit& h, double rate, Rng& rng, double& lenSec)
        {
            sr = rate; nb = std::sqrt (sr / 48000.0); t = 0; act = h.action; released = false;
            airBP.clear(); airEnv = 0.0;
            size = h.size; effort = h.effort; weight = h.weight; pm = std::pow (2.0, h.pitch / 12.0);
            S.init (sr, h.kind, pm, rng, h.wet);
            M = szLaw (size, 30.0) * (0.5 + weight);                       // the creature's weight (squeezed, see szLaw)
            mc = 0.02 * szLaw (size, 24.0) * (0.6 + 0.8 * weight);         // one claw's share of it
            tc = 0.00022 * (1.0 + size);
            fk = 6500.0 * std::pow (2.0, -size * 1.6) * pm;
            S.chatter = 0.012 * (0.4 + 0.6 * effort); S.chatF = fk;
            const double v = (0.4 + 2.6 * effort) * (0.4 + 0.6 * h.vel);
            scStart = -1; nextEv = 0.0;
            switch (act)
            {
                case aStep:
                {
                    S.pads.add (0, 0.006 + 0.04 * size, 9.81 * M * (1.0 + 2.0 * effort) * 0.5, sr);
                    const int nc = 3 + (int) (rng.next() * 2.0);
                    for (int i = 0; i < nc; ++i) S.strike ((long) ((0.002 + i * rng.range (0.004, 0.014) * (1.0 + size)) * sr), v * rng.range (0.7, 1.1), mc, tc);
                    scrape ((long) (0.03 * sr), 0.04 + 0.05 * rng.next(), 0.25 * (0.5 + effort), M * 9.81 * 0.3);
                    lenSec = 0.9; break;
                }
                case aScrape:
                {
                    S.strike (0, v * 0.6, mc, tc);
                    const double D = 0.3 + 0.45 * size + 0.3 * (1.0 - effort);
                    scrape ((long) (0.005 * sr), D, 0.3 + 1.7 * effort, M * 9.81 * 0.35 * (0.5 + weight));
                    lenSec = D + 0.8; break;
                }
                case aScramble: lenSec = 3.0; break;
                default:   // slash: the swipe through the air, then three claws raking the surface
                {
                    airBP.set (sr, 700.0, 2.0); airEnv = 1.0;
                    for (int i = 0; i < 3; ++i) S.strike ((long) ((0.09 + 0.006 * i * (1.0 + size)) * sr), v * 1.3, mc, tc);
                    scrape ((long) (0.092 * sr), 0.12 + 0.1 * size, 2.5 + 2.0 * effort, M * 9.81 * 0.5);
                    lenSec = 1.0; break;
                }
            }
            endAt = (long) (lenSec * sr);
            outG = calGain (bClaws, act, h.kind);
        }
        void scrape (long at, double len, double v, double N) { scStart = at; scLen = std::max (1L, (long) (len * sr)); scV = v; scN = N; }
        double passSeconds() const { return act == aScramble ? 3.0 / (0.6 + 0.8 * effort) : (double) endAt / sr; }
        double loopPeriod() const { return 0.0; }
        void release() { released = true; endAt = t + (long) (0.6 * sr); }
        bool done() const { return act == aScramble ? (released && t > endAt) : t > endAt; }

        void ctl (Rng& rng)
        {
            if (act == aScramble && ! released)
            {
                nextEv -= (double) kCR / sr;
                while (nextEv <= 0.0)
                {
                    const double rate = (5.0 + 11.0 * effort) * (1.3 - 0.7 * size);
                    nextEv += rng.expo (rate) * 0.6 + 0.4 / rate;
                    const long at = t + (long) (rng.next() * kCR);
                    S.strike (at, (0.5 + 2.2 * effort) * rng.range (0.6, 1.1), mc, tc);
                    S.pads.add (at, 0.006 + 0.03 * size, 9.81 * M * (0.4 + 0.8 * effort) * rng.range (0.4, 1.0), sr);
                    if (rng.next() < 0.35 && (scStart < 0 || t > scStart + scLen)) scrape (at + (long) (0.01 * sr), rng.range (0.06, 0.16), (0.3 + 1.2 * effort) * rng.range (0.6, 1.2), M * 9.81 * 0.3);
                }
            }
            // the scrape's speed: up and down like a hand drawn across
            if (scStart >= 0 && t >= scStart && t < scStart + scLen)
            {
                const double p = (double) (t - scStart) / (double) scLen;
                S.fv = scV * std::pow (std::sin (kPi * p), 0.7); S.fN = scN;
            }
            else { S.fv = 0.0; S.fN = 0.0; }
            if (act == aSlash && airEnv > 0.0)
            {
                const double p = clampv ((double) t / (0.13 * sr), 0.0, 1.0);
                airBP.set (sr, (700.0 + 1900.0 * std::sin (kPi * p)) * pm, 2.0);
            }
        }

        inline void tick (Rng& rng, Noise& nz, double* y)
        {
            double sub, L, R;
            double o = S.tick (t, rng, nz, 0.0, sub, L, R);
            if (act == aSlash && airEnv > 1e-4)
            {
                const double p = (double) t / (0.13 * sr);
                const double env = p < 1.0 ? std::pow (std::sin (kPi * p), 2.0) : 0.0;
                o += airBP.bp (nz() * nb) * env * (0.2 + effort) * effort * 0.12;
                if (p >= 1.0) airEnv = 0.0;
            }
            CRN_P (0, o); CRN_P (1, L + R); CRN_P (2, sub);
            y[0] = o * outG; y[1] = L * outG; y[2] = R * outG; y[3] = sub * outG;
            ++t;
        }
    };

    // ======================================================================================================
    // SCALES
    // ======================================================================================================
    struct ScaleGround { double fc, q, ridgeGrain, grainF, grainT, leaf, water, sandHiss, surf; };
    inline const ScaleGround& scaleGround (int k)
    {
        static const ScaleGround G[4] = {
            //  fc     q    ridge  grainF grainT leaf water sand surf
            { 3200, 0.9, 0.35, 5200, 0.004, 0.0, 0.0, 0.0, 0 },   // Stone
            { 5200, 0.5, 0.15, 8000, 0.0015, 0.0, 0.0, 1.0, 4 },  // Sand
            { 2600, 0.7, 0.25, 3200, 0.014, 1.0, 0.0, 0.2, 4 },   // Leaves
            { 1300, 0.6, 0.10, 2000, 0.006, 0.0, 1.0, 0.0, 4 },   // Water edge
        };
        return G[clampv (k, 0, 3)];
    }

    struct Scales
    {
        enum Act { aSlither = 0, aCoil, aStrike };
        const ScaleGround* G = nullptr;
        Surface S;
        double sr = 48000.0, nb = 1.0, size = 0.5, effort = 0.5, weight = 0.5, wet = 0.0, pm = 1.0, M = 1.0;
        double sp = 0.01, v0 = 0.5, v = 0.0, Tb = 1.0, phR = 0.0, phB = 0.0, squeeze = 0.0, fsz = 1.0;
        int act = 0; long t = 0, endAt = 0, relAt = -1; bool released = false;
        SVF fricBP, hissBP, airBP; OnePole slosh;
        GrainPool<24> gr; BubblePool<16> bub;
        Modes<10> plates; StickSlip rub;
        double lastHalf = 0.0; int thumps = 0;
        double outG = 1.0;

        void init (const Hit& h, double rate, Rng& rng, double& lenSec)
        {
            sr = rate; nb = std::sqrt (sr / 48000.0); t = 0; act = h.action; released = false; relAt = -1;
            fricBP.clear(); hissBP.clear(); airBP.clear(); slosh.y = 0.0;
            G = &scaleGround (h.kind);
            size = h.size; effort = h.effort; weight = h.weight; wet = std::max (h.wet, G->water * 0.7); pm = std::pow (2.0, h.pitch / 12.0);
            fsz = std::pow (2.0, (0.5 - size));
            S.init (sr, (int) G->surf, pm, rng, wet);
            M = szLaw (size, 30.0) * (0.5 + weight);
            sp = 0.002 * std::pow (40.0, size);                           // scale spacing: 2 mm to 8 cm
            v0 = (0.15 + 1.4 * effort) * (0.5 + 0.5 * h.vel);
            Tb = (0.5 + 1.6 * size) / (0.6 + 0.8 * effort);
            fricBP.set (sr, G->fc * std::pow (fsz, 0.6) * pm, G->q);
            hissBP.set (sr, 7000.0 * pm, 0.5);
            slosh.setHz (sr, 500.0 * pm);
            gr.clear(); bub.clear();
            plates.clear();
            {
                double ratio[16], shape[16]; const int nm = plateRatios (rng, 10, ratio, shape, 1.2);
                const double f1 = 1100.0 * fsz * pm;
                for (int i = 0; i < nm; ++i) plates.add (sr, f1 * ratio[i], 0.03, 0.01, shape[i], shape[i] * kTau * f1 * ratio[i]);
            }
            rub.init (sr, 1.0 / sp * 0.6, 0.3);
            phR = rng.next(); phB = rng.next(); v = 0.0; squeeze = 0.0; lastHalf = std::floor (phB * 2.0); thumps = 0;
            switch (act)
            {
                case aSlither: lenSec = 3.0; break;
                case aCoil:    lenSec = 1.4 + 1.4 * size + 0.8; break;
                default:       lenSec = 0.9; airBP.set (sr, 600.0, 1.5);
                               S.pads.add ((long) (0.16 * sr), 0.025 + 0.05 * size, 9.81 * M * (2.0 + 3.0 * effort), sr);
                               break;
            }
            endAt = (long) (lenSec * sr);
            outG = calGain (bScales, act, h.kind);
        }
        double passSeconds() const { return act == aSlither ? 3.0 / (0.6 + 0.8 * effort) : (double) endAt / sr; }
        double loopPeriod() const { return 0.0; }
        void release() { if (! released) { released = true; relAt = t; endAt = t + (long) (1.0 * sr); } }
        bool done() const { return act == aSlither ? (released && t > endAt) : t > endAt; }

        void ctl (Rng& rng)
        {
            const double tau = (double) t / sr;
            double vt = 0.0;
            if (act == aSlither)
            {
                const double in = sstep (tau / 0.35);
                const double out = released ? 1.0 - sstep ((double) (t - relAt) / (0.5 * sr)) : 1.0;
                vt = v0 * (0.75 + 0.25 * std::sin (kTau * phB)) * in * out;
                squeeze = 0.0;
            }
            else if (act == aCoil)
            {
                const double D = 1.4 + 1.4 * size, p = tau / D;
                vt = v0 * 1.1 * (p < 1.0 ? std::pow (std::sin (kPi * p), 0.8) : 0.0);
                squeeze = sstep (p * 1.2);
                if (thumps < 3 && p > 0.2 + 0.3 * thumps && rng.next() < 0.2)
                { S.pads.add (t, 0.05 + 0.08 * size, 9.81 * M * 5.0 * (0.6 + 0.6 * effort), sr); ++thumps; }
                if (thumps < 4 && p >= 1.0) { S.pads.add (t, 0.06 + 0.1 * size, 9.81 * M * 6.0, sr); thumps = 4; }
            }
            else
            {
                const double p = tau / 0.15;
                vt = 3.5 * (0.5 + effort) * (p < 1.0 ? sstep (p / 0.15) * (1.0 - sstep ((p - 0.6) / 0.4)) : 0.0);
                const double q = clampv (tau / 0.18, 0.0, 1.0);
                airBP.set (sr, (500.0 + 1400.0 * std::sin (kPi * q)) * pm, 1.5);
            }
            v = vt;
            phB += (double) kCR / sr / Tb;
            if (phB >= 1.0) phB -= 1.0;
            // the body presses down twice per wave: a thump where the coil lands
            const double half = std::floor (phB * 2.0);
            if (act == aSlither && half != lastHalf && v > 0.02 && rng.next() < 0.7)
                S.pads.add (t, 0.06 + 0.12 * size, 9.81 * M * 2.8 * (0.4 + weight) * rng.range (0.5, 1.0) * (v / std::max (0.05, v0)), sr);
            lastHalf = half;
            S.fv = v * 0.15; S.fN = M * 9.81 * 0.05;
        }

        inline void tick (Rng& rng, Noise& nz, double* y)
        {
            // ridges passing: the friction noise pulses at v / spacing, each ridge may catch a grain
            const double prev = phR;
            phR += v / sp / sr;
            const double ridge = 0.5 + 0.5 * std::cos (kTau * phR);
            const double r6 = ridge * ridge * ridge; const double mod = 0.5 + 0.5 * r6 * r6;
            if (phR >= 1.0)
            {
                phR -= std::floor (phR);
                if (rng.next() < G->ridgeGrain) gr.spawn (t, sr, G->grainF * pm * rng.range (0.6, 1.5), rng.range (1.4, 2.2), rng.range (2.4, 3.6), G->grainT * rng.range (0.6, 1.4), rng.sym() * 0.8, 0.06 * rng.range (0.3, 1.0) * std::min (1.5, v / 0.5 + 0.2));
                if (G->leaf > 0.0 && rng.next() < 0.12 * G->leaf)
                    for (int i = 0; i < 3; ++i) gr.spawn (t + i * 7, sr, 1800.0 * rng.range (0.7, 2.4) * pm, rng.range (1.3, 1.9), rng.range (2.2, 3.0), rng.range (0.008, 0.025), rng.sym(), 0.1 * rng.range (0.4, 1.0));
                if (wet > 0.05 && rng.next() < 0.25 * wet) bub.spawn (sr, rng.range (1.0e-3, 4.5e-3) * std::pow (fsz, -0.4), 0.1 * wet, rng.sym() * 0.7, 1.0);
            }
            (void) prev;
            const double vv = std::min (2.0, v);
            const double speedAmp = std::pow (vv, 0.8);
            double o = fricBP.bp (nz() * nb) * mod * speedAmp * 0.7 * (0.4 + size * 0.6);
            if (G->sandHiss > 0.0) o += hissBP.bp (nz() * nb) * speedAmp * G->sandHiss * 0.4 * (0.6 + 0.4 * mod);
            if (G->water > 0.0) o += slosh.lp (nz() * nb) * speedAmp * G->water * 0.7;
            // scales rubbing on scales (a coil tightening): stick and slip into the plates
            double op = 0.0;
            if (squeeze > 0.01) { const double sl = rub.tick (v * squeeze, rng); if (sl > 0.0) plates.impulse (sl * squeeze * 1.25e-3); }
            op = plates.tick (0.0) * 0.6;
            if (act == aStrike)
            {
                const double tau = (double) t / sr, q = tau / 0.18;
                if (q < 1.0) o += airBP.bp (nz() * nb) * std::pow (std::sin (kPi * q), 2.0) * (0.3 + effort) * 0.6;
            }
            double sub, L, R; const double os = S.tick (t, rng, nz, 0.0, sub, L, R);
            double gl, grr, bl, br; gr.tick (t, gl, grr); bub.tick (bl, br);
            CRN_P (0, o); CRN_P (1, op); CRN_P (2, os); CRN_P (3, sub); CRN_P (4, gl + grr); CRN_P (5, bl + br);
            y[0] = (o + op + os) * outG;
            y[1] = (gl + bl + L + o * 0.25) * outG;
            y[2] = (grr + br + R - o * 0.25) * outG;
            y[3] = sub * outG;
            ++t;
        }
    };

    // ======================================================================================================
    // CHITIN
    // ======================================================================================================
    struct Chitin
    {
        enum Act { aSkitter = 0, aClick, aStab, aMandible };
        Surface S;
        double sr = 48000.0, nb = 1.0, size = 0.5, effort = 0.5, weight = 0.5, wet = 0.0, pm = 1.0, fsh = 6000.0, ml = 0.001, vleg = 1.0;
        int act = 0; long t = 0, endAt = 0; bool released = false;
        GrainPool<32> sh;
        double gaitPh = 0.0, gaitRate = 5.0; int group = 0;
        long legAt[8] {}; bool legDue[8] {};
        Modes<8> jaw; StickSlip rub; long clackNext = 0; int clacks = 0, nClacks = 0; double clackPer = 0.04;
        SVF tickHP; double tickEnv = 0.0;
        BubblePool<8> bub;
        double outG = 1.0;

        void init (const Hit& h, double rate, Rng& rng, double& lenSec)
        {
            sr = rate; nb = std::sqrt (sr / 48000.0); t = 0; act = h.action; released = false;
            tickHP.clear();
            size = h.size; effort = h.effort; weight = h.weight; wet = h.wet; pm = std::pow (2.0, h.pitch / 12.0);
            S.init (sr, h.kind, pm, rng, wet);
            fsh = 7000.0 * std::pow (2.0, -(size - 0.3) * 2.2) * pm;
            ml = 0.01 * szLaw (size, 24.0) * (0.6 + 0.8 * weight);
            vleg = (0.3 + 1.2 * effort) * (0.5 + 0.5 * h.vel);
            sh.clear(); bub.clear();
            gaitRate = (9.0 - 6.5 * size) * (0.6 + 0.8 * effort); gaitPh = 0.999; group = 0;
            for (auto& d : legDue) d = false;
            jaw.clear();
            {
                double ratio[16], shape[16]; const int nm = plateRatios (rng, 8, ratio, shape, 1.3);
                const double f1 = fsh * 0.35;
                for (int i = 0; i < nm; ++i) jaw.add (sr, f1 * ratio[i], 0.012, 0.001, shape[i], shape[i] * kTau * f1 * ratio[i]);
            }
            rub.init (sr, 900.0, 0.2);
            tickHP.set (sr, 5000.0 * pm, 0.7); tickEnv = 0.0;
            switch (act)
            {
                case aSkitter: lenSec = 3.0; break;
                case aClick:
                {
                    const int n = 2 + (int) (rng.next() * 2.0);
                    for (int i = 0; i < n; ++i) { const long at = (long) (i * rng.range (0.018, 0.04) * sr); click (at, rng, 1.0 - 0.25 * i); }
                    lenSec = 0.4; break;
                }
                case aStab:
                    S.strike (0, 2.0 + 5.0 * effort, ml * 3.0, 0.00012);
                    shell (0, rng, 1.0); shell ((long) (0.002 * sr), rng, 0.6);
                    lenSec = 0.6; break;
                default:
                    nClacks = 3 + (int) std::lround (3.0 * effort); clackPer = rng.range (0.03, 0.06) * (0.6 + 0.8 * size); clackNext = 0; clacks = 0;
                    lenSec = nClacks * clackPer + 0.4; break;
            }
            endAt = (long) (lenSec * sr);
            outG = calGain (bChitin, act, h.kind);
        }
        void shell (long at, Rng& rng, double a)
        {
            sh.spawn (at, sr, fsh * rng.range (0.8, 1.25), rng.range (1.6, 2.4), rng.range (2.8, 4.0), rng.range (0.003, 0.010) * (1.0 + size), rng.sym() * 0.6, 0.4 * a * rng.range (0.6, 1.0) * (0.5 + 0.5 * weight));
        }
        void click (long at, Rng& rng, double a)
        {
            for (int k = 0; k < 2; ++k) sh.spawn (at + k * 3, sr, fsh * 1.4 * rng.range (0.85, 1.2), rng.range (1.5, 2.0), rng.range (2.6, 3.6), rng.range (0.002, 0.006), rng.sym() * 0.4, 0.36 * a);
            if (at <= t) tickEnv = a;
        }
        double passSeconds() const { return act == aSkitter ? 3.0 / (0.6 + 0.8 * effort) : (double) endAt / sr; }
        double loopPeriod() const { return 0.0; }
        void release() { released = true; endAt = t + (long) (0.4 * sr); }
        bool done() const { return act == aSkitter ? (released && t > endAt) : t > endAt; }

        void ctl (Rng& rng)
        {
            if (act == aSkitter && ! released)
            {
                gaitPh += gaitRate * kCR / sr;
                if (gaitPh >= 0.5)
                {
                    gaitPh -= 0.5; group ^= 1;
                    // a tetrapod gait: four legs of one side group land together, spread a little in time
                    for (int i = 0; i < 4; ++i)
                    {
                        const int leg = group * 4 + i;
                        legAt[leg] = t + (long) (rng.next() * 0.6 * 0.5 / std::max (0.5, gaitRate) * sr); legDue[leg] = true;
                    }
                }
                for (int leg = 0; leg < 8; ++leg)
                    if (legDue[leg] && t + kCR > legAt[leg])
                    {
                        legDue[leg] = false;
                        const long at = std::max (t, legAt[leg]);
                        shell (at, rng, rng.range (0.5, 1.0));
                        S.strike (at, vleg * rng.range (0.6, 1.1), ml, 0.00015);
                        if (wet > 0.05 && rng.next() < wet * 0.4) bub.spawn (sr, rng.range (0.5e-3, 1.8e-3), 0.012 * wet, rng.sym(), 1.0);
                    }
            }
            if (act == aMandible && clacks < nClacks && t >= clackNext)
            {
                click (t, rng, 0.8 + 0.2 * rng.next());
                if (wet > 0.05) bub.spawn (sr, rng.range (0.6e-3, 2.0e-3), 0.02 * wet, rng.sym() * 0.5, 1.0);
                ++clacks; clackNext = t + (long) (clackPer * rng.range (0.8, 1.2) * sr);
            }
        }

        inline void tick (Rng& rng, Noise& nz, double* y)
        {
            double sub, L, R;
            const double os = S.tick (t, rng, nz, 0.0, sub, L, R);
            double sl, sr2; sh.tick (t, sl, sr2);
            // mandibles rubbing between clacks: a fast stick-slip chitter
            double oj = 0.0;
            if (act == aMandible && clacks > 0 && clacks <= nClacks)
            {
                const double drive = (clacks < nClacks || t < clackNext) ? 0.5 + 0.5 * effort : 0.0;
                const double s = rub.tick (drive, rng);
                if (s > 0.0) jaw.impulse (s * 1.0e-6);
                oj = jaw.tick (0.0) * 60.0;
            }
            double tk = 0.0;
            if (tickEnv > 1e-4) { tk = tickHP.hp (nz() * nb) * tickEnv * 0.5; tickEnv *= std::exp (-1.0 / (0.0008 * sr)); }
            double bl, br; bub.tick (bl, br);
            CRN_P (0, os); CRN_P (1, sl + sr2); CRN_P (2, oj); CRN_P (3, tk); CRN_P (4, sub); CRN_P (5, L + R);
            y[0] = (os + (sl + sr2) * 0.5 + oj + tk) * outG;
            y[1] = (sl + L + bl) * outG; y[2] = (sr2 + R + br) * outG;
            y[3] = sub * outG;
            ++t;
        }
    };

    // ======================================================================================================
    // BONE
    // ======================================================================================================
    struct BoneKind { double eta, crumble, wet, bright; };
    inline const BoneKind& boneKind (int k)
    {
        static const BoneKind K[3] = { { 0.012, 1.0, 0.0, 1.0 }, { 0.03, 1.7, 0.0, 0.8 }, { 0.05, 0.8, 0.6, 0.6 } };   // Dry, Ancient, Fresh
        return K[clampv (k, 0, 2)];
    }

    struct BoneM
    {
        enum Act { aCrack = 0, aSnap, aCreak, aRattle };
        const BoneKind* K = nullptr;
        Modes<16> bone; Modes<8> joint;
        GrainPool<28> frag; BubblePool<10> bub;
        StickSlip ss;
        double sr = 48000.0, nb = 1.0, size = 0.5, effort = 0.5, weight = 0.5, wet = 0.0, pm = 1.0, f1 = 800.0, fsz = 1.0, J0 = 0.01;
        int act = 0; long t = 0, endAt = 0; bool released = false;
        double lam = 0.0, lamDecay = 1.0;   // crackle rate (events a second) and its decay per sample
        SVF crackBP; double crackEnv = 0.0, crackAmp = 0.0;
        long breakAt = -1; double preT = 0.1, creakD = 1.0;
        double nextBurst = 0.0; int burstLeft = 0; long nextKnock = 0;
        double outG = 1.0;

        void init (const Hit& h, double rate, Rng& rng, double& lenSec)
        {
            sr = rate; nb = std::sqrt (sr / 48000.0); t = 0; act = h.action; released = false;
            K = &boneKind (h.kind);
            crackBP.clear(); ss.init (sr, 140.0, 0.3);
            size = h.size; effort = h.effort; weight = h.weight; wet = std::max (h.wet, K->wet); pm = std::pow (2.0, h.pitch / 12.0);
            fsz = std::pow (2.0, (0.5 - size) * 2.4);
            f1 = 900.0 * fsz * pm * rng.range (0.92, 1.08) * std::pow (2.0, (0.5 - weight) * 0.5);
            const double mass = 0.1 * szLaw (size, 20.0) * (0.5 + weight);
            bone.clear(); joint.clear();
            double ratio[16], shape[16]; const int nm = beamRatios (rng, 16, ratio, shape);
            for (int i = 0; i < nm; ++i)
            {
                const double f = f1 * ratio[i];
                bone.add (sr, f, clampv (6.9078 / (kPi * f * K->eta), 0.005, 1.5), mass * 0.25, shape[i], shape[i] * kTau * f * std::min (1.0, f / 1500.0) * K->bright);
            }
            for (int i = 0; i < 8 && i < nm; ++i)
            {
                const double f = f1 * 0.55 * ratio[i];
                joint.add (sr, f, clampv (6.9078 / (kPi * f * K->eta * 1.6), 0.005, 0.8), mass * 0.4, shape[i], shape[i] * kTau * f);
            }
            J0 = 0.004 * mass * (0.5 + effort) * (0.5 + 0.5 * h.vel) * (0.6 + 0.8 * size);
            frag.clear(); bub.clear();
            crackBP.set (sr, 3500.0 * pm, 0.8); crackEnv = 0.0; lam = 0.0; lamDecay = 1.0; breakAt = -1;
            switch (act)
            {
                case aCrack:
                    fracture (rng, 1.0, (800.0 + 2400.0 * effort) * K->crumble, 0.04 + 0.08 * (1.0 - effort) + 0.05 * size);
                    lenSec = 0.8; break;
                case aSnap:
                    preT = 0.08 + 0.15 * (1.0 - effort); breakAt = (long) (preT * sr); ss.init (sr, 140.0, 0.3);
                    lenSec = preT + 0.8; break;
                case aCreak:
                    creakD = 0.6 + 1.2 * (1.0 - 0.5 * effort) * (0.7 + 0.6 * size); ss.init (sr, 160.0 * std::pow (fsz, 0.3), 0.25);
                    lenSec = creakD + 0.5; break;
                default:
                    nextBurst = 0.0; burstLeft = 0; lenSec = 3.0; break;
            }
            endAt = (long) (lenSec * sr);
            outG = calGain (bBone, act, h.kind);
        }
        // a fracture: the main crack into the bone's modes, then a crackle running on (rate, decay time)
        void fracture (Rng& rng, double a, double rate0, double tau)
        {
            bone.impulse (J0 * a * 3.0);
            crackEnv = 1.0; crackAmp = a;
            lam = rate0; lamDecay = std::exp (-1.0 / (std::max (0.005, tau) * sr));
            for (int i = 0; i < 2; ++i)
                frag.spawn (t, sr, f1 * rng.range (1.3, 2.4), 2.76, 5.4, rng.range (0.03, 0.08), rng.sym() * 0.6, 0.3 * a * rng.range (0.5, 1.0));
            if (wet > 0.05) for (int i = 0; i < 1 + (int) (wet * 4.0); ++i) bub.spawn (sr, rng.range (0.8e-3, 3e-3), 0.1 * wet, rng.sym() * 0.6, 1.0);
        }
        double passSeconds() const { return act == aRattle ? 3.0 / (0.6 + 0.8 * effort) : (double) endAt / sr; }
        double loopPeriod() const { return 0.0; }
        void release() { if (! released) { released = true; endAt = t + (long) (0.9 * sr); } }
        bool done() const { return act == aRattle ? (released && t > endAt) : t > endAt; }

        void knock (Rng& rng, double a)
        {
            if (rng.next() < 0.1) frag.spawn (t, sr, rng.range (220.0, 420.0) * pm, 1.7, 2.9, rng.range (0.04, 0.08), rng.sym(), 0.42 * a);   // a skull
            else frag.spawn (t, sr, rng.range (500.0, 3500.0) * std::pow (fsz, 0.5) * pm, 2.76, 5.4, rng.range (0.015, 0.05) * (K->crumble > 1.5 ? 0.6 : 1.0), rng.sym(), 0.24 * a);
        }

        void ctl (Rng& rng)
        {
            if (act == aRattle)
            {
                const double tau = (double) t / sr;
                double rateMul = 1.0;
                if (released) rateMul = std::max (0.0, 1.0 - (double) (t - (endAt - (long) (0.9 * sr))) / (0.5 * sr));
                nextBurst -= (double) kCR / sr;
                if (nextBurst <= 0.0 && rateMul > 0.0)
                {
                    nextBurst = rng.expo ((1.5 + 5.0 * effort) * rateMul) + 0.05;
                    burstLeft = 2 + (int) (rng.next() * 5.0); nextKnock = t;
                }
                if (burstLeft > 0 && t >= nextKnock)
                {
                    knock (rng, rng.range (0.4, 1.0) * (0.5 + 0.5 * effort) * (0.6 + 0.4 * rateMul));
                    --burstLeft; nextKnock = t + (long) (rng.range (0.008, 0.04) * sr);
                }
                (void) tau;
            }
            if (act == aSnap && breakAt >= 0 && t >= breakAt)
            {
                breakAt = -1;
                fracture (rng, 1.6, (1400.0 + 2600.0 * effort) * K->crumble, 0.025);
                bone.damp (2.5);
            }
        }

        inline void tick (Rng& rng, Noise& nz, double* y)
        {
            double F = 0.0, Fj = 0.0;
            // the crackle: small fractures with sizes from a power law
            if (lam > 1.0)
            {
                if (rng.next() < lam / sr)
                {
                    const double a = std::min (1.0, 0.03 * std::pow (std::max (1e-6, rng.next()), -0.6));
                    bone.impulse (J0 * a * crackAmp * 0.5);
                    if (rng.next() < 0.4) frag.spawn (t, sr, f1 * rng.range (2.0, 6.0), 1.7, 2.6, rng.range (0.004, 0.015), rng.sym() * 0.7, 0.12 * a * crackAmp);
                }
                lam *= lamDecay;
            }
            // stick and slip: a bone loading up before it snaps, a joint turning
            if (act == aSnap && breakAt >= 0)
            {
                const double p = (double) t / std::max (1.0, (double) breakAt);
                const double sl = ss.tick (p * p * (0.6 + effort), rng);
                if (sl > 0.0) F += sl * J0 * 400.0 * sr * 0.001;
            }
            if (act == aCreak)
            {
                const double p = (double) t / (creakD * sr);
                const double drive = p < 1.0 ? std::pow (std::sin (kPi * p), 1.5) * (0.6 + 0.8 * effort) : 0.0;
                const double sl = ss.tick (drive, rng);
                if (sl > 0.0) Fj += sl * J0 * 600.0 * sr * 0.001;
                if (p >= 1.0 && p < 1.0 + (double) 1 / (creakD * sr) && rng.next() < 0.6) joint.impulse (J0 * 1.5);   // the socket settles
            }
            double cr = 0.0;
            if (crackEnv > 1e-4) { cr = crackBP.bp (nz() * nb) * crackEnv * crackAmp * 1.2; crackEnv *= std::exp (-1.0 / (0.004 * sr)); }
            const double ob = bone.tick (F) * 10.0, oj = joint.tick (Fj) * 3.6;
            double fl, fr, bl, br; frag.tick (t, fl, fr); bub.tick (bl, br);
            CRN_P (0, ob); CRN_P (1, oj); CRN_P (2, cr); CRN_P (3, fl + fr); CRN_P (4, bl + br);
            const double main = ob + oj + cr + (fl + fr) * 0.4;
            y[0] = main * outG; y[1] = (fl + bl) * outG; y[2] = (fr + br) * outG;
            y[3] = (ob + oj) * 0.15 * (0.3 + size) * outG;
            ++t;
        }
    };

    // ======================================================================================================
    // FLESH
    // ======================================================================================================
    struct FleshKind { double cavT, bubR, bubRate, visc, viscF; };
    inline const FleshKind& fleshKind (int k)
    {
        static const FleshKind K[3] = { { 0.12, 1.0, 1.0, 1.0, 1.0 }, { 0.2, 1.6, 1.5, 0.8, 0.7 }, { 0.07, 0.6, 1.3, 1.5, 1.5 } };   // Raw, Rotten, Slime
        return K[clampv (k, 0, 2)];
    }

    struct Flesh
    {
        enum Act { aSquelch = 0, aTear, aDrip, aImpact };
        const FleshKind* K = nullptr;
        Modes<3> cav; Modes<12> tissue; Surface S;
        BubblePool<32> bub; GrainPool<16> fib;
        OnePole visc; SVF slapBP;
        Pulses squeeze;
        double sr = 48000.0, nb = 1.0, size = 0.5, effort = 0.5, weight = 0.5, wet = 0.6, pm = 1.0, fsz = 1.0, Rm = 0.0025, M = 1.0;
        int act = 0; long t = 0, endAt = 0; double D = 0.5;
        double lam0 = 0.0; double slapEnv = 0.0, sprayEnv = 0.0, viscEnv = 0.0;
        long dripAt[8] {}; double dripA[8] {}; int nDrips = 0, dripNext = 0;
        long splashUntil = 0;
        double outG = 1.0;

        void init (const Hit& h, double rate, Rng& rng, double& lenSec)
        {
            sr = rate; nb = std::sqrt (sr / 48000.0); t = 0; act = h.action;
            K = &fleshKind (h.kind);
            visc.y = 0.0; slapBP.clear();
            size = h.size; effort = h.effort; weight = h.weight; wet = h.wet; pm = std::pow (2.0, h.pitch / 12.0);
            fsz = std::pow (2.0, (0.5 - size));
            M = szLaw (size, 26.0) * (0.5 + weight);
            const double fc = 110.0 * std::pow (2.0, (0.5 - size) * 2.0) * std::pow (2.0, (0.5 - weight) * 0.6) * pm;
            cav.clear(); static const double cr[3] = { 1.0, 2.27, 3.9 };
            for (int i = 0; i < 3; ++i) cav.add (sr, fc * cr[i], K->cavT / (1.0 + 0.6 * i), 0.5, 1.0, kTau * fc * cr[i] / (1.0 + i));
            tissue.clear();
            {
                double ratio[16], shape[16]; const int nm = plateRatios (rng, 12, ratio, shape, 1.1);
                const double f1 = 420.0 * fsz * pm;
                for (int i = 0; i < nm; ++i) tissue.add (sr, f1 * ratio[i], clampv (6.9078 / (kPi * f1 * ratio[i] * 0.09), 0.004, 0.2), 0.05, shape[i], shape[i] * kTau * f1 * ratio[i]);
            }
            S.init (sr, 4, pm, rng, wet);
            visc.setHz (sr, 900.0 * std::pow (fsz, 0.5) * K->viscF * pm);
            slapBP.set (sr, 2200.0 * pm, 0.9);
            bub.clear(); fib.clear(); squeeze.clear();
            Rm = 0.0025 * std::pow (3.0, size - 0.5) * K->bubR;
            slapEnv = sprayEnv = viscEnv = 0.0; nDrips = 0; dripNext = 0; splashUntil = 0; lam0 = 0.0;
            switch (act)
            {
                case aSquelch:
                    D = (0.2 + 0.35 * effort) * (0.7 + 0.6 * size);
                    squeeze.add (0, D * 0.6, M * 25.0 * (0.4 + effort), sr);
                    lenSec = D + 0.6; break;
                case aTear:
                    D = (0.4 + 0.9 * (1.0 - effort) + 0.3 * size);
                    lam0 = (300.0 + 1200.0 * effort);
                    lenSec = D + 0.5; break;
                case aDrip:
                {
                    nDrips = 3 + (int) std::lround (3.0 * rng.next() + effort);
                    double at = 0.0, gap = rng.range (0.12, 0.2);
                    for (int i = 0; i < nDrips && i < 8; ++i) { dripAt[i] = (long) (at * sr); dripA[i] = (1.0 - 0.1 * i) * rng.range (0.6, 1.0); at += gap; gap *= rng.range (1.2, 1.6); }
                    lenSec = at + 0.6; break;
                }
                default:
                    squeeze.add (0, (0.012 + 0.018 * size) * (1.0 + weight * 0.5), M * 60.0 * (0.4 + effort), sr);
                    S.pads.add (0, 0.015 + 0.03 * size, 9.81 * M * 3.0 * (2.0 + 4.0 * effort), sr);
                    slapEnv = 1.0; sprayEnv = 1.0; splashUntil = (long) (0.2 * sr);
                    nDrips = 2; dripAt[0] = (long) (0.35 * sr); dripAt[1] = (long) (0.7 * sr); dripA[0] = 0.5; dripA[1] = 0.35;
                    lenSec = 1.3; break;
            }
            endAt = (long) (lenSec * sr);
            outG = calGain (bFlesh, act, h.kind);
        }
        double passSeconds() const { return (double) endAt / sr; }
        double loopPeriod() const { return 0.0; }
        void release() {}
        bool done() const { return t > endAt; }
        double radius (Rng& rng) const { return Rm * std::exp (0.45 * (rng.next() + rng.next() + rng.next() - 1.5) * 1.6); }

        void ctl (Rng& rng)
        {
            const double tau = (double) t / sr;
            double bubRate = 0.0;
            if (act == aSquelch)
            {
                const double p = tau / D;
                viscEnv = p < 1.0 ? std::pow (std::sin (kPi * p), 2.0) : 0.0;
                bubRate = (p > 0.35 && p < 1.3 ? (80.0 + 320.0 * effort) * std::sin (kPi * clampv ((p - 0.35) / 0.95, 0.0, 1.0)) : 0.0);
            }
            else if (act == aTear)
            {
                const double p = tau / D;
                const double env = sstep (p / 0.2) * (1.0 - sstep ((p - 0.7) / 0.3));
                viscEnv = env * wet;
                const double rate = lam0 * env * (0.7 + 0.3 * std::sin (kTau * 7.0 * tau));
                const double dtc = (double) kCR / sr;
                if (rate > 0.0)
                {
                    const int nev = (int) (rate * dtc + rng.next());
                    for (int i = 0; i < nev; ++i)
                    {
                        const double a = std::min (1.0, 0.05 * std::pow (std::max (1e-6, rng.next()), -0.5));
                        tissue.impulse (M * 2e-4 * a * (0.5 + effort));
                        if (rng.next() < 0.5) fib.spawn (t + (long) (rng.next() * kCR), sr, rng.range (1500.0, 5000.0) * pm, 1.6, 2.5, rng.range (0.0015, 0.004), rng.sym() * 0.6, 0.012 * a);
                    }
                }
                bubRate = 60.0 * wet * env;
            }
            else if (act == aImpact)
            {
                if (t < splashUntil) bubRate = (150.0 + 250.0 * effort) * (1.0 - (double) t / (double) splashUntil);
            }
            if (nDrips > 0 && dripNext < nDrips && dripNext < 8 && t >= dripAt[dripNext])
            {
                const double a = dripA[dripNext];
                // a drop lands: a tick, a little splash into the cavity, a bubble whose pitch rises (the "plip")
                slapEnv = std::max (slapEnv, 0.35 * a);
                cav.impulse (M * 0.0004 * a);
                bub.spawn (sr, radius (rng) * 0.9, 0.06 * a * (0.5 + 0.5 * wet), rng.sym() * 0.4, 3.0);
                if (rng.next() < 0.5) bub.spawn (sr, radius (rng) * 0.6, 0.03 * a, rng.sym() * 0.6, 2.0);
                ++dripNext;
            }
            const double dtc = (double) kCR / sr;
            const int nb2 = (int) (bubRate * K->bubRate * (0.3 + wet) * dtc + rng.next());
            for (int i = 0; i < nb2; ++i) bub.spawn (sr, radius (rng), 0.03 * rng.range (0.3, 1.0) * (0.4 + 0.6 * wet), rng.sym() * 0.8, 1.0);
        }

        inline void tick (Rng& rng, Noise& nz, double* y)
        {
            const double Fs = squeeze.tick (t);
            const double oc = cav.tick (Fs) * 25.0;
            const double ot = tissue.tick (0.0) * 70.0;
            const double vn = visc.lp (nz() * nb) * viscEnv * K->visc * (0.3 + wet) * 0.7;
            double sl = 0.0;
            if (slapEnv > 1e-4) { sl = slapBP.bp (nz() * nb) * slapEnv * 3.0; slapEnv *= std::exp (-1.0 / (0.004 * sr)); }
            double sp = 0.0;
            if (sprayEnv > 1e-4) { sp = nz() * nb * sprayEnv * 0.12 * wet; sprayEnv *= std::exp (-1.0 / (0.12 * sr)); }
            double sub = 0.0, L = 0.0, R = 0.0, os = 0.0;
            if (act == aImpact) os = S.tick (t, rng, nz, 0.0, sub, L, R);
            double bl, br, fl, fr; bub.tick (bl, br); fib.tick (t, fl, fr);
            CRN_P (0, oc); CRN_P (1, ot); CRN_P (2, vn); CRN_P (3, sl); CRN_P (4, os + sub); CRN_P (5, bl + br); CRN_P (6, fl + fr); CRN_P (7, sp);
            const double main = oc + ot + vn + sl + os + (bl + br) * 2.4 + (fl + fr) * 20.0;
            y[0] = main * outG;
            y[1] = (bl * 6.0 + fl * 40.0 + L + sp) * outG; y[2] = (br * 6.0 + fr * 40.0 + R - sp) * outG;
            y[3] = (sub + oc * 0.5) * outG;
            ++t;
        }
    };
}
