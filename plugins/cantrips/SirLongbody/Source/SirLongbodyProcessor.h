#pragma once

#include "SkProcessor.h"
#include "SirLongbodyDsp.h"

struct SirLongbodyTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = slb::Dsp;
    using View = slb::Dsp::View;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kNumParams = slb::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::sirlongbody;
    static constexpr bool hasMemory = true;   // your sound is saved with the session
    static constexpr int kCeilingParam = slb::pCeiling;
    static const sk::ParamInfo* params() { return slb::kParams; }
    static const std::vector<sk::Preset>& presets() { return slb::presets(); }
    static const char* name() { return "SirLongbody"; }
    static double tailSeconds() { return 0.1; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return slb::help (i); }
};

using SirLongbodyProcessor = sk::SkProcessor<SirLongbodyTraits>;
