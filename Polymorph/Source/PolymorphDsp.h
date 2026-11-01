#pragma once

// Polymorph DSP: a magical zoo where your track gets turned into animals.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "PolymorphParams.h"
#include <array>
#include <cmath>

namespace poly
{
    class Dsp
    {
    public:
        static constexpr int kMaxAnimals = 30;

        struct Animal
        {
            int species = 0;
            sk::Biquad f1, f2;
            sk::Shifter sh;
            sk::Resonator res;
            double lfo = 0, lfoInc = 0;
            double mod = 1.0;
            double drift = 0;
            sk::Lp1 lp;
            sk::Env env;

            void randomize (sk::Rng& rng, double sr, float mutate)
            {
                species = rng.below (6);
                const double m = mutate * 0.01;
                lfo = rng.uni();
                lfoInc = (6.0 + 1.0 * rng.bip() * m) * (sk::twoPi / sr);
                mod = 1.0 + rng.bip() * m * 0.3;
                drift = rng.uni();
                
                f1.reset(); f2.reset(); sh.phi = rng.uni(); res.reset(); lp.s = 0; env.v = 0;
                env.set (sr, 0.01, 0.2);
            }
        };

        struct View
        {
            int menagerie = 12;
            std::array<int, kMaxAnimals> species {};
            std::array<float, kMaxAnimals> activity {}; // 0..1 for visual bobbing
            int backfires = 0, zaps = 0;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            ring[0].init ((int) (0.2 * sr));
            ring[1].init ((int) (0.2 * sr));
            limiter.prepare (sr);
            spatial.prepare (sr);
            spatial.place (panL, -0.4, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.4, 0.0, 0.0, 1.0);
            
            for (auto& a : flock) a.randomize (rng, sr, 45.0f);
            reset();
        }

        void reset()
        {
            ring[0].clear(); ring[1].clear();
            limiter.reset();
            for (auto& a : flock) { a.f1.reset(); a.f2.reset(); a.res.reset(); a.lp.s = 0; }
        }

        void setOutput (sk::OutMode mode, double lfe)
        {
            spatial.setLfe (lfe);
            if (mode != spatial.mode()) spatial.setMode (mode);
        }

        void regenerate (uint32_t seed) { rng.seed (seed); for (auto& a : flock) a.randomize (rng, sr, 45.0f); }

        void command (int cmd)
        {
            if (cmd == cmdBackfire)
            {
                backfireHits++;
                for (int i = 0; i < kMaxAnimals; ++i) flock[i].randomize (rng, sr, mutate * 100.0f + 20.0f);
            }
        }

        void event (int ev, float a = 0.0f, float b = 0.0f, float c = 0.0f)
        {
            (void) b; (void) c;
            if (ev == evZap)
            {
                zapCount++;
                int idx = (int) a;
                if (idx >= 0 && idx < kMaxAnimals) flock[idx].randomize (rng, sr, mutate * 100.0f);
            }
        }

        void setParams (const float* p)
        {
            menagerie = (int) std::lround (p[pMenagerie]);
            targetVocalize = p[pVocalize] * 0.01f;
            targetMutate = p[pMutate] * 0.01f;
            targetDry = p[pDry] * 0.01f;
            squeak = p[pSqueakMode] > 0.5f;
            targetOutGain = sk::dbToLin (p[pOutput]);
            limiter.setCeiling (sk::dbToLin (p[pCeiling]));
        }

        void process (double inL, double inR, double* out8)
        {
            vocalize += (targetVocalize - vocalize) * 0.02;
            mutate += (targetMutate - mutate) * 0.02;
            dry += (targetDry - dry) * 0.02;
            outGain += (targetOutGain - outGain) * 0.02;

            ring[0].push (inL); ring[1].push (inR);
            const double in = 0.5 * (inL + inR);
            
            double accL = 0, accR = 0;
            const int count = std::min (menagerie, kMaxAnimals);
            const double m = mutate;
            const double v = vocalize;
            
            for (int i = 0; i < count; ++i)
            {
                auto& a = flock[i];
                double xL = inL, xR = inR;
                const double e = a.env.process (in);

                switch (a.species)
                {
                    case 0: // Sheep: Bleating Tremolo + BP
                    {
                        a.lfo += a.lfoInc; if (a.lfo > sk::twoPi) a.lfo -= sk::twoPi;
                        double trem = 1.0 - 0.7 * (0.5 + 0.5 * std::sin (a.lfo));
                        xL *= trem; xR *= trem;
                        a.f1.bandpass (sr, 800.0 * a.mod, 1.0);
                        xL = a.f1.process (xL); xR = a.f1.process (xR);
                        break;
                    }
                    case 1: // Frog: Deep LP + Sub Thump
                    {
                        double f = 250.0 * a.mod * (0.5 + 0.5 * e);
                        a.f1.lowpass (sr, f, 2.0); a.f2.lowpass (sr, f, 2.0);
                        xL = a.f2.process (a.f1.process (xL));
                        xR = a.f2.process (a.f1.process (xR));
                        a.res.set (sr, 60.0 * a.mod, 0.1, 2.0);
                        double thump = a.res.process (in * 0.5);
                        xL += thump; xR += thump;
                        break;
                    }
                    case 2: // Chicken: Grain Stutter
                    {
                        a.sh.setWindow (sr * 0.02 * a.mod);
                        a.sh.setCents (800.0 + 400.0 * m * a.lfo);
                        xL = a.sh.process (ring[0], 0.01 * sr);
                        xR = a.sh.process (ring[1], 0.01 * sr);
                        break;
                    }
                    case 3: // Snail: Sludge Slop
                    {
                        a.sh.setWindow (sr * 0.12 * a.mod);
                        a.sh.setCents (-1800.0 + 300.0 * m);
                        xL = a.sh.process (ring[0], 0.05 * sr);
                        xR = a.sh.process (ring[1], 0.05 * sr);
                        a.lp.c = sk::lpCoef (800.0 * a.mod, sr);
                        xL = a.lp.process (xL); xR = a.lp.process (xR);
                        break;
                    }
                    case 4: // Pig: Saturation + Snort Filter
                    {
                        xL = sk::sat (xL * 3.0); xR = sk::sat (xR * 3.0);
                        double f = 1200.0 * a.mod * (0.3 + 0.7 * e);
                        a.f1.peaking (sr, f, 2.0, 12.0);
                        xL = a.f1.process (xL); xR = a.f1.process (xR);
                        break;
                    }
                    case 5: // Baby Drake: Crystalline Shimmer
                    {
                        a.sh.setWindow (sr * 0.05);
                        a.sh.setCents (1200.0 * a.mod);
                        xL = a.sh.process (ring[0], 0.02 * sr);
                        xR = a.sh.process (ring[1], 0.02 * sr);
                        a.res.set (sr, 6000.0 * a.mod, 0.05, 0.5);
                        double sizzle = a.res.process (in * 0.2);
                        xL += sizzle; xR += sizzle;
                        break;
                    }
                }

                if (squeak) {
                    a.f2.highpass (sr, 2000.0, 0.7);
                    xL = sk::sat (a.f2.process (xL) * 2.0);
                    xR = sk::sat (a.f2.process (xR) * 2.0);
                }

                accL += xL; accR += xR;
            }

            double wetL = accL / std::sqrt ((double)count);
            double wetR = accR / std::sqrt ((double)count);

            double mixL = inL * dry + wetL * v;
            double mixR = inR * dry + wetR * v;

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
            v.menagerie = menagerie;
            v.backfires = backfireHits;
            v.zaps = zapCount;
            for (int i = 0; i < kMaxAnimals; ++i) {
                v.species[i] = flock[i].species;
                v.activity[i] = (float) flock[i].env.v;
            }
        }

    private:
        double sr = 44100.0;
        int menagerie = 12;
        float vocalize = 0.65f, mutate = 0.45f, dry = 1.0f;
        float targetVocalize = 0.65f, targetMutate = 0.45f, targetDry = 1.0f;
        bool squeak = false;
        double outGain = 1.0, targetOutGain = 1.0;
        int backfireHits = 0, zapCount = 0;

        sk::Rng rng;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panL, panR;
        sk::Ring ring[2];
        std::array<Animal, kMaxAnimals> flock;
    };
}
