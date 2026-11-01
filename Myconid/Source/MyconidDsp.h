#pragma once

// Myconid DSP: The Myconid Sovereign & Underdark Fungal Spore Network.
//
//   Sovereign    - Central fungal body with acoustic cap resonance tuned by
//                  Cap Size, expanding with audio transients.
//   Melding      - Communal subterranean drone engine that pitch-tracks input,
//                  grounding the sound with deep harmonic Underdark warmth.
//   Circle Dance - Host-synced rhythmic spore breathing locking bursts and
//                  cavern respiration to the DAW tempo grid.
//   Rapport      - Multi-node mycelial hyphae network with cross-channel
//                  acoustic telepathy, prime delay lines, and porous damping.
//   Vortex       - Fairy Ring 360-degree spatial orbital rotation around the listener.
//   Pacify       - Velvet transient melter and smooth moss low-pass filtering
//                  that dissolves harshness into pillowy fungal beds.
//   Trance       - Hallucinogen spores with multi-voice micro-pitch flutter,
//                  undulating phase drift, and phantasm widening.
//   Taint        - Zuggtmoy's corruption: chaotic asymmetrical wavefolding,
//                  snarling sub-octave ring modulation, and tape stumbles.
//   Animating    - Transient-triggered spore sprouts playing decaying rhythmic
//                  ghost grains and reverse fungal echoes.
//   Rot          - Organic mycelial decomposition, warm saturation, and mould flutter.
//   Bloom        - Crystalline bioluminescent shimmer tail (+12 st feedback).
//   Spatial      - True stereo, binaural, 5.1, and 7.1 spatial positioning.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "MyconidParams.h"
#include <array>
#include <cmath>
#include <algorithm>

namespace myc
{
    // 1-pole high-pass filter: y = x - s, s = c*s + (1-c)*x with c = lpCoef(hz, sr)
    struct Hp1
    {
        double c = 0.0, s = 0.0;
        inline double process (double x)
        {
            s = c * s + (1.0 - c) * x;
            return x - s;
        }
        void reset() { s = 0.0; }
    };

    inline double hpCoef (double hz, double sr) { return sk::lpCoef (hz, sr); }

    class Dsp
    {
    public:
        static constexpr int kNumNodes = 8;

        struct View
        {
            float level = 0.0f;
            float sporeCount = 0.0f;
            float sporeEject = 0.0f;
            float capPulse = 0.0f;
            std::array<float, kNumNodes> hyphaeActivity {};
            std::array<float, kNumNodes> nodeLevels {};
            float meldingEnergy = 0.0f;
            float bloomGlow = 0.0f;
            float rotAmount = 0.0f;
            int sporeType = 0;
            float f0 = 0.0f;
            float capPitch = 0.0f;
            float rapportLevel = 0.0f;
            float pacifyLevel = 0.0f;
            float hallucinateLevel = 0.0f;
            float resurrectLevel = 0.0f;
            // 1.1 features
            float circleDance = 0.0f;
            float beatPhase = 0.0f;
            float taint = 0.0f;
            float vortexAngle = 0.0f;
            float vortexAmount = 0.0f;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            inRing.init ((int) (sr * 2.0));
            dryRingL.init ((int) (sr * 0.5));
            dryRingR.init ((int) (sr * 0.5));
            sproutRing.init ((int) (sr * 2.5));

            for (int i = 0; i < kNumNodes; ++i)
                nodeRing[(size_t) i].init ((int) (sr * 1.5));

            shimmerRing.init ((int) (sr * 1.5));
            shimmerShifter.setWindow (0.04 * sr);
            shimmerShifter.setCents (1200.0); // 1 octave up

            for (int i = 0; i < 2; ++i)
            {
                halluShifter[(size_t) i].setWindow (0.045 * sr);
                halluRing[(size_t) i].init ((int) (sr * 0.5));
            }

            // Prime node delay base ratios
            static constexpr double kNodePrimes[kNumNodes] = {
                0.0173, 0.0231, 0.0293, 0.0371, 0.0433, 0.0531, 0.0617, 0.0719
            };
            for (int i = 0; i < kNumNodes; ++i)
                nodePrimeBase[(size_t) i] = kNodePrimes[i];

            spatial.prepare (sr);
            reverb.prepare (sr, 2.5, 99991u);
            reverb.set (1.5, 3.2, 5000.0, 0.7);
            limiter.prepare (sr);

            envIn.set (sr, 0.005, 0.15);
            envTransient.set (sr, 0.001, 0.06);
            envCap.set (sr, 0.002, 0.25);
            envMeld.set (sr, 0.01, 0.3);

            reset();
        }

        void reset()
        {
            inRing.clear();
            dryRingL.clear();
            dryRingR.clear();
            sproutRing.clear();
            shimmerRing.clear();
            for (auto& r : nodeRing) r.clear();
            for (auto& r : halluRing) r.clear();

            for (auto& f : nodeLp) { f.c = 0.2; f.s = 0.0; }
            for (auto& f : nodeHp) { f.c = 0.02; f.s = 0.0; }

            capBp.reset();
            mossLp.c = 0.2; mossLp.s = 0.0;
            shimmerLp.c = 0.3; shimmerLp.s = 0.0;
            shimmerHp.c = 0.02; shimmerHp.s = 0.0;
            rotLp.c = 0.4; rotLp.s = 0.0;
            meldLp.c = 0.08; meldLp.s = 0.0;
            taintLp.c = 0.25; taintLp.s = 0.0;

            reverb.reset();
            limiter.reset();

            envIn.v = 0.0;
            envTransient.v = 0.0;
            envCap.v = 0.0;
            envMeld.v = 0.0;

            pitchTrackerReset();
            sproutActive = false;
            sproutTimer = 0;
            sproutLen = (int) (0.25 * sr);
            sproutReadPos = 0;

            ctl = 0;
            outLvl = 0.0;
            capPulseNow = 0.0f;
            sporeBurst = 0.0;
            meldPh = 0.0;
            phantasmPh = 0.0;
            rotFlutterPh = 0.0;
            taintPh = 0.0;
            vortexAngleNow = 0.0;
            circleDancePulse = 0.0;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void command (int) {}

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode())
            {
                spatial.setMode (m);
                dirty = true;
            }
        }

        void regenerate (unsigned int newSeed) { rng.seed (newSeed); }

        void setTransport (double hostBpm, double hostPpq, bool hostPlaying)
        {
            bpm = hostBpm > 20.0 && hostBpm < 360.0 ? hostBpm : 120.0;
            ppq = hostPpq;
            playing = hostPlaying;
        }

        void setParam (int index, float val)
        {
            if (index >= 0 && index < myc::kNumParams)
            {
                if (std::abs (params[(size_t) index] - val) > 1.0e-5f)
                {
                    params[(size_t) index] = val;
                    dirty = true;
                }
            }
        }

        void setParams (const float* v)
        {
            for (int i = 0; i < myc::kNumParams; ++i)
                setParam (i, v[i]);
        }

        inline void process (double inL, double inR, double* out)
        {
            const double monoIn = 0.5 * (inL + inR);
            inRing.push (monoIn);
            dryRingL.push (inL);
            dryRingR.push (inR);

            const double lvl = envIn.process (monoIn);
            const double trLvl = envTransient.process (monoIn);

            // 1. Circle Dance: Host-synced tempo subdivisions
            const int syncChoice = (int) std::round (params[pPuffSync]);
            if (syncChoice > 0)
            {
                // Subdivisions in quarter notes: 1 = 1/4, 2 = 1/8, 3 = Dotted 1/8 (0.75), 4 = 1/16 (0.25), 5 = 1/8 Triplet (1/3)
                double subdiv = 1.0;
                switch (syncChoice)
                {
                    case 1: subdiv = 1.0; break;
                    case 2: subdiv = 0.5; break;
                    case 3: subdiv = 0.75; break;
                    case 4: subdiv = 0.25; break;
                    case 5: subdiv = 1.0 / 3.0; break;
                    default: subdiv = 1.0; break;
                }

                // Advance beat position
                if (! playing)
                {
                    manualPpq += (bpm / 60.0) / sr;
                }
                const double currentPpq = playing ? ppq : manualPpq;
                const double phaseInBeat = std::fmod (currentPpq, subdiv) / subdiv;
                curBeatPhase = (float) phaseInBeat;

                // Spore pulse triggered at start of beat subdivision
                if (phaseInBeat < prevBeatPhase)
                {
                    circleDancePulse = 1.0;
                    sporeBurst = std::min (1.0, sporeBurst + 0.75);
                    triggerSprout (monoIn);
                }
                prevBeatPhase = phaseInBeat;
            }
            else
            {
                // Free mode: transient-based ejection
                if (trLvl > prevTrLvl * 1.8 && trLvl > 0.03)
                {
                    sporeBurst = std::min (1.0, sporeBurst + 0.65);
                    triggerSprout (monoIn);
                }
                curBeatPhase = (float) std::fmod (timeNow * 1.5, 1.0);
            }
            prevTrLvl = trLvl;
            sporeBurst *= 0.9995;
            circleDancePulse *= 0.9992;
            timeNow += 1.0 / sr;

            // Pitch tracking for Melding
            trackPitch (monoIn);

            // Orbital Fairy Ring rotation
            if (vortexAmt > 0.5)
            {
                vortexAngleNow += sk::twoPi * (vortexRateHz / sr);
                if (vortexAngleNow > sk::twoPi) vortexAngleNow -= sk::twoPi;
            }

            if (--ctl <= 0)
            {
                ctl = kCtl;
                control (lvl);
            }

            // 2. The Sovereign Cap Acoustic Resonance
            double sovereignSound = monoIn;
            {
                const double capCut = sk::clampd (420.0 * std::pow (2.0, capPitchSt / 12.0), 90.0, 7500.0);
                capBp.bandpass (sr, capCut, 2.8);
                const double bp = capBp.process (sovereignSound);
                const double capMix = 0.35 + 0.3 * (sporesAmt * 0.01);
                sovereignSound = sovereignSound * (1.0 - capMix) + bp * capMix * 2.2;
                capPulseNow = (float) std::min (1.0, envCap.process (bp) * 4.5 + circleDancePulse * 0.35);
            }

            // 3. Melding Subterranean Drone
            double meldSignal = 0.0;
            if (meldingAmt > 0.5)
            {
                const double targetFreq = currentF0 > 30.0 ? currentF0 * 0.5 : 55.0;
                meldPh += targetFreq / sr;
                if (meldPh >= 1.0) meldPh -= 1.0;

                const double s1 = sk::sin01 (meldPh);
                const double s2 = sk::sin01 (meldPh * 2.0);
                double syn = (s1 * 0.8 + s2 * 0.2);
                syn = std::tanh (syn * 1.6);
                meldLp.c = sk::lpCoef (sk::clampd (targetFreq * 2.5, 60.0, 320.0), sr);
                syn = meldLp.process (syn);

                const double mEnv = envMeld.process (lvl);
                meldSignal = syn * (meldingAmt * 0.01) * (0.3 + 0.7 * mEnv) * 0.85;
            }

            // 4. Pacify Velvet Softening & Moss Damping
            double pacifiedSound = sovereignSound;
            if (pacifyAmt > 0.5)
            {
                const double pK = pacifyAmt * 0.01;
                const double absS = std::abs (pacifiedSound);
                const double threshold = 0.15;
                if (absS > threshold)
                {
                    const double diff = absS - threshold;
                    const double softened = threshold + std::tanh (diff * 2.0) * 0.5;
                    pacifiedSound = (pacifiedSound > 0.0 ? softened : -softened);
                }
                pacifiedSound = sovereignSound * (1.0 - pK) + pacifiedSound * pK;

                mossLp.c = sk::lpCoef (mossCutoffHz, sr);
                pacifiedSound = mossLp.process (pacifiedSound);
            }

            // 5. Hallucination Phantasm & Pitch Flutter
            double halluL = pacifiedSound;
            double halluR = pacifiedSound;
            if (hallucinateAmt > 0.5)
            {
                phantasmPh += phantasmRateHz / sr;
                if (phantasmPh >= 1.0) phantasmPh -= 1.0;

                const double centsSpread = (hallucinateAmt * 0.01) * 35.0;
                const double driftL = std::sin (sk::twoPi * phantasmPh) * centsSpread;
                const double driftR = std::cos (sk::twoPi * phantasmPh) * centsSpread;

                halluShifter[0].setCents (driftL);
                halluShifter[1].setCents (driftR);

                halluRing[0].push (pacifiedSound);
                halluRing[1].push (pacifiedSound);

                const double hL = halluShifter[0].process (halluRing[0], 0.0);
                const double hR = halluShifter[1].process (halluRing[1], 0.0);

                const double hMix = (hallucinateAmt * 0.01) * 0.75;
                halluL = pacifiedSound * (1.0 - hMix) + hL * hMix;
                halluR = pacifiedSound * (1.0 - hMix) + hR * hMix;
            }

            // 6. Animating Spore Sprouts
            double sproutSignal = 0.0;
            if (resurrectAmt > 0.5 && sproutActive)
            {
                const double spGrain = sproutRing.read ((double) sproutReadPos);
                const double grainEnv = std::sin (sk::pi * (double) sproutTimer / (double) sproutLen);
                sproutSignal = spGrain * grainEnv * (resurrectAmt * 0.01) * 0.9;

                sproutReadPos++;
                if (++sproutTimer >= sproutLen)
                {
                    sproutActive = false;
                    sproutTimer = 0;
                }
            }

            // 7. Rapport Mycelial Network (8-Node Lattice Delay + Fairy Ring Vortex Orbit)
            spatial.begin (bus);
            double hyphaeSum = 0.0;
            const int activeNodes = std::max (3, std::min (kNumNodes, (int) std::round (numNodesParam)));
            const double rapportGain = (rapportAmt * 0.01) * 0.65;
            const double bleed = crossBleedAmt * 0.01;

            if (rapportGain > 0.005)
            {
                for (int i = 0; i < activeNodes; ++i)
                {
                    const double nodeDelaySamples = std::max (16.0, hyphaeDelayMs * 0.001 * sr * nodePrimeBase[(size_t) i] / 0.035);
                    double nodeOut = nodeRing[(size_t) i].read (nodeDelaySamples);

                    nodeOut = nodeLp[(size_t) i].process (nodeOut);
                    nodeOut = nodeHp[(size_t) i].process (nodeOut);

                    const int nextNode = (i + 1) % activeNodes;
                    const double inputToNode = (i % 2 == 0 ? halluL : halluR) * 0.6 + (sproutSignal * 0.4);
                    const double feedFromNeighbor = nodeOut * bleed * 0.45;

                    nodeRing[(size_t) nextNode].push (sk::clampd (inputToNode + feedFromNeighbor, -3.0, 3.0));

                    const double sendGain = nodeOut * rapportGain;
                    bus.add (sendGain, nodePan[(size_t) i]);
                    hyphaeSum += sendGain;

                    nodeActivityNow[(size_t) i] = std::max (nodeActivityNow[(size_t) i] * 0.9992f, (float) std::abs (sendGain));
                }
            }

            // 8. Rot & Decomposition + Zuggtmoy's Taint
            double wetL = halluL + hyphaeSum * 0.5 + meldSignal;
            double wetR = halluR + hyphaeSum * 0.5 + meldSignal;

            // Organic rot saturation
            if (rotAmt > 0.5)
            {
                rotFlutterPh += 4.8 / sr;
                if (rotFlutterPh >= 1.0) rotFlutterPh -= 1.0;
                const double flutter = 1.0 + 0.08 * (rotAmt * 0.01) * sk::sin01 (rotFlutterPh);

                const double rK = rotAmt * 0.01;
                const double drive = 1.0 + 3.8 * rK * flutter;

                auto rotCurve = [] (double v, double drv) {
                    const double x = (v + 0.06) * drv;
                    return std::tanh (x) - 0.05;
                };

                wetL = wetL * (1.0 - rK * 0.7) + rotCurve (wetL, drive) * (rK * 0.7);
                wetR = wetR * (1.0 - rK * 0.7) + rotCurve (wetR, drive) * (rK * 0.7);

                rotLp.c = sk::lpCoef (sk::clampd (16000.0 - 12000.0 * rK, 2000.0, 16000.0), sr);
                wetL = rotLp.process (wetL);
                wetR = rotLp.process (wetR);
            }

            // Zuggtmoy's Taint: Demonic wavefolding, chaotic ring modulation & micro-stumbles
            if (taintAmt > 0.5)
            {
                const double tK = taintAmt * 0.01;
                taintPh += (42.0 + 130.0 * tK) / sr;
                if (taintPh >= 1.0) taintPh -= 1.0;

                // Asymmetrical demonic fold
                auto demonicFold = [tK] (double v) {
                    const double folded = std::sin (v * (1.0 + 5.5 * tK));
                    return v * (1.0 - 0.7 * tK) + folded * (0.7 * tK);
                };

                wetL = demonicFold (wetL);
                wetR = demonicFold (wetR);

                // Chaotic sub-octave ring modulation
                const double ringMod = (0.5 + 0.5 * sk::sin01 (taintPh));
                wetL = wetL * (1.0 - 0.35 * tK) + (wetL * ringMod) * (0.45 * tK);
                wetR = wetR * (1.0 - 0.35 * tK) + (wetR * ringMod) * (0.45 * tK);

                taintLp.c = sk::lpCoef (sk::clampd (14000.0 - 8000.0 * tK, 1500.0, 14000.0), sr);
                wetL = taintLp.process (wetL);
                wetR = taintLp.process (wetR);
            }

            // 9. Bioluminescence (Shimmer Tail)
            if (bloomAmt > 0.5)
            {
                const double shimIn = (wetL + wetR) * 0.5 * (bloomAmt * 0.01) * 0.7;
                shimmerRing.push (shimIn + shimmerFb * 0.55);

                double shimShifted = shimmerShifter.process (shimmerRing, 0.02 * sr);
                shimShifted = shimmerHp.process (shimShifted);
                shimShifted = shimmerLp.process (shimShifted);
                shimmerFb = shimShifted;

                bus.add (shimShifted * 0.4, sideL);
                bus.add (shimShifted * 0.4, sideR);
            }

            // Spatial Bus
            bus.add (wetL, sideL);
            bus.add (wetR, sideR);
            bus.add (meldSignal * 1.2, center);

            // Reverb room
            double revMulti[8], rL, rR;
            reverb.processMulti ((wetL + wetR) * 0.2 + hyphaeSum * 0.3, revMulti, rL, rR);
            spatial.reverb (bus, revMulti, rL * 0.5, rR * 0.5);

            // Render to output
            spatial.render (bus, out);
            const int numOuts = spatial.outputs();

            // Dry / Wet Mix and Output Gain
            const double dryL = dryRingL.read (0);
            const double dryR = dryRingR.read (0);
            const double wetGain = outGain * mixAmt;
            const double dryGain = outGain * (1.0 - mixAmt);

            for (int i = 0; i < numOuts; ++i)
                out[i] *= wetGain;

            out[0] += dryL * dryGain;
            out[1] += dryR * dryGain;

            // Peak limiter
            limiter.process (out, numOuts);

            outLvl = std::max (outLvl * 0.9996, std::abs (out[0]) + std::abs (out[1]));
        }

        void fillView (View& vw) const
        {
            vw.level = (float) std::min (1.0, outLvl * 1.8);
            vw.sporeCount = (float) (sporesAmt * 0.01f);
            vw.sporeEject = (float) sporeBurst;
            vw.capPulse = capPulseNow;
            vw.hyphaeActivity = nodeActivityNow;
            vw.nodeLevels = nodeActivityNow;
            vw.meldingEnergy = (float) (meldingAmt * 0.01f);
            vw.bloomGlow = (float) (bloomAmt * 0.01f);
            vw.rotAmount = (float) (rotAmt * 0.01f);
            vw.sporeType = (int) std::round (params[pSporeType]);
            vw.f0 = (float) currentF0;
            vw.capPitch = (float) capPitchSt;
            vw.rapportLevel = (float) (rapportAmt * 0.01f);
            vw.pacifyLevel = (float) (pacifyAmt * 0.01f);
            vw.hallucinateLevel = (float) (hallucinateAmt * 0.01f);
            vw.resurrectLevel = (float) (resurrectAmt * 0.01f);
            // 1.1 features
            vw.circleDance = (float) circleDancePulse;
            vw.beatPhase = curBeatPhase;
            vw.taint = (float) (taintAmt * 0.01f);
            vw.vortexAngle = (float) vortexAngleNow;
            vw.vortexAmount = (float) (vortexAmt * 0.01f);
        }

    private:
        static constexpr int kCtl = 64;

        void triggerSprout (double sample)
        {
            sproutRing.push (sample);
            if (! sproutActive && resurrectAmt > 5.0)
            {
                sproutActive = true;
                sproutTimer = 0;
                const int syncChoice = (int) std::round (params[pResurrectSync]);
                double factor = 0.25;
                if (syncChoice == 0) factor = 0.125;
                else if (syncChoice == 1) factor = 0.25;
                else if (syncChoice == 2) factor = 0.375;
                else if (syncChoice == 3) factor = 0.5;

                sproutLen = std::max (64, (int) (factor * sr));
                sproutReadPos = (int) (0.05 * sr);
            }
        }

        void trackPitch (double s)
        {
            pitchHistory[pitchHistPos] = s;
            pitchHistPos = (pitchHistPos + 1) % kPitchBuf;

            if (++pitchHop >= 128)
            {
                pitchHop = 0;
                int crossings = 0;
                bool prevSign = (pitchHistory[0] > 0.0);
                for (int i = 1; i < kPitchBuf; ++i)
                {
                    const bool curSign = (pitchHistory[i] > 0.0);
                    if (curSign != prevSign)
                    {
                        crossings++;
                        prevSign = curSign;
                    }
                }
                const double estFreq = (crossings * 0.5 * sr) / (double) kPitchBuf;
                if (estFreq >= 35.0 && estFreq <= 650.0)
                    currentF0 += (estFreq - currentF0) * 0.25;
            }
        }

        void pitchTrackerReset()
        {
            std::fill (pitchHistory.begin(), pitchHistory.end(), 0.0);
            pitchHistPos = 0;
            pitchHop = 0;
            currentF0 = 65.0;
        }

        void control (double lvl)
        {
            (void) lvl;
            sporesAmt       = params[pSpores];
            meldingAmt      = params[pMelding];
            rotAmt          = params[pRot];
            bloomAmt        = params[pBloom];

            capPitchSt      = params[pCapSize];
            colonySpread    = params[pColonySpread];

            rapportAmt      = params[pRapport];
            numNodesParam   = params[pNetworkNodes];
            hyphaeDelayMs   = params[pHyphaeDelay];
            crossBleedAmt   = params[pCrossBleed];
            vortexAmt       = params[pVortex];
            vortexRateHz    = params[pVortexRate];

            pacifyAmt       = params[pPacify];
            mossCutoffHz    = params[pMossCutoff];
            slothAmt        = params[pSloth];

            hallucinateAmt  = params[pHallucinate];
            phantasmRateHz  = params[pPhantasmRate];
            taintAmt        = params[pTaint];
            resurrectAmt    = params[pResurrect];

            widthAmt        = params[pWidth] * 0.01;
            mixAmt          = params[pMix] * 0.01;
            outGain         = sk::dbToLin (params[pOutput]);
            limiter.setCeiling (sk::dbToLin (params[pCeiling]));

            // Spatial positioning with Fairy Ring Vortex orbital rotation
            const int activeNodes = std::max (3, std::min (kNumNodes, (int) std::round (numNodesParam)));
            const double orbitOffset = vortexAngleNow * (vortexAmt * 0.01);

            for (int i = 0; i < activeNodes; ++i)
            {
                const double baseAngle = ((double) i / (double) activeNodes) * sk::twoPi - sk::pi;
                const double rotAngle = sk::wrapPi (baseAngle + orbitOffset);
                const double panVal = std::sin (rotAngle) * widthAmt;
                spatial.placePan (nodePan[(size_t) i], rotAngle, 0.1, panVal);

                nodeLp[(size_t) i].c = sk::lpCoef (sk::clampd (8000.0 - 4500.0 * (rotAmt * 0.01), 1200.0, 12000.0), sr);
                nodeHp[(size_t) i].c = hpCoef (35.0, sr);
            }

            spatial.placePan (center, 0.0, 0.0, 0.0);
            spatial.placePan (sideL, -sk::pi * 0.4 * widthAmt, 0.05, -0.9 * widthAmt);
            spatial.placePan (sideR,  sk::pi * 0.4 * widthAmt, 0.05,  0.9 * widthAmt);

            shimmerLp.c = sk::lpCoef (sk::clampd (9000.0 + 3000.0 * (bloomAmt * 0.01), 4000.0, 14000.0), sr);
            shimmerHp.c = hpCoef (400.0, sr);

            dirty = false;
        }

        // State variables
        double sr = 48000.0;
        int ctl = 0;
        bool dirty = true;

        std::array<float, myc::kNumParams> params {};

        // Transport & Host Beat
        double bpm = 120.0;
        double ppq = 0.0;
        double manualPpq = 0.0;
        bool playing = false;
        double prevBeatPhase = 0.0;
        float curBeatPhase = 0.0f;
        double circleDancePulse = 0.0;
        double timeNow = 0.0;

        // Buffers
        sk::Ring inRing, dryRingL, dryRingR, sproutRing, shimmerRing;
        std::array<sk::Ring, kNumNodes> nodeRing;
        std::array<double, kNumNodes> nodePrimeBase {};
        std::array<sk::Lp1, kNumNodes> nodeLp;
        std::array<Hp1, kNumNodes> nodeHp;
        std::array<sk::Pan, kNumNodes> nodePan;
        std::array<float, kNumNodes> nodeActivityNow {};

        // Shimmer
        sk::Shifter shimmerShifter;
        sk::Lp1 shimmerLp;
        Hp1 shimmerHp;
        double shimmerFb = 0.0;

        // Hallucination
        std::array<sk::Shifter, 2> halluShifter;
        std::array<sk::Ring, 2> halluRing;

        // Envelopes & filters
        sk::Env envIn, envTransient, envCap, envMeld;
        sk::Biquad capBp;
        sk::Lp1 rotLp, meldLp, taintLp, mossLp;

        // Sprout
        bool sproutActive = false;
        int sproutTimer = 0;
        int sproutLen = 9600;
        int sproutReadPos = 0;

        // Pitch tracking
        static constexpr int kPitchBuf = 512;
        std::array<double, kPitchBuf> pitchHistory {};
        int pitchHistPos = 0;
        int pitchHop = 0;
        double currentF0 = 65.0;

        // Modulations & phases
        double meldPh = 0.0;
        double phantasmPh = 0.0;
        double rotFlutterPh = 0.0;
        double taintPh = 0.0;
        double vortexAngleNow = 0.0;
        double prevTrLvl = 0.0;
        double sporeBurst = 0.0;
        float capPulseNow = 0.0f;
        double outLvl = 0.0;

        // Parameter cache
        double sporesAmt = 45.0, meldingAmt = 35.0, rotAmt = 20.0, bloomAmt = 40.0;
        double capPitchSt = 0.0, colonySpread = 65.0;
        double rapportAmt = 50.0, numNodesParam = 6.0, hyphaeDelayMs = 28.0, crossBleedAmt = 40.0;
        double vortexAmt = 0.0, vortexRateHz = 0.35;
        double pacifyAmt = 30.0, mossCutoffHz = 7200.0, slothAmt = 25.0;
        double hallucinateAmt = 20.0, phantasmRateHz = 0.8, taintAmt = 0.0, resurrectAmt = 0.0;
        double widthAmt = 0.75, mixAmt = 1.0, outGain = 1.0;

        sk::Pan center, sideL, sideR;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Fdn8 reverb;
        sk::Limiter limiter;
        sk::Rng rng;
    };
}
