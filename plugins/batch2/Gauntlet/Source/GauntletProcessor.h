#pragma once

#include "SkProcessor.h"
#include "GauntletDsp.h"

struct GauntletTraits
{
    using Dsp  = gnt::Dsp;
    using View = gnt::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = gnt::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = gnt::pCeiling;
    static const sk::ParamInfo* params() { return gnt::kParams; }
    static const std::vector<sk::Preset>& presets() { return gnt::presets(); }
    static const char* name() { return "Gauntlet"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return gnt::help (i); }
};

using GauntletProcessor = sk::SkProcessor<GauntletTraits>;
