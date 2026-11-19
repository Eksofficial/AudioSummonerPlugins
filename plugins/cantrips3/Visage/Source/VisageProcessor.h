#pragma once

#include "SkProcessor.h"
#include "VisageDsp.h"

struct VisageTraits
{
    using Dsp  = vsg::Dsp;
    using View = vsg::Dsp::View;
    static constexpr int kNumParams = vsg::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::visage;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = vsg::pCeiling;
    static const sk::ParamInfo* params() { return vsg::kParams; }
    static const std::vector<sk::Preset>& presets() { return vsg::presets(); }
    static const char* name() { return "Visage"; }
    static double tailSeconds() { return 1.5; }   // the object keeps ringing a moment
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return vsg::help (i); }
};

using VisageProcessor = sk::SkProcessor<VisageTraits>;
