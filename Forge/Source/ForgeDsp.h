#pragma once

// Forge DSP: an industrial transmuter with three engines (plain C++, no JUCE).
//
//   Ironclad  - your sound rings a bank of steel-plate resonators; gears chug
//               (Pressure), hits fire hydraulic Clunks (a thud and two ringing
//               plates), Heat drives it, Oil dampens it, steam hisses only
//               while there is sound.
//   Mycelium  - Spores: octave and fifth shimmer, drifting; Growth: allpass
//               diffusion and stereo expansion (works on mono too); Decay: an
//               earthy muffle; Parasite: crackles and rustles that feed on
//               your input.
//   Crucible  - Melt shifts the pitch, Shift blends it, and a Material colours
//               it: Lead (dark, heavy), Mercury (a drifting flanged liquid),
//               Gold (warm tape with wow), Vitriol (acid bit and rate crush).
//               Corrode pushes whichever material is chosen.
//
// Switching engine or material crossfades; nothing makes noise on silence.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "ForgeParams.h"
#include <array>
#include <cmath>

namespace frg
{
    struct Sm
    {
        double v = 0.0;
        inline double step (double t, double k = 0.003) { v += (t - v) * k; return v; }
    };

    inline void copyCoef (sk::Biquad& d, const sk::Biquad& s) { d.b0 = s.b0; d.b1 = s.b1; d.b2 = s.b2; d.a1 = s.a1; d.a2 = s.a2; }

    class Dsp
    {
    public:
        struct View
        {
            float level = 0.0f, env = 0.0f, clunk = 0.0f, hit = 0.0f, steam = 0.0f, crackle = 0.0f;
            int mode = 0, material = 0;
        };

        static constexpr int kPlates = 6;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            limiter.prepare (sr);
            spatial.prepare (sr);
            spatial.place (panL, -0.4, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.4, 0.0, 0.0, 1.0);

            for (auto& r : ring) r.init ((int) (sr * 0.25));
            for (auto& r : dryRing) r.init ((int) (sr * 0.2));
            for (auto& r : mercRing) r.init ((int) (sr * 0.05));
            for (auto& r : goldRing) r.init ((int) (sr * 0.03));

            for (auto& s : melt) s.setWindow (0.05 * sr);
            for (auto& s : spore) s.setWindow (0.04 * sr);
            for (int c = 0; c < 2; ++c)
            {
                static const int apL[4] = { 113, 181, 277, 421 }, apR[4] = { 127, 199, 311, 449 };
                for (int i = 0; i < 4; ++i)
                    ap[(size_t) c][(size_t) i].init ((int) ((c == 0 ? apL[i] : apR[i]) * sr / 48000.0 * 1.6) + 8);
            }
            for (auto& s : steamHp) s.bandpass (sr, 6000.0, 0.7);
            crackleRes.set (sr, 4200.0, 0.006, 1.0);
            envFast.set (sr, 0.001, 0.03);
            envSlow.set (sr, 0.02, 0.25);
            envIn.set (sr, 0.003, 0.2);
            envSteam.set (sr, 0.01, 0.25);
            dcC = sk::lpCoef (15.0, sr);
            reset();
        }

        void reset()
        {
            limiter.reset();
            for (auto& r : ring) r.clear();
            for (auto& r : dryRing) r.clear();
            for (auto& r : mercRing) r.clear();
            for (auto& r : goldRing) r.clear();
            for (auto& a : ap) for (auto& x : a) x.clear();
            for (auto& b : oilBq) b.reset();
            for (auto& b : decBq) b.reset();
            for (auto& b : earthBq) b.reset();
            for (auto& b : leadBq) b.reset();
            for (auto& b : leadSh) b.reset();
            for (auto& b : goldBq) b.reset();
            for (auto& b : goldSh) b.reset();
            for (auto& b : acidHp) b.reset();
            for (auto& b : steamHp) b.reset();
            for (auto& c : plates) for (auto& r : c) r.reset();
            for (auto& r : clunkRes) r.reset();
            crackleRes.reset();
            envFast.v = envSlow.v = envIn.v = envSteam.v = 0.0;
            clunkEnv = thudEnv = hitPulse = crackleFlash = 0.0;
            thudPh = 0.0;
            hold = 0; gearPh = 0.0; mercPh = 0.0; goldPh = 0.0; crushPh = 0.0;
            crushL = crushR = 0.0;
            dcS.fill (0.0); mercFb.fill (0.0); sporeFb.fill (0.0);
            modeCur = modeTarget; modeGain = 1.0;
            snap = true; ctl = 0;
            outLvl = 0.0;
        }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) spatial.setMode (m);
        }

        void regenerate (uint32_t seed) { rng.seed (seed); }
        void command (int) {}
        void event (int, float, float, float) {}
        int getLatencySamples() const { return limiter.latency(); }

        void setParams (const float* p)
        {
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = p[i];
            modeTarget = std::max (0, std::min (2, (int) std::lround (p[pMode])));
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }

            const double in = 0.5 * (inL + inR);
            const double fe = envFast.process (in), se = envSlow.process (in);
            const double e = envIn.process (in);
            ring[0].push (inL + sporeFb[0]); ring[1].push (inR + sporeFb[1]);
            dryRing[0].push (inL); dryRing[1].push (inR);

            // hits (relative to the running level, so any loudness works)
            if (hold > 0) --hold;
            double hitVel = 0.0;
            if (hold == 0 && fe > se * 2.0 && fe > 0.02)
            {
                hold = (int) (0.08 * sr);
                hitVel = sk::clampd (fe * 3.0, 0.3, 1.0);
                hitPulse = 1.0;
            }
            hitPulse *= 0.9994;

            // engine switch: fade out, change, fade in
            if (modeCur != modeTarget)
            {
                modeGain -= 1.0 / (0.010 * sr);
                if (modeGain <= 0.0) { modeGain = 0.0; modeCur = modeTarget; }
            }
            else if (modeGain < 1.0) modeGain = std::min (1.0, modeGain + 1.0 / (0.010 * sr));

            const double oilS = smOil.step (tOil), heatS = smHeat.step (tHeat), presS = smPres.step (tPres), clS = smClunk.step (tClunk);
            const double spoS = smSpore.step (tSpore), groS = smGrowth.step (tGrowth), parS = smPara.step (tPara);
            const double shiS = smShift.step (tShift), corS = smCorrode.step (tCorrode);
            const double mixS = smMix.step (tMix), gainS = smGain.step (tGain);
            double wetL = 0.0, wetR = 0.0;

            if (modeCur == 0) ironclad (inL, inR, e, hitVel, oilS, heatS, presS, clS, wetL, wetR);
            else if (modeCur == 1) mycelium (inL, inR, e, hitVel, oilS, spoS, groS, parS, wetL, wetR);
            else crucible (inL, inR, shiS, corS, wetL, wetR);

            // DC blocker, then the engine fade
            dcS[0] = dcC * dcS[0] + (1.0 - dcC) * wetL; wetL -= dcS[0];
            dcS[1] = dcC * dcS[1] + (1.0 - dcC) * wetR; wetR -= dcS[1];
            wetL *= modeGain * kTrim[modeCur]; wetR *= modeGain * kTrim[modeCur];

            spatial.begin (bus);
            bus.add (wetL * mixS * gainS, panL);
            bus.add (wetR * mixS * gainS, panR);
            bus.dryL = inL * (1.0 - mixS) * gainS;
            bus.dryR = inR * (1.0 - mixS) * gainS;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            outLvl = std::max (outLvl * 0.9995, std::abs (out[0]) + std::abs (out[1]));
        }

        void fillView (View& v) const
        {
            v.level = (float) std::min (1.0, outLvl * 1.5);
            v.env = (float) std::min (1.0, envIn.v * 3.0);
            v.clunk = (float) std::min (1.0, clunkEnv);
            v.hit = (float) hitPulse;
            v.steam = (float) std::min (1.0, envSteam.v * 6.0);
            v.crackle = (float) crackleFlash;
            v.mode = modeCur;
            v.material = material;
        }

    private:
        static constexpr int kCtl = 32;
        static constexpr double kTrim[3] = { 0.62, 0.85, 0.85 };

        //----------------------------------------------------------------------
        // IRONCLAD
        inline void ironclad (double inL, double inR, double e, double hitVel, double oil, double heat, double pres, double clunks,
                              double& wl, double& wr)
        {
            // gears: the signal chugs at a rate that follows the sound
            gearPh += (5.0 + 28.0 * pres * (0.35 + std::min (1.0, e * 6.0))) / sr;
            gearPh -= std::floor (gearPh);
            const double tooth = std::abs (2.0 * gearPh - 1.0);
            const double gear = 1.0 - pres * 0.5 * tooth;
            double xl = inL * gear, xr = inR * gear;

            // steel plates ring
            const double plateAmt = pres * 0.16;
            if (plateAmt > 0.003)
            {
                double pl = 0.0, pr = 0.0;
                for (int k = 0; k < kPlates; ++k)
                {
                    pl += plates[0][(size_t) k].process (inL);
                    pr += plates[1][(size_t) k].process (inR);
                }
                xl += pl * plateAmt; xr += pr * plateAmt;
            }

            // hydraulic clunks: a thud and two ringing plates, on every hit
            if (hitVel > 0.0 && clunks > 0.003)
            {
                clunkEnv = std::max (clunkEnv, hitVel);
                thudEnv = hitVel; thudPh = 0.0;
                const double ex = hitVel * 0.8;
                clunkRes[0].y1 += ex * 0.05; clunkRes[1].y1 += ex * 0.04;
            }
            double cl = 0.0;
            if (clunkEnv > 0.001 || thudEnv > 0.001)
            {
                const double exc = rng.bip() * clunkEnv * 0.15;
                cl = clunkRes[0].process (exc) + clunkRes[1].process (exc);
                thudPh += 55.0 / sr;
                cl += sk::sin01 (thudPh) * thudEnv * 0.55;
                clunkEnv *= 0.9992;
                thudEnv *= 0.9996;
            }
            xl += cl * clunks * 1.2; xr += cl * clunks * 1.2;

            // heat: asymmetric drive, level-compensated
            const double drive = 1.0 + 5.0 * heat;
            const double bias = 0.07 * heat;
            const double comp = 1.0 / std::pow (drive, 0.62);
            xl = (sk::sat (xl * drive + bias) - sk::sat (bias)) * comp;
            xr = (sk::sat (xr * drive + bias) - sk::sat (bias)) * comp;

            // oil
            xl = oilBq[0].process (xl); xr = oilBq[1].process (xr);

            // steam only while there is sound
            const double st = envSteam.process (inL + inR);
            const double hiss = rng.bip() * st * pres * 0.9;
            xl += steamHp[0].process (hiss); xr += steamHp[1].process (hiss * 0.9);

            wl = xl; wr = xr;
        }

        //----------------------------------------------------------------------
        // MYCELIUM
        inline void mycelium (double inL, double inR, double e, double hitVel, double decay, double spores, double growth, double para,
                              double& wl, double& wr)
        {
            double sl = 0.0, sr2 = 0.0;
            if (spores > 0.003)
            {
                sl  = spore[0].process (ring[0], 1.0) * 0.6 + spore[2].process (ring[0], 1.0) * 0.4;
                sr2 = spore[1].process (ring[1], 1.0) * 0.6 + spore[3].process (ring[1], 1.0) * 0.4;
                sporeFb[0] = sl * 0.35 * spores; sporeFb[1] = sr2 * 0.35 * spores;
                sl *= spores * 1.1; sr2 *= spores * 1.1;
            }
            else sporeFb[0] = sporeFb[1] = 0.0;

            // growth: allpass diffusion and stereo expansion
            double dl = inL, dr = inR;
            if (growth > 0.003)
            {
                for (auto& a : ap[0]) dl = a.process (dl, apG);
                for (auto& a : ap[1]) dr = a.process (dr, apG);
                dl = inL * (1.0 - growth * 0.65) + dl * (growth * 0.65);
                dr = inR * (1.0 - growth * 0.65) + dr * (growth * 0.65);
                const double mid = 0.5 * (dl + dr), side = 0.5 * (dl - dr) * (1.0 + growth * 1.4);
                dl = mid + side; dr = mid - side;
            }

            // parasite: crackles and rustle, only on what you play
            double crack = 0.0;
            if (para > 0.003)
            {
                const double act = std::min (1.0, e * 8.0);
                if (rng.uni() < para * act * 90.0 / sr)
                {
                    crackleRes.y1 += rng.bip() * 0.5;
                    crackleFlash = 1.0;
                }
                crack = crackleRes.process (0.0) * 2.5;
                crack += rng.bip() * para * act * 0.08;
            }
            crackleFlash *= 0.9995;

            double xl = dl + sl + crack, xr = dr + sr2 + crack;

            // decay: the earthy muffle
            xl = earthBq[0].process (decBq[0].process (xl));
            xr = earthBq[1].process (decBq[1].process (xr));
            (void) hitVel;
            wl = xl; wr = xr;
        }

        //----------------------------------------------------------------------
        // CRUCIBLE
        inline void crucible (double inL, double inR, double shift, double corrode, double& wl, double& wr)
        {
            // the melt: pitch shift, blended with the (delay-matched) dry
            const double base = 0.01 * sr;
            const double ml = melt[0].process (ring[0], base), mr = melt[1].process (ring[1], base);
            const double dd = base + 0.5 * 0.05 * sr;
            const double dl = dryRing[0].read (dd), dr = dryRing[1].read (dd);
            const double mk = 1.0 + 0.55 * shift;   // (the pitch shifter loses a few dB)
            const double xl = (ml * shift + dl * (1.0 - shift)) * mk, xr = (mr * shift + dr * (1.0 - shift)) * mk;

            // materials, all running, crossfaded
            double outL = 0.0, outR = 0.0;
            for (int m = 0; m < 4; ++m)
                wMat[(size_t) m] += ((m == material ? 1.0 : 0.0) - wMat[(size_t) m]) * 0.0015;

            if (wMat[0] > 0.001) // Lead: dark, heavy
            {
                const double drv = 1.4 + 3.0 * corrode;
                double l = leadSh[0].process (leadBq[0].process (xl)), r = leadSh[1].process (leadBq[1].process (xr));
                l = std::tanh (l * drv) / std::sqrt (drv); r = std::tanh (r * drv) / std::sqrt (drv);
                outL += l * wMat[0] * 0.86; outR += r * wMat[0] * 0.86;
            }
            if (wMat[1] > 0.001) // Mercury: a drifting, flanged liquid
            {
                mercPh += 1.0 / sr;
                const double depth = (0.0006 + 0.0022 * corrode) * sr;
                const double d1 = 0.004 * sr + depth * (0.5 + 0.5 * std::sin (sk::twoPi * 0.23 * mercPh) + 0.25 * std::sin (sk::twoPi * 1.7 * mercPh));
                const double d2 = 0.004 * sr + depth * (0.5 + 0.5 * std::sin (sk::twoPi * 0.31 * mercPh + 1.9) + 0.25 * std::sin (sk::twoPi * 1.3 * mercPh + 0.7));
                mercRing[0].push (xl + mercFb[0] * 0.38); mercRing[1].push (xr + mercFb[1] * 0.38);
                const double l = mercRing[0].read (d1), r = mercRing[1].read (d2);
                mercFb[0] = l; mercFb[1] = r;
                outL += (xl * 0.5 + l * 0.75) * wMat[1] * 1.6; outR += (xr * 0.5 + r * 0.75) * wMat[1] * 1.6;
            }
            if (wMat[2] > 0.001) // Gold: warm tape
            {
                goldPh += 1.0 / sr;
                const double dl2 = 0.0012 * sr * (1.0 + 0.6 * std::sin (sk::twoPi * 0.6 * goldPh) + 0.15 * std::sin (sk::twoPi * 5.2 * goldPh));
                goldRing[0].push (xl); goldRing[1].push (xr);
                const double drv = 1.3 + 3.0 * corrode;
                double l = goldRing[0].read (dl2 + 4.0), r = goldRing[1].read (dl2 * 0.93 + 4.0);
                l = goldSh[0].process (goldBq[0].process (sk::sat (l * drv) / (0.8 + 0.2 * drv)));
                r = goldSh[1].process (goldBq[1].process (sk::sat (r * drv) / (0.8 + 0.2 * drv)));
                outL += l * wMat[2] * 0.72; outR += r * wMat[2] * 0.72;
            }
            if (wMat[3] > 0.001) // Vitriol: acid bit and rate crush
            {
                const double bits = 12.0 - 9.0 * corrode;
                const double q = std::pow (2.0, bits - 1.0);
                const double step = 1.0 + 14.0 * std::pow (corrode, 1.5);
                crushPh += 1.0;
                if (crushPh >= step) { crushPh -= step; crushL = std::floor (xl * q + 0.5) / q; crushR = std::floor (xr * q + 0.5) / q; }
                const double l = acidHp[0].process (crushL), r = acidHp[1].process (crushR);
                outL += (crushL * 0.75 + l * 0.35) * wMat[3] * 1.45; outR += (crushR * 0.75 + r * 0.35) * wMat[3] * 1.45;
            }
            wl = outL; wr = outR;
        }

        //----------------------------------------------------------------------
        void control()
        {
            const auto P = [this] (int i) { return (double) prm[(size_t) i]; };
            tOil = P (pOil) * 0.01; tHeat = P (pHeat) * 0.01; tPres = P (pPressure) * 0.01; tClunk = P (pClunks) * 0.01;
            tSpore = P (pSpores) * 0.01; tGrowth = P (pGrowth) * 0.01; tDecay = P (pDecay) * 0.01; tPara = P (pParasite) * 0.01;
            tShift = P (pShift) * 0.01; tCorrode = P (pCorrode) * 0.01;
            tMix = P (pMix) * 0.01; tGain = sk::dbToLin (P (pOutput));
            material = std::max (0, std::min (3, (int) std::lround (P (pMaterial))));
            limiter.setCeiling (sk::dbToLin (P (pCeiling)));

            if (snap)
            {
                smOil.v = tOil; smHeat.v = tHeat; smPres.v = tPres; smClunk.v = tClunk; smSpore.v = tSpore; smGrowth.v = tGrowth;
                smDecay.v = tDecay; smPara.v = tPara; smShift.v = tShift; smCorrode.v = tCorrode; smMix.v = tMix; smGain.v = tGain;
                for (int m = 0; m < 4; ++m) wMat[(size_t) m] = m == material ? 1.0 : 0.0;
                snap = false;
            }
            const double decayS = smDecay.step (tDecay, 0.15);
            const double oilS = smOil.v;

            // oil: viscosity darkens and damps the plates
            oilBq[0].lowpass (sr, 20000.0 * std::pow (0.1, oilS), 0.75); copyCoef (oilBq[1], oilBq[0]);
            for (int k = 0; k < kPlates; ++k)
            {
                static const double ratio[kPlates] = { 1.0, 2.32, 3.89, 5.71, 8.12, 11.4 };
                static const double dec[kPlates]   = { 0.40, 0.30, 0.22, 0.16, 0.11, 0.08 };
                static const double gn[kPlates]    = { 0.9, 0.75, 0.6, 0.45, 0.35, 0.25 };
                const double f = 135.0 * ratio[k];
                plates[0][(size_t) k].set (sr, f, dec[k] * (1.0 - 0.7 * oilS), gn[k]);
                plates[1][(size_t) k].set (sr, f * 1.012, dec[k] * (1.0 - 0.7 * oilS), gn[k]);
            }
            clunkRes[0].set (sr, 120.0, 0.09, 1.0);
            clunkRes[1].set (sr, 240.0, 0.07, 1.0);

            // mycelium
            decBq[0].lowpass (sr, 20000.0 * std::pow (0.05, decayS), 0.7); copyCoef (decBq[1], decBq[0]);
            earthBq[0].lowShelf (sr, 220.0, 3.5 * decayS); copyCoef (earthBq[1], earthBq[0]);
            apG = 0.42 + 0.3 * smGrowth.v;
            for (int i = 0; i < 4; ++i)
            {
                const double w = sporeWalk[(size_t) i] += rng.bip() * 0.6;
                sporeWalk[(size_t) i] = sk::clampd (w, -14.0, 14.0);
            }
            spore[0].setCents (1200.0 + sporeWalk[0]); spore[1].setCents (1200.0 + sporeWalk[1]);
            spore[2].setCents (1900.0 + sporeWalk[2]); spore[3].setCents (1900.0 + sporeWalk[3]);

            // crucible
            const double st = P (pMelt);
            melt[0].setCents (st * 100.0); melt[1].setCents (st * 100.0 + 9.0);
            leadBq[0].lowpass (sr, 3600.0 - 2300.0 * smCorrode.v, 0.7); copyCoef (leadBq[1], leadBq[0]);
            leadSh[0].lowShelf (sr, 140.0, 4.0); copyCoef (leadSh[1], leadSh[0]);
            goldBq[0].lowpass (sr, 10500.0, 0.7); copyCoef (goldBq[1], goldBq[0]);
            goldSh[0].lowShelf (sr, 260.0, 2.5); copyCoef (goldSh[1], goldSh[0]);
            acidHp[0].highpass (sr, 900.0, 0.8); copyCoef (acidHp[1], acidHp[0]);
        }

        //======================================================================
        double sr = 48000.0;
        int ctl = 0;
        bool snap = true;
        std::array<float, kNumParams> prm {};
        int modeCur = 0, modeTarget = 0, material = 0;
        double modeGain = 1.0;

        double tOil = 0.4, tHeat = 0.3, tPres = 0.5, tClunk = 0.2, tSpore = 0.25, tGrowth = 0.4, tDecay = 0.3, tPara = 0.2;
        double tShift = 0.5, tCorrode = 0.1, tMix = 1.0, tGain = 1.0;
        Sm smOil, smHeat, smPres, smClunk, smSpore, smGrowth, smDecay, smPara, smShift, smCorrode, smMix, smGain;
        std::array<double, 4> wMat { 1.0, 0.0, 0.0, 0.0 };

        sk::Env envFast, envSlow, envIn, envSteam;
        int hold = 0;
        double hitPulse = 0.0, clunkEnv = 0.0, thudEnv = 0.0, thudPh = 0.0, crackleFlash = 0.0;
        double gearPh = 0.0, mercPh = 0.0, goldPh = 0.0, crushPh = 0.0, crushL = 0.0, crushR = 0.0;
        double apG = 0.5, dcC = 0.999, outLvl = 0.0;
        std::array<double, 2> dcS {}, mercFb {}, sporeFb {};
        std::array<double, 4> sporeWalk {};

        std::array<sk::Ring, 2> ring, dryRing, mercRing, goldRing;
        std::array<std::array<sk::Resonator, kPlates>, 2> plates;
        std::array<sk::Resonator, 2> clunkRes;
        sk::Resonator crackleRes;
        std::array<sk::Biquad, 2> oilBq, decBq, earthBq, leadBq, leadSh, goldBq, goldSh, acidHp, steamHp;
        std::array<std::array<sk::Allpass, 4>, 2> ap;
        std::array<sk::Shifter, 2> melt;
        std::array<sk::Shifter, 4> spore;

        sk::Rng rng;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panL, panR;
    };
}
