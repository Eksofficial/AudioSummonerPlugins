#pragma once

#include "SkProcessor.h"
#include "GoblinGateDsp.h"

struct GoblinGateTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = ggt::Dsp;
    using View = ggt::Dsp::View;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kNumParams = ggt::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::goblingate;
    static constexpr bool hasMemory = true;   // your sound is saved with the session
    static constexpr int kCeilingParam = ggt::pCeiling;
    static const sk::ParamInfo* params() { return ggt::kParams; }
    static const std::vector<sk::Preset>& presets() { return ggt::presets(); }
    static const char* name() { return "GoblinGate"; }
    static double tailSeconds() { return 0.1; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return ggt::help (i); }
};

using GoblinGateProcessor = sk::SkProcessor<GoblinGateTraits>;
