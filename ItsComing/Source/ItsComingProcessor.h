#pragma once

#include "SkProcessor.h"
#include "ItsComingDsp.h"

struct ItsComingTraits
{
    using Dsp  = itc::Dsp;
    using View = itc::Dsp::View;
    static constexpr int kNumParams = itc::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = itc::pCeiling;
    static const sk::ParamInfo* params() { return itc::kParams; }
    static const std::vector<sk::Preset>& presets() { return itc::presets(); }
    static const char* name() { return "ItsComing"; }
    static double tailSeconds() { return 10.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return itc::help (i); }
};

using ItsComingProcessor = sk::SkProcessor<ItsComingTraits>;
