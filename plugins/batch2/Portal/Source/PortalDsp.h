#pragma once

// Portal DSP: a 3D panner for our world, with a gate to somewhere else.
//
//   Our world - the sound is a point around you: direction, height, distance
//               (level and air), time of flight (true doppler when it moves)
//               and a little of the room, more as it gets farther away. In
//               stereo it pans (and darkens behind you); in binaural it's
//               rendered to the ears; in 5.1 / 7.1 it's panned to the speakers.
//   The gate   - stands at a direction and distance. CROSSING (0 - 100 %) is
//               how far across you are: 0 is our world, 100 is deep in the
//               other realm with the sound pulled in to the gate (it spirals
//               in). Realms:
//                 Void      - dark, sunk a fourth down, swallowed by a vast tail
//                 Drowned   - muffled, wobbling, under water
//                 Ethereal  - an octave of shimmer and a bright, endless tail
//                 Burning   - your sound in the heat haze, saturated warm and
//                             flickering like a flame
//                 Mirror    - played backwards in shards, metallic, and its
//                             side of the room is flipped
//   Modes     - what moves Crossing. Hold: it stays where you set it
//               (automatable). Loop: it swings from there to 100 % and back,
//               free or synced to the tempo. Teleport: pulled into the gate,
//               held on the other side, thrown back out (button, or on every
//               input hit). Orbit spins the sound around you in any mode.
//               Transition: CROSS starts a one-shot automation of Crossing
//               (a length in seconds or bars, a curve, a direction: to the other
//               world, back, or there and back). It crosses the input (Portal
//               is a real-time effect). Afterwards Crossing rests at the end value.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "PortalParams.h"
#include <array>

namespace prt
{
    class Dsp
    {
    public:
        struct View
        {
            float x = 0, y = 4, warp = 0, level = 0, az = 0, dist = 4, cross = 0;
            int realm = 0, tpState = 0, teleports = 0;
            float tpT = 0;
            // the transition
            bool trActive = false;
            int trLeg = 0, transitions = 0;
            float trU = 0, trLen = 4, bpm = 120;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate; glPrimed = false;
            flight.init ((int) (0.2 * sr) + 64);
            sideRing.init ((int) (0.2 * sr) + 64);
            realmRing.init ((int) (0.3 * sr));
            wobRing.init ((int) (0.02 * sr));
            strRing.init ((int) (0.1 * sr));
            invHp.highpass (sr, 1800.0, 0.7071);
            dreamLp.c = sk::lpCoef (3500.0, sr);
            combRing.init ((int) (0.01 * sr));
            voidSh.setWindow (0.06 * sr);  voidSh.setCents (-500.0);
            etherSh.setWindow (0.08 * sr); etherSh.setCents (1200.0);
            roomVerb.prepare (sr, 1.6, 1111u);
            realmVerb.prepare (sr, 2.8, 2222u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            obj.prepare (sr);
            fastEnv.set (sr, 0.0008, 0.03);
            slowEnv.set (sr, 0.03, 0.35);
            lvlEnv.set (sr, 0.01, 0.2);
            hazeDrift.set (sr, 0.15);
            voidLp1.lowpass (sr, 380.0, 0.7); voidLp2.lowpass (sr, 380.0, 0.7);
            drownLp.lowpass (sr, 650.0, 0.9);
            drownBp.bandpass (sr, 320.0, 2.0);
            etherHp.highpass (sr, 450.0, 0.7);
            burnBp.bandpass (sr, 1100.0, 0.6);
            flickDrift.set (sr, 0.09);
            combLp.c = sk::lpCoef (5000.0, sr);
            mBp1Lp.c = sk::lpCoef (3000.0, sr); mRng1.seed (101u); mRng2.seed (202u);
            roomVerb.set (1.1, 1.0, 6500.0, 0.4);
            wormRing.init ((int) (0.3 * sr)); tunRing.init ((int) (0.1 * sr));
            wormSh.setWindow (0.07 * sr); wormSh.setCents (0.0);
            reset();
        }

        void reset()
        {
            flight.clear(); sideRing.clear(); realmRing.clear(); wobRing.clear(); strRing.clear(); combRing.clear();
            roomVerb.reset(); realmVerb.reset(); limiter.reset(); obj.reset();
            for (auto* f : { &voidLp1, &voidLp2, &drownLp, &drownBp, &etherHp, &burnBp, &shelfF }) f->reset();
            wormRing.clear(); tunRing.clear(); riseU = 0; hitT = arrT = -1.0; tunNow = tunT = 0.0; mBp1.reset(); mBp2.reset(); mGen1.reset(); mGen2.reset();
            tpState = 0; tpT = 0; holdoff = 0; ctl = 0; first = true;
            trActive = false; trHasRun = false; trT = 0; trLegPrev = -1; pendingStart = false;
            tailN = quietN = 0; lvl = 0;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            reqMode = m;
            applyMode();
        }

        void regenerate (unsigned int newSeed) { rng.seed (newSeed); }

        void setTransport (double newBpm, double ppq, bool playing)
        {
            bpm = newBpm > 1.0 ? newBpm : 120.0;
            if (playing && ! hostPlaying && startHost && mode == 4) pendingStart = true;   // the host started: cross
            hostPlaying = playing;
            if (playing) ppqNow = ppq;
        }

        // CROSS: in Transition mode it plays the transition, in the others the teleport (the button works in every mode)
        void command (int c)
        {
            if (c == cmdCross) { if (mode == 4) startTransition(); else teleport(); }
        }

        // true once the transition and the realm's tail have all finished.
        bool finished() const
        {
            return transitions > 0 && ! trActive && hitT < 0.0 && arrT < 0.0
                && (quietN > (int) (0.25 * sr) || tailN > (int) (8.0 * sr));
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            mode     = std::max (0, std::min (4, (int) std::lround (v[pMode])));
            if (mode != 4) { trActive = false; trHasRun = false; }
            crossing = v[pCrossing] / 100.0;
            dirR     = v[pDir] * sk::pi / 180.0;
            distM    = v[pDist];
            height   = v[pHeight] * sk::pi / 180.0;
            const int newRealm = std::max (0, std::min (7, (int) std::lround (v[pRealm])));
            gateR    = v[pGateDir] * sk::pi / 180.0;
            gateM    = v[pGateDist];
            warpAmt  = v[pWarp] / 100.0;
            strange  = v[pStrange] * 0.01;
            orbit    = std::round (v[pOrbit]);
            loopS    = v[pRate];
            sync     = std::max (0, std::min (5, (int) std::lround (v[pSync])));
            holdS    = v[pHold];
            pullS    = v[pPull]; riseAmt = v[pRise] / 100.0; wormAmt = v[pWorm] / 100.0;
            exitR    = v[pExitDir] * sk::pi / 180.0; exitM = v[pExitDist];
            tLenP    = v[pTLen]; tUnit = v[pTUnit] > 0.5f ? 1 : 0; tBars = std::round (v[pTBars]);
            tCurve   = std::max (0, std::min (4, (int) std::lround (v[pTCurve])));
            tDir     = std::max (0, std::min (2, (int) std::lround (v[pTDir])));
            startHost = v[pStartHost] > 0.5f;
            doppler  = v[pDoppler] > 0.5f;
            room     = v[pRoom] / 100.0;
            width    = v[pWidth] / 100.0;
            outGain  = sk::dbToLin (v[pOutput]);
            if (! glPrimed) { outS = outGain; glPrimed = true; }
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            if (newRealm != realm || dirty)
            {
                realm = newRealm;
                switch (realm)
                {
                    case 0:  realmVerb.set (2.6, 9.0, 1300.0, 0.8); break;   // void
                    case 1:  realmVerb.set (1.8, 3.2, 900.0, 1.5);  break;   // drowned
                    case 2:  realmVerb.set (2.4, 7.0, 10000.0, 1.0); break;  // ethereal
                    case 3:  realmVerb.set (1.2, 1.6, 4500.0, 0.6); break;   // burning
                    case 4:  realmVerb.set (1.0, 2.2, 7000.0, 0.3); break;   // mirror
                    case 5:  realmVerb.set (0.7, 1.4, 8500.0, 0.2); break;   // shattered: a short glassy room
                    case 6:  realmVerb.set (2.0, 5.5, 2400.0, 1.2); break;   // inverted
                    default: realmVerb.set (2.8, 11.0, 3200.0, 0.9); break;  // dreaming: very long, soft
                }
            }
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double mid0 = 0.5 * (inL + inR), side0 = 0.5 * (inL - inR);
            if (hostPlaying) ppqNow += bpm / 60.0 / sr;

            if (pendingStart) { pendingStart = false; if (mode == 4) startTransition(); }

            // what goes through the gate: the input (Portal is a real-time effect)
            const double mid = mid0, side = side0;

            const double f = fastEnv.process (mid0), s = slowEnv.process (mid0);
            if (holdoff > 0) --holdoff;
            if (mode == 3 && tpState == 0 && holdoff == 0 && f > 0.02 && f > s * 2.2) { teleport(); holdoff = (int) (0.2 * sr); }

            if (--ctl <= 0) { ctl = kCtl; control(); }

            // ---- the other realm ----
            wNow += (wTgt - wNow) * 0.0015;
            double x = mid;
            if (wNow > 0.001) x = mid * std::sqrt (1.0 - wNow) + realmSample (mid) * std::sqrt (wNow) * warpGain();
            else realmIdle (mid);
            // ---- the wormhole tunnel: pitched down, smeared and sent round a short tube while it crosses ----
            tunNow += (tunT - tunNow) * 0.0008;
            if (tunNow > 0.002)
            {
                wormRing.push (x);
                const double sh = wormSh.process (wormRing, 0.0);
                const double c = tunRing.read (0.0237 * sr) * 0.55;
                const double wv = x * (1.0 - 0.55 * tunNow) + (sh * 0.65 + c) * tunNow;
                tunRing.push (wv);
                x = wv;
            }
            else { wormRing.push (x); tunRing.push (x); }

            // ---- time of flight (and doppler) ----
            flight.push (x);
            sideRing.push (side * width);
            delayNow += (delayTgt - delayNow) * (doppler ? 0.0006 : 1.0);
            const double y = airL.process (flight.read (delayNow));
            const double sd = sideRing.read (delayNow);
            airL.c += (airTgt - airL.c) * 0.002;

            spatial.begin (bus);
            gNow += (gTgt - gNow) * 0.002;
            const double pointG = gNow * (1.0 - spreadNow * 0.5);
            if (spatial.binaural())
            {
                obj.process (y, pointG, bus.earL, bus.earR);
            }
            else
            {
                sk::approach (panNow, panTgt, 0.004, bus.n);
                const double yy = spatial.stereo() ? shelfF.process (y) : y;
                bus.add (yy * pointG, panNow);
            }
            // spread (inside the realm it's all around you) and the stereo width
            const double bedS = y * gNow * spreadNow * 0.6;
            bus.add (bedS + sd * gNow, bedL);
            bus.add (bedS - sd * gNow, bedR);

            // ---- the crossing, from your sound only: as it is pulled in the input is swept through a rising resonance (and as it
            // comes out, a falling one) into the realm. Nothing is made up: silent in, silent out. The old synthesised rise, hit and
            // arrival are the opt-in Generated Layer (0 = off).
            double madeM = 0.0;
            if (riseU > 0.0 || arrT >= 0.0)
            {
                const double g = riseU > 0.0 ? riseU * riseU : std::min (1.0, arrT / 0.04) * std::exp (-arrT / 0.32);
                const double mL = mBp1.process (y) * 1.6 * g, mR = mBp2.process (y) * 1.6 * g;
                bus.add (mL * 0.5, bedL);
                bus.add (mR * 0.5, bedR);
                madeM = 0.5 * (mL + mR) * 0.5;
            }
            if (riseAmt > 0.001 && (riseU > 0.0 || hitT >= 0.0 || arrT >= 0.0))   // Generated Layer (opt-in)
            {
                double mL = 0.0, mR = 0.0;
                if (riseU > 0.0)   // a swelling band of noise and a climbing tone
                {
                    const double g = riseU * riseU;
                    risePh += (70.0 * std::pow (10.0, riseU * riseTone)) / sr; if (risePh >= 1.0) risePh -= 1.0;
                    const double tone = sk::sin01 (risePh) * 0.5 + sk::sin01 (2.0 * risePh) * 0.15;
                    mL += mGen1.process (mRng1.bip()) * 2.4 * g + tone * g * 0.7;
                    mR += mGen2.process (mRng2.bip()) * 2.4 * g + tone * g * 0.7;
                }
                if (hitT >= 0.0)   // a boom that falls, and a crack
                {
                    const double hf = 38.0 + 72.0 * std::exp (-hitT / 0.12);
                    hitPh += hf / sr; if (hitPh >= 1.0) hitPh -= 1.0;
                    const double boom = sk::sin01 (hitPh) * std::exp (-hitT / 0.45) * std::min (1.0, hitT / 0.002);
                    const double crack = std::exp (-hitT / 0.05);
                    mL += boom * 1.1 + (mRng1.bip() - mBp1Lp.process (mRng1.bip())) * crack * 0.9;
                    mR += boom * 1.1 + (mRng2.bip() - mBp1Lp.process (mRng2.bip())) * crack * 0.9;
                    hitT += 1.0 / sr; if (hitT > 1.6) hitT = -1.0;
                }
                if (arrT >= 0.0)   // a whoosh that falls through the spectrum, and a soft thump
                {
                    const double g = std::min (1.0, arrT / 0.04) * std::exp (-arrT / 0.32);
                    arrPh += (60.0 * std::exp (-arrT / 0.2)) / sr; if (arrPh >= 1.0) arrPh -= 1.0;
                    mL += mGen1.process (mRng1.bip()) * 2.0 * g + sk::sin01 (arrPh) * std::exp (-arrT / 0.18) * 0.7;
                    mR += mGen2.process (mRng2.bip()) * 2.0 * g + sk::sin01 (arrPh) * std::exp (-arrT / 0.18) * 0.7;
                }
                const double lv = riseAmt * 0.35;
                bus.add (mL * lv, bedL);
                bus.add (mR * lv, bedR);
                madeM += 0.5 * (mL + mR) * lv;
            }
            if (arrT >= 0.0) { arrT += 1.0 / sr; if (arrT > 1.4) arrT = -1.0; }


            // the rooms: ours, and the realm's tail
            double o[8], rl, rr;
            roomVerb.processMulti (y * roomSend, o, rl, rr);
            spatial.reverb (bus, o, rl, rr);
            double o2[8], ql, qr;
            realmVerb.processMulti (x * wNow * warpAmt * realmSend() + madeM * 0.5, o2, ql, qr);
            spatial.reverb (bus, o2, ql, qr);

            outS += (outGain - outS) * 0.0033;   // Output glides (about 7 ms): a jump clicked
            bus.scaleAll (outS);
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            lvl = lvlEnv.process (out[0] + out[1]);
            if (trActive) tailN = 0; else ++tailN;
            if (lvl < 3.0e-4) ++quietN; else quietN = 0;
        }

        void fillView (View& vw) const
        {
            vw.x = (float) sx; vw.y = (float) sy;
            vw.warp = (float) wNow;
            vw.cross = (float) crossNow;
            vw.level = (float) std::min (1.0, lvl * 4.0);
            vw.az = (float) azNow; vw.dist = (float) distNow;
            vw.realm = realm;
            vw.tpState = tpState; vw.tpT = (float) tpT;
            vw.teleports = teleports;
            vw.trActive = trActive; vw.trLen = (float) (trActive ? trLen : transitionSeconds (tLenP, tUnit, tBars, bpm));
            vw.trU = trActive ? (float) std::min (1.0, trT / std::max (0.05, trLen)) : (trHasRun ? 1.0f : 0.0f);
            vw.trLeg = trLegPrev; vw.transitions = transitions; vw.bpm = (float) bpm;
        }

    private:
        static constexpr int kCtl = 32;

        double warpGain() const { static const double g[8] = { 1.1, 1.3, 0.9, 0.8, 1.0, 0.95, 1.0, 1.0 }; return g[realm]; }
        double realmSend() const { static const double g[8] = { 1.0, 0.5, 0.9, 0.3, 0.5, 0.4, 0.8, 1.1 }; return g[realm]; }

        void realmIdle (double x) { realmRing.push (x); }

        inline double realmSample (double x)
        {
            const double r = realmBase (x);
            if (strange < 1.0e-3) return r;
            return strangeStage (r);
        }

        // 1.11 Strange: whatever the realm is doing, it is torn further. A drifting, tearing delay (a tape that is slipping), then a ring modulator
        // whose pitch wanders 60 to 560 Hz, so the sound turns inharmonic and bell-like. Blended with the amount; 0 skips it.
        inline double strangeStage (double s)
        {
            strRing.push (s);
            strPh1 += 0.17 / sr; if (strPh1 >= 1.0) strPh1 -= 1.0;
            strPh2 += 0.31 / sr; if (strPh2 >= 1.0) strPh2 -= 1.0;
            strPh3 += 0.23 / sr; if (strPh3 >= 1.0) strPh3 -= 1.0;
            const double d = 2.0 + (0.012 + 0.03 * strange) * sr * (0.5 + 0.5 * std::sin (sk::twoPi * strPh1) * std::sin (sk::twoPi * strPh2 * 1.37 + 1.0));
            const double sh = strRing.read (d);
            const double f = 60.0 + 500.0 * (0.5 + 0.5 * std::sin (sk::twoPi * strPh3));
            rmPh += f / sr; if (rmPh >= 1.0) rmPh -= 1.0;
            const double rm = sh * std::sin (sk::twoPi * rmPh);
            const double k = strange;
            return s * (1.0 - 0.6 * k) + k * (0.9 * rm + 0.5 * sh);
        }

        inline double realmBase (double x)
        {
            realmRing.push (x);
            switch (realm)
            {
                case 0:   // void: down a fourth, dark
                {
                    const double d = voidSh.process (realmRing, 0.0);
                    return voidLp2.process (voidLp1.process (d * 0.8 + x * 0.2)) * 1.4;
                }
                case 1:   // drowned: muffled, wobbling, a water-body resonance
                {
                    wobPh += 0.9 / sr; if (wobPh >= 1.0) wobPh -= 1.0;
                    wobRing.push (x);
                    const double w = wobRing.read (0.004 * sr * (1.0 + 0.8 * sk::sin01 (wobPh)) + 2.0);
                    const double m = drownLp.process (w);
                    return m + drownBp.process (m) * 0.8;
                }
                case 2:   // ethereal: an octave of shimmer over the airy dry
                {
                    const double up = etherSh.process (realmRing, 0.0);
                    return etherHp.process (x) * 0.6 + up * 0.7;
                }
                case 3:   // burning: your sound shimmering in the heat, saturated warm, flickering
                {
                    const double flick = 0.55 + 0.45 * flickNow;             // a flame's slow flicker
                    hazePh += (5.5 + 2.0 * hazeNow) / sr; if (hazePh >= 1.0) hazePh -= 1.0;
                    wobRing.push (x);
                    const double h = wobRing.read (0.0012 * sr * (1.0 + 0.6 * sk::sin01 (hazePh)) + 2.0);
                    const double b = burnBp.process (h);
                    const double sat = std::tanh ((b + 0.15 * b * b) * 4.0) * 0.45 + std::tanh (h * 1.6) * 0.45;
                    return sat * (0.7 + 0.3 * flick) * 1.3;
                }
                case 5:   // shattered: grains of the sound, thrown at random pitches and places, then crushed
                {
                    double acc = 0.0;
                    for (auto& g : grains)
                    {
                        if (! g.on)
                        {
                            if (--g.wait > 0) continue;
                            static const double ratios[8] = { 0.5, 0.75, 1.0, 1.5, 2.0, 1.335, 0.667, 2.67 };
                            g.r = ratios[rng.below (8)];
                            g.len = (0.03 + 0.07 * rng.uni()) * sr;
                            g.d0 = 8.0 + g.len * std::max (0.0, g.r - 1.0) + rng.uni() * 0.1 * sr;
                            g.pos = 0.0; g.on = true;
                            g.pan = rng.bip();
                        }
                        const double u = g.pos / g.len;
                        acc += realmRing.read (g.d0 + (1.0 - g.r) * g.pos) * sk::hann01 (u);
                        g.pos += 1.0;
                        if (g.pos >= g.len) { g.on = false; g.wait = 1 + (int) (rng.uni() * 0.06 * sr); }
                    }
                    shPh += 1.0; if (shPh >= 5.0) { shPh -= 5.0; shHold = std::round (acc * 24.0) / 24.0; }   // about 9.6 kHz, 5 bits
                    return shHold * 0.9 + x * 0.1;
                }
                case 6:   // inverted: the spectrum turned upside down, the lows cut and the highs ringing, with a long inharmonic echo
                {
                    invPh += 83.0 / sr; if (invPh >= 1.0) invPh -= 1.0;
                    const double hp = invHp.process (x);
                    const double rmv = hp * std::sin (sk::twoPi * invPh) * 3.0;
                    const double fb = combRing.read (0.0071 * sr);
                    const double y = rmv * 1.3 + combLp.process (fb) * 0.7;
                    combRing.push (y);
                    return y * 1.1;
                }
                case 7:   // dreaming: slow warbling tape-stop drift, a half-speed shadow and a soft echo
                {
                    dreamPh += 0.21 / sr; if (dreamPh >= 1.0) dreamPh -= 1.0;
                    dreamPh2 += 0.037 / sr; if (dreamPh2 >= 1.0) dreamPh2 -= 1.0;
                    const double dl = 0.012 * sr * (1.0 + std::sin (sk::twoPi * dreamPh)) + 0.05 * sr * (0.5 + 0.5 * std::sin (sk::twoPi * dreamPh2)) + 2.0;
                    const double w = realmRing.read (dl);
                    const double echo = realmRing.read (0.27 * sr);
                    const double dn = dreamLp.process (w * 0.8 + echo * 0.5);
                    return dn * 0.95;
                }
                default:  // mirror: backwards in shards, through a metal comb
                {
                    const double G = 0.12 * sr;
                    mirPh += 1.0 / G; if (mirPh >= 1.0) mirPh -= 1.0;
                    double p2 = mirPh + 0.5; if (p2 >= 1.0) p2 -= 1.0;
                    // reading backwards: the delay grows twice as fast as time
                    const double a = realmRing.read (2.0 * mirPh * G + 8.0) * sk::hann01 (mirPh);
                    const double b = realmRing.read (2.0 * p2 * G + 8.0) * sk::hann01 (p2);
                    const double r = a + b;
                    const double fb = combRing.read (0.0031 * sr);
                    const double y = r + combLp.process (fb) * 0.55;
                    combRing.push (y);
                    return y * 0.75 + x * 0.15;
                }
            }
        }

        void applyMode()
        {
            const sk::OutMode m = reqMode;
            if (m != spatial.mode()) { spatial.setMode (m); obj.reset(); dirty = true; }
        }

        void startTransition()
        {
            trLen = std::max (0.2, transitionSeconds (tLenP, tUnit, tBars, bpm));
            trHold = transitionHoldFrac (holdS, trLen);
            trDirRun = tDir; trCurveRun = tCurve; trHome = crossing;
            trT = 0.0; trActive = true; trLegPrev = -1; ++transitions;
            hitT = arrT = -1.0;
        }

        // Crossing through the transition; called from control() every kCtl samples.
        double transitionStep (double dt)
        {
            double s;
            if (trActive)
            {
                trT += dt;
                const double u = std::min (1.0, trT / trLen);
                const TrPoint pt = transitionShape (trDirRun, trCurveRun, u, trHold);
                s = pt.s;
                if (pt.leg != trLegPrev)
                {
                    if (pt.leg == 2) { arrT = 0.0; arrPh = 0.0; }                       // coming back: the arrival
                    if (trLegPrev == 0 && pt.leg == 1 && riseAmt > 0.001) { hitT = 0.0; hitPh = 0.0; }     // reached the far side: the hit
                    trLegPrev = pt.leg;
                }
                riseU = pt.leg == 0 ? s : 0.0;
                tunT = wormAmt * 4.0 * s * (1.0 - s);
                if (trT >= trLen)   // it ends: Crossing rests at the end value
                {
                    trActive = false; trHasRun = true;
                    trRest = trDirRun == 0 ? 1.0 : 0.0;
                    if (trDirRun == 0 && riseAmt > 0.001) { hitT = 0.0; hitPh = 0.0; }
                    riseU = 0.0; tunT = 0.0;
                    s = trRest;
                }
            }
            else
            {
                s = trHasRun ? trRest : (tDir == 1 ? 1.0 : 0.0);
                riseU = 0.0; tunT = 0.0;
            }
            return trHome + (1.0 - trHome) * s;
        }

        void teleport()
        {
            if (tpState != 0) return;
            tpState = 1; tpT = 0.0; ++teleports;
        }

        void control()
        {
            const double dt = kCtl / sr;
            hazeNow = hazeDrift.process (rng, kCtl);

            // ---- where the source is, and how far across ----
            if (sync > 0 && hostPlaying)
            {
                static const double bars[6] = { 0, 1, 2, 4, 8, 16 };
                pathU = sk::frac (ppqNow / (bars[sync] * 4.0));
            }
            else pathU = sk::frac (pathU + dt / std::max (0.1, loopS));

            const double hAng = dirR + sk::twoPi * orbit * pathU;
            double hx = distM * std::sin (hAng), hy = distM * std::cos (hAng);                // home, spun by Orbit
            if (tpState >= 3 && wormAmt > 0.01)   // the wormhole: it comes out at the Exit, then drifts home
            {
                const double exx = hx + (exitM * std::sin (exitR) - hx) * wormAmt, eyy = hy + (exitM * std::cos (exitR) - hy) * wormAmt;
                const double e4 = tpState == 3 ? 0.0 : (tpT >= 2.0 ? 1.0 : (tpT / 2.0) * (tpT / 2.0) * (3.0 - 2.0 * (tpT / 2.0)));
                hx = exx + (hx - exx) * e4; hy = eyy + (hy - eyy) * e4;
            }
            const double gx = gateM * std::sin (gateR), gy = gateM * std::cos (gateR);        // the gate
            double cPos = crossing, cRealm = crossing, spread = -1.0;
            bool spiral = true;
            if (mode == 1)   // Loop: from the resting Crossing to the full 100 % and back
            {
                const double s = 0.5 - 0.5 * std::cos (sk::twoPi * pathU);
                cPos = cRealm = crossing + (1.0 - crossing) * s;
            }
            else if (tpState == 0 && mode == 4)   // Transition: Crossing follows the one-shot
            {
                if (! trActive) trHome = crossing;
                cPos = cRealm = transitionStep (dt);
            }
            else if (tpState != 0)
            {
                tpT += dt;
                const double outT = std::max (0.35, 0.5 * pullS);
                riseU = 0.0; tunT = 0.0;
                if (tpState == 1)   // pulled in, spiralling: the rise
                {
                    const double u = std::min (1.0, tpT / std::max (0.2, pullS)), e = u * u * u;
                    cPos = cRealm = crossing + (1.0 - crossing) * e;
                    riseU = u; tunT = wormAmt * std::pow (u, 1.5);
                    if (u >= 1.0) { tpState = 2; tpT = 0.0; if (riseAmt > 0.001) { hitT = 0.0; hitPh = 0.0; } riseU = 0.0; }
                }
                else if (tpState == 2)   // on the other side: the tunnel
                {
                    cPos = cRealm = 1.0; spread = 1.0;
                    tunT = wormAmt;
                    if (tpT >= holdS) { tpState = 3; tpT = 0.0; arrT = 0.0; arrPh = 0.0; }
                }
                else if (tpState == 3)   // thrown back out: the arrival
                {
                    const double u = std::min (1.0, tpT / outT), e = 1.0 - (1.0 - u) * (1.0 - u) * (1.0 - u);
                    cPos = crossing + (1.0 - crossing) * (1.0 - e);
                    cRealm = crossing + (1.0 - crossing) * std::max (0.0, 1.0 - tpT / 0.2);
                    spread = std::max (0.0, 1.0 - tpT / 0.2);
                    tunT = wormAmt * (1.0 - u);
                    spiral = false;
                    if (u >= 1.0) { if (wormAmt > 0.01) { tpState = 4; } else tpState = 0; tpT = 0.0; }
                }
                else                     // settling: it came out at the Exit and drifts home
                {
                    cPos = cRealm = crossing; spiral = false;
                    if (tpT >= 2.0) { tpState = 0; tpT = 0.0; }
                }
            }
            else { riseU = 0.0; tunT = 0.0; }
            // the rise's colour follows the realm; the arrival's whoosh falls through the spectrum
            {
                static const double bright[8] = { 0.5, 0.4, 1.4, 0.9, 1.0, 1.3, 0.7, 0.45 };
                const double rb = bright[realm];
                const double fc = (tpState == 1 || (mode == 4 && riseU > 0.0)) ? 250.0 * std::pow (24.0, riseU) * rb : (arrT >= 0.0 ? 5000.0 * std::exp (-arrT / 0.25) * rb + 250.0 : 1500.0);
                mBp1.bandpass (sr, sk::clampd (fc, 80.0, 14000.0), 1.1); mBp2.bandpass (sr, sk::clampd (fc * 1.07, 80.0, 14000.0), 1.1);
                mGen1.bandpass (sr, sk::clampd (fc, 80.0, 14000.0), 1.1); mGen2.bandpass (sr, sk::clampd (fc * 1.07, 80.0, 14000.0), 1.1);
                riseTone = 0.6 + 0.8 * rb;
                wormSh.setCents (-900.0 * tunT);
            }
            if (spread < 0.0) spread = 0.4 * cRealm;

            // the sound sits between home and the gate: the deeper, the closer to the gate (spiralling in)
            double ox = hx - gx, oy = hy - gy;
            if (spiral)
            {
                const double ang = 4.0 * cPos * cPos * cPos, ca = std::cos (ang), sa = std::sin (ang);
                const double rx = ox * ca - oy * sa, ry = ox * sa + oy * ca;
                ox = rx; oy = ry;
            }
            const double tx = gx + (1.0 - cPos) * ox, ty = gy + (1.0 - cPos) * oy;
            if (first) { sx = tx; sy = ty; first = false; }
            const double k = (tpState == 0) ? 1.0 - std::exp (-dt / 0.04) : 1.0;   // (dragging glides, the teleport is already smooth)
            sx += (tx - sx) * k; sy += (ty - sy) * k;

            // ---- how far into the other realm ----
            wTgt = cRealm * warpAmt;
            crossNow = cRealm;
            spreadNow += (spread * warpAmt - spreadNow) * 0.2;
            if (realm == 3) flickNow = flickDrift.process (rng, kCtl) * 0.7 + 0.3 * rng.uni();

            // ---- render it from where it is ----
            const double dist = std::max (0.4, std::hypot (sx, sy));
            double az = std::atan2 (sx, sy);
            if (realm == 4) az *= 1.0 - 2.0 * wNow;   // the mirror flips its side of the room
            const double el = height + (spread > 0.5 ? 0.3 : 0.0);
            azNow = az; distNow = dist;
            delayTgt = doppler ? dist / 343.0 * sr : 0.0;
            gTgt = std::min (1.6, sk::distanceGain (dist, 3.0, 1.0) * 2.2);
            const double cut = sk::airCutoff (dist, 1.4);
            airTgt = sk::lpCoef (cut, sr);
            roomSend = room * (0.15 + 0.85 * std::min (1.0, dist / 15.0)) * (1.0 - 0.7 * wNow) * 0.5;
            if (spatial.binaural()) obj.set (az, el, dist);
            else
            {
                double gl, gr;
                sk::panGains (std::sin (az), gl, gr);
                spatial.place (panTgt, az, el, gl, gr);
                const double behind = std::max (0.0, -std::cos (az));
                if (std::abs (behind - lastBehind) > 0.02) { shelfF.highShelf (sr, 3000.0, -6.0 * behind); lastBehind = behind; }
            }
            spatial.bed (bedL, -1, 0.7071, 0.0);
            spatial.bed (bedR, 1, 0.0, 0.7071);
        }

        //======================================================================
        double sr = 48000.0;
        sk::Rng rng;
        std::array<float, kNumParams> last {};
        bool dirty = true, first = true, doppler = true, hostPlaying = false;
        int mode = 0, realm = 0, sync = 0, ctl = 0, holdoff = 0, tpState = 0, teleports = 0;
        double crossing = 0, dirR = -0.785, distM = 5.7, gateR = 0.7, gateM = 7.8, orbit = 0, height = 0, warpAmt = 0.8;
        double loopS = 8, holdS = 1.2, room = 0.25, width = 0.3, outGain = 1, outS = 1; bool glPrimed = false;
        double bpm = 120, ppqNow = 0, pathU = 0, tpT = 0;
        // the crossing's own sound, and the wormhole
        double pullS = 1.2, riseAmt = 0.6, wormAmt = 0.5, exitR = 1.2, exitM = 5.0;
        double riseU = 0, riseTone = 1.0, risePh = 0, hitT = -1, hitPh = 0, arrT = -1, arrPh = 0, tunT = 0, tunNow = 0;
        sk::Rng mRng1, mRng2;
        sk::Biquad mBp1, mBp2, mGen1, mGen2;
        sk::Lp1 mBp1Lp;
        sk::Shifter wormSh;
        sk::Ring wormRing, tunRing;

        // the transition, and your sound
        int tUnit = 0, tCurve = 3, tDir = 0, trLegPrev = -1, trDirRun = 0, trCurveRun = 3;
        int transitions = 0, tailN = 0, quietN = 0;
        bool trActive = false, trHasRun = false, startHost = false, pendingStart = false;
        double tLenP = 4, tBars = 4, trT = 0, trLen = 4, trHold = 0, trHome = 0, trRest = 0;
        sk::OutMode reqMode = sk::OutMode::stereo;

        double crossNow = 0, sx = -4, sy = 4, wTgt = 0, wNow = 0, spreadNow = 0, azNow = 0, distNow = 4;
        double delayTgt = 0, delayNow = 0, gTgt = 1, gNow = 1, airTgt = 0.1, roomSend = 0, lvl = 0, lastBehind = -1;

        sk::Ring flight, sideRing, realmRing, wobRing, combRing;
        sk::Lp1 airL, combLp;
        sk::Env fastEnv, slowEnv, lvlEnv;
        sk::Drift hazeDrift;
        sk::Shifter voidSh, etherSh;
        // 1.11: the new realms and Strange
        struct Grain { bool on = false; double r = 1.0, len = 1.0, d0 = 0.0, pos = 0.0, pan = 0.0; int wait = 1; };
        std::array<Grain, 4> grains;
        sk::Ring strRing;
        sk::Biquad invHp;
        sk::Lp1 dreamLp;
        double strange = 0.0, strPh1 = 0, strPh2 = 0, strPh3 = 0, rmPh = 0, shPh = 0, shHold = 0, invPh = 0, dreamPh = 0, dreamPh2 = 0;
        sk::Biquad voidLp1, voidLp2, drownLp, drownBp, etherHp, burnBp, shelfF;
        double wobPh = 0, hazePh = 0, hazeNow = 0, mirPh = 0;
        // the flame's flicker
        sk::Drift flickDrift;
        double flickNow = 0.5;

        sk::Pan panNow, panTgt, bedL, bedR;
        sk::BinObj obj;
        sk::Fdn8 roomVerb, realmVerb;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Limiter limiter;
    };
}
