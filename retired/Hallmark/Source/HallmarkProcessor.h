#pragma once

#include "SkProcessor.h"
#include "HallmarkDsp.h"

struct HallmarkTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = hlm::Dsp;
    using View = hlm::Dsp::View;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kNumParams = hlm::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kAllLayouts = true;   // LFE only, mono, stereo, quad, 5.0, 5.1, 7.1 (channels placed by type)
    static constexpr int kCeilingParam = hlm::pCeiling;
    static constexpr int kKeepFirst = hlm::pCeiling, kKeepLast = hlm::pAuto;   // presets leave Peak, Squash Alarm, Hear Original and Auto Export alone
    static const sk::ParamInfo* params() { return hlm::kParams; }
    static const std::vector<sk::Preset>& presets() { return hlm::presets(); }
    static const char* name() { return "Hallmark"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return hlm::help (i); }
};

using HallmarkProcessor = sk::SkProcessor<HallmarkTraits>;
