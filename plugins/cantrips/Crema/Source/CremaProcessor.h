#pragma once

#include "SkProcessor.h"
#include "CremaDsp.h"

struct CremaTraits
{
    using Dsp  = crm::Multi;   // surround: every pair gets its own Crema, the LFE is only delayed
    using View = crm::Dsp::View;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr bool kSnapToggles = true;
    static constexpr bool kSanitizeInput = true;
    static constexpr int kNumParams = crm::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = crm::pCeiling;
    static const sk::ParamInfo* params() { return crm::kParams; }
    static const std::vector<sk::Preset>& presets() { return crm::presets(); }
    static const char* name() { return "Crema"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return crm::help (i); }
};

using CremaProcessor = sk::SkProcessor<CremaTraits>;
