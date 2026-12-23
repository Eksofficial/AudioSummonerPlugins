#pragma once

#include "SkProcessor.h"
#include "GrindstoneDsp.h"

struct GrindstoneTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = grn::Dsp;
    using View = grn::Dsp::View;
    static constexpr int kNumParams = grn::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::grindstone;
    static constexpr bool hasMemory = true;   // your sound is saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = grn::pCeiling;
    static const sk::ParamInfo* params() { return grn::kParams; }
    static const std::vector<sk::Preset>& presets() { return grn::presets(); }
    static const char* name() { return "Grindstone"; }
    static double tailSeconds() { return 3.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return grn::help (i); }
};

using GrindstoneProcessor = sk::SkProcessor<GrindstoneTraits>;
