#pragma once

// Conjure as a Summoner Kit engine: the kit's Dsp contract around conjure::Engine.
// Parameters -> Patch (+ macros, Era) at the top of each block; MIDI arrives through midiEvent
// (see SkInstrument.h). Kit mode plays 16 keys from Kit Low Key, each its own sound: a factory
// preset by default, or a snapshot of the sound you had when you assigned it (saved with the session).
//
// Offline test: tests/t_conjure.cpp (engine), tests/t_params.cpp (this wrapper).

#include "ConjureParams.h"
#include "SkSpatial.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>

namespace conjure
{
    constexpr int kKitKeys = 16;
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

    class Dsp
    {
    public:
        struct View
        {
            float level = 0;
            float wave[kWaveBins] = {};       // peak envelope of the last hit, 30 ms per bin
            int voices = 0, take = 1, hits = 0;
            unsigned int seed = 0;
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
            reset();
        }

        void reset() { eng.reset(); binPos = 0; binFill = 0; lastHits = 0; std::fill (std::begin (wave), std::end (wave), 0.0f); lvl = 0; have = false; dirty = true; }
        void regenerate (unsigned int seed) { eng.regenerate (seed); }
        void setOutput (sk::OutMode, double) {}
        int getLatencySamples() const { return eng.latency(); }
        void command (int c) { if (c >= 100 && c < 100 + kKitKeys) assignCurrent (c - 100); }
        // type 1: assign factory preset b to kit key a
        void event (int type, float a, float b, float)
        {
            if (type == 1) assignFactory ((int) a, (int) b);
        }

        void setParams (const float* v)
        {
            takeInStaged();
            if (! dirty && have && std::memcmp (last, v, sizeof (float) * kNumParams) == 0) return;
            std::memcpy (last, v, sizeof (float) * kNumParams);
            have = true; dirty = false;

            const Patch cur = patchFromParams (v);
            const Macros m = macrosFromParams (v);
            const int era = (int) std::lround (v[pEra]);
            const bool kit = v[pMode] > 0.5f;
            eng.setKitMode (kit, sk::inst::KeyMap { (int) std::lround (v[pKitLow]), kKitKeys }, (int) std::lround (v[pRoot]));
            eng.setTakes ((int) std::lround (v[pTakeMode]), (int) std::lround (v[pTakes]), (int) std::lround (v[pTake]));
            if (! kit)
            {
                eng.setPatch (0, effectivePatch (cur, m, era));
                return;
            }
            for (int k = 0; k < kKitKeys; ++k)
            {
                Patch kp = patchFromParams (soundOf (k));
                kp.vPitch = cur.vPitch; kp.vTime = cur.vTime; kp.vTone = cur.vTone; kp.vLevel = cur.vLevel; kp.vSwap = cur.vSwap;
                kp.ceilingDb = cur.ceilingDb; kp.gainDb += cur.gainDb;
                eng.setPatch (k, effectivePatch (kp, m, era));
            }
        }

        void midiEvent (int type, int channel, int d1, int d2) { eng.midiEvent (type, channel, d1, d2); }

        void process (double inL, double inR, double* out)
        {
            (void) inL; (void) inR;
            double l, r;
            eng.process (l, r);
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
            vw.voices = eng.activeVoices(); vw.take = eng.lastTake(); vw.hits = eng.hits(); vw.seed = eng.lastSeed();
        }

        //======================================================================
        // The kit assignments are saved with the session (text).
        std::string saveExtra() const
        {
            return stagedReady.load (std::memory_order_acquire) ? encode (staged) : encode (kit);
        }
        bool loadExtra (const std::string& t)
        {
            if (stagedReady.load (std::memory_order_acquire)) return false;
            KitMap n;
            if (! decode (t, n)) return false;
            staged = n;
            stagedReady.store (true, std::memory_order_release);
            return true;
        }

        const KitMap& kitMap() const { return kit; }
        const Engine& engine() const { return eng; }
        Engine& engine() { return eng; }

    private:
        const float* soundOf (int k)
        {
            if (kit.snap[k]) return kit.v[k];
            const int i = std::max (0, std::min ((int) presetVec.size() - 1, kit.idx[k]));
            return presetVec[(size_t) i].data();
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
            kit.snap[k] = false; kit.idx[k] = std::max (0, std::min ((int) presetVec.size() - 1, preset));
            dirty = true;
        }
        void takeInStaged()
        {
            if (stagedReady.load (std::memory_order_acquire))
            {
                kit = staged;
                stagedReady.store (false, std::memory_order_release);
                dirty = true;
            }
        }

        static std::string encode (const KitMap& m)
        {
            std::ostringstream o;
            o << "conjure-kit 1\n";
            for (int k = 0; k < kKitKeys; ++k)
            {
                if (! m.snap[k]) { o << "k " << k << " p " << m.idx[k] << "\n"; continue; }
                o << "k " << k << " s";
                char b[32];
                for (int i = 0; i < kNumParams; ++i) { std::snprintf (b, sizeof b, " %.9g", (double) m.v[k][i]); o << b; }
                o << "\n";
            }
            return o.str();
        }
        static bool decode (const std::string& t, KitMap& m)
        {
            std::istringstream in (t);
            std::string tag; int ver = 0;
            if (! (in >> tag >> ver) || tag != "conjure-kit" || ver != 1) return false;
            std::string c;
            while (in >> c)
            {
                int k = -1; std::string kind;
                if (c != "k" || ! (in >> k >> kind) || k < 0 || k >= kKitKeys) return false;
                if (kind == "p") { int i = 0; if (! (in >> i)) return false; m.snap[k] = false; m.idx[k] = i; }
                else if (kind == "s")
                {
                    for (int i = 0; i < kNumParams; ++i) { double d = 0; if (! (in >> d)) return false; m.v[k][i] = (float) d; }
                    m.snap[k] = true;
                }
                else return false;
            }
            return true;
        }

        double sr = 48000.0;
        Engine eng;
        std::vector<std::vector<float>> presetVec;
        KitMap kit, staged;
        std::atomic<bool> stagedReady { false };
        float last[kNumParams] = {};
        bool have = false, dirty = true;
        float wave[kWaveBins] = {};
        float lvl = 0;
        int binLen = 1440, binPos = 0, binFill = 0, lastHits = 0;
    };
}
