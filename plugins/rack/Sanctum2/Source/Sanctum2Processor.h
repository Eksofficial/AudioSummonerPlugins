#pragma once

#include "SkProcessor.h"
#include "Sanctum2Dsp.h"
#include "Sanctum2Presets.h"

struct Sanctum2Traits
{
    static constexpr bool kSanitizeInput = true;
    using Dsp  = snc::Dsp;
    using View = snc::Dsp::View;
    static constexpr bool kLink = true;
    static constexpr int kNumParams = snc::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    static constexpr int kKeepFirst = snc::pSame, kKeepLast = snc::pWhat;   // a preset leaves Same Loudness, Changes, Input, Output and What It Is alone
    static const sk::ParamInfo* params() { return snc::kParams; }
    static const std::vector<sk::Preset>& presets() { return snc::presets(); }
    static const char* name() { return "Sanctum 2"; }
    static double tailSeconds() { return 12.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return snc::help (i); }
};

using Sanctum2Processor = sk::SkProcessor<Sanctum2Traits>;
