#pragma once

#include "SkProcessor.h"
#include "EffigyDsp.h"

struct EffigyTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = efg::Dsp;
    using View = efg::Dsp::View;
    static constexpr int kNumParams = efg::kNumParams;
    static constexpr bool hasMemory = true;   // the mouth take and your samples are saved with the session
    static constexpr bool kLink = true;       // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return efg::kParams; }
    static const std::vector<sk::Preset>& presets() { return efg::presets(); }
    static const char* name() { return "Effigy"; }
    static double tailSeconds() { return 4.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return efg::help (i); }
};

using EffigyProcessor = sk::SkProcessor<EffigyTraits>;
