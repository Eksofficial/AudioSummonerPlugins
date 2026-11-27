#pragma once

#include "SkProcessor.h"
#include "CanopyDsp.h"

struct CanopyTraits
{
    using Dsp  = cny::Dsp;
    using View = cny::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = cny::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::canopy;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return cny::kParams; }
    static const std::vector<sk::Preset>& presets() { return cny::presets(); }
    static const char* name() { return "Canopy"; }
    static double tailSeconds() { return 4.0; }   // the room rings out
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return cny::help (i); }
};

using CanopyProcessor = sk::SkProcessor<CanopyTraits>;
