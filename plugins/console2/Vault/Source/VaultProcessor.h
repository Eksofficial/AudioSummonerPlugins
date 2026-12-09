#pragma once

#include "SkProcessor.h"
#include "VaultDsp.h"

struct VaultTraits
{
    using Dsp  = vlt::Dsp;
    using View = vlt::Dsp::View;
    static constexpr bool kSnapToggles = true;
    static constexpr bool kSanitizeInput = true;
    static constexpr sk::lic::Product product = sk::lic::vault;     // paid, 25 USD
    static constexpr int kNumParams = vlt::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive the size, the decay and the rest
    static constexpr bool kBinaural = true;        // the monitor key: Binaural, Lo/Ro, Lt/Rt, Mono (virtual 7.1 on a stereo track)
    static constexpr int kGameDistance = vlt::pGDist;   // one Distance on every console, shared on the track (SkDistance.h, SkTrackLink.h)
    static constexpr int kCeilingParam = vlt::pOutput;      // the output level stays when a preset is chosen
    static const sk::ParamInfo* params() { return vlt::kParams; }
    static const std::vector<sk::Preset>& presets() { return vlt::presets(); }
    static const char* presetGroups() { return vlt::presetGroups(); }
    static const char* name() { return "Vault"; }
    static double tailSeconds() { return 12.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return vlt::help (i); }
};

using VaultProcessor = sk::SkProcessor<VaultTraits>;
