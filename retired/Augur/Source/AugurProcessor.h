#pragma once

#include "SkProcessor.h"
#include "AugurDsp.h"

struct AugurTraits
{
    using Dsp  = aug::Dsp;
    using View = aug::Dsp::View;
    static constexpr int kNumParams = aug::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::augur;
    static constexpr bool hasMemory = true;   // your ambience is saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = -1;   // no limiter: the tone only fills gaps
    static const sk::ParamInfo* params() { return aug::kParams; }
    static const std::vector<sk::Preset>& presets() { return aug::presets(); }
    static const char* name() { return "Augur"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return aug::help (i); }
};

using AugurProcessor = sk::SkProcessor<AugurTraits>;
