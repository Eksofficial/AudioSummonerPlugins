#pragma once

#include "SkProcessor.h"
#include "TemperDsp.h"

struct TemperTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = tpr::Dsp;
    using View = tpr::Dsp::View;
    static constexpr int kNumParams = tpr::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::temper;
    static constexpr bool hasMemory = true;   // the sound the stems are rendered from is saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr bool kBinaural = true;        // the monitor key: Binaural, Lo/Ro, Lt/Rt, Mono (virtual 7.1 on a stereo track)
    static constexpr int kGameDistance = tpr::pGDist;   // the game Distance, the same curve on every console (SkDistance.h)
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return tpr::kParams; }
    static const std::vector<sk::Preset>& presets() { return tpr::presets(); }
    static const char* presetGroups() { return tpr::presetGroups(); }
    static const char* name() { return "Temper"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return tpr::help (i); }
};

using TemperProcessor = sk::SkProcessor<TemperTraits>;
