#pragma once

#include "SkProcessor.h"
#include "FractureDsp.h"

struct FractureTraits
{
    using Dsp  = frc::Dsp;
    using View = frc::Dsp::View;
    static constexpr int kNumParams = frc::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::fracture;
    static constexpr bool hasMemory = true;   // the sound the stages are made from (and STRIKE plays) is saved with the session
    static constexpr bool kLink = true;       // Summoner Link: Puppeteer can drive Damage
    static constexpr int kCeilingParam = frc::pCeiling;
    static const sk::ParamInfo* params() { return frc::kParams; }
    static const std::vector<sk::Preset>& presets() { return frc::presets(); }
    static const char* name() { return "Fracture"; }
    static double tailSeconds() { return 2.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return frc::help (i); }
};

using FractureProcessor = sk::SkProcessor<FractureTraits>;
