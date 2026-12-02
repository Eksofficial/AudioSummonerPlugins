#pragma once

#include "SkProcessor.h"
#include "TumblerDsp.h"

struct TumblerTraits
{
    using Dsp  = tmb::Dsp;
    using View = tmb::Dsp::View;
    static constexpr int kNumParams = tmb::kNumParams;
    static constexpr bool hasMemory = true;   // the recordings (eight slots) are saved with the session
    static constexpr bool kLink = true;       // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = tmb::pCeiling;
    static const sk::ParamInfo* params() { return tmb::kParams; }
    static const std::vector<sk::Preset>& presets() { return tmb::presets(); }
    static const char* name() { return "Tumbler"; }
    static double tailSeconds() { return 2.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return tmb::help (i); }
};

using TumblerProcessor = sk::SkProcessor<TumblerTraits>;
