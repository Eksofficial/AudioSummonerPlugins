#pragma once

#include "SkDsp.h"
#include "SkSpatial.h"
#include "ForgeParams.h"
#include <array>
#include <cmath>

namespace frg
{
    class Dsp
    {
    public:
        struct View
        {
            float level = 0, activity = 0;
            int mode = 0;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            limiter.prepare (sr);
            spatial.prepare (sr);
            
            // Forge components
            ringL.init ((int)(sr * 0.2)); ringR.init ((int)(sr * 0.2));
            
            // Ironclad components
            oilLp[0].c = oilLp[1].c = sk::lpCoef (1000.0, sr);
            clunk[0].set (sr, 120.0, 0.08, 1.0);
            clunk[1].set (sr, 240.0, 0.06, 1.0);
            
            spatial.place (panL, -0.4, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.4, 0.0, 0.0, 1.0);
            
            // Crucible components
            meltSh[0].setWindow (0.12 * sr); meltSh[1].setWindow (0.12 * sr);
            
            env.set (sr, 0.01, 0.4);
            reset();
        }

        void reset()
        {
            limiter.reset();
            for (auto& l : oilLp) l.s = 0.0;
            for (auto& l : myceliumLp) l.s = 0.0;
            clunkEnv = 0.0;
        }

        void setOutput (sk::OutMode mode, double lfe)
        {
            spatial.setLfe (lfe);
            if (mode != spatial.mode()) spatial.setMode (mode);
        }

        void regenerate (uint32_t seed) { rng.seed (seed); }
        void command (int) {}
        void event (int, float, float, float) {}

        void setParams (const float* p)
        {
            mode = (int) p[pMode];
            targetOil = p[pOil] * 0.01f;
            targetHeat = p[pHeat] * 0.01f;
            targetPressure = p[pPressure] * 0.01f;
            targetClunks = p[pClunks] * 0.01f;
            
            targetSpores = p[pSpores] * 0.01f;
            targetGrowth = p[pGrowth] * 0.01f;
            targetDecay = p[pDecay] * 0.01f;
            targetParasite = p[pParasite] * 0.01f;
            
            material = (int) p[pMaterial];
            melt = p[pMelt];
            targetShift = p[pShift] * 0.01f;
            targetCorrode = p[pCorrode] * 0.01f;
            meltSh[0].setCents (melt * 100.0); meltSh[1].setCents (melt * 100.0 + 10.0);
            
            targetMix = p[pMix] * 0.01f;
            targetOutGain = sk::dbToLin (p[pOutput]);
            limiter.setCeiling (sk::dbToLin (p[pCeiling]));
        }

        void process (double inL, double inR, double* out8)
        {
            oil += (targetOil - oil) * 0.02;
            heat += (targetHeat - heat) * 0.02;
            pressure += (targetPressure - pressure) * 0.02;
            clunks += (targetClunks - clunks) * 0.02;
            spores += (targetSpores - spores) * 0.02;
            growth += (targetGrowth - growth) * 0.02;
            decay += (targetDecay - decay) * 0.02;
            parasite += (targetParasite - parasite) * 0.02;
            shift += (targetShift - shift) * 0.02;
            corrode += (targetCorrode - corrode) * 0.02;
            mix += (targetMix - mix) * 0.02;
            outGain += (targetOutGain - outGain) * 0.02;

            oilLp[0].c = oilLp[1].c = sk::lpCoef (20000.0 * std::pow (0.1, oil), sr);
            myceliumLp[0].c = myceliumLp[1].c = sk::lpCoef (20000.0 * std::pow (0.05, decay), sr);
            ringL.push (inL); ringR.push (inR);
            const double in = 0.5 * (inL + inR);
            const double e = env.process (in);
            double wetL = inL, wetR = inR;

            if (mode == 0) // Ironclad
            {
                // Grinding gears (Noise modulated by pressure)
                double gearNoise = rng.bip() * pressure * 0.1 * (0.5 + 0.5 * std::sin (samples * 0.01));
                wetL += gearNoise; wetR += gearNoise;
                
                // Clunks (Transient trigger)
                if (e > 0.15 && !triggered) { clunkEnv = 1.0; triggered = true; }
                if (e < 0.08) triggered = false;
                
                if (clunkEnv > 0.001)
                {
                    double exc = rng.bip() * clunkEnv * clunks * 0.5;
                    double c = clunk[0].process (exc) + clunk[1].process (exc);
                    wetL += c; wetR += c;
                    clunkEnv *= 0.999;
                }
                
                // Heat (Saturation)
                wetL = sk::sat (wetL * (1.0 + heat * 3.0));
                wetR = sk::sat (wetR * (1.0 + heat * 3.0));
                
                // Oil (Filter)
                wetL = oilLp[0].process (wetL);
                wetR = oilLp[1].process (wetR);
            }
            else if (mode == 1) // Mycelium
            {
                // Spores (Shimmer)
                double sl = sporeSh[0].process (ringL, 0.01 * sr) * spores;
                double sr2 = sporeSh[1].process (ringR, 0.01 * sr) * spores;
                wetL += sl; wetR += sr2;
                
                // Parasite (Reactive rustle)
                double rustle = rng.bip() * parasite * 0.2 * e;
                wetL += rustle; wetR += rustle;
                
                // Growth (Expansion/Muffle)
                wetL = myceliumLp[0].process (wetL);
                wetR = myceliumLp[1].process (wetR);
                
                double side = (wetL - wetR) * growth;
                wetL += side; wetR -= side;
            }
            else // Crucible
            {
                // Melt (Pitch Shifting)
                double ml = meltSh[0].process (ringL, 0.02 * sr);
                double mr = meltSh[1].process (ringR, 0.02 * sr);
                wetL = ml * shift + inL * (1.0 - shift);
                wetR = mr * shift + inR * (1.0 - shift);
                
                if (material == 0) // Lead
                {
                    wetL = std::tanh (wetL * 2.0); wetR = std::tanh (wetR * 2.0);
                }
                else if (material == 1) // Mercury
                {
                    double phase = samples * 0.005;
                    wetL *= 0.8 + 0.2 * std::sin (phase);
                    wetR *= 0.8 + 0.2 * std::cos (phase);
                }
                else if (material == 2) // Gold
                {
                    wetL = sk::sat (wetL * 1.5) * 0.8;
                    wetR = sk::sat (wetR * 1.5) * 0.8;
                }
                else // Vitriol
                {
                    // Corrosive crush (placeholder for bitcrush)
                    double q = 1.0 + (1.0 - corrode) * 100.0;
                    wetL = std::floor (wetL * q) / q;
                    wetR = std::floor (wetR * q) / q;
                }
            }

            double mixL = inL + (wetL - inL) * mix;
            double mixR = inR + (wetR - inR) * mix;
            samples++;

            spatial.begin (bus);
            bus.add (mixL, panL);
            bus.add (mixR, panR);
            bus.scaleAll (outGain);
            spatial.render (bus, out8);

            limiter.process (out8, spatial.outputs());
        }

        int getLatencySamples() const { return limiter.latency(); }

        void fillView (View& v) const
        {
            v.mode = mode;
            v.activity = (float) env.v;
        }

    private:
        double sr = 44100.0;
        int mode = 0, material = 0;
        float oil = 0.4f, heat = 0.3f, pressure = 0.5f, clunks = 0.2f;
        float spores = 0.25f, growth = 0.4f, decay = 0.3f, parasite = 0.2f;
        float melt = 0, shift = 0.5f, corrode = 0.1f, mix = 1.0f;
        float targetOil = 0.4f, targetHeat = 0.3f, targetPressure = 0.5f, targetClunks = 0.2f;
        float targetSpores = 0.25f, targetGrowth = 0.4f, targetDecay = 0.3f, targetParasite = 0.2f;
        float targetShift = 0.5f, targetCorrode = 0.1f, targetMix = 1.0f;
        double outGain = 1.0, targetOutGain = 1.0, clunkEnv = 0.0;
        bool triggered = false;
        long long samples = 0;

        sk::Rng rng;
        sk::Env env;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Ring ringL, ringR;
        
        // Path objects
        sk::Pan panL, panR;
        
        // Path objects
        sk::Lp1 oilLp[2];
        sk::Resonator clunk[2];
        sk::Shifter sporeSh[2];
        sk::Lp1 myceliumLp[2];
        sk::Shifter meltSh[2];
    };
}
