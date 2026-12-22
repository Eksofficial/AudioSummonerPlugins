#pragma once

// Thud Bass (plain C++, no JUCE): the "make bass where there was none" half of Thud, after the way a sub harmonic generator is used.
// Each module does one job and can be soloed:
//   SUB 1     a held sine at a fixed frequency (or at the tracked note, folded into the sub range) whose level follows the input's low range
//   SUB 2     a sine one octave under the pitch tracked in a range around Freq (Width), gliding by Smooth, optionally inverted
//   TONE      tube or tape saturation across the input's lows and the generated bass together: only the harmonics it makes are added
//   STABILISE a low-end compressor under 150 Hz over the input's lows and the generated bass, make-up following the gain reduction
//   SWAP      cuts the input's own lows so the generated bass takes their place (done by Dsp on the dry sound)
// Nothing is made without input: every generator is gated by the input's low level, so silence in is silence out.

#include "SkDsp.h"
#include <algorithm>
#include <cmath>

namespace thd
{
    // a setting that moves to its new value in about 10 ms instead of jumping (still: it is the value itself, bit for bit)
    struct Glide
    {
        double v = 0.0, t = 0.0;
        explicit Glide (double x = 0.0) : v (x), t (x) {}
        void tick (double k) { if (v != t) { v += (t - v) * k; if (std::abs (t - v) < 1.0e-5) v = t; } }
        void snap() { v = t; }
        bool on() const { return v > 0.0 || t > 0.0; }
    };

    struct Bass
    {
        // settings (set by Dsp::setParams)
        bool s1On = false, s2On = false, s1Follow = false, tube = true;
        Glide s1Gain { 0.5 }; double s1Freq = 45.0, s1Att = 0.02, s1Dec = 0.15;
        Glide s2Gain { 0.5 }; double s2Freq = 80.0, s2Width = 0.6, s2Smooth = 0.05;
        Glide toneAmt, stabAmt;          // s2Gain is negative when Sub 2 is inverted
        bool any() const { return s1On || s2On || s1Sw.v > 0.0 || s2Sw.v > 0.0 || toneAmt.on() || stabAmt.on() || stSw.v > 0.0; }
        void snap() { s1Sw.t = s1On; s2Sw.t = s2On; stSw.t = stabAmt.t > 0.0; for (auto* g : { &s1Gain, &s2Gain, &toneAmt, &stabAmt, &s1Sw, &s2Sw, &stSw }) g->snap(); }   // the first settings: no glide

        // read-outs for the window
        double vIn = 0.0, vS1 = 0.0, vS2 = 0.0, vF = 0.0, vGr = 0.0;

        struct Out { double s1 = 0.0, s2 = 0.0, tone = 0.0, stab = 0.0; double sum() const { return s1 + s2 + tone + stab; } };

        void prepare (double sampleRate)
        {
            sr = sampleRate; auto kOf = [this] (double sec) { return 1.0 - std::exp (-1.0 / (sec * sr)); };
            k2 = kOf (0.002); k4 = kOf (0.004); k10 = kOf (0.010); k40 = kOf (0.040); k50 = kOf (0.050); k150 = kOf (0.150);
            gk = sr == 48000.0 ? 0.002 : 1.0 - std::pow (0.998, 48000.0 / sr); reset(); setBands();
        }
        void reset()
        {
            for (auto* b : { &lo1, &lo2, &trHp, &trLp1, &trLp2, &stLp1, &toLp, &toDc }) b->reset();
            env = trEnv = stEnv = amp1 = amp2 = 0.0; ph1 = ph2 = 0.0; f1 = 45.0; f2 = 40.0; tgt = 0.0; lastX = 0.0; since = 0; fHist[0] = fHist[1] = fHist[2] = 0.0;
            vIn = vS1 = vS2 = vF = vGr = 0.0; snap();
        }
        void setBands()
        {
            lo1.lowpass (sr, 220.0); lo2.lowpass (sr, 220.0);
            stLp1.lowpass (sr, 150.0);
            toLp.lowpass (sr, 900.0); toDc.highpass (sr, 18.0);
            const double w = 0.3 + 1.2 * s2Width, lo = std::max (20.0, s2Freq * std::pow (2.0, -w)), hi = std::min (600.0, s2Freq * std::pow (2.0, w));
            trHp.highpass (sr, lo); trLp1.lowpass (sr, hi); trLp2.lowpass (sr, hi); trLo = lo; trHi = hi;
        }
        // x: the (delayed) dry sound summed to mono; lowDryKept: how much of the input's lows remain after Swap (0..1)
        Out process (double x, double lowDryKept)
        {
            Out o;
            s1Sw.t = s1On; s2Sw.t = s2On; stSw.t = stabAmt.t > 0.0;                // a module switched off fades, it does not stop dead
            for (auto* g : { &s1Gain, &s2Gain, &toneAmt, &stabAmt, &s1Sw, &s2Sw, &stSw }) g->tick (gk);
            const double low = lo2.process (lo1.process (x));                    // the input's low range
            const double a = std::abs (low);
            env += (a - env) * (a > env ? k2 : k40);
            const double envDb = 20.0 * std::log10 (env + 1.0e-9);
            const double gate = std::clamp ((envDb + 66.0) / 6.0, 0.0, 1.0);    // under -66 dB: nothing is made
            vIn = env;
            // the tracker: a band around Freq, rising zero crossings with a hysteresis of a fifth of the band's own level
            const double tb = trLp2.process (trLp1.process (trHp.process (x)));
            const double ta = std::abs (tb);
            trEnv += (ta - trEnv) * (ta > trEnv ? k4 : k50);
            ++since;
            const double thr = 0.25 * trEnv;
            if (trEnv > 1.0e-4 && lastX <= thr && tb > thr && since > (int) (sr / (trHi * 1.2)))
            {
                const double f = sr / (double) since;
                if (f >= trLo * 0.9 && f <= trHi * 1.1) { fHist[2] = fHist[1]; fHist[1] = fHist[0]; fHist[0] = f; tgt = median3 (fHist[0], fHist[1] > 0 ? fHist[1] : f, fHist[2] > 0 ? fHist[2] : f); }
                since = 0;
            }
            lastX = tb;
            if (since > (int) (sr * 0.2)) { tgt = 0.0; since = (int) (sr * 0.2); fHist[0] = fHist[1] = fHist[2] = 0.0; }       // nothing heard for 200 ms: let go
            vF = tgt;

            // SUB 1
            if (s1On || s1Sw.v > 0.0)
            {
                double fT = s1Freq;
                if (s1Follow && tgt > 0.0)
                {
                    double n = tgt; while (n > 80.0) n *= 0.5; while (n < 30.0) n *= 2.0;
                    fT = 440.0 * std::pow (2.0, std::round (12.0 * std::log2 (n / 440.0)) / 12.0);
                }
                f1 += (fT - f1) * (1.0 - std::exp (-1.0 / (0.02 * sr)));
                const double tgtA = env * gate;
                amp1 += (tgtA - amp1) * (tgtA > amp1 ? 1.0 - std::exp (-1.0 / (std::max (0.001, s1Att) * sr)) : 1.0 - std::exp (-1.0 / (std::max (0.01, s1Dec) * sr)));
                ph1 += f1 / sr; if (ph1 >= 1.0) ph1 -= 1.0;
                o.s1 = std::sin (6.283185307179586 * ph1) * amp1 * s1Gain.v * 1.4142 * s1Sw.v;
                vS1 = amp1 * s1Gain.v * s1Sw.v;
            }
            else { amp1 = 0.0; vS1 = 0.0; }
            // SUB 2
            if (s2On || s2Sw.v > 0.0)
            {
                const double fT = tgt > 0.0 ? tgt * 0.5 : f2;
                f2 += (fT - f2) * (1.0 - std::exp (-1.0 / (std::max (0.002, s2Smooth) * sr)));
                const double tgtA = (tgt > 0.0 ? trEnv : 0.0) * gate;
                amp2 += (tgtA - amp2) * (tgtA > amp2 ? 1.0 - std::exp (-1.0 / (0.006 * sr)) : 1.0 - std::exp (-1.0 / (0.060 * sr)));
                ph2 += f2 / sr; if (ph2 >= 1.0) ph2 -= 1.0;
                o.s2 = std::sin (6.283185307179586 * ph2) * amp2 * s2Gain.v * 1.4142 * s2Sw.v;
                vS2 = amp2 * std::abs (s2Gain.v) * s2Sw.v;
            }
            else { amp2 = 0.0; vS2 = 0.0; }
            const double kept = low * lowDryKept, gen = o.s1 * 0.7071 + o.s2 * 0.7071;           // the mono level the generators add
            // TONE: the harmonics that saturating the lows and the bass together would make
            if (toneAmt.on())
            {
                const double xin = kept + gen, k = 1.0 + 5.0 * toneAmt.v, kt = tube ? k * (xin > 0.0 ? 1.5 : 0.45) : k;      // Tube bends one side sooner than the other (the octave comes in: warmer), Tape both the same
                const double s = std::tanh (kt * xin) / kt;
                o.tone = toLp.process (toDc.process (s - xin)) * toneAmt.v * 1.4142;
            }
            else { toLp.reset(); toDc.reset(); }
            // STABILISE: a compressor under 150 Hz on everything the low end is made of
            if (stabAmt.on() || stSw.v > 0.0)
            {
                const double sum = x * lowDryKept + gen + o.tone * 0.7071, lb = stLp1.process (sum), ab = std::abs (lb);   // one 12 dB split keeps the phase close to the dry sound's
                stEnv += (ab - stEnv) * (ab > stEnv ? k10 : k150);
                const double thr = -3.0 - 30.0 * stabAmt.v, lv = 20.0 * std::log10 (stEnv + 1.0e-9), gr = std::max (0.0, (lv - thr) * 0.75);   // 4:1
                vGr = gr;
                const double g = std::pow (10.0, (-gr + 0.6 * gr * gate) / 20.0);     // make-up follows the reduction
                o.stab = (g - 1.0) * lb * 1.4142 * stSw.v;
            }
            else { vGr = 0.0; stEnv = 0.0; stLp1.reset(); }
            return o;
        }

    private:
        static double median3 (double a, double b, double c) { return std::max (std::min (a, b), std::min (std::max (a, b), c)); }
        double sr = 48000.0, trLo = 40.0, trHi = 160.0;
        sk::Biquad lo1, lo2, trHp, trLp1, trLp2, stLp1, toLp, toDc;
        double env = 0.0, trEnv = 0.0, stEnv = 0.0, amp1 = 0.0, amp2 = 0.0, ph1 = 0.0, ph2 = 0.0, f1 = 45.0, f2 = 40.0, tgt = 0.0, lastX = 0.0, fHist[3] = {};
        int since = 0;
        Glide s1Sw, s2Sw, stSw; double gk = 0.002, k2 = 0.0, k4 = 0.0, k10 = 0.0, k40 = 0.0, k50 = 0.0, k150 = 0.0;     // Sub 1, Sub 2 and Stabilise in and out
    };
}
