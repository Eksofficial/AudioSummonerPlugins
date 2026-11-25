#pragma once

#include "SkProcessor.h"
#include "ConflagrationDsp.h"

struct ConflagrationTraits
{
    using Dsp  = cfl::Dsp;
    using View = cfl::Dsp::View;
    static constexpr int kNumParams = cfl::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::conflagration;   // paid
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;                                   // Summoner Link: Puppeteer can move the Slots
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return cfl::kParams; }
    static const std::vector<sk::Preset>& presets() { return cfl::presets(); }
    static const char* name() { return "Conflagration"; }
    static double tailSeconds() { return 4.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return cfl::help (i); }
};

using ConflagrationProcessor = sk::SkProcessor<ConflagrationTraits>;
