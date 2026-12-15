#pragma once

#include "SkProcessor.h"
#include "PenroseDsp.h"

struct PenroseTraits
{
    using Dsp  = pen::Dsp;
    using View = pen::Dsp::View;
    static constexpr int kNumParams = pen::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::penrose;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = pen::pCeiling;
    static const sk::ParamInfo* params() { return pen::kParams; }
    static const std::vector<sk::Preset>& presets() { return pen::presets(); }
    static const char* name() { return "Penrose"; }
    static double tailSeconds() { return 3.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return pen::help (i); }
};

using PenroseProcessor = sk::SkProcessor<PenroseTraits>;
