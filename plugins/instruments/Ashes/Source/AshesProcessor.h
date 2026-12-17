#pragma once

#include "SkProcessor.h"
#include "AshesDsp.h"

struct AshesTraits
{
    using Dsp  = ash::Dsp;
    using View = ash::Dsp::View;
    static constexpr bool isInstrument = true;   // MIDI in (SkInstrument.h): every note plays the likeness at its pitch
    static constexpr bool kLink = true;          // Summoner Link: Puppeteer can move any control
    static constexpr bool kSnapToggles = true;   // toggles hold 0 or 1
    static constexpr int kNumParams = ash::kNumParams;
    static constexpr bool hasMemory = true;      // your two sounds (pages A and B) are saved with the session
    static constexpr int kCeilingParam = ash::pCeiling;
    static const sk::ParamInfo* params() { return ash::kParams; }
    static const std::vector<sk::Preset>& presets() { return ash::presets(); }
    static const char* name() { return "Ashes"; }
    static double tailSeconds() { return 12.0; }  // the longest Release
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return ash::help (i); }
};

using AshesProcessor = sk::SkProcessor<AshesTraits>;
