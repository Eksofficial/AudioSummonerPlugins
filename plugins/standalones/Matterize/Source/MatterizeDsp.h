#pragma once

// Matterize DSP v2 (plain C++, no JUCE): designed to stay round and warm when
// pushed hard.
//
// MatterizeCore runs at the OVERSAMPLED rate (the processor oversamples 4x),
// which keeps saturation and clipping from folding harsh aliasing back down:
//   1. 3-band split, soft-knee compression per band (RMS detection and
//      smoothed gain, so the low end is squashed without buzzing)
//   2. Crunch (bit and sample-rate crush on mids/highs, smoothed afterwards)
//   3. Drive: warm, slightly asymmetric tube-style saturation that drives the
//      lows and mids harder than the top end
//   4. Body: a tuned sine "boom" whose level follows the input and whose pitch
//      drops as the hit decays
//   5. Sub: octave-down weight from the squashed low band
//   6. Punch + Tail transient shaper (keyed from the input)
//   7. Push, then a round soft clipper that never passes the ceiling
//
// MatterizeOutput runs at the normal rate: a look-ahead limiter (no hard
// clipping), High Tame, and dry/wet against a latency-matched dry signal.
//
// MatterizeMatch (v1.10, opt-in, off by default): holds the loudness of the output at the loudness of the original (a K-weighted 400 ms
// measure of each, the original lined up in time), so you can judge the squash, crunch and drive on tone and impact and not on "louder".
// It only turns the output DOWN (up to 24 dB, over 0.25 s) and never up, so it cannot push past the ceiling, and it holds still on silence.
// With it off the sound is bit for bit what it was.

//
// Added Only (v1.16): while the core's setAdded (true) is on, it also works out what Matterize ADDS (Body, Sub and the dirt of Drive, Crunch and Clip) with
// the original taken out, as addedL / addedR. Drive and Clip bend the original and turn it down at once; the part that is only the original at another level
// is subtracted (toneGain: how much of a tone of this height the curve passes as the same tone), and what is left is the dirt. The same Punch, Tail, Push,
// limiter gain, High Tame, Dry/Wet and Match act on it, so it plays at the level it has in the full sound. The normal output does not change.

#include "MatterizeParams.h"
#include "SummonerKit/SkDsp.h"
#include "SummonerKit/SkMeter.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace mz
{
    constexpr double kPi = 3.14159265358979323846;

    inline double dbToGain (double db) { return std::pow (10.0, db / 20.0); }

    //==========================================================================
    class MatterizeCore
    {
    public:
        // Smallest band gain since the last resetMeters() (1 = no reduction).
        double minGainLo = 1.0, minGainMid = 1.0, minGainHigh = 1.0;
        double addedL = 0.0, addedR = 0.0;   // Added Only: what this sample added (0 while setAdded is off)

        void prepare (double oversampledRate, int oversamplingFactor)
        {
            sr = oversampledRate;
            addRel = std::exp (-1.0 / (0.05 * sr));
            osFactor = std::max (1, oversamplingFactor);
            reset();
        }

        void reset()
        {
            zLa1 = zLa2 = zLb1 = zLb2 = zRa1 = zRa2 = zRb1 = zRb2 = 0.0;
            lo.reset(); mid.reset(); hi.reset();
            holdCtr = 0; hL = hR = crLpL = crLpR = 0.0;
            drLpL = drLpR = dcL = dcR = postL = postR = 0.0;
            boomEnv = boomRef = boomPhase = 0.0;
            subPre = 0.0; subPos = 0; subPrev = 0; subFlip = 1.0; subEnv = 0.0; sub1 = sub2 = 0.0;
            kLp = fastEnv = slowEnv = 0.0; shapeGain = 1.0; shLpL = shLpR = 0.0;
            firstParams = true; ctlCnt = 0;
            resetAdded();
        }

        void setAdded (bool b)
        {
            if (b == addedOn) return;
            addedOn = b;
            resetAdded();
        }

        void resetMeters() { minGainLo = minGainMid = minGainHigh = 1.0; }

        void setParams (const float* v)
        {
            const double macro = v[pMatter] / 100.0;

            // ---- Squash, per band ----
            const double sGlobal = v[pSquash] / 100.0 * macro;
            lo.set  (std::min (sGlobal * v[pLowSq]  / 100.0, 1.5), v[pLowLvl]);
            mid.set (std::min (sGlobal * v[pMidSq]  / 100.0, 1.5), v[pMidLvl]);
            hi.set  (std::min (sGlobal * v[pHighSq] / 100.0, 1.5), v[pHighLvl]);

            const double attMs = v[pAttack], relMs = v[pRelease];
            lo.setTimes  (attMs * 2.0, relMs * 1.4, 4.0, sr);
            mid.setTimes (attMs * 1.0, relMs * 1.0, 1.5, sr);
            hi.setTimes  (attMs * 0.6, relMs * 0.8, 0.6, sr);

            // ---- Punch / Tail ----
            punchDb   = 16.0 * v[pPunch] / 100.0 * macro;
            tailDb    = 30.0 * v[pTail] / 100.0 * macro;
            kc        = std::exp (-2.0 * kPi * 150.0 / sr);
            fastC     = std::exp (-1.0 / (0.004 * sr));
            slowC     = std::exp (-1.0 / (0.060 * sr));
            shapeRise = std::exp (-1.0 / (0.002 * sr));
            shapeFall = std::exp (-1.0 / (0.020 * sr));
            shC       = std::exp (-2.0 * kPi * 4000.0 / sr);

            // ---- Crunch (counts are at the oversampled rate) ----
            crunchEff = std::min (v[pCrunch] / 100.0 * macro, 1.0);   // the target; crE follows it (see process)

            // ---- Drive ----
            const double driveEff = v[pDrive] / 100.0 * macro;
            tDg       = 1.0 + 6.0 * driveEff;
            tDriveMix = std::min (1.0, driveEff * 4.0);          // 0 = drive stage fully bypassed
            tBias     = std::min (0.12 * driveEff, 0.18);
            drLpC     = std::exp (-2.0 * kPi * 2500.0 / sr);     // highs are driven less
            dcC       = std::exp (-2.0 * kPi * 8.0 / sr);
            postC     = std::exp (-2.0 * kPi * 15000.0 / sr);    // takes the fizz off the top

            // ---- Body (boom) ----
            tBody     = v[pBody] / 100.0 * macro;
            bodyHz    = v[pBodyFreq];
            bodySweep = v[pBodySweep];
            boomA     = std::exp (-1.0 / (0.002 * sr));
            boomR     = std::exp (-1.0 / (0.110 * sr));
            boomRefC  = std::exp (-1.0 / (0.400 * sr));

            // ---- Sub ----
            tSub     = v[pSub] / 100.0 * macro;
            subPreC  = std::exp (-2.0 * kPi * 140.0 / sr);
            subRound = std::exp (-2.0 * kPi * 70.0 / sr);
            subAtk   = std::exp (-1.0 / (0.004 * sr));
            subRel   = std::exp (-1.0 / (0.050 * sr));

            // ---- Push and Clip ----
            tPush      = dbToGain (v[pPush]);
            tCeil      = dbToGain (v[pCeiling]);
            clipEff    = std::min (v[pClip] / 100.0, 1.5);
            tClipGain  = 1.0 + 2.0 * clipEff;
            tClipOn    = clipEff > 0.0 ? 1.0 : 0.0;
            tPostMix   = std::max (tDriveMix, std::max (std::min (1.0, clipEff * 4.0), std::min (1.0, crunchEff * 4.0)));

            // ---- Band split (the crossovers glide, see process) ----
            tF1 = std::min ((double) v[pXover1], sr * 0.2);
            tF2 = std::min (std::max ((double) v[pXover2], tF1 * 2.0), sr * 0.45);

            smoothC = 1.0 - std::exp (-1.0 / (0.015 * sr));

            if (firstParams)
            {
                dg = tDg; bias = tBias; body = tBody; sub = tSub; push = tPush;
                driveMix = tDriveMix; postMix = tPostMix;
                crE = crunchEff; ceilingLin = tCeil; clipGain = tClipGain; clipOn = tClipOn;
                f1s = tF1; f2s = tF2;
                lowpass (f1s, lb0, lb1, lb2, la1, la2);
                lowpass (f2s, mb0, mb1, mb2, ma1, ma2);
                updateCrunch();
                firstParams = false;
            }
        }

        inline void process (double& xl, double& xr)
        {
            dg   += (tDg   - dg)   * smoothC;
            bias += (tBias - bias) * smoothC;
            body += (tBody - body) * smoothC;
            sub  += (tSub  - sub)  * smoothC;
            push += (tPush - push) * smoothC;
            driveMix += (tDriveMix - driveMix) * smoothC;
            postMix  += (tPostMix  - postMix)  * smoothC;
            crE += (crunchEff - crE) * smoothC;
            ceilingLin += (tCeil - ceilingLin) * smoothC;
            clipGain += (tClipGain - clipGain) * smoothC;
            clipOn += (tClipOn - clipOn) * smoothC;
            if ((++ctlCnt & 31) == 0)   // every 32 oversampled samples: the crossovers glide, the crush settings follow
            {
                const double a = 0.03;
                if (std::abs (tF1 - f1s) > 0.01 || std::abs (tF2 - f2s) > 0.01)
                {
                    f1s += (tF1 - f1s) * a; f2s += (tF2 - f2s) * a;
                    lowpass (f1s, lb0, lb1, lb2, la1, la2);
                    lowpass (f2s, mb0, mb1, mb2, ma1, ma2);
                }
                if (crE > 1.0e-5) updateCrunch();
            }

            const double inL = xl, inR = xr;

            // ===== 1. Split =====
            double t = lb0 * inL + zLa1;
            zLa1 = lb1 * inL - la1 * t + zLa2;
            zLa2 = lb2 * inL - la2 * t;
            double lowL = t;
            const double restL = inL - lowL;
            t = mb0 * restL + zLb1;
            zLb1 = mb1 * restL - ma1 * t + zLb2;
            zLb2 = mb2 * restL - ma2 * t;
            double midL = t, highL = restL - midL;

            t = lb0 * inR + zRa1;
            zRa1 = lb1 * inR - la1 * t + zRa2;
            zRa2 = lb2 * inR - la2 * t;
            double lowR = t;
            const double restR = inR - lowR;
            t = mb0 * restR + zRb1;
            zRb1 = mb1 * restR - ma1 * t + zRb2;
            zRb2 = mb2 * restR - ma2 * t;
            double midR = t, highR = restR - midR;

            // ===== 2. Soft-knee compression =====
            const double gLo  = lo.gain  (lowL,  lowR);
            const double gMid = mid.gain (midL,  midR);
            const double gHi  = hi.gain  (highL, highR);
            minGainLo   = std::min (minGainLo,   lo.lastReduction);
            minGainMid  = std::min (minGainMid,  mid.lastReduction);
            minGainHigh = std::min (minGainHigh, hi.lastReduction);
            lowL *= gLo;  lowR *= gLo;
            midL *= gMid; midR *= gMid;
            highL *= gHi; highR *= gHi;

            // ===== 3. Crunch (mids and highs), smoothed =====
            double mhL = midL + highL, mhR = midR + highR;
            double aL = 0.0, aR = 0.0;                              // Added Only: what is added so far
            if (addedOn) { crHist[0][crPos] = mhL; crHist[1][crPos] = mhR; }
            if (crE > 1.0e-5)
            {
                if (++holdCtr >= crN) { holdCtr = 0; hL = mhL; hR = mhR; }
                const double cqL = std::floor (hL * qSteps + 0.5) / qSteps;
                const double cqR = std::floor (hR * qSteps + 0.5) / qSteps;
                crLpL = crLpC * crLpL + (1.0 - crLpC) * cqL;
                crLpR = crLpC * crLpR + (1.0 - crLpC) * cqR;
                mhL = mhL * (1.0 - crE) + crLpL * crE;
                mhR = mhR * (1.0 - crE) + crLpR * crE;
                if (addedOn)
                {
                    // the crush holds each value, which delays it by half a hold: it is compared with the clean sound delayed and smoothed the same way
                    const int rd = (crPos - crN / 2) & (kCrHist - 1);
                    cleanLpL = crLpC * cleanLpL + (1.0 - crLpC) * crHist[0][rd];
                    cleanLpR = crLpC * cleanLpR + (1.0 - crLpC) * crHist[1][rd];
                    aL = crE * (crLpL - cleanLpL);
                    aR = crE * (crLpR - cleanLpR);
                }
            }
            if (addedOn) crPos = (crPos + 1) & (kCrHist - 1);

            // ===== 4. Sub (octave divider from the squashed lows) =====
            const double lm = 0.5 * (lowL + lowR);
            subPre = subPreC * subPre + (1.0 - subPreC) * lm;
            const double hy = 0.1 * subEnv + 0.00001;
            if (subPre > hy) subPos = 1; else if (subPre < -hy) subPos = 0;
            if (subPos && ! subPrev) subFlip = -subFlip;
            subPrev = subPos;
            const double sAbs = std::abs (subPre);
            subEnv = (sAbs > subEnv) ? (subAtk * subEnv + (1.0 - subAtk) * sAbs) : (subRel * subEnv + (1.0 - subRel) * sAbs);
            sub1 = subRound * sub1 + (1.0 - subRound) * (subFlip * subEnv * 2.0);
            sub2 = subRound * sub2 + (1.0 - subRound) * sub1;
            const double subOut = sub2 * sub * 1.4;

            // ===== 5. Warm drive (fully bypassed at Drive 0) =====
            double yL = lowL + mhL, yR = lowR + mhR;
            if (driveMix > 1.0e-6)
            {
                drLpL = drLpC * drLpL + (1.0 - drLpC) * yL;
                drLpR = drLpC * drLpR + (1.0 - drLpC) * yR;
                double dL = warm ((drLpL + (yL - drLpL) * 0.55) * dg) + (yL - drLpL) * 0.25;
                double dR = warm ((drLpR + (yR - drLpR) * 0.55) * dg) + (yR - drLpR) * 0.25;
                dcL = dcC * dcL + (1.0 - dcC) * dL;  dL -= dcL;
                dcR = dcC * dcR + (1.0 - dcC) * dR;  dR -= dcR;
                if (addedOn)
                {
                    const double uL = (drLpL + (yL - drLpL) * 0.55) * dg, uR = (drLpR + (yR - drLpR) * 0.55) * dg;   // what goes into the curve
                    envDrive = std::max (std::max (std::abs (uL), std::abs (uR)), envDrive * addRel);
                    const double k = toneGain (envDrive);
                    aLpL = drLpC * aLpL + (1.0 - drLpC) * aL;
                    aLpR = drLpC * aLpR + (1.0 - drLpC) * aR;
                    const double thruL = k * dg * (aLpL + (aL - aLpL) * 0.55) + (aL - aLpL) * 0.25;                  // the Crunch dirt, at the level Drive passes it
                    const double thruR = k * dg * (aLpR + (aR - aLpR) * 0.55) + (aR - aLpR) * 0.25;
                    aL += (warm (uL) - k * uL + thruL - dcL - aL) * driveMix;
                    aR += (warm (uR) - k * uR + thruR - dcR - aR) * driveMix;
                }
                yL += (dL - yL) * driveMix;
                yR += (dR - yR) * driveMix;
            }

            // ===== 6. Body: a sine boom that follows the input =====
            const double ab = std::abs (0.5 * (inL + inR));
            boomEnv = (ab > boomEnv) ? (boomA * boomEnv + (1.0 - boomA) * ab) : (boomR * boomEnv + (1.0 - boomR) * ab);
            boomRef = std::max (boomEnv, boomRef * boomRefC);
            const double drive = std::min (boomEnv / std::max (boomRef, 0.00001), 1.0);
            const double f = std::min (bodyHz * std::pow (2.0, bodySweep * drive * drive), sr * 0.1);
            boomPhase += f / sr;
            if (boomPhase >= 1.0) boomPhase -= 1.0;
            const double boom = std::tanh (1.4 * std::sin (2.0 * kPi * boomPhase)) * 1.13 * std::min (boomEnv * 2.2, 1.2) * body;

            yL += boom + subOut;
            yR += boom + subOut;
            aL += boom + subOut;
            aR += boom + subOut;

            // ===== 7. Punch and Tail =====
            const double kin = 0.5 * (inL + inR);
            kLp = kc * kLp + (1.0 - kc) * kin;
            const double kh = std::abs (kin - kLp);
            fastEnv = fastC * fastEnv + (1.0 - fastC) * kh;
            slowEnv = slowC * slowEnv + (1.0 - slowC) * kh;
            const double rr  = (fastEnv + 0.000001) / (slowEnv + 0.000001);
            const double trn = std::max (std::min ((rr - 1.0) / 0.8, 1.0), 0.0);
            const double dcy = std::max (std::min ((1.0 - rr) / 0.5, 1.0), 0.0);
            const double shapeTarget = dbToGain (punchDb * (trn - 0.5) - tailDb * dcy);
            const double shCoef = (shapeTarget > shapeGain) ? shapeRise : shapeFall;
            shapeGain = shCoef * shapeGain + (1.0 - shCoef) * shapeTarget;

            shLpL = shC * shLpL + (1.0 - shC) * yL;
            shLpR = shC * shLpR + (1.0 - shC) * yR;
            const double shHi = 1.0 + (shapeGain - 1.0) * 0.25;
            yL = shLpL * shapeGain + (yL - shLpL) * shHi;
            yR = shLpR * shapeGain + (yR - shLpR) * shHi;

            // ===== 8. Push and round clip =====
            yL *= push;
            yR *= push;
            double oL = 0.0, oR = 0.0;                              // Added Only: the original's part of what goes into the clip
            if (addedOn)
            {
                shAddL = shC * shAddL + (1.0 - shC) * aL;
                shAddR = shC * shAddR + (1.0 - shC) * aR;
                aL = (shAddL * shapeGain + (aL - shAddL) * shHi) * push;
                aR = (shAddR * shapeGain + (aR - shAddR) * shHi) * push;
                oL = yL - aL;
                oR = yR - aR;
                envClip = std::max (std::max (std::max (std::abs (yL), std::abs (yR)), std::max (std::abs (oL), std::abs (oR))), envClip * addRel);
            }
            if (clipOn > 1.0e-4)
            {
                const double cL = ceilingLin * roundClip (yL * clipGain / ceilingLin), cR = ceilingLin * roundClip (yR * clipGain / ceilingLin);
                yL += (cL - yL) * clipOn;   // clipOn glides 0 -> 1 over 15 ms, so Clip coming on or off does not step
                yR += (cR - yR) * clipOn;
            }

            if (addedOn)
            {
                const double k = 1.0 + (clipGain * toneGain (envClip * clipGain / ceilingLin) - 1.0) * clipOn;
                aL = yL - k * oL;
                aR = yR - k * oR;
                postAddL = postC * postAddL + (1.0 - postC) * aL;
                postAddR = postC * postAddR + (1.0 - postC) * aR;
                addedL = aL + (postAddL - aL) * postMix;
                addedR = aR + (postAddR - aR) * postMix;
            }

            // Gentle top-end smoothing, only when something is distorting
            postL = postC * postL + (1.0 - postC) * yL;
            postR = postC * postR + (1.0 - postC) * yR;
            xl = yL + (postL - yL) * postMix;
            xr = yR + (postR - yR) * postMix;
        }

    private:
        void updateCrunch()
        {
            crN    = (1 + (int) std::floor (crE * crE * 14.0)) * osFactor;
            qSteps = std::pow (2.0, 15.0 - 10.0 * crE);
            crLpC  = std::exp (-2.0 * kPi * (16000.0 - 9000.0 * crE) / sr);
        }

        struct Band
        {
            double thrDb = 0, slope = 0, makeupDb = 0, kneeDb = 12;
            double detC = 0, attC = 0, relC = 0, env2 = 0, grDb = 0, lastReduction = 1, mkS = 0, mkC = 0.001;
            bool mk0 = true;

            void reset() { env2 = 0; grDb = 0; lastReduction = 1; mk0 = true; }

            void set (double s, double levelDb)
            {
                const double ratio = 1.0 + 24.0 * s * s;
                thrDb    = -45.0 * s;
                slope    = 1.0 / ratio - 1.0;
                makeupDb = std::min (0.65 * 45.0 * s * (1.0 - 1.0 / ratio), 40.0) + levelDb;
                kneeDb   = 6.0 + 10.0 * std::min (s, 1.0);
                if (mk0) { mkS = makeupDb; mk0 = false; }
            }

            void setTimes (double attMs, double relMs, double detMs, double rate)
            {
                attC = std::exp (-1.0 / (std::max (attMs, 0.05) * 0.001 * rate));
                relC = std::exp (-1.0 / (std::max (relMs, 5.0) * 0.001 * rate));
                detC = std::exp (-1.0 / (detMs * 0.001 * rate));
                mkC  = 1.0 - std::exp (-1.0 / (0.015 * rate));   // the make-up gain follows Squash and Level over 15 ms
            }

            inline double gain (double l, double r)
            {
                const double p = std::max (l * l, r * r);
                env2 = detC * env2 + (1.0 - detC) * p;
                const double levelDb = 10.0 * std::log10 (env2 * 2.0 + 1.0e-12);
                const double over = levelDb - thrDb;
                double target = 0.0;
                if (slope < 0.0)
                {
                    if (over >= kneeDb * 0.5)       target = slope * over;
                    else if (over > -kneeDb * 0.5)  target = slope * (over + kneeDb * 0.5) * (over + kneeDb * 0.5) / (2.0 * kneeDb);
                }
                const double c = target < grDb ? attC : relC;
                grDb = c * grDb + (1.0 - c) * target;
                lastReduction = dbToGain (grDb);
                mkS += (makeupDb - mkS) * mkC;
                return dbToGain (grDb + mkS);
            }
        };

        void resetAdded()
        {
            addedL = addedR = 0.0; crPos = 0;
            for (auto& c : crHist) for (auto& x : c) x = 0.0;
            cleanLpL = crLpL; cleanLpR = crLpR;
            aLpL = aLpR = shAddL = shAddR = postAddL = postAddR = envDrive = envClip = 0.0;
        }

        // How much of a tone that peaks at e a soft curve (warm, roundClip) passes as the same tone: 1 when it is quiet, falling as it is pressed flat.
        // 0.58 fits real sounds, which spend most of their time below their peak (a steady sine would be 0.79).
        static inline double toneGain (double e) { return 1.0 / std::pow (1.0 + std::pow (0.58 * e, 2.2), 1.0 / 2.2); }

        // Warm, slightly asymmetric saturation (adds even harmonics)
        inline double warm (double x) const
        {
            return std::tanh (x + bias) - std::tanh (bias);
        }

        // Round soft clip: smooth knee, approaches 1 but never passes it
        static inline double roundClip (double z)
        {
            const double a = std::abs (z);
            return z / std::pow (1.0 + std::pow (a, 2.5), 0.4);
        }

        void lowpass (double f, double& b0, double& b1, double& b2, double& a1, double& a2) const
        {
            const double w  = 2.0 * kPi * f / sr;
            const double cw = std::cos (w);
            const double al = std::sin (w) / 1.41421356;
            const double a0 = 1.0 + al;
            b0 = (1.0 - cw) * 0.5 / a0;
            b1 = (1.0 - cw) / a0;
            b2 = b0;
            a1 = -2.0 * cw / a0;
            a2 = (1.0 - al) / a0;
        }

        double sr = 176400.0;
        int osFactor = 4;
        bool firstParams = true;

        Band lo, mid, hi;
        double lb0 = 0, lb1 = 0, lb2 = 0, la1 = 0, la2 = 0, mb0 = 0, mb1 = 0, mb2 = 0, ma1 = 0, ma2 = 0;
        double zLa1 = 0, zLa2 = 0, zLb1 = 0, zLb2 = 0, zRa1 = 0, zRa2 = 0, zRb1 = 0, zRb2 = 0;

        int holdCtr = 0, crN = 1;
        double hL = 0, hR = 0, crunchEff = 0, qSteps = 1, crLpC = 0, crLpL = 0, crLpR = 0;

        double tDg = 1, tBias = 0, tBody = 0, tSub = 0, tPush = 1;
        double dg = 1, bias = 0, body = 0, sub = 0, push = 1, smoothC = 0.01;
        double tDriveMix = 0, tPostMix = 0, driveMix = 0, postMix = 0;
        double drLpC = 0, drLpL = 0, drLpR = 0, dcC = 0, dcL = 0, dcR = 0, postC = 0, postL = 0, postR = 0;

        double bodyHz = 60, bodySweep = 1.5, boomA = 0, boomR = 0, boomRefC = 0, boomEnv = 0, boomRef = 0, boomPhase = 0;
        double subPreC = 0, subRound = 0, subAtk = 0, subRel = 0, subPre = 0, subEnv = 0, subFlip = 1, sub1 = 0, sub2 = 0;
        int subPos = 0, subPrev = 0;

        double punchDb = 0, tailDb = 0, kc = 0, fastC = 0, slowC = 0, shapeRise = 0, shapeFall = 0, shC = 0;
        double kLp = 0, fastEnv = 0, slowEnv = 0, shapeGain = 1, shLpL = 0, shLpR = 0;

        double ceilingLin = 0.89, clipEff = 0, clipGain = 1, tCeil = 0.89, tClipGain = 1, tClipOn = 0, clipOn = 0, crE = 0;
        double tF1 = 120, tF2 = 2500, f1s = 120, f2s = 2500;

        // Added Only
        static constexpr int kCrHist = 64;   // more than half the longest hold (60 samples at 4x)
        bool addedOn = false;
        int crPos = 0;
        double crHist[2][kCrHist] = {};
        double cleanLpL = 0, cleanLpR = 0, aLpL = 0, aLpR = 0, shAddL = 0, shAddR = 0, postAddL = 0, postAddR = 0;
        double envDrive = 0, envClip = 0, addRel = 0.999;
        int ctlCnt = 0;
    };

    //==========================================================================
    // Look-ahead limiter + High Tame + dry/wet, at the normal sample rate.
    class MatterizeOutput
    {
    public:
        double minGain = 1.0;
        double addedL = 0.0, addedR = 0.0;   // Added Only: in, what the core added (at the normal rate, lined up with wl, wr); out, the same as it sits in the output

        void prepare (double sampleRate, int dryLatencySamples)
        {
            sr = sampleRate;
            lim.prepareBassSafe (sr);   // 8 ms look-ahead, 220 ms release, true-peak estimate: the boom and sub are not modulated by the gain
            look = lim.latency();
            limAdd.prepareBassSafe (sr);
            addDly.assign ((size_t) (2 * (look + 1)), 0.0);
            dryLen = dryLatencySamples + look + 1;
            dry.assign ((size_t) (2 * dryLen), 0.0);
            reset();
        }

        int getLookahead() const { return look; }

        void reset()
        {
            lim.reset();
            resetAdded();
            std::fill (dry.begin(), dry.end(), 0.0);
            dpos = 0;
            tmL1 = tmL2 = tmR1 = tmR2 = 0.0;
            first = true;
        }

        void setAdded (bool b)
        {
            if (b == addedOn) return;
            addedOn = b;
            resetAdded();
        }

        void setParams (const float* v)
        {
            tCeil = dbToGain (v[pCeiling]);
            if (first) ceilS = tCeil;
            tameOn = v[pTame] < 19500.0f;
            tameC  = std::exp (-2.0 * kPi * std::min ((double) v[pTame], sr * 0.45) / sr);
            tMix   = v[pMix] / 100.0;
            mixC   = 1.0 - std::exp (-1.0 / (0.02 * sr));
            tameStep = 1.0 / std::max (1.0, 0.01 * sr);
            if (first) { mix = tMix; tameG = tameOn ? 1.0 : 0.0; first = false; }
        }

        // wl/wr: processed (already delayed by oversampling). dl/dr: the raw input.
        // Returns the dry input delayed to line up, for the bypass crossfade.
        inline void process (double wl, double wr, double dl, double dr, double& outL, double& outR,
                             double& alignedDryL, double& alignedDryR)
        {
            ceilS += (tCeil - ceilS) * mixC;
            lim.setCeiling (ceilS);
            double io[3] = { wl, wr, kMark };   // the third channel is a small constant, far below any ceiling: it comes out carrying the limiter's gain
            lim.process (io, 3);
            if (addedOn)
            {
                // the added sound gets the limiter's gain of the full sound; where it peaks higher alone (the original was cancelling it) its own limiter holds the ceiling
                double ad[3] = { addedL, addedR, kMark };
                limAdd.setCeiling (ceilS);
                limAdd.process (ad, 3);
                const double g = std::min (io[2], ad[2]) / kMark;
                addDly[(size_t) (2 * addPos)] = addedL;
                addDly[(size_t) (2 * addPos + 1)] = addedR;
                addPos = (addPos + 1) % (look + 1);
                addedL = addDly[(size_t) (2 * addPos)] * g;
                addedR = addDly[(size_t) (2 * addPos + 1)] * g;
                tmA[0] = tameC * tmA[0] + (1.0 - tameC) * addedL;  tmA[1] = tameC * tmA[1] + (1.0 - tameC) * tmA[0];
                tmA[2] = tameC * tmA[2] + (1.0 - tameC) * addedR;  tmA[3] = tameC * tmA[3] + (1.0 - tameC) * tmA[2];
            }
            minGain = std::min (minGain, lim.gainReduction());
            double yl = io[0], yr = io[1];

            // the filter always runs and is faded in and out over 10 ms (switched at 19.5 kHz it started from old values: a loud click)
            tmL1 = tameC * tmL1 + (1.0 - tameC) * yl;  tmL2 = tameC * tmL2 + (1.0 - tameC) * tmL1;
            tmR1 = tameC * tmR1 + (1.0 - tameC) * yr;  tmR2 = tameC * tmR2 + (1.0 - tameC) * tmR1;
            tameG = tameOn ? std::min (1.0, tameG + tameStep) : std::max (0.0, tameG - tameStep);
            if (tameG >= 1.0) { yl = tmL2; yr = tmR2; }
            else if (tameG > 0.0) { yl += (tmL2 - yl) * tameG; yr += (tmR2 - yr) * tameG; }

            dry[(size_t) (2 * dpos)] = dl;
            dry[(size_t) (2 * dpos + 1)] = dr;
            const int drd = (dpos + 1) % dryLen;
            alignedDryL = dry[(size_t) (2 * drd)];
            alignedDryR = dry[(size_t) (2 * drd + 1)];
            if (++dpos >= dryLen) dpos = 0;

            mix += (tMix - mix) * mixC;
            if (addedOn)
            {
                addedL = (addedL + (tmA[1] - addedL) * tameG) * mix;
                addedR = (addedR + (tmA[3] - addedR) * tameG) * mix;
            }
            outL = alignedDryL * (1.0 - mix) + yl * mix;
            outR = alignedDryR * (1.0 - mix) + yr * mix;
        }

    private:
        double sr = 44100.0;
        int look = 64, dryLen = 1, dpos = 0;
        void resetAdded()
        {
            limAdd.reset();
            std::fill (addDly.begin(), addDly.end(), 0.0);
            addPos = 0; addedL = addedR = 0.0;
            for (auto& x : tmA) x = 0.0;
        }

        static constexpr double kMark = 1.0e-3;
        sk::Limiter lim, limAdd;
        std::vector<double> dry, addDly;
        bool addedOn = false;
        int addPos = 0;
        double tmA[4] = {};
        double tCeil = 0.89, ceilS = 0.89;
        bool tameOn = false, first = true;
        double tameG = 0, tameStep = 0.002;
        double tameC = 0, tmL1 = 0, tmL2 = 0, tmR1 = 0, tmR2 = 0;
        double tMix = 1, mix = 1, mixC = 0.001;
    };

    //==========================================================================
    // True when the settings add any sound; Squash, Punch, Tail and the levels only change the original (then Added Only is silent and its key says so)
    inline bool addsSound (const float* v)
    {
        const bool dirt = v[pMatter] >= 0.5f && (v[pCrunch] >= 0.5f || v[pDrive] >= 0.5f || v[pBody] >= 0.5f || v[pSub] >= 0.5f);
        return v[pMix] >= 0.5f && (dirt || v[pClip] >= 0.5f);
    }

    //==========================================================================
    // Match Loudness: the output follows the loudness of the original, downwards only (see the top of this file).
    class MatterizeMatch
    {
    public:
        double gainDb = 0.0;   // for the display (0 or below)

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            meterIn.prepare (sr); meterOut.prepare (sr);
            cDown = 1.0 - std::exp (-1.0 / (0.25 * sr));    // turning down: quick
            cUp   = 1.0 - std::exp (-1.0 / (1.0 * sr));     // coming back up: slow
            cOff  = 1.0 - std::exp (-1.0 / (0.03 * sr));    // switching off: 30 ms, no click
            reset();
        }
        void reset() { meterIn.reset(); meterOut.reset(); g = 1.0; targetDb = 0.0; gainDb = 0.0; n = 0; }
        void setOn (bool b) { on = b; }
        double gain() const { return g; }   // the current gain, so Added Only can follow the same level

        // inL, inR: the original, lined up in time with wl, wr: what Matterize made (scaled in place)
        inline void process (double inL, double inR, double& wl, double& wr)
        {
            meterIn.process (inL, inR);
            meterOut.process (wl, wr);
            if (++n >= 256)
            {
                n = 0;
                const double a = meterIn.momentary(), b = meterOut.momentary();
                if (a > -70.0 && b > -70.0) targetDb = std::max (-24.0, std::min (0.0, a - b));   // (on silence it holds)
            }
            const double tgt = on ? std::pow (10.0, targetDb / 20.0) : 1.0;
            g += (tgt - g) * (on ? (tgt < g ? cDown : cUp) : cOff);
            if (on || g < 0.99999) { wl *= g; wr *= g; }
            gainDb = 20.0 * std::log10 (std::max (1.0e-6, g));
        }

    private:
        double sr = 44100.0, cDown = 0.001, cUp = 0.0002, cOff = 0.001, g = 1.0, targetDb = 0.0;
        bool on = false;
        int n = 0;
        sk::LoudMeter meterIn, meterOut;
    };
}
