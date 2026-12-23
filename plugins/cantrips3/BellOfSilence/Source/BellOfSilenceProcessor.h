#pragma once

#include "SkProcessor.h"
#include "BellOfSilenceDsp.h"

struct BellOfSilenceTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = bos::Dsp;
    using View = bos::Dsp::View;
    static constexpr int kNumParams = bos::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = bos::pCeiling;
    static const sk::ParamInfo* params() { return bos::kParams; }
    static const std::vector<sk::Preset>& presets() { return bos::presets(); }
    static const char* name() { return "Bell of Silence"; }
    static double tailSeconds() { return 6.0; }   // the bell rings out
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return bos::help (i); }
};

using BellOfSilenceProcessor = sk::SkProcessor<BellOfSilenceTraits>;
