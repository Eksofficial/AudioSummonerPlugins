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
            next = 0;
        }
        void reset() { for (auto& i : info) i = Info {}; next = 0; }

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
            next = (next + 1) % n;
            const int len = std::min ((int) meta[(size_t) (s * 3)], cap);
            auto& in = info[(size_t) s];
            if (len <= 64) { if (in.valid) { in = Info {}; matchAll (bankFirst, bankCount, banks); } return false; }
            float* a = audio.data() + (size_t) s * (size_t) cap;
            const uint32_t key = keyOf (a, len, meta[(size_t) (s * 3 + 1)]);
            if (in.valid && in.key == key) return false;
            analyse (a, len, meta[(size_t) (s * 3 + 1)], in);
            meta[(size_t) (s * 3 + 1)] = in.peakAfter;
            in.key = keyOf (a, len, in.peakAfter);
            in.valid = true;
            matchAll (bankFirst, bankCount, banks);
            return true;
        }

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

        void analyse (float* a, int len, float peakIn, Info& out)
        {
            double mean = 0.0;
            for (int i = 0; i < len; ++i) mean += a[i];
            mean /= len;
            unsigned char warn = 0;
            float pk = 0.0f;
            for (int i = 0; i < len; ++i) { a[i] -= (float) mean; pk = std::max (pk, std::abs (a[i])); }
            if (std::abs (mean) > 0.01 * std::max (peakIn, 0.01f)) warn |= kDc;
            const int fade = std::max (2, (int) (0.0015 * sr));
            for (int i = 0; i < std::min (fade, len / 2); ++i)
            {
                const float g = (float) i / (float) fade;
                a[i] *= g; a[len - 1 - i] *= g;
            }
            // clipped: many samples sitting on the peak of a loud sound
            int atPeak = 0;
            for (int i = 0; i < len; ++i) if (std::abs (a[i]) >= 0.995f * pk) ++atPeak;
            if (pk > 0.97f && atPeak >= 6 && atPeak * 2000 > len) warn |= kClipped;
            if (pk < 0.01f) warn |= kQuiet;
            // the silent head and tail
            const float thr = std::max (0.003f * pk, 1.0e-6f);
            int h = 0, t = len - 1;
            while (h < len - 1 && std::abs (a[h]) < thr) ++h;
            while (t > h && std::abs (a[t]) < thr) --t;
            h = std::min (h, (int) (0.5 * sr));
            if (h > (int) (0.01 * sr)) warn |= kHeadTrimmed;
            double best = 0.0;
            // loudness: K-weighted, over where the sound really is
            {
                sk::Biquad hp, sh;
                hp.highpass (sr, 80.0, 0.7071); sh.highShelf (sr, 2000.0, 4.0);
                const int L = std::max (64, t - h + 1);
                std::vector<float> y ((size_t) L);
                for (int i = 0; i < L; ++i) y[(size_t) i] = (float) sh.process (hp.process (a[h + i]));
                const int blk = std::max (64, (int) (0.4 * sr)), hop = std::max (32, blk / 4);
                std::vector<double> be;
                for (int s0 = 0; s0 + std::min (blk, L) <= L; s0 += hop)
                {
                    const int bl = std::min (blk, L);
                    double e = 0.0; for (int i = s0; i < s0 + bl; i += 2) e += (double) y[(size_t) i] * y[(size_t) i];
                    be.push_back (e / std::max (1, bl / 2));
                    if (L <= blk) break;
                }
                double loud = 0.0;
                if (! be.empty())
                {
                    auto sorted = be; std::sort (sorted.begin(), sorted.end());
                    const double mx = sorted.back(), med = sorted[sorted.size() / 2];
                    out.steady = L >= (int) (1.0 * sr) && mx < 2.0 * std::max (med, 1.0e-12);
                    if (out.steady) { double sum = 0; int c = 0; for (double e : be) if (e > mx * 0.01) { sum += e; ++c; } loud = c ? sum / c : mx; }
                    else
                    {
                        const int win = std::max (64, std::min (L, (int) (0.35 * sr))), hp2 = std::max (32, win / 8);
                        for (int s0 = 0; s0 + win <= L; s0 += hp2) { double e = 0.0; for (int i = s0; i < s0 + win; i += 2) e += (double) y[(size_t) i] * y[(size_t) i]; loud = std::max (loud, e / (win / 2)); }
                        if (loud <= 0.0) loud = mx;
                    }
                }
                best = loud;
            }
            out.head = (float) h; out.len = (float) std::max (64, t - h + 1);
            out.rmsN = pk > 1.0e-6f ? (float) std::sqrt (best) / pk : 0.0f;
            out.loudDb = out.rmsN > 1.0e-6f ? 20.0f * std::log10 (out.rmsN) : -99.0f;
            out.warn = warn;
            out.gain = 1.0f;
            out.peakAfter = pk;
        }

        void matchAll (const int* bankFirst, const int* bankCount, int banks)
        {
            for (int b = 0; b < banks; ++b)
            {
                std::vector<float> v;
                for (int k = 0; k < bankCount[b]; ++k) { const auto& i = info[(size_t) (bankFirst[b] + k)]; if (i.valid && i.rmsN > 1.0e-5f) v.push_back (i.rmsN); }
                const bool hasTarget = b < (int) targets.size() && std::isfinite (targets[(size_t) b]);
                float ref = 0.0f;
                if (v.size() >= 2) { std::sort (v.begin(), v.end()); ref = v[v.size() / 2]; }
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
        std::vector<float> targets;
    };
}
