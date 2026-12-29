#pragma once

#include "SkProcessor.h"
#include "ThrongDsp.h"

struct ThrongTraits
{
    using Dsp  = thr::Dsp;
    using View = thr::Dsp::View;
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = thr::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive Group, Variety, Spread...
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return thr::kParams; }
    static const std::vector<sk::Preset>& presets() { return thr::presets(); }
    static const char* name() { return "Throng"; }
    static double tailSeconds() { return 4.0; }    // the room rings out
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return thr::help (i); }
};

using ThrongProcessor = sk::SkProcessor<ThrongTraits>;
