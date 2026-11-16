#pragma once

// Forge-fire DSP: split a sound into the parts of a hit, then into bands, and put an effect on each.
//
//   Delay   - 2.5 ms; the detector listens to the undelayed input, so the layers are already
//             set when a hit arrives (as in Bell of Silence).
//   Layers  - a fast follower over a slow one finds hits (Sense = how readily). Each hit starts
//             a timer: Attack for Attack Length, then Pump for Pump Length, then Sustain.
//             Steady sound is all Sustain. The three weights always sum to 1 (smoothed over
//             0.3 ms), so Attack + Pump + Sustain is the input, exactly.
//   Slots   - each of the three layers: out = Level x ((1 - Mix) x part + Mix x effect (part)).
//   Bands   - the sum goes through a 3-way Linkwitz-Riley split (the low band is run through
//             the high crossover's all-pass so the three add back flat), and each band has a
//             slot of its own. While every band slot is neutral (no effect, 0 dB) the split is
//             skipped (a 20 ms crossfade), so the sound is untouched, bit for bit.
//   Effects - Off, and Modal Bank: ten resonators per channel at the partials of a metal (Anvil,
//             Blade, Bell, Plate, Pipe, Coins), driven by the part, so a hit rings like struck
//             metal. Tune = the root, Ring = the decay time of the root, Bright = how long the
//             high partials ring (and how loud). A slot with effect Off or Mix 0 costs nothing.
//             Gain laws: Attack and Pump are fed short hits, so the ring is about as loud as the
//             hit whatever Ring is; Sustain and the bands are fed steady sound, so the metal is
//             level-matched to it (a noise input comes out at about the same level).
//   Output  - Output, then a look-ahead limiter at the Ceiling.
// With every Mix at 0 and every Level at 0 dB the output is the input delayed, exactly.
// Latency = 2.5 ms + the limiter's 1.5 ms.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "ForgeFireParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ffr
{
    constexpr int kPartials = 10;
    constexpr double kModalHit = 1.8, kModalSteady = 0.8;   // set from tests/t_ffr.cpp: hit law (Attack, Pump) and steady law (Sustain, bands)

    struct MatTable { double ratio[kPartials]; double amp[kPartials]; double decay; };
    inline const MatTable& material (int m)
    {
        static const MatTable t[kNumMats] = {
            { { 1, 2.756, 5.404, 8.933, 13.34, 18.64, 24.81, 31.87, 39.8, 48.6 },  { 1.0, 0.9, 0.7, 0.55, 0.4, 0.3, 0.22, 0.16, 0.12, 0.09 }, 0.5 },   // Anvil: a free bar, short and heavy
            { { 1, 2.4, 4.3, 6.6, 9.3, 12.5, 16.1, 20.2, 24.7, 29.7 },            { 1.0, 0.85, 0.7, 0.55, 0.45, 0.35, 0.28, 0.2, 0.15, 0.1 }, 1.3 },     // Blade: a long thin beam
            { { 0.5, 1, 1.19, 1.56, 2.0, 2.51, 2.66, 3.3, 4.1, 5.0 },             { 0.5, 1.0, 0.55, 0.4, 0.45, 0.2, 0.18, 0.1, 0.08, 0.05 }, 1.6 },      // Bell: a hum under a ring
            { { 1, 1.59, 2.14, 2.30, 2.65, 2.92, 3.50, 3.65, 4.06, 4.28 },        { 1.0, 0.8, 0.75, 0.7, 0.6, 0.55, 0.45, 0.4, 0.3, 0.25 }, 0.8 },       // Plate: a shield, armour
            { { 1, 2.0, 3.01, 4.03, 5.06, 6.1, 7.15, 8.2, 9.3, 10.4 },            { 1.0, 0.7, 0.55, 0.45, 0.35, 0.28, 0.22, 0.17, 0.13, 0.1 }, 1.0 },    // Pipe: a hollow tube
            { { 1, 1.83, 2.59, 3.77, 4.36, 5.62, 7.1, 8.4, 10.1, 12.3 },          { 1.0, 0.9, 0.8, 0.7, 0.6, 0.5, 0.4, 0.3, 0.22, 0.15 }, 0.35 },        // Coins: quick clinks
        };
        return t[std::max (0, std::min (kNumMats - 1, m))];
    }

    // ten resonators per channel at the partials of a metal
    struct Modal
    {
        std::array<std::array<sk::Biquad, kPartials>, 2> f;
        std::array<double, kPartials> g {};
        int count = 0;

        void reset() { for (auto& c : f) for (auto& b : c) b.reset(); }

        void tune (double sr, int mat, double f0, double ring, double bright01, bool hitLaw)
        {
            const auto& m = material (mat);
            const double tilt = 1.3 - 1.1 * bright01, slope = 1.2 - 1.1 * bright01;
            const double tau0 = std::max (0.01, ring * m.decay);
            double norm = 0.0; count = 0;
            for (int k = 0; k < kPartials; ++k)
            {
                const double fk = f0 * m.ratio[k];
                if (fk >= sr * 0.45 || fk < 20.0) { g[(size_t) k] = 0.0; continue; }
                const double tau = std::min (8.0, std::max (0.004, tau0 * std::pow (f0 / fk, tilt)));
                const double q = std::max (1.5, sk::pi * fk * tau);
                for (auto& c : f) c[(size_t) k].bandpass (sr, fk, q);
                const double a = m.amp[k] * std::pow (std::max (0.05, m.ratio[k]), -slope * 0.5);
                g[(size_t) k] = a * (hitLaw ? (tau / 0.002) * kModalHit : std::sqrt (tau * sr) * kModalSteady);
                norm += a * a;
                count = k + 1;
            }
            const double nrm = norm > 0.0 ? 1.0 / std::sqrt (norm) : 0.0;
            for (auto& v : g) v *= nrm;
        }

        inline void process (double l, double r, double& ol, double& orr)
        {
            double a = 0.0, b = 0.0;
            for (int k = 0; k < count; ++k)
            {
                a += g[(size_t) k] * f[0][(size_t) k].process (l);
                b += g[(size_t) k] * f[1][(size_t) k].process (r);
            }
            ol = a; orr = b;
        }
    };

    class Dsp
    {
    public:
        struct View
        {
            std::array<float, 3> layer {};          // the weights of Attack, Pump, Sustain now
            std::array<float, kSlots> slot {};      // 0..1: how loudly each slot's effect is ringing
            float level = 0;                        // 0..1: input level
            int   hits = 0;                         // counts every hit (the sparks fly on a change)
            float hitStrength = 0;                  // 0..1
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            la = std::max (1, (int) std::lround (0.0025 * sr));
            dl.assign ((size_t) la, 0.0); dr.assign ((size_t) la, 0.0);
            fast.set (sr, 0.00005, 0.008);
            slow.set (sr, 0.015, 0.15);
            cW = sk::timeCoef (0.0003, sr);
            cBw = sk::timeCoef (0.020, sr);
            cOut = sk::timeCoef (0.010, sr);
            limiter.prepare (sr);
            dirty = true;
            reset();
        }

        void reset()
        {
            std::fill (dl.begin(), dl.end(), 0.0); std::fill (dr.begin(), dr.end(), 0.0);
            wp = 0;
            fast.v = slow.v = 0.0;
            for (auto& m : modal) m.reset();
            for (auto& x : xo) for (auto& c : x) for (auto& b : c) b.reset();
            bw = 0.0;
            tSince = 1000000000LL; strength = 0.0; wA = wP = 0.0; wS = 1.0;
            limiter.reset();
            outG = tOut;
            slotView.fill (0.0);
        }

        int getLatencySamples() const { return la + limiter.latency(); }
        int maxLatencySamples() const { return la + limiter.latency(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int) {}

        //======================================================================
        void setParams (const float* v)
        {
            std::array<bool, kSlots> retune {};
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i])
                {
                    changed = true; last[(size_t) i] = v[i];
                    if (i < kSlots * kFields) retune[(size_t) (i / kFields)] = true;
                }
            if (! changed && ! dirty) return;

            thLo = 1.15 + (1.0 - v[pSense] * 0.01) * 3.0;
            sense = v[pSense] * 0.01;
            aLen = std::max (1.0, v[pAtkLen] * 0.001 * sr);
            pLen = std::max (1.0, v[pPumpLen] * 0.001 * sr);
            tOut = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            const double x1 = v[pXLow], x2 = std::max ((double) v[pXHigh], x1 * 1.5);
            for (int ch = 0; ch < 2; ++ch)
                for (int st = 0; st < 2; ++st)
                {
                    xo[0][(size_t) ch][(size_t) st].lowpass (sr, x1, 0.7071);  xo[1][(size_t) ch][(size_t) st].highpass (sr, x1, 0.7071);
                    xo[2][(size_t) ch][(size_t) st].lowpass (sr, x2, 0.7071);  xo[3][(size_t) ch][(size_t) st].highpass (sr, x2, 0.7071);
                    xo[4][(size_t) ch][(size_t) st].lowpass (sr, x2, 0.7071);  xo[5][(size_t) ch][(size_t) st].highpass (sr, x2, 0.7071);
                }

            for (int s = 0; s < kSlots; ++s)
            {
                fx[(size_t) s] = (int) std::lround (v[slotParam (s, fFx)]);
                mix[(size_t) s] = v[slotParam (s, fMix)] * 0.01;
                lev[(size_t) s] = sk::dbToLin (v[slotParam (s, fLevel)]);
                if (retune[(size_t) s] || dirty)
                    if (fx[(size_t) s] == xModal)
                        modal[(size_t) s].tune (sr, (int) std::lround (v[slotParam (s, fMat)]), v[slotParam (s, fTune)], v[slotParam (s, fRing)], v[slotParam (s, fBright)] * 0.01, s < 2);
            }
            bandsActive = false;
            for (int s = 3; s < kSlots; ++s)
                if ((fx[(size_t) s] != xOff && mix[(size_t) s] > 0.0) || std::abs (lev[(size_t) s] - 1.0) > 1.0e-6) bandsActive = true;
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // listen (undelayed)
            const double mid = 0.5 * (inL + inR);
            const double f = fast.process (mid), sl = slow.process (mid);
            double t = 0.0;
            if (sense > 0.0 && f >= 0.0004) t = std::min (1.0, std::max (0.0, (f / (sl + 0.0008) - thLo) / 0.8));
            if (tSince < (long long) (0.001 * sr)) strength = std::max (strength, t);
            if (t > 0.25 && tSince > (long long) (0.012 * sr)) { tSince = 0; strength = t; ++hitCount; hitStr = t; }
            else if (tSince < 1000000000LL) ++tSince;

            // the layer weights for this moment
            double aT = 0.0, pT = 0.0;
            if (tSince < 1000000000LL)
            {
                const double ts = (double) tSince;
                aT = 1.0 - smooth ((ts / aLen - 0.7) / 0.6);
                const double sT = std::min (1.0 - aT, smooth (((ts - aLen) / pLen - 0.7) / 0.6));
                pT = std::max (0.0, 1.0 - aT - sT);
            }
            const double tA = strength * aT, tP = strength * pT;
            wA += (tA - wA) * (1.0 - cW); wP += (tP - wP) * (1.0 - cW);
            wS = 1.0 - wA - wP;

            // the delayed sound
            const double xl = dl[(size_t) wp], xr = dr[(size_t) wp];
            dl[(size_t) wp] = inL; dr[(size_t) wp] = inR;
            if (++wp >= la) wp = 0;

            // layers, each through its slot
            const double w[3] = { wA, wP, wS };
            double yl = 0.0, yr = 0.0;
            for (int s = 0; s < 3; ++s) { double ol, orr; slotProcess (s, xl * w[s], xr * w[s], ol, orr); yl += ol; yr += orr; }

            // bands, each through its slot (while they are all neutral the split is skipped)
            bw += ((bandsActive ? 1.0 : 0.0) - bw) * (1.0 - cBw);
            if (! bandsActive && bw < 1.0e-9) bw = 0.0;
            double zl = yl, zr = yr;
            if (bw > 0.0 || bandsActive)
            {
                double bl[3], br[3];
                split (0, yl, bl); split (1, yr, br);
                double ol, orr, sl = 0.0, sr2 = 0.0;
                for (int b = 0; b < 3; ++b) { slotProcess (sLow + b, bl[b], br[b], ol, orr); sl += ol; sr2 += orr; }
                zl = (1.0 - bw) * yl + bw * sl; zr = (1.0 - bw) * yr + bw * sr2;
            }

            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { zl * outG, zr * outG };
            limiter.process (io, 2);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
            levelV += (std::min (1.0, std::max (std::abs (inL), std::abs (inR)) * 2.0) - levelV) * (std::max (std::abs (inL), std::abs (inR)) * 2.0 > levelV ? 0.05 : 0.001);
        }

        void fillView (View& vw) const
        {
            vw.layer = { (float) wA, (float) wP, (float) wS };
            for (int s = 0; s < kSlots; ++s) vw.slot[(size_t) s] = (float) slotView[(size_t) s];
            vw.level = (float) levelV;
            vw.hits = hitCount;
            vw.hitStrength = (float) hitStr;
        }

    private:
        // one channel: low (all-passed to match), mid, high; 4th-order Linkwitz-Riley
        inline void split (int ch, double x, double* b)
        {
            auto run2 = [&] (int i, double v) { return xo[(size_t) i][(size_t) ch][1].process (xo[(size_t) i][(size_t) ch][0].process (v)); };
            const double low = run2 (0, x), rest = run2 (1, x);
            b[0] = run2 (4, low) + run2 (5, low);   // the low band through the high crossover's all-pass
            b[1] = run2 (2, rest);
            b[2] = run2 (3, rest);
        }

        static double smooth (double x) { x = std::min (1.0, std::max (0.0, x)); return x * x * (3.0 - 2.0 * x); }

        // out = Level x ((1 - Mix) x part + Mix x effect (part))
        inline void slotProcess (int s, double l, double r, double& ol, double& orr)
        {
            double wl = 0.0, wr = 0.0;
            const double m = fx[(size_t) s] == xOff ? 0.0 : mix[(size_t) s];
            if (m > 0.0)
            {
                modal[(size_t) s].process (l, r, wl, wr);
                slotView[(size_t) s] += (std::min (1.0, std::sqrt (0.5 * (wl * wl + wr * wr)) * 4.0) - slotView[(size_t) s]) * 0.0007;
            }
            else slotView[(size_t) s] *= 0.999;
            ol = lev[(size_t) s] * ((1.0 - m) * l + m * wl);
            orr = lev[(size_t) s] * ((1.0 - m) * r + m * wr);
        }

        double sr = 48000.0;
        int la = 120, wp = 0;
        std::vector<double> dl, dr;
        sk::Env fast, slow;
        long long tSince = 1000000000LL;
        double strength = 0.0, thLo = 2.05, sense = 0.7, aLen = 384.0, pLen = 2880.0, wA = 0.0, wP = 0.0, wS = 1.0, cW = 0.99;
        int hitCount = 0; double hitStr = 0.0, levelV = 0.0;
        std::array<std::array<std::array<sk::Biquad, 2>, 2>, 6> xo;   // [filter][channel][stage]: LR4 low and high at the low crossover, then at the high crossover, then the low band's all-pass pair
        bool bandsActive = false; double bw = 0.0, cBw = 0.999;
        std::array<Modal, kSlots> modal;
        std::array<int, kSlots> fx {};
        std::array<double, kSlots> mix {}, lev {}, slotView {};
        sk::Limiter limiter;
        double tOut = 1.0, outG = 1.0, cOut = 0.99;
        std::array<float, kNumParams> last {};
        bool dirty = true;
    };
}
