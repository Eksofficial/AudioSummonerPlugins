#pragma once

#include "SkProcessor.h"
#include "BlinkstepDsp.h"

struct BlinkstepTraits
{
    using Dsp  = bks::Dsp;
    using View = bks::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence
    static constexpr int kNumParams = bks::kNumParams;
    static constexpr bool hasMemory = true;        // the sound the takes are rendered from is saved with the session
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can modulate it
    static constexpr bool kMidiInput = true;       // the MIDI trigger: a note starts a stutter, a held note holds it
    static constexpr int kCeilingParam = bks::pCeiling;
    static const sk::ParamInfo* params() { return bks::kParams; }
    static const std::vector<sk::Preset>& presets() { return bks::presets(); }
    static const char* name() { return "Blinkstep"; }
    static double tailSeconds() { return 4.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return bks::help (i); }
};

using BlinkstepProcessor = sk::SkProcessor<BlinkstepTraits>;
