#pragma once

#include "SkProcessor.h"
#include "Grimoire.h"
#include "InfernoDsp.h"

// Inferno is free: no Traits::product, so it never asks for a licence.
struct InfernoTraits
{
    using Dsp  = inf::Dsp;
    using View = inf::Dsp::View;
    static constexpr int kNumParams = inf::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = inf::pCeiling;
    static const sk::ParamInfo* params() { return inf::kParams; }
    static const std::vector<sk::Preset>& presets() { return inf::presets(); }
    static const char* name() { return "Inferno"; }
    static double tailSeconds() { return 40.0; }   // Treachery's frozen reverb
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    // Grimoire is English, Classic is Italian (the text is UTF-8)
    static juce::String help (int i) { return juce::String::fromUTF8 (inf::help (i, ! grimoire::on())); }
};

using InfernoProcessor = sk::SkProcessor<InfernoTraits>;
