#pragma once

#include "SkProcessor.h"
#include "HeraldDsp.h"

struct HeraldTraits
{
    using Dsp  = hrl::Dsp;
    using View = hrl::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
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
