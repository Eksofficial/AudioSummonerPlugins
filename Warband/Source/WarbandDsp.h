#pragma once

// Warband DSP (plain C++, no JUCE). A port of Warband.jsfx v6.
//
// One input becomes up to 128 army voices plus 24 "giant" (two octaves down)
// and 24 "octave up" layer voices. Each voice has its own random personality
// (pitch, reaction time, rank depth, pan, timbre, swell, grit). The army then
// goes through Crowd Squash, Voice Size tilt, Swarm, Smear, Murmur, an outdoor
// space (tree scatter + dark tail), a ping-pong hillside echo, and a
// look-ahead limiter at the ceiling.

#include "WarbandParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <vector>

namespace wb
{
    class WarbandDsp
    {
    public:
        static constexpr int NV = 176;   // 128 army + 24 giants + 24 octave up
        static constexpr int GB = 128;   // first giant slot
        static constexpr int UB = 152;   // first octave-up slot
        static constexpr int LV = 24;    // voices per layer
        static constexpr int NS = 16;    // swarm taps

        // ---- read by the editor for the animated view (written once per block) ----
        struct VoiceView
        {
            float gain = 0, delayMs = 0, pan = 0, depthM = 0, level = 0;
            int kind = 0;   // 0 army, 1 deep, 2 giant, 3 octave up
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            BUF = nextPow2 ((int) (sr * 5.6));
            EB  = nextPow2 ((int) (sr * 1.4));
            RB  = nextPow2 ((int) (3300.0 * sr / 44100.0));
            ERB = nextPow2 ((int) (sr * 0.2));
            APB = nextPow2 ((int) (700.0 * sr / 44100.0));
            SB  = nextPow2 ((int) (sr * 0.1));
            BB  = nextPow2 ((int) (sr * 0.17));

            inBuf.assign ((size_t) BUF, 0.0);
            echoL.assign ((size_t) EB, 0.0);
            echoR.assign ((size_t) EB, 0.0);
            erBuf.assign ((size_t) ERB, 0.0);
            for (auto& c : comb) c.assign ((size_t) RB, 0.0);
            for (auto& a : ap) a.assign ((size_t) APB, 0.0);
            swL.assign ((size_t) SB, 0.0);
            swR.assign ((size_t) SB, 0.0);
            for (auto& d : df) d.assign ((size_t) SB, 0.0);
            for (auto& d : ea) d.assign ((size_t) SB, 0.0);
            for (auto& d : mu) d.assign ((size_t) BB, 0.0);

            std::mt19937 fixedRng (1234567u);
            auto r01 = [&fixedRng] { return std::uniform_real_distribution<double> (0.0, 1.0) (fixedRng); };

            const double combBase[8] = { 2203, 2347, 2491, 2657, 2269, 2423, 2579, 2741 };
            const double apBase[6]   = { 556, 441, 579, 464, 225, 341 };
            for (int i = 0; i < 8; ++i) combLen[i] = clampLen (combBase[i] * sr / 44100.0, RB);
            for (int i = 0; i < 6; ++i) apLen[i] = clampLen (apBase[i] * sr / 44100.0, APB);

            for (int k = 0; k < NS; ++k)
            {
                swBase[k] = (7.0 + k * 2.9 + r01() * 2.0) * 0.001 * sr;
                swInc[k]  = (0.2 + r01() * 1.1) / sr;
                swPh[k]   = r01();
                swPhR[k]  = r01();
                swDepK[k] = 0.5 + r01();
            }

            const double dfMs[8] = { 7.3, 11.9, 17.3, 23.7, 8.3, 13.1, 18.7, 25.9 };
            for (int i = 0; i < 8; ++i) dfLen[i] = clampLen (dfMs[i] * 0.001 * sr, SB);

            for (int i = 0; i < 8; ++i)
            {
                cmPh[i]  = r01();
                cmInc[i] = (0.23 + r01() * 0.5) / sr;
            }

            double ms = 8.0;
            for (int k = 0; k < 12; ++k)
            {
                erDly[k] = std::max (1, std::min ((int) std::floor (ms * 0.001 * sr), ERB - 2));
                const double g0 = 0.6 * std::exp (-ms / 60.0);
                const double ang = ((k % 2) ? (0.55 + 0.4 * r01()) : (0.05 + 0.4 * r01())) * pi * 0.5;
                erGL[k] = std::cos (ang) * g0;
                erGR[k] = std::sin (ang) * g0;
                ms = ms * 1.22 + 1.5;
            }

            const double muMs[8] = { 37.1, 61.3, 97.7, 149.3, 41.9, 67.1, 103.9, 157.7 };
            for (int i = 0; i < 8; ++i) muLen[i] = clampLen (muMs[i] * 0.001 * sr, BB);

            eaLen[0] = clampLen (0.0191 * sr, SB);
            eaLen[1] = clampLen (0.0277 * sr, SB);

            limDelay = std::max (1, (int) std::round (0.0015 * sr));
            limBuf.assign ((size_t) (2 * (limDelay + 1)), 0.0);
            limReq.assign ((size_t) (limDelay + 1), 1.0);
            limHeld.assign ((size_t) (limDelay + 1), 1.0);

            reset();
        }

        int getLatencySamples() const { return limDelay; }

        void reset()
        {
            std::fill (inBuf.begin(), inBuf.end(), 0.0);
            std::fill (echoL.begin(), echoL.end(), 0.0);
            std::fill (echoR.begin(), echoR.end(), 0.0);
            std::fill (erBuf.begin(), erBuf.end(), 0.0);
            for (auto& c : comb) std::fill (c.begin(), c.end(), 0.0);
            for (auto& a : ap) std::fill (a.begin(), a.end(), 0.0);
            std::fill (swL.begin(), swL.end(), 0.0);
            std::fill (swR.begin(), swR.end(), 0.0);
            for (auto& d : df) std::fill (d.begin(), d.end(), 0.0);
            for (auto& d : ea) std::fill (d.begin(), d.end(), 0.0);
            for (auto& d : mu) std::fill (d.begin(), d.end(), 0.0);

            wp = ewp = erW = sbp = 0;
            combPos.fill (0); combFilt.fill (0.0); apPos.fill (0); dfPos.fill (0); muPos.fill (0);
            eaPos[0] = eaPos[1] = 0;
            echoLpL = echoLpR = ephase = rhpS = rlpS = revLpL = revLpR = 0.0;
            muFbL = muFbR = muEnv = muHpL = muHpR = 0.0;
            tlL = tlR = swD = agcEnv = agcRef = 0.0;
            ctlCnt = 0; loopN = 0;

            for (auto& v : voices)
            {
                v.gain = v.phi = v.hpS = v.z1 = v.z2 = v.lp1 = v.lp2 = v.duck = 0.0;
                v.outL = v.outR = v.phiInc = 0.0;
            }

            std::fill (limBuf.begin(), limBuf.end(), 0.0);
            std::fill (limReq.begin(), limReq.end(), 1.0);
            std::fill (limHeld.begin(), limHeld.end(), 1.0);
            limPos = 0; limRel = 1.0; limSum = (double) (limDelay + 1);

            if (! traitsMade)
                regenerate (seed);

            snap = true;
            dirty = true;
        }

        // Re-randomizes every voice personality (Reroll).
        void regenerate (unsigned int newSeed)
        {
            seed = newSeed;
            std::mt19937 rng (seed);
            auto r01 = [&rng] { return std::uniform_real_distribution<double> (0.0, 1.0) (rng); };

            double offs[16];
            for (double& o : offs) o = r01();

            for (int vi = 0; vi < NV; ++vi)
            {
                auto& v = voices[(size_t) vi];
                const double n1 = vi + 1;
                auto spread = [&] (int k, double step) { return frac (offs[k] + n1 * step + 0.12 * (r01() - 0.5)); };
                v.rPitch = 2.0 * spread (0, 0.6180339887) - 1.0;
                v.rPan   = 2.0 * spread (1, 0.7548776662) - 1.0;
                v.rTime  = spread (2, 0.5698402910);
                v.rDepth = spread (3, 0.4142135624);
                v.rLvl   = 2.0 * spread (4, 0.7320508076) - 1.0;
                v.rTone  = 2.0 * spread (5, 0.6457513111) - 1.0;
                v.rEqF   = spread (6, 0.3166247904);
                v.rEqG   = 2.0 * spread (7, 0.6055512755) - 1.0;
                v.rHp    = r01();
                v.rGrit  = r01();
                v.rLfo   = r01();
                v.rAm    = r01();
                v.rDeep  = spread (8, 0.3588989435);
                v.lfoPh  = r01();
                v.amPh   = r01();
            }

            traitsMade = true;
            dirty = true;
        }

        unsigned int getSeed() const { return seed; }

        // v[] = plain parameter values in ParamIndex order. Call once per block.
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }

            if (! changed && ! dirty)
                return;

            nActive     = std::min ((int) std::floor (v[pSize] + 0.5f), GB);
            distM       = v[pDistance];
            depthM      = v[pDepth];
            pitchSpread = v[pPitch];
            timeSpread  = v[pTiming];
            toneVar     = v[pTone] / 100.0;
            wobble      = v[pWobble];
            width       = v[pWidth] / 100.0;
            gritAmt     = v[pGrit] / 100.0;
            revAmt      = v[pReverb] / 100.0;
            revT        = v[pDecay];
            echoAmt     = v[pEcho] / 100.0;
            echoSamp    = std::max (1.0, std::min (std::floor (v[pEchoTime] * 0.001 * sr), (double) EB - 64.0));
            armyLin     = std::pow (10.0, v[pLevel] / 20.0);
            dryAmt      = v[pDry] / 100.0;
            ceilingLin  = std::pow (10.0, v[pCeiling] / 20.0);
            szRatio     = std::pow (2.0, v[pVoiceSize] / 12.0);
            chantOn     = v[pChant] > 0.5f;
            chantLock   = v[pChantLock] / 100.0;
            nGroups     = std::max (1, (int) std::floor (v[pChantGroups] + 0.5f));
            deepAmt     = v[pDeep] / 100.0;
            giantAmt    = v[pGiants] / 100.0;
            upAmt       = v[pOctUp] / 100.0;
            nGiant      = (int) std::ceil (giantAmt * LV);
            nUp         = (int) std::ceil (upAmt * LV);
            forestK     = v[pForest] / 100.0;
            airK        = v[pAir] / 100.0;
            efbS        = std::sqrt (std::min (v[pEchoFb] / 100.0, 0.8));

            massK    = v[pMass] / 100.0;
            swarmEff = std::min (v[pSwarm] / 100.0 + 0.9 * massK, 1.4);
            swDt     = v[pSwarmDepth] * 0.001 * sr;
            crowdEff = std::min (v[pSquash] / 100.0 + 0.8 * massK, 1.0);
            smearEff = std::min (v[pSmear] / 100.0 + 0.5 * massK, 1.0);

            timeSpread  *= (1.0 + 1.0 * massK);
            pitchSpread *= (1.0 + 0.5 * massK);
            width        = std::min (1.0, width + 0.3 * massK);
            depthM      *= (1.0 + 0.5 * massK);

            tShape = (int) std::floor (v[pShape] + 0.5f);
            muEff  = std::min (v[pMurmur] / 100.0 + 0.6 * massK, 1.0);
            muFb   = 0.3 + 0.55 * v[pMurmurLen] / 100.0;
            muLpC  = std::exp (-2.0 * pi * 3500.0 / sr);
            muHpC  = std::exp (-2.0 * pi * 180.0 / sr);
            muEA   = std::exp (-1.0 / (0.05 * sr));
            muER   = std::exp (-1.0 / (0.30 * sr));
            agA    = std::exp (-1.0 / (0.010 * sr));
            agR    = std::exp (-1.0 / (0.120 * sr));
            agS    = std::exp (-1.0 / (1.5 * sr));

            amDepth = 0.35 * toneVar;

            tiltC  = std::exp (-2.0 * pi * 900.0 / sr);
            tiltLo = std::pow (10.0, -v[pVoiceSize] * 0.4 / 20.0);
            tiltHi = 1.0 / tiltLo;

            limRelC  = std::exp (-1.0 / (0.080 * sr));
            echoLpC  = std::exp (-2.0 * pi * (3600.0 - 1900.0 * airK) / sr);
            combDamp = std::min (0.22 + 0.55 * airK + 0.1 * forestK, 0.9);
            revLpC   = std::exp (-2.0 * pi * (10000.0 - 7500.0 * airK) / sr);
            rhpC     = std::exp (-2.0 * pi * 150.0 / sr);
            rlpC     = std::exp (-2.0 * pi * 7000.0 / sr);
            erK      = forestK * 1.2;
            pdSamp   = std::max (1, std::min ((int) std::floor ((8.0 + std::min (distM, 200.0) * 0.16) * 0.001 * sr), ERB - 2));
            emDepth  = 0.0004 * sr;
            cmDepth  = 5.0 * sr / 44100.0;

            revSend = revAmt * (0.25 + 0.75 * std::min (distM / 200.0, 1.0)) * (1.0 + 0.8 * massK);

            for (int i = 0; i < 8; ++i)
            {
                combFb[i] = std::min (std::pow (10.0, -3.0 * combLen[i] / (sr * revT)), 0.985);
                combIn[i] = 0.5 * std::sqrt (1.0 - combFb[i] * combFb[i]);
            }

            rebuildVoices();
        }

        // Processes one stereo sample in place.
        inline void process (double& ioL, double& ioR)
        {
            const double inL = ioL, inR = ioR;
            inBuf[(size_t) wp] = 0.5 * (inL + inR);

            double busL = 0.0, busR = 0.0, sumG = 0.0;

            if (++ctlCnt >= 16)
            {
                ctlCnt = 0;
                controlUpdate();
            }

            // ===== Voices =====
            const int nLoop = std::max (std::max (loopN, nActive),
                                        std::max (nGiant > 0 ? GB + nGiant : 0, nUp > 0 ? UB + nUp : 0));
            for (int vi = 0; vi < nLoop; ++vi)
            {
                auto& v = voices[(size_t) vi];
                const double tgt = (vi < GB) ? (vi < nActive ? 1.0 : 0.0)
                                 : ((vi < UB) ? (vi - GB < nGiant ? 1.0 : 0.0) : (vi - UB < nUp ? 1.0 : 0.0));
                v.gain += (tgt - v.gain) * 0.002;
                const double vgn = v.gain;
                if (vi < GB) sumG += vgn;

                if (vgn <= 0.0005)
                    continue;

                double phi = v.phi + v.phiInc;
                if (phi >= 1.0) phi -= 1.0;
                if (phi < 0.0) phi += 1.0;
                v.phi = phi;

                const double vw = v.win;
                const double s1 = readIn (v.delay + phi * vw);
                double ph2 = phi + ((vi >= GB) ? 0.33333333 : 0.5);
                if (ph2 >= 1.0) ph2 -= 1.0;
                const double s2 = readIn (v.delay + ph2 * vw);

                const double g1 = hann01 (phi);
                double sv;

                if (vi >= GB)
                {
                    double ph3 = phi + 0.66666667;
                    if (ph3 >= 1.0) ph3 -= 1.0;
                    const double s3 = readIn (v.delay + ph3 * vw);
                    const double g2 = hann01 (ph2);
                    const double g3 = hann01 (ph3);
                    sv = (s1 * g1 + s2 * g2 + s3 * g3) * 0.66666667;
                }
                else
                {
                    sv = s1 * g1 + s2 * (1.0 - g1);
                }

                v.hpS = v.hpC * v.hpS + (1.0 - v.hpC) * sv;
                sv -= v.hpS;

                const double yq = v.b0 * sv + v.z1;
                v.z1 = v.b1 * sv - v.a1 * yq + v.z2;
                v.z2 = v.b2 * sv - v.a2 * yq;

                const double lpc = v.lpC;
                v.lp1 = lpc * v.lp1 + (1.0 - lpc) * yq;
                v.lp2 = lpc * v.lp2 + (1.0 - lpc) * v.lp1;

                sv = sat (v.lp2 * v.drv) * v.drvC * vgn;
                busL += sv * v.outL;
                busR += sv * v.outR;
            }

            const double normG = armyLin / std::pow (std::max (sumG, 1.0), 0.3);
            busL *= normG;
            busR *= normG;

            // ===== Crowd Squash =====
            const double lvb = std::max (std::abs (busL), std::abs (busR));
            agcEnv = (lvb > agcEnv) ? (agA * agcEnv + (1.0 - agA) * lvb) : (agR * agcEnv + (1.0 - agR) * lvb);
            agcRef = agS * agcRef + (1.0 - agS) * lvb;
            double gC = std::pow (std::max (agcEnv, 0.00001) / std::max (agcRef, 0.00001), -crowdEff * 0.8);
            gC = std::max (std::min (gC, 2.5), 0.3);
            busL *= gC;
            busR *= gC;

            // ===== Voice Size tilt =====
            tlL = tiltC * tlL + (1.0 - tiltC) * busL;
            tlR = tiltC * tlR + (1.0 - tiltC) * busR;
            busL = tlL * tiltLo + (busL - tlL) * tiltHi;
            busR = tlR * tiltLo + (busR - tlR) * tiltHi;

            // ===== Swarm =====
            swL[(size_t) sbp] = busL;
            swR[(size_t) sbp] = busR;
            swD += (swDt - swD) * 0.002;
            double swSumL = 0.0, swSumR = 0.0;
            for (int k = 0; k < NS; ++k)
            {
                double p1 = swPh[k] + swInc[k];  if (p1 >= 1.0) p1 -= 1.0;  swPh[k] = p1;
                double p2 = swPhR[k] + swInc[k]; if (p2 >= 1.0) p2 -= 1.0;  swPhR[k] = p2;
                swSumL += readRing (swL, SB, sbp, swBase[k] + swD * swDepK[k] * (0.5 + 0.5 * sin01 (p1)));
                swSumR += readRing (swR, SB, sbp, swBase[k] + swD * swDepK[k] * (0.5 + 0.5 * sin01 (p2)));
            }
            if (++sbp >= SB) sbp = 0;
            busL += swSumL * 0.25 * swarmEff;
            busR += swSumR * 0.25 * swarmEff;

            // ===== Smear =====
            if (smearEff > 0.001)
            {
                double dL = busL, dR = busR;
                for (int k = 0; k < 4; ++k) dL = allpass (df[(size_t) k], dfPos[k], dfLen[k], dL, 0.6);
                for (int k = 4; k < 8; ++k) dR = allpass (df[(size_t) k], dfPos[k], dfLen[k], dR, 0.6);
                busL = busL * (1.0 - smearEff) + dL * smearEff;
                busR = busR * (1.0 - smearEff) + dR * smearEff;
            }

            // ===== Murmur =====
            if (muEff > 0.001)
            {
                double mxL = busL + muFbR * muFb;
                double mxR = busR + muFbL * muFb;
                for (int k = 0; k < 4; ++k) mxL = allpass (mu[(size_t) k], muPos[k], muLen[k], mxL, 0.62);
                for (int k = 4; k < 8; ++k) mxR = allpass (mu[(size_t) k], muPos[k], muLen[k], mxR, 0.62);
                muFbL = muLpC * muFbL + (1.0 - muLpC) * mxL;
                muFbR = muLpC * muFbR + (1.0 - muLpC) * mxR;

                muHpL = muHpC * muHpL + (1.0 - muHpC) * muFbL;
                muHpR = muHpC * muHpR + (1.0 - muHpC) * muFbR;
                const double moL = muFbL - muHpL, moR = muFbR - muHpR;
                const double mlv = std::max (std::abs (moL), std::abs (moR));
                muEnv = (mlv > muEnv) ? (muEA * muEnv + (1.0 - muEA) * mlv) : (muER * muEnv + (1.0 - muER) * mlv);
                const double gMu = std::max (std::min (agcRef / std::max (muEnv, 0.00001), 3.0), 0.2);

                busL = busL * (1.0 - 0.3 * muEff) + moL * gMu * muEff * 1.1;
                busR = busR * (1.0 - 0.3 * muEff) + moR * gMu * muEff * 1.1;
            }

            // ===== Outdoor space =====
            const double rin = 0.5 * (busL + busR) * revSend;
            rhpS = rhpC * rhpS + (1.0 - rhpC) * rin;
            rlpS = rlpC * rlpS + (1.0 - rlpC) * (rin - rhpS);
            erBuf[(size_t) erW] = rlpS;

            double tsL = 0.0, tsR = 0.0;
            for (int k = 0; k < 12; ++k)
            {
                int tp = erW - erDly[k];
                if (tp < 0) tp += ERB;
                const double tv = erBuf[(size_t) tp];
                tsL += tv * erGL[k];
                tsR += tv * erGR[k];
            }
            int pdp = erW - pdSamp;
            if (pdp < 0) pdp += ERB;
            double rtail = erBuf[(size_t) pdp];
            if (++erW >= ERB) erW = 0;

            for (int k = 4; k < 6; ++k)
                rtail = allpass (ap[(size_t) k], apPos[k], apLen[k], rtail, 0.6);

            double sumRL = 0.0, sumRR = 0.0;
            for (int ci = 0; ci < 8; ++ci)
            {
                auto& cb = comb[(size_t) ci];
                const int cl = combLen[ci];
                int cp = combPos[ci];
                double cph = cmPh[ci] + cmInc[ci];
                if (cph >= 1.0) cph -= 1.0;
                cmPh[ci] = cph;
                double rpc = cp + cmDepth * (1.0 + sin01 (cph));
                if (rpc >= cl) rpc -= cl;
                const int rci = (int) rpc;
                const double rcf = rpc - rci;
                int rc1 = rci + 1;
                if (rc1 >= cl) rc1 = 0;
                const double co = cb[(size_t) rci] * (1.0 - rcf) + cb[(size_t) rc1] * rcf;

                combFilt[ci] = co * (1.0 - combDamp) + combFilt[ci] * combDamp;
                cb[(size_t) cp] = rtail * combIn[ci] + combFilt[ci] * combFb[ci];
                if (++cp >= cl) cp = 0;
                combPos[ci] = cp;
                if (ci < 4) sumRL += co; else sumRR += co;
            }

            double revL = sumRL, revR = sumRR;
            for (int k = 0; k < 2; ++k) revL = fvAllpass (ap[(size_t) k], apPos[k], apLen[k], revL);
            for (int k = 2; k < 4; ++k) revR = fvAllpass (ap[(size_t) k], apPos[k], apLen[k], revR);

            revL += tsL * erK;
            revR += tsR * erK;
            revLpL = revLpC * revLpL + (1.0 - revLpC) * revL;
            revLpR = revLpC * revLpR + (1.0 - revLpC) * revR;
            revL = revLpL;
            revR = revLpR;

            // ===== Echo: ping-pong, darker and blurrier each bounce =====
            ephase += 0.31 / sr;
            if (ephase >= 1.0) ephase -= 1.0;
            const double em = sin01 (ephase) * emDepth;
            const double yEL = readRing (echoL, EB, ewp, echoSamp + em);
            const double yER = readRing (echoR, EB, ewp, echoSamp - em);
            echoLpL = echoLpC * echoLpL + (1.0 - echoLpC) * yEL;
            echoLpR = echoLpC * echoLpR + (1.0 - echoLpC) * yER;

            echoL[(size_t) ewp] = allpass (ea[0], eaPos[0], eaLen[0], 0.5 * (busL + busR) + echoLpR * efbS, 0.5);
            echoR[(size_t) ewp] = allpass (ea[1], eaPos[1], eaLen[1], echoLpL * efbS, 0.5);
            if (++ewp >= EB) ewp = 0;
            const double echoOutL = (echoLpL + 0.35 * echoLpR) * echoAmt;
            const double echoOutR = (echoLpR + 0.35 * echoLpL) * echoAmt;

            // ===== Mix and limit =====
            const double outL = inL * dryAmt + busL + revL + echoOutL;
            const double outR = inR * dryAmt + busR + revR + echoOutR;

            outLevel = std::max (outLevel, std::max (std::abs (outL), std::abs (outR)));
            limit (outL, outR, ioL, ioR);

            if (++wp >= BUF) wp = 0;
        }

        // Per-block peak of the output (before the limiter); reset by the caller.
        double outLevel = 0.0;

        void fillView (std::array<VoiceView, NV>& dest) const
        {
            for (int vi = 0; vi < NV; ++vi)
            {
                const auto& v = voices[(size_t) vi];
                auto& d = dest[(size_t) vi];
                d.gain    = (float) v.gain;
                d.delayMs = (float) (v.delayT * 1000.0 / sr);
                d.pan     = (float) (v.rPan * width);
                d.depthM  = (float) (distM + v.rDepth * depthM);
                d.level   = (float) v.lvlT;
                d.kind    = v.kind;
            }
        }

    private:
        static constexpr double pi = 3.14159265358979323846;

        struct Voice
        {
            // traits
            double rPitch = 0, rPan = 0, rTime = 0, rDepth = 0, rLvl = 0, rTone = 0, rEqF = 0, rEqG = 0;
            double rHp = 0, rGrit = 0, rLfo = 0, rAm = 0, rDeep = 0;
            // targets
            double pitch = 0, delayT = 0, lvlT = 0, panLT = 1, panRT = 1, lpT = 0, hpC = 0;
            double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, drv = 1, drvC = 1, lfoInc = 0, amInc = 0, win = 2000;
            // running
            double delay = 0, lvlC = 0, panLC = 1, panRC = 1, lpC = 0, outL = 0, outR = 0, phiInc = 0;
            double gain = 0, phi = 0, lfoPh = 0, amPh = 0, hpS = 0, z1 = 0, z2 = 0, lp1 = 0, lp2 = 0, duck = 0;
            int kind = 0;
        };

        // sin(2*pi*phase) for phase in [0, 1), from a table (much cheaper than std::sin)
        static inline double sin01 (double phase)
        {
            static const std::array<double, 4097> table = []
            {
                std::array<double, 4097> t {};
                for (int i = 0; i <= 4096; ++i) t[(size_t) i] = std::sin (2.0 * pi * i / 4096.0);
                return t;
            }();
            const double x = (phase - std::floor (phase)) * 4096.0;
            const int i = (int) x;
            const double f = x - i;
            return table[(size_t) i] + (table[(size_t) (i + 1)] - table[(size_t) i]) * f;
        }

        // sin^2(pi * phase): the Hann crossfade window
        static inline double hann01 (double phase) { return 0.5 - 0.5 * sin01 (phase + 0.25); }

        static int nextPow2 (int n) { int p = 1; while (p < n) p <<= 1; return p; }
        static int clampLen (double len, int cap) { return std::max (16, std::min ((int) std::floor (len), cap - 1)); }
        static double frac (double x) { return x - std::floor (x); }

        static inline double sat (double x)
        {
            return x > 3.0 ? 1.0 : (x < -3.0 ? -1.0 : x * (27.0 + x * x) / (27.0 + 9.0 * x * x));
        }

        inline double readIn (double d) const
        {
            double rp = wp - d;
            if (rp < 0.0) rp += BUF;
            const int ri = (int) rp;
            const double fr = rp - ri;
            const int r1 = (ri + 1) & (BUF - 1);
            return inBuf[(size_t) (ri & (BUF - 1))] * (1.0 - fr) + inBuf[(size_t) r1] * fr;
        }

        static inline double readRing (const std::vector<double>& buf, int size, int pos, double d)
        {
            double rp = pos - d;
            while (rp < 0.0) rp += size;
            const int ri = (int) rp;
            const double fr = rp - ri;
            return buf[(size_t) (ri & (size - 1))] * (1.0 - fr) + buf[(size_t) ((ri + 1) & (size - 1))] * fr;
        }

        // Schroeder allpass (v = x - g*buf; y = buf + g*v)
        static inline double allpass (std::vector<double>& buf, int& pos, int len, double x, double g)
        {
            const double bo = buf[(size_t) pos];
            const double v = x - g * bo;
            buf[(size_t) pos] = v;
            if (++pos >= len) pos = 0;
            return bo + g * v;
        }

        // Freeverb-style allpass (g = 0.5)
        static inline double fvAllpass (std::vector<double>& buf, int& pos, int len, double x)
        {
            const double bo = buf[(size_t) pos];
            const double y = -x + bo;
            buf[(size_t) pos] = x + bo * 0.5;
            if (++pos >= len) pos = 0;
            return y;
        }

        // Look-ahead peak limiter: never passes the ceiling and never clips hard.
        inline void limit (double inL, double inR, double& outL, double& outR)
        {
            const int n = limDelay + 1;
            const double pk = std::max (std::abs (inL), std::abs (inR));
            const double req = pk > ceilingLin ? ceilingLin / pk : 1.0;

            limReq[(size_t) limPos] = req;
            double held = 1.0;
            for (int i = 0; i < n; ++i) held = std::min (held, limReq[(size_t) i]);

            limRel = held < limRel ? held : limRelC * limRel + (1.0 - limRelC) * held;

            limSum += limRel - limHeld[(size_t) limPos];
            limHeld[(size_t) limPos] = limRel;
            const double g = std::min (limSum / n, 1.0);

            limBuf[(size_t) (2 * limPos)]     = inL;
            limBuf[(size_t) (2 * limPos + 1)] = inR;
            const int rd = (limPos + 1) % n;   // oldest sample = limDelay samples ago
            outL = std::max (std::min (limBuf[(size_t) (2 * rd)] * g, ceilingLin), -ceilingLin);
            outR = std::max (std::min (limBuf[(size_t) (2 * rd + 1)] * g, ceilingLin), -ceilingLin);

            if (++limPos >= n) limPos = 0;
        }

        void controlUpdate()
        {
            int hiV = 0;
            for (int vc = 0; vc < NV; ++vc)
            {
                auto& v = voices[(size_t) vc];
                if (v.gain > 0.0005)
                {
                    double lph = v.lfoPh + v.lfoInc * 16.0;
                    if (lph >= 1.0) lph -= 1.0;
                    v.lfoPh = lph;
                    const double cents = v.pitch + sin01 (lph) * wobble;
                    v.phiInc = (1.0 - std::pow (2.0, cents / 1200.0)) / v.win;

                    double dd = v.delayT - v.delay;
                    if (std::abs (dd) > 0.04 * sr)
                    {
                        v.duck = std::min (v.duck + 0.12, 1.0);
                        if (v.duck >= 1.0) v.delay = v.delayT;
                    }
                    else
                    {
                        v.duck = std::max (v.duck - 0.06, 0.0);
                        v.delay += std::max (std::min (dd * 0.05, 1.5), -1.5);
                    }

                    v.lvlC  += (v.lvlT  - v.lvlC)  * 0.15;
                    v.panLC += (v.panLT - v.panLC) * 0.15;
                    v.panRC += (v.panRT - v.panRC) * 0.15;
                    v.lpC   += (v.lpT   - v.lpC)   * 0.15;

                    double aph = v.amPh + v.amInc * 16.0;
                    if (aph >= 1.0) aph -= 1.0;
                    v.amPh = aph;
                    const double fl = 1.0 + amDepth * sin01 (aph);

                    const double dk = 1.0 - v.duck;
                    v.outL = v.lvlC * fl * v.panLC * dk;
                    v.outR = v.lvlC * fl * v.panRC * dk;
                    hiV = vc + 1;
                }
                else
                {
                    v.delay = v.delayT;
                    v.lvlC  = v.lvlT;
                    v.panLC = v.panLT;
                    v.panRC = v.panRT;
                    v.lpC   = v.lpT;
                }
            }
            loopN = hiV;
        }

        void rebuildVoices()
        {
            for (int vi = 0; vi < NV; ++vi)
            {
                auto& v = voices[(size_t) vi];
                const double depthOff = v.rDepth * depthM;
                const double totD = distM + depthOff;
                const bool isG = vi >= GB && vi < UB;
                const bool isU = vi >= UB;
                const bool isDeep = ! isG && ! isU && v.rDeep < deepAmt;
                const double semis = isG ? -2400.0 : (isU ? 1200.0 : (isDeep ? -1200.0 : 0.0));
                const double tfac = std::pow (2.0, semis / 1200.0);
                v.kind = isG ? 2 : (isU ? 3 : (isDeep ? 1 : 0));
                v.win = sr * (isG ? 0.095 : (isU ? 0.032 : 0.05)) * (0.85 + 0.3 * v.rHp);
                v.pitch = semis + v.rPitch * pitchSpread;

                double ru = v.rTime;
                if (tShape == 1) ru = std::pow (ru, 2.6);
                else if (tShape == 2) ru = 0.8 * v.rDepth + 0.2 * ru;
                else if (tShape == 3) ru = 0.8 * (v.rPan + 1.0) * 0.5 + 0.2 * ru;
                else if (tShape == 4) ru = (std::floor (ru * 4.0) + 0.3 * frac (ru * 4.0)) / 4.0;
                else if (tShape == 5) { ru = frac (v.rLfo * 7.31 + v.rAm * 3.17); ru = ru * ru * (3.0 - 2.0 * ru); }

                const double freeMs = ru * timeSpread;
                const int grp = vi % nGroups;
                const double gcent = nGroups > 1 ? (double) grp / (nGroups - 1) : 0.0;
                const double groupMs = gcent * timeSpread * 0.92 + ru * timeSpread * 0.08;
                const double tMs = chantOn ? (freeMs + (groupMs - freeMs) * chantLock) : freeMs;
                v.delayT = std::min ((tMs * 0.001 + depthOff / 343.0) * sr, (double) BUF - 0.12 * sr - 8.0);

                const double att = std::sqrt (1.0 / (1.0 + totD / 60.0));
                const double layK = isG ? (giantAmt * 0.8 * std::sqrt (std::max (nActive, 1) / (double) std::max (nGiant, 1)))
                                  : (isU ? (upAmt * 0.6 * std::sqrt (std::max (nActive, 1) / (double) std::max (nUp, 1))) : 1.0);
                v.lvlT = att * std::pow (10.0, v.rLvl * 6.0 * toneVar / 20.0) * std::min (std::pow (tfac, 0.3), 1.0) * layK;

                const double pan = v.rPan * width;
                v.panLT = std::cos ((pan + 1.0) * pi * 0.25) * 1.41421356;
                v.panRT = std::sin ((pan + 1.0) * pi * 0.25) * 1.41421356;

                const double hpF = (60.0 + v.rHp * 110.0) * std::pow (tfac, 0.5);
                v.hpC = std::exp (-2.0 * pi * hpF / sr);

                const double eqF = std::min (500.0 * std::pow (2.0, v.rEqF * 2.6) * szRatio * std::pow (tfac, 0.6), sr * 0.4);
                const double eqDb = v.rEqG * 9.0 * toneVar;
                const double A = std::pow (10.0, eqDb / 40.0);
                const double w0 = 2.0 * pi * eqF / sr;
                const double cs = std::cos (w0);
                const double al = std::sin (w0) / (2.0 * 1.4);
                const double a0 = 1.0 + al / A;
                v.b0 = (1.0 + al * A) / a0;
                v.b1 = (-2.0 * cs) / a0;
                v.b2 = (1.0 - al * A) / a0;
                v.a1 = (-2.0 * cs) / a0;
                v.a2 = (1.0 - al / A) / a0;

                double lpF = 18000.0 * std::exp (-totD / 90.0) * std::pow (2.0, v.rTone * toneVar * 0.7)
                             * std::sqrt (szRatio) * std::pow (tfac, 0.35);
                lpF = std::max (std::min (lpF, sr * 0.45), 1200.0);
                if (isG) lpF = std::min (lpF, 4200.0);
                if (isU) lpF = std::min (lpF, 6500.0);
                v.lpT = std::exp (-2.0 * pi * lpF / sr);

                v.drv  = 1.0 + gritAmt * 6.0 * (0.5 + v.rGrit);
                v.drvC = 1.0 / std::sqrt (v.drv);

                v.lfoInc = (3.5 + v.rLfo * 3.0) / sr;
                v.amInc  = (0.25 + v.rAm * 1.25) / sr;
            }

            if (snap)
            {
                for (auto& v : voices)
                {
                    v.delay = v.delayT;
                    v.lvlC = v.lvlT;
                    v.panLC = v.panLT;
                    v.panRC = v.panRT;
                    v.lpC = v.lpT;
                }
                snap = false;
            }

            dirty = false;
        }

        double sr = 44100.0;
        int BUF = 0, EB = 0, RB = 0, ERB = 0, APB = 0, SB = 0, BB = 0;

        std::vector<double> inBuf, echoL, echoR, erBuf, swL, swR;
        std::array<std::vector<double>, 8> comb, df, mu;
        std::array<std::vector<double>, 6> ap;
        std::array<std::vector<double>, 2> ea;

        std::array<Voice, NV> voices {};
        std::array<float, kNumParams> last {};
        unsigned int seed = 20240917u;
        bool traitsMade = false, snap = true, dirty = true;

        int wp = 0, ewp = 0, erW = 0, sbp = 0, ctlCnt = 0, loopN = 0;
        std::array<int, 8> combLen {}, combPos {}, dfLen {}, dfPos {}, muLen {}, muPos {};
        std::array<double, 8> combFb {}, combIn {}, combFilt {}, cmPh {}, cmInc {};
        std::array<int, 6> apLen {}, apPos {};
        int eaLen[2] = { 16, 16 }, eaPos[2] = { 0, 0 };
        int erDly[12] = {};
        double erGL[12] = {}, erGR[12] = {};
        double swBase[NS] = {}, swInc[NS] = {}, swPh[NS] = {}, swPhR[NS] = {}, swDepK[NS] = {};

        // parameters (derived)
        int nActive = 24, nGroups = 3, nGiant = 0, nUp = 0, tShape = 0, pdSamp = 1;
        double distM = 30, depthM = 45, pitchSpread = 40, timeSpread = 90, toneVar = 0.7, wobble = 15, width = 0.85;
        double gritAmt = 0.15, revAmt = 0.2, revT = 1.0, echoAmt = 0, echoSamp = 1000, armyLin = 1, dryAmt = 0.1;
        double ceilingLin = 0.89, szRatio = 1, chantLock = 0.7, deepAmt = 0.25, giantAmt = 0, upAmt = 0;
        double forestK = 0.4, airK = 0.6, efbS = 0.6, massK = 0, swarmEff = 0, swDt = 300, crowdEff = 0, smearEff = 0;
        double muEff = 0, muFb = 0.5, muLpC = 0, muHpC = 0, muEA = 0, muER = 0, agA = 0, agR = 0, agS = 0;
        double amDepth = 0, tiltC = 0, tiltLo = 1, tiltHi = 1, limRelC = 0, echoLpC = 0, combDamp = 0.5, revLpC = 0;
        double rhpC = 0, rlpC = 0, erK = 0, emDepth = 0, cmDepth = 0, revSend = 0;
        bool chantOn = false;

        // running state
        double echoLpL = 0, echoLpR = 0, ephase = 0, rhpS = 0, rlpS = 0, revLpL = 0, revLpR = 0;
        double muFbL = 0, muFbR = 0, muEnv = 0, muHpL = 0, muHpR = 0;
        double tlL = 0, tlR = 0, swD = 0, agcEnv = 0, agcRef = 0;

        // limiter
        int limDelay = 64, limPos = 0;
        std::vector<double> limBuf, limReq, limHeld;
        double limRel = 1.0, limSum = 65.0;
    };
}
