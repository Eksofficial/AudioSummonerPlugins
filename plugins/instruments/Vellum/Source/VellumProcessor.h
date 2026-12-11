#pragma once

#include "SkProcessor.h"
#include "VellumDsp.h"

struct VellumTraits
{
    using Dsp  = vel::Dsp;
    using View = vel::Dsp::View;
    static constexpr bool isInstrument = true;   // MIDI in (SkInstrument.h)
    static constexpr int kNumParams = vel::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    static constexpr int kKeepFirst = vel::pSync, kKeepLast = vel::pPlay;   // presets leave the clock and Pattern On alone
    static const sk::ParamInfo* params() { return vel::kParams; }
    static const std::vector<sk::Preset>& presets() { return vel::presets(); }
    static const char* name() { return "Vellum"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return vel::help (i); }
};

using VellumProcessor = sk::SkProcessor<VellumTraits>;
