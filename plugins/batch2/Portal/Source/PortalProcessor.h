#pragma once

#include "SkProcessor.h"
#include "PortalDsp.h"

struct PortalTraits
{
    using Dsp  = prt::Dsp;
    using View = prt::Dsp::View;
    static constexpr int kNumParams = prt::kNumParams;
    static constexpr bool hasMemory = true;   // your sound (a dropped file or ARM) is saved with the session
    static constexpr int kCeilingParam = prt::pCeiling;
    static const sk::ParamInfo* params() { return prt::kParams; }
    static const std::vector<sk::Preset>& presets() { return prt::presets(); }
    static const char* name() { return "Portal"; }
    static double tailSeconds() { return 10.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return prt::help (i); }
};

using PortalProcessor = sk::SkProcessor<PortalTraits>;
