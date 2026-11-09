#pragma once

#include "SkProcessor.h"
#include "BehemothDsp.h"

struct BehemothTraits
{
    using Dsp  = bhm::Dsp;
    using View = bhm::Dsp::View;
    static constexpr int kNumParams = bhm::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = bhm::pCeiling;
    static constexpr int kKeepParam = bhm::pDelta;   // presets leave Delta Solo alone
    static const sk::ParamInfo* params() { return bhm::kParams; }
    static const std::vector<sk::Preset>& presets() { return bhm::presets(); }
    static const char* name() { return "Behemoth"; }
    static double tailSeconds() { return 0.5; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return bhm::help (i); }
};

using BehemothProcessor = sk::SkProcessor<BehemothTraits>;
