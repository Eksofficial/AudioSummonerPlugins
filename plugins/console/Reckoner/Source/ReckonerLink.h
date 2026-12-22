#pragma once

// Reckoner's Carve link (plain C++, no JUCE): eight channels, each holding the level of eight bands, in a small block of memory shared by every instance
// on the computer (a file in the temporary folder, mapped; on Windows a named mapping). An instance on Send writes its bands to a channel about fifty
// times a second; an instance on Receive reads the same channel. A channel nobody has written for half a second counts as empty.
// A separate block from the Summoner Link (SkLink.h): that one is untouched.

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <atomic>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>

#if defined (_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX                                  // windows.h would turn std::min / std::max into macros
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 #undef near                                      // windows.h defines near and far as empty macros: a variable named near would vanish
 #undef far
#else
 #include <fcntl.h>
 #include <sys/mman.h>
 #include <sys/stat.h>
 #include <unistd.h>
#endif

namespace rkn
{
    class Link
    {
    public:
        static constexpr int kChannels = 8, kBands = 8;
        struct Slot { volatile uint64_t stamp; float bands[kBands]; uint32_t pad[6]; };      // 64 bytes
        static_assert (sizeof (Slot) == 64, "slot size");

        Link() { open(); }
        ~Link() { close(); }
        Link (const Link&) = delete; Link& operator= (const Link&) = delete;

        // one mapping for every engine in this process. Engines share it, so replacing an engine by its clean copy on the audio thread never closes the file there.
        static std::shared_ptr<Link> shared()
        {
            static std::mutex m; static std::weak_ptr<Link> w;
            const std::lock_guard<std::mutex> l (m);
            auto s = w.lock(); if (! s || ! s->ok()) { s = std::make_shared<Link>(); w = s; }
            return s;
        }

        bool ok() const { return mem != nullptr; }
        static uint64_t nowMs() { return (uint64_t) std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::system_clock::now().time_since_epoch()).count(); }

        void write (int channel, const float* bands)
        {
            if (mem == nullptr || channel < 0 || channel >= kChannels) return;
            Slot& s = mem[channel];
            std::memcpy (const_cast<float*> (s.bands), bands, sizeof (float) * kBands);
            std::atomic_thread_fence (std::memory_order_release);
            s.stamp = nowMs();
        }
        // false when the channel is empty (nobody has written it for half a second)
        bool read (int channel, float* bands, uint64_t* ageMs = nullptr) const
        {
            if (mem == nullptr || channel < 0 || channel >= kChannels) return false;
            const Slot& s = mem[channel];
            const uint64_t st = s.stamp, now = nowMs();
            if (st == 0 || now < st || now - st > 500) return false;
            std::atomic_thread_fence (std::memory_order_acquire);
            std::memcpy (bands, const_cast<const float*> (s.bands), sizeof (float) * kBands);
            if (ageMs) *ageMs = now - st;
            return true;
        }
        void clear (int channel) { if (mem != nullptr && channel >= 0 && channel < kChannels) mem[channel].stamp = 0; }

    private:
        static std::string path()
        {
            const char* t = std::getenv ("TMPDIR");
            std::string d = t != nullptr && *t ? t : "/tmp";
            if (d.back() != '/') d += '/';
            return d + "audiosummoner-reckoner-carve-1.bus";
        }
        void open()
        {
            const size_t size = sizeof (Slot) * kChannels;
           #if defined (_WIN32)
            hMap = CreateFileMappingA (INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, (DWORD) size, "Local\\AudioSummonerReckonerCarve1");
            if (hMap == nullptr) return;
            mem = static_cast<Slot*> (MapViewOfFile (hMap, FILE_MAP_ALL_ACCESS, 0, 0, size));
           #else
            fd = ::open (path().c_str(), O_RDWR | O_CREAT, 0666);
            if (fd < 0) return;
            if (ftruncate (fd, (off_t) size) != 0) { ::close (fd); fd = -1; return; }
            void* p = mmap (nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
            mem = p == MAP_FAILED ? nullptr : static_cast<Slot*> (p);
           #endif
        }
        void close()
        {
           #if defined (_WIN32)
            if (mem != nullptr) UnmapViewOfFile (mem);
            if (hMap != nullptr) CloseHandle (hMap);
            hMap = nullptr;
           #else
            if (mem != nullptr) munmap (mem, sizeof (Slot) * kChannels);
            if (fd >= 0) ::close (fd);
            fd = -1;
           #endif
            mem = nullptr;
        }
        Slot* mem = nullptr;
       #if defined (_WIN32)
        HANDLE hMap = nullptr;
       #else
        int fd = -1;
       #endif
    };
}
