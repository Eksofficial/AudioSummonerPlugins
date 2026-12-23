#pragma once

#include "SkProcessor.h"
#include "CongregationDsp.h"

struct CongregationTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = cng::Dsp;
    using View = cng::Dsp::View;
    static constexpr int kNumParams = cng::kNumParams;
    static constexpr bool hasMemory = true;   // your voice is saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = cng::pCeiling;
    static const sk::ParamInfo* params() { return cng::kParams; }
    static const std::vector<sk::Preset>& presets() { return cng::presets(); }
    static const char* name() { return "Congregation"; }
    static double tailSeconds() { return 6.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return cng::help (i); }
};

using CongregationProcessor = sk::SkProcessor<CongregationTraits>;
