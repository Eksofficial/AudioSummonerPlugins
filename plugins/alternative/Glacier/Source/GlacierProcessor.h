#pragma once

#include "SkProcessor.h"
#include "GlacierDsp.h"
#include "GlacierPresets.h"

struct GlacierTraits
{
    using Dsp  = glacier::Dsp;
    using View = glacier::Dsp::View;
    static constexpr bool kSnapToggles = true;
    static constexpr bool kSanitizeInput = true;
    static constexpr int kNumParams = glacier::kNumParams;
    static constexpr bool hasMemory = true;        // slot 0: your ice; slot 1: a sound to send in
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = glacier::pCeiling;
    static const sk::ParamInfo* params() { return glacier::params(); }
    static const std::vector<sk::Preset>& presets() { return glacier::presets(); }
    static const char* name() { return "Glacier"; }
    static double tailSeconds() { return 20.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return glacier::help (i); }
};

using GlacierProcessor = sk::SkProcessor<GlacierTraits>;
