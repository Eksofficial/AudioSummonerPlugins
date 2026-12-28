#pragma once

#include "SkProcessor.h"
#include "BrambleDsp.h"

struct BrambleTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = brm::Dsp;
    using View = brm::Dsp::View;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kNumParams = brm::kNumParams;
    static constexpr bool hasMemory = true;   // your leaf recording is saved with the session
    static constexpr int kCeilingParam = brm::pCeiling;
    static const sk::ParamInfo* params() { return brm::kParams; }
    static const std::vector<sk::Preset>& presets() { return brm::presets(); }
    static const char* name() { return "Bramble"; }
    static double tailSeconds() { return 3.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return brm::help (i); }
};

using BrambleProcessor = sk::SkProcessor<BrambleTraits>;
