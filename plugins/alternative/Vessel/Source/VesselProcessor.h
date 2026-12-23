#pragma once

#include "SkProcessor.h"
#include "VesselDsp.h"

struct VesselTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = vsl::Multi;
    using View = vsl::Dsp::View;
    static constexpr int kNumParams = vsl::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::vessel;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr bool kSnapToggles = true;   // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr int kCeilingParam = vsl::pCeiling;
    static const sk::ParamInfo* params() { return vsl::kParams; }
    static const std::vector<sk::Preset>& presets() { return vsl::presets(); }
    static const char* name() { return "Vessel"; }
    static double tailSeconds() { return 0.1; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return vsl::help (i); }
};

using VesselProcessor = sk::SkProcessor<VesselTraits>;
