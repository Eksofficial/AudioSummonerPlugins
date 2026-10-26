#pragma once

#include "SkProcessor.h"
#include "WeathercallerDsp.h"

struct WeathercallerTraits
{
    using Dsp  = wth::Dsp;
    using View = wth::Dsp::View;
    static constexpr int kNumParams = wth::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::weathercaller;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = wth::pCeiling;
    static const sk::ParamInfo* params() { return wth::kParams; }
    static const std::vector<sk::Preset>& presets() { return wth::presets(); }
    static const char* name() { return "Weathercaller"; }
    static double tailSeconds() { return 6.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return wth::help (i); }
};

using WeathercallerProcessor = sk::SkProcessor<WeathercallerTraits>;
