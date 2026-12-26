#pragma once

// The heart of Crema's squeeze, shared with Cabal's OTT knob (plugins/instruments/Cabal/Source/CabalOtt.h): the three-band
// Linkwitz-Riley split, the peak detector with its upward and downward gain computer, and the level match.
// Plain C++ (no JUCE), no allocation. A change here changes the sound of both.

#include "SkDsp.h"
#include <algorithm>
#include <cmath>

namespace crm
{
    static constexpr double kMaxLift = 24.0;

    struct Det { double pk = 0.0, gDb = 0.0; int hold = 0; };
    struct Chan { sk::Biquad lpM[2], hpM[2], lp1[2], hp1[2], ap1; };

    // what the detectors and gain computers share at one sample rate
    struct Ballistics
    {
        int holdN = 624;
        double pkRel = 0.996;
        void prepare (double sr) { holdN = (int) std::lround (0.013 * sr); pkRel = std::exp (-1.0 / (0.005 * sr)); }
    };

    // one band's lines, slopes and smoothing
    struct Law { double upThr, downThr, upSlope, downSlope, atkC, relC, floorDb; };

    // a: the band's rectified level. lvDb: a slow meter of the detector. Returns the band's linear gain
    inline double bandGain (Det& d, double a, const Ballistics& bal, const Law& law, double& lvDb)
    {
        if (a >= d.pk) { d.pk = a; d.hold = bal.holdN; } else if (d.hold > 0) --d.hold; else d.pk *= bal.pkRel;
        const double lv = 20.0 * std::log10 (std::max (1.0e-9, d.pk));
        lvDb += (lv - lvDb) * 0.002;
        double target = 0.0;
        if (lv > law.downThr) target -= (lv - law.downThr) * law.downSlope;
        if (lv < law.upThr)
        {
            const double fade = std::clamp ((lv - law.floorDb) / 6.0, 0.0, 1.0);
            target += std::min (kMaxLift, (law.upThr - lv) * law.upSlope) * fade;
        }
        d.gDb = target < d.gDb ? target + (d.gDb - target) * law.atkC : target + (d.gDb - target) * law.relC;
        if (std::abs (d.gDb) < 1.0e-12) d.gDb = 0.0;
        return std::exp (d.gDb * 0.11512925464970229);
    }

    // the squeezed part against the clean bands over about 400 ms, turned toward them (at most 12 dB either way; it holds through silence)
    struct LevelMatch
    {
        double pIn = 0.0, pWet = 0.0, db = 0.0, lin = 1.0, powC = 0.9999, glideC = 0.9999;
        void prepare (double sr) { powC = std::exp (-1.0 / (0.4 * sr)); glideC = std::exp (-1.0 / (0.3 * sr)); }
        void reset (double startDb = 0.0) { pIn = pWet = 0.0; db = startDb; lin = sk::dbToLin (startDb); }
        // clean and wet: the mean square of this sample's clean and squeezed frames
        inline void step (double clean, double wet, bool on)
        {
            pIn = clean + (pIn - clean) * powC;
            pWet = wet + (pWet - wet) * powC;
            double target = 0.0;
            if (on)
            {
                if (pIn > 1.0e-7 && pWet > 1.0e-12) target = std::clamp (10.0 * std::log10 (pIn / pWet), -12.0, 12.0);
                else target = db;   // hold through silence
            }
            db = target + (db - target) * glideC;
            lin = sk::dbToLin (db);
        }
        void flushTiny() { if (pIn < 1.0e-30) pIn = 0.0; if (pWet < 1.0e-30) pWet = 0.0; }
    };

    inline void allpass (sk::Biquad& q, double sr, double f)
    {
        const double w0 = sk::twoPi * std::clamp (f, 10.0, sr * 0.47) / sr, al = std::sin (w0) / (2.0 * 0.70710678118654752), cs = std::cos (w0), a0 = 1.0 + al;
        q.b0 = (1.0 - al) / a0; q.b1 = -2.0 * cs / a0; q.b2 = (1.0 + al) / a0; q.a1 = -2.0 * cs / a0; q.a2 = (1.0 - al) / a0;
    }
    inline void setSplit (Chan& c, double sr, double fLo, double fHi)
    {
        for (int k = 0; k < 2; ++k)
        {
            c.lpM[k].lowpass (sr, fHi); c.hpM[k].highpass (sr, fHi);
            c.lp1[k].lowpass (sr, fLo); c.hp1[k].highpass (sr, fLo);
        }
        allpass (c.ap1, sr, fLo);
    }
    inline void split (Chan& c, double x, double* o)
    {
        double lo = x, hi = x;
        for (int k = 0; k < 2; ++k) { lo = c.lpM[k].process (lo); hi = c.hpM[k].process (hi); }
        hi = c.ap1.process (hi);
        double l0 = lo, l1 = lo;
        for (int k = 0; k < 2; ++k) { l0 = c.lp1[k].process (l0); l1 = c.hp1[k].process (l1); }
        o[0] = l0; o[1] = l1; o[2] = hi;
    }
    inline void reset (Chan& c)
    {
        for (auto& q : c.lpM) q.reset(); for (auto& q : c.hpM) q.reset(); for (auto& q : c.lp1) q.reset(); for (auto& q : c.hp1) q.reset(); c.ap1.reset();
    }
    // tiny filter states go to zero (a tail must not depend on the host turning denormals off)
    inline void flushTiny (Chan& c)
    {
        auto f = [] (sk::Biquad& q) { if (std::abs (q.z1) < 1.0e-25) q.z1 = 0.0; if (std::abs (q.z2) < 1.0e-25) q.z2 = 0.0; };
        for (auto& q : c.lpM) f (q); for (auto& q : c.hpM) f (q); for (auto& q : c.lp1) f (q); for (auto& q : c.hp1) f (q); f (c.ap1);
    }
}
