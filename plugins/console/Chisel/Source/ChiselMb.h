// Chisel's multiband compressor (1.10.0): the sound is split into 3 or 4 bands by Linkwitz-Riley (24 dB per octave) crossovers that add back flat,
// every band has its own compressor (threshold, ratio, attack, release, gain), both channels of a pair turn down together, and the bands add back up.
// The detector holds each band's peak (13 ms, then a 5 ms fall), so a steady tone is compressed by the dial's ratio; Character's feedback is
// made up for in the slope, so the static ratio is the dial's at any Character. Comp Mix blends dry and compressed band by band (the dry
// signal carries the crossovers' phase too, so nothing cancels at the crossovers).
// Plain C++ (no JUCE). In 1 Band mode Chisel's own single compressor runs and none of this is touched.
#pragma once
#include "SkDsp.h"
#include <algorithm>
#include <array>
#include <vector>
#include <cmath>

namespace rkn
{
    class MbComp
    {
    public:
        static constexpr int kMax = 4;

        struct Band { double thr = -18.0, ratio = 2.0, atk = 0.01, rel = 0.1, gainDb = 0.0; };

        void prepare (double sampleRate)
        {
            sr = sampleRate; late.assign ((size_t) ((int) std::lround (0.003 * sr) + 1), {}); lw = 0; xs[0] = xs[1] = xs[2] = -1.0; live = false; k002 = sr == 48000.0 ? 0.002 : 1.0 - std::pow (0.998, 48000.0 / sr); kGl = 1.0 - std::exp (-1.0 / (0.010 * sr));
            holdN = (int) std::lround (0.013 * sr); pkRel = std::exp (-1.0 / (0.005 * sr));
            reset();
        }
        void reset()
        {
            for (auto& c : ch) { for (auto& q : c.lpM) q.reset(); for (auto& q : c.hpM) q.reset(); for (auto& q : c.lp1) q.reset(); for (auto& q : c.hp1) q.reset();
                                 for (auto& q : c.lp3) q.reset(); for (auto& q : c.hp3) q.reset(); c.ap1.reset(); c.ap3.reset(); }
            for (int b = 0; b < kMax; ++b) { gr[b] = 0.0; grPrev[b] = 0.0; pw[b] = 0.0; lvDb[b] = -120.0; pk[b] = 0.0; hold[b] = 0; }
            live = false; cnt = 0; std::fill (late.begin(), late.end(), std::array<double, 8> {}); lw = 0;
        }

        // n = 3 or 4 bands, f = the crossover frequencies (x1 < x2 < x3), bands = one setting for each band
        void setup (int n_, const double* f, const Band* bands, double knee_, double character_, bool rms_, int solo_)
        {
            n_ = std::clamp (n_, 3, 4); if (n_ != n) { n = n_; reset(); }
            double x1 = std::clamp (f[0], 30.0, 8000.0), x2 = std::clamp (f[1], x1 * 1.25, 12000.0), x3 = std::clamp (f[2], x2 * 1.25, sr * 0.45);
            want[0] = x1; want[1] = x2; want[2] = x3;
            if (! live && (x1 != xs[0] || x2 != xs[1] || x3 != xs[2])) { xs[0] = x1; xs[1] = x2; xs[2] = x3; redo(); }     // while it runs they glide there (process)
            knee = knee_; character = character_; rms = rms_; solo = solo_ > n ? 0 : solo_;                             // (a Solo of a band that is not in use is no Solo: it was silence)
            for (int b = 0; b < n; ++b)
            {
                band[b] = bands[b];
                atkC[b] = std::exp (-1.0 / (std::max (0.05, bands[b].atk * 1000.0) * 0.001 * sr));
                relC[b] = std::exp (-1.0 / (std::max (1.0, bands[b].rel * 1000.0) * 0.001 * sr));
                slope[b] = feedbackSlope (bands[b].ratio, character, std::min (atkC[b], relC[b]));
                gLin[b] = std::pow (10.0, bands[b].gainDb / 20.0);
            }
        }

        // Look-ahead (1.30.0): each band hears itself now, its gain goes on the band as it was d samples ago (3 ms at most)
        void setDelay (int d) { lookN = std::clamp (d, 0, std::max (0, (int) late.size() - 1)); }

        // x[2] in, x[2] out. The two channels of a pair share every band's gain. Each band comes out as (1 - mix) of itself plus mix x its
        // compressed self x mk (the makeup) x extra (a further turn-down from the pair link, on the compressed part).
        void process (const double* in, double* out, double mix = 1.0, double mk = 1.0, double extra = 1.0)
        {
            if (! live) { for (int i = 0; i < kMax; ++i) { gNow[i] = gLin[i]; sNow[i] = solo == 0 || solo == i + 1 ? 1.0 : 0.0; } live = true; }
            if ((++cnt & 15) == 0 && (xs[0] != want[0] || xs[1] != want[1] || xs[2] != want[2]))
            {
                const double a = 1.0 - std::exp (-16.0 / (0.010 * sr));
                for (int i = 0; i < 3; ++i) { const double q = want[i] / xs[i]; xs[i] = std::abs (q - 1.0) < 5.0e-4 ? want[i] : xs[i] * std::pow (q, a); }
                redo();
            }
            double b[2][4] = {};
            for (int c = 0; c < 2; ++c) split (ch[c], in[c], b[c]);
            double sumL = 0.0, sumR = 0.0;
            auto& slot = late[(size_t) lw]; for (int i = 0; i < 4; ++i) { slot[(size_t) i] = b[0][i]; slot[(size_t) (4 + i)] = b[1][i]; }
            int from = lw - lookN; if (from < 0) from += (int) late.size();
            const auto& old = late[(size_t) from]; if (++lw >= (int) late.size()) lw = 0;
            for (int i = 0; i < n; ++i)
            {
                const double pl = std::abs (b[0][i]), pr = std::abs (b[1][i]);
                double lv;
                if (rms) { pw[i] += (std::max (b[0][i] * b[0][i], b[1][i] * b[1][i]) - pw[i]) * k002; lv = 10.0 * std::log10 (std::max (1.0e-12, pw[i])) + 3.01; }
                else
                {   // the peak, held over a cycle of a low note, then falling (a raw |x| made the gain follow the waveform)
                    const double a = std::max (pl, pr);
                    if (a >= pk[i]) { pk[i] = a; hold[i] = holdN; } else if (hold[i] > 0) --hold[i]; else pk[i] *= pkRel;
                    lv = 20.0 * std::log10 (std::max (1.0e-6, pk[i]));
                }
                lvDb[i] += (lv - lvDb[i]) * 0.01;
                const double target = grFromSlope (lv - character * grPrev[i], band[i].thr, slope[i], knee);
                gr[i] = target > gr[i] ? target + (gr[i] - target) * atkC[i] : target + (gr[i] - target) * relC[i];
                grPrev[i] = gr[i];
                gNow[i] += (gLin[i] - gNow[i]) * kGl; sNow[i] += ((solo == 0 || solo == i + 1 ? 1.0 : 0.0) - sNow[i]) * kGl;       // Gain and Solo glide over about 10 ms
                const double g = ((1.0 - mix) + mix * std::pow (10.0, -gr[i] / 20.0) * gNow[i] * mk * extra) * sNow[i];
                sumL += old[(size_t) i] * g; sumR += old[(size_t) (4 + i)] * g;
            }
            out[0] = sumL; out[1] = sumR;
        }

        double maxGr() const { double m = 0.0; for (int i = 0; i < n; ++i) m = std::max (m, gr[i]); return m; }
        int bands() const { return n; }
        double grOf (int i) const { return gr[i]; }
        double levelOf (int i) const { return lvDb[i]; }
        double xover (int i) const { return xs[i]; }

        static double compGr (double inDb, double thr, double ratio, double knee) { return grFromSlope (inDb, thr, 1.0 - 1.0 / std::max (1.0, ratio), knee); }
        static double grFromSlope (double inDb, double thr, double slope, double knee)
        {
            const double over = inDb - thr;
            if (knee > 0.01 && over > -knee * 0.5 && over < knee * 0.5) return slope * (over + knee * 0.5) * (over + knee * 0.5) / (2.0 * knee);
            return over <= 0.0 ? 0.0 : over * slope;
        }
        // The slope that gives the dial's ratio although Character feeds the reduction back (the detector sees level - Character x GR, so a
        // slope s comes out as s / (1 + Character s)): s = t / (1 - Character t) for the wanted t = 1 - 1 / ratio. The loop gain Character x s
        // is held at 4 at most, as in a feedback compressor (it also makes the attack and release up to 5 times quicker), so at high
        // Character the ratio tops out: 5:1 at 100, 9:1 at 90; and where the loop with the smoothing (coefficient a) could ring.
        static double feedbackSlope (double ratio, double character, double a)
        {
            const double t = 1.0 - 1.0 / std::max (1.0, ratio);
            if (character <= 1.0e-6) return t;
            const double kMax = std::min (4.0, a / std::max (1.0e-9, 1.0 - a));
            const double den = 1.0 - character * t;
            const double s = den > 1.0e-9 ? t / den : 1.0e9;
            return std::min (s, kMax / character);
        }
        double meanGr() const { double m = 0.0; for (int i = 0; i < n; ++i) m += gr[i]; return m / (double) n; }

    private:
        struct Chan { sk::Biquad lpM[2], hpM[2], lp1[2], hp1[2], lp3[2], hp3[2], ap1, ap3; };

        static void allpass (sk::Biquad& q, double sr, double f)
        {
            const double w0 = 6.283185307179586 * std::clamp (f, 10.0, sr * 0.47) / sr, al = std::sin (w0) / (2.0 * 0.70710678), cs = std::cos (w0), a0 = 1.0 + al;
            q.b0 = (1.0 - al) / a0; q.b1 = -2.0 * cs / a0; q.b2 = (1.0 + al) / a0; q.a1 = -2.0 * cs / a0; q.a2 = (1.0 - al) / a0;
        }
        void redo()
        {
            // 4 bands: split at x2, the low half at x1, the high half at x3 (each half carries the all-pass of the split it does not cross).
            // 3 bands: split at x2, the low half at x1, the high band carries the all-pass of x1.
            for (auto& c : ch)
                for (int k = 0; k < 2; ++k)
                {
                    c.lpM[k].lowpass (sr, xs[1]); c.hpM[k].highpass (sr, xs[1]);
                    c.lp1[k].lowpass (sr, xs[0]); c.hp1[k].highpass (sr, xs[0]);
                    c.lp3[k].lowpass (sr, xs[2]); c.hp3[k].highpass (sr, xs[2]);
                }
            for (auto& c : ch) { allpass (c.ap1, sr, xs[0]); allpass (c.ap3, sr, xs[2]); }
        }
        void split (Chan& c, double x, double* o) const
        {
            double lo = x, hi = x;
            for (int k = 0; k < 2; ++k) { lo = c.lpM[k].process (lo); hi = c.hpM[k].process (hi); }
            if (n == 4)
            {
                lo = c.ap3.process (lo); hi = c.ap1.process (hi);
                double l0 = lo, l1 = lo, h2 = hi, h3 = hi;
                for (int k = 0; k < 2; ++k) { l0 = c.lp1[k].process (l0); l1 = c.hp1[k].process (l1); h2 = c.lp3[k].process (h2); h3 = c.hp3[k].process (h3); }
                o[0] = l0; o[1] = l1; o[2] = h2; o[3] = h3;
            }
            else
            {
                hi = c.ap1.process (hi);
                double l0 = lo, l1 = lo;
                for (int k = 0; k < 2; ++k) { l0 = c.lp1[k].process (l0); l1 = c.hp1[k].process (l1); }
                o[0] = l0; o[1] = l1; o[2] = hi; o[3] = 0.0;
            }
        }

        double sr = 48000.0, xs[3] = { -1.0, -1.0, -1.0 }, want[3] = { -1.0, -1.0, -1.0 }, k002 = 0.002, kGl = 0.002, gNow[kMax] = { 1, 1, 1, 1 }, sNow[kMax] = { 1, 1, 1, 1 }, knee = 6.0, character = 0.0;
        int n = 3, solo = 0; bool rms = false, live = false; unsigned cnt = 0;
        Chan ch[2]; Band band[kMax]; std::vector<std::array<double, 8>> late { 1 }; int lw = 0, lookN = 0;
        double atkC[kMax] = {}, relC[kMax] = {}, gLin[kMax] = { 1, 1, 1, 1 }, gr[kMax] = {}, grPrev[kMax] = {}, pw[kMax] = {}, lvDb[kMax] = { -120, -120, -120, -120 };
        double slope[kMax] = { 0.5, 0.5, 0.5, 0.5 }, pk[kMax] = {}, pkRel = 0.996; int hold[kMax] = {}, holdN = 624;
    };
}
