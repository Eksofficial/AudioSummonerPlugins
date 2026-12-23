#pragma once

#include "SkProcessor.h"
#include "SanctumDsp.h"

struct SanctumTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = snc::Dsp;
    using View = snc::Dsp::View;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can move any control
    static constexpr int kNumParams = snc::kNumParams;
    // paid later (licence product 65); no key while it is the window only
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    static constexpr int kKeepFirst = snc::pInput, kKeepLast = snc::pMonitor;   // a chain preset leaves Input, Output, Delta, Match, Low Latency and Monitor as they are
    static const sk::ParamInfo* params() { return snc::kParams; }
    static const std::vector<sk::Preset>& presets() { return snc::presets(); }
    static const char* name() { return "Sanctum"; }
    static double tailSeconds() { return 10.0; }   // Apse: the longest Decay
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return snc::help (i); }
};

using SanctumProcessor = sk::SkProcessor<SanctumTraits>;
