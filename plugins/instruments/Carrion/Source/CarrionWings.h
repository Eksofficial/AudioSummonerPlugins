#pragma once

// Carrion's wings, solved from the physics of a flapping wing (included from CarrionModels.h, after Surface).
//  - Kinematics: the stroke angle follows a measured flapping shape (a downstroke longer than the upstroke, turns
//    that are quick but not instant); every speed and acceleration below comes from it at each point along the wing.
//  - The force on the air: per strip of the wing, the quasi-steady normal force (1/2 rho Cn w|w| c dr) and the added
//    mass of air accelerated with it. The wing is a dipole: its far field is dF/dt / (4 pi c r), its near field
//    F / (4 pi r^2). That is the whump, and nothing else makes it.
//  - The air noise: per strip, turbulent edge noise (level from U^5 intensity, spectrum peaked at a Strouhal number of
//    the boundary layer) and the Aeolian tone shed by the leading-edge bones or the feather shafts (f = 0.198 U / d
//    (1 - 19.7 / Re), its bandwidth from the Reynolds number, level from U^6 intensity). Turbulence is random by
//    nature, so it starts as noise; its level, pitch and width are set from the flow at that strip, sample by sample.
//  - The membrane (dragon, bat, moth): a panel of the wing solved as a 2D mesh (finite differences, clamped on three
//    bones, free at the trailing edge), with Kirchhoff-Carrier tension (it stiffens as it stretches), loaded by the
//    air pressure of the stroke (which also damps it), the turbulent pressure on it, the inertia of the beating frame
//    and the chordwise flow (which can drive it into flutter). The snap at each turn and the luffing are not added:
//    they come out of the solve. Its sound is the panel's volume acceleration, as an unbaffled dipole.
//  - Feathers (and a moth's scales): each vane is an aeroelastic oscillator; past its critical speed the flow feeds it
//    (negative damping) and it flutters in a limit cycle, as measured on real flight feathers. Neighbouring feathers
//    slide over each other as the wing spreads and folds: stick and slip friction under the air's load, each slip a
//    kick to both vanes and a click of its own.
//  - The shoulder creaks under the load, the ground is struck on takeoff and landing, a wet wing sheds drops.
//  - A wing that takes off or flies by keeps beating as it goes; a shot ends on a fade, never cut off.
//  - Above 60 kHz the whole wing runs at half the host's rate (everything it makes lies under 24 kHz), interpolated.
//  - Real wings span about 70 dB from a moth to a dragon; the level is squeezed as the other bodies are (szLaw), and
//    calGain sets each kind and action at its defaults.

namespace crn
{
    struct WingKind
    {
        double rateMul, spanMul, aspect, stroke, sharp, downFrac, cnDown, cnUp;
        double membrane, memF1, memRho, memT60, kirch, slack;
        double feathers, vaneF, fold, boneD, clap, creak, ucrit;
    };
    inline const WingKind& wingKind (int k)
    {
        static const WingKind W[5] = {
            // rate  span  asp  strk  sharp down  cnD  cnU   memb  f1    rho   t60   kirch slack feath vaneF fold  boneD  clap creak ucrit
            { 1.00, 1.00, 2.4, 1.70, 0.80, 0.56, 1.9, 0.80, 1.0,  200,  0.50, 0.07, 40,  0.15, 0,    0,    0.15, 0.025, 0.0, 1.00, 1.0 },  // Dragon membrane
            { 1.15, 0.90, 2.8, 2.10, 0.78, 0.52, 1.8, 0.60, 1.0,  300,  0.25, 0.03, 80,  0.08, 0,    0,    0.35, 0.012, 0.0, 0.25, 1.0 },  // Bat leather
            { 0.90, 1.00, 3.2, 1.80, 0.75, 0.58, 1.6, 0.35, 0.0,  0,    0,    0,    0,   1.0,  8,    1300, 0.45, 0.012, 0.5, 0.55, 1.05 },  // Great feather
            { 0.85, 0.90, 3.4, 2.00, 0.75, 0.57, 1.6, 0.30, 0.0,  0,    0,    0,    0,   1.0,  8,    2100, 0.50, 0.009, 0.4, 0.10, 1.05 }, // Crow feather
            { 1.60, 0.35, 1.6, 2.60, 0.92, 0.50, 1.5, 1.20, 1.0,  1400, 0.08, 0.015, 20,  0.50, 4,    6500, 0.00, 0.004, 1.0, 0.00, 1.6 },  // Moth / fae
        };
        return W[clampv (k, 0, 4)];
    }
    // the balance of the parts for each kind (dB): set by measurement so that, at the kind's usual size, the wing's
    // air sits at 0 and the others where a recording of that animal puts them. Physics shapes each part; this only
    // weighs them against each other.
    struct WingVoice { double air, mem, fea, slip, clap, whump, creak, level; };
    inline const WingVoice& wingVoice (int k)
    {
        static const WingVoice V[5] = {
            //  air   mem    fea    slip   clap   whump  creak  level (the whole wing against the ground it lands on)
            {  0.0,  17.5,   0.0,   0.0,   0.0,   0.2, -16.2,  12.8 },   // Dragon membrane
            {  0.0,  33.9,   0.0,   0.0,   0.0,   7.0,   0.0,   9.2 },   // Bat leather
            {  0.0,   0.0,  14.7,  35.6,   0.0,   5.9,  -6.7,  17.1 },   // Great feather
            {  0.0,   0.0, -14.3,  11.7,   0.0,   8.7,   0.0,  17.2 },   // Crow feather
            {  0.0,  25.0, -41.8,  -5.2,  38.5,   3.1,   0.0,  -1.5 },   // Moth / fae
        };
        return V[clampv (k, 0, 4)];
    }
    inline double dbg (double db) { return std::pow (10.0, db / 20.0); }

    // strokes a second: about 13 for a sparrow, 1.3 for the biggest dragon; faster with effort
    inline double strokeRate (int kind, double size, double effort)
    {
        return 13.0 * std::pow (0.1, clampv (size, 0.0, 1.0)) * wingKind (kind).rateMul * (0.88 + 0.24 * clampv (effort, 0.0, 1.0));
    }
    // one wing's length (m): 9 cm at size 0 to 10 m at size 100
    inline double wingSpan (int kind, double size) { return wingKind (kind).spanMul * 0.08 * std::pow (120.0, clampv (size, 0.0, 1.0)); }

    // the stroke: S is +1 at the top, -1 at the bottom; dS its rate per unit phase. A smoothed triangle (sharp 0 is a
    // sine, 1 a triangle) on a warped phase, so the downstroke takes downFrac of the period and every derivative is
    // continuous (a wing's acceleration never jumps).
    inline void strokeShape (double ph, double K, double dsf, double& S, double& dS)
    {
        const double aK = std::asin (K), wa = (0.5 - dsf) * kTau / std::max (1e-6, 1.0 - std::cos (kTau * dsf));
        const double th = ph + wa * (1.0 - std::cos (kTau * ph)) / kTau, dth = 1.0 + wa * std::sin (kTau * ph);
        const double c = std::cos (kTau * th), s = std::sin (kTau * th);
        S = std::asin (K * c) / aK;
        dS = -K * kTau * s / (aK * std::sqrt (std::max (1e-9, 1.0 - K * K * c * c))) * dth;
    }

    struct Wings
    {
        enum Act { aFlap = 0, aTakeoff, aHover, aGlide, aLand, aFlyby };
        static constexpr int kStrips = 5, kMX = 6, kMY = 9, kNodes = kMX * kMY, kFea = 8;
        static constexpr double kRho = 1.2, kC0 = 343.0, kNu = 1.5e-5;
        // output gains of the parts, set once by ear against each other (the totals are calibrated by calGain)
        static constexpr double gEdge = 1.0, gTone = 0.9, gMem = 1.0, gVane = 1.0, gSlip = 1.0, gWhump = 1.0, gCreak = 1.2, gClap = 1.0;

        const WingKind* K = nullptr;
        int kindIx = 0;
        double sr = 48000.0, nb = 1.0, fs = 2.0, A = 1.0, Aj = 1.0, size = 0.5, effort = 0.5, weight = 0.5, wet = 0.0, pm = 1.0;
        double ph = 0.0, rate = 2.0, rateT = 2.0, Acur = 0.0, Atgt = 0.0, dA = 0.0;
        int act = 0, strokes = 0, nStrokes = 1; bool flapping = true, winding = false, released = false, stopAtTop = false, impactDone = false;
        double distMul = 1.0, distT = 1.0, dDist = 0.0, gDist = 1.0;
        long t = 0, impactAt = -1, endAt = 0, stopT = 0, relT = 0, goneAt = -1;

        // the wing
        double span = 1.0, chord = 0.3, mass = 1.0, Kshape = 0.8, utipRef = 10.0, ucritRef = 10.0, rL = 3.0, norm = 1.0;
        double rS[kStrips] {}, cS[kStrips] {}, dr = 0.1, maS[kStrips] {}, dS[kStrips] {};
        double phiD = 0.0, phiDprev = 0.0, phiDD = 0.0, dampStop = 0.999, jerkA = 0.01;   // stroke angular speed (rad/s), acceleration, settling
        double vf = 0.0, vfT = 0.0, gust = 0.0, gustS = 0.0;       // forward speed (m/s) and its gusts
        double spread = 1.0, spreadPrev = 1.0, spreadRate = 0.0, spreadG = 1.0, spreadA = 0.01;   // how far the wing is open, and how fast it opens
        double foldT = -1.0;                                        // after landing: folding away
        // force on the air (N), its high-passed copy, and the whump
        double F = 0.0, Fprev = 0.0; Biq Fhp; OnePole whLP;
        // air noise, per wing and strip
        SVF edgeF[2][kStrips], edgeL[2][kStrips], toneF[2][kStrips];
        double edgeA[2][kStrips] {}, edgeDA[2][kStrips] {}, toneA[2][kStrips] {}, toneDA[2][kStrips] {};
        // the membrane panels
        bool hasMem = false; int mx = kMX, my = kMY, nodes = kNodes;
        double mU[2][kNodes] {}, mP[2][kNodes] {};                  // displacement now and one step ago (m)
        double nodeA[2][kNodes] {}, nodeB[2][kNodes] {};            // how each node shares the turbulent pressure
        double fsM = 10000.0, dtM = 1e-4, stepAcc = 0.0, stepInc = 0.2, dxM = 0.01, lam0 = 0.2, s0 = 0.0, s1 = 0.0, rhoS = 0.2;
        double tension = 1.0, tenA = 0.5, loadIn = 0.0, Es[2] {}, patchR = 0.5, patchAreaGain = 1.0, memNz[2] {}, memNzA = 0.5;
        double memOut[2][2] {}; Biq memHP[2]; OnePole memLP[2];
        double clapKick = 0.0;
        // feathers or scale patches
        int nFea = 0;
        double fx[2][kFea] {}, fu[2][kFea] {}, fw0[kFea] {}, fw[kFea] {}, fc[kFea] {}, fsn[kFea] {}, fR[kFea] {}, fUc[kFea] {}, fG[2][kFea] {}, fZ = 0.03, fMu = 0.24;
        StickSlip rub[2][kFea]; double slipEnv[2] {}; OnePole slipHP[2], slipLP[2]; double fDrive[2][kFea] {};
        // the shoulder
        Modes<6> bone; StickSlip creak; double creakAmt = 0.0, creakRef = 1.0;
        // the clap
        Pulses clapP; double clapPrev = 0.0;
        Surface ground; bool useGround = false;
        BubblePool<10> drops;
        double outG = 1.0, feaScale = 1.0;
        // above 60 kHz the air noise and the feathers run at half the rate (all they make lies under 24 kHz)
        // above 60 kHz the whole wing runs at half the host's rate, its output interpolated (two host samples late, as one)
        int hostSub = 1, ctlN = 0; long hT = 0; double hPrev[4] {}, hCur[4] {};
        int sub = 1; double srA = 48000.0, nbA = 1.0, hAir[2][2] {}, hFea[2][2] {}, hSlip[2][2] {};
        double vAir = 1.0, vMem = 1.0, vFea = 1.0, vSlip = 1.0, vClap = 1.0, vWhump = 1.0, vCreak = 1.0;   // the part gains, as factors

        // ---------------------------------------------------------------------------------------------------- set up
        double tipSpeed (double amp, double strokeHz) const
        {
            double mx2 = 0.0;
            for (int i = 0; i < 64; ++i) { double S, d; strokeShape ((i + 0.5) / 64.0, Kshape, K->downFrac, S, d); mx2 = std::max (mx2, std::abs (d)); }
            return 0.5 * K->stroke * amp * mx2 * strokeHz * span;
        }

        void init (const Hit& h, double rate_, Rng& rng, double& lenSec)
        {
            hostSub = rate_ > 60000.0 ? 2 : 1; ctlN = 0; hT = 0; for (int c = 0; c < 4; ++c) hPrev[c] = hCur[c] = 0.0;
            sr = rate_ / hostSub; nb = std::sqrt (sr / 48000.0); t = 0;
            sub = sr > 60000.0 ? 2 : 1; srA = sr / sub; nbA = std::sqrt (srA / 48000.0);
            for (int w = 0; w < 2; ++w) for (int k = 0; k < 2; ++k) hAir[w][k] = hFea[w][k] = hSlip[w][k] = 0.0;
            kindIx = clampv (h.kind, 0, 4); K = &wingKind (kindIx); act = h.action;
            size = h.size; effort = h.effort; weight = h.weight; wet = h.wet; pm = std::pow (2.0, h.pitch / 12.0);
            fs = strokeRate (kindIx, size, effort) * std::pow (pm, 0.25);
            A = (0.55 + 0.45 * effort) * (0.45 + 0.55 * h.vel);
            Kshape = clampv (K->sharp, 0.0, 0.97);

            // the wing's size, mass and strips
            span = wingSpan (kindIx, size) / std::sqrt (pm); chord = span / K->aspect;
            mass = 10.0 * span * span * span * (0.5 + weight) * (1.0 + 0.3 * wet);
            dr = 0.8 * span / kStrips;
            for (int i = 0; i < kStrips; ++i)
            {
                rS[i] = span * (0.2 + 0.8 * (i + 0.5) / kStrips);
                const double taper = K->membrane > 0.0 ? 1.15 - 0.3 * (rS[i] / span) : 1.25 - 0.5 * (rS[i] / span);
                cS[i] = chord * taper;
                maS[i] = kRho * kPi * cS[i] * cS[i] * 0.25 * dr;                    // added mass of the strip
                dS[i] = K->boneD * span * (1.3 - 0.7 * (rS[i] / span));              // bone or shaft diameter there
                for (int w = 0; w < 2; ++w) { edgeF[w][i].clear(); edgeL[w][i].clear(); toneF[w][i].clear(); edgeA[w][i] = edgeDA[w][i] = toneA[w][i] = toneDA[w][i] = 0.0; }
            }
            utipRef = tipSpeed (A, fs);
            ucritRef = tipSpeed (0.55 + 0.45 * 0.7, strokeRate (kindIx, size, 0.7)) * K->ucrit * (1.0 + 0.8 * wet);
            rL = 2.0 + span;                                                         // where the listener stands (m)
            // loudness: each part keeps its physical shape within the sound; across sizes and efforts the level is squeezed
            {
                const WingVoice& V = wingVoice (kindIx);
                vAir = dbg (V.air); vMem = dbg (V.mem); vFea = dbg (V.fea); vSlip = dbg (V.slip); vClap = dbg (V.clap); vWhump = dbg (V.whump);
                vCreak = gCreak * dbg (V.creak + V.level);
            }
            norm = dbg (wingVoice (kindIx).level) * szLaw (size, 22.0) * std::pow (A / 0.78, 1.3) / (std::pow (std::max (0.3, utipRef), 2.75) * std::sqrt (span * chord) / (4.0 * kPi * rL));

            F = Fprev = 0.0; phiD = phiDprev = phiDD = 0.0; dampStop = std::exp (-1.0 / (0.04 * sr)); jerkA = 1.0 - std::exp (-1.0 / (0.006 * sr));
            Fhp.hp (sr, 12.0, 0.707); Fhp.clear(); whLP.setHz (sr, 900.0); whLP.y = 0.0;

            // the membrane panel: its lowest mode sets the panel's size for the wave speed of its skin
            hasMem = K->membrane > 0.0;
            if (hasMem)
            {
                const double fsz = std::pow (2.0, (0.5 - size) * 3.0);
                double f1 = std::min (2000.0, K->memF1 * fsz * pm * rng.range (0.92, 1.08));
                lam0 = 0.45;
                mx = f1 <= 1000.0 ? kMX : 4; my = f1 <= 1000.0 ? kMY : 6; nodes = mx * my;
                // a panel clamped on three sides, free at x = mx: f1 = (lam fsM / 2) sqrt((1/(2 Lx))^2 + (1/Ly)^2), grid units
                const double Lx = mx - 0.5, Ly = my - 1.0;
                const double geo = 0.5 * std::sqrt (1.0 / (4.0 * Lx * Lx) + 1.0 / (Ly * Ly));
                fsM = f1 / (lam0 * geo); dtM = 1.0 / fsM; stepInc = fsM / sr; stepAcc = 0.0;
                const double cSkin = 30.0 * std::pow (span, 0.25);                  // wave speed in the skin at rest tension (m/s)
                dxM = cSkin * dtM / lam0;                                            // the panel's grid spacing (m)
                rhoS = K->memRho * std::pow (span, 0.8) * (0.6 + 0.8 * weight) * (1.0 + 0.5 * wet);
                const double sigma0 = 6.9078 / (K->memT60 * (0.6 + 0.8 * (1.0 - wet)));
                s0 = sigma0 * dtM; s1 = 0.012;
                patchR = 0.6 * span;
                const double patchArea = (mx * dxM) * (my * dxM), wingArea = span * chord;
                patchAreaGain = std::sqrt (std::max (1.0, wingArea / std::max (1e-6, patchArea)));
                memNzA = 0.05;
                for (int w = 0; w < 2; ++w)
                {
                    for (int j = 0; j < kNodes; ++j) { mU[w][j] = mP[w][j] = 0.0; nodeA[w][j] = rng.range (0.4, 1.0); nodeB[w][j] = rng.range (0.2, 0.6); }
                    memOut[w][0] = memOut[w][1] = 0.0; memNz[w] = 0.0; Es[w] = 0.0;
                    memHP[w].hp (sr, clampv (kC0 / (kTau * chord), 15.0, 3000.0), 0.707); memHP[w].clear();
                    memLP[w].setHz (sr, std::min (0.3 * fsM, 0.45 * sr)); memLP[w].y = 0.0;
                }
                tension = 1.0; loadIn = 0.0; tenA = 1.0 - std::exp (-dtM / 0.003);
            }

            // feathers (or a moth's scale patches)
            nFea = (int) K->feathers;
            const double feaBase = K->vaneF * std::pow (2.0, (0.4 - size) * 1.2) * pm;
            for (int i = 0; i < nFea; ++i)
            {
                fR[i] = span * (0.35 + 0.65 * (i + 0.5) / std::max (1, nFea));
                fw0[i] = kTau * std::min (0.42 * srA, feaBase * rng.range (0.55, 1.6));
                fUc[i] = ucritRef * (fR[i] / span) * rng.range (0.8, 1.2);
                fw[i] = fw0[i]; fc[i] = std::cos (fw[i] / srA); fsn[i] = std::sin (fw[i] / srA);
                for (int w = 0; w < 2; ++w) { fx[w][i] = fu[w][i] = 0.0; fG[w][i] = 0.0; fDrive[w][i] = 0.0; rub[w][i].init (srA, 4000.0 / std::max (0.02, span), 0.3); }
            }
            {   // a vane's limit cycle has a fixed shape; what it radiates grows with the dynamic pressure and the wing's area, which
                // the loudness law above divides out: keep the feathers in step with the rest of the wing at every size
                const double spanR = wingSpan (kindIx, 0.5), chordR = spanR / K->aspect;
                double mx2 = 0.0; for (int i = 0; i < 64; ++i) { double S, d; strokeShape ((i + 0.5) / 64.0, Kshape, K->downFrac, S, d); mx2 = std::max (mx2, std::abs (d)); }
                const double uR = 0.5 * K->stroke * A * mx2 * strokeRate (kindIx, 0.5, effort) * spanR;
                feaScale = std::min (1.0, (std::pow (std::max (0.3, utipRef), 2.75) * std::sqrt (span * chord)) / (std::pow (std::max (0.3, uR), 2.75) * std::sqrt (spanR * chordR)));
            }
            fZ = 0.03 * (1.0 + 2.0 * wet); fMu = 400.0 * fZ;   // the limit cycle settles about 17 dB under the old trial value
            for (int w = 0; w < 2; ++w) { slipEnv[w] = 0.0; slipHP[w].setHz (srA, 1500.0 * pm); slipHP[w].y = 0.0; slipLP[w].setHz (srA, 7000.0); slipLP[w].y = 0.0; }

            // the shoulder
            bone.clear(); creakAmt = K->creak * sstep ((size - 0.4) / 0.45);
            {
                const double fsz = std::pow (2.0, (0.5 - size) * 3.0);
                double ratio[16], shape[16]; const int nm = beamRatios (rng, 6, ratio, shape);
                const double f1 = 330.0 * std::pow (fsz, 0.5) * pm;
                for (int i = 0; i < nm; ++i) bone.add (sr, f1 * ratio[i], 0.05, 0.5, shape[i], shape[i] * kTau * f1 * ratio[i]);
                bone.zero();
            }
            creak.init (sr, 260.0, 0.35);
            creakRef = 0.5 * kRho * K->cnDown * utipRef * utipRef * chord * span * 0.5;
            clapP.clear(); clapPrev = 0.0; clapKick = 0.0;
            useGround = act == aTakeoff || act == aLand;
            if (useGround) ground.init (sr, 0, pm, rng, wet);
            drops.clear();
            gust = gustS = 0.0; foldT = -1.0; vf = vfT = 0.0; dA = dDist = 0.0; gDist = 1.0; stopT = relT = 0; goneAt = -1;

            // the action's shape
            flapping = act != aGlide; winding = false; released = false; stopAtTop = false; impactDone = false; impactAt = -1;
            ph = 0.78; rate = rateT = fs; strokes = 0; distMul = distT = 1.0; dDist = 0.0;
            Acur = 0.0; Atgt = A; Aj = 1.0;
            spread = spreadPrev = spreadG = 1.0; spreadRate = 0.0; spreadA = 1.0 - std::exp (-1.0 / (0.008 * sr));
            switch (act)
            {
                case aFlap:    nStrokes = 1; ph = 0.82; Acur = A; lenSec = 1.0 / fs + 0.9; break;
                case aTakeoff: nStrokes = 4 + (int) std::lround (3.0 * effort); Acur = 0.7 * A; rate = fs * 1.15;
                               lenSec = nStrokes / fs + 1.2; spread = spreadPrev = spreadG = 0.2;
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
            // the wing is already moving when the sound starts: no jump in its speed
            if (flapping) { double S0, d0; strokeShape (ph, Kshape, K->downFrac, S0, d0); phiD = phiDprev = 0.5 * K->stroke * Acur * d0 * rate; }
            F = Fprev = 0.0;
            outG = calGain (bWings, act, h.kind);
        }
        double creatureMass() const { return 2.0 * szLaw (size, 30.0) * (0.5 + weight); }   // the ground's load (Surface's scale)
        double passSeconds() const { return act == aFlyby ? nStrokes / fs : (act == aHover || act == aGlide ? 3.0 / (0.6 + 0.8 * effort) : (double) endAt / sr); }
        double loopPeriod() const { return act == aHover ? 1.0 / rate : 0.0; }
        void release() { if (released) return; released = true; relT = t; if (act == aHover) stopAtTop = true; else if (act == aGlide) Atgt = 0.0; }
        bool done() const
        {
            if (act == aHover) return released && ! flapping && t > stopT + (long) (0.9 * sr);
            if (act == aGlide) return released && Acur < 1e-3 && t > relT + (long) (0.3 * sr);
            return t > endAt;
        }

        // ---------------------------------------------------------------------------------------------------- control
        void ctl (Rng& rng) { if (hostSub == 1 || (ctlN++ & 1) == 0) ctlCore (rng); }
        inline void tick (Rng& rng, Noise& nz, double* y)
        {
            if (hostSub == 1) { tickCore (rng, nz, y); return; }
            if ((hT++ & 1) == 0) { for (int c = 0; c < 4; ++c) hPrev[c] = hCur[c]; tickCore (rng, nz, hCur); for (int c = 0; c < 4; ++c) y[c] = hPrev[c]; }
            else for (int c = 0; c < 4; ++c) y[c] = 0.5 * (hPrev[c] + hCur[c]);
        }
        void ctlCore (Rng& rng)
        {
            if (act == aTakeoff)
            {
                const double p = clampv (strokes / 2.0 + ph * 0.5, 0.0, 1.0);
                Atgt = A * (0.7 + 0.3 * sstep (p));
                rateT = fs * (1.15 - 0.15 * clampv (strokes / 3.0, 0.0, 1.0));
                distT = strokes < nStrokes ? 1.0 + 2.2 * sstep ((strokes - 1.5) / std::max (1.0, nStrokes - 1.5)) : 5.0;
                vfT = utipRef * (0.1 + 0.5 * sstep (strokes / std::max (1.0, (double) nStrokes)));
            }
            else if (act == aLand)
            {
                distT = 1.0 + 1.2 * (1.0 - sstep ((double) t / std::max (1.0, (double) impactAt)));
                Atgt = A;
                vfT = impactDone ? 0.0 : utipRef * (0.5 - 0.4 * sstep ((double) t / std::max (1.0, (double) impactAt)));
                if (! impactDone && impactAt >= 0 && t >= impactAt)
                {
                    impactDone = true; flapping = false; foldT = 0.0;
                    const double M = creatureMass();
                    ground.pads.add (t, 0.03 + 0.06 * size, 9.81 * M * (3.0 + 3.0 * effort), sr);
                    ground.pads.add (t + (long) (0.12 * sr), 0.04 + 0.05 * size, 9.81 * M * 1.2, sr);
                    for (int i = 0; i < 4; ++i) ground.strike (t + (long) ((0.004 + 0.011 * i) * sr), 0.8 + effort, 0.03 * szLaw (size, 24.0), 0.0003);
                    // the body stops: the wing's frame decelerates hard (a jolt through the membrane and feathers)
                    clapKick = 0.6 * utipRef * A;
                }
            }
            else if (act == aGlide)
            {
                if (! released) Atgt = A * 0.8;
                const double S = 2.0 * span * chord;
                vfT = std::sqrt (2.0 * 9.81 * 10.0 * span * span * span * (0.5 + weight) / (kRho * S * 1.0)) * (0.8 + 0.3 * effort);
            }
            else if (act == aHover) { Atgt = A * Aj; vfT = flapping ? 0.15 * utipRef : 0.0; }
            else if (act == aFlyby) { Atgt = A * Aj; vfT = 0.7 * utipRef; distT = strokes < nStrokes ? 1.0 : 2.5; }
            else vfT = 0.25 * utipRef;
            // gusts: slow turbulence in the oncoming air (Dryden-like, about 1.5 Hz)
            gustS += (rng.sym() - gustS) * (1.0 - std::exp (-kTau * 1.5 * kCR / sr)) * 2.0;
            gust += (gustS - gust) * (1.0 - std::exp (-kTau * 1.5 * kCR / sr));
            vf += (vfT - vf) * (1.0 - std::exp (-kCR / (0.2 * sr)));
            if (winding) { Atgt = 0.0; if (act != aHover) vfT = 0.0; }   // the last stroke: the creature has gone (or settled), its air dies with it
            // envelope and distance glide toward their targets over a control period (a last stroke over about half a stroke)
            const double aCoef = winding ? 1.0 - std::exp (-kCR * rate / (0.3 * sr))
                               : act == aGlide && released ? 1.0 - std::exp (-kCR / (0.18 * sr)) : 1.0 - std::exp (-kCR / (0.05 * sr));
            dA = (Acur + (Atgt - Acur) * aCoef - Acur) / kCR;
            const double dCoef = 1.0 - std::exp (-kCR / (0.25 * sr));
            dDist = (distMul + (distT - distMul) * dCoef - distMul) / kCR;
            gDist = std::pow (std::max (1.0, distMul), -0.8);
            rate += (rateT - rate) * (1.0 - std::exp (-kCR / (0.3 * sr)));

            // the air noise of each strip: levels and filters for the next control period
            const double vfg = act == aGlide ? vf * Acur / std::max (1e-6, A * 0.8) : vf;
            const double vfe = vfg * (1.0 + (act == aGlide || act == aFlyby ? 0.18 : 0.06) * gust);
            for (int i = 0; i < kStrips; ++i)
            {
                const double w = -rS[i] * phiD;                          // the strip's speed through the air, normal to it
                const double U = std::sqrt (w * w + vfe * vfe), Un = std::max (0.05, U);
                const double c = cS[i] * (w < 0.0 ? 0.6 + 0.4 * spreadG : 1.0);
                // turbulent edge noise: intensity ~ U^5, peak at f = St U / delta*, delta* about 1.5 % of the chord
                const double fe = clampv (3.3 * Un / c * pm, 30.0, 0.42 * srA);
                const double ae = gEdge * std::pow (Un, 2.5) * std::sqrt (c * dr);
                // the Aeolian tone off the bones or shafts: Strouhal 0.198 with its Reynolds correction
                const double d = dS[i], Re = Un * d / kNu;
                const double ft = clampv (0.198 * Un / d * std::max (0.05, 1.0 - 19.7 / std::max (20.0, Re)) * pm, 25.0, 0.42 * srA);
                const double Q = Re < 300.0 ? 12.0 : clampv (8.0 * std::pow (300.0 / Re, 0.25), 1.2, 8.0);
                const double at = Re < 40.0 ? 0.0 : gTone * std::pow (Un, 3.0) * std::sqrt (d * dr) * 0.3;
                for (int s = 0; s < 2; ++s)
                {
                    edgeF[s][i].set (srA, fe * (s ? 1.04 : 0.97), 0.55);
                    edgeL[s][i].set (srA, fe * 4.0, 0.6);   // a boundary layer's spectrum falls steeply above its peak
                    toneF[s][i].set (srA, ft * (s ? 1.02 : 0.985), Q);
                    edgeDA[s][i] = (ae - edgeA[s][i]) * sub / kCR;
                    toneDA[s][i] = (at - toneA[s][i]) * sub / kCR;
                }
            }
            // feathers: flutter frequency rises with the flow (aerodynamic stiffness); growth past the critical speed
            for (int i = 0; i < nFea; ++i)
            {
                // a folded feather lies pressed under its neighbour and cannot flutter; a gliding wing holds its feathers locked
                const double w = -fR[i] * phiD, U = std::sqrt (w * w + vfe * vfe) * (0.3 + 0.7 * spreadG) / (act == aGlide ? 1.3 : 1.0);
                fw[i] = std::min (0.44 * kTau * srA, fw0[i] * (0.8 + 0.3 * U / std::max (0.1, fUc[i])));
                fc[i] = std::cos (fw[i] / srA); fsn[i] = std::sin (fw[i] / srA);
                const double over = (U - fUc[i]) / std::max (0.1, fUc[i]);
                for (int s = 0; s < 2; ++s) if (! std::isfinite (fx[s][i] + fu[s][i])) fx[s][i] = fu[s][i] = 0.0;   // checked here, not per sample
                for (int s = 0; s < 2; ++s)
                {
                    fG[s][i] = over > 0.0 ? 2.0 * fZ * fw[i] * 3.0 * over * (s ? 1.03 : 0.97) : 0.0;
                    fDrive[s][i] = 0.5 * kRho * U * U;                     // the dynamic pressure on that feather (Pa)
                }
            }
        }

        // ---------------------------------------------------------------------------------------------------- the membrane
        void meshStep (int w, double wP, double aP, double vfe, double qTurb, Rng& rng, Noise& nz)
        {
            double* u = mU[w]; double* up = mP[w];
            const double kLoad = dtM * dtM / rhoS * loadIn;
            const double lam2 = clampv (lam0 * lam0 * tension * (1.0 + K->kirch * Es[w]), 0.02, 0.40);
            const double half = 0.5 * kRho, cn = wP >= 0.0 ? K->cnDown : K->cnUp;
            const double slopeK = half * kTau * 0.3 * vfe * vfe / dxM;       // chordwise flow on the local slope (flutter)
            memNz[w] += (nz() - memNz[w]) * 0.35;                           // the turbulent gust on the panel
            const double gustP = memNz[w];
            double nextU[kNodes];
            double es = 0.0, vol = 0.0;
            const double inv = 1.0 / (1.0 + s0);
            for (int y = 0; y < my; ++y)
                for (int x = 0; x < mx; ++x)
                {
                    const int j = y * mx + x;
                    if (x == 0 || y == 0 || y == my - 1) { nextU[j] = 0.0; continue; }      // clamped on the bones
                    const double uc = u[j];
                    const double ul = u[j - 1], ud = u[j - mx], uu = u[j + mx];
                    const double ur = x == mx - 1 ? ul : u[j + 1];                       // free trailing edge
                    const double lap = ul + ur + ud + uu - 4.0 * uc;
                    const double pl = up[j - 1], pd = up[j - mx], pu = up[j + mx], pr = x == mx - 1 ? pl : up[j + 1];
                    const double lapP = pl + pr + pd + pu - 4.0 * up[j];
                    const double vel = (uc - up[j]) * fsM;
                    const double rel = wP - vel;
                    double p = half * cn * rel * std::abs (rel);                         // the stroke's pressure, which damps it too
                    p += slopeK * (ur - ul) * 0.5;                                       // the flow over its slope
                    p += qTurb * memNzA * (nodeA[w][j] * gustP + nodeB[w][j] * nz());    // turbulence
                    p -= rhoS * aP;                                                      // the beating frame
                    double un = (2.0 * uc - (1.0 - s0) * up[j] + lam2 * lap + s1 * (lap - lapP) + kLoad * p) * inv;
                    const double lim = 0.15 * mx * dxM;
                    un = clampv (fin (un), -lim, lim);
                    nextU[j] = un;
                    vol += un - 2.0 * uc + up[j];
                }
            for (int y = 0; y < my; ++y)
                for (int x = 0; x < mx - 1; ++x)
                {
                    const int j = y * mx + x;
                    const double gx = nextU[j + 1] - nextU[j]; es += gx * gx;
                    if (y < my - 1) { const double gy = nextU[j + mx] - nextU[j]; es += gy * gy; }
                }
            Es[w] = es / (dxM * dxM * std::max (1, 2 * nodes));
            for (int j = 0; j < nodes; ++j) { up[j] = u[j]; u[j] = nextU[j]; }
            // the clap or a landing jolt: the trailing edge is kicked
            if (clapKick > 0.0) for (int y = 1; y < my - 1; ++y) { const int j = y * mx + mx - 1; up[j] += clapKick * dtM * (w ? 1.0 : -1.0) * rng.range (0.7, 1.0); }
            // radiated: the panel's volume acceleration (per node area dx^2), rho0 / (4 pi r)
            memOut[w][0] = memOut[w][1];
            memOut[w][1] = kRho * vol * fsM * fsM * dxM * dxM / (4.0 * kPi * rL) * patchAreaGain;
        }

        // ---------------------------------------------------------------------------------------------------- per sample
        inline void tickCore (Rng& rng, Noise& nz, double* y)
        {
            Acur += dA; distMul += dDist;
            bool turnTop = false;
            double S = 0.0, dSp = 0.0;
            if (flapping)
            {
                ph += rate / sr;
                if (ph >= 1.0)
                {
                    ph -= 1.0;
                    if (stopAtTop || (act != aHover && act != aTakeoff && act != aFlyby && strokes >= nStrokes)) winding = true;   // the last stroke dies away
                    // (taking off and flying by, it keeps beating as it goes: the distance takes it away)
                    else if (! winding)
                    {
                        ++strokes; turnTop = true;
                        if (strokes == nStrokes && (act == aTakeoff || act == aFlyby)) goneAt = t;   // from here it flies away
                        if (act == aHover || act == aFlyby) Aj = 1.0 + 0.1 * rng.sym();
                        if (wet > 0.05) for (int i = 0; i < 1 + (int) (wet * 4.0); ++i) drops.spawn (sr, rng.range (0.8e-3, 2.5e-3), 0.015 * wet, rng.sym(), 1.0);
                    }
                }
            }
            if (flapping && winding && Acur < 0.03 * A) { flapping = false; stopT = t; }
            double phiNew = phiD * dampStop;   // not flapping: the wing comes to rest (it never stops dead)
            if (flapping)
            {
                strokeShape (ph, Kshape, K->downFrac, S, dSp);
                phiNew = 0.5 * K->stroke * Acur * dSp * rate;
                // the wing opens on the downstroke and half folds on the upstroke (the feathers slide)
                const double up = ph >= K->downFrac ? std::sin (kPi * (ph - K->downFrac) / (1.0 - K->downFrac)) : 0.0;
                spread = 1.0 - K->fold * up;
            }
            else
            {
                // between strokes or after them the wing settles open; after landing it folds away
                if (foldT >= 0.0) { foldT += 1.0 / sr; spread = std::max (0.0, 1.0 - foldT / (0.25 + 0.5 * size)); }
                else if (act == aTakeoff) spread = std::min (1.0, spread + 4.0 / sr);
            }
            if (act == aTakeoff && strokes == 0) spread = std::min (spread, 0.2 + 0.8 * sstep ((double) t / (0.15 * sr)));
            spreadG += (spread - spreadG) * spreadA;          // feathers and fingers take a few milliseconds to move
            spreadRate = (spreadG - spreadPrev) * sr; spreadPrev = spreadG;
            // the acceleration, with a finite jerk (muscle and tendon: a wing never changes its acceleration at once)
            phiDD += ((phiNew - phiD) * sr - phiDD) * jerkA; phiDprev = phiD; phiD = phiNew;

            // the clap at the top of the stroke: the two wings meet
            if (turnTop && K->clap > 0.0 && (kindIx == 4 || (act == aTakeoff && strokes <= 2 && effort > 0.4)))
            {
                const double vc = 0.25 * utipRef * Acur * K->clap;
                const double tc = 0.0006 * std::pow (std::max (0.05, span) / 0.1, 0.4);
                clapP.add (t, tc, vc, sr);
                clapKick = std::max (clapKick, vc);
                for (int s = 0; s < 2; ++s) for (int i = 0; i < nFea; ++i) fu[s][i] += vc * 0.05 * rng.range (0.5, 1.0) / std::max (1e-3, fw[i] / kTau / 1000.0);
            }

            // the force on the air (both wings): quasi-steady normal force plus added mass
            {
                double f = 0.0;
                for (int i = 0; i < kStrips; ++i)
                {
                    const double w = -rS[i] * phiD, a = -rS[i] * phiDD;
                    const double cn = w >= 0.0 ? K->cnDown : K->cnUp * (0.4 + 0.6 * spreadG);
                    f += 0.5 * kRho * cn * w * std::abs (w) * cS[i] * dr + maS[i] * a;
                }
                F = 2.0 * f;
            }
            if (t == 0) { Fprev = F; Fhp.z1 = -Fhp.b0 * F; Fhp.z2 = Fhp.b2 * F; }   // already moving: no step at the start
            const double dFdt = (F - Fprev) * sr; Fprev = F;
            const double Fh = Fhp.run (F);
            const double whump = gWhump * whLP.lp (dFdt / (4.0 * kPi * kC0 * rL) + Fh / (4.0 * kPi * rL * rL));

            // the air noise, per wing and strip
            const bool stepA = sub == 1 || (t & 1) == 0;
            double airW[2] = { 0.0, 0.0 };
            if (stepA) for (int s = 0; s < 2; ++s)
            {
                double a = 0.0;
                for (int i = 0; i < kStrips; ++i)
                {
                    edgeA[s][i] += edgeDA[s][i]; toneA[s][i] += toneDA[s][i];
                    a += edgeL[s][i].lp (edgeF[s][i].bp (nz() * nbA)) * edgeA[s][i];
                    if (toneA[s][i] > 0.0) a += toneF[s][i].bp (nz() * nbA) * toneA[s][i];
                }
                airW[s] = a / (4.0 * kPi * rL);
            }

            // the membrane panels, at their own rate
            double mem[2] = { 0.0, 0.0 };
            if (hasMem)
            {
                stepAcc += stepInc;
                if (stepAcc >= 1.0)
                {
                    stepAcc -= 1.0;
                    const double fl = flapping ? 1.0 : 0.0;
                    // the fingers fold on the upstroke (the panel goes slack) and spread fast just before the top: the panel
                    // is pulled taut while still billowed, which is the snap
                    double tk = act == aGlide ? 0.75 + 0.15 * gust : 0.9;
                    if (flapping && ph >= K->downFrac)
                    {
                        const double x = (ph - K->downFrac) / (1.0 - K->downFrac);
                        const double g = sstep (x / 0.3) * (1.0 - sstep ((x - 0.82) / 0.18));
                        tk = 1.0 - (1.0 - K->slack) * g * std::min (1.0, Acur / std::max (1e-6, A));
                    }
                    else if (flapping) tk = 1.0;
                    tension += (tk - tension) * tenA;
                    loadIn = std::min (1.0, loadIn + dtM / 0.03);
                    const double wP = -patchR * phiD * fl, aP = -patchR * phiDD * fl;
                    const double vfe = (act == aGlide ? vf * Acur / std::max (1e-6, A * 0.8) : vf) * (1.0 + 0.15 * gust);
                    const double qTurb = 0.5 * kRho * (wP * wP + vfe * vfe);
                    for (int s = 0; s < 2; ++s) meshStep (s, wP, aP, vfe, qTurb, rng, nz);
                    clapKick = 0.0;
                }
                for (int s = 0; s < 2; ++s)
                    mem[s] = gMem * memLP[s].lp (memHP[s].run (memOut[s][0] + (memOut[s][1] - memOut[s][0]) * stepAcc));
            }
            else if (clapKick > 0.0 && ! turnTop) clapKick = 0.0;

            // feathers: vanes that flutter in the flow, rubbing as the wing opens and folds
            double fea[2] = { 0.0, 0.0 }, slip[2] = { 0.0, 0.0 };
            if (nFea > 0 && stepA)
            {
                const double slide = std::abs (spreadRate) * span * 0.06;
                for (int s = 0; s < 2; ++s)
                {
                    double out = 0.0;
                    for (int i = 0; i < nFea; ++i)
                    {
                        const double q = fDrive[s][i];
                        // turbulent forcing on the vane (Pa, scaled to the vane's normalized motion)
                        fu[s][i] += nz() * nbA * q * 2e-5;
                        double x = fx[s][i], u = fu[s][i];
                        const double E = x * x + u * u;
                        const double ceff = 2.0 * fZ * fw[i] - fG[s][i] + fMu * fw[i] * E;
                        const double dec = clampv (1.0 - 0.5 * ceff / srA, 0.97, 1.002);
                        const double nx = (fc[i] * x + fsn[i] * u) * dec, nu = (-fsn[i] * x + fc[i] * u) * dec;
                        fx[s][i] = nx; fu[s][i] = nu;
                        out += nu * fw[i] * (i & 1 ? 1.0 : 0.8);
                    }
                    // the feathers slide over their neighbours: stick and slip under the air's load
                    double sl = 0.0;
                    for (int i = 0; i + 1 < nFea; ++i)
                    {
                        const double vrel = slide * (0.6 + 0.1 * i) + 0.02 * std::abs (fu[s][i] * fw[i] - fu[s][i + 1] * fw[i + 1]) * 1e-3;
                        const double jump = rub[s][i].tick (std::min (vrel, 2.0), rng);
                        if (jump > 0.0)
                        {
                            const double N = 0.2 + fDrive[s][i] / std::max (1.0, 0.5 * kRho * utipRef * utipRef);
                            const double J = jump * N * rng.range (0.3, 1.0);
                            fu[s][i] += J * 0.04; fu[s][i + 1] -= J * 0.04;
                            sl += J * (rng.next() < 0.5 ? -1.0 : 1.0);
                        }
                    }
                    fea[s] = gVane * out * 1e-4 * feaScale;
                    slip[s] = gSlip * slipLP[s].lp (slipHP[s].hp (sl)) * 0.04 * feaScale;   // a slip lasts a few tens of microseconds
                }
            }
            // at half rate: a new value every other sample, the one between halfway (two samples late, as one)
            for (int s = 0; s < 2; ++s)
            {
                if (stepA) { hAir[s][0] = hAir[s][1]; hAir[s][1] = airW[s]; hFea[s][0] = hFea[s][1]; hFea[s][1] = fea[s]; hSlip[s][0] = hSlip[s][1]; hSlip[s][1] = slip[s]; }
                if (sub > 1)
                {
                    const double k = stepA ? 0.0 : 0.5;
                    airW[s] = hAir[s][0] + (hAir[s][1] - hAir[s][0]) * k;
                    fea[s] = hFea[s][0] + (hFea[s][1] - hFea[s][0]) * k;
                    slip[s] = hSlip[s][0] + (hSlip[s][1] - hSlip[s][0]) * k;
                }
            }

            // the shoulder creaking under load
            double ob = 0.0;
            if (creakAmt > 0.0)
            {
                const double drive = std::abs (F) / std::max (1e-6, creakRef) * std::abs (phiD) / std::max (1e-3, kPi * fs) * Acur;
                const double sl = creak.tick (drive * creakAmt, rng);
                if (sl > 0.0) bone.impulse (sl * creakAmt * 0.019);
                ob = bone.tick (0.0) * vCreak;
            }
            // the clap: the derivative of its contact force
            const double cf = clapP.tick (t);
            const double clap = gClap * (cf - clapPrev) * 0.002 * K->clap; clapPrev = cf;

            double gsub = 0.0, gl = 0.0, gr = 0.0, gm = 0.0;
            if (useGround) gm = ground.tick (t, rng, nz, 0.0, gsub, gl, gr);
            double dl, dr2; drops.tick (dl, dr2);

            for (int s = 0; s < 2; ++s) { airW[s] *= vAir; mem[s] *= vMem; fea[s] *= vFea; slip[s] *= vSlip; }
            const double clapV = clap * vClap, whumpV = whump * vWhump;
            const double air = airW[0] + airW[1];
            CRN_P (0, air * norm); CRN_P (1, (fea[0] + fea[1]) * norm); CRN_P (2, (mem[0] + mem[1]) * norm); CRN_P (3, (slip[0] + slip[1]) * norm);
            CRN_P (4, clapV * norm); CRN_P (5, ob); CRN_P (6, whumpV * norm); CRN_P (7, gm + gsub);
#ifdef CRN_PROBE
            if (probeOnly >= 0)
            {
                const int o = probeOnly;
                for (int s = 0; s < 2; ++s) { if (o != 0) airW[s] = 0.0; if (o != 1) fea[s] = 0.0; if (o != 2) mem[s] = 0.0; if (o != 3) slip[s] = 0.0; }
                const_cast<double&> (clapV) = o == 4 ? clapV : 0.0; if (o != 5) ob = 0.0; const_cast<double&> (whumpV) = o == 6 ? whumpV : 0.0;
                if (o != 7) gm = gsub = gl = gr = 0.0;
            }
            const double air2 = airW[0] + airW[1];
#else
            const double air2 = air;
#endif
            const double wg = outG * gDist, n = norm;
            const double main = (air2 * 0.7 + (mem[0] + mem[1]) * 0.6 + (fea[0] + fea[1]) * 0.35 + (slip[0] + slip[1]) * 0.4 + clapV + whumpV * 0.25) * n + ob;
            // a shot ends on silence, never cut off: whatever still sounds fades over its last 0.3 s
            const double fade = act == aHover || act == aGlide ? 1.0
                              : goneAt >= 0 ? sstep ((double) (endAt - t) / std::max (1.0, (double) (endAt - goneAt)))
                              : sstep ((double) (endAt - t) / (0.3 * sr));
            y[0] = (main * wg + gm * outG) * fade;
            y[1] = (((airW[0] * 0.4 + mem[0] * 0.5 + fea[0] * 0.6 + slip[0] * 0.5) * n + dl) * wg + gl * outG) * fade;
            y[2] = (((airW[1] * 0.4 + mem[1] * 0.5 + fea[1] * 0.6 + slip[1] * 0.5) * n + dr2) * wg + gr * outG) * fade;
            y[3] = (whumpV * n * wg + gsub * outG) * fade;
            ++t;
        }
    };
}
