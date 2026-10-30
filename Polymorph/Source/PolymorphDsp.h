#pragma once

// Polymorph DSP: a magical zoo where your track gets turned into animals.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "PolymorphParams.h"
#include <array>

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
            reset();
        }

        void reset()
        {
            reverb.reset();
            limiter.reset();
            tremPhase = 0.0;
            for (auto& f : formants) f.reset();
        }

        void setOutput (sk::Spatial::OutMode mode, bool lfe)
        {
            spatial.setOutput (mode, lfe);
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

        void event (int ev, int a = 0, int b = 0, int c = 0)
        {
            juce::ignoreUnused (b, c);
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
            limiter.setCeiling (p[pCeiling]);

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

            spatial.bus.clear();
            spatial.place (0, mixL, -0.4, 0.3);
            spatial.place (1, mixR, 0.4, 0.3);
            spatial.render (out8);

            for (int ch = 0; ch < 8; ++ch)
                out8[ch] *= outGain;
            limiter.process (out8, spatial.numChannels());
        }

        int getLatencySamples() const { return limiter.latencySamples(); }

        void fillView (View& v)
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
        std::array<sk::Biquad, 2> formants;
    };
}
