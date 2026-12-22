#pragma once

#include "SkProcessor.h"
#include "WardenDsp.h"

struct WardenTraits
{
    using Dsp  = wdn::Dsp;
    using View = wdn::Dsp::View;
    static constexpr bool kSnapToggles = true;
    static constexpr bool kSanitizeInput = true;
    static constexpr sk::lic::Product product = sk::lic::warden;     // paid, 25 USD
    static constexpr int kNumParams = wdn::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive the thresholds, the ceiling and the rest
    static constexpr bool kBinaural = true;        // the monitor key: Binaural, Lo/Ro, Lt/Rt, Mono (virtual 7.1 on a stereo track)
    static constexpr int kCeilingParam = -1;      // 1.10.0: a preset sets the Ceiling too (Streaming Master is -1.5 dB)
    static const sk::ParamInfo* params() { return wdn::kParams; }
    static const std::vector<sk::Preset>& presets() { return wdn::presets(); }
    static const char* presetGroups() { return wdn::presetGroups(); }
    static const char* name() { return "Warden"; }
    static double tailSeconds() { return 0.1; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return wdn::help (i); }
};

using WardenProcessor = sk::SkProcessor<WardenTraits>;
