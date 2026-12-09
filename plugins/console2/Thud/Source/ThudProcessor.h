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
    static constexpr int kGameDistance = thd::pGDist;   // one Distance on every console, shared on the track (SkDistance.h, SkTrackLink.h)
    static constexpr int kCeilingParam = thd::pCeiling;
    static const sk::ParamInfo* params() { return thd::kParams; }
    static const std::vector<sk::Preset>& presets() { return thd::presets(); }
    static const char* presetGroups() { return thd::presetGroups(); }
    static const char* name() { return "Thud"; }
    static double tailSeconds() { return 1.2; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return thd::help (i); }
};

using ThudProcessor = sk::SkProcessor<ThudTraits>;
