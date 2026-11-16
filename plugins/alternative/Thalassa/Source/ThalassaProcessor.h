#pragma once

#include "SkProcessor.h"
#include "ThalassaDsp.h"

struct ThalassaTraits
{
    using Dsp  = tha::Dsp;
    using View = tha::Dsp::View;
    static constexpr int kNumParams = tha::kNumParams;
    static constexpr bool hasMemory = true;   // your recordings are saved with the session
    static constexpr int kCeilingParam = tha::pCeiling;
    static const sk::ParamInfo* params() { return tha::kParams; }
    static const std::vector<sk::Preset>& presets() { return tha::presets(); }
    static const char* name() { return "Thalassa"; }
    static double tailSeconds() { return 12.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return tha::help (i); }
};

using ThalassaProcessor = sk::SkProcessor<ThalassaTraits>;
