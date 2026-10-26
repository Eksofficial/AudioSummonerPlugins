#pragma once

#include "SkProcessor.h"
#include "HearthDsp.h"

struct HearthTraits
{
    using Dsp  = hth::Dsp;
    using View = hth::Dsp::View;
    static constexpr int kNumParams = hth::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::hearth;
    static constexpr bool hasMemory = true;   // the learned voices are saved with the session
    static constexpr int kCeilingParam = hth::pCeiling;
    static const sk::ParamInfo* params() { return hth::kParams; }
    static const std::vector<sk::Preset>& presets() { return hth::presets(); }
    static const char* name() { return "Hearth"; }
    static const char* help (int i) { return hth::help (i); }
    static double tailSeconds() { return 4.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
};

using HearthProcessor = sk::SkProcessor<HearthTraits>;
