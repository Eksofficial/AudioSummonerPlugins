#pragma once

// SkSlam.h - opt-in kit stage (plain C++, no JUCE): a Matterize-style "slam" for a stereo signal.
//
//   three-band squash (140 Hz and 2.4 kHz splits, ratio up to 10:1, peaks keep their height so it gets denser,
//   not quieter), Punch (the front of each hit, detected on the mid and high only), Crunch (an asymmetric
//   saturation of the middle with its DC always removed) and a soft push into the ceiling.
//
//   sk::Slam s; s.prepare (sr); s.set (squash, punch, crunch, slam);   // each 0..1; Slam also raises the first three
//   s.process (l, r);   // per sample, in place, zero latency; with all four at 0 it does nothing (skipped exactly)
//
// Used by Behemoth (1.9) and Lich (1.13). Existing plugins do not include it, so nothing else changes.

#include "SkDsp.h"
#include <algorithm>
#include <cmath>

namespace sk
{
    // The slam stage, after Matterize: three-band squash, punch, crunch and a push into the ceiling.
    // Amounts are smoothed; with every amount at 0 the stage is skipped and the signal is untouched.
    struct Slam
    {
        double sr = 48000.0, aLo = 0.0, aHi = 0.0, atk = 0.0, relLow = 0.0, relMid = 0.0, relHi = 0.0, dcA = 0.0;
        double lo[2] {}, mLP[2] {}, eLow = 0, eMid = 0, eHigh = 0, gLow = 1, gMid = 1, gHigh = 1, fast = 0, slow = 0, dcX[2] {}, dcY[2] {};
        double sq = 0, pn = 0, cr = 0, sl = 0, tsq = 0, tpn = 0, tcr = 0, tsl = 0;
        bool active = false;

        void prepare (double rate)
        {
            sr = rate;
            aLo = 1.0 - std::exp (-sk::twoPi * 140.0 / sr);
            aHi = 1.0 - std::exp (-sk::twoPi * 2400.0 / sr);
            atk = 1.0 - std::exp (-1.0 / (0.002 * sr));
            relLow = 1.0 - std::exp (-1.0 / (0.120 * sr));
            relMid = 1.0 - std::exp (-1.0 / (0.070 * sr));
            relHi = 1.0 - std::exp (-1.0 / (0.040 * sr));
            dcA = std::exp (-sk::twoPi * 8.0 / sr);
            reset();
        }
        void reset()
        {
            for (int c = 0; c < 2; ++c) { lo[c] = mLP[c] = 0.0; dcX[c] = dcY[c] = 0.0; }
            eLow = eMid = eHigh = fast = slow = 0.0; gLow = gMid = gHigh = 1.0; sq = pn = cr = sl = 0.0; active = false;
        }
        // squash / punch / crunch / slam in 0..1 (Slam also raises the first three)
        void set (double squash, double punch, double crunch, double slam)
        {
            tsq = std::max (squash, 0.9 * slam); tpn = std::max (punch, 0.7 * slam); tcr = std::max (crunch, 0.6 * slam); tsl = slam;
        }
        static double reduce (double env, double thrLin, double ratio)
        {
            return env <= thrLin ? 1.0 : std::pow (env / thrLin, 1.0 / ratio - 1.0);
        }
        inline void process (double& xl, double& xr)
        {
            const double k = 0.0005;
            sq += (tsq - sq) * k; pn += (tpn - pn) * k; cr += (tcr - cr) * k; sl += (tsl - sl) * k;
            if (sq < 1.0e-5 && pn < 1.0e-5 && cr < 1.0e-5 && sl < 1.0e-5 && tsq == 0.0 && tpn == 0.0 && tcr == 0.0 && tsl == 0.0)
            {
                if (active) { sq = pn = cr = sl = 0.0; active = false; gLow = gMid = gHigh = 1.0; }
                return;
            }
            active = true;
            double x[2] = { xl, xr }, low[2], mid[2], high[2];
            for (int c = 0; c < 2; ++c)
            {
                lo[c] += (x[c] - lo[c]) * aLo;
                const double rest = x[c] - lo[c];
                mLP[c] += (rest - mLP[c]) * aHi;
                mid[c] = mLP[c]; low[c] = lo[c]; high[c] = rest - mLP[c];
            }
            // linked detectors, one per band
            const double dL = std::max (std::abs (low[0]), std::abs (low[1])), dM = std::max (std::abs (mid[0]), std::abs (mid[1])), dH = std::max (std::abs (high[0]), std::abs (high[1]));
            eLow += (dL - eLow) * (dL > eLow ? atk : relLow);
            eMid += (dM - eMid) * (dM > eMid ? atk : relMid);
            eHigh += (dH - eHigh) * (dH > eHigh ? atk : relHi);
            const double ratio = 1.0 + 9.0 * sq;
            const double thrLow = 0.5 - 0.4 * sq, thrMid = 0.45 - 0.35 * sq, thrHi = 0.4 - 0.3 * sq;   // lower thresholds as the amount rises
            gLow = reduce (std::max (eLow, 1.0e-6), thrLow, ratio);
            gMid = reduce (std::max (eMid, 1.0e-6), thrMid, ratio);
            gHigh = reduce (std::max (eHigh, 1.0e-6), thrHi, ratio);
            // make-up: about 60 % of what the squash takes at the threshold
            const double mk = std::pow (3.0 / (thrLow + thrMid + thrHi), 0.75 * (1.0 - 1.0 / ratio));   // peaks keep their height, so the squash makes it denser, not quieter
            // punch: the front of a hit comes forward (fast envelope against slow, never below 1)
            const double tot = std::max (dM + dH, 1.0e-9);   // (detected on the middle and high only, so a steady bass does not ripple the gain)
            fast += (tot - fast) * (tot > fast ? 0.5 : 0.01);
            slow += (tot - slow) * 0.0006;
            const double punch = 1.0 + pn * 2.2 * std::min (1.5, std::max (0.0, (fast - slow) / (slow + 1.0e-5)));
            const double push = 1.0 + 2.2 * sl;   // up to about +10 dB into the ceiling
            for (int c = 0; c < 2; ++c)
            {
                double l = low[c] * gLow * mk, m = mid[c] * gMid * mk, h = high[c] * gHigh * mk;
                // crunch: asymmetric saturation of the middle, with its DC always taken out (so switching it never steps)
                {
                    const double s = std::tanh (3.2 * m + 0.9 * m * std::abs (m)) * 0.55;
                    const double y = m + cr * (s - m);
                    const double yd = y - dcX[c] + dcA * dcY[c]; dcX[c] = y; dcY[c] = yd;
                    m = yd;
                }
                double y = (l + m + h) * punch * push;
                // slam: soft clip into the ceiling, blended in with the amount
                if (sl > 1.0e-4) { const double sc = std::tanh (y * 1.1) / 1.1 * 1.05; y = y + sl * (sc - y); }
                x[c] = y;
            }
            xl = x[0]; xr = x[1];
        }
    };
}
