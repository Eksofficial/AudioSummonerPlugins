#pragma once

// Cataclysm 3.0: the plugin's engine is one of two. Heavy (CataclysmHeavy.h) is the dial; the 2.x engine (CataclysmClassicDsp.h) plays the
// sessions and presets made with 2.x exactly as they were. Only the one in use runs, except for the 30 ms fade when the switch is thrown; both
// have the same latency (12 ms), so the switch never moves the sound in time.

#include "CataclysmParams.h"
#include "CataclysmHeavy.h"
#include "CataclysmClassicDsp.h"
#include "SkPairMulti.h"

namespace cat
{
    class Dsp
    {
    public:
        using Old = sk::PairMulti<cat2::Dsp>;            // one engine per channel pair, as in 2.x
        static constexpr bool kMonoAsStereo = true;      // (SkProcessor.h) a mono track arrives as a pair and is written on both sides

        struct View { Heavy::View now; bool classic = false; };

        void prepare (double sampleRate)
        {
            heavy.prepare (sampleRate); old.prepare (sampleRate);
            fadeStep = 1.0 / std::max (1.0, 0.030 * sampleRate);
            pad = std::max (0, old.getLatencySamples() - heavy.latency());      // the dial's engine is 4 ms quicker and waits for that
            line.assign ((size_t) (8 * (pad + 1)), 0.0); at = 0;
            started = false; mix = 0.0;
        }
        void reset() { heavy.reset(); old.reset(); std::fill (line.begin(), line.end(), 0.0); at = 0; mix = classic ? 1.0 : 0.0; }
        void regenerate (unsigned int seed) { old.regenerate (seed); }
        void setOutput (sk::OutMode m, double lfe) { old.setOutput (m, lfe); }
        void command (int) {}
        int getLatencySamples() const { return heavy.latency() + pad; }

        void setParams (const float* v)
        {
            const bool want = v[pClassic] > 0.5f;
            if (want || classic || mix > 0.0)
            {
                float o[cat2::kNumParams];
                for (int i = 0; i < cat2::kNumParams; ++i) o[i] = v[i];
                o[cat2::pAmount] = classicAmount (v[pHeavier]);
                old.setParams (o);
            }
            heavy.set ((double) v[pHeavier] * 0.01, (double) v[pOutput], (double) v[pCeiling], v[pListen] > 0.5f);
            if (! started) { started = true; classic = want; mix = want ? 1.0 : 0.0; }
            else if (want != classic)
            {
                classic = want;
                if (want && mix <= 0.0) old.reset();              // the one that comes in starts from silence, under the fade
                if (! want && mix >= 1.0) heavy.reset(), heavy.set ((double) v[pHeavier] * 0.01, (double) v[pOutput], (double) v[pCeiling], v[pListen] > 0.5f);
            }
        }

        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : 2);
            double a[8] = {}, b[8] = {};
            const double goal = classic ? 1.0 : 0.0;
            if (mix < goal) mix = std::min (goal, mix + fadeStep); else if (mix > goal) mix = std::max (goal, mix - fadeStep);
            if (mix < 1.0)
            {
                double pair[2] = { in[0], numIn >= 2 ? in[1] : in[0] };
                heavy.process (n == 2 ? pair : in, n, a);
            }
            if (mix > 0.0) old.processMulti (in, numIn, b);
            if (pad > 0)
            {
                const int rd = at >= pad ? 0 : at + 1;
                for (int c = 0; c < 8; ++c) { line[(size_t) (8 * at + c)] = a[c]; a[c] = line[(size_t) (8 * rd + c)]; }
                at = rd;
            }
            if (mix <= 0.0)      for (int c = 0; c < 8; ++c) out[c] = c < n ? a[c] : 0.0;
            else if (mix >= 1.0) for (int c = 0; c < 8; ++c) out[c] = b[c];
            else                 for (int c = 0; c < 8; ++c) out[c] = a[c] * (1.0 - mix) + b[c] * mix;
        }
        void process (double l, double r, double* out) { const double in[2] = { l, r }; processMulti (in, 2, out); }

        void fillView (View& v) const { heavy.fillView (v.now); v.classic = classic; }

        Heavy& engine() { return heavy; }                // for tests

    private:
        Heavy heavy;
        Old old;
        std::vector<double> line;
        int pad = 0, at = 0;
        double mix = 0.0, fadeStep = 0.001;
        bool classic = false, started = false;
    };
}
