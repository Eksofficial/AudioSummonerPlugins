#pragma once

#include "SkProcessor.h"
#include "SkPairMulti.h"
#include "AetherDsp.h"

struct AetherTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = sk::PairMulti<aet::Dsp, true>;   // surround: one engine per channel pair (SkPairMulti.h)
    using View = aet::Dsp::View;
    static constexpr int kNumParams = aet::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::aether;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return aet::kParams; }
    static const std::vector<sk::Preset>& presets() { return aet::presets(); }
    static const char* name() { return "Aether"; }
    static double tailSeconds() { return 0.2; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return aet::help (i); }
};

using AetherProcessor = sk::SkProcessor<AetherTraits>;
