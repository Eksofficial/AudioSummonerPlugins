#pragma once

#include "SkProcessor.h"
#include "GurdyDsp.h"

struct GurdyTraits
{
    using Dsp  = gdy::Dsp;
    using View = gdy::Dsp::View;
    static constexpr bool isInstrument = true;   // MIDI in (SkInstrument.h)
    static constexpr int kNumParams = gdy::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    static constexpr int kKeepFirst = gdy::pSync, kKeepLast = gdy::pPlay;   // presets leave the clock and Pattern On alone
    static const sk::ParamInfo* params() { return gdy::kParams; }
    static const std::vector<sk::Preset>& presets() { return gdy::presets(); }
    static const char* name() { return "Gurdy"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return gdy::help (i); }
};

using GurdyProcessor = sk::SkProcessor<GurdyTraits>;
