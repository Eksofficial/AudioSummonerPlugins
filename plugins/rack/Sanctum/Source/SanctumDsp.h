#pragma once

// Sanctum 0.3: the chain. Input -> I Veil -> II Litany -> III Hush -> IV Binding -> V Brand -> VI Undertow -> VIII Measure
// -> Output. The Side Chapel runs beside it: VII Apse hears the chain after III Hush (de-essed, not yet compressed) and
// comes back before VIII Measure, as much as Blend says. Then MATCH and DELTA, both against the dry input, delayed to line up.
// Latency: Measure's look-ahead (0 with LOW LATENCY or Measure out).

#include <cmath>
#include <algorithm>
#include "SkSpatial.h"
#include "SkMeter.h"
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
            float rmsDb = -120.0f;  // the front pair, about 300 ms (the meters; Measure has the LUFS reading)
            float peakDb = -120.0f; // the front pair's held peak
            float grDb = 0.0f;      // Binding's gain reduction (positive dB)
            float underDb = 0.0f;   // what Undertow does to the lows (dB, negative = held back)
            float veilHeat = 0.0f;  // how much Veil's drive adds (0..about 0.3)
            float matchDb = 0.0f;   // MATCH's gain (dB, <= 0)
            float hushDb = 0.0f;    // what Hush takes off the top (positive dB)
            float brandHeat = 0.0f; // how much Brand adds (0..about 0.3)
            float apseLevel = 0.0f; // how much the room rings (linear, after Blend)
            float lufs = -70.0f;    // Measure: short-term loudness of the output, LUFS
            float target = -18.0f;  // Measure's Target, LUFS
            float limDb = 0.0f;     // Measure's limiter gain reduction (positive dB)
            float latencyMs = 0.0f;
            int channels = 2;
        };

        void prepare (double sr)
        {
            rate = sr > 0.0 ? sr : 48000.0;
            fall = std::pow (10.0, -20.0 / 20.0 / rate);       // 20 dB a second
            rmsC = 1.0 - std::exp (-1.0 / (0.3 * rate));
            veil.prepare (rate); litany.prepare (rate); hush.prepare (rate); binding.prepare (rate); brand.prepare (rate);
            undertow.prepare (rate); apse.prepare (rate); measure.prepare (rate); match.prepare (rate); loud.prepare (rate);
            const int maxD = (int) std::ceil (0.0051 * rate) + 8;
            for (auto& d : dry) d.init (maxD);
            gIn.prepare (rate, 0.05); gOut.prepare (rate, 0.05); gBlend.prepare (rate, 0.05);
            matchFade.prepare (rate); deltaFade.prepare (rate);
            if (haveParams) push (true);
            reset();
        }
        void reset()
        {
            for (auto& p : pk) p = 0.0;
            ms = 0.0; hold = 0.0;
            veil.reset(); litany.reset(); hush.reset(); binding.reset(); brand.reset(); undertow.reset(); apse.reset(); measure.reset();
            match.reset(); loud.reset();
            for (auto& d : dry) d.clear();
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
        int getLatencySamples() const { return measure.latency(); }

        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int n = std::min (numIn, 8);
            an::Frame f;
            f.n = std::max (1, n);
            const double gi = gIn.next(), go = gOut.next();
            for (int c = 0; c < 8; ++c) f.x[c] = c < n ? in[c] * gi : 0.0;

            veil.process (f);
            litany.process (f);
            hush.process (f);
            const an::Frame tap = f;   // the Side Chapel hears the chain here
            binding.process (f);
            brand.process (f);
            undertow.process (f);
            // the Side Chapel comes back here, before Measure
            gBlend.next();
            apse.process (tap, chapel);
            double ring = 0.0;
            for (int c = 0; c < n; ++c) { const double r = gBlend.v * chapel.x[c]; f.x[c] += r; ring = std::max (ring, std::abs (r)); }
            apseRing += 0.001 * (ring - apseRing);
            measure.process (f);
            loud.process (f.x[0], n > 1 ? f.x[1] : f.x[0]);

            for (int c = 0; c < n; ++c) f.x[c] *= go;
            // the dry input, delayed as far as the chain is (Measure's look-ahead)
            const int lat = measure.latency();
            double d[8] {};
            for (int c = 0; c < n; ++c) { dry[c].push (in[c]); d[c] = dry[c].readInt (lat); }
            // MATCH: against the raw input, so Input works as a drive into the chain at the same loudness
            const double mg = match.next (d, f.x, n);
            const double mm = matchFade.next();
            const double g = 1.0 + mm * (mg - 1.0);
            matchDb = an::linToDb (g);
            const double dm = deltaFade.next();
            for (int c = 0; c < 8; ++c)
            {
                double y = c < n ? f.x[c] * g : 0.0;
                if (c < n && dm > 0.0) y = y - dm * d[c];   // DELTA: only what the chain changes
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
            v.hushDb = prm[hsIn] > 0.5f ? (float) hush.meterCutDb() : 0.0f;
            v.brandHeat = prm[brIn] > 0.5f ? (float) brand.meterHeat() : 0.0f;
            v.apseLevel = (float) apseRing;
            v.lufs = (float) std::max (-70.0, loud.shortTerm());
            static const float targets[4] = { -14.0f, -16.0f, -18.0f, -23.0f };
            v.target = targets[std::clamp ((int) std::lround (prm[lmTarget]), 0, 3)];
            v.limDb = prm[lmIn] > 0.5f ? (float) measure.grDb() : 0.0f;
            v.latencyMs = (float) (1000.0 * measure.latency() / rate);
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
            hush.set ({ on (hsIn), v[hsFreq], v[hsAmt], on (hsAuto), on (hsListen) }, snapNow);
            brand.set ({ on (brIn), (int) std::lround (v[brType]), v[brDrive], v[brTone], v[brMix], on (brAuto) }, snapNow);
            apse.set ({ on (rvIn), (int) std::lround (v[rvRoom]), v[rvSize], v[rvDecay], v[rvPre], v[rvMix], on (rvDuck), on (rvFreeze) }, snapNow);
            measure.set ({ on (lmIn), (int) std::lround (v[lmTarget]), v[lmGain], v[lmCeil], v[lmRel], v[lmLook], on (lmTp), on (pLowLat) }, snapNow);
            gBlend.t = v[pBlend] / 100.0;
            if (snapNow) gBlend.snap (gBlend.t);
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
        an::Hush hush;
        an::Brand brand;
        an::Apse apse;
        an::Measure measure;
        sk::LoudMeter loud;
        an::Frame chapel;
        an::Line dry[8];
        an::Glide gBlend;
        double apseRing = 0.0;
        an::Match match;
        an::Glide gIn, gOut;
        an::InFade matchFade, deltaFade;
    };
}
