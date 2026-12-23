#pragma once

#include "SkProcessor.h"
#include "SkPairMulti.h"
#include "ConfluxDsp.h"

struct ConfluxTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = sk::PairMulti<cfx::Dsp>;   // surround: one engine per channel pair (SkPairMulti.h)
    using View = cfx::Dsp::View;
    static constexpr int kNumParams = cfx::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::conflux;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = cfx::pCeiling;
    static const sk::ParamInfo* params() { return cfx::kParams; }
    static const std::vector<sk::Preset>& presets() { return cfx::presets(); }
    static const char* name() { return "Conflux"; }
    static double tailSeconds() { return 12.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return cfx::help (i); }
};

using ConfluxProcessor = sk::SkProcessor<ConfluxTraits>;
