#pragma once

#include "SkProcessor.h"
#include "PlateDsp.h"

struct PlateTraits
{
    using Dsp  = plt::Dsp;
    using View = plt::Dsp::View;
    static constexpr int kNumParams = plt::kNumParams;
    static constexpr bool hasMemory = true;   // your own sounds (contacts, rustle, creaks)
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = plt::pCeiling;
    static const sk::ParamInfo* params() { return plt::kParams; }
    static const std::vector<sk::Preset>& presets() { return plt::presets(); }
    static const char* name() { return "Plate"; }
    static double tailSeconds() { return 3.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return plt::help (i); }
};

using PlateProcessor = sk::SkProcessor<PlateTraits>;
