#pragma once

// Colosseum's containers: the sounds the user dropped, what was measured in them, and how one is picked.
// Plain C++ (no JUCE). Three things live here:
//  - Sample: one decoded file, never changed after it is made, with the points the action lines up on (its onset, the
//    loudest moment of its body, where it starts and ends) and the gain that brings it to the common loudness.
//  - Bank: what the audio thread plays from, a frozen set of samples for each container.
//  - Library: the window's and the loader's side. Every edit (a file added, removed, loaded, taken back by Undo) builds a new
//    Bank and hands it over whole through one atomic pointer. The audio thread never waits, allocates or frees: it says
//    which bank it still plays from, and the Library frees the older ones later on the other side.
//
// What a session keeps: file PATHS, not audio (toText). A dozen containers of game recordings are easily hundreds of
// megabytes, which would make every save and undo of the project slow. The price is that a moved file is missing when the
// project opens again: it stays in its container, marked, and "Find missing files" looks for it by name in a folder.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "ColosseumParams.h"
#include "SkDsp.h"

namespace col
{
    constexpr int kMaxFiles = 200;          // in one container (the window says so when a drop goes over it)
    constexpr double kMaxSeconds = 30.0;    // of one file (longer files are cut there, and marked)
    constexpr int kPad = 40;                // silent samples before and after the audio, so the interpolator needs no checks

    struct Sample
    {
        std::vector<float> L, R;            // padded with kPad zeros at both ends; R empty = mono
        int len = 0;                        // without the padding
        double rate = 48000.0;
        // positions, in samples of the file
        double start = 0, end = 0;          // the sound without the silence around it
        double onset = 0;                   // the main transient (where an impact, a step or a shout begins)
        double peak = 0;                    // the loudest moment of the body (where a whoosh passes)
        float gain = 1.0f;                  // to the common loudness
        float peakAbs = 0.0f;
        std::vector<float> shape;           // 64 numbers 0..1, for drawing
        const float* l() const { return L.data() + kPad; }
        const float* r() const { return (R.empty() ? L.data() : R.data()) + kPad; }
        bool stereo() const { return ! R.empty(); }
    };

    // ---------- measuring a file (loader thread) ----------
    constexpr double kTargetRms = 0.16;     // about -16 dBFS in the loudest 60 ms

    inline void analyse (Sample& s)
    {
        const int n = s.len;
        const float* a = s.l(); const float* b = s.r();
        s.start = 0; s.end = n; s.onset = 0; s.peak = 0; s.gain = 1.0f; s.peakAbs = 0.0f;
        s.shape.assign (64, 0.0f);
        if (n < 1) return;
        for (int i = 0; i < n; ++i) s.peakAbs = std::max (s.peakAbs, std::max (std::abs (a[i]), std::abs (b[i])));
        if (s.peakAbs < 1.0e-5f) return;

        // the first and last audible samples
        int first = 0, last = n - 1;
        const float on = s.peakAbs * 0.0032f, off = s.peakAbs * 0.0018f;   // -50 dB, -55 dB
        while (first < n - 1 && std::max (std::abs (a[first]), std::abs (b[first])) < on) ++first;
        while (last > first && std::max (std::abs (a[last]), std::abs (b[last])) < off) --last;
        s.start = std::max (0, first - (int) (0.002 * s.rate));
        s.end = std::min (n, last + 1 + (int) (0.010 * s.rate));

        // energy in half-millisecond steps, summed so any window costs nothing
        const int hop = std::max (1, (int) std::lround (0.0005 * s.rate));
        const int nh = n / hop + 1;
        std::vector<double> cum ((size_t) nh + 1, 0.0), loud ((size_t) nh + 1, 0.0);
        sk::Biquad hpL, hpR; hpL.highpass (s.rate, 90.0); hpR.highpass (s.rate, 90.0);   // rumble does not count as loudness
        for (int h = 0; h < nh; ++h)
        {
            double e = 0.0, w = 0.0;
            for (int i = h * hop; i < std::min (n, (h + 1) * hop); ++i)
            {
                e += 0.5 * ((double) a[i] * a[i] + (double) b[i] * b[i]);
                const double x = hpL.process (a[i]), y = hpR.process (b[i]);
                w += 0.5 * (x * x + y * y);
            }
            cum[(size_t) h + 1] = cum[(size_t) h] + e; loud[(size_t) h + 1] = loud[(size_t) h] + w;
        }
        auto sum = [nh] (const std::vector<double>& c, int from, int to)
        { from = std::clamp (from, 0, nh); to = std::clamp (to, 0, nh); return to > from ? c[(size_t) to] - c[(size_t) from] : 0.0; };

        // the onset: where the energy of the next 8 ms most exceeds the energy of the last 8 ms. The first place that comes
        // near the best counts, so a hit with a louder second bounce still lines up on the hit.
        const int w8 = 16;
        double best = 0.0; std::vector<double> score ((size_t) nh, 0.0);
        for (int h = 0; h < nh; ++h)
        {
            score[(size_t) h] = sum (cum, h, h + w8) - 2.0 * sum (cum, h - w8, h);
            best = std::max (best, score[(size_t) h]);
        }
        int hit = 0;
        if (best > 0.0) while (hit < nh - 1 && score[(size_t) hit] < 0.55 * best) ++hit;
        // the score rises before the transient is inside the window: walk on to its best place nearby, then to the sample
        { int m = hit; for (int h = hit; h < std::min (nh, hit + w8 + 2); ++h) if (score[(size_t) h] > score[(size_t) m]) m = h; hit = m; }
        {
            const int from = std::max (0, (hit - 2) * hop), to = std::min (n, (hit + w8) * hop);
            float pk = 0.0f; for (int i = from; i < to; ++i) pk = std::max (pk, std::max (std::abs (a[i]), std::abs (b[i])));
            int i = from; while (i < to - 1 && std::max (std::abs (a[i]), std::abs (b[i])) < 0.25f * pk) ++i;
            s.onset = i;
        }

        // the loudest moment of the body, through a window that follows the file's length (15 to 60 ms)
        {
            const double dur = (s.end - s.start) / s.rate;
            const int half = std::max (2, (int) (0.5 * std::clamp (dur * 0.08, 0.015, 0.060) / 0.0005));
            double top = -1.0; int at = 0;
            for (int h = 0; h < nh; ++h) { const double e = sum (cum, h - half, h + half + 1); if (e > top * 1.0001) { top = e; at = h; } }
            s.peak = std::min ((double) n - 1.0, (at + 0.5) * hop);
        }

        // loudness: the loudest 60 ms (the whole sound when it is shorter), never pushing the file's own peak past full scale
        {
            const int w60 = 120; double top = 0.0;
            for (int h = 0; h < nh; h += 4) top = std::max (top, sum (loud, h, h + w60));
            const double rms = std::sqrt (top / (w60 * hop));
            double g = rms > 1.0e-7 ? kTargetRms / rms : 1.0;
            g = std::min (g, 1.0 / (double) s.peakAbs);
            s.gain = (float) std::clamp (g, 0.05, 16.0);
        }

        // the picture
        const int s0 = (int) s.start, s1 = std::max (s0 + 1, (int) s.end);
        for (int k = 0; k < 64; ++k)
        {
            const int i0 = s0 + (int) ((long long) k * (s1 - s0) / 64), i1 = std::max (i0 + 1, s0 + (int) ((long long) (k + 1) * (s1 - s0) / 64));
            float m = 0.0f; for (int i = i0; i < i1 && i < n; ++i) m = std::max (m, std::max (std::abs (a[i]), std::abs (b[i])));
            s.shape[(size_t) k] = m / s.peakAbs;
        }
    }

    // a sample from decoded audio (R null = mono); bad numbers become silence
    inline std::shared_ptr<const Sample> makeSample (const float* L, const float* R, int n, double rate)
    {
        auto s = std::make_shared<Sample>();
        s->rate = rate > 1000.0 ? rate : 48000.0;
        s->len = std::max (0, n);
        auto fill = [n] (std::vector<float>& d, const float* src)
        {
            d.assign ((size_t) (std::max (0, n) + 2 * kPad), 0.0f);
            for (int i = 0; i < n; ++i) d[(size_t) (i + kPad)] = std::isfinite (src[i]) ? src[i] : 0.0f;
        };
        fill (s->L, L);
        if (R != nullptr) fill (s->R, R);
        analyse (*s);
        return s;
    }

    // ---------- what the audio thread plays from ----------
    struct Bank
    {
        std::uint32_t serial = 0;
        std::array<std::vector<std::shared_ptr<const Sample>>, kLanes> files;
        std::array<std::vector<std::shared_ptr<const Sample>>, kLanes> stand;    // the synthesised stand-ins (ColosseumStandins.h)
        int count (int lane) const { return (int) files[(size_t) lane].size(); }
        // the sounds a container plays: its files, or its stand-ins when it is empty and they are on
        const std::vector<std::shared_ptr<const Sample>>& pool (int lane, bool useStand) const
        { return files[(size_t) lane].empty() && useStand ? stand[(size_t) lane] : files[(size_t) lane]; }
    };

    // ---------- picking without repeats: a shuffled bag, as a pure function ----------
    inline std::uint32_t mix (std::uint32_t a, std::uint32_t b)
    {
        std::uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
        h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
        return h;
    }
    inline double unit (std::uint32_t h) { return (h >> 8) * (1.0 / 16777216.0); }

    namespace detail
    {
        inline void rawOrder (std::uint32_t seed, std::uint32_t cycle, int n, std::uint8_t* o)
        {
            for (int i = 0; i < n; ++i) o[i] = (std::uint8_t) i;
            for (int i = n - 1; i > 0; --i) { const int j = (int) (mix (mix (seed, cycle), (std::uint32_t) i) % (std::uint32_t) (i + 1)); std::swap (o[i], o[j]); }
        }
    }

    // The k-th pick out of n files. Every file is heard once before any is heard again, and across the seam between two rounds
    // the last third of one round cannot open the next. The same seed and k always give the same file, whatever was played before.
    inline int pickFile (std::uint32_t seed, std::uint32_t k, int n)
    {
        if (n <= 1) return 0;
        n = std::min (n, kMaxFiles);
        if (n == 2) return (int) ((k + (mix (seed, 77u) & 1u)) & 1u);
        const std::uint32_t cycle = k / (std::uint32_t) n; const int at = (int) (k % (std::uint32_t) n);
        std::uint8_t o[kMaxFiles];
        detail::rawOrder (seed, cycle, n, o);
        const int g = n / 3;                          // how many recent files are barred from the opening
        if (cycle > 0 && at < n - g)                  // (the last third is never moved, so the round before is known without its own seam)
        {
            std::uint8_t prev[kMaxFiles]; detail::rawOrder (seed, cycle - 1, n, prev);
            bool recent[kMaxFiles] {}; for (int i = n - g; i < n; ++i) recent[prev[i]] = true;
            int free = g;
            for (int i = 0; i < g; ++i)
                if (recent[o[i]]) { while (free < n - g && recent[o[free]]) ++free; if (free < n - g) std::swap (o[i], o[free++]); }
        }
        return o[at];
    }

    // ---------- the window's side ----------
    enum class Status { loading, ready, missing, failed };

    struct FileEntry
    {
        std::string path, name;                      // the full path, and the file name to show
        Status status = Status::loading;
        std::string note;                            // why it failed, or that it was cut
        std::shared_ptr<const Sample> sample;
        std::uint32_t id = 0;
    };
    using Files = std::array<std::vector<FileEntry>, kLanes>;

    inline std::string nameOf (const std::string& path)
    {
        const auto p = path.find_last_of ("/\\");
        return p == std::string::npos ? path : path.substr (p + 1);
    }

    class Library
    {
    public:
        // ---- edits (any thread but the audio thread) ----
        struct Added { int added = 0, duplicates = 0, overLimit = 0; };

        Added add (int lane, const std::vector<std::string>& paths)
        {
            const std::lock_guard<std::mutex> g (m);
            Added r;
            auto& f = files[(size_t) lane];
            for (const auto& p : paths)
            {
                if (std::any_of (f.begin(), f.end(), [&p] (const FileEntry& e) { return e.path == p; })) { ++r.duplicates; continue; }
                if ((int) f.size() >= kMaxFiles) { ++r.overLimit; continue; }
                FileEntry e; e.path = p; e.name = nameOf (p); e.id = ++lastId;
                f.push_back (std::move (e)); ++r.added;
            }
            if (r.added > 0) changed();
            return r;
        }
        void remove (int lane, std::uint32_t id)
        {
            const std::lock_guard<std::mutex> g (m);
            auto& f = files[(size_t) lane];
            f.erase (std::remove_if (f.begin(), f.end(), [id] (const FileEntry& e) { return e.id == id; }), f.end());
            changed();
        }
        void clear (int lane) { const std::lock_guard<std::mutex> g (m); files[(size_t) lane].clear(); changed(); }

        // the loader's result for one entry; false when the entry is gone. `path` can be a new one (a file that was found or copied)
        bool finish (std::uint32_t id, Status st, std::shared_ptr<const Sample> s, const std::string& note, const std::string& path = {})
        {
            const std::lock_guard<std::mutex> g (m);
            bool any = false;
            auto put = [&] (Files& all) { for (auto& f : all) for (auto& e : f) if (e.id == id) { e.status = st; e.sample = s; e.note = note; if (! path.empty()) { e.path = path; } any = true; } };
            put (files);
            if (any) changed();
            return any;
        }
        // the next file to decode (its status is loading and it has no audio yet)
        bool nextToLoad (std::uint32_t& id, std::string& path) const
        {
            const std::lock_guard<std::mutex> g (m);
            for (const auto& f : files) for (const auto& e : f) if (e.status == Status::loading) { id = e.id; path = e.path; return true; }
            return false;
        }
        int numLoading() const
        {
            const std::lock_guard<std::mutex> g (m);
            int n = 0; for (const auto& f : files) for (const auto& e : f) n += e.status == Status::loading ? 1 : 0;
            return n;
        }
        int numWith (Status s) const
        {
            const std::lock_guard<std::mutex> g (m);
            int n = 0; for (const auto& f : files) for (const auto& e : f) n += e.status == s ? 1 : 0;
            return n;
        }

        Files snapshot() const { const std::lock_guard<std::mutex> g (m); return files; }
        // Undo and Redo put a whole snapshot back. What was still loading then may have loaded since: it is loaded again only if needed.
        void restore (const Files& f)
        {
            const std::lock_guard<std::mutex> g (m);
            Files now = f;
            for (auto& lane : now) for (auto& e : lane) if (e.sample == nullptr && e.status == Status::loading)
                for (const auto& c : files) for (const auto& x : c) if (x.id == e.id) { e = x; }
            files = std::move (now);
            changed();
        }
        // which containers hold which files (not whether they have loaded): tells an edit from a load
        std::vector<std::uint32_t> signature() const
        {
            const std::lock_guard<std::mutex> g (m);
            std::vector<std::uint32_t> v;
            for (const auto& f : files) { v.push_back (0xffffffffu); for (const auto& e : f) v.push_back (e.id); }
            return v;
        }
        void setStandins (std::array<std::vector<std::shared_ptr<const Sample>>, kLanes> s) { const std::lock_guard<std::mutex> g (m); stand = std::move (s); changed(); }

        // ---- the session: one line a file, "container<TAB>path" ----
        std::string toText() const
        {
            const std::lock_guard<std::mutex> g (m);
            std::string t = "colosseum 1\n";
            for (int l = 0; l < kLanes; ++l)
                for (const auto& e : files[(size_t) l]) { t += kLane[l].key; t += '\t'; for (char c : e.path) if (c != '\n' && c != '\r') t += c; t += '\n'; }
            return t;
        }
        // puts the containers as the text has them; everything is then loaded again by the loader. False: not our text (nothing changes)
        bool fromText (const std::string& t)
        {
            if (t.rfind ("colosseum ", 0) != 0) return false;
            const std::lock_guard<std::mutex> g (m);
            Files old = std::move (files); files = Files();
            size_t at = t.find ('\n');
            while (at != std::string::npos && at + 1 < t.size())
            {
                const size_t end = std::min (t.find ('\n', at + 1), t.size());
                const std::string line = t.substr (at + 1, end - at - 1);
                at = end < t.size() ? end : std::string::npos;
                const size_t tab = line.find ('\t');
                if (tab == std::string::npos || tab + 1 >= line.size()) continue;
                const std::string key = line.substr (0, tab);
                for (int l = 0; l < kLanes; ++l)
                    if (key == kLane[l].key && (int) files[(size_t) l].size() < kMaxFiles)
                    {
                        FileEntry e; e.path = line.substr (tab + 1); e.name = nameOf (e.path);
                        // a file that is already in memory is not read again (an undo in the host, a preset manager)
                        for (const auto& f : old) for (const auto& x : f) if (e.sample == nullptr && x.path == e.path && x.sample != nullptr) { e.sample = x.sample; e.status = x.status; e.note = x.note; }
                        e.id = ++lastId;
                        files[(size_t) l].push_back (std::move (e));
                    }
            }
            changed();
            return true;
        }

        // ---- the banks ----
        std::shared_ptr<const Bank> current() const { const std::lock_guard<std::mutex> g (m); return banks.empty() ? nullptr : banks.back(); }
        unsigned revision() const { return rev.load (std::memory_order_acquire); }
        // Banks are only built by publish(), so a drop of two hundred files does not build two hundred of them: edits call it at
        // once, the loader calls it a few times a second. The older banks are freed here once the audio thread has left them.
        void publish()
        {
            const std::lock_guard<std::mutex> g (m);
            if (! dirty) return;
            dirty = false;
            auto b = std::make_shared<Bank>();
            b->serial = ++serial;
            for (int l = 0; l < kLanes; ++l)
                for (const auto& e : files[(size_t) l]) if (e.sample != nullptr && e.status == Status::ready) b->files[(size_t) l].push_back (e.sample);
            b->stand = stand;
            banks.push_back (b);
            pending.store (b.get(), std::memory_order_release);
            collect();
        }

        // ---- the audio thread's side: no locks, nothing allocated or freed ----
        const Bank* take() { return pending.exchange (nullptr, std::memory_order_acq_rel); }
        void playing (std::uint32_t oldest) { inUse.store (oldest, std::memory_order_release); }

        size_t banksAlive() const { const std::lock_guard<std::mutex> g (m); return banks.size(); }   // for tests

    private:
        void changed() { dirty = true; rev.fetch_add (1, std::memory_order_release); }
        void collect()
        {
            // a bank older than the oldest one in use can never be taken or played again (the newest is always kept)
            const auto oldest = inUse.load (std::memory_order_acquire);
            while (banks.size() > 1 && banks.front()->serial < oldest) banks.pop_front();
        }
        mutable std::mutex m;                        // never taken by the audio thread
        Files files;
        std::array<std::vector<std::shared_ptr<const Sample>>, kLanes> stand;
        std::deque<std::shared_ptr<const Bank>> banks;
        std::atomic<const Bank*> pending { nullptr };
        std::atomic<std::uint32_t> inUse { 0 };
        std::atomic<unsigned> rev { 0 };
        std::uint32_t serial = 0, lastId = 0;
        bool dirty = true;
    };
}
