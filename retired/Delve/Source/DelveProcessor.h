#pragma once

#include "SkProcessor.h"
#include "DelveDsp.h"

struct DelveTraits
{
    using Dsp  = dlv::Dsp;
    using View = dlv::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = dlv::kNumParams;
    static constexpr bool hasMemory = false;       // it makes every sound itself
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive Tension, Combat, Location and every place's dials
    static constexpr int kCeilingParam = dlv::pCeiling;
    static const sk::ParamInfo* params() { return dlv::paramTable(); }
    static const std::vector<sk::Preset>& presets() { return dlv::presets(); }
    static const char* name() { return "Delve"; }
    static double tailSeconds() { return 4.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return dlv::help (i); }
};

using DelveProcessor = sk::SkProcessor<DelveTraits>;
