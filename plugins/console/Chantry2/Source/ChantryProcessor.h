#pragma once

#include "SkProcessor.h"
#include "SkPairMulti.h"
#include "ChantryDsp.h"
#include "ChantryPresets.h"

struct Chantry2Traits
{
    using Dsp  = chy::Stage;    // surround: one engine a pair, the LFE passes in line; the crowd and the journey over them
    using View = chy::Dsp::View;
    static constexpr bool kSnapToggles = true;
    static constexpr bool kSanitizeInput = true;
    static constexpr sk::lic::Product product = sk::lic::chantry;   // the first Chantry's key opens it
    static constexpr int kNumParams = chy::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive Intensity and every Amount
    static constexpr int kGameDistance = chy::pGDist;
    static constexpr int kCeilingParam = chy::pCeiling;
    static constexpr int kGameDistanceCeiling = chy::pCeiling;
    static const sk::ParamInfo* params() { return chy::params(); }
    static const std::vector<sk::Preset>& presets() { return chy::presets(); }
    static const char* presetGroups() { return chy::presetGroups(); }
    static const char* name() { return "Chantry 2"; }   // (its own folder for your presets: the first Chantry's do not fit it)
    static double tailSeconds() { return 20.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return chy::help (i); }
};

using Chantry2Processor = sk::SkProcessor<Chantry2Traits>;
