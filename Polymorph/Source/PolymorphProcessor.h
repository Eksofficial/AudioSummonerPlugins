#pragma once

#include "SkProcessor.h"
#include "PolymorphDsp.h"

struct PolymorphTraits
{
    using Dsp  = poly::Dsp;
    using View = poly::Dsp::View;
    static constexpr int kNumParams = poly::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = poly::pCeiling;
    static const sk::ParamInfo* params() { return poly::kParams; }
    static const std::vector<sk::Preset>& presets() { return poly::presets(); }
    static const char* name() { return "Polymorph"; }
    static double tailSeconds() { return 3.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return poly::help (i); }
};

using PolymorphProcessor = sk::SkProcessor<PolymorphTraits>;
