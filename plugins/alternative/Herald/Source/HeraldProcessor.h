#pragma once

#include "SkProcessor.h"
#include "HeraldDsp.h"

struct HeraldTraits
{
    using Dsp  = hrl::Dsp;
    using View = hrl::Dsp::View;
    static constexpr int kNumParams = hrl::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = hrl::pCeiling;
    static constexpr int kKeepFirst = hrl::pMode, kKeepLast = hrl::pLatency;   // presets leave Mode, Scan and Look-ahead alone
    static const sk::ParamInfo* params() { return hrl::kParams; }
    static const std::vector<sk::Preset>& presets() { return hrl::presets(); }
    static const char* name() { return "Herald"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return hrl::help (i); }
};

using HeraldProcessor = sk::SkProcessor<HeraldTraits>;
