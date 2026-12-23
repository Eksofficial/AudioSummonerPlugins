#pragma once

#include "SkProcessor.h"
#include "MimicDsp.h"

struct MimicTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = mmc::Dsp;
    using View = mmc::Dsp::View;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kNumParams = mmc::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::mimic;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = mmc::pCeiling;
    static const sk::ParamInfo* params() { return mmc::kParams; }
    static const std::vector<sk::Preset>& presets() { return mmc::presets(); }
    static const char* name() { return "Mimic"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return mmc::help (i); }
};

using MimicProcessor = sk::SkProcessor<MimicTraits>;
