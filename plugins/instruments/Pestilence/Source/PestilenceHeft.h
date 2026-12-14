#pragma once

// Pestilence: the weight stage of the master (0.4.0), as in Carrion and Forged.
//  - Weight: the creature's body under the sound. The mix's own low end (35 to 160 Hz) drives a sub an octave below it
//    (a flip-flop on the band's zero crossings, shaped by the band's envelope and smoothed into a sine-like wave) and the
//    chest, two low cavity resonances (62 and 104 Hz) that the low end rings, as a big body rings when it lands or beats
//    its wings. What comes out is added to the front speakers (and so to the LFE) in mono.
//  - Smash: three bands (under 160 Hz, the middle, over 2.6 kHz), each brought toward -16 dB: quiet tails and the room
//    come up, loud transients go down a little, linked across the speakers.
//  - Punch: a slow-attack compressor (8 ms in, 150 ms out) that lets the front of each hit through, then holds the body up.
// Plain C++, no allocation; every state is cleared if it ever goes non-finite.

#include <cmath>
#include "PestilenceCore.h"

namespace pst
{
    struct Heft
    {
        struct Bq
        {
            double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
            void set (double sr, double f, double q, bool high)
            {
                const double w = kTau * clampv (f, 5.0, sr * 0.45) / sr, c = std::cos (w), a = std::sin (w) / (2.0 * q), n = 1.0 / (1.0 + a);
                if (high) { b0 = (1.0 + c) / 2.0 * n; b1 = -(1.0 + c) * n; } else { b0 = (1.0 - c) / 2.0 * n; b1 = (1.0 - c) * n; }
                b2 = b0; a1 = -2.0 * c * n; a2 = (1.0 - a) * n;
            }
            void clear() { z1 = z2 = 0.0; }
            inline double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
        };
        struct Res   // a two-pole resonator, about unity at its peak
        {
            double c1 = 0, c2 = 0, g = 0, y1 = 0, y2 = 0;
            void set (double sr, double f, double t60)
            {
                const double r = std::exp (-6.9078 / (t60 * sr)), w = kTau * f / sr;
                c1 = 2.0 * r * std::cos (w); c2 = -r * r;
                const double re = 1.0 - c1 * std::cos (w) - c2 * std::cos (2.0 * w), im = c1 * std::sin (w) + c2 * std::sin (2.0 * w);
                g = std::sqrt (re * re + im * im);   // exactly unity at f
            }
            void clear() { y1 = y2 = 0.0; }
            inline double run (double x) { const double y = g * x + c1 * y1 + c2 * y2; y2 = y1; y1 = y; return y; }
        };
        struct Band  // a trapezoidal state-variable filter for the Smash bands
        {
            double ic1 = 0, ic2 = 0, a1 = 1, a2 = 0, a3 = 0, k = 1;
            void set (double sr, double f, double q) { const double g = std::tan (kPi * f / sr); k = 1.0 / q; a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
            void clear() { ic1 = ic2 = 0.0; }
            inline double lp (double v0) { const double v3 = v0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3; ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2; return v2; }
            inline double hp (double v0) { const double v3 = v0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3; ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2; return v0 - k * v1 - v2; }
        };

        double sr = 48000.0;
        // Weight
        Bq bandHP, bandLP, subLP[2], lowLP; Res chest[2];
        double env = 0.0, envA = 0.0, envR = 0.0, flip = 1.0; bool armed = false;
        // Smash
        Band lo[kMaxCh], hi[kMaxCh]; double senv[3] {}, sg[3] { 1, 1, 1 }, stg[3] { 1, 1, 1 }, sat = 0, srl = 0, sgs = 0;
        // Punch
        double ce = 0.0, cg = 1.0, cat = 0.0, crl = 0.0, cgA = 0.0;

        void prepare (double rate)
        {
            sr = rate;
            bandHP.set (sr, 35.0, 0.707, true); bandLP.set (sr, 160.0, 0.707, false);
            subLP[0].set (sr, 110.0, 0.707, false); subLP[1].set (sr, 110.0, 0.707, false); lowLP.set (sr, 140.0, 0.707, false);
            chest[0].set (sr, 62.0, 0.28); chest[1].set (sr, 104.0, 0.2);
            envA = 1.0 - std::exp (-1.0 / (0.002 * sr)); envR = 1.0 - std::exp (-1.0 / (0.09 * sr));
            for (int c = 0; c < kMaxCh; ++c) { lo[c].set (sr, 160.0, 0.7); hi[c].set (sr, 2600.0, 0.7); }
            sat = 1.0 - std::exp (-1.0 / (0.002 * sr)); srl = 1.0 - std::exp (-1.0 / (0.09 * sr)); sgs = 1.0 - std::exp (-1.0 / (0.004 * sr));
            cat = 1.0 - std::exp (-1.0 / (0.008 * sr)); crl = 1.0 - std::exp (-1.0 / (0.15 * sr)); cgA = 1.0 - std::exp (-1.0 / (0.00208 * sr));
            clear();
        }
        void clear()
        {
            bandHP.clear(); bandLP.clear(); subLP[0].clear(); subLP[1].clear(); lowLP.clear(); chest[0].clear(); chest[1].clear();
            env = 0.0; flip = 1.0; armed = false;
            for (int c = 0; c < kMaxCh; ++c) { lo[c].clear(); hi[c].clear(); }
            for (int k = 0; k < 3; ++k) { senv[k] = 0.0; sg[k] = stg[k] = 1.0; }
            ce = 0.0; cg = 1.0;
        }

        // the Smash targets, once a control block
        void update (double smash)
        {
            for (int k = 0; k < 3; ++k)
            {
                const double lv = 20.0 * std::log10 (senv[k] + 1e-9), gate = clampv ((lv + 62.0) / 12.0, 0.0, 1.0);
                const double d = clampv ((-16.0 - lv) * 0.65, -18.0, 14.0) * smash * (lv < -16.0 ? gate : 1.0);
                stg[k] = std::pow (10.0, d / 20.0);
            }
        }

        // Weight: adds the body to the front speakers; returns it (mono) for the LFE
        double weight (double* fr, int nc, int lfe, double amt)
        {
            const int front = nc == 2 ? 2 : 3;   // L R (C)
            double m = 0.0; int n = 0;
            for (int c = 0; c < front && c < nc; ++c) if (c != lfe) { m += fr[c]; ++n; }
            m = n > 0 ? m / n : 0.0;
            const double b = bandLP.run (bandHP.run (m));
            const double a = std::abs (b); env += (a > env ? envA : envR) * (a - env);
            const double h = env * 0.15;
            if (! armed && b < -h) armed = true;
            if (armed && b > h) { flip = -flip; armed = false; }
            const double sub = subLP[1].run (subLP[0].run (flip * env * 0.8));
            const double low = lowLP.run (m);
            const double ch = chest[0].run (low) + chest[1].run (low) * 0.7;
            const double body = amt * 2.0 * (sub + ch * 0.8 + low * 0.4);
            if (amt <= 0.0) return 0.0;
            for (int c = 0; c < front && c < nc; ++c) if (c != lfe) fr[c] += body * (c == 2 ? 0.6 : 1.0);
            return body;
        }

        void smash (double* fr, int nc, int lfe)
        {
            double b[3] {};
            for (int c = 0; c < nc; ++c)
            {
                if (c == lfe) continue;
                const double x = fr[c], l = lo[c].lp (x), h = hi[c].hp (x), md = x - l - h;
                fr[c] = l * sg[0] + md * sg[1] + h * sg[2];
                b[0] = std::max (b[0], std::abs (l)); b[1] = std::max (b[1], std::abs (md)); b[2] = std::max (b[2], std::abs (h));
            }
            for (int k = 0; k < 3; ++k) { senv[k] += (b[k] > senv[k] ? sat : srl) * (b[k] - senv[k]); sg[k] += (stg[k] - sg[k]) * sgs; }
        }

        // Punch: the gain for this sample (makeup included)
        double punch (const double* fr, int nc, double amt)
        {
            double pk = 0.0; for (int c = 0; c < nc; ++c) pk = std::max (pk, std::abs (fr[c]));
            ce += (pk > ce ? cat : crl) * (pk - ce);
            const double thr = 0.5 - amt * 0.38, t = ce > thr ? std::pow (thr / ce, 0.7) : 1.0;
            cg += (t - cg) * cgA;
            return 1.0 + (cg * (1.0 + amt * 0.9) - 1.0) * std::min (1.0, amt * 4.0);   // fades in over the first quarter, so 0 is off
        }

        bool finite() const { return std::isfinite (env) && std::isfinite (ce) && std::isfinite (cg) && std::isfinite (sg[0]) && std::isfinite (sg[1]) && std::isfinite (sg[2]); }
    };
}
