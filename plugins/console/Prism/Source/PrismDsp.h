#pragma once

// Prism DSP (plain C++, no JUCE): a four-line stereo delay with a crystallizer in each line and an effect section that works only on the echoes.
//
//   lines     - up to four delay lines (Lines), each a stereo pair, at Time x (1 + k x Spacing). What comes out of a line goes through, in
//               order: Reverse (a blend of the plain echo and two overlapping Hann grains read backwards: the read delay rises two samples a
//               sample), a grain pitch shifter (Pitch semitones on every pass), the effects (high pass, low pass, saturation, distortion,
//               bit and sample-rate crush) and a soft clip. That is the echo you hear, and (times Feedback) what goes round again, so the
//               effects bite deeper on every repeat. The shifter's own delay is taken off the line's, so the echo arrives at its time.
//   Reverse   - 0..100 per line: how much of that line is played backwards.
//   Topology  - Single: every line takes the input and feeds itself. Ping Pong: the mono sum goes into the left side and each side's echo
//               feeds the other. Cascade: the input goes into line 1, each line feeds the next, the last feeds line 1 again. Adrift: Single,
//               but each line's time and place slowly wander.
//   Delay Mode- Fade: a change of Time crossfades two reads (no pitch bend). Doppler: it glides (the pitch bends). Shimmer: the shifted copy
//               (Pitch, or +12 when it is 0) is added to the plain one on every pass. De-Shimmer: the same, -12.
//   Freeze    - nothing new goes in, the feedback is 100 %.   Duck: the echoes you hear (not the loop) are turned down by how loud the input is (an internal
//             sidechain: the input, or only its lows, middle or highs, with a sensitivity).
//   Mix       - dry is full up to 50 %, the echoes are full from 50 %.
// Latency is the output limiter's (1.5 ms). No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkPlace.h"
#include "SkSpectrum.h"
#include "PrismParams.h"
#include "SkOcclusion.h"
#include <algorithm>
#include <array>
#include <vector>
#include <cmath>
#include <cstdint>

namespace prm
{
    class Dsp
    {
    public:
        struct View
        {
            float inLevel = 0, wetLevel = 0, duckGain = 1, grainPhase = 0, fb = 0;
            std::array<float, kLines> lineMs {}, lineLevel {}, lineReverse {}, lineBalance {};
            int lines = 1, topology = 0, mode = 0, hits = 0;
            bool frozen = false; int slots = 2;
            std::array<float, kLines> lineAngle {};                         // where each line sits in the room now (degrees, 0 = in front)
            std::array<float, sk::SpecAnalyser::kCols> spec {};             // the live spectrum of the echoes (SkSpectrum.h)
            float between = 0.0f, effDist = 1.0f, sizeMul = 1.0f;           // the place tables: how far from A to B, the distance now, the size factor
            std::array<float, kLines> effAngle {}, effLevelDb {};           // the tables' angles and levels as they are now
            std::array<float, kLines> placedAngle {}, lineDist {};          // where each line is placed (before the Echo Path moves it; a stereo track with the default angles shows its pan), and how far out it sits (0..1)
            std::array<float, 6> trailLvl {}, trailAng {}, trailHz {};      // the magic trail's six notes: how loud each rings, where it is, its pitch
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            const int lineLen = (int) (4.4 * sr);
            for (auto& l : ln)
                for (int k = 0; k < 2; ++k) { l.r[k].init (lineLen); l.s[k].init ((int) (0.25 * sr)); l.ap[k][0].init ((int) (0.0031 * sr * (1.0 + 0.13 * k))); l.ap[k][1].init ((int) (0.0083 * sr * (1.0 + 0.13 * k)));
                                              l.apd[k][0].init ((int) (0.0031 * sr * (1.0 + 0.13 * k))); l.apd[k][1].init ((int) (0.0083 * sr * (1.0 + 0.13 * k))); }
            limiter.prepare (sr); wetSpec.prepare (sr); wall.prepare (sr);
            fast.set (sr, 0.003, 0.12);
            slowEnv.set (sr, 0.004, 0.25);
            cOut = sk::timeCoef (0.010, sr); fadeStep = 1.0 / (0.03 * sr);
            swK = 1.0 - sk::timeCoef (0.020, sr); fadeGlideK = 1.0 - sk::timeCoef (0.030, sr); filtK = 1.0 - std::exp (-32.0 / (0.015 * sr));   // 2.26.0: the glides
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = kParams[i].def;
            last.fill (-1.0e9f);
            dirty = true;
            reset();
        }

        void reset()
        {
            trBack[0] = trBack[1] = 0.0;
            for (auto& l : ln) clearLine (l);
            limiter.reset(); wetSpec.reset(); wall.reset();
            outG = tOut; gSnap = false; ran = false; fast.v = slowEnv.v = 0.0; duckSm = 1.0; duckFilt.reset(); duckFilt2.reset();
            gPh = 0.0; lfoPh = 0.0; hitHold = 0; cnt = 0; nLast = 0;
            for (auto& l : ln) { l.dSl = l.dTo = l.dFrom = 0.0; l.xf = 1.0; }
            primed = false;
        }

        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int) { trKickIdx = 0; trKickCnt = 0; }
        void setTransport (double bpm, double, bool playing)
        {
            if (bpm > 20.0 && bpm < 400.0 && bpm != hostBpm) { hostBpm = bpm; dirty = true; }
            if (wasPlaying && ! playing && tailMode == 1) { for (auto& l : ln) clearLine (l); }          // Cut: the echoes stop with the song
            if (wasPlaying && ! playing && tailMode == 2) tailFading = true;
            if (playing) { tailFading = false; tailGain = 1.0; }
            wasPlaying = playing;
        }

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = v[i];
            wall.set (v[pOcc] * 0.01, v[pOccSide], v[pOccWidth], v[pOccLeak] * 0.01);
            mode = std::max (0, std::min (3, (int) std::lround (v[pMode])));
            topo = std::max (0, std::min (3, (int) std::lround (v[pTopology])));
            nLines = std::max (1, std::min (kLines, (int) std::lround (v[pLines])));
            sync = v[pSync] > 0.5f;
            frozen = v[pFreeze] > 0.5f;
            grainS = (double) v[pGrain] * 0.001 * sr;
            sizeMul = v[pSize] == 50.0f ? 1.0 : std::pow (2.0, ((double) v[pSize] - 50.0) / 50.0);
            for (int i = 0; i < kLines; ++i)
            {
                Line& l = ln[(size_t) i];
                const double ms = sync ? kDivBeats[std::max (0, std::min (8, (int) std::lround (v[pL (i, lDiv)])))] * 60000.0 / hostBpm : (double) v[pL (i, lTime)];
                l.base = std::max (10.0, std::min (sync ? 4300.0 : 2000.0, ms)) * 0.001 * sr * sizeMul;     // 2.26.0: a synced note may be longer than the Time dial's 2 s (1 Bar below 120 bpm), up to the line's 4.3 s
                const float fb = v[pL (i, lFeedback)];
                l.fb = frozen ? 1.0 : (double) fb * 0.01 * 0.98 + (fb >= 99.5f ? 0.02 : 0.0);
                l.st = (double) v[pL (i, lPitch)];
                l.rev = (double) v[pL (i, lReverse)] * 0.01;
                l.hpF = (double) v[pL (i, lHighPass)]; l.lpF = std::min ((double) v[pL (i, lLowPass)], 0.45 * sr);
                l.satD = 1.0 + 5.0 * (double) v[pL (i, lSat)] * 0.01; l.satOn = v[pL (i, lSat)] > 0.4f;
                l.distG = 1.0 + 24.0 * std::pow ((double) v[pL (i, lDist)] * 0.01, 2.0); l.distOn = v[pL (i, lDist)] > 0.4f;
                l.bitsQ = std::pow (2.0, (double) v[pL (i, lBits)] - 1.0); l.bitsOn = v[pL (i, lBits)] < 15.95f;
                l.rateF = std::max (1.0, (double) v[pL (i, lRate)]); l.rateOn = v[pL (i, lRate)] > 1.05f;
                l.smG = 0.72 * (double) v[pL (i, lSmear)] * 0.01; l.smOn = v[pL (i, lSmear)] > 0.4f;
            }
            spread = (double) v[pSpread] * 0.01;
            wobble = (double) v[pWobble] * 0.01;
            duck = (double) v[pDuck] * 0.01;
            duckKey = std::clamp ((int) std::lround (v[pDuckKey]), 0, 3); duckSensLin = sk::dbToLin (v[pDuckSens]);
            if (duckKey == 1) duckFilt.lowpass (sr, 200.0, 0.7071); else if (duckKey == 2) { duckFilt.highpass (sr, 250.0, 0.7071); duckFilt2.lowpass (sr, 3500.0, 0.7071); } else if (duckKey == 3) duckFilt.highpass (sr, 3500.0, 0.7071);
            const double m = (double) v[pMix] * 0.01;
            dryG = std::min (1.0, 2.0 * (1.0 - m)); wetG = std::min (1.0, 2.0 * m);
            tOut = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            bT = (double) v[pBetween] * 0.01;
            trAmt = (double) v[pTrail] * 0.01; trLen = v[pTrailLen]; trRoot = v[pTrailRoot]; trScale = std::clamp ((int) std::lround (v[pTrailScale]), 0, 4); trSpin = v[pTrailSpin]; trDirty = true;
            path = std::clamp ((int) std::lround (v[pPath]), 0, 3); stepDeg = v[pStep]; distance = v[pDistance] * 0.01; rearLin = sk::dbToLin (v[pRearLvl]);
            for (int i = 0; i < kLines; ++i) { baseAng[i] = v[pAngle0 + i]; bAng[i] = v[pBAngle0 + i]; lineLin[i] = sk::dbToLin (v[pLvl0 + i]) * (v[pPol0 + i] > 0.5f ? -1.0 : 1.0); }
            // 2.21.0: a table whose four angles are at the defaults means the automatic places (one line in front, two left and right...), the same the
            // window draws and a drag writes; before, the engine blended toward the literal default angles, so a preset's places sounded right only after a drag
            aDef = anglesAtDefault (baseAng); bDef = anglesAtDefault (bAng);
            for (int i = 0; i < kLines; ++i) { if (aDef) baseAng[i] = autoAngle (nLines, i); if (bDef) bAng[i] = autoAngle (nLines, i); }
            for (int i = 0; i < kLines; ++i) { effAng[i] = baseAng[i]; effLin[i] = lineLin[i]; } effDist = distance;
            for (int i = 0; i < kLines; ++i) lineDist[i] = v[pLDist0 + i] * 0.01;
            if (bT > 0.0 || bCur > 0.0) bWas = true;
            swing = v[pSwing] * 0.01; humanize = v[pHumanize] * 0.01; duckAtk = 1.0 - std::exp (-1.0 / (std::max (0.001, v[pDuckAtk] * 0.001) * sr)); duckRel = 1.0 - std::exp (-1.0 / (std::max (0.005, v[pDuckRel] * 0.001) * sr));
            tailMode = std::clamp ((int) std::lround (v[pTail]), 0, 2); fadeS = v[pFade]; frzBars = (int) std::lround (v[pFrzBars]);
            wobShape = std::clamp ((int) std::lround (v[pWobShape]), 0, 2); wobRate = v[pWobRate]; glideK = 1.0 - std::exp (-1.0 / (std::max (0.02, (double) v[pGlide]) * sr * 0.22));
            if (! frozenWas && frozen) frzAge = 0.0;
            frozenWas = frozen;
            if (! gSnap || ! ran)
            {
                dryS = dryG; wetS = wetG; for (int i = 0; i < kLines; ++i) effLinS[i] = effLin[i];
                normS = 1.0 / std::sqrt ((double) nLines); spreadS = spread; wobS = wobble; gLat = gLen1 = gLen2 = grainS;
                for (auto& l : ln) { l.revS = l.rev; l.satDS = l.satD; l.distGS = l.distG; l.satM = l.satOn ? 1.0 : 0.0; l.distM = l.distOn ? 1.0 : 0.0; l.lpS = l.lpF; l.hpS = l.hpF; l.pM = -1.0; l.fbS = l.fb; }
                gSnap = true;
            }
            cnt = 0;
        }

        inline void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            slotsUsed = n;
            const double inL = in[0], inR = n >= 2 ? in[1] : in[0];
            if ((cnt++ & 31) == 0) control();
            if (frozen && frzBars > 0) { frzAge += 1.0 / sr; if (frzAge > frzBars * 4.0 * 60.0 / hostBpm) frozenTimeout = true; } else frozenTimeout = false;

            lfoPh += wobRate / sr;
            gLat = glide (gLat, grainS, swK);                                   // 2.26.0: the Grain length, Wobble, Spread and 1/sqrt(Lines) glide (they jumped: clicks)
            wobS = glide (wobS, wobble, swK); spreadS = glide (spreadS, spread, swK); normS = glide (normS, 1.0 / std::sqrt ((double) nLines), swK);
            const double gWas = gPh;
            gPh += 1.0 / std::max (32.0, gLat); if (gPh >= 1.0) { gPh -= 1.0; gLen1 = gLat; }
            if (gWas < 0.5 && gPh >= 0.5) gLen2 = gLat;                         // 2.26.0: each reversed grain keeps its length until it starts again
            double gp2 = gPh + 0.5; if (gp2 >= 1.0) gp2 -= 1.0;
            const double w1 = sk::hann01 (gPh), w2 = sk::hann01 (gp2);
            const double inMono = 0.5 * (inL + inR);
            const bool frz = frozen && ! frozenTimeout;
            const double gin = frz ? 0.0 : 1.0;

            // every line: what comes out of it now
            double wet[kLines][2] = {}, loop[kLines][2] = {};                        // 2.26.0: what you hear, and what goes round again
            const double maxRd = 4.38 * sr;
            int nRun = nLines;                                                   // 2.22.0: a line that was switched off rings out over a short fade
            for (int i = nLines; i < kLines; ++i) if (ln[(size_t) i].fade > 0.0) nRun = i + 1;
            for (int i = 0; i < nRun; ++i)
            {
                Line& l = ln[(size_t) i];
                l.fade = i < nLines ? std::min (1.0, l.fade + fadeStep) : std::max (0.0, l.fade - fadeStep);
                // its time: it glides (Doppler) or crossfades (Fade) when Time changes
                const double tgt = l.target;
                if (mode == mFade)
                {
                    // 2.26.0: a new crossfade waits until the one under way has finished (before, it restarted from 0 and dropped the half-faded
                    // read), and a change under 1.5 ms glides over about 30 ms instead of jumping (automation, Room Size, Humanize clicked)
                    if (! primed) { l.dFrom = l.dTo = tgt; l.xf = 1.0; }
                    else if (l.xf >= 1.0)
                    {
                        if (std::abs (tgt - l.dTo) > 0.0015 * sr) { l.dFrom = l.dTo; l.dTo = tgt; l.xf = 0.0; }
                        else l.dTo = glide (l.dTo, tgt, fadeGlideK);
                    }
                    if (l.xf < 1.0) l.xf = std::min (1.0, l.xf + 1.0 / (0.09 * sr));
                    l.dSl = l.dTo;
                }
                else
                {
                    if (! primed) l.dSl = tgt;
                    l.dSl += (tgt - l.dSl) * glideK;
                    l.dTo = l.dFrom = l.dSl; l.xf = 1.0;
                }
                double wv;
                if (wobShape == 1) wv = 1.6 * (std::abs (2.0 * sk::frac (0.63 * lfoPh + 0.31 * i) - 1.0) * 2.0 - 1.0) + 0.5 * std::sin (6.2831853 * 1.71 * lfoPh + 1.3 + (double) i);
                else if (wobShape == 2) wv = 1.6 * l.drift2;
                else wv = std::sin (6.2831853 * 0.63 * lfoPh + (double) i * 1.9) + 0.55 * std::sin (6.2831853 * 1.71 * lfoPh + 1.3 + (double) i) + 0.3 * std::sin (6.2831853 * 3.1 * lfoPh + 0.4 * (double) i);
                const double wob = wobS * 0.0016 * sr * wv; l.wobNow = wob;
                const double shiftDelay = l.shD;
                const double dTo = std::max (shiftDelay + 8.0, l.dTo + wob), dFrom = std::max (shiftDelay + 8.0, l.dFrom + wob);
                const double rev = l.revS = glide (l.revS, l.rev, swK);                 // 2.26.0: Reverse glides
                const double aN = std::cos (rev * 1.5707963), aR = std::sin (rev * 1.5707963);
                l.sideS = glide (l.sideS, l.sideT, swK);
                // 2.26.0: the plain and the shifted copies are blended by gains that glide (Pitch to or from 0 and a change of mode jumped); in
                // Shimmer and De-Shimmer a freeze holds the plain pad and adds the shifted copy only to what you hear (before, the shifted copy went
                // round with it and climbed an octave a pass out of hearing: a frozen pad died away in 25 s)
                const bool shimmer = mode >= mShimmer;
                const double tP = shimmer ? (frz ? 1.0 : 0.5) : (l.useShift ? 0.0 : 1.0), tS = shimmer ? 1.0 - tP : 1.0 - tP;
                l.spk = glide (l.spk, shimmer && frz ? 0.70710678 : 0.0, swK);
                if (l.pM < 0.0) { l.pM = tP; l.sM = tS; }
                l.pM = glide (l.pM, tP, swK); l.sM = glide (l.sM, tS, swK);
                // 2.26.0: Saturation and Distortion glide, and on and off they fade in and out
                l.satDS = glide (l.satDS, l.satD, swK); l.satM = glide (l.satM, l.satOn ? 1.0 : 0.0, swK);
                l.distGS = glide (l.distGS, l.distG, swK); l.distM = glide (l.distM, l.distOn ? 1.0 : 0.0, swK);
                const double distN = 1.0 / (1.0 + 0.45 * (l.distGS - 1.0) / 24.0 * 4.0);
                // 2.26.0: what goes round again has the gain of the effects taken off (their gain for quiet sound, up to 4x for Saturation and
                // 8.9x for Distortion), so the loop gain stays at Feedback and the echoes die away (they ran away for good); the echoes you hear keep it
                const double mk = (1.0 + l.satM * 0.6 * (l.satDS - 1.0)) * (1.0 - l.distM + l.distM * l.distGS * distN), invMk = 1.0 / mk;
                for (int k = 0; k < 2; ++k)
                {
                    auto readAt = [&] (double d)
                    {
                        const double dl = d - shiftDelay;
                        const double G1 = std::max (32.0, std::min (gLen1, dl - 4.0)), G2 = std::max (32.0, std::min (gLen2, dl - 4.0));
                        double y = l.r[k].readCubic (dl) * aN;
                        if (rev > 0.001)
                            y += aR * (w1 * l.r[k].readCubic (dl - G1 + 2.0 * G1 * gPh) + w2 * l.r[k].readCubic (dl - G2 + 2.0 * G2 * gp2));   // the delay rises 2 samples a sample: the read runs backwards
                        return y;
                    };
                    double y;
                    const double side = k == 0 ? l.sideS : -l.sideS;                    // 2.26.0: Swing in Ping Pong: the left echoes late, the right early
                    if (l.xf < 1.0) y = std::cos (l.xf * 1.5707963) * readAt (std::min (maxRd, dFrom + side)) + std::sin (l.xf * 1.5707963) * readAt (std::min (maxRd, dTo + side));
                    else y = readAt (std::min (maxRd, dTo + side));
                    l.s[k].push (y);
                    const double plain = l.s[k].readCubic (shiftDelay);
                    double s = l.pM * plain, shv = 0.0;
                    if (l.sM > 0.0 || l.spk > 0.0 || l.useShift) { shv = l.sh[k].processHq (l.s[k], shiftBase); s += l.sM * shv; }
                    // the effects, only on the echoes
                    s = l.hp[k].process (s);
                    if (l.lpOn) s = l.lp[k].process (s);
                    if (l.satM > 0.0) { const double y = std::tanh (s * l.satDS) * (1.0 + 0.6 * (l.satDS - 1.0)) / l.satDS; s = l.satM >= 1.0 ? y : s + l.satM * (y - s); }
                    if (l.distM > 0.0) { const double y = std::max (-1.0, std::min (1.0, s * l.distGS)) * distN; s = l.distM >= 1.0 ? y : s + l.distM * (y - s); }
                    if (l.rateOn)
                    {
                        l.hph[k] += 1.0 / l.rateF;
                        if (l.hph[k] >= 1.0) { l.hph[k] -= std::floor (l.hph[k]); l.held[k] = s; }
                        s = l.held[k];
                    }
                    // 2.26.0: the copy that goes round is crushed toward 0 (round to nearest held a quiet echo for good: a -30 dB hum at Bit Depth 4),
                    // except while frozen, where the pad must hold
                    double q = s;
                    if (l.bitsOn) { s = std::round (s * l.bitsQ) / l.bitsQ; q = frz ? s : std::trunc (q * l.bitsQ) / l.bitsQ; }
                    if (l.smOn) { s = l.ap[k][1].process (l.ap[k][0].process (s, l.smG), l.smG); q = l.apd[k][1].process (l.apd[k][0].process (q, l.smG), l.smG); }
                    else q = l.bitsOn ? q : s;
                    const bool same = q == s;
                    s = std::tanh (s * 0.9) * (1.0 / 0.9);
                    q = (same ? s : std::tanh (q * 0.9) * (1.0 / 0.9)) * invMk;
                    if (l.spk > 0.0) s += l.spk * shv;
                    wet[i][k] = std::isfinite (s) ? s : 0.0;
                    loop[i][k] = std::isfinite (q) ? q : 0.0;
                }
            }
            primed = true;

            // into the lines
            for (int i = 0; i < nLines; ++i)
            {
                Line& l = ln[(size_t) i];
                double a, b;
                l.fbS = glide (l.fbS, (frozen && frozenTimeout) ? (double) pv[pL (i, lFeedback)] * 0.01 * 0.98 : l.fb, swK);   // 2.26.0: Feedback glides
                const double fbE = l.fbS;
                switch (topo)
                {
                    case tPingPong: a = inMono * gin + loop[i][1] * fbE + trBack[0]; b = loop[i][0] * fbE + trBack[1]; break;
                    case tCascade:
                        if (i == 0) { const double f = ln[(size_t) (nLines - 1)].fbS; a = inL * gin + loop[nLines - 1][0] * f + trBack[0]; b = inR * gin + loop[nLines - 1][1] * f + trBack[1]; }
                        else { a = loop[i - 1][0]; b = loop[i - 1][1]; }
                        break;
                    default: a = inL * gin + loop[i][0] * fbE + trBack[0]; b = inR * gin + loop[i][1] * fbE + trBack[1]; break;
                }
                l.r[0].push (a); l.r[1].push (b);
            }
            for (int i = nLines; i < nRun; ++i) { Line& l = ln[(size_t) i]; l.r[0].push (loop[i][0] * l.fbS); l.r[1].push (loop[i][1] * l.fbS); }   // fading out: no new sound, the echoes go on

            // what you hear: the lines, each placed (a stereo track: by Spread and the line's angle; a surround room: round the listener at the line's angle)
            double ws[8] = {};
            const double norm = normS;
            for (int i = 0; i < nRun; ++i)
            {
                effLinS[i] += (effLin[i] - effLinS[i]) * (1.0 - cOut);              // 2.22.0: a line's level glides
                ln[(size_t) i].balS = glide (ln[(size_t) i].balS, ln[(size_t) i].bal, swK);
                const double bal = ln[(size_t) i].balS, lv = effLinS[i] * norm * ln[(size_t) i].fade;
                if (n <= 2)
                {
                    ws[0] += wet[i][0] * (1.0 - std::max (0.0, bal)) * lv;
                    ws[1] += wet[i][1] * (1.0 + std::min (0.0, bal)) * lv;
                }
                else
                {
                    double gA[8], gB[8]; const double off = 22.0 * spreadS;
                    const double dl = effDist * lineDist[i];
                    sk::Place::gains (n, ln[(size_t) i].ang - off, dl, gA); sk::Place::gains (n, ln[(size_t) i].ang + off, dl, gB);
                    for (int c = 0; c < 8; ++c) ws[c] += (wet[i][0] * gA[c] + wet[i][1] * gB[c]) * lv * (c >= 4 ? rearLin : 1.0);
                }
                ln[(size_t) i].lvl = std::max (std::abs (wet[i][0]) + std::abs (wet[i][1]), ln[(size_t) i].lvl * 0.9995);
            }
            // the magic trail: the sound's highs ring a set of notes that hang in the air and circle round the room; 2.21.0: the notes go into the
            // delay lines, so the echoes carry them (the trail is struck by the incoming sound, not by the echoes, or it would feed itself)
            trFeed = inMono * 1.5;
            if (trActive)
            {
                double tin = trHp.process (trFeed) * 0.25; tin = std::tanh (tin * 3.0) * 0.5;
                trFeed = 0.0;
                if (trKickIdx < 6 && trKickCnt-- <= 0) { trRes[trKickIdx].y1 += 0.5; trKickIdx++; trKickCnt = (int) (0.07 * sr); }
                double tb0 = 0.0, tb1 = 0.0;
                for (int k = 0; k < 6; ++k)
                {
                    auto& q = trRes[k];
                    const double y = q.b0 * tin * trAmt * 4.0 + q.a1 * q.y1 + q.a2 * q.y2;
                    q.y2 = q.y1; q.y1 = std::isfinite (y) ? y : 0.0;
                    q.lvl = std::max (std::abs (y), q.lvl * 0.9997);
                    for (int c = 0; c < 8; ++c) ws[c] += y * q.g[c] * 0.12;            // 2.21.0: quieter in the room (was 0.35), the rest goes into the lines
                    const double side = std::sin (q.ang * 0.017453292519943295);
                    tb0 += y * (0.5 - 0.5 * side); tb1 += y * (0.5 + 0.5 * side);
                }
                // 2.21.0: the trail's notes go into the delay lines (next sample), so the echoes carry them and they ring on with the Feedback
                trBack[0] = 0.18 * std::tanh (tb0 * 2.0); trBack[1] = 0.18 * std::tanh (tb1 * 2.0);
            }
            else { trFeed = 0.0; trBack[0] = trBack[1] = 0.0; }
            const double lvl = fast.process (duckKey == 0 ? inMono : (duckKey == 2 ? duckFilt2.process (duckFilt.process (inMono)) : duckFilt.process (inMono)));
            const double x = std::min (1.0, lvl * 7.0 * duckSensLin);
            const double dTarget = 1.0 - duck * x;
            duckSm += (dTarget - duckSm) * (dTarget < duckSm ? duckAtk : duckRel);
            if (tailFading) { tailGain = std::max (0.0, tailGain - 1.0 / (std::max (0.1, fadeS) * sr)); }
            ran = true; dryS += (dryG - dryS) * (1.0 - cOut); wetS += (wetG - wetS) * (1.0 - cOut);   // 2.22.0: Mix glides
            const double wg = wetS * duckSm * tailGain;
            for (int c = 0; c < 8; ++c) ws[c] *= wg;
            const double wl = ws[0], wr = ws[1];
            outG += (tOut - outG) * (1.0 - cOut);
            double io[8];
            for (int c = 0; c < n; ++c) io[c] = (in[c] * dryS + ws[c]) * outG;
            if (wall.active()) { if (++wallCnt >= 32) { wallCnt = 0; wall.control (n, 32); } wall.process (io, n); }     // the wall (Occlusion)
            limiter.process (io, n);
            for (int c = 0; c < 8; ++c) out[c] = (c < n && std::isfinite (io[c])) ? io[c] : 0.0;
            for (int i = 8; i < sk::MaxOut; ++i) out[i] = 0.0;

            wetSpec.push (0.5 * (wl + wr));
            // the picture
            wetEnv = std::max (std::abs (wl) + std::abs (wr), wetEnv * 0.9995);
            inEnv = std::max (std::abs (inMono), inEnv * 0.9995);
            if (hitHold > 0) --hitHold;
            else if (slowEnv.process (inMono) > 0.02 && lvl > 0.04) { ++hits; hitHold = (int) (0.18 * sr); }
        }

        void fillView (View& vw) const
        {
            vw.inLevel = (float) std::min (1.0, inEnv * 2.0); vw.wetLevel = (float) std::min (1.0, wetEnv); vw.duckGain = (float) duckSm;
            vw.grainPhase = (float) gPh; vw.hits = hits; vw.frozen = frozen; vw.fb = (float) ln[0].fb;
            vw.slots = slotsUsed;
            for (int i = 0; i < kLines; ++i)
            {
                const bool pan = slotsUsed <= 2 && ! angUsed;                                    // stereo, angles untouched: the lines are placed by Spread, so the picture shows that pan (a single line is centred)
                vw.lineAngle[(size_t) i] = pan ? (float) (ln[(size_t) i].bal * 60.0) : (float) ln[(size_t) i].ang;
                vw.placedAngle[(size_t) i] = pan ? (float) (ln[(size_t) i].bal * 60.0) : (angUsed ? (float) effAng[i] : (float) autoAngle (nLines, i));
                vw.lineDist[(size_t) i] = (float) std::min (1.0, effDist * lineDist[i]);
            }
            vw.between = (float) bCur; vw.effDist = (float) effDist; vw.sizeMul = (float) sizeMul;
            for (int i = 0; i < kLines; ++i) { vw.effAngle[(size_t) i] = angUsed ? (float) effAng[i] : (float) autoAngle (nLines, i); vw.effLevelDb[(size_t) i] = (float) (20.0 * std::log10 (std::max (1.0e-4, std::abs (effLin[i])))); }
            for (int k = 0; k < 6; ++k) { vw.trailLvl[(size_t) k] = (float) std::min (1.0, trRes[(size_t) k].lvl * 3.0); vw.trailAng[(size_t) k] = (float) trRes[(size_t) k].ang; vw.trailHz[(size_t) k] = (float) trRes[(size_t) k].hz; }
            vw.lines = nLines; vw.topology = topo; vw.mode = mode; vw.spec = wetSpec.cols();
            for (int i = 0; i < kLines; ++i)
            {
                vw.lineMs[(size_t) i] = (float) (ln[(size_t) i].dTo / sr * 1000.0);
                vw.lineLevel[(size_t) i] = (float) std::min (1.0, ln[(size_t) i].lvl);
                vw.lineReverse[(size_t) i] = (float) ln[(size_t) i].rev;
                vw.lineBalance[(size_t) i] = (float) ln[(size_t) i].bal;
            }
        }

        // for tests: a line's delay as it is now, in samples
        double currentDelay (int i) const { return ln[(size_t) i].dTo; }
        double wobbleNow (int i) const { return ln[(size_t) i].wobNow; }

    private:
        // two all-pass filters in a row: each echo comes back a little more smeared than the last
        struct AP
        {
            std::vector<float> b; int n = 1, w = 0;
            void init (int len) { n = std::max (1, len); b.assign ((size_t) n, 0.0f); w = 0; }
            void clear() { std::fill (b.begin(), b.end(), 0.0f); w = 0; }
            inline double process (double x, double g)
            {
                const double d = b[(size_t) w], v = x + g * d;
                b[(size_t) w] = (float) v; if (++w >= n) w = 0;
                return d - g * v;
            }
        };

        struct Line
        {
            sk::Ring r[2], s[2];
            AP ap[2][2], apd[2][2];                                         // 2.26.0: apd smears the copy that goes round (it is crushed differently)
            sk::Shifter sh[2];
            sk::Biquad hp[2], lp[2];
            double held[2] = {}, hph[2] = {}, fade = 0.0;
            double dTo = 0.0, dFrom = 0.0, dSl = 0.0, xf = 1.0, target = 0.0, bal = 0.0, lvl = 0.0, drift = 0.0, driftT = 0.0, driftV = 0.0, drift2 = 0.0, driftT2 = 0.0, driftV2 = 0.0, ang = 0.0, wobNow = 0.0, pathPh = 0.0, pathT = 0.0, pathV = 0.0;
            bool active = false;
            double revS = 0.0, pM = -1.0, sM = 0.0, satDS = 1.0, satM = 0.0, distGS = 1.0, distM = 0.0, lpS = 12000.0, hpS = 20.0, balS = 0.0, sideT = 0.0, sideS = 0.0, spk = 0.0, fbS = -1.0;   // 2.26.0: the glides
            // this line's own settings (from its row of controls)
            double base = 18240.0, fb = 0.45, st = 0.0, rev = 0.0, shD = 1500.0, hpF = 20.0, lpF = 12000.0, satD = 1.0, distG = 1.0, bitsQ = 32768.0, rateF = 1.0, smG = 0.0;
            bool useShift = false, lpOn = false, satOn = false, distOn = false, bitsOn = false, rateOn = false, smOn = false;
        };

        void clearLine (Line& l)
        {
            for (int k = 0; k < 2; ++k) { l.r[k].clear(); l.s[k].clear(); l.sh[k].phi = 0.0; l.hp[k].reset(); l.lp[k].reset(); l.held[k] = l.hph[k] = 0.0; l.ap[k][0].clear(); l.ap[k][1].clear(); l.apd[k][0].clear(); l.apd[k][1].clear(); }
            l.lvl = 0.0;
        }

        static uint32_t hash (uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }

        // every 32 samples: the lines' times, the shifter, the filters, the places
        void control()
        {
            shiftBase = 0.001 * sr;
            if (bCur != bT || bWas)
            {
                bCur += (bT - bCur) * 0.004; if (std::abs (bT - bCur) < 1.0e-5) bCur = bT;
                const double m = bCur;
                auto wd = [] (double d) { while (d > 180.0) d -= 360.0; while (d < -180.0) d += 360.0; return d; };
                for (int i = 0; i < kLines; ++i)
                {
                    effAng[i] = m > 0.0 ? sk::Place::wrap (baseAng[i] + wd (bAng[i] - baseAng[i]) * m) : baseAng[i];
                    effLin[i] = sk::dbToLin ((double) pv[(size_t) (pLvl0 + i)] + ((double) pv[(size_t) (pBLvl0 + i)] - (double) pv[(size_t) (pLvl0 + i)]) * m) * (pv[(size_t) (pPol0 + i)] > 0.5f ? -1.0 : 1.0);
                }
                effDist = distance + ((double) pv[pBDistance] * 0.01 - distance) * m;
                if (bCur == bT && bT == 0.0) bWas = false;
            }
            // the trail: the notes, the decay, where each one is now
            {
                const bool want = trAmt > 0.0 || trKickIdx < 6;
                if (want) trHold = (int) (trLen * sr / 32.0) + 40;
                trActive = want || trHold > 0;
                if (trActive)
                {
                    --trHold;
                    if (trDirty)
                    {
                        trDirty = false;
                        static const double semi[4][6] = { { 0, 2, 4, 7, 9, 12 }, { 0, 4, 7, 11, 14, 16 }, { 0, 3, 7, 10, 14, 15 }, { 0, 2, 4, 6, 8, 10 } };
                        static const double bell[6] = { 1.0, 2.0, 2.76, 4.07, 5.4, 6.9 };
                        const double r = std::exp (-6.907755 / (std::max (0.1, trLen) * sr));
                        for (int k = 0; k < 6; ++k)
                        {
                            const double f = trScale == 4 ? 900.0 * std::pow (2.0, trRoot / 12.0) * bell[k] : 1046.5 * std::pow (2.0, (trRoot + semi[trScale][k]) / 12.0), w = 6.283185307179586 * std::min (f, 0.45 * sr) / sr;
                            trRes[k].hz = f; trRes[k].a1 = 2.0 * r * std::cos (w); trRes[k].a2 = -r * r; trRes[k].b0 = 0.06 * std::sin (w);
                        }
                        trHp.highpass (sr, 1500.0, 0.7071);
                    }
                    trSpinPh += trSpin * 32.0 / sr; if (trSpinPh > 3600.0 || trSpinPh < -3600.0) trSpinPh = std::fmod (trSpinPh, 360.0);
                    for (int k = 0; k < 6; ++k) { trRes[k].ang = sk::Place::wrap (60.0 * k + trSpinPh); sk::Place::gains (slotsUsed, trRes[k].ang, 1.0, trRes[k].g); }
                }
            }
            for (int i = 0; i < kLines; ++i)
            {
                Line& l = ln[(size_t) i];
                if (i < nLines && ! l.active)
                {
                    if (l.fade <= 0.0) { clearLine (l); l.fade = primed ? 0.0 : 1.0; l.dTo = l.dFrom = l.dSl = 0.0; l.xf = 1.0; primedLine (i); }   // still fading out: it simply comes back
                    l.active = true;
                }
                if (i >= nLines) l.active = false;
                // the shifter's window: long when there is room, short for a short delay (its own delay is taken off the line's)
                const double minT = 10.0 * 0.001 * sr;
                const double win = std::max (0.008 * sr, std::min (0.060 * sr, 0.45 * std::max (minT, l.base)));
                l.shD = shiftBase + 0.5 * win;
                double st = l.st;
                if (mode == mShimmer && std::abs (st) < 0.004) st = 12.0;
                if (mode == mDeShimmer && std::abs (st) < 0.004) st = -12.0;
                l.useShift = std::abs (st) > 0.004;
                // 2.26.0: Low Pass and High Pass glide (about 15 ms, on a log scale); their coefficients jumped inside the loop
                auto lg = [this] (double c, double t) { const double r = t / std::max (1.0, c); return std::abs (r - 1.0) < 1.0e-4 ? t : c * std::pow (r, filtK); };
                l.lpS = lg (l.lpS, l.lpF); l.hpS = lg (l.hpS, l.hpF);
                l.lpOn = l.lpS < 0.449 * sr;
                for (int k = 0; k < 2; ++k)
                {
                    l.sh[k].setWindow (win); l.sh[k].setCents (st * 100.0);
                    l.hp[k].highpass (sr, std::max (20.0, l.hpS), 0.62);
                    if (l.lpOn) l.lp[k].lowpass (sr, l.lpS, 0.62);
                }
                // slow wandering for Adrift: each line has its own random walk
                l.driftT -= 32.0;
                if (l.driftT <= 0.0)
                {
                    l.driftT = (2.0 + 5.0 * ((hash ((uint32_t) (i * 7 + (int) hits)) >> 8) * (1.0 / 16777216.0))) * sr;
                    l.driftV = ((hash ((uint32_t) (i * 131 + 17 + (int) (lfoPh * 3.0))) >> 8) * (1.0 / 16777216.0)) * 2.0 - 1.0;
                }
                l.drift += (l.driftV - l.drift) * 0.00004 * 32.0 * 0.25;
                l.drift2 += (l.driftV2 - l.drift2) * 0.00012 * 32.0;
                l.driftT2 -= 32.0; if (l.driftT2 <= 0.0) { l.driftT2 = (0.15 + 0.5 * ((hash ((uint32_t) (i * 977 + 5 + (int) (lfoPh * 7.0))) >> 8) * (1.0 / 16777216.0))) * sr; l.driftV2 = ((hash ((uint32_t) (i * 311 + 3 + cnt)) >> 8) * (1.0 / 16777216.0)) * 2.0 - 1.0; }
                double t = l.base;
                const bool pp = topo == tPingPong;                                  // 2.26.0: in Ping Pong, Swing swings the sides (one line did nothing)
                t *= 1.0 + (pp ? 0.0 : 0.25 * swing * (double) (i & 1)) + 0.03 * humanize * l.drift2;
                if (topo == tAdrift) t *= 1.0 + 0.07 * l.drift;
                l.target = std::max (l.shD + 8.0, std::min (4.3 * sr - 8.0, t));
                l.sideT = pp ? 0.25 * swing * l.target : 0.0;
                // where it stands: alternate sides, wider for the later lines
                double pos = nLines == 1 ? 0.0 : ((i % 2 == 0 ? -1.0 : 1.0) * (0.45 + 0.55 * (double) (i / 2) / std::max (1.0, (double) (nLines - 1) * 0.5)));
                if (nLines == 2) pos = i == 0 ? -1.0 : 1.0;
                if (nLines == 3) pos = i == 0 ? 0.0 : (i == 1 ? -0.7 : 0.7);                          // the first line in the middle, the other two mirrored
                if (topo == tAdrift) pos = std::max (-1.0, std::min (1.0, pos + 0.5 * l.drift));
                // the line's angle in the room: Fixed, Circle (each repeat moves on by Step), Bounce (swings) or Random (a new place every repeat)
                {
                    const double per = std::max (0.001, l.base / sr);                              // one repeat, in seconds
                    double a = effAng[i];
                    if (path == 1) { l.pathPh += stepDeg * 32.0 / sr / per; if (l.pathPh > 3600.0) l.pathPh = std::fmod (l.pathPh, 360.0); a += l.pathPh; }
                    else if (path == 2) { l.pathPh += 32.0 / sr / (2.0 * per); a += 0.5 * stepDeg * std::sin (6.283185307179586 * l.pathPh + 1.3 * i); }
                    else if (path == 3) { l.pathT -= 32.0; if (l.pathT <= 0.0) { l.pathT = per * sr; l.pathV = (((hash ((uint32_t) (i * 53 + cnt)) >> 8) * (1.0 / 16777216.0)) * 2.0 - 1.0) * 180.0; } l.pathPh += (l.pathV - l.pathPh) * 0.02; a += l.pathPh - effAng[i] * 0.0; }
                    l.ang = sk::Place::wrap (a);
                    // a stereo track hears the angle as a pan, in step with the old placement at the default angles
                    const bool useAngles = path != 0 || ! aDef || (bCur > 0.0 && ! bDef);
                    angUsed = useAngles;
                    if (! useAngles) a = autoAngle (nLines, i);                                    // nobody moved an angle: one line is in front, two left and right, and so on
                    l.ang = sk::Place::wrap (a);
                    if (useAngles) l.bal = std::max (-1.0, std::min (1.0, std::sin (l.ang * 0.017453292519943295) * 1.15 * std::min (1.0, spread * 2.5)));
                    else l.bal = pos * spread;                  // until you move a line or set a Path, Spread places the lines as before
                }
            }
        }

        void primedLine (int i) { ln[(size_t) i].dTo = ln[(size_t) i].dFrom = ln[(size_t) i].dSl = ln[(size_t) i].base; }

        double sr = 48000.0, hostBpm = 120.0;
        sk::occ::Wall wall; int wallCnt = 31;
        std::array<Line, kLines> ln;
        sk::Limiter limiter;
        sk::SpecAnalyser wetSpec;
        sk::Env fast, slowEnv; sk::Biquad duckFilt, duckFilt2; int duckKey = 0; double duckSensLin = 1.0;
        std::array<float, kNumParams> pv {}, last {};
        int mode = 0, topo = 0, nLines = 1, nLast = 0;
        double shiftBase = 48.0, grainS = 7200.0, spread = 0.4, wobble = 0.0, duck = 0.0;
        double dryG = 1.0, wetG = 0.7, tOut = 1.0, outG = 1.0, cOut = 0.99, duckSm = 1.0, gPh = 0.0, lfoPh = 0.0, wetEnv = 0.0, inEnv = 0.0;
        int path = 0, tailMode = 0, frzBars = 0, wobShape = 0, slotsUsed = 2; bool wasPlaying = false, tailFading = false, frozenWas = false, frozenTimeout = false;
        double stepDeg = 90.0, distance = 1.0, rearLin = 1.0, baseAng[4] = { -60.0, -20.0, 20.0, 60.0 }, lineLin[4] = { 1.0, 1.0, 1.0, 1.0 }, swing = 0.0, humanize = 0.0, duckAtk = 0.01, duckRel = 0.0012, fadeS = 2.0, wobRate = 1.0, glideK = 0.00045, tailGain = 1.0, frzAge = 0.0;
        bool sync = false, frozen = false, dirty = true, primed = false;
        double dryS = 1.0, wetS = 0.7, effLinS[4] = { 1.0, 1.0, 1.0, 1.0 }, fadeStep = 1.0 / 1440.0; bool gSnap = false, ran = false;
        double lineDist[4] = { 1.0, 1.0, 1.0, 1.0 }; bool angUsed = false;
        double trBack[2] = { 0.0, 0.0 }, bAng[4] = { -60.0, -20.0, 20.0, 60.0 }; bool aDef = true, bDef = true;
        double bT = 0.0, bCur = 0.0, effAng[4] = { -60.0, -20.0, 20.0, 60.0 }, effLin[4] = { 1.0, 1.0, 1.0, 1.0 }, effDist = 1.0, sizeMul = 1.0; bool bWas = false;
        struct Res { double y1 = 0, y2 = 0, b0 = 0, a1 = 0, a2 = 0, hz = 1000, lvl = 0, ang = 0, g[8] = {}; };
        std::array<Res, 6> trRes; sk::Biquad trHp; double trAmt = 0.0, trLen = 2.0, trRoot = 0.0, trSpin = 30.0, trSpinPh = 0.0, trFeed = 0.0; int trScale = 0, trHold = 0, trKickIdx = 6, trKickCnt = 0; bool trActive = false, trDirty = true;
        int hitHold = 0, hits = 0;
        unsigned int cnt = 0;
        double swK = 0.001, fadeGlideK = 0.0007, filtK = 0.04, normS = 1.0, spreadS = 0.4, wobS = 0.0, gLat = 7200.0, gLen1 = 7200.0, gLen2 = 7200.0;   // 2.26.0: the glides
        static double glide (double c, double t, double k) { c += (t - c) * k; return std::abs (t - c) < 1.0e-7 * (1.0 + std::abs (t)) ? t : c; }
    };
}
