#pragma once

#include "SkProcessor.h"
#include "GallowsDsp.h"

struct GallowsTraits
{
    using Dsp  = gal::Dsp;
    using View = gal::Dsp::View;
    static constexpr int kNumParams = gal::kNumParams;
    static constexpr bool hasMemory = true;   // the sound you build from is saved with the session
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return gal::kParams; }
    static const std::vector<sk::Preset>& presets() { return gal::presets(); }
    static const char* name() { return "Gallows"; }
    static double tailSeconds() { return 0.5; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return gal::help (i); }
};

using GallowsProcessor = sk::SkProcessor<GallowsTraits>;
