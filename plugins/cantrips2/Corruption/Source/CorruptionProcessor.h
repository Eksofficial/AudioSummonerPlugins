#pragma once

#include "SkProcessor.h"
#include "CorruptionDsp.h"

struct CorruptionTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = cor::Dsp;
    using View = cor::Dsp::View;
    static constexpr int kNumParams = cor::kNumParams;
    static constexpr bool hasMemory = true;   // your sound is saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = cor::pCeiling;
    static constexpr int kKeepParam = cor::pDelta;   // presets leave Delta Solo alone
    static const sk::ParamInfo* params() { return cor::kParams; }
    static const std::vector<sk::Preset>& presets() { return cor::presets(); }
    static const char* name() { return "Corruption"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return cor::help (i); }
};

using CorruptionProcessor = sk::SkProcessor<CorruptionTraits>;
