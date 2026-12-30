#pragma once

#include "SkProcessor.h"
#include "SiegecraftDsp.h"

struct SiegecraftTraits
{
    using Dsp  = sgc::Dsp;
    using View = sgc::Dsp::View;
    static constexpr int kNumParams = sgc::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::siegecraft;
    static constexpr bool hasMemory = true;   // your sounds are saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kCeilingParam = sgc::pCeiling;
    static constexpr int kKeepParam = sgc::pFollow;   // presets leave Follow Timeline as it is
    static const sk::ParamInfo* params() { return sgc::kParams; }
    static const std::vector<sk::Preset>& presets() { return sgc::presets(); }
    static const char* name() { return "Siegecraft"; }
    static double tailSeconds() { return 10.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return sgc::help (i); }
};

using SiegecraftProcessor = sk::SkProcessor<SiegecraftTraits>;
