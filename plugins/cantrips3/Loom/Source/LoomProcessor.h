#pragma once

#include "SkProcessor.h"
#include "LoomDsp.h"

struct LoomTraits
{
    using Dsp  = lom::Dsp;
    using View = lom::Dsp::View;
    static constexpr int kNumParams = lom::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = lom::pCeiling;
    static const sk::ParamInfo* params() { return lom::kParams; }
    static const std::vector<sk::Preset>& presets() { return lom::presets(); }
    static const char* name() { return "Loom"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return lom::help (i); }
};

using LoomProcessor = sk::SkProcessor<LoomTraits>;
