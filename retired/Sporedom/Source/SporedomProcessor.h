#pragma once

#include "SkProcessor.h"
#include "SporedomDsp.h"

struct SporedomTraits
{
    using Dsp  = spdm::Dsp;
    using View = spdm::Dsp::View;
    static constexpr int kNumParams = spdm::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = spdm::pCeiling;
    static constexpr int kKeepParam = spdm::pPause;   // a preset never pauses or resumes the village
    static const sk::ParamInfo* params() { return spdm::kParams; }
    static const std::vector<sk::Preset>& presets() { return spdm::presets(); }
    static const char* name() { return "Sporedom"; }
    static double tailSeconds() { return 4.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return spdm::help (i); }
};

using SporedomProcessor = sk::SkProcessor<SporedomTraits>;
