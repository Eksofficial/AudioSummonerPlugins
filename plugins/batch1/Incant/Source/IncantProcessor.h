#pragma once

#include "SkProcessor.h"
#include "IncantDsp.h"

struct IncantTraits
{
    using Dsp  = inc::Dsp;
    using View = inc::Dsp::View;
    static constexpr int kNumParams = inc::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::incant;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = inc::pCeiling;
    static const sk::ParamInfo* params() { return inc::kParams; }
    static const std::vector<sk::Preset>& presets() { return inc::presets(); }
    static const char* name() { return "Incant"; }
    static double tailSeconds() { return 16.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return inc::help (i); }
};

using IncantProcessor = sk::SkProcessor<IncantTraits>;
