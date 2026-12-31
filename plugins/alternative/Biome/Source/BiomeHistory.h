#pragma once

// The sounds as Undo knows them. Every change to what the tiles hold gets a new number; the window's Undo keeps that number beside the
// settings and asks for those sounds back. Kept with the processor, so it lasts while the window is shut. Message thread only.

#include "BiomeProcessor.h"
#include "SkRender.h"
#include "SkBank.h"
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <set>

namespace bio
{
    class History
    {
    public:
        // the processor's own (made the first time)
        static History& of (sk::SkProcessorBase& p)
        {
            if (p.windowKeeps == nullptr) p.windowKeeps = std::make_shared<History>();
            return *static_cast<History*> (p.windowKeeps.get());
        }

        // the number of the sounds as they are now (cheap while nothing has been loaded or cleared since the last call)
        int now (BiomeProcessor& p)
        {
            const unsigned int loads = p.memoryLoads.load();
            if (current > 0 && loads == seen) return current;
            seen = loads;

            std::vector<float> a, m;
            p.readLatestMemory (a, m);
            const auto was = states.find (current);
            State next; bool changed = was == states.end();
            for (int s = 0; s < kSounds; ++s)
            {
                const Held* old = was == states.end() ? nullptr : was->second[(size_t) s].get();
                auto held = std::make_shared<Held> (describe (p, s, m));
                if (old != nullptr && old->sameAs (*held)) { next[(size_t) s] = was->second[(size_t) s]; continue; }
                copyAudio (*held, s, a, m);
                next[(size_t) s] = std::move (held); changed = true;
            }
            if (changed) { states[++latest] = std::move (next); current = latest; prune(); }
            return current;
        }

        // brings the sounds of a number back (a number that has been let go: the sounds stay as they are)
        void put (BiomeProcessor& p, int number)
        {
            now (p);
            const auto to = states.find (number), from = states.find (current);
            if (to == states.end() || from == states.end() || number == current) return;
            std::vector<sk::render::SlotLoad> loads;
            std::vector<int> sounds;
            for (int s = 0; s < kSounds; ++s)
            {
                const auto& h = *to->second[(size_t) s];
                if (to->second[(size_t) s] == from->second[(size_t) s]) continue;
                sounds.push_back (s);
                for (int t = 0; t < kSpotSlots; ++t)
                {
                    sk::render::SlotLoad l { spotFirst (s) + t, {}, h.rate, h.peak[(size_t) t], h.flag[(size_t) t], h.tail[(size_t) t] };
                    l.audio.reserve (h.audio[(size_t) t].size());
                    for (const auto v : h.audio[(size_t) t]) l.audio.push_back ((float) v / 32767.0f);
                    loads.push_back (std::move (l));
                }
            }
            if (! loads.empty()) sk::render::setMemorySlots (p, loads);
            for (const int s : sounds)
            {
                const auto& h = *to->second[(size_t) s];
                for (int t = 0; t < kSpotSlots; ++t)
                {
                    const int slot = spotFirst (s) + t;
                    sk::ui::setTileNames (p, slot, juce::StringArray::fromLines (h.files[(size_t) t]));
                    p.state->state.setProperty ("bankFolder" + juce::String (slot), h.folder[(size_t) t], nullptr);
                }
            }
            current = number;
            seen = p.memoryLoads.load();
        }

    private:
        struct Held
        {
            std::array<juce::String, kSpotSlots> files, folder;
            std::array<double, kSpotSlots> seconds {};
            std::array<float, kSpotSlots> peak {}, flag {};
            std::array<std::vector<float>, kSpotSlots> tail;
            std::array<std::vector<juce::int16>, kSpotSlots> audio;   // as the session saves it
            double rate = 48000.0;
            // the same files at the same length: a change of sample rate is not another sound
            bool sameAs (const Held& o) const
            {
                for (int t = 0; t < kSpotSlots; ++t)
                    if (files[(size_t) t] != o.files[(size_t) t] || std::abs (seconds[(size_t) t] - o.seconds[(size_t) t]) > 0.005
                        || std::abs (peak[(size_t) t] - o.peak[(size_t) t]) > 1.0e-6f) return false;
                return true;
            }
            size_t bytes() const { size_t n = 0; for (auto& a : audio) n += a.size() * sizeof (juce::int16); return n; }
        };
        using State = std::array<std::shared_ptr<const Held>, kSounds>;

        static Held describe (BiomeProcessor& p, int sound, const std::vector<float>& m)
        {
            Held h;
            const int slots = m.size() >= 2 ? (int) m[1] : 0;
            if (slots > 0 && m[0] > 1000.0f) h.rate = m[0];
            const size_t base = 2 + (size_t) slots * 3, each = slots > 0 && m.size() > base ? (m.size() - base) / (size_t) slots : 0;
            for (int t = 0; t < kSpotSlots; ++t)
            {
                const int slot = spotFirst (sound) + t;
                h.files[(size_t) t] = p.state->state.getProperty ("bankFiles" + juce::String (slot), "").toString();
                h.folder[(size_t) t] = p.state->state.getProperty ("bankFolder" + juce::String (slot), "").toString();
                if (slot >= slots) continue;
                const size_t at = 2 + (size_t) slot * 3;
                h.seconds[(size_t) t] = (double) m[at] / h.rate;
                h.peak[(size_t) t] = m[at + 1];
                h.flag[(size_t) t] = m[at + 2];
                if (each > 0) h.tail[(size_t) t].assign (m.begin() + (std::ptrdiff_t) (base + (size_t) slot * each), m.begin() + (std::ptrdiff_t) (base + (size_t) (slot + 1) * each));
            }
            return h;
        }
        static void copyAudio (Held& h, int sound, const std::vector<float>& a, const std::vector<float>& m)
        {
            const int slots = m.size() >= 2 ? (int) m[1] : 0;
            size_t off = 0;
            for (int s = 0; s < slots && s < spotFirst (sound) + kSpotSlots; ++s)
            {
                const size_t len = (size_t) juce::jmax (0, (int) m[(size_t) (2 + s * 3)]);
                if (s >= spotFirst (sound) && off + len <= a.size())
                {
                    auto& to = h.audio[(size_t) (s - spotFirst (sound))];
                    to.resize (len);
                    for (size_t i = 0; i < len; ++i) to[i] = (juce::int16) juce::jlimit (-32767, 32767, juce::roundToInt (a[off + i] * 32767.0f));
                }
                off += len;
            }
        }
        // old states go when the sounds they alone hold pass kRoom
        void prune()
        {
            for (;;)
            {
                std::set<const Held*> counted;
                const auto cur = states.find (current);
                if (cur != states.end()) for (auto& h : cur->second) counted.insert (h.get());
                size_t bytes = 0;
                for (auto& s : states) for (auto& h : s.second) if (counted.insert (h.get()).second) bytes += h->bytes();
                if (states.size() <= 1 || (bytes <= kRoom && states.size() <= 101)) return;
                states.erase (states.begin());
            }
        }

        static constexpr size_t kRoom = 64 * 1024 * 1024;   // about eleven minutes of replaced sound
        std::map<int, State> states;
        int current = 0, latest = 0;
        unsigned int seen = 0;
    };
}
