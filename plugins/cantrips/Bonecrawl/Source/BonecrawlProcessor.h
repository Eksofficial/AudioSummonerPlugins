#pragma once

#include "SkProcessor.h"
#include "BonecrawlDsp.h"

struct BonecrawlTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = bcr::Dsp;
    using View = bcr::Dsp::View;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kNumParams = bcr::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = bcr::pCeiling;
    static const sk::ParamInfo* params() { return bcr::kParams; }
    static const std::vector<sk::Preset>& presets() { return bcr::presets(); }
    static const char* name() { return "Bonecrawl"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return bcr::help (i); }
};

using BonecrawlProcessor = sk::SkProcessor<BonecrawlTraits>;
