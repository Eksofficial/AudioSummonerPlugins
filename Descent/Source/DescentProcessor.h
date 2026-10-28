#pragma once

#include "SkProcessor.h"
#include "DescentDsp.h"

struct DescentTraits
{
    using Dsp  = dsc::Dsp;
    using View = dsc::Dsp::View;
    static constexpr int kNumParams = dsc::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = dsc::pCeiling;
    static const sk::ParamInfo* params() { return dsc::kParams; }
    static const std::vector<sk::Preset>& presets() { return dsc::presets(); }
    static const char* name() { return "Descent"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return dsc::help (i); }
};

using DescentProcessor = sk::SkProcessor<DescentTraits>;
