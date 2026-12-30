#pragma once

// Trim engine: plain C++ (no JUCE), no latency, no allocation in process().
//
// Every channel of the track (kit order L R C LFE Ls Rs Lsr Rsr; the host's own layout, placed by type: Traits kAllLayouts) goes through:
//   Input Gain x Fine Trim -> DC Remove (5 Hz high-pass) -> polarity flip per channel (a 3 ms glide through zero)
//   -> Auto Balance (the front pair: left and right brought to the same plain level, the louder down and the quieter up by the same dB,
//      at most Balance Range apart; it listens until it is sure, then locks: TrimBalance.h)
//   -> Nudge (the front pair: the right or the left side later, a fractional delay; never earlier, so no latency)
//   -> Swap L/R (every left and right pair) -> the mid/side stage (the front pair only)
//   -> Auto Gain (Matterize's K-weighted 400 ms match: the loudness after the mid/side stage held at the loudness before it, up or down)
//   -> Fader (its own glide) -> the meters -> Check (monitoring only: Mono, Lt/Rt or Lo/Ro onto the front pair, Downmix Check's folds,
//      from the kit's SkMonitor.h).
// The mid/side stage: M = (L + R) / 2, S = (L - R) / 2 (Decode reads M from the left and S from the right instead); Swap M/S;
// Mono Below (two Butterworth high-passes on S, 24 dB an octave); Mid Gain, Side Gain and Width (S only, pan-free); mute and solo;
// out as L = M + S, R = M - S (Encode writes M to the left and S to the right). A change of M/S Mode fades out and in over 5 ms.
// 0.4.1: Mono Below and M/S on Surrounds fade in and out (no step when switched), the first settings of a session take Level and Delay at once.
// 0.4.0: a level for every channel (after the flip) and a delay for every channel after the front pair; the mid/side tools can also run on the surround
// and rear pairs (M/S on Surrounds); a safety limiter after the Fader (Ceiling, instant, no look-ahead); output loudness (momentary and short-term LUFS)
// and true peak; Auto Balance measures plain level (not K-weighted: a bright side is not a loud side), learns at once (a running mean over the first
// 3 s, then about 3 s) and can be held.
// 0.6.0: Auto Balance settles sooner and locks (TrimBalance.h); the locked amount is kept through stop and play and saved with the session.
// Every gain, switch and swap glides, so nothing clicks. A mono track (the centre slot alone) has no pair: the stereo tools pass it.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkMeter.h"
#include "SkMonitor.h"
#include "TrimParams.h"
#include "TrimBalance.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace trm
{
    class Dsp
    {
    public:
        static constexpr int kGonio = 512;
        struct View
        {
            float inLevel = 0.0f, outLevel = 0.0f;
            float inPk[8] = {}, outPk[8] = {}, outRms[8] = {};      // linear
            float corr = 1.0f, balDb = -60.0f, monoDb = 0.0f;       // the front pair: phase correlation, Side against Mid, what a mono fold loses
            bool silent = true;
            float autoDb = 0.0f;                                   // what Auto Gain is doing now
            float balFixDb = 0.0f;                                 // what Auto Balance is doing now: right against left (+ = right raised)
            float nudgeL = 0.0f, nudgeR = 0.0f;                     // samples
            float lufsM = -120.0f, lufsS = -120.0f, tpDb = -120.0f, limDb = 0.0f;   // the output: momentary and short-term loudness, true peak, the limiter's reduction
            float balEstDb = 0.0f; bool balHeard = false;           // what Auto Balance has measured: left minus right, in dB
            int balState = Balance::waiting; float balProgress = 0.0f;   // Balance::State, and how close the lock is (0 to 1)
            int mask = 3;                                          // the kit slots the track has
            float gx[kGonio] = {}, gy[kGonio] = {};                // the goniometer: Side across, Mid up (the newest at gpos - 1)
            int gpos = 0;
            double sr = 48000.0;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            int n = 1; while (n < (int) (0.011 * sr) + 8) n <<= 1;
            ringN = n;
            for (auto& r : ring) r.assign ((size_t) ringN, 0.0);
            for (auto& m : meterIn) m.prepare (sr);
            for (auto& m : meterOut) m.prepare (sr);
            for (auto& m : meterLd) m.prepare (sr);
            for (auto& r : dring) r.assign ((size_t) ringN, 0.0);
            monitor.prepare (sr);
            balR = std::exp (-twoPi * 60.0 / sr); balLen = std::max (1, (int) std::lround (Balance::kFrameSec * sr)); cLimRel = coef (0.08);
            c1ms = coef (0.001); c3ms = coef (0.003); c10ms = coef (0.010); c30ms = coef (0.030); c300ms = coef (0.3);
            cAutoDown = coef (0.4); cAutoUp = coef (0.6);
            cBal = coef (0.12);
            dcR = std::exp (-twoPi * 5.0 / sr);
            pkFall = std::pow (10.0, -1.0 / sr);                   // 20 dB a second
            gonioStep = std::max (1, (int) std::lround (sr / 12000.0));
            cached = false; monoBelow = surrMono = -1.0;
            for (int p = 0; p < kTpPhases; ++p)   // the true-peak reader: a windowed sinc at each eighth of a sample
            {
                double sum = 0.0; const double frac = (double) (p + 1) / (double) (kTpPhases + 1);
                for (int k = 0; k < kTpTaps; ++k)
                {
                    const double x = (double) (k - kTpTaps / 2 + 1) - frac, a = 0.5 * twoPi * x, w = 2.0 * x / kTpTaps;
                    tpFir[p][k] = std::sin (a) / a * (0.42 + 0.5 * std::cos (0.5 * twoPi * w) + 0.08 * std::cos (twoPi * w)); sum += tpFir[p][k];
                }
                for (int k = 0; k < kTpTaps; ++k) tpFir[p][k] /= sum;
            }
            reset();
        }

        void reset()
        {
            for (auto& r : ring) std::fill (r.begin(), r.end(), 0.0);
            wpos = 0;
            for (int c = 0; c < 8; ++c) { sg[c] = sgT[c]; dcX[c] = dcY[c] = 0.0; pk[c] = rms[c] = 0.0; inPkS[c] = 0.0; }
            for (auto& b : hpS) b.reset();
            for (auto& m : meterIn) m.reset();
            for (auto& m : meterOut) m.reset();
            for (auto& m : meterLd) m.reset();
            balCnt = 0; balG[0] = balG[1] = 1.0; balP[0] = balP[1] = 0.0; balX[0] = balX[1] = balY[0] = balY[1] = 0.0;
            for (auto& r : dring) std::fill (r.begin(), r.end(), 0.0);
            dwpos = 0; limG = 1.0; limRed = 0.0; tpHold = 0.0; tpAt = 0;
            for (int c = 0; c < 8; ++c) { gl[c] = glT[c]; dc[c] = dcT[c]; for (auto& h : tpRing[c]) h = 0.0; }
            for (auto& p : hpSurr) for (auto& b : p) b.reset();
            monitor.reset();
            gIn = gInT; gFad = gFadT; gMid = gMidT; gSide = gSideT; swLR = swLRT; swMS = swMST; dcMix = dcMixT; monoMix = monoMixT; surrMix = surrOn ? 1.0 : 0.0;
            dL = dLT; dR = dRT; modeGain = 1.0; mode = modeT; autoG = 1.0; autoTargetDb = 0.0; autoCnt = 0;
            sLL = sRR = sLR = 0.0; gonioCnt = 0; gonioPos = 0; inPkAll = outPkAll = 0.0;
            for (int i = 0; i < kGonio; ++i) gx[i] = gy[i] = 0.0f;
            checkMode = checkT; checkFade = 1.0;
            snap = true;
        }

        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        static constexpr int cmdListenAgain = 0;
        void command (int c) { if (c == cmdListenAgain) bal.listenAgain(); }

        // the locked balance, saved with the session (not with a preset: it belongs to the recording)
        std::string saveExtra() const { const int m = bal.lockedMilliDb(); return m == Balance::kNone ? std::string() : "trimbal1 " + std::to_string (m); }
        bool loadExtra (const std::string& t)
        {
            int m = Balance::kNone;
            if (t.rfind ("trimbal1 ", 0) == 0) { char* end = nullptr; const long x = std::strtol (t.c_str() + 9, &end, 10); if (end != t.c_str() + 9 && std::abs (x) <= 24000) m = (int) x; }
            return bal.stage (m);
        }
        // Lock Randomness starts the engine again from a clean copy on every play: a locked balance stays
        struct Kept { Balance bal; bool full = false; };
        void keepSwap (Kept& k)   // (called before the copy, then after it)
        {
            if (! k.full) { k.full = bal.worthKeeping(); if (k.full) k.bal = bal; }
            else { bal = k.bal; k.full = false; }
        }
        int getLatencySamples() const { return 0; }
        void setLayoutMask (int m) { mask = m == 0 ? 3 : m; }
        void setOffline (bool b) { offline = b; }   // the host is bouncing faster than real time: Check is for listening and stays out of it

        void setParams (const float* v)
        {
            if (bal.takeStaged() && snap) cached = false;
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            std::memcpy (last, v, sizeof last); cached = true;
            auto db = [] (double d) { return std::pow (10.0, d / 20.0); };
            gInT = v[pGain] <= kGainFloor + 0.05f ? 0.0 : db ((double) v[pGain] + (double) v[pTrim]);
            gFadT = v[pFader] <= kGainFloor + 0.05f ? 0.0 : db (v[pFader]);
            cFader = coef (std::max (0.001, (double) v[pGlide] * 0.001 * 0.25));   // the glide time reaches about 98 % (four time constants)
            autoOn = v[pAuto] > 0.5f;
            balRange = std::clamp ((double) v[pBalRange], 1.0, 12.0);
            for (int c = 0; c < 8; ++c) sgT[c] = v[pFlip0 + c] > 0.5f ? -1.0 : 1.0;
            const double nd = std::clamp ((double) v[pNudge], -10.0, 10.0) * 0.001 * sr;
            dRT = std::max (0.0, nd); dLT = std::max (0.0, -nd);
            modeT = std::clamp ((int) std::lround (v[pMsMode]), 0, 2);
            const bool anySolo = v[pMidSolo] > 0.5f || v[pSideSolo] > 0.5f;
            const bool mOn = (! anySolo || v[pMidSolo] > 0.5f) && v[pMidMute] < 0.5f;
            const bool sOn = (! anySolo || v[pSideSolo] > 0.5f) && v[pSideMute] < 0.5f;
            gMidT = mOn ? db (v[pMidGain]) : 0.0;
            gSideT = sOn ? db (v[pSideGain]) * std::clamp ((double) v[pWidth], 0.0, 200.0) * 0.01 : 0.0;
            const double mb = (double) v[pMonoBelow];
            monoMixT = mb >= 1.0 ? 1.0 : 0.0;   // (0.4.1: Mono Below is faded in and out, not switched: the filters keep their last setting while the fade runs)
            if (mb != monoBelow)
            {
                monoBelow = mb;
                if (mb >= 1.0) { hpS[0].highpass (sr, mb, 0.5411961); hpS[1].highpass (sr, mb, 1.3065630); }        // a 4th-order Butterworth in two stages
            }
            const bool bOn = v[pAutoBal] > 0.5f, bHold = v[pBalHold] > 0.5f;
            if (! snap)   // (a session's first values are no switching)
            {
                if ((balOn && ! bOn) || (balHold && ! bHold)) bal.listenAgain();   // switched off, or the hold let go: it forgets and listens afresh
                else if (bHold && ! balHold && bOn) bal.lockNow();
            }
            balOn = bOn; balHold = bHold;
            limOn = v[pLimit] > 0.5f; ceilLin = db (std::clamp ((double) v[pCeil], -12.0, 0.0));
            surrOn = v[pSurrMs] > 0.5f;
            for (int c = 0; c < 8; ++c) glT[c] = db ((double) v[pLvl0 + c]);
            for (int c = 2; c < 8; ++c) dcT[c] = std::clamp ((double) v[pDly2 + c - 2], 0.0, 10.0) * 0.001 * sr;
            if (mb != surrMono)
            {
                surrMono = mb;
                if (mb >= 1.0)
                    for (auto& p : hpSurr) { p[0].highpass (sr, mb, 0.5411961); p[1].highpass (sr, mb, 1.3065630); }
            }
            checkT = std::clamp ((int) std::lround (v[pCheck]), 0, 3);
            dcMixT = v[pDc] > 0.5f ? 1.0 : 0.0;
            swLRT = v[pSwapLR] > 0.5f ? 1.0 : 0.0;
            swMST = v[pSwapMS] > 0.5f ? 1.0 : 0.0;
            if (snap)   // the first values after a reset are taken at once (a session opens with its settings, no glide in from the defaults)
            {
                snap = false;
                gIn = gInT; gFad = gFadT; gMid = gMidT; gSide = gSideT; swLR = swLRT; swMS = swMST; dcMix = dcMixT; dL = dLT; dR = dRT;
                monoMix = monoMixT; surrMix = surrOn ? 1.0 : 0.0;
                for (int c = 0; c < 8; ++c) { sg[c] = sgT[c]; gl[c] = glT[c]; dc[c] = dcT[c]; }
                mode = modeT; checkMode = offline ? 0 : checkT;
                balG[0] = balG[1] = 1.0;
                if (balOn) { const double f = balFix(); balG[0] = std::pow (10.0, -f / 40.0); balG[1] = std::pow (10.0, f / 40.0); }   // what is known already is right from the first sample
            }
        }

        void fillView (View& vw) const
        {
            vw.inLevel = (float) std::min (1.0, inPkAll); vw.outLevel = (float) std::min (1.0, outPkAll);
            for (int c = 0; c < 8; ++c) { vw.inPk[c] = (float) inPkS[c]; vw.outPk[c] = (float) pk[c]; vw.outRms[c] = (float) std::sqrt (rms[c]); }
            const double e = sLL + sRR;
            vw.silent = e < 1.0e-9;
            vw.corr = vw.silent ? 1.0f : (float) std::clamp (sLR / std::sqrt (std::max (1.0e-30, sLL * sRR)), -1.0, 1.0);
            const double em = 0.25 * (e + 2.0 * sLR), es = 0.25 * (e - 2.0 * sLR);
            vw.balDb = vw.silent ? -60.0f : (float) std::max (-60.0, 10.0 * std::log10 (std::max (1.0e-12, es) / std::max (1.0e-12, em)));
            vw.monoDb = vw.silent ? 0.0f : (float) std::max (-60.0, 10.0 * std::log10 (std::max (1.0e-12, em) / std::max (1.0e-12, 0.5 * e)));
            vw.autoDb = (float) (20.0 * std::log10 (std::max (1.0e-6, autoG)));
            vw.balFixDb = (float) (20.0 * std::log10 (std::max (1.0e-6, balG[1]) / std::max (1.0e-6, balG[0])));
            vw.lufsM = (float) loud (meterLd); vw.lufsS = (float) loudS (meterLd); vw.tpDb = (float) (20.0 * std::log10 (std::max (1.0e-6, tpHold)));
            vw.limDb = (float) (20.0 * std::log10 (std::max (1.0e-6, limG))); vw.balEstDb = (float) bal.value(); vw.balHeard = bal.heard();
            vw.balState = (int) bal.state(); vw.balProgress = (float) bal.progress();
            vw.nudgeL = (float) dL; vw.nudgeR = (float) dR; vw.mask = mask;
            std::memcpy (vw.gx, gx, sizeof gx); std::memcpy (vw.gy, gy, sizeof gy); vw.gpos = gonioPos; vw.sr = sr;
        }

        void process (double inL, double inR, double* o) { double i8[8] = { inL, inR }; processMulti (i8, 2, o); }

        void processMulti (const double* in, int, double* o)
        {
            const bool pair = (mask & 3) == 3;
            double x[8];
            double ip = 0.0;
            // glides
            gIn += (gInT - gIn) * c10ms; gFad += (gFadT - gFad) * cFader;
            gMid += (gMidT - gMid) * c10ms; gSide += (gSideT - gSide) * c10ms;
            swLR += (swLRT - swLR) * c10ms; swMS += (swMST - swMS) * c10ms; dcMix += (dcMixT - dcMix) * c10ms;
            monoMix += (monoMixT - monoMix) * c10ms; surrMix += ((surrOn ? 1.0 : 0.0) - surrMix) * c10ms;
            if (monoMixT == 0.0 && monoMix < 1.0e-6) { monoMix = 0.0; for (auto& b : hpS) b.reset(); for (auto& p : hpSurr) for (auto& b : p) b.reset(); }
            dL += (dLT - dL) * c30ms; dR += (dRT - dR) * c30ms;
            if (std::abs (dL - dLT) < 1.0e-4) dL = dLT;
            if (std::abs (dR - dRT) < 1.0e-4) dR = dRT;
            for (int c = 0; c < 8; ++c)
            {
                double s = (mask >> c) & 1 ? in[c] : 0.0;
                if (! std::isfinite (s)) s = 0.0;
                inPkS[c] = std::max (std::abs (s), inPkS[c] * pkFall); ip = std::max (ip, std::abs (s));
                s *= gIn;
                // DC Remove: a one-pole high-pass at 5 Hz, faded in and out
                const double hp = s - dcX[c] + dcR * dcY[c]; dcX[c] = s; dcY[c] = hp;
                s += (hp - s) * dcMix;
                sg[c] += (sgT[c] - sg[c]) * c3ms;
                gl[c] += (glT[c] - gl[c]) * c10ms;
                x[c] = s * sg[c] * gl[c];
            }
            if (pair && (balOn || balG[0] != 1.0 || balG[1] != 1.0)) balance (x);
            // the loudness before the mid/side stage (for Auto Gain)
            if (autoOn || autoG != 1.0) feedMeters (meterIn, x);
            if (pair)
            {
                // Nudge: the newest sample goes in, each side is read back at its own delay
                ring[0][(size_t) wpos] = x[0]; ring[1][(size_t) wpos] = x[1];
                if (dL > 0.0) x[0] = readFrac (ring[0], dL);
                if (dR > 0.0) x[1] = readFrac (ring[1], dR);
                wpos = (wpos + 1) & (ringN - 1);
            }
            // Swap L/R: every left and right pair
            if (swLR > 1.0e-6)
                for (int a = 0; a < 8; a += (a == 0 ? 4 : 2))
                {
                    const double l = x[a], r = x[a + 1];
                    x[a] = l + (r - l) * swLR; x[a + 1] = r + (l - r) * swLR;
                }
            if (pair)
            {
                if (mode != modeT) { modeGain -= 1.0 / (0.005 * sr); if (modeGain <= 0.0) { modeGain = 0.0; mode = modeT; } }
                else if (modeGain < 1.0) modeGain = std::min (1.0, modeGain + 1.0 / (0.005 * sr));
                double m, s;
                if (mode == 2) { m = x[0]; s = x[1]; } else { m = 0.5 * (x[0] + x[1]); s = 0.5 * (x[0] - x[1]); }
                if (swMS > 1.0e-6) { const double m0 = m; m += (s - m) * swMS; s += (m0 - s) * swMS; }
                if (monoMix > 0.0) s += (hpS[1].process (hpS[0].process (s)) - s) * monoMix;
                m *= gMid; s *= gSide;
                if (mode == 1) { x[0] = m; x[1] = s; } else { x[0] = m + s; x[1] = m - s; }
                x[0] *= modeGain; x[1] *= modeGain;
            }
            if (surrOn || surrMix > 1.0e-6)   // the same tools on the surround pair and the rear pair (faded in and out with the switch)
                for (int p = 0; p < 2; ++p)
                {
                    double& a = x[4 + 2 * p]; double& b = x[5 + 2 * p];
                    const double a0 = a, b0 = b;
                    double m, s;
                    if (mode == 2) { m = a; s = b; } else { m = 0.5 * (a + b); s = 0.5 * (a - b); }
                    if (swMS > 1.0e-6) { const double m0 = m; m += (s - m) * swMS; s += (m0 - s) * swMS; }
                    if (monoMix > 0.0) s += (hpSurr[p][1].process (hpSurr[p][0].process (s)) - s) * monoMix;
                    m *= gMid; s *= gSide;
                    if (mode == 1) { a = m; b = s; } else { a = m + s; b = m - s; }
                    a *= modeGain; b *= modeGain;
                    a = a0 + (a - a0) * surrMix; b = b0 + (b - b0) * surrMix;
                }
            // a delay for every channel after the front pair (a fractional read, never earlier)
            for (int c = 2; c < 8; ++c)
            {
                dc[c] += (dcT[c] - dc[c]) * c30ms; if (std::abs (dc[c] - dcT[c]) < 1.0e-4) dc[c] = dcT[c];
                if (dc[c] > 0.0 || dcT[c] > 0.0) { dring[c][(size_t) dwpos] = x[c]; x[c] = readFracAt (dring[c], dwpos, dc[c]); }
            }
            dwpos = (dwpos + 1) & (ringN - 1);
            // Auto Gain: the loudness after the stage, held at the loudness before it
            if (autoOn || autoG != 1.0)
            {
                feedMeters (meterOut, x);
                if (++autoCnt >= 256)
                {
                    autoCnt = 0;
                    const double a = loud (meterIn), b = loud (meterOut);
                    if (a > -70.0 && b > -70.0) autoTargetDb = std::clamp (a - b, -24.0, 24.0);   // on silence it holds
                }
                const double tgt = autoOn ? std::pow (10.0, autoTargetDb / 20.0) : 1.0;
                autoG += (tgt - autoG) * (autoOn ? (tgt < autoG ? cAutoDown : cAutoUp) : c30ms);
                if (! autoOn && std::abs (autoG - 1.0) < 1.0e-5) { autoG = 1.0; autoTargetDb = 0.0; for (auto& mt : meterIn) mt.reset(); for (auto& mt : meterOut) mt.reset(); }
            }
            const double g = gFad * autoG;
            double op = 0.0;
            {   // the safety limiter: instant attack, 80 ms release, one gain for every channel, then a hard stop at the ceiling
                double pm = 0.0;
                for (int c = 0; c < 8; ++c) if ((mask >> c) & 1) pm = std::max (pm, std::abs (x[c] * g));
                const double need = limOn && pm > ceilLin ? ceilLin / pm : 1.0;
                if (need < limG) limG = need; else limG += (1.0 - limG) * cLimRel;
                if (! limOn && limG > 0.99999) limG = 1.0;
            }
            for (int c = 0; c < 8; ++c)
            {
                double s = (mask >> c) & 1 ? x[c] * g * limG : 0.0;
                if (limOn) s = std::clamp (s, -ceilLin, ceilLin);
                o[c] = s;
                {   // true peak: the newest 32 samples (written twice, so they always lie in a row), read at seven places between the middle two
                    double* h = tpRing[c];
                    h[tpAt] = h[tpAt + kTpTaps] = s;
                    const double* x = h + tpAt + 1;
                    const double near = std::max (std::max (std::abs (x[kTpTaps / 2 - 2]), std::abs (x[kTpTaps / 2 - 1])), std::max (std::abs (x[kTpTaps / 2]), std::abs (x[kTpTaps / 2 + 1])));
                    tpNow = std::max (tpNow, std::abs (x[kTpTaps / 2 - 1]));
                    if (near * 3.0 > std::max (tpNow, tpHold * pkFall))   // (anything quieter cannot reach the held peak between samples)
                        for (int p = 0; p < kTpPhases; ++p)
                        {
                            double y = 0.0;
                            for (int k = 0; k < kTpTaps; ++k) y += tpFir[p][k] * x[k];
                            tpNow = std::max (tpNow, std::abs (y));
                        }
                }
                const double a = std::abs (s);
                pk[c] = std::max (a, pk[c] * pkFall); rms[c] += (s * s - rms[c]) * c300ms; op = std::max (op, a);
            }
            tpHold = std::max (tpNow, tpHold * pkFall); tpNow = 0.0;
            tpAt = (tpAt + 1) % kTpTaps;
            feedMeters (meterLd, o);
            if (pair)
            {
                sLL += (o[0] * o[0] - sLL) * c300ms; sRR += (o[1] * o[1] - sRR) * c300ms; sLR += (o[0] * o[1] - sLR) * c300ms;
                if (++gonioCnt >= gonioStep)
                {
                    gonioCnt = 0;
                    gx[gonioPos] = (float) (0.5 * (o[0] - o[1])); gy[gonioPos] = (float) (0.5 * (o[0] + o[1]));
                    gonioPos = (gonioPos + 1) % kGonio;
                }
            }
            inPkAll = std::max (ip, inPkAll * 0.9997); outPkAll = std::max (op, outPkAll * 0.9997);
            // Check: monitoring only, after the meters
            const int wantCheck = offline ? 0 : checkT;
            if (wantCheck != checkMode) { checkFade -= 1.0 / (0.01 * sr); if (checkFade <= 0.0) { checkFade = 0.0; checkMode = wantCheck; monitor.reset(); } }
            else if (checkFade < 1.0) checkFade = std::min (1.0, checkFade + 1.0 / (0.01 * sr));
            if (pair && checkMode != 0)
            {
                static const int kMon[4] = { sk::mon::off, sk::mon::mono, sk::mon::ltrt, sk::mon::loro };
                const int slots = (mask & 0xC0) ? 8 : ((mask & 0x3C) ? 6 : 2);
                double l = 0.0, r = 0.0;
                monitor.process (o, slots, kMon[checkMode], l, r);
                for (int c = 2; c < 8; ++c) o[c] = 0.0;
                o[0] = l; o[1] = r;
            }
            if (checkFade < 1.0) for (int c = 0; c < 8; ++c) o[c] *= checkFade;
        }

    private:
        static constexpr double twoPi = 6.283185307179586;
        double coef (double tau) const { return 1.0 - std::exp (-1.0 / (std::max (1.0e-5, tau) * sr)); }

        double readFrac (const std::vector<double>& r, double d) const { return readFracAt (r, wpos, d); }
        double readFracAt (const std::vector<double>& r, int wp, double d) const
        {
            // 4-point Hermite read d samples back from the newest
            const double pos = (double) wp - d;
            const int i = (int) std::floor (pos); const double f = pos - i;
            auto at = [&] (int k) { return r[(size_t) (k & (ringN - 1))]; };
            const double y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
            // below one sample of delay y2 is the newest and y3 would be the oldest sample: use y2
            const double y3s = d < 1.0 ? y2 : y3;
            const double c0 = y1, c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3s, c3 = 0.5 * (y3s - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + c0;
        }

        // Auto Balance: each side's plain level (power after a 60 Hz high-pass; K-weighting would call a bright side loud) goes to TrimBalance.h
        // in 48 ms frames; the louder side goes down and the quieter up by half of what it finds each
        double balFix() const { return std::clamp (bal.value(), -balRange, balRange); }   // left minus right, in dB
        void balance (double* x)
        {
            if (balOn && ! bal.lockedIn())
            {
                for (int k = 0; k < 2; ++k)
                {
                    const double y = balR * (balY[k] + x[k] - balX[k]); balX[k] = x[k]; balY[k] = y;
                    balP[k] += y * y;
                }
                if (++balCnt >= balLen) { bal.frame (balP[0] / balCnt, balP[1] / balCnt); balCnt = 0; balP[0] = balP[1] = 0.0; }
            }
            const double fix = balOn ? balFix() : 0.0;
            if (fix != balFixAt) { balFixAt = fix; balT[0] = std::pow (10.0, -fix / 40.0); balT[1] = std::pow (10.0, fix / 40.0); }   // left -fix/2 dB, right +fix/2 dB
            const double cb = balOn ? cBal : c30ms;   // (off: back to unity in about 0.1 s)
            for (int k = 0; k < 2; ++k)
            {
                balG[k] += (balT[k] - balG[k]) * cb;
                if (std::abs (balG[k] - balT[k]) < 1.0e-6) balG[k] = balT[k];
                x[k] *= balG[k];
            }
        }

        // BS.1770 sums the power of each channel (the LFE left out): four stereo meters, (L R) (C) (Ls Rs) (Lsr Rsr)
        static void feedMeters (std::array<sk::LoudMeter, 4>& m, const double* x)
        {
            m[0].process (x[0], x[1]); m[1].process (x[2], 0.0); m[2].process (x[4], x[5]); m[3].process (x[6], x[7]);
        }
        static double loudS (const std::array<sk::LoudMeter, 4>& m)
        {
            double p = 0.0;
            for (auto& mt : m) { const double l = mt.shortTerm(); if (l > -150.0) p += std::pow (10.0, (l + 0.691) / 10.0); }
            return p > 0.0 ? -0.691 + 10.0 * std::log10 (p) : -200.0;
        }
        static double loud (const std::array<sk::LoudMeter, 4>& m)
        {
            double p = 0.0;
            for (auto& mt : m) { const double l = mt.momentary(); if (l > -150.0) p += std::pow (10.0, (l + 0.691) / 10.0); }
            return p > 0.0 ? -0.691 + 10.0 * std::log10 (p) : -200.0;
        }

        double sr = 48000.0;
        float last[kNumParams] = {};
        bool cached = false;
        int mask = 3;
        // targets and glides
        double gInT = 1.0, gIn = 1.0, gFadT = 1.0, gFad = 1.0, cFader = 0.01, gMidT = 1.0, gMid = 1.0, gSideT = 1.0, gSide = 1.0;
        double swLRT = 0.0, swLR = 0.0, swMST = 0.0, swMS = 0.0, dcMixT = 0.0, dcMix = 0.0, dLT = 0.0, dL = 0.0, dRT = 0.0, dR = 0.0;
        double sgT[8] = { 1, 1, 1, 1, 1, 1, 1, 1 }, sg[8] = { 1, 1, 1, 1, 1, 1, 1, 1 };
        int modeT = 0, mode = 0; double modeGain = 1.0;
        int checkT = 0, checkMode = 0; double checkFade = 1.0;
        bool snap = true;
        double monoBelow = -1.0, monoMix = 0.0, monoMixT = 0.0, surrMix = 0.0;
        sk::Biquad hpS[2];
        double c1ms = 0.01, c3ms = 0.01, c10ms = 0.01, c30ms = 0.01, c300ms = 0.001, cAutoDown = 0.001, cAutoUp = 0.001;
        double dcR = 0.999, dcX[8] = {}, dcY[8] = {};
        std::array<std::vector<double>, 2> ring;
        int ringN = 1024, wpos = 0;
        // Auto Gain
        bool autoOn = false; double autoG = 1.0, autoTargetDb = 0.0; int autoCnt = 0;
        std::array<sk::LoudMeter, 4> meterIn, meterOut;
        // Auto Balance
        Balance bal;
        bool balOn = false, balHold = false; double balRange = 12.0, balG[2] = { 1.0, 1.0 }, balT[2] = { 1.0, 1.0 }, balFixAt = 0.0, cBal = 0.001; int balCnt = 0, balLen = 2304;
        double balP[2] = {}, balX[2] = {}, balY[2] = {}, balR = 0.99;
        // 0.4.0: a level and a delay for every channel, M/S on the surrounds, the limiter, the output loudness and true peak
        double gl[8] = { 1, 1, 1, 1, 1, 1, 1, 1 }, glT[8] = { 1, 1, 1, 1, 1, 1, 1, 1 };
        double dc[8] = {}, dcT[8] = {};
        std::array<std::vector<double>, 8> dring; int dwpos = 0;
        bool surrOn = false; double surrMono = -1.0; sk::Biquad hpSurr[2][2];
        bool limOn = false; double ceilLin = 0.89, limG = 1.0, limRed = 0.0, cLimRel = 0.001;
        static constexpr int kTpTaps = 32, kTpPhases = 7;
        double tpFir[kTpPhases][kTpTaps] = {}, tpRing[8][2 * kTpTaps] = {}; int tpAt = 0;
        double tpHold = 0.0, tpNow = 0.0;
        bool offline = false;
        std::array<sk::LoudMeter, 4> meterLd;
        // meters
        double pk[8] = {}, rms[8] = {}, inPkS[8] = {}, pkFall = 0.9999, inPkAll = 0.0, outPkAll = 0.0;
        double sLL = 0.0, sRR = 0.0, sLR = 0.0;
        float gx[kGonio] = {}, gy[kGonio] = {};
        int gonioPos = 0, gonioCnt = 0, gonioStep = 4;
        sk::mon::Monitor monitor;
    };
}
