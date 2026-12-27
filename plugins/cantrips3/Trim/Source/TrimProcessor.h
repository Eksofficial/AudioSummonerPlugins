#pragma once

#include "SkProcessor.h"
#include "TrimDsp.h"

struct TrimTraits
{
    using Dsp  = trm::Dsp;
    using View = trm::Dsp::View;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive the gain, the width and the rest
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence
    static constexpr bool kAllLayouts = true;      // LFE only, mono, stereo, quad, 5.0, 5.1, 7.1: every channel placed by type, so each has its own flip
    static constexpr int kNumParams = trm::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    static constexpr int kKeepParam = trm::pCheck;  // presets leave the monitoring Check alone
    // factory presets other than the first ("Trim", the clean start) leave each channel's level and delay and the surround flips as set
    static constexpr bool factoryKeeps (int preset, int i) { return preset > 0 && ((i >= trm::pFlip2 && i <= trm::pFlip7) || (i >= trm::pLvl0 && i <= trm::pDly7)); }
    static const sk::ParamInfo* params() { return trm::kParams; }
    static const std::vector<sk::Preset>& presets() { return trm::presets(); }
    static const char* name() { return "Trim"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return trm::help (i); }
};

using TrimProcessor = sk::SkProcessor<TrimTraits>;
