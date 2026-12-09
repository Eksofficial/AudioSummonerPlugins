#pragma once
// Track link: one value shared by every console on the same track (the game Distance, SkDistance.h). A small memory-mapped table in the
// user's Audio Summoner folder holds, for each track name, the value and a stamp. Each plugin looks every 50 ms: when its own value moved
// (by hand, a preset or automation) it writes it with a new stamp; when another plugin on the track wrote a newer one, it takes it.
// The host must tell the plugin its track name (REAPER, Cubase, Studio One, Logic, Live 11.1 and later do); without one the plugin is
// alone. Two open projects with a track of the same name share it too. On by default; the setting is kept with the session.
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>

namespace sk::tracklink
{
    struct Entry { std::atomic<uint64_t> key; std::atomic<uint32_t> stamp; std::atomic<float> value; std::atomic<int64_t> when; };
    struct Table { std::atomic<uint32_t> magic; std::atomic<uint32_t> counter; Entry e[128]; };
    static_assert (std::atomic<uint64_t>::is_always_lock_free && std::atomic<float>::is_always_lock_free, "the shared table needs lock-free atomics");

    inline juce::File tableFile()
    {
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile ("Audio Summoner").getChildFile ("Link").getChildFile ("tracks-1.bin");
    }
    inline Table* table()
    {
        static juce::CriticalSection cs; static std::unique_ptr<juce::MemoryMappedFile> mm; static bool tried = false; static Table* t = nullptr;
        const juce::ScopedLock sl (cs);
        if (tried) return t;
        tried = true;
        const auto f = tableFile(); f.getParentDirectory().createDirectory();
        const auto need = (juce::int64) sizeof (Table);
        if (f.getSize() < need) { juce::FileOutputStream os (f); if (os.openedOk()) { os.writeRepeatedByte (0, (size_t) (need - f.getSize())); os.flush(); } }
        auto m = std::make_unique<juce::MemoryMappedFile> (f, juce::MemoryMappedFile::readWrite, false);
        if (m->getData() == nullptr || (juce::int64) m->getSize() < need) return nullptr;
        t = static_cast<Table*> (m->getData());
        uint32_t z = 0; t->magic.compare_exchange_strong (z, 0x534b544cu);
        mm = std::move (m);
        return t;
    }
    inline uint64_t keyOf (const juce::String& name)
    {
        uint64_t h = 1469598103934665603ull;                      // FNV-1a of the name, never 0
        for (auto p = name.toLowerCase().trim().toRawUTF8(); *p != 0; ++p) { h ^= (uint8_t) *p; h *= 1099511628211ull; }
        return h == 0 ? 1 : h;
    }
    // the entry of a track: found, or a free (or the oldest) one claimed
    inline Entry* entryFor (Table& t, uint64_t key)
    {
        Entry* oldest = nullptr; int64_t ow = INT64_MAX;
        for (auto& e : t.e) if (e.key.load() == key) return &e;
        for (auto& e : t.e)
        {
            uint64_t z = 0;
            if (e.key.load() == 0 && e.key.compare_exchange_strong (z, key)) { e.stamp.store (0); e.when.store (juce::Time::currentTimeMillis()); return &e; }
            if (e.when.load() < ow) { ow = e.when.load(); oldest = &e; }
        }
        if (oldest != nullptr) { oldest->key.store (key); oldest->stamp.store (0); oldest->when.store (juce::Time::currentTimeMillis()); }
        return oldest;
    }

    // one shared value for a plugin: get() reads its own parameter, set() writes it (on the message thread)
    class Follower : private juce::Timer
    {
    public:
        Follower (std::function<float()> getter, std::function<void (float)> setter) : get (std::move (getter)), set (std::move (setter)) { startTimer (50); }
        ~Follower() override { stopTimer(); }
        void setTrack (const juce::String& name) { const juce::ScopedLock sl (lock); pendingName = name; dirty = true; }
        void setOn (bool on) { enabled = on; lastStamp = 0; }
        bool isOn() const { return enabled; }
        juce::String trackName() const { const juce::ScopedLock sl (lock); return pendingName; }
        bool linked() const { return enabled && current != nullptr; }
        int sharing() const { return peers; }                      // how many other plugins wrote it in the last 2 s (a hint for the window)
    private:
        void timerCallback() override
        {
            { const juce::ScopedLock sl (lock); if (dirty) { dirty = false; name = pendingName; current = nullptr; lastStamp = 0; } }
            if (! enabled || name.isEmpty()) { current = nullptr; return; }
            auto* t = table(); if (t == nullptr) return;
            if (current == nullptr || current->key.load() != keyOf (name)) { current = entryFor (*t, keyOf (name)); lastStamp = 0; if (current == nullptr) return; }
            const float mine = get();
            const uint32_t st = current->stamp.load();
            if (lastStamp == 0 && st == 0) { publish (*t, mine); return; }                          // the first on this track
            if (lastStamp == 0 && st != 0) { lastStamp = st; take (current->value.load()); return; } // joining a track that has a value: take it
            if (st != lastStamp) { lastStamp = st; take (current->value.load()); ++heard; return; }
            if (std::abs (mine - lastValue) > 1.0e-4f) publish (*t, mine);
            if (++tick >= 40) { tick = 0; peers = heard; heard = 0; }
        }
        void publish (Table& t, float v)
        {
            const uint32_t s = t.counter.fetch_add (1) + 1;
            current->value.store (v); current->stamp.store (s == 0 ? 1 : s); current->when.store (juce::Time::currentTimeMillis());
            lastStamp = current->stamp.load(); lastValue = v;
        }
        void take (float v) { lastValue = v; if (std::abs (get() - v) > 1.0e-4f) set (v); }
        std::function<float()> get; std::function<void (float)> set;
        juce::CriticalSection lock; juce::String pendingName, name; bool dirty = false, enabled = true;
        Entry* current = nullptr; uint32_t lastStamp = 0; float lastValue = -1.0f; int tick = 0, heard = 0, peers = 0;
    };
}
