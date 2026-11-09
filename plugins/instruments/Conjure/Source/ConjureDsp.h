#pragma once

// Conjure as a Summoner Kit engine: the kit's Dsp contract around conjure::Engine.
// Parameters -> Patch (+ macros, Era) at the top of each block; MIDI arrives through midiEvent
// (see SkInstrument.h), and so does the Trigger parameter and the on-screen keyboard (event()).
//
// Kit mode plays 16 keys from Kit Low Key, each its own sound: a factory preset by default, or a
// snapshot of the sound you had when you assigned it. Chain (chromatic mode): up to 5 more sounds
// that follow the main one after a delay. Kit keys and the chain are saved with the session (text).
//
// event(type, a, b, c):  1 assign factory preset b to kit key a
//                        2 note on (note a, velocity b)    3 note off (note a)
//                        4 chain step a = factory preset b   5 chain step a: field b (0 delay ms, 1 semis, 2 gain dB, 3 chance) = c
//                        6 chain length = a   7 chain step a = a snapshot of the current sound
//                        10 rack slot a = entry b (-1 empty)   11 rack slot a: parameter b = c   12 rack slot a: that plugin's preset b
//                        13 assign the current sound to kit key a
//                        8 RTPC route a: field b (0 lane, 1 target parameter, 2 lo, 3 hi, 4 curve) = c   9 route count = a
// command(100 + k): assign the current sound to kit key k.
//
// Offline tests: tests/t_conjure.cpp (engine), tests/t_params.cpp (this wrapper), tests/t_tools.cpp.

#include "ConjureParams.h"
#include "ConjureRtpc.h"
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
                idx[k] = k < evCount ? 1 + 3 * k : 1 + 3 * (k - evCount) + 1;
                snap[k] = false;
                for (int i = 0; i < kNumParams; ++i) v[k][i] = 0.0f;
            }
        }
    };

    struct ChainDef
    {
        int n = 0;
        int idx[kChainMax] = { 2, 4, 7, 10, 13 };
        bool snap[kChainMax] = {};
        ChainStep step[kChainMax];
        float v[kChainMax][kNumParams] = {};
        ChainDef() { for (int i = 0; i < kChainMax; ++i) { step[i].slot = kChainSlot + i; step[i].delayMs = 120.0f * (i + 1); } }
    };

    class Dsp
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
        };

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
            reset();
        }

        void reset()
        {
            eng.reset(); rackFx.reset(); binPos = 0; binFill = 0; lastHits = 0;
            std::fill (std::begin (wave), std::end (wave), 0.0f);
            lvl = 0; have = false; dirty = true; trigOn = false; trigNote = -1;
        }
        void regenerate (unsigned int seed) { eng.regenerate (seed); }
        void setOutput (sk::OutMode, double) {}
        int getLatencySamples() const { return eng.latency() + rackFx.latency(); }
        int maxLatencySamples() const { return eng.latency() + rackFx.maxLatency(); }
        void command (int c) { if (c >= 100 && c < 100 + kKitKeys) assignCurrent (c - 100); }

        void event (int type, float a, float b, float c)
        {
            const int ia = (int) a, ib = (int) b;
            switch (type)
            {
                case 1: assignFactory (ia, ib); break;
                case 2: eng.midiEvent (1, 1, std::max (0, std::min (127, ia)), std::max (1, std::min (127, ib))); break;
                case 3: eng.midiEvent (2, 1, std::max (0, std::min (127, ia)), 0); break;
                case 4: if (ia >= 0 && ia < kChainMax) { chain.snap[ia] = false; chain.idx[ia] = clampPreset (ib); dirty = true; } break;
                case 5:
                    if (ia >= 0 && ia < kChainMax)
                    {
                        auto& s = chain.step[ia];
                        if (ib == 0) s.delayMs = std::max (1.0f, std::min (4000.0f, c));
                        else if (ib == 1) s.semis = std::max (-36.0f, std::min (36.0f, c));
                        else if (ib == 2) s.gainDb = std::max (-36.0f, std::min (12.0f, c));
                        else if (ib == 3) s.chance = std::max (0.0f, std::min (1.0f, c));
                        dirty = true;
                    }
                    break;
                case 8:
                    if (ia >= 0 && ia < kRoutes)
                    {
                        auto& r = rtpc.r[ia];
                        if (ib == 0) r.lane = std::max (0, std::min (kLanes - 1, (int) c));
                        else if (ib == 1) r.target = isRouteTarget ((int) c) ? (int) c : -1;
                        else if (ib == 2) r.lo = std::max (0.0f, std::min (1.0f, c));
                        else if (ib == 3) r.hi = std::max (0.0f, std::min (1.0f, c));
                        else if (ib == 4) r.curve = std::max (0, std::min (cCurveCount - 1, (int) c));
                        dirty = true;
                    }
                    break;
                case 9: rtpc.n = std::max (0, std::min (kRoutes, ia)); dirty = true; break;
                case 10: rackFx.setSlot (ia, ib); break;
                case 11: rackFx.setValue (ia, ib, c); break;
                case 12: rackFx.applyPreset (ia, ib); break;
                case 13: assignCurrent (ia); break;
                case 6: chain.n = std::max (0, std::min (kChainMax, ia)); dirty = true; break;
                case 7: if (ia >= 0 && ia < kChainMax && have) { chain.snap[ia] = true; std::memcpy (chain.v[ia], last, sizeof (float) * kNumParams); dirty = true; } break;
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
                have = true; dirty = false;
                rebuild (v, kit);
            }
            // the Trigger parameter: a rising edge plays, a falling edge lets go (Gate mode)
            if (trig && ! trigOn)
            {
                trigNote = kit ? (int) std::lround (v[pKitLow]) : (int) std::lround (v[pRoot]);
                eng.midiEvent (1, 1, trigNote, (int) std::lround (v[pTrigVel]));
            }
            else if (! trig && trigOn && trigNote >= 0)
            {
                eng.midiEvent (2, 1, trigNote, 0);
                trigNote = -1;
            }
            trigOn = trig;
        }

        void midiEvent (int type, int channel, int d1, int d2) { eng.midiEvent (type, channel, d1, d2); }

        void process (double inL, double inR, double* out)
        {
            (void) inL; (void) inR;
            double l, r;
            eng.processPre (l, r);
            rackFx.process (l, r);
            eng.processPost (l, r);
            for (int c = 0; c < sk::MaxOut; ++c) out[c] = 0.0;
            out[0] = l; out[1] = r;

            if (eng.hits() != lastHits)
            {
                lastHits = eng.hits();
                std::fill (std::begin (wave), std::end (wave), 0.0f);
                binPos = 0; binFill = 0;
            }
            const float a = (float) std::max (std::abs (l), std::abs (r));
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
            vw.chainN = chain.n; vw.routeN = rtpc.n;
            for (int i = 0; i < kChainMax; ++i) { vw.chainPreset[i] = chain.idx[i]; vw.chainSnap[i] = chain.snap[i]; vw.chainStep[i] = chain.step[i]; }
            for (int i = 0; i < kRoutes; ++i) vw.route[i] = rtpc.r[i];
            for (int i = 0; i < kKitSlots; ++i) { vw.kitPreset[i] = kit.idx[i]; vw.kitSnap[i] = kit.snap[i]; }
            vw.rack = rackFx.current(); vw.rackOwned = rackFx.owned();
            vw.voices = eng.activeVoices(); vw.take = eng.lastTake(); vw.hits = eng.hits(); vw.seed = eng.lastSeed();
        }

        //======================================================================
        // Kit keys and the chain are saved with the session (text).
        std::string saveExtra() const
        {
            return stagedReadyFlag.v.load (std::memory_order_acquire) ? encode (staged, stagedChain, stagedRtpc, stagedRack) : encode (kit, chain, rtpc, rackFx.current());
        }
        bool loadExtra (const std::string& t)
        {
            if (stagedReadyFlag.v.load (std::memory_order_acquire)) return false;
            KitMap n; ChainDef c; RtpcDef r; rack::State x;
            if (! decode (t, n, c, r, x)) return false;
            staged = n; stagedChain = c; stagedRtpc = r; stagedRack = x;
            stagedReadyFlag.v.store (true, std::memory_order_release);
            return true;
        }

        const KitMap& kitMap() const { return kit; }
        const ChainDef& chainDef() const { return chain; }
        const RtpcDef& rtpcDef() const { return rtpc; }
        const rack::State& fillViewRack() const { return rackFx.current(); }
        const Engine& engine() const { return eng; }
        Engine& engine() { return eng; }

    private:
        int clampPreset (int i) const { return std::max (0, std::min ((int) presetVec.size() - 1, i)); }
        const float* soundOf (int k) const
        {
            if (kit.snap[k]) return kit.v[k];
            return presetVec[(size_t) clampPreset (kit.idx[k])].data();
        }
        const float* chainSoundOf (int i) const
        {
            if (chain.snap[i]) return chain.v[i];
            return presetVec[(size_t) clampPreset (chain.idx[i])].data();
        }

        void rebuild (const float* v, bool kitMode)
        {
            float rv[kNumParams];
            applyRtpc (rtpc, v, rv);
            v = rv;
            const Patch cur = patchFromParams (v);
            const Macros m = macrosFromParams (v);
            const int era = (int) std::lround (v[pEra]);
            eng.setKitMode (kitMode, sk::inst::KeyMap { (int) std::lround (v[pKitLow]), kKitKeys }, (int) std::lround (v[pRoot]));
            eng.setTakes ((int) std::lround (v[pTakeMode]), (int) std::lround (v[pTakes]), (int) std::lround (v[pTake]));
            float tmp[kNumParams];
            auto withGlobals = [&] (Patch p)
            {
                p.vPitch = cur.vPitch; p.vTime = cur.vTime; p.vTone = cur.vTone; p.vLevel = cur.vLevel; p.vSwap = cur.vSwap;
                p.ceilingDb = cur.ceilingDb; p.gainDb += cur.gainDb;
                return p;
            };
            if (! kitMode)
            {
                eng.setPatch (0, effectivePatch (cur, m, era));
                ChainStep st[kChainMax];
                for (int i = 0; i < chain.n; ++i)
                {
                    eng.setPatch (kChainSlot + i, effectivePatch (withGlobals (patchFromParams (routed (chainSoundOf (i), v, tmp))), m, era));
                    st[i] = chain.step[i]; st[i].slot = kChainSlot + i;
                }
                eng.setChain (st, chain.n);
                return;
            }
            eng.setChain (nullptr, 0);
            for (int k = 0; k < kKitKeys; ++k)
                eng.setPatch (k, effectivePatch (withGlobals (patchFromParams (routed (soundOf (k), v, tmp))), m, era));
        }

        // a stored sound with the routes applied (the lanes come from the live parameters)
        const float* routed (const float* sound, const float* live, float* out) const
        {
            float src[kNumParams];
            for (int i = 0; i < kNumParams; ++i) src[i] = (i >= pLane1 && i <= pLane8) ? live[i] : sound[i];
            applyRtpc (rtpc, src, out);
            return out;
        }

        void assignCurrent (int k)
        {
            if (! have) return;
            kit.snap[k] = true;
            std::memcpy (kit.v[k], last, sizeof (float) * kNumParams);
            dirty = true;
        }
        void assignFactory (int k, int preset)
        {
            if (k < 0 || k >= kKitKeys) return;
            kit.snap[k] = false; kit.idx[k] = clampPreset (preset);
            dirty = true;
        }
        void takeInStaged()
        {
            if (stagedReadyFlag.v.load (std::memory_order_acquire))
            {
                kit = staged; chain = stagedChain; rtpc = stagedRtpc; rackFx.setState (stagedRack);
                stagedReadyFlag.v.store (false, std::memory_order_release);
                dirty = true;
            }
        }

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
        static std::string encode (const KitMap& m, const ChainDef& c, const RtpcDef& rt, const rack::State& rk)
        {
            std::ostringstream o;
            o << "conjure-kit 4\n";
            for (int k = 0; k < kKitKeys; ++k)
            {
                if (! m.snap[k]) { o << "k " << k << " p " << m.idx[k] << "\n"; continue; }
                o << "k " << k << " s"; putVec (o, m.v[k]); o << "\n";
            }
            o << "c " << c.n << "\n";
            for (int i = 0; i < kChainMax; ++i)
            {
                const auto& s = c.step[i];
                char b[96];
                std::snprintf (b, sizeof b, "%.9g %.9g %.9g %.9g", (double) s.delayMs, (double) s.semis, (double) s.gainDb, (double) s.chance);
                o << "t " << i << " " << b << (c.snap[i] ? " s" : " p ");
                if (c.snap[i]) putVec (o, c.v[i]); else o << c.idx[i];
                o << "\n";
            }
            o << "r " << rt.n << "\n";
            for (int i = 0; i < kRoutes; ++i)
            {
                const auto& r = rt.r[i];
                char b[96];
                std::snprintf (b, sizeof b, "%d %d %.9g %.9g %d", r.lane, r.target, (double) r.lo, (double) r.hi, r.curve);
                o << "q " << i << " " << b << "\n";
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
        static bool decode (const std::string& t, KitMap& m, ChainDef& c, RtpcDef& rt, rack::State& rk)
        {
            std::istringstream in (t);
            std::string tag; int ver = 0;
            if (! (in >> tag >> ver) || tag != "conjure-kit" || ver != 4) return false;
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
                    int i = -1; double d, s, g, ch; std::string kind;
                    if (! (in >> i >> d >> s >> g >> ch >> kind) || i < 0 || i >= kChainMax) return false;
                    c.step[i].delayMs = (float) d; c.step[i].semis = (float) s; c.step[i].gainDb = (float) g; c.step[i].chance = (float) ch;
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
        KitMap kit, staged;
        ChainDef chain, stagedChain;
        RtpcDef rtpc, stagedRtpc;
        rack::State stagedRack;
        rack::Rack rackFx;
        Flag stagedReadyFlag;
        float last[kNumParams] = {};
        bool have = false, dirty = true, trigOn = false;
        int trigNote = -1;
        float wave[kWaveBins] = {};
        float lvl = 0;
        int binLen = 1440, binPos = 0, binFill = 0, lastHits = 0;
    };
}
