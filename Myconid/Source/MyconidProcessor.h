#pragma once

#include "SkProcessor.h"
#include "MyconidDsp.h"

struct MyconidTraits
{
    using Dsp  = myc::Dsp;
    using View = myc::Dsp::View;
    static constexpr int kNumParams = myc::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = myc::pCeiling;
    static const sk::ParamInfo* params() { return myc::kParams; }
    static const std::vector<sk::Preset>& presets() { return myc::presets(); }
    static const char* name() { return "Myconid"; }
    static double tailSeconds() { return 4.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return myc::help (i); }
};

using MyconidProcessor = sk::SkProcessor<MyconidTraits>;
