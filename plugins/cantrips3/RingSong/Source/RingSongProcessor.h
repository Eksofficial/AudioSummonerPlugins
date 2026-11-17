#pragma once

#include "SkProcessor.h"
#include "RingSongDsp.h"

struct RingSongTraits
{
    using Dsp  = rsg::Dsp;
    using View = rsg::Dsp::View;
    static constexpr int kNumParams = rsg::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::ringsong;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = rsg::pCeiling;
    static const sk::ParamInfo* params() { return rsg::kParams; }
    static const std::vector<sk::Preset>& presets() { return rsg::presets(); }
    static const char* name() { return "Ring-song"; }
    static double tailSeconds() { return 4.0; }   // the choir lingers (Swell)
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return rsg::help (i); }
};

using RingSongProcessor = sk::SkProcessor<RingSongTraits>;
