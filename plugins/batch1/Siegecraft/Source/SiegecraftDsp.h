#pragma once

// Siegecraft DSP: a battle made of YOUR sounds (nothing is generated).
//
// You bring the sounds, in banks: Steel, Flight (arrows and shells), Impacts,
// Hooves, Siege, Drums, Horns and Ambience (SiegecraftParams.h, kBank*; no voices: it is a tool for foley and ambience).
// Hits fed into the input can also be captured into the Steel bank. A bank with
// no sounds is silent. Four regiments, each placed on the map (distance +
// bearing) with its own level, then act on their own, without ever repeating:
//   Shield Wall - flurries of 1-4 exchanges (Steel), re-pitched and cut short;
//   Archers     - volleys of Flight sounds stretched over
//                 a real arc with doppler, landing as Impacts
//   Cavalry     - a charge: Hooves (and the odd Steel clink) sweeping across
//                 the field and closing in, a horn
//   Siege       - siege fire (Siege) heard after its time of flight, a shell
//                 (a Flight sound slowed right down) and a landing (Siege, Impacts)
// The host: War Drums (Drums,
// on Fury or on the host tempo), War Horns (Horns: the call to arms, advance,
// charge, clash, recall) and the Crowd (a bed of overlapping Crowd sounds that
// swells with Fury and bursts at the clash). Battle Flow "Waves" gives the
// battle an arc of Wave Length: muster, clash, melee, falter, lull.
// Every sound is a thing in the world: it has a place (and often a velocity),
// arrives after its time of flight, bends in pitch with its real doppler and
// is panned live as you and it move. YOU walk a route (Journey), and the whole
// front surges and ebbs (Tide). Distance gives level, air absorption and
// Warband's occlusion.
// 2.16.0: three planes. Close clashes come from all round you, dry and bright; the regiments hold the middle; a FAR
// BATTLE of your own hits rages beyond them, dark and wet. So that the planes stay clear of each other, the ambience and
// the far battle give way under the hits in front, the reverb starts 22 ms late, two hits of a kind never start on top of
// each other, a crowded layer plays each of its sounds a little lower, and only the drums, siege and impacts keep the lows.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkVary.h"
#include "SkForge.h"
#include "SkSlotPrep.h"
#include "SiegecraftParams.h"
#include <array>

namespace sgc
{
    class Dsp
    {
    public:
        static constexpr int SLOTS = kSlots, MAXE = 128, MAXQ = 256, NWASH = 5, NFLASH = 8;
        enum Type { tSteel = 0, tArrow = 1, tImpact = 2, tBlast = 3, tWash = 4, tHoof = 5, tShell = 6, tDrum = 9, tHorn = 10, tFar = 11, tRumble = 12, tLead = 13, tPelt = 14, tDoor = 15, kTypes = 16 };

        struct EventView { float x = 0, y = 0, energy = 0; int type = -1; };
        struct FlashView { float x = 0, y = 0, age = 99.0f; };
        struct View
        {
            std::array<EventView, MAXE> ev {};
            std::array<FlashView, NFLASH> flash {};
            std::array<float, SLOTS> slotLen {}, slotPeak {};
            std::array<unsigned char, SLOTS> slotFlag {};   // 0 empty, 1 loaded, 2 built from your input
            std::array<unsigned char, SLOTS> slotWarn {};   // SlotPrep: 1 clipped, 2 DC offset, 4 very quiet, 8 silent head trimmed
            bool fromInput = false, halted = false;
            float inputDb = -90.0f;
            float surge = 0, intensityNow = 0;
            std::array<float, kUnits> pulse {};   // 1 when a regiment has just acted
            float lx = 0, ly = 0, heading = 0, tide = 0;   // where you are on your route, and the tide
            int flow = 1, phase = phMelee;                  // Battle Flow and where the wave is
            float phaseU = 0, drum = 0, horn = 0, roar = 0; // how far through the wave; drum, horn and roar activity
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate; revPrimed = false; buildSinc();
            levelK = 1.0 - std::exp (-1.0 / (0.01 * sr));
            envK = 1.0 - std::exp (-1.0 / (0.012 * sr));
            slotHz.fill (1.0);
            cap = (int) (kSlotSeconds * sr);
            mAudio.assign ((size_t) SLOTS * (size_t) cap, 0.0f);
            mMeta.assign ((size_t) SLOTS * 3, 0.0f);
            reverb.prepare (sr, 2.2, 4242u);
            limiter.prepareBassSafe (sr);
            spatial.prepare (sr);
            for (auto& o : objs) o.prepare (sr);
            surgeDrift.set (sr, 7.0);
            ebbDrift.set (sr, 13.0);
            revHp.c = sk::lpCoef (120.0, sr);
            echoRing.init ((int) (0.8 * sr)); echoLp1.c = echoLp2.c = sk::lpCoef (1250.0, sr);
            preRing.init ((int) (0.05 * sr));
            stoneRing.init ((int) (0.15 * sr)); stoneLp.c = sk::lpCoef (3500.0, sr);
            scatRing.init ((int) (0.2 * sr));
            {   // Warband's tree scatter: 12 sparse reflections between 8 and 125 ms, side to side, each quieter
                double ms = 8.0;
                for (int k = 0; k < kScat; ++k)
                {
                    scatDly[(size_t) k] = ms * 0.001 * sr;
                    const double g = 0.6 * std::exp (-ms / 60.0), a = ((k % 2) ? 0.75 + 0.15 * ((k / 2) % 3) : 0.1 + 0.15 * ((k / 2) % 3)) * sk::pi * 0.5;
                    scatL[(size_t) k] = std::cos (a) * g; scatR[(size_t) k] = std::sin (a) * g;
                    ms = ms * 1.22 + 1.5;
                }
            }
            duckUp = 1.0 - std::exp (-1.0 / (0.004 * sr)); duckDown = 1.0 - std::exp (-1.0 / (0.22 * sr)); bedK = 1.0 - std::exp (-1.0 / (0.6 * sr));
            forge.prepare (sr, cap);
            setUpPrep (mem.prep, sr, cap);
            fadeStep = 1.0 / std::max (1.0, 0.005 * sr);
            {
                using F = sk::Forge;
                const int H = F::kHit, V = F::kVoice, T = F::kTexture;
                const F::Bank fb[] = {
                    { kBankFirst[bSteel],  kBankCount[bSteel],  F::rSteel,  H,     H, false },
                    { kBankFirst[bFlight], kBankCount[bFlight], F::rFlight, H | T, T, false },
                    { kBankFirst[bImpact], kBankCount[bImpact], F::rThump,  H,     H, false },
                    { kBankFirst[bHoof],   kBankCount[bHoof],   F::rHoof,   H,     H, false },
                    { kBankFirst[bSiege],  kBankCount[bSiege],  F::rBoom,   H,     H, false },
                    { kBankFirst[bDrum],   kBankCount[bDrum],   F::rThump,  H,     H, false },
                    { kBankFirst[bHorn],   kBankCount[bHorn],   F::rHorn,   V | T, V, false },
                    { kBankFirst[bCrowd],  kBankCount[bCrowd],  F::rCrowd,  V | T, V, false },
                };
                forge.setBanks (fb, (int) (sizeof (fb) / sizeof (fb[0])));
            }
            reset();
        }

        void reset()
        {
            reverb.reset();
            echoRing.clear(); echoLp1.s = echoLp2.s = 0.0;
            preRing.clear(); scatRing.clear(); stoneRing.clear(); stoneLp.s = 0.0; fgEnv = bedEnv = 0.0; duckG = 1.0;
            limiter.reset();
            for (auto& e : ev) e.on = false;
            audition.on = false;
            evG = outG = 1.0; swapFade = modeWait = false;
            winding = false; lastPosValid = false; sinceT = 0;
            resetScene();
            dirty = true;
        }

        // where the battle is in its own story: nothing that has been heard (the tails ring on)
        void resetScene()
        {
            peltT = 0.0; doorT = 3.0; farT = 0.0; rumbleT = 0.0; clockS = 0; lastHit.fill (-1000000);
            for (auto& q : queue) q.on = false;
            for (auto& f : flashes) f.age = 99.0;
            ctl = 0; cavBusy = 0.0; pulse.fill (0.0);
            lx = ly = lh = 0.0; lsx = lsy = ptx = pty = 0.0; walkPh = 0.0; wasWalking = false; lFirst = true; tideNow = tide;
            phaseU = kWaveStart; phaseNow = phaseOf (phaseU); phaseFury = furyOf (phaseU); prevPhase = -1;   // a new battle opens with the call to arms
            drumT = 0.0; drumStep = 0; nextBeat = -1.0; washT = 0.0; drumPulse = hornPulse = 0.0; hornTimer = 8.0; roarBoost = 0.0;
            crowdLvl = murmurLvl = 0.0; surge = iNow = 0.5;
        }

        int getLatencySamples() const { return limiter.latency(); }
        bool finished() const { return false; }   // 2.14.0: a battle never ends (sk::render::renderOneShot renders a set length)

        // 2.18.0: Headphones on or off no longer cuts the battle off: it fades for 5 ms, every sound is placed again, and it fades back
        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m == spatial.mode()) { modeWait = false; return; }
            const auto two = [] (sk::OutMode x) { return x == sk::OutMode::stereo || x == sk::OutMode::binaural; };
            modeNext = m; modeWait = true;
            if (clockS == 0 || ! (two (m) && two (spatial.mode()))) applyMode();   // nothing heard yet, or other speakers altogether
        }
        void regenerate (unsigned int newSeed) { seedNow = newSeed; rng.seed (newSeed); drumRng.seed (newSeed ^ 0x5d8f3a21u); forge.seed (newSeed); }
        // 2.18.0: with Lock Randomness on, a loop or a jump back on the timeline starts the battle again, so each pass is the same
        void setHostFlags (bool locked, bool) { lockedNow = locked; }
        void setPlayhead (long long pos, bool valid)
        {
            if (lockedNow && valid && lastPosValid && pos < lastPos) rewind();
            lastPos = pos; lastPosValid = valid;
        }
        // a render's ending: nothing new starts, what sounds (and what is on its way) plays out
        void windDown() { winding = true; }
        // 2.8.2: Drums on Tempo follows the host's position too (it used only the tempo, so its 8th notes fell anywhere)
        void setTransport (double bpm, double ppq, bool playing)
        {
            if (bpm > 1.0) hostBpm = bpm;
            hostPlaying = playing;
            if (playing) { ppqNow = ppqBase = ppq; sinceT = 0; }   // in step with the host every block (control() counts on from here)
        }

        // 2.16.0: a host with a timeline (not the standalone app, not a render): Follow Timeline plays only while it moves
        void setHostClock (bool b) { hostClock = b; }
        bool halted() const { return follow && hostClock && ! hostPlaying; }

        // 2.9.0: audition (YOUR SOUNDS): command c plays slot c once, straight ahead, dry, with no Haze and no distance
        // filter, so you hear the sound you gave, at about the level of a default battle. A new one replaces the one playing.
        void command (int c)
        {
            if (c < 0 || c >= SLOTS || (int) mMeta.size() < SLOTS * 3 || meta (c, 0) <= 64.0f) return;
            auto& a = audition;
            a = Ev {};
            a.on = true; a.type = tSteel;
            startSlot (a, c, 1.0, kSlotSeconds);
            a.hzG = a.hzNow = 1.0;
            a.dg = a.dgS = 0.5;   // (-6 dB from a sound at 10 m: about as loud as the default battle)
            sk::panGains (0.0, a.gL, a.gR);
            spatial.place (a.pan, 0.0, 0.0, a.gL, a.gR);
        }

        // ---- captured audio (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        // 2.8.2: Build From Input waits while the session is being saved or a sound loaded, and while Lock Randomness holds the take
        void setCaptureAllowed (bool b) { captureOk = b; }
        // 2.18.0: what is known about your sounds (where each starts and ends, how loud it is) is worked out as they are loaded, off the
        // audio thread, and comes in with them: the battle is level from its first moment. It also stays through a restart (Lock Randomness):
        // each locked play cleaned and faded the stored sounds once more, so two plays were never the same and the starts of the hits wore away
        struct MemPrep { sk::SlotPrep prep; };
        MemPrep& memPrep() { return mem; }
        static void prepareMemory (std::vector<float>& audio, const std::vector<float>& meta, double sampleRate, MemPrep& m)
        {
            const int len = (int) (kSlotSeconds * sampleRate);
            setUpPrep (m.prep, sampleRate, len);
            // (finish() also writes each sound's peak and "already cleaned" mark: into the kit's own copy, not yet in use)
            m.prep.finish (audio, const_cast<std::vector<float>&> (meta), kBankFirst, kBankCount, kBanks);
        }
        void memoryReady() { mem.prep.finish (mAudio, mMeta, kBankFirst, kBankCount, kBanks); }   // before a render: every sound at its level from the first moment

        // new sounds are waiting: fade what is playing for 5 ms first (they were cut off dead, with a click)
        bool readyForSwap()
        {
            bool any = audition.on;
            for (const auto& e : ev) any = any || e.on;
            if (! any) return true;
            if (! swapFade) { swapFade = true; for (int k = 0; k < SLOTS; ++k) keyWas[(size_t) k] = slotKey (k); }
            return evG <= 0.0;
        }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                for (int s = 0; s < SLOTS; ++s) if ((int) mMeta.size() >= (s + 1) * 3) setMeta (s, 0.0f, 0.0f, 0.0f);
            }
            // after the fade, a sound whose tile did not change carries on (it fades back in); the battle used to start again from silence
            const bool faded = swapFade && evG <= 0.0;
            auto goes = [this, faded] (const Ev& e) { return ! faded || slotKey (e.slot) != keyWas[(size_t) e.slot]; };
            for (auto& e : ev) if (e.on && goes (e)) e.on = false;
            if (audition.on && goes (audition)) audition.on = false;
            swapFade = false;
            forge.abort();
            mem.prep.recheck (mAudio, mMeta);   // (only what is another sound now is looked at again)
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            intensity = v[pFury] / 100.0;
            surgeAmt  = v[pSwell] / 100.0;
            spread    = v[pSpread] / 100.0;
            journeyP = v[pJourney] / 100.0;
            route    = std::max (0, std::min (2, (int) std::lround (v[pRoute])));
            reach    = v[pReach];
            walkS    = v[pWalk];
            tide     = v[pTide] / 100.0;
            ebb      = v[pEbb] / 100.0;
            waves    = v[pFlow] > 0.5f;
            waveLen  = std::max (10.0, (double) v[pWaveLen]);
            roarAmt  = v[pRoar] / 100.0;
            murmurAmt = v[pMurmur] / 100.0;
            haze     = v[pHaze] / 100.0;
            echoAmt  = v[pEcho] / 100.0;
            air      = 0.3 + 0.9 * haze;
            drums    = v[pDrums] / 100.0;
            farAmt   = v[pFar] / 100.0;
            inside   = v[pInside] / 100.0;
            follow   = v[pFollow] > 0.5f;
            horns    = v[pHorns] / 100.0;
            drumSync = v[pDrumSync] > 0.5f;
            double sx = 0.0, sy = 0.0, sw = 0.0, dsum = 0.0, cxs = 0.0, cys = 0.0;
            farR = 60.0;
            for (int u = 0; u < kUnits; ++u)
            {
                lvl[(size_t) u]  = v[unitLevel (u)] / 100.0;
                dist[(size_t) u] = v[unitDist (u)];
                bear[(size_t) u] = v[unitBear (u)] * sk::twoPi / 360.0;
                const double l = lvl[(size_t) u];
                sx += l * std::sin (bear[(size_t) u]); sy += l * std::cos (bear[(size_t) u]);
                sw += l; dsum += l * dist[(size_t) u];
                cxs += l * dist[(size_t) u] * std::sin (bear[(size_t) u]); cys += l * dist[(size_t) u] * std::cos (bear[(size_t) u]);
                if (l > 0.0) farR = std::max (farR, dist[(size_t) u]);
            }
            meanBear = sw > 0.0 ? std::atan2 (sx, sy) : 0.0;
            meanDist = sw > 0.0 ? dsum / sw : 60.0;
            centX = sw > 0.0 ? cxs / sw : 0.0; centY = sw > 0.0 ? cys / sw : 60.0;
            varAmt    = v[pVariation] / 100.0;
            pitchMul  = v[pPitchSpread] / 50.0;
            revAmt    = v[pReverb] / 100.0;
            levelTgt  = sk::dbToLin (v[pLevel]);   // 2.8.2: glided to in process() (a jump clicked)
            dryAmt    = v[pDry] / 100.0;
            fromInput = v[pFromInput] > 0.5f;
            forge.setOn (fromInput);
            ceilLin = sk::dbToLin (v[pCeiling]);
            limiter.setCeiling (ceilLin);
            decayTgt = v[pDecay]; dampTgt = 7500.0 - 4500.0 * air;   // the tail's decay and damping glide to a new setting (process ())
            if (! revPrimed) { decayNow = decayTgt; dampNow = dampTgt; dryNow = dryAmt; levelLin = levelTgt; reverb.set (1.8, decayNow, dampNow, 1.0); revPrimed = true; }
            const double occAmt = std::min (1.5, std::min (1.0, meanDist / 300.0) * 0.8 + 0.75 * haze);   // Warband's occlusion: a far army is dull and set back
            for (auto& o : occ) o.set (sr, occAmt, 2400.0);
            for (auto& o : occE) o.set (sr, occAmt, 2400.0);
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out) { step (inL, inR, out, nullptr, 0); }

        // 2.17.0: every input channel (L R C LFE, then the surrounds; 7.1: sides then rears). The banks still listen to a
        // left and right fold; Dry keeps each channel on its own speaker on a surround output (it was folded to the front pair)
        inline void processMulti (const double* in, int numIn, double* out)
        {
            double inL = in[0], inR = numIn > 1 ? in[1] : in[0];
            if (numIn > 2)
            {
                double c[8] = {};
                for (int k = 0; k < std::min (numIn, 8); ++k) c[k] = in[k];
                inL = 0.7 * c[0] + 0.5 * c[2] + 0.5 * c[4] + 0.4 * c[6];
                inR = 0.7 * c[1] + 0.5 * c[2] + 0.5 * c[5] + 0.4 * c[7];
            }
            step (inL, inR, out, numIn > 2 ? in : nullptr, numIn);
        }

    private:
        inline void step (double inL, double inR, double* out, const double* multi, int numIn)
        {
            if (++revTick >= 32)   // the reverb's decay and damping glide to a new setting (about 20 ms a step in 32-sample steps)
            {
                revTick = 0;
                if (std::abs (decayTgt - decayNow) > 1.0e-5 || std::abs (dampTgt - dampNow) > 1.0e-2)
                {
                    decayNow += (decayTgt - decayNow) * 0.03; dampNow += (dampTgt - dampNow) * 0.03;
                    reverb.set (1.8, decayNow, dampNow, 1.0);
                }
            }
            levelLin += (levelTgt - levelLin) * levelK;   // Battle Level glides (about 10 ms)
            // your input builds the banks (the empty slots, and renews what it built)
            if (captureOk && (int) mAudio.size() >= SLOTS * cap && (int) mMeta.size() >= SLOTS * 3)
                forge.process (0.5 * (inL + inR), mAudio.data(), mMeta.data(), [this] (int s)
                {
                    for (const auto& e : ev) if (e.on && e.slot == s) return true;
                    return false;
                });

            if (++ctl >= kCtl) { ctl = 0; control(); }
            ++sinceT;
            if (swapFade) evG = std::max (0.0, evG - fadeStep);
            else if (evG < 1.0) evG = std::min (1.0, evG + fadeStep);
            if (modeWait) { outG = std::max (0.0, outG - fadeStep); if (outG <= 0.0) applyMode(); }
            else if (outG < 1.0) outG = std::min (1.0, outG + fadeStep);

            spatial.begin (bus);
            const bool bin = spatial.binaural();
            double rev = 0.0, front = 0.0, bed = 0.0, all = 0.0;
            for (auto& e : ev)
            {
                if (! e.on) continue;
                double s = 0.0;
                if (e.type == tArrow || e.type == tShell) s = renderPath (e);
                else s = renderSlot (e);
                s *= evG;
                if (e.type == tWash || e.type == tFar || e.type == tRumble) { bed += std::abs (s); s *= duckG; }
                else front += std::abs (s);
                all += s;
                sk::approach (e.panNow, e.pan, 0.004, bus.n);   // moving sounds glide, they never jump
                e.energy = 0.995 * e.energy + 0.005 * std::abs (s);
                if (bin) objs[(size_t) (&e - &ev[0])].process (s, 1.0, bus.earL, bus.earR);   // straight to the ears
                else bus.add (s, e.panNow);
                rev  += s * e.send * e.sendK;
            }
            // the ambience and the far battle give way (up to about 7 dB) while something in front is sounding, and come back
            {
                fgEnv += (front - fgEnv) * (front > fgEnv ? duckUp : duckDown);
                bedEnv += (bed - bedEnv) * bedK;
                const double f2 = fgEnv * fgEnv, b2 = 4.0 * bedEnv * bedEnv;
                duckG = 1.0 - kDuck * f2 / (f2 + b2 + 1.0e-12);
            }

            for (int i = 0; i < bus.n; ++i) bus.v[i] = occ[(size_t) i].process (bus.v[i]) * levelLin * kMakeup;
            if (bin)
            {
                bus.earL = occE[0].process (bus.earL) * levelLin * kMakeup;
                bus.earR = occE[1].process (bus.earR) * levelLin * kMakeup;
            }
            if (audition.on)   // after the Haze filter, and not into the reverb or the echo
            {
                const double a = renderSlot (audition) * levelLin * kAuditionGain * evG;
                if (bin) { bus.earL += a * 0.7071; bus.earR += a * 0.7071; }
                else bus.add (a, audition.pan);
            }
            // the echo of a far army: the whole scene (what each sound sends grows with its distance) comes back dark, late and
            // spread round you by the reverb's lines, whatever the Reverb dial says
            {
                const double src = rev * levelLin * kMakeup;
                double e = echoRing.read (0.337 * sr) * 0.62 + echoRing.read (0.571 * sr) * 0.38;
                e = echoLp2.process (echoLp1.process (e));
                echoRing.push (src * 0.8 + e * 0.42);
                scatRing.push (all * levelLin * kMakeup);
                rev *= levelLin * kMakeup * revAmt;
                rev += e * echoAmt * 18.0;
            }

            // inside the walls: the stone on all sides gives everything back a few times, hard and fairly bright
            double stL = 0.0, stR = 0.0;
            {
                const double t1 = stoneRing.read (0.0237 * sr), t2 = stoneRing.read (0.0371 * sr), t3 = stoneRing.read (0.0529 * sr),
                             t4 = stoneRing.read (0.0713 * sr), t5 = stoneRing.read (0.0979 * sr);
                stoneRing.push (all * levelLin * kMakeup + stoneLp.process (t4) * 0.28);
                stL = (0.50 * t1 + 0.34 * t3 + 0.20 * t5 + 0.12 * t4) * inside * kStone;
                stR = (0.42 * t2 + 0.27 * t4 + 0.16 * t5 + 0.14 * t1) * inside * kStone;
            }
            preRing.push (rev);
            rev = preRing.read (0.022 * sr);   // the room answers a little late, so a hit is heard before its tail
            double rl = 0.0, rr = 0.0, lines[8];
            reverb.processMulti (rev - revHp.process (rev), lines, rl, rr);
            {   // the ground, the trees and the walls answering back, before the tail
                double sl = 0.0, sr2 = 0.0;
                for (int k = 0; k < kScat; ++k)
                {
                    const double v = scatRing.read (scatDly[(size_t) k]);
                    sl += v * scatL[(size_t) k]; sr2 += v * scatR[(size_t) k];
                }
                const double amt = kScatter * (0.35 + 0.65 * revAmt);
                sl *= amt; sr2 *= amt;
                rl += sl + stL; rr += sr2 + stR;
                sl += stL; sr2 += stR;
                for (int k = 0; k < 8; ++k) lines[k] += 0.3 * ((k & 1) ? sr2 : sl);   // (surround and headphones hear it through the reverb's places)
            }
            spatial.reverb (bus, lines, rl, rr);
            dryNow += (dryAmt - dryNow) * 0.003;   // about 7 ms
            const int outs = spatial.outputs();
            const bool perChannel = multi != nullptr && outs > 2;   // surround in, surround out: dry goes straight across
            spatial.render (bus, out);   // (the battle alone: your Dry goes in after its peaks are rounded)
            // 2.18.0: a single hit close by could stand 20 dB over the Ceiling, and the limiter pulled the whole mix (your Dry with
            // it) down for it. What is over the Ceiling is now rounded off: nothing reaches the limiter more than 6 dB over.
            for (int k = 0; k < outs; ++k)
            {
                const double a = std::abs (out[k]);
                if (a > ceilLin) out[k] = std::copysign (ceilLin * (1.0 + std::tanh (a / ceilLin - 1.0)), out[k]);
            }
            if (! perChannel) { out[0] += inL * dryNow; out[1] += inR * dryNow; }
            else
                for (int k = 0; k < std::min (numIn, 8); ++k)
                    out[k < outs ? k : k - 2] += multi[k] * dryNow;   // (7.1 in, 5.1 out: the rears join the surrounds)
            if (outG < 1.0) for (int k = 0; k < outs; ++k) out[k] *= outG;
            limiter.process (out, outs);
        }

    public:
        void fillView (View& vw) const
        {
            for (int i = 0; i < MAXE; ++i)
            {
                const auto& e = ev[(size_t) i];
                auto& d = vw.ev[(size_t) i];
                d.type = e.on ? e.type : -1;
                d.x = (float) e.x; d.y = (float) e.y;
                d.energy = (float) std::min (1.0, e.energy * 12.0 / std::max (e.dg, 0.02));
            }
            for (int i = 0; i < NFLASH; ++i)
                vw.flash[(size_t) i] = { (float) flashes[(size_t) i].x, (float) flashes[(size_t) i].y, (float) flashes[(size_t) i].age };
            for (int s = 0; s < SLOTS; ++s)
            {
                vw.slotLen[(size_t) s]  = (float) (meta (s, 0) / sr);
                vw.slotPeak[(size_t) s] = meta (s, 1);
                vw.slotFlag[(size_t) s] = meta (s, 0) > 64.0f ? (unsigned char) std::lround (std::min (2.0f, std::max (0.0f, meta (s, 2)))) : 0;
            }
            for (int s = 0; s < SLOTS; ++s) vw.slotWarn[(size_t) s] = mem.prep.get (s).warn;
            vw.surge = (float) surge;
            vw.intensityNow = (float) iNow;
            for (int u = 0; u < kUnits; ++u) vw.pulse[(size_t) u] = (float) pulse[(size_t) u];
            vw.lx = (float) lx; vw.ly = (float) ly; vw.heading = (float) lh; vw.tide = (float) tideNow;
            vw.flow = waves ? 1 : 0; vw.phase = phaseNow; vw.phaseU = (float) phaseU;
            vw.halted = halted();
            vw.fromInput = fromInput; vw.inputDb = fromInput ? forge.getStatus().levelDb : -90.0f;   // (the meter stands still when it is not listening)
            vw.drum = (float) drumPulse; vw.horn = (float) hornPulse; vw.roar = (float) std::min (1.0, crowdLvl);
        }

    private:
        static constexpr double kStone = 0.8, kYard = 0.3, kWallR = 22.0, kDoorGain = 1.0;   // inside the walls: echo level, share that clears them, how far they stand
        static constexpr int kCtl = 32;
        static constexpr double kMakeup = 2.3, kAuditionGain = 2.6;   // 2.16.0: the battle leaves the limiter more room (it was 2.6)
        static constexpr double kDuck = 0.55, kFarGain = 2.0, kScatter = 0.38, kRumbleGain = 1.8;
        // 2.16.0: how many of each may sound at once (a new one takes the oldest one's place), so no layer piles into mush
        static constexpr int kMost[kTypes] = { 5, 14, 6, 3, 4, 10, 3, 1, 1, 8, 4, 14, 5, 3, 6, 6 };   // (heard about 15 dB under the sounds themselves)
        static constexpr int kScat = 12;

        struct Ev
        {
            bool on = false;
            int type = 0, slot = 0;
            double pos = 0, rate = 1, end = 0, fade = 64, gain = 0, age = 0;
            double gL = 1, gR = 1, send = 0.3, x = 0, y = 0, energy = 0, dg = 1;
            bool fresh = true;   // its binaural object starts clean
            sk::Pan pan;
            sk::Lp1 lpA, lpB, hp, tl;   // distance, a thin take (hp), a dull take (tl)
            double pos0 = 0, fadeIn = 64, wobSt = 0, wobInc = 0, wobPh = 0;   // where it started, its fade-in, its pitch wobble
            // arrow / shell: a flight sound of yours, played over an arc
            double t = 0, dur = 0.4, x0 = 0, y0 = 0, x1 = 0, y1 = 0; bool child = false;
            int wait = 0;   // samples of silence before the sound starts (so it arrives as the arrow does)
            // in the world: where it is now, how it moves, how far it is, its doppler
            double wz = 0, vx = 0, vy = 0, r = 1, prevR = -1, baseRate = 1, dop = 1, dgS = 1, apex = 0;
            bool placed = false, flashed = false, releasing = false;
            bool atWall = false;              // a flight that ends on the castle wall
            sk::Lp1 wl, wl2;                  // the castle wall between you and it
            // 2.8.0: the read: your sound through a low-pass that follows the rate (so a sound played faster does not fold its top into the band),
            // then an 8-point windowed-sinc read (the linear read left images 10 to 21 dB under a re-pitched tone)
            sk::Biquad aa1, aa2; double hb[8] = {}, aaRate = -1.0; int fIdx = 0;
            sk::Pan panNow;   // what is heard (glides toward pan)
            double snapAt = 0.0, snap = 1.0, snapK = 1.0, sendK = 1.0;   // 2.16.0: metal in a battle is cut off short
            double floorC = 0.0;   // 2.16.0: the far battle's low-pass never closes below this, so its clashes still read as clashes
            double darkC = 0.0;   // 2.8.2: a low-pass this sound keeps wherever it is (Murmur: place() used to undo it as you moved)
            // 2.9.0: Haze makes up part of what it takes away: the same sound through the air WITHOUT Haze (refC) is followed
            // beside the real one, and the level it lost (in dB) is given back at kHazeBack, so a bright sound gets more back than a dull one
            sk::Lp1 rA, rB; double refC = 0.0, eRef = 0.0, eOut = 0.0, hzG = 1.0, hzNow = 1.0;
        };

        struct Pending { bool on = false; int count = 0, type = 0; double x = 0, y = 0, rateMul = 1, gainMul = 1, x1 = 0, y1 = 0, vx = 0, vy = 0, dur = 0; int kind = 0; };
        struct Flash { double x = 0, y = 0, age = 99.0; };

        static void setUpPrep (sk::SlotPrep& p, double sampleRate, int len)
        {
            p.prepare (SLOTS, len, sampleRate);
            p.setTargets (kBankTargetDb, kBanks);
            // 2.16.0: a clash is cut short in the battle, so it is levelled on the part that is heard (a ringing sword came out up to 8 dB quieter)
            for (int k = 0; k < kBankCount[bSteel]; ++k) p.setHitWindow (kBankFirst[bSteel] + k, 0.05f);
        }
        // which sound a tile holds (enough of it to tell one from another)
        uint32_t slotKey (int s) const
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3) return 0;
            const int len = std::max (0, std::min (cap, (int) meta (s, 0)));
            uint32_t h = 2166136261u ^ (uint32_t) len;
            const float* a = mAudio.data() + (size_t) s * (size_t) cap;
            if (len > 1) for (int k = 0; k < 48; ++k)
                h = (h ^ (uint32_t) (int32_t) std::lround (a[(size_t) ((long long) (len - 1) * k / 47)] * 8388607.0f)) * 16777619u;
            return h;
        }
        void applyMode()
        {
            spatial.setMode (modeNext);
            modeWait = false;
            for (auto& e : ev) if (e.on) { e.placed = false; e.fresh = true; place (e, e.x, e.y, e.wz); }   // the same places, in the new layout
            if (audition.on)
            {
                sk::panGains (0.0, audition.gL, audition.gR);
                spatial.place (audition.pan, 0.0, 0.0, audition.gL, audition.gR);
            }
        }
        // the timeline went back under Lock Randomness: the battle starts again as it did, what was sounding dies away in 5 ms
        void rewind()
        {
            for (auto& e : ev) if (e.on && ! e.releasing) release (e);
            resetScene();
            rng.seed (seedNow); drumRng.seed (seedNow ^ 0x5d8f3a21u);
            seqPh.fill (0.0); lastPick.fill (0); slotHz.fill (1.0);
            surgeDrift = sk::Drift(); surgeDrift.set (sr, 7.0);
            ebbDrift = sk::Drift(); ebbDrift.set (sr, 13.0);
        }

        float meta (int s, int k) const { return mMeta[(size_t) (s * 3 + k)]; }
        void setMeta (int s, float len, float peak, float flag)
        {
            mMeta[(size_t) (s * 3)] = len; mMeta[(size_t) (s * 3 + 1)] = peak; mMeta[(size_t) (s * 3 + 2)] = flag;
        }
        // playable: something is there, and (if it was built from your input) Build From Input is on
        bool slotValid (int s) const { return meta (s, 0) > 64.0f && (fromInput || meta (s, 2) < 1.5f); }

        // a random sound of a bank (never the one it played last, when it has others); -1 if the bank is empty
        int pickFrom (int bank) { return pickFrom (bank, rng); }
        int pickFrom (int bank, sk::Rng& dice)
        {
            int valid[SLOTS], n = 0;
            for (int k = 0; k < kBankCount[bank]; ++k)
                if (slotValid (kBankFirst[bank] + k)) valid[n++] = kBankFirst[bank] + k;
            if (n == 0) return -1;
            int s = valid[dice.below (n)];
            if (n > 1 && s == lastPick[(size_t) bank]) s = valid[(dice.below (n - 1) + (int) (std::find (valid, valid + n, s) - valid) + 1) % n];
            lastPick[(size_t) bank] = s;
            return s;
        }
        bool bankHas (int bank) const
        {
            for (int k = 0; k < kBankCount[bank]; ++k) if (slotValid (kBankFirst[bank] + k)) return true;
            return false;
        }

        //======================================================================
        // Scheduler
        void control()
        {
            const double dt = kCtl / sr;
            if (hostPlaying) ppqNow = ppqBase + (double) sinceT * hostBpm / (60.0 * sr);   // the host's position, to the sample
            if (++prepTick >= 6) { prepTick = 0; mem.prep.step (mAudio, mMeta, kBankFirst, kBankCount, kBanks); }   // the sounds you gave: DC, clicks, silence, loudness
            if (halted())   // the timeline stands: nothing new starts, what sounds is let go (the reverb rings out), the battle waits
            {
                for (auto& q : queue) q.on = false;
                for (auto& f : flashes) f.age += dt;
                for (auto& x : pulse) x = 0.0;
                drumPulse *= std::exp (-dt * 6.0); hornPulse *= std::exp (-dt * 3.0); roarBoost *= std::exp (-dt * 3.0); crowdLvl *= std::exp (-dt * 3.0);   // (the meters come to rest)
                journeyAndTide (dt, false);
                for (auto& e : ev) if (e.on) { e.age += dt; if (! e.releasing) release (e); if (e.type == tArrow || e.type == tShell) updatePath (e); }
                return;
            }
            surge = surgeDrift.process (rng, kCtl);
            if (winding) iNow = crowdLvl = murmurLvl = 0.0;
            else
            {
                battleArc (dt);
                const double sw = waves ? 0.5 * surgeAmt : surgeAmt;   // in Waves the arc does most of the rising and falling
                iNow = sk::clampd (intensity * phaseFury * (1.0 - 0.8 * sw + 1.6 * sw * surge), 0.0, 1.4);
            }

            for (auto& f : flashes) f.age += dt;
            journeyAndTide (dt, true);

            for (auto& x : pulse) x *= std::exp (-dt * 3.0);
            cavBusy = std::max (0.0, cavBusy - dt);
            auto base = [this] (double act) { return (0.4 + 28.0 * std::pow (act, 1.6)) * (0.35 + 0.9 * iNow); };
            if (iNow > 0.005)
            {
                const double wall = lvl[uWall], arch = lvl[uArchers], cav = lvl[uCavalry], siege = lvl[uSiege];
                if (wall > 0.0 && rng.chance (base (wall) * 0.42 * dt)) { scheduleFlurry(); pulse[uWall] = 1.0; }
                if (arch > 0.0 && rng.chance (base (arch) * 0.06 * dt)) { scheduleVolley(); pulse[uArchers] = 1.0; }
                if (arch > 0.0 && rng.chance (base (arch) * 0.12 * dt)) { scheduleArrow (0); pulse[uArchers] = 1.0; }
                if (cav > 0.0 && cavBusy <= 0.0 && rng.chance ((0.03 + 0.22 * cav) * (0.3 + iNow) * dt)) { scheduleCharge(); pulse[uCavalry] = 1.0; }
                if (siege > 0.0 && rng.chance ((0.05 + 0.6 * std::pow (iNow, 1.5)) * siege * 0.8 * dt)) { scheduleBlast(); pulse[uSiege] = 1.0; }
            }

            clockS += kCtl;
            if (! winding) hostControl (dt);

            if (inside > 0.0 && iNow > 0.02)   // the wall being pelted, and the gate
            {
                const double shot = std::max (lvl[uArchers], lvl[uSiege]);
                peltT -= dt;
                if (shot > 0.0 && peltT <= 0.0)
                {
                    double x, y;
                    wallPoint (x, y);
                    if (auto* p = enqueue (tPelt, 0.0, x, y, 0.8 + 0.5 * rng.uni(), inside * (0.4 + 0.6 * shot), 0.0, 0.0, false)) p->kind = 1;
                    peltT = (0.3 + 1.4 * rng.uni()) / ((1.2 + 4.0 * iNow) * (0.35 + 0.65 * shot));
                }
                doorT -= dt;
                if (doorT <= 0.0)
                {
                    if (iNow > 0.15) rattleGate (0.55 + 0.45 * rng.uni(), 0.0);
                    doorT = (4.0 + 7.0 * rng.uni()) / (0.5 + iNow);
                }
            }

            if (farAmt > 0.0 && iNow > 0.02)   // the battle beyond: more of it the fiercer the fight
            {
                farT -= dt;
                if (farT <= 0.0) { spawnFar(); farT = (0.4 + 1.2 * rng.uni()) / (3.0 + 11.0 * iNow); }
                rumbleT -= dt;
                if (rumbleT <= 0.0) { spawnRumble(); rumbleT = (0.6 + 0.8 * rng.uni()) / (2.0 + 6.0 * iNow); }
            }

            // keep the distant wash going (2.9.0: four pieces overlapping, each new one at least 0.15 s after the last, so they never start together)
            washT -= dt;
            if (std::max (crowdLvl, murmurLvl) > 0.02)
            {
                int washing = 0;
                for (auto& e : ev) if (e.on && ! e.releasing && e.type == tWash) ++washing;
                if (washing < 4 && (washT <= 0.0 || washing < 2)) spawnWash();
            }

            for (auto& q : queue)
            {
                if (! q.on) continue;
                q.count -= kCtl;
                // 2.8.0: with every voice busy the quietest one fades out (5 ms) and the sound waits for it; one that has waited 60 ms is dropped
                if (q.count <= 0 && (spawn (q) || q.count < -(int) (0.06 * sr))) q.on = false;
            }

            for (auto& e : ev)
            {
                if (! e.on) continue;
                e.age += dt;
                if (haze > 0.0 && e.eRef > 1.0e-12)   // Haze gives back part of the level it took (2.9.0)
                {
                    e.hzG = std::min (kHazeMax, std::pow ((e.eRef + 1.0e-14) / (e.eOut + 1.0e-14), 0.5 * kHazeBack));
                    if (e.age > 0.03) slotHz[(size_t) e.slot] += (e.hzG - slotHz[(size_t) e.slot]) * 0.05;   // where the next play of this sound starts
                }
                if (e.type == tArrow || e.type == tShell) updatePath (e);
                else if (e.vx != 0.0 || e.vy != 0.0 || lMoved)
                {
                    e.x += e.vx * dt; e.y += e.vy * dt;
                    moveTo (e, e.x, e.y, e.wz);
                }
            }
        }

        // ---- you, on your route; the tide of the whole battle ----
        // 2.18.0: you move smoothly and never faster than a horse (40 m/s, or what a short Walk Time asks), so automating Journey no
        // longer warbles the pitch of the whole battle. A real jump (a new preset, a leap in automation) is a cut, with no doppler.
        // Walk Time keeps its place when you change it, sets off from where you stand, and walks back when you turn it off.
        void journeyAndTide (double dt, bool moving)
        {
            const bool walking = walkS > 0.5, changed = walking != wasWalking;
            if (walking && changed && ! lFirst) walkPh = std::acos (1.0 - 2.0 * sk::clampd (journeyP, 0.0, 1.0)) / sk::pi;
            wasWalking = walking;
            double u = journeyP;
            if (walking)
            {
                if (moving) walkPh = std::fmod (walkPh + dt / walkS, 2.0);
                u = 0.5 - 0.5 * std::cos (sk::pi * walkPh);   // there and back, easing at the ends
            }
            double tx = 0.0, ty = 0.0, hT = 0.0;
            if (route == 0) { ty = reach * u; }
            else
            {
                const double side = route == 1 ? -1.0 : 1.0, a = u * sk::pi * 0.5;
                tx = side * 0.7 * reach * (1.0 - std::cos (a));
                ty = reach * std::sin (a);
                const double dx = centX - tx, dy = centY - ty;
                hT = std::hypot (dx, dy) > 8.0 ? std::atan2 (dx, dy) : lh;   // look at the fight
            }
            const double ox = lx, oy = ly, oh = lh;
            lSnap = lFirst || (! walking && ! changed && std::hypot (tx - ptx, ty - pty) > 25.0);
            ptx = tx; pty = ty; lFirst = false;
            if (lSnap) { lx = lsx = tx; ly = lsy = ty; lh = hT; }
            else
            {
                const double k = 1.0 - std::exp (-dt / 0.1);
                lsx += (tx - lsx) * k; lsy += (ty - lsy) * k;
                double mx = (lsx - lx) * k, my = (lsy - ly) * k;
                const double d = std::hypot (mx, my), most = dt * (walking ? std::max (40.0, 2.0 * reach / walkS) : 40.0);
                if (d > most) { mx *= most / d; my *= most / d; }
                lx += mx; ly += my;
                double dh = hT - lh;
                while (dh > sk::pi) dh -= sk::twoPi;
                while (dh < -sk::pi) dh += sk::twoPi;
                lh += dh * (1.0 - std::exp (-dt / 0.05));
            }
            lMoved = std::abs (lx - ox) + std::abs (ly - oy) + std::abs (lh - oh) > 1.0e-6;

            // the front: pushed by Tide, and surging and falling back by itself
            const double ed = ebbDrift.process (rng, kCtl);
            tideNow = sk::clampd (tide + ebb * 1.6 * (ed - 0.5), -1.0, 1.0);
        }

        // a point in the world pushed toward or away from you by the tide
        void tidePoint (double& x, double& y) const
        {
            const double s = sk::clampd (1.0 - 0.6 * tideNow, 0.3, 1.8);
            x = lx + (x - lx) * s; y = ly + (y - ly) * s;
        }

        double rangeTo (double x, double y) const { return std::hypot (x - lx, y - ly); }

        void addFlash (double x, double y)
        {
            for (auto& f : flashes)
                if (f.age > 3.0) { f = { x, y, 0.0 }; break; }
        }

        // Everything that happens somewhere is heard after the sound has travelled there.
        Pending* enqueue (int type, double delayS, double x, double y, double rateMul = 1.0, double gainMul = 1.0,
                          double vx = 0.0, double vy = 0.0, bool tof = true, double x1 = 0.0, double y1 = 0.0, double dur = 0.0)
        {
            for (auto& q : queue)
                if (! q.on)
                {
                    q = Pending {};
                    q.on = true; q.type = type; q.x = x; q.y = y; q.rateMul = rateMul; q.gainMul = gainMul;
                    q.vx = vx; q.vy = vy; q.x1 = x1; q.y1 = y1; q.dur = dur;
                    q.count = (int) std::lround ((delayS + (tof ? rangeTo (x, y) / 343.0 : 0.0)) * sr);
                    return &q;
                }
            return nullptr;
        }


        // a point around a regiment's place (in the world), pushed by the tide:
        // spread widens the angle and the depth
        void unitPoint (int u, double& x, double& y, double radialMul = 1.0)
        {
            double r = dist[(size_t) u] * radialMul * (1.0 + rng.bip() * (0.05 + 0.4 * spread));
            r = std::max (3.0, r);
            const double th = bear[(size_t) u] + rng.bip() * (0.12 + 1.1 * spread);
            x = r * std::sin (th);
            y = r * std::cos (th);
            tidePoint (x, y);
        }

        // a point near YOU, wherever you are on your route (angle from where you face)
        void nearYou (double r, double th, double& x, double& y) const
        {
            x = lx + r * std::sin (th + lh);
            y = ly + r * std::cos (th + lh);
        }

        void frontPoint (double& x, double& y, bool allowMelee)   // the Shield Wall (the odd one breaks through)
        {
            unitPoint (uWall, x, y);
            const double near = sk::clampd ((120.0 - dist[uWall]) / 80.0, 0.0, 1.0);   // a wall far off does not break through
            if (allowMelee && rng.chance (0.28 * iNow * near * (1.0 - inside)))   // (2.16.0: behind the walls nobody breaks through to you)
                nearYou (3.5 + 8.5 * rng.uni(), rng.bip() * 2.4, x, y);   // from any side
        }

        void scheduleFlurry()
        {
            double x, y;
            frontPoint (x, y, true);
            const int n = 1 + rng.below (1 + (int) (3.0 * iNow + 0.5));
            double t = 0.0;
            if (n > 1 && rng.chance (0.3)) { enqueue (tLead, 0.0, x, y); t = 0.11; }   // the swing before the blow
            if (rng.chance (0.18))   // and someone goes down after it
                enqueue (tImpact, t + 0.22 + 0.3 * rng.uni(), x + rng.bip() * 2.0, y + rng.bip() * 2.0, 1.0, 0.3);
            for (int k = 0; k < n; ++k)
            {
                enqueue (tSteel, t, x + rng.bip() * 1.5, y + rng.bip() * 1.5, 1.0, k == 0 ? 1.0 : 0.6 + 0.4 * rng.uni());
                t += 0.09 + 0.26 * rng.uni() * (0.5 + varAmt);
            }
        }

        void scheduleVolley()
        {
            double lead = 0.0;
            const int n = 2 + rng.below (4 + (int) (24.0 * iNow * lvl[uArchers]));
            for (int k = 0; k < n; ++k) scheduleArrow (lead + 0.15 + rng.uni() * (0.2 + 0.9 * varAmt));
        }

        // each arrow leaves from the archers' ranks; it is heard once its sound has reached you
        void scheduleArrow (double delayS)
        {
            double x, y;
            unitPoint (uArchers, x, y, 1.0 + 0.2 * rng.uni());
            enqueue (tArrow, delayS, x, y);
        }

        // a charge: a gallop that sweeps across the field and closes in, with thunder under it
        void scheduleCharge()
        {
            const double side = rng.chance (0.5) ? 1.0 : -1.0;
            const double sweep = 0.25 + 0.9 * spread;
            const double th0 = bear[uCavalry] - side * sweep, th1 = bear[uCavalry] + side * sweep;
            const double r0 = std::max (6.0, dist[uCavalry]);
            const int beats = std::min (28, 10 + rng.below (8 + (int) (10.0 * iNow)));
            const double stride = 0.17 + 0.07 * rng.uni();
            const double lead = 0.4 + 0.5 * lvl[uCavalry];
            std::array<double, 28> px {}, py {}, pt {};
            double t = 0.0;
            for (int k = 0; k < beats; ++k)
            {
                const double u = beats > 1 ? (double) k / (beats - 1) : 0.0;
                const double th = th0 + (th1 - th0) * u;
                const double r = std::max (4.0, r0 * (1.0 - 0.3 * u) * (1.0 + rng.bip() * 0.05));
                px[(size_t) k] = r * std::sin (th); py[(size_t) k] = r * std::cos (th);
                tidePoint (px[(size_t) k], py[(size_t) k]);
                pt[(size_t) k] = t;
                t += stride * (0.9 + 0.2 * rng.uni());
            }
            for (int k = 0; k < beats; ++k)
            {
                const int k1 = std::min (beats - 1, k + 1), k0 = k1 == k ? std::max (0, k - 1) : k;   // the way it is going
                const double dtk = std::max (0.05, pt[(size_t) k1] - pt[(size_t) k0]);
                const double vx = (px[(size_t) k1] - px[(size_t) k0]) / dtk, vy = (py[(size_t) k1] - py[(size_t) k0]) / dtk;
                const double u = beats > 1 ? (double) k / (beats - 1) : 0.0;
                const int riders = 1 + rng.below (1 + (int) (2.0 * lvl[uCavalry] + 0.5));
                for (int h = 0; h < riders; ++h)
                    enqueue (tHoof, pt[(size_t) k] + h * 0.025 * rng.uni(), px[(size_t) k] + rng.bip() * 4.0, py[(size_t) k] + rng.bip() * 4.0,
                             0.55 + 0.25 * rng.uni(), lead * (0.5 + 0.5 * rng.uni()) * (0.7 + 0.5 * u), vx, vy);
                if (k % 3 == 2 && rng.chance (0.6))
                    enqueue (tSteel, pt[(size_t) k] + 0.05, px[(size_t) k], py[(size_t) k], 1.0, 0.25 + 0.2 * rng.uni(), vx, vy);
            }
            {
                const double d[1] = { 1.5 + 0.6 * rng.uni() };
                hornCall (px[0], py[0], 92.0 + 14.0 * rng.uni(), d, 1, 0.0, 0.9);   // sound the charge
            }
            const double tot = pt[(size_t) (beats - 1)];
            cavBusy = tot + 0.5;
        }

        // siege fire: it leaves the engines (a thump, heard after its time of flight), the shell
        // tumbles overhead, and lands among the lines (or, now and then, near you)
        // 2.16.0: the castle wall around you (Inside Walls), pelted mostly on the side that faces the enemy; its gate is there too
        void wallPoint (double& x, double& y)
        {
            const double th = meanBear + rng.bip() * 1.7, r = kWallR + 2.0 * rng.bip();
            x = lx + r * std::sin (th); y = ly + r * std::cos (th);
        }
        // the gate: your Gate sample once; without one, a run of your Impacts that comes faster and weaker, as a door settles
        void rattleGate (double gain, double delayS)
        {
            const double x = lx + kWallR * std::sin (meanBear), y = ly + kWallR * std::cos (meanBear);
            if (bankHas (bGate)) { enqueue (tDoor, delayS, x, y, 0.95 + 0.1 * rng.uni(), inside * gain, 0.0, 0.0, false); return; }
            double t = delayS, gap = 0.085 + 0.03 * rng.uni(), g = inside * gain;
            for (int k = 0; k < 6; ++k)
            {
                if (auto* p = enqueue (tDoor, t, x, y, 0.55 + 0.15 * rng.uni(), g, 0.0, 0.0, false)) p->kind = 2;
                t += gap * (0.7 + 0.6 * rng.uni()); gap *= 0.82; g *= 0.76;
            }
        }

        void scheduleBlast()
        {
            double sx, sy, px, py;
            unitPoint (uSiege, sx, sy, 1.0);
            bool atWall = false;
            if (rng.chance (inside))   // behind the castle wall: most shells strike it, some clear it
            {
                if (rng.chance (kYard)) nearYou (7.0 + 12.0 * rng.uni(), rng.bip() * 3.1, px, py);
                else { wallPoint (px, py); atWall = true; }
            }
            else if (rng.chance (0.2)) nearYou (25.0 + 65.0 * rng.uni(), rng.bip() * 1.4, px, py);   // in the open: one in five comes at you,
            else unitPoint (uWall, px, py, 1.0);                                                    // the rest hit the Shield Wall
            addFlash (sx, sy);
            enqueue (tBlast, rangeTo (sx, sy) / 343.0, sx, sy, 1.0, 1.0, 0.0, 0.0, false);
            enqueue (tShell, 0.05, sx, sy, 1.0, 1.0, atWall ? 1.0 : 0.0, 0.0, true, px, py);   // (vx: it ends on the castle wall)
        }

        // a free voice, or nullptr: then the quietest one that is sounding is faded out (2.8.0: a voice used to be taken over at once, the
        // oldest first, with no fade: a click, up to 50 a second in a full battle)
        Ev* freeEvent()
        {
            for (auto& e : ev) if (! e.on) return &e;
            releaseOne();
            return nullptr;
        }
        void releaseOne()
        {
            int going = 0;
            for (const auto& e : ev) if (e.on && e.releasing) ++going;
            if (going >= 4) return;   // enough are on their way out
            Ev* best = nullptr; Ev* oldest = nullptr;
            for (auto& e : ev)
            {
                if (! e.on || e.releasing) continue;
                if (oldest == nullptr || e.age > oldest->age) oldest = &e;
                if (e.wait > 0 || e.age < 0.05 || e.pos >= e.end) continue;   // a flight still on its way, or one just started (its level is not known yet)
                if (best == nullptr || e.energy < best->energy) best = &e;
            }
            if (best == nullptr) best = oldest;
            if (best != nullptr) release (*best);
        }
        // the oldest of a kind gives its place to a new one when that layer is full
        void makeRoom (int type)
        {
            Ev* oldest = nullptr; int n = 0;
            for (auto& e : ev)
            {
                if (! e.on || e.releasing || e.type != type) continue;
                ++n;
                if (e.wait <= 0 && (oldest == nullptr || e.age > oldest->age)) oldest = &e;
            }
            if (n >= kMost[type] && oldest != nullptr) release (*oldest);
        }
        void release (Ev& e)
        {
            e.releasing = true;
            if (e.pos < e.end)
            {
                const double fo = std::min (1.0, (e.end - e.pos) / std::max (1.0, e.fade));
                const double newEnd = std::min (e.end, e.pos + 0.005 * sr * std::max (e.rate, 0.05));
                e.fade = std::max (1.0, (newEnd - e.pos) / std::max (fo, 1.0e-3));   // carries on from the level it is at
                e.end = newEnd;
            }
            if (e.type == tArrow || e.type == tShell) e.dur = std::min (e.dur, e.t + 0.006);
        }

        // Put a sound in the WORLD; what you hear is where it is from where YOU are,
        // facing the way you face (so walking past a regiment swings it around you).
        void place (Ev& e, double wx, double wy, double wz = 0.0)
        {
            e.x = wx; e.y = wy; e.wz = wz;
            const double dx = wx - lx, dy = wy - ly;
            const double x = dx * std::cos (lh) - dy * std::sin (lh);      // to your right
            const double y = dx * std::sin (lh) + dy * std::cos (lh);      // ahead of you
            const double ground = std::max (1.0, std::hypot (x, y));
            const double r = std::max (1.0, std::sqrt (x * x + y * y + wz * wz));
            e.r = r;
            const double rear = sk::clampd (-y / ground, 0.0, 1.0);
            const double pan = sk::clampd (x / ground, -1.0, 1.0) * (0.3 + 0.7 * width);
            sk::panGains (pan, e.gL, e.gR);
            const double az = std::atan2 (x, y), el = std::atan2 (wz, ground);
            spatial.place (e.pan, az, el, e.gL, e.gR);
            if (spatial.binaural())
            {
                auto& o = objs[(size_t) (&e - &ev[0])];
                if (e.fresh) { o.reset(); e.fresh = false; }
                o.set (std::atan2 (x * (0.3 + 0.7 * width), y), el, r);
            }
            e.dg = sk::distanceGain (r, 10.0, 0.75) * (1.0 - 0.2 * rear);
            // Haze: everything is heard from further away than it is (a battle in the open air is mostly dull and far), so the
            // air takes the top off even the near sounds and a far one is nearly all low end
            // 2.16.0: Haze spares what is close (a quarter of it at 8 m, all of it from about 90 m), so near and far stay apart
            const double hz = sk::clampd ((r - 8.0) / 80.0, 0.0, 1.0);
            const double lp = sk::airCutoff (r + 90.0 * haze * (0.25 + 0.75 * hz * hz * (3.0 - 2.0 * hz)), 0.6 + 1.2 * air) * (1.0 - 0.4 * rear);
            e.lpA.c = e.lpB.c = std::max (sk::lpCoef (std::max (lp, 230.0), sr), e.floorC);
            if (e.darkC > 0.0) e.lpB.c = std::max (e.lpB.c, e.darkC);
            e.refC = sk::lpCoef (std::max (sk::airCutoff (r, 0.6 + 1.2 * 0.3) * (1.0 - 0.4 * rear), 230.0), sr);   // the same place with Haze at 0
            e.send = 0.07 + 0.93 * std::min (r / 160.0, 1.0);   // near sounds are nearly dry
            // inside the walls what is beyond them is dull and set back (gently: about 1.8 kHz and 4 dB at most)
            const double out = sk::clampd ((r - kWallR - 3.0) / 20.0, 0.0, 1.0) * inside;
            e.wl.c = e.wl2.c = out > 0.0 ? sk::lpCoef (18000.0 * std::pow (0.1, out), sr) : 0.0;
            e.dg *= 1.0 - 0.37 * out;
            if (! e.placed) { e.placed = true; e.panNow = e.pan; e.prevR = r; e.dgS = e.dg; }
        }

        // Move a sound and let its pitch follow how fast it is closing on (or leaving) you: true doppler.
        void moveTo (Ev& e, double x, double y, double z)
        {
            const bool had = e.placed;
            const double rOld = e.r;
            place (e, x, y, z);
            if (! had || lSnap) return;   // (a cut to another place is not movement: no doppler)
            const double vr = (e.r - rOld) / (kCtl / sr);
            e.dop += (sk::clampd (343.0 / (343.0 + vr), 0.8, 1.25) - e.dop) * 0.35;
            if (e.type != tBlast) e.rate = e.baseRate * e.dop;
        }

        // Every play is rolled: pitch, where it starts, how long it lasts, how it fades in and out, level, tone, wobble (SkVary.h)
        sk::Vary rollVary (int bank, int kind, double spreadSt) { return rollVary (bank, kind, spreadSt, rng); }
        sk::Vary rollVary (int bank, int kind, double spreadSt, sk::Rng& dice)
        {
            auto v = sk::Vary::roll (dice, kind, varAmt, spreadSt * pitchMul, sk::Vary::nextSeq (seqPh[(size_t) bank]));
            if (kind == sk::Vary::Strike) v.skip = 0.0;   // 2.16.0: a hit starts on its attack (starting up to 4 % in lost it on most plays of a long sword clash)
            return v;
        }

        void startSlot (Ev& e, int slot, double rate, double maxLenS, const sk::Vary* v = nullptr)
        {
            if (v != nullptr) rate *= std::pow (2.0, v->pitchSt / 12.0);
            e.slot = slot;
            e.pos = (double) slot * cap;
            const double head = mem.prep.headOf (slot);
            const double len = head + mem.prep.lenOf (slot, (float) (meta (slot, 0) - head));   // (the real sound: its silent head and tail left out)
            const double skip = head + (v != nullptr ? v->skip * (len - head) : 0.0);
            e.pos += skip;
            double playLen = std::min (len - skip, maxLenS * sr * rate);
            if (v != nullptr) playLen = std::max (playLen * v->keep, std::min (len - skip, 0.02 * sr * rate));
            e.end = e.pos + playLen;
            e.pos0 = e.pos;
            e.fade = std::min (playLen * (v != nullptr ? 0.5 : 0.3), (v != nullptr ? v->release : 0.012) * sr * rate);
            e.fadeIn = std::max (1.0, (v != nullptr ? v->attack : 0.0008) * sr * rate);
            e.rate = e.baseRate = rate;
            e.gain = (v != nullptr ? v->gain : 1.0) * mem.prep.gainOf (slot) / std::max ((double) meta (slot, 1), 0.005);   // (2.16.0: 0.05 left a very quiet file quiet)   // (distance is applied as it plays, so a moving sound gets louder and quieter)
            e.hp.s = 0.0; e.hp.c = v != nullptr && v->thinHz > 0.0 ? sk::lpCoef (v->thinHz, sr) : 0.0;
            e.tl.s = 0.0; e.tl.c = v != nullptr && v->brightHz > 0.0 ? sk::lpCoef (v->brightHz, sr) : 0.0;
            e.wobSt = v != nullptr ? v->wobSt : 0.0;
            e.wobInc = v != nullptr ? v->wobHz / sr : 0.0;
            e.wobPh = v != nullptr ? v->wobPh : 0.0;
            e.energy = 0.0; e.age = 0.0;
            e.aa1.reset(); e.aa2.reset(); e.aaRate = -1.0; e.fIdx = (int) e.pos - 8; for (auto& x : e.hb) x = 0.0;
            e.hzG = e.hzNow = haze > 0.0 ? slotHz[(size_t) slot] : 1.0;   // (a short hit is over before its own measure settles)
        }

        static int bankOfType (int t)
        {
            switch (t)
            {
                case tSteel: return bSteel;   case tArrow: case tShell: return bFlight;   case tImpact: return bImpact;
                case tBlast: return bSiege;   case tWash: return bCrowd;   case tHoof: return bHoof;
                case tDrum: return bDrum;     case tPelt: return bImpact;   case tDoor: return bGate;     case tLead: return bFlight;   case tRumble: return bHoof;   default: return bHorn;
            }
        }

        // the walls have their own two banks (Debris, Gate); until you load them your Impacts stand in (kind 1: rubble, 2: a knock on the gate)
        int bankFor (const Pending& q) const
        {
            if (q.type == tPelt) return q.kind == 1 && bankHas (bDebris) ? bDebris : bImpact;
            if (q.type == tDoor) return q.kind == 2 ? bImpact : bGate;
            return bankOfType (q.type);
        }

        // false: no voice is free yet (try again shortly)
        bool spawn (const Pending& q)
        {
            if (q.type == tArrow) return spawnArrow (q);
            if (q.type == tShell) return spawnShell (q);
            if (q.type == tBlast && q.kind == 3) addFlash (q.x, q.y);
            const int bank = bankFor (q);
            if (! bankHas (bank)) return true;   // nothing of this kind in your sounds
            // two clashes, or two impacts, never start within 30 ms of each other (they smear into one dull hit)
            const bool sharp = q.type == tSteel || q.type == tImpact;
            if (sharp && clockS - lastHit[(size_t) bankOfType (q.type)] < (long long) (0.03 * sr)) return false;
            if (q.type == tLead) { spawnLead (q); return true; }
            makeRoom (q.type);
            Ev* e = freeEvent();
            if (e == nullptr) return false;
            const int slot = pickFrom (bank, q.type == tDrum ? drumRng : rng);
            *e = Ev {};
            e->on = true;
            e->type = q.type;
            e->vx = q.vx; e->vy = q.vy;
            double x = q.x, y = q.y;
            if (q.type == tSteel && x == 0.0 && y == 0.0) frontPoint (x, y, true);
            place (*e, x, y);

            switch (q.type)
            {
                case tSteel:
                {
                    const auto vy = rollVary (bSteel, sk::Vary::Strike, 4.0);
                    startSlot (*e, slot, 1.0, 0.25 + 1.2 * rng.uni(), &vy);
                    e->gain *= q.gainMul * (0.45 + 0.55 * rng.uni()) * (0.6 + 0.5 * iNow);
                    snappy (*e, 0.022, 0.03 + 0.03 * rng.uni());
                    break;
                }
                case tPelt: spawnPelt (*e, slot, q, bank == bDebris); break;
                case tDoor: spawnGate (*e, slot, q); break;
                case tHoof:
                {
                    const auto vy = rollVary (bHoof, sk::Vary::Strike, 2.5);
                    startSlot (*e, slot, q.rateMul, 0.1 + 0.12 * rng.uni(), &vy);
                    e->gain *= q.gainMul * (0.5 + 0.5 * rng.uni()) * 1.6;
                    break;
                }
                case tImpact:
                {
                    const auto vy = rollVary (bImpact, sk::Vary::Strike, 3.0);
                    startSlot (*e, slot, 1.0, 0.15 + 0.3 * rng.uni(), &vy);
                    e->gain *= q.gainMul * (0.4 + 0.5 * rng.uni());
                    break;
                }
                case tBlast:   // siege fire, and a shell landing
                {
                    const auto vy = rollVary (bSiege, sk::Vary::Strike, 1.5);
                    startSlot (*e, slot, 0.85 + 0.25 * rng.uni(), 3.0, &vy);
                    e->gain *= 1.2;
                    e->send = std::max (e->send, 0.7);
                    break;
                }
                case tDrum:
                {
                    const bool big = q.rateMul < 0.5;   // the war drum, or a smaller one
                    const auto vy = rollVary (bDrum, sk::Vary::Strike, 1.0, drumRng);   // (the drums have their own dice: on Tempo they fall the same at any buffer size)
                    startSlot (*e, slot, big ? 0.62 + 0.2 * drumRng.uni() : 1.0 + 0.25 * drumRng.uni(), big ? 1.2 : 0.5, &vy);
                    e->gain *= q.gainMul * kDrumGain;
                    e->send = std::max (e->send, 0.5);
                    break;
                }
                default:   // a horn call, of the length asked for
                {
                    const auto vy = rollVary (bHorn, sk::Vary::Sustain, 0.8);
                    startSlot (*e, slot, q.rateMul / 95.0 * (0.97 + 0.06 * rng.uni()), std::max (0.3, q.dur), &vy);
                    e->fade = std::max (e->fade, std::min (e->end - e->pos, 0.2 * sr));
                    e->gain *= q.gainMul * kHornGain;
                    e->send = std::max (e->send, 0.6);
                    hornPulse = 1.0;
                    break;
                }
            }
            if (sharp) lastHit[(size_t) bankOfType (q.type)] = clockS;
            if (q.type == tSteel || q.type == tHoof || q.type == tImpact)   // a crowded layer: each of its sounds a little lower
            {
                int same = 0;
                for (const auto& o : ev) if (o.on && ! o.releasing && o.type == q.type && o.age < 0.2) ++same;   // (just started: a real pile-up)
                e->gain /= std::sqrt (1.0 + std::max (0, same - 3) / 6.0);
            }
            if (q.type == tSteel || q.type == tHoof) lowCut (*e, 90.0);
            return true;
        }

        //======================================================================
        // The arc of the battle (Battle Flow: Waves)
        static constexpr double kWaveStart = 0.06, kAdvanceAt = 0.08;
        static int phaseOf (double u) { return u < 0.14 ? phMuster : (u < 0.19 ? phClash : (u < 0.64 ? phMelee : (u < 0.76 ? phFalter : phLull))); }
        static double furyOf (double u)
        {
            if (u < 0.14) return 0.3 + 0.3 * u / 0.14;
            if (u < 0.19) return 1.3;
            if (u < 0.64) return 1.0;
            if (u < 0.76) return 1.0 - 0.8 * (u - 0.64) / 0.12;
            return 0.16 + 0.14 * std::max (0.0, (u - 0.9) / 0.1);
        }

        void battleArc (double dt)
        {
            if (! waves)
            {
                phaseNow = prevPhase = phMelee;
                phaseFury += (1.0 - phaseFury) * std::min (1.0, dt / 1.5);
                return;
            }
            const double u0 = phaseU;
            phaseU += dt / waveLen;
            if (phaseU >= 1.0) phaseU -= 1.0;
            const int ph = phaseOf (phaseU);
            phaseFury += (furyOf (phaseU) - phaseFury) * std::min (1.0, dt / (ph == phClash ? 0.25 : 1.2));
            if (ph != prevPhase)
            {
                if (ph == phMuster) callToArms();
                else if (ph == phClash) clash();
                else if (ph == phLull) recall();
                prevPhase = ph;
            }
            if (u0 < kAdvanceAt && phaseU >= kAdvanceAt) advance();
            phaseNow = ph;
        }

        // behind the enemy lines, and behind you
        void enemyPoint (double& x, double& y) { x = centX * 1.12; y = centY * 1.12; tidePoint (x, y); }
        void ourPoint (double& x, double& y, double back) { nearYou (back, sk::pi + 0.4 * rng.bip(), x, y); }

        // a horn call: one or more blasts of the given lengths
        void hornCall (double x, double y, double f0, const double* durs, int n, double startS, double gain)
        {
            if (horns <= 0.0) return;
            double t = startS;
            for (int k = 0; k < n; ++k)
            {
                enqueue (tHorn, t, x, y, f0, gain * horns, 0.0, 0.0, true, 0.0, 0.0, durs[k]);
                t += durs[k] + 0.2;
            }
        }

        void callToArms()
        {
            double x, y;
            enemyPoint (x, y);
            const double d1[1] = { 2.6 };
            hornCall (x, y, 80.0 + 12.0 * rng.uni(), d1, 1, 0.3, 1.0);
            ourPoint (x, y, 30.0);
            const double d2[1] = { 2.2 };
            hornCall (x, y, 104.0 + 12.0 * rng.uni(), d2, 1, 3.4, 0.9);   // and yours answers
        }

        void advance()
        {
            double x, y;
            ourPoint (x, y, 28.0);
            const double d[2] = { 1.0, 2.2 };
            hornCall (x, y, 98.0 + 10.0 * rng.uni(), d, 2, 0.0, 1.0);
        }

        void clash()
        {
            double x, y;
            enemyPoint (x, y);
            const double d[1] = { 1.9 };
            hornCall (x, y, 78.0 + 8.0 * rng.uni(), d, 1, 0.0, 1.1);
            ourPoint (x, y, 26.0);
            hornCall (x, y, 100.0 + 10.0 * rng.uni(), d, 1, 0.15, 1.0);
            roarBoost = 1.0;
            for (int k = 0; k < 2; ++k) spawnWash (1.0);
            if (lvl[uWall] > 0.0) for (int k = 0; k < 3; ++k) scheduleFlurry();
            if (lvl[uCavalry] > 0.0 && cavBusy <= 0.0) { scheduleCharge(); pulse[uCavalry] = 1.0; }
            if (lvl[uArchers] > 0.0) { scheduleVolley(); pulse[uArchers] = 1.0; }
            if (lvl[uSiege] > 0.0) { scheduleBlast(); pulse[uSiege] = 1.0; }
            pulse[uWall] = 1.0;
        }

        void recall()
        {
            double x, y;
            enemyPoint (x, y);
            const double d[3] = { 0.45, 0.45, 2.0 };
            hornCall (x, y, 80.0 + 8.0 * rng.uni(), d, 3, 0.5, 0.85);
        }

        //======================================================================
        // The host: horns, drums, the roar
        void hostControl (double dt)
        {
            drumPulse *= std::exp (-dt * 6.0);
            hornPulse *= std::exp (-dt * 1.2);
            roarBoost *= std::exp (-dt / 2.5);
            const bool lull = waves && phaseNow == phLull;

            if (! waves && horns > 0.0)   // in an endless battle, now and then a call
            {
                hornTimer -= dt;
                if (hornTimer <= 0.0)
                {
                    hornTimer = 16.0 + 30.0 * rng.uni();
                    if (iNow > 0.2)
                    {
                        double x, y;
                        const double d[2] = { 1.2 + 1.4 * rng.uni(), 1.8 };
                        if (rng.chance (0.6)) { enemyPoint (x, y); hornCall (x, y, 78.0 + 14.0 * rng.uni(), d, 1 + rng.below (2), 0.0, 0.9); }
                        else { ourPoint (x, y, 30.0); hornCall (x, y, 98.0 + 14.0 * rng.uni(), d, 1, 0.0, 0.8); }
                    }
                }
            }

            drumsTick (dt, lull);
            crowdControl();
        }

        void drumsTick (double dt, bool lull)
        {
            if (drums <= 0.0) { drumT = 0.0; nextBeat = -1.0; return; }
            if (drumSync && hostPlaying && hostBpm > 1.0)
            {
                // 2.8.2: on the host's 8th notes (bar-aligned), HEARD on the beat: its time of flight is left out
                // (before, only the tempo was used: the beats fell anywhere, and each arrived its flight time, 0.2 to 0.6 s, late)
                const double beatS = 60.0 / hostBpm;
                const double ahead = ppqNow + kDrumAhead / beatS;
                const double justPast = 2.0 * kCtl / sr / beatS;   // (a beat that fell since the last look still sounds: the first of a locked play)
                if (nextBeat < ppqNow - 0.01 || nextBeat > ahead + 1.0) nextBeat = std::ceil ((ppqNow - justPast) * 2.0) * 0.5;   // a start, a jump or a loop
                while (nextBeat <= ahead + 1.0e-9)
                {
                    drumBeat (((int) std::floor (nextBeat * 2.0 + 0.5)) & 7, lull, std::max (0.0, (nextBeat - ppqNow) * beatS));
                    nextBeat += 0.5;
                }
                drumT = 0.0;
                return;
            }
            nextBeat = -1.0;
            const double bpm = drumSync && hostBpm > 1.0 ? hostBpm : 58.0 + 74.0 * sk::clampd (iNow / 1.2, 0.0, 1.0);
            drumT -= dt;
            if (drumT > 0.0) return;
            drumT = std::max (drumT + 30.0 / bpm, 0.0);   // 8th notes
            const int st = drumStep;
            drumStep = (drumStep + 1) & 7;
            drumBeat (st, lull, -1.0);
        }

        // one 8th note of the pattern; inS >= 0: heard that many seconds from now (on the host's beat), else after its flight
        void drumBeat (int st, bool lull, double inS)
        {
            static const int pats[4][8] = { { 1, 0, 0, 0, 1, 0, 0, 0 }, { 1, 0, 0, 1, 1, 0, 2, 0 }, { 1, 0, 2, 1, 1, 2, 1, 2 }, { 1, 2, 1, 2, 1, 1, 2, 1 } };
            int li = iNow < 0.35 ? 0 : (iNow < 0.7 ? 1 : (iNow < 1.05 ? 2 : 3));
            bool ours = waves && (phaseNow == phMuster || phaseNow == phClash);
            if (lull) { if (phaseU < 0.88) return; li = 0; ours = false; }   // silence, then a slow beat before the next muster
            if (waves && phaseNow == phFalter) li = std::max (0, li - 1);
            const int hit = pats[li][st];
            if (hit == 0) return;
            const double acc = (st == 0 ? 1.0 : (st == 4 ? 0.85 : 0.7)) * (hit == 2 ? 0.75 : 1.0);
            const double g = drums * acc * (0.45 + 0.55 * std::min (1.0, iNow + (lull ? 0.4 : 0.0)));
            drumPulse = 1.0;
            double x, y;
            enemyPoint (x, y);
            drumHit (x, y, hit == 2, g, inS);
            if (ours) { nearYou (24.0, sk::pi, x, y); drumHit (x, y, hit == 2, g * 0.8, inS); }
        }

        void drumHit (double x, double y, bool small, double g, double inS = -1.0)
        {
            const int n = small ? 1 : 2 + drumRng.below (2);   // a few drummers, never quite together
            for (int k = 0; k < n; ++k)
            {
                const double hx = x + drumRng.bip() * 5.0, hy = y + drumRng.bip() * 3.0;
                if (inS < 0.0) enqueue (tDrum, 0.004 + 0.018 * drumRng.uni(), hx, hy, small ? 1.0 : 0.0, g * (k == 0 ? 1.0 : 0.6));
                else   // on the beat: the first drummer exactly, the others a little after (no time of flight)
                    enqueue (tDrum, inS + (k == 0 ? 0.0 : 0.004 + 0.014 * drumRng.uni()), hx, hy, small ? 1.0 : 0.0, g * (k == 0 ? 1.0 : 0.6), 0.0, 0.0, false);
            }
        }

        // the Crowd bed: how much of your crowd sounds are playing, from the Fury and the clash
        void crowdControl()
        {
            const double fury = std::pow (sk::clampd (iNow, 0.0, 1.4), 1.4);
            crowdLvl = roarAmt * (0.2 + 0.8 * fury + 0.9 * roarBoost);
            murmurLvl = murmurAmt * 0.45;   // Warband's Murmur: a low, steady bed under it all, whatever the fight is doing
        }

        // metal in a battle: the blow, then gone. Held for holdS, then dying by 9 dB every tauS, and hardly sent to the reverb
        // (a blade's long ring, yours or the starter kit's, would otherwise hang over everything)
        void snappy (Ev& e, double holdS, double tauS)
        {
            e.snapAt = e.pos + holdS * sr * e.rate;
            e.snapK = std::exp (-1.0 / (tauS * sr));
            const double end = e.snapAt + 5.0 * tauS * sr * e.rate;
            if (end < e.end) { e.end = end; e.fade = std::min (e.fade, (e.end - e.pos) * 0.25); }
            e.sendK = 0.55;
        }

        void lowCut (Ev& e, double hz) { e.hp.c = std::max (e.hp.c, sk::lpCoef (hz, sr)); }

        // 2.16.0 the far battle: one hit of yours, well beyond the regiments, anywhere across the enemy side
        void spawnFar()
        {
            const double u = rng.uni();
            const int want = u < 0.72 ? bSteel : (u < 0.84 ? bImpact : (u < 0.96 ? bHoof : bSiege));
            int bank = -1;
            for (int b : { want, (int) bSteel, (int) bImpact, (int) bHoof })
                if (bankHas (b)) { bank = b; break; }
            if (bank < 0) return;
            // it only takes a voice nobody in front needs
            makeRoom (tFar);
            Ev* e = nullptr; int free = 0;
            for (auto& x : ev) if (! x.on) { ++free; if (e == nullptr) e = &x; }
            if (e == nullptr || free < 24) return;
            const int slot = pickFrom (bank);
            *e = Ev {};
            e->on = true;
            e->type = tFar;
            const double r = std::max (170.0, farR * 1.15 + 40.0) + 170.0 * rng.uni();
            const double th = meanBear + rng.bip() * (1.3 + 1.3 * spread);
            double wx = r * std::sin (th), wy = r * std::cos (th);
            tidePoint (wx, wy);
            e->floorC = sk::lpCoef (4400.0 - 2600.0 * haze, sr);
            place (*e, wx, wy);
            const auto vy = rollVary (bank, sk::Vary::Strike, 3.5);
            startSlot (*e, slot, 0.85 + 0.25 * rng.uni(), bank == bSiege ? 2.5 : 0.2 + 0.6 * rng.uni(), &vy);
            e->gain *= farAmt * kFarGain * (0.35 + 0.65 * rng.uni()) * (bank == bSiege ? 1.0 : 1.2);
            lowCut (*e, bank == bSiege ? 70.0 : 420.0);   // far off, but it leaves the lows to the drums and the siege
            e->send = 1.0;
            if (bank == bSteel) snappy (*e, 0.018, 0.035);
        }

        // the swing before a blow: the air of one of your Flight sounds, taken from just before its loudest moment
        void spawnLead (const Pending& q)
        {
            if (! bankHas (bFlight)) return;
            makeRoom (tLead);
            Ev* e = freeEvent();
            if (e == nullptr) return;
            const int slot = pickFrom (bFlight);
            *e = Ev {};
            e->on = true;
            e->type = tLead;
            place (*e, q.x, q.y);
            startSlot (*e, slot, 1.25 + 0.3 * rng.uni(), 1.0);
            const int len = std::min (cap, (int) meta (slot, 0));
            const float* a = mAudio.data() + (size_t) slot * (size_t) cap;
            int top = 0;
            for (int i = 0; i < len; i += 64) if (std::abs (a[i]) > std::abs (a[top])) top = i;
            const double from = (double) slot * cap + std::max (0.0, top - 0.13 * sr * e->rate);
            e->pos = e->pos0 = std::max (e->pos, from);
            e->end = std::min (e->end, e->pos + 0.19 * sr * e->rate);
            e->fadeIn = std::max (1.0, 0.09 * sr * e->rate);
            e->fade = std::max (1.0, 0.05 * sr * e->rate);
            e->fIdx = (int) e->pos - 8;
            e->gain *= 0.2 + 0.1 * rng.uni();
            lowCut (*e, 500.0);
        }

        // the ground under the battle: your hooves and impacts slowed to half, only their lows, a steady tread
        void spawnRumble()
        {
            const int bank = bankHas (bHoof) && (rng.chance (0.65) || ! bankHas (bImpact)) ? bHoof : (bankHas (bImpact) ? bImpact : -1);
            if (bank < 0) return;
            makeRoom (tRumble);
            Ev* e = nullptr; int free = 0;
            for (auto& x : ev) if (! x.on) { ++free; if (e == nullptr) e = &x; }
            if (e == nullptr || free < 24) return;
            const int slot = pickFrom (bank);
            *e = Ev {};
            e->on = true;
            e->type = tRumble;
            const double r = 25.0 + 30.0 * rng.uni(), th = meanBear + rng.bip() * 1.6;
            e->darkC = 0.0;
            place (*e, lx + r * std::sin (th), ly + r * std::cos (th));
            startSlot (*e, slot, 0.45 + 0.15 * rng.uni(), 0.45);
            e->fadeIn = std::max (e->fadeIn, 0.012 * sr * e->rate);
            e->fade = std::max (e->fade, (e->end - e->pos) * 0.6);
            e->tl.c = sk::lpCoef (170.0, sr);
            e->gain *= farAmt * kRumbleGain * (0.5 + 0.5 * rng.uni()) * std::min (1.0, 0.3 + iNow);
            e->sendK = 0.2;
        }

        // on the castle wall: rubble from your Debris as it is, or a short knock of your Impacts, deadened by the stone
        void spawnPelt (Ev& e, int slot, const Pending& q, bool debris)
        {
            const auto vy = rollVary (debris ? bDebris : bImpact, sk::Vary::Strike, debris ? 2.0 : 5.0);
            startSlot (e, slot, q.rateMul, debris ? 0.6 + 0.8 * rng.uni() : 0.07 + 0.12 * rng.uni(), &vy);
            e.tl.c = sk::lpCoef (debris ? 5000.0 : 1600.0 + 1800.0 * rng.uni(), sr);
            e.gain *= q.gainMul * (0.35 + 0.65 * rng.uni());
            lowCut (e, 90.0);
        }
        // the gate in its frame: your Gate sample, or one of the knocks that stand in for it
        void spawnGate (Ev& e, int slot, const Pending& q)
        {
            const bool knock = q.kind == 2;
            startSlot (e, slot, q.rateMul, knock ? 0.16 : 3.0);
            if (knock) e.tl.c = sk::lpCoef (1800.0, sr);
            e.gain *= q.gainMul * (knock ? 0.5 : kDoorGain);
        }

        // a grain of your crowd: overlapping slices of your Crowd sounds from where the fighting is
        void spawnWash (double boost = 0.0)
        {
            const int slot = pickFrom (bCrowd);
            if (slot < 0) return;
            Ev* e = nullptr;
            for (auto& x : ev) if (! x.on) { e = &x; break; }
            if (e == nullptr) return;
            *e = Ev {};
            e->on = true;
            e->type = tWash;
            const double lvlW = std::max (crowdLvl, roarAmt * boost);
            const bool murmur = murmurLvl > lvlW;   // only the bed is playing: keep it dark and low
            const double r = farR * 0.9 + 20.0 + (murmur ? 25.0 : 80.0) * rng.uni();   // (2.9.0: the bed at a steadier distance)
            const double th = meanBear + rng.bip() * (0.4 + 1.0 * spread);
            double wx = r * std::sin (th), wy = r * std::cos (th);
            tidePoint (wx, wy);
            place (*e, wx, wy);
            const auto vy = rollVary (bCrowd, sk::Vary::Sustain, 1.5);
            startSlot (*e, slot, 0.9 + 0.2 * rng.uni(), 2.0 + 3.0 * rng.uni(), &vy);   // (2.9.0: 2 to 5 s; it was 1 to 2.6 s of a 3 s slot)
            const double len = e->end - e->pos;
            e->pos += len * 0.35 * rng.uni();   // start somewhere inside the sound
            e->pos0 = e->pos;                   // 2.8.2: and fade in from there (it started at full level)
            const double piece = (e->end - e->pos) / std::max (0.05, e->rate);   // samples it will sound for
            e->fadeIn = std::max (e->fadeIn, std::min (0.2 * piece, 0.25 * sr) * e->rate);   // crossfades between pieces
            washT = 0.15 + 0.25 * rng.uni();
            e->gain *= std::max (lvlW, murmurLvl) * (murmur ? 1.0 : 0.5 + 0.5 * surge) * kCrowdGain;
            if (murmur) { e->darkC = sk::lpCoef (1400.0, sr); e->lpB.c = std::max (e->lpB.c, e->darkC); }
            lowCut (*e, murmur ? 110.0 : 180.0);   // the lows belong to the drums and the siege
            e->fade = std::min ((e->end - e->pos) * 0.3, 0.4 * sr * e->rate);
            e->send = std::max (e->send, 0.4);
        }

        // an arrow: it leaves the ranks, climbs and falls on a real arc, and your flight sound bends
        // with its real speed toward or away from you; some fly past behind you
        bool spawnArrow (const Pending& q)
        {
            if (! bankHas (bFlight)) return true;
            makeRoom (tArrow);
            Ev* e = freeEvent();
            if (e == nullptr) return false;
            const int slot = pickFrom (bFlight);
            *e = Ev {};
            e->on = true;
            e->type = tArrow;
            e->x0 = q.x; e->y0 = q.y;
            double r1, th1;
            const bool castle = rng.chance (inside);
            if (castle)
            {
                if (rng.chance (kYard)) nearYou (3.0 + 11.0 * rng.uni(), rng.bip() * 3.1, e->x1, e->y1);   // over the wall
                else { wallPoint (e->x1, e->y1); e->atWall = true; }
            }
            else if (rng.chance (0.2))   // at you
            {
                if (rng.chance (0.3)) { r1 = 10.0 + 30.0 * rng.uni(); th1 = (rng.chance (0.5) ? 1.0 : -1.0) * (2.6 + 0.5 * rng.uni()); }
                else { r1 = 2.0 + std::max (3.0, std::min (dist[uArchers], 120.0) * 0.5) * rng.uni(); th1 = rng.bip() * 2.6; }
                nearYou (r1, th1, e->x1, e->y1);
            }
            else unitPoint (uWall, e->x1, e->y1);   // on the Shield Wall
            r1 = rangeTo (e->x1, e->y1);
            const double len = std::hypot (e->x1 - e->x0, e->y1 - e->y0);
            e->dur = sk::clampd (len / (55.0 + 35.0 * rng.uni()) + (r1 - rangeTo (e->x0, e->y0)) / 343.0, 0.45, 3.4);
            e->apex = len * 0.18 * (0.6 + 0.8 * rng.uni());
            e->t = 0.0;
            e->child = e->atWall || rng.chance (0.85);
            e->x = e->x0; e->y = e->y0;
            startPathSound (*e, slot, 0.75, 1.5, 0.55 + 0.45 * rng.uni(), 1.5);
            lowCut (*e, 150.0);
            updatePath (*e);
            return true;
        }

        // a siege shell: your flight sound slowed right down, arcing high over the field and falling
        bool spawnShell (const Pending& q)
        {
            if (! bankHas (bFlight))   // nothing to fly: you hear no shell, but it takes as long to come down
            {
                finishPath (q.x1, q.y1, tShell, false, q.vx > 0.5, shellTime (q.x, q.y, q.x1, q.y1), true);
                return true;
            }
            Ev* e = freeEvent();
            if (e == nullptr) return false;
            const int slot = pickFrom (bFlight);
            *e = Ev {};
            e->on = true;
            e->type = tShell;
            e->x0 = q.x; e->y0 = q.y; e->x1 = q.x1; e->y1 = q.y1;
            e->atWall = q.vx > 0.5;
            const double len = std::hypot (e->x1 - e->x0, e->y1 - e->y0);
            e->dur = shellTime (e->x0, e->y0, e->x1, e->y1);
            e->apex = 0.25 * len + 15.0;
            e->t = 0.0;
            e->x = e->x0; e->y = e->y0;
            startPathSound (*e, slot, 0.3, 0.7, 0.8, 1.0);
            updatePath (*e);
            return true;
        }

        double shellTime (double x0, double y0, double x1, double y1)
        {
            return sk::clampd (std::hypot (x1 - x0, y1 - y0) / (45.0 + 25.0 * rng.uni()) + 0.8 + (rangeTo (x1, y1) - rangeTo (x0, y0)) / 343.0, 1.4, 5.5);
        }

        // the flight sound is stretched toward the flight time (within limits), and starts late enough to end as it lands
        void startPathSound (Ev& e, int slot, double minRate, double maxRate, double gain, double spreadSt)
        {
            const double len = meta (slot, 0);
            const double fit = len / std::max (0.1, e.dur * sr);
            const auto vy = rollVary (bFlight, sk::Vary::Sweep, spreadSt);
            startSlot (e, slot, sk::clampd (fit, minRate, maxRate), 99.0, &vy);
            e.gain *= gain;
            e.wait = (int) std::max (0.0, (e.dur - (e.end - e.pos) / (e.rate * sr)) * sr);
        }

        void updatePath (Ev& e)
        {
            const double u = sk::clampd (e.t / e.dur, 0.0, 1.0);
            moveTo (e, e.x0 + (e.x1 - e.x0) * u, e.y0 + (e.y1 - e.y0) * u, e.apex * 4.0 * u * (1.0 - u));
            if (e.type == tShell && ! e.flashed && e.t >= e.dur - rangeTo (e.x1, e.y1) / 343.0) { e.flashed = true; addFlash (e.x1, e.y1); }
        }

        void finishPath (double x1, double y1, int type, bool child, bool atWall, double inS = 0.0, bool unseen = false)
        {
            if (atWall && type == tShell) rattleGate (0.8 + 0.2 * rng.uni(), inS + 0.02 + 0.06 * rng.uni());   // the gate shakes with it
            if (type == tArrow)
            {
                if (atWall) enqueue (tPelt, 0.0, x1, y1, 1.0 + 0.4 * rng.uni(), 0.7, 0.0, 0.0, false);
                else if (child) enqueue (tImpact, 0.0, x1, y1, 1.0, 0.5, 0.0, 0.0, false);   // (through the queue, so it waits for a voice)
                return;
            }
            if (auto* p = enqueue (tBlast, inS, x1, y1, 1.0, 1.0, 0.0, 0.0, false)) p->kind = unseen ? 3 : 0;   // the shell lands (3: and flashes, as none was seen coming)
            const int nd = 2 + rng.below (4);
            if (atWall)   // rubble off the wall
            {
                for (int k = 0; k < nd; ++k)
                    if (auto* p = enqueue (tPelt, inS + 0.15 + 1.4 * rng.uni(), x1 + rng.bip() * 6.0, y1 + rng.bip() * 6.0, 0.85 + 0.3 * rng.uni(), 0.8, 0.0, 0.0, false)) p->kind = 1;
                return;
            }
            for (int k = 0; k < nd; ++k)
                enqueue (tImpact, inS + 0.4 + 2.0 * rng.uni(), x1 + rng.bip() * 12.0, y1 + rng.bip() * 12.0, 1.0, 0.25, 0.0, 0.0, false);
        }

        inline double renderPath (Ev& e)
        {
            e.t += 1.0 / sr;
            if (e.t >= e.dur)
            {
                e.on = false;
                if (! e.releasing) finishPath (e.x1, e.y1, e.type, e.child, e.atWall);   // (a flight faded out to free its voice does not land)
                return 0.0;
            }
            if (e.wait > 0) { --e.wait; return 0.0; }
            return renderSlot (e);
        }

        // the read's kernel: 8 taps, a sinc to 0.45 of the rate in a Kaiser window (beta 6), at kPh + 1 fractional positions, each summing to 1
        static constexpr int kPh = 256;
        std::array<std::array<double, 8>, kPh + 1> sincTab {};
        void buildSinc()
        {
            auto bessel0 = [] (double x) { double s = 1.0, t = 1.0; for (int k = 1; k < 30; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; } return s; };
            const double beta = 6.0, fc = 0.45, den = bessel0 (beta);
            for (int p = 0; p <= kPh; ++p)
            {
                const double fr = (double) p / kPh; double sum = 0.0;
                for (int t = 0; t < 8; ++t)
                {
                    const double x = (t - 3) - fr, u = x / 4.0;   // the window spans -4 .. 4
                    const double w = std::abs (u) < 1.0 ? bessel0 (beta * std::sqrt (1.0 - u * u)) / den : 0.0;
                    const double sn = std::abs (x) < 1.0e-12 ? 2.0 * fc : std::sin (sk::twoPi * fc * x) / (sk::pi * x);
                    sincTab[(size_t) p][(size_t) t] = sn * w; sum += sn * w;
                }
                for (auto& c : sincTab[(size_t) p]) c /= sum;
            }
        }
        inline double readHq (Ev& e, int i0, double fr)
        {
            const double rt = std::max (1.0, e.rate);
            if (e.aaRate < 0.0 || std::abs (rt - e.aaRate) > 0.01 * e.aaRate)   // a 4th-order Butterworth at 0.45 of the rate (of your sound) over the speed
            {
                e.aaRate = rt;
                e.aa1.lowpass (48000.0, 21600.0 / rt, 0.5411961); e.aa2.lowpass (48000.0, 21600.0 / rt, 1.3065630);   // (normalised: 21.6 kHz of 48)
            }
            if (i0 + 4 - e.fIdx > 24) e.fIdx = i0 - 10;   // a jump in place (a start inside the sound): pick the filter up close by
            const float* a = mAudio.data();
            const int lo = e.slot * cap, hi = (e.slot + 1) * cap;
            while (e.fIdx < i0 + 4)
            {
                ++e.fIdx;
                const double v = e.fIdx >= lo && e.fIdx < hi ? (double) a[(size_t) e.fIdx] : 0.0;
                e.hb[e.fIdx & 7] = e.aa2.process (e.aa1.process (v));
            }
            const double ph = fr * kPh; const int p0 = std::min ((int) ph, kPh - 1); const double pf = ph - p0;
            const double* k0 = sincTab[(size_t) p0].data(); const double* k1 = sincTab[(size_t) p0 + 1].data();
            double y = 0.0;
            for (int t = 0; t < 8; ++t) y += e.hb[(i0 - 3 + t) & 7] * (k0[t] + pf * (k1[t] - k0[t]));   // taps at i0-3 .. i0+4
            return y;
        }

        inline double renderSlot (Ev& e)
        {
            double s = 0.0;
            if (e.pos < e.end)
            {
                const int i0 = (int) e.pos;
                const double fr = e.pos - i0;
                const double x = readHq (e, i0, fr);
                const double fi = std::min (1.0, (e.pos - e.pos0 + 1.0) / e.fadeIn);
                const double fo = std::min (1.0, (e.end - e.pos) / std::max (1.0, e.fade));
                e.dgS += (e.dg - e.dgS) * 0.01;
                if (e.snapK < 1.0 && e.pos > e.snapAt) e.snap *= e.snapK;
                s = x * e.gain * e.dgS * fi * fo * e.snap;
                double step = e.rate;
                if (e.wobSt > 0.0) { e.wobPh += e.wobInc; step *= 1.0 + 0.0578 * e.wobSt * sk::sin01 (e.wobPh); }   // a slow pitch wobble
                e.pos += step;
            }
            else if (e.type != tArrow && e.type != tShell)
            {
                e.on = false;
                return 0.0;
            }

            if (e.tl.c > 0.0) s = e.tl.process (s);
            if (e.hp.c > 0.0) s -= e.hp.process (s);
            const double y = e.lpB.process (e.lpA.process (s));
            if (haze <= 0.0 || e.floorC > 0.0) return throughWall (e, y);
            const double rc = std::max (e.refC, e.darkC);
            e.rA.c = e.rB.c = rc;
            const double ref = e.rB.process (e.rA.process (s));
            e.eRef += (ref * ref - e.eRef) * envK; e.eOut += (y * y - e.eOut) * envK;
            e.hzNow += (e.hzG - e.hzNow) * envK;
            return throughWall (e, y * e.hzNow);
        }
        static double throughWall (Ev& e, double s) { return e.wl.c > 0.0 ? e.wl2.process (e.wl.process (s)) : s; }   // (after Haze: it does not give this back)

        //======================================================================
        double sr = 48000.0;
        int cap = 72000;
        std::vector<float> mAudio, mMeta;
        sk::Fdn8 reverb;
        sk::Limiter limiter;
        sk::Drift surgeDrift;
        sk::Lp1 revHp, echoLp1, echoLp2;
        MemPrep mem;
        int prepTick = 0;
        sk::Ring echoRing;
        double echoAmt = 0.5;
        std::array<sk::Occluder, sk::MaxV> occ;
        std::array<sk::Occluder, 2> occE;
        std::array<sk::BinObj, MAXE> objs;
        sk::Spatial spatial;
        sk::Bus bus;

        sk::Rng rng, drumRng;
        unsigned int seedNow = 1;
        std::array<Ev, MAXE> ev {};
        Ev audition;   // 2.9.0: the sound you asked to hear (command)
        std::array<Pending, MAXQ> queue {};
        std::array<Flash, NFLASH> flashes {};
        std::array<float, kNumParams> last {};
        bool dirty = true;
        int ctl = 0;

        double intensity = 0.55, spread = 0.4, surgeAmt = 0.45;
        double width = 0.85, air = 0.6, varAmt = 0.6, pitchMul = 1.0;
        std::array<double, kBanks> seqPh {};   // fixed
        std::array<double, kUnits> lvl {}, dist {}, bear {}, pulse {};
        double meanBear = 0.0, meanDist = 60.0, farR = 60.0, cavBusy = 0.0, centX = 0.0, centY = 60.0;
        // you on your route, and the tide
        double journeyP = 0.0, reach = 150.0, walkS = 0.0, tide = 0.0, ebb = 0.35, tideNow = 0.0, walkPh = 0.0;
        double lx = 0.0, ly = 0.0, lh = 0.0, lsx = 0.0, lsy = 0.0, ptx = 0.0, pty = 0.0;   // you; the smoother's first stage; where you were headed
        bool lFirst = true, lSnap = false, wasWalking = false;
        // fades: what is playing (before new sounds), the whole output (before another layout)
        double evG = 1.0, outG = 1.0, fadeStep = 0.004;
        bool swapFade = false, modeWait = false, winding = false, lockedNow = false, lastPosValid = false;
        sk::OutMode modeNext = sk::OutMode::stereo;
        std::array<uint32_t, SLOTS> keyWas {};
        long long lastPos = 0, sinceT = 0;
        double ppqBase = 0.0;
        int route = 0;
        bool lMoved = false;
        sk::Drift ebbDrift;
        double revAmt = 0.25;
        std::array<int, kBanks> lastPick {};
        // the host
        static constexpr double kDrumGain = 1.3, kHornGain = 1.0, kCrowdGain = 0.8, kDrumAhead = 0.05;   // Drums on Tempo schedules its beats 50 ms ahead
        bool waves = true, drumSync = false;
        double waveLen = 75.0, roarAmt = 0.5, murmurAmt = 0.25, murmurLvl = 0.0, haze = 0.8, drums = 0.45, horns = 0.5, hostBpm = 120.0, crowdLvl = 0.0;
        double phaseU = kWaveStart, phaseFury = 1.0;
        int phaseNow = phMelee, prevPhase = phMelee, drumStep = 0;
        double washT = 0.0;
        double drumT = 0.0, drumPulse = 0.0, hornPulse = 0.0, hornTimer = 8.0, roarBoost = 0.0;
        static constexpr double kHazeBack = 0.6, kHazeMax = 4.0;   // Haze gives back 60 % of the dB it takes from each sound, 12 dB at most
        double envK = 0.0005;
        sk::Ring preRing, scatRing, stoneRing;
        sk::Lp1 stoneLp;
        double inside = 0.0, peltT = 0.0, doorT = 3.0;
        bool follow = true, hostClock = false;
        std::array<double, kScat> scatDly {}, scatL {}, scatR {};
        double rumbleT = 0.0;
        double farAmt = 0.4, farT = 0.0, duckUp = 0.005, duckDown = 0.0001, bedK = 0.00004, fgEnv = 0.0, bedEnv = 0.0, duckG = 1.0;
        long long clockS = 0;
        std::array<long long, kBanks> lastHit {};
        std::array<double, SLOTS> slotHz {};
        double ceilLin = 0.891, levelLin = 1.0, levelTgt = 1.0, levelK = 0.002, dryAmt = 0.0, surge = 0.5, iNow = 0.5;
        bool captureOk = true, hostPlaying = false;
        double ppqNow = 0.0, nextBeat = -1.0;   // Drums on Tempo: the host's position, and the next 8th note to schedule
        double decayTgt = 2.2, decayNow = 2.2, dampTgt = 6000.0, dampNow = 6000.0, dryNow = 0.0;   // glided to (a jump in the reverb's feedback or in the dry level steps the sound)
        bool revPrimed = false; int revTick = 0;
        sk::Forge forge;
        bool fromInput = true;
    };
}
