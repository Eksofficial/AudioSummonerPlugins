#pragma once

#include "SkProcessor.h"
#include "PortalDsp.h"

struct PortalTraits
{
    using Dsp  = prt::Dsp;
    using View = prt::Dsp::View;
    static constexpr int kNumParams = prt::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::portal;
    static constexpr bool hasMemory = false;   // (1.10: a real-time effect: no recorded or loaded sound)
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = prt::pCeiling;
    static const sk::ParamInfo* params() { return prt::kParams; }
    static const std::vector<sk::Preset>& presets() { return prt::presets(); }
    static const char* name() { return "Portal"; }
    static double tailSeconds() { return 10.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return prt::help (i); }
};

using PortalProcessor = sk::SkProcessor<PortalTraits>;
