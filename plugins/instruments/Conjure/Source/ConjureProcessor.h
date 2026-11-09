#pragma once

#include "SkProcessor.h"
#include "ConjureDsp.h"

// Not compiled in CI yet: the editor (step 5) and plugin.cmake come with it.
struct ConjureTraits
{
    using Dsp  = conjure::Dsp;
    using View = conjure::Dsp::View;
    static constexpr int kNumParams = conjure::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool isInstrument = true;
    static constexpr int kCeilingParam = conjure::pCeiling;
    static const sk::ParamInfo* params() { return conjure::params(); }
    static const std::vector<sk::Preset>& presets() { return conjure::presets(); }
    static const char* name() { return "Conjure"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return conjure::help (i); }
};

using ConjureProcessor = sk::SkProcessor<ConjureTraits>;
