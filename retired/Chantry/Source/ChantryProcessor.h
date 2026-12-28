#pragma once

#include "SkProcessor.h"
#include "ChantryDsp.h"

struct ChantryTraits
{
    using Dsp  = chn::Dsp;
    using View = chn::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr sk::lic::Product product = sk::lic::chantry;     // paid, 25 USD
    static constexpr int kNumParams = chn::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive Density, Size, Mod Depth...
    static constexpr bool kBinaural = true;        // the monitor key: Binaural, Lo/Ro, Lt/Rt, Mono (virtual 7.1 on a stereo track)
    static constexpr int kGameDistance = chn::pGDist;   // the game Distance, the same curve on every console (SkDistance.h)
    static constexpr int kCeilingParam = chn::pCeiling;
    static constexpr int kGameDistanceCeiling = chn::pCeiling;   // the room Distance adds stays under the Ceiling (SkDistance.h)
    static const sk::ParamInfo* params() { return chn::kParams; }
    static const std::vector<sk::Preset>& presets() { return chn::presets(); }
    static const char* presetGroups() { return chn::presetGroups(); }
    static const char* name() { return "Chantry"; }
    static double tailSeconds() { return 20.0; }   // the room rings out
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return chn::help (i); }
};

using ChantryProcessor = sk::SkProcessor<ChantryTraits>;
