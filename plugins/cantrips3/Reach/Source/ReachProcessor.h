#pragma once

#include "SkProcessor.h"
#include "ReachDsp.h"

struct ReachTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = rch::Dsp;
    using View = rch::Dsp::View;
    static constexpr int kNumParams = rch::kNumParams;
    static constexpr bool hasMemory = true;   // the voice you load is saved with the session (for the exports)
    static constexpr bool kLink = true;       // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return rch::kParams; }
    static const std::vector<sk::Preset>& presets() { return rch::presets(); }
    static const char* name() { return "Reach"; }
    static double tailSeconds() { return 0.5; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return rch::help (i); }
};

using ReachProcessor = sk::SkProcessor<ReachTraits>;
