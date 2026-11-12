#pragma once

// Conjure as a Summoner Kit engine: the kit's Dsp contract around conjure::Engine.
// MIDI arrives through midiEvent (see SkInstrument.h), and so does the Trigger parameter and the on-screen
// keyboard (event()).
//
// Every hit's patch is built when the hit starts (the engine asks through HitHook):
//   the sound (the live parameters, a kit key's sound or a chain step's)
//   -> switch overrides -> RTPC routes -> mods -> macros -> Era.
// Held sounds (Gate, Loop) are rebuilt the same way every 64 samples while Live Control is on, and the
// master (tone, room, width...) follows the controls between hits.
//
// Kit mode plays 16 keys from Kit Low Key, each its own sound: a factory preset by default, or a
// snapshot of the sound you had when you assigned it. Chain: up to 5 more sounds that follow the main one
// after a delay (one chain in Chromatic mode, one per key in Kit mode). Kit keys, chains, routes, mods,
// switches and the Rack are saved with the session (text); your Feed sample is saved as kit memory.
//
// event(type, a, b, c):  1 assign factory preset b to kit key a
//                        2 note on (note a, velocity b)    3 note off (note a)
//                        4 chain step a = factory preset b   5 chain step a: field b (0 delay ms, 1 semis, 2 gain dB, 3 chance) = c
//                        6 chain length = a   7 chain step a = a snapshot of the current sound
//                        8 RTPC route a: field b (0 lane, 1 target parameter, 2 lo, 3 hi, 4 curve) = c   9 route count = a
//                        10 rack slot a = entry b (-1 empty)   11 rack slot a: parameter b = c   12 rack slot a: that plugin's preset b
//                        13 assign the current sound to kit key a
//                        14 kit key (a / 8), step (a % 8): field b (0 delay ms, 1 semis, 2 gain dB, 3 chance, 4 the key that follows) = c
//                        15 kit key a: chain length = b
//                        16 mod a: field b (0 source, 1 target parameter, 2 amount -1..1, 3 curve) = c   17 mod count = a
//                        20 switch override (a = switch * 32 + state * 8 + index): parameter b (-1 none) = c
//                        21 switch a: fill its states from template b (SwitchSet; 0 clears it)
//                        23 stop everything (all notes off)
// command(100 + k): assign the current sound to kit key k.
//
// Offline tests: tests/t_conjure.cpp (engine), tests/t_params.cpp (this wrapper), tests/t_tools.cpp, tests/t_v2.cpp.

#include "ConjureParams.h"
#include "ConjureRtpc.h"
#include "ConjureMod.h"
#include "ConjureRack.h"
#include "SkSpatial.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>

namespace conjure
{
    constexpr int kKitKeys = kKitSlots;
    constexpr double kFeedSeconds = 6.0;

    // an atomic flag that copies as false (the engine is copied to restart it, see Lock Randomness)
    struct Flag
    {
        std::atomic<bool> v { false };
        Flag() = default;
        Flag (const Flag&) {}
        Flag& operator= (const Flag&) { v.store (false); return *this; }
    };
    constexpr int kWaveBins = 128;

    struct KitMap
    {
        int idx[kKitKeys];                    // factory preset (index into presets()), when not a snapshot
        bool snap[kKitKeys];
        float v[kKitKeys][kNumParams];        // a snapshot's parameter values
        KitMap()
        {
            for (int k = 0; k < kKitKeys; ++k)
            {
                idx[k] = k < evCount ? eventPreset (k) : eventPreset (k - evCount, 1);
                snap[k] = false;
                for (int i = 0; i < kNumParams; ++i) v[k][i] = 0.0f;
            }
        }
    };

    struct ChainDef
    {
        int n = 0;
        int idx[kChainMax] = { eventPreset (evHit, 2), eventPreset (evPickup), eventPreset (evCast), eventPreset (evCreature), eventPreset (evUI) };
        bool snap[kChainMax] = {};
        ChainStep step[kChainMax];
        float v[kChainMax][kNumParams] = {};
        ChainDef() { for (int i = 0; i < kChainMax; ++i) { step[i].slot = kChainSlot + i; step[i].delayMs = 120.0f * (i + 1); } }
    };

    // Kit mode: a chain per key. A step's slot is the kit key (0..15) that follows.
    struct KitChains
    {
        int n[kKitKeys] = {};
        ChainStep step[kKitKeys][kChainMax];
        KitChains()
        {
            for (int k = 0; k < kKitKeys; ++k)
                for (int i = 0; i < kChainMax; ++i) { step[k][i].slot = (k + 1 + i) % kKitKeys; step[k][i].delayMs = 120.0f * (i + 1); }
        }
    };

    // Everything you set up beside the parameters. Kept when the engine restarts (Lock Randomness).
    struct UserState
    {
        KitMap kit;
        ChainDef chain;
        RtpcDef rtpc;
        ModDef mods;
        SwitchDef sw;
        KitChains kc;
    };

    class Dsp : private HitHook
    {
    public:
        struct View
        {
            float level = 0;
            float wave[kWaveBins] = {};       // peak envelope of the last hit, 30 ms per bin
            int voices = 0, take = 1, hits = 0;
            unsigned int seed = 0;
            // what the other pages show
            int chainN = 0, chainPreset[kChainMax] = {}, routeN = 0;
            bool chainSnap[kChainMax] = {};
            ChainStep chainStep[kChainMax];
            Route route[kRoutes];
            rack::State rack;
            unsigned rackOwned = 0;
            int kitPreset[kKitSlots] = {};
            bool kitSnap[kKitSlots] = {};
            // v2
            ModDef mods;
            SwitchDef sw;
            KitChains kc;
            float src[mSourceCount] = {};     // the mod sources right now (per-hit ones: the last hit's)
            float feedSeconds = 0;
            bool loopOn = false, surround = false;
        };

        Dsp() = default;

        // Lock Randomness restarts the engine from a clean copy on every play: the sound engine and everything
        // that runs restart, what you set up (kit keys, chains, routes, mods, switches, Rack, your sample) stays.
        Dsp& operator= (const Dsp& o)
        {
            if (this == &o) return *this;
            eng = o.eng;                       // same sizes: nothing allocates
            rackFx.reset();
            resetRuntime();
            syncFeed();
            have = false; dirty = true;
            return *this;
        }

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            eng.prepare (sr);
            binLen = std::max (1, (int) (0.03 * sr));
            presetVec.clear();
            const auto& pl = presets();
            const sk::ParamInfo* P = params();
            for (const auto& pr : pl)
            {
                std::vector<float> v ((size_t) kNumParams);
                for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = P[i].def;
                for (const auto& kv : pr.values) v[(size_t) kv.first] = kv.second;
                presetVec.push_back (std::move (v));
            }
            have = false; dirty = true;
            rackFx.prepare (sr, rack::ownedMask().load());
            feedCap = (int) (kFeedSeconds * sr);
            mem.assign ((size_t) feedCap, 0.0f);
            meta.assign (3, 0.0f);
            rearLen = rackFx.maxLatency() + 2;
            rearBuf.assign ((size_t) rearLen * 2, 0.0);
            lfeLp[0].c = lfeLp[1].c = sk::lpCoef (110.0, sr);
            envFast = sk::timeCoef (0.020, sr); envSlow = sk::timeCoef (0.060, sr); envIn = sk::timeCoef (0.200, sr);
            syncFeed();
            reset();
        }

        void reset()
        {
            eng.reset(); rackFx.reset();
            resetRuntime();
            have = false; dirty = true;
        }
        void regenerate (unsigned int seed) { eng.regenerate (seed); lfoRng.seed (seed ? seed : 1u); }
        void setOutput (sk::OutMode mode, double lfe)
        {
            surroundCh = mode == sk::OutMode::surround71 ? 8 : (mode == sk::OutMode::surround51 ? 6 : 2);
            lfeAmt = lfe;
        }
        void setTransport (double bpmIn, double ppqIn, bool playingIn)
        {
            bpm = bpmIn > 1.0 ? bpmIn : 120.0; ppq = ppqIn;
            if (playing && ! playingIn) { eng.stopLoops(); }     // the host stopped: a Loop sound would otherwise drone on (its note-off is ignored)
            playing = playingIn;
        }
        int getLatencySamples() const { return eng.latency() + rackFx.latency(); }
        int maxLatencySamples() const { return eng.latency() + rackFx.maxLatency(); }
        void command (int c) { if (c >= 100 && c < 100 + kKitKeys) assignCurrent (c - 100); }

        // kit memory: one slot, your Feed sample (mono, at the engine's rate)
        int memSlots() const { return 1; }
        int memSlotCap() const { return feedCap; }
        std::vector<float>& memAudio() { return mem; }
        std::vector<float>& memMeta() { return meta; }
        void memorySwapped() { syncFeed(); }
        void setCaptureAllowed (bool) {}
        // offline (renders, tests): the Feed sample, already at the engine's rate
        void setFeedAudio (const float* data, int n)
        {
            n = std::max (0, std::min (feedCap, n));
            if ((int) mem.size() < feedCap || meta.size() < 3) return;
            float pk = 0.0f;
            for (int i = 0; i < n; ++i) { mem[(size_t) i] = data[i]; pk = std::max (pk, std::abs (data[i])); }
            meta[0] = (float) n; meta[1] = pk; meta[2] = n > 0 ? 1.0f : 0.0f;
            syncFeed();
        }

        void event (int type, float a, float b, float c)
        {
            const int ia = (int) a, ib = (int) b;
            auto cl = [] (float x, float lo, float hi) { return std::max (lo, std::min (hi, x)); };
            auto stepField = [&] (ChainStep& s, int field, float x)
            {
                if (field == 0) s.delayMs = cl (x, 1.0f, 4000.0f);
                else if (field == 1) s.semis = cl (x, -36.0f, 36.0f);
                else if (field == 2) s.gainDb = cl (x, -36.0f, 12.0f);
                else if (field == 3) s.chance = cl (x, 0.0f, 1.0f);
            };
            switch (type)
            {
                case 1: assignFactory (ia, ib); break;
                case 2: noteOn (std::max (0, std::min (127, ia)), std::max (1, std::min (127, ib))); break;
                case 3: noteOff (std::max (0, std::min (127, ia))); break;
                case 41: if (ia >= 0 && ia < kLayers) { eng.soloLayer = ia; noteOn (std::max (0, std::min (127, ib)), 100); eng.soloLayer = -1; } break;   // audition one layer alone (a = layer, b = note); end it with a note off
                case 4: if (ia >= 0 && ia < kChainMax) { us.chain.snap[ia] = false; us.chain.idx[ia] = clampPreset (ib); dirty = true; } break;
                case 5: if (ia >= 0 && ia < kChainMax) { stepField (us.chain.step[ia], ib, c); dirty = true; } break;
                case 6: us.chain.n = std::max (0, std::min (kChainMax, ia)); dirty = true; break;
                case 7: if (ia >= 0 && ia < kChainMax && have) { us.chain.snap[ia] = true; std::memcpy (us.chain.v[ia], last, sizeof (float) * kNumParams); dirty = true; } break;
                case 8:
                    if (ia >= 0 && ia < kRoutes)
                    {
                        auto& r = us.rtpc.r[ia];
                        if (ib == 0) r.lane = std::max (0, std::min (kLanes - 1, (int) c));
                        else if (ib == 1) r.target = isRouteTarget ((int) c) ? (int) c : -1;
                        else if (ib == 2) r.lo = cl (c, 0.0f, 1.0f);
                        else if (ib == 3) r.hi = cl (c, 0.0f, 1.0f);
                        else if (ib == 4) r.curve = std::max (0, std::min (cCurveCount - 1, (int) c));
                        dirty = true;
                    }
                    break;
                case 9: us.rtpc.n = std::max (0, std::min (kRoutes, ia)); dirty = true; break;
                case 10: rackFx.setSlot (ia, ib); break;
                case 11: rackFx.setValue (ia, ib, c); break;
                case 12: rackFx.applyPreset (ia, ib); break;
                case 13: assignCurrent (ia); break;
                case 14:
                {
                    const int key = ia / 8, st = ia % 8;
                    if (ia >= 0 && key < kKitKeys && st < kChainMax)
                    {
                        auto& s = us.kc.step[key][st];
                        if (ib == 4) s.slot = std::max (0, std::min (kKitKeys - 1, (int) c));
                        else stepField (s, ib, c);
                        dirty = true;
                    }
                    break;
                }
                case 15: if (ia >= 0 && ia < kKitKeys) { us.kc.n[ia] = std::max (0, std::min (kChainMax, ib)); dirty = true; } break;
                case 16:
                    if (ia >= 0 && ia < kMods)
                    {
                        auto& m = us.mods.m[ia];
                        if (ib == 0) m.source = std::max (0, std::min (mSourceCount - 1, (int) c));
                        else if (ib == 1) m.target = isRouteTarget ((int) c) ? (int) c : -1;
                        else if (ib == 2) m.amount = cl (c, -1.0f, 1.0f);
                        else if (ib == 3) m.curve = std::max (0, std::min (cCurveCount - 1, (int) c));
                        dirty = true;
                    }
                    break;
                case 17: us.mods.n = std::max (0, std::min (kMods, ia)); dirty = true; break;
                case 20:
                {
                    const int s = ia / 32, st = (ia / 8) % 4, i = ia % 8;
                    if (ia >= 0 && s < kSwitches)
                    {
                        auto& o = us.sw.o[s][st][i];
                        if (isSwitchTarget (ib)) { o.param = ib; o.value = cl (c, params()[ib].lo, params()[ib].hi); }
                        else o = Override();
                        dirty = true;
                    }
                    break;
                }
                case 21:
                    if (ia >= 0 && ia < kSwitches && have)
                    {
                        const int set = std::max (0, std::min (swSetCount - 1, ib));
                        us.sw.set[ia] = set;
                        switchTemplate (set, last, us.sw.o[ia]);
                        dirty = true;
                    }
                    break;
                case 23: allOff(); break;
                case 24: stopAll(); break;      // the editor's STOP: everything fades out, loops included
                case 25: stopAll(); eng.panic(); break;   // PANIC: at once, reverb cleared
                default: break;
            }
        }

        void setParams (const float* v)
        {
            takeInStaged();
            const bool trig = v[pTrigger] > 0.5f;
            const bool kit = v[pMode] > 0.5f;
            const bool changed = dirty || ! have || std::memcmp (last, v, sizeof (float) * kNumParams) != 0;
            if (changed)
            {
                std::memcpy (last, v, sizeof (float) * kNumParams);
                have = true;
                eng.setKitMode (kit, sk::inst::KeyMap { (int) std::lround (v[pKitLow]), kKitKeys }, (int) std::lround (v[pRoot]));
                eng.setTakes ((int) std::lround (v[pTakeMode]), (int) std::lround (v[pTakes]), (int) std::lround (v[pTake]));
                if (dirty) pushChains();
                dirty = false;
                liveDirty = masterDirty = true;
            }
            // the Trigger parameter: a rising edge plays, a falling edge lets go (Gate) or stops (Loop)
            if (trig && ! trigOn)
            {
                trigNote = kit ? (int) std::lround (v[pKitLow]) : (int) std::lround (v[pRoot]);
                noteOn (trigNote, (int) std::lround (v[pTrigVel]));
            }
            else if (! trig && trigOn && trigNote >= 0)
            {
                noteOff (trigNote);
                eng.stopLoop (trigNote);
                trigNote = -1;
            }
            trigOn = trig;
        }

        void midiEvent (int type, int /*channel*/, int d1, int d2)
        {
            if (type == sk::inst::noteOn) noteOn (d1, d2);
            else if (type == sk::inst::noteOff) noteOff (d1);
            else if (type == sk::inst::allOff) allOff();
        }

        // One hit with a seed of your choice, chain included (offline renders and tests).
        void play (int note, double vel01, uint32_t seed)
        {
            int slot = 0;
            if (eng.kitMode()) { slot = (note - (int) std::lround (last[pKitLow])); if (slot < 0 || slot >= kKitKeys) return; }
            eng.play (slot, note, vel01, seed, hook());
        }
        // The patch a hit on this slot would play right now (velocity 100, the root key).
        Patch patchNow (int slot = 0)
        {
            Patch p;
            if (! have) return p;
            build (slot, makeCtx ((int) std::lround (last[pRoot]), 100.0 / 127.0, eng.lastSeed(), lastCtx.s[mTake], lastCtx.s[mCombo]), p);
            return p;
        }

        void process (double inL, double inR, double* out)
        {
            // --- the input: a mod source, and the audio trigger
            const double in = std::max (std::abs (inL), std::abs (inR));
            inEnv = in > inEnv ? in : envIn * inEnv + (1.0 - envIn) * in;
            if (have)
            {
                fastE = in > fastE ? in : envFast * fastE;
                slowE = envSlow * slowE + (1.0 - envSlow) * fastE;      // a steady input catches up within the hold-off: one hit, not a stream
                if (holdOff > 0) --holdOff;
                if (last[pAudioTrig] > 0.5f)
                {
                    const double thr = sk::dbToLin (last[pTrigThresh]);
                    if (trigWait > 0)
                    {
                        trigPeak = std::max (trigPeak, in);
                        if (--trigWait == 0)
                        {
                            const double over = 20.0 * std::log10 (std::max (1.0e-6, trigPeak) / thr);
                            const double vel = std::max (0.25, std::min (1.0, 0.35 + over / 30.0));
                            eng.hit (eng.kitMode() ? (int) std::lround (last[pKitLow]) : (int) std::lround (last[pRoot]), vel, hook());
                        }
                    }
                    else if (holdOff == 0 && in > thr && fastE > 2.0 * slowE + 1.0e-5)
                    {
                        trigWait = std::max (1, (int) (0.003 * sr)); trigPeak = in;
                        holdOff = (int) (0.07 * sr);
                    }
                }

                // --- LFOs
                for (int k = 0; k < 2; ++k)
                {
                    lfoPh[k] += (double) last[k == 0 ? pLfo1Rate : pLfo2Rate] / sr;
                    if (lfoPh[k] >= 1.0) { lfoPh[k] -= std::floor (lfoPh[k]); lfoHold[k] = lfoRng.bip(); }
                }
                if (sinceHit < 1.0e9) sinceHit += 1.0;

                // --- auto-repeat while a key (or Trigger) is held
                const int rep = (int) std::lround (last[pRepeat]);
                if (rep != 0 && (heldBits[0] | heldBits[1]) != 0 && repNote >= 0)
                {
                    if (--repLeft <= 0.0)
                    {
                        if (! eng.loopHeld()) eng.hit (repNote, repVel / 127.0, hook());
                        repLeft += repPeriod() * (1.0 + 0.5 * (double) last[pRepJitter] * 0.01 * lfoRng.bip());
                        if (repLeft < 1.0) repLeft = 1.0;
                    }
                }

                // --- held sounds and the master follow the controls
                if (--ctl <= 0) { ctl = 64; controlTick(); }
            }

            const bool sur = surroundCh > 2;
            double l, r, rear[2] = { 0.0, 0.0 };
            eng.processPre (l, r, hook(), sur ? rear : nullptr);
            rackFx.process (l, r);
            eng.processPost (l, r);
            for (int c = 0; c < sk::MaxOut; ++c) out[c] = 0.0;
            out[0] = l; out[1] = r;
            float a = (float) std::max (std::abs (l), std::abs (r));
            if (sur)
            {
                // L R C LFE Ls Rs Lsr Rsr. The rear pair waits for the Rack (the front goes through it), then
                // goes to the surrounds; in 7.1 it is shared between the sides and the rears.
                eng.processPostRear (rear[0], rear[1]);
                const int d = std::min (rearLen - 1, rackFx.latency());
                rearBuf[(size_t) rearPos * 2] = rear[0]; rearBuf[(size_t) rearPos * 2 + 1] = rear[1];
                const int rd = (rearPos - d + rearLen) % rearLen;
                const double rl = rearBuf[(size_t) rd * 2], rr = rearBuf[(size_t) rd * 2 + 1];
                if (++rearPos >= rearLen) rearPos = 0;
                if (surroundCh >= 8) { out[4] = out[6] = rl * 0.70710678; out[5] = out[7] = rr * 0.70710678; }
                else { out[4] = rl; out[5] = rr; }
                out[3] = lfeLp[1].process (lfeLp[0].process (0.5 * (l + r + rl + rr))) * lfeAmt;
                a = std::max (a, (float) std::max (std::abs (rl), std::abs (rr)));
            }

            if (eng.hits() != lastHits)
            {
                lastHits = eng.hits();
                std::fill (std::begin (wave), std::end (wave), 0.0f);
                binPos = 0; binFill = 0;
            }
            lvl = std::max (a, lvl * 0.9995f);
            if (binPos < kWaveBins)
            {
                wave[binPos] = std::max (wave[binPos], a);
                if (++binFill >= binLen) { binFill = 0; ++binPos; }
            }
        }

        void fillView (View& vw) const
        {
            vw.level = lvl;
            std::memcpy (vw.wave, wave, sizeof (wave));
            const auto& chain = us.chain;
            vw.chainN = chain.n; vw.routeN = us.rtpc.n;
            for (int i = 0; i < kChainMax; ++i) { vw.chainPreset[i] = chain.idx[i]; vw.chainSnap[i] = chain.snap[i]; vw.chainStep[i] = chain.step[i]; }
            for (int i = 0; i < kRoutes; ++i) vw.route[i] = us.rtpc.r[i];
            for (int i = 0; i < kKitSlots; ++i) { vw.kitPreset[i] = us.kit.idx[i]; vw.kitSnap[i] = us.kit.snap[i]; }
            vw.rack = rackFx.current(); vw.rackOwned = rackFx.owned();
            vw.voices = eng.activeVoices(); vw.take = eng.lastTake(); vw.hits = eng.hits(); vw.seed = eng.lastSeed();
            vw.mods = us.mods; vw.sw = us.sw; vw.kc = us.kc;
            const ModCtx c = withRunning (lastCtx);
            for (int i = 0; i < mSourceCount; ++i) vw.src[i] = c.s[i];
            vw.feedSeconds = (float) (feedLen / sr);
            vw.loopOn = eng.loopHeld(); vw.surround = surroundCh > 2;
        }

        //======================================================================
        // What you set up is saved with the session (text).
        std::string saveExtra() const
        {
            return stagedReadyFlag.v.load (std::memory_order_acquire) ? encode (staged, stagedRack) : encode (us, rackFx.current());
        }
        bool loadExtra (const std::string& t)
        {
            if (stagedReadyFlag.v.load (std::memory_order_acquire)) return false;
            staged = UserState(); stagedRack = rack::State();
            if (! decode (t, staged, stagedRack)) return false;
            stagedReadyFlag.v.store (true, std::memory_order_release);
            return true;
        }

        const KitMap& kitMap() const { return us.kit; }
        const ChainDef& chainDef() const { return us.chain; }
        const RtpcDef& rtpcDef() const { return us.rtpc; }
        const ModDef& modDef() const { return us.mods; }
        const SwitchDef& switchDef() const { return us.sw; }
        const KitChains& kitChains() const { return us.kc; }
        const rack::State& fillViewRack() const { return rackFx.current(); }
        const Engine& engine() const { return eng; }
        Engine& engine() { return eng; }
        int feedLength() const { return feedLen; }

    private:
        HitHook* hook() { return this; }
        int clampPreset (int i) const { return std::max (0, std::min ((int) presetVec.size() - 1, i)); }
        const float* soundOf (int k) const
        {
            if (us.kit.snap[k]) return us.kit.v[k];
            return presetVec[(size_t) clampPreset (us.kit.idx[k])].data();
        }
        const float* chainSoundOf (int i) const
        {
            if (us.chain.snap[i]) return us.chain.v[i];
            return presetVec[(size_t) clampPreset (us.chain.idx[i])].data();
        }

        void resetRuntime()
        {
            binPos = 0; binFill = 0; lastHits = 0;
            std::fill (std::begin (wave), std::end (wave), 0.0f);
            lvl = 0; trigOn = false; trigNote = -1;
            heldBits[0] = heldBits[1] = 0; repNote = -1; repVel = 100; repLeft = 0.0;
            lfoPh[0] = lfoPh[1] = 0.0; lfoHold[0] = lfoHold[1] = 0.0;
            inEnv = fastE = slowE = 0.0; holdOff = 0; trigWait = 0; trigPeak = 0.0;
            combo = 0; sinceHit = 1.0e9; ctl = 0; lastCtx = ModCtx(); lastNote = 60; lastVel = 0.8; lastSeed = 0;
            liveDirty = masterDirty = true;
            std::fill (rearBuf.begin(), rearBuf.end(), 0.0); rearPos = 0;
            lfeLp[0].s = lfeLp[1].s = 0.0;
        }

        void syncFeed()
        {
            int n = 0;
            if (meta.size() >= 3 && (int) mem.size() >= feedCap && feedCap > 0) n = std::max (0, std::min (feedCap, (int) meta[0]));
            feedLen = n;
            eng.setFeed (mem.data(), n);
        }

        //----------------------------------------------------------------------
        void noteOn (int note, int vel)
        {
            note &= 127;
            eng.midiEvent (sk::inst::noteOn, 1, note, vel, hook());
            heldBits[note >> 6] |= 1ull << (note & 63);
            repNote = note; repVel = vel; repLeft = repPeriod();
        }
        void noteOff (int note)
        {
            note &= 127;
            eng.midiEvent (sk::inst::noteOff, 1, note, 0, hook());
            heldBits[note >> 6] &= ~(1ull << (note & 63));
            if (note == repNote)
            {
                repNote = -1;
                for (int n = 127; n >= 0; --n) if (heldBits[n >> 6] & (1ull << (n & 63))) { repNote = n; break; }
            }
        }
        void stopAll()
        {
            eng.stopAll();
            heldBits[0] = heldBits[1] = 0; repNote = -1;
        }
        void allOff()
        {
            eng.midiEvent (sk::inst::allOff, 1, 0, 0, hook());
            heldBits[0] = heldBits[1] = 0; repNote = -1;
        }
        // samples between repeats
        double repPeriod() const
        {
            const double sec = (int) std::lround (last[pRepeat]) == 2 ? 60.0 / bpm * repDivBeats ((int) std::lround (last[pRepDiv]))
                                                                      : 1.0 / std::max (0.2, (double) last[pRepRate]);
            return std::max (0.01, sec) * sr;
        }

        //----------------------------------------------------------------------
        double lfoValue (int k) const
        {
            const double p = lfoPh[k];
            switch ((int) std::lround (last[k == 0 ? pLfo1Shape : pLfo2Shape]))
            {
                case 1:  return 1.0 - 4.0 * std::abs (p - 0.5);
                case 2:  return 2.0 * p - 1.0;
                case 3:  return p < 0.5 ? 1.0 : -1.0;
                case 4:  return lfoHold[k];
                default: return std::sin (sk::twoPi * p);
            }
        }
        // the sources that keep moving, as they are now
        ModCtx withRunning (ModCtx c) const
        {
            c.s[mBeat] = playing ? (float) (ppq - std::floor (ppq)) : 0.0f;
            c.s[mLfo1] = (float) lfoValue (0); c.s[mLfo2] = (float) lfoValue (1);
            c.s[mInput] = (float) std::min (1.0, std::sqrt (inEnv));
            return c;
        }
        ModCtx makeCtx (int note, double vel, uint32_t seed, float take01, float combo01) const
        {
            ModCtx c;
            c.s[mVelocity] = (float) vel;
            c.s[mNote] = (float) std::max (0.0, std::min (1.0, (note - 36) / 60.0));
            uint32_t h = seed * 2246822519u ^ 0x9E3779B9u; h ^= h >> 15; h *= 2654435761u; h ^= h >> 13;
            c.s[mRandom] = (float) ((h >> 8) * (2.0 / 16777216.0) - 1.0);
            c.s[mTake] = take01; c.s[mCombo] = combo01;
            return withRunning (c);
        }

        // HitHook: the engine is about to start a voice on `slot`
        void prepareHit (int slot, int note, double vel01, uint32_t seed, bool follow) override
        {
            if (! have) return;
            if (! follow)
            {
                combo = sinceHit < 1.5 * sr ? std::min (8, combo + 1) : 0;
                sinceHit = 0.0;
            }
            const float take01 = eng.takeCount() > 1 ? (float) (eng.lastTake() - 1) / (float) (eng.takeCount() - 1) : 0.0f;
            const ModCtx c = makeCtx (note, vel01, seed, take01, (float) combo / 8.0f);
            if (! follow) { lastCtx = c; lastNote = note; lastVel = vel01; lastSeed = seed; }
            eng.setHitTag (c.s[mTake], c.s[mCombo]);
            Patch p;
            build (slot, c, p);
            eng.setPatch (slot, p);
        }

        // The patch a slot plays: its sound -> switches -> routes -> mods -> macros -> Era.
        // Slot 0 (Chromatic) is the live parameters; kit keys and chain steps are stored sounds that take the
        // lanes, switch positions, macros, Era, variation, gain and ceiling from the live parameters.
        void build (int slot, const ModCtx& c, Patch& out) const
        {
            const bool kitOn = eng.kitMode();
            const float* snd = last;
            if (kitOn) snd = soundOf (std::max (0, std::min (kKitKeys - 1, slot)));
            else if (slot >= kChainSlot && slot < kChainSlot + kChainMax) snd = chainSoundOf (slot - kChainSlot);

            float t[kNumParams], g[kNumParams];
            std::memcpy (t, last, sizeof t);
            applySwitches (us.sw, t);
            applyRtpc (us.rtpc, t, g);
            applyMods (us.mods, c, g);
            Patch p = patchFromParams (g);
            if (snd != last)
            {
                float b[kNumParams];
                std::memcpy (t, snd, sizeof t);
                for (int i = pLane1; i <= pLane8; ++i) t[i] = last[i];
                t[pSwitchA] = last[pSwitchA]; t[pSwitchB] = last[pSwitchB];
                applySwitches (us.sw, t);
                applyRtpc (us.rtpc, t, b);
                applyMods (us.mods, c, b);
                const Patch cur = p;
                p = patchFromParams (b);
                p.vPitch = cur.vPitch; p.vTime = cur.vTime; p.vTone = cur.vTone; p.vLevel = cur.vLevel; p.vSwap = cur.vSwap;
                p.ceilingDb = cur.ceilingDb; p.gainDb += cur.gainDb;
            }
            out = effectivePatch (p, macrosFromParams (g), (int) std::lround (g[pEra]));
        }

        // every 64 samples
        void controlTick()
        {
            const bool live = last[pLive] > 0.5f;
            const bool running = live && hasRunningMods (us.mods);
            bool anyLive = false;
            if (live && (liveDirty || running))
            {
                Patch p;
                for (int i = 0; i < kVoices; ++i)
                {
                    const VoiceInfo vi = eng.voiceInfo (i);
                    if (! vi.live) continue;
                    anyLive = true;
                    build (vi.slot, makeCtx (vi.note, vi.vel, vi.seed, vi.tagA, vi.tagB), p);
                    eng.liveUpdate (i, p);
                }
            }
            if (masterDirty || (running && anyLive))
            {
                Patch p;
                build (eng.masterSlot(), (running && anyLive) ? withRunning (lastCtx) : lastCtx, p);
                eng.setMaster (p);
            }
            liveDirty = masterDirty = false;
        }

        void pushChains()
        {
            ChainStep st[kChainMax];
            for (int i = 0; i < us.chain.n; ++i) { st[i] = us.chain.step[i]; st[i].slot = kChainSlot + i; }
            eng.setChain (st, us.chain.n);
            for (int k = 0; k < kKitKeys; ++k) eng.setKitChain (k, us.kc.step[k], us.kc.n[k]);
        }

        void assignCurrent (int k)
        {
            if (! have || k < 0 || k >= kKitKeys) return;
            us.kit.snap[k] = true;
            std::memcpy (us.kit.v[k], last, sizeof (float) * kNumParams);
            dirty = true;
        }
        void assignFactory (int k, int preset)
        {
            if (k < 0 || k >= kKitKeys) return;
            us.kit.snap[k] = false; us.kit.idx[k] = clampPreset (preset);
            dirty = true;
        }
        void takeInStaged()
        {
            if (stagedReadyFlag.v.load (std::memory_order_acquire))
            {
                us = staged; rackFx.setState (stagedRack);
                stagedReadyFlag.v.store (false, std::memory_order_release);
                dirty = true;
            }
        }

        //----------------------------------------------------------------------
        static void putVec (std::ostringstream& o, const float* v)
        {
            char b[32];
            for (int i = 0; i < kNumParams; ++i) { std::snprintf (b, sizeof b, " %.9g", (double) v[i]); o << b; }
        }
        static bool getVec (std::istringstream& in, float* v)
        {
            for (int i = 0; i < kNumParams; ++i) { double d = 0; if (! (in >> d)) return false; v[i] = (float) d; }
            return true;
        }
        static void putStep (std::ostringstream& o, const ChainStep& s)
        {
            char b[96];
            std::snprintf (b, sizeof b, "%.9g %.9g %.9g %.9g", (double) s.delayMs, (double) s.semis, (double) s.gainDb, (double) s.chance);
            o << b;
        }
        static std::string encode (const UserState& u, const rack::State& rk)
        {
            std::ostringstream o;
            o << "conjure-kit 5\n";
            for (int k = 0; k < kKitKeys; ++k)
            {
                if (! u.kit.snap[k]) { o << "k " << k << " p " << u.kit.idx[k] << "\n"; continue; }
                o << "k " << k << " s"; putVec (o, u.kit.v[k]); o << "\n";
            }
            const ChainDef& c = u.chain;
            o << "c " << c.n << "\n";
            for (int i = 0; i < kChainMax; ++i)
            {
                o << "t " << i << " "; putStep (o, c.step[i]);
                o << (c.snap[i] ? " s" : " p ");
                if (c.snap[i]) putVec (o, c.v[i]); else o << c.idx[i];
                o << "\n";
            }
            o << "r " << u.rtpc.n << "\n";
            for (int i = 0; i < kRoutes; ++i)
            {
                const auto& r = u.rtpc.r[i];
                char b[96];
                std::snprintf (b, sizeof b, "%d %d %.9g %.9g %d", r.lane, r.target, (double) r.lo, (double) r.hi, r.curve);
                o << "q " << i << " " << b << "\n";
            }
            o << "m " << u.mods.n << "\n";
            for (int i = 0; i < kMods; ++i)
            {
                const auto& m = u.mods.m[i];
                char b[96];
                std::snprintf (b, sizeof b, "%d %d %.9g %d", m.source, m.target, (double) m.amount, m.curve);
                o << "n " << i << " " << b << "\n";
            }
            for (int s = 0; s < kSwitches; ++s)
            {
                o << "w " << s << " " << u.sw.set[s] << "\n";
                for (int st = 0; st < kSwStates; ++st)
                    for (int i = 0; i < kSwOver; ++i)
                    {
                        const auto& ov = u.sw.o[s][st][i];
                        if (ov.param < 0) continue;
                        char b[64];
                        std::snprintf (b, sizeof b, "%d %d %d %d %.9g", s, st, i, ov.param, (double) ov.value);
                        o << "o " << b << "\n";
                    }
            }
            for (int k = 0; k < kKitKeys; ++k)
            {
                if (u.kc.n[k] == 0) continue;
                o << "kc " << k << " " << u.kc.n[k] << "\n";
                for (int i = 0; i < kChainMax; ++i)
                {
                    o << "kt " << k << " " << i << " " << u.kc.step[k][i].slot << " "; putStep (o, u.kc.step[k][i]); o << "\n";
                }
            }
            for (int sl = 0; sl < rack::kSlots; ++sl)
            {
                o << "x " << sl << " " << rk.entry[sl];
                if (rk.entry[sl] >= 0)
                {
                    char b[32];
                    for (int i = 0; i < rack::kMaxParams; ++i) { std::snprintf (b, sizeof b, " %.9g", (double) rk.v[sl][i]); o << b; }
                }
                o << "\n";
            }
            return o.str();
        }
        static bool decode (const std::string& t, UserState& u, rack::State& rk)
        {
            std::istringstream in (t);
            std::string tag; int ver = 0;
            if (! (in >> tag >> ver) || tag != "conjure-kit" || ver != 5) return false;
            KitMap& m = u.kit; ChainDef& c = u.chain; RtpcDef& rt = u.rtpc;
            auto getStep = [&] (ChainStep& s)
            {
                double d, se, g, ch;
                if (! (in >> d >> se >> g >> ch)) return false;
                s.delayMs = (float) std::max (1.0, std::min (4000.0, d)); s.semis = (float) std::max (-36.0, std::min (36.0, se));
                s.gainDb = (float) std::max (-36.0, std::min (12.0, g)); s.chance = (float) std::max (0.0, std::min (1.0, ch));
                return true;
            };
            std::string w;
            while (in >> w)
            {
                if (w == "k")
                {
                    int k = -1; std::string kind;
                    if (! (in >> k >> kind) || k < 0 || k >= kKitKeys) return false;
                    if (kind == "p") { int i = 0; if (! (in >> i)) return false; m.snap[k] = false; m.idx[k] = i; }
                    else if (kind == "s") { if (! getVec (in, m.v[k])) return false; m.snap[k] = true; }
                    else return false;
                }
                else if (w == "c") { if (! (in >> c.n) || c.n < 0 || c.n > kChainMax) return false; }
                else if (w == "t")
                {
                    int i = -1; std::string kind;
                    if (! (in >> i) || i < 0 || i >= kChainMax || ! getStep (c.step[i]) || ! (in >> kind)) return false;
                    if (kind == "p") { int x = 0; if (! (in >> x)) return false; c.snap[i] = false; c.idx[i] = x; }
                    else if (kind == "s") { if (! getVec (in, c.v[i])) return false; c.snap[i] = true; }
                    else return false;
                }
                else if (w == "r") { if (! (in >> rt.n) || rt.n < 0 || rt.n > kRoutes) return false; }
                else if (w == "q")
                {
                    int i = -1, lane, target, curve; double lo, hi;
                    if (! (in >> i >> lane >> target >> lo >> hi >> curve) || i < 0 || i >= kRoutes) return false;
                    if (lane < 0 || lane >= kLanes || curve < 0 || curve >= cCurveCount || (target != -1 && ! isRouteTarget (target))) return false;
                    rt.r[i] = { lane, target, (float) lo, (float) hi, curve };
                }
                else if (w == "m") { if (! (in >> u.mods.n) || u.mods.n < 0 || u.mods.n > kMods) return false; }
                else if (w == "n")
                {
                    int i = -1, src, target, curve; double amt;
                    if (! (in >> i >> src >> target >> amt >> curve) || i < 0 || i >= kMods) return false;
                    if (src < 0 || src >= mSourceCount || curve < 0 || curve >= cCurveCount || (target != -1 && ! isRouteTarget (target))) return false;
                    u.mods.m[i] = { src, target, (float) std::max (-1.0, std::min (1.0, amt)), curve };
                }
                else if (w == "w")
                {
                    int s = -1, set = 0;
                    if (! (in >> s >> set) || s < 0 || s >= kSwitches || set < 0 || set >= swSetCount) return false;
                    u.sw.set[s] = set;
                }
                else if (w == "o")
                {
                    int s, st, i, param; double val;
                    if (! (in >> s >> st >> i >> param >> val)) return false;
                    if (s < 0 || s >= kSwitches || st < 0 || st >= kSwStates || i < 0 || i >= kSwOver || ! isSwitchTarget (param)) return false;
                    u.sw.o[s][st][i] = { param, (float) val };
                }
                else if (w == "kc")
                {
                    int k = -1, n = 0;
                    if (! (in >> k >> n) || k < 0 || k >= kKitKeys || n < 0 || n > kChainMax) return false;
                    u.kc.n[k] = n;
                }
                else if (w == "kt")
                {
                    int k = -1, i = -1, slot = 0;
                    if (! (in >> k >> i >> slot) || k < 0 || k >= kKitKeys || i < 0 || i >= kChainMax || slot < 0 || slot >= kKitKeys) return false;
                    u.kc.step[k][i].slot = slot;
                    if (! getStep (u.kc.step[k][i])) return false;
                }
                else if (w == "x")
                {
                    int sl = -1, e = -1;
                    if (! (in >> sl >> e) || sl < 0 || sl >= rack::kSlots || e < -1 || e >= rack::kEntries) return false;
                    rk.entry[sl] = e;
                    if (e >= 0) for (int i = 0; i < rack::kMaxParams; ++i) { double d; if (! (in >> d)) return false; rk.v[sl][i] = (float) d; }
                }
                else return false;
            }
            return true;
        }

        double sr = 48000.0;
        Engine eng;
        std::vector<std::vector<float>> presetVec;
        UserState us, staged;
        rack::State stagedRack;
        rack::Rack rackFx;
        Flag stagedReadyFlag;
        float last[kNumParams] = {};
        bool have = false, dirty = true, trigOn = false;
        int trigNote = -1;
        float wave[kWaveBins] = {};
        float lvl = 0;
        int binLen = 1440, binPos = 0, binFill = 0, lastHits = 0;
        // v2 runtime
        std::vector<float> mem, meta;         // the Feed sample (kit memory)
        int feedCap = 0, feedLen = 0;
        int surroundCh = 2;
        double lfeAmt = 0.0;
        double bpm = 120.0, ppq = 0.0;
        bool playing = false;
        uint64_t heldBits[2] = {};
        int repNote = -1, repVel = 100;
        double repLeft = 0.0;
        double lfoPh[2] = {}, lfoHold[2] = {};
        Rng lfoRng;
        double inEnv = 0.0, fastE = 0.0, slowE = 0.0, envFast = 0.99, envSlow = 0.999, envIn = 0.999, trigPeak = 0.0;
        int holdOff = 0, trigWait = 0;
        int combo = 0, ctl = 0;
        double sinceHit = 1.0e9;
        ModCtx lastCtx;
        int lastNote = 60; double lastVel = 0.8; uint32_t lastSeed = 0;
        bool liveDirty = true, masterDirty = true;
        std::vector<double> rearBuf;
        int rearLen = 2, rearPos = 0;
        sk::Lp1 lfeLp[2];
    };
}
