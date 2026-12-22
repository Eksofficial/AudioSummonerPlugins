#pragma once

#include "SkProcessor.h"
#include "PrismDsp.h"

struct PrismTraits
{
    using Dsp  = prm::Dsp;
    using View = prm::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr sk::lic::Product product = sk::lic::prism;     // paid, 25 USD
    static constexpr int kNumParams = prm::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive Feedback, Pitch, Crystal...
    static constexpr bool kBinaural = true;        // the monitor key: Binaural, Lo/Ro, Lt/Rt, Mono (virtual 7.1 on a stereo track)
    static constexpr int kGameDistance = prm::pGDist;   // the game Distance, the same curve on every console (SkDistance.h)
    static constexpr int kCeilingParam = prm::pCeiling;
    static constexpr int kGameDistanceCeiling = prm::pCeiling;   // the room Distance adds stays under the Ceiling (SkDistance.h)
    static const sk::ParamInfo* params() { return prm::kParams; }
    static const std::vector<sk::Preset>& presets() { return prm::presets(); }
    static const char* presetGroups() { return prm::presetGroups(); }
    static const char* name() { return "Prism"; }
    static double tailSeconds() { return 30.0; }   // 2.26.0: was 8 s; Echoes Round the Room was still at -55 dB after 20 s
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return prm::help (i); }
};

using PrismProcessor = sk::SkProcessor<PrismTraits>;
