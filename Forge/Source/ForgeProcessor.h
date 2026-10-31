#pragma once

#include "SkProcessor.h"
#include "ForgeDsp.h"

struct ForgeTraits
{
    using Dsp  = frg::Dsp;
    using View = frg::Dsp::View;
    static constexpr int kNumParams = frg::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = frg::pCeiling;
    static const sk::ParamInfo* params() { return frg::specs; }
    static const std::vector<sk::Preset>& presets() { return frg::presets(); }
    static const char* name() { return frg::name(); }
    static double tailSeconds() { return frg::tailSeconds(); }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return frg::help (i); }
};

using ForgeProcessor = sk::SkProcessor<ForgeTraits>;
