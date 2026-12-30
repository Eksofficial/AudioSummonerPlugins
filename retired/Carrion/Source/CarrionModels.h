#pragma once

// Carrion's six bodies, every sound a physical model (no sound is shaped noise):
//  - Wings (CarrionWings.h): solved from the wing's motion: the force it puts on the air radiates as a dipole (the whump),
//    turbulent edge noise and Aeolian tones are set from the flow at each strip of the wing, a membrane panel is a 2D
//    mesh with nonlinear tension (its snap at each turn comes out of the solve), feather vanes are aeroelastic
//    oscillators that flutter past a critical speed and rub by stick and slip. The stroke rate follows the size.
//  - Claws, Scales, Chitin, Bone and Flesh (CarrionBodies.h), on the shared mechanics in CarrionPhysics.h: Hertz and
//    Hunt-Crossley contacts solved implicitly every sample against modal bodies (Surface, below), LuGre friction of a
//    tip riding a surface profile, Hertz grain clicks, buckling sheets (leaves, plates), fiber bundles failing under
//    equal load sharing, a lip valve driven by Bernoulli flow, Minnaert bubbles and drag dipoles. Each body's own
//    comment says what it solves.
// The models run at 44.1 or 48 kHz whatever the host rate: above 64 kHz the engine runs them at the rate divided by
// 2, 3 or 4 and brings them up with a polyphase Kaiser sinc (CarrionEngine.h), so a sound is the same at every rate.
// Each voice gives four emitters: main, wide left, wide right and sub (the LFE in 5.1 and 7.1).

#include <new>
#include "CarrionBank.h"
#include "CarrionPhysics.h"

#ifdef CRN_PROBE
namespace crn { inline double probe[16] {}; inline double probePk[16] {}; inline int probeOnly = -1; }
#define CRN_P(i, x) (crn::probe[i] += (x) * (x), crn::probePk[i] = std::max (crn::probePk[i], std::abs (x)))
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
                { 4.5463, 3.7417, 2.2871, 2.2285, 8.1867 },   // Flap
                { 3.2125, 2.9410, 1.5840, 1.4955, 5.4678 },   // Takeoff
                { 3.6719, 3.2036, 1.6434, 1.6482, 5.9995 },   // Hover
                { 2.0927, 3.4096, 0.7287, 0.5636, 20.2467 },   // Glide
                { 2.7870, 0.9013, 2.2974, 2.1934, 4.3442 },   // Land
                { 1.7477, 1.8476, 0.8568, 0.8070, 5.1727 },   // Fly-by
            },
            {   // Claws
                { 10.3508, 2.1170, 4.9921, 12.3290, 5.6508 },   // Step
                { 14.1613, 1.4392, 1.2779, 4.3809, 6.8206 },   // Scrape
                { 9.8385, 0.7855, 1.5754, 5.7440, 5.2705 },   // Scramble
                { 6.8175, 0.7891, 1.4390, 4.1763, 4.5053 },   // Slash
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
            },
            {   // Scales
                { 3.7724, 4.2701, 2.3519, 1.8397, 1.0000 },   // Slither
                { 5.4113, 5.4375, 3.0367, 4.1425, 1.0000 },   // Coil
                { 7.0075, 7.0058, 5.4617, 5.4292, 1.0000 },   // Strike
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
            },
            {   // Chitin
                { 8.6774, 17.0187, 12.5105, 15.9849, 4.0999 },   // Skitter
                { 8.9736, 8.8400, 9.7318, 8.9736, 6.1349 },   // Click
                { 3.6043, 3.8656, 3.3521, 3.6556, 3.7158 },   // Leg stab
                { 1.2212, 1.1752, 1.1463, 1.2212, 1.2212 },   // Mandible
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
            },
            {   // Bone
                { 1.1589, 1.9914, 2.0153, 1.0000, 1.0000 },   // Crack
                { 1.1243, 1.4240, 1.4154, 1.0000, 1.0000 },   // Snap
                { 9.3230, 10.4751, 10.8763, 1.0000, 1.0000 },   // Joint creak
                { 0.1425, 0.2472, 0.2785, 1.0000, 1.0000 },   // Rattle
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
                { 1.0000, 1.0000, 1.0000, 1.0000, 1.0000 },   // -
            },
            {   // Flesh
                { 1.2314, 1.1528, 0.5587, 1.0000, 1.0000 },   // Squelch
                { 1.2478, 1.1797, 0.9850, 1.0000, 1.0000 },   // Tear
                { 7.2962, 5.9550, 7.5637, 1.0000, 1.0000 },   // Gore drip
                { 4.5796, 4.1203, 4.8337, 1.0000, 1.0000 },   // Wet impact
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
        const double x0 = rng.range (0.24, 0.34), y0 = rng.range (0.24, 0.34);   // struck well inside the plate: no seed lands on a node of the first modes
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
        const double u0 = rng.range (0.16, 0.3), tors = rng.range (1.6, 2.6);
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

    // how each surface rubs (its profile, its friction law) and what it sheds when scraped
    struct FricInfo { double rms, corr, ridge, ridgeShare, mus, muk, vs, chips, chipR, chipE, chipRho; };
    inline const FricInfo& fricInfo (int s)
    {
        static const FricInfo F[5] = {
            //  rms     corr    ridge   share  mus   muk   vs     chips chipR   chipE  chipRho
            { 30e-6, 0.5e-3, 0.0,    0.0,  0.70, 0.50, 0.05,  0.15, 0.4e-3, 5e10, 2600 },   // Stone: rough grit, grains torn loose
            { 18e-6, 0.4e-3, 1.6e-3, 0.5,  0.50, 0.33, 0.08,  0.03, 0.3e-3, 1e10,  600 },   // Wood: the grain's ridges
            {  8e-6, 0.3e-3, 0.0,    0.0,  0.45, 0.30, 0.10,  0.02, 0.2e-3, 1.5e10, 1900 }, // Bone: smooth, hard
            {  2e-6, 0.2e-3, 0.0,    0.0,  0.45, 0.22, 0.40,  0.0,  0.1e-3, 2e11, 7800 },   // Metal: smooth, so it squeals
            { 60e-6, 1.2e-3, 0.0,    0.0,  0.75, 0.60, 0.03,  1.2,  1.0e-3, 1e8,  1600 },   // Earth: clods knocked loose
        };
        return F[clampv (s, 0, 4)];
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
        // friction (a scrape): speed (m/s) and load (N) set from outside each control block. A tip (the claw, a
        // leg) rides the surface's profile and rubs by LuGre friction; its normal and friction forces drive the
        // surface, its friction drives the tool's own bending modes. Grains knocked loose are Hertz clicks.
        double fv = 0.0, fN = 0.0;
        const FricInfo* FI = nullptr; Profile prof; Tip tip; bool fric = false, tipOn = false; int lastLifts = 0;
        Clicks chips; double chipW = 1.0;
        // the striker's own modes (a claw, a leg): struck back by the contact and bent by friction
        Modes<4> tool; bool hasTool = false; double toolNorm = 0.0;
        Land land;
        double lastF = 0.0;   // the striker's contact force this sample (a body can carry it up a leg)
        // with nothing touching it and its ringing gone below hearing, the surface sleeps (its modes are not run)
        bool asleep = false; double winPk = 0.0;
        double lastTool = 0.0, lastBody = 0.0;
        // the steady part of a rubbing force (the load itself, the mean drag) only bends the surface and the claw
        // statically; it does not radiate, so the forces from friction pass a high-pass before they drive any modes
        Biq fricHP, toolHP;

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
            active = contact = false; nq = 0; pads.clear(); grit.clear(); bub.clear();
            fv = fN = 0.0; (void) rng.next();   // (kept: the draw an older friction used, so the wings' seeds stay as they were)
            fric = tipOn = false; hasTool = false; chips.clear(); land.clear(); lastF = 0.0; asleep = false; winPk = 0.0;
            fricHP.hp (sr, 60.0, 0.7); fricHP.clear(); toolHP.hp (sr, 120.0, 0.7); toolHP.clear();
        }

        // a striker with its own modes: f1 (Hz), cantilever overtones, loss factor, its modal mass and output weight
        void initTool (double f1, double eta, double mass, double outW)
        {
            static const double r[4] = { 1.0, 6.27, 17.55, 2.9 };   // bending (a tapered cantilever) and the first torsion
            tool.clear();
            for (int k = 0; k < 4; ++k)
            {
                const double f = f1 * r[k];
                tool.add (sr, f, clampv (6.9078 / (kPi * f * eta), 0.002, 0.6), mass * (k == 3 ? 3.0 : 1.0), k & 1 ? -1.0 : 1.0, kTau * f);
            }
            hasTool = tool.n > 0; toolNorm = outW;
        }
        // the surface's profile and friction for a tip of this mass; fContact: how stiff the tip's contact is (Hz);
        // fBend: the tip's first bend along the path (Hz)
        void initFriction (Rng& rng, int s, double tipMass, double fContact, double fBend)
        {
            FI = &fricInfo (s);
            prof.init (rng, FI->rms, FI->corr, FI->ridge, FI->ridgeShare);
            tip.init (sr, tipMass, 10.0, fContact, fBend, FI->mus, FI->muk, FI->vs);
            fric = true; tipOn = false; lastLifts = 0;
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
            (void) nz;
            // the next queued strike, when the striker is free
            if (! contact && nq > 0)
            {
                int best = -1; for (int i = 0; i < nq; ++i) if (q[i].at <= t && (best < 0 || q[i].at < q[best].at)) best = i;
                if (best >= 0) { launch (q[best]); q[best] = q[--nq]; }
            }
            Fext += pads.tick (t);
            // friction: the tip riding the profile (its bounces, catches and squeal come out of the solve)
            double Ffr = 0.0, Ftool = 0.0;
            if (fric && fv > 1e-4 && fN > 0.0)
            {
                if (! tipOn) { tip.x = rng.next() * prof.len; tip.settle (fN, prof); tipOn = true; lastLifts = tip.lifts; }
                tip.tick (fv, fN, prof);
                Ffr = fricHP.run (tip.Fn + 0.6 * tip.Ft);   // the surface feels the tip's load and its drag (bending through the contact)
                Ftool = toolHP.run (-tip.Ft);
                // grains torn loose by the rubbing (a rate set by the frictional power), and each lift-off flings one
                const double P = std::abs (tip.Ft * fv);
                const bool lifted = tip.lifts != lastLifts; lastLifts = tip.lifts;
                if (FI->chips > 0.0 && (rng.next() < P * FI->chips * 40.0 / sr || (lifted && rng.next() < FI->chips)))
                {
                    const double r = FI->chipR * std::pow (std::max (0.02, rng.next()), 0.6), vc = fv * rng.range (0.1, 0.5) + 0.02;
                    const double m = 4.18879 * r * r * r * FI->chipRho, tc = std::max (0.6 / sr, Clicks::hertzTime (r, FI->chipE, FI->chipRho, vc));
                    chips.spawn (t, sr, tc, 2.0 * m * vc / (0.55 * tc), rng.sym() * 0.8);
                }
                if (wet > 0.05 && rng.next() < wet * fv * 30.0 / sr) bub.spawn (sr, rng.range (0.6e-3, 2.5e-3), 0.01 * kGrit * wet, rng.sym() * 0.6, 1.0);
            }
            else
            {
                if (tipOn) tipOn = false;
                if (! asleep) { Ffr = fricHP.run (0.0); Ftool = toolHP.run (0.0); }   // the filters ring out (the load let go)
            }
            Fext += land.tick (t, dt);
            // the striker's contact, solved implicitly against where the striker and the surface will be (Newton with bisection)
            double F = 0.0;
            if (active)
            {
                const double xsP = xs + vs * dt;
                const double cb = body.compliance(), ctl = hasTool ? tool.compliance() : 0.0;
                const double xbP = body.dispNext() + cb * (Fext + Ffr);
                const double xtP = hasTool ? tool.dispNext() + ctl * Ftool : 0.0;   // the striker's own bend
                const double alpha = dt * dt / m + std::max (0.0, cb) + std::max (0.0, ctl);
                const double D0 = xsP + xtP - xbP;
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
                    F = force (d);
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
            lastF = F;
            double cl, crr; const double Fc = chips.tick (t, cl, crr);
            const double Ftot = F + Fext + Ffr + Fc;
            double ob = 0.0, ot = 0.0; sub = 0.0;
            if (! asleep || Ftot != 0.0 || Ftool != 0.0)
            {
                asleep = false;
                ob = body.tick (Ftot) * norm;
                ot = hasTool ? tool.tick (Ftool - F) * toolNorm : 0.0;
                sub = low.tick (F + Fext) * lowNorm;
                winPk = std::max (winPk, std::abs (ob) + std::abs (ot) + std::abs (sub));
            }
            if ((t & 63) == 63)
            {
                if (! asleep && winPk < 1e-9 && ! active && nq == 0 && ! tipOn && ! land.any() && ! pads.any() && ! chips.any())
                { asleep = true; body.zero(); tool.zero(); low.zero(); fricHP.clear(); toolHP.clear(); }
                winPk = 0.0;
            }
            lastTool = ot; lastBody = ob;
            double gl, gr, bl, br; grit.tick (t, gl, gr); bub.tick (bl, br);
            cl *= chipW; crr *= chipW;
            L = gl + bl + cl; R = gr + br + crr;
            return ob + ot;
        }
        bool busy() const { return active || nq > 0 || land.any(); }
    };

}

#include "CarrionWings.h"
#include "CarrionBodies.h"
