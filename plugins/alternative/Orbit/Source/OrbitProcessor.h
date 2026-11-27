#pragma once

#include "SkProcessor.h"
#include "OrbitDsp.h"

struct OrbitTraits
{
    using Dsp  = orb::Dsp;
    using View = orb::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = orb::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kAllLayouts = true;   // quad, 5.0, 5.1, 7.1 (and the rest, passed through): channels placed by type
    static constexpr bool kLink = true;         // Summoner Link: Puppeteer can drive Azimuth, Elevation, Distance, Yaw, Spin...
    static constexpr int kCeilingParam = orb::pCeiling;
    static const sk::ParamInfo* params() { return orb::kParams; }
    static const std::vector<sk::Preset>& presets() { return orb::presets(); }
    static const char* name() { return "Orbit"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return orb::help (i); }
};

using OrbitProcessor = sk::SkProcessor<OrbitTraits>;
