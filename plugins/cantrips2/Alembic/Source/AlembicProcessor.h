#pragma once

#include "SkProcessor.h"
#include "AlembicDsp.h"

struct AlembicTraits
{
    using Dsp  = alb::Dsp;
    using View = alb::Dsp::View;
    static constexpr int kNumParams = alb::kNumParams;
    static constexpr bool hasMemory = true;   // your drip / pop / ember recording is saved with the session
    static constexpr int kCeilingParam = alb::pCeiling;
    static const sk::ParamInfo* params() { return alb::kParams; }
    static const std::vector<sk::Preset>& presets() { return alb::presets(); }
    static const char* name() { return "Alembic"; }
    static double tailSeconds() { return 3.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return alb::help (i); }
};

using AlembicProcessor = sk::SkProcessor<AlembicTraits>;
