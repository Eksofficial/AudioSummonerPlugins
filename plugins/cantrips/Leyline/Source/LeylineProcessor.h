#pragma once

#include "SkProcessor.h"
#include "LeylineDsp.h"

struct LeylineTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = lyl::Multi;   // surround: the front pair levels, every pair gets its gain
    using View = lyl::Dsp::View;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kNumParams = lyl::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::leyline;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = lyl::pCeiling;
    static constexpr int kKeepFirst = lyl::pLook, kKeepLast = lyl::pOriginal;   // presets leave Look-ahead and Hear Original alone
    static const sk::ParamInfo* params() { return lyl::kParams; }
    static const std::vector<sk::Preset>& presets() { return lyl::presets(); }
    static const char* name() { return "Leyline"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return lyl::help (i); }
};

using LeylineProcessor = sk::SkProcessor<LeylineTraits>;
