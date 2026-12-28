#pragma once

// The nine original Conflux Invocations (plain C++): The Void, The Echo, Decay, The Many,
// Disturbance, Displacement, The Veil, Fragmentation, Suppression.
// Every Invocation: prepare (sr), reset(), seed (s), control (e, clock) every kCtl samples,
// process (l, r) in place (its own Mix is inside), and public Omens.

#include "ConfluxCommon.h"

namespace cfx
{
    //==========================================================================
    // The Void (reverb): hungry, not washy.
    struct VoidInv
    {
        sk::Fdn8 fdn;
        sk::Env envIn, swell;
        double sr = 48000.0;
        double send = 0.5, hunger = 0.4, bloom = 0.2, mix = 0.45, tailGain = 1.2;
        double sendBoost = 1.0, hungerAdd = 0.0, widthSel = 0.5;     // from Bindings
        double hungerEnv = 0.0, tailEnv = 0.0, widthG = 1.0;
        double omHollow = 0.0, omHunger = 0.0;

        void prepare (double s)
        {
            sr = s;
            fdn.prepare (s, 2.0, 0xC0FFEEu);
            envIn.set (s, 0.003, 0.15);
            swell.set (s, 0.35, 0.8);
            reset();
        }
        void reset()
        {
            fdn.reset(); envIn.v = swell.v = 0.0;
            hungerEnv = tailEnv = omHollow = omHunger = 0.0;
        }
        void control (const double* e, const Clock& clk = Clock())
        {
            const double depth = nrm (e, pVdDepth), hold = nrm (e, pVdHold), dark = nrm (e, pVdDark);
            hunger = clampd (nrm (e, pVdHunger) + hungerAdd, 0.0, 1.0);
            bloom = nrm (e, pVdBloom);
            mix = nrm (e, pVdMix);
            send = (0.30 + 0.70 * depth) * sendBoost;
            fdn.set (0.5 + 1.2 * depth, 0.7 + 3.5 * depth + 15.0 * hold * hold, 14000.0 * std::pow(0.08, dark), 1.0);
            widthG = 0.15 + 1.7 * widthSel;
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            const double lv = envIn.process (m);
            hungerEnv += (std::min (1.0, lv * 5.0) * hunger - hungerEnv) * 0.0008;
            double tl, tr;
            fdn.process (m * send, tl, tr);
            const double sw = swell.process (m);
            const double gate = (1.0 - bloom) + bloom * std::min (1.0, sw * 5.0);
            tl *= gate * tailGain; tr *= gate * tailGain;
            const double mid = 0.5 * (tl + tr), side = 0.5 * (tl - tr) * widthG;
            tl = mid + side; tr = mid - side;
            const double duck = 1.0 - 0.9 * hungerEnv;
            l = l * (1.0 - mix) * duck + tl * mix * 2.0;
            r = r * (1.0 - mix) * duck + tr * mix * 2.0;
            tailEnv += ((std::abs (tl) + std::abs (tr)) * 3.0 - tailEnv) * 0.0006;
            omHollow = std::min (1.0, tailEnv);
            omHunger = std::min (1.0, hungerEnv / 0.9);
        }
    };

    //==========================================================================
    // The Echo (delay): each repeat is a ghost that ages (drifts in pitch, dulls, breaks up).
    // Ghosts spawn on hits only (Spawn above 0); the feedback loop does the ageing.
    struct EchoInv
    {
        sk::Ring ringL, ringR;
        sk::Shifter shL, shR;
        sk::Lp1 lpL, lpR;
        sk::Env fast, slow;
        sk::Rng rng;
        double sr = 48000.0, win = 1440.0;
        double Tcur = 15000.0, Tt = 15000.0, fb = 0.5, drift = 0.2, decayN = 0.3, spawnN = 0.3, mix = 0.4, lifeS = 3.0;
        double gate = 1.0, holdoff = 0.0, winLeft = 0.0, ts = 10.0, envOut = 0.0;
        double rotIn = 0.0;                                   // from the Decay Binding
        double omGhosts = 0.0, omAge = 0.0;

        void prepare (double s)
        {
            sr = s; win = 0.03 * s;
            const int n = (int) (1.7 * s) + 4096;
            ringL.init (n); ringR.init (n);
            shL.setWindow (win); shR.setWindow (win);
            fast.set (s, 0.001, 0.05); slow.set (s, 0.02, 0.4);
            reset();
        }
        void seed (uint32_t s) { rng.seed (s ^ 0x5EEDu); }
        void reset()
        {
            ringL.clear(); ringR.clear();
            fast.v = slow.v = 0.0;
            gate = 1.0; winLeft = 0.0; holdoff = 0.0; ts = 10.0; envOut = 0.0;
            lpL.s = lpR.s = 0.0; shL.phi = 0.0; shR.phi = 0.5;
            Tcur = Tt; omGhosts = omAge = 0.0;
        }
        void control (const double* e, const Clock& clk = Clock())
        {
            // Sync not Free: the delay time is a beat division of the shared clock (halved until it fits the ring)
            Tt = clk.seconds ((int) std::lround (e[pEcSync]), e[pEcTime] * 0.001) * sr;
            while (Tt > 1.6 * sr) Tt *= 0.5;
            spawnN = nrm (e, pEcSpawn);
            const double lifeN = nrm (e, pEcLife);
            lifeS = 0.4 + 9.0 * lifeN * lifeN;
            fb = clampd (std::exp (std::log (0.01) * (Tt / sr) / lifeS), 0.05, 0.94);
            drift = nrm (e, pEcDrift);
            decayN = clampd (nrm (e, pEcDecay) + 0.5 * rotIn, 0.0, 1.0);
            mix = nrm (e, pEcMix);
            lpL.c = lpR.c = sk::lpCoef (16000.0 * std::pow (0.1, decayN), sr);
            shL.setCents (drift * 45.0); shR.setCents (-drift * 45.0);
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            const double f = fast.process (m), sl = slow.process (m);
            holdoff -= 1.0; ts += 1.0 / sr;
            double target = 1.0;
            if (spawnN >= 0.02)
            {
                if (holdoff <= 0.0 && f > 0.004 && f > sl * (1.2 + spawnN * 3.5)) { winLeft = 0.14 * sr; holdoff = 0.08 * sr; ts = 0.0; }
                target = winLeft > 0.0 ? 1.0 : 0.0;
                if (winLeft > 0.0) winLeft -= 1.0;
            }
            else ts = 0.0;
            gate += (target - gate) * 0.01;

            Tcur += (Tt - Tcur) * 0.0004;
            const double base = std::max (8.0, Tcur - 0.5 * win);
            double aL = ringL.read (Tcur), aR = ringR.read (Tcur);
            const double b = std::min (1.0, drift * 8.0);
            if (b > 0.001)
            {
                aL = aL * (1.0 - b) + shL.process (ringL, base) * b;
                aR = aR * (1.0 - b) + shR.process (ringR, base) * b;
            }
            aL = lpL.process (aL); aR = lpR.process (aR);
            const double nz = decayN * 0.5;
            aL = aL * (1.0 - nz) + nz * rng.bip() * std::abs (aL) * 2.0;
            aR = aR * (1.0 - nz) + nz * rng.bip() * std::abs (aR) * 2.0;
            const double rg = 1.0 + 3.0 * rotIn;
            aL = std::tanh (aL * rg) / rg; aR = std::tanh (aR * rg) / rg;

            ringL.push (l * gate + aR * fb);
            ringR.push (r * gate + aL * fb);

            envOut += (std::abs (aL) + std::abs (aR) - envOut) * 0.0003;
            omGhosts = std::min (1.0, envOut * 4.0);
            omAge = clampd (ts / (lifeS * 0.6), 0.0, 1.0);
            l = l * (1.0 - 0.5 * mix) + aL * mix * 1.2;
            r = r * (1.0 - 0.5 * mix) + aR * mix * 1.2;
        }
    };

    //==========================================================================
    // Decay (distortion): the transfer curve is damaged by the sound that passes through it.
    //  pCoMode: Curve (the damaged curve), Bits (bit-depth + sample-rate reduction, pCoCrush), Circuit (circuit-bend: a seeded
    //  random walk of the transfer curve plus gated noise bursts, driven by Rot), Fold (west-coast wavefolder, pCoFold),
    //  Mangle (2-band split at 400 Hz, compression-like saturation per band). pCoBias offsets the input before the shaper
    //  (an asymmetry; Fold folds around it). Rot/Purify/Tone/Mix and the rotAdd hook work in every mode.
    struct CorrInv
    {
        double rotAdd = 0.0;                                    // 0..1, from the Rend Binding: added to the rot

        static constexpr int NT = 129;
        float tab[NT] {};
        double patA[NT] {}, patB[NT] {}, walk[NT] {};
        sk::Biquad toneL, toneR;
        sk::Env lvl;
        sk::Rng rng, rngN;
        double sr = 48000.0, pre = 1.0, comp = 1.0, rot = 0.0, rotRate = 0.35, purify = 0.2, mix = 1.0, phase = 0.0, spark = 0.0;
        double omRot = 0.0, omSpark = 0.0;
        bool purifyNow = false;
        int tick = 0;
        // modes
        int mode = 0, lastMode = 0;
        double bias = 0.0, crush = 0.5, fold = 0.5;
        double bitLevels = 64.0, holdStep = 0.1, holdCnt[2] {}, holdVal[2] {}, jitter = 0.0;    // Bits
        double burstLeft = 0.0, burstAmp = 0.0, gateN = 0.0;                                      // Circuit
        sk::Biquad xoL, xoR;                                                                      // Mangle
        double envLo[2] {}, envHi[2] {}, dLo = 1.0, dHi = 1.0, eA = 0.9, eR = 0.99;
        double dcX[2] {}, dcY[2] {};                                                              // DC blocker, used when Bias is set

        void prepare (double s) { sr = s; lvl.set (s, 0.002, 0.2); eA = sk::timeCoef (0.002, s); eR = sk::timeCoef (0.05, s); seed (1u); reset(); }
        void seed (uint32_t s)
        {
            rng.seed (s ^ 0xC0DEu);
            for (auto* pat : { patA, patB })
            {
                double ph[6], am[6];
                for (int h = 0; h < 6; ++h) { ph[h] = rng.uni() * sk::twoPi; am[h] = rng.range (0.4, 1.0) / (1.0 + 0.6 * h); }
                double mx = 1e-9;
                for (int i = 0; i < NT; ++i)
                {
                    const double x = (i - 64) / 64.0;
                    double v = 0.0;
                    for (int h = 0; h < 6; ++h) v += am[h] * std::sin (sk::pi * (h + 1) * x * 1.3 + ph[h]);
                    pat[i] = v; mx = std::max (mx, std::abs (v));
                }
                for (int i = 0; i < NT; ++i) pat[i] /= mx;
            }
            rngN.seed (s ^ 0xB10Cu);
            for (auto& w : walk) w = 0.0;
            build();
        }
        void reset()
        {
            lvl.v = 0.0; rot = 0.0; spark = 0.0; toneL.reset(); toneR.reset(); omRot = omSpark = 0.0;
            holdCnt[0] = holdCnt[1] = 1.0; holdVal[0] = holdVal[1] = 0.0; burstLeft = 0.0; gateN = 0.0;
            xoL.reset(); xoR.reset(); envLo[0] = envLo[1] = envHi[0] = envHi[1] = 0.0; dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0;
            build();
        }
        void build()
        {
            const double m = 0.5 + 0.5 * std::sin (phase);
            const double t18 = std::tanh (1.8);
            for (int i = 0; i < NT; ++i)
            {
                const double x = (i - 64) / 64.0;
                double y;
                if (mode == 2)       // Circuit: the curve wanders (seeded random walk, a little smoothing along the curve)
                {
                    const double w = (walk[std::max (0, i - 1)] + 2.0 * walk[i] + walk[std::min (NT - 1, i + 1)]) * 0.25;
                    y = std::tanh (1.8 * x) / t18 * (1.0 - 0.25 * rot) + w * (0.15 + 0.85 * rot) * 0.9;
                }
                else
                {
                    y = std::tanh (1.8 * x) / t18 * (1.0 - 0.35 * rot) + rot * 0.55 * (patA[i] * (1.0 - m) + patB[i] * m);
                    if (rot > 0.65) y = std::sin (y * (1.0 + (rot - 0.65) * 9.0) * 1.2);
                }
                tab[i] = (float) clampd (y, -1.2, 1.2);
            }
        }
        void control (const double* e, const Clock& clk = Clock())
        {
            const double dt = kCtl / sr;
            pre = 1.0 + nrm (e, pCoDrive) * 14.0;
            comp = 1.0 / std::pow (pre, 0.35);
            rotRate = nrm (e, pCoRot); purify = nrm (e, pCoPurify); mix = nrm (e, pCoMix);
            mode = std::max (0, std::min (4, (int) std::lround (e[pCoMode])));
            bias = e[pCoBias] * 0.005; crush = nrm (e, pCoCrush); fold = nrm (e, pCoFold);
            const double hz = 1200.0 * std::pow (16.0, nrm (e, pCoTone));
            toneL.lowpass (sr, hz, 0.7071);
            toneR.b0 = toneL.b0; toneR.b1 = toneL.b1; toneR.b2 = toneL.b2; toneR.a1 = toneL.a1; toneR.a2 = toneL.a2;
            const double lv = std::min (1.0, lvl.v * 4.0);
            rot += (rotRate * lv * 0.25 - (purify * (1.0 - lv) * 0.15 + purify * 0.004) + rotAdd * 0.6) * dt;
            if (purifyNow) { rot = 0.0; purifyNow = false; }
            rot = clampd (rot, 0.0, 1.0);
            phase += 0.3 * dt; if (phase > sk::twoPi) phase -= sk::twoPi;
            if (mode != lastMode) { lastMode = mode; build(); }
            if (mode == 1)           // Bits: bit depth 12 .. 2 (Rot takes up to 2 more), sample rate sr .. sr / 25
            {
                const double bits = std::max (1.5, 12.0 - 10.0 * crush - 2.0 * rot);
                bitLevels = std::pow (2.0, bits - 1.0);
                holdStep = 1.0 / (1.0 + std::pow (crush, 1.5) * 24.0 * (1.0 + 0.5 * rot));
                jitter = 0.5 * rot;
            }
            else if (mode == 2)      // Circuit: walk the curve, start and stop noise bursts (more of them as it rots)
            {
                for (int i = 0; i < NT; ++i)
                {
                    walk[i] += rng.bip() * 0.02 * (0.4 + rot) - walk[i] * 0.003;
                    walk[i] = clampd (walk[i], -1.0, 1.0);
                }
                if (burstLeft <= 0.0 && rng.uni() < (0.7 + 6.0 * rot) * dt)
                {
                    burstLeft = rng.range (0.004, 0.04) * sr; burstAmp = rng.range (0.1, 0.45) * (0.25 + rot);
                }
                gateN = std::min (1.0, lvl.v * 8.0);
            }
            else if (mode == 4)      // Mangle: bands, drives
            {
                xoL.lowpass (sr, 400.0, 0.7071);
                xoR.b0 = xoL.b0; xoR.b1 = xoL.b1; xoR.b2 = xoL.b2; xoR.a1 = xoL.a1; xoR.a2 = xoL.a2;
                dLo = 1.0 + 0.6 * (pre - 1.0) * (1.0 + 0.5 * rot);
                dHi = 1.0 + 1.0 * (pre - 1.0) * (1.0 + 1.5 * rot);
            }
            if ((++tick & 3) == 0) build();
        }
        inline double shape (double x) const
        {
            const double u = (clampd (x, -1.0, 1.0) + 1.0) * 64.0;
            const int i = std::min (127, (int) u);
            const double fr = u - i;
            return tab[i] * (1.0 - fr) + tab[i + 1] * fr;
        }
        // the non-Curve shapers (one channel; c = 0 left, 1 right)
        inline double shapeMode (double x, int c)
        {
            switch (mode)
            {
                case 1:   // Bits
                {
                    holdCnt[c] += holdStep;
                    if (holdCnt[c] >= 1.0)
                    {
                        holdCnt[c] -= 1.0;
                        if (jitter > 0.0) holdCnt[c] -= jitter * 0.5 * rngN.uni();
                        holdVal[c] = std::round (clampd (x, -1.0, 1.0) * bitLevels) / bitLevels;
                    }
                    return holdVal[c];
                }
                case 2:   // Circuit
                {
                    double v = x;
                    if (burstLeft > 0.0) v += rngN.bip() * burstAmp * gateN;
                    return shape (v);
                }
                case 3:   // Fold
                {
                    const double k = 1.0 + 3.5 * fold * (1.0 + 0.8 * rot);
                    return 0.8 * sk::sin01 (x * k * 0.25);
                }
                default:  // Mangle
                {
                    const double lo = (c ? xoR : xoL).process (x), hi = x - lo;
                    envLo[c] = std::abs (lo) > envLo[c] ? eA * envLo[c] + (1.0 - eA) * std::abs (lo) : eR * envLo[c] + (1.0 - eR) * std::abs (lo);
                    envHi[c] = std::abs (hi) > envHi[c] ? eA * envHi[c] + (1.0 - eA) * std::abs (hi) : eR * envHi[c] + (1.0 - eR) * std::abs (hi);
                    const double yl = std::tanh (lo * dLo / (0.5 + envLo[c] * dLo));
                    const double yh = std::tanh (hi * dHi / (0.5 + envHi[c] * dHi));
                    return (yl + yh) * 0.6;
                }
            }
        }
        inline double dcBlock (double x, int c)
        {
            const double y = x - dcX[c] + 0.9975 * dcY[c];
            dcX[c] = x; dcY[c] = y;
            return y;
        }
        inline void process (double& l, double& r)
        {
            lvl.process (std::max (std::abs (l), std::abs (r)));
            const double xl = l * pre, xr = r * pre;
            spark += ((std::abs (xl) > 1.0 || std::abs (xr) > 1.0 ? 1.0 : 0.0) - spark) * 0.002;
            // silence in = silence out: the curve of a rotted Decay (and any Bias) is not zero at 0, so below about -66 dB of input
            // the shaped signal fades out (full level whenever there is sound, so the 1.1.1 curve is unchanged then)
            const double live = std::min (1.0, lvl.v * 2000.0);
            double yl, yr;
            if (mode == 0 && bias == 0.0)
            {
                yl = toneL.process (shape (xl) * comp * live); yr = toneR.process (shape (xr) * comp * live);     // 1.1.1 path
            }
            else
            {
                if (burstLeft > 0.0) burstLeft -= 1.0;
                double sl, sr2;
                if (mode == 0) { sl = shape (xl + bias); sr2 = shape (xr + bias); }
                else { sl = shapeMode (xl + bias, 0); sr2 = shapeMode (xr + bias, 1); }
                sl *= comp * live; sr2 *= comp * live;
                if (bias != 0.0) { sl = dcBlock (sl, 0); sr2 = dcBlock (sr2, 1); }
                yl = toneL.process (sl); yr = toneR.process (sr2);
            }
            l = l * (1.0 - mix) + yl * mix;
            r = r * (1.0 - mix) + yr * mix;
            omRot = rot; omSpark = std::min (1.0, spark * 1.5);
        }
    };

    //==========================================================================
    // The Many (chorus): a choir with personalities.
    struct ManyInv
    {
        static constexpr int NV = 8;
        struct Voice { double phase = 0, rate = 0.3, depth = 2.0, base = 16.0, lag = 0.5, drift = 0.0, gain = 0.0, pl = 0.7, pr = 0.7, wander = 1.0; };
        sk::Ring ring;
        std::array<Voice, NV> v;
        sk::Rng rng;
        sk::Env dens;
        double sr = 48000.0, voicesN = 0.6, unrest = 0.4, spread = 0.7, lagN = 0.3, mix = 0.5, act = 4.0;
        // Harmonise: each voice takes a scale degree (a pitch ratio, +-12 semitones) through its own sk::Shifter on the mid ring
        std::array<sk::Shifter, NV> sh;
        double harm = 0.0, detCents = 0.0;
        double semi[NV] {};                                     // the semitone offset of each voice (key + scale degree)
        static constexpr double kScales[6][NV] = {              // degree i of Minor, Major, Dorian, Fifths, Whole Tone, Chromatic (folded to +-12)
            { 0, 2, 3, 5, 7, 8, 10, 12 }, { 0, 2, 4, 5, 7, 9, 11, 12 }, { 0, 2, 3, 5, 7, 9, 10, 12 },
            { 0, 7, -5, 12, -12, 5, 2, -7 }, { 0, 2, 4, 6, 8, 10, 12, -2 }, { 0, 1, 2, 3, 4, 5, 6, 7 } };
        double shardsIn = 0.0;                                  // from the Fragmentation Binding
        double omCrowd = 0.0, omUnrest = 0.0;

        void prepare (double s) { sr = s; ring.init ((int) (0.1 * s) + 64); dens.set (s, 0.01, 0.4); seed (1u); reset(); }
        void seed (uint32_t s)
        {
            rng.seed (s ^ 0xFA11u);
            for (int i = 0; i < NV; ++i)
            {
                auto& x = v[(size_t) i];
                x.phase = rng.uni(); x.rate = rng.range (0.12, 1.1); x.depth = rng.range (1.0, 3.5);
                x.base = rng.range (11.0, 26.0); x.lag = rng.uni(); x.wander = rng.range (0.4, 1.6);
                x.drift = 0.0; x.gain = 0.0;
            }
        }
        void reset()
        {
            ring.clear(); dens.v = 0.0; for (auto& x : v) { x.gain = 0.0; x.drift = 0.0; } omCrowd = omUnrest = 0.0;
            for (int i = 0; i < NV; ++i) { sh[(size_t) i].phi = (double) i / NV; sh[(size_t) i].setWindow (0.025 * sr); }
        }
        void control (const double* e, const Clock& clk = Clock())
        {
            voicesN = nrm (e, pMnVoices); lagN = nrm (e, pMnLag); spread = nrm (e, pMnSpread); mix = nrm (e, pMnMix);
            harm = nrm (e, pMnHarm);
            if (harm > 0.0005)
            {
                int key = (int) std::lround (e[pMnKey]); key = key > 6 ? key - 12 : key;               // C..F# up, G..B down
                const int sc = std::max (0, std::min (5, (int) std::lround (e[pMnScale])));
                detCents = e[pMnDetune];
                for (int i = 0; i < NV; ++i)
                {
                    double st = kScales[sc][i] + key;
                    while (st > 12.0) st -= 12.0;
                    while (st < -12.0) st += 12.0;
                    semi[i] = st;
                }
            }
            unrest = clampd (nrm (e, pMnUnrest) + 0.5 * shardsIn, 0.0, 1.0);
            const double target = 1.0 + voicesN * 7.0 + 3.0 * shardsIn;
            act = std::min ((double) NV, target * (0.55 + 0.45 * std::min (1.0, dens.v * 5.0)));
            double drifts = 0.0;
            for (int i = 0; i < NV; ++i)
            {
                auto& x = v[(size_t) i];
                x.drift += (rng.bip() * unrest * 0.9 * x.wander - x.drift * 0.03);
                x.drift = clampd (x.drift, -4.0, 4.0);
                if (harm > 0.0005)       // slow detune drift (cents), then the voice pitch
                    sh[(size_t) i].setCents (semi[i] * 100.0 + detCents * (0.6 * sk::sin01 (x.phase * 0.37 + 0.13 * i) + 0.4 * (2.0 * x.lag - 1.0) + 0.25 * x.drift / 4.0));
                drifts += std::abs (x.drift);
                const double side = (i & 1) ? 1.0 : -1.0;
                const double p = side * spread * (0.25 + 0.75 * (double) (i / 2) / 3.0);
                x.pl = std::cos ((p + 1.0) * sk::pi * 0.25); x.pr = std::sin ((p + 1.0) * sk::pi * 0.25);
            }
            omCrowd = act / NV;
            omUnrest = std::min (1.0, 0.6 * unrest + drifts / (NV * 4.0));
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            dens.process (m);
            ring.push (m);
            double wl = 0.0, wr = 0.0;
            for (int i = 0; i < NV; ++i)
            {
                auto& x = v[(size_t) i];
                const double tg = std::max (0.0, std::min (1.0, act - (double) i));
                x.gain += (tg - x.gain) * 0.0005;
                if (x.gain < 0.001) continue;
                x.phase += x.rate * (1.0 + unrest) / sr; if (x.phase >= 1.0) x.phase -= 1.0;
                const double ms = x.base + x.lag * lagN * 14.0 + x.depth * (0.5 + unrest) * std::sin (sk::twoPi * x.phase) + x.drift;
                const double dl = std::max (1.0, ms * 0.001 * sr);
                double s;
                if (harm > 0.0005)
                {
                    auto& shv = sh[(size_t) i];
                    s = (ring.read (dl) * (1.0 - harm) + shv.process (ring, std::max (2.0, dl - 0.5 * shv.win)) * harm) * x.gain;
                }
                else s = ring.read (dl) * x.gain;
                wl += s * x.pl; wr += s * x.pr;
            }
            const double norm = 1.0 / std::sqrt (std::max (1.0, act));
            const double dg = std::cos (mix * sk::pi * 0.5), wg = std::sin (mix * sk::pi * 0.5) * norm * 1.0;
            l = l * dg + wl * wg;
            r = r * dg + wr * wg;
        }
    };

    //==========================================================================
    // Disturbance (flanger): a comb that is dragged by an outside force and has mass.
    struct DistInv
    {
        sk::Ring ringL, ringR;
        double sr = 48000.0, x = 0.0, vel = 0.0, wph = 0.0;
        double depthMs = 3.0, massN = 0.5, pullN = 0.5, fb = 0.3, mix = 0.5, dly = 100.0;
        double pullIn = -1.0;                                   // from the Void Binding (-1 = none)
        double omBend = 0.0, omPull = 0.0;

        void prepare (double s) { sr = s; ringL.init ((int) (0.03 * s) + 64); ringR.init ((int) (0.03 * s) + 64); reset(); }
        void reset() { ringL.clear(); ringR.clear(); x = vel = 0.0; omBend = omPull = 0.0; }
        void control (const double* e, const Clock& clk = Clock())
        {
            const double dt = kCtl / sr;
            depthMs = 0.8 + 6.0 * nrm (e, pDsDepth);
            massN = nrm (e, pDsMass); pullN = nrm (e, pDsPull);
            fb = (e[pDsFeedback] * 0.01) * 0.85; mix = nrm (e, pDsMix);
            wph += dt * clk.hz ((int) std::lround (e[pDsSync]), 0.15); if (wph > 1.0e4) wph -= 1.0e4;     // Sync not Free: the wander is tempo-locked
            const double wander = std::sin (sk::twoPi * wph) * 0.6 + std::sin (sk::twoPi * wph * 2.37 + 1.3) * 0.4;
            double force = wander, f01 = 0.0;
            if (pullIn >= 0.0) { force = (1.0 - pullN * 0.7) * wander + pullN * 0.7 * (2.0 * pullIn - 1.0); f01 = pullN * pullIn; }
            else f01 = pullN * 0.25;
            const double m = 0.1 + 3.0 * massN, K = 60.0;
            const double acc = (force - x) * K / m - vel * 2.0 * std::sqrt (K / m) * 0.35;
            vel += acc * dt; x += vel * dt;
            x = clampd (x, -1.2, 1.2); vel = clampd (vel, -8.0, 8.0);
            dly = (0.4 + 0.5 * (1.0 + x) * depthMs) * 0.001 * sr;
            omBend = std::min (1.0, std::abs (x)); omPull = std::min (1.0, f01);
        }
        inline void process (double& l, double& r)
        {
            const double yl = ringL.read (dly), yr = ringR.read (dly);
            ringL.push (l + std::max (-2.0, std::min (2.0, yl * fb)));
            ringR.push (r + std::max (-2.0, std::min (2.0, yr * fb)));
            l = l * (1.0 - mix) + 0.6 * (l + yl) * mix;
            r = r * (1.0 - mix) + 0.6 * (r + yr) * mix;
        }
    };

    //==========================================================================
    // Displacement (phaser): the sweep also moves the sound between planes (middle and sides).
    struct DispInv
    {
        static constexpr int MAXST = 12;
        double zm[MAXST] {}, zs[MAXST] {};
        double sr = 48000.0, ph = 0.0, am = 0.3, as = 0.3, sg = 1.0, fbM = 0.0, fbS = 0.0, fbk = 0.2;
        double rateHz = 0.5, depth = 0.6, planes = 0.5, mix = 0.6;
        int stages = 6;
        double crowdIn = 0.0;                                   // from the Many Binding
        double omPlane = 0.5, omDrift = 0.5;

        void prepare (double s) { sr = s; reset(); }
        void reset() { for (int i = 0; i < MAXST; ++i) zm[i] = zs[i] = 0.0; fbM = fbS = 0.0; ph = 0.0; }
        void control (const double* e, const Clock& clk = Clock())
        {
            const double dt = kCtl / sr;
            stages = 2 + 2 * (int) std::lround (nrm (e, pPhStages) * 5.0);
            rateHz = clk.hz ((int) std::lround (e[pPhSync]), 0.05 * std::pow (80.0, nrm (e, pPhRate)));
            depth = nrm (e, pPhDepth); planes = clampd (nrm (e, pPhPlanes) + 0.4 * crowdIn, 0.0, 1.0); mix = nrm (e, pPhMix);
            fbk = 0.15 + 0.4 * depth;
            ph += dt * rateHz; if (ph >= 1.0) ph -= 1.0;
            const double c1 = 0.5 + 0.5 * depth * std::sin (sk::twoPi * ph);
            const double c2 = 0.5 + 0.5 * depth * std::sin (sk::twoPi * (ph + planes * 0.25));
            const double f1 = std::exp (std::log (250.0) + (std::log (5000.0) - std::log (250.0)) * c1);
            const double f2 = std::exp (std::log (250.0) + (std::log (5000.0) - std::log (250.0)) * c2);
            const double t1 = std::tan (sk::pi * std::min (f1, sr * 0.45) / sr), t2 = std::tan (sk::pi * std::min (f2, sr * 0.45) / sr);
            am = (t1 - 1.0) / (t1 + 1.0); as = (t2 - 1.0) / (t2 + 1.0);
            sg = 1.0 + planes * 0.9 * std::sin (sk::pi * ph);
            omPlane = 0.5 + 0.5 * std::sin (sk::twoPi * (ph + planes * 0.25));
            omDrift = 0.5 + 0.5 * std::sin (sk::twoPi * ph);
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r), s = 0.5 * (l - r);
            double xm = m + fbM * fbk, xs = s + fbS * fbk;
            for (int i = 0; i < stages; ++i)
            {
                const double ym = am * xm + zm[i]; zm[i] = xm - am * ym; xm = ym;
                const double ys = as * xs + zs[i]; zs[i] = xs - as * ys; xs = ys;
            }
            fbM = xm; fbS = xs;
            const double mo = m * (1.0 - 0.5 * mix) + xm * 0.5 * mix;
            const double so = (s * (1.0 - 0.5 * mix) + xs * 0.5 * mix) * sg;
            l = mo + so; r = mo - so;
        }
    };

    //==========================================================================
    // The Veil (filter): conceals whatever is loudest.
    struct VeilInv
    {
        static constexpr int NB = 6;
        sk::Biquad band[NB], peakL[NB], peakR[NB], shelfL, shelfR, lpL, lpR, lp2L, lp2R;
        sk::Env env[NB];
        double sr = 48000.0, cut[NB] {}, lastCut[NB] {}, hideN = 0.5, focusN = 0.6, mix = 1.0, aperture = 0.7, colour = 0.5;
        double rotIn = 0.0;                                     // from the Decay Binding
        double omConcealed = 0.0, omAperture = 0.7;
        static constexpr double fc[NB] = { 120.0, 300.0, 700.0, 1600.0, 3600.0, 8000.0 };

        void prepare (double s)
        {
            sr = s;
            for (int i = 0; i < NB; ++i) { band[i].bandpass (s, fc[i], 1.6); env[i].set (s, 0.005, 0.12); }
            reset();
        }
        void reset()
        {
            for (int i = 0; i < NB; ++i) { band[i].reset(); peakL[i].bypass(); peakR[i].bypass(); peakL[i].reset(); peakR[i].reset(); env[i].v = 0.0; cut[i] = lastCut[i] = 0.0; }
            shelfL.reset(); shelfR.reset(); lpL.reset(); lpR.reset(); lp2L.reset(); lp2R.reset();
            omConcealed = 0.0;
        }
        void control (const double* e, const Clock& clk = Clock())
        {
            hideN = nrm (e, pVlHide); focusN = nrm (e, pVlFocus); mix = nrm (e, pVlMix);
            colour = nrm (e, pVlColour);
            aperture = clampd (nrm (e, pVlAperture) * (1.0 - 0.55 * rotIn), 0.0, 1.0);
            double mx = 1e-9;
            for (int i = 0; i < NB; ++i) mx = std::max (mx, env[i].v);
            double total = 0.0;
            for (int i = 0; i < NB; ++i)
            {
                const double share = mx > 1.0e-4 ? std::pow (env[i].v / mx, 1.0 + focusN * 5.0) : 0.0;
                const double tgt = -hideN * 20.0 * share;
                cut[i] += (tgt - cut[i]) * 0.2;
                total += -cut[i];
                if (std::abs (cut[i] - lastCut[i]) > 0.05)
                {
                    peakL[i].peaking (sr, fc[i], 1.2, cut[i]);
                    peakR[i].b0 = peakL[i].b0; peakR[i].b1 = peakL[i].b1; peakR[i].b2 = peakL[i].b2;
                    peakR[i].a1 = peakL[i].a1; peakR[i].a2 = peakL[i].a2;      // coefficients only, each channel keeps its state
                    lastCut[i] = cut[i];
                }
            }
            omConcealed = std::min (1.0, total / (NB * 8.0) * 2.0);
            const double lpHz = 300.0 * std::pow (70.0, aperture);
            lpL.lowpass (sr, lpHz, 0.7071); lp2L.lowpass (sr, lpHz * 1.2, 0.7071);
            shelfL.highShelf (sr, 3000.0, (colour - 0.5) * 14.0);
            omAperture = aperture;
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            for (int i = 0; i < NB; ++i) env[i].process (band[i].process (m));
            double yl = l, yr = r;
            for (int i = 0; i < NB; ++i) { yl = peakL[i].process (yl); yr = peakR[i].process (yr); }
            yl = lp2L.process (lpL.process (shelfL.process (yl)));
            yr = processRight (yr);
            l = l * (1.0 - mix) + yl * mix;
            r = r * (1.0 - mix) + yr * mix;
        }
    private:
        inline double processRight (double y)
        {
            // right channel uses the left coefficients with its own state
            auto run = [] (sk::Biquad& st, const sk::Biquad& co, double x)
            {
                const double o = co.b0 * x + st.z1;
                st.z1 = co.b1 * x - co.a1 * o + st.z2;
                st.z2 = co.b2 * x - co.a2 * o;
                return o;
            };
            return run (lp2R, lp2L, run (lpR, lpL, run (shelfR, shelfL, y)));
        }
    };

    //==========================================================================
    // Fragmentation (granular): grains from the input, or from the Echo's ghosts.
    //  pFgReverse: chance (0..100%) that a grain plays backwards. pFgFreeze: stop writing new input into the source rings so grains
    //  keep reading the frozen material (faded over ~50 ms). pFgScramble: chance that a grain starts anywhere in the whole buffer.
    struct FragInv
    {
        double densityAdd = 0.0;                                // 0..1, from the Stammer Binding: each repeat feeds grains (raises the grain rate, up to x3)

        static constexpr int NG = 16;
        struct Grain { bool on = false; double t = 0, len = 1, d0 = 0, d = 0, ratio = 1, gl = 0.7, gr = 0.7; bool echo = false, rev = false; };
        sk::Ring ringL, ringR;
        std::array<Grain, NG> g;
        sk::Rng rng;
        const sk::Ring* lastL = nullptr; const sk::Ring* lastR = nullptr; int lastPos = -1;
        const sk::Ring* echoL = nullptr;                        // Echo Binding
        const sk::Ring* echoR = nullptr;
        double sr = 48000.0, srcN = 0.0, sizeMs = 100.0, rate = 12.0, scatter = 0.4, pitchSt = 0.0, mix = 0.35, spawnIn = 0.0, norm = 0.5, envW = 0.0;
        double revN = 0.0, scrN = 0.0, fz = 0.0, fzTarget = 0.0, fzC = 0.001;
        double omShards = 0.0, omSpill = 0.0;

        void prepare (double s) { sr = s; ringL.init ((int) (1.6 * s) + 1024); ringR.init ((int) (1.6 * s) + 1024); fzC = 1.0 - sk::timeCoef (0.0167, s); seed (1u); reset(); }
        void seed (uint32_t s) { rng.seed (s ^ 0x6A41u); }
        void reset() { ringL.clear(); ringR.clear(); for (auto& x : g) x.on = false; spawnIn = 0.0; envW = 0.0; omShards = omSpill = 0.0; fz = 0.0; }
        void control (const double* e, const Clock& clk = Clock())
        {
            srcN = nrm (e, pFgSource);
            const double sz = nrm (e, pFgSize), dn = nrm (e, pFgDensity);
            sizeMs = 15.0 + 400.0 * std::pow (sz, 1.6);
            rate = (4.0 + 60.0 * std::pow (dn, 1.5)) * (1.0 + 2.0 * clampd (densityAdd, 0.0, 1.0));
            scatter = nrm (e, pFgScatter); pitchSt = e[pFgPitch]; mix = nrm (e, pFgMix);
            revN = nrm (e, pFgReverse); scrN = nrm (e, pFgScramble); fzTarget = e[pFgFreeze] > 0.5 ? 1.0 : 0.0;
            norm = 0.9 / std::sqrt (std::max (1.0, rate * sizeMs * 0.001));
        }
        inline void spawn()
        {
            for (auto& x : g)
            {
                if (x.on) continue;
                x.on = true; x.t = 0.0;
                x.len = std::max (64.0, sizeMs * 0.001 * sr * rng.range (0.8, 1.2));
                x.echo = echoL != nullptr && rng.uni() < srcN;
                x.d0 = (0.02 + scatter * rng.uni() * 1.1) * sr + x.len * 0.5;
                x.ratio = std::pow (2.0, (pitchSt + scatter * rng.bip() * 5.0) / 12.0);
                const double p = scatter * rng.bip() * 0.9;
                x.gl = std::cos ((p + 1.0) * sk::pi * 0.25); x.gr = std::sin ((p + 1.0) * sk::pi * 0.25);
                x.rev = revN > 0.0 && rng.uni() < revN;          // (extra random draws only when these are set: defaults keep the 1.1.1 sequence)
                if (x.rev) x.d0 -= 0.5 * x.len;
                if (scrN > 0.0 && rng.uni() < scrN)              // start anywhere in the whole buffer
                {
                    const double maxD = (double) ringL.size * 0.9;
                    const double lo = 0.02 * sr + (x.rev ? 0.0 : std::max (2.0, (x.ratio - 1.0) * x.len + 2.0)) + (fz > 0.5 ? 0.15 * sr : 0.0);
                    double hi = maxD - (x.rev ? (1.0 + x.ratio) * x.len : std::max (0.0, 1.0 - x.ratio) * x.len);
                    if (hi < lo) hi = lo;
                    x.d0 = lo + (hi - lo) * rng.uni();
                }
                else if (fz > 0.5) x.d0 += 0.15 * sr;
                x.d = x.d0;
                return;
            }
        }
        inline void process (double& l, double& r)
        {
            double wstep = 1.0;                                  // how far the source rings advance per sample (0 while frozen)
            if (fz != fzTarget)
            {
                fz += (fzTarget - fz) * fzC;
                if (std::abs (fz - fzTarget) < 0.005) fz = fzTarget;
            }
            if (fz < 0.999) { const double wg = 1.0 - fz; ringL.push (l * wg); ringR.push (r * wg); }
            else wstep = 0.0;
            spawnIn -= 1.0;
            if (spawnIn <= 0.0) { spawn(); spawnIn = sr / rate * rng.range (0.7, 1.3); }
            double wl = 0.0, wr = 0.0;
            int active = 0;
            const double maxD = (double) ringL.size * 0.9;
            // the binding was switched off: its last grains play to their end from the echo's own buffer (this read a null pointer and crashed the host)
            if (echoL != nullptr) { lastL = echoL; lastR = echoR; }
            const bool echoMoves = lastL != nullptr && lastL->pos != lastPos;
            if (lastL != nullptr) lastPos = lastL->pos;
            for (auto& x : g)
            {
                if (! x.on) continue;
                if (x.echo && lastL == nullptr) { x.on = false; continue; }
                const double d = x.d;
                if (x.t >= x.len || d < 2.0 || d > maxD) { x.on = false; continue; }
                ++active;
                const double w = sk::hann01 (x.t / x.len);
                const sk::Ring& a = x.echo ? *lastL : ringL;
                const sk::Ring& b = x.echo ? *lastR : ringR;
                const double sl = a.read (d) * w, sr2 = b.read (d) * w;
                wl += sl * x.gl;
                wr += sr2 * x.gr;
                x.t += 1.0;
                const double adv = x.echo ? (echoMoves || echoL != nullptr ? 1.0 : 0.0) : wstep;
                x.d += x.rev ? x.ratio + adv : adv - x.ratio;
            }
            wl *= norm; wr *= norm;
            envW += ((std::abs (wl) + std::abs (wr)) * 2.0 - envW) * 0.001;
            omShards = std::min (1.0, (double) active / NG * 1.5);
            omSpill = std::min (1.0, envW);
            l = l * (1.0 - mix * 0.7) + wl * mix * 1.8;
            r = r * (1.0 - mix * 0.7) + wr * mix * 1.8;
        }
    };

    //==========================================================================
    // Suppression (compressor): restrains the whole Ritual, or one Invocation.
    struct SuppInv
    {
        double sr = 48000.0, thresh = -18.0, ratio = 4.0, restraint = 0.7, attC = 0.99, relC = 0.999, lvl = 0.0, lvC = 0.99;
        double grDb = 0.0, targetDb = 0.0, gain = 1.0, concealedIn = 0.0;
        int target = 0;                                         // 0 = whole ritual, else Inv + 1
        double omWeight = 0.0, omBreath = 0.0;

        void prepare (double s) { sr = s; lvC = sk::timeCoef (0.0015, s); reset(); }
        void reset() { lvl = grDb = targetDb = 0.0; gain = 1.0; omWeight = omBreath = 0.0; }
        void control (const double* e, const Clock& clk = Clock())
        {
            thresh = e[pSpThresh] - 6.0 * concealedIn; ratio = e[pSpRatio]; restraint = nrm (e, pSpRestraint);
            attC = sk::timeCoef (e[pSpAttack] * 0.001, sr); relC = sk::timeCoef (e[pSpRelease] * 0.001, sr);
            target = (int) std::lround (e[pSpTarget]);
            const double db = 20.0 * std::log10 (std::max (lvl, 1.0e-6));
            const double over = db - thresh, knee = 6.0;
            double gr = 0.0;
            if (over > knee * 0.5) gr = over * (1.0 - 1.0 / ratio);
            else if (over > -knee * 0.5) { const double q = over + knee * 0.5; gr = (1.0 - 1.0 / ratio) * q * q / (2.0 * knee); }
            targetDb = gr;
        }
        // feed the detector (a level) and get the linear gain to apply
        inline double step (double det)
        {
            const double a = std::abs (det);
            lvl = a > lvl ? lvC * lvl + (1.0 - lvC) * a : 0.9998 * lvl + 0.0002 * a;
            const bool up = targetDb > grDb;
            const double c = up ? attC : relC;
            grDb = c * grDb + (1.0 - c) * targetDb;
            gain = dbToLin (-grDb * restraint);
            omWeight = std::min (1.0, grDb / 18.0);
            omBreath += ((up ? 0.0 : (grDb > 0.2 ? 1.0 : 0.0)) - omBreath) * 0.001;
            return gain;
        }
    };
}
