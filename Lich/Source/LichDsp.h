#pragma once

// Lich DSP: turns a voice (or anything) into the undead.
//
//   Throat   - pitch moves the voice and its throat together; Throat moves the
//              creature's own resonances on their own, so it can be huge but
//              high, or small but low. The Ribcage is a hollow chest (two short
//              resonant combs) the voice rings inside.
//   Rasp     - growl and grit (drive, a slow growl flutter and a sub-octave
//              for the big ones).
//   Voices   - Sub (one or two octaves down, following you), Doubles (up to
//              eight copies of the creature, each late, detuned and placed on
//              its own, loose or tight), Harmony (a second creature voice at
//              an interval) and Spirit (an airy ghost an octave up).
//   The Dead - four detuned echoes of you, each at its own delay and place,
//              drifting, in a cold room.
//   Spells   - Chorus (wide, slow), Tremble (vibrato for any creature), Hex
//              (ring modulation) and Grave Echo (darkening repeats).
//   Rot      - tape wow and flutter, dropouts, lost bits and a falling lowpass.
//              Rot Over Time lets it creep in by itself while you play.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "LichParams.h"
#include <array>

namespace lch
{
    class Dsp
    {
    public:
        static constexpr int NDEAD = 4, NDBL = 8;

        struct View
        {
            float level = 0, jaw = 0, rasp = 0, doubles = 0, dead = 0, rotNow = 0, spirit = 0, hex = 0;
            int doubleCount = 0;
            int creature = 2;
            std::array<float, NDEAD> deadLevel {};
            int dropouts = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            inRing.init ((int) (0.4 * sr));
            voiceRing.init ((int) (0.3 * sr));
            for (auto& r : rib) r.init ((int) (0.03 * sr));
            for (auto& r : tape) r.init ((int) (0.03 * sr));
            mainSh.setWindow (0.045 * sr);
            subSh.setWindow (0.06 * sr);
            for (auto& s : deadSh) s.setWindow (0.07 * sr);
            for (auto& d : deadDrift) d.set (sr, 1.7);
            sub2Sh.setWindow (0.07 * sr);
            harmSh.setWindow (0.05 * sr);
            spiritSh.setWindow (0.03 * sr);
            fxRing.init ((int) (0.12 * sr));
            echoRing.init ((int) (1.3 * sr));
            for (auto& d : dblDrift) d.set (sr, 1.1);
            subLpA.lowpass (sr, 180.0, 0.7); subLpB.lowpass (sr, 180.0, 0.7);
            spiritHp.highpass (sr, 900.0, 0.7);
            echoLp.c = sk::lpCoef (3200.0, sr);
            echoHp.c = sk::lpCoef (120.0, sr);
            growlDrift.set (sr, 0.4);
            wowDrift.set (sr, 2.0);
            reverb.prepare (sr, 2.4, 6661u);
            reverb.setDiffusion (0.6);
            limiter.prepare (sr);
            spatial.prepare (sr);
            env.set (sr, 0.004, 0.12);
            jawEnv.set (sr, 0.01, 0.08);
            for (auto& l : deadTone) l.c = sk::lpCoef (4500.0, sr);
            for (auto& l : rotLp) l.c = sk::lpCoef (16000.0, sr);
            reset();
        }

        void reset()
        {
            inRing.clear(); voiceRing.clear();
            for (auto& r : rib) r.clear();
            for (auto& r : tape) r.clear();
            reverb.reset(); limiter.reset();
            for (auto& f : formant) f.reset();
            fxRing.clear(); echoRing.clear();
            for (auto* f : { &subLpA, &subLpB, &spiritHp }) f->reset();
            echoLp.s = echoHp.s = 0.0;
            dropT = 0; dropGain = 1.0; dropTgt = 1.0; holdL = holdR = 0.0; holdN = 0;
            ctl = 0;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); dirty = true; }
        }

        void regenerate (unsigned int newSeed) { rng.seed (newSeed); }

        void command (int c) { if (c == cmdRestore) rotRamp = 0.0; }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            creature = std::max (0, std::min (5, (int) std::lround (v[pCreature])));
            const auto& c = cr();
            pitchSt  = v[pPitch];
            throat   = v[pThroat];
            ribAmt   = v[pRibcage] / 100.0;
            rasp     = std::min (1.0, v[pRasp] / 100.0 + c.raspBias * (v[pRasp] > 0.5f ? 1.0 : 0.0));
            dead     = v[pDead] / 100.0;
            rotKnob  = v[pRot] / 100.0;
            decay    = std::max (0, std::min (2, (int) std::lround (v[pDecay])));
            width    = v[pWidth] / 100.0;
            mix      = v[pMix] / 100.0;
            outGain  = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            subAmt   = v[pSub] / 100.0;
            subOct   = v[pSubOct] > 0.5f ? 2 : 1;
            dblAmt   = v[pDoubles] / 100.0;
            dblCount = std::max (1, std::min (NDBL, (int) std::lround (v[pDoubleCount])));
            loose    = v[pLoose] / 100.0;
            harmAmt  = v[pHarmony] / 100.0;
            interval = std::max (0, std::min (5, (int) std::lround (v[pInterval])));
            spirit   = v[pSpirit] / 100.0;
            chorus   = v[pChorus] / 100.0;
            chorusHz = v[pChorusRate];
            tremble  = v[pTremble] / 100.0;
            trembleHz = v[pTrembleRate];
            hex      = v[pHex] / 100.0;
            hexHz    = v[pHexFreq];
            echoAmt  = v[pEcho] / 100.0;
            echoD    = std::min (1.25 * sr, v[pEchoTime] * 0.001 * sr);
            echoFb   = v[pEchoFb] / 100.0;

            mainSh.setCents (pitchSt * 100.0);
            pitchW = sk::clampd (std::abs (pitchSt) / 0.5, 0.0, 1.0);
            subSh.setCents (pitchSt * 100.0 - 1200.0);
            sub2Sh.setCents (pitchSt * 100.0 - 1200.0 * subOct);
            harmSh.setCents (pitchSt * 100.0 + kIntervalCents[interval]);
            spiritSh.setCents (pitchSt * 100.0 + 1200.0);
            for (int i = 0; i < NDBL; ++i)
                dblBase[(size_t) i] = (0.012 + (0.006 + 0.05 * loose) * (0.35 + 0.65 * ((i * 0.618034) - std::floor (i * 0.618034)))) * sr;

            // the throat: the creature's resonances, moved by Throat (not by pitch)
            const double k = std::pow (2.0, throat / 12.0);
            for (int i = 0; i < 3; ++i)
                formant[(size_t) i].peaking (sr, c.f[i] * k, 2.2 + i * 0.6, c.g[i]);
            tiltLo.lowShelf (sr, 250.0, -throat * 0.5 + c.tilt * -0.5);
            tiltHi.highShelf (sr, 3200.0, throat * 0.6 + c.tilt);
            hp.highpass (sr, c.hp, 0.7);
            lp.lowpass (sr, c.lp, 0.7);
            for (int i = 0; i < 2; ++i) ribD[(size_t) i] = c.rib[i] * 0.001 * sr * std::pow (2.0, -throat / 24.0);
            ribLp.c = sk::lpCoef (2600.0 * k, sr);

            for (int i = 0; i < NDEAD; ++i)
            {
                const double sign = (i % 2 == 0) ? -1.0 : 1.0;
                deadCents[(size_t) i] = pitchSt * 100.0 + sign * c.spread * (0.6 + 0.4 * i)
                                      + (i == 3 ? c.deadOct * 100.0 : 0.0);
                deadDelay[(size_t) i] = (0.025 + 0.03 * i + c.deadLag * i) * sr;
            }
            reverb.set (1.6, 2.2 + 1.5 * dead, 3800.0, 0.8);
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double x = 0.5 * (inL + inR);
            inRing.push (x);
            const double lvl = env.process (x);

            if (--ctl <= 0) { ctl = kCtl; control (lvl); }

            const auto& c = cr();
            // ---- throat ----
            double v = pitchW > 0.0 ? x * (1.0 - pitchW) + mainSh.process (inRing, 0.0) * pitchW : x;
            if (c.vib > 0.0 || tremble > 0.001)   // the wailers tremble, and Tremble makes anyone tremble
            {
                voiceRing.push (v);
                v = vibSample();
            }
            if (harmAmt > 0.001) v += harmSh.process (inRing, 0.0) * harmAmt * 0.8;
            v = hp.process (v);
            for (auto& f : formant) v = f.process (v);
            v = tiltHi.process (tiltLo.process (v));

            // ---- ribcage ----
            if (ribAmt > 0.001)
            {
                double ribOut = 0.0;
                for (int i = 0; i < 2; ++i)
                {
                    const double fb = rib[(size_t) i].read (ribD[(size_t) i]);
                    const double y = v + ribLp.process (fb) * (0.55 + 0.33 * ribAmt) * (i == 0 ? 1.0 : -1.0);
                    rib[(size_t) i].push (sk::clampd (y, -4.0, 4.0));
                    ribOut += fb;
                }
                v = v * (1.0 - 0.4 * ribAmt) + ribOut * 0.5 * ribAmt;
            }

            // ---- rasp ----
            if (rasp > 0.001)
            {
                growlPh += (c.growlHz * (1.0 + 0.15 * growlNow)) / sr;
                if (growlPh >= 1.0) growlPh -= 1.0;
                const double flutter = c.growlHz > 0.0 ? 1.0 - 0.55 * rasp * (0.5 + 0.5 * sk::sin01 (growlPh)) : 1.0;
                const double drive = 1.0 + 14.0 * rasp;
                double r = std::tanh (v * drive) / std::sqrt (drive) * flutter;
                if (c.sub > 0.0) r += subSh.process (inRing, 0.0) * c.sub * rasp * 0.9;
                v = v + (r * 1.3 - v) * rasp;
            }
            v = lp.process (v);

            // ---- hex: ring modulation ----
            if (hex > 0.001)
            {
                hexPh += hexHz / sr;
                if (hexPh >= 1.0) hexPh -= 1.0;
                v = v * (1.0 - hex) + v * sk::sin01 (hexPh) * hex * 1.4;
            }

            // ---- sub and spirit (from your pitch, below and above) ----
            if (subAmt > 0.001)
            {
                const double sb = subLpB.process (subLpA.process (sub2Sh.process (inRing, 0.0)));
                v += std::tanh (sb * 3.0) * subAmt * 0.75;
            }
            if (spirit > 0.001)
                v += spiritHp.process (spiritSh.process (inRing, 0.0)) * spirit * (0.9 + 0.25 * rng.bip());

            // the voice so far feeds the chorus, the doubles and the echo
            fxRing.push (v);
            double wL = 0.0, wR = 0.0;

            // ---- chorus: two slowly moving taps, one each side ----
            if (chorus > 0.001)
            {
                chPh += chorusHz / sr;
                if (chPh >= 1.0) chPh -= 1.0;
                const double depth = 0.0035 * sr, base = 0.011 * sr;
                const double a = fxRing.read (base + depth * (0.5 + 0.5 * sk::sin01 (chPh)));
                const double b2 = fxRing.read (base + depth * (0.5 + 0.5 * sk::sin01 (chPh + 0.5)));
                wL += a * chorus * 0.8;
                wR += b2 * chorus * 0.8;
                v *= 1.0 - 0.3 * chorus;
            }

            // ---- echo (the creature, darkening as it repeats) ----
            double echoOut = 0.0;
            if (echoAmt > 0.001 || echoTail > 1.0e-5)
            {
                const double e = echoRing.read (echoD);
                double fbk = echoLp.process (e);
                fbk -= echoHp.process (fbk);
                echoRing.push (sk::clampd (v * echoAmt + fbk * echoFb, -3.0, 3.0));
                echoOut = e;
                echoTail = std::max (echoTail * 0.99995, std::abs (e));
            }

            // ---- the dead ----
            spatial.begin (bus);
            double deadSum = 0.0;
            if (dead > 0.001)
            {
                for (int i = 0; i < NDEAD; ++i)
                {
                    double d = deadSh[(size_t) i].process (inRing, deadDelay[(size_t) i]);
                    d = deadTone[(size_t) i].process (d);
                    const double g = dead * 0.42 * deadGain[(size_t) i];
                    bus.add (d * g, deadPan[(size_t) i]);
                    deadSum += d * g;
                    deadLvl[(size_t) i] = std::max (deadLvl[(size_t) i] * 0.9995, std::abs (d * g));
                }
            }

            // ---- doubles: the creature many times, each late, detuned and placed ----
            double dblSum = 0.0;
            if (dblAmt > 0.001)
            {
                const double g = dblAmt * 0.75 / std::sqrt ((double) dblCount);
                for (int i = 0; i < dblCount; ++i)
                {
                    const double d = fxRing.read (dblBase[(size_t) i] + dblMod[(size_t) i]) * g;
                    bus.add (d, dblPan[(size_t) i]);
                    dblSum += d;
                }
            }

            // ---- the main voice, centred; the chorus and echo at the sides ----
            bus.add (v, centre);
            bus.add (wL + echoOut * 0.6, sideL);
            bus.add (wR + echoOut * 0.6, sideR);

            // the cold room (fed by the dead, the doubles and the echoes)
            double o[8], rl, rr;
            reverb.processMulti (deadSum * 0.6 + dblSum * 0.15 + echoOut * 0.25 + v * 0.05 * dead, o, rl, rr);
            spatial.reverb (bus, o, rl * 0.5, rr * 0.5);

            // ---- rot (on everything wet) ----
            if (rotNow > 0.002) rotBus();

            bus.scaleAll (outGain * mix);
            bus.dryL = inL * (1.0 - mix) * outGain;
            bus.dryR = inR * (1.0 - mix) * outGain;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            outLvl = std::max (outLvl * 0.9997, std::abs (out[0]) + std::abs (out[1]));
            jawNow = jawEnv.process (v);
        }

        void fillView (View& vw) const
        {
            vw.level = (float) std::min (1.0, outLvl * 2.0);
            vw.jaw = (float) std::min (1.0, jawNow * 6.0);
            vw.rasp = (float) rasp;
            vw.doubles = (float) dblAmt;
            vw.doubleCount = dblCount;
            vw.spirit = (float) spirit;
            vw.hex = (float) hex;
            vw.dead = (float) dead;
            vw.rotNow = (float) rotNow;
            vw.creature = creature;
            for (int i = 0; i < NDEAD; ++i) vw.deadLevel[(size_t) i] = (float) std::min (1.0, deadLvl[(size_t) i] * 8.0);
            vw.dropouts = dropCount;
        }

    private:
        static constexpr int kCtl = 64;

        struct Creature
        {
            double f[3], g[3], tilt, rib[2], growlHz, raspBias, sub, whisperMs, spread, deadOct, deadLag, lp, hp, vib, vibHz, rotBias;
        };

        const Creature& cr() const
        {
            static const Creature t[6] =
            {
                //  formants Hz            gains dB        tilt  ribcage ms   growl  rasp+ sub   whisp  spread oct    lag    lp       hp     vib   vibHz rot+
                { { 350, 900, 2200 },  { 6, 4, 3 },     -2.0, { 4.1, 6.3 },  62.0, 0.20, 0.0,  60.0, 18.0,  0.0, 0.004,  7000.0,  60.0,  0.0, 0.0, 0.0 },   // Ghoul
                { { 500, 1500, 3200 }, { 3, 5, 6 },      3.0, { 2.3, 3.7 },   0.0, 0.00, 0.0,  35.0, 30.0, 12.0, 0.012, 12000.0, 180.0, 15.0, 4.0, 0.0 },   // Wraith
                { { 300, 1100, 2600 }, { 5, 3, 4 },     -1.0, { 5.2, 7.9 },  38.0, 0.10, 0.3,  90.0, 22.0,-12.0, 0.020,  9000.0,  50.0,  0.0, 0.0, 0.0 },   // Lich
                { { 900, 2400, 4200 }, { 6, 8, 7 },      4.0, { 1.7, 2.9 },   0.0, 0.05, 0.0,  50.0, 45.0, 12.0, 0.010, 14000.0, 250.0, 38.0, 5.5, 0.0 },   // Banshee
                { { 450, 1300, 2800 }, { 4, 4, 3 },      0.0, { 3.3, 5.1 },  50.0, 0.15, 0.0,  70.0, 12.0,  0.0, 0.006,  6000.0, 120.0,  0.0, 0.0, 0.25 },  // Revenant
                { { 220, 700, 2000 },  { 8, 4, 2 },     -4.0, { 6.5, 9.4 },  42.0, 0.25, 0.7, 110.0, 15.0,-12.0, 0.015,  8000.0,  35.0,  0.0, 0.0, 0.0 },   // Demon
            };
            return t[creature];
        }

        void control (double lvl)
        {
            const auto& c = cr();
            const double dt = kCtl / sr;
            growlNow = growlDrift.process (rng, kCtl);

            // rot creeps in while you play
            if (decay == 0) rotRamp = 1.0;
            else if (lvl > 0.003) rotRamp = std::min (1.0, rotRamp + dt / (decay == 1 ? 90.0 : 15.0));
            rotNow = std::min (1.0, rotKnob * rotRamp + (rotKnob > 0.001 ? c.rotBias * rotRamp : 0.0));

            // the dead drift: their pitch wavers, they wander a little
            for (int i = 0; i < NDEAD; ++i)
            {
                const double dr = deadDrift[(size_t) i].process (rng, kCtl);
                deadSh[(size_t) i].setCents (deadCents[(size_t) i] + dr * 9.0);
                const double base = (i - 1.5) / 1.5;   // -1..1
                const double pan = sk::clampd (base * width + dr * 0.08, -1.0, 1.0);
                const double az = pan * (0.6 + 2.2 * width);   // in surround the dead stand all around you
                spatial.placePan (deadPan[(size_t) i], az, 0.15, pan);
                deadGain[(size_t) i] = 0.8 + 0.2 * dr;
            }
            for (int i = 0; i < NDBL; ++i)
            {
                const double dr = dblDrift[(size_t) i].process (rng, kCtl);
                // a slowly moving delay is a slowly moving pitch: loose doubles wander more
                dblMod[(size_t) i] = dr * (0.0008 + 0.006 * loose) * sr;
                const double base = dblCount > 1 ? (double) i / (dblCount - 1) * 2.0 - 1.0 : 0.0;
                const double pan = sk::clampd ((base * 0.9 + (dr - 0.5) * 0.2 * loose) * width, -1.0, 1.0);
                spatial.placePan (dblPan[(size_t) i], pan * (0.5 + 2.4 * width), 0.05, pan);
            }
            spatial.placePan (centre, 0.0, 0.0, 0.0);
            spatial.placePan (sideL, -1.4 * width - 0.2, 0.1, -0.85 * width);
            spatial.placePan (sideR, 1.4 * width + 0.2, 0.1, 0.85 * width);

            // vibrato phase for the wailers
            vibPhInc = (tremble > 0.001 ? (c.vibHz > 0.0 ? 0.5 * (c.vibHz + trembleHz) : trembleHz) : c.vibHz) / sr;
            vibDepth = c.vib + tremble * 45.0;

            // rot: dropouts, wow
            wowNow = wowDrift.process (rng, kCtl);
            if (dropT > 0) { dropT -= kCtl; if (dropT <= 0) dropTgt = 1.0; }
            else if (rotNow > 0.15 && lvl > 0.003 && rng.chance (rotNow * rotNow * dt * 2.5))
            {
                dropT = (int) (rng.range (0.03, 0.25) * sr);
                dropTgt = rng.range (0.0, 0.3);
                ++dropCount;
            }
            const double cut = 16000.0 * std::pow (0.12, rotNow);
            rotLpC = sk::lpCoef (cut, sr);
            bits = rotNow > 0.25 ? std::pow (2.0, 16.0 - 12.0 * (rotNow - 0.25) / 0.75) : 0.0;
            holdLen = rotNow > 0.4 ? 1 + (int) (5.0 * (rotNow - 0.4) / 0.6) : 1;
        }

        double vibSample()
        {
            vibPh += vibPhInc;
            if (vibPh >= 1.0) vibPh -= 1.0;
            const double d = (1.0 + sk::sin01 (vibPh)) * vibDepth * 0.0006 * sr * 0.05 + 2.0;
            return voiceRing.read (d);
        }

        // Rot on the whole wet bus: wow and flutter, darkening, lost bits, dropouts.
        void rotBus()
        {
            wowPh += (0.55 + 0.2 * wowNow) / sr;
            if (wowPh >= 1.0) wowPh -= 1.0;
            flutPh += 7.3 / sr;
            if (flutPh >= 1.0) flutPh -= 1.0;
            const double d = 0.004 * sr + rotNow * (0.0025 * sr * (0.5 + 0.5 * sk::sin01 (wowPh)) + 0.00025 * sr * sk::sin01 (flutPh));
            dropGain += (dropTgt - dropGain) * 0.004;
            const int n = bus.n;
            for (int i = 0; i < n && i < (int) tape.size(); ++i)
            {
                tape[(size_t) i].push (bus.v[i]);
                double y = tape[(size_t) i].read (d) * rotNow + bus.v[i] * (1.0 - rotNow);
                rotLp[(size_t) i].c = rotLpC;
                y = rotLp[(size_t) i].process (y);
                bus.v[i] = y * dropGain;
            }
            bus.earL *= dropGain; bus.earR *= dropGain;
            if (bits > 0.0 || holdLen > 1)
            {
                if (++holdN >= holdLen) { holdN = 0; for (int i = 0; i < n; ++i) held[(size_t) i] = bits > 0.0 ? std::round (bus.v[i] * bits) / bits : bus.v[i]; }
                for (int i = 0; i < n; ++i) bus.v[i] = held[(size_t) i];
            }
        }

        //======================================================================
        double sr = 48000.0;
        sk::Rng rng;
        int ctl = 0, creature = 2, decay = 0, dropCount = 0;
        std::array<float, kNumParams> last {};
        bool dirty = true;

        double pitchSt = -5, throat = -3, ribAmt = 0.35, rasp = 0.3, dead = 0.3, rotKnob = 0.15;
        double subAmt = 0, dblAmt = 0, loose = 0.4, harmAmt = 0, spirit = 0, chorus = 0, chorusHz = 0.6, tremble = 0, trembleHz = 5;
        double hex = 0, hexHz = 90, echoAmt = 0, echoD = 18000, echoFb = 0.4, echoTail = 0, vibDepth = 0, hexPh = 0, chPh = 0;
        int subOct = 1, dblCount = 4, interval = 1;
        double width = 0.7, mix = 1, outGain = 1, pitchW = 1;
        double rotRamp = 1.0, rotNow = 0.0;

        sk::Ring inRing, voiceRing;
        sk::Shifter mainSh, subSh;
        sk::Env env, jawEnv;
        std::array<sk::Biquad, 3> formant;
        sk::Biquad tiltLo, tiltHi, hp, lp;
        std::array<sk::Ring, 2> rib;
        std::array<double, 2> ribD { 200, 300 };
        sk::Lp1 ribLp;
        double growlPh = 0, growlNow = 0;
        sk::Drift growlDrift;
        double vibPh = 0, vibPhInc = 0;

        // voices and spells
        sk::Shifter sub2Sh, harmSh, spiritSh;
        sk::Biquad subLpA, subLpB, spiritHp;
        sk::Ring fxRing, echoRing;
        sk::Lp1 echoLp, echoHp;
        std::array<sk::Drift, NDBL> dblDrift;
        std::array<double, NDBL> dblBase {}, dblMod {};
        std::array<sk::Pan, NDBL> dblPan {};

        std::array<sk::Shifter, NDEAD> deadSh;
        std::array<sk::Drift, NDEAD> deadDrift;
        std::array<sk::Lp1, NDEAD> deadTone;
        std::array<double, NDEAD> deadCents {}, deadDelay {}, deadGain { 1, 1, 1, 1 }, deadLvl {};
        std::array<sk::Pan, NDEAD> deadPan {};
        sk::Pan centre, sideL, sideR;

        // rot
        std::array<sk::Ring, sk::MaxV> tape;
        std::array<sk::Lp1, sk::MaxV> rotLp;
        std::array<double, sk::MaxV> held {};
        double wowPh = 0, flutPh = 0, wowNow = 0, dropGain = 1, dropTgt = 1, rotLpC = 0.0, bits = 0, holdL = 0, holdR = 0;
        int dropT = 0, holdLen = 1, holdN = 0;
        sk::Drift wowDrift;

        sk::Fdn8 reverb;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Limiter limiter;
        double outLvl = 0, jawNow = 0;
    };
}
