#pragma once

// Reaver DSP (plain C++): your own sound, thrown past you. An effect only, it makes no sound of its own.
//
// The input (summed to mono) is the thing that flies. A cubic Bezier through four nodes in a 2 m-ish
// arena round the listener (or an orbit, for the Flail) is walked by a swing curve (Cleaver, Rapier,
// Polearm, Flail, Riser). For the point the sound is at:
//   * a delay of distance / 343 m/s read with 4-point Hermite interpolation: true Doppler;
//   * one delay per ear: Woodworth interaural time difference, a head-shadow low-pass and a level
//     difference on the far ear;
//   * the input is split into three bands (sub weight < 180 Hz, core, blade edge > 2.2 kHz) before the
//     delay, so each band's gain can follow the swing: weight rises as it comes close, edge opens with speed;
//   * a four-stage all-pass chirp (whip) on the edge band and a peaking band that sweeps up with speed;
//   * Kinetic: loudness follows speed;
//   * Suction: in the last stretch before the swing's end (the hit) the sound swells and brightens; Gap:
//     a raised-cosine hole just before the hit.
// Trigger: Loop (with a Rest; locks to the host's song position when synced), On Hit (a transient in the
// input starts one swing), Manual (a swing starts only on SWING NOW). Start Offset: where on the path a swing starts. 5.1 and 7.1: the swing is panned round the speakers.
// Latency 0. No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "ReaverParams.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace rvr
{
    class Dsp
    {
    public:
        struct View
        {
            float u = 0, x = 0, y = 0, speed = 0, level = 0, hit = 0;
            int active = 0, seq = 0, combo = 0;
            float tire = 0;   // fatigue so far, 0..1 (0 when Fatigue is 0)
        };

        // ringSec: the longest Doppler delay. The plugin uses the default; a host that asks for more than 100 % Doppler needs more
        void prepare (double sampleRate, double ringSec = 0.06)
        {
            sr = sampleRate; mixPrimed = false;
            spatial.prepare (sr); bus.n = spatial.channels();
            lim.prepare (sr, 1.5, 80.0, true);
            for (auto& r : ring) r.init ((int) (sr * ringSec) + 64);
            envIn.set (sr, 0.0008, 0.060);
            envSlow.set (sr, 0.040, 0.600);
            prm.fill (0.0f);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            derive();
            reset();
        }

        void reset()
        {
            for (auto& r : ring) r.clear();
            lim.reset();
            for (auto& l : lp) l = LP();
            for (auto& s : side) s = Side();
            lowA.fill ({}); lowB.fill ({}); hiA.fill ({}); hiB.fill ({});
            lastLow = lastHigh = 0.0;
            tick = 0; u = 0.0; active = false; phaseT = 0.0; holdLeft = 0; hitPulse = 0.0; momentumReset();
            envIn.v = envSlow.v = 0.0; lvl = 0.0; speedSm = 0.0; prevX = prevY = 0.0; havePrev = false;
            gate.v = 0.0; gate.step = 0.0;
            for (auto* r : ramps()) { r->step = 0.0; }
            controlTick();
            for (auto* r : ramps()) r->v = r->t;
        }

        // where in the swing the hit falls, for Suction and Gap. The plugin leaves it at the end (1); Cabal's Whoosh puts it at the pass
        void setHit (double at) { hitAt = at; }

        void regenerate (unsigned int) {}
        // 5.1 and 7.1 (quad and 5.0 come as 5.1): the wet is one signal panned round the speakers to where the swing is (the Doppler, weight and edge stay);
        // stereo and headphones keep the two-ear rendering
        void setOutput (sk::OutMode m, double lfe)
        {
            if (m != outMode) { outMode = m; spatial.setMode (m); bus.n = spatial.channels(); curPan = sk::Pan(); }
            spatial.setLfe (lfe);
        }
        void command (int c) { if (c == cmdFire) startSwing(); }
        int getLatencySamples() const { return lim.latency(); }
        int maxLatencySamples() const { return lim.latency(); }

        void setTransport (double bpm, double ppq, bool playing)
        {
            const double nb = bpm > 20.0 ? bpm : 120.0;
            if (std::abs (nb - hostBpm) > 0.5) { hostBpm = nb; updatePathPeak(); }
            if (playing && ! wasPlaying) { phaseT = 0.0; momentumReset(); }
            if (playing && sync && trigger == tLoop)
            {
                const double beats = kDivBeats[divIx], cyc = beats * 60.0 / hostBpm;
                const double inCycle = std::fmod (ppq, beats) / beats;
                phaseT = inCycle * cyc;
            }
            wasPlaying = playing;
        }

        void setParams (const float* v)
        {
            if (std::memcmp (prm.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            derive();
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            const double m = 0.5 * (inL + inR);

            // the three bands of the input
            lastLow = lowB[0].process (lowA[0].process (m));
            const double rest = m - lastLow;
            lastHigh = hiB[0].process (hiA[0].process (rest));
            ring[0].push (lastLow); ring[1].push (rest - lastHigh); ring[2].push (lastHigh);

            // the hit detector (On Hit)
            const double e = envIn.process (m), slow = envSlow.process (m);
            if (holdLeft > 0) --holdLeft;
            if (trigger == tFire && ! active && holdLeft == 0 && e > 1.0e-4)
            {
                const double need = 1.0 + (3.2 - 2.8 * sensT);     // how far above its own recent level
                if (e > slow * need + 1.0e-3 * (1.0 - sensT)) startSwing();
            }

            if (--tick <= 0) { tick = kTick; controlTick(); }
            for (auto* r : ramps()) r->v += r->step;

            double ol = 0.0, orr = 0.0;
            for (int ear = 0; ear < 2; ++ear)
            {
                const double d = (ear == 0 ? dL : dR).v;
                const double lo = herm (ring[0], d), mi = herm (ring[1], d), hi = herm (ring[2], d);
                double h = hi * gHigh.v;
                if (whipAmt > 0.0005)
                {
                    double w = h;
                    for (int s = 0; s < 4; ++s) w = side[(size_t) (ear * 4 + s)].ap (w, apCoef.v);
                    h += whipAmt * (w - h);
                }
                double y = lo * gLow.v + mi * gMid.v + h;
                y = peak[(size_t) ear].process (y);
                y = lp[(size_t) ear].process (y);
                (ear == 0 ? ol : orr) = y * (ear == 0 ? gainL.v : gainR.v);
            }
            const double g = gate.v * duck.v * lvlGain.v;
            ol = softClip (ol * g); orr = softClip (orr * g);          // big settings stack up: past 1 the wet bends toward 2 and never beyond
            gate.v += gate.step;

            mixS += (mixT - mixS) * 0.0033; outS += (outGain - outS) * 0.0033;   // Mix and Output glide to a new setting (about 7 ms): a jump stepped the sound
            const double dryW = 1.0 - mixS;
            const double yl = (inL * dryW + ol * mixS) * outS, yr = (inR * dryW + orr * mixS) * outS;
            out[0] = std::isfinite (yl) ? yl : 0.0; out[1] = std::isfinite (yr) ? yr : 0.0;
            for (int k = 2; k < 8; ++k) out[k] = 0.0;      // the host's other channels: silent (stereo)
            if (outMode == sk::OutMode::surround51 || outMode == sk::OutMode::surround71)
            {
                const double wet = (ol + orr) * 0.70710678 * mixS * outS;
                sk::Pan tgt; spatial.place (tgt, std::atan2 (curX, curY), 0.0, 1.0, 0.0);   // 0 = front, + = right
                sk::approach (curPan, tgt, 0.002, bus.n);
                spatial.begin (bus);
                bus.add (wet, curPan);
                bus.dryL = inL * dryW * outS; bus.dryR = inR * dryW * outS;
                double o8[8]; spatial.render (bus, o8);
                for (int k = 0; k < 8; ++k) out[k] = std::isfinite (o8[k]) ? o8[k] : 0.0;
            }
            lim.process (out, outMode == sk::OutMode::surround51 ? 6 : (outMode == sk::OutMode::surround71 ? 8 : 2));   // the ceiling (1.10.1)
            lvl = std::max (lvl * 0.9995, std::abs (ol) + std::abs (orr));
            hitPulse *= 0.9996;
        }

        void fillView (View& v) const
        {
            v.u = (float) u; v.x = (float) curX; v.y = (float) curY;
            v.speed = (float) std::min (1.5, speedSm / 25.0);
            v.level = (float) std::min (1.0, lvl * 1.5);
            v.combo = combo; v.tire = (float) (prm[pFatigue] > 0.0f ? fatState : 0.0);
            v.hit = (float) hitPulse; v.active = active ? 1 : 0; v.seq = swings;
        }

        // for tests and the editor: the swing curves and path
        static double curve (int swing, double u)
        {
            u = sk::clampd (u, 0.0, 1.0);
            switch (swing)
            {
                case sCleaver: { const double s = std::pow (u, 1.5); return s * s * (3.0 - 2.0 * s) * 0.35 + s * 0.65; }
                case sRapier:  return (std::exp (4.0 * u) - 1.0) / (std::exp (4.0) - 1.0);
                case sPolearm: return 0.5 - 0.5 * std::cos (sk::twoPi * u);
                case sRiser:   return std::pow (u, 3.5);
                case sHammer:  return u < 0.55 ? 0.12 * (u / 0.55) : 0.12 + 0.88 * std::pow ((u - 0.55) / 0.45, 1.6);                     // a slow lift, a fast drop that stops dead
                case sWhip:    return u < 0.7 ? 0.25 * std::pow (u / 0.7, 1.5) : 0.25 + 0.75 * (1.0 - std::pow (1.0 - (u - 0.7) / 0.3, 3.0));   // a long wind-up, a flick
                case sThrust:  return 1.0 - std::pow (1.0 - u, 3.0);
                case sScythe:  return 0.5 - 0.5 * std::cos (sk::pi * u);
                default:       return u;
            }
        }
        static void bezier (const float* n, double t, double& x, double& y)
        {
            const double a = (1 - t) * (1 - t) * (1 - t), b = 3 * (1 - t) * (1 - t) * t, c = 3 * (1 - t) * t * t, d = t * t * t;
            x = a * n[0] + b * n[2] + c * n[4] + d * n[6];
            y = a * n[1] + b * n[3] + c * n[5] + d * n[7];
        }

    private:
        static constexpr int kTick = 16;

        struct Ramp
        {
            double v = 0.0, t = 0.0, step = 0.0;
            void to (double target) { t = target; step = (target - v) / (double) kTick; }
        };
        struct LP { double c = 0.0, s = 0.0; double process (double x) { s = c * s + (1.0 - c) * x; return s; } };
        struct Side
        {
            double z = 0.0;
            double ap (double x, double a) { const double y = -a * x + z; z = x + a * y; return y; }
        };
        struct Split { sk::Biquad b; double process (double x) { return b.process (x); } };

        static double softClip (double v) { const double a = std::abs (v); return a <= 1.0 ? v : (v < 0 ? -1.0 : 1.0) * (1.0 + std::tanh (a - 1.0)); }

        static double herm (const sk::Ring& r, double d)
        {
            const double rp = (double) (r.pos - 1) - d;
            const double fl = std::floor (rp);
            const int i = (int) fl; const double f = rp - fl;
            const double y0 = r.buf[(size_t) ((i - 1) & r.mask)], y1 = r.buf[(size_t) (i & r.mask)], y2 = r.buf[(size_t) ((i + 1) & r.mask)], y3 = r.buf[(size_t) ((i + 2) & r.mask)];
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }

        void derive()
        {
            const int newTrigger = (int) std::lround (prm[pTrigger]);
            if (newTrigger != trigger)
            {
                trigger = newTrigger;                       // a new mode starts from rest
                active = false; u = 0.0; phaseT = 0.0; havePrev = false;
                gate.v = 0.0; gate.step = 0.0;
            }
            swing = (int) std::lround (prm[pSwing]);
            sync = prm[pSync] > 0.5f; divIx = std::clamp ((int) std::lround (prm[pDiv]), 0, 5);
            sensT = prm[pSens] * 0.01;
            startOff = sk::clampd (prm[pPos] * 0.01, 0.0, 0.95);
            holdS = prm[pHold] * 0.001;
            mixT = prm[pMix] * 0.01; outGain = sk::dbToLin (prm[pOutput]);
            if (! mixPrimed) { mixS = mixT; outS = outGain; mixPrimed = true; }
            lim.setCeiling (sk::dbToLin (prm[pCeiling]));
            updatePathPeak();
            // crossovers: complementary (low = LR4 low-pass, high = LR4 high-pass of the rest), so the bands add back to the input
            for (int i = 0; i < 1; ++i)
            {
                lowA[0].b.lowpass (sr, 180.0, 0.7071); lowB[0].b.lowpass (sr, 180.0, 0.7071);
                hiA[0].b.highpass (sr, 2200.0, 0.7071); hiB[0].b.highpass (sr, 2200.0, 0.7071);
            }
        }

        // the nodes of the path now: the weapon's own, or the four you set (2.0.0)
        void pathNodes (int sw, float* n) const
        {
            const bool custom = prm[pPathMode] > 0.5f;
            for (int i = 0; i < 8; ++i) n[i] = custom ? prm[(size_t) (pN0x + i)] : kWeaponPath[std::clamp (sw, 0, (int) kNumSwings - 1)][i];
        }

        // the fastest speed along the path (a 128-step walk), for normalising the speed-driven effects
        void updatePathPeak()
        {
            const double T = std::max (0.05, baseSeconds()), dt = T / 128.0;
            const int sw = (int) std::lround (prm[pSwing]);
            float nodes[8]; pathNodes (sw, nodes);
            double px = 0, py = 0, peakV = 1.0;
            for (int i = 0; i <= 128; ++i)
            {
                const double uu = i / 128.0; double x, y;
                if (isOrbit (sw))
                {
                    const double rad = 0.7 + 0.25 * (std::hypot ((double) nodes[2], (double) nodes[3]) + std::hypot ((double) nodes[4], (double) nodes[5]));
                    const double ph = sw == sWhirl ? sk::twoPi * (0.5 + 2.5 * uu) : sk::twoPi * (0.15 + 3.0 * std::pow (uu, 1.6));
                    x = rad * std::sin (ph); y = rad * std::cos (ph);
                }
                else bezier (nodes, curve (sw, uu), x, y);
                if (i > 0) peakV = std::max (peakV, std::hypot (x - px, y - py) / dt);
                px = x; py = y;
            }
            pathPeak = std::min (60.0, peakV);
        }

        void momentumReset()
        {
            combo = 0; sinceSwing = 1.0e9; fatState = 0.0; mom = fat = 0.0; tScale = 1.0; mirror = false; altFlip = false; rng = 12345u;
        }

        // a swing begins: count it in the combo and the tiredness, and fix what it will be like (speed, weight, edge, side)
        void noteSwing()
        {
            const double win = std::max (0.5, (double) prm[pWindow]);
            combo = sinceSwing > win ? 0 : std::min (combo + 1, 12);
            sinceSwing = 0.0;
            fatState = std::min (1.0, fatState + 0.17);
            mom = prm[pMomentum] * 0.01 * std::min (1.0, combo / 5.0);
            fat = prm[pFatigue] * 0.01 * fatState;
            tScale = (1.0 - 0.35 * mom) * (1.0 + 0.4 * fat);
            const int alt = (int) std::lround (prm[pAlternate]);
            if (alt == 1) { altFlip = ! altFlip; mirror = altFlip; }
            else if (alt == 2) { rng = rng * 1664525u + 1013904223u; mirror = (rng >> 24) & 1u; }
            else mirror = false;
        }

        void startSwing()
        {
            noteSwing();
            u = 0.0; active = true; havePrev = false; ++swings; hitPulse = 1.0;
            holdLeft = (int) (holdS * sr);
            gate.step = (1.0 - gate.v) / (0.003 * sr);
            if (trigger == tLoop) phaseT = 0.0;
        }

        double swingSeconds() const { return baseSeconds() * tScale; }

        double baseSeconds() const
        {
            if (sync)
            {
                const double cyc = kDivBeats[divIx] * 60.0 / hostBpm;
                return trigger == tLoop ? std::max (0.05, cyc - prm[pRest] * 0.001) : cyc;
            }
            return prm[pTime] * 0.001;
        }

        void controlTick()
        {
            const double dt = (double) kTick / sr;
            sinceSwing += dt; fatState *= std::exp (-dt / 5.0);
            double T = swingSeconds();
            bool wasActive = active;
            if (trigger == tLoop)
            {
                phaseT += dt;
                const double period = T + (sync ? 0.0 : prm[pRest] * 0.001), cyc = sync ? kDivBeats[divIx] * 60.0 / hostBpm : period;
                const double per = std::max(0.05, cyc);
                if (phaseT >= per) { phaseT = std::fmod (phaseT, per); ++swings; hitPulse = 1.0; havePrev = false; noteSwing(); T = swingSeconds(); }
                active = phaseT < T;
                u = active ? phaseT / T : 1.0;
            }
            else
            {
                if (active) { u += dt / T; if (u >= 1.0) { u = 1.0; active = false; } }
            }
            (void) wasActive;
            // the gate (a short fade at the start, none at the end: the gap handles it)
            const double gateT = active ? 1.0 : 0.0;
            if (gateT < gate.v) { gate.v = std::max (0.0, gate.v - dt / 0.004); gate.step = 0.0; }
            else gate.step = std::min (1.0 - gate.v, dt / 0.003) / (double) kTick;

            // where the sound is
            double x, y;
            const double uu = startOff + (1.0 - startOff) * u;   // Start Offset: the swing covers the path from there to its end
            const double t = curve (swing, uu);
            if (isOrbit (swing))
            {
                float n[8]; pathNodes (swing, n);
                const double rad = 0.7 + 0.25 * (std::hypot ((double) n[2], (double) n[3]) + std::hypot ((double) n[4], (double) n[5]));
                const double ph = swing == sWhirl ? sk::twoPi * (0.5 + 2.5 * uu) : sk::twoPi * (0.15 + 3.0 * std::pow (uu, 1.6));
                x = rad * std::sin (ph); y = rad * std::cos (ph);
                flutter = swing == sWhirl ? 0.9 + 0.1 * std::cos (ph * 2.0) : 0.8 + 0.2 * std::cos (ph * 3.0);
            }
            else
            {
                float nodes[8]; pathNodes (swing, nodes);
                bezier (nodes, t, x, y);
                flutter = 1.0;
            }
            if (mirror) x = -x;
            curX = x; curY = y;
            const double d = std::max (0.25, std::hypot (x, y));
            const double theta = std::asin (sk::clampd (x / d, -1.0, 1.0));              // lateral angle, front/back folded
            double sp = 0.0;
            if (havePrev) sp = std::hypot (x - prevX, y - prevY) / dt;
            prevX = x; prevY = y; havePrev = true;
            speedSm += 0.35 * (sp - speedSm);
            // speed against the fastest this path gets (so a slow, small swing still reaches the full effect at its fastest point)
            const double sn = std::min (1.5, speedSm / pathPeak), sn1 = std::min (1.0, sn);

            // delays: Doppler (distance) + interaural time (Woodworth)
            const double dop = prm[pDoppler] * 0.01;
            const double base = 4.0 + dop * d / 343.0 * sr;
            const double itd = (0.0875 / 343.0) * (std::abs (theta) + std::sin (std::abs (theta))) * sr;
            const bool right = theta >= 0.0;
            dL.to (base + (right ? itd : 0.0)); dR.to (base + (right ? 0.0 : itd));
            const double s = std::abs (std::sin (theta));
            // head shadow on the far ear, level difference
            const double farHz = 16000.0 - 13800.0 * s;
            lp[0].c = sk::lpCoef (right ? farHz : 16000.0, sr); lp[1].c = sk::lpCoef (right ? 16000.0 : farHz, sr);
            const double ild = 1.0 - 0.35 * s;
            gainL.to (right ? ild : 1.0); gainR.to (right ? 1.0 : ild);

            // level: closeness, kinetic (speed), flail flutter
            const double prox = std::min (2.0, std::pow (0.8 / d, 0.9));
            const double kin = prm[pKinetic] * 0.01;
            double level = prox * ((1.0 - kin) + kin * std::pow (std::min (1.0, sn * 1.4), 0.7)) * flutter;

            // bands
            const double near = std::min (1.0, 0.8 / d), wgt = prm[pWeight] * 0.01, edg = prm[pEdge] * 0.01;
            // Weight: up to +16 dB of lows at the closest point. Edge: the highs fall to -14 dB at rest and rise to +12 dB at full speed.
            // Sweep: a bright band up to +18 dB climbing the spectrum with the speed.
            double lowG = (1.0 + wgt * 5.0 * std::pow (near, 1.5)) * (1.0 + 0.8 * mom);
            double highG = (1.0 + edg * ((0.2 + 3.8 * sn1 * sn1) - 1.0)) * (1.0 + 0.5 * mom) * (1.0 - 0.5 * fat);
            level *= 1.0 - 0.25 * fat;
            double sweepDb = prm[pSweep] * 0.01 * 18.0 * sn1;

            // suction and gap before the hit (the swing's end)
            const double left = (hitAt - u) * T, suck = prm[pSuck] * 0.001, gap = prm[pGap] * 0.001 * (1.0 + 0.5 * fat);
            double duckT = 1.0;
            if (suck > 0.0 && left < suck && left >= 0.0)
            {
                const double r = 1.0 - left / suck;
                level *= 0.55 + 0.9 * std::pow (r, 1.6);
                highG *= 1.0 + 0.8 * r; sweepDb += 6.0 * r;
            }
            if (gap > 0.0 && left < gap && left >= 0.0)
            {
                const double r = sk::clampd (1.0 - left / gap, 0.0, 1.0), k = std::min (1.0, r * 3.0);
                duckT = 1.0 - prm[pDepth] * 0.01 * (0.5 - 0.5 * std::cos (sk::pi * k));
            }
            lvlGain.to (std::min (3.0, level)); duck.to (duckT);
            gLow.to (std::max (0.0, lowG)); gMid.to (1.0); gHigh.to (std::max (0.0, highG));
            whipAmt = std::min (1.0, prm[pWhip] * 0.01 * (0.25 + 0.75 * sn1));
            apCoef.to (0.2 + 0.7 * sn1);
            for (auto& pk : peak)
            {
                if (sweepDb > 0.2) pk.peaking (sr, 400.0 + 6600.0 * std::pow (sn1, 1.2), 1.2, sweepDb); else pk.bypass();
            }
        }

        double sr = 48000.0, hitAt = 1.0;
        std::array<float, kNumParams> prm {};
        std::array<sk::Ring, 3> ring;
        std::array<Split, 1> lowA {}, lowB {}, hiA {}, hiB {};
        std::array<sk::Biquad, 2> peak;
        std::array<LP, 2> lp {};
        std::array<Side, 8> side {};
        sk::Env envIn, envSlow;
        Ramp dL, dR, gainL, gainR, gLow, gMid, gHigh, apCoef, lvlGain, duck, gate;
        // (a function: stored pointers would point into the engine this one was copied from)
        std::array<Ramp*, 10> ramps() { return { &dL, &dR, &gainL, &gainR, &gLow, &gMid, &gHigh, &apCoef, &lvlGain, &duck }; }
        double lastLow = 0, lastHigh = 0, whipAmt = 0, flutter = 1.0, pathPeak = 25.0;
        sk::Limiter lim;
        sk::Spatial spatial; sk::Bus bus; sk::Pan curPan; sk::OutMode outMode = sk::OutMode::stereo;
        double startOff = 0.0, u = 0.0, phaseT = 0.0, curX = 0, curY = 0, prevX = 0, prevY = 0, speedSm = 0, hostBpm = 120.0, sensT = 0.5, holdS = 0.25, mixT = 1.0, outGain = 1.0, mixS = 1.0, outS = 1.0; bool mixPrimed = false;
        double lvl = 0.0, hitPulse = 0.0;
        int tick = 0, holdLeft = 0, swing = 0, trigger = -1, divIx = 2, swings = 0, combo = 0;
        double sinceSwing = 1.0e9, fatState = 0.0, mom = 0.0, fat = 0.0, tScale = 1.0;
        bool mirror = false, altFlip = false;
        uint32_t rng = 12345u;
        bool active = false, sync = false, havePrev = false, wasPlaying = false;
    };
}
