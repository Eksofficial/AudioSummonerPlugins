#pragma once

#include "SkProcessor.h"
#include "PlumbDsp.h"

struct PlumbTraits
{
    using Dsp  = plb::Dsp;
    using View = plb::Dsp::View;
    static constexpr int kNumParams = plb::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = plb::pCeiling;
    static constexpr int kKeepFirst = plb::pLook, kKeepLast = plb::pOriginal;   // presets leave Look-ahead and Hear Original alone
    static const sk::ParamInfo* params() { return plb::kParams; }
    static const std::vector<sk::Preset>& presets() { return plb::presets(); }
    static const char* name() { return "Plumb"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return plb::help (i); }
};

using PlumbProcessor = sk::SkProcessor<PlumbTraits>;
