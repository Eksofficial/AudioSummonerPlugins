#pragma once

// Leviathan DSP: puts the input below the surface, where something lives.
// Everything down here is made of your sound: with no input the sea is still.
//
//   Water      - depth darkens and muffles (a falling low-pass, a water-body
//                resonance, the highs gone), Pressure Pump slowly squeezes
//                the level and tone like your ears under pressure, and
//                Refraction wobbles it through two drifting short delays.
//                Submerge crossfades from above the water to below.
//   Whale Song - whales sing your sound back from far away: stretched to a
//                quarter speed, an octave down, rising and falling in long
//                arcs, deep in the tail; another answers from the other side.
//   Undertow   - the current drags the sound under water: its pitch sags as it
//                pulls, and the whole image swirls slowly around you.
//   Siren      - a ghostly lure an octave above you (two shimmering voices),
//                drifting around you, mostly in the tail.
//   Sonar      - your sound rings a sonar ping, and its echoes come back from
//                the range you set (sound travels at 1480 m/s in water).
//   Creatures  - all of them voiced by your sound: the Drowned Choir (it
//                sings your sound back as a slow, wrong chord), the Leviathan
//                (two and three octaves down, growling), Whispers (your sound
//                backwards, breathy, circling you) or the Deep One (a vast
//                groan far below). Creature Answers: it repeats you a moment
//                later instead of shadowing you. Far away they arrive after
//                their time of flight.
//   Answers    - the creature listens for your phrases (a phrase ends when you
//                pause, or after 4 s of playing on). Answer sets how often it
//                replies (Always .. On Command, never leaving more than a few
//                phrases unanswered); the reply is your last phrase, played
//                back through its voice. CALL IT and CALL A WHALE use the last
//                phrase too, so they work when you are silent.
//   Encounter  - Lurking (it stays where you put it), Stalking (it closes in
//                while you play and drifts off when you stop) or World Serpent
//                (a whole cycle: dormant, stirring, rising, surfacing, coiling,
//                sinking). Coil makes it circle you with its body trailing
//                round you; Surge is the surfacing: the water pressure snaps
//                open, the mix ducks, the tail blooms.
//   Space      - the tail and the place, rung by your sound: the abyss (a
//                dark wash), kelp (clicks), the trench (rumble), a sunken
//                ship (the hull groans) or an ice cave (cracks that ring).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "LeviathanParams.h"
#include <array>

namespace lvt
{
    class Dsp
    {
    public:
        static constexpr int NWH = 2;

        struct View
        {
            float depth = 20, submerge = 1, pump = 0, level = 0, creatureCall = 0;
            float creatureAz = 0, creatureDist = 100, creatureEl = 0;
            int creature = 1, space = 0, pings = 0;
            float sincePing = 99, sonarRange = 150;
            std::array<float, NWH> whaleAz {}, whaleLevel {};
            float sirenAz = 0, sirenLevel = 0, swirl = 0, undertow = 0;
            float prox = 0, surge = 0;
            int stage = 0, encMode = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (auto& w : wob) w.init ((int) (0.03 * sr) + 8);
            creatureRing.init ((int) (1.2 * sr) + 64);
            srcRing.init ((int) (0.4 * sr) + 64);
            phraseBuf.assign ((size_t) ((int) (4.1 * sr) + 16), 0.0f);
            inRing.init ((int) (8.0 * sr));
            for (auto& w : whales) { w.bp.bandpass (sr, 520.0, 0.7); w.on = false; }
            for (auto& r : utRing) r.init ((int) (0.2 * sr));
            for (auto& u : utSh) u.setWindow (0.07 * sr);
            for (auto& sh : sirenSh) sh.setWindow (0.05 * sr);
            sirenHp.highpass (sr, 650.0, 0.7);
            sirenDrift.set (sr, 2.5); utDrift.set (sr, 2.0);
            presEnv.set (sr, 0.05, 2.5);
            sonarRing.init ((int) (1.0 * sr) + 64);
            reverb.prepare (sr, 2.6, 4242u);
            limiter.prepareBassSafe (sr);
            spatial.prepare (sr);
            objL.prepare (sr); objR.prepare (sr);
            objL.set (-0.52, 0.0, 2.0); objR.set (0.52, 0.0, 2.0);   // binaural: the stereo pair, at your ears
            objCreature.prepare (sr);
            for (auto& o : objBody) o.prepare (sr);
            fastEnv.set (sr, 0.002, 0.05);
            slowEnv.set (sr, 0.04, 0.4);
            breathEnv.set (sr, 0.01, 0.12);
            for (auto& d : wobDrift) d.set (sr, 1.1);
            current.set (sr, 6.0);
            pumpDrift.set (sr, 3.0);
            whaleDrift.set (sr, 0.9);
            groanDrift.set (sr, 1.6);
            for (auto& s : creatureSh) s.setWindow (0.09 * sr);
            for (auto& l : bodyAir) l.c = sk::lpCoef (3000.0, sr);
            for (auto& s : spaceSh) s.setWindow (0.12 * sr);
            whisperHp.highpass (sr, 1800.0, 0.7);
            choirLp.c = sk::lpCoef (3200.0, sr);
            pingBp.bandpass (sr, 1450.0, 40.0);
            growlLp.c = sk::lpCoef (30.0, sr);
            washLp.c = sk::lpCoef (700.0, sr);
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
            for (auto& o : objBody) o.reset();
            srcRing.clear();
            for (auto& w : whales) w.on = false;
            for (auto& r : utRing) r.clear();
            whaleNext = 3.0; swirlPh = 0.0;
            for (auto& f : lpA) f.reset();
            for (auto& f : lpB) f.reset();
            for (auto& f : body) f.reset();
            for (auto& f : shelf) f.reset();
            ctl = 0; pingT = -1; sincePing = 1e9; callT = -1; nextCall = 2.0; shipPhase = 0.0;
            submergeNow = -1.0;
            tNow = 0; phraseActive = false; phraseLen = 0; phraseClosed = false; replay = false; replayIdx = 0; callWait = 0;
            pendingReply = false; misses = 0; stage = 0; stageT = 0.0; prox = 0.0; proxS = 0.0; act = 0.0; surge = 0.0; surgeSlow = 0.0;
            orbit = 0.0; coilNow = 0.0; duck = 1.0; bloom = 1.0; callTail = 1.0; whaleNext = 3.0;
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
            if (c == cmdWhale) whaleNow = true;
            else if (c == cmdPing) pingNow = true;
            else if (c == cmdCall) callNow = true;
            else if (c == cmdRise) summonNow = true;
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
            whaleAmt   = v[pWhale] / 100.0;
            undertow   = v[pUndertow] / 100.0;
            siren      = v[pSiren] / 100.0;
            sonar      = v[pSonar] / 100.0;
            sonarEvery = v[pSonarRate];
            sonarRange = v[pSonarRange];
            creature   = std::max (0, std::min (4, (int) std::lround (v[pCreature])));
            creatureLv = v[pCreatureLevel] / 100.0;
            creatureD  = v[pCreatureDist];
            feed       = v[pCreatureFeed] > 0.5f;
            currentAmt = v[pCurrent] / 100.0;
            answerMode = std::max (0, std::min (4, (int) std::lround (v[pAnswer])));
            encMode    = std::max (0, std::min (2, (int) std::lround (v[pEncounter])));
            encTime    = v[pEncTime];
            coilAmt    = v[pCoil] / 100.0;
            surgeAmt   = v[pSurge] / 100.0;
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
            presence = std::min (1.0, presEnv.process (mono) * 10.0);   // is anything there? (swells and fades with your sound)
            const double fe = fastEnv.process (mono), se = slowEnv.process (mono);
            breathLevel = breathEnv.process (mono);
            if (holdoff > 0) --holdoff;
            if (holdoff <= 0 && fe > 0.006 && fe > se * 2.0) { onsetFlag = true; iceHit = true; holdoff = (int) (0.2 * sr); }

            lastMono = mono;
            ++tNow;
            trackPhrase();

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
                wet[c] = s * pumpG * 0.85 * duck;
            }
            // under water, sound is hard to place: narrower as you go down
            {
                const double w = width * (1.0 - 0.5 * std::log1p (depthM) / std::log1p (200.0));
                const double m = 0.5 * (wet[0] + wet[1]), sd = 0.5 * (wet[0] - wet[1]) * w;
                wet[0] = m + sd; wet[1] = m - sd;
            }

            // ---- undertow: the pitch sags as the current drags, and it swirls ----
            if (undertow > 0.001)
            {
                for (int c = 0; c < 2; ++c)
                {
                    utRing[(size_t) c].push (wet[c]);
                    const double dragged = utSh[(size_t) c].process (utRing[(size_t) c], 0.0);
                    wet[c] += (dragged - wet[c]) * std::min (1.0, undertow * 1.3);
                }
                const double cs = std::cos (swirlAng), sn = std::sin (swirlAng);
                const double a = wet[0], b = wet[1];
                const double sw = undertow;   // the swirl turns the stereo picture around you
                wet[0] = a * (1.0 - sw) + (a * cs - b * sn) * sw;
                wet[1] = b * (1.0 - sw) + (a * sn + b * cs) * sw;
            }

            double send = 0.5 * (wet[0] + wet[1]) * 0.7;

            // ---- whales, far away: your last phrase, drawn out slow, gliding ----
            for (auto& w : whales)
            {
                if (! w.on) continue;
                if (w.wait > 0) { --w.wait; continue; }
                const double u = (double) w.n / w.len;
                const double e = std::pow (std::sin (sk::pi * std::min (1.0, u)), 1.5);
                w.pos += w.rate * w.mod;                              // tape-style: the pitch glides with the read speed
                double y = 0.0;
                if (w.pos < phraseLen - 2)
                {
                    const int i0 = (int) w.pos; const double fr = w.pos - i0;
                    y = phraseBuf[(size_t) i0] * (1.0 - fr) + phraseBuf[(size_t) i0 + 1] * fr;
                }
                y = (w.bp.process (y) + 0.35 * y);
                y = w.air.process (y) * e * w.gain;
                bus.add (y * 0.5, w.pan);
                send += y * 1.6;
                w.lvl = std::max (w.lvl * 0.9995, std::abs (y));
                if (++w.n >= w.len) w.on = false;
            }

            // ---- the siren: an octave above, shimmering, drifting ----
            if (siren > 0.001)
            {
                const double d = 0.12 * sr;
                double y = sirenSh[0].process (inRing, d) + sirenSh[1].process (inRing, d + 0.013 * sr) * 0.8;
                y = sirenHp.process (y) * (0.6 + 0.4 * sk::sin01 (sirenShimmer));
                sirenShimmer += (0.25 + 0.2 * sirenNow) / sr; if (sirenShimmer >= 1.0) sirenShimmer -= 1.0;
                y *= siren * 0.9;
                bus.add (y * 0.45, panSiren);
                send += y * 1.4;
                sirenLvl = std::max (sirenLvl * 0.9995, std::abs (y));
            }

            // ---- sonar ----
            double ping = 0.0;
            if (pingT >= 0)
            {
                // your sound rings the sonar (a narrow, ringing band)
                const double t = pingT / sr;
                const double gate = t < 0.12 ? std::min (1.0, t * 400.0) * (1.0 - t / 0.12) : 0.0;
                ping = pingBp.process (mono * gate * 6.0) * sonar;
                if (++pingT > (long long) (2.5 * sr)) pingT = -1;
            }
            else pingBp.process (0.0);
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
            // its body: the voice trails round you, later and darker, as it coils
            if (coilNow > 0.02)
            {
                for (int k = 0; k < 3; ++k)
                {
                    const double off = (0.06 + 0.07 * k) * sr * (1.0 + 1.2 * coilNow);
                    double by = creatureRing.read (std::min ((double) creatureRing.size - 8.0, std::max (0.0, cDelay) + off));
                    by = bodyAir[(size_t) k].process (by) * cGain * coilNow * std::pow (0.6, k + 1);
                    if (bin) objBody[(size_t) k].process (by, 1.0, bus.earL, bus.earR);
                    else { sk::approach (bodyPan[(size_t) k], bodyPanTgt[(size_t) k], 0.002, bus.n); bus.add (by, bodyPan[(size_t) k]); }
                    send += by * 0.8;
                }
            }
            callLevel = 0.999 * callLevel + 0.001 * std::abs (cy);

            // ---- the place's own sounds ----
            const double sp = spaceVoice();
            bus.add (sp, panSpace);
            send += sp * 1.0;

            // ---- the tail ----
            double lines[8], rL = 0.0, rR = 0.0;
            reverb.processMulti (send * bloom, lines, rL, rR);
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
            for (int i = 0; i < NWH; ++i)
            {
                vw.whaleAz[(size_t) i] = (float) whales[(size_t) i].az;
                vw.whaleLevel[(size_t) i] = whales[(size_t) i].on ? (float) std::min (1.0, whales[(size_t) i].lvl * 12.0 + 0.15) : 0.0f;
            }
            vw.sirenAz = (float) sirenAz; vw.sirenLevel = (float) std::min (1.0, sirenLvl * 10.0 + (siren > 0.001 ? 0.1 : 0.0));
            vw.swirl = (float) swirlAng; vw.undertow = (float) undertow;
            vw.prox = (float) proxS; vw.surge = (float) surge; vw.stage = stage; vw.encMode = encMode;
        }

    private:
        static constexpr int kCtl = 32;

        struct Whale
        {
            bool on = false;
            int wait = 0, n = 0, len = 1;
            double pos = 0, rate = 0.5, mod = 1, gain = 1, az = 0, lvl = 0, c0 = 0, arc = 300, fall = 200;
            sk::Biquad bp; sk::Lp1 air; sk::Pan pan;
        };

        //----------------------------------------------------------------------
        // Phrases: what you played, kept so the creature and the whales can
        // sing it back even after you stop.
        void trackPhrase()
        {
            const double lvl = breathLevel;
            if (! phraseActive)
            {
                if (lvl > 0.004) { phraseActive = true; phraseStartT = lastActiveT = tNow; }
                return;
            }
            if (lvl > 0.002) lastActiveT = tNow;
            if (tNow - lastActiveT > (long long) (0.4 * sr) || tNow - phraseStartT > (long long) (3.9 * sr))
            {
                phraseActive = false;
                const long long endT = std::min (tNow, lastActiveT + (long long) (0.15 * sr));
                capture (std::max (phraseStartT - (long long) (0.05 * sr), endT - (long long) (3.9 * sr)), endT);
            }
        }

        // Copies [startT, endT) of the input into the phrase memory, levelled.
        void capture (long long startT, long long endT)
        {
            const int n = (int) std::min<long long> (endT - startT, (long long) phraseBuf.size() - 8);
            if (n < (int) (0.15 * sr)) return;
            double pk = 1e-6;
            for (int i = 0; i < n; ++i)
            {
                const float v = (float) inRing.readInt ((int) (tNow - startT - i));
                phraseBuf[(size_t) i] = v; pk = std::max (pk, (double) std::abs (v));
            }
            const double g = sk::clampd (0.25 / pk, 0.5, 6.0);
            const int fade = (int) (0.01 * sr);
            for (int i = 0; i < n; ++i)
            {
                const double f = std::min (1.0, std::min ((double) i, (double) (n - 1 - i)) / fade);
                phraseBuf[(size_t) i] = (float) (phraseBuf[(size_t) i] * g * f);
            }
            phraseLen = n;
            phraseClosed = true;
        }

        void captureRecent()   // nothing played yet: take the last moments
        {
            if (phraseLen < (int) (0.15 * sr)) capture (tNow - (long long) (2.5 * sr), tNow);
        }

        bool decideAnswer()
        {
            static const double p[4] = { 1.0, 0.75, 0.45, 0.2 };
            static const int force[4] = { 0, 2, 4, 8 };
            if (answerMode >= 4) return false;
            if (answerMode == 0 || rng.chance (p[answerMode]) || misses >= force[answerMode]) { misses = 0; return true; }
            ++misses;
            return false;
        }

        void startCall (bool reply, double waitS, double tail = 1.0)
        {
            callT = 0; callWait = (int) (waitS * sr); callTail = tail;
            replay = reply && phraseLen > 0;
            if (replay) callLen = phraseLen / sr + (creature == 3 ? 0.5 : tail);
            else callLen = creature == 3 ? rng.range (1.0, 2.5) : (creature == 2 ? rng.range (2.5, 5.0) : rng.range (2.0, 4.5));
            replayIdx = 0;
            for (auto& w : whisper) w.on = false;
        }

        void startWhale (Whale& w, double waitS, double az)
        {
            w.on = true; w.n = 0; w.wait = (int) (waitS * sr); w.pos = 0.0; w.mod = 1.0;
            w.rate = std::max (0.15, std::min (rng.range (0.4, 0.6), phraseLen / (3.0 * sr)));   // drawn out to 3 s or more
            w.len = (int) std::min (10.0 * sr, phraseLen / w.rate);
            w.c0 = rng.range (-300.0, 150.0);
            w.arc = rng.range (300.0, 800.0); w.fall = rng.range (100.0, 600.0);
            w.az = az;
            const double dist = rng.range (150.0, 450.0);
            w.gain = whaleAmt * 5.0 * std::pow (1.0 + dist / 60.0, -0.5);
            w.air.c = sk::lpCoef (sk::clampd (6000.0 * std::exp (-dist / 300.0), 900.0, 6000.0), sr);
            w.bp.bandpass (sr, rng.range (380.0, 800.0), 0.6);
            double gl, gr;
            sk::panGains (std::sin (az) * 0.9, gl, gr);
            spatial.place (w.pan, az, -0.1, gl, gr);
            w.lvl = 0.0;
        }

        void fireWhales()
        {
            captureRecent();
            if (phraseLen < (int) (0.15 * sr)) return;
            const double az = rng.range (-2.6, 2.6);
            startWhale (whales[0], 0.0, az);
            if (rng.chance (0.85)) startWhale (whales[1], rng.range (1.2, 3.0), sk::wrapPi (az + sk::pi * rng.range (0.6, 1.0)));
            else whales[1].on = false;
            whaleNext = rng.range (5.0, 12.0) / (0.4 + whaleAmt);
        }

        // The encounter: where the creature is in its approach.
        void enterStage (int st)
        {
            stage = st; stageT = 0.0;
            if (st == 3)   // it breaks the surface: the roar, and the water gives way
            {
                surge = 1.0; surgeSlow = 1.0;
                captureRecent();
                startCall (true, 0.0, 2.5);
            }
        }

        void encounter (double dt)
        {
            act = sk::clampd (act + (presence > 0.05 ? dt / 2.0 : -dt / 12.0), 0.0, 1.0);
            double tgt = 0.0, coilF = 1.0, tau = 1.2;
            if (encMode == 1) { tgt = 0.8 * act; tau = 5.0; }
            else if (encMode == 2)
            {
                static const double dur[6] = { 0.0, 0.15, 0.25, 0.08, 0.27, 0.25 };
                static const double from[6] = { 0.0, 0.0, 0.3, 0.85, 1.0, 0.85 };
                static const double to[6]   = { 0.0, 0.3, 0.85, 1.0, 0.85, 0.0 };
                static const double cf[6]   = { 0.05, 0.1, 0.3, 0.6, 1.0, 0.2 };
                stageT += dt;
                if (stage == 0)
                {
                    if (summonNow || (act > 0.7 && stageT > 0.2 * encTime)) enterStage (1);
                }
                else
                {
                    const double len = stage == 3 ? std::max (2.5, dur[3] * encTime) : dur[stage] * encTime;
                    const double u = std::min (1.0, stageT / len);
                    const double e = u * u * (3.0 - 2.0 * u);
                    tgt = from[stage] + (to[stage] - from[stage]) * e;
                    if (stageT >= len) { if (stage == 5) { stage = 0; stageT = 0.0; } else enterStage (stage + 1); }
                }
                summonNow = false;
                coilF = cf[stage]; tau = 0.6;
            }
            else { stage = 0; stageT = 0.0; }
            if (encMode != 2) { if (summonNow) callNow = true; summonNow = false; }

            proxS += (tgt - proxS) * std::min (1.0, dt / tau);
            coilNow += (coilAmt * coilF - coilNow) * std::min (1.0, dt / 1.0);
            orbit = sk::wrapPi (orbit + dt * coilNow * (0.25 + 1.6 * coilNow));
            surge *= std::exp (-dt / 1.2); surgeSlow *= std::exp (-dt / 3.5);
            const double sa = surgeAmt;
            duck = 1.0 - 0.5 * sa * surge;
            bloom = 1.0 + 2.5 * sa * surgeSlow;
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

            encounter (dt);

            const double cut = baseCut * (1.0 - pressure * 0.35 * pumpNow) * (1.0 + 0.2 * wobble * (wobNow[0] - 0.5))
                             * (1.0 - 0.3 * proxS * surgeAmt) * (1.0 + 0.9 * surge * surgeAmt);
            for (int c = 0; c < 2; ++c) { lpA[(size_t) c].lowpass (sr, cut, 0.6); lpB[(size_t) c].lowpass (sr, cut * 1.4, 0.7); }

            lastSub = submerge;

            // a phrase of yours just ended: the whales may take it up, the creature may answer it
            const bool inCall = callT >= 0;
            if (phraseClosed)
            {
                phraseClosed = false;
                if (whaleAmt > 0.001 && whaleNext <= 0.0 && ! whales[0].on) fireWhales();
                if (feed && creature != 0 && creatureLv > 0.0 && decideAnswer())
                {
                    if (inCall) pendingReply = true;
                    else startCall (true, rng.range (0.1, 0.6));
                }
            }
            whaleNext -= dt;
            if (whaleNow) { whaleNow = false; fireWhales(); }
            for (auto& w : whales)
                if (w.on && w.wait <= 0)
                {
                    const double u = (double) w.n / w.len;
                    const double cents = w.c0 + w.arc * std::sin (sk::pi * u) - w.fall * u + 40.0 * (whaleDrift.process (rng, kCtl) - 0.5);
                    w.mod = std::pow (2.0, cents / 1200.0);
                }

            // the undertow: how hard the current drags, and the swirl
            if (undertow > 0.001)
            {
                const double drag = utDrift.process (rng, kCtl);
                const double cents = -undertow * (40.0 + 220.0 * drag * drag);
                utSh[0].setCents (cents); utSh[1].setCents (cents * 1.04 - 6.0);
                swirlAng = sk::wrapPi (swirlAng + dt * (0.15 + 0.6 * drag) * undertow * (0.5 + currentAmt));
            }

            // the siren drifts round you
            if (siren > 0.001)
            {
                sirenNow = sirenDrift.process (rng, kCtl);
                sirenSh[0].setCents (1200.0 + 14.0 * (sirenNow - 0.5));
                sirenSh[1].setCents (1200.0 - 9.0 + 10.0 * (0.5 - sirenNow));
                sirenAz = sk::wrapPi (sirenAz + dt * 0.12 * (sirenNow - 0.35));
                double gl, gr;
                sk::panGains (std::sin (sirenAz) * 0.8, gl, gr);
                spatial.place (panSiren, sirenAz, 0.35, gl, gr);
            }

            // sonar
            sincePing += kCtl;
            if (pingNow || (sonar > 0.001 && sincePing > sonarEvery * sr && presence > 0.03))
            {
                pingT = 0; pingPh = 0.0; sincePing = 0; ++pings;
                pingNow = false;
                if (sonar <= 0.001) sonar = 0.0;
            }
            sonarLp.c = sk::lpCoef (2600.0 * std::exp (-sonarRange / 900.0), sr);

            // the creature: wanders round you with the current, circles when it coils, closes in as it rises
            cAzBase += dt * (0.01 + 0.08 * currentAmt) * (cur - 0.3);
            cAz = sk::wrapPi (cAzBase + 0.6 * sk::sin01 (cAzBase * 0.37) + orbit);
            cDist = std::max (6.0, creatureD * (0.8 + 0.4 * cur) * (1.0 - 0.85 * proxS) * (1.0 + 0.15 * coilNow * std::sin (orbit * 0.5)));
            cEl = (creature == 4 ? -0.9 : 0.0) * (1.0 - 0.8 * proxS);   // the Deep One is far below you
            const double horiz = cDist * std::cos (cEl);
            cDelayTgt = sk::clampd (cDist / 1480.0 * sr, 0.0, creatureRing.size - 8.0 - 0.5 * sr);
            cGain = creatureLv * std::pow (1.0 + cDist / 60.0, -0.6) * 5.0 * (1.0 + 1.5 * surgeAmt * surge);
            const double airHz = sk::clampd (9000.0 * std::exp (-cDist / 400.0), 900.0, 9000.0);
            cAir.c = sk::lpCoef (airHz, sr);
            double gl, gr;
            sk::panGains (std::sin (cAz) * 0.9, gl, gr);
            spatial.place (cPanTgt, cAz, cEl, gl, gr);
            if (spatial.binaural()) objCreature.set (cAz, cEl, std::max (1.0, horiz));
            for (int k = 0; k < 3; ++k)
            {
                const double az = sk::wrapPi (cAz - (k + 1) * (0.5 + 0.5 * coilNow));
                double bl, br;
                sk::panGains (std::sin (az) * 0.9, bl, br);
                spatial.place (bodyPanTgt[(size_t) k], az, cEl, bl, br);
                bodyAir[(size_t) k].c = sk::lpCoef (std::max (500.0, airHz * std::pow (0.65, k + 1)), sr);
                if (spatial.binaural()) objBody[(size_t) k].set (az, cEl, std::max (1.0, horiz * (1.0 + 0.25 * (k + 1))));
            }

            // calls: a queued reply, a command, or (when it replies live) a fresh onset
            if (callT < 0 && pendingReply) { pendingReply = false; startCall (true, 0.2); }
            if (! feed && callT < 0 && onsetFlag && creature != 0 && creatureLv > 0.0 && decideAnswer()) startCall (false, 0.0);
            if (callNow) { callNow = false; captureRecent(); startCall (true, 0.0); }
            onsetFlag = false;
            spatial.place (panSpace, sk::wrapPi (cAzBase * 1.7 + 2.0), 0.0, 0.6, 0.6);
        }

        // The creature's voice (mono, before distance), made of your sound.
        double creatureVoice()
        {
            // the source it sings: your last phrase (it replies) or your live sound (it shadows you)
            const bool live = callT >= 0 && callWait <= 0;
            if (callT >= 0 && callWait > 0) --callWait;
            double sv = 0.0;
            if (live) { if (replay) { if (replayIdx < phraseLen) sv = phraseBuf[(size_t) replayIdx++]; } else sv = lastMono; }
            srcRing.push (sv);
            if (callT >= 0 && (creature == 0 || creatureLv <= 0.0)) { callT = -1; return 0.0; }
            if (! live) return 0.0;
            const double t = callT / sr;
            if (t > callLen) { callT = -1; return 0.0; }
            ++callT;
            auto ss = [] (double x) { x = sk::clampd (x, 0.0, 1.0); return x * x * (3.0 - 2.0 * x); };
            const double sm = replay ? ss (t / 0.25) * ss ((callLen - t) / (creature == 3 ? 0.5 : callTail))
                                     : std::pow (std::sin (sk::pi * std::min (1.0, t / callLen)), 2.0);
            const double drift = (whaleDrift.process (rng) - 0.5);

            switch (creature)
            {
                case 1:   // the Drowned Choir: your sound as a slow, wrong chord
                {
                    creatureSh[0].setCents (-1200.0 + drift * 60.0);
                    creatureSh[1].setCents (-500.0 - drift * 45.0);
                    creatureSh[2].setCents (600.0 + drift * 80.0);   // a tritone above: it never resolves
                    double s = 0.0;
                    for (int k = 0; k < 3; ++k) s += creatureSh[(size_t) k].process (srcRing, 1.0);
                    return choirLp.process (s) * sm * 1.6;
                }
                case 2:   // the Leviathan: one, two and three octaves down, growling
                {
                    creatureSh[0].setCents (-2400.0 + drift * 150.0);
                    creatureSh[1].setCents (-3600.0 + drift * 150.0);
                    creatureSh[2].setCents (-1200.0 + drift * 100.0);   // the part you can hear on small speakers
                    double s = creatureSh[0].process (srcRing, 1.0) + creatureSh[1].process (srcRing, 1.0) * 0.8
                             + creatureSh[2].process (srcRing, 1.0) * 0.6;
                    const double rough = 1.0 + 0.6 * sk::clampd (growlLp.process (rng.bip()) * 12.0, -1.5, 1.5);
                    s = std::tanh (s * 3.0 * rough) * 0.6;
                    return s * sm * 2.0;
                }
                case 3:   // Whispers: your sound backwards, breathy, circling you
                {
                    if (--whisperNext <= 0)
                    {
                        whisperNext = (int) (rng.range (0.04, 0.12) * sr);
                        for (auto& w : whisper)
                            if (! w.on)
                            {
                                w.on = true; w.n = 0; w.len = (int) (rng.range (0.08, 0.22) * sr);
                                w.from = replay ? rng.range (0.1, 1.0) * phraseLen : rng.range (0.05, 1.2) * sr;
                                break;
                            }
                    }
                    double s = 0.0;
                    for (auto& w : whisper)
                    {
                        if (! w.on) continue;
                        const double u = (double) w.n / w.len;
                        if (replay)
                        {
                            const int i = (int) (w.from - (double) w.n);   // read backwards through the phrase
                            if (i > 0 && i < phraseLen) s += phraseBuf[(size_t) i] * sk::hann01 (u);
                        }
                        else s += inRing.read (std::min (inRing.size - 4.0, w.from + (double) w.n)) * sk::hann01 (u);
                        if (++w.n >= w.len) w.on = false;
                    }
                    return whisperHp.process (s) * sm * 2.4;
                }
                default:  // the Deep One: a vast groan far below, swelling with your sound
                {
                    creatureSh[0].setCents (-3600.0 + drift * 300.0);
                    double s = creatureSh[0].process (srcRing, 1.0);
                    if (++groanTick2 >= 256)
                    {
                        groanTick2 = 0;
                        growlBp.bandpass (sr, 40.0 + 60.0 * groanDrift.process (rng), 6.0);
                    }
                    s = growlBp.process (std::tanh (s * 4.0)) * 1.6 + s * 0.6;
                    return s * sm * 2.2;
                }
            }
        }

        // The place, rung by your sound (mono).
        double spaceVoice()
        {
            if (spaceAmt <= 0.0) return 0.0;
            const double in = inRing.read (0.0);
            double s = 0.0;
            switch (space)
            {
                case 0:   // the abyss: your sound an octave down, smeared dark
                    spaceSh[0].setCents (-1200.0);
                    s = washLp.process (spaceSh[0].process (inRing, 1.0)) * 1.6;
                    break;
                case 1:   // kelp: little clicks cut from your sound
                {
                    if (presence > 0.02 && rng.chance (30.0 * presence / sr))
                        for (auto& w : clicks)
                            if (! w.on) { w.on = true; w.n = 0; w.len = (int) (rng.range (0.004, 0.012) * sr); w.from = rng.range (0.01, 2.0) * sr; break; }
                    for (auto& w : clicks)
                    {
                        if (! w.on) continue;
                        s += snapHp.process (inRing.read (w.from - w.n)) * std::exp (-(double) w.n / (0.002 * sr));
                        if (++w.n >= w.len) w.on = false;
                    }
                    s *= 3.0;
                    break;
                }
                case 2:   // the trench: your sound two octaves down, a rumble
                    spaceSh[0].setCents (-2400.0);
                    s = trenchLp.process (spaceSh[0].process (inRing, 1.0)) * 2.4;
                    break;
                case 3:   // sunken ship: your sound makes the hull groan
                {
                    const double g = groanDrift.process (rng);
                    if (++groanTick >= 256)
                    {
                        groanTick = 0;
                        groanBp.bandpass (sr, 70.0 + 260.0 * g, 18.0);
                    }
                    s = groanBp.process (in) * (1.0 + 2.0 * g * g) * 1.4;
                    break;
                }
                case 4:   // ice: each hit cracks the ice and it rings
                {
                    if (iceHit)
                    {
                        auto& r = creak[(size_t) (creakNext++ % creak.size())];
                        const double hz = rng.range (900.0, 3600.0);
                        r.set (sr, hz, rng.range (0.4, 1.4), 1.0);
                        creakKick[(size_t) ((creakNext - 1) % creak.size())] = rng.range (0.1, 0.25) * std::sin (sk::twoPi * hz / sr) / std::max (1e-6, r.g);
                    }
                    spaceSh[0].setCents (1200.0);
                    s = spaceSh[0].process (inRing, 1.0) * 0.25;
                    break;
                }
                default: break;
            }
            iceHit = false;
            for (size_t i = 0; i < creak.size(); ++i) { s += creak[i].process (creakKick[i]); creakKick[i] = 0.0; }
            return s * spaceAmt;
        }

        //======================================================================
        double sr = 48000.0;
        sk::Rng rng;
        int ctl = 0, holdoff = 0;
        std::array<float, kNumParams> last {};
        bool dirty = true, feed = false, onsetFlag = false, pingNow = false, callNow = false, whaleNow = false;
        double submerge = 1, submergeNow = -1, lastSub = -1, depthM = 20, muffle = 0.6, pressure = 0.3, wobble = 0.35, tailS = 3, spaceAmt = 0.4;
        double whaleAmt = 0.3, undertow = 0, siren = 0, whaleNext = 3, swirlAng = 0, swirlPh = 0, sirenAz = 0.6, sirenNow = 0.5, sirenShimmer = 0, sirenLvl = 0, sonar = 0, sonarEvery = 4, sonarRange = 150, creatureLv = 0.4, creatureD = 120;
        double currentAmt = 0.3, width = 0.8, dryAmt = 0, baseCut = 1000;
        int space = 0, creature = 1, pings = 0;

        sk::Env fastEnv, slowEnv, breathEnv;
        double breathLevel = 0.0;
        std::array<sk::Ring, 2> wob;
        std::array<sk::Drift, 4> wobDrift;
        std::array<double, 4> wobNow {};
        std::array<sk::Biquad, 2> lpA, lpB, body, shelf;
        sk::Drift current, pumpDrift, whaleDrift, groanDrift;
        double pumpPh = 0, pumpNow = 0;

        std::array<Whale, NWH> whales {};
        std::array<sk::Ring, 2> utRing;
        std::array<sk::Shifter, 2> utSh, sirenSh;
        sk::Biquad sirenHp;
        sk::Drift sirenDrift, utDrift;
        sk::Pan panSiren;

        long long pingT = -1, sincePing = 0;
        double pingPh = 0;
        sk::Ring sonarRing;
        sk::Lp1 sonarLp;

        // phrases, calls and the encounter
        sk::Ring srcRing;
        std::vector<float> phraseBuf;
        int phraseLen = 0, answerMode = 1, encMode = 0, replayIdx = 0, callWait = 0, misses = 0, stage = 0;
        long long tNow = 0, phraseStartT = 0, lastActiveT = 0;
        bool phraseActive = false, phraseClosed = false, replay = false, pendingReply = false, summonNow = false;
        double lastMono = 0.0, callTail = 1.0, encTime = 40.0, coilAmt = 0.0, surgeAmt = 0.6;
        double stageT = 0.0, prox = 0.0, proxS = 0.0, act = 0.0, surge = 0.0, surgeSlow = 0.0, orbit = 0.0, coilNow = 0.0, duck = 1.0, bloom = 1.0;
        std::array<sk::BinObj, 3> objBody;
        std::array<sk::Pan, 3> bodyPan, bodyPanTgt;
        std::array<sk::Lp1, 3> bodyAir;

        sk::Ring creatureRing, inRing;
        std::array<sk::Shifter, 3> creatureSh;
        std::array<sk::Shifter, 1> spaceSh;
        struct Snip { bool on = false; int n = 0, len = 1; double from = 0; };
        std::array<Snip, 8> whisper {}, clicks {};
        int whisperNext = 0, groanTick2 = 0;
        bool iceHit = false;
        double presence = 0.0;
        sk::Env presEnv;
        sk::Biquad whisperHp, pingBp;
        sk::Lp1 choirLp;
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
