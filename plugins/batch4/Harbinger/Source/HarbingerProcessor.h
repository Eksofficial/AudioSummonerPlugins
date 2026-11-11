#pragma once

#include "SkProcessor.h"
#include "HarbingerDsp.h"

struct HarbingerTraits
{
    using Dsp  = hrb::Dsp;
    using View = hrb::Dsp::View;
    static constexpr int kNumParams = hrb::kNumParams;
    static constexpr bool hasMemory = true;   // your own sound is saved with the session
    static constexpr float kDefaultUiScale = 2.0f;   // opens twice as large
    static constexpr int kCeilingParam = hrb::pCeiling;
    static const sk::ParamInfo* params() { return hrb::kParams; }
    static const std::vector<sk::Preset>& presets() { return hrb::presets(); }
    static const char* name() { return "Harbinger"; }
    static double tailSeconds() { return 12.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return hrb::help (i); }
};

using HarbingerProcessor = sk::SkProcessor<HarbingerTraits>;
