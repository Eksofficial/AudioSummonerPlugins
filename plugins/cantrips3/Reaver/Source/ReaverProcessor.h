#pragma once

#include "SkProcessor.h"
#include "ReaverDsp.h"

struct ReaverTraits
{
    using Dsp  = rvr::Dsp;
    using View = rvr::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = rvr::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::reaver;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = rvr::pCeiling;
    static const sk::ParamInfo* params() { return rvr::kParams; }
    static const std::vector<sk::Preset>& presets() { return rvr::presets(); }
    static const char* name() { return "Reaver"; }
    static double tailSeconds() { return 0.1; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return rvr::help (i); }
};

using ReaverProcessor = sk::SkProcessor<ReaverTraits>;
