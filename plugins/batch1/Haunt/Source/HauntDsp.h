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
//   Whispers  - a soft, smeared, noise-vocoded (whispered) copy of the input,
//               trailing behind the listener and fading in and out
//   Presence  - a dark, pitched-down shadow of what you play that follows you
//               around: it lives on your input (loudness and pitch), circles
//               the listener, and comes closer and faster when you are loud
//   Reverse   - backwards ghosts of your phrases (and the room's answer to
//               them) swelling up out of the dark and cutting off
//   Wail      - a high, wavering "oooo" an octave above your sound, drifting
//               somewhere above the room
//   Drips     - water dripping somewhere in the dark: a tick and a short plink

#include "SkDsp.h"
#include "SkSpatial.h"
#include "HauntParams.h"
#include "../../Weathercaller/Source/WeathercallerDsp.h"   // the weather bed is Weathercaller's engine
#include <array>

namespace hnt
{
    class Dsp
    {
    public:
        static constexpr int NE = 4, NW = 3, NV = 10, NER = 16, ND = 6, NR = 3;

        struct View
        {
            int space = 0;
            float srcX = 0, srcY = 4, sizeK = 1;
            float presX = 0, presY = 8, presLevel = 0, presProx = 0;
            std::array<float, NE> echoPan {}, echoTime {}, echoCents {}, echoLevel {};
            std::array<float, NW> whisperLevel {}, whisperPan {};
            std::array<float, ND> dripX {}, dripY {}, dripAge {};
            std::array<float, NR> revX {}, revY {}, revLevel {};
            float wailX = 0, wailY = 10, wailLevel = 0;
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
            weather.prepare (sr);
            erRing.init ((int) (sr * 1.0));
            echoRing.init ((int) (sr * 5.6));
            whRing.init ((int) (sr * 7.6));
            presRing.init ((int) (sr * 0.6));
            revRing.init ((int) (sr * 6.0));
            wailRing.init ((int) (sr * 0.6));
            presItd.init ((int) (sr * 0.004));
            for (auto* o : allObjs()) o->prepare (sr);
            for (int k = 0; k < 3; ++k) presDiff[(size_t) k].init ((int) (sr * (0.0131 + 0.0077 * k)));
            wailSh.setWindow (0.045 * sr);
            wailF1.bandpass (sr, 360.0, 3.0);
            wailF2.bandpass (sr, 780.0, 4.0);
            wailLp.c = sk::lpCoef (1500.0, sr);
            wailBr.bandpass (sr, 900.0, 1.2);
            wailDrift.set (sr, 3.0); wailMove.set (sr, 11.0);
            revLp.c = sk::lpCoef (3200.0, sr);
            revHp.c = sk::lpCoef (180.0, sr);
            inEnv.set (sr, 0.01, 0.35);
            presHp.c = sk::lpCoef (110.0, sr);
            flutter.init ((int) (sr * 0.05));
            reverb.prepare (sr, 5.0, 31337u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            for (auto& e : echoes) e.sh.setWindow (0.06 * sr);
            presSh.setWindow (0.07 * sr);
            presSh.setCents (-1200.0);
            dripRng.seed (77u);
            presDrift.set (sr, 9.0);
            presSpin.set (sr, 13.0);
            unrestDrift.set (sr, 4.0);
            presBp1.bandpass (sr, 380.0, 0.6);
            subLp.c = sk::lpCoef (45.0, sr);
            // vocoder bands, log spaced 300 Hz .. 7 kHz
            for (int b = 0; b < NV; ++b)
            {
                const double f = 260.0 * std::pow (5200.0 / 260.0, b / (double) (NV - 1));
                anaBp[(size_t) b].bandpass (sr, f, 4.0);
                synBp[(size_t) b].bandpass (sr, f, 3.0);
                // tilt: soft highs, no hard "sss"
                vGain[(size_t) b] = f > 2200.0 ? std::pow (2200.0 / f, 1.3) : 1.0;
                vEnv[(size_t) b].set (sr, 0.012, 0.22);   // slow and smeared: breathed, not spat
            }
            whHp.c = sk::lpCoef (300.0, sr);
            for (auto& w : whTaps) { w.lp.c = sk::lpCoef (3200.0, sr); w.drift.set (sr, 5.0); w.swell.set (sr, 2.5); }
            whAir.set (sr, 0.6);
            reset();
        }

        void reset()
        {
            erRing.clear(); echoRing.clear(); whRing.clear(); presRing.clear(); flutter.clear();
            revRing.clear(); wailRing.clear(); presItd.clear();
            for (auto* o : allObjs()) o->reset();
            for (auto& a : presDiff) a.clear();
            reverb.reset(); limiter.reset(); weather.reset();
            for (auto& d : drips) d.on = false;
            for (auto& r : revs) r.on = false;
            inEnv.v = 0.0; refPeak = 0.0; excite = 0.0; revCool = 0.0; wasLoud = false;
            for (auto& e : echoes) { e.lp.s = 0; e.hp.s = 0; e.level = 0; }
            ctl = 0; dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            weather.setOutput (m, lfe);
            spatial.setLfe (lfe);
            if (m != spatial.mode())
            {
                spatial.setMode (m);
                dirty = true;
                for (auto& d : drips) d.on = false;
                for (auto& r : revs) r.on = false;
                for (auto& b : tailLow) b.reset();
                for (auto& b : tailHi) b.reset();
            }
        }

        void regenerate (unsigned int newSeed)
        {
            rng.seed (newSeed);
            sk::Rng r; r.seed (newSeed);
            for (auto& e : echoes) { e.lfoPh = r.uni(); e.lfo2Ph = r.uni(); }
            weather.regenerate (newSeed * 7u + 3u);
            dirty = true;
        }

        void command (int c) { if (c == cmdStrike) weather.command (wth::cmdStrike); }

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
            decayS   = v[pDecay] / 1000.0;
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
            revAmt   = v[pReverse] / 100.0;
            wailAmt  = v[pWail] / 100.0;
            presCents = v[pPresPitch] * 100.0;
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            // the weather bed: Weathercaller's engine on its default settings, with Wind, Rain and Thunder
            weatherAmt = v[pWeather] / 100.0;
            {
                float w[wth::kNumParams];
                for (int i = 0; i < wth::kNumParams; ++i) w[i] = wth::kParams[i].def;
                w[wth::pSource] = 0.0f; w[wth::pDry] = 0.0f; w[wth::pLevel] = -3.0f;
                w[wth::pWind] = v[pWeatherWind]; w[wth::pRain] = v[pWeatherRain]; w[wth::pThunder] = v[pWeatherThunder];
                static const int kShelterFor[6] = { 5, 5, 4, 3, 4, 4 };   // stone hall, stone hall, deep cave, cave mouth, deep cave, deep cave
                w[wth::pShelter] = (float) kShelterFor[std::max (0, std::min (5, (int) std::floor (v[pSpace] + 0.5f)))];
                weather.setParams (w);
            }

            // the space
            const double damp = S.dampHz * (1.0 - 0.65 * dark);
            reverb.set (S.size * sizeK, decayS, damp, S.mod * (1.0 + 6.0 * unrest));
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
            // closer is louder, always: the direct sound falls fast with distance
            // and the room send falls slowly, so the total only ever goes down
            srcGain = 1.4 / (1.0 + srcDist / 2.0) * (1.0 - 0.15 * rear);
            sk::panGains (std::sin (srcAng) * 0.9, srcGL, srcGR);
            spatial.place (srcPan, srcAng, 0.0, srcGL, srcGR);
            spatial.place (flutterPan, 0.0, 0.0, 0.5, -0.3);
            spatial.place (wh2Pan, sk::pi, 0.0, 0.8, -0.8);              // the whisper right behind you
            spatial.bed (subL, -1, 1.0, 0.0); spatial.bed (subR, 1, 0.0, 0.0);
            for (int i = 0; i < sk::MaxV; ++i) subPan.g[i] = subL.g[i] + subR.g[i];
            if (spatial.stereo()) { subPan.g[0] = 1.0; subPan.g[1] = 1.0; }
            srcLp.c = sk::lpCoef (std::max (1500.0, sk::airCutoff (srcDist * 6.0, 1.0) * (1.0 - 0.45 * rear)), sr);
            srcSend = 0.55 * std::pow (1.0 + srcDist / 8.0, -0.7);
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
            wailLp.c = sk::lpCoef (1500.0 * (1.0 - 0.35 * dark), sr);
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double x = 0.5 * (inL + inR);
            const bool bin = spatial.binaural();
            inEnv.process (x);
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
                // breathy noise: its own slow flutter, like air through teeth
                const double air = 0.55 + 0.9 * whAirNow;
                whExc += (whRng.bip() - whExc) * 0.3;   // low-passed noise (about 2.5 kHz corner)
                const double exc = whExc * 2.2;
                for (int b = 0; b < NV; ++b)
                {
                    const double env = vEnv[(size_t) b].process (anaBp[(size_t) b].process (x));
                    wh += synBp[(size_t) b].process (exc) * env * vGain[(size_t) b];
                }
                wh *= 5.0 * air;   // (1.3: about half as loud, and the noise is darker, so it whispers instead of hissing)
                wh -= whHp.process (wh);
            }
            whRing.push (wh);
            spatial.begin (whBus);
            for (int k = 0; k < NW; ++k)
            {
                auto& w = whTaps[(size_t) k];
                const double s = w.lp.process (whRing.read (w.curD)) * w.g;   // each fades in and out on its own
                w.level = 0.9995 * w.level + 0.0005 * std::abs (s);
                if (bin) objWh[(size_t) k].process (s, k == 2 ? 0.8 : 1.0, whBus.earL, whBus.earR);   // close behind your head
                else if (k == 2) whBus.add (s, wh2Pan);   // the one right behind you: wide and inside
                else whBus.add (s, w.pz);
            }
            whBus.scaleAll (whAmt * 0.6);

            // ---- drips ----
            spatial.begin (dripBus);
            double dripMono = 0.0;
            for (auto& d : drips)
            {
                if (! d.on) continue;
                // the drop hitting: a tiny tick ...
                double s = 0.0;
                if (d.tick > 0.0) { s += (dripRng.bip() - d.tickLp.process (dripRng.bip())) * d.tick; d.tick *= d.tickDec; if (d.tick < 1.0e-4) d.tick = 0.0; }
                // ... then the bubble: a short plink, rising only a little
                if (d.wait > 0) --d.wait;
                else
                {
                    d.ph += d.f / sr;
                    if (d.ph >= 1.0) d.ph -= 1.0;
                    d.f += (d.fEnd - d.f) * d.glide;
                    d.amp *= d.dec;
                    d.att += (1.0 - d.att) * 0.25;
                    s += sk::sin01 (d.ph) * d.amp * d.att;
                }
                s = d.lp.process (s);
                dripMono += s;
                dripBus.add (s, d.pz);
                if (d.amp < 1.0e-4 && d.tick == 0.0) d.on = false;
            }

            // ---- the tail ----
            double tL = 0.0, tR = 0.0, lines[8];
            // ---- the wail: an octave above you, wavering, through an "oooo" ----
            wailRing.push (x);
            double wail = 0.0;
            if (wailAmt > 0.001)
            {
                double w = wailSh.process (wailRing, 0.22 * sr);
                w = wailF1.process (w) * 1.6 + wailF2.process (w);
                w = wailLp.process (w) * 2.2;
                w += wailBr.process (whRng.bip()) * std::abs (w) * 0.9;   // breath in it
                wail = w * wailAmt;
            }

            // ---- reverse ghosts: your phrases (and the room's answer) backwards ----
            revRing.push (x * 0.7 + tailMonoPrev * 0.9);
            spatial.begin (revBus);
            double revMono = 0.0;
            for (auto& r : revs)
            {
                if (! r.on) continue;
                if (r.wait > 0) { --r.wait; continue; }
                r.d += 2.0;
                const double u = r.t / r.len;
                r.t += 1.0;
                if (u >= 1.0 || r.d >= (double) revRing.size - 4.0) { r.on = false; continue; }
                double env = std::pow (u / 0.9, 2.6);                  // swells up ...
                if (u > 0.9) env = std::max (0.0, 1.0 - (u - 0.9) / 0.1); // ... and is gone
                double sv = revRing.read (r.d) * env * r.amp;
                sv = revLp.process (sv);
                sv -= revHp.process (sv);
                r.level = 0.999 * r.level + 0.001 * std::abs (sv);
                if (bin) objRev[(size_t) (&r - &revs[0])].process (sv, 1.0, revBus.earL, revBus.earR);
                else revBus.add (sv, r.pz);
                revMono += sv;
            }
            revBus.scaleAll (revAmt * 3.2);

            const double fdnIn = erMono * 0.55 + erRing.read (preSamp) * 0.35 + ecSum * echoAmt * 0.35 + wh * whAmt * 0.3 + dripMono * 0.3
                               + wail * 0.45 + revMono * revAmt * 0.25;
            reverb.processMulti (fdnIn, lines, tL, tR);
            spatial.begin (tailBus);
            spatial.reverb (tailBus, lines, tL, tR);
            const double breathe = 1.0 + unrest * 0.35 * (unrestNow - 0.5);
            for (int i = 0; i < tailBus.n; ++i)
                tailBus.v[i] = tailHi[(size_t) i].process (tailLow[(size_t) i].process (tailBus.v[i])) * (breathe * duck[i]);
            const double tailSum = tailBus.sum();
            tailLevel = 0.9995 * tailLevel + 0.0005 * std::abs (tailSum);
            tailMonoPrev = 0.5 * (tL + tR);

            // the wail, placed above and around
            spatial.begin (wailBus);
            if (bin) objWail.process (wail * 0.4, 1.0, wailBus.earL, wailBus.earR);
            else wailBus.add (wail * 0.4, wailPan);
            wailLevel = 0.999 * wailLevel + 0.001 * std::abs (wail);

            // ---- the presence: a shadow of the room that moves around you ----
            spatial.begin (presBus);
            // it lives on what you play: your sound, a moment late, pitched
            // down (so it follows your pitch), darkened and smeared
            presRing.push (x + ecSum * 0.15);
            if (presAmt > 0.001)
            {
                double s = presSh.process (presRing, 0.16 * sr);
                s -= presHp.process (s);
                for (int k = 0; k < 3; ++k) s = presDiff[(size_t) k].process (s, 0.55);
                s = presLp.process (s) * presGain * 0.9;
                presPh += 0.18 / sr;
                if (presPh >= 1.0) presPh -= 1.0;
                const double br = sk::sin01 (presPh);
                s *= 0.55 + 0.45 * br * br;
                // a low rumble under it, only while you are making sound
                const double sub = subLp.process (brown.process (rng.bip())) * presAmt * presProx * presProx * 0.12 * std::min (1.0, excite);
                if (st)
                {
                    // stereo: level and a little time difference between the ears
                    presItd.push (s);
                    const double itd = presItdNow * 0.00065 * sr;
                    presBus.v[0] += presItd.read (std::max (0.0, itd)) * presGL;
                    presBus.v[1] += presItd.read (std::max (0.0, -itd)) * presGR;
                }
                else if (bin) objPres.process (s, 1.0, presBus.earL, presBus.earR);
                else presBus.add (s, presPan);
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
            room.mix (wailBus);
            room.mix (revBus);
            room.scaleAll (roomK * 1.4);
            if (st)
            {
                room.v[0] = dsrc * srcGL * directK + room.v[0];
                room.v[1] = dsrc * srcGR * directK + room.v[1];
            }
            else if (bin) objSrc.process (dsrc * directK, 1.0, room.earL, room.earR);
            else room.add (dsrc * directK, srcPan);

            spatial.render (room, out);
            if (weatherAmt > 0.001)
            {
                double wo[8] = {};
                weather.process (0.0, 0.0, wo);
                for (int c = 0; c < spatial.outputs(); ++c) out[c] += wo[c] * weatherAmt;
            }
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
            for (int k = 0; k < NR; ++k)
            {
                const auto& r = revs[(size_t) k];
                vw.revX[(size_t) k] = (float) r.x; vw.revY[(size_t) k] = (float) r.y;
                vw.revLevel[(size_t) k] = r.on && r.wait <= 0 ? (float) std::min (1.0, r.level * 30.0 * revAmt) : 0.0f;
            }
            vw.wailX = (float) (wailR * std::sin (wailAngle));
            vw.wailY = (float) (wailR * std::cos (wailAngle));
            vw.wailLevel = (float) std::min (1.0, wailLevel * 25.0);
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
        struct Whisper { sk::Lp1 lp; sk::Drift drift, swell; double curD = 48000, gL = 1, gR = 1, pan = 0, level = 0, g = 1; sk::Pan pz; };
        struct Drip
        {
            bool on = false; int wait = 0;
            double ph = 0, f = 1000, fEnd = 1000, glide = 0, amp = 0, dec = 0.999, att = 0, tick = 0, tickDec = 0.9;
            double gL = 1, gR = 1, x = 0, y = 0, age = 99;
            sk::Lp1 lp, tickLp; sk::Pan pz;
        };
        struct Rev { bool on = false; int wait = 0; double d = 0, t = 0, len = 1, amp = 1, level = 0, x = 0, y = 0; sk::Pan pz; };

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
            whAirNow = whAir.process (whRng, kCtl);
            const double wPans[NW] = { -0.75, 0.75, 0.0 };
            for (int k = 0; k < NW; ++k)
            {
                auto& w = whTaps[(size_t) k];
                const double d = (whDelay * whTapRatio[(size_t) k] + 0.08 * (w.drift.process (rng, kCtl) - 0.5)) * sr;
                w.curD += (d - w.curD) * 0.01;
                const double sw = w.swell.process (rng, kCtl);
                w.g = 0.25 + 1.1 * sw * sw;
                w.pan = sk::clampd (wPans[k] + 0.2 * (w.drift.v - 0.5), -1.0, 1.0);
                sk::panGains (w.pan, w.gL, w.gR);
                spatial.place (w.pz, (w.pan >= 0.0 ? 1.0 : -1.0) * (sk::pi - 0.7 + 0.3 * std::abs (w.pan)), 0.0, w.gL, w.gR);   // trailing behind
            }

            // following the input: loudness against the recent peak
            refPeak = std::max (inEnv.v, refPeak * std::exp (-dt / 3.0));
            const double eNow = refPeak > 1.0e-4 ? inEnv.v / refPeak : 0.0;
            excite += (eNow - excite) * (eNow > excite ? 0.2 : 0.02);

            // the presence wanders around you; your sound draws it in and makes it restless
            const double spin = (presSpin.process (rng, kCtl) - 0.5) * 2.0;
            presAngle += dt * (0.02 + 0.6 * presSpd) * (1.0 + 1.5 * excite) * (spin >= 0.0 ? 0.4 + spin : -0.4 + spin);
            if (presAngle > sk::pi) presAngle -= sk::twoPi;
            if (presAngle < -sk::pi) presAngle += sk::twoPi;
            const double near = presDrift.process (rng, kCtl);
            presProx += (sk::clampd ((near * 0.7 + 0.6 * excite) * (0.25 + 0.75 * approach), 0.0, 1.0) - presProx) * 0.003;
            const double rear = std::max (0.0, -std::cos (presAngle));
            presGain = presAmt * (0.25 + 0.75 * presProx * presProx) * 1.6;
            presItdNow = std::sin (presAngle);
            sk::panGains (presItdNow, presGL, presGR);
            presSh.setCents (presCents + 25.0 * (unrestNow - 0.5) * (0.3 + unrest));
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
                        const bool pool = spaceIdx == 3 && dripRng.chance (0.6);           // into water: deeper "plop"
                        d.f = (pool ? 420.0 + 500.0 * dripRng.uni() : 900.0 + 1300.0 * dripRng.uni());
                        d.fEnd = d.f * (1.08 + 0.18 * dripRng.uni());
                        d.glide = 1.0 - std::exp (-1.0 / (0.006 * sr));
                        d.amp = (0.16 + 0.32 * dripRng.uni()) * (pool ? 1.3 : 1.0);
                        d.dec = sk::timeCoef (0.012 + 0.025 * dripRng.uni(), sr);
                        d.att = 0.0;
                        d.wait = (int) (sr * (0.0015 + 0.003 * dripRng.uni()));
                        d.tick = 0.1 + 0.16 * dripRng.uni();
                        d.tickDec = sk::timeCoef (0.0007, sr);
                        d.tickLp.c = sk::lpCoef (2500.0, sr);
                        const double a = dripRng.bip() * sk::pi, dist = (3.0 + 15.0 * dripRng.uni()) * sizeK;
                        d.lp.c = sk::lpCoef (sk::clampd (9000.0 / (1.0 + dist / 6.0) * (1.0 - 0.4 * dark), 1200.0, 9000.0), sr);
                        d.x = dist * std::sin (a); d.y = dist * std::cos (a);
                        d.age = 0.0;
                        sk::panGains (std::sin (a), d.gL, d.gR);
                        spatial.place (d.pz, a, 0.0, d.gL, d.gR);
                        d.amp *= sk::distanceGain (dist, 4.0, 0.6);
                        break;
                    }

            // reverse ghosts: after a phrase, it comes back backwards
            revCool -= dt;
            const bool loud = excite > 0.55;
            if (loud && ! wasLoud) onsetAgo = 0.0;
            if (! loud && wasLoud && onsetAgo > 0.12 && revAmt > 0.001 && revCool <= 0.0 && rng.chance (0.45 + 0.55 * revAmt))
                for (auto& r : revs)
                    if (! r.on)
                    {
                        // the phrase that just ended (plus its room) plays backwards,
                        // starting a moment later and ending where the phrase began
                        const double len = std::min (3.0, std::max (0.5, onsetAgo + 0.4 + 0.6 * rng.uni())) * sr;
                        r.on = true;
                        r.wait = (int) ((0.25 + 1.1 * rng.uni()) * sr);
                        r.len = len;
                        r.t = 0.0;
                        r.d = r.wait;                       // read head starts at "now" when it begins ...
                        r.amp = 0.8 + 0.4 * rng.uni();
                        r.level = 0.0;
                        const double a = (rng.chance (0.6) ? sk::pi : 0.0) + rng.bip() * 1.3;   // mostly from behind
                        const double dist = (2.0 + 6.0 * rng.uni()) * sizeK;
                        r.x = dist * std::sin (a); r.y = dist * std::cos (a);
                        double gl, gr; sk::panGains (std::sin (a), gl, gr);
                        spatial.place (r.pz, a, 0.0, gl, gr);
                        revCool = 0.6;
                        break;
                    }
            wasLoud = loud;
            onsetAgo += dt;

            // binaural: every placed thing is an object at the ears
            if (spatial.binaural())
            {
                objSrc.set (srcAng, 0.0, srcDist);
                objPres.set (presAngle, 0.0, presRadius());
                for (int k = 0; k < NW; ++k)
                {
                    const auto& w = whTaps[(size_t) k];
                    const double az = k == 2 ? sk::pi : (w.pan >= 0.0 ? 1.0 : -1.0) * (sk::pi - 0.7 + 0.3 * std::abs (w.pan));
                    objWh[(size_t) k].set (az, 0.0, 0.35 + 0.25 * k);          // whispering right behind your head
                }
                for (int k = 0; k < NR; ++k)
                {
                    const auto& r = revs[(size_t) k];
                    objRev[(size_t) k].set (std::atan2 (r.x, r.y), 0.0, std::hypot (r.x, r.y));
                }
                objWail.set (wailAngle, 0.6, wailR);
            }

            // the wail drifts slowly around, high up
            wailAngle += dt * 0.12 * (wailMove.process (rng, kCtl) - 0.5) * 2.0;
            wailR = (5.0 + 6.0 * wailMove.v) * sizeK;
            {
                double gl, gr; sk::panGains (std::sin (wailAngle) * 0.8, gl, gr);
                spatial.place (wailPan, wailAngle, 0.6, gl, gr);
            }
            wailVib += dt * 5.2; if (wailVib > 1.0) wailVib -= std::floor (wailVib);
            const double swoop = (wailDrift.process (rng, kCtl) - 0.5) * 2.0;
            wailSh.setCents (1200.0 + 160.0 * swoop + 28.0 * sk::sin01 (wailVib) + unrest * 40.0 * (unrestNow - 0.5));
        }

        double sr = 48000.0;
        sk::Ring erRing, echoRing, whRing, presRing, flutter, revRing, wailRing, presItd;
        std::array<sk::Allpass, 3> presDiff;
        std::array<Rev, NR> revs {};
        sk::BinObj objSrc, objPres, objWail;
        std::array<sk::BinObj, NW> objWh;
        std::array<sk::BinObj, NR> objRev;
        std::array<sk::BinObj*, 3 + NW + NR> allObjs()
        {
            return { &objSrc, &objPres, &objWail, &objWh[0], &objWh[1], &objWh[2], &objRev[0], &objRev[1], &objRev[2] };
        }
        sk::Shifter wailSh;
        sk::Biquad wailF1, wailF2, wailBr;
        sk::Lp1 wailLp, revLp, revHp, presHp;
        sk::Drift wailDrift, wailMove, whAir;
        sk::Env inEnv;
        sk::Bus wailBus, revBus;
        sk::Pan wailPan;
        std::array<double, NV> vGain {};
        double revAmt = 0.3, wailAmt = 0.2, presCents = -1200.0, decayS = 1.5;
        double refPeak = 0, excite = 0, revCool = 0, onsetAgo = 0, tailMonoPrev = 0, whAirNow = 0.5;
        double wailAngle = 0.6, wailR = 8.0, wailVib = 0, wailLevel = 0, presItdNow = 0;
        bool wasLoud = false;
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
        wth::Dsp weather;
        double weatherAmt = 0.0;
        std::array<Whisper, NW> whTaps {};
        double whExc = 0.0;
        std::array<Drip, ND> drips {};
        std::array<double, NW> whTapRatio { 1.0, 1.37, 1.83 };
        std::array<float, kNumParams> last {};
        double erBaseMs[NER] = {}, erT[NER] = {}, erGL[NER] = {}, erGR[NER] = {}, erPan[NER] = {}, erJit[NER] = {};
        bool dirty = true;
        int ctl = 0, spaceIdx = -1, flutterLen = 0;

        double sizeK = 1, dark = 0.4, unrest = 0.35, echoAmt = 0.35, echoT = 0.9, drift = 0.45, echoFb = 0.4;
        double whAmt = 0.25, whDelay = 1.2, presAmt = 0.35, presSpd = 0.25, approach = 0.5, dripK = 1, srcDist = 4, srcAng = 0;
        double directK = 0.7, roomK = 0.7, flutterFb = 0, srcGain = 1, srcGL = 1, srcGR = 1, srcSend = 0.5, preSamp = 300;
        double presAngle = 2.0, presProx = 0.3, presGain = 0, presGL = 1, presGR = 1, presPh = 0, presLevel = 0;
        double unrestNow = 0.5, tailLevel = 0;
    };
}
