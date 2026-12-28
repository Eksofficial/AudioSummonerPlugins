#pragma once

// Coven's two transports. Plain C++, no JUCE, no locks, no allocation in the audio path.
//
// (a) SAME PROCESS: a static registry (one per loaded copy of the plugin binary, so instances in
//     separate processes simply see nobody). An instance claims a slot (lock-free CAS) the first
//     time it processes, and every frame (F samples on the host timeline grid) publishes its raw
//     mono input with the frame's tag (timeline sample / F) into a ring of kRing frames, guarded
//     by a seqlock. Readers fetch the frame with an exact tag, kLag frames behind their own, so
//     whatever order the host runs the instances in (and whatever block sizes up to kLag x F), the
//     frame was published in an earlier block: the result does not depend on the order.
//     Stale slots (no new frame for about 0.5 s) are ignored; a missing frame is held over (the
//     last one repeated, marked incomplete) for up to kHoldFrames, then the layer counts as gone.
//     Each slot also carries a status block (the layer's analysis, for views and the Master).
// (b) SIDECHAIN: the instance stores its sidechain input in a FrameStore with the same tags; the
//     engine reads it kLag frames later in exactly the same way, so both transports feed the same
//     analysis with the same data.

#include <atomic>
#include <cstdint>
#include <cstring>
#include <vector>

namespace cov
{
namespace link
{
    constexpr int kSlots = 32;          // instances per process
    constexpr int kRing = 32;           // frames kept per instance (power of two)
    constexpr int kMaxF = 1024;         // frame size at 192 kHz
    constexpr int kLag = 8;             // frames: the analysis reads frame k - kLag at the end of frame k
    constexpr int kHoldFrames = 24;     // a missing frame of a live layer is held over this long
    constexpr int kStaleFrames = 96;    // no new frame for this long: the layer is gone (about 0.5 s)
    constexpr int kStatus = 80;         // floats in a status block

    // Status block (floats), written by each instance after its analysis frame.
    enum St
    {
        sRole, sGroup, sTransport, sSeen, sShiftMs, sLateMs, sAlignConf, sPolarity, sLowCutHz, sLoudDb,
        sGainDb, sLowCorr, sLowCorrPost, sCancelBand, sCancelRawDb, sCancelPostDb, sMudRaw, sMudPost,
        sSubDb, sSubPostDb, sFound, sStill, sActive, sOthersSubDb, sCancelWith, sCancelHz, sCancelFoundDb, sLowCorrFound,
        sMatchDb, sGlueTake, sLoudIn, sLoudOut,   // 28..31: a Master: the gain it gives, what its glue takes; a layer: its loudness in and out (LUFS)
        sBand0 = 32,                    // 24 raw band levels (dB, smoothed)
        sCarve0 = 56,                   // 24 carve gains (dB, applied curve)
        sEnd = 80
    };
    static_assert (sEnd <= kStatus, "status block");

    struct Frame
    {
        std::atomic<uint32_t> seq;
        std::atomic<long long> tag, serial;
        std::atomic<float> w[kMaxF];
    };
    // the Master's frames: the layer's input and output, K-weighted, left and right side (rawL, rawR, outL, outR)
    struct Four
    {
        std::atomic<uint32_t> seq;
        std::atomic<long long> tag, serial;
        std::atomic<float> w[4 * kMaxF];
    };
    struct Slot
    {
        std::atomic<int> used;          // 0 free, 1 claimed
        std::atomic<uint32_t> gen;      // bumped on every claim
        std::atomic<int> group, master, frameSize, srHz, clockValid;
        std::atomic<long long> serial, headTag;
        Frame ring[kRing];
        Four four[kRing];
        std::atomic<int> settled;       // a layer: it has learned enough for the Master to measure it
        std::atomic<int> listen;        // a Master: play the layers raw (the listen key is held)
        std::atomic<uint32_t> matches;  // a Master: the slots its Match covers
        std::atomic<uint32_t> stSeq;
        std::atomic<float> st[kStatus];
    };
    struct Registry
    {
        Slot slot[kSlots];
    };
    // Zero-initialised static storage (trivial constructors): no dynamic initialisation, no guard.
    inline Registry g_registry;
    inline Registry& registry() { return g_registry; }

    inline int ringIndex (long long tag) { return (int) (((tag % kRing) + kRing) % kRing); }

    //==========================================================================
    // A slot of this process's registry. A copy owns no slot (the kit copies engines: Lock
    // Randomness restarts with dsp = *pristine, and the pristine copy never processes), and an
    // assignment keeps the slot it had.
    class Handle
    {
    public:
        Handle() = default;
        Handle (const Handle&) {}
        Handle& operator= (const Handle&) { return *this; }
        ~Handle() { release(); }

        int index() const { return idx; }
        bool valid() const { return idx >= 0; }

        bool claim()
        {
            if (idx >= 0) return true;
            auto& r = registry();
            for (int i = 0; i < kSlots; ++i)
            {
                int expect = 0;
                if (r.slot[i].used.load (std::memory_order_relaxed) == 0
                    && r.slot[i].used.compare_exchange_strong (expect, 1, std::memory_order_acq_rel))
                {
                    Slot& s = r.slot[i];
                    s.serial.store (0, std::memory_order_relaxed);
                    s.headTag.store (-1, std::memory_order_relaxed);
                    for (int k = 0; k < kRing; ++k) { s.ring[k].tag.store (-1000000, std::memory_order_relaxed); s.four[k].tag.store (-1000000, std::memory_order_relaxed); }
                    clearFlags (s);
                    s.gen.fetch_add (1, std::memory_order_release);
                    idx = i;
                    return true;
                }
            }
            return false;   // the registry is full: this instance can still read the others
        }

        void release()
        {
            if (idx < 0) return;
            auto& s = registry().slot[idx];
            s.headTag.store (-1, std::memory_order_relaxed);
            clearFlags (s);
            s.gen.fetch_add (1, std::memory_order_release);
            s.used.store (0, std::memory_order_release);
            idx = -1;
        }

        void setMeta (int group, bool master, int F, int srHz)
        {
            if (idx < 0) return;
            auto& s = registry().slot[idx];
            s.group.store (group, std::memory_order_relaxed);
            s.master.store (master ? 1 : 0, std::memory_order_relaxed);
            s.frameSize.store (F, std::memory_order_relaxed);
            s.srHz.store (srHz, std::memory_order_release);
        }

        void publish (long long tag, const float* w, int F, bool clockValid)
        {
            if (idx < 0) return;
            auto& s = registry().slot[idx];
            const long long ser = s.serial.load (std::memory_order_relaxed) + 1;
            Frame& f = s.ring[ringIndex (tag)];
            const uint32_t q = f.seq.load (std::memory_order_relaxed);
            f.seq.store (q + 1, std::memory_order_relaxed);
            std::atomic_thread_fence (std::memory_order_release);
            f.tag.store (tag, std::memory_order_relaxed);
            f.serial.store (ser, std::memory_order_relaxed);
            for (int i = 0; i < F; ++i) f.w[i].store (w[i], std::memory_order_relaxed);
            f.seq.store (q + 2, std::memory_order_release);
            s.clockValid.store (clockValid ? 1 : 0, std::memory_order_relaxed);
            s.headTag.store (tag, std::memory_order_relaxed);
            s.serial.store (ser, std::memory_order_release);
        }

        // before publish() of the same tag (w: 4 x F, one after the other)
        void publishFour (long long tag, const float* w, int F, bool settled)
        {
            if (idx < 0) return;
            auto& s = registry().slot[idx];
            Four& f = s.four[ringIndex (tag)];
            const uint32_t q = f.seq.load (std::memory_order_relaxed);
            f.seq.store (q + 1, std::memory_order_relaxed);
            std::atomic_thread_fence (std::memory_order_release);
            f.tag.store (tag, std::memory_order_relaxed);
            f.serial.store (s.serial.load (std::memory_order_relaxed) + 1, std::memory_order_relaxed);
            for (int i = 0; i < 4 * F; ++i) f.w[i].store (w[i], std::memory_order_relaxed);
            f.seq.store (q + 2, std::memory_order_release);
            s.settled.store (settled ? 1 : 0, std::memory_order_relaxed);
        }
        void setMaster (bool listen, uint32_t matches)
        {
            if (idx < 0) return;
            registry().slot[idx].listen.store (listen ? 1 : 0, std::memory_order_relaxed);
            registry().slot[idx].matches.store (matches, std::memory_order_relaxed);
        }

        void publishStatus (const float* st)
        {
            if (idx < 0) return;
            auto& s = registry().slot[idx];
            const uint32_t q = s.stSeq.load (std::memory_order_relaxed);
            s.stSeq.store (q + 1, std::memory_order_relaxed);
            std::atomic_thread_fence (std::memory_order_release);
            for (int i = 0; i < kStatus; ++i) s.st[i].store (st[i], std::memory_order_relaxed);
            s.stSeq.store (q + 2, std::memory_order_release);
        }

    private:
        static void clearFlags (Slot& s) { s.settled.store (0, std::memory_order_relaxed); s.listen.store (0, std::memory_order_relaxed); s.matches.store (0, std::memory_order_relaxed); }
        int idx = -1;
    };

    // Read one frame of a slot by its exact tag; false if it is not there (or being written).
    inline bool readFrame (int j, long long tag, int F, float* out)
    {
        const Slot& s = registry().slot[j];
        const Frame& f = s.ring[ringIndex (tag)];
        const uint32_t q1 = f.seq.load (std::memory_order_acquire);
        if (q1 & 1u) return false;
        if (f.tag.load (std::memory_order_relaxed) != tag) return false;
        const long long ser = f.serial.load (std::memory_order_relaxed);
        for (int i = 0; i < F; ++i) out[i] = f.w[i].load (std::memory_order_relaxed);
        std::atomic_thread_fence (std::memory_order_acquire);
        if (f.seq.load (std::memory_order_relaxed) != q1) return false;
        // written during the writer's last kRing frames (a loop or jump can leave old frames with the same tag)
        return s.serial.load (std::memory_order_relaxed) - ser < kRing;
    }

    inline bool readFour (int j, long long tag, int F, float* out)
    {
        const Slot& s = registry().slot[j];
        const Four& f = s.four[ringIndex (tag)];
        const uint32_t q1 = f.seq.load (std::memory_order_acquire);
        if ((q1 & 1u) || f.tag.load (std::memory_order_relaxed) != tag) return false;
        const long long ser = f.serial.load (std::memory_order_relaxed);
        for (int i = 0; i < 4 * F; ++i) out[i] = f.w[i].load (std::memory_order_relaxed);
        std::atomic_thread_fence (std::memory_order_acquire);
        if (f.seq.load (std::memory_order_relaxed) != q1) return false;
        return s.serial.load (std::memory_order_relaxed) - ser < kRing;
    }

    // The Masters of a group, from a layer or another Master: is one there, is its listen key held, which slots does it match
    class Masters
    {
    public:
        void reset() { for (auto& s : seen) s = S{}; found = -1; listen = false; }
        void look (int self, int group, uint32_t mine)
        {
            found = -1; listen = false; otherMatches = false;
            for (int j = 0; j < kSlots; ++j)
            {
                const Slot& s = registry().slot[j]; S& c = seen[j];
                if (j == self || s.used.load (std::memory_order_acquire) != 1 || s.master.load (std::memory_order_relaxed) == 0 || s.group.load (std::memory_order_relaxed) != group) { c = S{}; continue; }
                const long long ser = s.serial.load (std::memory_order_acquire);
                if (ser != c.serial) { c.serial = ser; c.idle = 0; } else if (c.idle < (1 << 20)) ++c.idle;
                if (c.idle > kStaleFrames || ser <= 0) continue;
                if (found < 0) found = j;
                listen = listen || s.listen.load (std::memory_order_relaxed) != 0;
                otherMatches = otherMatches || (j < self && (s.matches.load (std::memory_order_relaxed) & mine) != 0);
            }
        }
        int found = -1; bool listen = false, otherMatches = false;
    private:
        struct S { long long serial = -1; int idle = 1 << 20; };
        S seen[kSlots];
    };

    inline bool readStatus (int j, float* out)
    {
        const Slot& s = registry().slot[j];
        for (int tries = 0; tries < 2; ++tries)
        {
            const uint32_t q1 = s.stSeq.load (std::memory_order_acquire);
            if (q1 & 1u) continue;
            for (int i = 0; i < kStatus; ++i) out[i] = s.st[i].load (std::memory_order_relaxed);
            std::atomic_thread_fence (std::memory_order_acquire);
            if (s.stSeq.load (std::memory_order_relaxed) == q1) return true;
        }
        return false;
    }

    //==========================================================================
    // What one instance knows about the other slots (reader side, per instance).
    struct PeerCache
    {
        uint32_t gen = 0;
        long long lastSerial = -1, lastTag = -1;
        int idle = 1 << 20;             // analysis frames since the slot last published
        int holdAge = 1 << 20;          // frames the hold-over has been used
        bool present = false;           // fed the last gathered frame
        bool hasStatus = false;
    };

    class Peers
    {
    public:
        void prepare (int frameSize)
        {
            F = frameSize;
            hold.assign ((size_t) (kSlots * F), 0.0f);
            tmp.assign ((size_t) F, 0.0f);
            acc.assign ((size_t) F, 0);
            for (auto& c : cache) c = PeerCache{};
        }
        void reset() { for (auto& c : cache) c = PeerCache{}; std::fill (hold.begin(), hold.end(), 0.0f); }

        // Fixed-point grid of the sums (2^-40): integer addition does not depend on the order the
        // slots are added in, so the result is the same whichever registry slots the layers hold.
        static constexpr double kQ = 1099511627776.0, kIQ = 1.0 / 1099511627776.0;
        static double quantise (double x) { return (double) (long long) (x * kQ) * kIQ; }

        // Sum of the other layers' raw frames for `tag` into out[F] (out is cleared first).
        // exact: both clocks valid (timeline tags); else the newest frame of each (best effort).
        // Returns how many layers fed it; complete = every one of them with its real frame.
        int gather (int self, int group, int srHz, long long tag, bool exact, double* out, bool& complete)
        {
            for (int i = 0; i < F; ++i) acc[(size_t) i] = 0;
            complete = true;
            int n = 0;
            auto& r = registry();
            for (int j = 0; j < kSlots; ++j)
            {
                PeerCache& c = cache[j];
                c.present = false;
                const Slot& s = r.slot[j];
                if (j == self || s.used.load (std::memory_order_acquire) != 1) { c.idle = 1 << 20; continue; }
                const uint32_t g = s.gen.load (std::memory_order_acquire);
                if (g != c.gen) { c = PeerCache{}; c.gen = g; }
                if (s.group.load (std::memory_order_relaxed) != group || s.master.load (std::memory_order_relaxed) != 0
                    || s.frameSize.load (std::memory_order_relaxed) != F || s.srHz.load (std::memory_order_relaxed) != srHz)
                    continue;
                const long long ser = s.serial.load (std::memory_order_acquire);
                if (ser != c.lastSerial) { c.lastSerial = ser; c.idle = 0; }
                else if (c.idle < (1 << 20)) ++c.idle;
                if (c.idle > kStaleFrames || ser <= 0) continue;

                bool got = false;
                float* h = &hold[(size_t) (j * F)];
                if (exact && s.clockValid.load (std::memory_order_relaxed) != 0)
                    got = readFrame (j, tag, F, tmp.data());
                else
                {
                    const long long ht = s.headTag.load (std::memory_order_acquire);
                    if (ht != c.lastTag) { got = readFrame (j, ht, F, tmp.data()); if (got) c.lastTag = ht; }
                }
                if (got)
                {
                    std::memcpy (h, tmp.data(), sizeof (float) * (size_t) F);
                    c.holdAge = 0;
                }
                else if (c.holdAge < kHoldFrames) { ++c.holdAge; complete = false; }
                else continue;
                for (int i = 0; i < F; ++i) acc[(size_t) i] += (long long) ((double) h[i] * kQ);
                c.present = true;
                ++n;
            }
            for (int i = 0; i < F; ++i) out[i] = (double) acc[(size_t) i] * kIQ;
            return n;
        }

        bool present (int j) const { return cache[j].present; }

    private:
        int F = 256;
        PeerCache cache[kSlots];
        std::vector<float> hold, tmp;
        std::vector<long long> acc;
    };

    //==========================================================================
    // A local ring of frames by tag (this instance's own input and its sidechain).
    class FrameStore
    {
    public:
        static constexpr int kFrames = 32;   // power of two, > kLag + the align reach
        void prepare (int frameSize) { F = frameSize; data.assign ((size_t) (kFrames * F), 0.0f); for (auto& t : tags) t = -1000000; }
        void reset() { std::fill (data.begin(), data.end(), 0.0f); for (auto& t : tags) t = -1000000; }
        void put (long long tag, const float* w)
        {
            const int k = (int) (((tag % kFrames) + kFrames) % kFrames);
            std::memcpy (&data[(size_t) (k * F)], w, sizeof (float) * (size_t) F);
            tags[k] = tag;
        }
        const float* get (long long tag) const
        {
            const int k = (int) (((tag % kFrames) + kFrames) % kFrames);
            return tags[k] == tag ? &data[(size_t) (k * F)] : nullptr;
        }
        // one sample at timeline sample t (0 if its frame is not stored)
        float at (long long t, int shift) const
        {
            const long long tag = t >> shift;
            const float* f = get (tag);
            return f != nullptr ? f[t - (tag << shift)] : 0.0f;
        }
    private:
        int F = 256;
        std::vector<float> data;
        long long tags[kFrames] {};
    };
}
}
