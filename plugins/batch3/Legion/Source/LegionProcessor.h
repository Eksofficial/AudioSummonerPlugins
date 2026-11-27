#pragma once

#include "SkProcessor.h"
#include "LegionDsp.h"

struct LegionTraits
{
    using Dsp  = lgn::Dsp;
    using View = lgn::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = lgn::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::legion;
    static constexpr bool hasMemory = true;   // your sounds are saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = lgn::pCeiling;
    static const sk::ParamInfo* params() { return lgn::kParams; }
    static const std::vector<sk::Preset>& presets() { return lgn::presets(); }
    static const char* name() { return "Legion"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return lgn::help (i); }
};

using LegionProcessor = sk::SkProcessor<LegionTraits>;
