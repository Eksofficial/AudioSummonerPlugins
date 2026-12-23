#pragma once

#include "SkProcessor.h"
#include "HorizonDsp.h"

struct HorizonTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = hzn::Dsp;
    using View = hzn::Dsp::View;
    static constexpr int kNumParams = hzn::kNumParams;
    static constexpr bool hasMemory = true;   // the sound you drop in is saved with the session
    static constexpr bool kLink = true;       // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return hzn::kParams; }
    static const std::vector<sk::Preset>& presets() { return hzn::presets(); }
    static const char* name() { return "Horizon"; }
    static double tailSeconds() { return 0.5; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return hzn::help (i); }
};

using HorizonProcessor = sk::SkProcessor<HorizonTraits>;
