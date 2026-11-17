#pragma once

// Hallmark DSP: the export guard for the master bus. Every sound leaves the studio
// at the same standard: a fixed peak, never quieter than its loudness floor, as loud
// as it can be without squashing.
//
//   Meters  - two BS.1770 Momentary meters (K-weighted, 400 ms window in 10 ms
//             hops, no gate; LFE left out, surrounds x1.41), one on what comes in
//             and one on what goes out, plus sample peaks. 1, 2, 6 or 8 channels.
//   Measure - press MEASURE and play the asset once. While it is armed the meters
//             keep their maxima (Momentary Max and peak); when the transport
//             stops (or you press MEASURE again) the pass is finished.
//   Gain    - floor  = max (Mix + 3 LU, -16 MM)
//             gain   = max (Peak - dry peak, floor - dry MM) + Push + correction
//             i.e. the sound is first brought up to the Peak (what the render's
//             own normalize would do), and lifted further, through a limiter, only
//             if that leaves it under the floor. The correction is what a pass
//             shows the limiter took away from the loudness: pass 2 and 3 close
//             the gap, so the verdict you read is of the real output.
//   Limiter - the kit's look-ahead limiter (2 ms, linked across channels) at the
//             Peak, so the sample peak never passes it.
//   Verdict - NOT MEASURED / MEASURING / PLAY AGAIN / TOO QUIET / SQUASHED / OK,
//             from the last verified pass. PSR = peak - Momentary Max.
//   Hear Original - the delayed input, for comparing (10 ms crossfade).
//
// The measurement (dry peak and loudness, last pass, correction) is saved with the
// session. Changing Mix, Push or Peak asks for a fresh pass.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "HallmarkParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace hlm
{
    // ITU-R BS.1770 K-weighting for any sample rate (shelf, then high-pass).
    struct KWeight
    {
        sk::Biquad shelf, hp;
        void prepare (double sr)
        {
            {
                const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
                const double K = std::tan (sk::pi * f0 / sr), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
                const double a0 = 1.0 + K / Q + K * K;
                shelf.b0 = (Vh + Vb * K / Q + K * K) / a0; shelf.b1 = 2.0 * (K * K - Vh) / a0; shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
                shelf.a1 = 2.0 * (K * K - 1.0) / a0; shelf.a2 = (1.0 - K / Q + K * K) / a0;
            }
            {
                const double f0 = 38.13547087602444, Q = 0.5003270373238773;
                const double K = std::tan (sk::pi * f0 / sr), a0 = 1.0 + K / Q + K * K;
                hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
                hp.a1 = 2.0 * (K * K - 1.0) / a0; hp.a2 = (1.0 - K / Q + K * K) / a0;
            }
            reset();
        }
        void reset() { shelf.reset(); hp.reset(); }
        inline double process (double x) { return hp.process (shelf.process (x)); }
    };

    inline double toDb (double lin) { return lin > 1.0e-9 ? 20.0 * std::log10 (lin) : -180.0; }

    // Momentary loudness (400 ms, 10 ms hops) with a held maximum and a sample peak.
    struct Meter
    {
        static constexpr int Blocks = 40;
        std::array<KWeight, 8> kw;
        std::array<double, 8> w {};
        std::array<double, Blocks> ring {};
        int blockLen = 480, bp = 0, rp = 0;
        double acc = 0.0, mm = -120.0, maxMM = -120.0, peak = 0.0;

        void prepare (double sr)
        {
            blockLen = std::max (16, (int) std::lround (sr * 0.01));
            for (auto& k : kw) k.prepare (sr);
            reset();
        }
        // weights per channel of the engine's list (BS.1770: surrounds x1.41, LFE left out)
        void setWeights (const double* ww, int num) { for (int c = 0; c < 8; ++c) w[(size_t) c] = c < num ? ww[c] : 0.0; }
        void reset()
        {
            for (auto& k : kw) k.reset();
            ring.fill (0.0);
            bp = rp = 0; acc = 0.0; mm = -120.0;
        }
        void resetStats() { maxMM = -120.0; peak = 0.0; }

        inline void push (const double* x, int num)
        {
            double e = 0.0;
            for (int c = 0; c < num; ++c)
            {
                peak = std::max (peak, std::abs (x[c]));
                if (w[(size_t) c] > 0.0)
                {
                    const double y = kw[(size_t) c].process (x[c]);
                    e += w[(size_t) c] * y * y;
                }
            }
            acc += e;
            if (++bp >= blockLen)
            {
                ring[(size_t) rp] = acc / (double) blockLen;
                if (++rp >= Blocks) rp = 0;
                acc = 0.0; bp = 0;
                double s = 0.0;
                for (double v : ring) s += v;
                mm = s > 1.0e-12 ? -0.691 + 10.0 * std::log10 (s / (double) Blocks) : -120.0;
                maxMM = std::max (maxMM, mm);
            }
        }
    };

    enum Verdict { vNone = 0, vMeasuring, vAgain, vQuiet, vSquashed, vOk };

    class Dsp
    {
    public:
        struct View
        {
            float liveMM = -120;                  // the output now (Momentary)
            float dryPk = -120, dryMM = -120;     // the input, last pass (peak dBFS, Momentary Max)
            float outPk = -120, outMM = -120;     // the output, last pass (or so far, while measuring)
            float floorMM = -9, targetMM = -9;    // the loudness floor, and where the gain is aiming
            float gainDb = 0, grDb = 0;           // the gain being applied, the limiter's reduction now
            float ceiling = -1, minPsr = 6, mix = -12;
            int   verdict = 0, armed = 0, measured = 0, passes = 0, sr = 48000, channels = 2;
        };

        Dsp() = default;
        // Lock Randomness restarts the engine: keep the measurement, restart the audio.
        Dsp& operator= (const Dsp& o)
        {
            if (this != &o) { sr = o.sr; if (sr > 0.0 && ! dly.empty()) reset(); dirty = true; }
            return *this;
        }
        Dsp (const Dsp&) = default;

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            dryM.prepare (sr);
            outM.prepare (sr);
            lim.prepare (sr, 2.0);
            dly.assign ((size_t) (8 * (lim.latency() + 1)), 0.0);
            gCoef = 1.0 - sk::timeCoef (0.020, sr);
            oCoef = 1.0 - sk::timeCoef (0.010, sr);
            dirty = true;
            reset();
        }

        void reset()
        {
            dryM.reset(); outM.reset();
            lim.reset();
            std::fill (dly.begin(), dly.end(), 0.0);
            dp = 0; oMix = original ? 1.0 : 0.0;
            gLin = gTarget;
        }

        // Which kit slots (L R C LFE Ls Rs Lsr Rsr = bits 0 to 7) the host has: quad is L R Ls Rs (bits 0, 1, 4, 5), 5.0 is no LFE, and so on.
        // A track with only the LFE is measured as it is; with other channels the LFE is left out of the loudness.
        void setLayoutMask (int mask, bool fromHost = true)
        {
            mask &= 0xFF;
            if (mask == 0) mask = 0x03;
            if (fromHost) maskSet = true;
            if (mask == layoutMask && curN > 0 && ! dirtyMask) return;
            dirtyMask = false;
            layoutMask = mask;
            curN = 0;
            double ww[8] = {};
            for (int k = 0; k < 8; ++k)
                if (mask & (1 << k))
                {
                    slot[curN] = k;
                    ww[curN++] = k == 3 ? (mask == 0x08 ? 1.0 : 0.0) : (k >= 4 ? 1.41 : 1.0);
                }
            dryM.setWeights (ww, curN); outM.setWeights (ww, curN);
            dryM.reset(); outM.reset(); lim.reset();
            std::fill (dly.begin(), dly.end(), 0.0);
        }

        int getLatencySamples() const { return lim.latency(); }

        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}

        // 0: MEASURE (arm / finish a pass), 1: clear the measurement
        void command (int c)
        {
            if (c == 0)
            {
                if (armed) finishPass();
                else { armed = true; played = false; touched = false; dryM.resetStats(); outM.resetStats(); }
            }
            else if (c == 1)
            {
                armed = false; played = false;
                measured = false; outValid = false; corr = 0.0; passes = 0; havePrev = false;
                computeGain();
            }
        }

        // The pass ends by itself when the transport stops after having played.
        void setTransport (double, double, bool playing)
        {
            if (! armed) { played = false; return; }
            if (playing) played = true;
            else if (played) finishPass();
        }

        //======================================================================
        void setParams (const float* v)
        {
            if (hasStaged) { takeStaged(); hasStaged = false; dirty = true; }
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;

            const bool aim = std::abs (v[pMix] - mix) > 1.0e-6 || std::abs (v[pPush] - push) > 1.0e-6 || std::abs (v[pCeiling] - ceilDb) > 1.0e-6;
            mix = v[pMix]; push = v[pPush]; ceilDb = v[pCeiling]; minPsr = v[pMinPsr];
            original = v[pOriginal] > 0.5f;
            lim.setCeiling (std::pow (10.0, ceilDb / 20.0));
            if (aim)
            {
                corr = 0.0; passes = 0; outValid = false; havePrev = false;   // the settings changed: the last pass no longer says anything
                if (armed) touched = true;
            }
            computeGain();
        }

        //======================================================================
        inline void processMulti (const double* in, int numIn, double* out)
        {
            if (! maskSet) setLayoutMask (numIn <= 1 ? 0x01 : numIn == 2 ? 0x03 : numIn <= 6 ? 0x3F : 0xFF, false);
            const int n = curN;

            double x[8] = {}, y[8] = {}, xd[8] = {};
            for (int c = 0; c < n; ++c) x[c] = in[slot[c]];
            dryM.push (x, n);

            gLin += (gTarget - gLin) * gCoef;
            for (int c = 0; c < n; ++c) y[c] = x[c] * gLin;

            // the input, delayed like the limiter delays it (for Hear Original)
            const int len = lim.latency() + 1;
            for (int c = 0; c < n; ++c) dly[(size_t) (8 * dp + c)] = x[c];
            const int rd = (dp + 1) % len;
            for (int c = 0; c < n; ++c) xd[c] = dly[(size_t) (8 * rd + c)];
            if (++dp >= len) dp = 0;

            lim.process (y, n);
            outM.push (y, n);

            oMix += ((original ? 1.0 : 0.0) - oMix) * oCoef;
            for (int c = 0; c < 8; ++c) out[c] = 0.0;
            for (int c = 0; c < n; ++c) out[slot[c]] = y[c] + (xd[c] - y[c]) * oMix;
        }

        void fillView (View& vw) const
        {
            vw.liveMM = (float) outM.mm;
            vw.dryPk = (float) toDb (dryPk);
            vw.dryMM = (float) dryMMmax;
            if (armed) { vw.outPk = (float) toDb (outM.peak); vw.outMM = (float) outM.maxMM; }
            else { vw.outPk = (float) toDb (outPk); vw.outMM = (float) outMMmax; }
            vw.floorMM = (float) floorMM; vw.targetMM = (float) targetMM;
            vw.gainDb = (float) gainDb;
            vw.grDb = (float) toDb (std::min (1.0, lim.gainReduction()));
            vw.ceiling = (float) ceilDb; vw.minPsr = (float) minPsr; vw.mix = (float) mix;
            vw.armed = armed ? 1 : 0; vw.measured = measured ? 1 : 0; vw.passes = passes;
            vw.sr = (int) std::lround (sr); vw.channels = curN;
            vw.verdict = verdict();
        }

        int verdict() const
        {
            if (armed) return vMeasuring;
            if (! measured) return vNone;
            if (! outValid) return vAgain;
            const double psr = toDb (outPk) - outMMmax;
            if (outMMmax < floorMM - 0.5) return vQuiet;
            if (psr < minPsr) return vSquashed;
            return vOk;
        }

        // The measurement is saved with the session ("hlm1 measured valid dryPk dryMM outPk outMM corr passes").
        std::string saveExtra() const
        {
            if (! measured) return {};
            char b[256];
            std::snprintf (b, sizeof b, "hlm1 %d %.9g %.9g %.9g %.9g %.9g %d", outValid ? 1 : 0, dryPk, dryMMmax, outPk, outMMmax, corr, passes);
            return b;
        }
        bool loadExtra (const std::string& s)
        {
            if (hasStaged) return false;
            staged = s; hasStaged = true;
            return true;
        }

    private:
        void takeStaged()
        {
            int valid = 0, ps = 0;
            double dpk = 0, dmm = 0, opk = 0, omm = 0, cr = 0;
            if (std::sscanf (staged.c_str(), "hlm1 %d %lf %lf %lf %lf %lf %d", &valid, &dpk, &dmm, &opk, &omm, &cr, &ps) == 7 && dpk > 0.0)
            {
                measured = true; outValid = valid != 0; dryPk = dpk; dryMMmax = dmm; outPk = opk; outMMmax = omm; corr = cr; passes = ps; havePrev = false;
            }
            else { measured = false; outValid = false; corr = 0.0; passes = 0; }
            armed = false; played = false;
        }

        void computeGain()
        {
            floorMM = std::max (mix + kMinOverMix, kAbsFloor);
            if (measured)
            {
                const double base = std::max (ceilDb - toDb (dryPk), floorMM - dryMMmax);
                targetMM = dryMMmax + base + push;
                gainDb = std::max (-40.0, std::min (48.0, base + push + corr));
            }
            else { targetMM = floorMM + push; gainDb = 0.0; }
            gTarget = std::pow (10.0, gainDb / 20.0);
        }

        // A pass is over: keep what the meters heard, and decide whether the gain needs another.
        void finishPass()
        {
            armed = false; played = false;
            const double dPk = dryM.peak, dMM = dryM.maxMM, oPk = outM.peak, oMM = outM.maxMM;
            if (dPk < 1.0e-5 || dMM < -100.0) return;   // nothing was heard: leave the last measurement alone

            const bool same = measured && ! touched && std::abs (dMM - dryMMmax) < 0.5 && std::abs (toDb (dPk) - toDb (dryPk)) < 0.5;
            dryPk = dPk; dryMMmax = dMM; measured = true;
            if (! same)
            {
                // a new sound: this pass ran at the wrong gain, so only its input counts
                corr = 0.0; passes = 1; outValid = false; havePrev = false;
                computeGain();
                return;
            }
            outPk = oPk; outMMmax = oMM; ++passes;
            computeGain();
            // How far the loudness is from where it is aiming, and how much of each dB of gain the limiter lets through
            // (a secant step: 1 when it is not limiting, much less when it is squashing).
            const double gNow = gainDb, err = targetMM - oMM;
            double slope = 0.7;
            if (havePrev && std::abs (gNow - prevG) > 0.05) slope = std::max (0.1, std::min (1.0, (oMM - prevOut) / (gNow - prevG)));
            prevG = gNow; prevOut = oMM; havePrev = true;
            outValid = true;
            if (std::abs (err) > 0.4 && passes < 7 && slope > 0.12)
            {
                const double c = std::max (-6.0, std::min (24.0, corr + err / slope));
                if (std::abs (c - corr) > 0.05) { corr = c; outValid = false; computeGain(); }
            }
        }

        double sr = 48000.0;
        Meter dryM, outM;
        sk::Limiter lim;
        std::vector<double> dly;
        int dp = 0, curN = 0, layoutMask = 0, slot[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
        bool maskSet = false, dirtyMask = false;
        double gLin = 1.0, gTarget = 1.0, gCoef = 0.001, oMix = 0.0, oCoef = 0.01;
        std::array<float, kNumParams> last { { 1e9f, 1e9f, 1e9f, 1e9f, 1e9f } };
        bool dirty = true;

        // parameters
        double mix = -12.0, push = 0.0, ceilDb = -1.0, minPsr = 6.0;
        bool original = false;

        // the measurement
        bool measured = false, outValid = false, armed = false, played = false, touched = false;
        double dryPk = 0.0, dryMMmax = -120.0, outPk = 0.0, outMMmax = -120.0, corr = 0.0;
        int passes = 0;
        bool havePrev = false;
        double prevG = 0.0, prevOut = 0.0;
        double floorMM = -9.0, targetMM = -9.0, gainDb = 0.0;

        // a restored measurement waiting for the next setParams()
        bool hasStaged = false;
        std::string staged;
    };
}
