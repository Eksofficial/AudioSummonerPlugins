#pragma once

#include "SkProcessor.h"
#include "LichDsp.h"

struct LichTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = lch::Dsp;
    using View = lch::Dsp::View;
    static constexpr int kNumParams = lch::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::lich;
    static constexpr bool hasMemory = true;   // 3.2.0: the take (slot 0) and the Beast's recordings (slots 1 to 4) are saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = lch::pCeiling;
    static const sk::ParamInfo* params() { return lch::kParams; }
    static const std::vector<sk::Preset>& presets() { return lch::presets(); }
    static const char* name() { return "Lich"; }
    static double tailSeconds() { return 6.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return lch::help (i); }
};

using LichProcessor = sk::SkProcessor<LichTraits>;
