#pragma once

#include "SkProcessor.h"
#include "FarcallDsp.h"

struct FarcallTraits
{
    using Dsp  = fcl::Dsp;
    using View = fcl::Dsp::View;
    static constexpr int kNumParams = fcl::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::farcall;
    static constexpr bool hasMemory = true;   // your sound is saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = fcl::pCeiling;
    static const sk::ParamInfo* params() { return fcl::kParams; }
    static const std::vector<sk::Preset>& presets() { return fcl::presets(); }
    static const char* name() { return "Farcall"; }
    static double tailSeconds() { return 6.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return fcl::help (i); }
};

using FarcallProcessor = sk::SkProcessor<FarcallTraits>;
