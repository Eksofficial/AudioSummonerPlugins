#pragma once

#include "SkProcessor.h"
#include "LootDsp.h"
#include <array>
#include <memory>

struct LootTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = lot::Dsp;
    using View = lot::Dsp::View;
    static constexpr int kNumParams = lot::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::loot;
    static constexpr bool hasMemory = true;   // your sound is saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = lot::pCeiling;
    // presets leave the way you use it alone (3.0.0): Trigger, Dry Input and Loot Level, as the Ceiling
    static constexpr int kKeepParam = lot::pTrigger, kKeepFirst = lot::pDry, kKeepLast = lot::pOutput;
    static const sk::ParamInfo* params() { return lot::kParams; }
    static const std::vector<sk::Preset>& presets() { return lot::presets(); }
    static const char* name() { return "Loot"; }
    static double tailSeconds() { return 10.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return lot::help (i); }
};

// Undo (3.0.0) covers the sounds too, so its history lives with the plugin, not with the window. Message thread only.
struct LootSound { std::vector<float> audio, meta; std::array<juce::String, 4> names; };
struct LootSnap { std::vector<float> params; unsigned int seed = 0; std::shared_ptr<const LootSound> sound; };

class LootProcessor : public sk::SkProcessor<LootTraits>
{
public:
    std::vector<LootSnap> undone, done;              // redo and undo, newest last
    LootSnap now;                                    // what the history last saw
    std::array<int, 4> namedCaptures {};             // recordings the window has named, per slot (a take made while it was closed is named when it opens)
    std::vector<unsigned int> takes;                 // the takes heard so far, oldest first (the first is the one you started with)
    int takeAt = 0;                                  // which of them is playing
    std::atomic<int> stateGen { 0 };                 // the host restored a session: the history starts again

    void setStateInformation (const void* data, int size) override
    {
        sk::SkProcessor<LootTraits>::setStateInformation (data, size);
        stateGen.fetch_add (1);
    }
};
