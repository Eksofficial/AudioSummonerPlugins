#pragma once

#include "SkProcessor.h"
#include "AnvilDsp.h"

struct AnvilTraits
{
    using Dsp  = anv::Dsp;
    using View = anv::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr sk::lic::Product product = sk::lic::anvil;      // paid, 25 USD
    static constexpr int kNumParams = anv::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive the attacks, sustains and drives
    static constexpr bool kBinaural = true;        // the monitor key: Binaural, Lo/Ro, Lt/Rt, Mono (virtual 7.1 on a stereo track)
    static constexpr int kGameDistance = anv::pGDist;   // the game Distance, the same curve on every console (SkDistance.h)
    static constexpr int kCeilingParam = anv::pCeiling;
    static constexpr int kGameDistanceCeiling = anv::pCeiling;   // the room Distance adds stays under the Ceiling (SkDistance.h)
    static const sk::ParamInfo* params() { return anv::kParams; }
    static const std::vector<sk::Preset>& presets() { return anv::presets(); }
    static const char* presetGroups() { return anv::presetGroups(); }
    static const char* oldId (const char* id) { return id != nullptr && juce::String (id) == "lfeOn" ? "lfe" : nullptr; }   // (the kit has a parameter called "lfe" too: a host moved that one)
    static const char* name() { return "Anvil"; }
    static double tailSeconds() { return 0.1; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return anv::help (i); }
};

using AnvilProcessor = sk::SkProcessor<AnvilTraits>;
