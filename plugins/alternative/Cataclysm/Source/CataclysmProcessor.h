#pragma once

#include "SkProcessor.h"
#include "CataclysmDsp.h"

struct CataclysmTraits
{
    using Dsp  = cat::Dsp;
    using View = cat::Dsp::View;
    static constexpr int kNumParams = cat::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::cataclysm;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = cat::pCeiling;
    static const sk::ParamInfo* params() { return cat::kParams; }
    static const std::vector<sk::Preset>& presets() { return cat::presets(); }
    static const char* name() { return "Cataclysm"; }
    static double tailSeconds() { return 12.0; }   // the Cavern rings out
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return cat::help (i); }
};

using CataclysmProcessor = sk::SkProcessor<CataclysmTraits>;
