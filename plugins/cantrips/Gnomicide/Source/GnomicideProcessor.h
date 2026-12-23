#pragma once

#include "SkProcessor.h"
#include "GnomicideDsp.h"

struct GnomicideTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = gnm::Dsp;
    using View = gnm::Dsp::View;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kNumParams = gnm::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = gnm::pCeiling;
    static const sk::ParamInfo* params() { return gnm::kParams; }
    static const std::vector<sk::Preset>& presets() { return gnm::presets(); }
    static const char* name() { return "Gnomicide"; }
    static double tailSeconds() { return 5.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return gnm::help (i); }
};

using GnomicideProcessor = sk::SkProcessor<GnomicideTraits>;
