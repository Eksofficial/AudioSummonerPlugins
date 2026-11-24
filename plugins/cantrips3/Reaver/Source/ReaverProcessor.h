#pragma once

#include "SkProcessor.h"
#include "ReaverDsp.h"

struct ReaverTraits
{
    using Dsp  = rvr::Dsp;
    using View = rvr::Dsp::View;
    static constexpr int kNumParams = rvr::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::reaver;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = rvr::pCeiling;
    static const sk::ParamInfo* params() { return rvr::kParams; }
    static const std::vector<sk::Preset>& presets() { return rvr::presets(); }
    static const char* name() { return "Reaver"; }
    static double tailSeconds() { return 0.1; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return rvr::help (i); }
};

using ReaverProcessor = sk::SkProcessor<ReaverTraits>;
