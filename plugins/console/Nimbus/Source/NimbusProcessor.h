#pragma once

#include "SkProcessor.h"
#include "NimbusDsp.h"

struct NimbusTraits
{
    using Dsp  = nmb::Dsp;
    using View = nmb::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr sk::lic::Product product = sk::lic::nimbus;      // paid, 25 USD
    static constexpr int kNumParams = nmb::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive Position, Size, Density...
    static constexpr bool kBinaural = true;        // the monitor key: Binaural, Lo/Ro, Lt/Rt, Mono (virtual 7.1 on a stereo track)
    static constexpr int kGameDistance = nmb::pGDist;   // the game Distance, the same curve on every console (SkDistance.h)
    static constexpr int kCeilingParam = nmb::pCeiling;
    static constexpr int kGameDistanceCeiling = nmb::pCeiling;   // the room Distance adds stays under the Ceiling (SkDistance.h)
    static const sk::ParamInfo* params() { return nmb::kParams; }
    static const std::vector<sk::Preset>& presets() { return nmb::presets(); }
    static const char* presetGroups() { return nmb::presetGroups(); }
    static const char* name() { return "Nimbus"; }
    static double tailSeconds() { return 30.0; }   // the reverb (up to 20 s) and the echoes ring out (1.18.0: was 20 s; Ghost Echoes was still at -65 dB after 25 s)
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return nmb::help (i); }
};

using NimbusProcessor = sk::SkProcessor<NimbusTraits>;
