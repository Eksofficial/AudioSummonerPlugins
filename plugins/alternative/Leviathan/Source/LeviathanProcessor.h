#pragma once

#include "SkProcessor.h"
#include "LeviathanDsp.h"

struct LeviathanTraits
{
    using Dsp  = lvt::Dsp;
    using View = lvt::Dsp::View;
    static constexpr int kNumParams = lvt::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::leviathan;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = lvt::pCeiling;
    static const sk::ParamInfo* params() { return lvt::kParams; }
    static const std::vector<sk::Preset>& presets() { return lvt::presets(); }
    static const char* name() { return "Leviathan"; }
    static double tailSeconds() { return 16.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return lvt::help (i); }
};

using LeviathanProcessor = sk::SkProcessor<LeviathanTraits>;
