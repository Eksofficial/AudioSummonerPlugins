#pragma once

// Sanctum 0.2: the chain. Input -> I Veil -> II Litany -> (III Hush) -> IV Binding -> (V Brand) -> VI Undertow
// -> (VII Apse, the Side Chapel) -> (VIII Measure) -> Output, then MATCH and DELTA. The modules in brackets are not
// built yet and pass the sound through (docs/SANCTUM.md, "Build order"); the Side Chapel adds nothing until Apse exists.
// No look-ahead anywhere yet: latency 0.

#include <cmath>
#include <algorithm>
#include "SkSpatial.h"
#include "SanctumParams.h"
#include "SanctumModules.h"

namespace snc
{
    class Dsp
    {
    public:
        struct View
        {
            float peak[8] {};       // per output channel, 0..1, falls 20 dB a second
            float rmsDb = -120.0f;  // the front pair, about 300 ms (a stand-in for loudness until Measure exists)
            float peakDb = -120.0f; // the front pair's held peak
            float grDb = 0.0f;      // Binding's gain reduction (positive dB)
            float underDb = 0.0f;   // what Undertow does to the lows (dB, negative = held back)
            float veilHeat = 0.0f;  // how much Veil's drive adds (0..about 0.3)
            float matchDb = 0.0f;   // MATCH's gain (dB, <= 0)
            int channels = 2;
        };

        void prepare (double sr)
        {
            rate = sr > 0.0 ? sr : 48000.0;
            fall = std::pow (10.0, -20.0 / 20.0 / rate);       // 20 dB a second
            rmsC = 1.0 - std::exp (-1.0 / (0.3 * rate));
            veil.prepare (rate); litany.prepare (rate); binding.prepare (rate); undertow.prepare (rate); match.prepare (rate);
            gIn.prepare (rate, 0.05); gOut.prepare (rate, 0.05);
            matchFade.prepare (rate); deltaFade.prepare (rate);
            if (haveParams) push (true);
            reset();
        }
        void reset()
        {
            for (auto& p : pk) p = 0.0;
            ms = 0.0; hold = 0.0;
            veil.reset(); litany.reset(); binding.reset(); undertow.reset(); match.reset();
        }
        void regenerate (unsigned int) {}
        void setParams (const float* v)
        {
            const bool first = ! haveParams;
            std::copy (v, v + kNumParams, prm);
            haveParams = true;
            push (first);
        }
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        int getLatencySamples() const { return 0; }

        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int n = std::min (numIn, 8);
            an::Frame f;
            f.n = std::max (1, n);
            const double gi = gIn.next(), go = gOut.next();
            for (int c = 0; c < 8; ++c) f.x[c] = c < n ? in[c] * gi : 0.0;

            veil.process (f);
            litany.process (f);
            binding.process (f);
            undertow.process (f);

            for (int c = 0; c < n; ++c) f.x[c] *= go;
            // MATCH: against the raw input, so Input works as a drive into the chain at the same loudness
            const double mg = match.next (in, f.x, n);
            const double mm = matchFade.next();
            const double g = 1.0 + mm * (mg - 1.0);
            matchDb = an::linToDb (g);
            const double dm = deltaFade.next();
            for (int c = 0; c < 8; ++c)
            {
                double y = c < n ? f.x[c] * g : 0.0;
                if (c < n && dm > 0.0) y = y - dm * in[c];   // DELTA: only what the chain changes
                if (! std::isfinite (y)) y = 0.0;
                out[c] = y;
                const double a = std::abs (y);
                pk[c] = a > pk[c] ? a : pk[c] * fall;
            }
            chans = n;
            const double l = n > 0 ? out[0] : 0.0, r = n > 1 ? out[1] : l;
            ms += rmsC * (0.5 * (l * l + r * r) - ms);
            const double a = std::max (std::abs (l), std::abs (r));
            hold = a > hold ? a : hold * fall;
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

        void fillView (View& v) const
        {
            for (int c = 0; c < 8; ++c) v.peak[c] = (float) std::min (1.0, pk[c]);
            v.rmsDb = ms > 1.0e-12 ? (float) (10.0 * std::log10 (ms)) : -120.0f;
            v.peakDb = hold > 1.0e-6 ? (float) (20.0 * std::log10 (hold)) : -120.0f;
            v.grDb = prm[cpIn] > 0.5f ? (float) binding.meterGrDb() : 0.0f;
            v.underDb = prm[unIn] > 0.5f ? (float) undertow.meterDb() : 0.0f;
            v.veilHeat = prm[vlIn] > 0.5f ? (float) veil.meterHeat() : 0.0f;
            v.matchDb = (float) matchDb;
            v.channels = chans;
        }

    private:
        void push (bool snapNow)
        {
            const float* v = prm;
            auto on = [v] (int i) { return v[i] > 0.5f; };
            veil.set ({ on (vlIn), v[vlHp], v[vlLp], (int) std::lround (v[vlSlope]), v[vlDrive] }, snapNow);
            litany.set ({ on (eqIn), v[eqHg], v[eqHf], v[eqPg], v[eqPf], v[eqBg], v[eqBf], v[eqLg], v[eqLf], std::lround (v[eqShape]) == 1 }, snapNow);
            binding.set ({ on (cpIn), (int) std::lround (v[cpChar]), v[cpThr], v[cpRatio], v[cpAtt], v[cpRel], v[cpMake], on (cpAuto), on (cpSchp) }, snapNow);
            undertow.set ({ on (unIn), v[unWeight], v[unTune], v[unRoom] }, snapNow);
            gIn.t = an::dbToLin (v[pInput]); gOut.t = an::dbToLin (v[pOutput]);
            matchFade.set (on (pMatch)); deltaFade.set (on (pDelta));
            if (snapNow) { gIn.snap (gIn.t); gOut.snap (gOut.t); matchFade.snap(); deltaFade.snap(); }
        }

        double rate = 48000.0, fall = 0.9995, rmsC = 0.0001;
        double pk[8] {}, ms = 0.0, hold = 0.0, matchDb = 0.0;
        int chans = 2;
        float prm[kNumParams] {};
        bool haveParams = false;
        an::Veil veil;
        an::Litany litany;
        an::Binding binding;
        an::Undertow undertow;
        an::Match match;
        an::Glide gIn, gOut;
        an::InFade matchFade, deltaFade;
    };
}
