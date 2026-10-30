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
        struct View
        {
            float level = 0, vocalize = 65;
            int menagerie = 12, backfires = 0, zaps = 0;
            std::array<int, 6> counts {}; // sheep, frog, chicken, snail, pig, drake
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            reverb.prepare (sr, 1.2, 5432u);
            reverb.setDiffusion (0.6);
            limiter.prepare (sr);
            spatial.prepare (sr);
            spatial.place (panL, -0.52, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.52, 0.0, 0.0, 1.0);
            reset();
        }

        void reset()
        {
            reverb.reset();
            limiter.reset();
            tremPhase = 0.0;
            for (auto& f : formants) f.reset();
        }

        void setOutput (sk::OutMode mode, double lfe)
        {
            spatial.setLfe (lfe);
            if (mode != spatial.mode()) spatial.setMode (mode);
        }

        void regenerate (uint32_t seed)
        {
            rng.seed (seed);
        }

        void command (int cmd)
        {
            if (cmd == cmdBackfire)
            {
                backfireHits++;
            }
        }

        void event (int ev, float a = 0.0f, float b = 0.0f, float c = 0.0f)
        {
            juce::ignoreUnused (a, b, c);
            if (ev == evZap)
            {
                zapCount++;
            }
        }

        void setParams (const float* p)
        {
            menagerie = (int) p[pMenagerie];
            vocalize = p[pVocalize] * 0.01f;
            mutate = p[pMutate] * 0.01f;
            dry = p[pDry] * 0.01f;
            outGain = sk::dbToLin (p[pOutput]);
            limiter.setCeiling (sk::dbToLin (p[pCeiling]));

            if (p[pBackfire] > 0.5f && !lastBackfire)
                command (cmdBackfire);
            lastBackfire = p[pBackfire] > 0.5f;
        }

        void process (double inL, double inR, double* out8)
        {
            double wetL = inL, wetR = inR;

            // Bleat Tremolo (Sheep)
            tremPhase += 6.5 * (sk::twoPi / sr);
            if (tremPhase > sk::twoPi) tremPhase -= sk::twoPi;
            double trem = 1.0 - 0.35 * vocalize * (0.5 + 0.5 * std::sin (tremPhase));
            wetL *= trem;
            wetR *= trem;

            // Formants (Frog & Pig)
            formants[0].lowpass (sr, 300.0 + 1200.0 * (1.0 - vocalize * 0.5));
            wetL = formants[0].process (wetL);
            wetR = formants[0].process (wetR);

            // Soft saturation (Pig / Drake)
            wetL = sk::sat (wetL * (1.0 + vocalize * 1.5));
            wetR = sk::sat (wetR * (1.0 + vocalize * 1.5));

            // Mix dry and wet
            double mixL = inL * dry + wetL * vocalize;
            double mixR = inR * dry + wetR * vocalize;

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
            v.vocalize = vocalize * 100.0f;
            v.backfires = backfireHits;
            v.zaps = zapCount;
        }

    private:
        double sr = 44100.0;
        int menagerie = 12;
        float vocalize = 0.65f, mutate = 0.45f, dry = 1.0f;
        double outGain = 1.0;
        bool lastBackfire = false;
        int backfireHits = 0, zapCount = 0;
        double tremPhase = 0.0;

        sk::Rng rng;
        sk::Fdn8 reverb;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panL, panR;
        std::array<sk::Biquad, 2> formants;
    };
}
