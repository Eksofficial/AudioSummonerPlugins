#pragma once

#include "SkProcessor.h"
#include "HailstoneDsp.h"
#include "HailstonePresets.h"

struct HailstoneTraits
{
    using Dsp  = hail::Dsp;
    using View = hail::Dsp::View;
    static constexpr bool kSnapToggles = true;
    static constexpr bool kSanitizeInput = true;
    static constexpr int kNumParams = hail::kNumParams;
    static constexpr bool hasMemory = true;        // slot 0: the sound for PLAY and the export
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = hail::pCeiling;
    static const sk::ParamInfo* params() { return hail::params(); }
    static const std::vector<sk::Preset>& presets() { return hail::presets(); }
    static const char* name() { return "Hailstone"; }
    static double tailSeconds() { return 12.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return hail::help (i); }
};

using HailstoneProcessor = sk::SkProcessor<HailstoneTraits>;
