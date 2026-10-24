#pragma once

// Matterize DSP (plain C++, no JUCE). A direct port of Matterize.jsfx v4.
//
//   1. 3-band extreme compression (each band has its own amount and level)
//   2. Crunch (bit and sample-rate crush, mids and highs only)
//   3. Drive (soft saturation)
//   4. Body (resonance that follows the amplitude)
//   5. Sub (octave-down weight)
//   6. Punch + Tail (transient shaper keyed from the input)
//   7. Push, then optional Clip, then a hard limiter at the ceiling
//   8. High Tame (low-pass after the limiter) and dry/wet

#include "MatterizeParams.h"
#include <algorithm>
#include <cmath>

namespace mz
{
    class MatterizeDsp
    {
    public:
        // Smallest gain seen since the last call to resetMeters() (1 = no reduction).
        double minGainLo = 1.0, minGainMid = 1.0, minGainHigh = 1.0, minGainLimiter = 1.0;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            reset();
        }

        void reset()
        {
            zLa1 = zLa2 = zLb1 = zLb2 = zRa1 = zRa2 = zRb1 = zRb2 = 0.0;
            lo.env = mid.env = hi.env = 0.0;
            holdCtr = 0; hL = hR = 0.0;
            bLowL = bBandL = bLowR = bBandR = 0.0;
            bodyEnv = bodyRef = 0.0;
            subPre = 0.0; subPos = 0; subPrev = 0; subFlip = 1.0; subEnv = 0.0; sub1 = sub2 = 0.0;
            kLp = fastEnv = slowEnv = 0.0; shapeGain = 1.0; shLpL = shLpR = 0.0;
            tmL1 = tmL2 = tmR1 = tmR2 = 0.0;
            limGain = 1.0;
            firstParams = true;
        }

        void resetMeters()
        {
            minGainLo = minGainMid = minGainHigh = minGainLimiter = 1.0;
        }

        // v[] holds the plain (unnormalised) parameter values in ParamIndex order.
        void setParams (const float* v)
        {
            const double macro = v[pMatter] / 100.0;

            // ---- Squash, per band (global amount x band amount) ----
            const double sGlobal = v[pSquash] / 100.0 * macro;
            setBand (lo,  std::min (sGlobal * v[pLowSq]  / 100.0, 1.5), v[pLowLvl]);
            setBand (mid, std::min (sGlobal * v[pMidSq]  / 100.0, 1.5), v[pMidLvl]);
            setBand (hi,  std::min (sGlobal * v[pHighSq] / 100.0, 1.5), v[pHighLvl]);

            const double attMs = v[pAttack], relMs = v[pRelease];
            lo.a  = std::exp (-1.0 / (attMs * 3.0 * 0.001 * sr));
            mid.a = std::exp (-1.0 / (attMs * 1.0 * 0.001 * sr));
            hi.a  = std::exp (-1.0 / (attMs * 0.5 * 0.001 * sr));
            lo.r  = std::exp (-1.0 / (relMs * 1.5 * 0.001 * sr));
            mid.r = std::exp (-1.0 / (relMs * 1.0 * 0.001 * sr));
            hi.r  = std::exp (-1.0 / (relMs * 0.7 * 0.001 * sr));

            // ---- Punch / Tail ----
            punchDb   = 16.0 * v[pPunch] / 100.0 * macro;
            tailDb    = 30.0 * v[pTail] / 100.0 * macro;
            kc        = std::exp (-2.0 * pi * 150.0 / sr);
            fastC     = std::exp (-1.0 / (0.004 * sr));
            slowC     = std::exp (-1.0 / (0.060 * sr));
            shapeRise = std::exp (-1.0 / (0.0015 * sr));
            shapeFall = std::exp (-1.0 / (0.015 * sr));
            shC       = std::exp (-2.0 * pi * 5000.0 / sr);

            // ---- Crunch ----
            crunchEff = std::min (v[pCrunch] / 100.0 * macro, 1.0);
            crN       = 1 + (int) std::floor (crunchEff * crunchEff * 14.0);
            qSteps    = std::pow (2.0, 15.0 - 11.0 * crunchEff);

            // ---- Drive, Body, Sub ----
            tDg       = 1.0 + 8.0 * (v[pDrive] / 100.0 * macro);
            tBodyAmt  = v[pBody] / 100.0 * macro;
            bodyHz    = v[pBodyFreq];
            bodySweep = v[pBodySweep];
            bodyA     = std::exp (-1.0 / (0.001 * sr));
            bodyR     = std::exp (-1.0 / (0.040 * sr));
            refDecay  = std::exp (-1.0 / (0.400 * sr));

            tSubEff   = v[pSub] / 100.0 * macro;
            subPreC   = std::exp (-2.0 * pi * 140.0 / sr);
            subRound  = std::exp (-2.0 * pi * 80.0 / sr);
            subAtk    = std::exp (-1.0 / (0.003 * sr));
            subRel    = std::exp (-1.0 / (0.040 * sr));

            // ---- Output ----
            tPush      = std::pow (10.0, v[pPush] / 20.0);
            ceilingLin = std::pow (10.0, v[pCeiling] / 20.0);
            tMix       = v[pMix] / 100.0;
            relLim     = std::exp (-1.0 / (0.080 * sr));
            clipEff    = std::min (v[pClip] / 100.0, 1.5);
            clipGain   = 1.0 + 2.0 * clipEff;

            tameOn = v[pTame] < 19500.0f;
            tameC  = std::exp (-2.0 * pi * std::min ((double) v[pTame], sr * 0.45) / sr);

            // ---- Band split (Butterworth low-passes, bands made by subtraction) ----
            const double f1 = std::min ((double) v[pXover1], sr * 0.2);
            const double f2 = std::min (std::max ((double) v[pXover2], f1 * 2.0), sr * 0.45);
            lowpass (f1, lb0, lb1, lb2, la1, la2);
            lowpass (f2, mb0, mb1, mb2, ma1, ma2);

            smoothC = 1.0 - std::exp (-1.0 / (0.010 * sr));

            if (firstParams)
            {
                dg = tDg; bodyAmt = tBodyAmt; subEff = tSubEff; pushLin = tPush; mixAmt = tMix;
                firstParams = false;
            }
        }

        // Processes one stereo sample in place.
        inline void process (double& xl, double& xr)
        {
            // Smooth the few gain-type values so automation never zippers
            dg      += (tDg      - dg)      * smoothC;
            bodyAmt += (tBodyAmt - bodyAmt) * smoothC;
            subEff  += (tSubEff  - subEff)  * smoothC;
            pushLin += (tPush    - pushLin) * smoothC;
            mixAmt  += (tMix     - mixAmt)  * smoothC;

            const double inL = xl, inR = xr;

            // ===== 1. Split into 3 bands =====
            double t = lb0 * inL + zLa1;
            zLa1 = lb1 * inL - la1 * t + zLa2;
            zLa2 = lb2 * inL - la2 * t;
            double lowL = t;
            const double restL = inL - lowL;
            t = mb0 * restL + zLb1;
            zLb1 = mb1 * restL - ma1 * t + zLb2;
            zLb2 = mb2 * restL - ma2 * t;
            double midL = t;
            double highL = restL - midL;

            t = lb0 * inR + zRa1;
            zRa1 = lb1 * inR - la1 * t + zRa2;
            zRa2 = lb2 * inR - la2 * t;
            double lowR = t;
            const double restR = inR - lowR;
            t = mb0 * restR + zRb1;
            zRb1 = mb1 * restR - ma1 * t + zRb2;
            zRb2 = mb2 * restR - ma2 * t;
            double midR = t;
            double highR = restR - midR;

            // ===== 2. Extreme compression per band =====
            const double gLo  = compress (lo,  std::max (std::abs (lowL),  std::abs (lowR)));
            const double gMid = compress (mid, std::max (std::abs (midL),  std::abs (midR)));
            const double gHi  = compress (hi,  std::max (std::abs (highL), std::abs (highR)));
            minGainLo   = std::min (minGainLo,   gLo);
            minGainMid  = std::min (minGainMid,  gMid);
            minGainHigh = std::min (minGainHigh, gHi);

            lowL  *= gLo  * lo.mk;   lowR  *= gLo  * lo.mk;
            midL  *= gMid * mid.mk;  midR  *= gMid * mid.mk;
            highL *= gHi  * hi.mk;   highR *= gHi  * hi.mk;

            // ===== 3. Crunch (mids and highs only) =====
            double mhL = midL + highL;
            double mhR = midR + highR;

            if (++holdCtr >= crN) { holdCtr = 0; hL = mhL; hR = mhR; }

            const double cqL = std::floor (hL * qSteps + 0.5) / qSteps;
            const double cqR = std::floor (hR * qSteps + 0.5) / qSteps;
            mhL = mhL * (1.0 - crunchEff) + cqL * crunchEff;
            mhR = mhR * (1.0 - crunchEff) + cqR * crunchEff;

            // ===== 4. Sub generator (octave divider) =====
            const double lm = 0.5 * (lowL + lowR);
            subPre = subPreC * subPre + (1.0 - subPreC) * lm;
            const double hy = 0.1 * subEnv + 0.00001;
            if (subPre > hy) subPos = 1; else if (subPre < -hy) subPos = 0;
            if (subPos && ! subPrev) subFlip = -subFlip;
            subPrev = subPos;
            const double sAbs = std::abs (subPre);
            subEnv = (sAbs > subEnv) ? (subAtk * subEnv + (1.0 - subAtk) * sAbs)
                                     : (subRel * subEnv + (1.0 - subRel) * sAbs);
            const double sq = subFlip * subEnv * 2.0;
            sub1 = subRound * sub1 + (1.0 - subRound) * sq;
            sub2 = subRound * sub2 + (1.0 - subRound) * sub1;
            const double subOut = sub2 * subEff * 1.5;

            // ===== 5. Sum bands and saturate =====
            double yL = sat ((lowL + mhL) * dg);
            double yR = sat ((lowR + mhR) * dg);

            // ===== 6. Body: resonance that follows the amplitude =====
            const double xm = 0.5 * (inL + inR);
            const double ab = std::abs (xm);
            bodyEnv = (ab > bodyEnv) ? (bodyA * bodyEnv + (1.0 - bodyA) * ab)
                                     : (bodyR * bodyEnv + (1.0 - bodyR) * ab);
            bodyRef = std::max (bodyEnv, bodyRef * refDecay);
            const double bodyDrive = std::min (bodyEnv / std::max (bodyRef, 0.00001), 1.0);
            const double fcB = std::min (bodyHz * std::pow (2.0, bodySweep * bodyDrive), sr / 8.0);
            const double fB = 2.0 * std::sin (pi * fcB / sr);
            constexpr double q1 = 1.0 / 3.0;

            bLowL += fB * bBandL;
            const double bHighL = yL - bLowL - q1 * bBandL;
            bBandL += fB * bHighL;

            bLowR += fB * bBandR;
            const double bHighR = yR - bLowR - q1 * bBandR;
            bBandR += fB * bHighR;

            yL += bBandL * q1 * bodyAmt * 2.0;
            yR += bBandR * q1 * bodyAmt * 2.0;

            // ===== 7. Add sub =====
            yL += subOut;
            yR += subOut;

            // ===== 8. Punch and Tail (keyed from the input) =====
            const double kin = 0.5 * (inL + inR);
            kLp = kc * kLp + (1.0 - kc) * kin;
            const double kh = std::abs (kin - kLp);
            fastEnv = fastC * fastEnv + (1.0 - fastC) * kh;
            slowEnv = slowC * slowEnv + (1.0 - slowC) * kh;
            const double rr  = (fastEnv + 0.000001) / (slowEnv + 0.000001);
            const double trn = std::max (std::min ((rr - 1.0) / 0.8, 1.0), 0.0);
            const double dcy = std::max (std::min ((1.0 - rr) / 0.5, 1.0), 0.0);
            const double shapeTarget = std::pow (10.0, (punchDb * (trn - 0.5) - tailDb * dcy) / 20.0);
            const double shCoef = (shapeTarget > shapeGain) ? shapeRise : shapeFall;
            shapeGain = shCoef * shapeGain + (1.0 - shCoef) * shapeTarget;

            shLpL = shC * shLpL + (1.0 - shC) * yL;
            shLpR = shC * shLpR + (1.0 - shC) * yR;
            const double shHi = 1.0 + (shapeGain - 1.0) * 0.25;
            yL = shLpL * shapeGain + (yL - shLpL) * shHi;
            yR = shLpR * shapeGain + (yR - shLpR) * shHi;

            // ===== 9. Push, clip and limit =====
            yL *= pushLin;
            yR *= pushLin;

            if (clipEff > 0.0)
            {
                yL = ceilingLin * sat (yL * clipGain / ceilingLin);
                yR = ceilingLin * sat (yR * clipGain / ceilingLin);
            }

            const double pk = std::max (std::abs (yL), std::abs (yR));
            const double tg = (pk > ceilingLin) ? (ceilingLin / pk) : 1.0;
            limGain = (tg < limGain) ? tg : (relLim * limGain + (1.0 - relLim) * tg);
            limGain = std::min (limGain, 1.0);
            minGainLimiter = std::min (minGainLimiter, limGain);

            double wetL = std::max (std::min (yL * limGain, ceilingLin), -ceilingLin);
            double wetR = std::max (std::min (yR * limGain, ceilingLin), -ceilingLin);

            if (tameOn)
            {
                tmL1 = tameC * tmL1 + (1.0 - tameC) * wetL;
                tmL2 = tameC * tmL2 + (1.0 - tameC) * tmL1;
                wetL = tmL2;
                tmR1 = tameC * tmR1 + (1.0 - tameC) * wetR;
                tmR2 = tameC * tmR2 + (1.0 - tameC) * tmR1;
                wetR = tmR2;
            }

            // ===== 10. Dry/wet =====
            xl = inL * (1.0 - mixAmt) + wetL * mixAmt;
            xr = inR * (1.0 - mixAmt) + wetR * mixAmt;
        }

    private:
        static constexpr double pi = 3.14159265358979323846;

        struct Band
        {
            double thr = 1.0, expo = 0.0, mk = 1.0;
            double a = 0.0, r = 0.0, env = 0.0;
        };

        static inline double sat (double x)
        {
            return x > 3.0 ? 1.0 : (x < -3.0 ? -1.0 : x * (27.0 + x * x) / (27.0 + 9.0 * x * x));
        }

        static void setBand (Band& b, double s, double levelDb)
        {
            const double rat = 1.0 + 24.0 * s * s;
            b.thr  = std::pow (10.0, -45.0 * s / 20.0);
            b.expo = 1.0 / rat - 1.0;
            b.mk   = std::pow (10.0, (std::min (0.75 * 45.0 * s * (1.0 - 1.0 / rat), 45.0) + levelDb) / 20.0);
        }

        static inline double compress (Band& b, double level)
        {
            b.env = (level > b.env) ? (b.a * b.env + (1.0 - b.a) * level)
                                    : (b.r * b.env + (1.0 - b.r) * level);
            return (b.env > b.thr) ? std::pow (b.env / b.thr, b.expo) : 1.0;
        }

        void lowpass (double f, double& b0, double& b1, double& b2, double& a1, double& a2) const
        {
            const double w  = 2.0 * pi * f / sr;
            const double cw = std::cos (w);
            const double al = std::sin (w) / 1.41421356;
            const double a0 = 1.0 + al;
            b0 = (1.0 - cw) * 0.5 / a0;
            b1 = (1.0 - cw) / a0;
            b2 = b0;
            a1 = -2.0 * cw / a0;
            a2 = (1.0 - al) / a0;
        }

        double sr = 44100.0;
        bool firstParams = true;

        Band lo, mid, hi;

        // Band split
        double lb0 = 0, lb1 = 0, lb2 = 0, la1 = 0, la2 = 0;
        double mb0 = 0, mb1 = 0, mb2 = 0, ma1 = 0, ma2 = 0;
        double zLa1 = 0, zLa2 = 0, zLb1 = 0, zLb2 = 0, zRa1 = 0, zRa2 = 0, zRb1 = 0, zRb2 = 0;

        // Crunch
        int holdCtr = 0, crN = 1;
        double hL = 0, hR = 0, crunchEff = 0, qSteps = 1;

        // Drive, body, sub (t* = targets, others smoothed)
        double tDg = 1, tBodyAmt = 0, tSubEff = 0, tPush = 1, tMix = 1;
        double dg = 1, bodyAmt = 0, subEff = 0, pushLin = 1, mixAmt = 1, smoothC = 0.01;
        double bodyHz = 80, bodySweep = 1.5, bodyA = 0, bodyR = 0, refDecay = 0;
        double bLowL = 0, bBandL = 0, bLowR = 0, bBandR = 0, bodyEnv = 0, bodyRef = 0;
        double subPreC = 0, subRound = 0, subAtk = 0, subRel = 0;
        double subPre = 0, subEnv = 0, subFlip = 1, sub1 = 0, sub2 = 0;
        int subPos = 0, subPrev = 0;

        // Punch / tail
        double punchDb = 0, tailDb = 0, kc = 0, fastC = 0, slowC = 0, shapeRise = 0, shapeFall = 0, shC = 0;
        double kLp = 0, fastEnv = 0, slowEnv = 0, shapeGain = 1, shLpL = 0, shLpR = 0;

        // Output
        double ceilingLin = 0.89, relLim = 0, clipEff = 0, clipGain = 1, limGain = 1;
        bool tameOn = false;
        double tameC = 0, tmL1 = 0, tmL2 = 0, tmR1 = 0, tmR2 = 0;
    };
}
