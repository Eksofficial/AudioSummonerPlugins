#pragma once

#include "SkProcessor.h"
#include "ReliquaryDsp.h"

struct ReliquaryTraits
{
    using Dsp  = rlq::Dsp;
    using View = rlq::Dsp::View;
    static constexpr int kNumParams = rlq::kNumParams;
    static constexpr bool hasMemory = true;   // your sound is saved with the session
    static constexpr int kCeilingParam = rlq::pCeiling;
    static const sk::ParamInfo* params() { return rlq::kParams; }
    static const std::vector<sk::Preset>& presets() { return rlq::presets(); }
    static const char* name() { return "Reliquary"; }
    static double tailSeconds() { return 25.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return rlq::help (i); }
};

using ReliquaryProcessor = sk::SkProcessor<ReliquaryTraits>;
