#pragma once

#include "SkProcessor.h"
#include "VaneDsp.h"

struct VaneTraits
{
    using Dsp  = vne::Dsp;
    using View = vne::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr sk::lic::Product product = sk::lic::vane;     // paid, 25 USD
    static constexpr int kNumParams = vne::kNumParams;
    static constexpr bool hasMemory = true;       // your sound (a file or ARM INPUT) for the Orbit pass export, saved with the session
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive the Cutoff, the Orbit...
    static constexpr bool kBinaural = true;        // the monitor key: Binaural, Lo/Ro, Lt/Rt, Mono (virtual 7.1 on a stereo track)
    static constexpr int kGameDistance = vne::pGDist;   // the game Distance, the same curve on every console (SkDistance.h)
    static constexpr int kCeilingParam = vne::pCeiling;
    static constexpr int kGameDistanceCeiling = vne::pCeiling;   // the room Distance adds stays under the Ceiling (SkDistance.h)
    static const sk::ParamInfo* params() { return vne::kParams; }
    static const std::vector<sk::Preset>& presets() { return vne::presets(); }
    static const char* presetGroups() { return vne::presetGroups(); }
    static const char* oldId (const char* id) { return id != nullptr && juce::String (id) == "lfeOn" ? "lfe" : nullptr; }   // (the kit has a parameter called "lfe" too: a host moved that one)
    static const char* name() { return "Vane"; }
    static double tailSeconds() { return 1.5; }    // a Comb filter rings
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return vne::help (i); }
};

using VaneProcessor = sk::SkProcessor<VaneTraits>;
