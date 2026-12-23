#pragma once

#include "SkProcessor.h"
#include "StarchaserDsp.h"

struct StarchaserTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = stc::Dsp;
    using View = stc::Dsp::View;
    static constexpr int kNumParams = stc::kNumParams;
    static constexpr bool hasMemory = true;   // the recordings (eight slots) are saved with the session
    static constexpr bool kLink = true;       // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = stc::pCeiling;
    static const sk::ParamInfo* params() { return stc::paramTable(); }
    static const std::vector<sk::Preset>& presets() { return stc::presets(); }
    static const char* name() { return "Starchaser"; }
    static double tailSeconds() { return 4.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return stc::help (i); }
};

using StarchaserProcessor = sk::SkProcessor<StarchaserTraits>;
