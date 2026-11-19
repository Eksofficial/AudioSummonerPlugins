#pragma once

// Legion DSP: an army on the march, and you are in the middle of it.
//
// Legion makes no sounds of its own. You bring them, in banks (LegionParams.h,
// kBank*): Footsteps, Gear, Fighting, Drums and Horns (no voices: it is for foley and ambience). The engine is the
// simulation: up to 32 "bodies" stand around you, each standing for a share of
// the army (Band Size, up to 500 soldiers: a body is several soldiers), and each
// plays your sounds on its own gait.
//   Band Size  - how many soldiers; more soldiers means denser, louder tramp.
//   Speed      - steps a minute (or one a beat of the host); every body steps on
//                it, together or not (Ragged, Mood).
//   Fighting   - walking or fighting: steps give way to clashes and gear.
//   Mood       - Calm, Weary, Grim, Eager, Fierce, Triumphant, Panicked: how tight
//                the step is, how heavy (pitch, tone), how often they
//                sound a horn, how fast they really go.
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
//
// The foe (2.0): a second army of up to 16 bodies (Foe Soldiers), on the same
// sounds transposed and a little harsher (Foe Voice), with its own mood. The Scene
// says what is happening: March, Alert (the foe shows itself), Ambush (it springs
// from a flank), Battle (it advances, runs the last stretch, and the lines meet:
// the front ranks fight), Aftermath, Rout (it chases you) and Camp. Moods and pace
// slide from scene to scene over Change Time.
//
// The camp (2.1): in the Camp scene the soldiers settle round you, play your Camp
// sounds now and then, and the Beds bank plays as endless beds (the fire ahead of
// you, the talk all round, the animals behind; the air in every scene). A bed is
// two overlapping takes of your sound, each from a random place, crossfaded, so a
// few seconds of fire burn for as long as you like without a loop you can hear.
//
// The campaign (2.2): with a Campaign arc on, Legion plans a story of legs from the
// seed (march, camp, alert, ambush, battle, aftermath, rout; each with its own mood,
// the foe from its own side, and with Travel a new place on the march) scaled to
// Campaign Length, and plays it on the host's timeline (the same bar is always the
// same moment, so bounces match) or on its own clock. Choosing a Scene takes over
// until the next leg.
//
// Your input (2.3): with Build From Input on, the kit's Forge (SkForge.h) listens
// to the track and builds the banks from what it hears (hits, textures,
// each bent toward what the bank is for), filling the slots you left empty and
// renewing them as you play. Loaded sounds always come first.
// The engine is plain C++ (no JUCE) and doesn't allocate in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkVary.h"
#include "SkForge.h"
#include "SkSlotPrep.h"
#include "LegionParams.h"
#include <algorithm>
#include <array>

namespace lgn
{
    class Dsp
    {
    public:
        static constexpr int NF = 32;      // max bodies of your army
        static constexpr int NX = 16;      // max bodies of the foe (after yours)
        static constexpr int NE = NF + NX;
        static constexpr int NBan = 3;     // max banners
        static constexpr int MaxLegs = 48; // a campaign's legs
        static constexpr int SLOTS = kSlots;

        struct EntityView { float x = 0, y = 0, act = 0, gain = 0; int banner = 0; float pitch = 0; };   // pitch: this soldier's own, in semitones
        static constexpr int NEV = 48;
        struct EventView { float x = 0, y = 0, age = 9.0f, lvl = 0; int bank = -1; };   // a sound that has just started: where, how loud, of which bank
        struct View
        {
            std::array<EntityView, NE> e {};
            std::array<EventView, NEV> ev {};
            std::array<unsigned char, SLOTS> slotWarn {};   // SlotPrep: 1 clipped, 2 DC offset, 4 very quiet, 8 silent head trimmed
            float lull = 0.0f, energy = 1.0f;               // everyone stopping a moment; how strongly the army is playing now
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
            std::array<float, SLOTS> slotLen {};            // seconds of your sound in each slot
            // the scene and the foe
            int scene = 0, foeState = 0, foeSoldiers = 0, foeMood = 0;   // foeState: 0 none, 1 watching, 2 advancing, 3 charging, 4 fighting, 5 falling back, 6 chasing, 7 springing
            float foeAz = 0, foeDist = 0, foeVis = 0, foeStep = 0, contact = 0, foeSpm = 0;
            float travel = 0;                               // metres the army has marched (the ground scrolls by it)
            float camp = 0;                                 // 0 on the march .. 1 camp made
            std::array<float, kBeds> bed {};                // each bed's level
            // the campaign
            int arc = 0, legs = 0, leg = -1;
            bool taken = false;                             // a Scene chosen by hand holds until the next leg
            float campaignT = 0, campaignLen = 0;           // seconds
            std::array<unsigned char, MaxLegs> legScene {}, legEnv {};
            std::array<float, MaxLegs> legStart {}, legDur {};
            // your input
            std::array<unsigned char, SLOTS> slotFlag {};   // 0 empty, 1 loaded, 2 built from your input
            bool fromInput = false;
            float inputDb = -90.0f;
            int heard = 0, made = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kSlotSeconds * sr);
            mAudio.assign ((size_t) SLOTS * (size_t) cap, 0.0f);
            mMeta.assign ((size_t) SLOTS * 3, 0.0f);
            ebbDrift.set (sr, 13.0);
            reverb.prepare (sr, 2.0, 4242u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            spatial.setLfe (0.0);      // Legion feeds the LFE itself (from the army)
            forge.prepare (sr, cap);
            prep.prepare (SLOTS, cap, sr);
            prep.setTargets (kBankTargetDb, kBanks);
            {
                using F = sk::Forge;
                const int H = F::kHit, V = F::kVoice, T = F::kTexture;
                const int bed = kBankFirst[bBeds];
                const F::Bank fb[] = {
                    { kBankFirst[bSteps],  kBankCount[bSteps],  F::rStep,   H | T, H, false },
                    { kBankFirst[bGear],   kBankCount[bGear],   F::rJingle, H | T, H, false },
                    { kBankFirst[bFight],  kBankCount[bFight],  F::rSteel,  H,     H, false },
                    { kBankFirst[bDrums],  kBankCount[bDrums],  F::rThump,  H,     H, false },
                    { kBankFirst[bHorns],  kBankCount[bHorns],  F::rHorn,   V | T, V, false },
                    { kBankFirst[bCamp],   kBankCount[bCamp],   F::rClank,  H | T, H, false },
                    { bed + bedFire,   1, F::rFire,   H | T,     H, true },
                    { bed + bedTalk,   1, F::rMurmur, V | T,     V, true },
                    { bed + bedBeasts, 1, F::rBeast,  V | T,     V, true },
                    { bed + bedAir,    1, F::rAir,    H | V | T, T, true },
                };
                forge.setBanks (fb, (int) (sizeof (fb) / sizeof (fb[0])));
            }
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
            ctl = 0; excite = 0.0; cryPulse = 0.0;
            orbit = 0.0; colPos = 0.0; chargeNow = 0.0; refPeak = 0.0;
            foldP = foldR = 0.0;
            cliffD = -1.0; cliffMix = 0.0;
            lx = ly = lh = 0.0; walkT = 0.0;
            gPhase = 0.0; lastGlobal = -1; spmSmooth = 0.0; hornTimer = 12.0; lastCharge = false; lastFightHigh = false;
            fPhase = 0.0; fLastGlobal = -1; fSpm = 0.0; foeExcite = 0.0;
            sceneNow = -1; sceneT = 0.0; foeAz = 0.0; foeD = 200.0; foeVis = 0.0; foeVisT = 0.0; contact = 0.0;
            foeRunning = false; foeState = 0; travel = 0.0; toneTick = 0; hornDue = -1.0;
            frMo = moodTable (mood); foMo = moodTable (foeMood);
            campNow = 0.0; campT = 0.0; legNow = -1; lastSceneP = -1; taken = false; takenScene = 0;
            for (auto& b : beds) { b.lvl = b.lvlT = 0.0; b.g[0].on = b.g[1].on = false; }
            snapAll = true; dirty = true;
            if (! traitsMade) regenerate (seed);
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            lfeSend = lfe;
            if (m != spatial.mode()) { spatial.setMode (m); spatial.setLfe (0.0); dirty = true; snapPans = true; }
        }

        void setTransport (double bpm, double ppq, bool)
        {
            if (bpm > 1.0) bpmNow = bpm;
            hostSec = ppq * 60.0 / bpmNow;   // the song position (seconds at the current tempo)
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
                e.foe = i >= NF;
                // who this soldier is: always the same boots, build and ears (a golden-ratio walk keeps neighbours apart)
                {
                    double ph = std::fmod ((double) (i % NF) * 0.6180339887 + (i >= NF ? 0.3 : 0.0), 1.0);
                    e.idPitch = (ph - 0.5) * 2.4 + r.bip() * 0.25;
                    e.idBright = 4200.0 + 11500.0 * std::pow (r.uni(), 0.75);
                    e.idGain = sk::dbToLin (r.bip() * 2.5);
                    for (int b = 0; b < kBanks; ++b) for (int k = 0; k < 2; ++k) e.fav[(size_t) b][(size_t) k] = (int) (r.uni() * 8.0);
                }
            }
            for (int k = 0; k < kBeds; ++k) beds[(size_t) k].rng.seed (seed * 13u + (uint32_t) k * 101u + 9u);
            forge.seed (seed);
            gRng.seed (seed * 977u + 5u);
            planKey = -1.0;   // a new seed: a new campaign
            traitsMade = true;
            dirty = true;
        }

        void command (int c)
        {
            if (c == cmdFoldOn) foldListen = true;
            else if (c == cmdFoldOff) foldListen = false;
        }

        // ---- your sounds (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool) {}
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
                for (int s = 0; s < SLOTS; ++s) if ((int) mMeta.size() >= (s + 1) * 3) setMeta (s, 0.0f, 0.0f, 0.0f);
            for (auto& e : ents) for (auto& v : e.vox) v.on = false;
            forge.abort();
            prep.reset();
        }

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            soldiers  = std::max (1, (int) std::lround (v[pSize]));
            nActive   = std::min (NF, soldiers);
            perBody   = (double) soldiers / nActive;
            ragged    = v[pRagged] / 100.0;
            spread    = v[pSpread] / 100.0;
            speedP    = v[pSpeed];
            fightP    = v[pFight] / 100.0;
            mood      = std::max (0, std::min (kMoodCount - 1, (int) std::lround (v[pMood])));
            envP      = std::max (0, std::min (kEnvCount - 1, (int) std::lround (v[pEnvironment])));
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
            drumsAmt  = v[pDrums] / 100.0;
            hornsAmt  = v[pHorns] / 100.0;
            weight    = v[pWeight];
            room      = v[pRoom] / 100.0;
            wind      = v[pWind] / 100.0;
            varAmt    = v[pVariation] / 100.0;
            pitchMul  = v[pPitchSpread] / 50.0;
            levelLin  = sk::dbToLin (v[pLevel]);
            sceneP    = std::max (0, std::min (kSceneCount - 1, (int) std::lround (v[pScene])));
            sceneS    = std::max (0.5, (double) v[pSceneTime]);
            foeSoldiers = std::max (0, (int) std::lround (v[pFoeSize]));
            nFoe      = std::min (NX, foeSoldiers);
            foePerBody = nFoe > 0 ? (double) foeSoldiers / nFoe : 1.0;
            foeBearP  = v[pFoeBearing] * sk::pi / 180.0;
            foeDistP  = v[pFoeDist];
            foeAppS   = std::max (1.0, (double) v[pFoeApproach]);
            foeMood   = std::max (0, std::min (kMoodCount - 1, (int) std::lround (v[pFoeMood])));
            foePitch  = v[pFoePitch];
            fromInput = v[pFromInput] > 0.5f;
            forge.setOn (fromInput);
            campAmt   = v[pCampSounds] / 100.0;
            bedsAmt   = v[pBeds] / 100.0;
            ambAmt    = v[pAmbience] / 100.0;
            arcP      = std::max (0, std::min (kArcCount - 1, (int) std::lround (v[pArc])));
            lengthS   = std::max (60.0, 60.0 * (double) v[pLength]);
            clockFree = v[pClock] > 0.5f;
            travelOn  = v[pTravel] > 0.5f;
            {
                const double key = arcP + 10.0 * envP + 1000.0 * (travelOn ? 1 : 0) + 10000.0 * std::round (lengthS);
                if (key != planKey) { planKey = key; planCampaign(); }
            }
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            applyEnv (campaignEnv());
            const double xo = v[pCrossover] > 0.5f ? 120.0 : 80.0;
            if (xo != xover) { xover = xo; lfeA.lowpass (sr, xover, 0.7071); lfeB.lowpass (sr, xover, 0.7071); }

            dirty = false;
        }

        // The environment: ground, room, echoes, air (the parameter, or the campaign's place).
        void applyEnv (int env)
        {
            envIdx = env;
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
            rebuild();
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // your input builds the banks (the empty slots, and renews what it built)
            if ((int) mAudio.size() >= SLOTS * cap && (int) mMeta.size() >= SLOTS * 3)
                forge.process (0.5 * (inL + inR), mAudio.data(), mMeta.data(), [this] (int s) { return slotBusy (s); });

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
                    const double fi = std::min (1.0, (vx.pos - vx.pos0 + 1.0) / vx.fadeIn);
                    const double fo = std::min (1.0, (vx.end - vx.pos) / std::max (1.0, vx.fade));
                    double sv = smp * vx.gain * fi * fo;
                    if (vx.tl.c > 0.0) sv = vx.tl.process (sv);
                    if (vx.hp.c > 0.0) sv -= vx.hp.process (sv);
                    x += sv;
                    double step = vx.rate * e.dop;
                    if (vx.wobSt > 0.0) { vx.wobPh += vx.wobInc; step *= 1.0 + 0.0578 * vx.wobSt * sk::sin01 (vx.wobPh); }
                    vx.pos += step;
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

            // the beds: the fire, the talk, the animals, the air (not scaled by the army's size)
            for (int k = 0; k < kBeds; ++k)
            {
                auto& b = beds[(size_t) k];
                b.lvl += (b.lvlT - b.lvl) * 0.0005;
                if (b.lvl < 1.0e-4)
                {
                    if (b.lvlT == 0.0) { b.lvl = 0.0; b.g[0].on = b.g[1].on = false; }
                    continue;
                }
                const double y = bedSample (b, kBankFirst[bBeds] + k, a) * b.lvl * levelLin;
                bus.add (y, b.pan);
                rev += y * b.send;
            }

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
                o.banner = i >= NF ? -1 : e.banner;   // -1: the foe
                o.pitch = (float) e.idPitch;
            }
            for (int k = 0; k < NEV; ++k)
            {
                const auto& r = evRing[(size_t) k];
                auto& o = vw.ev[(size_t) k];
                o.x = r.x; o.y = r.y; o.lvl = r.lvl; o.bank = r.bank; o.age = (float) std::min (9.0, simT - r.t);
            }
            for (int s = 0; s < SLOTS; ++s) vw.slotWarn[(size_t) s] = prep.get (s).warn;
            vw.lull = (float) lullG; vw.energy = (float) storyE;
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
            vw.soldiers = soldiers; vw.mood = moodShown; vw.environment = envIdx;
            vw.scene = std::max (0, sceneNow); vw.foeState = foeState; vw.foeSoldiers = nFoe > 0 ? foeSoldiers : 0; vw.foeMood = foeMood;
            vw.foeAz = (float) foeRelAz; vw.foeDist = (float) foeRelD; vw.foeVis = (float) foeVis; vw.foeStep = (float) foeExcite;
            vw.contact = (float) contact; vw.foeSpm = (float) fSpm; vw.travel = (float) travel;
            vw.camp = (float) campNow;
            for (int s = 0; s < SLOTS; ++s) vw.slotFlag[(size_t) s] = meta (s, 0) > 64.0f ? (unsigned char) std::lround (std::min (2.0f, std::max (0.0f, meta (s, 2)))) : 0;
            vw.fromInput = fromInput;
            vw.inputDb = forge.getStatus().levelDb; vw.heard = forge.getStatus().heard; vw.made = forge.getStatus().made;
            vw.arc = nLegs > 0 ? arcP : 0; vw.legs = nLegs; vw.leg = legNow; vw.taken = taken;
            vw.campaignT = (float) campT; vw.campaignLen = (float) lengthS;
            for (int i = 0; i < nLegs; ++i)
            {
                vw.legScene[(size_t) i] = (unsigned char) legs[(size_t) i].scene; vw.legEnv[(size_t) i] = (unsigned char) legs[(size_t) i].env;
                vw.legStart[(size_t) i] = (float) legs[(size_t) i].start; vw.legDur[(size_t) i] = (float) legs[(size_t) i].dur;
            }
            for (int k = 0; k < kBeds; ++k) vw.bed[(size_t) k] = slotValid (kBankFirst[bBeds] + k) ? (float) beds[(size_t) k].lvl : 0.0f;
            for (int s = 0; s < SLOTS; ++s) vw.slotLen[(size_t) s] = (float) (meta (s, 0) / sr);
        }

    private:
        static constexpr int kCtl = 32;
        static constexpr int kTaps = 18;
        static constexpr int kVox = 10;
        static constexpr double kMakeup = 1.4, kLateral = 1.7;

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
            double pos0 = 0, fadeIn = 64, wobSt = 0, wobInc = 0, wobPh = 0;   // where it began, its fade-in, its pitch wobble
            sk::Lp1 tl, hp;                                                  // a dull take, a thin take (c = 0: off)
        };

        // a bed: two overlapping takes of one sound, each from a random place, crossfaded
        struct Grain { bool on = false; double pos = 0, start = 0, end = 0, fade = 64, rate = 1; };
        struct Bed
        {
            Grain g[2];
            double lvl = 0, lvlT = 0, send = 0.2;
            sk::Pan pan {};
            sk::Rng rng;
        };

        double bedSample (Bed& b, int slot, const float* a)
        {
            const double head = prep.headOf (slot);
            const double len = prep.lenOf (slot, (float) (meta (slot, 0) - head));   // (the real sound: no silent head or tail)
            if (len < 0.05 * sr || ! slotValid (slot)) { b.g[0].on = b.g[1].on = false; return 0.0; }
            double y = 0.0;
            bool need = true;
            for (auto& gr : b.g)
            {
                if (! gr.on) continue;
                const int i0 = (int) gr.pos;
                const double fr = gr.pos - i0;
                const double smp = a[(size_t) i0] * (1.0 - fr) + a[(size_t) (i0 + 1)] * fr;
                const double u = std::min ({ 1.0, (gr.pos - gr.start) / gr.fade, (gr.end - gr.pos) / gr.fade });
                y += smp * std::sin (0.5 * sk::pi * std::max (0.0, u));
                gr.pos += gr.rate;
                if (gr.pos >= gr.end) gr.on = false;
                else if (gr.end - gr.pos > gr.fade) need = false;   // still in its middle: no new take yet
            }
            if (need)
                for (auto& gr : b.g)
                    if (! gr.on)
                    {
                        const double usable = len - 2.0;
                        const double L = std::min (usable, std::max (0.3 * sr, std::min (2.5 * sr, 0.6 * len)));
                        gr.start = (double) slot * cap + head + b.rng.uni() * std::max (0.0, usable - L);
                        gr.pos = gr.start;
                        gr.end = gr.start + L;
                        gr.fade = std::max (64.0, 0.35 * L);
                        gr.rate = 1.0 + 0.012 * b.rng.bip();
                        gr.on = true;
                        break;
                    }
            return y * 0.5 * prep.gainOf (slot) / std::max ((double) meta (slot, 1), 0.05);   // (the premix: a bed to its target loudness)
        }

        struct Entity
        {
            // traits
            double rJx = 0, rJy = 0, rTime = 0, rTone = 0, rLvl = 0, rSize = 0, rBodyF = 0, rBodyG = 0, rSkA = 0, rSkR = 0;
            double idPitch = 0, idBright = 12000, idGain = 1;   // this soldier's own pitch, brightness and level
            std::array<std::array<int, 2>, kBanks> fav {};      // and the two sounds of each bank it uses most
            // place
            double x = 0, y = 10, tx = 0, ty = 10, az = 0, r = 10, rPrev = -1, dop = 1;
            double keyFb = 0, keyLr = 0, keyRip = 0;
            double skA = 0, skR = 0.5, skTimer = 0;
            double gW1 = 0.4, gW2 = 0.5, gPh1 = 0, gPh2 = 0;   // its own slow walk about its patch
            int banner = 0;
            bool fresh = true, foe = false;
            double fightNow = 0.0;                              // how much this body is fighting now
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
            for (auto& e : ents)
            {
                e.tone.highShelf (sr, 2500.0, toneDb (e));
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

        // the high-shelf of a body: its own, its army's mood, and the foe a little harsher
        double toneDb (const Entity& e) const
        {
            return ragged * 6.0 * e.rTone + (e.foe ? foMo.tone + 2.0 : frMo.tone);
        }
        const MoodP& moOf (const Entity& e) const { return e.foe ? foMo : frMo; }

        float meta (int s, int k) const { return mMeta[(size_t) (s * 3 + k)]; }
        void setMeta (int s, float len, float peak, float flag)
        {
            mMeta[(size_t) (s * 3)] = len; mMeta[(size_t) (s * 3 + 1)] = peak; mMeta[(size_t) (s * 3 + 2)] = flag;
        }
        // playable: something is there, and (if it was built from your input) Build From Input is on
        bool slotValid (int s) const { return meta (s, 0) > 64.0f && (fromInput || meta (s, 2) < 1.5f); }

        // is anything playing this slot right now? (the forge must not rewrite it)
        bool slotBusy (int s) const
        {
            if (s >= kBankFirst[bBeds])
            {
                const auto& b = beds[(size_t) (s - kBankFirst[bBeds])];
                return meta (s, 0) > 64.0f && (b.lvl > 0.003 || b.lvlT > 0.003);
            }
            for (const auto& e : ents)
                for (const auto& v : e.vox)
                    if (v.on && v.slot == s) return true;
            return false;
        }

        // a random sound of a bank (not the one it played last, when it has others); -1 if the bank is empty
        int pickFrom (Entity& e, int bank)
        {
            int valid[8], n = 0;
            for (int k = 0; k < kBankCount[bank]; ++k)
                if (slotValid (kBankFirst[bank] + k)) valid[n++] = kBankFirst[bank] + k;
            if (n == 0) return -1;
            // a soldier mostly uses its own two sounds of a bank (the same boots every step); now and then another
            if (n > 1 && bank != bDrums && e.rng.uni() < 0.65)
            {
                const int f = valid[e.fav[(size_t) bank][(size_t) e.rng.below (2)] % n];
                lastPick2[(size_t) bank] = lastPick[(size_t) bank]; lastPick[(size_t) bank] = f;
                return f;
            }
            // never one of the last two sounds of the bank when it has more than two (so a bank of five does not cycle through the same few)
            int s = valid[e.rng.below (n)];
            for (int tries = 0; tries < 6 && n > 2 && (s == lastPick[(size_t) bank] || s == lastPick2[(size_t) bank]); ++tries) s = valid[e.rng.below (n)];
            if (n > 1 && s == lastPick[(size_t) bank]) s = valid[(int) ((std::find (valid, valid + n, s) - valid) + 1) % n];
            lastPick2[(size_t) bank] = lastPick[(size_t) bank];
            lastPick[(size_t) bank] = s;
            return s;
        }

        static int bankOfSlot (int slot)
        {
            for (int b = 0; b < kBanks; ++b) if (slot >= kBankFirst[b] && slot < kBankFirst[b] + kBankCount[b]) return b;
            return 0;
        }

        // start one of your sounds on a body (heard after its time of flight, and `delayS` more).
        // Every play is rolled (SkVary.h): pitch, where it starts, how long it lasts, how it fades in and
        // out, level, tone and a slow wobble.
        void startVox (Entity& e, int slot, double rate, double gain, double maxLenS, double delayS, double fadeS = 0.012)
        {
            if (slot < 0) return;
            Vox* best = &e.vox[0];
            for (auto& v : e.vox)
            {
                if (! v.on) { best = &v; break; }
                if (v.pos - v.start > best->pos - best->start) best = &v;
            }
            static constexpr double spreadSt[kBanks] = { 2.2, 2.6, 3.6, 1.8, 1.4, 2.0, 0.0 };   // (wider than the kit's usual: an army should not repeat itself)
            const int bank = bankOfSlot (slot);
            auto vy = sk::Vary::roll (e.rng, bank == bHorns ? sk::Vary::Sustain : sk::Vary::Strike, varAmt,
                                            spreadSt[bank] * pitchMul, sk::Vary::nextSeq (seqPh[(size_t) bank]));
            // Legion rolls more on top of the kit's roll: a further pitch, level, tone, start and length, so no two plays alike
            {
                const double vv = 0.25 + 0.75 * varAmt;
                vy.pitchSt += e.rng.bip() * (0.35 + 1.5 * vv) * (spreadSt[bank] > 0.0 ? 1.0 : 0.0);
                vy.gain *= sk::dbToLin (e.rng.bip() * 6.0 * vv);
                if (e.rng.uni() < 0.25 + 0.6 * vv) { const double b = 2200.0 + 14000.0 * std::pow (e.rng.uni(), 0.7); vy.brightHz = vy.brightHz > 0.0 ? std::min (vy.brightHz, b) : b; }
                if (e.rng.uni() < 0.15 + 0.45 * vv) vy.thinHz = std::max (vy.thinHz, 70.0 + 520.0 * e.rng.uni());
                vy.skip = std::min (0.5, vy.skip + 0.10 * vv * e.rng.uni());
                vy.keep *= 1.0 - 0.4 * vv * e.rng.uni();
                vy.release = std::max (vy.release, 0.006 + 0.09 * vv * e.rng.uni());
            }
            // and who is playing it
            if (bank != bDrums)
            {
                vy.pitchSt += e.idPitch * (bank == bHorns ? 0.4 : 1.0);
                vy.brightHz = vy.brightHz > 0.0 ? std::min (vy.brightHz, e.idBright) : (e.idBright < 14000.0 ? e.idBright : 0.0);
                vy.gain *= e.idGain;
            }
            rate *= std::pow (2.0, vy.pitchSt / 12.0);
            const double head = prep.headOf (slot);
            const double len = head + prep.lenOf (slot, (float) (meta (slot, 0) - head));
            const double skip = head + vy.skip * (len - head);
            double playLen = std::min (len - skip, maxLenS * sr * rate);
            playLen = std::max (playLen * vy.keep, std::min (len - skip, 0.02 * sr * rate));
            best->on = true;
            best->slot = slot;
            best->start = (double) slot * cap;
            best->pos = best->pos0 = best->start + skip;
            best->rate = rate;
            best->end = best->pos + playLen;
            best->fade = std::min (playLen * 0.5, std::max (fadeS, vy.release) * sr * rate);
            best->fadeIn = std::max (1.0, vy.attack * sr * rate);
            best->gain = gain * vy.gain * prep.gainOf (slot) / std::max ((double) meta (slot, 1), 0.05);
            best->tl.s = best->hp.s = 0.0;
            best->tl.c = vy.brightHz > 0.0 ? sk::lpCoef (vy.brightHz, sr) : 0.0;
            best->hp.c = vy.thinHz > 0.0 ? sk::lpCoef (vy.thinHz, sr) : 0.0;
            best->wobSt = vy.wobSt; best->wobInc = vy.wobHz / sr; best->wobPh = vy.wobPh;
            best->wait = (int) ((std::min (1.6, e.r / 343.0) + delayS + e.rng.uni() * 0.014 * (0.3 + varAmt)) * sr);
            // for the map: this sound, where it is, how loud
            {
                auto& r = evRing[(size_t) evPos]; evPos = (evPos + 1) % NEV;
                r.x = (float) e.x; r.y = (float) e.y; r.t = simT; r.lvl = (float) std::min (1.0, gain * vy.gain); r.bank = bank;
            }
        }

        double pitchRate (Entity& e, double extraSemi = 0.0) const
        {
            const auto& mo = moOf (e);
            return std::pow (2.0, (weight + mo.pitch + (e.foe ? foePitch : 0.0) + extraSemi + ragged * 1.6 * e.rSize) / 12.0);
        }

        // ---- the army's gait --------------------------------------------------------
        void footfall (Entity& e, long long stepNo)
        {
            const auto& mo = moOf (e);
            const double fightEff = e.fightNow;
            const double stepPeriod = 60.0 / std::max (20.0, e.foe ? fSpm : spmSmooth);
            if (stepsAmt <= 0.0) return;
            const double nf = (e.foe ? foePerBody : perBody) * (1.0 - 0.85 * fightEff);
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
            const auto& mo = moOf (e);
            startVox (e, pickFrom (e, bFight), pitchRate (e, 0.5 * e.rng.bip() * (1.0 + 3.0 * ragged)), (0.6 + 0.4 * e.rng.uni()) * mo.gain,
                      0.25 + 1.0 * e.rng.uni(), 0.0);
            if (armour > 0.0 && e.rng.uni() < armour * 0.6)
                startVox (e, pickFrom (e, bGear), pitchRate (e, e.rng.bip()), armour * 0.55 * (0.6 + 0.4 * e.rng.uni()), 1.0, 0.01 + 0.04 * e.rng.uni());
        }

        // camp life: a tent, a hammer, a pot, a horse
        void campEvent (Entity& e)
        {
            startVox (e, pickFrom (e, bCamp), pitchRate (e, 0.4 * e.rng.bip()), campAmt * (0.45 + 0.45 * e.rng.uni()), 2.8, 0.0, 0.02);
        }

        void horn (bool foe = false)
        {
            const int first = foe ? NF : 0, n = foe ? nFoe : nActive;
            if (hornsAmt <= 0.0 || n <= 0) return;
            auto& e = ents[(size_t) (first + std::min (n - 1, gRng.below (n)))];
            startVox (e, pickFrom (e, bHorns), pitchRate (e, 0.5 * e.rng.bip()), hornsAmt, 3.2, 0.0, 0.2);
            if (! foe) cryPulse = 1.0;
        }

        void drumBeat (long long stepNo, bool foe = false)
        {
            const int first = foe ? NF : 0, n = foe ? nFoe : nActive;
            if (drumsAmt <= 0.0 || (foe ? fSpm : spmSmooth) < 15.0 || n <= 0) return;
            const bool accent = stepNo % 4 == 0;
            for (int k = 0; k < (n > 1 ? 2 : 1); ++k)   // two drummers, one at each end of the band
            {
                auto& e = ents[(size_t) (first + (k == 0 ? 0 : n / 2))];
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

        // ---- the campaign --------------------------------------------------------------
        struct Leg { int scene = 0, mood = -1, env = 0; double start = 0, dur = 0, foeOff = 0; };

        // where the road goes next from each place
        static int nextEnv (int env, sk::Rng& r)
        {
            static const int next[kEnvCount][4] = {
                { eForest, eBridge, eStreets, ePass },      // Open Field
                { eField, eSwamp, ePass, eBridge },         // Forest
                { eForest, eSnow, eField, ePass },          // Mountain Pass
                { eStreets, eField, eStreets, eField },     // Courtyard
                { eCourtyard, eField, eBridge, eField },    // Stone Streets
                { eCourtyard, eStreets, eCourtyard, eStreets }, // Great Hall
                { eForest, eField, eBridge, eForest },      // Swamp
                { ePass, eForest, eSnow, ePass },           // Snowfield
                { ePass, eDesert, eField, eDesert },        // Desert
                { eField, eForest, eStreets, eField },      // Bridge
            };
            return next[std::max (0, std::min (kEnvCount - 1, env))][r.below (4)];
        }

        // Plans the campaign's legs from the seed: the same seed, arc, length and place always
        // give the same story. Fixed array, no allocation.
        void planCampaign()
        {
            nLegs = 0;
            if (arcP == aOff) return;
            sk::Rng r; r.seed (seed * 2654435761u + (uint32_t) arcP * 97u + 11u);
            const double unit = 45.0, need = lengthS / unit;
            double units = 0.0;
            int env = envP;
            auto add = [&] (int sc, double w, int md = -1)
            {
                if (nLegs >= MaxLegs) return;
                if (sc == sMarch && travelOn && nLegs > 0 && r.uni() < 0.65) env = nextEnv (env, r);
                auto& L = legs[(size_t) nLegs++];
                L.scene = sc; L.mood = md; L.env = env;
                L.dur = w * (0.75 + 0.5 * r.uni());
                L.foeOff = 0.9 * r.bip();
                units += L.dur;
            };
            int firstCycle = 0;
            for (int c = 0; units < need && nLegs < MaxLegs - 10; ++c)
            {
                if (c == 1) firstCycle = nLegs;
                switch (arcP)
                {
                    case aPatrol:
                        add (sMarch, 2.5);
                        if (r.uni() < 0.55)
                        {
                            add (sAlert, 0.8);
                            if (r.uni() < 0.5) { add (sAmbush, 0.7); add (sBattle, 1.2); add (sAftermath, 1.0); }
                            else add (sMarch, 1.5);
                        }
                        add (sMarch, 2.0);
                        add (sCamp, 3.0);
                        break;
                    case aPursuit:
                        if (c == 0) add (sMarch, 2.0, mEager);
                        add (sAlert, 0.7); add (sAmbush, 0.6); add (sBattle, 1.0); add (sRout, 1.4);
                        add (sMarch, 1.8, mWeary); add (sCamp, 2.0, mWeary);
                        if (r.uni() < 0.6) { add (sAmbush, 0.6); add (sBattle, 1.0); add (sAftermath, 0.8); }
                        add (sMarch, 1.5, mGrim);
                        break;
                    case aSiege:
                        if (c == 0) { add (sMarch, 2.0); add (sCamp, 3.0); }
                        add (sAlert, 0.8); add (sBattle, 2.5); add (sAftermath, 1.2, r.uni() < 0.5 ? mTriumphant : mWeary);
                        add (sCamp, 3.0, mWeary);
                        if (r.uni() < 0.4) { add (sAmbush, 0.6); add (sBattle, 1.0); add (sAftermath, 0.8); }
                        break;
                    default:   // Invasion
                        add (sMarch, 3.0, mEager); add (sAlert, 0.8); add (sBattle, 2.0); add (sAftermath, 1.0, mTriumphant);
                        add (sMarch, 2.5, mTriumphant); add (sCamp, 3.0);
                        if (r.uni() < 0.5) { add (sAmbush, 0.7); add (sBattle, 1.2); add (sAftermath, 0.8, mTriumphant); }
                        break;
                }
            }
            if (firstCycle == 0) firstCycle = nLegs;   // a short campaign keeps one whole turn of the story, squeezed
            while (nLegs > firstCycle && units - legs[(size_t) (nLegs - 1)].dur >= need) units -= legs[(size_t) --nLegs].dur;   // drop the overflow
            double t = 0.0;
            const double k = lengthS / std::max (1.0e-6, units);
            for (int i = 0; i < nLegs; ++i) { auto& L = legs[(size_t) i]; L.dur *= k; L.start = t; t += L.dur; }
            if (legNow >= nLegs) legNow = -1;
        }

        int campaignEnv() const
        {
            return (nLegs > 0 && travelOn && legNow >= 0 && legNow < nLegs) ? legs[(size_t) legNow].env : envP;
        }

        // ---- scenes ------------------------------------------------------------------
        // each scene's pace (times Speed) and your army's mood (-1: your Mood)
        struct SceneP { double speed; int mood; };
        static SceneP sceneTable (int s)
        {
            switch (s)
            {
                case sAlert:     return { 0.45, mGrim };
                case sAmbush:    return { 0.30, mFierce };
                case sBattle:    return { 0.35, mFierce };
                case sAftermath: return { 0.30, mWeary };
                case sRout:      return { 1.55, mPanicked };
                case sCamp:      return { 0.0,  mCalm };
                default:         return { 1.0,  -1 };
            }
        }

        static void blendMood (MoodP& m, const MoodP& t, double k)
        {
            m.tight += (t.tight - m.tight) * k; m.pitch += (t.pitch - m.pitch) * k; m.tone += (t.tone - m.tone) * k;
            m.gain += (t.gain - m.gain) * k; m.tempo += (t.tempo - m.tempo) * k; m.voice += (t.voice - m.voice) * k;
            m.gear += (t.gear - m.gear) * k; m.chant += (t.chant - m.chant) * k; m.ragged += (t.ragged - m.ragged) * k;
            m.fight += (t.fight - m.fight) * k;
        }

        // where the foe's front meets yours: at your front rank if it comes at a banner (or at a Ring),
        // otherwise right on you
        double contactDistance (double az) const
        {
            double best = sk::pi;
            for (int b = 0; b < nBanners; ++b) best = std::min (best, std::abs (sk::wrapPi (az - bearing[b] - orbit)));
            return (best < 0.9 || formation == 4) ? distEff + 1.5 : 3.0;
        }

        // A scene begins: the foe shows itself, horns sound (not when a session opens in it).
        void enterScene (int s)
        {
            const bool first = sceneNow < 0;
            const int prev = sceneNow;
            sceneNow = s; sceneT = 0.0;
            switch (s)
            {
                case sMarch:
                    if (! first && prev == sCamp) hornDue = 0.6;   // strike camp
                    break;
                case sAlert:
                    if (foeVis < 0.05) { foeAz = foeBearEff; foeD = foeDistP * (first ? 1.0 : 1.15); }
                    if (! first) hornDue = 0.4;
                    break;
                case sAmbush:
                {
                    const double side = gRng.uni() < 0.5 ? -1.0 : 1.0;
                    ambushAz = side * sk::pi * (0.45 + 0.35 * gRng.uni());
                    foeAz = ambushAz; foeD = 30.0 + 12.0 * gRng.uni(); foeStartD = foeD;
                    if (! first) { horn (true); hornDue = 1.5; }
                    break;
                }
                case sBattle:
                    if (foeVis < 0.05) { foeAz = foeBearEff; foeD = foeDistP; }
                    foeStartD = foeD;
                    if (! first) { horn (true); hornDue = 1.2; }
                    break;
                case sRout:
                    if (foeVis < 0.05) { foeAz = sk::pi + 0.35; foeD = first ? 16.0 : 45.0; }
                    if (! first) hornDue = 0.2;
                    break;
                default: break;
            }
        }

        // The foe: where it is, how fast it walks, whether the lines have met.
        void foeControl (double dt)
        {
            sceneT += dt;
            double azT = foeAz, dT = std::min (foeD + 40.0, 400.0), speed = 1.5;
            const double appS = std::min (foeAppS, 0.45 * legDur);   // a short leg of a campaign: they come faster
            const double hereAz = foeVis > 0.5 ? foeAz : foeBearEff;  // already in sight: they come from where they are
            bool advancing = false;
            const double cD = contactDistance (foeAz);
            foeVisT = 0.0;
            switch (sceneNow)
            {
                case sAlert:     foeVisT = 1.0; azT = hereAz; dT = foeDistP; speed = 2.0; break;
                case sAmbush:    foeVisT = 1.0; azT = ambushAz; dT = cD; advancing = true;
                                 speed = std::max (2.5, (foeStartD - cD) / (0.35 * appS)); break;
                case sBattle:    foeVisT = 1.0; azT = hereAz; dT = cD; advancing = true;
                                 speed = std::max (1.2, (foeStartD - cD) / appS); break;
                case sAftermath: foeVisT = sceneT < 4.0 ? 1.0 : 0.0; dT = std::max (foeDistP, 60.0); speed = 2.2; break;
                case sRout:      foeVisT = 0.85; azT = sk::pi + 0.35; dT = 14.0 + 4.0 * std::sin (sceneT * 0.13); speed = 3.0; break;
                default: break;
            }
            if (nFoe <= 0) foeVisT = 0.0;

            // they swing round to their bearing as they come (at once while unseen)
            if (foeVis < 0.02) foeAz = azT;
            else foeAz += sk::wrapPi (azT - foeAz) * std::min (1.0, dt * 0.4);

            const bool running = advancing && (foeD - cD) < 0.35 * std::max (1.0, foeStartD - cD) && foeD > cD + 0.5;
            if (running) speed *= 1.7;
            const double gap = dT - foeD;
            const double stepM = sk::clampd (gap, -speed * dt, speed * dt);
            if (foeVis < 0.02 && foeVisT > 0.0 && ! advancing) foeD = dT;    // appears where it stands
            else foeD += stepM;
            const bool moving = std::abs (gap) > 0.3 && foeVis > 0.02;

            if (running && ! foeRunning && foeVis > 0.5)
            {
                horn (true);                                // the foe's charge
                if (gRng.uni() < 0.5 + frMo.chant) horn();  // and your answer
            }
            foeRunning = running;

            const double up = sceneNow == sAmbush ? 0.8 : 2.5;
            foeVis += (foeVisT - foeVis) * std::min (1.0, dt / (foeVisT > foeVis ? up : 5.0));
            if (foeVisT == 0.0 && foeVis < 0.002) foeVis = 0.0;

            const double cT = (foeVis > 0.5 && foeD <= cD + 2.0) ? 1.0 : 0.0;
            contact += (cT - contact) * std::min (1.0, dt / 1.0);

            double fT = moving ? 100.0 * foMo.tempo * (running ? 1.5 : 1.0) : 0.0;
            if (sceneNow == sRout && foeVis > 0.02) fT = std::max (fT, spmSmooth);   // chasing: they run as fast as you do
            fSpm += (fT - fSpm) * std::min (1.0, dt * 2.0);
            if (snapAll) fSpm = fT;

            if (foeVis < 0.05)            foeState = 0;
            else if (contact > 0.5)       foeState = 4;
            else if (sceneNow == sRout)   foeState = 6;
            else if (advancing)           foeState = (sceneNow == sAmbush && sceneT < 3.0) ? 7 : (running ? 3 : 2);
            else if (sceneNow == sAlert)  foeState = 1;
            else                          foeState = 5;

            // where the foe stands from where you are now
            const double dx = foeD * std::sin (foeAz) - lx, dy = foeD * std::cos (foeAz) - ly;
            foeRelAz = std::atan2 (dx * std::cos (lh) - dy * std::sin (lh), dx * std::sin (lh) + dy * std::cos (lh));
            foeRelD = std::hypot (dx, dy);
        }

        // Where foe body k of m stands, in the listener's frame (before Journey): a line facing you, ranks behind.
        void foeLayout (Entity& e, int k, int m, double& X, double& Y)
        {
            m = std::max (m, k + 1);
            const int perRow = std::max (3, (int) std::ceil (std::sqrt (m * 2.0)));
            const int rows = (m + perRow - 1) / perRow;
            const int row = k / perRow, col = k % perRow;
            const int inRow = row == rows - 1 ? m - perRow * (rows - 1) : perRow;
            const double lineW = sk::clampd (4.0 + 1.1 * std::sqrt ((double) foeSoldiers), 5.0, 70.0);
            const double sp = lineW / std::max (1, perRow - 1);
            const double lat = (col - (inRow - 1) * 0.5) * sp;
            const double fwd = foeD + row * 2.6;
            X = lat * std::cos (foeAz) + fwd * std::sin (foeAz);
            Y = -lat * std::sin (foeAz) + fwd * std::cos (foeAz);
            e.keyFb = rows > 1 ? (double) row / (rows - 1) : 0.0;
            e.keyLr = inRow > 1 ? (double) col / (inRow - 1) : 0.5;
        }

        // Control rate: the scene, positions, distances, gait, pans.
        // The story: how strongly the army plays swells and ebbs slowly; how well it keeps step drifts (now a column in step,
        // now a straggling crowd); and now and then, on the march, everyone stops for a moment and starts again together.
        void storyControl (double dt)
        {
            const bool calm = sceneNow == sMarch || sceneNow == sAlert;
            storyTimer -= dt;
            if (storyTimer <= 0.0) { storyTimer = 9.0 + 16.0 * gRng.uni(); storyET = 0.72 + 0.5 * gRng.uni(); }
            storyE += (storyET - storyE) * std::min (1.0, dt / 5.0);
            cohereTimer -= dt;
            if (cohereTimer <= 0.0) { cohereTimer = 10.0 + 22.0 * gRng.uni(); cohereT = 0.5 + 1.2 * gRng.uni(); }
            double cT = cohereT;
            if (restart > 0.0) { cT = 0.3; restart -= dt; }
            cohere += (cT - cohere) * std::min (1.0, dt / (restart > 0.0 ? 0.6 : 4.0));
            if (lullLeft > 0.0)
            {
                lullLeft -= dt;
                if (lullLeft <= 0.0) { restart = 5.0; excite = 1.0; }   // and off they go, together
            }
            else
            {
                lullTimer -= dt;
                if (lullTimer <= 0.0) { lullTimer = 28.0 + 45.0 * gRng.uni(); if (calm && nActive > 3) lullLeft = 1.6 + 2.6 * gRng.uni(); }
            }
            lullG += ((lullLeft > 0.0 ? 1.0 : 0.0) - lullG) * std::min (1.0, dt / (lullLeft > 0.0 ? 0.35 : 0.5));
        }

        void control()
        {
            const double dt = kCtl / sr;
            excite *= std::exp (-dt * 8.0);
            foeExcite *= std::exp (-dt * 8.0);
            cryPulse *= std::exp (-dt * 3.0);
            simT += dt;
            if (++prepTick >= 6) { prepTick = 0; prep.step (mAudio, mMeta, kBankFirst, kBankCount, kBanks); }   // the sounds you gave: DC, clicks, silence, loudness
            storyControl (dt);

            // the scene: the campaign's leg (a Scene chosen by hand holds until the next leg), or the Scene
            int target = sceneP, legMood = -1;
            foeBearEff = foeBearP;
            legDur = 1.0e9;
            if (nLegs > 0)
            {
                campT = clockFree ? campT + dt : std::max (0.0, hostSec);
                int li = nLegs - 1;
                for (int i = 0; i < nLegs; ++i) if (campT < legs[(size_t) i].start + legs[(size_t) i].dur) { li = i; break; }
                if (li != legNow) { legNow = li; taken = false; }
                if (lastSceneP >= 0 && sceneP != lastSceneP) { taken = true; takenScene = sceneP; }
                target = taken ? takenScene : legs[(size_t) li].scene;
                if (! taken) { legMood = legs[(size_t) li].mood; foeBearEff = foeBearP + legs[(size_t) li].foeOff; legDur = legs[(size_t) li].dur; }
                const int envT = campaignEnv();
                if (envT != envIdx) applyEnv (envT);
            }
            else { taken = false; legNow = -1; }
            lastSceneP = sceneP;
            if (target != sceneNow) enterScene (target);

            // its moods, sliding over Change Time
            const auto sp = sceneTable (sceneNow);
            int frM = legMood >= 0 ? legMood : (sp.mood < 0 ? mood : sp.mood);
            if (sceneNow == sAmbush && sceneT < 5.0) frM = mPanicked;   // caught out, then they rally
            moodShown = frM;
            const int foM = sceneNow == sAftermath ? mWeary : foeMood;
            const double kS = snapAll ? 1.0 : 1.0 - std::exp (-dt / (sceneS / 3.0));
            blendMood (frMo, moodTable (frM), kS);
            blendMood (foMo, moodTable (foM), kS);
            {
                auto& e = ents[(size_t) (toneTick++ % NE)];   // one body's tone a tick follows the mood
                e.tone.highShelf (sr, 2500.0, toneDb (e));
            }
            const auto& mo = frMo;

            // the camp: made over Change Time, struck a little faster, and fast when the foe falls on it
            {
                const double cT = sceneNow == sCamp ? 1.0 : 0.0;
                const double tau = (cT > campNow ? sceneS : (sceneNow == sAmbush ? 0.25 : 0.6) * sceneS) / 3.0;
                campNow += (cT - campNow) * (snapAll ? 1.0 : 1.0 - std::exp (-dt / tau));
                if (campNow < 1.0e-4 && cT == 0.0) campNow = 0.0;
                const double bedT[kBeds] = { bedsAmt * campNow * 0.32, bedsAmt * campNow * 0.24, bedsAmt * campNow * 0.2, ambAmt * (0.22 + 0.12 * campNow) };
                for (int k = 0; k < kBeds; ++k) beds[(size_t) k].lvlT = bedT[k];
                if (snapAll) for (auto& b : beds) b.lvl = b.lvlT;
                const int nvv = spatial.channels();
                makePoint (beds[bedFire].pan, -0.35, 0.3, 1.0, 1.0, false);   beds[bedFire].send = 0.15;
                makeDiffuse (beds[bedTalk].pan, 0.0, 0.6, 1.0, nvv);          beds[bedTalk].send = 0.3;
                makePoint (beds[bedBeasts].pan, 2.4, 0.5, 1.0, 1.0, false);   beds[bedBeasts].send = 0.45;
                makeDiffuse (beds[bedAir].pan, 0.0, 1.0, 1.0, nvv);           beds[bedAir].send = 0.1;
            }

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

            foeControl (dt);

            // the step clock: charging, they run; the scene sets the pace
            const bool chargeMoving = chargeNow > 0.001 && chargeNow < 0.999;
            double paceT = sp.speed;
            if (contact > 0.5) paceT = std::min (paceT, 0.2);
            paceNow += (paceT - paceNow) * (snapAll ? 1.0 : kS);
            const double spmTarget = (syncOn ? bpmNow : speedP) * mo.tempo * (chargeMoving ? 1.5 : 1.0) * paceNow;
            spmSmooth += (spmTarget - spmSmooth) * std::min(1.0, dt * 2.0);
            if (snapAll) spmSmooth = spmTarget;
            const double stepRate = spmSmooth / 60.0;
            gPhase += stepRate * dt;
            const long long gStep = (long long) std::floor (gPhase);
            bool globalStep = false;
            if (lastGlobal < 0) lastGlobal = gStep;
            else if (gStep > lastGlobal) { lastGlobal = gStep; globalStep = true; }
            fPhase += fSpm / 60.0 * dt;
            const long long fStep = (long long) std::floor (fPhase);
            bool foeGlobalStep = false;
            if (fLastGlobal < 0) fLastGlobal = fStep;
            else if (fStep > fLastGlobal) { fLastGlobal = fStep; foeGlobalStep = true; }
            const double phSpread = sk::clampd ((1.0 - mo.tight + ragged * 0.6) * cohere, 0.015, 1.0);
            const double fPhSpread = sk::clampd ((1.0 - foMo.tight + ragged * 0.6) * cohere, 0.015, 1.0);
            const double baseFight = sk::clampd (fightP * mo.fight, 0.0, 1.0);
            const double fightEff = std::max (baseFight, contact * 0.9);

            orbit = sk::wrapPi (orbit + wheel * dt);
            colPos += stepRate * 0.8 * dt;
            if (colPos > 1.0e6) colPos -= 1.0e6;
            travel += stepRate * 0.75 * dt * (1.0 - 0.85 * fightEff);
            if (travel > 1.0e6) travel -= 1.0e6;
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
            const double spill = s1 * 0.55;   // (less smearing into the neighbouring speakers: a soldier stays where it is)

            const bool chargeEdge = chargeOn && ! lastCharge;
            const bool fightHigh = fightEff > 0.5;
            const bool fightEdge = fightHigh && ! lastFightHigh;
            lastCharge = chargeOn; lastFightHigh = fightHigh;

            for (int i = 0; i < NE; ++i)
            {
                auto& e = ents[(size_t) i];
                double X = 0.0, Y = 0.0;
                bool active;
                if (! e.foe)
                {
                    active = i < nActive;
                    e.banner = i % nBanners;
                    const int k = i / nBanners;
                    const int m = std::max (1, (nActive - e.banner + nBanners - 1) / nBanners);
                    edge = 1.0;
                    layout (e, k, m, distEff, depthNow, dt);

                    // into the listener's frame (+x right, +y front), plus ragged
                    const double th = bearing[e.banner] + orbit;
                    X = locX * std::cos (th) + locY * std::sin (th);
                    Y = -locX * std::sin (th) + locY * std::cos (th);
                    X += ragged * e.rJx * (1.2 + 0.04 * distEff);
                    Y += ragged * e.rJy * (0.8 + 0.08 * depthNow);
                    if (campNow > 0.0)   // in camp they sit about you, some by the fire
                    {
                        const double ca = e.rJx * sk::pi, cr = 3.5 + 20.0 * e.rTime * e.rTime;
                        X += (cr * std::sin (ca) - X) * campNow;
                        Y += (cr * std::cos (ca) + 1.5 - Y) * campNow;
                    }
                    e.fightNow = std::max (baseFight, contact * 0.9 * (1.0 - 0.6 * e.keyFb));
                }
                else
                {
                    const int k = i - NF;
                    active = k < nFoe && foeVis > 0.0;
                    e.banner = 0;
                    edge = 1.0;
                    foeLayout (e, k, nFoe, X, Y);
                    X += ragged * e.rJx * 1.5;
                    Y += ragged * e.rJy * 1.2;
                    e.fightNow = sk::clampd (contact * 0.9 * (1.0 - 0.6 * e.keyFb) * foMo.fight, 0.0, 1.0);
                }

                // Milling: each body walks its own slow meander about its place
                if (gaitAmp > 0.0)
                {
                    const double ga = e.foe ? 0.5 * gaitAmp : gaitAmp;
                    e.gPh1 += e.gW1 * dt; e.gPh2 += e.gW2 * dt;
                    X += ga * std::sin (e.gPh1);
                    Y += ga * 0.8 * std::sin (e.gPh2);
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
                e.az = std::atan2 (e.x * kLateral, e.y);   // (the army is heard wider than it stands: a clear left and right)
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
                e.lvlT = dg * sk::dbToLin (ragged * 4.0 * e.rLvl) * (1.0 + 0.45 * farW * e.gust) * edge * (1.0 - 0.15 * rear) * (0.82 + 0.30 * storyE) * (1.0 - 0.72 * lullG);
                e.gTgt = active ? (e.foe ? foeVis : 1.0) : 0.0;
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

                // the gait: this body steps when its army's clock, offset by its own timing, comes round
                if (active && ! e.fresh)
                {
                    const long long st = e.foe ? (long long) std::floor (fPhase - fPhSpread * e.rTime)
                                               : (long long) std::floor (gPhase - phSpread * e.rTime);
                    if (e.lastStep < 0 || st < e.lastStep) e.lastStep = st;
                    else if (st > e.lastStep) { e.lastStep = st; footfall (e, st); }

                    const auto& emo = moOf (e);
                    const double pb = e.foe ? foePerBody : perBody;
                    const double vis = e.foe ? foeVis : 1.0;
                    if (e.fightNow > 0.0 && e.rng.uni() < e.fightNow * (0.5 + 0.9 * std::sqrt (pb)) * dt) fightEvent (e);
                    if (! e.foe && campNow > 0.05 && campAmt > 0.0 && e.rng.uni() < campNow * 0.045 * std::sqrt (pb) * dt) campEvent (e);
                }
                if (active) e.fresh = false;

                peak = std::max (peak, e.env.v);
            }
            refPeak = std::max (refPeak * 0.995, peak);

            if (globalStep)
            {
                excite = 1.0;
                drumBeat (lastGlobal);
            }
            if (foeGlobalStep && foeVis > 0.3)
            {
                foeExcite = 1.0;
                drumBeat (fLastGlobal, true);
            }
            if (chargeEdge) horn();
            if (fightEdge) { horn(); if (foeVis > 0.5) horn (true); }
            if (hornDue >= 0.0) { hornDue -= dt; if (hornDue < 0.0) horn(); }
            hornTimer -= dt;
            if (hornTimer <= 0.0)
            {
                hornTimer = 20.0 + 30.0 * gRng.uni();
                if (gRng.uni() < 0.6 && sceneNow != sCamp) horn();
                else if (foeVis > 0.5 && contact < 0.5) horn (true);   // the foe calls across the field
            }

            snapAll = false;
            snapPans = false;
        }

        // A point at az, spilling into the speakers either side as Spread
        // goes to 100% (power kept like the kit's centred stereo source: 2).
        void makePoint (sk::Pan& p, double az, double w, double s1, double amount, bool bin) const
        {
            sk::Pan a, b, c;
            const double sp = sk::clampd (std::sin (az) * width * 1.4, -1.0, 1.0);
            spatial.placePan (a, az, 0.0, sp);
            for (int i = 0; i < sk::MaxV; ++i) p.g[i] = a.g[i];
            if (s1 > 0.001 && w > 0.001)
            {
                spatial.placePan (b, az - w, 0.0, sk::clampd (std::sin (az - w) * width * 1.4, -1.0, 1.0));
                spatial.placePan (c, az + w, 0.0, sk::clampd (std::sin (az + w) * width * 1.4, -1.0, 1.0));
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
        std::array<int, kBanks> lastPick {}, lastPick2 {};
        sk::SlotPrep prep;
        int prepTick = 0, evPos = 0;
        double simT = 0.0;
        struct EvRec { float x = 0, y = 0, lvl = 0; double t = -99.0; int bank = -1; };
        std::array<EvRec, NEV> evRing {};
        // the story: a slow swell and ebb of how strongly the army plays, how well it keeps step, and now and then a moment when everyone stops
        double storyE = 1.0, storyET = 1.0, storyTimer = 8.0, cohere = 1.0, cohereT = 1.0, cohereTimer = 14.0, lullG = 0.0, lullTimer = 30.0, lullLeft = 0.0, restart = 0.0;
        double varAmt = 0.5, pitchMul = 1.0;
        std::array<double, kBanks> seqPh {};

        // parameters
        int nActive = 12, soldiers = 60, mood = 2, envIdx = 0, formation = 5, nBanners = 1, ground = 2;
        double perBody = 1.0, ragged = 0.35, spread = 0.4, speedP = 100.0, fightP = 0.0, distT = 12.0, depthT = 20.0, frontage = 1.2, glideS = 1.0, width = 1.0;
        double bearing[NBan] { 0.0, -sk::pi * 0.5, sk::pi * 0.5 };
        double wheel = 0.0, chargeS = 6.0, haltM = 3.0, pace = 0.4, weight = 0.0;
        bool chargeOn = false, syncOn = false;
        double stepsAmt = 1.0, armour = 0.5, drumsAmt = 0.0, hornsAmt = 0.0;
        double room = 0.5, bounce = 0.4, groundRefl = 0.45, air = 0.5, wind = 0.0, revAmt = 0.1, cliffs = 0.0, cliffM = 120.0;
        double levelLin = 1.0, lfeSend = 0.0, xover = 0.0, bpmNow = 120.0;
        double journeyP = 0.0, reach = 40.0, walkS = 0.0, tide = 0.0, ebb = 0.25, milling = 0.3;
        int route = 0;
        int sceneP = 0, foeSoldiers = 80, nFoe = 16, foeMood = 4;
        double sceneS = 8.0, foePerBody = 5.0, foeBearP = 0.5, foeDistP = 120.0, foeAppS = 20.0, foePitch = -1.0;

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
        // the scene and the foe
        MoodP frMo {}, foMo {};                         // each army's mood, sliding between scenes
        int moodShown = 0, sceneNow = -1, foeState = 0, toneTick = 0;
        double sceneT = 0.0, paceNow = 1.0, hornDue = -1.0, travel = 0.0;
        double foeAz = 0.0, foeD = 200.0, foeVis = 0.0, foeVisT = 0.0, contact = 0.0, ambushAz = 1.5, foeStartD = 120.0;
        double foeRelAz = 0.0, foeRelD = 0.0, fPhase = 0.0, fSpm = 0.0, foeExcite = 0.0;
        long long fLastGlobal = -1;
        bool foeRunning = false;
        double campNow = 0.0, campAmt = 0.6, bedsAmt = 0.7, ambAmt = 0.4;
        // the campaign
        int arcP = 0, envP = 0, nLegs = 0, legNow = -1, lastSceneP = -1, takenScene = 0;
        double lengthS = 600.0, campT = 0.0, hostSec = 0.0, planKey = -1.0, foeBearEff = 0.5, legDur = 1.0e9;
        bool clockFree = false, travelOn = true, taken = false;
        std::array<Leg, MaxLegs> legs {};
        std::array<Bed, kBeds> beds {};
        sk::Forge forge;
        bool fromInput = true;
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
