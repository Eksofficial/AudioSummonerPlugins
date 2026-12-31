#pragma once

#include "SkProcessor.h"
#include "BiomeDsp.h"

struct BiomeTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = bio::Dsp;
    using View = bio::Dsp::View;
    static constexpr bool kSnapToggles = true;
    static constexpr int kNumParams = bio::kNumParams;
    static constexpr bool hasMemory = true;   // your sounds are saved with the session
    static constexpr bool kLink = true;       // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = bio::pCeiling;
    static constexpr int kKeepParam = bio::pFollow;   // presets leave Follow Timeline as it is
    // and Plays As: a preset carries no sounds, and a sound's files are one-shots or a loop, so changing it would leave them silent
    static constexpr int kKeepFirst = bio::pLoop0, kKeepLast = bio::pLoop0 + bio::kSounds - 1;
    static const sk::ParamInfo* params() { return bio::kParams; }
    static const std::vector<sk::Preset>& presets() { return bio::presets(); }
    static const char* name() { return "Biome"; }
    static double tailSeconds() { return 6.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return bio::help (i); }
};

using BiomeProcessor = sk::SkProcessor<BiomeTraits>;
