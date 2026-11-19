#pragma once

#include "SkProcessor.h"
#include "WhorlDsp.h"

struct WhorlTraits
{
    using Dsp  = whl::Dsp;
    using View = whl::Dsp::View;
    static constexpr int kNumParams = whl::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return whl::kParams; }
    static const std::vector<sk::Preset>& presets() { return whl::presets(); }
    static const char* name() { return "Whorl"; }
    static double tailSeconds() { return 14.0; }   // the echoes and the reverb ring out (Freeze holds them until released)
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return whl::help (i); }
};

using WhorlProcessor = sk::SkProcessor<WhorlTraits>;
