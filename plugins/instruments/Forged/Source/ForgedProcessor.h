#pragma once

#include "SkProcessor.h"
#include "ForgedDsp.h"

struct ForgedTraits
{
    using Dsp  = fgd::Dsp;
    using View = fgd::Dsp::View;
    static constexpr bool isInstrument = true;   // MIDI in (SkInstrument.h)
    static constexpr int kNumParams = fgd::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return fgd::kParams; }
    static const std::vector<sk::Preset>& presets() { return fgd::presets(); }
    static const char* name() { return "Forged"; }
    static double tailSeconds() { return 10.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return fgd::help (i); }
};

using ForgedProcessor = sk::SkProcessor<ForgedTraits>;
