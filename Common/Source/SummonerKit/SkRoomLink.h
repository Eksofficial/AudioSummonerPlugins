#pragma once

// Opt-in, JUCE: the live room link between Masonry, Hollow and Atlas.
//
// Every linked instance on the computer shares one room (size, positions, materials, seed, occupancy, openings): change it in one, the
// others follow within a tenth of a second. It replaces the SAVE ROOM / LOAD ROOM / USE LAST ROOM buttons. A LINKED / UNLINKED button in
// each window turns it off for that instance (the choice is saved with the session; new instances start linked and join the room the
// others are in, if any are alive).
//
// The room lives in a memory-mapped file (Audio Summoner/Link/room-1.bin in the user's application data) that every plugin binary maps, so
// it works across binaries and across the processes of a host. One sequence-locked record: a version, the writer's id, a heartbeat (a
// room is "alive" while someone has ticked in the last 3 s), the room as 20 floats. An instance publishes when its own room has changed
// since it last synced; it applies when the version is newer and someone else wrote it. Last writer wins. Message thread only (a 10 Hz timer).
//
// Each plugin gives two callbacks: read (fill the fields the plugin owns from its parameters; the rest arrive pre-filled with the shared
// room, so a plugin that has no occupancy leaves it alone) and apply (set its parameters from a room, as one undo step).

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <cmath>
#include <functional>
#include <memory>
#include "SkLink.h"
#include "SkRoom.h"

namespace sk::roomlink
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

    inline juce::File roomFile (int fileId = 1)
    {
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile ("Audio Summoner").getChildFile ("Link").getChildFile ("room-" + juce::String (fileId) + ".bin");
    }

    // fileId 1: Masonry, Hollow and Atlas; 2: their version B (so the two sets never share a room)
    inline Shared* mapShared (int fileId = 1)
    {
        static juce::CriticalSection cs;
        static std::unique_ptr<juce::MemoryMappedFile> mm[4];
        static Shared* shared[4] = {};
        static bool tried[4] = {};
        const int k = fileId & 3;
        const juce::ScopedLock sl (cs);
        if (tried[k]) return shared[k];
        tried[k] = true;
        const auto f = roomFile (fileId);
        f.getParentDirectory().createDirectory();
        const auto need = (juce::int64) sizeof (Shared);
        if (f.getSize() < need)
        {
            juce::FileOutputStream os (f);
            if (os.openedOk()) { os.writeRepeatedByte (0, (size_t) (need - f.getSize())); os.flush(); }
        }
        auto m = std::make_unique<juce::MemoryMappedFile> (f, juce::MemoryMappedFile::readWrite, false);
        if (m->getData() == nullptr || (juce::int64) m->getSize() < need) return nullptr;
        auto* s = static_cast<Shared*> (m->getData());
        uint32_t zero = 0;
        s->magic.compare_exchange_strong (zero, kMagic);
        mm[k] = std::move (m); shared[k] = s;
        return s;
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
        r.sizeScale = v[k++]; r.seed = (int) std::lround (v[k++]);
        for (int i = 0; i < 6; ++i) r.material[i] = (int) std::lround (v[k++]);
        r.occupancy = v[k++]; r.openness = v[k++];
        sk::room::clamp (r);
    }
    inline bool same (const sk::room::RoomData& a, const sk::room::RoomData& b)
    {
        float x[kFloats], y[kFloats]; pack (a, x); pack (b, y);
        for (int i = 0; i < kFloats; ++i) if (std::abs (x[i] - y[i]) > 0.01f) return false;
        return true;
    }

    class Side : private juce::Timer
    {
    public:
        using Read = std::function<void (sk::room::RoomData&)>;
        using Apply = std::function<void (const sk::room::RoomData&)>;

        Side (juce::ValueTree& stateTree, Read r, Apply a, int roomFileId = 1, bool defaultLinked = true) : state (stateTree), read (std::move (r)), apply (std::move (a)), fileId (roomFileId), defaultOn (defaultLinked), id (sk::link::nowUs() ^ (uint64_t) juce::Random::getSystemRandom().nextInt64() | 1u)
        {
            startTimerHz (10);
        }
        ~Side() override { stopTimer(); }

        bool linked() const { return (bool) state.getProperty ("roomLink", defaultOn); }
        void setLinked (bool on)
        {
            state.setProperty ("roomLink", on, nullptr);
            if (on) joining = true;   // joining again takes the room the others are in
        }

    private:
        void timerCallback() override
        {
            if (! linked()) { joining = true; return; }
            auto* sh = mapShared (fileId);
            if (sh == nullptr) return;
            const int64_t now = sk::link::nowUs();

            float v[kFloats]; int32_t ver = 0; uint64_t writer = 0; int64_t beat = 0;
            const bool ok = sk::link::seqRead (sh->seq, [&] { std::memcpy (v, sh->v, sizeof v); ver = sh->version; writer = sh->writer; beat = sh->beat.load(); });
            sk::room::RoomData shared; if (ok) unpack (v, shared);
            const bool alive = ok && ver > 0 && sk::link::fresh (beat, now);

            sk::room::RoomData cur = ok && ver > 0 ? shared : lastSync;
            read (cur);
            if (joining)
            {
                joining = false;
                if (alive) { apply (shared); lastSync = shared; lastVersion = ver; sh->beat.store (now); return; }
                publish (*sh, cur, now); return;
            }
            if (ok && ver != lastVersion && writer != id && ver > 0)
            {
                apply (shared); lastSync = shared; lastVersion = ver; sh->beat.store (now); return;
            }
            if (! same (cur, lastSync)) publish (*sh, cur, now);
            else sh->beat.store (now);
        }

        void publish (Shared& sh, const sk::room::RoomData& r, int64_t now)
        {
            float v[kFloats]; pack (r, v);
            int32_t ver = 0;
            sk::link::seqWrite (sh.seq, [&] { ver = sh.version + 1; sh.version = ver; sh.writer = id; std::memcpy (sh.v, v, sizeof v); sh.beat.store (now); });
            lastSync = r; lastVersion = ver;
        }

        juce::ValueTree& state;
        Read read;
        Apply apply;
        int fileId;
        bool defaultOn = true;   // a state with no saved choice: linked (Masonry, Hollow) or not (Atlas: a scene is a whole map, a peer's room would overwrite Room 1)
        uint64_t id;
        bool joining = true;
        int32_t lastVersion = 0;
        sk::room::RoomData lastSync;
    };
}
