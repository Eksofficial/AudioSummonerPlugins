#pragma once

// Prism DSP (plain C++, no JUCE): a stereo delay with a crystallizer in its loop.
//
//   loop   - a delay line per side. What comes out of it goes through, in this order: Crystal (a blend of the plain echo and a read of
//            two overlapping Hann grains, each played backwards: a reversed chunk of Grain milliseconds centred on the delay time), a grain
//            pitch shifter (Pitch semitones, on every pass, so repeat k is k x Pitch away), the Tone tilt (a low-pass that closes, or a
//            high-pass that opens, and always a 20 Hz DC block) and a soft clip. That is the repeat you hear, and (times Feedback) what
//            goes back into the line. The shifter's own delay is taken off the line's, so the repeat arrives at Time whatever the pitch.
//   Spread - 0 feeds each side from itself; 100 is a ping-pong (the mono sum goes into the left line only, and each side's repeat feeds
//            the other).
//   Freeze - nothing new goes in, the feedback is 100 %: the loop sustains.
//   Duck   - the repeats you hear (not the loop) are turned down by Duck x how loud the input is.
//   Mix    - dry is full up to 50 %, the repeats are full from 50 %.
// Latency is the output limiter's (1.5 ms). No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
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
            float inLevel = 0, wetLevel = 0, duckGain = 1, timeMs = 380, grainPhase = 0, fb = 0;
            int hits = 0;
            bool frozen = false;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            const int lineLen = (int) (4.3 * sr);
            for (auto& c : ch)
            {
                c.line.init (lineLen);
                c.sring.init ((int) (0.25 * sr));
            }
            limiter.prepare (sr);
            fast.set (sr, 0.003, 0.12);
            slowEnv.set (sr, 0.004, 0.25);
            cOut = sk::timeCoef (0.010, sr);
            const sk::ParamInfo* tab = kParams;
            for (int i = 0; i < kNumParams; ++i) prmv[(size_t) i] = tab[i].def;
            last.fill (-1.0e9f);
            dirty = true;
            reset();
        }

        void reset()
        {
            for (auto& c : ch)
            {
                c.line.clear(); c.sring.clear(); c.sh.phi = 0.0;
                c.lp.reset(); c.hp.reset(); c.dc = 0.0;
            }
            limiter.reset();
            timeSm = timeTarget; outG = tOut; fast.v = slowEnv.v = 0.0; duckSm = 1.0;
            gPh = 0.0; lfoPh = 0.0; hitHold = 0; cnt = 0;
        }

        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int) {}
        void setTransport (double bpm, double, bool) { if (bpm > 20.0 && bpm < 400.0) hostBpm = bpm; dirty = true; }

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;
            for (int i = 0; i < kNumParams; ++i) prmv[(size_t) i] = v[i];
            sync = v[pSync] > 0.5f;
            const double ms = sync ? kDivBeats[std::max (0, std::min (8, (int) std::lround (v[pDiv])))] * 60000.0 / hostBpm : (double) v[pTime];
            timeTarget = std::max (10.0, std::min (4000.0, ms)) * 0.001 * sr;
            frozen = v[pFreeze] > 0.5f;
            fbGain = frozen ? 1.0 : (double) v[pFeedback] * 0.01 * 0.98 + (v[pFeedback] >= 99.5f ? 0.02 : 0.0);
            pitchSt = (double) v[pPitch];
            crystal = (double) v[pCrystal] * 0.01;
            grainS = (double) v[pGrain] * 0.001 * sr;
            tone = (double) v[pTone] * 0.01;
            spread = (double) v[pSpread] * 0.01;
            wobble = (double) v[pWobble] * 0.01;
            duck = (double) v[pDuck] * 0.01;
            const double m = (double) v[pMix] * 0.01;
            dryG = std::min (1.0, 2.0 * (1.0 - m)); wetG = std::min (1.0, 2.0 * m);
            tOut = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            useShift = std::abs (pitchSt) > 0.004;
            cnt = 0;
        }

        inline void process (double inL, double inR, double* out)
        {
            // control, every 32 samples: the glide of the time, the tone filters, the ducking
            if ((cnt++ & 31) == 0) control();

            timeSm += (timeTarget - timeSm) * 0.00045;
            lfoPh += 1.0 / sr;
            const double wob = wobble * 0.0016 * sr * (std::sin (6.2831853 * 0.63 * lfoPh) + 0.55 * std::sin (6.2831853 * 1.71 * lfoPh + 1.3) + 0.3 * std::sin (6.2831853 * 3.1 * lfoPh + 0.4));
            const double D = std::max (shiftDelay + 8.0, timeSm + wob);       // the whole loop's delay
            const double Dl = D - shiftDelay;                               // the line's share
            const double inMono = 0.5 * (inL + inR);

            // two overlapping reversed grains (a Hann window each, half a grain apart)
            const double G = std::max (32.0, std::min (grainS, Dl - 4.0));
            gPh += 1.0 / G; if (gPh >= 1.0) gPh -= 1.0;
            double gp2 = gPh + 0.5; if (gp2 >= 1.0) gp2 -= 1.0;
            const double w1 = sk::hann01 (gPh), w2 = sk::hann01 (gp2);
            const double aN = std::cos (crystal * 1.5707963), aR = std::sin (crystal * 1.5707963);

            double wet[2];
            for (int k = 0; k < 2; ++k)
            {
                Chan& c = ch[(size_t) k];
                double y = c.line.read (Dl) * aN;
                if (crystal > 0.001)
                    y += aR * (w1 * c.line.read (Dl - G + 2.0 * G * gPh) + w2 * c.line.read (Dl - G + 2.0 * G * gp2));   // the delay rises 2 samples a sample: the read runs backwards
                c.sring.push (y);
                double s = useShift ? c.sh.process (c.sring, shiftBase) : c.sring.read (shiftDelay);
                s = c.hp.process (c.lp.process (s));
                s = std::tanh (s * 0.9) * (1.0 / 0.9);
                wet[k] = std::isfinite (s) ? s : 0.0;
            }

            // into the loop: Spread 0 keeps the sides apart; 100 is a ping-pong
            const double inpL = (1.0 - spread) * inL + spread * inMono, inpR = (1.0 - spread) * inR;
            const double fbL = (1.0 - spread) * wet[0] + spread * wet[1], fbR = (1.0 - spread) * wet[1] + spread * wet[0];
            const double gin = frozen ? 0.0 : 1.0;
            ch[0].line.push (inpL * gin + fbL * fbGain);
            ch[1].line.push (inpR * gin + fbR * fbGain);

            // what you hear
            const double lvl = fast.process (inMono);
            const double x = std::min (1.0, lvl * 7.0);
            const double dTarget = 1.0 - duck * x;
            duckSm += (dTarget - duckSm) * (dTarget < duckSm ? 0.01 : 0.0012);
            const double wl = wet[0] * wetG * duckSm, wr = wet[1] * wetG * duckSm;
            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { (inL * dryG + wl) * outG, (inR * dryG + wr) * outG };
            limiter.process (io, 2);
            out[0] = std::isfinite (io[0]) ? io[0] : 0.0; out[1] = std::isfinite (io[1]) ? io[1] : 0.0;
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;

            // the picture
            wetEnv = std::max (std::abs (wl) + std::abs (wr), wetEnv * 0.9995);
            inEnv = std::max (std::abs (inMono), inEnv * 0.9995);
            if (hitHold > 0) --hitHold;
            else if (slowEnv.process (inMono) > 0.02 && lvl > 0.04) { ++hits; hitHold = (int) (0.18 * sr); }
            timeNow = D;
        }

        void fillView (View& vw) const
        {
            vw.inLevel = (float) std::min (1.0, inEnv * 2.0); vw.wetLevel = (float) std::min (1.0, wetEnv); vw.duckGain = (float) duckSm;
            vw.timeMs = (float) (timeSm / sr * 1000.0); vw.grainPhase = (float) gPh; vw.hits = hits; vw.frozen = frozen; vw.fb = (float) fbGain;
        }

        // for tests: the loop's delay as it is now, in samples
        double currentDelay() const { return timeNow; }

    private:
        struct Chan
        {
            sk::Ring line, sring;
            sk::Shifter sh;
            sk::Biquad lp, hp;
            double dc = 0.0;
        };

        void control()
        {
            // the shifter's window: long when there is room, short for a short delay (its own delay is taken off the line's)
            const double win = std::max (0.008 * sr, std::min (0.060 * sr, 0.45 * timeTarget));
            shiftBase = 0.001 * sr;
            for (auto& c : ch) { c.sh.setWindow (win); c.sh.setCents (pitchSt * 100.0); }   // (the pitch is set after the window: it is a rate per window)
            shiftDelay = shiftBase + 0.5 * win;
            double lpF = 0.45 * sr, hpF = 20.0;
            if (tone < 0.0) lpF = 400.0 + 17600.0 * (1.0 + tone) * (1.0 + tone);
            else hpF = 20.0 + 1800.0 * tone * tone;
            lpF = std::min (lpF, 0.45 * sr);
            for (auto& c : ch) { c.lp.lowpass (sr, lpF, 0.62); c.hp.highpass (sr, hpF, 0.62); }
        }

        double sr = 48000.0, hostBpm = 120.0;
        std::array<Chan, 2> ch;
        sk::Limiter limiter;
        sk::Env fast, slowEnv;
        std::array<float, kNumParams> prmv {}, last {};
        double timeTarget = 0.38 * 48000.0, timeSm = 0.38 * 48000.0, timeNow = 0.0, shiftDelay = 1500.0, shiftBase = 48.0;
        double fbGain = 0.45, pitchSt = 0.0, crystal = 0.0, grainS = 7200.0, tone = 0.0, spread = 0.4, wobble = 0.0, duck = 0.0;
        double dryG = 1.0, wetG = 0.7, tOut = 1.0, outG = 1.0, cOut = 0.99, duckSm = 1.0, gPh = 0.0, lfoPh = 0.0, wetEnv = 0.0, inEnv = 0.0;
        bool sync = false, frozen = false, useShift = false, dirty = true;
        int hitHold = 0, hits = 0;
        unsigned int cnt = 0;
    };
}
