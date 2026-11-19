#pragma once

#include "SkProcessor.h"
#include "ForgeFireDsp.h"

struct ForgeFireTraits
{
    using Dsp  = ffr::Dsp;
    using View = ffr::Dsp::View;
    static constexpr int kNumParams = ffr::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::forgefire;
    static constexpr bool hasMemory = true;   // the sound the stems are rendered from is saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = ffr::pCeiling;
    static const sk::ParamInfo* params() { return ffr::kParams; }
    static const std::vector<sk::Preset>& presets() { return ffr::presets(); }
    static const char* name() { return "Forge-fire"; }
    static double tailSeconds() { return 6.0; }   // the metal rings out
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return ffr::help (i); }
};

using ForgeFireProcessor = sk::SkProcessor<ForgeFireTraits>;
