#pragma once

#include "SkProcessor.h"
#include "SkPairMulti.h"
#include "SieveDsp.h"

struct SieveTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = sk::PairMulti<siv::Dsp>;   // surround: one engine per channel pair (SkPairMulti.h)
    using View = siv::Dsp::View;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kNumParams = siv::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::sieve;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = siv::pCeiling;
    static constexpr int kKeepParam = siv::pDelta;   // presets leave Delta Solo alone
    static const sk::ParamInfo* params() { return siv::kParams; }
    static const std::vector<sk::Preset>& presets() { return siv::presets(); }
    static const char* name() { return "Sieve"; }
    static double tailSeconds() { return 0.1; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return siv::help (i); }
};

using SieveProcessor = sk::SkProcessor<SieveTraits>;
