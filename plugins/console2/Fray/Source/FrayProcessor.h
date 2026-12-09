#pragma once

#include "SkProcessor.h"
#include "FrayDsp.h"

struct FrayTraits
{
    using Dsp  = fry::Dsp;
    using View = fry::Dsp::View;
    static constexpr bool kSnapToggles = true;
    static constexpr bool kSanitizeInput = true;
    static constexpr sk::lic::Product product = sk::lic::fray;     // paid, 25 USD
    static constexpr int kNumParams = fry::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive the drive, the tremolo and the rest
    static constexpr bool kBinaural = true;        // the monitor key: Binaural, Lo/Ro, Lt/Rt, Mono (virtual 7.1 on a stereo track)
    static constexpr int kGameDistance = fry::pGDist;   // one Distance on every console, shared on the track (SkDistance.h, SkTrackLink.h)
    static constexpr int kCeilingParam = fry::pOutput;      // the output level stays when a preset is chosen
    static const sk::ParamInfo* params() { return fry::kParams; }
    static const std::vector<sk::Preset>& presets() { return fry::presets(); }
    static const char* presetGroups() { return fry::presetGroups(); }
    static const char* name() { return "Fray"; }
    static double tailSeconds() { return 0.05; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return fry::help (i); }
};

using FrayProcessor = sk::SkProcessor<FrayTraits>;
