#pragma once

// Haunt DSP: one sound placed inside an eerie, living space.
//
//   Source    - placed by distance and angle (level, air, rear darkening and
//               how much of it reaches the room)
//   Space     - Warband's FDN tail, sized and coloured per space, with early
//               reflections shaped by the room (tight crypt, sparse cathedral,
//               ragged cave, the flutter of a flooded tunnel, branching
//               catacombs, the bottomless abyss). Unrest makes the tail move.
//   Echoes    - four answers that come back from different walls, each
//               slightly re-pitched and re-coloured, feeding back into each
//               other so every answer drifts further from the original
//   Whispers  - a noise-vocoded (whispered) copy of the input, trailing
//               behind the listener at long delays
//   Presence  - a slow shadow of the room's own sound that moves around
//               the listener, closer and further, pitched down and breathing
//   Drips     - water dripping somewhere in the dark

#include "SkDsp.h"
#include "SkSpatial.h"
#include "HauntParams.h"
#include <array>

namespace hnt
{
    class Dsp
    {
    public:
        static constexpr int NE = 4, NW = 3, NV = 10, NER = 16, ND = 6;

        struct View
        {
            int space = 0;
            float srcX = 0, srcY = 4, sizeK = 1;
            float presX = 0, presY = 8, presLevel = 0, presProx = 0;
            std::array<float, NE> echoPan {}, echoTime {}, echoCents {}, echoLevel {};
            std::array<float, NW> whisperLevel {}, whisperPan {};
            std::array<float, ND> dripX {}, dripY {}, dripAge {};
            float tail = 0, unrest = 0;
        };

        struct Space { double size, rt, dampHz, preMs, erFirstMs, erSpanMs, erGain, flutterMs, flutterFb, drips, lowDb, diffusion, mod, irregular; };

        static const Space& space (int i)
        {
            static const Space s[6] =
            {
                { 0.55,  1.5, 3600.0,  6.0,  3.0,  35.0, 0.55,  0.0, 0.00, 0.3, 3.0, 0.65, 1.0, 0.3 },   // Crypt
                { 2.10,  5.5, 6000.0, 30.0, 18.0, 160.0, 0.40,  0.0, 0.00, 0.0, 1.0, 0.55, 1.2, 0.2 },   // Cathedral
                { 1.50,  3.4, 4200.0, 14.0,  8.0, 120.0, 0.50,  0.0, 0.00, 1.2, 4.0, 0.60, 1.5, 0.9 },   // Cave
                { 1.10,  2.8, 5200.0,  8.0,  5.0,  60.0, 0.45, 13.0, 0.55, 2.0, 0.0, 0.50, 2.0, 0.4 },   // Flooded Tunnel
                { 0.90,  2.3, 3000.0, 10.0, 12.0, 280.0, 0.50,  0.0, 0.00, 0.4, 2.0, 0.60, 1.2, 0.7 },   // Catacombs
                { 2.50, 11.0, 2400.0, 55.0, 40.0, 300.0, 0.20,  0.0, 0.00, 0.0, 6.0, 0.70, 2.5, 0.5 },   // Abyss
            };
            return s[std::max (0, std::min (5, i))];
        }

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            erRing.init ((int) (sr * 1.0));
            echoRing.init ((int) (sr * 5.6));
            whRing.init ((int) (sr * 7.6));
            presRing.init ((int) (sr * 0.3));
            flutter.init ((int) (sr * 0.05));
            reverb.prepare (sr, 5.0, 31337u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            for (auto& e : echoes) e.sh.setWindow (0.06 * sr);
            presSh.setWindow (0.07 * sr);
            presSh.setCents (-700.0);
            dripRng.seed (77u);
            presDrift.set (sr, 9.0);
            presSpin.set (sr, 13.0);
            unrestDrift.set (sr, 4.0);
            presBp1.bandpass (sr, 380.0, 0.6);
            subLp.c = sk::lpCoef (45.0, sr);
            // vocoder bands, log spaced 300 Hz .. 7 kHz
            for (int b = 0; b < NV; ++b)
            {
                const double f = 300.0 * std::pow (7000.0 / 300.0, b / (double) (NV - 1));
                anaBp[(size_t) b].bandpass (sr, f, 4.0);
                synBp[(size_t) b].bandpass (sr, f, 4.0);
                vEnv[(size_t) b].set (sr, 0.003, 0.03);
            }
            whHp.c = sk::lpCoef (300.0, sr);
            for (auto& w : whTaps) { w.lp.c = sk::lpCoef (5000.0, sr); w.drift.set (sr, 5.0); }
            reset();
        }

        void reset()
        {
            erRing.clear(); echoRing.clear(); whRing.clear(); presRing.clear(); flutter.clear();
            reverb.reset(); limiter.reset();
            for (auto& d : drips) d.on = false;
            for (auto& e : echoes) { e.lp.s = 0; e.hp.s = 0; e.level = 0; }
            ctl = 0; dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode())
            {
                spatial.setMode (m);
                dirty = true;
                for (auto& d : drips) d.on = false;
                for (auto& b : tailLow) b.reset();
                for (auto& b : tailHi) b.reset();
            }
        }

        void regenerate (unsigned int newSeed)
        {
            rng.seed (newSeed);
            sk::Rng r; r.seed (newSeed);
            for (auto& e : echoes) { e.lfoPh = r.uni(); e.lfo2Ph = r.uni(); }
            dirty = true;
        }

        void command (int) {}

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            const int newSpace = (int) std::floor (v[pSpace] + 0.5f);
            const bool spaceChanged = newSpace != spaceIdx || dirty;
            spaceIdx = newSpace;
            const auto& S = space (spaceIdx);
            sizeK    = v[pSize] / 100.0;
            decayK   = v[pDecay] / 100.0;
            dark     = v[pDarkness] / 100.0;
            unrest   = v[pUnrest] / 100.0;
            echoAmt  = v[pEchoes] / 100.0;
            echoT    = v[pEchoTime];
            drift    = v[pDrift] / 100.0;
            echoFb   = v[pEchoFb] / 100.0;
            whAmt    = v[pWhispers] / 100.0;
            whDelay  = v[pWhisperDelay];
            presAmt  = v[pPresence] / 100.0;
            presSpd  = v[pPresenceSpeed] / 100.0;
            approach = v[pApproach] / 100.0;
            dripK    = v[pDrips] / 100.0;
            srcDist  = v[pSrcDist];
            srcAng   = v[pSrcAngle] * sk::pi / 180.0;
            directK  = v[pDirect] / 100.0;
            roomK    = v[pRoom] / 100.0;
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            // the space
            const double damp = S.dampHz * (1.0 - 0.65 * dark);
            reverb.set (S.size * sizeK, S.rt * decayK * (0.7 + 0.3 * sizeK), damp, S.mod * (1.0 + 6.0 * unrest));
            reverb.setDiffusion (S.diffusion);
            {
                sk::Biquad lo, hi;
                lo.lowShelf (sr, 220.0, S.lowDb + 3.0 * dark);
                hi.highShelf (sr, 4500.0, -9.0 * dark);
                for (auto& b : tailLow) { b.b0 = lo.b0; b.b1 = lo.b1; b.b2 = lo.b2; b.a1 = lo.a1; b.a2 = lo.a2; }
                for (auto& b : tailHi)  { b.b0 = hi.b0; b.b1 = hi.b1; b.b2 = hi.b2; b.a1 = hi.a1; b.a2 = hi.a2; }
            }
            flutterLen = S.flutterMs > 0.0 ? std::max (8, (int) (S.flutterMs * 0.001 * sr * sizeK)) : 0;
            flutterFb = S.flutterFb;
            flutterLp.c = sk::lpCoef (3500.0, sr);
            if (spaceChanged) buildReflections (S);
            else scaleReflections (S);

            // the source
            const double rear = std::max (0.0, -std::cos (srcAng));
            srcGain = sk::distanceGain (srcDist, 3.0, 0.7) * (1.0 - 0.15 * rear);
            sk::panGains (std::sin (srcAng) * 0.9, srcGL, srcGR);
            spatial.place (srcPan, srcAng, 0.0, srcGL, srcGR);
            spatial.place (flutterPan, 0.0, 0.0, 0.5, -0.3);
            spatial.place (wh2Pan, sk::pi, 0.0, 0.8, -0.8);              // the whisper right behind you
            spatial.bed (subL, -1, 1.0, 0.0); spatial.bed (subR, 1, 0.0, 0.0);
            for (int i = 0; i < sk::MaxV; ++i) subPan.g[i] = subL.g[i] + subR.g[i];
            if (spatial.stereo()) { subPan.g[0] = 1.0; subPan.g[1] = 1.0; }
            srcLp.c = sk::lpCoef (std::max (1500.0, sk::airCutoff (srcDist * 6.0, 1.0) * (1.0 - 0.45 * rear)), sr);
            srcSend = 0.35 + 0.65 * std::min (srcDist / 15.0, 1.0);
            preSamp = std::max (1.0, S.preMs * sizeK * (1.0 - 0.5 * std::min (srcDist / 20.0, 1.0)) * 0.001 * sr);

            // echoes: from four walls at different times
            const double ratios[NE] = { 0.63, 1.0, 1.41, 1.97 };
            const double pans[NE] = { -0.8, 0.65, -0.3, 0.92 };
            const double cents[NE] = { -35.0, 22.0, -60.0, 45.0 };
            for (int k = 0; k < NE; ++k)
            {
                auto& e = echoes[(size_t) k];
                e.baseT = echoT * ratios[k] * sr;
                e.basePan = pans[k];
                e.baseCents = cents[k];
                e.lfoInc = (0.05 + 0.04 * k) / sr;
                e.lfo2Inc = (0.11 + 0.05 * k) / sr;
                e.hp.c = sk::lpCoef (160.0, sr);
            }
            whTapRatio = { 1.0, 1.37, 1.83 };
            presBp2.bandpass (sr, 700.0 * (1.0 - 0.4 * dark), 0.7);
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double x = 0.5 * (inL + inR);
            if (++ctl >= kCtl) { ctl = 0; control(); }
            const bool st = spatial.stereo();

            // ---- the placed source ----
            const double dsrc = srcLp.process (x) * srcGain;

            // ---- early reflections from the room shape ----
            const double toRoom = x * srcSend;
            erRing.push (toRoom);
            spatial.begin (erBus);
            double erL = 0.0, erR = 0.0;
            for (int k = 0; k < NER; ++k)
            {
                const double t = erRing.read (preSamp + erT[k]);
                erL += t * erGL[k];
                erR += t * erGR[k];
                if (! st) erBus.add (t, erP[k]);
            }
            double erMono = 0.5 * (erL + erR);
            if (flutterLen > 0)
            {
                // the tunnel's flutter: a short, damped feedback comb
                const double fbk = flutterLp.process (flutter.readInt (flutterLen - 1));
                flutter.push (erMono + fbk * flutterFb);
                erMono += fbk * 0.8;
                erL += fbk * 0.5; erR -= fbk * 0.3;
                if (! st) erBus.add (fbk, flutterPan);
            }
            if (st) { erBus.v[0] = erL; erBus.v[1] = erR; }

            // ---- answering echoes ----
            spatial.begin (echoBus);
            double ecSum = 0.0;
            for (auto& e : echoes)
            {
                double s = e.sh.process (echoRing, std::max (1.0, e.curT));
                s = e.lp.process (s);
                s -= e.hp.process (s);
                e.level = 0.9995 * e.level + 0.0005 * std::abs (s);
                echoBus.add (s, e.pz);
                ecSum += s;
            }
            echoRing.push (erRing.read (preSamp) + std::tanh (ecSum * echoFb * 0.5));
            echoBus.scale (echoAmt);

            // ---- whispers: noise vocoder ----
            double wh = 0.0;
            if (whAmt > 0.001)
            {
                for (int b = 0; b < NV; ++b)
                {
                    const double env = vEnv[(size_t) b].process (anaBp[(size_t) b].process (x));
                    wh += synBp[(size_t) b].process (whRng.bip()) * env;
                }
                wh *= 9.0;
                wh -= whHp.process (wh);
            }
            whRing.push (wh);
            spatial.begin (whBus);
            for (int k = 0; k < NW; ++k)
            {
                auto& w = whTaps[(size_t) k];
                const double s = w.lp.process (whRing.read (w.curD));
                w.level = 0.9995 * w.level + 0.0005 * std::abs (s);
                if (k == 2) whBus.add (s, wh2Pan);   // the one right behind you: wide and inside
                else whBus.add (s, w.pz);
            }
            whBus.scale (whAmt);

            // ---- drips ----
            spatial.begin (dripBus);
            double dripMono = 0.0;
            for (auto& d : drips)
            {
                if (! d.on) continue;
                d.ph += d.f / sr;
                d.f *= d.glide;
                d.amp *= d.dec;
                const double s = std::sin (sk::twoPi * d.ph) * d.amp;
                dripMono += s;
                dripBus.add (s, d.pz);
                if (d.amp < 1.0e-4) d.on = false;
            }

            // ---- the tail ----
            double tL = 0.0, tR = 0.0, lines[8];
            const double fdnIn = erMono * 0.55 + erRing.read (preSamp) * 0.35 + ecSum * echoAmt * 0.35 + wh * whAmt * 0.15 + dripMono * 0.7;
            reverb.processMulti (fdnIn, lines, tL, tR);
            spatial.begin (tailBus);
            spatial.reverb (tailBus, lines, tL, tR);
            const double breathe = 1.0 + unrest * 0.35 * (unrestNow - 0.5);
            for (int i = 0; i < tailBus.n; ++i)
                tailBus.v[i] = tailHi[(size_t) i].process (tailLow[(size_t) i].process (tailBus.v[i])) * (breathe * duck[i]);
            const double tailSum = tailBus.sum();
            tailLevel = 0.9995 * tailLevel + 0.0005 * std::abs (tailSum);

            // ---- the presence: a shadow of the room that moves around you ----
            spatial.begin (presBus);
            const double tailMono = st ? 0.5 * tailSum : 0.5 * (tL + tR) * breathe;   // same shadow source in every layout
            presRing.push (presBp2.process (presBp1.process (tailMono + ecSum * 0.3)));
            if (presAmt > 0.001)
            {
                double s = presSh.process (presRing, 1.0) * presGain;
                s = presLp.process (s);
                presPh += 0.18 / sr;
                if (presPh >= 1.0) presPh -= 1.0;
                const double br = sk::sin01 (presPh);
                s *= 0.45 + 0.55 * br * br;
                const double sub = subLp.process (brown.process (rng.bip())) * presAmt * presProx * presProx * 0.5;
                presBus.add (s, presPan);
                presBus.add (sub, subPan);
            }
            presLevel = 0.999 * presLevel + 0.001 * std::abs (presBus.sum());

            // ---- mix: the room, then the placed source ----
            spatial.begin (room);
            room.mix (erBus, 0.6);
            room.mix (tailBus);
            room.mix (echoBus);
            room.mix (whBus);
            room.mix (presBus);
            room.mix (dripBus, 0.6);
            room.scale (roomK);
            room.scale (1.4);
            if (st)
            {
                room.v[0] = dsrc * srcGL * directK + room.v[0];
                room.v[1] = dsrc * srcGR * directK + room.v[1];
            }
            else room.add (dsrc * directK, srcPan);

            spatial.render (room, out);
            limiter.process (out, spatial.outputs());
        }

        void fillView (View& vw) const
        {
            vw.space = spaceIdx;
            vw.sizeK = (float) sizeK;
            vw.srcX = (float) (srcDist * std::sin (srcAng));
            vw.srcY = (float) (srcDist * std::cos (srcAng));
            const double pr = presRadius();
            vw.presX = (float) (pr * std::sin (presAngle));
            vw.presY = (float) (pr * std::cos (presAngle));
            vw.presLevel = (float) std::min (1.0, presLevel * 20.0);
            vw.presProx = (float) presProx;
            for (int k = 0; k < NE; ++k)
            {
                const auto& e = echoes[(size_t) k];
                vw.echoPan[(size_t) k] = (float) e.pan;
                vw.echoTime[(size_t) k] = (float) (e.curT / sr);
                vw.echoCents[(size_t) k] = (float) e.cents;
                vw.echoLevel[(size_t) k] = (float) std::min (1.0, e.level * 25.0 * echoAmt);
            }
            for (int k = 0; k < NW; ++k)
            {
                vw.whisperLevel[(size_t) k] = (float) std::min (1.0, whTaps[(size_t) k].level * 40.0 * whAmt);
                vw.whisperPan[(size_t) k] = (float) whTaps[(size_t) k].pan;
            }
            for (int k = 0; k < ND; ++k)
            {
                const auto& d = drips[(size_t) k];
                vw.dripX[(size_t) k] = (float) d.x; vw.dripY[(size_t) k] = (float) d.y;
                vw.dripAge[(size_t) k] = (float) d.age;
            }
            vw.tail = (float) std::min (1.0, tailLevel * 12.0);
            vw.unrest = (float) unrest;
        }

    private:
        static constexpr int kCtl = 32;

        struct Echo
        {
            sk::Shifter sh;
            sk::Lp1 lp, hp;
            double baseT = 40000, curT = 40000, basePan = 0, pan = 0, baseCents = 0, cents = 0;
            double lfoPh = 0, lfoInc = 0, lfo2Ph = 0, lfo2Inc = 0, gL = 1, gR = 1, level = 0;
            sk::Pan pz;
        };
        struct Whisper { sk::Lp1 lp; sk::Drift drift; double curD = 48000, gL = 1, gR = 1, pan = 0, level = 0; sk::Pan pz; };
        struct Drip { bool on = false; double ph = 0, f = 1000, glide = 1, amp = 0, dec = 0.999, gL = 1, gR = 1, x = 0, y = 0, age = 99; sk::Pan pz; };

        void buildReflections (const Space& S)
        {
            sk::Rng r; r.seed (1000u + (uint32_t) spaceIdx * 97u);
            for (int k = 0; k < NER; ++k)
            {
                double u = (k + 0.5) / NER;
                if (spaceIdx == 4) u = (std::floor (u * 4.0) + 0.25 * r.uni()) / 4.0;   // catacombs: clusters down each passage
                u = std::pow (u, 1.0 + S.irregular * (r.uni() - 0.3));
                erBaseMs[k] = S.erFirstMs + S.erSpanMs * u * (1.0 + S.irregular * 0.3 * r.bip());
                const double side = (k & 1) ? 1.0 : -1.0;
                erPan[k] = side * (0.3 + 0.7 * r.uni());
                erJit[k] = r.uni();
            }
            scaleReflections (S);
        }

        void scaleReflections (const Space& S)
        {
            for (int k = 0; k < NER; ++k)
            {
                const double ms = erBaseMs[k] * sizeK;
                erT[k] = std::min (ms * 0.001 * sr, (double) erRing.size - preSamp - 8.0);
                const double g = S.erGain * std::exp (-erBaseMs[k] / (S.erSpanMs * 0.7 + 1.0)) * (0.7 + 0.3 * erJit[k]) * (1.0 - 0.3 * dark);
                double gl, gr;
                sk::panGains (erPan[k], gl, gr);
                erGL[k] = gl * g; erGR[k] = gr * g;
                const double front = std::asin (sk::clampd (erPan[k], -1.0, 1.0));
                const double az = (k % 4 < 2) ? front : (erPan[k] >= 0.0 ? sk::pi - front : -sk::pi - front);   // walls behind you too
                spatial.place (erP[k], az, 0.0, erGL[k], erGR[k]);
            }
        }

        double presRadius() const { return 2.0 + 16.0 * (1.0 - presProx); }

        void control()
        {
            const double dt = kCtl / sr;
            unrestNow = unrestDrift.process (rng, kCtl);

            // echoes drift: pitch, time, direction and tone wander
            for (auto& e : echoes)
            {
                e.lfoPh += e.lfoInc * kCtl;  if (e.lfoPh >= 1.0) e.lfoPh -= 1.0;
                e.lfo2Ph += e.lfo2Inc * kCtl; if (e.lfo2Ph >= 1.0) e.lfo2Ph -= 1.0;
                const double m1 = sk::sin01 (e.lfoPh), m2 = sk::sin01 (e.lfo2Ph);
                e.cents = drift * e.baseCents * (0.6 + 0.8 * (0.5 + 0.5 * m1)) + unrest * 8.0 * m2;
                e.sh.setCents (e.cents);
                const double target = e.baseT * (1.0 + drift * 0.06 * m2);
                e.curT += (target - e.curT) * 0.01;
                e.pan = sk::clampd (e.basePan + drift * 0.35 * m1, -1.0, 1.0);
                sk::panGains (e.pan, e.gL, e.gR);
                {
                    const int idx = (int) (&e - &echoes[0]);
                    const double f = std::asin (sk::clampd (e.pan, -1.0, 1.0));
                    const double az = idx < 2 ? f : (e.pan >= 0.0 ? sk::pi - f : -sk::pi - f);   // two answer from behind
                    spatial.place (e.pz, az, 0.0, e.gL, e.gR);
                }
                e.lp.c = sk::lpCoef ((2500.0 + 3500.0 * (0.5 + 0.5 * m2)) * (1.0 - 0.5 * dark), sr);
            }

            // whispers trail behind, wandering a little
            const double wPans[NW] = { -0.75, 0.75, 0.0 };
            for (int k = 0; k < NW; ++k)
            {
                auto& w = whTaps[(size_t) k];
                const double d = (whDelay * whTapRatio[(size_t) k] + 0.08 * (w.drift.process (rng, kCtl) - 0.5)) * sr;
                w.curD += (d - w.curD) * 0.01;
                w.pan = sk::clampd (wPans[k] + 0.2 * (w.drift.v - 0.5), -1.0, 1.0);
                sk::panGains (w.pan, w.gL, w.gR);
                spatial.place (w.pz, (w.pan >= 0.0 ? 1.0 : -1.0) * (sk::pi - 0.7 + 0.3 * std::abs (w.pan)), 0.0, w.gL, w.gR);   // trailing behind
            }

            // the presence wanders around you, sometimes closer
            const double spin = (presSpin.process (rng, kCtl) - 0.5) * 2.0;
            presAngle += dt * (0.02 + 0.6 * presSpd) * (spin >= 0.0 ? 0.4 + spin : -0.4 + spin);
            if (presAngle > sk::pi) presAngle -= sk::twoPi;
            if (presAngle < -sk::pi) presAngle += sk::twoPi;
            const double near = presDrift.process (rng, kCtl);
            presProx += (sk::clampd (near * (0.25 + 0.75 * approach), 0.0, 1.0) - presProx) * 0.002;
            const double rear = std::max (0.0, -std::cos (presAngle));
            presGain = presAmt * (0.15 + 0.85 * presProx * presProx) * 1.6;
            sk::panGains (std::sin (presAngle) * 0.95, presGL, presGR);
            spatial.place (presPan, presAngle, 0.0, presGL, presGR);
            presLp.c = sk::lpCoef ((1200.0 + 2800.0 * presProx) * (1.0 - 0.5 * rear), sr);
            const double side = std::sin (presAngle);
            const double dk = 0.3 * presAmt * presProx;
            if (spatial.stereo())
            {
                duck[0] = 1.0 - dk * std::max (0.0, side);
                duck[1] = 1.0 - dk * std::max (0.0, -side);
            }
            else   // the side away from the presence goes a little quieter
                for (int i = 0; i < spatial.channels(); ++i)
                    duck[i] = 1.0 - dk * std::max (0.0, -std::cos (spatial.azimuth (i) - presAngle));

            // drips
            for (auto& d : drips) if (d.age < 99.0) d.age += dt;
            const double rate = space (spaceIdx).drips * dripK * 1.4;
            if (rate > 0.0 && dripRng.chance (rate * dt))
                for (auto& d : drips)
                    if (! d.on)
                    {
                        d.on = true;
                        d.ph = 0.0;
                        d.f = 900.0 + 1700.0 * dripRng.uni();
                        d.glide = std::pow (1.6 + 0.6 * dripRng.uni(), 1.0 / (0.025 * sr));
                        d.amp = 0.2 + 0.45 * dripRng.uni();
                        d.dec = sk::timeCoef (0.025 + 0.035 * dripRng.uni(), sr);
                        const double a = dripRng.bip() * sk::pi, dist = (3.0 + 15.0 * dripRng.uni()) * sizeK;
                        d.x = dist * std::sin (a); d.y = dist * std::cos (a);
                        d.age = 0.0;
                        sk::panGains (std::sin (a), d.gL, d.gR);
                        spatial.place (d.pz, a, 0.0, d.gL, d.gR);
                        d.amp *= sk::distanceGain (dist, 4.0, 0.6);
                        break;
                    }
        }

        double sr = 48000.0;
        sk::Ring erRing, echoRing, whRing, presRing, flutter;
        sk::Fdn8 reverb;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus erBus, echoBus, whBus, dripBus, tailBus, presBus, room;
        sk::Pan srcPan, flutterPan, wh2Pan, presPan, subPan, subL, subR;
        sk::Pan erP[NER];
        std::array<sk::Biquad, sk::MaxV> tailLow, tailHi;
        double duck[sk::MaxV] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
        sk::Biquad presBp1, presBp2;
        std::array<sk::Biquad, NV> anaBp, synBp;
        std::array<sk::Env, NV> vEnv;
        sk::Lp1 srcLp, flutterLp, whHp, presLp, subLp;
        sk::Shifter presSh;
        sk::Brown brown;
        sk::Rng rng, whRng, dripRng;
        sk::Drift presDrift, presSpin, unrestDrift;
        std::array<Echo, NE> echoes {};
        std::array<Whisper, NW> whTaps {};
        std::array<Drip, ND> drips {};
        std::array<double, NW> whTapRatio { 1.0, 1.37, 1.83 };
        std::array<float, kNumParams> last {};
        double erBaseMs[NER] = {}, erT[NER] = {}, erGL[NER] = {}, erGR[NER] = {}, erPan[NER] = {}, erJit[NER] = {};
        bool dirty = true;
        int ctl = 0, spaceIdx = -1, flutterLen = 0;

        double sizeK = 1, decayK = 1, dark = 0.4, unrest = 0.35, echoAmt = 0.35, echoT = 0.9, drift = 0.45, echoFb = 0.4;
        double whAmt = 0.25, whDelay = 1.2, presAmt = 0.35, presSpd = 0.25, approach = 0.5, dripK = 1, srcDist = 4, srcAng = 0;
        double directK = 0.7, roomK = 0.7, flutterFb = 0, srcGain = 1, srcGL = 1, srcGR = 1, srcSend = 0.5, preSamp = 300;
        double presAngle = 2.0, presProx = 0.3, presGain = 0, presGL = 1, presGR = 1, presPh = 0, presLevel = 0;
        double unrestNow = 0.5, tailLevel = 0;
    };
}
