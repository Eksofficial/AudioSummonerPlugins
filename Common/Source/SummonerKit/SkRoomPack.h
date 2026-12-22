#pragma once

// The record of the live room link (SkRoomLink.h) without JUCE, so it can be tested offline: the shared record, packing a room into 20
// floats, and the sequence lock with SEVERAL writers (Masonry, Hollow and Atlas may sit in different processes, so two can publish at once).
// The layout is the one the file has always had; an older binary reads and writes the same file (its lock is the same odd / even counter).

#include "SkRoom.h"
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace sk::roompack
{
    constexpr uint32_t kMagic = 0x4d4f4f52u;   // "ROOM"
    constexpr int kFloats = 20;

    struct Shared
    {
        std::atomic<uint32_t> magic;
        std::atomic<uint32_t> seq;
        std::atomic<int64_t> beat;
        uint64_t writer;
        int32_t version, pad;
        float v[kFloats];
    };

    // a float from the file (any bits at all) as an int: NaN, inf and out-of-range become 0 / the ends instead of an unspecified conversion
    inline int toInt (float f, int def = 0)
    {
        if (! std::isfinite (f)) return def;
        return (int) std::lround (std::fmax (-1.0e9f, std::fmin (1.0e9f, f)));
    }

    inline void pack (const sk::room::RoomData& r, float* v)
    {
        int k = 0;
        v[k++] = r.w; v[k++] = r.d; v[k++] = r.h; v[k++] = r.srcX; v[k++] = r.srcY; v[k++] = r.srcZ; v[k++] = r.lisX; v[k++] = r.lisY; v[k++] = r.lisZ;
        v[k++] = r.sizeScale; v[k++] = (float) r.seed;
        for (int i = 0; i < 6; ++i) v[k++] = (float) r.material[i];
        v[k++] = r.occupancy; v[k++] = r.openness; v[k++] = 0.0f;
    }
    inline void unpack (const float* v, sk::room::RoomData& r)
    {
        int k = 0;
        r.w = v[k++]; r.d = v[k++]; r.h = v[k++]; r.srcX = v[k++]; r.srcY = v[k++]; r.srcZ = v[k++]; r.lisX = v[k++]; r.lisY = v[k++]; r.lisZ = v[k++];
        r.sizeScale = v[k++]; r.seed = toInt (v[k++], 1);
        for (int i = 0; i < 6; ++i) r.material[i] = toInt (v[k++]);
        r.occupancy = v[k++]; r.openness = v[k++];
        sk::room::clamp (r);
    }
    inline bool same (const sk::room::RoomData& a, const sk::room::RoomData& b)
    {
        float x[kFloats], y[kFloats]; pack (a, x); pack (b, y);
        for (int i = 0; i < kFloats; ++i) if (std::abs (x[i] - y[i]) > 0.01f) return false;
        return true;
    }

    // read the record: false when a writer is in the middle of it for four tries
    inline bool readLocked (const Shared& sh, float* v, uint64_t& writer, int32_t& ver, int64_t* beat = nullptr)
    {
        for (int t = 0; t < 4; ++t)
        {
            const uint32_t a = sh.seq.load (std::memory_order_acquire);
            if (a & 1u) continue;
            std::memcpy (v, sh.v, sizeof (float) * kFloats); ver = sh.version; writer = sh.writer; if (beat != nullptr) *beat = sh.beat.load();
            std::atomic_thread_fence (std::memory_order_acquire);
            if (sh.seq.load (std::memory_order_relaxed) == a) return true;
        }
        return false;
    }

    // write the record. The counter is taken with a compare-and-swap, so two writers (two processes) can never interleave: the one that loses
    // gives up (false) and tries again on its next tick. An odd counter is a writer in the middle of it; if its heartbeat is stale it died
    // there, and the lock is taken over. alive (beat) says whether a heartbeat is fresh.
    template <class Alive> bool writeLocked (Shared& sh, uint64_t id, const float* v, int64_t now, Alive alive)
    {
        uint32_t s = sh.seq.load (std::memory_order_acquire);
        uint32_t next;
        if (s & 1u)
        {
            if (alive (sh.beat.load())) return false;   // someone is writing right now
            next = s + 2;                                  // a dead writer's: stay odd while we write, even when done
        }
        else next = s + 1;
        if (! sh.seq.compare_exchange_strong (s, next, std::memory_order_acq_rel)) return false;
        sh.version = sh.version + 1; sh.writer = id; std::memcpy (sh.v, v, sizeof (float) * kFloats); sh.beat.store (now);
        sh.seq.store (next + 1, std::memory_order_release);
        return true;
    }
}
