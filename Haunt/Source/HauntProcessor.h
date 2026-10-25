#pragma once

#include "SkProcessor.h"
#include "HauntDsp.h"

struct HauntTraits
{
    using Dsp  = hnt::Dsp;
    using View = hnt::Dsp::View;
    static constexpr int kNumParams = hnt::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = hnt::pCeiling;
    static const sk::ParamInfo* params() { return hnt::kParams; }
    static const std::vector<sk::Preset>& presets() { return hnt::presets(); }
    static const char* name() { return "Haunt"; }
    static double tailSeconds() { return 20.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
};

using HauntProcessor = sk::SkProcessor<HauntTraits>;
