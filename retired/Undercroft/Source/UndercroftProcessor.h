#pragma once

#include "SkProcessor.h"
#include "UndercroftDsp.h"

struct UndercroftTraits
{
    using Dsp  = ucr::Dsp;
    using View = ucr::Dsp::View;
    static constexpr int kNumParams = ucr::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::undercroft;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = ucr::pCeiling;
    static const sk::ParamInfo* params() { return ucr::kParams; }
    static const std::vector<sk::Preset>& presets() { return ucr::presets(); }
    static const char* name() { return "Undercroft"; }
    static double tailSeconds() { return 10.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return ucr::help (i); }
};

using UndercroftProcessor = sk::SkProcessor<UndercroftTraits>;
