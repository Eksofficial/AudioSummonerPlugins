#pragma once

// Thalassa DSP: the sea around you, and the sounds that cross it to reach you.
//
//   The place    - your input is a source in the water. Range, Source Depth,
//                  Listener Depth and Seabed give it real paths: the direct
//                  one, a surface echo (inverted), a seabed echo and a double
//                  bounce, each with its own delay. Absorption follows the
//                  Thorp curve (highs go first, with range and murk), the
//                  level follows spherical-then-cylindrical spreading, and
//                  the Channel (sound channel) smears far sounds into a long,
//                  hollow tail. Waver moves the paths slowly (internal waves).
//   The bed      - synthesised ambience, no input needed: ocean (low rumble,
//                  shipping hum, surface hiss), ships on slow passes (engine
//                  harmonics, propeller cavitation, Doppler), ice (stick-slip
//                  creaks, falling cracking chirps), vents (throbbing rumble,
//                  hiss), snapping-shrimp crackle, far-off sonar with echoes,
//                  and bubbles (Minnaert resonances, from your hits and by
//                  themselves).
//   The deep     - creatures called from far away: your own recordings (memory
//                  slots, saved with the session) and four built-in voices that
//                  are not quite real (groan, knock, swell, wail). Each call
//                  gets its own distance, depth, direction and travel time and
//                  goes through the same water, so the distance does the work.
//   Perspective  - open water; a swimmer at the waterline; inside a steel hull;
//                  a diver's helmet with breath.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "ThalassaParams.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <vector>

namespace tha
{
    //==========================================================================
    // Water physics (plain functions, tested on their own).
    namespace water
    {
        constexpr double kSound = 1500.0;       // m/s
        constexpr double kAbsBoost = 6.0;       // absorption is exaggerated so distance is heard (tune by ear)
        constexpr double kLossScale = 0.5;      // spreading loss is halved so far sounds stay audible

        // Thorp absorption in dB per km, f in kHz.
        inline double thorp (double fkHz)
        {
            const double f2 = fkHz * fkHz;
            return 0.11 * f2 / (1.0 + f2) + 44.0 * f2 / (4100.0 + f2) + 2.75e-4 * f2 + 0.003;
        }

        // The frequency where the absorption over 'metres' reaches 3 dB.
        inline double absorptionHz (double metres, double sr)
        {
            const double km = std::max (metres, 1.0) / 1000.0;
            double lo = 0.05, hi = sr * 0.45 / 1000.0;
            if (thorp (hi) * km < 3.0) return hi * 1000.0;
            if (thorp (lo) * km > 3.0) return lo * 1000.0;
            for (int i = 0; i < 28; ++i)
            {
                const double mid = std::sqrt (lo * hi);
                if (thorp (mid) * km > 3.0) hi = mid; else lo = mid;
            }
            return hi * 1000.0;
        }

        // Spreading loss in dB: spherical to the seabed depth, cylindrical beyond (scaled).
        inline double spreadDb (double r, double seabed)
        {
            r = std::max (r, 10.0);
            seabed = std::max (seabed, 30.0);
            double s = 20.0 * std::log10 (r / 10.0);
            if (r > seabed) s = 20.0 * std::log10 (seabed / 10.0) + 10.0 * std::log10 (r / seabed);
            return s * kLossScale;
        }

        // Extra path length of the surface / seabed reflections (metres) over the direct path.
        inline double pathLength (double range, double dz) { return std::sqrt (range * range + dz * dz); }
    }

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr int SLOTS = 12, CSLOTS = 8, NV = 8, NBUB = 40;   // slots 0-7: creature recordings, 8-11: ambience loops
        static constexpr double kMaxSeconds = 15.0;

        struct Blip { bool on = false, arriving = false; float az = 0, range = 0, age = 0, level = 0; int kind = 0; };

        struct View
        {
            bool shipOn = false;
            int memVersion = 0, calls = 0, pings = 0, cracks = 0, perspective = 0;
            float level = 0, shipAz = 0, shipRange = 0, shipLevel = 0;
            float pingAge = 99.0f, callAge = 99.0f, crackAge = 99.0f, bubbleLevel = 0, ventLevel = 0, iceLevel = 0, head = 0, breath = 0;
            float range = 800, srcDepth = 200, lisDepth = 120, seabed = 1500, creatureRange = 5000, cutoff = 18000;
            bool anyRecording = false;
            std::array<Blip, NV> blips {};
            std::array<float, SLOTS> slotLen {};
            std::array<int, SLOTS> slotFlag {};
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            isr = 1.0 / sr;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            for (int c = 0; c < 2; ++c) inRing[(size_t) c].init ((int) (2.2 * sr));
            for (auto& v : voices) v.ring.init ((int) (2.2 * sr));
            echoRing.init ((int) (4.0 * sr));
            airRing.init ((int) (0.01 * sr) + 8);
            reverb.prepare (sr, 2.5, 777331u);
            hullVerb.prepare (sr, 0.6, 4321u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            wavDrift.set (sr, 0.9);
            for (auto& d : drift) d.set (sr, 2.5);
            headDrift.set (sr, 5.0);
            envFast.set (sr, 0.0008, 0.03);
            envSlow.set (sr, 0.03, 0.4);
            setupFilters();
            rng.seed (90210u);
            reset();
        }

        void reset()
        {
            for (auto& r : inRing) r.clear();
            for (auto& v : voices) { v.on = false; v.ring.clear(); }
            echoRing.clear(); airRing.clear();
            reverb.reset(); hullVerb.reset(); limiter.reset();
            for (auto& b : bubIn.b) b.on = false;
            for (auto& p : bubAmb) for (auto& b : p.b) b.on = false;
            for (auto& b : burstAmb) b.left = 0;
            for (auto& l : loops) { l.pos = 0; l.started = false; }
            for (auto& c : creaks) c.on = false;
            for (auto& c : cracks) c.on = false;
            for (auto& p : pings) p.on = false;
            for (auto& r : hullRes) r.reset();
            for (auto& r : crackRes) for (auto& x : r) x.reset();
            ship = Ship {}; ship.wait = 2.0;
            nextCall = 3.0; nextPing = 6.0; nextCreak = 3.0; nextGroan = 5.0; answerTimer = -1.0;
            breathT = 0.0; holdoff = 0; oceanLvl = 0.0;
            for (int i = 0; i < sk::MaxV; ++i) for (int k = 0; k < 2; ++k) { hullLp[(size_t) i][(size_t) k].reset(); helmet[(size_t) i][(size_t) k].reset(); }
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); dirty = true; }
        }

        void regenerate (unsigned int newSeed) { rng.seed (newSeed); }

        void command (int c)
        {
            if (c == cmdCall) callNow = true;
            else if (c == cmdPing) pingNow = true;
            else if (c == cmdForget) { for (size_t i = 0; i < mMeta.size(); ++i) mMeta[i] = 0.0f; ++memVersion; }
        }

        // ---- your recordings (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool) {}
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
                mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            }
            for (auto& v : voices) if (v.on && v.kind == 0) v.on = false;
            ++memVersion;
        }
        int loadedSlots() const
        {
            int n = 0;
            for (int s = 0; s < CSLOTS; ++s) if (slotLen (s) > 64) ++n;
            return n;
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            range     = v[pRange];
            srcDepth  = v[pSrcDepth];
            lisDepth  = v[pListenDepth];
            seabed    = std::max ((double) v[pSeabed], std::max (srcDepth, lisDepth) + 5.0);
            persp     = std::max (0, std::min (3, (int) std::lround (v[pPerspective])));
            channel   = v[pChannel] / 100.0;
            murk      = v[pMurk] / 100.0;
            surface   = v[pSurface] / 100.0;
            waver     = v[pWaver] / 100.0;
            bubbles   = v[pBubbles] / 100.0;
            enclose   = v[pEnclosure] / 100.0;
            bedLv     = v[pBed] / 100.0;
            shipLv    = v[pShip] / 100.0;
            iceLv     = v[pIce] / 100.0;
            ventLv    = v[pVent] / 100.0;
            crackLv   = v[pCrackle] / 100.0;
            sonarLv   = v[pSonar] / 100.0;
            loopLv    = v[pLoops] / 100.0;
            recLv     = v[pRecordings] / 100.0;
            fantLv    = v[pFantastical] / 100.0;
            cRange    = v[pCreatureRange];
            gap       = v[pGap];
            sizeSt    = v[pSize];
            trigger   = std::max (0, std::min (2, (int) std::lround (v[pTrigger])));
            travel    = v[pTravel] / 100.0;
            inputLv   = v[pInput] / 100.0;
            dryLv     = v[pDry] / 100.0;
            width     = v[pWidth] / 100.0;
            outGain   = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            // the input's water: geometry, absorption, level
            const double dzD = srcDepth - lisDepth;
            const double dDirect = water::pathLength (range, dzD);
            const double dSurf = water::pathLength (range, srcDepth + lisDepth);
            const double dBot = water::pathLength (range, 2.0 * seabed - srcDepth - lisDepth);
            const double dSB = water::pathLength (range, 2.0 * seabed + srcDepth - lisDepth - 0.0);
            tauS = std::min (1.9, (dSurf - dDirect) / water::kSound);
            tauB = std::min (1.9, (dBot - dDirect) / water::kSound);
            tauSB = std::min (1.95, (dSB - dDirect) / water::kSound);
            cS = -(1.0 - 0.7 * surface) * 0.75;
            cB = 0.42 * (1.0 - 0.5 * murk);
            cSB = -cS * cB * 0.9;
            const double eff = range * water::kAbsBoost * (1.0 + 3.0 * murk) * (1.0 + 0.6 * channel);
            inCut = clampCut (water::absorptionHz (eff, sr));
            inPath[0].setCut (sr, inCut); inPath[1].setCut (sr, inCut);
            inGain = sk::dbToLin (14.0 - water::spreadDb (dDirect, seabed)) * inputLv;
            rangeF = sk::clampd (std::log10 (range / 10.0) / 3.2, 0.0, 1.0);
            // the water's tail
            reverb.set (0.8 + 1.5 * rangeF, 0.9 + 6.0 * channel * (0.4 + 0.6 * rangeF) + 1.4 * murk, 3000.0 * (1.0 - 0.6 * murk) + 600.0, 1.0 + channel);
            revSend = (0.08 + 0.55 * channel + 0.25 * murk) * (0.25 + 0.75 * rangeF);
            hullVerb.set (0.5, 0.7 + 0.8 * enclose, 2600.0, 0.5);
            spatial.bed (bedL, -1, 1.0, 0.0);
            spatial.bed (bedR, 1, 0.0, 1.0);
            spatial.place (centre, 0.0, 0.0, 0.7071, 0.7071);
            spatial.place (hullPan, 0.0, 0.0, 0.7071, 0.7071);
            spatial.placePan (ventPan, -2.4, 0.0, -0.7);
            setupFilters();
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double mono = 0.5 * (inL + inR);
            const double fe = envFast.process (mono), se = envSlow.process (mono);
            if (holdoff > 0) --holdoff;
            const bool onset = holdoff <= 0 && fe > 0.012 && fe > se * 2.2;
            if (onset) holdoff = (int) (0.1 * sr);
            const double hitAmt = onset ? std::min (1.0, fe * 6.0) : 0.0;
            time += isr;

            spatial.begin (bus);
            spatial.begin (tailBus);
            double send = 0.0;

            // ---- slow control: head, wavers, scheduling (once per sample, cheap) ----
            const double wv = (wavDrift.process (rng) - 0.5) * 2.0;
            updateHead();
            schedule (onset);

            // ---- the input in the water ----
            if (bubbles > 0.0 && onset) for (int i = 0, n = 1 + (int) (bubbles * 4.0 * hitAmt); i < n; ++i) spawnBubble (bubIn, 0.4 * hitAmt * bubbles);
            const double bIn = bubIn.process (sr, rng) * 0.5;
            double y[2];
            const double x2[2] = { inL * inputLv + bIn, inR * inputLv + bIn };
            const double dMod = waver * 0.003 * sr * wv;
            for (int c = 0; c < 2; ++c)
            {
                auto& r = inRing[(size_t) c];
                r.push (x2[c]);
                dDir = slew (dDir, 24.0 + dMod * 0.12);
                dS = slew (dS, 24.0 + tauS * sr + dMod);
                dB = slew (dB, 24.0 + tauB * sr + dMod * 0.8);
                dSB2 = slew (dSB2, 24.0 + tauSB * sr + dMod);
                double s = r.read (dDir);
                s += inSurfLp[(size_t) c].process (r.read (dS)) * cS;
                s += inBotLp[(size_t) c].process (r.read (dB)) * cB;
                s += inBotLp[(size_t) c].process (r.read (dSB2)) * cSB * 0.5;
                y[c] = inPath[(size_t) c].process (s) * inGain;
            }
            {
                const double m = 0.5 * (y[0] + y[1]), sd = 0.5 * (y[0] - y[1]);
                y[0] = m + sd * width; y[1] = m - sd * width;
            }
            bus.add (y[0], bedL);
            bus.add (y[1], bedR);
            send += (y[0] + y[1]) * 0.5 * revSend;

            // ---- the bed ----
            bedProcess (send);

            // ---- your ambience loops ----
            loopsProcess (send);

            // ---- creatures ----
            voicesProcess (send);

            // ---- the water's tail ----
            {
                double lines[8], rL = 0.0, rR = 0.0;
                reverb.processMulti (send, lines, rL, rR);
                spatial.reverb (tailBus, lines, rL, rR);
            }
            bus.mix (tailBus, 0.9 + 0.3 * channel);

            // ---- where you are ----
            double airL = 0.0, airR = 0.0;
            perspective (airL, airR, inL, inR);

            levelMeter = 0.9995 * levelMeter + 0.0005 * std::abs (bus.sum());
            bus.scaleAll (outGain);
            bus.dryL = inL * dryLv + airL;
            bus.dryR = inR * dryLv + airR;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
        }

        bool finished() const { return false; }

        void fillView (View& vw) const
        {
            vw.memVersion = memVersion; vw.calls = calls; vw.pings = pingCount; vw.cracks = crackCount; vw.perspective = persp;
            vw.level = (float) std::min (1.0, levelMeter * 14.0);
            vw.shipOn = ship.on; vw.shipAz = (float) ship.az; vw.shipRange = (float) ship.r; vw.shipLevel = (float) (ship.on ? ship.env : 0.0);
            vw.pingAge = (float) std::min (99.0, time - lastPingAt);
            vw.callAge = (float) std::min (99.0, time - lastCallAt);
            vw.crackAge = (float) std::min (99.0, time - lastCrackAt);
            vw.bubbleLevel = (float) std::min (1.0, bubLvl * 4.0);
            vw.ventLevel = (float) ventLvl; vw.iceLevel = (float) iceLvl; vw.head = (float) head; vw.breath = (float) breathPos;
            vw.range = (float) range; vw.srcDepth = (float) srcDepth; vw.lisDepth = (float) lisDepth; vw.seabed = (float) seabed;
            vw.creatureRange = (float) cRange; vw.cutoff = (float) inCut;
            for (int i = 0; i < NV; ++i)
            {
                const auto& v = voices[(size_t) i];
                auto& b = vw.blips[(size_t) i];
                b.on = v.on; b.arriving = v.on && v.delay > 0.0;
                b.az = (float) v.az0; b.range = (float) v.r0; b.age = (float) v.t; b.level = (float) v.shown; b.kind = v.kind;
            }
            for (int s = 0; s < SLOTS; ++s) { vw.slotLen[(size_t) s] = (float) (slotLen (s) / sr); vw.slotFlag[(size_t) s] = slotLen (s) > 64 ? 1 : 0; }
        }

    private:
        //======================================================================
        static double clampCut (double f) { return sk::clampd (f, 120.0, 19000.0); }
        static double slew (double cur, double tgt) { return cur + (tgt - cur) * 0.0004 + (std::abs (tgt - cur) < 0.01 ? tgt - cur : 0.0); }
        int slotLen (int s) const { return (int) mMeta.size() >= (s + 1) * 3 ? (int) mMeta[(size_t) (s * 3)] : 0; }

        struct PathFx
        {
            sk::Biquad a, b;
            void setCut (double sr, double fc) { a.lowpass (sr, fc * 1.25, 0.6); b.lowpass (sr, fc * 1.25, 0.6); }
            inline double process (double x) { return b.process (a.process (x)); }
        };

        void setupFilters()
        {
            for (int c = 0; c < 2; ++c)
            {
                inSurfLp[(size_t) c].c = sk::lpCoef (2600.0, sr);
                inBotLp[(size_t) c].c = sk::lpCoef (1100.0, sr);
            }
            oceanLoL.c = oceanLoR.c = sk::lpCoef (170.0, sr);
            hissL.c = hissR.c = sk::lpCoef (2800.0, sr);
            hum.bandpass (sr, 95.0, 0.9);
            humR.bandpass (sr, 130.0, 0.9);
            ventLp.lowpass (sr, 140.0, 0.8);
            ventHiss.bandpass (sr, 3300.0, 1.1);
            cavBp.bandpass (sr, 480.0, 0.7);
            shipRumble.lowpass (sr, 110.0, 0.7);
            for (int i = 0; i < sk::MaxV; ++i)
            {
                hullLp[(size_t) i][0].lowpass (sr, 1500.0, 0.8);
                hullLp[(size_t) i][1].lowpass (sr, 1800.0, 0.6);
                helmet[(size_t) i][0].peaking (sr, 2300.0, 0.9, 4.0);
                helmet[(size_t) i][1].lowShelf (sr, 250.0, -5.0);
            }
            const double hf[6] = { 71.0, 118.0, 163.0, 241.0, 337.0, 463.0 }, hd[6] = { 0.9, 0.7, 0.6, 0.5, 0.4, 0.3 };
            for (int i = 0; i < 6; ++i) hullRes[(size_t) i].set (sr, hf[i], hd[i], 0.5);
            for (auto& l : crackLp) l.c = sk::lpCoef (9500.0, sr);
            airLp.c = sk::lpCoef (5200.0, sr);
            airHp.c = sk::lpCoef (300.0, sr);
            slapLp.c = sk::lpCoef (1800.0, sr);
            breathBp.bandpass (sr, 1500.0, 0.7);
            breathLo.bandpass (sr, 450.0, 0.8);
            sonarFilter.lowpass (sr, 4500.0, 0.7);
        }

        //======================================================================
        // Bubbles: each rings at the Minnaert frequency of its size (about
        // 3.26 / radius in metres), rising a little as it settles.
        struct BubblePool
        {
            struct B { bool on = false; double ph = 0, f = 0, k = 0, amp = 0, rise = 0, click = 0; int age = 0; };
            std::array<B, NBUB> b {};
            int next = 0;
            inline double process (double sr, sk::Rng& rng)
            {
                double o = 0.0;
                for (auto& x : b)
                {
                    if (! x.on) continue;
                    o += x.amp * sk::sin01 (x.ph);
                    if (x.age < 64) { o += rng.bip() * x.click * (1.0 - x.age / 64.0); ++x.age; }
                    x.ph += x.f / sr; x.ph -= std::floor (x.ph);
                    x.amp *= x.k; x.f *= x.rise;
                    if (x.amp < 1.0e-4) x.on = false;
                }
                return o;
            }
        };

        // A bubble: a resonance at 3.26 / radius Hz that rises as it settles, with a small splash at its start.
        // Real ones are mostly a few millimetres and loud when large, so the sizes run from small to big (log-normal around 4 mm).
        void spawnBubble (BubblePool& p, double amp)
        {
            auto& x = p.b[(size_t) p.next]; p.next = (p.next + 1) % NBUB;
            const double g = rng.uni() + rng.uni() + rng.uni() + rng.uni() - 2.0;            // roughly gaussian, sd 0.58
            const double rmm = sk::clampd (4.0 * std::exp (0.9 * g), 1.2, 16.0);
            x.f = 3.26 / (rmm * 0.001);
            const double tau = std::min (0.09, 9.0 / x.f);
            x.k = std::exp (-1.0 / (tau * sr));
            x.rise = 1.0 + 0.35 / (tau * sr);
            x.amp = amp * rmm * 0.09 * rng.range (0.6, 1.0);
            x.click = x.amp * 0.4; x.age = 0;
            x.ph = 0.0; x.on = true;
        }

        // A burst: a breath of bubbles, quick at first and thinning out.
        struct Burst
        {
            int left = 0; double gap = 0.0, mean = 0.05, amp = 1.0;
            void start (sk::Rng& rng, double a) { left = 3 + rng.below (10); mean = rng.range (0.03, 0.09); gap = 0.0; amp = a; }
        };
        inline double burstStep (Burst& bs, BubblePool& p)
        {
            if (bs.left > 0)
            {
                bs.gap -= isr;
                if (bs.gap <= 0.0)
                {
                    spawnBubble (p, bs.amp);
                    --bs.left;
                    bs.mean *= 1.18;
                    bs.gap = bs.mean * -std::log (std::max (1.0e-3, rng.uni()));
                }
            }
            return p.process (sr, rng);
        }

        //======================================================================
        // Scheduling: creature calls, pings, creaks, groans.
        void schedule (bool onset)
        {
            const bool canCall = (recLv > 0.0 && loadedSlots() > 0) || fantLv > 0.0;
            if (callNow) { callNow = false; if (canCall) startCall(); lastCallAt = time; }
            else if (canCall && trigger == 0)
            {
                nextCall -= isr;
                if (nextCall <= 0.0) { startCall(); nextCall = std::max (3.0, gap * (0.35 + 1.1 * -std::log (std::max (1.0e-3, rng.uni())))); }
            }
            else if (canCall && trigger == 1)
            {
                if (onset && answerTimer < 0.0 && rng.chance (0.5) && time - lastCallAt > gap * 0.25) answerTimer = rng.range (0.8, 3.5);
                if (answerTimer >= 0.0) { answerTimer -= isr; if (answerTimer < 0.0) { startCall(); answerTimer = -1.0; } }
            }
            if (pingNow) { pingNow = false; startPing(); }
            else if (sonarLv > 0.0)
            {
                nextPing -= isr;
                if (nextPing <= 0.0) { startPing(); nextPing = std::max (4.0, (40.0 - 32.0 * sonarLv) * (0.6 + 0.8 * rng.uni())); }
            }
            if (iceLv > 0.0)
            {
                nextCreak -= isr;
                if (nextCreak <= 0.0)
                {
                    if (rng.chance (0.72)) startCreak(); else startCrack();
                    nextCreak = std::max (0.25, (13.0 - 11.0 * iceLv) * (0.3 + 1.4 * rng.uni()));
                }
            }
            if (persp == 2 && enclose > 0.0)
            {
                nextGroan -= isr;
                if (nextGroan <= 0.0) { startGroan(); nextGroan = rng.range (5.0, 18.0) * (1.4 - 0.6 * enclose); }
            }
        }

        //======================================================================
        // The head: Swimmer breaks the surface now and then; Diver breathes.
        void updateHead()
        {
            if (persp == 1)
            {
                headPh += isr * 0.16 * (0.7 + 0.6 * headDrift.process (rng));
                headPh -= std::floor (headPh);
                const double s01 = 0.5 + 0.5 * sk::sin01 (headPh) * 0.9 + 0.3 * (headDrift.v - 0.5);
                const double th = 1.0 - 0.7 * enclose;
                const double x = sk::clampd ((s01 - th) / 0.16, 0.0, 1.0);
                const double nh = x * x * (3.0 - 2.0 * x);
                if ((nh > 0.5) != (head > 0.5)) slap = 1.0;
                head = nh;
            }
            else head = 0.0;
            if (persp == 3)
            {
                breathT += isr;
                const double period = 4.6;
                if (breathT > period) breathT -= period;
                breathPos = breathT / period;
            }
        }

        //======================================================================
        // Ship passes: engine harmonics, shaft and blade rate, cavitation, slow Doppler.
        struct Ship
        {
            bool on = false;
            double wait = 4.0, t = 0, period = 120, d0 = 900, az = 0, r = 900, env = 0, fe = 40, fe0 = 40, bladeRate = 30, bladePh = 0, env2 = 0;
            double ph[10] {};
            double azSign = 1.0;
            sk::Biquad lp1, lp2;
            double gain = 1.0, cut = 2000.0;
        };

        void shipUpdate (double& lAmt, double& rAmt, double& mono, sk::Pan& pan)
        {
            auto& s = ship;
            mono = 0.0; lAmt = rAmt = 0.0;
            if (shipLv <= 0.0 && ! s.on) return;
            if (! s.on)
            {
                s.wait -= isr * (0.4 + 2.6 * shipLv);
                if (s.wait <= 0.0 && shipLv > 0.0)
                {
                    s.on = true; s.t = 0.0; s.period = rng.range(80.0, 200.0); s.d0 = rng.range (350.0, 2800.0);
                    s.fe = s.fe0 = rng.range (24.0, 58.0); s.bladeRate = rng.range (18.0, 46.0); s.azSign = rng.chance (0.5) ? 1.0 : -1.0;
                    for (auto& p : s.ph) p = rng.uni();
                }
                return;
            }
            s.t += isr;
            const double u = s.t / s.period * 2.0 - 1.0;                // -1 .. +1
            if (u >= 1.0) { s.on = false; s.wait = rng.range (10.0, 70.0); s.env = 0.0; return; }
            const double dop = 1.0 + 0.006 * sk::clampd (-3.0 * u, -1.0, 1.0) * s.azSign * s.azSign;
            const double x = u * 3.0;
            s.r = s.d0 * std::sqrt (1.0 + x * x);
            s.az = s.azSign * std::atan2 (x, 1.0) * 0.9;
            s.env = std::min (1.0, s.t / 6.0) * std::min (1.0, (s.period - s.t) / 6.0);
            if ((++shipCtr & 127) == 0)
            {
                const double eff = s.r * water::kAbsBoost * (1.0 + 3.0 * murk);
                s.cut = clampCut (water::absorptionHz (eff, sr));
                s.lp1.lowpass (sr, s.cut * 1.25, 0.6); s.lp2.lowpass (sr, s.cut * 1.25, 0.6);
                s.gain = sk::dbToLin (12.0 - water::spreadDb (s.r, seabed)) * shipLv * s.env;
                spatial.placePan (shipPan, s.az, 0.0, std::sin (s.az));
            }
            // engine: firing harmonics (1/k), shaft sub-harmonic, propeller cavitation at the blade rate
            double e = 0.0;
            for (int k = 0; k < 10; ++k)
            {
                s.ph[k] += s.fe * (k + 1) * dop * isr; s.ph[k] -= std::floor (s.ph[k]);
                e += sk::sin01 (s.ph[k]) / std::pow (k + 1.0, 1.7);
            }
            s.bladePh += s.bladeRate * dop * isr; s.bladePh -= std::floor (s.bladePh);
            const double cav = cavBp.process (rng.bip()) * (0.55 + 0.45 * sk::sin01 (s.bladePh)) * 2.4;
            s.fe += (rng.bip() * 0.02 - (s.fe - s.fe0) * 0.0005) * isr * 40.0;
            const double rum = shipRumble.process (rng.bip()) * 1.6;
            const double raw = (e * 0.10 + cav * 0.5 + rum * 0.55) * (0.8 + 0.2 * sk::sin01 (s.bladePh * 0.5));
            mono = s.lp2.process (s.lp1.process (raw)) * s.gain;
            (void) pan; (void) lAmt; (void) rAmt;
        }

        //======================================================================
        // Ice: stick-slip creaks and cracks with falling chirps.
        struct Creak
        {
            bool on = false;
            double t = 0, len = 1, f0 = 200, f1 = 300, ph = 0, amp = 0.3, jit = 0;
            sk::Resonator r1, r2;
            sk::Pan pan;
            double gain = 1.0;
            sk::Biquad lp1, lp2;
        };
        struct Crack
        {
            bool on = false;
            double t = 0, f0 = 3000, f1 = 350, ph = 0, amp = 0.5, boom = 0;
            sk::Pan pan;
            double gain = 1.0;
            sk::Biquad lp1, lp2;
        };

        void startCreak()
        {
            Creak* c = nullptr;
            for (auto& x : creaks) if (! x.on) { c = &x; break; }
            if (! c) return;
            c->on = true; c->t = 0.0; c->len = rng.range (0.7, 3.2); c->f0 = rng.range (60.0, 330.0);
            c->f1 = c->f0 * rng.range (0.55, 1.7); c->amp = rng.range (0.4, 1.0); c->ph = 0.0;
            c->r1.set (sr, rng.range (260.0, 700.0), 0.06, 1.0); c->r2.set (sr, rng.range (900.0, 2400.0), 0.05, 0.7);
            const double az = rng.range (-2.8, 2.8), r = rng.range (80.0, 700.0);
            spatial.placePan (c->pan, az, 0.3, std::sin (az));
            c->gain = sk::dbToLin (5.0 - water::spreadDb (r, seabed)) * iceLv;
            const double fc = clampCut (water::absorptionHz (r * water::kAbsBoost * (1.0 + 3.0 * murk), sr));
            c->lp1.lowpass (sr, fc * 1.25, 0.6); c->lp2.lowpass (sr, fc * 1.25, 0.6);
        }

        void startCrack()
        {
            Crack* c = nullptr;
            for (auto& x : cracks) if (! x.on) { c = &x; break; }
            if (! c) return;
            c->on = true; c->t = 0.0; c->f0 = rng.range (2200.0, 4200.0); c->f1 = rng.range (260.0, 520.0);
            c->amp = rng.range (0.5, 1.0); c->ph = 0.0; c->boom = 1.0;
            const double az = rng.range (-2.8, 2.8), r = rng.range (120.0, 1400.0);
            spatial.placePan (c->pan, az, 0.3, std::sin (az));
            c->gain = sk::dbToLin (8.0 - water::spreadDb (r, seabed)) * iceLv;
            const double fc = clampCut (water::absorptionHz (r * water::kAbsBoost * (1.0 + 3.0 * murk), sr));
            c->lp1.lowpass (sr, fc * 1.25, 0.6); c->lp2.lowpass (sr, fc * 1.25, 0.6);
            lastCrackAt = time; ++crackCount;
        }

        //======================================================================
        // Sonar pings from far away, with echoes.
        struct Ping
        {
            bool on = false;
            double t = 0, len = 0.3, f = 2500, fEnd = 2500, ph = 0, amp = 1.0, gain = 1.0;
            sk::Pan pan;
            sk::Biquad lp1, lp2;
        };

        void startPing()
        {
            Ping* p = nullptr;
            for (auto& x : pings) if (! x.on) { p = &x; break; }
            if (! p) return;
            static const double tones[5] = { 1800.0, 2400.0, 3100.0, 3700.0, 1300.0 };
            p->on = true; p->t = 0.0; p->len = rng.range (0.12, 0.9); p->f = tones[rng.below (5)];
            p->fEnd = p->f * (rng.chance (0.5) ? 1.0 : rng.range (1.05, 1.25));
            p->ph = 0.0;
            const double az = rng.range (-2.6, 2.6), r = rng.range (1500.0, 9000.0);
            spatial.placePan (p->pan, az, 0.0, std::sin (az));
            p->gain = sk::dbToLin (22.0 - water::spreadDb (r, seabed)) * (0.3 + 0.7 * std::max (sonarLv, 0.3));
            const double fc = clampCut (water::absorptionHz (r * water::kAbsBoost * (1.0 + 2.0 * murk), sr));
            p->lp1.lowpass (sr, std::max (fc * 1.25, 1400.0), 0.6); p->lp2.lowpass (sr, std::max (fc * 1.25, 1400.0), 0.6);
            lastPingAt = time; ++pingCount;
        }

        //======================================================================
        // Hull groans (Hull perspective).
        void startGroan() { groanT = 0.0; groanLen = rng.range (1.6, 4.2); groanF = rng.range (38.0, 96.0); groanF1 = groanF * rng.range (0.8, 1.2); groanPh = 0.0; groanOn = true; }

        //======================================================================
        // The bed: everything made of noise, models and resonators.
        void bedProcess (double& send)
        {
            // ocean: rumble, shipping hum, surface hiss
            if (bedLv > 0.0)
            {
                const double common = rng.bip();
                const double nL = 0.7 * common + 0.7 * rng.bip(), nR = 0.7 * common + 0.7 * rng.bip();
                const double sw = 0.6 + 0.8 * drift[0].process (rng) ;
                const double depthFade = std::exp (-lisDepth / 260.0);
                const double hissLv = (0.012 + 0.5 * surface * surface + 0.06 * surface) * depthFade * (0.7 + 0.6 * drift[1].process (rng));
                const double lowL = oceanLoL.process (brL.process (nL) * 0.12);
                const double lowR = oceanLoR.process (brR.process (nR) * 0.12);
                const double humv = (0.18 + 0.12 * drift[2].process (rng));
                const double hs = rng.bip();
                const double oL = (lowL * 4.0 + hum.process (pk.process (nL)) * humv * 0.5 + hissL.process (nL) * hissLv) * sw;
                const double oR = (lowR * 4.0 + humR.process (pk.process (nR)) * humv * 0.5 + hissR.process (nR + hs * 0.0) * hissLv) * sw;
                const double g = bedLv * 0.14;
                bus.add (oL * g, bedL); bus.add (oR * g, bedR);
                send += (oL + oR) * g * 0.1;
            }

            // ships
            {
                double l, r, m; shipUpdate (l, r, m, shipPan);
                if (m != 0.0) { bus.add (m, shipPan); send += m * 0.3; }
                shipLvl = 0.999 * shipLvl + 0.001 * std::abs (m);
            }

            // ice
            iceLvl *= 0.9999;
            for (auto& c : creaks)
            {
                if (! c.on) continue;
                const double u = c.t / c.len;
                if (u >= 1.0) { c.on = false; continue; }
                const double f = c.f0 + (c.f1 - c.f0) * u + rng.bip() * c.f0 * 0.05;
                c.ph += f * isr; c.ph -= std::floor (c.ph);
                const double saw = 2.0 * c.ph - 1.0;
                const double stick = (rng.chance (0.06) ? rng.bip() * 0.8 : 0.0);
                const double e = sk::sin01 (u * 0.5);
                const double ex = (saw * 0.6 + stick) * e * e;
                double s = c.r1.process (ex) + c.r2.process (ex);
                s = std::tanh (s * 1.6) * c.amp * 0.5;
                s = c.lp2.process (c.lp1.process (s)) * c.gain;
                bus.add (s, c.pan); send += s * 0.3; iceLvl = std::max (iceLvl, std::abs (s) * 8.0);
                c.t += isr;
            }
            for (auto& c : cracks)
            {
                if (! c.on) continue;
                if (c.t > 0.7) { c.on = false; continue; }
                const double sweep = std::min (1.0, c.t / 0.2);
                const double f = c.f0 * std::pow (c.f1 / c.f0, sweep);
                c.ph += f * isr; c.ph -= std::floor (c.ph);
                const double chirp = sk::sin01 (c.ph) * std::exp (-c.t * 20.0);
                const double click = (c.t < 0.004 ? rng.bip() : 0.0);
                c.boom *= 0.99985;
                const double boom = sk::sin01 (c.t * 62.0) * std::exp (-c.t * 7.0);
                double s = (chirp * 0.5 + click * 0.5 + boom * 0.7) * c.amp;
                s = c.lp2.process (c.lp1.process (s)) * c.gain;
                bus.add (s, c.pan); send += s * 0.5; iceLvl = std::max (iceLvl, std::abs (s) * 8.0);
                c.t += isr;
            }

            // vents
            if (ventLv > 0.0)
            {
                const double th = drift[3].process (rng), th2 = drift[4].process (rng);
                ventLp.lowpass (sr, 70.0 + 190.0 * th2, 0.8);
                const double rumble = ventLp.process (rng.bip()) * (0.35 + 0.65 * th) * 3.2;
                const double hiss = ventHiss.process (rng.bip()) * (0.1 + 0.3 * th2) * 0.5 * ventLv;
                const double s = (rumble * 0.9 + hiss) * ventLv * 0.5;
                bus.add (s, ventPan); send += s * 0.2;
                ventLvl = 0.9995 * ventLvl + 0.0005 * std::abs (s) * 20.0;
            }

            // snapping shrimp
            if (crackLv > 0.0)
            {
                const double rate = (40.0 + 1900.0 * std::pow (crackLv, 1.2)) * isr;
                const double mudd = 1.0 - 0.5 * murk;
                for (int c = 0; c < 2; ++c)
                {
                    if (rng.uni() < rate)
                    {
                        auto& x = crackRes[(size_t) c][(size_t) crackIdx[(size_t) c]];
                        crackIdx[(size_t) c] = (crackIdx[(size_t) c] + 1) % 3;
                        x.set (sr, rng.range (1800.0, 8500.0) * mudd, rng.range (0.0006, 0.0028), 1.0);
                        crackKick[(size_t) c] = -std::log (std::max (1.0e-3, rng.uni())) * 0.35;
                    }
                    double s = 0.0;
                    for (auto& x : crackRes[(size_t) c]) s += x.process (crackKick[(size_t) c]);
                    crackKick[(size_t) c] = 0.0;
                    s = std::tanh (crackLp[(size_t) c].process (s) * 1.5) * crackLv * 0.3;
                    bus.add (s, c == 0 ? bedL : bedR);
                    send += s * 0.05;
                }
            }

            // sonar
            for (auto& p : pings)
            {
                if (! p.on) continue;
                const double u = p.t / p.len;
                if (u >= 1.0 && p.t > p.len + 0.05) { p.on = false; continue; }
                const double f = p.f + (p.fEnd - p.f) * std::min (1.0, u);
                p.ph += f * isr; p.ph -= std::floor (p.ph);
                const double e = std::min (1.0, p.t / 0.006) * (u < 1.0 ? 0.5 + 0.5 * sk::sin01 (0.25 + u * 0.25) : std::max (0.0, 1.0 - (p.t - p.len) / 0.05));
                double s = sk::sin01 (p.ph) * e * 0.5;
                s = p.lp2.process (p.lp1.process (s)) * p.gain;
                echoRing.push (s);
                bus.add (s, p.pan); send += s * 0.6;
                p.t += isr;
            }
            {
                // far echoes of the pings, a little lower each time
                const double e1 = echoRing.read (0.37 * sr) * 0.34, e2 = echoRing.read (1.12 * sr) * 0.17, e3 = echoRing.read (2.65 * sr) * 0.08;
                const double e = sonarFilter.process (e1 + e2 + e3);
                if (e != 0.0) { bus.add (e, centre); send += e * 0.5; }
            }

            // ambient bubbles
            if (bubbles > 0.0)
            {
                const double rate = (0.08 + 1.6 * bubbles * bubbles) * isr;          // bursts per second
                for (int c = 0; c < 2; ++c)
                {
                    if (rng.uni() < rate) burstAmb[(size_t) c].start (rng, 0.35 + 0.45 * bubbles);
                    const double s = burstStep (burstAmb[(size_t) c], bubAmb[(size_t) c]) * 0.5;
                    bus.add (s, c == 0 ? bedL : bedR);
                    bubLvl = 0.9995 * bubLvl + 0.0005 * std::abs (s);
                }
            }
            if (persp == 3 && enclose > 0.0)
            {
                // the diver's breath: a rasp in, a rumble and a burst of bubbles out
                const double p = breathPos;
                double s = 0.0;
                if (p < 0.38) s = breathBp.process (rng.bip()) * std::sin (3.14159 * p / 0.38) * 0.9;
                else if (p > 0.45 && p < 0.9)
                {
                    const double q = (p - 0.45) / 0.45;
                    s = breathLo.process (rng.bip()) * std::sin (3.14159 * q) * 0.6;
                    if (rng.uni() < 0.004 * (1.0 - q)) burstAmb[0].start (rng, 0.7);
                }
                s *= enclose * 0.7;
                bus.add (s, centre); send += s * 0.05;
            }

            // hull: groans and ticks into the steel's modes
            if (persp == 2 && enclose > 0.0)
            {
                double ex = 0.0;
                if (groanOn)
                {
                    const double u = groanT / groanLen;
                    if (u >= 1.0) groanOn = false;
                    else
                    {
                        const double f = groanF + (groanF1 - groanF) * u;
                        groanPh += f * isr; groanPh -= std::floor (groanPh);
                        const double e = std::pow (sk::sin01 (u * 0.5), 2.0);
                        ex += (2.0 * groanPh - 1.0) * 0.25 * e + rng.bip() * 0.04 * e;
                        groanT += isr;
                    }
                }
                if (rng.uni() < (0.3 + 1.2 * enclose) * isr) ex += rng.range (0.6, 1.8);
                double h = 0.0;
                for (auto& r : hullRes) h += r.process (ex);
                h *= enclose * 0.14;
                bus.add (h, hullPan); send += h * 0.05;
            }
        }

        //======================================================================
        // Ambience loops: your own recordings (slots 8-11), played round and round with a crossfade at the join,
        // through the same water (a little murk dulls them) and placed round you.
        struct Loop { bool started = false; long long pos = 0; double g = 1.0; sk::Pan pan; double lp = 0.0; };

        void loopsProcess (double& send)
        {
            if (loopLv <= 0.0) return;
            const double lpc = sk::lpCoef (clampCut (water::absorptionHz (150.0 * water::kAbsBoost * (1.0 + 3.0 * murk), sr)), sr);
            for (int i = 0; i < 4; ++i)
            {
                const int slot = CSLOTS + i, L = slotLen (slot);
                auto& l = loops[(size_t) i];
                if (L < 4096) { l.started = false; continue; }
                const int xf = std::min ((int) (1.5 * sr), L / 3);
                if (! l.started)
                {
                    l.started = true; l.pos = (long long) (rng.uni() * (L - xf));
                    const double az = (i - 1.5) * 1.0 + rng.range (-0.2, 0.2);
                    spatial.placePan (l.pan, az, 0.0, std::sin (az));
                    l.g = 0.3 / std::max (0.05, (double) mMeta[(size_t) (slot * 3 + 1)]);
                }
                const float* a = mAudio.data() + (size_t) slot * (size_t) cap;
                double x = a[l.pos];
                if (l.pos >= L - xf)
                {
                    const double t = (double) (l.pos - (L - xf)) / xf;
                    x = a[l.pos] * std::cos (t * 1.5707963) + a[l.pos - (L - xf)] * std::sin (t * 1.5707963);
                }
                if (++l.pos >= L) l.pos = xf;
                l.lp = lpc * l.lp + (1.0 - lpc) * x;
                const double y = l.lp * l.g * loopLv;
                bus.add (y, l.pan); send += y * 0.1;
            }
        }

        //======================================================================
        // Creature voices.
        struct Voice
        {
            bool on = false;
            int kind = 0, slot = 0, ctr = 0, knockN = 0, knockI = 0;
            double pos = 0, ratio = 1, t = 0, len = 1, delay = 0, r0 = 1000, r1 = 1000, az0 = 0, az1 = 0;
            double gainBase = 1, sendAmt = 0.4, tauS = 0, tauB = 0, cS = 0, cB = 0, f0 = 50, shown = 0, fadeLen = 0.05;
            double ph[10] {};
            double knockT[8] {}, knockA[8] {};
            double g1 = 0, g2 = 0, aux = 0, wavPh = 0, wavRate = 0.2;
            sk::Resonator res[4];
            sk::Biquad bp, bp2, lp1, lp2;
            sk::Lp1 nz, sLp;
            sk::Ring ring;
            sk::Pan pan;
        };

        void startCall()
        {
            Voice* v = nullptr;
            for (auto& x : voices) if (! x.on) { v = &x; break; }
            if (! v)   // steal the oldest
            {
                double best = -1.0;
                for (auto& x : voices) if (x.t > best) { best = x.t; v = &x; }
            }
            if (! v) return;
            const bool haveRec = recLv > 0.0 && loadedSlots() > 0;
            const double pr = haveRec ? recLv : 0.0, pf = fantLv;
            if (pr + pf <= 0.0) return;
            const bool useRec = rng.uni() * (pr + pf) < pr;
            Voice nv;
            nv.ring = std::move (v->ring);
            nv.ring.clear();
            *v = std::move (nv);
            v->on = true;
            // where it is
            const double rmax = std::max (cRange, 100.0);
            v->r0 = rmax * std::exp (rng.range (std::log (0.2), 0.0));
            v->r1 = v->r0 * rng.range (0.75, 1.3);
            v->az0 = rng.range (-3.0, 3.0); v->az1 = v->az0 + rng.range (-0.6, 0.6);
            const double zs = rng.range (0.08, 0.95) * seabed;
            const double dz = zs - lisDepth, r = v->r0;
            const double dd = water::pathLength (r, dz);
            v->tauS = std::min (1.8, (water::pathLength (r, zs + lisDepth) - dd) / water::kSound);
            v->tauB = std::min (1.9, (water::pathLength (r, 2.0 * seabed - zs - lisDepth) - dd) / water::kSound);
            v->cS = -(1.0 - 0.7 * surface) * 0.7;
            v->cB = 0.4 * (1.0 - 0.5 * murk);
            v->delay = std::min (14.0, dd / water::kSound) * travel * sr;
            v->sendAmt = 0.2 + 0.65 * channel;
            v->wavRate = rng.range (0.12, 0.4);
            const double st = sizeSt + rng.range (-1.5, 1.5);
            v->ratio = std::pow (2.0, st / 12.0);
            v->t = 0.0; v->pos = 0.0;
            double level = 1.0;
            if (useRec)
            {
                // choose a loaded recording (not the same one twice running)
                int pick = -1, n = 0;
                for (int s = 0; s < CSLOTS; ++s) if (slotLen (s) > 64 && s != lastSlot) ++n;
                if (n == 0) { for (int s = 0; s < CSLOTS; ++s) if (slotLen (s) > 64) { pick = s; break; } }
                else
                {
                    int k = rng.below (n);
                    for (int s = 0; s < CSLOTS; ++s) if (slotLen (s) > 64 && s != lastSlot) { if (k-- == 0) { pick = s; break; } }
                }
                if (pick < 0) { v->on = false; return; }
                lastSlot = pick;
                v->kind = 0; v->slot = pick;
                v->len = slotLen (pick) / sr / v->ratio;
                const float pk = mMeta[(size_t) (pick * 3 + 1)];
                level = recLv * 0.8 / std::max (0.05, (double) pk);
            }
            else
            {
                static const int w[4] = { 4, 3, 3, 2 };
                int k = rng.below (12), kind = 1;
                for (int i = 0; i < 4; ++i) { if (k < w[i]) { kind = i + 1; break; } k -= w[i]; }
                v->kind = kind;
                initSynth (*v);
                level = fantLv * 0.4;
            }
            v->gainBase = level * sk::dbToLin (10.0 - water::spreadDb (v->r0, seabed));
            v->ctr = 0;
            lastCallAt = time; ++calls;
        }

        void initSynth (Voice& v)
        {
            const double pr = v.ratio;
            switch (v.kind)
            {
                case 1: v.len = rng.range (4.5, 9.0) / std::sqrt (pr); v.f0 = rng.range (34.0, 62.0) * pr; v.g1 = rng.range (0.12, 0.35); break;
                case 2:
                {
                    v.len = 0.0; v.knockN = 3 + rng.below (4);
                    double t = rng.range (0.1, 0.6);
                    for (int i = 0; i < v.knockN; ++i) { v.knockT[i] = t; v.knockA[i] = rng.range (0.55, 1.0); t += rng.range (0.35, 1.9) / pr; }
                    v.len = t + 1.6;
                    const double base = rng.range (55.0, 120.0) * pr;
                    const double m[4] = { 1.0, 1.58, 2.31, 3.17 }, d[4] = { 0.6, 0.45, 0.32, 0.22 };
                    for (int i = 0; i < 4; ++i) v.res[i].set (sr, base * m[i], d[i], 1.0);
                    v.knockI = 0;
                    break;
                }
                case 3: v.len = rng.range (5.0, 9.5) / std::sqrt (pr); v.f0 = rng.range (80.0, 140.0) * pr; v.g1 = rng.range (3.5, 8.0); break;
                default: v.kind = 4; v.len = rng.range (3.5, 7.0) / std::sqrt (pr); v.f0 = rng.range (110.0, 190.0) * pr; v.g1 = rng.range (0.8, 1.6); v.g2 = rng.chance (0.5) ? 1.0 : 1.5; break;
            }
            for (auto& p : v.ph) p = rng.uni();
        }

        inline double synthSample (Voice& v, double u)
        {
            switch (v.kind)
            {
                case 1:   // a pressure groan: slow harmonic body, a formant that rises and falls, turbulence
                {
                    const double f = v.f0 * (1.18 - 0.38 * u + 0.05 * sk::sin01 (v.t * 0.13));
                    const double fc = 130.0 + 220.0 * sk::sin01 (u * 0.5) + 40.0 * sk::sin01 (v.t * 0.31);
                    if ((v.ctr & 63) == 0)
                        for (int k = 0; k < 8; ++k)
                        {
                            const double hz = f * (k + 1), d = (hz - fc) / 160.0;
                            ampTab[(size_t) k] = std::pow (k + 1.0, -0.75) * (0.12 + 1.3 * std::exp (-d * d));
                        }
                    double s = 0.0;
                    const double wob = 1.0 + 0.16 * sk::sin01 (v.t * (5.0 + 3.0 * v.g1));
                    for (int k = 0; k < 8; ++k)
                    {
                        v.ph[k] += f * (k + 1) * isr; v.ph[k] -= std::floor (v.ph[k]);
                        s += sk::sin01 (v.ph[k]) * ampTab[(size_t) k];
                    }
                    const double tb = v.nz.process (rng.bip()) * 0.5;
                    const double e = std::pow (sk::sin01 (u * 0.5), 1.4);
                    return (s * 0.22 * wob + tb) * e * 1.2;
                }
                case 2:   // body knocks: hits into a few low modes
                {
                    double ex = 0.0;
                    if (v.knockI < v.knockN && v.t >= v.knockT[v.knockI]) { ex = 30.0 * v.knockA[v.knockI]; ++v.knockI; }
                    double s = 0.0;
                    for (auto& r : v.res) s += r.process (ex);
                    const double click = (ex != 0.0 ? 1.0 : 0.0) * rng.bip();
                    return std::tanh (s * 1.4) * 0.8 + v.nz.process (click) * 0.3;
                }
                case 3:   // a wet pressure swell: noise through a slowly sweeping band
                {
                    if ((v.ctr & 63) == 0)
                    {
                        const double fc = v.f0 * (1.0 + 1.9 * sk::sin01 (u * 0.5) * sk::sin01 (u * 0.5));
                        v.bp.bandpass (sr, fc, 2.4);
                        v.bp2.bandpass (sr, fc * 0.5, 1.6);
                    }
                    const double n = rng.bip();
                    const double s = v.bp.process (n) * 0.9 + v.bp2.process (n) * 0.7;
                    const double am = 1.0 + 0.3 * sk::sin01 (v.t * 4.6) * sk::sin01 (u * 0.5);
                    const double e = std::pow (sk::sin01 (u * 0.5), 2.0);
                    return s * v.g1 * e * am;
                }
                default:   // a wail: a glide with vibrato and breath, formants that follow it
                {
                    const double shape = 0.5 - 0.5 * std::cos (6.2831853 * u * v.g2);
                    const double vib = 1.0 + 0.012 * u * sk::sin01 (v.t * 5.4);
                    const double f = v.f0 * (1.0 + 1.6 * shape) * vib;
                    const double fc = f * 3.0;
                    if ((v.ctr & 63) == 0)
                        for (int k = 0; k < 10; ++k)
                        {
                            const double d = (f * (k + 1) - fc) / (fc * 0.7);
                            ampTab[(size_t) k] = std::pow (k + 1.0, -1.0) * (0.25 + 1.0 * std::exp (-d * d));
                        }
                    double s = 0.0;
                    for (int k = 0; k < 10; ++k)
                    {
                        v.ph[k] += f * (k + 1) * isr; v.ph[k] -= std::floor (v.ph[k]);
                        s += sk::sin01 (v.ph[k]) * ampTab[(size_t) k];
                    }
                    const double e = std::min (1.0, u / 0.15) * std::min (1.0, (1.0 - u) / 0.3);
                    return (s * 0.3 + v.nz.process (rng.bip()) * 0.1) * e * 0.9;
                }
            }
        }

        inline double readSample (const Voice& v) const
        {
            const int L = slotLen (v.slot);
            const float* a = mAudio.data() + (size_t) v.slot * (size_t) cap;
            const int i = (int) v.pos;
            if (i >= L - 2) return 0.0;
            const double f = v.pos - i;
            const double y0 = a[std::max (0, i - 1)], y1 = a[i], y2 = a[i + 1], y3 = a[std::min (L - 1, i + 2)];
            const double c0 = y1, c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + c0;
        }

        void voicesProcess (double& send)
        {
            for (auto& v : voices)
            {
                if (! v.on) continue;
                if (v.delay > 0.0) { v.delay -= 1.0; v.shown = 0.0; continue; }
                const double u = v.len > 0.0 ? v.t / v.len : 1.0;
                if (u >= 1.0) { v.on = false; continue; }

                if ((v.ctr++ & 127) == 0)
                {
                    const double r = v.r0 + (v.r1 - v.r0) * u;
                    const double eff = r * water::kAbsBoost * (1.0 + 3.0 * murk) * (1.0 + 0.6 * channel);
                    const double fc = clampCut (water::absorptionHz (eff, sr));
                    v.lp1.lowpass (sr, fc * 1.25, 0.6); v.lp2.lowpass (sr, fc * 1.25, 0.6);
                    const double az = v.az0 + (v.az1 - v.az0) * u;
                    spatial.placePan (v.pan, az, 0.0, std::sin (az));
                }

                double x = v.kind == 0 ? readSample (v) : synthSample (v, u);
                if (v.kind == 0) v.pos += v.ratio;
                v.t += isr;
                const double fi = std::min (1.0, v.t / v.fadeLen), fo = std::min (1.0, (v.len - v.t) / 0.25);
                x *= fi * fo * v.gainBase;
                v.ring.push (x);
                v.wavPh += v.wavRate * isr;
                const double dw = waver * 0.004 * sr * sk::sin01 (v.wavPh);
                double y = v.ring.read (8.0 + dw * 0.1);
                y += v.cS * v.ring.read (8.0 + v.tauS * sr + dw);
                y += v.cB * v.ring.read (8.0 + v.tauB * sr + dw * 0.8);
                y = v.lp2.process (v.lp1.process (y));
                bus.add (y, v.pan);
                send += y * v.sendAmt;
                v.shown = 0.99 * v.shown + 0.01 * std::min (1.0, std::abs (y) * 12.0);
            }
        }

        //======================================================================
        // Where you are.
        void perspective (double& airL, double& airR, double inL, double inR)
        {
            if (persp == 0 || enclose <= 0.0) { slap *= 0.999; return; }
            const int n = bus.n;
            if (persp == 2)
            {
                double m = 0.0;
                for (int i = 0; i < n; ++i)
                {
                    const double raw = bus.v[i];
                    const double f = hullLp[(size_t) i][1].process (hullLp[(size_t) i][0].process (raw));
                    bus.v[i] = raw + (f - raw) * enclose;
                    m += raw;
                }
                double h = 0.0;
                for (auto& r : hullRes) h += r.process (m * 0.04);
                bus.add (h * enclose * 0.5, hullPan);
                double a = 0.0, b = 0.0;
                hullVerb.process (m * 0.05, a, b);
                bus.v[0] += a * enclose * 0.4; bus.v[1] += b * enclose * 0.4;
            }
            else if (persp == 3)
            {
                double m = 0.0;
                for (int i = 0; i < n; ++i)
                {
                    const double raw = bus.v[i];
                    const double f = helmet[(size_t) i][1].process (helmet[(size_t) i][0].process (raw));
                    bus.v[i] = raw + (f - raw) * enclose;
                    m += raw;
                }
                airRing.push (m * 0.5);
                const double comb = airRing.read (0.0022 * sr) * 0.4;
                bus.add (comb * enclose * 0.35, centre);
            }
            else if (persp == 1)
            {
                // under the surface, then your head comes out: the water thins and the air is dry and close
                const double under = 1.0 - head * enclose;
                for (int i = 0; i < n; ++i) bus.v[i] *= under;
                const double wind = airLp.process (rng.bip()) * 0.0 + airHp.process (airLp.process (rng.bip())) * 0.05 * (0.2 + surface);
                const double mono = 0.5 * (inL + inR) * 0.6;
                const double a = head * enclose;
                airL = a * (inL * 0.4 + wind + mono * 0.0);
                airR = a * (inR * 0.4 + wind + mono * 0.0);
                if (slap > 0.001)
                {
                    const double s = slapLp.process (rng.bip()) * slap * 0.35;
                    bus.add (s, centre);
                    slap *= 0.9993;
                }
            }
        }

        //======================================================================
        double sr = 48000.0, isr = 1.0 / 48000.0;
        int cap = 0, memVersion = 0;
        std::vector<float> mAudio, mMeta;
        std::array<float, kNumParams> last {};
        bool dirty = true;
        sk::Rng rng;
        sk::Fdn8 reverb, hullVerb;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus, tailBus;
        sk::Pan bedL, bedR, centre, hullPan, shipPan, ventPan;

        // parameters (cached)
        double range = 800, srcDepth = 200, lisDepth = 120, seabed = 1500;
        int persp = 0, trigger = 0;
        double channel = 0, murk = 0, surface = 0, waver = 0, bubbles = 0, enclose = 0;
        double bedLv = 0, shipLv = 0, iceLv = 0, ventLv = 0, crackLv = 0, sonarLv = 0, loopLv = 0;
        double recLv = 0, fantLv = 0, cRange = 5000, gap = 30, sizeSt = 0, travel = 0;
        double inputLv = 1, dryLv = 0, width = 1, outGain = 1;
        // the input's paths
        std::array<sk::Ring, 2> inRing;
        std::array<PathFx, 2> inPath;
        std::array<sk::Lp1, 2> inSurfLp, inBotLp;
        double tauS = 0, tauB = 0, tauSB = 0, cS = 0, cB = 0, cSB = 0, inCut = 18000, inGain = 1, rangeF = 0, revSend = 0;
        double dDir = 24, dS = 24, dB = 24, dSB2 = 24;
        sk::Drift wavDrift;
        sk::Env envFast, envSlow;
        int holdoff = 0;
        double time = 0.0, lastCallAt = -99.0, lastPingAt = -99.0, lastCrackAt = -99.0;
        int calls = 0, pingCount = 0, crackCount = 0, lastSlot = -1;
        double levelMeter = 0, oceanLvl = 0;

        // bubbles
        BubblePool bubIn;
        std::array<BubblePool, 2> bubAmb;
        std::array<Burst, 2> burstAmb;
        double bubLvl = 0;
        // bed state
        std::array<sk::Drift, 5> drift;
        sk::Brown brL, brR;
        sk::Pink pk;
        sk::Lp1 oceanLoL, oceanLoR, hissL, hissR;
        sk::Biquad shipRumble, hum, humR, ventLp, ventHiss, cavBp, breathBp, breathLo, sonarFilter;
        Ship ship;
        int shipCtr = 0;
        double shipLvl = 0, ventLvl = 0, iceLvl = 0;
        std::array<Creak, 3> creaks;
        std::array<Crack, 3> cracks;
        std::array<Ping, 3> pings;
        sk::Ring echoRing;
        std::array<std::array<sk::Resonator, 3>, 2> crackRes;
        std::array<int, 2> crackIdx {};
        std::array<double, 2> crackKick {};
        std::array<sk::Lp1, 2> crackLp = {};
        double nextCall = 3, nextPing = 6, nextCreak = 3, nextGroan = 5, answerTimer = -1;
        bool callNow = false, pingNow = false;
        // hull and head
        std::array<sk::Resonator, 6> hullRes;
        std::array<std::array<sk::Biquad, 2>, sk::MaxV> hullLp, helmet;
        sk::Ring airRing;
        sk::Lp1 airLp, airHp, slapLp;
        sk::Drift headDrift;
        double headPh = 0, head = 0, slap = 0, breathT = 0, breathPos = 0;
        bool groanOn = false;
        double groanT = 0, groanLen = 2, groanF = 60, groanF1 = 60, groanPh = 0;
        // creatures
        std::array<Voice, NV> voices;
        std::array<Loop, 4> loops;
        std::array<double, 10> ampTab {};

    };
}
