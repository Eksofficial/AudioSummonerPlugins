#pragma once

// Leviathan DSP: puts the input below the surface, inside a living sea.
//
//   Water      - depth darkens and muffles (a falling low-pass, a water-body
//                resonance, the highs gone), Pressure Pump slowly squeezes
//                the level and tone like your ears under pressure, and
//                Refraction wobbles it through two drifting short delays.
//                Submerge crossfades from above the water to below; crossing
//                the surface makes a splash of bubbles.
//   Bubbles    - each one a Minnaert bubble (a short rising sine whose pitch
//                is set by its size). With Input Breathes Bubbles, the input
//                exhales streams of them, rising above your head.
//   Sonar      - a ping, and its echoes back from the range you set
//                (sound travels at 1480 m/s in water).
//   Creatures  - Whale Song, the Leviathan (vast and low, it answers you),
//                Dolphins (click trains and whistles) or a Ship passing
//                overhead (propeller and cavitation). Far away they arrive
//                after their time of flight. Creature Uses Input voices the
//                whale or the Leviathan with your own sound, pitched down.
//   Space      - the tail and the place's own sounds: open ocean, kelp
//                (rustle, shrimp snaps), the trench (rumble), a sunken ship
//                (hull groans, creaks) or an ice cave (cracks, ringing).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "LeviathanParams.h"
#include <array>

namespace lvt
{
    class Dsp
    {
    public:
        static constexpr int NBUB = 28, NVB = 16;

        struct View
        {
            float depth = 20, submerge = 1, pump = 0, level = 0, creatureCall = 0;
            float creatureAz = 0, creatureDist = 100, creatureEl = 0;
            int creature = 1, space = 0, pings = 0;
            float sincePing = 99, sonarRange = 150;
            std::array<float, NVB * 3> bubbles {};   // x (-1..1), rise (0..1), size (0..1); size < 0 = none
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (auto& w : wob) w.init ((int) (0.03 * sr) + 8);
            creatureRing.init ((int) (0.5 * sr) + 64);
            inRing.init ((int) (1.0 * sr));
            sonarRing.init ((int) (1.0 * sr) + 64);
            reverb.prepare (sr, 2.6, 4242u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            objL.prepare (sr); objR.prepare (sr);
            objL.set (-0.52, 0.0, 2.0); objR.set (0.52, 0.0, 2.0);   // binaural: the stereo pair, at your ears
            objCreature.prepare (sr);
            fastEnv.set (sr, 0.002, 0.05);
            slowEnv.set (sr, 0.04, 0.4);
            breathEnv.set (sr, 0.01, 0.12);
            for (auto& d : wobDrift) d.set (sr, 1.1);
            current.set (sr, 6.0);
            pumpDrift.set (sr, 3.0);
            whaleDrift.set (sr, 0.9);
            groanDrift.set (sr, 1.6);
            for (auto& s : creatureSh) s.setWindow (0.09 * sr);
            growlLp.c = sk::lpCoef (30.0, sr);
            washLp.c = sk::lpCoef (240.0, sr);
            trenchLp.c = sk::lpCoef (90.0, sr);
            growlBp.bandpass (sr, 90.0, 1.2);
            clickHp.bandpass (sr, 4200.0, 2.0);
            shipBp.bandpass (sr, 260.0, 0.8);
            fizzHp.highpass (sr, 2500.0, 0.7);
            rustleBp.bandpass (sr, 2400.0, 0.8);
            snapHp.bandpass (sr, 5000.0, 1.5);
            groanBp.bandpass (sr, 120.0, 18.0);
            reset();
        }

        void reset()
        {
            for (auto& w : wob) w.clear();
            creatureRing.clear(); inRing.clear(); sonarRing.clear();
            reverb.reset(); limiter.reset(); objCreature.reset();
            for (auto& b : bub) b.on = false;
            for (auto& f : lpA) f.reset();
            for (auto& f : lpB) f.reset();
            for (auto& f : body) f.reset();
            for (auto& f : shelf) f.reset();
            ctl = 0; pingT = -1; sincePing = 1e9; callT = -1; nextCall = 2.0; shipPhase = 0.0;
            submergeNow = -1.0;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); objCreature.reset(); dirty = true; }
        }

        void regenerate (unsigned int newSeed) { rng.seed (newSeed); }

        void command (int c)
        {
            if (c == cmdBubbleBurst) burst = 22;
            else if (c == cmdPing) pingNow = true;
            else if (c == cmdCall) callNow = true;
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            submerge   = v[pSubmerge] / 100.0;
            depthM     = v[pDepth];
            muffle     = v[pMuffle] / 100.0;
            pressure   = v[pPressure] / 100.0;
            wobble     = v[pWobble] / 100.0;
            space      = std::max (0, std::min (4, (int) std::lround (v[pSpace])));
            tailS      = v[pTail];
            spaceAmt   = v[pSpaceSounds] / 100.0;
            bubbles    = v[pBubbles] / 100.0;
            bubbleSize = v[pBubbleSize] / 100.0;
            breath     = v[pBreath] > 0.5f;
            sonar      = v[pSonar] / 100.0;
            sonarEvery = v[pSonarRate];
            sonarRange = v[pSonarRange];
            creature   = std::max (0, std::min (4, (int) std::lround (v[pCreature])));
            creatureLv = v[pCreatureLevel] / 100.0;
            creatureD  = v[pCreatureDist];
            feed       = v[pCreatureFeed] > 0.5f;
            currentAmt = v[pCurrent] / 100.0;
            width      = v[pWidth] / 100.0;
            dryAmt     = v[pDry] / 100.0;
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            // the water: deeper and more muffled = darker
            const double depthK = std::log1p (depthM) / std::log1p (200.0);              // 0 .. 1
            baseCut = 5200.0 * std::pow (0.12, muffle) * std::pow (0.25, depthK) + 160.0;
            for (int c = 0; c < 2; ++c)
            {
                body[(size_t) c].peaking (sr, 380.0 - 140.0 * depthK, 0.9, 2.0 + 2.5 * muffle);
                shelf[(size_t) c].lowShelf (sr, 140.0, 1.0 + 1.5 * depthK);
            }
            const double spaceSize[5] = { 1.6, 0.9, 2.4, 1.1, 1.4 };
            const double spaceDamp[5] = { 2600.0, 3200.0, 1100.0, 3800.0, 9000.0 };
            reverb.set (spaceSize[space], tailS, spaceDamp[space] * (1.0 - 0.5 * depthK), 1.6);
            reverb.setDiffusion (space == 4 ? 0.35 : 0.68);
            spatial.place (panL, -0.52, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.52, 0.0, 0.0, 1.0);
            spatial.place (panSonar, 0.0, 0.0, 0.7071, 0.7071);
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const bool bin = spatial.binaural();
            if (++ctl >= kCtl) { ctl = 0; control(); }

            const double mono = 0.5 * (inL + inR);
            inRing.push (mono);
            const double fe = fastEnv.process (mono), se = slowEnv.process (mono);
            breathLevel = breathEnv.process (mono);
            if (holdoff > 0) --holdoff;
            if (holdoff <= 0 && fe > 0.02 && fe > se * 2.2) { onsetFlag = true; holdoff = (int) (0.2 * sr); }

            spatial.begin (bus);
            spatial.begin (tailBus);

            // ---- the input, under water ----
            double x[2] = { inL, inR };
            double wet[2];
            const double pumpG = 1.0 - pressure * 0.35 * pumpNow;
            for (int c = 0; c < 2; ++c)
            {
                double s = x[c];
                // refraction: two drifting short delays
                wob[(size_t) c].push (s);
                if (wobble > 0.001)
                {
                    const double d1 = (2.0 + 9.0 * wobNow[(size_t) c]) * 0.001 * sr;
                    const double d2 = (4.0 + 7.0 * wobNow[(size_t) (c + 2)]) * 0.001 * sr;
                    s = s * (1.0 - 0.45 * wobble) + (wob[(size_t) c].read (d1) + wob[(size_t) c].read (d2)) * 0.32 * wobble;
                }
                s = lpB[(size_t) c].process (lpA[(size_t) c].process (s));
                s = shelf[(size_t) c].process (body[(size_t) c].process (s));
                wet[c] = s * pumpG * 0.85;
            }
            // under water, sound is hard to place: narrower as you go down
            {
                const double w = width * (1.0 - 0.5 * std::log1p (depthM) / std::log1p (200.0));
                const double m = 0.5 * (wet[0] + wet[1]), sd = 0.5 * (wet[0] - wet[1]) * w;
                wet[0] = m + sd; wet[1] = m - sd;
            }

            double send = 0.5 * (wet[0] + wet[1]) * 0.7;

            // ---- bubbles ----
            double bubSum = 0.0;
            for (auto& b : bub)
            {
                if (! b.on) continue;
                const double t = (double) b.n / sr;
                b.ph += b.f0 * (1.0 + b.rise * t) / sr;
                if (b.ph >= 1.0) b.ph -= 1.0;
                const double env = std::exp (-t / b.decay) * std::min (1.0, t * 3000.0);
                const double s = sk::sin01 (b.ph) * env * b.amp;
                bus.add (s, b.pan);
                bubSum += s;
                if (++b.n >= b.len) b.on = false;
            }
            send += bubSum * 0.4;

            // ---- sonar ----
            double ping = 0.0;
            if (pingT >= 0)
            {
                const double t = pingT / sr;
                if (t < 0.09)
                {
                    pingPh += (1450.0 + 120.0 * t / 0.09) / sr;
                    if (pingPh >= 1.0) pingPh -= 1.0;
                    ping = sk::sin01 (pingPh) * std::min (1.0, t * 800.0) * std::exp (-t * 18.0) * 0.5 * sonar;
                }
                if (++pingT > (long long) (2.5 * sr)) pingT = -1;
            }
            sonarRing.push (ping);
            double echo = 0.0;
            {
                const double rt = 2.0 * sonarRange / 1480.0 * sr;
                for (int k = 1; k <= 3; ++k)
                    if (rt * k < sonarRing.size - 4) echo += sonarRing.read (rt * k) * std::pow (0.42, k);
                echo = sonarLp.process (echo);
            }
            bus.add (ping + echo * 0.8, panSonar);
            send += ping * 0.8 + echo * 0.5;

            // ---- the creature, far away ----
            double cr = creatureVoice();
            creatureRing.push (cr);
            cDelay += (cDelayTgt - cDelay) * 0.0005;
            double cy = creatureRing.read (std::max (0.0, cDelay));
            cy = cAir.process (cy) * cGain;
            if (bin) objCreature.process (cy, 1.0, bus.earL, bus.earR);
            else { sk::approach (cPan, cPanTgt, 0.002, bus.n); bus.add (cy, cPan); }
            send += cy * 1.2;
            callLevel = 0.999 * callLevel + 0.001 * std::abs (cy);

            // ---- the place's own sounds ----
            const double sp = spaceVoice();
            bus.add (sp, panSpace);
            send += sp * 1.0;

            // ---- the tail ----
            double lines[8], rL = 0.0, rR = 0.0;
            reverb.processMulti (send, lines, rL, rR);
            const double rk = 0.5;
            for (auto& l : lines) l *= rk;
            spatial.reverb (tailBus, lines, rL * rk, rR * rk);

            // the input sits front left / right
            if (spatial.binaural())
            {
                objL.process (wet[0], 0.6, bus.earL, bus.earR);
                objR.process (wet[1], 0.6, bus.earL, bus.earR);
            }
            else
            {
                bus.add (wet[0], panL);
                bus.add (wet[1], panR);
            }
            bus.mix (tailBus);

            // Submerge: above the water (the plain input) .. below it (all of this)
            submergeNow += (submerge - submergeNow) * 0.0005;
            const double k = sk::clampd (submergeNow, 0.0, 1.0);
            bus.scaleAll (k);
            bus.dryL = inL * (1.0 - k + dryAmt * k);
            bus.dryR = inR * (1.0 - k + dryAmt * k);
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            outLevel = 0.999 * outLevel + 0.001 * std::abs (out[0] + out[1]);
        }

        void fillView (View& vw) const
        {
            vw.depth = (float) depthM; vw.submerge = (float) submergeNow; vw.pump = (float) pumpNow;
            vw.level = (float) std::min (1.0, outLevel * 6.0);
            vw.creatureCall = (float) std::min (1.0, callLevel * 25.0);
            vw.creatureAz = (float) cAz; vw.creatureDist = (float) cDist; vw.creatureEl = (float) cEl;
            vw.creature = creature; vw.space = space; vw.pings = pings;
            vw.sincePing = (float) (sincePing / sr); vw.sonarRange = (float) sonarRange;
            int k = 0;
            for (const auto& b : bub)
            {
                if (k >= NVB) break;
                if (! b.on) continue;
                vw.bubbles[(size_t) (k * 3)] = (float) b.x;
                vw.bubbles[(size_t) (k * 3 + 1)] = (float) std::min (1.0, (double) b.n / std::max (1, b.len));
                vw.bubbles[(size_t) (k * 3 + 2)] = (float) b.size;
                ++k;
            }
            for (; k < NVB; ++k) vw.bubbles[(size_t) (k * 3 + 2)] = -1.0f;
        }

    private:
        static constexpr int kCtl = 32;

        struct Bubble { bool on = false; double ph = 0, f0 = 600, rise = 0.3, decay = 0.03, amp = 0.1, x = 0, size = 0.5; int n = 0, len = 1; sk::Pan pan; };

        void spawnBubble (double sizeBias, double ampK, double x, double el)
        {
            for (auto& b : bub)
            {
                if (b.on) continue;
                // radius 0.5 .. 8 mm; Minnaert: f = 3.26 / r (Hz, r in metres)
                const double u = sk::clampd (sizeBias + rng.bip() * 0.25, 0.0, 1.0);
                const double r = 0.0005 * std::pow (16.0, u);
                b.f0 = sk::clampd (3.26 / r, 300.0, 7000.0);
                b.rise = rng.range (0.6, 2.4);
                b.decay = 0.012 + 0.06 * u;
                b.len = (int) (b.decay * 6.0 * sr) + 32;
                b.amp = ampK * (0.4 + 0.6 * rng.uni()) * (0.6 + 0.6 * u) * 2.5;
                b.ph = 0.0; b.n = 0; b.x = x; b.size = u;
                const double az = x * 1.3;
                double gl, gr;
                sk::panGains (x * 0.9, gl, gr);
                spatial.place (b.pan, az, el, gl, gr);
                b.on = true;
                return;
            }
        }

        // Control rate: drifts, events, the creature's path.
        void control()
        {
            const double dt = kCtl / sr;
            for (int i = 0; i < 4; ++i) wobNow[(size_t) i] = wobDrift[(size_t) i].process (rng, kCtl);
            const double cur = current.process (rng, kCtl);
            pumpPh += dt * (0.08 + 0.12 * pressure + 0.05 * pumpDrift.process (rng, kCtl));
            if (pumpPh >= 1.0) pumpPh -= 1.0;
            pumpNow = 0.5 + 0.5 * sk::sin01 (pumpPh);
            const double cut = baseCut * (1.0 - pressure * 0.35 * pumpNow) * (1.0 + 0.2 * wobble * (wobNow[0] - 0.5));
            for (int c = 0; c < 2; ++c) { lpA[(size_t) c].lowpass (sr, cut, 0.6); lpB[(size_t) c].lowpass (sr, cut * 1.4, 0.7); }

            // bubbles: ambient, breathed by the input, or a splash through the surface
            const double ambientRate = bubbles * bubbles * 30.0 + (bubbles > 0.0 ? 0.5 : 0.0);
            if (rng.chance (ambientRate * dt)) spawnBubble (bubbleSize, 0.05 + 0.08 * bubbles, rng.bip(), rng.range (0.0, 0.9));
            if (breath && bubbles > 0.0)
            {
                const double br = std::min (1.0, breathLevel * 12.0);
                if (rng.chance (br * (8.0 + 70.0 * bubbles) * dt))
                    spawnBubble (bubbleSize * 0.8 + 0.1, 0.06 + 0.12 * bubbles * br, rng.range (-0.25, 0.25), rng.range (0.4, 1.0));
            }
            if ((lastSub < 0.5) != (submerge < 0.5) && lastSub >= 0.0) burst = 26;
            lastSub = submerge;
            if (burst > 0)
            {
                for (int i = 0; i < 3 && burst > 0; ++i, --burst)
                    spawnBubble (rng.range (0.2, 0.9), 0.16, rng.bip(), rng.range (0.0, 1.0));
            }

            // sonar
            sincePing += kCtl;
            if (pingNow || (sonar > 0.001 && sincePing > sonarEvery * sr))
            {
                pingT = 0; pingPh = 0.0; sincePing = 0; ++pings;
                pingNow = false;
                if (sonar <= 0.001) sonar = 0.0;
            }
            sonarLp.c = sk::lpCoef (2600.0 * std::exp (-sonarRange / 900.0), sr);

            // the creature: wanders round you with the current
            cAzBase += dt * (0.01 + 0.08 * currentAmt) * (cur - 0.3);
            cAz = sk::wrapPi (cAzBase + 0.6 * sk::sin01 (cAzBase * 0.37));
            cDist = creatureD * (0.8 + 0.4 * cur);
            cEl = 0.0;
            if (creature == 4)
            {
                // a ship crossing overhead, again and again
                shipPhase += dt / (10.0 + 30.0 * (1.0 - currentAmt));
                if (shipPhase >= 1.0) shipPhase -= 1.0;
                const double u = shipPhase * 2.0 - 1.0;                // -1 .. 1
                const double along = u * 6.0 * std::max (20.0, creatureD);
                const double up = std::max (2.0, depthM);
                cDist = std::sqrt (along * along + up * up);
                cAz = along < 0.0 ? -1.4 : 1.4;
                cEl = std::atan2 (up, std::abs (along));
            }
            const double horiz = cDist * std::cos (cEl);
            cDelayTgt = sk::clampd (cDist / 1480.0 * sr, 0.0, creatureRing.size - 8.0);
            cGain = creatureLv * std::pow (1.0 + cDist / 40.0, -0.7) * 4.0;
            cAir.c = sk::lpCoef (sk::clampd (9000.0 * std::exp (-cDist / 260.0), 500.0, 9000.0), sr);
            double gl, gr;
            sk::panGains (std::sin (cAz) * 0.9, gl, gr);
            spatial.place (cPanTgt, cAz, cEl, gl, gr);
            if (spatial.binaural()) objCreature.set (cAz, cEl, std::max (1.0, horiz));

            // when does it call?
            if (callT < 0)
            {
                nextCall -= dt;
                const bool answer = creature == 2 && onsetFlag && rng.chance (0.5);
                if (callNow || nextCall <= 0.0 || answer)
                {
                    callT = 0;
                    callLen = creature == 3 ? rng.range (0.6, 2.0) : (creature == 2 ? rng.range (2.5, 5.0) : rng.range (1.5, 4.0));
                    nextCall = rng.range (2.0, 9.0) * (creature == 3 ? 0.5 : 1.0);
                    whaleBase = rng.range (90.0, 420.0);
                    callNow = false;
                }
            }
            onsetFlag = false;
            if (creature == 4) callT = 0;   // the ship never stops
            spatial.place (panSpace, sk::wrapPi (cAzBase * 1.7 + 2.0), 0.0, 0.6, 0.6);
        }

        // The creature's voice (mono, before distance).
        double creatureVoice()
        {
            if (creature == 0 || creatureLv <= 0.0) return 0.0;
            if (creature == 4) return shipVoice();
            if (callT < 0) return 0.0;
            const double t = callT / sr;
            if (t > callLen) { callT = -1; return 0.0; }
            ++callT;
            const double env = std::sin (sk::pi * std::min (1.0, t / callLen));
            const double sm = env * env;

            if (feed && (creature == 1 || creature == 2))
            {
                // your own sound, pitched down and drawn out
                const double semis = creature == 2 ? -24.0 : -12.0;
                const double glide = (whaleDrift.process (rng) - 0.5) * 6.0;
                creatureSh[0].setCents ((semis + glide) * 100.0);
                creatureSh[1].setCents ((semis - 12.0 + glide) * 100.0);
                double s = creatureSh[0].process (inRing, 1.0);
                if (creature == 2) s += creatureSh[1].process (inRing, 1.0) * 0.8;
                return s * sm * 2.2;
            }

            if (creature == 1)
            {
                // whale song: a gliding moan with a formant and a soft second voice
                const double d = whaleDrift.process (rng);
                const double f = whaleBase * std::pow (2.0, (d - 0.5) * 1.6 + 0.4 * std::sin (t * 1.3));
                wPh += f / sr; wPh2 += f * 1.502 / sr;
                if (wPh >= 1.0) wPh -= 1.0;
                if (wPh2 >= 1.0) wPh2 -= 1.0;
                const double s = sk::sin01 (wPh + 0.2 * sk::sin01 (wPh2)) + 0.25 * sk::sin01 (wPh2);
                return s * sm * 0.35;
            }
            if (creature == 2)
            {
                // the Leviathan: a vast, slow growl
                const double f = 28.0 + 10.0 * std::sin (t * 0.7);
                wPh += f / sr; wPh2 += f * 2.0 / sr;
                if (wPh >= 1.0) wPh -= 1.0;
                if (wPh2 >= 1.0) wPh2 -= 1.0;
                const double rough = 1.0 + 0.5 * growlLp.process (rng.bip());
                const double s = (sk::sin01 (wPh) * 0.8 + sk::sin01 (wPh2) * 0.35) * rough + growlBp.process (rng.bip()) * 0.6;
                return s * sm * 0.6;
            }
            // dolphins: click trains and whistles
            double s = 0.0;
            if (rng.chance ((60.0 + 140.0 * env) / sr)) clickKick = rng.range (0.4, 1.0);
            s += clickHp.process (clickKick) * 1.2;
            clickKick = 0.0;
            const double wf = 6500.0 + 3500.0 * std::sin (t * 4.0 + whaleBase * 0.01);
            wPh += wf / sr;
            if (wPh >= 1.0) wPh -= 1.0;
            s += sk::sin01 (wPh) * sm * 0.12;
            return s * 0.6;
        }

        double shipVoice()
        {
            // propeller: noise chopped at the blade rate, a hull hum, cavitation fizz
            bladePh += 11.0 / sr;
            if (bladePh >= 1.0) bladePh -= 1.0;
            humPh += 52.0 / sr;
            if (humPh >= 1.0) humPh -= 1.0;
            const double chopEnv = 0.45 + 0.55 * std::pow (std::max (0.0, sk::sin01 (bladePh)), 2.0);
            const double nz = shipBp.process (rng.bip()) * chopEnv;
            const double hum = sk::sin01 (humPh) * 0.5 + sk::sin01 (humPh * 2.0) * 0.25;
            const double fizz = rng.chance (0.002) ? rng.bip() : 0.0;
            return (nz * 1.4 + hum * 0.6 + fizzHp.process (fizz) * 0.4) * 0.5;
        }

        // The place's own sounds (mono).
        double spaceVoice()
        {
            if (spaceAmt <= 0.0) return 0.0;
            double s = 0.0;
            switch (space)
            {
                case 0:   // open ocean: a slow wash
                    s = washLp.process (rng.bip()) * (0.4 + 0.6 * current.v) * 0.6;
                    break;
                case 1:   // kelp: rustle and shrimp snaps
                {
                    s = rustleBp.process (rng.bip()) * (0.15 + 0.3 * groanDrift.process (rng)) * 0.5;
                    if (rng.chance (25.0 / sr)) snapKick = rng.range (0.3, 1.0);
                    s += snapHp.process (snapKick) * 0.8;
                    snapKick = 0.0;
                    break;
                }
                case 2:   // the trench: a deep rumble
                    s = trenchLp.process (brown.process (rng.bip())) * 0.5;
                    break;
                case 3:   // sunken ship: hull groans and creaks
                {
                    const double g = groanDrift.process (rng);
                    if (++groanTick >= 256)
                    {
                        groanTick = 0;
                        groanBp.bandpass (sr, 70.0 + 260.0 * g, 18.0);
                    }
                    s = groanBp.process (rng.bip()) * (0.6 + 1.6 * g * g) * 0.9;
                    if (rng.chance (2.0 / sr))
                    {
                        auto& r = creak[(size_t) (creakNext++ % creak.size())];
                        const double hz = rng.range (400.0, 1600.0);
                        r.set (sr, hz, rng.range (0.08, 0.25), 1.0);
                        creakKick[(size_t) ((creakNext - 1) % creak.size())] = rng.range (0.1, 0.3) * std::sin (sk::twoPi * hz / sr) / std::max (1e-6, r.g);
                    }
                    break;
                }
                case 4:   // ice: cracks that ring
                {
                    if (rng.chance (1.5 / sr))
                    {
                        auto& r = creak[(size_t) (creakNext++ % creak.size())];
                        const double hz = rng.range (900.0, 3600.0);
                        r.set (sr, hz, rng.range (0.4, 1.4), 1.0);
                        creakKick[(size_t) ((creakNext - 1) % creak.size())] = rng.range (0.1, 0.25) * std::sin (sk::twoPi * hz / sr) / std::max (1e-6, r.g);
                    }
                    s = washLp.process (rng.bip()) * 0.15;
                    break;
                }
                default: break;
            }
            for (size_t i = 0; i < creak.size(); ++i) { s += creak[i].process (creakKick[i]); creakKick[i] = 0.0; }
            return s * spaceAmt * 2.0;
        }

        //======================================================================
        double sr = 48000.0;
        sk::Rng rng;
        int ctl = 0, holdoff = 0;
        std::array<float, kNumParams> last {};
        bool dirty = true, breath = true, feed = false, onsetFlag = false, pingNow = false, callNow = false;
        double submerge = 1, submergeNow = -1, lastSub = -1, depthM = 20, muffle = 0.6, pressure = 0.3, wobble = 0.35, tailS = 3, spaceAmt = 0.4;
        double bubbles = 0.35, bubbleSize = 0.45, sonar = 0, sonarEvery = 4, sonarRange = 150, creatureLv = 0.4, creatureD = 120;
        double currentAmt = 0.3, width = 0.8, dryAmt = 0, baseCut = 1000;
        int space = 0, creature = 1, burst = 0, pings = 0;

        sk::Env fastEnv, slowEnv, breathEnv;
        double breathLevel = 0.0;
        std::array<sk::Ring, 2> wob;
        std::array<sk::Drift, 4> wobDrift;
        std::array<double, 4> wobNow {};
        std::array<sk::Biquad, 2> lpA, lpB, body, shelf;
        sk::Drift current, pumpDrift, whaleDrift, groanDrift;
        double pumpPh = 0, pumpNow = 0;

        std::array<Bubble, NBUB> bub {};

        long long pingT = -1, sincePing = 0;
        double pingPh = 0;
        sk::Ring sonarRing;
        sk::Lp1 sonarLp;

        sk::Ring creatureRing, inRing;
        std::array<sk::Shifter, 2> creatureSh;
        double cDelay = 0, cDelayTgt = 0, cGain = 0, cAz = 0.8, cAzBase = 0.8, cDist = 120, cEl = 0, shipPhase = 0;
        sk::Lp1 cAir;
        sk::Pan cPan, cPanTgt, panL, panR, panSonar, panSpace;
        sk::BinObj objL, objR;
        sk::BinObj objCreature;
        long long callT = -1;
        double callLen = 3, nextCall = 2, whaleBase = 200, wPh = 0, wPh2 = 0, callLevel = 0, clickKick = 0;
        double bladePh = 0, humPh = 0;
        sk::Lp1 growlLp;
        sk::Biquad growlBp;
        sk::Biquad clickHp;
        sk::Biquad shipBp;
        sk::Biquad fizzHp;

        sk::Lp1 washLp;
        sk::Lp1 trenchLp;
        sk::Biquad rustleBp;
        sk::Biquad snapHp;
        sk::Biquad groanBp;
        sk::Brown brown;
        double snapKick = 0;
        int groanTick = 0, creakNext = 0;
        std::array<sk::Resonator, 6> creak;
        std::array<double, 6> creakKick {};

        sk::Fdn8 reverb;
        sk::Spatial spatial;
        sk::Bus bus, tailBus;
        sk::Limiter limiter;
        double outLevel = 0;
    };
}
