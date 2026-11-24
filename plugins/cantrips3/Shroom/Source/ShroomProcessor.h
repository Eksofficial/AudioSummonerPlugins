#pragma once

#include "SkProcessor.h"
#include "ShroomDsp.h"

struct ShroomTraits
{
    using Dsp  = shr::Dsp;
    using View = shr::Dsp::View;
    static constexpr int kNumParams = shr::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::shroom;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = shr::pCeiling;
    static const sk::ParamInfo* params() { return shr::kParams; }
    static const std::vector<sk::Preset>& presets() { return shr::presets(); }
    static const char* name() { return "Shroom"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return shr::help (i); }
};

using ShroomProcessor = sk::SkProcessor<ShroomTraits>;
