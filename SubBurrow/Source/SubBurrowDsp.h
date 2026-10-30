#pragma once

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SubBurrowParams.h"
#include <array>
#include <cmath>

namespace sbr
{
    class Dsp
    {
    public:
        struct View
        {
            float subLvl = 0, dirtLevel = 0, barkTriggered = 0;
            int depth = 0;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            rumbleLp[0].c = rumbleLp[1].c = sk::lpCoef (80.0, sr);
            limiter.prepare (sr);
            spatial.prepare (sr);
            spatial.place (panL, -0.4, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.4, 0.0, 0.0, 1.0);
            
            // Chest resonators: two low formants for the "bark"
            chest[0].set (sr, 140.0, 0.05, 1.0);
            chest[1].set (sr, 320.0, 0.04, 1.0);
            
            env.set (sr, 0.01, 0.2);
            reset();
        }

        void reset()
        {
            limiter.reset();
            for (auto& l : rumbleLp) l.s = 0.0;
            barkEnv = 0.0;
        }

        void setOutput (sk::OutMode mode, double lfe)
        {
            spatial.setLfe (lfe);
            if (mode != spatial.mode()) spatial.setMode (mode);
        }

        void regenerate (uint32_t seed) { rng.seed (seed); }

        void command (int cmd)
        {
            if (cmd == cmdBark) barkEnv = 1.0;
        }

        void event (int, float, float, float) {}

        void setParams (const float* p)
        {
            targetSubGain = sk::dbToLin (p[pSub]);
            targetRumbleFreq = p[pRumbleFreq];
            targetDirtMix = p[pDirt] * 0.01f;
            targetDensity = p[pDirtDensity] * 0.01f;
            targetGrit = p[pGrit] * 0.01f;
            formantShift = std::pow (2.0, p[pFormant] / 12.0);
            sens = p[pBarkSens] * 0.01f;
            targetDry = p[pDry] * 0.01f;
            targetOutGain = sk::dbToLin (p[pOutput]);
            limiter.setCeiling (sk::dbToLin (p[pCeiling]));
        }

        void process (double inL, double inR, double* out8)
        {
            subGain += (targetSubGain - subGain) * 0.02;
            rumbleFreq += (targetRumbleFreq - rumbleFreq) * 0.02;
            dirtMix += (targetDirtMix - dirtMix) * 0.02;
            density += (targetDensity - density) * 0.02;
            grit += (targetGrit - grit) * 0.02;
            dry += (targetDry - dry) * 0.02;
            outGain += (targetOutGain - outGain) * 0.02;

            rumbleLp[0].c = rumbleLp[1].c = sk::lpCoef (rumbleFreq, sr);
            const double in = 0.5 * (inL + inR);
            const double e = env.process (in);
            
            // Trigger bark from transients if loud enough
            if (e > 0.1 * (2.0 - sens) && !triggered) { barkEnv = 1.0; triggered = true; }
            if (e < 0.05) triggered = false;

            // 1. Sub Rumble Path
            double subL = rumbleLp[0].process (inL) * subGain;
            double subR = rumbleLp[1].process (inR) * subGain;

            // 2. Dirt Scratch (Pink noise modulated by envelope)
            double n = pink.process (rng.bip());
            double dirt = n * (0.2 + 0.8 * e) * dirtMix * (0.5 + 0.5 * density);

            // 3. Chest Bark (Resonators)
            double b = 0.0;
            if (barkEnv > 0.001)
            {
                double exc = rng.bip() * barkEnv * 0.2;
                b = (chest[0].process (exc) + chest[1].process (exc) * 0.6) * 2.0;
                barkEnv *= 0.9995; // fast decay
            }
            
            // 4. Combine and Grit (Wavefolding/Saturation)
            double wetL = inL + subL + dirt + b;
            double wetR = inR + subR + dirt + b;
            
            // Grittiness applies soft clipping and folding
            auto applyGrit = [this](double x) {
                double g = 1.0 + grit * 4.0;
                return std::tanh(x * g) * (1.0 - grit * 0.3) + sk::sat(x * g * 2.0) * grit * 0.3;
            };
            
            wetL = applyGrit(wetL);
            wetR = applyGrit(wetR);

            double mixL = inL * dry + wetL * (1.0 - dry);
            double mixR = inR * dry + wetR * (1.0 - dry);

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
            v.subLvl = (float) subGain;
            v.dirtLevel = (float) dirtMix;
            v.barkTriggered = (float) barkEnv;
            v.depth = 1;
        }

    private:
        double sr = 44100.0;
        double subGain = 1.0, dirtMix = 0.3, density = 0.5, grit = 0.2, dry = 0.0, outGain = 1.0, rumbleFreq = 80.0;
        double targetSubGain = 1.0, targetDirtMix = 0.3, targetDensity = 0.5, targetGrit = 0.2, targetDry = 0.0, targetOutGain = 1.0, targetRumbleFreq = 80.0;
        double formantShift = 1.0, sens = 0.5, barkEnv = 0.0;
        bool triggered = false;

        sk::Rng rng;
        sk::Lp1 rumbleLp[2];
        sk::Pink pink;
        sk::Env env;
        sk::Resonator chest[2];
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panL, panR;
    };
}
