#pragma once

#include "SkProcessor.h"
#include "SlumberDsp.h"

struct SlumberTraits
{
    using Dsp  = slm::Dsp;
    using View = slm::Dsp::View;
    static constexpr int kNumParams = slm::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::slumber;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return slm::params(); }
    static const std::vector<sk::Preset>& presets() { return slm::presets(); }
    static const char* name() { return "Slumber"; }
    static double tailSeconds() { return 14.0; }   // the fog and the echo ring out (Freeze holds them until released)
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return slm::help (i); }
};

using SlumberProcessor = sk::SkProcessor<SlumberTraits>;
