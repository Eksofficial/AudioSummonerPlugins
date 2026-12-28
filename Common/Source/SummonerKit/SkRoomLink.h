#pragma once

// Opt-in, JUCE: the live room link between Masonry, Hollow and Atlas.
//
// Every linked instance on the computer shares one room (size, positions, materials, seed, occupancy, openings): change it in one, the
// others follow within a tenth of a second. It replaces the SAVE ROOM / LOAD ROOM / USE LAST ROOM buttons. A LINKED / UNLINKED button in
// each window turns it off for that instance (the choice is saved with the session; new instances start linked and join the room the
// others are in, if any are alive).
//
// Eight rooms (2026-12-22): an instance is in Room 1 unless it is put in another one, so two places in one project (a tavern and the street
// outside) each keep their own room. The choice is saved with the session, as is "Share Positions": off, an instance follows the size, walls and
// seed but keeps its own source and listener (two voices in one room).
//
// A saved room is safe: an instance whose state has just been loaded never takes over a room that is in use and never loses its own. If its room is
// in use with other numbers, it waits a few seconds (a project that was just closed still looks alive that long), then joins the room that has
// the same numbers, or takes a free one, or, with all eight in use, goes unlinked.
//
// Each room lives in a memory-mapped file (Audio Summoner/Link/room-1.bin and so on in the user's application data) that every plugin binary maps, so
// it works across binaries and across the processes of a host. One sequence-locked record: a version, the writer's id, a heartbeat (a
// room is "alive" while someone has ticked in the last 3 s), the room as 20 floats. An instance publishes when its own room has changed
// since it last synced; it applies when the version is newer and someone else wrote it. Last writer wins. Message thread only (a 10 Hz timer).
// Writers take the lock with a compare-and-swap and give way when somebody was faster; a lock left behind by a crash is released after a second.
//
// Each plugin gives two callbacks: read (fill the fields the plugin owns from its parameters; the rest arrive pre-filled with the shared
// room, so a plugin that has no occupancy leaves it alone) and apply (set its parameters from a room, without an undo step: it is somebody else's edit).

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <cstring>
#include <cmath>
#include <functional>
#include <memory>
#include "SkLink.h"
#include "SkRoom.h"
#include "SkRoomLevel.h"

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
        int32_t version;
        std::atomic<int32_t> level;   // how loud Masonry's Room is (SkRoomLevel.h); it was a spare word, 0, before 2026-12-28
        float v[kFloats];
    };

    inline juce::File roomFile (int fileId = 1)   // (room g > 1 of a set: 10 x set + g)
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
        static std::unique_ptr<juce::MemoryMappedFile> mm[32];
        static Shared* shared[32] = {};
        static bool tried[32] = {};
        const int k = fileId & 31;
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
        v[k++] = r.occupancy; v[k++] = r.openness; v[k++] = r.distScale;
    }
    inline void unpack (const float* v, sk::room::RoomData& r)
    {
        int k = 0;
        r.w = v[k++]; r.d = v[k++]; r.h = v[k++]; r.srcX = v[k++]; r.srcY = v[k++]; r.srcZ = v[k++]; r.lisX = v[k++]; r.lisY = v[k++]; r.lisZ = v[k++];
        r.sizeScale = v[k++]; r.seed = (int) std::lround (v[k++]);
        for (int i = 0; i < 6; ++i) r.material[i] = (int) std::lround (v[k++]);
        r.occupancy = v[k++]; r.openness = v[k++];
        r.distScale = v[k] > 0.0f ? v[k] : 1.0f;   // (0: written by a version before 2026-12-22)
        sk::room::clamp (r);
    }
    inline bool same (const sk::room::RoomData& a, const sk::room::RoomData& b, float tol = 0.004f)   // (the parameters step by 0.01)
    {
        float x[kFloats], y[kFloats]; pack (a, x); pack (b, y);
        for (int i = 0; i < kFloats; ++i) if (std::abs (x[i] - y[i]) > tol) return false;
        return true;
    }

    // the same place, whatever its people, openings and Distance (which some of the plugins do not have, so they cannot vouch for them)
    inline bool samePlace (sk::room::RoomData a, const sk::room::RoomData& b, float tol)
    {
        a.occupancy = b.occupancy; a.openness = b.openness; a.distScale = b.distScale;
        return same (a, b, tol);
    }

    constexpr int kRooms = 8;

    class Side : private juce::Timer, private juce::ValueTree::Listener
    {
    public:
        using Read = std::function<void (sk::room::RoomData&)>;
        using Apply = std::function<void (const sk::room::RoomData&)>;

        Side (juce::ValueTree& stateTree, Read r, Apply a, int roomFileId = 1, bool defaultLinked = true) : state (stateTree), read (std::move (r)), apply (std::move (a)), fileId (roomFileId), defaultOn (defaultLinked), id (sk::link::nowUs() ^ (uint64_t) juce::Random::getSystemRandom().nextInt64() | 1u), born (sk::link::nowUs())
        {
            state.addListener (this);
            startTimerHz (10);
        }
        ~Side() override { stopTimer(); state.removeListener (this); }

        bool linked() const { return (bool) state.getProperty ("roomLink", defaultOn); }
        void setLinked (bool on)
        {
            state.setProperty ("roomLink", on, nullptr);
            if (on) joining = true;   // joining again takes the room the others are in
        }

        int room() const { return juce::jlimit (1, kRooms, (int) state.getProperty ("roomLinkRoom", 1)); }
        void setRoom (int g) { state.setProperty ("roomLinkRoom", juce::jlimit (1, kRooms, g), nullptr); setLinked (true); }

        // off: the source and the listener stay this instance's own
        bool sharesPositions() const { return (bool) state.getProperty ("roomLinkPos", true); }
        void setSharesPositions (bool on) { state.setProperty ("roomLinkPos", on, nullptr); if (on) joining = true; }

        // what the link button says
        juce::String label() const { return ! linked() ? juce::String ("UNLINKED") : room() == 1 ? juce::String ("LINKED") : "LINKED " + juce::String (room()); }

        // the menu of the link button, and what a pick from it does
        juce::PopupMenu menu()
        {
            juce::PopupMenu m;
            m.addItem (1, "Unlinked", true, ! linked());
            m.addSeparator();
            for (int g = 1; g <= kRooms; ++g)
            {
                Seen in;
                juce::String t = "Room " + juce::String (g);
                if (look (g, in) == Look::ok && in.alive)
                    t << "  -  " << juce::String (in.r.w * in.r.sizeScale, 1) << " x " << juce::String (in.r.d * in.r.sizeScale, 1) << " x " << juce::String (in.r.h * in.r.sizeScale, 1) << " m";
                else t << "  -  free";
                m.addItem (10 + g, t, true, linked() && room() == g);
            }
            m.addSeparator();
            m.addItem (2, "Share source and listener positions", linked(), sharesPositions());
            return m;
        }
        void pick (int item)
        {
            if (item == 1) setLinked (false);
            else if (item == 2) setSharesPositions (! sharesPositions());
            else if (item > 10 && item <= 10 + kRooms) setRoom (item - 10);
        }

        void tickForTest() { timerCallback(); }

        // Opt-in, set right after the constructor: Masonry says how loud its Room is, Hollow hears it (SkRoomLevel.h). Not part of the room itself:
        // a different level never makes two rooms different.
        std::function<int()> levelToSay;
        std::function<void (int)> levelHeard;

    private:
        struct Seen { sk::room::RoomData r; int32_t ver = 0; uint64_t writer = 0; bool alive = false; };
        enum class Look { ok, busy, none };

        int fileOf (int g) const { return g == 1 ? fileId : 10 * fileId + g; }

        Look look (int g, Seen& o)
        {
            auto* sh = mapShared (fileOf (g));
            if (sh == nullptr) return Look::none;
            float v[kFloats]; int64_t beat = 0;
            if (! sk::link::seqRead (sh->seq, [&] { std::memcpy (v, sh->v, sizeof v); o.ver = sh->version; o.writer = sh->writer; beat = sh->beat.load(); })) return Look::busy;
            if (o.ver > 0) unpack (v, o.r);
            o.alive = o.ver > 0 && sk::link::fresh (beat, sk::link::nowUs());
            return Look::ok;
        }

        // a loaded state (any thread: the timer picks it up)
        void valueTreeRedirected (juce::ValueTree&) override { restored.store (true); }

        // this instance's room, with what it does not own (or does not share) taken from `base`
        sk::room::RoomData own (const sk::room::RoomData& base)
        {
            auto r = base;
            read (r);
            if (! sharesPositions()) { r.srcX = base.srcX; r.srcY = base.srcY; r.srcZ = base.srcZ; r.lisX = base.lisX; r.lisY = base.lisY; r.lisZ = base.lisZ; r.distScale = base.distScale; }
            sk::room::clamp (r);
            return r;
        }

        // The room is saved with the session as this instance last saw it, so the fields it does not own (Masonry has no occupancy) survive a reload.
        void synchronised (const sk::room::RoomData& r, int32_t ver)
        {
            lastSync = r; lastVersion = ver;
            state.setProperty ("roomLinkLast", juce::String (sk::room::toText (r)), nullptr);
        }
        // nobody is in the room: what to fill in for the fields this instance does not own (never what a room of last week left in the file)
        sk::room::RoomData asleep()
        {
            auto r = lastSync;
            if (guard || ! synced)
            {
                r = {};
                if (! sk::room::fromText (state.getProperty ("roomLinkLast").toString().toStdString(), r)) read (r);
            }
            return r;
        }

        void take (Shared& sh, const Seen& in)
        {
            auto r = in.r;
            if (! sharesPositions())
            {
                auto mine = r; read (mine);
                r.srcX = mine.srcX; r.srcY = mine.srcY; r.srcZ = mine.srcZ; r.lisX = mine.lisX; r.lisY = mine.lisY; r.lisZ = mine.lisZ; r.distScale = mine.distScale;
                sk::room::clamp (r);
            }
            apply (r);
            synchronised (own (in.r), in.ver);   // what the parameters made of it (their steps and ranges), so taking a room never sends one back
            sh.beat.store (sk::link::nowUs());
        }

        void timerCallback() override
        {
            follow();
            if (joining || ! synced || ! linked()) { teller.left(); return; }
            auto* sh = levelToSay || levelHeard ? mapShared (fileOf (inRoom)) : nullptr;
            if (sh == nullptr) return;
            const int64_t now = sk::link::nowUs();
            if (levelToSay) teller.tell (sh->level, inRoom, levelToSay(), now);
            if (levelHeard) if (const int l = sk::room::levelSaid (sh->level.load(), now); l >= 0) levelHeard (l);
        }

        void follow()
        {
            if (restored.exchange (false) && (! synced || sk::link::nowUs() - born < 10000000)) { guard = true; joining = true; holdSince = 0; }   // (later than that it is the host's undo or a preset: an edit like any other)
            if (! linked()) { joining = true; guard = false; synced = false; return; }
            const int g = room();
            if (g != inRoom) { inRoom = g; joining = true; stuckSeq = 0; }
            auto* sh = mapShared (fileOf (g));
            if (sh == nullptr) return;

            Seen in;
            if (look (g, in) != Look::ok) { unstick (*sh); return; }   // somebody is writing: the next tick reads it
            stuckSeq = 0;
            const int64_t now = sk::link::nowUs();
            const auto cur = own (in.alive ? in.r : asleep());

            if (joining)
            {
                if (in.alive && ! same (cur, in.r) && ! (guard && samePlace (cur, in.r, 0.02f)))
                {
                    if (guard)
                    {
                        if (holdSince == 0) holdSince = now;
                        if (now - holdSince >= 3500000) settle();
                        return;
                    }
                    take (*sh, in);
                }
                else if (in.alive && same (cur, in.r)) { synchronised (cur, in.ver); sh->beat.store (now); }
                else if (! publish (*sh, cur, in.ver)) return;
                joining = guard = false; synced = true;
                return;
            }
            if (in.ver != lastVersion && in.writer != id && in.ver > 0) { take (*sh, in); return; }
            if (! same (cur, lastSync)) publish (*sh, cur, in.ver);
            else sh->beat.store (now);
        }

        // the room this state was saved in is in use with other numbers: the one with the same numbers, else a free one, else none
        void settle()
        {
            int freeRoom = 0;
            for (int g = 1; g <= kRooms; ++g)
            {
                Seen in;
                if (g == inRoom || look (g, in) != Look::ok) continue;
                if (in.alive && samePlace (own (in.r), in.r, 0.02f)) { setRoom (g); return; }
                if (! in.alive && freeRoom == 0) freeRoom = g;
            }
            if (freeRoom > 0) setRoom (freeRoom); else setLinked (false);
        }

        // false: somebody else holds the lock or was faster; the next tick sees their room first
        bool publish (Shared& sh, const sk::room::RoomData& r, int32_t seenVersion)
        {
            uint32_t s = sh.seq.load (std::memory_order_acquire);
            if ((s & 1u) != 0 || ! sh.seq.compare_exchange_strong (s, s + 1, std::memory_order_acq_rel)) return false;
            std::atomic_thread_fence (std::memory_order_release);
            const bool mine = sh.version == seenVersion;
            if (mine)
            {
                float v[kFloats]; pack (r, v);
                sh.version = seenVersion == INT32_MAX ? 1 : seenVersion + 1;
                sh.writer = id;
                std::memcpy (sh.v, v, sizeof v);
                sh.beat.store (sk::link::nowUs());
                synchronised (r, sh.version);
            }
            std::atomic_thread_fence (std::memory_order_release);
            sh.seq.store (s + 2, std::memory_order_release);
            return mine;
        }

        // a writer that crashed left the lock odd: after a second of the same odd number, release it
        void unstick (Shared& sh)
        {
            uint32_t s = sh.seq.load();
            if ((s & 1u) == 0) { stuckSeq = 0; return; }
            const int64_t now = sk::link::nowUs();
            if (s != stuckSeq) { stuckSeq = s; stuckSince = now; return; }
            if (now - stuckSince > 1000000) { sh.seq.compare_exchange_strong (s, s + 1); stuckSeq = 0; }
        }

        juce::ValueTree& state;
        Read read;
        Apply apply;
        int fileId;
        bool defaultOn = true;   // a state with no saved choice: linked (Masonry, Hollow) or not (Atlas: a scene is a whole map, a peer's room would overwrite Room 1)
        uint64_t id;
        int64_t born, holdSince = 0, stuckSince = 0;
        uint32_t stuckSeq = 0;
        std::atomic<bool> restored { false };
        bool joining = true, guard = false, synced = false;
        int inRoom = 0;
        int32_t lastVersion = 0;
        sk::room::RoomData lastSync;
        sk::room::LevelTeller teller;
    };
}
