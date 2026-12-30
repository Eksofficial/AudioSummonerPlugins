#pragma once

// Carrion's claws, scales, chitin, bone and flesh, each a physical model (included from CarrionModels.h, after Surface
// and the wings). The mechanics they share are in CarrionPhysics.h. Every sound here comes out of a solve: contacts,
// friction, fracture, air and fluid. No sound is shaped noise.

namespace crn
{
    // ======================================================================================================
    // CLAWS: a keratin claw (a tapered cantilever with its own modes) against a surface's modes.
    //  - A strike is Hertz contact solved implicitly every sample, two-sided: the claw bends back as the surface gives.
    //  - A scrape is the claw's tip riding the surface's profile under the paw's load: it bounces over grit, catches on
    //    wood grain, squeals on metal (LuGre friction with a Stribeck dip against the claw's bend), and tears grains or
    //    clods loose (Hertz clicks).
    //  - A footpad landing is Hunt-Crossley contact (soft, heavy, dead). A slash is the paw's drag through air (a dipole
    //    push and the vortices it sheds), then three claws raking.
    // ======================================================================================================
    struct Claws
    {
        enum Act { aStep = 0, aScrape, aScramble, aSlash };
        Surface S; Swish air;
        double sr = 48000.0, dt = 1.0 / 48000.0, size = 0.5, effort = 0.5, weight = 0.5, pm = 1.0, M = 1.0, mc = 0.01, tc = 3e-4;
        double clawL = 0.03, fClaw = 2000.0, pawD = 0.03, pawA = 1e-3, airW = 1.0;
        int act = 0; long t = 0, endAt = 0; bool released = false; int airN = 0;
        long scStart = -1, scLen = 0; double scV = 0.0, scN = 0.0;
        double nextEv = 0.0;
        double outG = 1.0;
        // part balance (measured in tests/carrion_test.cpp "probe"): body, claw, air, chips
        static constexpr double kTool = 4e-4, kAir = 20.0, kChip = 1.0;

        void init (const Hit& h, double rate, Rng& rng, double& lenSec)
        {
            sr = rate; dt = 1.0 / sr; t = 0; act = h.action; released = false; airN = 0;
            size = h.size; effort = h.effort; weight = h.weight; pm = std::pow (2.0, h.pitch / 12.0);
            S.init (sr, h.kind, pm, rng, h.wet);
            M = szLaw (size, 30.0) * (0.5 + weight);                       // the creature's weight (squeezed, see szLaw)
            mc = 0.02 * szLaw (size, 24.0) * (0.6 + 0.8 * weight);         // the paw's mass behind one claw
            tc = 0.00022 * (1.0 + size);
            // the claw: a keratin cone about a sixth as thick as it is long; a cantilever's first bend is near 60 / L Hz
            clawL = 0.005 * std::pow (30.0, size);
            fClaw = clampv (62.0 / clawL * pm, 180.0, 0.35 * sr);
            const double clawMass = 1300.0 * kPi * clawL * clawL * clawL / 108.0;
            S.initTool (fClaw, 0.035, std::max (2e-6, clawMass * 0.25), kTool);
            // the tip on the surface: the paw's mass behind it, a stiff Hertz contact, bending along the path as the claw does
            S.initFriction (rng, h.kind, mc * 0.25, 2600.0, std::min (fClaw * 0.8, 1700.0));
            S.chipW = kChip;
            pawD = 0.02 * std::pow (6.0, size); pawA = pawD * pawD * 2.5;
            air.init (sr);
            const double v = (0.4 + 2.6 * effort) * (0.4 + 0.6 * h.vel);
            scStart = -1; nextEv = 0.0;
            switch (act)
            {
                case aStep:
                {
                    // the pad lands (soft, dead), the claws come down just after it and skid a little
                    S.land.add (0, M * 0.35, (0.3 + 1.1 * effort) * (0.5 + 0.5 * h.vel), 0.006 + 0.04 * size, 0.85);
                    const int nc = 3 + (int) (rng.next() * 2.0);
                    // the claws come down together (one clack, the foot's weight behind them), then the rest tick down lightly
                    S.strike ((long) (0.002 * sr), v * rng.range (0.9, 1.0), mc * 2.0, tc);
                    for (int i = 1; i < nc; ++i) S.strike ((long) ((0.002 + i * rng.range (0.003, 0.009) * (1.0 + size)) * sr), v * rng.range (0.25, 0.45), mc, tc);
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
                default:   // slash: the paw swept through the air, then three claws raking the surface
                {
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
                    S.land.add (at, M * 0.25 * rng.range (0.5, 1.0), (0.3 + 0.9 * effort) * rng.range (0.6, 1.1), 0.006 + 0.03 * size, 0.85);
                    if (rng.next() < 0.35 && (scStart < 0 || t > scStart + scLen)) scrape (at + (long) (0.01 * sr), rng.range (0.06, 0.16), (0.3 + 1.2 * effort) * rng.range (0.6, 1.2), M * 9.81 * 0.3);
                }
            }
            // the scrape: the claw drawn across, speed up and down; the paw's weight comes on and off with it
            if (scStart >= 0 && t >= scStart && t < scStart + scLen)
            {
                const double p = (double) (t - scStart) / (double) scLen, s = std::sin (kPi * p);
                S.fv = scV * std::pow (s, 0.7); S.fN = scN * std::sqrt (s) + 1e-3;
            }
            else { S.fv = 0.0; S.fN = 0.0; }
        }

        inline void tick (Rng& rng, Noise& nz, double* y)
        {
            double sub, L, R;
            double o = S.tick (t, rng, nz, 0.0, sub, L, R);
            if (act == aSlash)
            {
                // the paw's speed through the air: up and back down over 0.13 s
                const double p = (double) t / (0.13 * sr);
                if (p < 1.3)
                {
                    const double s = p < 1.0 ? std::sin (kPi * p) : 0.0;
                    const double U = (4.0 + 8.0 * effort) * s * s;
                    o += air.tick (U, pawD, pawA, nz, airN) * kAir * airW;
                }
            }
            CRN_P (0, o); CRN_P (1, L + R); CRN_P (2, sub); CRN_P (3, S.lastBody); CRN_P (4, S.lastTool); CRN_P (5, o - S.lastBody - S.lastTool);
            y[0] = o * outG; y[1] = L * outG; y[2] = R * outG; y[3] = sub * outG;
            ++t;
        }
    };

    // ======================================================================================================
    // SCALES: a scaled belly dragged over the ground. What is heard is the ground's grains, pebbles, leaves or water
    // caught by the scale edges as they pass:
    //  - the belly is a profile: a keratin texture with a scale edge every few millimetres to centimetres;
    //  - under it, a few pebbles or clumps (Tips) ride that profile under their share of the body's weight, with
    //    LuGre friction; their forces ring the belly's scales (keratin plates) and the ground;
    //  - sand is grains knocked together at a rate set by the frictional power (Hertz clicks); dry leaves buckle
    //    through as they are loaded (snaps into each leaf's modes); at a water edge the belly entrains bubbles (Minnaert)
    //    at a rate that grows with speed squared and pushes the water (a drag dipole).
    //  - The body moves in a travelling wave: each patch presses and lifts in turn; where a coil lands, the ground
    //    takes it (Hunt-Crossley). A coil is scale rubbing over scale under rising squeeze (stick and slip). A strike is
    //    the head's drag through the air, the body sliding back, the jaws closing (Hertz).
    // ======================================================================================================
    struct ScaleGround { int surf; double tipM, fC, fB, mus, muk, vs, rms, corr, sand, leaf, water; };
    inline const ScaleGround& scaleGround (int k)
    {
        static const ScaleGround G[4] = {
            // surf tipM   fC    fB   mus   muk   vs    rms     corr    sand leaf water
            { 0, 4e-3,  2600, 180, 0.55, 0.38, 0.05, 25e-6, 0.6e-3, 0.0, 0.0, 0.0 },   // Stone: pebbles and grit
            { 4, 1e-3,  2500,  60, 0.60, 0.50, 0.03, 40e-6, 0.4e-3, 1.0, 0.0, 0.0 },   // Sand
            { 4, 1.5e-3, 1800, 90, 0.45, 0.35, 0.05, 60e-6, 1.5e-3, 0.1, 1.0, 0.0 },   // Leaves
            { 4, 2e-3,  1200,  40, 0.30, 0.22, 0.05, 30e-6, 1.0e-3, 0.0, 0.0, 1.0 },   // Water edge (mud)
        };
        return G[clampv (k, 0, 3)];
    }

    struct Scales
    {
        enum Act { aSlither = 0, aCoil, aStrike };
        static constexpr int kP = 4;
        const ScaleGround* G = nullptr;
        Surface S;
        Profile skin; Tip tp[kP], rub;
        Modes<10> plates; Modes<6> jaw;
        Clicks sand, jawC;
        Snaps<5, 30> leaves;
        BubblePool<24> bub;
        Swish wake, air;
        Biq plHP;   // the steady weight and drag do not radiate: the scales are driven by what changes
        double sr = 48000.0, dt = 1.0 / 48000.0, size = 0.5, effort = 0.5, weight = 0.5, wet = 0.0, pm = 1.0, M = 1.0;
        double sp = 0.01, v0 = 0.5, v = 0.0, Tb = 1.0, phB = 0.0, squeeze = 0.0, fsz = 1.0, bodyD = 0.03;
        double load[kP] {}, P = 0.0, rubF = 0.0;
        int act = 0; long t = 0, endAt = 0, relAt = -1; bool released = false; int wakeN = 0, airN = 0;
        double lastHalf = 0.0; int thumps = 0; bool bit = false;
        double outG = 1.0;
        // part balance: belly scales, ground, sand, leaves, water, air, jaws
        static constexpr double kPlate = 1.0, kGround = 15.0, kSand = 6.0, kLeaf = 2.0, kBub = 2.0, kWake = 500.0, kAir = 16.0, kJaw = 1.0;

        void init (const Hit& h, double rate, Rng& rng, double& lenSec)
        {
            sr = rate; dt = 1.0 / sr; t = 0; act = h.action; released = false; relAt = -1; bit = false;
            G = &scaleGround (h.kind);
            size = h.size; effort = h.effort; weight = h.weight; wet = std::max (h.wet, G->water * 0.7); pm = std::pow (2.0, h.pitch / 12.0);
            fsz = std::pow (2.0, (0.5 - size));
            S.init (sr, G->surf, pm, rng, wet);
            M = szLaw (size, 30.0) * (0.5 + weight);
            sp = 0.002 * std::pow (20.0, size);                           // scale spacing: 2 mm to 4 cm
            bodyD = 0.01 * std::pow (15.0, size);                         // the body's thickness
            v0 = (0.15 + 1.4 * effort) * (0.5 + 0.5 * h.vel);
            Tb = (0.5 + 1.6 * size) / (0.6 + 0.8 * effort);
            // the belly: a fine keratin texture with an edge at every scale
            skin.init (rng, 15e-6 + 25e-6 * size, std::max (0.25e-3, sp * 0.4), sp, 0.6);
            for (int i = 0; i < kP; ++i)
            {
                tp[i].init (sr, G->tipM * (0.6 + 0.8 * size), M * 2.5 / kP, G->fC * pm, G->fB, G->mus, G->muk, G->vs);
                tp[i].x = rng.next() * skin.len;
                load[i] = M * 9.81 * 0.5 / kP;
                tp[i].settle (load[i], skin);
            }
            rub.init (sr, 2e-3 * (0.6 + 0.8 * size), M * 9.81, 2600.0, 400.0 * fsz, 0.45, 0.25, 0.02);   // scale over scale (keratin)
            rub.x = rng.next() * skin.len; rub.settle (M * 9.81 * 0.5, skin);
            // the belly's scales: small keratin plates, quickly damped
            plates.clear();
            {
                double ratio[16], shape[16]; const int nm = plateRatios (rng, 10, ratio, shape, 1.2);
                const double f1 = clampv (900.0 * fsz * pm, 120.0, 0.3 * sr);
                for (int i = 0; i < nm; ++i) plates.add (sr, f1 * ratio[i], clampv (6.9078 / (kPi * f1 * ratio[i] * 0.05), 0.004, 0.2), 0.004 * szLaw (size, 20.0), shape[i], shape[i] * kTau * f1 * ratio[i]);
            }
            jaw.clear();
            {
                double ratio[16], shape[16]; const int nm = beamRatios (rng, 6, ratio, shape);
                const double f1 = clampv (1300.0 * fsz * pm, 150.0, 0.3 * sr);
                for (int i = 0; i < nm; ++i) jaw.add (sr, f1 * ratio[i], clampv (6.9078 / (kPi * f1 * ratio[i] * 0.03), 0.004, 0.3), 0.01 * szLaw (size, 20.0), shape[i], shape[i] * kTau * f1 * ratio[i]);
            }
            sand.clear(); jawC.clear(); bub.clear(); plHP.hp (sr, 80.0, 0.7); plHP.clear();
            leaves.init (sr, rng, clampv (700.0 * pm, 200.0, 0.3 * sr), 0.03, 2e-3, 2.2); leaves.outW = 1.0;
            wake.init (sr); air.init (sr); wakeN = airN = 0;
            phB = rng.next(); v = 0.0; squeeze = 0.0; lastHalf = std::floor (phB * 2.0); thumps = 0; P = 0.0; rubF = 0.0;
            switch (act)
            {
                case aSlither: lenSec = 3.0; break;
                case aCoil:    lenSec = 1.4 + 1.4 * size + 0.8; break;
                default:       lenSec = 0.9;
                               S.land.add ((long) (0.16 * sr), M * 0.4, 0.8 + 1.5 * effort, 0.025 + 0.05 * size, 0.9);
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
                vt = v0 * 0.35 * (p < 1.0 ? std::pow (std::sin (kPi * p), 0.8) : 0.0);
                squeeze = sstep (p * 1.2) * (p < 1.05 ? 1.0 : 0.0);
                if (thumps < 3 && p > 0.2 + 0.3 * thumps && rng.next() < 0.2)
                { S.land.add (t, M * 0.3, 0.3 + 0.6 * effort, 0.05 + 0.08 * size, 0.9); ++thumps; }
                if (thumps < 4 && p >= 1.0) { S.land.add (t, M * 0.5, 0.5 + 0.6 * effort, 0.06 + 0.1 * size, 0.9); thumps = 4; }
            }
            else
            {
                // the strike: the head flies out, the body slides back a little; the jaws close as it lands
                const double p = tau / 0.15;
                vt = -0.25 * v0 * (p < 1.5 ? std::sin (kPi * clampv (p / 1.5, 0.0, 1.0)) : 0.0);
                if (! bit && tau >= 0.15)
                {
                    bit = true;
                    const double r = 0.001 * std::pow (8.0, size), vj = 0.8 + 2.0 * effort;
                    const double m = 4.18879 * r * r * r * 2000.0, tcj = std::max (0.8 / sr, Clicks::hertzTime (r, 2e10, 2000.0, vj));
                    jawC.spawn (t + (long) (rng.next() * kCR), sr, tcj, 2.0 * m * vj / (0.55 * tcj), rng.sym() * 0.3);
                    jawC.spawn (t + (long) ((0.004 + 0.004 * rng.next()) * sr), sr, tcj * 1.3, 0.5 * m * vj / (0.55 * tcj), rng.sym() * 0.3);
                }
            }
            v = vt;
            phB += (double) kCR / sr / Tb;
            if (phB >= 1.0) phB -= 1.0;
            // the travelling wave: each patch of belly presses and lifts in turn; a coil thumps down twice a wave
            const double press = act == aStrike ? 0.6 : 1.0;
            for (int i = 0; i < kP; ++i)
            {
                const double w = 0.5 + 0.5 * std::sin (kTau * (phB + (double) i / kP));
                load[i] = M * 9.81 * press * (0.15 + 0.85 * w) * 0.9 / kP;
            }
            const double half = std::floor (phB * 2.0);
            if (act == aSlither && half != lastHalf && std::abs (v) > 0.02 && rng.next() < 0.7)
                S.land.add (t + (long) (rng.next() * kCR), M * 0.15 * rng.range (0.5, 1.0), (0.1 + 0.4 * weight) * std::min (1.5, std::abs (v) / std::max (0.05, v0)), 0.06 + 0.12 * size, 0.9);
            lastHalf = half;
            // the frictional power of the whole belly, which loosens sand and crushes leaves
            if (G->leaf > 0.0 && P > 0.0) leaves.load (P * (double) kCR / sr * 0.6 / std::max (0.2, M), 3e-4 * std::sqrt (M), rng);
            const double av = std::abs (v);
            if (wet > 0.05 && av > 0.01)
            {
                // entrainment: bubble rate as speed squared, their size from the scale spacing
                const int n = (int) (wet * (40.0 + 900.0 * av * av) * (0.5 + size) * (double) kCR / sr + rng.next());
                for (int i = 0; i < n; ++i) bub.spawn (sr, rng.range (0.8e-3, 3.5e-3) * std::pow (fsz, -0.4), 0.1 * wet * rng.range (0.4, 1.0), rng.sym() * 0.7, 1.0);
            }
        }

        inline void tick (Rng& rng, Noise& nz, double* y)
        {
            double Fpl = 0.0, Fgr = 0.0; P = 0.0;
            if (std::abs (v) > 1e-4)
                for (int i = 0; i < kP; ++i)
                {
                    tp[i].tick (v, load[i], skin);
                    Fpl += tp[i].Fn - load[i] + 0.7 * tp[i].Ft;   // the scales feel each catch (the steady weight itself is silent)
                    Fgr += tp[i].Fn;
                    P += std::abs (tp[i].Ft * v);
                }
            // coiling: scale over scale, the squeeze rising
            if (squeeze > 0.01)
            {
                Tip& c = rub;
                c.tick (std::abs (v) * 0.5 + 0.01 * squeeze, M * 9.81 * (0.5 + 2.5 * squeeze), skin);
                rubF = c.Ft; Fpl += c.Ft * 1.5 + (c.Fn - M * 9.81 * (0.5 + 2.5 * squeeze));
            }
            // sand: grains knocked against each other at a rate set by the frictional power
            if (G->sand > 0.0 && P > 0.0 && rng.next() < P * G->sand * 300.0 / sr)
            {
                const double r = 0.15e-3 * std::pow (std::max (0.02, rng.next()), -0.3), vc = std::abs (v) * rng.range (0.1, 0.6) + 0.01;
                const double m = 4.18879 * r * r * r * 2650.0, tcs = std::max (0.5 / sr, Clicks::hertzTime (r, 7e10, 2650.0, vc));
                sand.spawn (t, sr, tcs, 2.0 * m * vc / (0.55 * tcs), rng.sym() * 0.9);
            }
            double sL, sR; sand.tick (t, sL, sR);
            double jL, jR; const double Fj = jawC.tick (t, jL, jR);
            const double op = plates.tick (plHP.run (Fpl)) * kPlate;
            const double oj = act == aStrike ? jaw.tick (Fj) * kJaw : 0.0;   // the jaws only close in a strike
            double sub, L, R; const double og = S.tick (t, rng, nz, Fgr * 0.3, sub, L, R) * kGround;
            const double ol = G->leaf > 0.0 ? leaves.tick() * kLeaf : 0.0;
            double bl, br; bub.tick (bl, br);
            double ow = 0.0;
            if (G->water > 0.0 || wet > 0.3) ow += wake.tick (v * 0.6, bodyD, bodyD * bodyD * 8.0, nz, wakeN) * kWake * std::max (G->water, wet);
            if (act == aStrike)
            {
                const double q = (double) t / (0.18 * sr);
                if (q < 1.2) { const double s = q < 1.0 ? std::sin (kPi * q) : 0.0; ow += air.tick ((2.0 + 5.0 * effort) * s * s, bodyD, bodyD * bodyD * 2.0, nz, airN) * kAir; }
            }
            CRN_P (0, op); CRN_P (1, og); CRN_P (2, sL + sR); CRN_P (3, ol); CRN_P (4, bl + br); CRN_P (5, ow); CRN_P (6, oj); CRN_P (7, sub);
            y[0] = (op + og + ol + ow + oj) * outG;
            y[1] = (sL * kSand + bl * kBub + L + ol * 0.3) * outG;
            y[2] = (sR * kSand + br * kBub + R - ol * 0.3) * outG;
            y[3] = sub * outG;
            ++t;
        }
    };

    // ======================================================================================================
    // CHITIN: an exoskeleton (a stiff, light shell with its own modes) on jointed legs (beams with their own modes).
    //  - Each footfall is a Hertz strike of a leg tip on the surface, the leg bending back; the force runs up the leg
    //    into the shell. A tarsus often slips a little after it lands (LuGre on the surface's profile).
    //  - Click (a click beetle): a peg held in a latch under rising load creaks by stick and slip; let go, its stored
    //    energy goes into the shell at once (an impulse of root 2 m E) as the peg hits its stop (Hertz), and the body
    //    hops and lands.
    //  - Leg stab: a fast, hard contact; in earth the leg sinks and is dragged out.
    //  - Mandible: two chitin blades closing (Hertz contact, into the jaws' modes), then grinding over each other's
    //    serrations (LuGre); wet, saliva bubbles.
    // ======================================================================================================
    struct Chitin
    {
        enum Act { aSkitter = 0, aClick, aStab, aMandible };
        Surface S;
        Modes<10> shell; Modes<8> jaw;
        Profile serr; Tip grind, latch;
        Clicks clk;
        BubblePool<8> bub;
        Biq rubHP;   // rubbing forces drive the shell and jaws only through what changes
        double sr = 48000.0, dt = 1.0 / 48000.0, size = 0.5, effort = 0.5, weight = 0.5, wet = 0.0, pm = 1.0;
        double bodyL = 0.02, legL = 0.015, ml = 0.001, mBody = 0.01, vleg = 1.0, fShell = 4000.0, legCouple = 1.0;
        int act = 0; long t = 0, endAt = 0; bool released = false;
        double gaitPh = 0.0, gaitRate = 5.0; int group = 0;
        long legAt[8] {}; bool legDue[8] {};
        long slipUntil = -1; double slipV = 0.0, slipN = 0.0;
        // click and mandible
        long relAt = -1, landAt = -1; double latchE = 0.0;
        long clackNext = 0; int clacks = 0, nClacks = 0; double clackPer = 0.04; long grindUntil = -1; double grindV = 0.0;
        long pullAt = -1;
        double outG = 1.0;
        // part balance: ground and leg, shell, jaws, the latch's peg
        static constexpr double kShell = 1.0, kJaw = 1.0, kTool = 5e-4, kClk = 0.12;

        void init (const Hit& h, double rate, Rng& rng, double& lenSec)
        {
            sr = rate; dt = 1.0 / sr; t = 0; act = h.action; released = false;
            size = h.size; effort = h.effort; weight = h.weight; wet = h.wet; pm = std::pow (2.0, h.pitch / 12.0);
            S.init (sr, h.kind, pm, rng, wet);
            bodyL = 0.004 * std::pow (40.0, size); legL = bodyL * 0.6;
            mBody = 1200.0 * bodyL * bodyL * bodyL * 0.15 * (0.6 + 0.8 * weight);
            ml = std::max (2e-5, mBody * 0.12);
            vleg = (0.3 + 1.2 * effort) * (0.5 + 0.5 * h.vel);
            // the shell: chitin plates; the legs: chitin beams (a fixed-free beam's first bend near 130 / L Hz)
            fShell = clampv (110.0 / bodyL * pm, 300.0, 0.25 * sr);
            shell.clear();
            {
                double ratio[16], shape[16]; const int nm = plateRatios (rng, 10, ratio, shape, 1.3);
                for (int i = 0; i < nm; ++i) shell.add (sr, fShell * ratio[i], clampv (6.9078 / (kPi * fShell * ratio[i] * 0.03), 0.003, 0.3), mBody * 0.3, shape[i], shape[i] * kTau * fShell * ratio[i]);
            }
            S.initTool (clampv (130.0 / legL * pm, 200.0, 0.35 * sr), 0.05, ml * 0.3, kTool);
            S.initFriction (rng, h.kind, ml, 2600.0, clampv (130.0 / legL, 100.0, 1700.0));
            jaw.clear();
            {
                double ratio[16], shape[16]; const int nm = beamRatios (rng, 8, ratio, shape);
                const double f1 = clampv (fShell * 0.8, 300.0, 0.25 * sr);
                for (int i = 0; i < nm; ++i) jaw.add (sr, f1 * ratio[i], clampv (6.9078 / (kPi * f1 * ratio[i] * 0.035), 0.003, 0.3), mBody * 0.05, shape[i], shape[i] * kTau * f1 * ratio[i]);
            }
            // the mandibles' serrations and the latch's ridge: fine chitin profiles
            serr.init (rng, 4e-6 * (0.5 + size), 0.08e-3 * (0.5 + 2.0 * size), 0.15e-3 * (0.5 + 2.0 * size), 0.7);
            grind.init (sr, ml * 0.5, mBody * 9.81, 2600.0, clampv (fShell * 0.4, 100.0, 1700.0), 0.5, 0.3, 0.03);
            latch.init (sr, ml, mBody * 9.81 * 3.0, 2600.0, clampv (fShell * 0.3, 100.0, 1700.0), 0.6, 0.3, 0.005);
            clk.clear(); bub.clear(); rubHP.hp (sr, 100.0, 0.7); rubHP.clear();
            legCouple = 0.6;
            gaitRate = (9.0 - 6.5 * size) * (0.6 + 0.8 * effort); gaitPh = 0.999; group = 0;
            for (auto& d : legDue) d = false;
            slipUntil = -1; relAt = landAt = pullAt = -1; latchE = 0.0; grindUntil = -1;
            switch (act)
            {
                case aSkitter: lenSec = 3.0; break;
                case aClick:
                {
                    // the latch loads for a moment, lets go; the hop lands after a flight of 2 v / g (short: squeezed)
                    relAt = (long) ((0.04 + 0.08 * (1.0 - effort)) * sr);
                    latchE = mBody * 9.81 * (0.02 + 0.05 * effort) * 10.0;   // stored energy (J): enough to fling it a few body heights
                    latch.x = rng.next() * serr.len; latch.settle (mBody * 9.81, serr);
                    const double vHop = std::sqrt (2.0 * latchE / mBody);
                    landAt = relAt + (long) (clampv (2.0 * vHop / 9.81 * 0.25, 0.06, 0.3) * sr);
                    lenSec = (double) landAt / sr + 0.4; break;
                }
                case aStab:
                    S.strike (0, 2.0 + 5.0 * effort, ml * 3.0, 0.00012);
                    if (h.kind == 4) pullAt = (long) ((0.08 + 0.1 * rng.next()) * sr);
                    lenSec = 0.6; break;
                default:
                    nClacks = 3 + (int) std::lround (3.0 * effort); clackPer = rng.range (0.03, 0.06) * (0.6 + 0.8 * size); clackNext = 0; clacks = 0;
                    grind.x = rng.next() * serr.len; grind.settle (mBody * 9.81, serr);
                    lenSec = nClacks * clackPer + 0.4; break;
            }
            endAt = (long) (lenSec * sr);
            outG = calGain (bChitin, act, h.kind);
        }
        // two chitin surfaces meeting: a Hertz pulse (its length from their size and speed) into the jaws and shell
        void clack (long at, Rng& rng, double a)
        {
            const double r = 0.15e-3 * std::pow (10.0, size), v = (0.3 + 1.2 * effort) * a;
            const double m = 4.18879 * r * r * r * 1200.0 * 20.0, tc = std::max (0.5 / sr, Clicks::hertzTime (r, 9e9, 1200.0, v));
            clk.spawn (at, sr, tc, 2.0 * m * v / (0.55 * tc), rng.sym() * 0.4);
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
                    // a tetrapod gait: the four legs of one group land together, spread a little in time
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
                        S.strike (at, vleg * rng.range (0.6, 1.1), ml, 0.00015);
                        if (rng.next() < 0.3 && slipUntil < t)   // the tarsus slips on landing
                        { slipUntil = at + (long) (rng.range (0.006, 0.02) * sr); slipV = vleg * rng.range (0.1, 0.4); slipN = ml * 9.81 * 20.0; }
                        if (wet > 0.05 && rng.next() < wet * 0.4) bub.spawn (sr, rng.range (0.5e-3, 1.8e-3), 0.012 * wet, rng.sym(), 1.0);
                    }
            }
            if (act == aClick)
            {
                if (t >= relAt && relAt >= 0)
                {
                    // let go: the stored energy into the shell at once, the peg hitting its stop
                    shell.impulse (std::sqrt (2.0 * mBody * 0.3 * latchE) * 0.05);
                    clack (t + (long) (rng.next() * kCR), rng, 1.3);
                    relAt = -1;
                }
                if (landAt >= 0 && t >= landAt)
                {
                    S.strike (t, std::sqrt (2.0 * latchE / mBody) * 0.5, mBody * 0.5, 0.0003);
                    if (rng.next() < 0.6) S.strike (t + (long) (rng.range (0.02, 0.05) * sr), std::sqrt (2.0 * latchE / mBody) * 0.15, mBody * 0.5, 0.0003);
                    landAt = -1;
                }
            }
            if (act == aStab && pullAt >= 0 && t >= pullAt)
            { slipUntil = t + (long) (0.06 * sr); slipV = 0.3 + 0.6 * effort; slipN = ml * 9.81 * 200.0; pullAt = -1; }
            if (act == aMandible && clacks < nClacks && t >= clackNext)
            {
                clack (t + (long) (rng.next() * kCR), rng, 0.8 + 0.2 * rng.next());
                if (wet > 0.05) bub.spawn (sr, rng.range (0.6e-3, 2.0e-3), 0.02 * wet, rng.sym() * 0.5, 1.0);
                ++clacks; clackNext = t + (long) (clackPer * rng.range (0.8, 1.2) * sr);
                grindUntil = t + (long) (clackPer * rng.range (0.4, 0.7) * sr); grindV = (0.02 + 0.08 * effort) * rng.range (0.7, 1.3);
            }
            if (t < slipUntil) { S.fv = slipV; S.fN = slipN; } else { S.fv = 0.0; S.fN = 0.0; }
        }

        inline void tick (Rng& rng, Noise& nz, double* y)
        {
            double sub, L, R;
            const double os = S.tick (t, rng, nz, 0.0, sub, L, R);
            double Fsh = S.lastF * legCouple;
            double Fj = 0.0;
            double cl, cr; const double Fc = clk.tick (t, cl, cr);
            if (act == aClick && relAt >= 0)
            {
                // the latch loading: the peg creeps in its groove under rising load (stick and slip)
                const double p = (double) t / std::max (1.0, (double) relAt);
                latch.tick (0.002 + 0.01 * p * p, mBody * 9.81 * (1.0 + 6.0 * p * p), serr);
                Fsh += rubHP.run (latch.Ft * 2.0);
            }
            if (act == aMandible)
            {
                Fj += Fc;
                double Fg = 0.0;
                if (t < grindUntil) { grind.tick (grindV, mBody * 9.81 * (1.0 + 2.0 * effort), serr); Fg = grind.Ft + grind.Fn; }
                Fj += rubHP.run (Fg);
                if (wet > 0.05 && t < grindUntil && rng.next() < wet * 40.0 / sr) bub.spawn (sr, rng.range (0.4e-3, 1.2e-3), 0.01 * wet, rng.sym() * 0.5, 1.0);
                Fsh += Fj * 0.3;
            }
            else Fsh += Fc;
            const double osh = shell.tick (Fsh) * kShell;
            const double oj = jaw.tick (Fj) * kJaw;
            double bl, br; bub.tick (bl, br);
            CRN_P (0, os); CRN_P (1, osh); CRN_P (2, oj); CRN_P (3, cl + cr); CRN_P (4, sub); CRN_P (5, L + R);
            y[0] = (os + osh + oj) * outG;
            y[1] = (L + bl + cl * kClk) * outG; y[2] = (R + br + cr * kClk) * outG;
            y[3] = sub * outG;
            ++t;
        }
    };

    // ======================================================================================================
    // BONE: a tube of bone (a free-free beam's modes, f1 near 250 / L Hz) built of fibers.
    //  - Crack and Snap: the bone is loaded; its fibers share the load (equal load sharing), the weakest gives, its load
    //    moves to the rest, and breaks run on in avalanches. Each break lets go the strain energy it held: a step of
    //    force into the bone's modes and a sharp crack (a Hertz-short pulse). As fibers go the bone loses stiffness, so
    //    its modes sink (f as the root of what is left) and the cracked faces rub (more damping). A snap goes all the
    //    way: the bone falls silent as one piece and its two halves ring on (shorter beams: higher).
    //  - Joint creak: one bone end turning against another under load, LuGre friction on their surfaces (dry bone
    //    sticks and slips, fresh cartilage is lubricated) into the joint's and the bone's modes.
    //  - Rattle: five bones hung on cords from a shaken frame, swinging into each other (Hertz contacts between
    //    neighbours), each ringing with its own modes.
    // ======================================================================================================
    struct BoneKind { double eta, weib, crumble, wet, mus, muk, rms; };
    inline const BoneKind& boneKind (int k)
    {
        static const BoneKind K[3] = {
            // eta    weibull crumble wet  mus   muk   rms
            { 0.010, 7.0,   0.3,   0.0, 0.50, 0.25, 3e-6 },   // Dry: brittle, avalanches
            { 0.030, 2.5,   1.0,   0.0, 0.60, 0.35, 6e-6 },   // Ancient: porous, many small breaks, crumbs
            { 0.060, 4.0,   0.1,   0.6, 0.10, 0.06, 1e-6 },   // Fresh: damped, wet, lubricated joints
        };
        return K[clampv (k, 0, 2)];
    }

    struct BoneM
    {
        enum Act { aCrack = 0, aSnap, aCreak, aRattle };
        static constexpr int kH = 5;
        const BoneKind* K = nullptr;
        Modes<12> bone; Modes<6> halfA, halfB; Modes<6> joint;
        Fibers fib; Kicks kk; Clicks cc;
        GrainPool<16> crumbs; BubblePool<10> bub;
        Profile jp; Tip jt; Biq jHP;
        struct Hang { double u = 0, v = 0, m = 0.05, k = 1, c = 0, dprev = 0; Modes<4> md; double side = 0; };
        Hang hb[kH];
        double kPair[kH] {}, lamH = 0.5, gap = 0.005, X = 0.0, XV = 0.0, Vt = 0.0, nextJerk = 0.0;
        double sr = 48000.0, dt = 1.0 / 48000.0, size = 0.5, effort = 0.5, weight = 0.5, wet = 0.0, pm = 1.0, f1 = 1000.0, boneLen = 0.15, mass = 0.1, J0 = 0.01;
        int act = 0; long t = 0, endAt = 0; bool released = false;
        double ld = 0.0, ldRate = 1.0, target = 1.0; bool snapped = false; int lastBroken = 0;
        double creakD = 1.0, creakN = 1.0;
        double outG = 1.0;
        // part balance: the bone, its halves, the crack itself, the joint, crumbs, the rattling bones
        static constexpr double kBone = 2.0, kHalf = 2.0, kCrack = 0.15, kJoint = 1.0, kCrumb = 1.0, kHang = 1.0;

        void init (const Hit& h, double rate, Rng& rng, double& lenSec)
        {
            sr = rate; dt = 1.0 / sr; t = 0; act = h.action; released = false;
            K = &boneKind (h.kind);
            size = h.size; effort = h.effort; weight = h.weight; wet = std::max (h.wet, K->wet); pm = std::pow (2.0, h.pitch / 12.0);
            boneLen = 0.05 * std::pow (12.0, size);
            f1 = clampv (250.0 / boneLen * pm * std::pow (2.0, (0.5 - weight) * 0.5) * rng.range (0.94, 1.06), 120.0, 0.2 * sr);
            mass = 1900.0 * boneLen * (boneLen / 12.0) * (boneLen / 12.0) * kPi * 0.5 * (0.6 + 0.8 * weight);
            bone.clear(); halfA.clear(); halfB.clear(); joint.clear();
            double ratio[16], shape[16]; const int nm = beamRatios (rng, 12, ratio, shape);
            for (int i = 0; i < nm; ++i)
            {
                const double f = f1 * ratio[i];
                bone.add (sr, f, clampv (6.9078 / (kPi * f * K->eta), 0.005, 1.5), mass * 0.25, shape[i], shape[i] * kTau * f * std::min (1.0, f / 1500.0));
            }
            // the two halves after a snap: free-free beams 0.45 and 0.55 of the length (frequency as one over length squared)
            for (int i = 0; i < 6 && i < nm; ++i)
            {
                const double fa = f1 / (0.45 * 0.45) * ratio[i], fb = f1 / (0.55 * 0.55) * ratio[i];
                halfA.add (sr, fa, clampv (6.9078 / (kPi * fa * K->eta * 1.5), 0.004, 0.8), mass * 0.11, shape[i], shape[i] * kTau * fa);
                halfB.add (sr, fb, clampv (6.9078 / (kPi * fb * K->eta * 1.5), 0.004, 0.8), mass * 0.14, shape[(i + 1) % nm], shape[(i + 1) % nm] * kTau * fb);
            }
            for (int i = 0; i < 6 && i < nm; ++i)
            {
                const double f = f1 * 0.6 * ratio[i];
                joint.add (sr, f, clampv (6.9078 / (kPi * f * K->eta * 1.6), 0.005, 0.8), mass * 0.4, shape[i], shape[i] * kTau * f);
            }
            J0 = 0.02 * mass * (0.5 + effort) * (0.5 + 0.5 * h.vel);
            fib.init (rng, K->weib); kk.clear(); cc.clear(); crumbs.clear(); bub.clear();
            ld = 0.0; snapped = false; lastBroken = 0;
            switch (act)
            {
                case aCrack:
                    // loaded quickly to partial failure: a crack, not a break
                    ldRate = 1.0 / ((0.015 + 0.08 * (1.0 - effort) + 0.04 * size) * sr); target = 0.35 + 0.35 * effort;
                    lenSec = 0.9; break;
                case aSnap:
                    ldRate = 1.0 / ((0.06 + 0.18 * (1.0 - effort)) * sr); target = 1.0;
                    lenSec = 1.2; break;
                case aCreak:
                    creakD = 0.6 + 1.2 * (1.0 - 0.5 * effort) * (0.7 + 0.6 * size);
                    creakN = mass * 9.81 * (20.0 + 60.0 * effort);
                    jp.init (rng, K->rms * (0.6 + 0.8 * size), 0.2e-3, 0.0, 0.0);
                    jt.init (sr, mass * 0.1, creakN, 2600.0, clampv (f1 * 0.5, 80.0, 1700.0), K->mus, K->muk, 0.02);
                    jt.x = rng.next() * jp.len; jt.settle (creakN * 0.1, jp); jHP.hp (sr, 60.0, 0.7); jHP.clear();
                    lenSec = creakD + 0.5; break;
                default:
                {
                    // the hung bones: each its own length and modes, a pendulum on its cord, a small gap between
                    gap = 0.004 + 0.01 * size;
                    for (int i = 0; i < kH; ++i)
                    {
                        Hang& b = hb[i];
                        const double Lb = boneLen * rng.range (0.35, 0.8);
                        b.m = 1900.0 * Lb * (Lb / 12.0) * (Lb / 12.0) * kPi * 0.5;
                        b.k = b.m * std::pow (kTau * rng.range (1.2, 2.5) / std::sqrt (0.5 + size), 2.0);
                        b.c = 2.0 * 0.05 * std::sqrt (b.k * b.m);
                        b.u = rng.sym() * gap * 0.3; b.v = 0.0; b.dprev = 0.0; b.side = -0.8 + 1.6 * i / (kH - 1);
                        b.md.clear();
                        double rr[16], sh[16]; const int nb2 = beamRatios (rng, 4, rr, sh);
                        const double fb = clampv (250.0 / Lb * pm, 150.0, 0.25 * sr);
                        for (int k = 0; k < nb2; ++k) b.md.add (sr, fb * rr[k], clampv (6.9078 / (kPi * fb * rr[k] * K->eta), 0.004, 1.0), b.m * 0.25, sh[k], sh[k] * kTau * fb * rr[k]);
                    }
                    // the contact between two bones: Hertz, stiff enough that a knock at 0.3 m/s lasts about 0.2 ms (at least
                    // ten samples, so the explicit solve stays stable at the hardest knocks)
                    for (int i = 0; i + 1 < kH; ++i)
                    {
                        const double ms = hb[i].m * hb[i + 1].m / (hb[i].m + hb[i + 1].m), vr = 0.3;
                        const double tcH = std::max (10.0 / sr, 0.2e-3), dmax = tcH * vr / 2.94;
                        kPair[i] = 5.0 * ms * vr * vr / (4.0 * std::pow (dmax, 2.5));
                    }
                    lamH = 2.0;
                    X = XV = Vt = 0.0; nextJerk = 0.0;
                    lenSec = 3.0; break;
                }
            }
            endAt = (long) (lenSec * sr);
            outG = calGain (bBone, act, h.kind);
        }
        double passSeconds() const { return act == aRattle ? 3.0 / (0.6 + 0.8 * effort) : (double) endAt / sr; }
        double loopPeriod() const { return 0.0; }
        void release() { if (! released) { released = true; endAt = t + (long) (1.2 * sr); } }
        bool done() const { return act == aRattle ? (released && t > endAt) : t > endAt; }

        void ctl (Rng& rng)
        {
            if ((act == aCrack || act == aSnap) && ! snapped)
            {
                // load rises (faster and faster as the bone gives); fibers break in order, avalanches included
                if ((double) fib.broken < target * Fibers::kN)
                {
                    ld += ldRate * kCR * (1.0 + 2.0 * ld);
                    const double pre = fib.intact();
                    fib.load (ld, [&] (double e)
                    {
                        if ((double) fib.broken >= target * Fibers::kN && act == aCrack) return;
                        const long at = t + (long) (rng.next() * kCR);
                        const double J = J0 * std::sqrt (e) * rng.range (0.5, 1.0);
                        kk.add (at, J * (rng.next() < 0.5 ? 1.0 : -1.0), 0, (int) std::lround (rng.range (0.03e-3, 0.07e-3) * sr));
                        // the crack's own report: very short (tens of microseconds), its force as the energy let go
                        cc.spawn (at, sr, rng.range (15e-6, 60e-6) * (1.0 + K->crumble), J * sr * 0.02 * rng.range (0.4, 1.0), rng.sym() * 0.6);
                        if (rng.next() < 0.3 * K->crumble) crumbs.spawn (at, sr, f1 * rng.range (3.0, 9.0), 2.76, 5.4, rng.range (0.004, 0.02), rng.sym() * 0.8, J * 6.0 * K->crumble);
                        if (wet > 0.05 && rng.next() < wet * 0.15) bub.spawn (sr, rng.range (0.4e-3, 1.5e-3), 0.05 * wet, rng.sym() * 0.6, 1.0);
                    });
                    const int nb = fib.broken - lastBroken; lastBroken = fib.broken;
                    if (nb > 0)
                    {
                        // stiffness lost: modes sink; cracked faces rub: more loss
                        bone.retune (std::sqrt (std::max (0.15, fib.intact())));
                        bone.damp (1.0 + 1.5 * (double) nb / Fibers::kN);
                    }
                    (void) pre;
                }
                if (act == aSnap && fib.gone())
                {
                    snapped = true;
                    bone.damp (8.0);   // no longer one beam
                    halfA.impulse (J0 * 4.0); halfB.impulse (-J0 * 3.0);
                    for (int i = 0; i < (int) (3 + 6 * K->crumble); ++i)
                        crumbs.spawn (t + (long) (rng.next() * 0.01 * sr), sr, f1 * rng.range (3.0, 9.0), 2.76, 5.4, rng.range (0.004, 0.03), rng.sym(), J0 * 8.0 * rng.range (0.3, 1.0));
                }
            }
            if (act == aRattle)
            {
                // the frame is shaken: sudden pulls to new speeds at random times, weaker after release
                double amp = 1.0;
                if (released) amp = std::max (0.0, 1.0 - (double) (t - (endAt - (long) (1.2 * sr))) / (0.4 * sr));
                nextJerk -= (double) kCR / sr;
                if (nextJerk <= 0.0)
                {
                    nextJerk = rng.expo (3.0 + 6.0 * effort) + 0.04;
                    // shaken back and forth (mostly the other way each time) at a speed that varies little, so one
                    // play is not a near-still frame and the next a hard shake
                    const double dir = (Vt > 0.0) == (rng.next() < 0.8) ? -1.0 : 1.0;
                    Vt = amp * dir * rng.range (0.6, 1.0) * (0.15 + 0.6 * effort);
                }
                if (amp <= 0.0) Vt = 0.0;
            }
        }

        inline void tick (Rng& rng, Noise& nz, double* y)
        {
            (void) nz;
            double Fb = kk.take (t, 0) * sr, Fj = 0.0;
            if (act == aCreak)
            {
                const double p = (double) t / (creakD * sr);
                const double drive = p < 1.0 ? std::pow (std::sin (kPi * p), 1.5) * (0.005 + 0.03 * effort) : 0.0;
                double Fr = 0.0;
                if (drive > 1e-5)
                {
                    jt.tick (drive, creakN * (0.3 + 0.7 * std::sin (kPi * std::min (1.0, p))), jp);
                    Fr = jt.Ft + 0.3 * jt.Fn;
                }
                Fr = jHP.run (Fr);
                Fj += Fr; Fb += Fr * 0.5;
                if (p >= 1.0 && p < 1.0 + 1.0 / (creakD * sr)) joint.impulse (J0 * 1.5);   // the socket settles
            }
            double oh = 0.0, hl = 0.0, hr = 0.0;
            if (act == aRattle)
            {
                XV += (Vt - XV) * 40.0 * dt; X += XV * dt;
                double F[kH + 1] {};
                for (int i = 0; i + 1 < kH; ++i)
                {
                    Hang& a = hb[i]; Hang& b = hb[i + 1];
                    const double d = (a.u) - (b.u + gap);
                    if (d > 0.0)
                    {
                        const double dd = (d - a.dprev) * sr;
                        double f = kPair[i] * d * std::sqrt (d) * (1.0 + lamH * dd); if (f < 0.0) f = 0.0;
                        F[i] -= f; F[i + 1] += f; a.dprev = d;
                    }
                    else a.dprev = 0.0;
                }
                for (int i = 0; i < kH; ++i)
                {
                    Hang& b = hb[i];
                    const double rel = b.u - (X + i * 0.0);
                    b.v += (-b.k * rel - b.c * (b.v - XV) + F[i]) / b.m * dt;
                    b.u += b.v * dt;
                    if (! std::isfinite (b.u)) { b.u = X; b.v = 0.0; }
                    const double o = b.md.tick (std::abs (F[i])) * kHang;
                    oh += o; hl += o * (0.5 - 0.5 * b.side); hr += o * (0.5 + 0.5 * b.side);
                }
            }
            double cl, cr2; cc.tick (t, cl, cr2);
            const double ob = bone.tick (Fb) * kBone;
            const double oa = (halfA.tick (0.0) + halfB.tick (0.0)) * kHalf;
            const double oj = joint.tick (Fj) * kJoint;
            double fl, fr, bl, br; crumbs.tick (t, fl, fr); bub.tick (bl, br);
            CRN_P (0, ob); CRN_P (1, oa); CRN_P (2, (cl + cr2) * kCrack); CRN_P (3, oj); CRN_P (4, fl + fr); CRN_P (5, oh); CRN_P (6, bl + br);
            const double main = ob + oa + oj + (cl + cr2) * kCrack * 0.5 + oh * 0.3;
            y[0] = main * outG;
            y[1] = (cl * kCrack + fl * kCrumb + bl + hl) * outG; y[2] = (cr2 * kCrack + fr * kCrumb + br + hr) * outG;
            y[3] = (ob + oa + oj) * 0.15 * (0.3 + size) * outG;
            (void) rng;
            ++t;
        }
    };

    // ======================================================================================================
    // FLESH: soft, wet tissue (heavily damped modes) with air and fluid in and on it.
    //  - Squelch: an air pocket squeezed shut. Its pressure rises as its volume shrinks; its mouth is a pair of wet
    //    lips (a mass on a spring, pressed shut) that the pressure forces open; the flow through them (Bernoulli)
    //    lowers the pressure on the lips, which snap shut again, so the pocket buzzes and splutters out. What is heard
    //    is the flow's rate of change (a monopole). Wet lips burst films (bubbles). Rotten flesh holds more gas and
    //    opens easily; slime is thick, opens late and buzzes slowly.
    //  - Tear: bundles of fibers in a row; the pull loads the first, its fibers fail in avalanches (each a crack into
    //    the tissue), the bundle goes, the pull drops and builds on the next; liquid bridges pop as it opens.
    //  - Gore drip: drops falling from a flow; each lands on a wet surface (a short Hertz-like impact), and often
    //    entrains a bubble whose pitch rises as it settles (the plip of a drop).
    //  - Wet impact: a heavy soft mass landing (Hunt-Crossley) into the tissue and the ground, air trapped under it
    //    bubbling out, and splash droplets thrown up and landing again after their flight (2 v / g).
    // ======================================================================================================
    struct FleshKind { double pOpen, lipF, zeta, gas, bubR, eta, weib; };
    inline const FleshKind& fleshKind (int k)
    {
        static const FleshKind K[3] = {
            // pOpen  lipF  zeta  gas  bubR eta   weibull
            { 1500.0, 1.0, 0.15, 1.0, 1.0, 0.12, 3.0 },   // Raw
            {  500.0, 0.7, 0.20, 1.8, 1.5, 0.18, 1.8 },   // Rotten: soft, gassy, gives easily
            { 2500.0, 0.5, 0.45, 1.2, 0.7, 0.10, 4.0 },   // Slime: thick, viscous
        };
        return K[clampv (k, 0, 2)];
    }

    struct Flesh
    {
        enum Act { aSquelch = 0, aTear, aDrip, aImpact };
        static constexpr int kB = 5;
        const FleshKind* K = nullptr;
        Modes<8> tissue; Modes<3> cav; Surface S;
        BubblePool<32> bub; Clicks cc; Kicks kk; Land hit;
        Fibers fb[kB]; int cur = 0;
        double sr = 48000.0, dt = 1.0 / 48000.0, size = 0.5, effort = 0.5, weight = 0.5, wet = 0.6, pm = 1.0, fsz = 1.0, Rm = 0.0025, M = 1.0;
        int act = 0; long t = 0, endAt = 0; double D = 0.5;
        // squelch: the pocket's volume and pressure; the lips (position, speed), their width and the flow
        double V0 = 2e-5, V = 2e-5, dV = 0.0, pr = 0.0, h = 0.0, hv = 0.0, h0 = -1e-4, lm = 1e-3, lk = 1.0, lc = 0.0, Wl = 0.01, Sl = 5e-5, Q = 0.0, Qprev = 0.0;
        bool open = false; OnePole absorb;
        // tear
        double pull = 0.0, pullRate = 1.0; int lastBroken = 0;
        // drips and splash: queued landings
        struct Drop { long at = 0; double r = 0.002, v = 1.0, a = 1.0; bool live = false; };
        Drop dr[16];
        double outG = 1.0;
        // part balance: the flow, the tissue, the cavity, bubbles, cracks, the ground
        static constexpr double kFlow = 5.0, kTissue = 4.0, kCav = 2.0, kBub = 1.0, kCrack = 0.25, kGround = 0.3;

        void init (const Hit& hh, double rate, Rng& rng, double& lenSec)
        {
            sr = rate; dt = 1.0 / sr; t = 0; act = hh.action;
            K = &fleshKind (hh.kind);
            size = hh.size; effort = hh.effort; weight = hh.weight; wet = hh.wet; pm = std::pow (2.0, hh.pitch / 12.0);
            fsz = std::pow (2.0, (0.5 - size));
            M = szLaw (size, 26.0) * (0.5 + weight);
            tissue.clear();
            {
                double ratio[16], shape[16]; const int nm = plateRatios (rng, 8, ratio, shape, 1.1);
                const double f1 = clampv (380.0 * fsz * pm, 60.0, 0.2 * sr);
                for (int i = 0; i < nm; ++i) tissue.add (sr, f1 * ratio[i], clampv (6.9078 / (kPi * f1 * ratio[i] * K->eta), 0.004, 0.2), M * 0.05, shape[i], shape[i] * kTau * f1 * ratio[i]);
            }
            cav.clear();
            {
                const double fc = clampv (110.0 * std::pow (2.0, (0.5 - size) * 2.0) * pm, 30.0, 2000.0); static const double cr[3] = { 1.0, 2.27, 3.9 };
                for (int i = 0; i < 3; ++i) cav.add (sr, fc * cr[i], 0.12 / (1.0 + 0.6 * i), M * 0.5, 1.0, kTau * fc * cr[i] / (1.0 + i));
            }
            S.init (sr, 4, pm, rng, wet);
            bub.clear(); cc.clear(); kk.clear(); hit.clear();
            for (auto& d : dr) d.live = false;
            Rm = 0.0025 * std::pow (3.0, size - 0.5) * K->bubR;
            absorb.setHz (sr, clampv (3500.0 * std::sqrt (fsz) * pm, 400.0, 0.4 * sr)); absorb.y = 0.0;
            switch (act)
            {
                case aSquelch:
                {
                    D = (0.2 + 0.35 * effort) * (0.7 + 0.6 * size);
                    V0 = 1.5e-5 * szLaw (size, 40.0) * K->gas; V = V0; pr = 0.0; Q = Qprev = 0.0;
                    // the lips: width with size, a few hundred hertz small to tens big, pressed shut so they open at pOpen
                    Wl = 0.01 * szLaw (size, 20.0); Sl = Wl * 0.02;
                    lm = 0.005 * szLaw (size, 20.0);
                    const double fl = clampv (120.0 * fsz * K->lipF * pm, 20.0, 800.0);
                    lk = lm * std::pow (kTau * fl, 2.0); lc = 2.0 * K->zeta * std::sqrt (lk * lm);
                    h0 = -K->pOpen * Sl / lk; h = h0; hv = 0.0; open = false;
                    lenSec = D + 0.6; break;
                }
                case aTear:
                    D = (0.4 + 0.9 * (1.0 - effort) + 0.3 * size);
                    for (int i = 0; i < kB; ++i) fb[i].init (rng, K->weib);
                    cur = 0; pull = 0.0; lastBroken = 0;
                    pullRate = (double) kB * 1.4 / (D * sr);
                    lenSec = D + 0.5; break;
                case aDrip:
                {
                    // drops from a slowing flow: each heavier than the gap lets it grow
                    const int n = 3 + (int) std::lround (3.0 * rng.next() + effort);
                    double at = 0.0, gap = rng.range (0.12, 0.2);
                    for (int i = 0; i < n && i < 16; ++i)
                    {
                        const double r = clampv (0.0018 * std::cbrt (gap / 0.15) * (0.7 + 0.6 * size), 0.8e-3, 3.5e-3);
                        dr[i] = { (long) (at * sr), r, std::sqrt (2.0 * 9.81 * (0.3 + 0.9 * effort)), (1.0 - 0.08 * i), true };
                        at += gap; gap *= rng.range (1.2, 1.6);
                    }
                    lenSec = at + 0.6; break;
                }
                default:
                {
                    const double v = (1.0 + 3.0 * effort) * (0.5 + 0.5 * hh.vel);
                    hit.add (0, M * 0.5, v, 0.01 + 0.03 * size, 0.92);
                    // splash: droplets thrown up, each landing after its flight
                    const int n = 4 + (int) (wet * 10.0 * (0.5 + effort));
                    for (int i = 0; i < n && i < 16; ++i)
                    {
                        const double vy = rng.range (0.3, 1.0) * std::sqrt (v) * (0.6 + 0.6 * wet);
                        dr[i] = { (long) ((0.01 + 2.0 * vy / 9.81 * rng.range (0.5, 1.0)) * sr), rng.range (0.6e-3, 2.5e-3), vy, rng.range (0.3, 0.8), true };
                    }
                    lenSec = 1.3; break;
                }
            }
            endAt = (long) (lenSec * sr);
            outG = calGain (bFlesh, act, hh.kind);
        }
        double passSeconds() const { return (double) endAt / sr; }
        double loopPeriod() const { return 0.0; }
        void release() {}
        bool done() const { return t > endAt; }
        double radius (Rng& rng) const { return Rm * std::exp (0.45 * (rng.next() + rng.next() + rng.next() - 1.5) * 1.6); }

        void ctl (Rng& rng)
        {
            const double dtc = (double) kCR / sr;
            if (act == aSquelch)
            {
                // the squeeze: the pocket's volume pressed down by most of itself over the first 70 % of D
                const double p = (double) t / (D * sr);
                dV = p < 0.7 ? -V0 * 0.8 * (kPi / (2.0 * 0.7 * D)) * std::sin (kPi * p / 0.7) : 0.0;
                // gas forced through the wet flesh around the lips bubbles out
                const int n = (int) (std::abs (Q) * 2e5 * wet * K->gas * dtc + rng.next());
                for (int i = 0; i < std::min (n, 3); ++i) bub.spawn (sr, radius (rng), 0.03 * rng.range (0.3, 1.0) * (0.4 + 0.6 * wet), rng.sym() * 0.8, 1.0);
            }
            else if (act == aTear && cur < kB)
            {
                pull += pullRate * kCR * (0.6 + 0.8 * rng.next());
                fb[cur].load (pull, [&] (double e)
                {
                    const long at = t + (long) (rng.next() * kCR);
                    const double J = M * 2e-3 * std::sqrt (e) * (0.5 + effort);
                    kk.add (at, J * (rng.next() < 0.5 ? 1.0 : -1.0), 0);
                    cc.spawn (at, sr, rng.range (0.1e-3, 0.4e-3), J * sr * 0.01, rng.sym() * 0.7);   // a fibre's snap: soft tissue, slower than bone
                    if (wet > 0.05 && rng.next() < 0.25 * wet) bub.spawn (sr, radius (rng) * 0.5, 0.025 * wet * rng.range (0.4, 1.0), rng.sym() * 0.7, 1.5);   // a liquid bridge pops
                });
                if (fb[cur].gone())
                {
                    // the bundle has gone: the tissue springs back (a lurch into the cavity), the pull builds on the next
                    cav.impulse (M * 1e-3 * (0.5 + effort));
                    ++cur; pull *= 0.25;
                }
                if (wet > 0.05 && rng.next() < 0.4 * wet) bub.spawn (sr, radius (rng), 0.02 * wet, rng.sym() * 0.8, 1.0);   // the opening sucks air through the wet
            }
            else if (act == aImpact && t < (long) (0.15 * sr))
            {
                // air trapped under the mass bubbling out
                const int n = (int) ((200.0 + 300.0 * effort) * (0.3 + wet) * (1.0 - (double) t / (0.15 * sr)) * dtc + rng.next());
                for (int i = 0; i < n; ++i) bub.spawn (sr, radius (rng), 0.04 * rng.range (0.3, 1.0) * (0.4 + 0.6 * wet), rng.sym() * 0.8, 1.0);
            }
            // drops landing: a short wet impact into the tissue, and (often) an entrained bubble that rises in pitch
            for (auto& d : dr)
                if (d.live && t + kCR > d.at)
                {
                    d.live = false;
                    const long at = std::max (t, d.at);
                    const double m = 4.18879 * d.r * d.r * d.r * 1000.0, tcd = clampv (d.r / std::max (0.2, d.v), 0.2e-3, 3e-3);
                    cc.spawn (at, sr, tcd, 2.0 * m * d.v / (0.55 * tcd) * d.a, rng.sym() * 0.5);
                    kk.add (at, m * d.v * d.a, 0);
                    if (rng.next() < (act == aDrip ? 0.75 : 0.35))
                        bub.spawn (sr, d.r * rng.range (0.25, 0.45) * K->bubR, 0.36 * d.a * (0.5 + 0.5 * wet), rng.sym() * 0.4, 3.0);
                }
        }

        inline void tick (Rng& rng, Noise& nz, double* y)
        {
            double flow = 0.0, Ft = kk.take (t, 0) * sr, Fc = 0.0;
            if (act == aSquelch)
            {
                // the pocket: dp = (K / V)(-dV - Q) dt, solved implicitly for the flow through the lips (closed form
                // in the root of the pressure, since Q = A sign(p) root(2 |p| / rho))
                const double Kb = 1.4e5, rho = 1.2, A = Wl * std::max (0.0, h);
                V = std::max (V0 * 0.05, V + dV * dt);
                const double g = dt * Kb / V;
                const double c1 = g * A * std::sqrt (2.0 / rho), rhs = pr + g * (-dV) - g * pr * 0.0;
                double sq;
                if (rhs >= 0.0) sq = 0.5 * (-c1 + std::sqrt (c1 * c1 + 4.0 * rhs));
                else            sq = 0.5 * (c1 - std::sqrt (c1 * c1 - 4.0 * rhs));
                pr = sq * std::abs (sq);
                pr -= pr * dt * 0.5;   // a slow leak through the tissue
                Q = A * std::sqrt (2.0 / rho) * sq;
                // the lips: pushed by the pocket's pressure, less the Bernoulli drop of the flow through them
                const double vel = A > 1e-12 ? Q / A : 0.0;
                // the wet film between shut lips holds them together until the pressure tears it (adhesion), so
                // the pocket vents in pops: pressure builds, the film lets go, a burst of flow, the lips slap shut
                const double Fadh = h <= 0.0 ? 0.6 * K->pOpen * Sl : 0.0;
                const double Fl = Sl * (pr - 0.3 * 0.5 * rho * vel * vel) - Fadh;
                const double hOld = h;
                hv += (Fl - lk * (h - h0) - lc * hv) / lm * dt;
                h += hv * dt;
                if (hOld > 0.0 && h <= 0.0) hv *= 0.15;   // wet tissue meets wet tissue: almost no bounce
                if (! std::isfinite (h) || ! std::isfinite (pr)) { h = h0; hv = 0.0; pr = 0.0; Q = 0.0; }
                const bool nowOpen = h > 0.0;
                if (nowOpen && ! open && wet > 0.05 && rng.next() < 0.7)   // the wet film between the lips bursts
                    bub.spawn (sr, radius (rng) * 0.7, 0.04 * wet * std::min (1.0, std::sqrt (std::max (0.0, pr)) / 40.0), rng.sym() * 0.5, 1.0);
                open = nowOpen;
                flow = absorb.lp ((Q - Qprev) * sr) * kFlow;   // the monopole: the rate of change of the flow
                Qprev = Q;
                Ft += pr * Sl * 0.2;
            }
            double cl, cr2; Fc = cc.tick (t, cl, cr2);
            double Fg = 0.0;
            if (act == aImpact) Fg = hit.tick (t, dt);
            const double ot = tissue.tick (Ft + Fg * 0.5 + Fc) * kTissue;
            const double oc = cav.tick (Fg * 0.3 + (act == aSquelch ? pr * Sl * 0.3 : 0.0)) * kCav;
            double sub = 0.0, L = 0.0, R = 0.0, os = 0.0;
            if (act == aImpact) os = S.tick (t, rng, nz, Fg, sub, L, R) * kGround;
            double bl, br; bub.tick (bl, br);
            CRN_P (0, flow); CRN_P (1, ot); CRN_P (2, oc); CRN_P (3, bl + br); CRN_P (4, cl + cr2); CRN_P (5, os + sub);
            const double main = flow + ot + oc + os + (bl + br) * kBub * 0.5;
            y[0] = main * outG;
            y[1] = (bl * kBub + cl * kCrack + L) * outG; y[2] = (br * kBub + cr2 * kCrack + R) * outG;
            y[3] = (sub + oc * 0.5) * outG;
            ++t;
        }
    };
}
