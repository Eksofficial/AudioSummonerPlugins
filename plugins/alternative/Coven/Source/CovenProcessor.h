#pragma once

#include "SkProcessor.h"
#include "CovenDsp.h"

// The engine has sidechain() and setPlayhead(): the kit gives the plugin an optional
// "Sidechain" input bus (mono / stereo) and the host's timeline position.
struct CovenTraits
{
    using Dsp  = cov::Dsp;
    using View = cov::Dsp::View;
    static constexpr int kNumParams = cov::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::coven;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = -1;
    static constexpr int kKeepFirst = cov::pGroup, kKeepLast = cov::pScHolds;   // presets leave Group, Link, Sidechain Holds alone
    static const sk::ParamInfo* params() { return cov::kParams; }
    static const std::vector<sk::Preset>& presets() { return cov::presets(); }
    static const char* name() { return "Coven"; }
    static double tailSeconds() { return 0.05; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return cov::help (i); }
};

using CovenProcessor = sk::SkProcessor<CovenTraits>;
