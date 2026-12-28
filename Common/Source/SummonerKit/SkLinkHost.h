#pragma once

// JUCE side of the Summoner Link (SkLink.h): the shared bus file every plugin binary maps, and LinkSide,
// what an opt-in kit plugin (Traits kLink = true) owns: its Target, a heartbeat, the saved link id, the
// track name, and the parameter you last touched in its window (Puppeteer's LINK).
//
// The bus is a memory-mapped file (Audio Summoner/Link/bus-<layout>.bin in the user's application data), so
// it is shared by every plugin binary in the DAW and by plugins a host runs in separate processes.

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <memory>
#include <type_traits>
#include "SkLink.h"

namespace sk::link
{
    inline juce::File busFile()
    {
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile ("Audio Summoner").getChildFile ("Link").getChildFile ("bus-" + juce::String (kLayout) + ".bin");
    }

    // map the bus (once per binary); null if the file cannot be made (linking is then off)
    inline Bus* mapBus()
    {
        static juce::CriticalSection cs;
        static std::unique_ptr<juce::MemoryMappedFile> mm;
        static bool tried = false;
        const juce::ScopedLock sl (cs);
        if (tried) return globalBus();
        tried = true;
        const auto f = busFile();
        f.getParentDirectory().createDirectory();
        const auto need = (juce::int64) sizeof (Bus);
        if (f.getSize() < need)
        {
            // grow it with zeros (appending never overwrites what another plugin already wrote)
            juce::FileOutputStream os (f);
            if (os.openedOk()) { os.writeRepeatedByte (0, (size_t) (need - f.getSize())); os.flush(); }
        }
        auto m = std::make_unique<juce::MemoryMappedFile> (f, juce::MemoryMappedFile::readWrite, false);
        if (m->getData() == nullptr || (juce::int64) m->getSize() < need) return nullptr;
        auto* b = static_cast<Bus*> (m->getData());
        initBus (*b);
        mm = std::move (m);
        globalBus() = b;
        return b;
    }

    inline uint64_t newId()
    {
        auto& r = juce::Random::getSystemRandom();
        uint64_t v = (uint64_t) r.nextInt64() ^ ((uint64_t) juce::Time::getHighResolutionTicks() << 21) ^ (uint64_t) juce::Time::currentTimeMillis();
        return v == 0 ? 1 : v;
    }

    class LinkSide : private juce::Timer, private juce::AudioProcessorListener
    {
    public:
        LinkSide (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& s, const char* pluginName,
                  const ParamInfo* params, int numParams, const char* const* signalNames, int numSignals,
                  const std::vector<int16_t>& pick = {})   // pick: see Target::attach
            : proc (p), state (s)
        {
            if (auto* b = mapBus()) target.attach (b, newId(), pluginName, params, numParams, signalNames, numSignals, pick.empty() ? nullptr : pick.data(), (int) pick.size());
            proc.addListener (this);
            startTimerHz (4);
        }
        ~LinkSide() override
        {
            stopTimer();
            proc.removeListener (this);
            target.detach();
        }

        Target target;
        // opt-in (Traits::linkBeat, SkProcessor.h): runs after each heartbeat on the message thread. origin() is the id the session asked for when another live
        // instance already had it (a copied track, a project open twice), 0 when this one has its own
        std::function<void()> onBeat;
        uint64_t origin() const { return wanted; }
        const juce::String& track() const { return trackNow; }

        // from the host (any thread)
        template <class Props> void setTrack (const Props& props)
        {
            juce::String name;
            uint32_t colour = 0;
            using N = std::decay_t<decltype (props.name)>;
            using C = std::decay_t<decltype (props.colour)>;
            if constexpr (std::is_same_v<N, juce::String>) name = props.name;
            else if (props.name.has_value()) name = *props.name;
            if constexpr (std::is_same_v<C, juce::Colour>) colour = props.colour.getARGB();
            else if (props.colour.has_value()) colour = props.colour->getARGB();
            const juce::SpinLock::ScopedLockType l (trackLock);
            pendingTrack = name;
            pendingColour = colour;
            trackDirty = true;
        }

    private:
        void timerCallback() override
        {
            target.heartbeat();
            // the saved id: a reopened project takes it back (a copy of a plugin keeps a new one)
            const auto saved = state.state.getProperty ("linkId").toString();
            const uint64_t want = saved.isEmpty() ? 0 : (uint64_t) saved.getHexValue64();
            if (want != target.linkId())
            {
                if (want != 0 && target.adopt (want)) wanted = 0;
                else
                {
                    wanted = want;
                    state.state.setProperty ("linkId", juce::String::toHexString ((juce::int64) target.linkId()), nullptr);
                }
            }
            juce::String t; uint32_t c = 0; bool dirty = false;
            {
                const juce::SpinLock::ScopedLockType l (trackLock);
                if (trackDirty) { t = pendingTrack; c = pendingColour; trackDirty = false; dirty = true; }
            }
            if (dirty) { target.setTrack (t.toRawUTF8(), c); trackNow = t; }
            if (onBeat) onBeat();
        }

        void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
        void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index) override { target.touched (index); }

        juce::AudioProcessor& proc;
        juce::AudioProcessorValueTreeState& state;
        juce::SpinLock trackLock;
        juce::String pendingTrack;
        uint32_t pendingColour = 0;
        bool trackDirty = false;
        uint64_t wanted = 0;
        juce::String trackNow;
    };
}
