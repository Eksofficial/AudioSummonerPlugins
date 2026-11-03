#pragma once

// Legion DSP: an army on the march, and you are in the middle of it.
//
// Legion makes no sounds of its own. You bring them, in banks (LegionParams.h,
// kBank*): Footsteps, Gear, Fighting, Voices, Drums and Horns. The engine is the
// simulation: up to 32 "bodies" stand around you, each standing for a share of
// the army (Band Size, up to 500 soldiers: a body is several soldiers), and each
// plays your sounds on its own gait.
//   Band Size  - how many soldiers; more soldiers means denser, louder tramp.
//   Speed      - steps a minute (or one a beat of the host); every body steps on
//                it, together or not (Ragged, Mood).
//   Fighting   - walking or fighting: steps give way to clashes, grunts and gear.
//   Mood       - Calm, Weary, Grim, Eager, Fierce, Triumphant, Panicked: how tight
//                the step is, how heavy (pitch, tone), how often they shout,
//                whether they chant together, how fast they really go.
//   Environment- the ground (colour and a reflection off it), the room, the
//                echo off cliffs behind you, the air.
//   Formation  - where the bodies stand (eight formations, up to three banners,
//                Wheel), and Journey / Tide / Milling: you walk through the army,
//                it surges, everyone walks about their own patch.
//   Spread     - 0..100% spills each body into the speakers either side;
//                100..200% sends it through per-speaker velvet-noise decorrelators.
//   Drums, Horns - drummers who beat each step; horn calls at the charge, when the
//                fighting starts and now and then.
// Every sound is heard after its time of flight and bends with its body's real
// movement (doppler). A bank with nothing in it is silent.
// The engine is plain C++ (no JUCE) and doesn't allocate in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "LegionParams.h"
#include <algorithm>
#include <array>

namespace lgn
{
    class Dsp
    {
    public:
        static constexpr int NE = 32;      // max bodies
        static constexpr int NBan = 3;     // max banners
        static constexpr int SLOTS = kSlots;

        struct EntityView { float x = 0, y = 0, act = 0, gain = 0; int banner = 0; };
        struct View
        {
            std::array<EntityView, NE> e {};
            float bannerAz[NBan] {};     // radians, including Wheel
            float dist = 15.0f, depth = 10.0f, charge = 0.0f, spread = 0.0f, wind = 0.0f, cliffs = 0.0f, onset = 0.0f, cliffDist = 120.0f;
            float foldDb = 0.0f;
            float bannerDist[NBan] {};   // how far each banner is from where you are now
            float lx = 0, ly = 0, heading = 0, tide = 0;   // you on your route, and the tide
            bool foldValid = false, foldListen = false;
            int banners = 1, formation = 0, ranks = 12, mode = 0;
            // the simulation
            float step = 0, cry = 0, spm = 0, fight = 0;   // footfall and chant pulses, steps a minute, how much they fight
            int soldiers = 1, mood = 0, environment = 0;
            int armed = -1;                                 // the bank listening to the input, or -1
            bool recording = false;
            std::array<float, SLOTS> slotLen {};            // seconds of your sound in each slot
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kSlotSeconds * sr);
            mAudio.assign ((size_t) SLOTS * (size_t) cap, 0.0f);
            mMeta.assign ((size_t) SLOTS * 3, 0.0f);
            ebbDrift.set (sr, 13.0);
            capFast.set (sr, 0.0005, 0.030);
            capSlow.set (sr, 0.030, 0.350);
            preRing.init ((int) (0.05 * sr));
            reverb.prepare (sr, 2.0, 4242u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            spatial.setLfe (0.0);      // Legion feeds the LFE itself (from the army)
            revHp.c = sk::lpCoef (150.0, sr);
            foldK = 1.0 - std::exp (-1.0 / (0.3 * sr));
            for (auto& f : foldHp) f.highpass (sr, 300.0, 0.7071);
            for (auto& e : ents)
            {
                e.obj.prepare (sr);
                e.env.set (sr, 0.002, 0.12);
                e.refl.init (2048);
            }
            // velvet-noise decorrelators, one per virtual speaker (fixed, not rerolled)
            sk::Rng vr; vr.seed (90210u);
            const double spacing = 0.026 * sr / kTaps;
            for (int c = 0; c < sk::MaxV; ++c)
            {
                vRing[(size_t) c].init ((int) (0.03 * sr) + 8);
                double pw = 0.0;
                for (int k = 0; k < kTaps; ++k)
                {
                    const int d = (int) std::floor ((k + 0.1 + 0.8 * vr.uni()) * spacing);
                    vTapD[(size_t) c][(size_t) k] = std::max (0, d);
                    const double g = std::exp (-(double) d / (0.009 * sr)) * (vr.uni() < 0.5 ? -1.0 : 1.0);
                    vTapG[(size_t) c][(size_t) k] = g;
                    pw += g * g;
                }
                const double nrm = 1.0 / std::sqrt (std::max (pw, 1.0e-9));
                for (auto& g : vTapG[(size_t) c]) g *= nrm;
                cRing[(size_t) c].init ((int) (2.6 * sr) + 8);
                cLp[(size_t) c].c = sk::lpCoef (3500.0, sr);
            }
            reset();
        }

        void reset()
        {
            reverb.reset();
            limiter.reset();
            for (auto& r : vRing) r.clear();
            for (auto& r : cRing) r.clear();
            for (auto& l : cLp) l.s = 0.0;
            for (auto& f : foldHp) f.reset();
            for (auto& e : ents) resetEntity (e);
            lfeA.reset(); lfeB.reset();
            preRing.clear(); capFast.v = capSlow.v = 0.0; armed = -1; recording = false; capRefr = 0;
            ctl = 0; excite = 0.0; cryPulse = 0.0;
            orbit = 0.0; colPos = 0.0; chargeNow = 0.0; refPeak = 0.0;
            foldP = foldR = 0.0;
            cliffD = -1.0; cliffMix = 0.0;
            lx = ly = lh = 0.0; walkT = 0.0;
            gPhase = 0.0; lastGlobal = -1; spmSmooth = 0.0; hornTimer = 12.0; lastCharge = false; lastFightHigh = false;
            snapAll = true; dirty = true;
            if (! traitsMade) regenerate (seed);
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            lfeSend = lfe;
            if (m != spatial.mode()) { spatial.setMode (m); spatial.setLfe (0.0); dirty = true; snapPans = true; }
        }

        void setTransport (double bpm, double, bool)
        {
            if (bpm > 1.0) bpmNow = bpm;
        }

        void regenerate (unsigned int newSeed)
        {
            seed = newSeed;
            sk::Rng r; r.seed (seed);
            for (int i = 0; i < NE; ++i)
            {
                auto& e = ents[(size_t) i];
                e.rJx   = r.bip();
                e.rJy   = r.bip();
                e.rTime = r.uni();
                e.rTone = r.bip();
                e.rLvl  = r.bip();
                e.rSize = r.bip();
                e.rBodyF = r.uni(); e.rBodyG = r.bip();
                e.rSkA = r.bip(); e.rSkR = r.uni();
                e.rng.seed (seed * 31u + (uint32_t) i * 7919u + 3u);
                e.gust = 0.0; e.gustT = 0.0; e.gustTimer = r.uni();
                e.skTimer = r.uni() * 2.0;
                e.skA = e.rSkA * 0.5; e.skR = e.rSkR;
                e.gW1 = 0.25 + 0.45 * r.uni(); e.gW2 = 0.25 + 0.45 * r.uni();
                e.gPh1 = r.uni() * sk::twoPi; e.gPh2 = r.uni() * sk::twoPi;
                e.lastStep = -1;
            }
            gRng.seed (seed * 977u + 5u);
            traitsMade = true;
            dirty = true;
        }

        void command (int c)
        {
            if (c == cmdFoldOn) foldListen = true;
            else if (c == cmdFoldOff) foldListen = false;
            else if (c == cmdDisarm) { armed = -1; recording = false; }
            else if (c >= cmdArm && c < cmdArm + kBanks) { armed = c - cmdArm; recording = false; if (bankFull (armed)) armed = -1; }
        }

        // ---- your sounds (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; if (! b) recording = false; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
                for (int s = 0; s < SLOTS; ++s) if ((int) mMeta.size() >= (s + 1) * 3) setMeta (s, 0.0f, 0.0f, 0.0f);
            for (auto& e : ents) for (auto& v : e.vox) v.on = false;
        }

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            soldiers  = std::max (1, (int) std::lround (v[pSize]));
            nActive   = std::min (NE, soldiers);
            perBody   = (double) soldiers / nActive;
            ragged    = v[pRagged] / 100.0;
            spread    = v[pSpread] / 100.0;
            speedP    = v[pSpeed];
            fightP    = v[pFight] / 100.0;
            mood      = std::max (0, std::min (kMoodCount - 1, (int) std::lround (v[pMood])));
            envIdx    = std::max (0, std::min (kEnvCount - 1, (int) std::lround (v[pEnvironment])));
            formation = std::max (0, std::min (7, (int) std::lround (v[pFormation])));
            distT     = v[pDistance];
            depthT    = v[pDepth];
            frontage  = v[pFrontage] * sk::pi / 180.0;
            glideS    = v[pGlide];
            width     = v[pWidth] / 100.0;
            nBanners  = std::max (1, std::min (NBan, (int) std::lround (v[pBanners])));
            bearing[0] = v[pBearing1] * sk::pi / 180.0;
            bearing[1] = v[pBearing2] * sk::pi / 180.0;
            bearing[2] = v[pBearing3] * sk::pi / 180.0;
            wheel     = v[pWheel] * sk::pi / 180.0;
            syncOn    = v[pSync] > 0.5f;
            chargeOn  = v[pCharge] > 0.5f;
            chargeS   = std::max (0.5, (double) v[pChargeTime]);
            haltM     = v[pHalt];
            journeyP  = v[pJourney] / 100.0;
            route     = std::max (0, std::min (2, (int) std::lround (v[pRoute])));
            reach     = v[pReach];
            walkS     = v[pWalk];
            tide      = v[pTide] / 100.0;
            ebb       = v[pEbb] / 100.0;
            milling   = v[pMilling] / 100.0;
            stepsAmt  = v[pSteps] / 100.0;
            armour    = v[pArmour] / 100.0;
            voicesAmt = v[pVoices] / 100.0;
            drumsAmt  = v[pDrums] / 100.0;
            hornsAmt  = v[pHorns] / 100.0;
            weight    = v[pWeight];
            room      = v[pRoom] / 100.0;
            wind      = v[pWind] / 100.0;
            sens      = v[pSensitivity] / 100.0;
            levelLin  = sk::dbToLin (v[pLevel]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            // the environment: ground, room, echoes, air
            const auto& ep = envTable (envIdx);
            ground    = ep.ground;
            groundRefl = ep.refl;
            bounce    = ep.bounce * std::min (1.0, room * 2.0);
            air       = ep.air;
            const double rs = std::min (2.0, room * 2.0);
            revAmt    = ep.rev * rs;
            cliffs    = std::min (1.0, ep.cliffs * rs);
            cliffM    = ep.cliffM;
            reverb.set (ep.size, std::max (0.3, ep.decay * (0.6 + 0.8 * room)), 7000.0 - 4000.0 * air, 1.0);

            const double xo = v[pCrossover] > 0.5f ? 120.0 : 80.0;
            if (xo != xover) { xover = xo; lfeA.lowpass (sr, xover, 0.7071); lfeB.lowpass (sr, xover, 0.7071); }

            rebuild();
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            capture (0.5 * (inL + inR));
            if (++ctl >= kCtl) { ctl = 0; control(); }

            spatial.begin (bus);
            spatial.begin (dBus);
            spatial.begin (cBus);
            const int nv = bus.n;
            const bool bin = spatial.binaural();
            double rev = 0.0, sumG = 0.0, lfeAcc = 0.0;
            const float* a = mAudio.data();

            for (int i = 0; i < NE; ++i)
            {
                auto& e = ents[(size_t) i];
                e.gain += (e.gTgt - e.gain) * 0.0015;
                sumG += e.gain;
                if (e.gain < 1.0e-4 && e.gTgt == 0.0)
                {
                    e.gain = 0.0;
                    for (auto& vx : e.vox) vx.on = false;
                    continue;
                }

                // this body's sounds: every voice it is playing
                double x = 0.0;
                for (auto& vx : e.vox)
                {
                    if (! vx.on) continue;
                    if (vx.wait > 0) { --vx.wait; continue; }
                    const int i0 = (int) vx.pos;
                    const double fr = vx.pos - i0;
                    const int i1 = std::min (i0 + 1, std::min ((int) vx.end, (vx.slot + 1) * cap - 1));
                    const double smp = a[(size_t) i0] * (1.0 - fr) + a[(size_t) i1] * fr;
                    const double fi = std::min (1.0, (vx.pos - vx.start + 1.0) / (0.0008 * sr));
                    const double fo = std::min (1.0, (vx.end - vx.pos) / std::max (1.0, vx.fade));
                    x += smp * vx.gain * fi * fo;
                    vx.pos += vx.rate * e.dop;
                    if (vx.pos >= vx.end) vx.on = false;
                }

                // the reflection off the ground
                e.refl.push (x);
                e.bG += (e.bGT - e.bG) * 0.002;
                if (e.bG > 1.0e-4) x += e.refl.read (e.bDelta) * e.bG;

                x = e.body.process (e.tone.process (x));
                x = e.g2.process (e.g1.process (x));
                x = e.lpB.process (e.lpA.process (x));

                e.lvl += (e.lvlT - e.lvl) * 0.003;
                const double v = x * e.lvl * e.gain;
                e.env.process (v);

                sk::approach (e.cur, e.tgt, 0.003, nv);
                sk::approach (e.dCur, e.dTgt, 0.003, nv);
                bus.add (v, e.cur);
                dBus.add (v, e.dCur);
                if (bin)
                {
                    e.binG += (e.binGT - e.binG) * 0.003;
                    if (e.binG > 1.0e-4) e.obj.process (v, e.binG, bus.earL, bus.earR);
                }
                if (cliffMix > 1.0e-4)
                {
                    sk::approach (e.cCur, e.cTgt, 0.003, nv);
                    cBus.add (v, e.cCur);
                }
                rev += v * e.send;
                lfeAcc += v;
            }

            const double norm = levelLin * kMakeup / std::pow (std::max (sumG, 1.0), 0.45);
            bus.scaleAll (norm);
            rev *= norm;

            // Spread above 100%: each speaker gets its own velvet-noise decorrelation
            for (int c = 0; c < nv; ++c)
            {
                auto& r = vRing[(size_t) c];
                r.push (dBus.v[c] * norm);
                double y = 0.0;
                for (int k = 0; k < kTaps; ++k) y += r.readInt (vTapD[(size_t) c][(size_t) k]) * vTapG[(size_t) c][(size_t) k];
                bus.v[c] += y;
            }

            // Cliffs: each body's echo, from the opposite side
            cliffMix += (cliffs - cliffMix) * 0.0005;
            if (cliffMix > 1.0e-4)
            {
                cliffD += (cliffDT - cliffD) * 0.00005;
                const double fb = 0.18 + 0.25 * cliffs;
                for (int c = 0; c < nv; ++c)
                {
                    auto& r = cRing[(size_t) c];
                    const double y = cLp[(size_t) c].process (r.read (std::min (cliffD, (double) r.size - 4.0)));
                    r.push (cBus.v[c] * norm + y * fb);
                    bus.v[c] += y * cliffMix * 0.9;
                }
            }

            double rl = 0.0, rr = 0.0, lines[8];
            const double rin = rev * revAmt;
            reverb.processMulti (rin - revHp.process (rin), lines, rl, rr);
            spatial.reverb (bus, lines, rl, rr);

            bus.dryL = 0.0;
            bus.dryR = 0.0;
            spatial.render (bus, out);

            const bool surround = spatial.outputs() > 2;
            if (surround) out[3] = lfeB.process (lfeA.process (lfeAcc * norm)) * lfeSend;

            // fold-down check (and listening to it). Measured above 300 Hz: the
            // low end of close bodies always adds up, the combing is above it.
            double h[sk::MaxOut];
            for (int c = 0; c < sk::MaxOut; ++c) h[c] = foldHp[(size_t) c].process (out[c]);
            double pf, pr;
            if (surround)
            {
                const double lo = out[0] + 0.7071 * (out[2] + out[4] + out[6]);
                const double ro = out[1] + 0.7071 * (out[2] + out[5] + out[7]);
                const double hlo = h[0] + 0.7071 * (h[2] + h[4] + h[6]);
                const double hro = h[1] + 0.7071 * (h[2] + h[5] + h[7]);
                pf = hlo * hlo + hro * hro;
                pr = h[0] * h[0] + h[1] * h[1] + h[2] * h[2]
                   + 0.5 * (h[4] * h[4] + h[5] * h[5] + h[6] * h[6] + h[7] * h[7]);
                if (foldListen)
                {
                    out[0] = lo * 0.6; out[1] = ro * 0.6;
                    for (int c = 2; c < sk::MaxOut; ++c) out[c] = 0.0;
                }
            }
            else
            {
                const double m = out[0] + out[1], hm = h[0] + h[1];
                pf = 0.5 * hm * hm;
                pr = 0.5 * (h[0] * h[0] + h[1] * h[1]);
                if (foldListen) out[0] = out[1] = 0.5 * m;
            }
            foldP += (pf - foldP) * foldK;
            foldR += (pr - foldR) * foldK;

            limiter.process (out, spatial.outputs());
        }

        void fillView (View& vw) const
        {
            for (int i = 0; i < NE; ++i)
            {
                const auto& e = ents[(size_t) i];
                auto& o = vw.e[(size_t) i];
                o.x = (float) e.x; o.y = (float) e.y;
                o.gain = (float) e.gain;
                o.act = (float) std::min (1.0, e.env.v / std::max (refPeak * 0.6, 1.0e-4));
                o.banner = e.banner;
            }
            for (int b = 0; b < NBan; ++b) { vw.bannerAz[b] = (float) bRelAz[b]; vw.bannerDist[b] = (float) bRelD[b]; }
            vw.lx = (float) lx; vw.ly = (float) ly; vw.heading = (float) lh; vw.tide = (float) tideNow;
            vw.dist = (float) distEff;
            vw.depth = (float) depthNow;
            vw.charge = (float) chargeNow;
            vw.spread = (float) spread;
            vw.wind = (float) wind;
            vw.cliffs = (float) cliffs;
            vw.cliffDist = (float) cliffM;
            vw.onset = (float) excite;
            vw.foldValid = foldR > 1.0e-9;
            vw.foldDb = vw.foldValid ? (float) (10.0 * std::log10 (std::max (foldP, 1.0e-12) / foldR)) : 0.0f;
            vw.foldListen = foldListen;
            vw.banners = nBanners;
            vw.formation = formation;
            vw.ranks = nActive;
            vw.mode = (int) spatial.mode();
            vw.step = (float) excite; vw.cry = (float) cryPulse; vw.spm = (float) spmSmooth; vw.fight = (float) fightP;
            vw.soldiers = soldiers; vw.mood = mood; vw.environment = envIdx;
            for (int s = 0; s < SLOTS; ++s) vw.slotLen[(size_t) s] = (float) (meta (s, 0) / sr);
            vw.armed = armed; vw.recording = recording;
            if (recording) vw.slotLen[(size_t) recSlot] = (float) (recLen / sr);
        }

    private:
        static constexpr int kCtl = 32;
        static constexpr int kTaps = 18;
        static constexpr int kVox = 10;
        static constexpr double kMakeup = 1.4;

        // ---- moods and environments -------------------------------------------------
        struct MoodP { double tight, pitch, tone, gain, tempo, voice, gear, chant, ragged, fight; };
        static const MoodP& moodTable (int m)
        {
            static const MoodP t[kMoodCount] = {
                //  tight  pitch  tone   gain  tempo voice gear  chant ragged fight
                {   0.60,  0.0,   0.0,   0.80, 1.00, 0.10, 0.80, 0.00, 0.20, 0.60 },   // Calm
                {   0.20, -1.5,  -3.0,   0.70, 0.88, 0.15, 0.70, 0.00, 0.60, 0.50 },   // Weary
                {   0.90, -0.8,  -1.5,   1.00, 1.00, 0.25, 1.00, 0.15, 0.10, 0.90 },   // Grim
                {   0.70,  0.4,   1.0,   1.00, 1.04, 0.55, 1.00, 0.25, 0.25, 1.00 },   // Eager
                {   0.50,  0.0,   2.0,   1.12, 1.10, 1.00, 1.15, 0.45, 0.40, 1.30 },   // Fierce
                {   0.95,  0.4,   2.0,   1.00, 1.00, 0.80, 1.00, 0.70, 0.10, 0.90 },   // Triumphant
                {   0.03,  1.0,   1.5,   0.90, 1.35, 1.20, 1.20, 0.00, 1.00, 1.10 },   // Panicked
            };
            return t[m];
        }
        struct EnvP { int ground; double refl, bounce, rev, decay, size, cliffs, cliffM, air; };
        static const EnvP& envTable (int i)
        {
            //  ground (0 stone, 1 earth, 2 grass, 3 wood, 4 mud, 5 snow)
            static const EnvP t[kEnvCount] = {
                { 2, 0.25, 0.50, 0.10, 1.0, 1.8, 0.00, 120.0, 0.50 },   // Open Field
                { 1, 0.45, 0.30, 0.35, 1.8, 1.2, 0.12,  55.0, 0.70 },   // Forest
                { 0, 0.85, 0.80, 0.30, 2.8, 2.0, 0.75, 230.0, 0.45 },   // Mountain Pass
                { 0, 0.85, 0.85, 0.50, 2.2, 1.2, 0.55,  35.0, 0.50 },   // Courtyard
                { 0, 0.85, 0.85, 0.45, 1.7, 1.0, 0.65,  22.0, 0.50 },   // Stone Streets
                { 0, 0.85, 0.70, 0.85, 3.8, 1.4, 0.20,  18.0, 0.60 },   // Great Hall
                { 4, 0.08, 0.08, 0.22, 1.3, 1.0, 0.00, 120.0, 0.85 },   // Swamp
                { 5, 0.08, 0.10, 0.15, 1.5, 1.8, 0.22, 160.0, 0.40 },   // Snowfield
                { 1, 0.45, 0.35, 0.04, 0.7, 2.0, 0.10, 300.0, 0.30 },   // Desert
                { 3, 0.60, 0.80, 0.25, 1.4, 1.3, 0.35,  28.0, 0.50 },   // Bridge
            };
            return t[i];
        }

        // a playing sound of yours
        struct Vox
        {
            bool on = false;
            int slot = 0, wait = 0;
            double pos = 0, end = 0, start = 0, rate = 1, gain = 0, fade = 64;
        };

        struct Entity
        {
            // traits
            double rJx = 0, rJy = 0, rTime = 0, rTone = 0, rLvl = 0, rSize = 0, rBodyF = 0, rBodyG = 0, rSkA = 0, rSkR = 0;
            // place
            double x = 0, y = 10, tx = 0, ty = 10, az = 0, r = 10, rPrev = -1, dop = 1;
            double keyFb = 0, keyLr = 0, keyRip = 0;
            double skA = 0, skR = 0.5, skTimer = 0;
            double gW1 = 0.4, gW2 = 0.5, gPh1 = 0, gPh2 = 0;   // its own slow walk about its patch
            int banner = 0;
            bool fresh = true;
            // its gait and its sounds
            long long lastStep = -1;
            std::array<Vox, kVox> vox {};
            // sound
            double gain = 0, gTgt = 0, lvl = 0, lvlT = 0, send = 0.2, bG = 0, bGT = 0, bDelta = 0;
            sk::Biquad tone, body, g1, g2;
            sk::Lp1 lpA, lpB;
            sk::Env env;
            sk::Ring refl;
            double gust = 0, gustT = 0, gustTimer = 0;
            // where it goes
            sk::Pan cur {}, tgt {}, dCur {}, dTgt {}, cCur {}, cTgt {};
            double binG = 0, binGT = 0;
            sk::BinObj obj;
            sk::Rng rng;
        };

        void resetEntity (Entity& e)
        {
            e.tone.reset(); e.body.reset(); e.g1.reset(); e.g2.reset();
            e.lpA.s = e.lpB.s = 0.0;
            e.env.v = 0.0;
            e.refl.clear();
            e.obj.reset();
            e.gain = e.lvl = e.bG = e.binG = 0.0;
            for (auto& v : e.vox) v.on = false;
            e.lastStep = -1; e.dop = 1.0; e.rPrev = -1.0;
            e.cur = e.tgt = e.dCur = e.dTgt = e.cCur = e.cTgt = sk::Pan {};
            e.fresh = true;
        }

        // Everything that only changes with the parameters (filters).
        void rebuild()
        {
            const auto& mo = moodTable (mood);
            for (auto& e : ents)
            {
                e.tone.highShelf (sr, 2500.0, ragged * 6.0 * e.rTone + mo.tone);
                e.body.peaking (sr, 280.0 * std::pow (2.0, 3.6 * e.rBodyF), 1.6, ragged * 7.0 * e.rBodyG);   // its own body
                switch (ground)
                {
                    case 0:  e.g1.highShelf (sr, 3500.0, 2.5);   e.g2.peaking (sr, 2200.0, 1.0, 1.5); break;   // stone
                    case 1:  e.g1.lowShelf (sr, 220.0, 1.5);     e.g2.highShelf (sr, 5000.0, -3.0);   break;   // earth
                    case 2:  e.g1.highShelf (sr, 2800.0, -5.0);  e.g2.peaking (sr, 7000.0, 1.5, 2.0); break;   // grass
                    case 3:  e.g1.peaking (sr, 260.0, 1.2, 4.5); e.g2.peaking (sr, 950.0, 2.0, 2.0);  break;   // wood
                    case 4:  e.g1.lowpass (sr, 2600.0, 0.7);     e.g2.peaking (sr, 380.0, 1.0, 4.0);  break;   // mud
                    default: e.g1.highShelf (sr, 2200.0, -9.0);  e.g2.highpass (sr, 110.0, 0.7);      break;   // snow
                }
            }
        }

        float meta (int s, int k) const { return mMeta[(size_t) (s * 3 + k)]; }
        void setMeta (int s, float len, float peak, float flag)
        {
            mMeta[(size_t) (s * 3)] = len; mMeta[(size_t) (s * 3 + 1)] = peak; mMeta[(size_t) (s * 3 + 2)] = flag;
        }
        bool slotValid (int s) const { return meta (s, 0) > 64.0f && ! (recording && s == recSlot); }

        bool bankFull (int bank) const
        {
            for (int k = 0; k < kBankCount[bank]; ++k) if (meta (kBankFirst[bank] + k, 0) < 1.0f) return false;
            return true;
        }

        // Listening: the armed bank's next empty slot records the next sound on the input
        void capture (double x)
        {
            preRing.push (x);
            const double f = capFast.process (x), sl = capSlow.process (x);
            if (capRefr > 0) --capRefr;

            if (recording)
            {
                float* dst = mAudio.data() + (size_t) recSlot * (size_t) cap;
                dst[recLen++] = (float) x;
                recPeak = std::max (recPeak, std::abs (x));
                recQuiet = f < recPeak * 0.004 ? recQuiet + 1 : 0;
                const bool newHit = recLen > (int) (0.14 * sr) && f > sl * (2.2 - sens) && f > recPeak * 0.3;
                if (recLen >= cap - 1 || (recLen > (int) (0.06 * sr) && recQuiet > (int) (0.03 * sr)) || newHit)
                {
                    recording = false;
                    capRefr = (int) (0.08 * sr);
                    const int fadeN = std::min (recLen / 4, (int) (0.006 * sr));
                    for (int i = 0; i < fadeN; ++i) dst[recLen - 1 - i] *= (float) i / (float) fadeN;
                    if (recPeak > 1.0e-4 && recLen > (int) (0.02 * sr)) setMeta (recSlot, (float) recLen, (float) recPeak, 1.0f);
                    else setMeta (recSlot, 0.0f, 0.0f, 0.0f);
                    if (armed >= 0 && bankFull (armed)) armed = -1;
                }
                return;
            }

            if (armed < 0 || ! captureAllowed || capRefr > 0) return;
            const double thresh = sk::dbToLin (-22.0 - 38.0 * sens);
            if (f > thresh && f > sl * (2.0 - 0.9 * sens) + 1.0e-5)
            {
                recSlot = -1;
                for (int k = 0; k < kBankCount[armed] && recSlot < 0; ++k) if (meta (kBankFirst[armed] + k, 0) < 1.0f) recSlot = kBankFirst[armed] + k;
                if (recSlot < 0) { armed = -1; return; }
                setMeta (recSlot, 0.0f, 0.0f, 0.0f);
                recording = true;
                recLen = 0; recPeak = 0.0; recQuiet = 0;
                float* dst = mAudio.data() + (size_t) recSlot * (size_t) cap;   // a few ms of pre-roll so the attack is kept
                for (int k = (int) (0.004 * sr); k >= 1; --k) dst[recLen++] = (float) preRing.readInt (k);
            }
        }

        // a random sound of a bank (not the one it played last, when it has others); -1 if the bank is empty
        int pickFrom (Entity& e, int bank)
        {
            int valid[8], n = 0;
            for (int k = 0; k < kBankCount[bank]; ++k)
                if (slotValid (kBankFirst[bank] + k)) valid[n++] = kBankFirst[bank] + k;
            if (n == 0) return -1;
            int s = valid[e.rng.below (n)];
            if (n > 1 && s == lastPick[(size_t) bank]) s = valid[(int) ((std::find (valid, valid + n, s) - valid) + 1) % n];
            lastPick[(size_t) bank] = s;
            return s;
        }

        // start one of your sounds on a body (heard after its time of flight, and `delayS` more)
        void startVox (Entity& e, int slot, double rate, double gain, double maxLenS, double delayS, double fadeS = 0.012)
        {
            if (slot < 0) return;
            Vox* best = &e.vox[0];
            for (auto& v : e.vox)
            {
                if (! v.on) { best = &v; break; }
                if (v.pos - v.start > best->pos - best->start) best = &v;
            }
            const double len = meta (slot, 0);
            best->on = true;
            best->slot = slot;
            best->start = (double) slot * cap;
            best->pos = best->start;
            best->rate = rate;
            best->end = best->start + std::min (len, maxLenS * sr * rate);
            best->fade = std::min ((best->end - best->start) * 0.3, fadeS * sr * rate);
            best->gain = gain / std::max ((double) meta (slot, 1), 0.05);
            best->wait = (int) ((std::min (1.6, e.r / 343.0) + delayS) * sr);
        }

        double pitchRate (Entity& e, double extraSemi = 0.0) const
        {
            const auto& mo = moodTable (mood);
            return std::pow (2.0, (weight + mo.pitch + extraSemi + ragged * 1.6 * e.rSize) / 12.0);
        }

        // ---- the army's gait --------------------------------------------------------
        void footfall (Entity& e, long long stepNo)
        {
            const auto& mo = moodTable (mood);
            const double fightEff = sk::clampd (fightP * mo.fight, 0.0, 1.0);
            const double stepPeriod = 60.0 / std::max (20.0, spmSmooth);
            if (stepsAmt <= 0.0) return;
            const double nf = perBody * (1.0 - 0.85 * fightEff);
            int n = (int) nf;
            if (e.rng.uni() < nf - n) ++n;
            n = std::min (n, 6);
            const double accent = (stepNo % 4 == 0) ? 1.12 : 1.0;
            for (int j = 0; j < n; ++j)
            {
                const double jitter = j == 0 ? 0.0 : e.rng.uni() * stepPeriod * 0.85;
                startVox (e, pickFrom (e, bSteps), pitchRate (e, 0.3 * ragged * e.rng.bip()),
                          stepsAmt * mo.gain * accent * (0.75 + 0.25 * e.rng.uni()) * (1.0 + 0.12 * ragged * e.rLvl),
                          0.9, jitter + e.rng.uni() * ragged * 0.01);
                if (armour > 0.0 && e.rng.uni() < armour * mo.gear * 0.75)
                    startVox (e, pickFrom (e, bGear), pitchRate (e, 0.5 * e.rng.bip()), armour * mo.gain * 0.6 * (0.6 + 0.4 * e.rng.uni()),
                              1.2, jitter + 0.004 + 0.05 * e.rng.uni());
            }
        }

        // a clash, now and then a grunt and a rattle of gear
        void fightEvent (Entity& e)
        {
            const auto& mo = moodTable (mood);
            startVox (e, pickFrom (e, bFight), pitchRate (e, 0.5 * e.rng.bip() * (1.0 + 3.0 * ragged)), (0.6 + 0.4 * e.rng.uni()) * mo.gain,
                      0.25 + 1.0 * e.rng.uni(), 0.0);
            if (armour > 0.0 && e.rng.uni() < armour * 0.6)
                startVox (e, pickFrom (e, bGear), pitchRate (e, e.rng.bip()), armour * 0.55 * (0.6 + 0.4 * e.rng.uni()), 1.0, 0.01 + 0.04 * e.rng.uni());
            if (voicesAmt > 0.0 && e.rng.uni() < voicesAmt * mo.voice * 0.35)
                startVox (e, pickFrom (e, bVoices), pitchRate (e, 2.0 * e.rng.uni()), voicesAmt * 0.7, 0.5, 0.0);
        }

        // someone shouts
        void shoutEvent (Entity& e)
        {
            startVox (e, pickFrom (e, bVoices), pitchRate (e, 1.5 * e.rng.bip()), voicesAmt * (0.4 + 0.4 * e.rng.uni()), 0.5 + 1.3 * e.rng.uni(), 0.0, 0.03);
        }

        // everyone, on one sound, a little apart
        void chant()
        {
            const int slot = pickFrom (ents[0], bVoices);
            if (slot < 0 || voicesAmt <= 0.0) return;
            const auto& mo = moodTable (mood);
            cryPulse = 1.0;
            for (int i = 0; i < nActive; ++i)
            {
                auto& e = ents[(size_t) i];
                const double apart = ragged * 0.35 * e.rTime + (1.0 - mo.tight) * 0.12 * e.rTime;
                startVox (e, slot, pitchRate (e, 0.5 * e.rng.bip()), voicesAmt * 0.8, 2.8, apart, 0.15);
            }
        }

        void horn()
        {
            if (hornsAmt <= 0.0) return;
            auto& e = ents[(size_t) std::min (nActive - 1, gRng.below (nActive))];
            startVox (e, pickFrom (e, bHorns), pitchRate (e, 0.5 * e.rng.bip()), hornsAmt, 3.2, 0.0, 0.2);
        }

        void drumBeat (long long stepNo)
        {
            if (drumsAmt <= 0.0 || spmSmooth < 15.0) return;
            const bool accent = stepNo % 4 == 0;
            for (int k = 0; k < (nActive > 1 ? 2 : 1); ++k)   // two drummers, one at each end of the band
            {
                auto& e = ents[(size_t) (k == 0 ? 0 : nActive / 2)];
                startVox (e, pickFrom (e, bDrums), (accent ? 0.85 : 1.0) * (0.97 + 0.06 * e.rng.uni()), drumsAmt * (accent ? 1.0 : 0.7), 1.0, 0.0);
            }
        }

        // Where copy k of m stands for its banner, in the banner's own frame
        // (+y towards the banner, metres), plus its order keys for Stagger.
        void layout (Entity& e, int k, int m, double D, double P, double dt)
        {
            const double F = frontage;
            double lx = 0.0, ly = D, a = 0.0, rr = D;
            bool polar = true;
            double fb = 0.0, lr = 0.5;
            m = std::max (m, k + 1);
            switch (formation)
            {
                case 0:   // Phalanx: ranks of a line across the front
                {
                    const int R0 = std::max (1, std::min ({ 1 + (int) std::floor (P / 6.0), 6, m }));
                    const int perRow = (m + R0 - 1) / R0;
                    const int R = (m + perRow - 1) / perRow;
                    const int row = k / perRow, col = k % perRow;
                    const int inRow = row == R - 1 ? m - perRow * (R - 1) : perRow;
                    const double u = inRow > 1 ? (col + 0.5) / inRow - 0.5 : 0.0;
                    a = u * F; rr = D + (R > 1 ? row * P / (R - 1) : 0.0);
                    fb = R > 1 ? (double) row / (R - 1) : 0.0; lr = u + 0.5;
                    break;
                }
                case 1:   // Wedge: the tip nearest, widening behind
                {
                    const int j = (int) std::floor ((std::sqrt (8.0 * k + 1.0) - 1.0) * 0.5);
                    const int idx = k - j * (j + 1) / 2;
                    const int J = (int) std::floor ((std::sqrt (8.0 * (m - 1) + 1.0) - 1.0) * 0.5) + 1;
                    const double u = j > 0 ? (double) idx / j - 0.5 : 0.0;
                    const double span = J > 1 ? (double) j / (J - 1) : 0.0;
                    a = u * F * span; rr = D + (J > 1 ? j * P / (J - 1) : 0.0);
                    fb = span; lr = u * span + 0.5;
                    break;
                }
                case 2:   // Flank: two wings to the sides
                {
                    const double side = (k % 2) ? 1.0 : -1.0;
                    const int kk = k / 2, mm = (m + 1) / 2;
                    const double u = mm > 1 ? (double) kk / (mm - 1) - 0.5 : 0.0;
                    a = side * 0.35 * sk::pi + u * F * 0.5;
                    rr = D + sk::frac (kk * 0.6180339887) * P;
                    fb = sk::frac (kk * 0.6180339887); lr = side < 0 ? 0.25 + 0.25 * u : 0.75 + 0.25 * u;
                    break;
                }
                case 3:   // Encircle: an arc behind and to the sides
                {
                    const double span = sk::clampd (F * 1.6 + sk::pi / 3.0, sk::pi / 3.0, 1.6 * sk::pi);
                    const double u = m > 1 ? (double) k / (m - 1) - 0.5 : 0.0;
                    a = sk::pi + u * span;
                    rr = D + sk::frac (k * 0.6180339887) * P;
                    fb = sk::frac (k * 0.6180339887); lr = 0.5 - u;
                    break;
                }
                case 4:   // Ring: evenly around you
                {
                    a = sk::twoPi * k / m;
                    rr = D + ((k % 2) ? P * 0.5 : 0.0);
                    fb = (k % 2) ? 1.0 : 0.0; lr = 0.5 + 0.5 * std::sin (a);
                    break;
                }
                case 5:   // Column: a marching file passing across in front of you
                {
                    polar = false;
                    const double s = 1.2 + P * 0.12;
                    const double half = std::max (25.0, 1.5 * D);
                    const double total = m * s + 2.0 * half;
                    const double t = sk::frac ((colPos - k * s) / total) * total;
                    const double nx = t - total * 0.5;
                    if (std::abs (nx - e.tx) > total * 0.5 && ! e.fresh) e.fresh = true;   // wrapped round: jump while silent
                    lx = nx; ly = D + ((k % 2) ? 0.8 : 0.0);
                    e.tx = nx;
                    edge = sk::clampd ((total * 0.5 - std::abs (nx)) / 10.0, 0.0, 1.0);
                    fb = (double) k / std::max (1, m - 1); lr = fb;
                    break;
                }
                case 6:   // Skirmish: loose, each roaming its own patch
                {
                    e.skTimer -= dt * (0.15 + 0.9 * pace);
                    if (e.skTimer <= 0.0)
                    {
                        e.skTimer = 0.6 + 1.8 * e.rng.uni();
                        e.skA = sk::clampd (e.rSkA * 0.5 + 0.35 * e.rng.bip(), -0.5, 0.5);
                        e.skR = sk::clampd (e.rSkR + 0.4 * e.rng.bip(), 0.0, 1.0);
                    }
                    a = e.skA * F; rr = D + e.skR * P;
                    fb = e.rSkR; lr = e.rSkA * 0.5 + 0.5;
                    break;
                }
                default:  // Testudo: a tight block
                {
                    polar = false;
                    const int side = std::max (1, (int) std::ceil (std::sqrt ((double) m)));
                    const int col = k % side, row = k / side;
                    const double sp = 0.9 + P * 0.02;
                    lx = (col - (side - 1) * 0.5) * sp; ly = D + row * sp;
                    fb = side > 1 ? (double) row / (side - 1) : 0.0; lr = side > 1 ? (double) col / (side - 1) : 0.5;
                    break;
                }
            }
            if (polar) { lx = rr * std::sin (a); ly = rr * std::cos (a); }
            e.keyFb = sk::clampd (fb, 0.0, 1.0);
            e.keyLr = sk::clampd (lr, 0.0, 1.0);
            e.keyRip = sk::frac (std::atan2 (lx, ly) / sk::twoPi + bearing[e.banner] / sk::twoPi + 1.0);
            locX = lx; locY = ly;
        }

        // Control rate: positions, distances, gait, pans.
        void control()
        {
            const double dt = kCtl / sr;
            excite *= std::exp (-dt * 8.0);
            cryPulse *= std::exp (-dt * 3.0);
            const auto& mo = moodTable (mood);

            const double kG = glideS > 0.01 ? 1.0 - std::exp (-dt / (glideS / 3.0)) : 1.0;
            if (snapAll) { distNow = distT; depthNow = depthT; }
            distNow  += (distT - distNow) * kG;
            depthNow += (depthT - depthNow) * kG;

            chargeNow = sk::clampd (chargeNow + (chargeOn ? 1.0 : -1.0) * dt / chargeS, 0.0, 1.0);
            const double ease = chargeNow * chargeNow * (3.0 - 2.0 * chargeNow);
            distEff = distNow + (haltM - distNow) * ease;

            // the tide: the whole army is pushed toward you or pulled away, and surges and falls back by itself
            tideNow = sk::clampd (tide + ebb * 1.6 * (ebbDrift.process (gRng, kCtl) - 0.5), -1.0, 1.0);
            distEff *= sk::clampd (1.0 - 0.6 * tideNow, 0.3, 1.8);

            // you, on your route through the army (it stays where it is)
            {
                double u = journeyP;
                if (walkS > 0.5) { walkT += dt; u = 0.5 - 0.5 * std::cos (sk::pi * walkT / walkS); }   // there and back, easing at the ends
                double tx = 0.0, ty = 0.0, hT = 0.0;
                if (route == 0) ty = reach * u;
                else
                {
                    const double side = route == 1 ? -1.0 : 1.0, a = u * sk::pi * 0.5;
                    tx = side * 0.7 * reach * (1.0 - std::cos (a));
                    ty = reach * std::sin (a);
                    double cx = 0.0, cy = 0.0;
                    for (int b = 0; b < nBanners; ++b) { cx += distEff * std::sin (bearing[b] + orbit); cy += distEff * std::cos (bearing[b] + orbit); }
                    cx /= nBanners; cy /= nBanners;
                    hT = std::hypot (cx - tx, cy - ty) > 4.0 ? std::atan2 (cx - tx, cy - ty) : lh;   // look at the army
                }
                const double dh = sk::wrapPi (hT - lh);
                lx += (tx - lx) * 0.25; ly += (ty - ly) * 0.25;
                lh += dh * 0.05;
            }

            // the step clock: charging, they run
            const bool chargeMoving = chargeNow > 0.001 && chargeNow < 0.999;
            const double spmTarget = (syncOn ? bpmNow : speedP) * mo.tempo * (chargeMoving ? 1.5 : 1.0);
            spmSmooth += (spmTarget - spmSmooth) * std::min(1.0, dt * 2.0);
            if (snapAll) spmSmooth = spmTarget;
            const double stepRate = spmSmooth / 60.0;
            gPhase += stepRate * dt;
            const long long gStep = (long long) std::floor (gPhase);
            bool globalStep = false;
            if (lastGlobal < 0) lastGlobal = gStep;
            else if (gStep > lastGlobal) { lastGlobal = gStep; globalStep = true; }
            const double phSpread = sk::clampd (1.0 - mo.tight + ragged * 0.6, 0.015, 1.0);
            const double fightEff = sk::clampd (fightP * mo.fight, 0.0, 1.0);

            orbit = sk::wrapPi (orbit + wheel * dt);
            colPos += stepRate * 0.8 * dt;
            if (colPos > 1.0e6) colPos -= 1.0e6;
            pace = sk::clampd (spmSmooth / 150.0, 0.1, 1.0);
            cliffDT = sk::clampd (2.0 * cliffM / 343.0 * sr, 1.0, (double) cRing[0].size - 8.0);
            if (cliffD < 0.0) cliffD = cliffDT;

            const double kMove = snapAll ? 1.0 : 1.0 - std::exp (-dt / 0.45);
            const int nv = spatial.channels();
            const bool bin = spatial.binaural();
            double peak = 0.0;

            for (int b = 0; b < NBan; ++b)   // where each banner is, seen from where you are
            {
                const double th = bearing[b] + orbit, dx = distEff * std::sin (th) - lx, dy = distEff * std::cos (th) - ly;
                const double rx = dx * std::cos (lh) - dy * std::sin (lh), ry = dx * std::sin (lh) + dy * std::cos (lh);
                bRelAz[b] = std::atan2 (rx, ry); bRelD[b] = std::hypot (rx, ry);
            }
            const double gaitAmp = milling * (0.8 + 0.5 * std::sqrt (std::max (1.0, distEff)));

            const double s1 = std::min (spread, 1.0), s2 = sk::clampd (spread - 1.0, 0.0, 1.0);
            const double pointAmt = std::cos (s2 * sk::pi * 0.5), diffAmt = std::sin (s2 * sk::pi * 0.5);
            const double spill = s1 * 0.9;

            const bool chargeEdge = chargeOn && ! lastCharge;
            const bool fightHigh = fightEff > 0.5;
            const bool fightEdge = fightHigh && ! lastFightHigh;
            lastCharge = chargeOn; lastFightHigh = fightHigh;

            for (int i = 0; i < NE; ++i)
            {
                auto& e = ents[(size_t) i];
                const bool active = i < nActive;
                e.banner = i % nBanners;
                const int k = i / nBanners;
                const int m = std::max (1, (nActive - e.banner + nBanners - 1) / nBanners);
                edge = 1.0;
                layout (e, k, m, distEff, depthNow, dt);

                // into the listener's frame (+x right, +y front), plus ragged
                const double th = bearing[e.banner] + orbit;
                double X = locX * std::cos (th) + locY * std::sin (th);
                double Y = -locX * std::sin (th) + locY * std::cos (th);
                X += ragged * e.rJx * (1.2 + 0.04 * distEff);
                Y += ragged * e.rJy * (0.8 + 0.08 * depthNow);

                // Milling: each body walks its own slow meander about its place
                if (gaitAmp > 0.0)
                {
                    e.gPh1 += e.gW1 * dt; e.gPh2 += e.gW2 * dt;
                    X += gaitAmp * std::sin (e.gPh1);
                    Y += gaitAmp * 0.8 * std::sin (e.gPh2);
                }

                // Journey: where it is from where YOU are, facing the way you face
                {
                    const double dx = X - lx, dy = Y - ly;
                    X = dx * std::cos (lh) - dy * std::sin (lh);
                    Y = dx * std::sin (lh) + dy * std::cos (lh);
                }

                const bool snap = e.fresh || snapAll || e.gain < 1.0e-4;
                if (snap) { e.x = X; e.y = Y; }
                else { e.x += (X - e.x) * kMove; e.y += (Y - e.y) * kMove; }
                e.r = sk::clampd (std::hypot (e.x, e.y), 0.3, 400.0);
                e.az = std::atan2 (e.x, e.y);
                const double rear = bin ? 0.0 : std::max (0.0, -std::cos (e.az));   // behind you: duller and a little quieter (the head and ears shade it)

                // true doppler: how fast this body is closing on you or leaving
                if (snap || e.rPrev < 0.0) { e.dop = 1.0; }
                else
                {
                    const double vr = (e.r - e.rPrev) / dt;
                    e.dop += (sk::clampd (343.0 / (343.0 + vr), 0.9, 1.1) - e.dop) * 0.3;
                }
                e.rPrev = e.r;

                // level: 1/r (held flat inside 1 m), ragged, wind, the column's ends
                e.gustTimer -= dt;
                if (e.gustTimer <= 0.0) { e.gustTimer = 0.5 + 2.0 * e.rng.uni(); e.gustT = e.rng.bip(); }
                e.gust += (e.gustT - e.gust) * (dt / 0.6);
                const double farW = sk::clampd (e.r / 30.0, 0.2, 1.0) * wind;
                const double dg = 8.0 / std::max (e.r, 1.0);
                e.lvlT = dg * sk::dbToLin (ragged * 4.0 * e.rLvl) * (1.0 + 0.45 * farW * e.gust) * edge * (1.0 - 0.15 * rear);
                e.gTgt = active ? 1.0 : 0.0;
                if (snap) e.lvl = e.lvlT;

                const double cut = sk::clampd (sk::airCutoff (e.r, air * 2.0) * std::pow (2.0, 0.9 * farW * e.gust) * (1.0 - 0.4 * rear), 300.0, 20000.0);
                e.lpA.c = e.lpB.c = sk::lpCoef (cut, sr);
                e.send = 0.12 + 0.55 * sk::clampd (e.r / 80.0, 0.0, 1.0);

                // the ground reflection (path difference between source 0.6 m and ears 1.7 m up)
                const double hs = 0.6, hl = 1.7;
                e.bDelta = std::min (2000.0, (std::sqrt (e.r * e.r + (hs + hl) * (hs + hl)) - std::sqrt (e.r * e.r + (hl - hs) * (hl - hs))) / 343.0 * sr);
                e.bGT = bounce * groundRefl * 0.8;

                // where it goes
                makePoint (e.tgt, e.az, spill, s1, pointAmt * (bin ? std::sqrt (0.5 * s1) : 1.0), bin);
                e.binGT = bin ? pointAmt * std::sqrt (1.0 - 0.5 * s1) : 0.0;
                if (bin) e.obj.set (e.az, 0.0, e.r);
                makeDiffuse (e.dTgt, e.az, s2, diffAmt, nv);
                if (cliffs > 0.0) makePoint (e.cTgt, e.az + sk::pi, 0.0, 0.0, 1.0, false);
                if (snap || snapPans) { e.cur = e.tgt; e.dCur = e.dTgt; e.cCur = e.cTgt; e.binG = e.binGT; }

                // the gait: this body steps when the clock, offset by its own timing, comes round
                if (active && ! e.fresh)
                {
                    const long long st = (long long) std::floor (gPhase - phSpread * e.rTime);
                    if (e.lastStep < 0 || st < e.lastStep) e.lastStep = st;
                    else if (st > e.lastStep) { e.lastStep = st; footfall (e, st); }

                    if (fightEff > 0.0 && e.rng.uni() < fightEff * (0.5 + 0.9 * std::sqrt (perBody)) * dt) fightEvent (e);
                    if (voicesAmt > 0.0 && e.rng.uni() < voicesAmt * mo.voice * 0.18 * std::sqrt (perBody) * (1.0 - 0.5 * fightEff) * dt) shoutEvent (e);
                }
                if (active) e.fresh = false;

                peak = std::max (peak, e.env.v);
            }
            refPeak = std::max (refPeak * 0.995, peak);

            if (globalStep)
            {
                excite = 1.0;
                drumBeat (lastGlobal);
                if (lastGlobal % 8 == 0 && gRng.uni() < voicesAmt * mo.chant) chant();
            }
            if (chargeEdge) { horn(); chant(); }
            if (fightEdge) horn();
            hornTimer -= dt;
            if (hornTimer <= 0.0) { hornTimer = 20.0 + 30.0 * gRng.uni(); if (gRng.uni() < 0.6) horn(); }

            snapAll = false;
            snapPans = false;
        }

        // A point at az, spilling into the speakers either side as Spread
        // goes to 100% (power kept like the kit's centred stereo source: 2).
        void makePoint (sk::Pan& p, double az, double w, double s1, double amount, bool bin) const
        {
            sk::Pan a, b, c;
            const double sp = std::sin (az) * width;
            spatial.placePan (a, az, 0.0, sp);
            for (int i = 0; i < sk::MaxV; ++i) p.g[i] = a.g[i];
            if (s1 > 0.001 && w > 0.001)
            {
                spatial.placePan (b, az - w, 0.0, std::sin (az - w) * width);
                spatial.placePan (c, az + w, 0.0, std::sin (az + w) * width);
                if (bin) for (int i = 0; i < sk::MaxV; ++i) p.g[i] = b.g[i] + c.g[i];   // binaural: the object is the centre
                else for (int i = 0; i < sk::MaxV; ++i) p.g[i] += 0.7 * s1 * (b.g[i] + c.g[i]);
            }
            double pw = 0.0;
            for (int i = 0; i < sk::MaxV; ++i) pw += p.g[i] * p.g[i];
            const double k = pw > 1.0e-12 ? std::sqrt (2.0 / pw) * amount : 0.0;
            for (int i = 0; i < sk::MaxV; ++i) p.g[i] *= k;
        }

        // The decorrelated send: around az at first, every speaker evenly at 200%.
        void makeDiffuse (sk::Pan& p, double az, double s2, double amount, int nv) const
        {
            for (int i = 0; i < sk::MaxV; ++i) p.g[i] = 0.0;
            if (amount < 1.0e-6) return;
            double pw = 0.0;
            for (int i = 0; i < nv; ++i)
            {
                const double c = std::max (0.0, std::cos (spatial.azimuth (i) - az));
                p.g[i] = (1.0 - s2) * c * c + s2;
                pw += p.g[i] * p.g[i];
            }
            const double k = pw > 1.0e-12 ? std::sqrt (2.0 / pw) * amount : 0.0;
            for (int i = 0; i < nv; ++i) p.g[i] *= k;
        }

        //======================================================================
        double sr = 48000.0;
        int cap = 144000;
        unsigned int seed = 1u;
        bool traitsMade = false, dirty = true, snapAll = true, snapPans = true;
        std::array<float, kNumParams> last {};
        std::vector<float> mAudio, mMeta;
        std::array<int, kBanks> lastPick {};
        // listening to the input
        int armed = -1, recSlot = 0, recLen = 0, recQuiet = 0, capRefr = 0;
        bool recording = false, captureAllowed = true;
        double recPeak = 0.0, sens = 0.5;
        sk::Env capFast, capSlow;
        sk::Ring preRing;

        // parameters
        int nActive = 12, soldiers = 60, mood = 2, envIdx = 0, formation = 5, nBanners = 1, ground = 2;
        double perBody = 1.0, ragged = 0.35, spread = 0.4, speedP = 100.0, fightP = 0.0, distT = 12.0, depthT = 20.0, frontage = 1.2, glideS = 1.0, width = 1.0;
        double bearing[NBan] { 0.0, -sk::pi * 0.5, sk::pi * 0.5 };
        double wheel = 0.0, chargeS = 6.0, haltM = 3.0, pace = 0.4, weight = 0.0;
        bool chargeOn = false, syncOn = false;
        double stepsAmt = 1.0, armour = 0.5, voicesAmt = 0.4, drumsAmt = 0.0, hornsAmt = 0.0;
        double room = 0.5, bounce = 0.4, groundRefl = 0.45, air = 0.5, wind = 0.0, revAmt = 0.1, cliffs = 0.0, cliffM = 120.0;
        double levelLin = 1.0, lfeSend = 0.0, xover = 0.0, bpmNow = 120.0;
        double journeyP = 0.0, reach = 40.0, walkS = 0.0, tide = 0.0, ebb = 0.25, milling = 0.3;
        int route = 0;

        // state
        int ctl = 0;
        double excite = 0.0, cryPulse = 0.0, orbit = 0.0, colPos = 0.0, chargeNow = 0.0, distNow = 12.0, depthNow = 20.0, distEff = 12.0;
        double refPeak = 0.0, foldP = 0.0, foldR = 0.0, foldK = 0.0;
        double cliffD = -1.0, cliffDT = 1000.0, cliffMix = 0.0;
        double edge = 1.0, locX = 0.0, locY = 0.0;
        double lx = 0.0, ly = 0.0, lh = 0.0, walkT = 0.0, tideNow = 0.0;
        double gPhase = 0.0, spmSmooth = 0.0, hornTimer = 12.0;
        long long lastGlobal = -1;
        bool lastCharge = false, lastFightHigh = false;
        double bRelAz[NBan] {}, bRelD[NBan] {};
        sk::Rng gRng;
        sk::Drift ebbDrift;
        bool foldListen = false;

        std::array<Entity, NE> ents {};
        std::array<sk::Ring, sk::MaxV> vRing {}, cRing {};
        std::array<std::array<int, kTaps>, sk::MaxV> vTapD {};
        std::array<std::array<double, kTaps>, sk::MaxV> vTapG {};
        std::array<sk::Lp1, sk::MaxV> cLp {};
        std::array<sk::Biquad, sk::MaxOut> foldHp {};
        sk::Biquad lfeA, lfeB;
        sk::Lp1 revHp;
        sk::Fdn8 reverb;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus, dBus, cBus;
    };
}
