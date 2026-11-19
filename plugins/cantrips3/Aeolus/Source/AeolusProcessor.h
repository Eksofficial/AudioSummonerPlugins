#pragma once

#include "SkProcessor.h"
#include "AeolusDsp.h"

struct AeolusTraits
{
    using Dsp  = aeo::Dsp;
    using View = aeo::Dsp::View;
    static constexpr int kNumParams = aeo::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::ringsong;   // (the licence product Aeolus inherited from Ring-song: same keys and bundles)
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = aeo::pCeiling;
    static const sk::ParamInfo* params() { return aeo::kParams; }
    static const std::vector<sk::Preset>& presets() { return aeo::presets(); }
    static const char* name() { return "Aeolus"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return aeo::help (i); }
};

using AeolusProcessor = sk::SkProcessor<AeolusTraits>;
