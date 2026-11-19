#pragma once

#include "SkProcessor.h"
#include "AtlasDsp.h"

struct AtlasTraits
{
    using Dsp  = atl::Dsp;
    using View = atl::Dsp::View;
    static constexpr int kNumParams = atl::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can open and close a door, move a source or the listener
    static constexpr int kCeilingParam = atl::pCeiling;
    static const sk::ParamInfo* params() { return atl::params(); }
    static const std::vector<sk::Preset>& presets() { return atl::presets(); }
    static const char* name() { return "Atlas"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return atl::help (i); }
};

using AtlasProcessor = sk::SkProcessor<AtlasTraits>;
