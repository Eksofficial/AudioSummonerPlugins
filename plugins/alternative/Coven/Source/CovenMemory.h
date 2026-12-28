#pragma once

// What a Coven instance learned from the sound, kept through a restart (prepare, Lock Randomness), saved with the session
// (Dsp::saveExtra / loadExtra) and used from the first sample of the next start. Plain C++.
// The audio thread owns `mem`; the message thread reads a published copy (seqlock) and stages a loaded one (a flag).

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include "CovenAnalysis.h"
#include "CovenMaster.h"

namespace cov
{
    struct LayerMemory
    {
        static constexpr int kLagMax = 65;
        bool valid = false; int role = rCustom; double heard = 0;      // seconds of sound it was learned from
        double stepMs = 1.0 / 3.0; int M = 30;                         // the lag grid of the correlations
        double emS[kBands] = {}, eoS[kBands] = {}, emL[kBands] = {}, eoL[kBands] = {};
        double coh[5][kLowBands] = {};
        double compDb = 0, hpTarget = 80, hpMix = 0, shiftMs = 0, sign = 1, PiL = 0, PoL = 0, shMk = 0;
        double e4[4] = {}, aOn[kLagMax] = {}, aLo[kLagMax] = {};
        MasterMemory ms;                                               // role Master: only this
    };

    class MemoryBox
    {
    public:
        LayerMemory mem; bool pending = false;                         // audio thread: mem is to be taken in at the next parameters

        MemoryBox() = default;
        MemoryBox (const MemoryBox&) {}                                // (the kit copies engines: a copy knows nothing, an assignment keeps what was there)
        MemoryBox& operator= (const MemoryBox&) { pending = mem.valid; return *this; }

        void publish()
        {
            float v[kNum]; const int n = pack (v);
            const uint32_t q = seq.load (std::memory_order_relaxed);
            seq.store (q + 1, std::memory_order_relaxed);
            std::atomic_thread_fence (std::memory_order_release);
            count.store (n, std::memory_order_relaxed);
            for (int i = 0; i < n; ++i) pub[i].store (v[i], std::memory_order_relaxed);
            seq.store (q + 2, std::memory_order_release);
        }
        void forget() { mem = LayerMemory{}; pending = false; publish(); }

        // message thread: floats as hex words (no locale)
        std::string save() const
        {
            if (stagedFlag.load (std::memory_order_acquire)) return stagedText;
            float v[kNum]; int n = 0;
            for (int tries = 0; ; ++tries)
            {
                const uint32_t q = seq.load (std::memory_order_acquire);
                if ((q & 1u) == 0)
                {
                    n = count.load (std::memory_order_relaxed);
                    for (int i = 0; i < n; ++i) v[i] = pub[i].load (std::memory_order_relaxed);
                    std::atomic_thread_fence (std::memory_order_acquire);
                    if (seq.load (std::memory_order_relaxed) == q) break;
                }
                if (tries > 100000) return {};
            }
            if (n <= 0) return {};
            std::string s = "coven1 "; char b[12];
            for (int i = 0; i < n; ++i) { uint32_t w; std::memcpy (&w, &v[i], 4); std::snprintf (b, sizeof (b), "%08x", (unsigned) w); s += b; }
            return s;
        }
        bool load (const std::string& s)
        {
            if (stagedFlag.load (std::memory_order_acquire)) return false;     // an earlier one still waits: the kit tries again
            stagedN = 0;
            if (s.rfind ("coven1 ", 0) == 0)
            {
                const size_t n = (s.size() - 7) / 8;
                if (n <= (size_t) kNum && (s.size() - 7) % 8 == 0)
                {
                    bool ok = true;
                    for (size_t i = 0; i < n && ok; ++i)
                    {
                        uint32_t w = 0;
                        for (size_t k = 0; k < 8; ++k) { const char c = s[7 + 8 * i + k]; const int d = c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1); if (d < 0) ok = false; else w = (w << 4) | (uint32_t) d; }
                        std::memcpy (&staged[i], &w, 4);
                        if (! std::isfinite (staged[i])) ok = false;
                    }
                    if (ok) stagedN = (int) n;
                }
            }
            stagedText = stagedN > 0 ? s : std::string();
            stagedFlag.store (true, std::memory_order_release);
            return true;
        }
        // audio thread
        void takeStaged()
        {
            if (! stagedFlag.load (std::memory_order_acquire)) return;
            mem = LayerMemory{};
            if (stagedN > 0) unpack (staged, stagedN);
            pending = mem.valid;
            publish();
            stagedFlag.store (false, std::memory_order_release);
        }

    private:
        static constexpr int kHead = 17, kNum = kHead + 4 * kBands + 5 * kLowBands + 4 + 2 * LayerMemory::kLagMax;
        int pack (float* v) const
        {
            if (! mem.valid) return 0;
            const auto& m = mem; const bool ma = m.role == rMaster;
            const double h[kHead] = { 1, (double) m.role, m.heard, m.stepMs, (double) m.M, m.compDb, m.hpTarget, m.hpMix, m.shiftMs, m.sign, m.PiL, m.PoL, m.shMk, m.ms.matchDb, m.ms.glueDb, m.ms.refDb, m.ms.trimDb };
            int n = 0; for (double x : h) v[n++] = (float) x;
            if (ma) return n;
            for (int b = 0; b < kBands; ++b) { v[n++] = (float) m.emS[b]; v[n++] = (float) m.eoS[b]; v[n++] = (float) m.emL[b]; v[n++] = (float) m.eoL[b]; }
            for (auto& r : m.coh) for (double x : r) v[n++] = (float) x;
            for (double x : m.e4) v[n++] = (float) x;
            for (int i = 0; i < 2 * m.M + 1; ++i) { v[n++] = (float) m.aOn[i]; v[n++] = (float) m.aLo[i]; }
            return n;
        }
        void unpack (const float* v, int n)
        {
            LayerMemory m;
            if (n < kHead || v[0] != 1.0f) return;
            m.role = std::clamp ((int) v[1], 0, kNumRoles - 1); m.heard = std::max (0.0f, v[2]); m.stepMs = std::clamp ((double) v[3], 0.1, 1.0); m.M = std::clamp ((int) v[4], 1, (LayerMemory::kLagMax - 1) / 2);
            m.compDb = std::clamp ((double) v[5], 0.0, 6.0); m.hpTarget = std::clamp ((double) v[6], 20.0, 400.0); m.hpMix = v[7] > 0.5f ? 1 : 0; m.shiftMs = std::clamp ((double) v[8], -10.0, 10.0); m.sign = v[9] < 0 ? -1 : 1;
            m.PiL = std::max (0.0f, v[10]); m.PoL = std::max (0.0f, v[11]); m.shMk = std::clamp ((double) v[12], 0.0, 6.0);
            m.ms.matchDb = std::clamp ((double) v[13], -12.0, 12.0); m.ms.glueDb = std::clamp ((double) v[14], 0.0, 3.0); m.ms.refDb = std::clamp ((double) v[15], -80.0, 20.0); m.ms.trimDb = std::clamp ((double) v[16], 0.0, 15.0); m.ms.heard = m.heard; m.ms.valid = m.role == rMaster;
            int k = kHead;
            if (m.role != rMaster)
            {
                if (n != kHead + 4 * kBands + 5 * kLowBands + 4 + 2 * (2 * m.M + 1)) return;
                for (int b = 0; b < kBands; ++b) { m.emS[b] = std::max (0.0f, v[k++]); m.eoS[b] = std::max (0.0f, v[k++]); m.emL[b] = std::max (0.0f, v[k++]); m.eoL[b] = std::max (0.0f, v[k++]); }
                for (auto& r : m.coh) for (double& x : r) x = v[k++];
                for (double& x : m.e4) x = std::max (0.0f, v[k++]);
                for (int i = 0; i < 2 * m.M + 1; ++i) { m.aOn[i] = v[k++]; m.aLo[i] = v[k++]; }
            }
            m.valid = true; mem = m;
        }
        std::atomic<uint32_t> seq { 0 }; std::atomic<int> count { 0 }; std::atomic<float> pub[kNum] {};
        std::atomic<bool> stagedFlag { false }; float staged[kNum] = {}; int stagedN = 0; std::string stagedText;
    };
}
