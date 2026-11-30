#pragma once

#include "SkProcessor.h"
#include "BeastiaryDsp.h"

struct BeastiaryTraits
{
    using Dsp  = bst::Dsp;
    using View = bst::Dsp::View;
    static constexpr int kNumParams = bst::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::beastiary;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kCeilingParam = bst::pCeiling;
    static const sk::ParamInfo* params() { return bst::kParams; }
    static const std::vector<sk::Preset>& presets() { return bst::presets(); }
    static const char* name() { return "Beastiary"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return bst::help (i); }
};

using BeastiaryProcessor = sk::SkProcessor<BeastiaryTraits>;
