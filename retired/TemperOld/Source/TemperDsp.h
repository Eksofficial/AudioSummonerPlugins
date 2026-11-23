#pragma once

// Temper DSP: a three-band transient shaper on a differential envelope.
//
//   Split    - Low / Mid / High, 4th-order Linkwitz-Riley crossovers (the low band is run through the high crossover's all-pass so the
//              three add back flat). While every band is neutral (Attack 0, Sustain 0, Level 0 dB, no solo, no Delta) the split is
//              skipped (a 20 ms crossfade) and the output is the input delayed, exactly.
//   Detector - per band (and per channel, or one for both when Linked): the band's envelope, smoothed the same both ways (8 ms in the
//              low band, 2.5 ms in the mid, 1 ms in the high: a low band has slower ripple), and a slow follower of that envelope (Attack
//              Time attack, Sustain Time release). On a steady sound the two agree, so D = 0 exactly. D = 20 log10 (envelope / slow): above 0 the sound is rising faster than its own
//              average (an attack), below 0 it is falling away faster (a sustain). Nothing depends on the absolute level, so there is
//              no threshold: a quiet hit and a loud one are shaped alike. Below the Floor nothing is shaped.
//   Gain     - gain dB = 1.25 x (Attack x D+ + Sustain x D-), D clamped to +-12 dB (so at most +-15 dB), smoothed over 0.4 ms, then
//              the band's Level. Attack 100 % lifts an attack by a quarter more than it already rises; -100 % flattens it.
//   Delay    - the bands are held back 2 ms after the detectors, so the gain is already on when an attack arrives.
//   Stereo   - Linked (one detector per band, the louder channel decides), Dual (left and right on their own) or Mid-Side.
//   Outputs  - Solo (only the chosen bands), Delta Listen (what the shaping adds: the sum of band x (gain - 1)), Match Level, Mix
//              (parallel, time-aligned), Output, a look-ahead limiter at the Ceiling.
//   Stems    - setStemMode (true): stem () holds the three shaped bands (0..2) and the three parts (3..5: Transient, Body, Sustain of the
//              unshaped sound, a soft mask from D that adds up to the sound) of the last sample, before the limiter.
// Latency = 2 ms + the limiter's 1.5 ms.

#include "SkDsp.h"
#include "SkCapture.h"
#include "SkMeter.h"
#include "SkSpatial.h"
#include "TemperParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace tpr
{
    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 10.0;

        struct View
        {
            std::array<float, kBands> gain {};      // dB being applied now (left or mid channel)
            std::array<float, kBands> level {};     // 0..1: how loud each band is now
            std::array<float, kBands> attack {};    // 0..1: how much of each band is attacking now
            std::array<float, kBands> sustain {};   // 0..1: how much is sustaining (falling away)
            int hits = 0;                           // counts every attack (the sparks fly on a change)
            float hitStrength = 0;
            bool armed = false, recording = false;
            int captures = 0, memVersion = 0;
            float inLufs = -120, outLufs = -120, inCrest = 0, outCrest = 0, outPeak = -120;   // the footer's meters
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, 6.0);
            la = std::max (1, (int) std::lround (0.002 * sr));
            for (auto& d : dly) d.assign ((size_t) la, 0.0);
            dryL.assign ((size_t) la, 0.0); dryR.assign ((size_t) la, 0.0);
            cG = sk::timeCoef (0.0004, sr);
            cBw = sk::timeCoef (0.020, sr);
            cOut = sk::timeCoef (0.010, sr);
            cMatch = 1.0 - std::exp (-1.0 / (0.3 * sr));
            cPow = 1.0 - std::exp (-1.0 / (0.4 * sr));
            limiter.prepare (sr);
            mIn.prepare (sr); mOut.prepare (sr);
            last.fill (-1.0e9f);
            dirty = true;
            reset();
        }

        void reset()
        {
            for (auto& d : dly) std::fill (d.begin(), d.end(), 0.0);
            std::fill (dryL.begin(), dryL.end(), 0.0); std::fill (dryR.begin(), dryR.end(), 0.0);
            wp = 0;
            for (auto& x : xo) for (auto& c : x) for (auto& b : c) b.reset();
            for (auto& e : envF) for (auto& c : e) c.v = 0.0;
            for (auto& e : envS) for (auto& c : e) c.v = 0.0;
            for (auto& g : gs) g.fill (0.0);
            for (auto& g : gd) g.fill (0.0);
            bw = 0.0; pIn = pOutP = 1.0e-9; matchG = 1.0;
            limiter.reset(); capture.reset(); mIn.reset(); mOut.reset();
            outG = tOut; slowHit = 0; holdHit = 0;
        }

        int getLatencySamples() const { return la + limiter.latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }
        // the latency of the stems (before the limiter)
        int stemLatency() const { return la; }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int c) { if (c == 0) capture.toggle(); }
        void setStemMode (bool on) { stemMode = on; }
        double stem (int i, int ch) const { return stemV[(size_t) i][(size_t) ch]; }

        // ---- the sound the stems are rendered from (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
                mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            }
            ++memVersion;
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;

            neutral = true; anySolo = false;
            for (int b = 0; b < kBands; ++b)
            {
                atk[(size_t) b] = v[bandParam (b, fAttack)] * 0.01;
                sus[(size_t) b] = v[bandParam (b, fSustain)] * 0.01;
                lev[(size_t) b] = sk::dbToLin (v[bandParam (b, fLevel)]);
                solo[(size_t) b] = v[bandParam (b, fSolo)] > 0.5f;
                if (solo[(size_t) b]) anySolo = true;
                if (v[bandParam (b, fAttack)] != 0.0f || v[bandParam (b, fSustain)] != 0.0f || v[bandParam (b, fLevel)] != 0.0f) neutral = false;
            }
            delta = v[pDelta] > 0.5f;
            if (anySolo || delta) neutral = false;
            stereo = std::max (0, std::min (2, (int) std::lround (v[pStereo])));
            match = v[pMatch] > 0.5f;
            mix = v[pMix] * 0.01;
            floorLin = sk::dbToLin (v[pFloor]);
            tOut = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            static const double tau0[kBands] = { 0.008, 0.0025, 0.001 };   // the fast envelope's smoothing per band (a low band has slower ripple)
            for (int k = 0; k < kBands; ++k)
                for (int c = 0; c < 2; ++c)
                {
                    envF[(size_t) k][(size_t) c].set (sr, tau0[k], tau0[k]);
                    envS[(size_t) k][(size_t) c].set (sr, v[pAtkTime] * 0.001, v[pSusTime] * 0.001);
                }

            const double x1 = v[pXLow], x2 = std::max ((double) v[pXHigh], x1 * 1.5);
            for (int ch = 0; ch < 2; ++ch)
                for (int st = 0; st < 2; ++st)
                {
                    xo[0][(size_t) ch][(size_t) st].lowpass (sr, x1, 0.7071);  xo[1][(size_t) ch][(size_t) st].highpass (sr, x1, 0.7071);
                    xo[2][(size_t) ch][(size_t) st].lowpass (sr, x2, 0.7071);  xo[3][(size_t) ch][(size_t) st].highpass (sr, x2, 0.7071);
                    xo[4][(size_t) ch][(size_t) st].lowpass (sr, x2, 0.7071);  xo[5][(size_t) ch][(size_t) st].highpass (sr, x2, 0.7071);
                }
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if ((capture.armed || capture.recording) && capture.process (0.5 * (inL + inR), captureAllowed, mAudio.data(), mMeta.data(), cap))
                ++memVersion;

            mIn.process (inL, inR);
            // the pair that is shaped: left and right, or middle and side
            double a = inL, b = inR;
            if (stereo == smMidSide) { a = 0.5 * (inL + inR); b = 0.5 * (inL - inR); }

            // the dry sound, delayed (for Mix and the bypass)
            const double dl = dryL[(size_t) wp], dr = dryR[(size_t) wp];
            dryL[(size_t) wp] = inL; dryR[(size_t) wp] = inR;

            const bool doBands = ! neutral || stemMode || bw > 0.0;
            bw += ((neutral ? 0.0 : 1.0) - bw) * (1.0 - cBw);
            if (neutral && bw < 1.0e-9) bw = 0.0;

            double wetL = dl, wetR = dr;
            if (doBands)
            {
                // the split (undelayed): the detectors listen to it, the delayed copy is what is shaped
                double bn[2][3];
                split (0, a, bn[0]); split (1, b, bn[1]);
                double ya[3], yb[3], partT[2] = { 0, 0 }, partB[2] = { 0, 0 }, partS[2] = { 0, 0 };
                double sumA = 0, sumB = 0, delA = 0, delB = 0;
                for (int k = 0; k < kBands; ++k)
                {
                    // detect
                    const double ia = bn[0][k], ib = bn[1][k];
                    double D[2];
                    if (stereo == smLinked)
                    {
                        const double m = std::max (std::abs (ia), std::abs (ib));
                        const double f = envF[(size_t) k][0].process (m), s = envS[(size_t) k][0].process (f);
                        D[0] = D[1] = diffDb (f, s);
                        lvl[(size_t) k] = f;
                    }
                    else
                    {
                        const double fa = envF[(size_t) k][0].process (ia), sa = envS[(size_t) k][0].process (fa);
                        const double fb = envF[(size_t) k][1].process (ib), sb = envS[(size_t) k][1].process (fb);
                        D[0] = diffDb (fa, sa); D[1] = diffDb (fb, sb);
                        lvl[(size_t) k] = std::max (fa, fb);
                    }
                    for (int c = 0; c < 2; ++c)
                    {
                        const double Dp = std::max (0.0, std::min (12.0, D[c])), Dn = std::max (0.0, std::min (12.0, -D[c]));
                        const double g = 1.25 * (atk[(size_t) k] * Dp + sus[(size_t) k] * Dn);
                        gs[(size_t) k][(size_t) c] += (g - gs[(size_t) k][(size_t) c]) * (1.0 - cG);
                        gd[(size_t) k][(size_t) c] = D[c];
                    }
                    // delay the band (read the oldest, then write: the same delay as the dry sound)
                    const double da = dly[(size_t) (k * 2)][(size_t) wp], db = dly[(size_t) (k * 2 + 1)][(size_t) wp];
                    dly[(size_t) (k * 2)][(size_t) wp] = ia; dly[(size_t) (k * 2 + 1)][(size_t) wp] = ib;
                    const double ga = std::exp (0.1151292546497 * gs[(size_t) k][0]) * lev[(size_t) k];
                    const double gb = std::exp (0.1151292546497 * gs[(size_t) k][stereo == smLinked ? 0 : 1]) * lev[(size_t) k];
                    ya[k] = da * ga; yb[k] = db * gb;
                    const bool heard = ! anySolo || solo[(size_t) k];
                    if (heard) { sumA += ya[k]; sumB += yb[k]; delA += da * (ga - 1.0); delB += db * (gb - 1.0); }
                    // the parts (the unshaped band split into attack, body and sustain by soft masks from D)
                    for (int c = 0; c < 2; ++c)
                    {
                        const double x = c == 0 ? da : db, wA = std::max (0.0, std::min (1.0, D[c] / 6.0)), wS = std::max (0.0, std::min (1.0, -D[c] / 6.0));
                        partT[c] += x * wA; partS[c] += x * wS; partB[c] += x * (1.0 - wA - wS);
                    }
                }
                if (stemMode)
                {
                    for (int k = 0; k < kBands; ++k) { stemV[(size_t) k] = { ya[k], yb[k] }; }
                    stemV[3] = { partT[0], partT[1] }; stemV[4] = { partB[0], partB[1] }; stemV[5] = { partS[0], partS[1] };
                    if (stereo == smMidSide) for (int k = 0; k < 6; ++k) { const double m = stemV[(size_t) k][0], s = stemV[(size_t) k][1]; stemV[(size_t) k] = { m + s, m - s }; }
                }
                double oa = delta ? delA : sumA, ob = delta ? delB : sumB;
                if (stereo == smMidSide) { const double m = oa, s = ob; oa = m + s; ob = m - s; }
                wetL = (1.0 - bw) * dl + bw * oa; wetR = (1.0 - bw) * dr + bw * ob;
                if (delta) { wetL = oa; wetR = ob; }
                // the view
                for (int k = 0; k < kBands; ++k) { viewGain[(size_t) k] = gs[(size_t) k][0]; viewDp[(size_t) k] = std::max (0.0, std::min (1.0, gd[(size_t) k][0] / 8.0)); viewDn[(size_t) k] = std::max (0.0, std::min (1.0, -gd[(size_t) k][0] / 8.0)); }
                if (viewDp[0] + viewDp[1] + viewDp[2] > 1.2 && holdHit <= 0) { ++hitCount; hitStr = std::min (1.0, (viewDp[0] + viewDp[1] + viewDp[2]) / 3.0); holdHit = (int) (0.05 * sr); }
                if (holdHit > 0) --holdHit;
            }
            else for (int k = 0; k < kBands; ++k) { viewGain[(size_t) k] *= 0.999; viewDp[(size_t) k] *= 0.99; viewDn[(size_t) k] *= 0.99; }
            // (the band delay lines advance together with the dry ones)
            if (++wp >= la) wp = 0;

            // keep the level (optional)
            pIn += (0.5 * (dl * dl + dr * dr) - pIn) * cPow;
            pOutP += (0.5 * (wetL * wetL + wetR * wetR) - pOutP) * cPow;
            const double mt = match && ! delta ? std::min (2.8, std::max (0.35, std::sqrt ((pIn + 1.0e-12) / (pOutP + 1.0e-12)))) : 1.0;
            matchG += (mt - matchG) * cMatch;
            wetL *= matchG; wetR *= matchG;

            const double zl = delta ? wetL : (1.0 - mix) * dl + mix * wetL, zr = delta ? wetR : (1.0 - mix) * dr + mix * wetR;
            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { zl * outG, zr * outG };
            limiter.process (io, 2);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
            mOut.process (io[0], io[1]);
        }

        void fillView (View& vw) const
        {
            for (int k = 0; k < kBands; ++k)
            {
                vw.gain[(size_t) k] = (float) viewGain[(size_t) k];
                vw.level[(size_t) k] = (float) std::min (1.0, std::max (0.0, (20.0 * std::log10 (lvl[(size_t) k] + 1.0e-6) + 70.0) / 70.0));
                vw.attack[(size_t) k] = (float) viewDp[(size_t) k]; vw.sustain[(size_t) k] = (float) viewDn[(size_t) k];
            }
            vw.hits = hitCount; vw.hitStrength = (float) hitStr;
            vw.armed = capture.armed; vw.recording = capture.recording;
            vw.captures = capture.captures; vw.memVersion = memVersion;
            vw.inLufs = (float) mIn.momentary(); vw.outLufs = (float) mOut.momentary(); vw.inCrest = (float) mIn.crestDb(); vw.outCrest = (float) mOut.crestDb(); vw.outPeak = (float) mOut.peakDb();
        }

    private:
        template <class A> static A& c2 (A& a) { return a; }

        double diffDb (double f, double s) const
        {
            if (s < floorLin) return 0.0;
            return 20.0 * std::log10 ((f + 1.0e-6) / (s + 1.0e-6));
        }

        // one channel: low (all-passed to match), mid, high
        inline void split (int ch, double x, double* b)
        {
            auto run2 = [&] (int i, double v) { return xo[(size_t) i][(size_t) ch][1].process (xo[(size_t) i][(size_t) ch][0].process (v)); };
            const double low = run2 (0, x), rest = run2 (1, x);
            b[0] = run2 (4, low) + run2 (5, low);
            b[1] = run2 (2, rest);
            b[2] = run2 (3, rest);
        }

        double sr = 48000.0;
        int la = 96, wp = 0, cap = 480000;
        std::array<std::vector<double>, 6> dly;
        std::vector<double> dryL, dryR;
        std::array<std::array<std::array<sk::Biquad, 2>, 2>, 6> xo;
        std::array<std::array<sk::Env, 2>, kBands> envF, envS;
        std::array<std::array<double, 2>, kBands> gs {}, gd {};
        std::array<double, kBands> atk {}, sus {}, lev { 1.0, 1.0, 1.0 }, lvl {}, viewGain {}, viewDp {}, viewDn {};
        std::array<bool, kBands> solo {};
        std::array<std::array<double, 2>, 6> stemV {};
        bool neutral = true, anySolo = false, delta = false, match = false, stemMode = false;
        int stereo = 0, hitCount = 0, holdHit = 0, slowHit = 0; double hitStr = 0.0;
        double mix = 1.0, floorLin = 0.001, bw = 0.0, cBw = 0.999, cG = 0.99;
        double pIn = 1.0e-9, pOutP = 1.0e-9, matchG = 1.0, cMatch = 0.0001, cPow = 0.0001;
        sk::Limiter limiter;
        sk::LoudMeter mIn, mOut;
        sk::Capture capture;
        bool captureAllowed = true;
        std::vector<float> mAudio, mMeta;
        int memVersion = 0;
        double tOut = 1.0, outG = 1.0, cOut = 0.99;
        std::array<float, kNumParams> last {};
        bool dirty = true;
    };
}
