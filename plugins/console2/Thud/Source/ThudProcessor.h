#pragma once

#include "SkProcessor.h"
#include "ThudDsp.h"

struct ThudTraits
{
    using Dsp  = thd::Dsp;
    using View = thd::Dsp::View;
    static constexpr bool kSnapToggles = true;
    static constexpr bool kSanitizeInput = true;
    static constexpr sk::lic::Product product = sk::lic::thud;       // paid, 25 USD
    static constexpr int kNumParams = thd::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive Weight, Distance, Swell and the rest
    static constexpr bool kBinaural = true;        // the monitor key: Binaural, Lo/Ro, Lt/Rt, Mono (virtual 7.1 on a stereo track)
    static constexpr int kGameDistance = thd::pGDist;   // the game Distance, the same curve on every console (SkDistance.h)
    static constexpr int kCeilingParam = thd::pCeiling;
    static constexpr int kGameDistanceCeiling = thd::pCeiling;   // the room Distance adds stays under the Ceiling (SkDistance.h)
    static const sk::ParamInfo* params() { return thd::kParams; }
    static const std::vector<sk::Preset>& presets() { return thd::presets(); }
    static const char* presetGroups() { return thd::presetGroups(); }
    static const char* presetGroupTitle (int n) { return thd::presetGroupTitle (n); }
    static const char* oldId (const char* id) { return id != nullptr && juce::String (id) == "lowLock" ? "lock" : nullptr; }   // (the kit has a parameter called "lock" too: a host moved that one)
    static const char* name() { return "Thud"; }
    static double tailSeconds() { return 10.0; }        // Tail goes to 8 s
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return thd::help (i); }
};

using ThudProcessor = sk::SkProcessor<ThudTraits>;
