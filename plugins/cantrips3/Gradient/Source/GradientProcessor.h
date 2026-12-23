#pragma once

#include "SkProcessor.h"
#include "SkRender.h"
#include "GradientDsp.h"

struct GradientTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = grd::Dsp;
    using View = grd::Dsp::View;
    static constexpr int kNumParams = grd::kNumParams;
    static constexpr bool hasMemory = true;        // your sounds are saved with the session
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can move the Intensity
    static constexpr int kCeilingParam = grd::pOutput;
    static constexpr int kKeepParam = grd::pIntensity;
    static constexpr int kKeepFirst = grd::pLevel1, kKeepLast = grd::pMute5;   // presets are ways of working: the layers stay yours
    static const sk::ParamInfo* params() { return grd::kParams; }
    static const std::vector<sk::Preset>& presets() { return grd::presets(); }
    static const char* name() { return "Gradient"; }
    static double tailSeconds() { return 0.2; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return grd::help (i); }
};

// The kit's processor with a background thread that builds the ladder of loops whenever the sounds or the settings it depends on
// change. It lives here and not in the window, so a session plays with the window closed. An offline render waits for it.
class GradientProcessor : public sk::SkProcessor<GradientTraits>
{
public:
    using Base = sk::SkProcessor<GradientTraits>;

    GradientProcessor() { engine().attach (&exchange); }
    ~GradientProcessor() override { worker.quit(); }

    void prepareToPlay (double sampleRate, int block) override
    {
        {
            const juce::ScopedLock sl (fetchLock);     // (the builder must not read the memory while it is laid out again)
            Base::prepareToPlay (sampleRate, block);
        }
        ready.store (true);
        if (! worker.isThreadRunning()) worker.startThread (juce::Thread::Priority::low);
    }
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        if (isNonRealtime()) for (int i = 0; i < 30000 && ! settled(); ++i) juce::Thread::sleep (2);   // a bounce: nothing is due, so wait for the loops
        Base::processBlock (buffer, midi);
    }

    // The sounds were changed from the window: the builder looks at them again (without waiting for the audio to run).
    void soundsChanged() { waitingFrom.store (engineForUi().memoryVersion()); edits.fetch_add (1); }

    // The kit saves the sounds the audio thread has taken over. A host that saves before any audio ran after a drop would lose them,
    // so what is still waiting is put into the state here (the same layout as the kit's).
    void getStateInformation (juce::MemoryBlock& dest) override
    {
        Base::getStateInformation (dest);
        if (waitingFrom.load() != engineForUi().memoryVersion()) return;
        std::vector<float> audio, meta;
        readLatestMemory (audio, meta);
        const auto xml = getXmlFromBinary (dest.getData(), (int) dest.getSize());
        if (meta.empty() || xml == nullptr) return;
        juce::MemoryOutputStream out;
        out.writeInt (1); out.writeInt ((int) meta.size()); for (float m : meta) out.writeFloat (m);
        out.writeInt ((int) audio.size()); for (float a : audio) out.writeShort ((short) juce::jlimit (-32767, 32767, juce::roundToInt (a * 32767.0f)));
        auto tree = juce::ValueTree::fromXml (*xml);
        tree.setProperty ("memory", juce::var (out.getMemoryBlock()), nullptr);
        if (const auto x = tree.createXml()) { dest.reset(); copyXmlToBinary (*x, dest); }
    }
    bool settled() const { return ! ready.load() || builtKey.load() == keyNow(); }
    float progress() const { return worker.builder.progress.load(); }
    std::shared_ptr<const grd::Set> latestSet() const { const juce::ScopedLock sl (setLock); return latest; }
    int layerLength (int i) const { return lengths[(size_t) i].load(); }   // samples in a layer (known without the audio running)
    std::vector<float> values() const { std::vector<float> v ((size_t) grd::kNumParams); for (int i = 0; i < grd::kNumParams; ++i) v[(size_t) i] = getParam (i); return v; }

    juce::String layerName (int i) const { return state->state.getProperty ("grdName" + juce::String (i), "").toString(); }
    void setLayerName (int i, const juce::String& n) { state->state.setProperty ("grdName" + juce::String (i), n, nullptr); }

private:
    grd::Dsp& engine() { return const_cast<grd::Dsp&> (engineForUi()); }
    juce::uint64 keyNow() const
    {
        const auto v = values();
        juce::uint64 h = grd::BuildSettings::from (v.data(), currentSeed()).key();
        for (juce::uint64 x : { (juce::uint64) engineForUi().memoryVersion(), (juce::uint64) edits.load(), (juce::uint64) std::llround (engineSampleRate()) }) h = (h ^ x) * 1099511628211ull + 7;
        return h | 1u;
    }

    struct Worker : juce::Thread
    {
        explicit Worker (GradientProcessor& p) : juce::Thread ("Gradient builder"), proc (p) {}
        void quit() { cancel.store (true); signalThreadShouldExit(); notify(); stopThread (20000); }
        void run() override
        {
            while (! threadShouldExit())
            {
                const auto key = proc.keyNow();
                if (key != proc.builtKey.load()) { if (! proc.isNonRealtime()) wait (60); if (threadShouldExit()) return; if (proc.keyNow() == key) make (key); }
                sweepUp();
                wait (40);
            }
        }
        void make (juce::uint64 key)
        {
            const int mv = proc.engineForUi().memoryVersion(), ed = proc.edits.load(); const double sr = proc.engineSampleRate();
            if (mv != memVersion || ed != edited || sr != rate) { fetch(); memVersion = mv; edited = ed; rate = sr; }
            const auto v = proc.values();
            const auto settings = grd::BuildSettings::from (v.data(), proc.currentSeed());
            // the same sounds and settings as last time (the audio thread took over what was loaded, a preset came back): nothing to do
            juce::uint64 content = settings.key();
            for (auto& s : sources) content = (content ^ s.hash) * 1099511628211ull + 7;
            content = (content ^ (juce::uint64) std::llround (sr)) * 1099511628211ull | 1u;
            if (content == made) { proc.builtKey.store (key); return; }
            auto set = builder.build (sources, settings, sr, &cancel);
            if (cancel.load()) return;
            made = content;
            if (set != nullptr) set->key = content;
            {
                const juce::ScopedLock sl (proc.setLock);
                proc.latest = set;
            }
            if (set != nullptr) alive.push_back (set);
            proc.exchange.latest.store (set.get());
            proc.builtKey.store (key);
        }
        void fetch()
        {
            std::vector<float> a, m;
            { const juce::ScopedLock sl (proc.fetchLock); proc.readLatestMemory (a, m); }
            size_t off = 0;
            for (int i = 0; i < grd::kLayers; ++i)
            {
                auto& s = sources[(size_t) i]; s = {};
                for (int c = 0; c < 2; ++c)
                {
                    const size_t at = (size_t) (2 + (2 * i + c) * 3);
                    const int len = at < m.size() ? juce::jmax (0, (int) m[at]) : 0;
                    if (off + (size_t) len > a.size()) break;
                    (c == 0 ? s.L : s.R).assign (a.begin() + (long) off, a.begin() + (long) off + len);
                    off += (size_t) len;
                }
                if (s.R.size() != s.L.size()) s.R = s.L;       // (a mono sound)
                s.rehash();
                proc.lengths[(size_t) i].store ((int) s.L.size());
            }
        }
        // sets the engine has let go of
        void sweepUp()
        {
            alive.erase (std::remove_if (alive.begin(), alive.end(), [this] (const std::shared_ptr<const grd::Set>& s) { return ! proc.exchange.uses (s.get()); }), alive.end());
        }
        GradientProcessor& proc;
        grd::Builder builder;
        std::array<grd::Source, grd::kLayers> sources;
        std::vector<std::shared_ptr<const grd::Set>> alive;
        grd::Cancel cancel { false };
        int memVersion = -1, edited = -1;
        double rate = 0;
        juce::uint64 made = 0;
    };

    grd::Exchange exchange;
    mutable juce::CriticalSection setLock;
    juce::CriticalSection fetchLock;
    std::shared_ptr<const grd::Set> latest;
    std::atomic<juce::uint64> builtKey { 0 };
    std::atomic<int> edits { 0 }, waitingFrom { -1 };
    std::array<std::atomic<int>, grd::kLayers> lengths {};
    std::atomic<bool> ready { false };
    Worker worker { *this };
};
