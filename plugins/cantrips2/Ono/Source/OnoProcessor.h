#pragma once

#include "SkProcessor.h"
#include "OnoDsp.h"

struct OnoTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = ono::Dsp;
    using View = ono::Dsp::View;
    static constexpr int kNumParams = ono::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::ono;
    static constexpr bool hasMemory = true;   // your performance and the takes are saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = ono::pCeiling;
    static constexpr int kKeepParam = ono::pSource;   // presets keep Auto Voice / Your Performance as it is
    static const sk::ParamInfo* params() { return ono::kParams; }
    static const std::vector<sk::Preset>& presets() { return ono::presets(); }
    static const char* name() { return "ONO"; }
    static double tailSeconds() { return 0.5; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return ono::help (i); }
};

using OnoProcessor = sk::SkProcessor<OnoTraits>;
