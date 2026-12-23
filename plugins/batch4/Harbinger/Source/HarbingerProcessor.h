#pragma once

#include "SkProcessor.h"
#include "HarbingerDsp.h"

struct HarbingerTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = hrb::Dsp;
    using View = hrb::Dsp::View;
    static constexpr int kNumParams = hrb::kNumParams;
    static constexpr bool hasMemory = true;   // your own sound is saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = hrb::pCeiling;
    static constexpr int kKeepFirst = hrb::pMixFirst, kKeepLast = hrb::pMixKeepLast;   // presets leave Mute and Solo alone (Level goes back to 0 dB)
    static const sk::ParamInfo* params() { return hrb::kParams; }
    static const std::vector<sk::Preset>& presets() { return hrb::presets(); }
    static const char* name() { return "Harbinger"; }
    static double tailSeconds() { return 12.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return hrb::help (i); }
};

using HarbingerProcessor = sk::SkProcessor<HarbingerTraits>;
