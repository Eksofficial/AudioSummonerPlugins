#pragma once

#include "SkProcessor.h"
#include "OuroborosDsp.h"

struct OuroborosTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = our::Dsp;
    using View = our::Dsp::View;
    static constexpr int kNumParams = our::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::ouroboros;
    static constexpr bool hasMemory = true;   // your sound is saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = our::pCeiling;
    static const sk::ParamInfo* params() { return our::kParams; }
    static const std::vector<sk::Preset>& presets() { return our::presets(); }
    static const char* name() { return "Ouroboros"; }
    static double tailSeconds() { return 3.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return our::help (i); }
};

using OuroborosProcessor = sk::SkProcessor<OuroborosTraits>;
