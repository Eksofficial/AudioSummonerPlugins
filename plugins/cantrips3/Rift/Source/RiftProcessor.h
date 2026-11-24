#pragma once

#include "SkProcessor.h"
#include "RiftDsp.h"

struct RiftTraits
{
    using Dsp  = rft::Dsp;
    using View = rft::Dsp::View;
    static constexpr int kNumParams = rft::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::rift;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = rft::pCeiling;
    static constexpr int kKeepParam = rft::pMono;   // presets leave Mono Check alone
    static const sk::ParamInfo* params() { return rft::kParams; }
    static const std::vector<sk::Preset>& presets() { return rft::presets(); }
    static const char* name() { return "Rift"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return rft::help (i); }
};

using RiftProcessor = sk::SkProcessor<RiftTraits>;
