#pragma once

// Prism DSP (plain C++, no JUCE): a four-line stereo delay with a crystallizer in each line and an effect section that works only on the echoes.
//
//   lines     - up to four delay lines (Lines), each a stereo pair, at Time x (1 + k x Spacing). What comes out of a line goes through, in
//               order: Reverse (a blend of the plain echo and two overlapping Hann grains read backwards: the read delay rises two samples a
//               sample), a grain pitch shifter (Pitch semitones on every pass), the effects (high pass, low pass, saturation, distortion,
//               bit and sample-rate crush) and a soft clip. That is the echo you hear, and (times Feedback) what goes round again, so the
//               effects bite deeper on every repeat. The shifter's own delay is taken off the line's, so the echo arrives at its time.
//   Reverse   - 0..100: how many of the lines are reversed (line k is reversed by clamp (Reverse x Lines - k, 0, 1)).
//   Topology  - Single: every line takes the input and feeds itself. Ping Pong: the mono sum goes into the left side and each side's echo
//               feeds the other. Cascade: the input goes into line 1, each line feeds the next, the last feeds line 1 again. Adrift: Single,
//               but each line's time and place slowly wander.
//   Delay Mode- Fade: a change of Time crossfades two reads (no pitch bend). Doppler: it glides (the pitch bends). Shimmer: the shifted copy
//               (Pitch, or +12 when it is 0) is added to the plain one on every pass. De-Shimmer: the same, -12.
//   Freeze    - nothing new goes in, the feedback is 100 %.   Duck: the echoes you hear (not the loop) are turned down by how loud the input is.
//   Mix       - dry is full up to 50 %, the echoes are full from 50 %.
// Latency is the output limiter's (1.5 ms). No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkSpectrum.h"
#include "PrismParams.h"
#include <algorithm>
#include <array>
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
            bool frozen = false;
            std::array<float, sk::SpecAnalyser::kCols> spec {};             // the live spectrum of the echoes (SkSpectrum.h)
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            const int lineLen = (int) (4.4 * sr);
            for (auto& l : ln)
                for (int k = 0; k < 2; ++k) { l.r[k].init (lineLen); l.s[k].init ((int) (0.25 * sr)); }
            limiter.prepare (sr); wetSpec.prepare (sr);
            fast.set (sr, 0.003, 0.12);
            slowEnv.set (sr, 0.004, 0.25);
            cOut = sk::timeCoef (0.010, sr);
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = kParams[i].def;
            last.fill (-1.0e9f);
            dirty = true;
            reset();
        }

        void reset()
        {
            for (auto& l : ln) clearLine (l);
            limiter.reset(); wetSpec.reset();
            outG = tOut; fast.v = slowEnv.v = 0.0; duckSm = 1.0;
            gPh = 0.0; lfoPh = 0.0; hitHold = 0; cnt = 0; nLast = 0;
            for (auto& l : ln) { l.dSl = l.dTo = l.dFrom = 0.0; l.xf = 1.0; }
            primed = false;
        }

        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int) {}
        void setTransport (double bpm, double, bool) { if (bpm > 20.0 && bpm < 400.0 && bpm != hostBpm) { hostBpm = bpm; dirty = true; } }

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = v[i];
            mode = std::max (0, std::min (3, (int) std::lround (v[pMode])));
            topo = std::max (0, std::min (3, (int) std::lround (v[pTopology])));
            nLines = std::max (1, std::min (kLines, (int) std::lround (v[pLines])));
            sync = v[pSync] > 0.5f;
            const double ms = sync ? kDivBeats[std::max (0, std::min (8, (int) std::lround (v[pDiv])))] * 60000.0 / hostBpm : (double) v[pTime];
            baseTime = std::max (10.0, std::min (2000.0, ms)) * 0.001 * sr;
            spacing = (double) v[pSpacing] * 0.01;
            frozen = v[pFreeze] > 0.5f;
            fbGain = frozen ? 1.0 : (double) v[pFeedback] * 0.01 * 0.98 + (v[pFeedback] >= 99.5f ? 0.02 : 0.0);
            pitchSt = (double) v[pPitch];
            reverse = (double) v[pReverse] * 0.01;
            grainS = (double) v[pGrain] * 0.001 * sr;
            spread = (double) v[pSpread] * 0.01;
            wobble = (double) v[pWobble] * 0.01;
            duck = (double) v[pDuck] * 0.01;
            const double m = (double) v[pMix] * 0.01;
            dryG = std::min (1.0, 2.0 * (1.0 - m)); wetG = std::min (1.0, 2.0 * m);
            hpF = (double) v[pHighPass]; lpF = std::min ((double) v[pLowPass], 0.45 * sr);
            satD = 1.0 + 5.0 * (double) v[pSat] * 0.01; satOn = v[pSat] > 0.4f;
            distG = 1.0 + 24.0 * std::pow ((double) v[pDist] * 0.01, 2.0); distOn = v[pDist] > 0.4f;
            bitsQ = std::pow (2.0, (double) v[pBits] - 1.0); bitsOn = v[pBits] < 15.95f;
            rateF = std::max (1.0, (double) v[pRate]); rateOn = v[pRate] > 1.05f;
            tOut = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            cnt = 0;
        }

        inline void process (double inL, double inR, double* out)
        {
            if ((cnt++ & 31) == 0) control();

            lfoPh += 1.0 / sr;
            gPh += 1.0 / std::max (32.0, grainS); if (gPh >= 1.0) gPh -= 1.0;
            double gp2 = gPh + 0.5; if (gp2 >= 1.0) gp2 -= 1.0;
            const double w1 = sk::hann01 (gPh), w2 = sk::hann01 (gp2);
            const double inMono = 0.5 * (inL + inR);
            const double gin = frozen ? 0.0 : 1.0;

            // every line: what comes out of it now
            double wet[kLines][2] = {};
            for (int i = 0; i < nLines; ++i)
            {
                Line& l = ln[(size_t) i];
                // its time: it glides (Doppler) or crossfades (Fade) when Time changes
                const double tgt = l.target;
                if (mode == mFade)
                {
                    if (! primed || std::abs (tgt - l.dTo) > 0.0015 * sr)
                    {
                        if (! primed) { l.dFrom = l.dTo = tgt; l.xf = 1.0; }
                        else { l.dFrom = l.xf < 0.5 ? l.dFrom : l.dTo; l.dTo = tgt; l.xf = 0.0; }
                    }
                    else l.dTo = tgt;
                    if (l.xf < 1.0) l.xf = std::min (1.0, l.xf + 1.0 / (0.09 * sr));
                }
                else
                {
                    if (! primed) l.dSl = tgt;
                    l.dSl += (tgt - l.dSl) * 0.00045;
                    l.dTo = l.dFrom = l.dSl; l.xf = 1.0;
                }
                const double wob = wobble * 0.0016 * sr * (std::sin (6.2831853 * 0.63 * lfoPh + (double) i * 1.9) + 0.55 * std::sin (6.2831853 * 1.71 * lfoPh + 1.3 + (double) i) + 0.3 * std::sin (6.2831853 * 3.1 * lfoPh + 0.4 * (double) i));
                const double dTo = std::max (shiftDelay + 8.0, l.dTo + wob), dFrom = std::max (shiftDelay + 8.0, l.dFrom + wob);
                const double rev = std::max (0.0, std::min (1.0, reverse * (double) nLines - (double) i));
                const double aN = std::cos (rev * 1.5707963), aR = std::sin (rev * 1.5707963);
                for (int k = 0; k < 2; ++k)
                {
                    auto readAt = [&] (double d)
                    {
                        const double dl = d - shiftDelay;
                        const double G = std::max (32.0, std::min (grainS, dl - 4.0));
                        double y = l.r[k].read (dl) * aN;
                        if (rev > 0.001)
                            y += aR * (w1 * l.r[k].read (dl - G + 2.0 * G * gPh) + w2 * l.r[k].read (dl - G + 2.0 * G * gp2));   // the delay rises 2 samples a sample: the read runs backwards
                        return y;
                    };
                    double y;
                    if (l.xf < 1.0) y = std::cos (l.xf * 1.5707963) * readAt (dFrom) + std::sin (l.xf * 1.5707963) * readAt (dTo);
                    else y = readAt (dTo);
                    l.s[k].push (y);
                    const double plain = l.s[k].read (shiftDelay);
                    double s;
                    if (mode >= mShimmer) s = 0.5 * (plain + l.sh[k].process (l.s[k], shiftBase));
                    else s = useShift ? l.sh[k].process (l.s[k], shiftBase) : plain;
                    // the effects, only on the echoes
                    s = l.hp[k].process (s);
                    if (lpOn) s = l.lp[k].process (s);
                    if (satOn) s = std::tanh (s * satD) * (1.0 + 0.6 * (satD - 1.0)) / satD;
                    if (distOn) s = std::max (-1.0, std::min (1.0, s * distG)) * (1.0 / (1.0 + 0.45 * (distG - 1.0) / 24.0 * 4.0));
                    if (rateOn)
                    {
                        l.hph[k] += 1.0 / rateF;
                        if (l.hph[k] >= 1.0) { l.hph[k] -= std::floor (l.hph[k]); l.held[k] = s; }
                        s = l.held[k];
                    }
                    if (bitsOn) s = std::round (s * bitsQ) / bitsQ;
                    s = std::tanh (s * 0.9) * (1.0 / 0.9);
                    wet[i][k] = std::isfinite (s) ? s : 0.0;
                }
            }
            primed = true;

            // into the lines
            for (int i = 0; i < nLines; ++i)
            {
                Line& l = ln[(size_t) i];
                double a, b;
                switch (topo)
                {
                    case tPingPong: a = inMono * gin + wet[i][1] * fbGain; b = wet[i][0] * fbGain; break;
                    case tCascade:
                        if (i == 0) { a = inL * gin + wet[nLines - 1][0] * fbGain; b = inR * gin + wet[nLines - 1][1] * fbGain; }
                        else { a = wet[i - 1][0]; b = wet[i - 1][1]; }
                        break;
                    default: a = inL * gin + wet[i][0] * fbGain; b = inR * gin + wet[i][1] * fbGain; break;
                }
                l.r[0].push (a); l.r[1].push (b);
            }

            // what you hear: the lines, each placed by Spread
            double wl = 0.0, wr = 0.0;
            const double norm = 1.0 / std::sqrt ((double) nLines);
            for (int i = 0; i < nLines; ++i)
            {
                const double bal = ln[(size_t) i].bal;
                wl += wet[i][0] * (1.0 - std::max (0.0, bal)) * norm;
                wr += wet[i][1] * (1.0 + std::min (0.0, bal)) * norm;
                ln[(size_t) i].lvl = std::max (std::abs (wet[i][0]) + std::abs (wet[i][1]), ln[(size_t) i].lvl * 0.9995);
            }
            const double lvl = fast.process (inMono);
            const double x = std::min (1.0, lvl * 7.0);
            const double dTarget = 1.0 - duck * x;
            duckSm += (dTarget - duckSm) * (dTarget < duckSm ? 0.01 : 0.0012);
            wl *= wetG * duckSm; wr *= wetG * duckSm;
            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { (inL * dryG + wl) * outG, (inR * dryG + wr) * outG };
            limiter.process (io, 2);
            out[0] = std::isfinite (io[0]) ? io[0] : 0.0; out[1] = std::isfinite (io[1]) ? io[1] : 0.0;
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;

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
            vw.grainPhase = (float) gPh; vw.hits = hits; vw.frozen = frozen; vw.fb = (float) fbGain;
            vw.lines = nLines; vw.topology = topo; vw.mode = mode; vw.spec = wetSpec.cols();
            for (int i = 0; i < kLines; ++i)
            {
                vw.lineMs[(size_t) i] = (float) (ln[(size_t) i].dTo / sr * 1000.0);
                vw.lineLevel[(size_t) i] = (float) std::min (1.0, ln[(size_t) i].lvl);
                vw.lineReverse[(size_t) i] = (float) std::max (0.0, std::min (1.0, reverse * (double) nLines - (double) i));
                vw.lineBalance[(size_t) i] = (float) ln[(size_t) i].bal;
            }
        }

        // for tests: a line's delay as it is now, in samples
        double currentDelay (int i) const { return ln[(size_t) i].dTo; }

    private:
        struct Line
        {
            sk::Ring r[2], s[2];
            sk::Shifter sh[2];
            sk::Biquad hp[2], lp[2];
            double held[2] = {}, hph[2] = {};
            double dTo = 0.0, dFrom = 0.0, dSl = 0.0, xf = 1.0, target = 0.0, bal = 0.0, lvl = 0.0, drift = 0.0, driftT = 0.0, driftV = 0.0;
            bool active = false;
        };

        void clearLine (Line& l)
        {
            for (int k = 0; k < 2; ++k) { l.r[k].clear(); l.s[k].clear(); l.sh[k].phi = 0.0; l.hp[k].reset(); l.lp[k].reset(); l.held[k] = l.hph[k] = 0.0; }
            l.lvl = 0.0;
        }

        static uint32_t hash (uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }

        // every 32 samples: the lines' times, the shifter, the filters, the places
        void control()
        {
            const double minT = 10.0 * 0.001 * sr;
            // the shifter's window: long when there is room, short for a short delay (its own delay is taken off the line's)
            const double win = std::max (0.008 * sr, std::min (0.060 * sr, 0.45 * std::max (minT, baseTime)));
            shiftBase = 0.001 * sr;
            shiftDelay = shiftBase + 0.5 * win;
            double st = pitchSt;
            if (mode == mShimmer && std::abs (st) < 0.004) st = 12.0;
            if (mode == mDeShimmer && std::abs (st) < 0.004) st = -12.0;
            useShift = std::abs (st) > 0.004;
            lpOn = lpF < 0.449 * sr;
            for (int i = 0; i < kLines; ++i)
            {
                Line& l = ln[(size_t) i];
                if (i < nLines && ! l.active) { clearLine (l); l.active = true; l.dTo = l.dFrom = l.dSl = 0.0; l.xf = 1.0; primedLine (i); }
                if (i >= nLines) l.active = false;
                for (int k = 0; k < 2; ++k)
                {
                    l.sh[k].setWindow (win); l.sh[k].setCents (st * 100.0);
                    l.hp[k].highpass (sr, std::max (20.0, hpF), 0.62);
                    if (lpOn) l.lp[k].lowpass (sr, lpF, 0.62);
                }
                // slow wandering for Adrift: each line has its own random walk
                l.driftT -= 32.0;
                if (l.driftT <= 0.0)
                {
                    l.driftT = (2.0 + 5.0 * ((hash ((uint32_t) (i * 7 + (int) hits)) >> 8) * (1.0 / 16777216.0))) * sr;
                    l.driftV = ((hash ((uint32_t) (i * 131 + 17 + (int) (lfoPh * 3.0))) >> 8) * (1.0 / 16777216.0)) * 2.0 - 1.0;
                }
                l.drift += (l.driftV - l.drift) * 0.00004 * 32.0 * 0.25;
                double t = baseTime * (1.0 + (double) i * spacing);
                if (topo == tAdrift) t *= 1.0 + 0.07 * l.drift;
                l.target = std::max (shiftDelay + 8.0, std::min (4.3 * sr - 8.0, t));
                // where it stands: alternate sides, wider for the later lines
                double pos = nLines == 1 ? 0.0 : ((i % 2 == 0 ? -1.0 : 1.0) * (0.45 + 0.55 * (double) (i / 2) / std::max (1.0, (double) (nLines - 1) * 0.5)));
                if (nLines == 2) pos = i == 0 ? -1.0 : 1.0;
                if (topo == tAdrift) pos = std::max (-1.0, std::min (1.0, pos + 0.5 * l.drift));
                l.bal = pos * spread;
            }
        }

        void primedLine (int i) { ln[(size_t) i].dTo = ln[(size_t) i].dFrom = ln[(size_t) i].dSl = baseTime * (1.0 + (double) i * spacing); }

        double sr = 48000.0, hostBpm = 120.0;
        std::array<Line, kLines> ln;
        sk::Limiter limiter;
        sk::SpecAnalyser wetSpec;
        sk::Env fast, slowEnv;
        std::array<float, kNumParams> pv {}, last {};
        int mode = 0, topo = 0, nLines = 1, nLast = 0;
        double baseTime = 0.38 * 48000.0, spacing = 0.5, shiftDelay = 1500.0, shiftBase = 48.0;
        double fbGain = 0.45, pitchSt = 0.0, reverse = 0.0, grainS = 7200.0, spread = 0.4, wobble = 0.0, duck = 0.0;
        double hpF = 20.0, lpF = 12000.0, satD = 1.0, distG = 1.0, bitsQ = 32768.0, rateF = 1.0;
        double dryG = 1.0, wetG = 0.7, tOut = 1.0, outG = 1.0, cOut = 0.99, duckSm = 1.0, gPh = 0.0, lfoPh = 0.0, wetEnv = 0.0, inEnv = 0.0;
        bool sync = false, frozen = false, useShift = false, lpOn = false, satOn = false, distOn = false, bitsOn = false, rateOn = false, dirty = true, primed = false;
        int hitHold = 0, hits = 0;
        unsigned int cnt = 0;
    };
}
