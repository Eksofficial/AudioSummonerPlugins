#pragma once

#include "SkProcessor.h"
#include "TankDsp.h"

struct TankTraits
{
    using Dsp  = tnk::Dsp;
    using View = tnk::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence
    static constexpr int kNumParams = tnk::kNumParams;
    static constexpr bool hasMemory = true;        // the sound the takes are rendered from is saved with the session
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can modulate it
    static constexpr bool kMidiInput = true;       // a note kicks the tank (velocity = force), the pitch wheel stretches it
    static constexpr int kCeilingParam = tnk::pCeiling;
    static const sk::ParamInfo* params() { return tnk::kParams; }
    static const std::vector<sk::Preset>& presets() { return tnk::presets(); }
    static const char* name() { return "Tank"; }
    static double tailSeconds() { return 20.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return tnk::help (i); }
};

using TankProcessor = sk::SkProcessor<TankTraits>;
