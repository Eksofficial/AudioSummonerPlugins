#pragma once

#include "SkProcessor.h"
#include "ExorcistDsp.h"

struct ExorcistTraits
{
    using Dsp  = exo::Dsp;
    using View = exo::Dsp::View;
    static constexpr int kNumParams = exo::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::exorcist;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = exo::pCeiling;
    static constexpr int kKeepParam = exo::pListen;   // presets leave Listen alone
    static const sk::ParamInfo* params() { return exo::kParams; }
    static const std::vector<sk::Preset>& presets() { return exo::presets(); }
    static const char* name() { return "Exorcist"; }
    static double tailSeconds() { return 0.1; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return exo::help (i); }
};

using ExorcistProcessor = sk::SkProcessor<ExorcistTraits>;
