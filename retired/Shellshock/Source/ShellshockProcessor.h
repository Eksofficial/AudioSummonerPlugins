#pragma once

#include "SkProcessor.h"
#include "ShellshockDsp.h"

struct ShellshockTraits
{
    using Dsp  = shk::Dsp;
    using View = shk::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = shk::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;       // Summoner Link: Puppeteer can drive Stun
    static constexpr int kCeilingParam = shk::pCeiling;
    static const sk::ParamInfo* params() { return shk::kParams; }
    static const std::vector<sk::Preset>& presets() { return shk::presets(); }
    static const char* name() { return "Shellshock"; }
    static double tailSeconds() { return 1.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return shk::help (i); }
};

using ShellshockProcessor = sk::SkProcessor<ShellshockTraits>;
