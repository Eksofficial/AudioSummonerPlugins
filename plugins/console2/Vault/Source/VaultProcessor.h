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
    static constexpr int kGameDistance = vlt::pGDist;   // the game Distance, the same curve on every console (SkDistance.h)
    static constexpr int kCeilingParam = vlt::pOutput;      // the output level stays when a preset is chosen
    static const sk::ParamInfo* params() { return vlt::kParams; }
    static const std::vector<sk::Preset>& presets() { return vlt::presets(); }
    static const char* presetGroups() { return vlt::presetGroups(); }
    static const char* oldId (const char* id) { return id != nullptr && juce::String (id) == "lfeOn" ? "lfe" : nullptr; }   // (the kit has a parameter called "lfe" too: a host moved that one)
    static const char* name() { return "Vault"; }
    static double tailSeconds() { return 40.0; }   // was 12 s: Vast Void was still at -36 dB then, and falls to -60 dB at 28 s
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return vlt::help (i); }
};

using VaultProcessor = sk::SkProcessor<VaultTraits>;
