#pragma once

#include "SkProcessor.h"
#include "TemperDsp.h"

struct TemperTraits
{
    using Dsp  = tpr::Dsp;
    using View = tpr::Dsp::View;
    static constexpr int kNumParams = tpr::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::forgefire;   // (the licence product Temper inherited from Forge-fire: same keys and bundles)
    static constexpr bool hasMemory = true;   // the sound the stems are rendered from is saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = tpr::pCeiling;
    static const sk::ParamInfo* params() { return tpr::kParams; }
    static const std::vector<sk::Preset>& presets() { return tpr::presets(); }
    static const char* name() { return "Temper"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return tpr::help (i); }
};

using TemperProcessor = sk::SkProcessor<TemperTraits>;
