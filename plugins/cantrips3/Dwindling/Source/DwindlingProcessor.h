#pragma once

#include "SkProcessor.h"
#include "DwindlingDsp.h"

struct DwindlingTraits
{
    using Dsp  = bro::Dsp;
    using View = bro::Dsp::View;
    static constexpr int kNumParams = bro::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::dwindling;
    static constexpr bool hasMemory = true;   // the sound the exports are made from is saved with the session
    static constexpr bool kLink = true;       // Summoner Link: Puppeteer can drive Health
    static constexpr int kCeilingParam = bro::pCeiling;
    static const sk::ParamInfo* params() { return bro::kParams; }
    static const std::vector<sk::Preset>& presets() { return bro::presets(); }
    static const char* name() { return "Dwindling"; }
    static double tailSeconds() { return 1.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return bro::help (i); }
};

using DwindlingProcessor = sk::SkProcessor<DwindlingTraits>;
