#pragma once

#include "SkProcessor.h"
#include "TonguesDsp.h"

struct TonguesTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = tng::Dsp;
    using View = tng::Dsp::View;
    static constexpr int kNumParams = tng::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::tongues;
    static constexpr bool hasMemory = true;   // your speech and the takes are saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = tng::pCeiling;
    static const sk::ParamInfo* params() { return tng::kParams; }
    static const std::vector<sk::Preset>& presets() { return tng::presets(); }
    static const char* name() { return "Tongues"; }
    static double tailSeconds() { return 0.5; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return tng::help (i); }
};

using TonguesProcessor = sk::SkProcessor<TonguesTraits>;
