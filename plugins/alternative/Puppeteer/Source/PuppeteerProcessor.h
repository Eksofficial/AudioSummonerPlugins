#pragma once

#include "SkProcessor.h"
#include "SkLinkHost.h"
#include "PuppeteerDsp.h"
#include <array>
#include <vector>

struct PuppeteerTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = ppt::Dsp;
    using View = ppt::Dsp::View;
    static constexpr int kNumParams = ppt::kNumParams;
    static constexpr bool hasMemory = false;   // free: no licence product
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return ppt::makeParams(); }
    static const std::vector<sk::Preset>& presets() { return ppt::presets(); }
    static const char* name() { return "Puppeteer"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return ppt::help (i); }
};

// Puppeteer: the kit processor plus the message-thread side of the link (its slot, its routes, LINK).
class PuppeteerProcessor : public sk::SkProcessor<PuppeteerTraits>, private juce::Timer
{
public:
    PuppeteerProcessor();
    ~PuppeteerProcessor() override;

    // a thread: a source moves a parameter (by its id) of a linked plugin (by its link id)
    struct Thread
    {
        int src = 0;
        uint64_t target = 0;
        juce::String param;
        float amount = 0.25f;   // -1..1
        float phase = 0.0f;     // cycles (LFOs and steps)
    };
    // a Listen source: a signal (by name) of a linked plugin
    struct Ear { uint64_t target = 0; juce::String signal; };

    // a linked plugin as the editor shows it
    struct Linked
    {
        int slot = -1;
        uint64_t id = 0;
        uint32_t seq = 0;                 // the description it was built from (rebuilt only when it changes)
        juce::String plugin, track;
        juce::Colour colour;
        std::vector<std::pair<juce::String, juce::String>> params;   // (id, name)
        struct Range { int kind = 0, choices = 0; float lo = 0.0f, hi = 1.0f; };
        std::vector<Range> ranges;                                     // the same order as params
        juce::StringArray signals;
        juce::String title() const { return track.isNotEmpty() ? track + " - " + plugin : plugin; }
    };

    // ---- the editor (message thread)
    const std::vector<Thread>& threads() const { return routes; }
    const std::vector<Linked>& linked() const { return live; }
    const Linked* findLinked (uint64_t id) const;
    juce::String threadTitle (const Thread& t) const;     // "Fog" (or the saved id when the plugin is not here)
    juce::String threadPlace (const Thread& t) const;     // "Track 3 - Slumber" / "not loaded"
    bool threadLive (const Thread& t) const;

    // false when it was not added (already there is true; a plugin holds at most kRoutes threads, a Puppeteer 256)
    bool addThread (int src, uint64_t target, const juce::String& param, float amount = 0.25f);
    juce::String fullReason (uint64_t target) const;   // why the last addThread said no
    void removeThread (int index);
    void setAmount (int index, float amount);
    void setPhase (int index, float phase);
    void setEar (int k, uint64_t target, const juce::String& signal);
    const Ear& ear (int k) const { return ears[(size_t) juce::jlimit (0, 3, k)]; }

    void startLearn (int src);
    void cancelLearn();
    bool isLearning() const { return learnSrc >= 0; }
    int learnSource() const { return learnSrc; }

    bool linkWorks() const { return sk::link::globalBus() != nullptr; }
    int slot() const { return pupSlot; }

private:
    void timerCallback() override;
    void refreshLive();
    int threadsInto (uint64_t target) const;
    void pushRoutes();
    void pushEars();
    void store();
    void restoreIfChanged();

    uint64_t pupId = 0;
    int pupSlot = -1, postedSlot = -3;
    std::vector<Thread> routes;
    std::array<Ear, 4> ears {};
    std::array<int, 4> earSent { -2, -2, -2, -2 }, earSig { -1, -1, -1, -1 };
    std::vector<Linked> live;
    std::array<uint32_t, sk::link::kTargets> seenSeq {};
    std::array<uint64_t, sk::link::kTargets> seenId {};
    std::array<bool, sk::link::kTargets> wrote {};
    std::array<sk::link::TargetInfo, sk::link::kTargets>* infos = nullptr;   // cached descriptions (large: on the heap)
    std::unique_ptr<std::array<sk::link::TargetInfo, sk::link::kTargets>> infoStore;
    int learnSrc = -1;
    std::array<uint32_t, sk::link::kTargets> learnCount {};
    juce::String lastSaved;
};
