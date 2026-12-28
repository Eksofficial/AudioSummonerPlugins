#pragma once

#include "SkProcessor.h"
#include "ChangelingDsp.h"

struct ChangelingTraits
{
    using Dsp  = chn::Dsp;
    using View = chn::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = chn::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::changeling;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = -1;
    static constexpr int kKeepParam = chn::pDelta;   // presets leave Delta Solo alone
    static const sk::ParamInfo* params() { return chn::kParams; }
    static const std::vector<sk::Preset>& presets() { return chn::presets(); }
    static const char* name() { return "Changeling"; }
    static double tailSeconds() { return 0.8; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return chn::help (i); }
};

using ChangelingProcessor = sk::SkProcessor<ChangelingTraits>;
