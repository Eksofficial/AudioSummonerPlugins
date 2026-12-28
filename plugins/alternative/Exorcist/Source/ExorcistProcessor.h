#pragma once

#include "SkProcessor.h"
#include "ExorcistDsp.h"

struct ExorcistTraits
{
    using Dsp  = exo::Dsp;
    using View = exo::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = exo::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::exorcist;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = exo::pCeiling;
    static constexpr int kKeepParam = exo::pListen;   // presets leave Listen alone
    // a factory preset that names no voice type leaves yours alone
    static bool factoryKeeps (int preset, int i)
    {
        if (i != exo::pVoiceType) return false;
        for (const auto& kv : exo::presets()[(size_t) preset].values) if (kv.first == exo::pVoiceType) return false;
        return true;
    }
    static const sk::ParamInfo* params() { return exo::kParams; }
    static const std::vector<sk::Preset>& presets() { return exo::presets(); }
    static const char* name() { return "Exorcist"; }
    static double tailSeconds() { return 0.1; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return exo::help (i); }
};

using ExorcistProcessor = sk::SkProcessor<ExorcistTraits>;
