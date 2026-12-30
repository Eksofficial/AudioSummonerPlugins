#pragma once

// Slumber DSP (plain C++, no JUCE): an ambience bed from any sound. Since 1.0.0 SlumberDream.h sits on top: dreams, a memory that fills the
// Loop by itself, accidents, and a level kept near the input's. The hidden Old Sound switch leaves all of that out (0.20.0, sample for sample).
//
//   In + Drone -> Loop (before) -> Filter -> Resonator -> Loop (after) -> Echo (Tape / BBD / Digital) -> Fog -> Mix
//
// Drone: a sine and two slightly detuned saws. Loop: a 5 s stereo looper (record the input or the output,
// speed -2..2). Filter: a state-variable (Sweep = Tone closes or opens it; or LP / HP / BP) or a comb.
// Resonator: two tuned ringing bodies. Echo: two delay lines (Ping-Pong / Dual / Wide) with a wobble
// (six shapes), drive, noise and an HP and LP in the loop; Freeze closes the loop and stops new sound
// going in. Fog: an 8-line feedback reverb (sk::Fdn8) that Freeze also holds. Drift moves the drone pitch,
// the filter and the echo time very slowly. Latency 0. The engine is written fresh for the kit (the zip
// that inspired it was an idea source only).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SlumberParams.h"
#include "WhorlDsp.h"
#include "SlumberDream.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace slm
{
    namespace detail
    {
        struct Sm
        {
            double v = 0.0, c = 0.0;
            void set (double sr, double ms) { c = std::exp (-1.0 / (std::max (ms, 0.01) * 0.001 * sr)); }
            void snap (double x) { v = x; }
            inline double next (double t) { v = t + c * (v - t); return v; }
        };

        inline double polyBlep (double p, double dt)
        {
            if (p < dt) { p /= dt; return p + p - p * p - 1.0; }
            if (p > 1.0 - dt) { p = (p - 1.0) / dt; return p * p + p + p + 1.0; }
            return 0.0;
        }

        // one zero-delay-feedback state-variable filter
        struct Svf
        {
            double ic1 = 0.0, ic2 = 0.0;
            void reset() { ic1 = ic2 = 0.0; }
            // g = tan (pi fc / sr), k = 1 / Q
            inline void run (double x, double g, double k, double& lp, double& bp, double& hp)
            {
                const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;
                const double v3 = x - ic2;
                const double v1 = a1 * ic1 + a2 * v3;
                const double v2 = ic2 + a2 * ic1 + a3 * v3;
                ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
                lp = v2; bp = v1; hp = x - k * v1 - v2;
            }
        };
    }

    class Dsp
    {
    public:
        static constexpr double kLoopSeconds = 5.0;
        static constexpr int kCtl = 16;                 // control-rate block (filter, resonator, comb)

        enum Command { cmdNone = 0, cmdClearLoop = 1 };

        struct View
        {
            float inLevel = 0.0f, outLevel = 0.0f;      // 0..1, smoothed peaks
            float echoLevel = 0.0f, fogLevel = 0.0f;    // what the echo and the fog are putting out now
            float loopPos = 0.0f, loopSec = 0.0f;       // playhead 0..1, loop length
            float recSec = 0.0f;
            float droneHz = 0.0f, cutoffHz = 0.0f;
            float freeze = 0.0f;                        // 0..1, smoothed
            bool recording = false, hasLoop = false;
            int accident = -1; float accPos = 0.0f;     // what is happening by itself now, and how far through
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            loopCap = (int) (kLoopSeconds * sr);
            for (auto& b : loopBuf) b.assign ((size_t) loopCap + 2, 0.0f);
            sleeper.prepare (sr);
            for (auto& r : echo) r.init ((int) (2.6 * sr));
            for (auto& r : comb) r.init ((int) (sr / 30.0) + 8);
            for (auto& r : resRing) r.init ((int) (sr / 25.0) + 16);
            for (auto& t : resDamp) t.c = sk::lpCoef (5500.0, sr);
            fdn.prepare (sr, 2.5, 7717u);
            whorl.prepare (sr);
            for (auto* s : { &sDrone, &sLoop, &sEcho, &sFog, &sMix, &sOut, &sResMix, &sNoise, &sDrive, &sFbDry }) s->set (sr, 20.0);
            sPitch.set (sr, 30.0); sSpeed.set (sr, 120.0); sTone.set (sr, 25.0); sReso.set (sr, 25.0);
            sFreeze.set (sr, 60.0); sWobDepth.set (sr, 40.0);
            envIn.set (sr, 0.005, 0.15);
            followAtk = 1.0 - sk::timeCoef (0.06, sr); followRel = 1.0 - sk::timeCoef (0.5, sr);   // the drone follows the sound (0.7.1: 60 ms up, 0.5 s down; was 0.9 s and 3 s)
            wobSlew.c = sk::lpCoef (300.0, sr);
            dRnd.set (sr, 1.0);
            prm.fill (0.0f);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = oldDefault (i);   // (not the table's defaults: an old session starts from exactly the state it always did)
            rng.seed (0x51u);
            derive();
            snapSmoothers();
            syncWhorl();
            reset();
        }

        void reset()
        {
            for (auto& b : loopBuf) std::fill (b.begin(), b.end(), 0.0f);
            for (auto& r : echo) r.clear();
            for (auto& r : comb) r.clear();
            fdn.reset(); whorl.reset(); whorlHold = 0;
            for (auto& s : svf) s.reset();
            for (auto& r : resRing) r.clear();
            for (auto& t : resDamp) t.s = 0.0;
            for (auto& b : hpBq) b.reset();
            for (auto& b : lpBq) b.reset();
            for (auto& b : bbdBq) b.reset();
            for (auto& b : bbdBq2) b.reset();
            tapLp.fill (sk::Lp1 {}); for (auto& t : tapLp) t.c = sk::lpCoef (6500.0, sr);
            hp1 = {}; hp1.c = sk::lpCoef (30.0, sr);
            sawLp.fill (sk::Lp1 {}); for (auto& t : sawLp) t.c = sk::lpCoef (3500.0, sr);
            droneSine = droneP1 = droneP2 = 0.0;
            sleeper.reset(); fresh = true; dipping = false; dipG = 1.0;
            loopLen = 0; recPos = 0; recording = false; hasLoop = false; loopPhase = 0.0; recWasOn = false;
            outPrev = { 0.0, 0.0 };
            lfoPh = lfoPh2 = 0.0; shHeld = 0.0; wobV = 0.0; envIn.v = 0.0; followEnv = 0.0; followGain = 1.0;
            ctlCount = 0; viewIn = viewOut = viewEcho = viewFog = 0.0;
            tNow = tNow2 = prm[pTime] * 0.001 * sr;
            applyControl();
        }

        void regenerate (unsigned int seed) { rng.seed (seed ? seed * 2654435761u + 7u : 0x51u); whorl.regenerate (seed); }
        void setOutput (sk::OutMode, double) {}
        void command (int c) { if (c == cmdClearLoop) { hasLoop = false; loopLen = 0; recording = false; recPos = 0; } }
        void setTransport (double bpm, double ppq, bool playing) { whorl.setTransport (bpm, ppq, playing); }
        int getLatencySamples() const { return 0; }
        int maxLatencySamples() const { return 0; }

        void setPlayhead (long long pos, bool valid) { sleeper.setPlayhead (pos, valid); }
        // Another dream is another set of hidden controls at once: the sound dips for a moment (12 ms down, 25 ms for the filters to settle, 25 ms up) and changes in the dip.
        void setParams (const float* v)
        {
            if (! fresh && v[pClassic] <= 0.5f && ! classic && v[pDream] != rawPrm[(size_t) pDream])
            {
                std::copy (v, v + kNumParams, nextPrm.begin()); dipping = true; return;
            }
            fresh = dipping = false;
            take (v);
        }
        void take (const float* v)
        {
            if (std::memcmp (rawPrm.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = rawPrm[(size_t) i] = v[i];
            classic = v[pClassic] > 0.5f;
            if (! classic) { dreamt (prm); prm[pFollow] = 100.0f; prm[pLoopRec] = 0.0f; prm[pLoopSrc] = 0.0f; }
            sleeper.set (classic ? 0.0 : v[pRestless] * 0.01, (int) std::lround (v[pDream]), classic ? 0.0 : prm[pLoop] * 0.01, prm[pSpeed]);
            if (! classic) prm[pLoop] = 0.0f;
            derive();
            syncWhorl();
        }

        // Summoner Link (Puppeteer can listen to these): 0 = the echo's level, 1 = the fog's
        static const char* linkSignalName (int k) { return k == 0 ? "Echo Level" : (k == 1 ? "Fog Level" : nullptr); }
        float linkSignal (int k) const { return (float) std::min (1.0, k == 0 ? viewEcho : viewFog); }

        void fillView (View& v) const
        {
            v.inLevel = (float) std::min (1.0, viewIn);  v.outLevel = (float) std::min (1.0, viewOut);
            v.echoLevel = (float) std::min (1.0, viewEcho); v.fogLevel = (float) std::min (1.0, viewFog);
            v.loopSec = (float) (loopLen / sr);
            v.loopPos = loopLen > 0 ? (float) (loopPhase / (double) loopLen) : 0.0f;
            v.recSec = (float) (recPos / sr);
            v.droneHz = (float) droneHz; v.cutoffHz = (float) cutoffNow;
            v.freeze = (float) sFreeze.v;
            v.recording = recording; v.hasLoop = hasLoop;
            v.accident = sleeper.kind; v.accPos = (float) sleeper.pos();
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            const double dryL = inL, dryR = inR;
            if (dipping) { dipG -= 1.0 / (0.012 * sr); if (dipG <= 0.0) { dipG = -1.0; dipping = false; take (nextPrm.data()); } }
            else if (dipG < 1.0) dipG = std::min (1.0, dipG + 1.0 / (0.025 * sr));
            const Sleeper::Out acc = sleeper.next (inL, inR, classic);

            // smoothed controls
            const double drone = sDrone.next (droneT), loopLvl = sLoop.next (loopT), echoWet = std::max (sEcho.next (echoT), acc.echo);
            const double fogLvl = sFog.next (fogT), mix = sMix.next (mixT), og = sOut.next (outT);
            const double resMix = sResMix.next (std::max (resMixT, acc.ring)), frz = sFreeze.next (std::max (freezeT, acc.hold)), speed = sSpeed.next (speedT);
            const double noiseAmt = sNoise.next (noiseT), driveAmt = sDrive.next (driveT);
            const double semis = sPitch.next (pitchT + acc.semis), toneS = sTone.next (toneT), resoS = sReso.next (resoT);
            const double wobD = sWobDepth.next (wobDepthT);
            // the drone's level follows the input's: a peak follower (0.7.1: about 60 ms up, 0.5 s down), mapped -60 dBFS to 0 and -20 dBFS to 1
            {
                const double a = std::max (std::abs (dryL), std::abs (dryR));
                followEnv += (a - followEnv) * (a > followEnv ? followAtk : followRel);
            }
            if (++ctlCount >= kCtl)
            {
                ctlCount = 0; ctlTone = toneS; ctlReso = resoS; ctlSemis = semis; applyControl();
                const double lv = followEnv > 1.0e-5 ? std::clamp ((20.0 * std::log10 (followEnv) + 60.0) / 40.0, 0.0, 1.4) : 0.0;
                followGain = (1.0 - followAmt) + followAmt * lv;
            }

            // slow drift (-1..1 each, scaled by the Drift amount)
            const double dA = (driftA.process (rng) * 2.0 - 1.0) * driftAmt;
            dB = (driftB.process (rng) * 2.0 - 1.0) * driftAmt;
            dC = (driftC.process (rng) * 2.0 - 1.0) * driftAmt;
            ctlDriftA = dA;

            // ---- loop (record / play) ----
            double loopL = 0.0, loopR = 0.0;
            const bool recWant = prm[pLoopRec] > 0.5f;
            if (recWant && ! recWasOn) { recording = true; recPos = 0; }
            if (! recWant && recWasOn && recording) finishRecord();
            recWasOn = recWant;
            if (recording)
            {
                const double sL = loopFromOut ? outPrev[0] : dryL, sR = loopFromOut ? outPrev[1] : dryR;
                loopBuf[0][(size_t) recPos] = (float) sL; loopBuf[1][(size_t) recPos] = (float) sR;
                if (++recPos >= loopCap) finishRecord();
            }
            else if (hasLoop && loopLen > 8)
            {
                const double p = loopPhase;
                const int i0 = (int) p; const double f = p - i0;
                const int i1 = i0 + 1 >= loopLen ? 0 : i0 + 1;
                loopL = loopBuf[0][(size_t) i0] * (1.0 - f) + loopBuf[0][(size_t) i1] * f;
                loopR = loopBuf[1][(size_t) i0] * (1.0 - f) + loopBuf[1][(size_t) i1] * f;
                const double fade = std::min (0.02 * sr, loopLen * 0.25);
                const double edge = std::min ({ 1.0, p / fade, ((double) loopLen - p) / fade });
                const double stopped = std::min (1.0, std::abs (speed) * 6.0);      // speed 0: the tape stops
                const double gl = edge * stopped * loopLvl;
                loopL *= gl; loopR *= gl;
                loopPhase += speed;
                while (loopPhase >= loopLen) loopPhase -= loopLen;
                while (loopPhase < 0.0) loopPhase += loopLen;
            }
            viewLoop = loopL;

            // ---- drone ----
            double dl = 0.0, dr = 0.0;
            if (drone > 1.0e-4)
            {
                droneHz = 130.8128 * std::pow (2.0, (ctlSemis + (dA * 14.0) / 100.0) / 12.0);
                const double inc = droneHz / sr;
                droneSine += inc;     if (droneSine >= 1.0) droneSine -= 1.0;
                droneP1 += inc * 1.0071; if (droneP1 >= 1.0) droneP1 -= 1.0;
                droneP2 += inc * 0.9932; if (droneP2 >= 1.0) droneP2 -= 1.0;
                const double s = sk::sin01 (droneSine);
                const double w1 = sawLp[0].process (2.0 * droneP1 - 1.0 - detail::polyBlep (droneP1, inc * 1.0071));
                const double w2 = sawLp[1].process (2.0 * droneP2 - 1.0 - detail::polyBlep (droneP2, inc * 0.9932));
                const double g = drone * drone * 0.30 * followGain;
                dl = (s * 0.55 + w1 * 0.30 + w2 * 0.12) * g;
                dr = (s * 0.55 + w2 * 0.30 + w1 * 0.12) * g;
            }

            // ---- sources, loop before ----
            double xl = inL * acc.duck + acc.l + dl + (loopPost ? 0.0 : loopL);
            double xr = inR * acc.duck + acc.r + dr + (loopPost ? 0.0 : loopR);

            // ---- filter ----
            double fl, fr;
            if (filterMode == fComb)
            {
                const double d = std::clamp (combLen, 8.0, (double) comb[0].size - 8.0);
                const double yl = comb[0].read (d), yr = comb[1].read (d * 1.013);
                comb[0].push (sat (xl + combFb * yl)); comb[1].push (sat (xr + combFb * yr));
                const double nrm = 1.0 - 0.5 * combFb;
                fl = (xl + combFb * yl) * nrm; fr = (xr + combFb * yr) * nrm;
            }
            else
            {
                double lp, bp, hp;
                svf[0].run (xl, fG, fK, lp, bp, hp);
                fl = svfOut (lp, bp, hp);
                svf[1].run (xr, fG, fK, lp, bp, hp);
                fr = svfOut (lp, bp, hp);
            }

            // ---- resonator ----
            if (resMix > 1.0e-4)
            {
                const double rl = resRun (0, fl) + 0.5 * resRun (2, fl);
                const double rr = resRun (1, fr) + 0.5 * resRun (3, fr);
                fl = fl * (1.0 - 0.5 * resMix) + resMix * rl;
                fr = fr * (1.0 - 0.5 * resMix) + resMix * rr;
            }
            if (loopPost) { fl += loopL; fr += loopR; }

            // ---- echo ----
            const double envV = envIn.process (0.5 * (dryL + dryR));
            const double lfo = wobbleValue (envV);
            const double slewC = model == mTape ? slewTape : (model == mBbd ? slewBbd : slewDig);
            const double tTarget = prm[pTime] * 0.001 * sr * (1.0 + dC * 0.02) * acc.time;
            tNow = slewC * tNow + (1.0 - slewC) * tTarget;
            const double wob = lfo * wobD * wobScale * sr * 0.008 * (0.35 + 0.65 * std::min (1.0, tNow / (0.2 * sr)));
            const double factorR = spread == sPong ? 1.0 : (spread == sDual ? 0.75 : 1.19);
            const double dL = std::clamp (tNow + wob, 3.0, (double) echo[0].size - 8.0);
            const double dR = std::clamp (tNow * factorR - wob, 3.0, (double) echo[1].size - 8.0);
            const double tapL = echo[0].read (dL), tapR = echo[1].read (dR);

            const double fbDry = sFbDry.next (fbT);
            const double fb = fbDry + (1.0 - fbDry) * frz;               // Freeze: the loop closes
            const double inGate = 1.0 - frz;
            double wl, wr;
            if (spread == sPong) { wl = 0.5 * (fl + fr) * inGate + fb * tapR; wr = fb * tapL; }
            else if (spread == sDual) { wl = fl * inGate + fb * tapL; wr = fr * inGate + fb * tapR; }
            else { const double m = 0.5 * (fl + fr) * inGate; wl = m + fb * tapL; wr = m + fb * tapR; }
            echo[0].push (echoLoop (wl, 0, driveAmt, noiseAmt));
            echo[1].push (echoLoop (wr, 1, driveAmt, noiseAmt));

            double bl = fl + echoWet * tapL, br = fr + echoWet * tapR;
            // a frozen echo with the echo dial down would be silent: Freeze brings the tail in
            if (frz > 0.0) { const double e = std::max (0.0, frz - echoWet) * 0.8; bl += e * tapL; br += e * tapR; }

            // ---- fog ----
            double fogL = 0.0, fogR = 0.0;
            if (fogLvl > 1.0e-4 || frz > 1.0e-3)
            {
                double rl, rr;
                fdn.process (0.5 * (bl + br) * 0.6 * inGate, rl, rr);
                const double fl2 = std::max (fogLvl, frz * 0.6);
                fogL = rl * fl2 * 1.2; fogR = rr * fl2 * 1.2;
                bl += fogL; br += fogR;
            }

            // ---- mix, output ----
            const double wetG = std::sin (mix * 1.5707963267948966), dryG = std::cos (mix * 1.5707963267948966);
            double yl = (dryL * dryG + bl * wetG) * og, yr = (dryR * dryG + br * wetG) * og;
            yl = softClip (yl); yr = softClip (yr);
            if (! std::isfinite (yl)) yl = 0.0;
            if (! std::isfinite (yr)) yr = 0.0;
            // ---- 0.10.0: Whorl, a second stage on the finished bed (it is skipped, and costs nothing, while its Mix is 0 and nothing in its matrix moves the Mix) ----
            if (whorlOn) whorlHold = (int) (4.0 * sr);
            if (whorlHold > 0)
            {
                --whorlHold;
                double ow[8]; whorl.process (yl, yr, ow);
                yl = ow[0]; yr = ow[1];
                if (! std::isfinite (yl)) yl = 0.0;
                if (! std::isfinite (yr)) yr = 0.0;
            }
            if (! classic) { const double lg = sleeper.level (dryL, dryR, yl, yr); yl = softClip (yl * lg) * std::max (0.0, dipG); yr = softClip (yr * lg) * std::max (0.0, dipG); }
            outPrev = { yl, yr };
            out[0] = yl; out[1] = yr;
            for (int k = 2; k < 8; ++k) out[k] = 0.0;

            // meters
            viewIn = std::max (viewIn * 0.9997, std::abs (dryL) + std::abs (dryR));
            viewOut = std::max (viewOut * 0.9997, std::abs (yl) + std::abs (yr));
            viewEcho = std::max (viewEcho * 0.9997, (std::abs (tapL) + std::abs (tapR)) * echoWet);
            viewFog = std::max (viewFog * 0.9997, std::abs (fogL) + std::abs (fogR));
        }

    private:
        inline double resRun (int i, double x)
        {
            const double y = resRing[(size_t) i].read (resD[i]);
            const double d = resDamp[(size_t) i].process (y);
            resRing[(size_t) i].push (sat (x * resN[i] * 1.0 + resG[i] * d));
            return y * 2.0;
        }

        static inline double softClip (double x)
        {
            const double a = std::abs (x);
            if (a < 0.8) return x;
            const double y = 0.8 + 0.2 * std::tanh ((a - 0.8) / 0.2);
            return x < 0.0 ? -y : y;
        }
        static inline double sat (double x) { return sk::sat (x); }

        inline double svfOut (double lp, double bp, double hp) const
        {
            switch (svfMode) { case 0: return lp; case 1: return hp; default: return bp * fK; }
        }

        void finishRecord()
        {
            recording = false;
            if (recPos >= (int) (0.05 * sr)) { loopLen = recPos; hasLoop = true; loopPhase = 0.0; }
        }

        inline double wobbleValue (double envV)
        {
            const double rate = prm[pWobbleRate];
            lfoPh += rate / sr; if (lfoPh >= 1.0) { lfoPh -= 1.0; shHeld = rng.bip(); shTick = true; }
            lfoPh2 += 9.3 / sr; if (lfoPh2 >= 1.0) lfoPh2 -= 1.0;
            double v = 0.0;
            switch ((int) std::lround (prm[pWobble]))
            {
                case 0: v = sk::sin01 (lfoPh); break;
                case 1: v = lfoPh < 0.5 ? 4.0 * lfoPh - 1.0 : 3.0 - 4.0 * lfoPh; break;
                case 2: v = dRnd.process (rng) * 2.0 - 1.0; break;
                case 3: v = shHeld; break;
                case 4: v = 0.55 * sk::sin01 (lfoPh) + 0.25 * sk::sin01 (lfoPh2) + 0.20 * (dRnd.process (rng) * 2.0 - 1.0); break;
                default: v = 2.0 * std::clamp (envV * 3.0, 0.0, 1.0) - 1.0; break;
            }
            wobV = wobSlew.c * wobV + (1.0 - wobSlew.c) * v;     // a few ms of slew so no shape steps or clicks
            return wobV;
        }

        // what goes into an echo line: the filters, the model's character, the drive, the noise
        inline double echoLoop (double v, int ch, double drive, double noiseAmt)
        {
            v = hpBq[ch].process (v);
            v = lpBq[ch].process (v);
            if (model == mTape) v = tapLp[(size_t) ch].process (v);
            else if (model == mBbd) v = bbdBq2[ch].process (bbdBq[ch].process (v));
            const double g = 1.0 + 5.0 * drive * (model == mTape ? 1.3 : 1.0);
            if (drive > 1.0e-3) v = std::tanh (v * g) / g;
            if (noiseAmt > 1.0e-3)
            {
                v += pink[(size_t) ch].process (rng.bip()) * noiseAmt * 0.04;
                if (rng.uni() < 0.00006 * noiseAmt * 48000.0 / sr * 4.0) v += rng.bip() * noiseAmt * 0.08;
            }
            if (! std::isfinite (v)) v = 0.0;
            return v;
        }

        void snapSmoothers()
        {
            sDrone.snap (droneT); sLoop.snap (loopT); sEcho.snap (echoT); sFog.snap (fogT); sMix.snap (mixT); sOut.snap (outT);
            sResMix.snap (resMixT); sNoise.snap (noiseT); sDrive.snap (driveT); sFbDry.snap (fbT);
            sPitch.snap (pitchT); sSpeed.snap (speedT); sTone.snap (toneT); sReso.snap (resoT);
            sFreeze.snap (freezeT); sWobDepth.snap (wobDepthT);
            ctlTone = toneT; ctlReso = resoT; ctlSemis = pitchT;
        }

        void derive()
        {
            const auto P = [this] (int i) { return (double) prm[(size_t) i]; };
            droneT = P (pDrone) * 0.01; pitchT = P (pPitch) + (classic ? 0.0 : P (pKey)); loopT = P (pLoop) * 0.01; speedT = P (pSpeed);
            toneT = P (pTone) * 0.01;
            const double e = P (pEcho) * 0.01;
            echoT = std::min (1.0, e * 2.5);
            fbT = e <= 0.0 ? 0.0 : 0.95 * std::pow (e, 0.9);
            fogT = P (pFog) * 0.01; mixT = P (pMix) * 0.01; outT = sk::dbToLin (P (pOutput));
            resMixT = P (pResMix) * 0.01; noiseT = P (pNoise) * 0.01; driveT = P (pDrive) * 0.01;
            resoT = P (pReso) * 0.01; freezeT = prm[pFreeze] > 0.5f ? 1.0 : 0.0;
            wobDepthT = P (pWobbleDepth) * 0.01; wobScale = 1.0;
            driftAmt = P (pDrift) * 0.01; followAmt = P (pFollow) * 0.01;
            model = std::clamp ((int) std::lround (P (pModel)), 0, 2);
            spread = std::clamp ((int) std::lround (P (pSpread)), 0, 2);
            filterMode = std::clamp ((int) std::lround (P (pFilter)), 0, 4);
            loopFromOut = prm[pLoopSrc] > 0.5f; loopPost = prm[pLoopPost] > 0.5f;
            slewTape = sk::timeCoef (0.090, sr); slewBbd = sk::timeCoef (0.130, sr); slewDig = sk::timeCoef (0.015, sr);
            driftA.set (sr, 9.0); driftB.set (sr, 13.0); driftC.set (sr, 11.0);
            dRnd.set (sr, std::max (0.08, 1.0 / std::max (0.05, P (pWobbleRate))));
            for (int c = 0; c < 2; ++c)
            {
                hpBq[c].highpass (sr, P (pEchoHp), 0.7071);
                lpBq[c].lowpass (sr, P (pEchoLp), 0.7071);
                const double T = std::max (0.02, P (pTime) * 0.001);
                const double fcB = std::clamp ((2.0 * 3072.0 / T) / 2.6, 1500.0, 9000.0);
                bbdBq[c].lowpass (sr, fcB, 0.6);
                bbdBq2[c].lowpass (sr, fcB * 1.15, 0.7071);
            }
            // fog: size and time follow the dial; Freeze makes it (nearly) endless
            const double f = fogT;
            fdn.set (0.7 + 1.3 * f, freezeT > 0.5 ? 400.0 : 1.2 + 8.0 * std::pow (f, 1.3), 7000.0, 1.0);
            applyControl();
        }

        // control-rate: filter, comb and resonator coefficients
        void applyControl()
        {
            const double t = std::clamp (ctlTone, 0.0, 1.0);
            const double k0 = 1.4142 * (1.0 - ctlReso) + 0.06;
            double fc;
            if (filterMode == fSweep)
            {
                if (t < 0.5) { svfMode = 0; fc = 120.0 * std::pow (20000.0 / 120.0, t / 0.5); }
                else         { svfMode = 1; fc = 20.0 * std::pow (3000.0 / 20.0, (t - 0.5) / 0.5); }
            }
            else
            {
                svfMode = filterMode == fLow ? 0 : (filterMode == fHigh ? 1 : 2);
                fc = 80.0 * std::pow (16000.0 / 80.0, t);
            }
            fc *= std::pow (2.0, dB * 0.35);
            fc = std::clamp (fc, 15.0, sr * 0.45);
            cutoffNow = fc;
            fG = std::tan (sk::pi * fc / sr); fK = k0;
            combLen = sr / std::clamp (40.0 * std::pow (50.0, t) * std::pow (2.0, dB * 0.2), 40.0, 3000.0);
            combFb = 0.5 + 0.45 * ctlReso;
            const double hz = 130.8128 * std::pow (2.0, ctlSemis / 12.0);
            const double dec = prm[pResDecay];
            const double hzs[4] = { hz, hz * 1.004, hz * 2.0, hz * 2.0 * 0.997 };
            for (int i = 0; i < 4; ++i)
            {
                const double period = sr / std::clamp (hzs[i], 25.0, sr * 0.2);
                resD[i] = std::max (2.0, period - 1.0);
                resG[i] = std::min (0.995, std::pow (10.0, -3.0 * (period / sr) / std::max (0.05, dec * (i >= 2 ? 0.8 : 1.0))));
                resN[i] = std::pow (1.0 - resG[i], 0.3);
            }
        }

        double sr = 48000.0;
        std::array<float, kNumParams> prm {}, rawPrm {};
        std::array<float, kNumParams> nextPrm {};
        bool classic = false, fresh = true, dipping = false;
        double dipG = 1.0;
        Sleeper sleeper;
        sk::Rng rng;

        // smoothed controls and targets
        detail::Sm sDrone, sLoop, sEcho, sFog, sMix, sOut, sResMix, sNoise, sDrive, sFbDry, sPitch, sSpeed, sTone, sReso, sFreeze, sWobDepth;
        double droneT = 0, pitchT = 0, loopT = 0, speedT = 1, toneT = 0.5, echoT = 0, fbT = 0, fogT = 0, mixT = 0.5, outT = 1;
        double resMixT = 0, noiseT = 0, driveT = 0, resoT = 0, freezeT = 0, wobDepthT = 0, wobScale = 1, driftAmt = 0;
        int model = 0, spread = 0, filterMode = 0, svfMode = 0;
        bool loopFromOut = false, loopPost = false;

        // drone
        double droneSine = 0, droneP1 = 0, droneP2 = 0, droneHz = 0;
        // Whorl as a second stage: its parameters are the table's tail (Freeze is shared with the bed's own Freeze)
        whl::Dsp whorl;
        std::array<float, whl::kNumParams> wprm {};
        bool whorlOn = false;
        int whorlHold = 0;
        void syncWhorl()
        {
            for (int i = 0; i < whl::kNumParams; ++i) wprm[(size_t) i] = prm[(size_t) (pW0 + i)];
            if (prm[pFreeze] > 0.5f) wprm[whl::pFreeze] = 1.0f;
            whorl.setParams (wprm.data());
            bool on = wprm[whl::pMix] > 0.0f;
            for (int s = 0; s < whl::kSources && ! on; ++s) if (wprm[(size_t) whl::matIndex (s, whl::dMix)] != 0.0f) on = true;
            whorlOn = on;
        }
        double followEnv = 0, followGain = 1, followAmt = 0, followAtk = 0, followRel = 0;   // the drone follows the input's level
        std::array<sk::Lp1, 2> sawLp {};

        // loop
        std::array<std::vector<float>, 2> loopBuf;
        int loopCap = 0, loopLen = 0, recPos = 0;
        bool recording = false, hasLoop = false, recWasOn = false;
        double loopPhase = 0.0, viewLoop = 0.0;
        std::array<double, 2> outPrev { 0.0, 0.0 };

        // filter, comb, resonator
        std::array<detail::Svf, 2> svf;
        std::array<sk::Ring, 2> comb;
        // resonator: a tuned feedback comb (a string) per channel, plus one an octave up
        std::array<sk::Ring, 4> resRing;
        std::array<sk::Lp1, 4> resDamp {};
        double resD[4] = { 100, 100, 50, 50 }, resG[4] = { 0, 0, 0, 0 }, resN[4] = { 1, 1, 1, 1 };
        double fG = 0.1, fK = 1.0, combLen = 100.0, combFb = 0.5, cutoffNow = 20000.0;
        double ctlTone = 0.5, ctlReso = 0.0, ctlSemis = 0.0, ctlDriftA = 0.0, dB = 0.0, dC = 0.0;
        int ctlCount = 0;

        // echo
        std::array<sk::Ring, 2> echo;
        std::array<sk::Biquad, 2> hpBq, lpBq, bbdBq, bbdBq2;
        std::array<sk::Lp1, 2> tapLp {};
        std::array<sk::Pink, 2> pink {};
        sk::Lp1 hp1 {};
        sk::Env envIn;
        sk::Drift driftA, driftB, driftC, dRnd;
        sk::Lp1 wobSlew {};
        double lfoPh = 0, lfoPh2 = 0, shHeld = 0, wobV = 0, tNow = 0, tNow2 = 0, slewTape = 0.999, slewBbd = 0.999, slewDig = 0.99;
        bool shTick = false;

        sk::Fdn8 fdn;
        double viewIn = 0, viewOut = 0, viewEcho = 0, viewFog = 0;
    };
}
