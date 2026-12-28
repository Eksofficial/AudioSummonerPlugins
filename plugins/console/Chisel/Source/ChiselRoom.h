#pragma once

// Make room (1.29.0, plain C++, no JUCE): every Chisel on the computer says how loud its eight bands are, under its own id and its track's name, in a small
// block of memory they share. A Chisel that makes room picks the others from that list by name: no Send, no channel letter.
//   RoomBoard   the shared block: 64 places, each with an id, a name, the bands and two clocks (the window thread's and the audio thread's).
//   RoomClient  one Chisel's side. beat() runs on the message thread a few times a second (it holds the place, writes the name and finds the partners);
//               publish() and read() run on the audio thread: no locks, no allocation, nothing that waits.
// The letters of before (ChiselLink.h) are a separate block and work as they did.

#include "ChiselLink.h"
#include <array>
#include <vector>

namespace rkn
{
    class RoomBoard
    {
    public:
        static constexpr int kPlaces = 64, kBands = 8, kName = 48;
        static constexpr int64_t kGone = 5000, kQuiet = 500;                     // ms: a place nobody held for 5 s is free; bands older than half a second do not count
        struct Place
        {
            std::atomic<uint64_t> id;                                            // 0 = free
            std::atomic<uint64_t> origin;                                        // the id its session asked for, when another live Chisel already had it (the project opened twice, a copied track)
            std::atomic<int64_t> held, played;                                   // ms: the last beat() and the last publish()
            std::atomic<uint32_t> nameSeq, pad;
            char name[kName];
            std::atomic<float> bands[kBands];
        };
        static_assert (sizeof (Place) == 120, "the size is the same in every build");
        static_assert (std::atomic<uint64_t>::is_always_lock_free && std::atomic<float>::is_always_lock_free, "shared between processes");

        RoomBoard() { open(); }
        ~RoomBoard() { close(); }
        RoomBoard (const RoomBoard&) = delete; RoomBoard& operator= (const RoomBoard&) = delete;
        static std::shared_ptr<RoomBoard> shared()                               // one mapping for every Chisel in this process
        {
            static std::mutex m; static std::weak_ptr<RoomBoard> w;
            const std::lock_guard<std::mutex> l (m);
            auto s = w.lock(); if (! s || ! s->ok()) { s = std::make_shared<RoomBoard>(); w = s; }
            return s;
        }
        bool ok() const { return mem != nullptr; }
        static int64_t nowMs() { return (int64_t) Link::nowMs(); }

        bool held (int i, int64_t now) const { const auto t = mem[i].held.load(); return mem[i].id.load() != 0 && t <= now + 1000 && now - t < kGone; }
        int find (uint64_t id, int64_t now) const
        {
            if (mem == nullptr || id == 0) return -1;
            for (int i = 0; i < kPlaces; ++i) if (mem[i].id.load() == id && held (i, now)) return i;
            return -1;
        }
        // take a place (message thread); -1 when all 64 are held
        int claim (uint64_t id, int64_t now)
        {
            if (mem == nullptr || id == 0) return -1;
            for (int i = 0; i < kPlaces; ++i)
            {
                uint64_t was = mem[i].id.load();
                if (was != 0 && held (i, now)) continue;
                if (! mem[i].id.compare_exchange_strong (was, id)) continue;
                mem[i].held.store (now); mem[i].played.store (0); mem[i].origin.store (0);
                return i;
            }
            return -1;
        }
        void release (int i, uint64_t id) { if (mem != nullptr && i >= 0) { uint64_t mine = id; mem[i].id.compare_exchange_strong (mine, 0); } }
        void setName (int i, const std::string& n)
        {
            auto& p = mem[i]; p.nameSeq.fetch_add (1);                           // odd while it is being written
            std::memset (p.name, 0, sizeof p.name); std::memcpy (p.name, n.data(), std::min (n.size(), (size_t) kName - 1));
            p.nameSeq.fetch_add (1);
        }
        std::string name (int i) const
        {
            char b[kName];
            for (int t = 0; t < 4; ++t)
            {
                const auto a = mem[i].nameSeq.load(); std::memcpy (b, mem[i].name, sizeof b);
                std::atomic_thread_fence (std::memory_order_acquire);
                if ((a & 1) == 0 && a == mem[i].nameSeq.load()) break;
            }
            b[kName - 1] = 0; return b;
        }
        Place* mem = nullptr;

    private:
        void open()
        {
            const size_t size = sizeof (Place) * kPlaces;
           #if defined (_WIN32)
            hMap = CreateFileMappingA (INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, (DWORD) size, "Local\\AudioSummonerChiselRoom1");
            if (hMap == nullptr) return;
            mem = static_cast<Place*> (MapViewOfFile (hMap, FILE_MAP_ALL_ACCESS, 0, 0, size));
           #else
            const char* t = std::getenv ("TMPDIR"); std::string d = t != nullptr && *t ? t : "/tmp"; if (d.back() != '/') d += '/';
            fd = ::open ((d + "audiosummoner-chisel-room-1.bus").c_str(), O_RDWR | O_CREAT, 0666);
            if (fd < 0) return;
            if (ftruncate (fd, (off_t) size) != 0) { ::close (fd); fd = -1; return; }
            void* p = mmap (nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
            mem = p == MAP_FAILED ? nullptr : static_cast<Place*> (p);
           #endif
        }
        void close()
        {
           #if defined (_WIN32)
            if (mem != nullptr) UnmapViewOfFile (mem);
            if (hMap != nullptr) CloseHandle (hMap);
           #else
            if (mem != nullptr) munmap (mem, sizeof (Place) * kPlaces);
            if (fd >= 0) ::close (fd);
           #endif
            mem = nullptr;
        }
       #if defined (_WIN32)
        HANDLE hMap = nullptr;
       #else
        int fd = -1;
       #endif
    };

    class RoomClient
    {
    public:
        static constexpr int kPartners = 3;
        struct Partner { uint64_t id = 0; std::string name; };                   // as the session keeps it: the name is for the window when the track is not there
        struct Other { uint64_t id = 0; std::string name; bool playing = false; };

        ~RoomClient() { if (board) board->release (place.load(), self); }

        // message thread, a few times a second. id: this Chisel's own (the Summoner Link's, saved with the session); origin: the id its session asked for but
        // could not have (0 = it has its own); track: its name (empty when the host gives none)
        void beat (uint64_t id, uint64_t origin, const std::string& track)
        {
            if (! board) board = RoomBoard::shared();
            if (! board->ok() || id == 0) return;
            const auto now = RoomBoard::nowMs();
            int p = place.load();
            if (p >= 0 && (id != self || board->mem[p].id.load() != id)) { place.store (-1); board->release (p, self); p = -1; }
            if (p < 0) { self = id; p = board->claim (id, now); if (p < 0) { resolve (origin, now); return; } said.clear(); board->setName (p, {}); boardRaw.store (board.get()); place.store (p); }
            board->mem[p].held.store (now); board->mem[p].origin.store (origin);
            if (track != said) { said = track; board->setName (p, track); }
            resolve (origin, now);
        }
        // the tracks this one makes room for (message thread; up to three)
        void setPartners (const std::vector<Partner>& p) { want = p; if (want.size() > (size_t) kPartners) want.resize ((size_t) kPartners); chosen.store ((int) want.size()); if (board && board->ok()) resolve (lastOrigin, RoomBoard::nowMs()); }
        const std::string& myName() const { return said; }                       // this track's name as the others see it (message thread)
        const std::vector<Partner>& partners() const { return want; }            // ids and names kept up to date: save these with the session
        bool found (int k) const { return k >= 0 && k < kPartners && at[(size_t) k].load() >= 0; }
        // every other Chisel that is there now, for the list
        std::vector<Other> others() const
        {
            std::vector<Other> out; if (! board || ! board->ok()) return out;
            const auto now = RoomBoard::nowMs();
            for (int i = 0; i < RoomBoard::kPlaces; ++i)
                if (board->held (i, now) && board->mem[i].id.load() != self)
                    out.push_back ({ board->mem[i].id.load(), nameOf (i), now - board->mem[i].played.load() < RoomBoard::kQuiet });
            return out;
        }

        // audio thread
        bool active() const { return chosen.load (std::memory_order_relaxed) > 0; }
        void publish (const double* db)
        {
            const int p = place.load (std::memory_order_acquire); auto* b = boardRaw.load (std::memory_order_relaxed);
            if (p < 0 || b == nullptr) return;
            for (int i = 0; i < RoomBoard::kBands; ++i) b->mem[p].bands[i].store ((float) db[i], std::memory_order_relaxed);
            b->mem[p].played.store (RoomBoard::nowMs(), std::memory_order_release);
        }
        bool read (int k, float* db) const
        {
            const int p = at[(size_t) k].load (std::memory_order_acquire); auto* b = boardRaw.load (std::memory_order_relaxed);
            if (p < 0 || b == nullptr) return false;
            const auto& m = b->mem[p];
            if (m.id.load (std::memory_order_relaxed) != atId[(size_t) k].load (std::memory_order_relaxed)) return false;
            const auto age = RoomBoard::nowMs() - m.played.load (std::memory_order_acquire);
            if (age < 0 || age > RoomBoard::kQuiet) return false;
            for (int i = 0; i < RoomBoard::kBands; ++i) db[i] = m.bands[i].load (std::memory_order_relaxed);
            return true;
        }

    private:
        std::string nameOf (int i) const { auto n = board->name (i); return n.empty() ? "Chisel " + std::to_string (i + 1) : n; }
        void resolve (uint64_t origin, int64_t now)
        {
            lastOrigin = origin; boardRaw.store (board.get());
            for (int k = 0; k < kPartners; ++k)
            {
                int p = -1;
                if (k < (int) want.size())
                {
                    auto& w = want[(size_t) k];
                    // this Chisel is a copy (its project is open twice): its partner is the copy too, when there is one
                    if (origin != 0) for (int i = 0; i < RoomBoard::kPlaces && p < 0; ++i) if (board->held (i, now) && board->mem[i].origin.load() == w.id && w.id != 0 && board->mem[i].id.load() != self) p = i;
                    if (p < 0) p = board->find (w.id, now);
                    if (p >= 0 && board->mem[p].id.load() == self) p = -1;       // never itself
                    if (p >= 0) { w.id = board->mem[p].id.load(); w.name = nameOf (p); atId[(size_t) k].store (w.id); }
                }
                at[(size_t) k].store (p, std::memory_order_release);
            }
        }
        std::shared_ptr<RoomBoard> board; std::atomic<RoomBoard*> boardRaw { nullptr };
        uint64_t self = 0, lastOrigin = 0; std::string said; std::vector<Partner> want;
        std::atomic<int> place { -1 }, chosen { 0 };
        std::array<std::atomic<int>, kPartners> at { { { -1 }, { -1 }, { -1 } } };
        std::array<std::atomic<uint64_t>, kPartners> atId {};
    };
}
