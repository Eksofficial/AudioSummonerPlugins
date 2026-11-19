#pragma once

#include "SkProcessor.h"
#include "QuarrelDsp.h"

struct QuarrelTraits
{
    using Dsp  = qrl::Dsp;
    using View = qrl::Dsp::View;
    static constexpr int kNumParams = qrl::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = qrl::pCeiling;
    static const sk::ParamInfo* params() { return qrl::kParams; }
    static const std::vector<sk::Preset>& presets() { return qrl::presets(); }
    static const char* name() { return "Quarrel"; }
    static double tailSeconds() { return 3.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return qrl::help (i); }
};

using QuarrelProcessor = sk::SkProcessor<QuarrelTraits>;
