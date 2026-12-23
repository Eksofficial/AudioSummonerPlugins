#pragma once

#include "SkProcessor.h"
#include "ForsakenDsp.h"

struct ForsakenTraits
{
    using Dsp  = fsk::Dsp;
    using View = fsk::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence
    static constexpr int kNumParams = fsk::kNumParams;
    static constexpr bool hasMemory = true;        // the sound the endings are made from is saved with the session (stereo)
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can modulate it
    static constexpr bool kMidiInput = true;       // a MIDI note cancels, its end releases
    static constexpr int kCeilingParam = fsk::pCeiling;
    static constexpr int kKeepFirst = fsk::pExport, kKeepLast = fsk::kNumParams - 1;   // presets change how it sounds, not the exit points or how it is used
    static const sk::ParamInfo* params() { return fsk::kParams; }
    static const std::vector<sk::Preset>& presets() { return fsk::presets(); }
    static const char* name() { return "Forsaken"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return fsk::help (i); }
};

using ForsakenProcessor = sk::SkProcessor<ForsakenTraits>;
