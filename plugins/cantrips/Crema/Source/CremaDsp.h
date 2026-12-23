#pragma once

// Crema engine: a three-band upward and downward compressor (the OTT idea) with a Pull that blends it into your sound.
// Plain C++ (no JUCE).
//
// The sound is split into low, mid and high by Linkwitz-Riley crossovers (24 dB per octave) that add back flat (the same split as
// Reckoner's multiband: split at High Split, the low half split again at Low Split, the high band carries the all-pass of the low split).
// Each band has a peak detector (13 ms hold, 5 ms fall), and one gain in dB that is the lift from Up (below the Up line, up to 4:1,
// at most +24 dB, faded out over the 6 dB above Floor) minus the cut from Down (above the Down line, up to 20:1), smoothed with the
// band's attack (gain falling) and release (gain rising). Linked: both channels share the band's gain; Dual: each has its own.
// Each band comes out as its clean self x (1 - Pull) + Pull x its squeezed self x Level match x the band's Level, so at Pull 0 the bands
// add back to your sound exactly (only the crossovers' phase). Input drives only the squeezed part, so at Pull 0 Input does nothing.
// Level match compares the squeezed part (before the band Levels and Solo) with the clean bands over about 400 ms and turns the squeezed
// part toward them (at most 12 dB either way; it holds when the sound is near silence).
// Output, then a 1.5 ms look-ahead limiter at Ceiling (the only latency).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "CremaParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace crm
{
    class Dsp
    {
    public:
        static constexpr bool kMonoAsStereo = true;    // a mono track comes in as a pair (SkProcessor.h): the right side was silent
        struct View
        {
            float pull = 0.0f, shot = 0.0f;
            float inDb[3] = { -120.0f, -120.0f, -120.0f };    // each band's detector level, after Input
            float gainDb[3] = {};                              // each band's squeeze gain (+ lifted, - pressed)
            float outDb = -120.0f, matchDb = 0.0f;
            float xLo = 88.0f, xHi = 2500.0f;
            int solo = 0;
        };

        // where Down starts and where Up starts lifting below: each band's two lines (2.0.0; dBFS after Input, -24 and -40 by default)
        static constexpr double kMaxLift = 24.0;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            holdN = (int) std::lround (0.013 * sr);
            pkRel = std::exp (-1.0 / (0.005 * sr));
            smooth20 = std::exp (-1.0 / (0.02 * sr));
            shotUp = std::exp (-1.0 / (0.05 * sr));     // ~150 ms to get most of the way
            shotDown = std::exp (-1.0 / (0.13 * sr));   // ~400 ms back
            matchPow = std::exp (-1.0 / (0.4 * sr));
            matchGlide = std::exp (-1.0 / (0.3 * sr));
            limiter.prepare (sr, 1.5, 80.0, true);
            xs[0] = xs[1] = -1.0;
            dirty = true;
            reset();
        }

        void reset()
        {
            for (auto& c : ch) { for (auto& q : c.lpM) q.reset(); for (auto& q : c.hpM) q.reset(); for (auto& q : c.lp1) q.reset(); for (auto& q : c.hp1) q.reset(); c.ap1.reset(); }
            for (auto& d : det) { d.pk = 0.0; d.hold = 0; d.gDb = 0.0; }
            for (auto& l : lvDb) l = -120.0;
            pIn = pWet = 0.0; matchDb = 0.0; matchLin = 1.0; shotEnv = 0.0;
            limiter.reset();
            first = true; outPow = 0.0;
        }

        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        int getLatencySamples() const { return limiter.latency(); }

        void setParams (const float* v)
        {
            pull = v[pPull] * 0.01;
            const double up = v[pUp] * 0.01, down = v[pDown] * 0.01, t = v[pTime] * 0.01;
            shot = v[pShot] > 0.5f;
            const float upTrim[3] = { v[pLoUp], v[pMidUp], v[pHiUp] }, downTrim[3] = { v[pLoDown], v[pMidDown], v[pHiDown] };
            const float lvl[3] = { v[pLoLevel], v[pMidLevel], v[pHiLevel] };
            static const double timeScale[3] = { 1.5, 1.0, 0.6 };
            const double atkMs = 0.5 * std::pow (100.0, t), relMs = 20.0 * std::pow (40.0, t);
            for (int b = 0; b < 3; ++b)
            {
                const double au = std::clamp (up * upTrim[b] * 0.01, 0.0, 1.0), ad = std::clamp (down * downTrim[b] * 0.01, 0.0, 1.0);
                upSlope[b] = 1.0 - 1.0 / std::pow (4.0, au);
                downSlope[b] = 1.0 - 1.0 / std::pow (20.0, ad);
                atkC[b] = std::exp (-1.0 / (atkMs * timeScale[b] * 0.001 * sr));
                relC[b] = std::exp (-1.0 / (relMs * timeScale[b] * 0.001 * sr));
                levelT[b] = sk::dbToLin (lvl[b]);
                downThr[b] = v[pLoDownLine + b];
                upThr[b] = std::min ((double) v[pLoUpLine + b], downThr[b]);   // the lines never cross
            }
            inGain = sk::dbToLin (v[pInput]);
            floorDb = v[pFloor];
            linked = v[pLink] < 0.5f;
            match = v[pMatch] > 0.5f;
            delta = v[pDelta] > 0.5f;
            solo = (int) std::lround (v[pSolo]);
            outT = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            const double x1 = std::clamp ((double) v[pXLo], 30.0, sr * 0.2);
            const double x2 = std::clamp ((double) v[pXHi], x1 * 2.0, sr * 0.45);
            if (x1 != xs[0] || x2 != xs[1]) { xs[0] = x1; xs[1] = x2; redoFilters(); }
            if (first) { pullNow = pull; for (int b = 0; b < 3; ++b) levelNow[b] = levelT[b]; outNow = outT; inNow = inGain; first = false; }
        }

        inline void process (double inL, double inR, double* out)
        {
            out2 (inL, inR, out);
            for (int k = 2; k < 8; ++k) out[k] = 0.0;
        }

        // Both channels in, both out (out[0], out[1]); the surround wrapper calls this for each pair.
        inline void out2 (double inL, double inR, double* out)
        {
            // Pull, with a shot pulled toward 100%
            const double sTarget = shot ? 1.0 : 0.0;
            shotEnv = sTarget + (shotEnv - sTarget) * (sTarget > shotEnv ? shotUp : shotDown);
            pullNow = pull + (pullNow - pull) * smooth20;
            const double p = pullNow + (1.0 - pullNow) * shotEnv;
            outNow = outT + (outNow - outT) * smooth20;
            inNow = inGain + (inNow - inGain) * smooth20;

            if (++flushCount >= 64) { flushCount = 0; flushTiny(); }
            double b[2][3];
            split (ch[0], inL, b[0]);
            split (ch[1], inR, b[1]);

            double cleanL = 0.0, cleanR = 0.0, wetL = 0.0, wetR = 0.0, sumL = 0.0, sumR = 0.0;
            for (int i = 0; i < 3; ++i)
            {
                levelNow[i] = levelT[i] + (levelNow[i] - levelT[i]) * smooth20;
                double gl, gr;
                if (linked)
                {
                    const double a = std::max (std::abs (b[0][i]), std::abs (b[1][i])) * inNow;
                    gl = gr = bandGain (det[i], a, i);
                }
                else
                {
                    gl = bandGain (det[i], std::abs (b[0][i]) * inNow, i);
                    gr = bandGain (det[3 + i], std::abs (b[1][i]) * inNow, i);
                }
                const double wl = b[0][i] * inNow * gl, wr = b[1][i] * inNow * gr;
                cleanL += b[0][i]; cleanR += b[1][i];
                wetL += wl; wetR += wr;
                if (solo == 0 || solo == i + 1)
                {
                    sumL += (1.0 - p) * b[0][i] + p * wl * matchLin * levelNow[i];
                    sumR += (1.0 - p) * b[1][i] + p * wr * matchLin * levelNow[i];
                }
            }

            // level match: the squeezed part against the clean bands
            pIn = 0.5 * (cleanL * cleanL + cleanR * cleanR) + (pIn - 0.5 * (cleanL * cleanL + cleanR * cleanR)) * matchPow;
            pWet = 0.5 * (wetL * wetL + wetR * wetR) + (pWet - 0.5 * (wetL * wetL + wetR * wetR)) * matchPow;
            double target = 0.0;
            if (match)
            {
                if (pIn > 1.0e-7 && pWet > 1.0e-12) target = std::clamp (10.0 * std::log10 (pIn / pWet), -12.0, 12.0);
                else target = matchDb;   // hold through silence
            }
            matchDb = target + (matchDb - target) * matchGlide;
            matchLin = sk::dbToLin (matchDb);

            double o[2];
            if (delta) { o[0] = sumL - cleanL; o[1] = sumR - cleanR; }
            else { o[0] = sumL; o[1] = sumR; }
            o[0] *= outNow; o[1] *= outNow;
            outPow += (0.5 * (o[0] * o[0] + o[1] * o[1]) - outPow) * 0.0005;
            limiter.process (o, 2);
            out[0] = o[0]; out[1] = o[1];
        }

        void fillView (View& v) const
        {
            v.pull = (float) pull; v.shot = (float) shotEnv;
            for (int i = 0; i < 3; ++i)
            {
                v.inDb[i] = (float) lvDb[i];
                double g = det[i].gDb;
                if (! linked) g = 0.5 * (g + det[3 + i].gDb);
                v.gainDb[i] = (float) g;
            }
            v.outDb = (float) (10.0 * std::log10 (std::max (1.0e-12, outPow)) + 3.01);
            v.matchDb = (float) matchDb;
            v.xLo = (float) xs[0]; v.xHi = (float) xs[1];
            v.solo = solo;
        }

        double bandGainDb (int i) const { return det[i].gDb; }
        double matchGainDb() const { return matchDb; }

    private:
        struct Det { double pk = 0.0, gDb = 0.0; int hold = 0; };
        struct Chan { sk::Biquad lpM[2], hpM[2], lp1[2], hp1[2], ap1; };

        inline double bandGain (Det& d, double a, int i)
        {
            if (a >= d.pk) { d.pk = a; d.hold = holdN; } else if (d.hold > 0) --d.hold; else d.pk *= pkRel;
            const double lv = 20.0 * std::log10 (std::max (1.0e-9, d.pk));
            lvDb[i] += (lv - lvDb[i]) * 0.002;
            double target = 0.0;
            if (lv > downThr[i]) target -= (lv - downThr[i]) * downSlope[i];
            if (lv < upThr[i])
            {
                const double fade = std::clamp ((lv - floorDb) / 6.0, 0.0, 1.0);
                target += std::min (kMaxLift, (upThr[i] - lv) * upSlope[i]) * fade;
            }
            d.gDb = target < d.gDb ? target + (d.gDb - target) * atkC[i] : target + (d.gDb - target) * relC[i];
            if (std::abs (d.gDb) < 1.0e-12) d.gDb = 0.0;
            return std::exp (d.gDb * 0.11512925464970229);
        }

        // the host turns denormals off, but a tail must not depend on it: tiny filter states go to zero
        void flushTiny()
        {
            auto f = [] (sk::Biquad& q) { if (std::abs (q.z1) < 1.0e-25) q.z1 = 0.0; if (std::abs (q.z2) < 1.0e-25) q.z2 = 0.0; };
            for (auto& c : ch) { for (auto& q : c.lpM) f (q); for (auto& q : c.hpM) f (q); for (auto& q : c.lp1) f (q); for (auto& q : c.hp1) f (q); f (c.ap1); }
            for (auto& d : det) if (d.pk < 1.0e-20) d.pk = 0.0;
            if (pIn < 1.0e-30) pIn = 0.0;
            if (pWet < 1.0e-30) pWet = 0.0;
            if (outPow < 1.0e-30) outPow = 0.0;
        }

        static void allpass (sk::Biquad& q, double sr, double f)
        {
            const double w0 = sk::twoPi * std::clamp (f, 10.0, sr * 0.47) / sr, al = std::sin (w0) / (2.0 * 0.70710678118654752), cs = std::cos (w0), a0 = 1.0 + al;
            q.b0 = (1.0 - al) / a0; q.b1 = -2.0 * cs / a0; q.b2 = (1.0 + al) / a0; q.a1 = -2.0 * cs / a0; q.a2 = (1.0 - al) / a0;
        }
        void redoFilters()
        {
            for (auto& c : ch)
            {
                for (int k = 0; k < 2; ++k)
                {
                    c.lpM[k].lowpass (sr, xs[1]); c.hpM[k].highpass (sr, xs[1]);
                    c.lp1[k].lowpass (sr, xs[0]); c.hp1[k].highpass (sr, xs[0]);
                }
                allpass (c.ap1, sr, xs[0]);
            }
        }
        static inline void split (Chan& c, double x, double* o)
        {
            double lo = x, hi = x;
            for (int k = 0; k < 2; ++k) { lo = c.lpM[k].process (lo); hi = c.hpM[k].process (hi); }
            hi = c.ap1.process (hi);
            double l0 = lo, l1 = lo;
            for (int k = 0; k < 2; ++k) { l0 = c.lp1[k].process (l0); l1 = c.hp1[k].process (l1); }
            o[0] = l0; o[1] = l1; o[2] = hi;
        }

        double sr = 48000.0, xs[2] = { -1.0, -1.0 };
        Chan ch[2];
        Det det[6];
        double lvDb[3] = { -120.0, -120.0, -120.0 };
        double upThr[3] = { -40.0, -40.0, -40.0 }, downThr[3] = { -24.0, -24.0, -24.0 }, upSlope[3] = {}, downSlope[3] = {}, atkC[3] = {}, relC[3] = {}, levelT[3] = { 1, 1, 1 }, levelNow[3] = { 1, 1, 1 };
        double pull = 0.4, pullNow = 0.4, inGain = 1.0, floorDb = -60.0, outT = 1.0, outNow = 1.0, inNow = 1.0;
        double smooth20 = 0.999, shotUp = 0.999, shotDown = 0.999, shotEnv = 0.0, matchPow = 0.9999, matchGlide = 0.9999;
        double pIn = 0.0, pWet = 0.0, matchDb = 0.0, matchLin = 1.0, outPow = 0.0, pkRel = 0.996;
        int holdN = 624, solo = 0, flushCount = 0;
        bool shot = false, linked = true, match = true, delta = false, first = true, dirty = true;
        sk::Limiter limiter;
    };

    // Surround: every pair (L R) (C) (Ls Rs) (Lsr Rsr) gets its own Crema (a centre is a pair of one); the LFE is only delayed by the
    // limiter's look-ahead, so it stays in time. Mono and stereo are the front pair alone.
    class Multi
    {
    public:
        using View = Dsp::View;

        void prepare (double sr)
        {
            for (auto& e : eng) e.prepare (sr);
            lfeLen = eng[0].getLatencySamples();
            lfe.assign ((size_t) lfeLen + 1, 0.0); lfePos = 0;
        }
        void reset() { for (auto& e : eng) e.reset(); std::fill (lfe.begin(), lfe.end(), 0.0); lfePos = 0; }
        void setParams (const float* v) { for (auto& e : eng) e.setParams (v); }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        int getLatencySamples() const { return eng[0].getLatencySamples(); }
        void fillView (View& v) const { eng[0].fillView (v); }

        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            double o[2], res[8] = {};
            eng[0].out2 (in[0], n >= 2 ? in[1] : in[0], o);
            res[0] = o[0]; if (n >= 2) res[1] = o[1];
            if (n >= 6)
            {
                eng[1].out2 (in[2], in[2], o); res[2] = o[0];
                if (! lfe.empty()) { lfe[(size_t) lfePos] = in[3]; lfePos = (lfePos + 1) % (int) lfe.size(); res[3] = lfe[(size_t) lfePos]; }
                eng[2].out2 (in[4], in[5], o); res[4] = o[0]; res[5] = o[1];
            }
            if (n >= 8) { eng[3].out2 (in[6], in[7], o); res[6] = o[0]; res[7] = o[1]; }
            for (int k = 0; k < 8; ++k) out[k] = k < n ? res[k] : 0.0;
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

        Dsp& engine (int p) { return eng[(size_t) p]; }

    private:
        std::array<Dsp, 4> eng;
        std::vector<double> lfe; int lfePos = 0, lfeLen = 0;
    };
}
