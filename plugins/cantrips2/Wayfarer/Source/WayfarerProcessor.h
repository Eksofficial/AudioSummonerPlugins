#pragma once

#include "SkProcessor.h"
#include "WayfarerDsp.h"

struct WayfarerTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = wyf::Dsp;
    using View = wyf::Dsp::View;
    static constexpr int kNumParams = wyf::kNumParams;
    static constexpr bool hasMemory = true;   // your footstep recording is saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = wyf::pCeiling;
    static const sk::ParamInfo* params() { return wyf::kParams; }
    static const std::vector<sk::Preset>& presets() { return wyf::presets(); }
    static const char* name() { return "Wayfarer"; }
    static double tailSeconds() { return 3.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return wyf::help (i); }
};

using WayfarerProcessor = sk::SkProcessor<WayfarerTraits>;
