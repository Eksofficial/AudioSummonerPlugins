#pragma once

#include "SkProcessor.h"
#include "ShadeDsp.h"

struct ShadeTraits
{
    static constexpr bool kAllLayouts = true;      // mono to 7.1: the input passes through channel for channel
    static constexpr bool kSanitizeInput = true;   // an engine that gives a NaN is restarted (SkProcessor.h)
    using Dsp  = shd::Dsp;
    using View = shd::Dsp::View;
    static constexpr bool kMidiInput = true;       // keys play the grab; in "MIDI in" they are what is recorded
    static constexpr bool kMidiOutput = true;      // the ghost's notes go out
    static constexpr int kNumParams = shd::kNumParams;
    static constexpr bool hasMemory = true;        // the grab (left, right) and a sound for the movement
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return shd::kParams; }
    static const std::vector<sk::Preset>& presets() { return shd::presets(); }
    static const char* name() { return "Shade"; }
    static double tailSeconds() { return 3.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return shd::help (i); }
};

using ShadeProcessor = sk::SkProcessor<ShadeTraits>;
