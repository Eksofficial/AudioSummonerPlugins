#pragma once

#include "SkProcessor.h"
#include "LootDsp.h"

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
    static const sk::ParamInfo* params() { return lot::kParams; }
    static const std::vector<sk::Preset>& presets() { return lot::presets(); }
    static const char* name() { return "Loot"; }
    static double tailSeconds() { return 10.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return lot::help (i); }
};

using LootProcessor = sk::SkProcessor<LootTraits>;
