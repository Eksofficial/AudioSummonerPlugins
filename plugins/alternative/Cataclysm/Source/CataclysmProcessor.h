#pragma once

#include "SkProcessor.h"
#include "SkPairMulti.h"
#include "CataclysmDsp.h"

struct CataclysmTraits
{
    using Dsp  = sk::PairMulti<cat::Dsp>;   // surround: one engine per channel pair (SkPairMulti.h)
    using View = cat::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = cat::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::cataclysm;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = cat::pCeiling;
    static constexpr int kKeepParam = cat::pListen;   // Solo Added is a way of listening, not part of a preset
    static const sk::ParamInfo* params() { return cat::kParams; }
    static const std::vector<sk::Preset>& presets() { return cat::presets(); }
    static const char* name() { return "Cataclysm"; }
    static double tailSeconds() { return 1.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return cat::help (i); }
};

using CataclysmProcessor = sk::SkProcessor<CataclysmTraits>;
