#pragma once

#include "SkProcessor.h"
#include "AcolyteDsp.h"

struct AcolyteTraits
{
    using Dsp  = aco::Dsp;
    using View = aco::Dsp::View;
    static constexpr bool kMidiOutput = true;      // it plays the instrument after it on the track
    static constexpr bool kSnapToggles = true;
    static constexpr bool kSanitizeInput = true;
    static constexpr bool kAllLayouts = true;      // audio passes through on every channel
    static constexpr int kNumParams = aco::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    static constexpr int kKeepFirst = aco::pPlay;  // presets (the styles) leave Play, Follow Host, Key, Scale and Octave alone
    static constexpr int kKeepLast = aco::pOctave;
    static const sk::ParamInfo* params() { return aco::kParams; }
    static const std::vector<sk::Preset>& presets() { return aco::presets(); }
    static const char* name() { return "Acolyte"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return aco::help (i); }
};

using AcolyteProcessor = sk::SkProcessor<AcolyteTraits>;
