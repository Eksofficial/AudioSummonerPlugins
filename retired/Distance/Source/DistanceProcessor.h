#pragma once

#include "SkProcessor.h"
#include "DistanceDsp.h"

struct DistanceTraits
{
    using Dsp  = dst::Dsp;
    using View = dst::Dsp::View;
    static constexpr int kNumParams = dst::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = dst::pCeiling;
    static const sk::ParamInfo* params() { return dst::kParams; }
    static const std::vector<sk::Preset>& presets() { return dst::presets(); }
    static const char* name() { return "Distance"; }
    static double tailSeconds() { return 4.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return dst::help (i); }
};

using DistanceProcessor = sk::SkProcessor<DistanceTraits>;
