#pragma once

// SkSlotPrep.h (opt-in): looks after the sounds a plugin has been given, so that a bad one never spoils a scene and the
// sounds of a bank sit together. Plain C++. For plugins that keep their sounds in memory slots (mAudio: slot s at s * cap,
// mMeta: 3 floats a slot: length, peak, flag).
//   step()       analyses one slot per call (round robin), only when its content changed:
//                - removes a DC offset, and puts a 1.5 ms fade on both ends (no click at the head or the tail)
//                - finds the silent head and tail (below -50 dB of the peak): `head` and `len` are where the sound really is
//                - measures its loudness (RMS of its loudest 0.35 s over its peak) and whether it clips or is very quiet
//                loudness is K-weighted (a 80 Hz high-pass and a +4 dB shelf at 2 kHz, close to LUFS): the loudest 0.35 s for a
//                hit, the gated whole for a constant sound (an ambience bed: steady = loudest 0.4 s block within 3 dB of the median block)
//                a long sound is analysed in slices of kWork samples a call (nothing is allocated, and the sound is only changed in
//                the last one), so step() can run on the audio thread
//   recheck()    after the sounds were swapped or the engine restarted: forgets only the slots whose sound is another one, so a
//                sound is never cleaned (and faded) twice
//                a sound that has been cleaned carries a quarter in its flag (kDone), saved with the session: it is measured again
//                after a load, never cleaned again
//   finish()     looks at every sound at once: for prepareToPlay, never the audio thread
//   match()      per bank: the gain that brings each sound to the bank's target loudness (setTargets(): dB of the K-weighted
//                loudness of the sound played at unit peak; a bed sits lower than a hit, so an ambience bed is never too loud
//                for the events on top of it), or to the bank's median where there is no target; limited to -20 .. +12 dB, so no
//                sound stands out as louder or softer than its neighbours and the whole set is premixed
//   warn bits    kClipped, kDc, kQuiet, kHeadTrimmed (for a window to show)

#include "SkDsp.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace sk
{
    class SlotPrep
    {
    public:
        enum Warn { kClipped = 1, kDc = 2, kQuiet = 4, kHeadTrimmed = 8, kOffMix = 16 };   // kOffMix: it was more than 6 dB from its bank's target

        struct Info
        {
            float head = 0.0f, len = 0.0f;   // samples: where the sound starts and how long it really is
            float rmsN = 0.0f, gain = 1.0f;  // loudness over peak, and the matching gain
            float peakAfter = 1.0f;          // the peak once the DC offset is gone
            bool steady = false;             // a constant sound (a bed)
            float loudDb = -99.0f;           // K-weighted loudness at unit peak, dB
            unsigned char warn = 0;
            uint32_t key = 0;
            bool valid = false;
        };

        void prepare (int slotCount, int slotCap, double sampleRate)
        {
            n = slotCount; cap = slotCap; sr = sampleRate;
            info.assign ((size_t) n, Info {});
            next = 0; job = Job {};
            y.v.assign ((size_t) std::max (0, cap), 0.0f);
            const int blk = std::max (64, (int) (0.4 * sr)), hop = std::max (32, blk / 4);
            be.assign ((size_t) (std::max (0, cap) / hop + 2), 0.0); sorted = be;
            rank.assign ((size_t) std::max (0, n), 0.0f);
            hitWindow.assign ((size_t) std::max (0, n), 0.35f);
        }
        // opt-in: how long a hit's loudness is measured for in one slot (s). A plugin that plays only the start of a sound gives that
        // length here, so that a long ring does not count against a sound whose ring is never heard; call after prepare()
        void setHitWindow (int slot, float seconds) { if (slot >= 0 && slot < (int) hitWindow.size()) hitWindow[(size_t) slot] = seconds; }
        void reset() { for (auto& i : info) i = Info {}; next = 0; job = Job {}; }
        void recheck (const std::vector<float>& audio, const std::vector<float>& meta)
        {
            job = Job {};
            for (int s = 0; s < n; ++s)
            {
                auto& in = info[(size_t) s];
                if (! in.valid) continue;
                const bool there = (int) audio.size() >= n * cap && (int) meta.size() >= n * 3;
                const int len = there ? std::min ((int) meta[(size_t) (s * 3)], cap) : 0;
                if (len <= 64 || keyOf (audio.data() + (size_t) s * (size_t) cap, len, meta[(size_t) (s * 3 + 1)]) != in.key) in = Info {};
            }
        }

        // loudness targets per bank in dB (NaN = no target: match the bank's median); call before step()
        void setTargets (const float* dbPerBank, int banks) { targets.assign (dbPerBank, dbPerBank + banks); }

        const Info& get (int s) const { return info[(size_t) s]; }
        float gainOf (int s) const { return info[(size_t) s].valid ? info[(size_t) s].gain : 1.0f; }
        float headOf (int s) const { return info[(size_t) s].valid ? info[(size_t) s].head : 0.0f; }
        float lenOf (int s, float fallback) const { return info[(size_t) s].valid && info[(size_t) s].len > 16.0f ? info[(size_t) s].len : fallback; }

        // Call regularly (a few times a second is plenty). Returns true when it analysed a slot.
        bool step (std::vector<float>& audio, std::vector<float>& meta, const int* bankFirst, const int* bankCount, int banks)
        {
            if (n <= 0 || (int) audio.size() < n * cap || (int) meta.size() < n * 3) return false;
            const int s = next;
            const int len = std::min ((int) meta[(size_t) (s * 3)], cap);
            auto& in = info[(size_t) s];
            auto done = [this] { next = (next + 1) % n; job = Job {}; };
            if (len <= 64) { done(); if (in.valid) { in = Info {}; matchAll (bankFirst, bankCount, banks); } return false; }
            float* a = audio.data() + (size_t) s * (size_t) cap;
            const float peakIn = meta[(size_t) (s * 3 + 1)];
            const uint32_t key = keyOf (a, len, peakIn);
            if (in.valid && in.key == key) { done(); return false; }
            if (job.phase == 0 || job.key != key || job.len != len) { job = Job {}; job.phase = 1; job.key = key; job.len = len; job.clean = isDone (meta[(size_t) (s * 3 + 2)]); }   // (another sound arrived halfway: start again)
            if (! work (a, peakIn, in)) return false;
            meta[(size_t) (s * 3 + 1)] = in.peakAfter;
            if (! job.clean) meta[(size_t) (s * 3 + 2)] = std::floor (meta[(size_t) (s * 3 + 2)]) + kDone;
            in.key = keyOf (a, len, in.peakAfter);
            in.valid = true;
            done();
            matchAll (bankFirst, bankCount, banks);
            return true;
        }

        void finish (std::vector<float>& audio, std::vector<float>& meta, const int* bankFirst, const int* bankCount, int banks)
        {
            job = Job {}; next = 0;
            for (int s = 0; s < n; ++s) { step (audio, meta, bankFirst, bankCount, banks); while (job.phase != 0) step (audio, meta, bankFirst, bankCount, banks); }
        }

        static constexpr int kWork = 32768;   // samples looked at in one call of step()
        static constexpr float kDone = 0.25f;
        static bool isDone (float flag) { const float f = flag - std::floor (flag); return f > 0.2f && f < 0.3f; }

    private:
        static uint32_t keyOf (const float* a, int len, float peak)
        {
            uint32_t h = 2166136261u ^ (uint32_t) len;
            h = (h ^ (uint32_t) std::lround (peak * 65536.0f)) * 16777619u;
            for (int k = 0; k < 48; ++k)
            {
                const float v = a[(size_t) ((int64_t) (len - 1) * k / 47)];
                h = (h ^ (uint32_t) (int32_t) std::lround (v * 8388607.0f)) * 16777619u;
            }
            return h;
        }

        // the analysis under way: where it is, and what it has found
        struct Job
        {
            int phase = 0, i = 0, len = 0, atPeak = 0, h = 0, t = 0, nBe = 0;
            uint32_t key = 0;
            double sum = 0.0, loud = 0.0, mx = 0.0;
            float mean = 0.0f, pk = 0.0f;
            unsigned char warn = 0;
            bool steady = false, clean = false;   // clean: it has been through here before (a saved session): only measured
            sk::Biquad hp, sh;
        };
        // the filtered sound: working space, not state, so a copied engine keeps its own
        struct Space
        {
            std::vector<float> v;
            Space() = default;
            Space (const Space& o) : v (o.v.size(), 0.0f) {}
            Space& operator= (const Space& o) { if (v.size() != o.v.size()) v.assign (o.v.size(), 0.0f); return *this; }
            Space (Space&&) = default;
            Space& operator= (Space&&) = default;
        };

        // one slice; true when the sound is done
        bool work (float* a, float peakIn, Info& out)
        {
            Job& j = job;
            const int len = j.len, fade = std::max (2, (int) (0.0015 * sr)), nf = j.clean ? 0 : std::min (fade, len / 2);
            // a sample as it will be: no DC, faded ends
            auto at = [&] (int i)
            {
                float x = a[i] - j.mean;
                if (i < nf) x *= (float) i / (float) fade;
                if (len - 1 - i < nf) x *= (float) (len - 1 - i) / (float) fade;
                return x;
            };
            int left = kWork;
            auto sweep = [&] (int end, auto&& f) { const int e = std::min (end, j.i + left); left -= e - j.i; for (; j.i < e; ++j.i) f (j.i); return j.i >= end; };
            while (left > 0)
            {
                switch (j.phase)
                {
                    case 1:   // the DC offset
                        if (! sweep (len, [&] (int i) { j.sum += a[i]; })) return false;
                        j.sum = j.clean ? 0.0 : j.sum / len; j.mean = (float) j.sum; j.i = 0; j.phase = 2;
                        break;
                    case 2:   // the peak
                        if (! sweep (len, [&] (int i) { j.pk = std::max (j.pk, std::abs (a[i] - j.mean)); })) return false;
                        if (j.clean) j.pk = peakIn;   // (as it was measured the first time)
                        if (std::abs (j.sum) > 0.01 * std::max (peakIn, 0.01f)) j.warn |= kDc;
                        j.i = 0; j.h = len - 1; j.t = -1; j.phase = 3;
                        break;
                    case 3:   // clipped (many samples sitting on the peak of a loud sound), and the silent head and tail
                    {
                        const float thr = std::max (0.003f * j.pk, 1.0e-6f), top = 0.995f * j.pk;
                        if (! sweep (len, [&] (int i)
                            {
                                const float m = std::abs (at (i));
                                if (m >= top) ++j.atPeak;
                                if (m >= thr) { if (j.t < 0) j.h = i; j.t = i; }
                            })) return false;
                        if (j.pk > 0.97f && j.atPeak >= 6 && j.atPeak * 2000 > len) j.warn |= kClipped;
                        if (j.pk < 0.01f) j.warn |= kQuiet;
                        j.t = std::max (j.t, j.h);
                        j.h = std::min (j.h, (int) (0.5 * sr));
                        if (j.h > (int) (0.01 * sr)) j.warn |= kHeadTrimmed;
                        j.hp.highpass (sr, 80.0, 0.7071); j.sh.highShelf (sr, 2000.0, 4.0);
                        j.i = 0; j.phase = 4;
                        break;
                    }
                    case 4:   // loudness: K-weighted, over where the sound really is
                    {
                        const int L = length();
                        if (! sweep (L, [&] (int i) { y.v[(size_t) i] = (float) j.sh.process (j.hp.process (j.h + i < len ? at (j.h + i) : 0.0f)); })) return false;
                        j.i = 0; j.phase = 5;
                        break;
                    }
                    case 5:   // 0.4 s blocks
                    {
                        const int L = length(), blk = std::max (64, (int) (0.4 * sr)), hop = std::max (32, blk / 4), bl = std::min (blk, L);
                        if (j.i + bl <= L && (j.nBe == 0 || L > blk) && j.nBe < (int) be.size())
                        {
                            be[(size_t) j.nBe++] = energy (j.i, bl) / std::max (1, bl / 2);
                            j.i += hop; left -= bl / 2;
                            break;
                        }
                        std::copy (be.begin(), be.begin() + j.nBe, sorted.begin());
                        std::sort (sorted.begin(), sorted.begin() + j.nBe);
                        j.mx = sorted[(size_t) (j.nBe - 1)];
                        const double med = sorted[(size_t) (j.nBe / 2)];
                        j.steady = L >= (int) (1.0 * sr) && j.mx < 2.0 * std::max (med, 1.0e-12);
                        if (j.steady)
                        {
                            double sum = 0; int c = 0;
                            for (int k = 0; k < j.nBe; ++k) if (be[(size_t) k] > j.mx * 0.01) { sum += be[(size_t) k]; ++c; }
                            j.loud = c ? sum / c : j.mx;
                        }
                        j.i = 0; j.phase = j.steady ? 7 : 6;
                        break;
                    }
                    case 6:   // a hit: its loudest 0.35 s
                    {
                        const int L = length(), win = std::max (64, std::min (L, (int) (hitWindow[(size_t) next] * sr))), hop = std::max (32, win / 8);
                        if (j.i + win <= L) { j.loud = std::max (j.loud, energy (j.i, win) / (win / 2)); j.i += hop; left -= win / 2; break; }
                        if (j.loud <= 0.0) j.loud = j.mx;
                        j.phase = 7;
                        break;
                    }
                    default:   // all known: change the sound, in one go
                        if (! j.clean) for (int i = 0; i < len; ++i) a[i] -= j.mean;
                        for (int i = 0; i < nf; ++i) { const float g = (float) i / (float) fade; a[i] *= g; a[len - 1 - i] *= g; }
                        out.steady = j.steady;
                        out.head = (float) j.h; out.len = (float) length();
                        out.rmsN = j.pk > 1.0e-6f ? (float) std::sqrt (j.loud) / j.pk : 0.0f;
                        out.loudDb = out.rmsN > 1.0e-6f ? 20.0f * std::log10 (out.rmsN) : -99.0f;
                        out.warn = j.warn;
                        out.gain = 1.0f;
                        out.peakAfter = j.pk;
                        return true;
                }
            }
            return false;
        }
        int length() const { return std::min ((int) y.v.size(), std::max (64, job.t - job.h + 1)); }
        double energy (int s0, int count) const { double e = 0.0; for (int i = s0; i < s0 + count; i += 2) e += (double) y.v[(size_t) i] * y.v[(size_t) i]; return e; }

        void matchAll (const int* bankFirst, const int* bankCount, int banks)
        {
            for (int b = 0; b < banks; ++b)
            {
                int nv = 0;
                for (int k = 0; k < bankCount[b]; ++k) { const auto& i = info[(size_t) (bankFirst[b] + k)]; if (i.valid && i.rmsN > 1.0e-5f && nv < (int) rank.size()) rank[(size_t) nv++] = i.rmsN; }
                const bool hasTarget = b < (int) targets.size() && std::isfinite (targets[(size_t) b]);
                float ref = 0.0f;
                if (nv >= 2) { std::sort (rank.begin(), rank.begin() + nv); ref = rank[(size_t) (nv / 2)]; }
                for (int k = 0; k < bankCount[b]; ++k)
                {
                    auto& i = info[(size_t) (bankFirst[b] + k)];
                    i.gain = 1.0f;
                    if (! i.valid || i.rmsN <= 1.0e-5f) continue;
                    float want = 1.0f;
                    if (hasTarget) want = std::pow (10.0f, (targets[(size_t) b] - i.loudDb) / 20.0f);
                    else if (ref > 0.0f) want = ref / i.rmsN;
                    i.gain = std::min (4.0f, std::max (0.1f, want));
                    if (hasTarget && std::abs (20.0f * std::log10 (want)) > 6.0f) i.warn |= kOffMix; else i.warn &= (unsigned char) ~kOffMix;
                }
            }
        }

        int n = 0, cap = 0, next = 0;
        double sr = 48000.0;
        std::vector<Info> info;
        Job job;
        Space y;
        std::vector<double> be, sorted;
        std::vector<float> rank;
        std::vector<float> hitWindow;
        std::vector<float> targets;
    };
}
